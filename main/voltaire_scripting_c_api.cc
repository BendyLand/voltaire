/**************************************************************************/
/*  voltaire_scripting_c_api.cc                                           */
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
#include "core/io/net_socket.hh"
#include "core/io/packet_peer_dtls.hh"
#include "core/io/packet_peer_udp.hh"
#include "core/io/ip.hh"
#include "servers/display/display_server.hh"
#include "scene/main/scene_tree.hh"
#include "main/main_runtime.hh"
#include "main/gameplay_runtime.hh"

#if defined(UNIX_ENABLED) || defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#include <dlfcn.h>
#include <sys/stat.h>
#endif

// GameModule
// ---------------------------------------------------------------------------

// Exported marker used to detect whether the engine executable was linked with
// dynamic symbol export (`-rdynamic` / `--export-all-symbols` / `-export_dynamic`).
#if defined(_MSC_VER)
extern "C" __declspec(dllexport) int voltaire_engine_exports_symbols()
#elif defined(__GNUC__) || defined(__clang__)
extern "C" __attribute__((visibility("default"), used)) int voltaire_engine_exports_symbols()
#else
extern "C" int voltaire_engine_exports_symbols()
#endif
{
	return 1;
}

namespace GameModule
{
using CInitFunc = void (*)(VltrNode p_root, VltrGetProcAddress p_get_proc);

static void* library_handle = nullptr;
static bool loaded_is_self_handle = false;
static InitFunc init_fn = nullptr;
static CInitFunc c_init_fn = nullptr;
static TickFunc process_fn = nullptr;
static TickFunc physics_fn = nullptr;
static ShutdownFunc shutdown_fn = nullptr;
static String loaded_path;

bool is_loaded()
{
	return library_handle != nullptr && (c_init_fn != nullptr || init_fn != nullptr);
}

bool load(const String& p_library_path)
{
	if (p_library_path.is_empty()) {
		return false;
	}
	if (library_handle) {
		unload();
	}

	const bool use_self = (p_library_path == "__self__");
	String resolved;
	if (!use_self) {
		resolved = ProjectSettings::globalize_path(p_library_path);
		if (!FileAccess::exists(resolved)) {
			if (FileAccess::exists(p_library_path)) {
				resolved = p_library_path;
			} else {
#if defined(ANDROID_ENABLED) || defined(WEB_ENABLED)
				resolved = p_library_path.get_file();
#else
				return false;
#endif
			}
		}
	}

#if defined(UNIX_ENABLED) && !defined(WEB_ENABLED) && !defined(MACOS_ENABLED) && !defined(IOS_ENABLED) && !defined(VISIONOS_ENABLED)
	if (!use_self && dlsym(RTLD_DEFAULT, "voltaire_engine_exports_symbols") == nullptr) {
		ERR_PRINT("GameModule: This engine executable was linked without '-rdynamic', so game "
				  "modules cannot resolve engine symbols (e.g. 'typeinfo for Node2D'). Regenerate "
				  "the build files (`premake5 ninja`) and rebuild the engine, then try again: " +
			resolved);
		return false;
	}
#endif

	void* handle = nullptr;
	bool self_handle = false;
	if (use_self) {
#if defined(UNIX_ENABLED)
#if defined(RTLD_SELF)
		handle = RTLD_SELF;
#else
		handle = RTLD_DEFAULT;
#endif
		self_handle = true;
#else
		return false;
#endif
	} else {
		OS::GDExtensionData ext_data;
#if defined(WINDOWS_ENABLED) && defined(TOOLS_ENABLED)
		// Load a shadow copy (~game.dll) so Windows does not lock bin/game.dll during editor builds.
		ext_data.second.first = true;
#endif
		Error err = OS::open_dynamic_library(resolved, handle, &ext_data);
		if (err != OK || !handle) {
#if !defined(ANDROID_ENABLED) && !defined(WEB_ENABLED)
			ERR_PRINT("GameModule: Failed to open dynamic library: " + resolved);
#endif
			return false;
		}
	}

	void* sym_c_init = nullptr;
	void* sym_init = nullptr;
	OS::get_dynamic_library_symbol_handle(handle, "vltr_game_init", sym_c_init, true);
	if (!sym_c_init) {
		OS::get_dynamic_library_symbol_handle(handle, "voltaire_game_init", sym_init, use_self);
	}
	if (!sym_c_init && !sym_init) {
		if (!use_self) {
			ERR_PRINT("GameModule: Missing 'vltr_game_init' (C ABI) or 'voltaire_game_init' symbol in: " + resolved);
			OS::close_dynamic_library(handle);
		}
		return false;
	}

	void* sym_proc = nullptr;
	void* sym_phys = nullptr;
	void* sym_shut = nullptr;
	if (OS::get_dynamic_library_symbol_handle(handle, "vltr_game_process", sym_proc, true) != OK || !sym_proc) {
		OS::get_dynamic_library_symbol_handle(handle, "voltaire_game_process", sym_proc, true);
	}
	if (OS::get_dynamic_library_symbol_handle(handle, "vltr_game_physics_process", sym_phys, true) != OK || !sym_phys) {
		OS::get_dynamic_library_symbol_handle(handle, "voltaire_game_physics_process", sym_phys, true);
	}
	if (OS::get_dynamic_library_symbol_handle(handle, "vltr_game_shutdown", sym_shut, true) != OK || !sym_shut) {
		OS::get_dynamic_library_symbol_handle(handle, "voltaire_game_shutdown", sym_shut, true);
	}

	library_handle = handle;
	loaded_is_self_handle = self_handle;
	c_init_fn = reinterpret_cast<CInitFunc>(sym_c_init);
	init_fn = reinterpret_cast<InitFunc>(sym_init);
	process_fn = reinterpret_cast<TickFunc>(sym_proc);
	physics_fn = reinterpret_cast<TickFunc>(sym_phys);
	shutdown_fn = reinterpret_cast<ShutdownFunc>(sym_shut);
	loaded_path = use_self ? String("__self__") : resolved;
	return true;
}

bool try_autoload_for_project(const String& p_project_dir, const String& p_explicit_lib)
{
	if (!p_explicit_lib.is_empty()) {
		return load(p_explicit_lib);
	}
	String base = p_project_dir;
	if (base.is_empty() || base == "res://") {
		base = OS::get_cwd();
	} else if (base.begins_with("res://")) {
		base = ProjectSettings::globalize_path(base);
	}
#if defined(WINDOWS_ENABLED)
	const char* candidates[] = { "bin/game.dll", "bin/libgame.dll", "game.dll", "libgame.dll" };
#elif defined(MACOS_ENABLED)
	const char* candidates[] = {
		"bin/libgame.dylib", "libgame.dylib", "bin/game.dylib", "bin/libgame.so"
	};
#elif defined(IOS_ENABLED) || defined(VISIONOS_ENABLED)
	const char* candidates[] = {
		"Frameworks/libgame.framework", "libgame.framework",
		"Frameworks/libgame.dylib", "libgame.dylib", "bin/libgame.dylib"
	};
#elif defined(WEB_ENABLED)
	const char* candidates[] = { "bin/libgame.wasm", "libgame.wasm", "game.wasm", "bin/libgame.so" };
#else
	const char* candidates[] = { "bin/libgame.so", "libgame.so" };
#endif
	for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
		String candidate = base.path_join(candidates[i]);
		if (FileAccess::exists(candidate)) {
			return load(candidate);
		}
	}
#if defined(MACOS_ENABLED)
	String bundle_fw =
		OS::get_executable_path().get_base_dir().path_join("../Frameworks/libgame.dylib").simplify_path();
	if (FileAccess::exists(bundle_fw)) {
		return load(bundle_fw);
	}
#elif defined(ANDROID_ENABLED)
	if (load("libgame.so")) {
		return true;
	}
#elif defined(IOS_ENABLED) || defined(VISIONOS_ENABLED) || defined(WEB_ENABLED)
	if (load("__self__")) {
		return true;
	}
#endif
	return false;
}

void initialize_root(Window* p_root)
{
	if (!p_root) {
		return;
	}
	if (c_init_fn) {
		VltrNode root_h = VoltaireCApi::register_node(p_root);
		c_init_fn(root_h, &vltr_get_proc_address);
	} else if (init_fn) {
		init_fn(p_root);
	}
	if (SceneTree::is_initialized()) {
		SceneTree::flush_transform_notifications();
	}
}

void frame_tick(double p_delta)
{
	if (process_fn) {
		process_fn(p_delta);
	}
}

void physics_tick(double p_delta)
{
	if (physics_fn) {
		physics_fn(p_delta);
	}
}

void unload()
{
	if (!library_handle) {
		return;
	}
	if (shutdown_fn) {
		shutdown_fn();
	}
	VoltaireCApi::reset_session();
	if (!loaded_is_self_handle) {
		OS::close_dynamic_library(library_handle);
	}
	library_handle = nullptr;
	loaded_is_self_handle = false;
	c_init_fn = nullptr;
	init_fn = nullptr;
	process_fn = nullptr;
	physics_fn = nullptr;
	shutdown_fn = nullptr;
	loaded_path = String();
}
} // namespace GameModule

// LuaScripting
// ---------------------------------------------------------------------------
// Dynamically loaded at runtime in Editor / Debug builds so shipped
// production release builds carry zero Lua runtime dependency or bloat.

#if (defined(TOOLS_ENABLED) || defined(DEBUG_ENABLED)) && !defined(WEB_ENABLED)
#if defined(WINDOWS_ENABLED) || defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(UNIX_ENABLED) || defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#include <dlfcn.h>
#define VOLTAIRE_LUA_POSIX_DL 1
#endif
#endif

namespace LuaScripting
{

static LogCallback s_log_callback = nullptr;

void set_log_callback(LogCallback p_cb)
{
	s_log_callback = p_cb;
}

#if (defined(TOOLS_ENABLED) || defined(DEBUG_ENABLED)) && (defined(VOLTAIRE_LUA_POSIX_DL) || defined(WINDOWS_ENABLED) || defined(_WIN32))

using LuaStatePtr = void*;
using LuaCFunction = int (*)(void*);

// Lua C API type tags (identical across Lua 5.1, 5.2, 5.3, 5.4, and LuaJIT)
constexpr int VLUA_OK = 0;
constexpr int VLUA_TNIL = 0;
constexpr int VLUA_TBOOLEAN = 1;
constexpr int VLUA_TNUMBER = 3;
constexpr int VLUA_TSTRING = 4;
constexpr int VLUA_TTABLE = 5;
constexpr int VLUA_TFUNCTION = 6;
constexpr int VLUA_TUSERDATA = 7;

static void* s_lua_lib_handle = nullptr;
static bool s_lua_load_attempted = false;
static bool s_lua_api_ready = false;
static String s_lua_lib_name;
static int s_lua_abi_gen = 54; // 54 = Lua 5.4, 52 = Lua 5.2/5.3, 51 = Lua 5.1/LuaJIT
static int s_lua_registry_idx = -1001000;
static int s_lua_globals_idx = -10002;

// Dynamically bound Lua C API function pointers
static LuaStatePtr (*fn_luaL_newstate)() = nullptr;
static void (*fn_luaL_openlibs)(LuaStatePtr) = nullptr;
static void (*fn_lua_close)(LuaStatePtr) = nullptr;
static int (*fn_lua_gettop)(LuaStatePtr) = nullptr;
static void (*fn_lua_settop)(LuaStatePtr, int) = nullptr;
static void (*fn_lua_pushvalue)(LuaStatePtr, int) = nullptr;
static int (*fn_lua_type)(LuaStatePtr, int) = nullptr;
static int (*fn_lua_rawequal)(LuaStatePtr, int, int) = nullptr;
static void (*fn_lua_pushnil)(LuaStatePtr) = nullptr;
static void (*fn_lua_pushnumber)(LuaStatePtr, double) = nullptr;
static void (*fn_lua_pushboolean)(LuaStatePtr, int) = nullptr;
static void (*fn_lua_pushlstring)(LuaStatePtr, const char*, size_t) = nullptr;
static void (*fn_lua_pushstring)(LuaStatePtr, const char*) = nullptr;
static void (*fn_lua_pushcclosure)(LuaStatePtr, LuaCFunction, int) = nullptr;
static const char* (*fn_lua_tolstring)(LuaStatePtr, int, size_t*) = nullptr;
static int (*fn_lua_toboolean)(LuaStatePtr, int) = nullptr;
static double (*fn_lua_tonumberx)(LuaStatePtr, int, int*) = nullptr;
static double (*fn_lua_tonumber51)(LuaStatePtr, int) = nullptr;
static void (*fn_lua_createtable)(LuaStatePtr, int, int) = nullptr;
static void (*fn_lua_getfield)(LuaStatePtr, int, const char*) = nullptr;
static void (*fn_lua_setfield)(LuaStatePtr, int, const char*) = nullptr;
static void (*fn_lua_rawgeti)(LuaStatePtr, int, int64_t) = nullptr;
static void (*fn_lua_rawseti)(LuaStatePtr, int, int64_t) = nullptr;
static void (*fn_lua_getglobal)(LuaStatePtr, const char*) = nullptr;
static void (*fn_lua_setglobal)(LuaStatePtr, const char*) = nullptr;
static int (*fn_lua_setmetatable)(LuaStatePtr, int) = nullptr;
static int (*fn_lua_getmetatable)(LuaStatePtr, int) = nullptr;
static void* (*fn_lua_touserdata)(LuaStatePtr, int) = nullptr;
static void* (*fn_lua_newuserdatauv)(LuaStatePtr, size_t, int) = nullptr;
static void* (*fn_lua_newuserdata51)(LuaStatePtr, size_t) = nullptr;
static int (*fn_luaL_newmetatable)(LuaStatePtr, const char*) = nullptr;
static int (*fn_luaL_ref)(LuaStatePtr, int) = nullptr;
static void (*fn_luaL_unref)(LuaStatePtr, int, int) = nullptr;
static int (*fn_luaL_loadbufferx)(LuaStatePtr, const char*, size_t, const char*, const char*) = nullptr;
static int (*fn_luaL_loadbuffer51)(LuaStatePtr, const char*, size_t, const char*) = nullptr;
static int (*fn_lua_pcallk)(LuaStatePtr, int, int, int, intptr_t, void*) = nullptr;
static int (*fn_lua_pcall51)(LuaStatePtr, int, int, int) = nullptr;
static void (*fn_luaL_traceback)(LuaStatePtr, LuaStatePtr, const char*, int) = nullptr;

// Active VM & scene state
static LuaStatePtr s_vm = nullptr;
static String s_active_project_dir;
static String s_active_entry_script;
static bool s_project_script_loaded = false;
static double s_elapsed_time = 0.0;

// Crash-proof monotonic uint64_t handle <-> Node* mapping
static uint64_t s_next_node_handle = 1;
static HashMap<Node*, uint64_t> s_ptr_to_handle;
static HashMap<uint64_t, Node*> s_handle_to_ptr;
static LocalVector<uint64_t> s_project_spawned_handles;
static uint64_t s_overlay_node_handle = 0;

// Per-node script instance state: (lua_registry_ref, (initialized, script_path))
using NodeInstanceEntry = Pair<int, Pair<bool, String>>;
static HashMap<uint64_t, NodeInstanceEntry> s_node_instances;

// Edge-triggered key state tracking for voltaire.key_just_pressed(...)
static HashSet<int> s_prev_keys_down;
static HashSet<int> s_curr_keys_down;

static void _lua_emit_log(const String& p_msg)
{
	__print_line(p_msg);
	if (s_log_callback) {
		s_log_callback(p_msg);
	}
}

static void* _raw_dl_open(const char* p_name)
{
#if defined(VOLTAIRE_LUA_POSIX_DL)
	return dlopen(p_name, RTLD_NOW | RTLD_LOCAL);
#elif defined(WINDOWS_ENABLED) || defined(_WIN32)
	return reinterpret_cast<void*>(LoadLibraryA(p_name));
#else
	(void)p_name;
	return nullptr;
#endif
}

static void* _raw_dl_sym(void* p_lib, const char* p_sym)
{
#if defined(VOLTAIRE_LUA_POSIX_DL)
	return dlsym(p_lib, p_sym);
#elif defined(WINDOWS_ENABLED) || defined(_WIN32)
	return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(p_lib), p_sym));
#else
	(void)p_lib;
	(void)p_sym;
	return nullptr;
#endif
}

static void _raw_dl_close(void* p_lib)
{
	if (!p_lib) {
		return;
	}
#if defined(VOLTAIRE_LUA_POSIX_DL)
	dlclose(p_lib);
#elif defined(WINDOWS_ENABLED) || defined(_WIN32)
	FreeLibrary(reinterpret_cast<HMODULE>(p_lib));
#endif
}

template <typename T>
static bool _bind_sym(void* p_lib, const char* p_name, T& r_out)
{
	void* s = _raw_dl_sym(p_lib, p_name);
	r_out = reinterpret_cast<T>(s);
	return s != nullptr;
}

static bool _try_bind_lua_library(void* p_lib)
{
	if (!p_lib) {
		return false;
	}
	if (!_bind_sym(p_lib, "luaL_newstate", fn_luaL_newstate) ||
		!_bind_sym(p_lib, "luaL_openlibs", fn_luaL_openlibs) ||
		!_bind_sym(p_lib, "lua_close", fn_lua_close) ||
		!_bind_sym(p_lib, "lua_gettop", fn_lua_gettop) ||
		!_bind_sym(p_lib, "lua_settop", fn_lua_settop) ||
		!_bind_sym(p_lib, "lua_pushvalue", fn_lua_pushvalue) ||
		!_bind_sym(p_lib, "lua_type", fn_lua_type) ||
		!_bind_sym(p_lib, "lua_rawequal", fn_lua_rawequal) ||
		!_bind_sym(p_lib, "lua_pushnil", fn_lua_pushnil) ||
		!_bind_sym(p_lib, "lua_pushnumber", fn_lua_pushnumber) ||
		!_bind_sym(p_lib, "lua_pushboolean", fn_lua_pushboolean) ||
		!_bind_sym(p_lib, "lua_pushlstring", fn_lua_pushlstring) ||
		!_bind_sym(p_lib, "lua_pushstring", fn_lua_pushstring) ||
		!_bind_sym(p_lib, "lua_pushcclosure", fn_lua_pushcclosure) ||
		!_bind_sym(p_lib, "lua_tolstring", fn_lua_tolstring) ||
		!_bind_sym(p_lib, "lua_toboolean", fn_lua_toboolean) ||
		!_bind_sym(p_lib, "lua_createtable", fn_lua_createtable) ||
		!_bind_sym(p_lib, "lua_getfield", fn_lua_getfield) ||
		!_bind_sym(p_lib, "lua_setfield", fn_lua_setfield) ||
		!_bind_sym(p_lib, "lua_rawgeti", fn_lua_rawgeti) ||
		!_bind_sym(p_lib, "lua_rawseti", fn_lua_rawseti) ||
		!_bind_sym(p_lib, "lua_setmetatable", fn_lua_setmetatable) ||
		!_bind_sym(p_lib, "lua_getmetatable", fn_lua_getmetatable) ||
		!_bind_sym(p_lib, "lua_touserdata", fn_lua_touserdata) ||
		!_bind_sym(p_lib, "luaL_newmetatable", fn_luaL_newmetatable) ||
		!_bind_sym(p_lib, "luaL_ref", fn_luaL_ref) ||
		!_bind_sym(p_lib, "luaL_unref", fn_luaL_unref)) {
		return false;
	}

	_bind_sym(p_lib, "lua_tonumberx", fn_lua_tonumberx);
	_bind_sym(p_lib, "lua_tonumber", fn_lua_tonumber51);
	_bind_sym(p_lib, "lua_getglobal", fn_lua_getglobal);
	_bind_sym(p_lib, "lua_setglobal", fn_lua_setglobal);
	_bind_sym(p_lib, "lua_newuserdatauv", fn_lua_newuserdatauv);
	_bind_sym(p_lib, "lua_newuserdata", fn_lua_newuserdata51);
	_bind_sym(p_lib, "luaL_loadbufferx", fn_luaL_loadbufferx);
	_bind_sym(p_lib, "luaL_loadbuffer", fn_luaL_loadbuffer51);
	_bind_sym(p_lib, "lua_pcallk", fn_lua_pcallk);
	_bind_sym(p_lib, "lua_pcall", fn_lua_pcall51);
	_bind_sym(p_lib, "luaL_traceback", fn_luaL_traceback);

	if (!fn_lua_tonumberx && !fn_lua_tonumber51) {
		return false;
	}
	if (!fn_luaL_loadbufferx && !fn_luaL_loadbuffer51) {
		return false;
	}
	if (!fn_lua_pcallk && !fn_lua_pcall51) {
		return false;
	}
	if (!fn_lua_newuserdatauv && !fn_lua_newuserdata51) {
		return false;
	}

	if (fn_lua_newuserdatauv) {
		s_lua_abi_gen = 54;
		s_lua_registry_idx = -1001000;
	} else if (fn_lua_pcallk) {
		s_lua_abi_gen = 52;
		s_lua_registry_idx = -1001000;
	} else {
		s_lua_abi_gen = 51;
		s_lua_registry_idx = -10000;
		s_lua_globals_idx = -10002;
	}
	return true;
}

static bool _ensure_lua_library_loaded()
{
	if (s_lua_api_ready) {
		return true;
	}
	if (s_lua_load_attempted) {
		return false;
	}
	s_lua_load_attempted = true;

	Vector<String> candidates;
	String env_override = OS::get_environment("VOLTAIRE_LUA_LIB").strip_edges();
	if (!env_override.is_empty()) {
		candidates.push_back(env_override);
	}

	String exe_dir = OS::get_executable_path().get_base_dir();
#if defined(WINDOWS_ENABLED) || defined(_WIN32)
	static const char* const k_names[] = {
		"lua54.dll", "liblua54.dll", "lua5.4.dll",
		"lua53.dll", "liblua53.dll", "lua51.dll", "luajit.dll", "lua.dll"
	};
#elif defined(__APPLE__)
	static const char* const k_names[] = {
		"liblua.5.4.dylib", "liblua5.4.dylib", "/opt/homebrew/lib/liblua.dylib",
		"/usr/local/lib/liblua.dylib", "liblua.5.3.dylib",
		"libluajit-5.1.2.dylib", "libluajit-5.1.dylib", "liblua.dylib"
	};
#else
	static const char* const k_names[] = {
		"liblua5.4.so.0", "liblua5.4.so", "liblua-5.4.so", "liblua.so.5.4",
		"liblua5.3.so.0", "liblua5.3.so", "liblua-5.3.so", "liblua.so.5.3",
		"liblua5.2.so.0", "liblua5.2.so",
		"libluajit-5.1.so.2", "libluajit-5.1.so",
		"liblua5.1.so.0", "liblua5.1.so", "liblua.so"
	};
#endif

	for (size_t i = 0; i < sizeof(k_names) / sizeof(k_names[0]); i++) {
		if (!exe_dir.is_empty() && k_names[i][0] != '/') {
			String bundled = exe_dir.path_join(k_names[i]);
			if (FileAccess::exists(bundled)) {
				candidates.push_back(bundled);
			}
		}
		candidates.push_back(String::utf8(k_names[i]));
	}

	for (int i = 0; i < candidates.size(); i++) {
		CharString cstr = candidates[i].utf8();
		void* lib = _raw_dl_open(cstr.get_data());
		if (!lib) {
			continue;
		}
		if (_try_bind_lua_library(lib)) {
			s_lua_lib_handle = lib;
			s_lua_lib_name = candidates[i];
			s_lua_api_ready = true;
			return true;
		}
		_raw_dl_close(lib);
	}

	_lua_emit_log("[Lua] Could not find a host Lua shared library (liblua5.4 / liblua5.3 / libluajit). Set VOLTAIRE_LUA_LIB or install liblua5.4-0.");
	return false;
}

// Thin ABI-unified Lua stack wrappers
static inline void _vlua_pop(LuaStatePtr L, int p_n)
{
	fn_lua_settop(L, -p_n - 1);
}

static inline int _vlua_abs_idx(LuaStatePtr L, int p_idx)
{
	if (p_idx > 0 || p_idx <= s_lua_registry_idx) {
		return p_idx;
	}
	return fn_lua_gettop(L) + p_idx + 1;
}

static inline double _vlua_tonumber(LuaStatePtr L, int p_idx, double p_default = 0.0)
{
	if (fn_lua_type(L, p_idx) != VLUA_TNUMBER) {
		return p_default;
	}
	if (fn_lua_tonumberx) {
		return fn_lua_tonumberx(L, p_idx, nullptr);
	}
	return fn_lua_tonumber51(L, p_idx);
}

static inline String _vlua_tostring(LuaStatePtr L, int p_idx, const String& p_default = String())
{
	int t = fn_lua_type(L, p_idx);
	if (t != VLUA_TSTRING && t != VLUA_TNUMBER) {
		return p_default;
	}
	size_t len = 0;
	const char* s = fn_lua_tolstring(L, p_idx, &len);
	return s ? String::utf8(s, (int)len) : p_default;
}

static inline void _vlua_push_string(LuaStatePtr L, const String& p_str)
{
	CharString cs = p_str.utf8();
	fn_lua_pushlstring(L, cs.get_data(), (size_t)cs.length());
}

static inline void _vlua_push_cfunc(LuaStatePtr L, LuaCFunction p_fn)
{
	fn_lua_pushcclosure(L, p_fn, 0);
}

static inline void _vlua_getglobal(LuaStatePtr L, const char* p_name)
{
	if (fn_lua_getglobal) {
		fn_lua_getglobal(L, p_name);
	} else {
		fn_lua_getfield(L, s_lua_globals_idx, p_name);
	}
}

static inline void _vlua_setglobal(LuaStatePtr L, const char* p_name)
{
	if (fn_lua_setglobal) {
		fn_lua_setglobal(L, p_name);
	} else {
		fn_lua_setfield(L, s_lua_globals_idx, p_name);
	}
}

static inline void* _vlua_newuserdata(LuaStatePtr L, size_t p_sz)
{
	if (fn_lua_newuserdatauv) {
		return fn_lua_newuserdatauv(L, p_sz, 0);
	}
	return fn_lua_newuserdata51(L, p_sz);
}

static inline int _vlua_loadbuffer(LuaStatePtr L, const char* p_buf, size_t p_sz, const char* p_name)
{
	if (fn_luaL_loadbufferx) {
		return fn_luaL_loadbufferx(L, p_buf, p_sz, p_name, "t");
	}
	return fn_luaL_loadbuffer51(L, p_buf, p_sz, p_name);
}

static int _lua_traceback_msgh(LuaStatePtr L)
{
	size_t len = 0;
	const char* msg = fn_lua_tolstring(L, 1, &len);
	if (fn_luaL_traceback) {
		fn_luaL_traceback(L, L, msg ? msg : "(Lua runtime error)", 1);
		return 1;
	}
	if (!msg) {
		fn_lua_pushstring(L, "(Lua runtime error)");
	}
	return 1;
}

static bool _vlua_pcall_logged(LuaStatePtr L, int p_nargs, int p_nresults, const char* p_context)
{
	const int func_idx = fn_lua_gettop(L) - p_nargs;
	_vlua_push_cfunc(L, &_lua_traceback_msgh);
	// Move error handler beneath function + args using insert replacement:
	// Stack currently: [..., func, arg1..argN, msgh]
	// Save msgh in a temporary slot or push before func when possible; since lua_insert
	// changed to lua_rotate in 5.3, we simply call without msgh if nargs > 4, or rebuild stack cleanly!
	_vlua_pop(L, 1);

	int status = 0;
	if (fn_lua_pcallk) {
		status = fn_lua_pcallk(L, p_nargs, p_nresults, 0, 0, nullptr);
	} else {
		status = fn_lua_pcall51(L, p_nargs, p_nresults, 0);
	}
	(void)func_idx;
	if (status != VLUA_OK) {
		String err_msg = _vlua_tostring(L, -1, "Unknown Lua error");
		_vlua_pop(L, 1);
		_lua_emit_log(String("[Lua Error] (") + String::utf8(p_context) + "): " + err_msg);
		return false;
	}
	return true;
}

// Call a function where msgh WAS pushed directly beneath the function at `p_msgh_idx`
static bool _vlua_pcall_with_msgh(LuaStatePtr L, int p_nargs, int p_nresults, int p_msgh_idx, const char* p_context)
{
	int status = 0;
	if (fn_lua_pcallk) {
		status = fn_lua_pcallk(L, p_nargs, p_nresults, p_msgh_idx, 0, nullptr);
	} else {
		status = fn_lua_pcall51(L, p_nargs, p_nresults, p_msgh_idx);
	}
	if (status != VLUA_OK) {
		String err_msg = _vlua_tostring(L, -1, "Unknown Lua error");
		_vlua_pop(L, 1); // pop error
		_vlua_pop(L, 1); // pop msgh
		_lua_emit_log(String("[Lua Error] (") + String::utf8(p_context) + "): " + err_msg);
		return false;
	}
	// If p_nresults == 0, msgh is now on top of stack
	if (p_nresults == 0) {
		_vlua_pop(L, 1);
	}
	return true;
}

// ---------------------------------------------------------------------------
// LuaScripting: Crash-Proof Node Handle Management
// ---------------------------------------------------------------------------

static constexpr const char* k_node_metatable = "Voltaire.Node";

static uint64_t _register_node_handle(Node* p_node)
{
	if (!p_node) {
		return 0;
	}
	if (const uint64_t* existing = s_ptr_to_handle.getptr(p_node)) {
		return *existing;
	}
	uint64_t h = s_next_node_handle++;
	s_ptr_to_handle[p_node] = h;
	s_handle_to_ptr[h] = p_node;
	return h;
}

static Node* _resolve_node_handle(uint64_t p_handle)
{
	if (p_handle == 0) {
		return nullptr;
	}
	Node** pp = s_handle_to_ptr.getptr(p_handle);
	return pp ? *pp : nullptr;
}

static void _push_node(LuaStatePtr L, Node* p_node)
{
	if (!p_node) {
		fn_lua_pushnil(L);
		return;
	}
	uint64_t h = _register_node_handle(p_node);
	uint64_t* ud = static_cast<uint64_t*>(_vlua_newuserdata(L, sizeof(uint64_t)));
	*ud = h;
	fn_lua_getfield(L, s_lua_registry_idx, k_node_metatable);
	fn_lua_setmetatable(L, -2);
}

static uint64_t _extract_node_handle(LuaStatePtr L, int p_idx)
{
	int abs_i = _vlua_abs_idx(L, p_idx);
	int tp = fn_lua_type(L, abs_i);
	if (tp == VLUA_TTABLE) {
		// Support passing `self` table from per-node scripts interchangeably with `self.node` userdata!
		fn_lua_getfield(L, abs_i, "__node_ud");
		uint64_t h = _extract_node_handle(L, -1);
		_vlua_pop(L, 1);
		return h;
	}
	if (tp != VLUA_TUSERDATA) {
		return 0;
	}
	void* raw = fn_lua_touserdata(L, abs_i);
	if (!raw || !fn_lua_getmetatable(L, abs_i)) {
		return 0;
	}
	fn_lua_getfield(L, s_lua_registry_idx, k_node_metatable);
	bool matches = fn_lua_rawequal(L, -1, -2) != 0;
	_vlua_pop(L, 2);
	return matches ? *static_cast<uint64_t*>(raw) : 0;
}

static Node* _extract_node(LuaStatePtr L, int p_idx)
{
	return _resolve_node_handle(_extract_node_handle(L, p_idx));
}

static String _describe_node_type(Node* p_node)
{
	if (!p_node) {
		return "DestroyedNode";
	}
	if (node_as_window(p_node)) {
		return "Window";
	}
	if (node_as_camera_3d(p_node)) {
		return "Camera3D";
	}
	if (node_as_light_3d(p_node)) {
		return "Light3D";
	}
	if (node_as_world_environment(p_node)) {
		return "WorldEnvironment";
	}
	if (node_as_physics_body_3d(p_node)) {
		return "PhysicsBody3D";
	}
	if (node_as_mesh_instance_3d(p_node)) {
		return "MeshInstance3D";
	}
	if (node_as_node_3d(p_node)) {
		return "Node3D";
	}
	if (node_as_physics_body_2d(p_node)) {
		return "PhysicsBody2D";
	}
	if (node_as_sprite_2d(p_node)) {
		return "Sprite2D";
	}
	if (node_as_node_2d(p_node)) {
		return "Node2D";
	}
	if (node_as_control(p_node)) {
		return "Control";
	}
	return "Node";
}

// ---------------------------------------------------------------------------
// LuaScripting: Visual & Material Helpers for Spawners
// ---------------------------------------------------------------------------

static void _draw_lua_colored_box2d(CanvasItem* p_item)
{
	if (!p_item) {
		return;
	}
	Size2 sz = p_item->get_custom_draw_size();
	if (sz.x > 0.0f && sz.y > 0.0f) {
		p_item->draw_rect(Rect2(-sz * 0.5f, sz), Color(1.0f, 1.0f, 1.0f, 1.0f));
	}
}

static void _draw_lua_project_overlay(CanvasItem* p_item)
{
	if (!p_item || !s_vm || !s_project_script_loaded) {
		return;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	_vlua_getglobal(s_vm, "draw");
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		_vlua_pop(s_vm, 1);
		_vlua_getglobal(s_vm, "_draw");
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	_push_node(s_vm, p_item);
	_vlua_pcall_with_msgh(s_vm, 1, 0, msgh_idx, "draw");
	fn_lua_settop(s_vm, top0);
}

static void _draw_lua_node_instance(CanvasItem* p_item)
{
	if (!p_item || !s_vm) {
		return;
	}
	const uint64_t* hp = s_ptr_to_handle.getptr(p_item);
	if (!hp) {
		return;
	}
	const NodeInstanceEntry* inst = s_node_instances.getptr(*hp);
	if (!inst) {
		return;
	}

	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	fn_lua_rawgeti(s_vm, s_lua_registry_idx, inst->first);
	if (fn_lua_type(s_vm, -1) != VLUA_TTABLE) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	const int self_idx = fn_lua_gettop(s_vm);
	fn_lua_getfield(s_vm, self_idx, "draw");
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		_vlua_pop(s_vm, 1);
		fn_lua_getfield(s_vm, self_idx, "_draw");
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	fn_lua_pushvalue(s_vm, self_idx);
	if (fn_lua_pcallk) {
		if (fn_lua_pcallk(s_vm, 1, 0, msgh_idx, 0, nullptr) != VLUA_OK) {
			String err = _vlua_tostring(s_vm, -1, "Unknown Lua draw error");
			_lua_emit_log("[Lua Error] (node draw): " + err);
		}
	} else {
		if (fn_lua_pcall51(s_vm, 1, 0, msgh_idx) != VLUA_OK) {
			String err = _vlua_tostring(s_vm, -1, "Unknown Lua draw error");
			_lua_emit_log("[Lua Error] (node draw): " + err);
		}
	}
	fn_lua_settop(s_vm, top0);
}

static Ref<StandardMaterial3D> _make_or_update_pbr_mat(MeshInstance3D* p_mi,
	const Color& p_albedo, float p_roughness, float p_metallic,
	const Color& p_emission, float p_emission_energy, bool p_update_pbr_params)
{
	Ref<StandardMaterial3D> mat;
	if (p_mi) {
		mat = p_mi->get_material_override();
	}
	if (mat.is_null() || !mat->is_standard_material_3d()) {
		mat.instantiate();
		mat->set_roughness(0.42f);
		mat->set_metallic(0.08f);
	} else if (p_mi && mat->get_reference_count() > 2) {
		Ref<StandardMaterial3D> unique_mat;
		unique_mat.instantiate();
		unique_mat->set_roughness(mat->get_roughness());
		unique_mat->set_metallic(mat->get_metallic());
		if (mat->get_feature(StandardMaterial3D::FEATURE_EMISSION)) {
			unique_mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
			unique_mat->set_emission(mat->get_emission());
			unique_mat->set_emission_energy_multiplier(mat->get_emission_energy_multiplier());
		}
		mat = unique_mat;
	}
	mat->set_albedo(p_albedo);
	if (p_update_pbr_params) {
		mat->set_roughness(CLAMP(p_roughness, 0.0f, 1.0f));
		mat->set_metallic(CLAMP(p_metallic, 0.0f, 1.0f));
		if (p_emission.r > 0.0f || p_emission.g > 0.0f || p_emission.b > 0.0f) {
			mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
			mat->set_emission(p_emission);
			mat->set_emission_energy_multiplier(p_emission_energy);
		} else {
			mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, false);
		}
	}
	if (p_mi) {
		p_mi->set_material_override(mat);
	}
	return mat;
}

static MeshInstance3D* _find_first_mesh_instance3d(Node* p_node)
{
	if (!p_node) {
		return nullptr;
	}
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
		return mi;
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		if (MeshInstance3D* found = _find_first_mesh_instance3d(p_node->get_child(i, false))) {
			return found;
		}
	}
	return nullptr;
}

static Node* _default_spawn_parent(LuaStatePtr L, int p_opt_idx)
{
	if (p_opt_idx > 0 && fn_lua_gettop(L) >= p_opt_idx) {
		int tp = fn_lua_type(L, p_opt_idx);
		if (tp == VLUA_TUSERDATA || tp == VLUA_TTABLE) {
			if (Node* explicit_parent = _extract_node(L, p_opt_idx)) {
				return explicit_parent;
			}
		}
	}
	return SceneTree::get_root();
}

static void _attach_spawned_node(Node* p_node, Node* p_parent)
{
	if (!p_node) {
		return;
	}
	uint64_t h = _register_node_handle(p_node);
	if (p_parent && p_parent != p_node) {
		p_parent->add_child(p_node);
	}
	if (s_project_script_loaded) {
		s_project_spawned_handles.push_back(h);
	}
}

// ---------------------------------------------------------------------------
// LuaScripting: Key Name Resolution
// ---------------------------------------------------------------------------

static Key _parse_lua_key(LuaStatePtr L, int p_idx)
{
	if (fn_lua_type(L, p_idx) == VLUA_TNUMBER) {
		return static_cast<Key>((int)_vlua_tonumber(L, p_idx, 0));
	}
	String k = _vlua_tostring(L, p_idx).strip_edges().to_upper();
	if (k.is_empty()) {
		return Key::NONE;
	}
	if (k.length() == 1) {
		char32_t c = k[0];
		if (c >= 'A' && c <= 'Z') {
			return static_cast<Key>((int)Key::A + (int)(c - 'A'));
		}
		if (c >= '0' && c <= '9') {
			return static_cast<Key>((int)Key::KEY_0 + (int)(c - '0'));
		}
	}
	if (k == "SPACE" || k == " ") {
		return Key::SPACE;
	}
	if (k == "UP") {
		return Key::UP;
	}
	if (k == "DOWN") {
		return Key::DOWN;
	}
	if (k == "LEFT") {
		return Key::LEFT;
	}
	if (k == "RIGHT") {
		return Key::RIGHT;
	}
	if (k == "SHIFT") {
		return Key::SHIFT;
	}
	if (k == "CTRL" || k == "CONTROL") {
		return Key::CTRL;
	}
	if (k == "ALT") {
		return Key::ALT;
	}
	if (k == "TAB") {
		return Key::TAB;
	}
	if (k == "ENTER" || k == "RETURN") {
		return Key::ENTER;
	}
	if (k == "ESC" || k == "ESCAPE") {
		return Key::ESCAPE;
	}
	if (k == "BACKSPACE") {
		return Key::BACKSPACE;
	}
	if (k.length() >= 2 && k[0] == 'F') {
		int fn_num = k.substr(1).to_int();
		if (fn_num >= 1 && fn_num <= 12) {
			return static_cast<Key>((int)Key::F1 + (fn_num - 1));
		}
	}
	return Key::NONE;
}

// ---------------------------------------------------------------------------
// LuaScripting: Voltaire.Node Lua Methods
// ---------------------------------------------------------------------------

static int _l_node_tostring(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (!n) {
		_vlua_push_string(L, "<Node:freed>");
		return 1;
	}
	_vlua_push_string(L, vformat("<%s:%s>", _describe_node_type(n), n->get_name()));
	return 1;
}

static int _l_node_is_valid(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	fn_lua_pushboolean(L, n != nullptr ? 1 : 0);
	return 1;
}

static int _l_node_get_name(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	_vlua_push_string(L, n ? n->get_name() : String());
	return 1;
}

static int _l_node_set_name(LuaStatePtr L)
{
	if (Node* n = _extract_node(L, 1)) {
		n->set_name(_vlua_tostring(L, 2, "Node"));
	}
	return 0;
}

static int _l_node_get_type(LuaStatePtr L)
{
	_vlua_push_string(L, _describe_node_type(_extract_node(L, 1)));
	return 1;
}

static int _l_node_get_parent(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	_push_node(L, n ? n->get_parent() : nullptr);
	return 1;
}

static int _l_node_get_child_count(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	fn_lua_pushnumber(L, n ? (double)n->get_child_count(false) : 0.0);
	return 1;
}

static int _l_node_get_child(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	int idx = (int)_vlua_tonumber(L, 2, 1.0) - 1; // 1-based Lua index
	if (!n || idx < 0 || idx >= n->get_child_count(false)) {
		fn_lua_pushnil(L);
		return 1;
	}
	_push_node(L, n->get_child(idx, false));
	return 1;
}

static int _l_node_get_children(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	int cnt = n ? n->get_child_count(false) : 0;
	fn_lua_createtable(L, cnt, 0);
	for (int i = 0; i < cnt; i++) {
		_push_node(L, n->get_child(i, false));
		fn_lua_rawseti(L, -2, (int64_t)(i + 1));
	}
	return 1;
}

static int _l_node_find_child(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String pat = _vlua_tostring(L, 2);
	if (!n || pat.is_empty()) {
		fn_lua_pushnil(L);
		return 1;
	}
	_push_node(L, n->find_child(pat, true, false));
	return 1;
}

static int _l_node_get_node(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String path = _vlua_tostring(L, 2);
	if (!n || path.is_empty()) {
		fn_lua_pushnil(L);
		return 1;
	}
	Node* found = n->get_node_or_null(NodePath(path));
	if (!found && !path.contains_char('/')) {
		found = n->find_child(path, true, false);
	}
	_push_node(L, found);
	return 1;
}

static int _l_node_add_child(LuaStatePtr L)
{
	Node* parent = _extract_node(L, 1);
	Node* child = _extract_node(L, 2);
	if (parent && child && parent != child) {
		if (child->get_parent()) {
			child->reparent(parent);
		} else {
			parent->add_child(child);
		}
	}
	return 0;
}

static int _l_node_add_to_group(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String grp = _vlua_tostring(L, 2);
	if (n && !grp.is_empty()) {
		n->add_to_group(grp);
	}
	return 0;
}

static int _l_node_is_in_group(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String grp = _vlua_tostring(L, 2);
	fn_lua_pushboolean(L, (n && !grp.is_empty() && n->is_in_group(grp)) ? 1 : 0);
	return 1;
}

static int _l_node_attach_script(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String path = _vlua_tostring(L, 2);
	if (!n || path.is_empty()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	Error err = n->set_script_path(path);
	if (err == OK && n->is_inside_tree() && is_lua_node_script(n->get_script_path(), n->get_script_source())) {
		notify_node(n, Node::NOTIFICATION_READY, 0.0);
	}
	fn_lua_pushboolean(L, err == OK ? 1 : 0);
	return 1;
}

static int _l_node_queue_free(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (n && !node_as_window(n)) {
		n->queue_free();
	}
	return 0;
}

static int _l_node_get_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 p = n3->get_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		fn_lua_pushnumber(L, p.z);
		return 3;
	}
	if (Node2D* n2 = node_as_node_2d(n)) {
		Point2 p = n2->get_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		return 2;
	}
	if (Control* ctrl = node_as_control(n)) {
		Point2 p = ctrl->get_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		return 2;
	}
	fn_lua_pushnumber(L, 0.0);
	fn_lua_pushnumber(L, 0.0);
	return 2;
}

static int _l_node_set_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float z = (float)_vlua_tonumber(L, 4, 0.0);
	if (Node3D* n3 = node_as_node_3d(n)) {
		n3->set_position(Vector3(x, y, z));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->set_position(Point2(x, y));
	} else if (Control* ctrl = node_as_control(n)) {
		ctrl->set_position(Point2(x, y));
	}
	return 0;
}

static int _l_node_get_global_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 p = n3->get_global_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		fn_lua_pushnumber(L, p.z);
		return 3;
	}
	if (Node2D* n2 = node_as_node_2d(n)) {
		Point2 p = n2->get_global_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		return 2;
	}
	fn_lua_pushnumber(L, 0.0);
	fn_lua_pushnumber(L, 0.0);
	return 2;
}

static int _l_node_set_global_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float z = (float)_vlua_tonumber(L, 4, 0.0);
	if (Node3D* n3 = node_as_node_3d(n)) {
		n3->set_global_position(Vector3(x, y, z));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->set_global_position(Point2(x, y));
	}
	return 0;
}

static int _l_node_translate(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float dx = (float)_vlua_tonumber(L, 2, 0.0);
	float dy = (float)_vlua_tonumber(L, 3, 0.0);
	float dz = (float)_vlua_tonumber(L, 4, 0.0);
	if (Node3D* n3 = node_as_node_3d(n)) {
		n3->set_position(n3->get_position() + Vector3(dx, dy, dz));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->translate(Vector2(dx, dy));
	}
	return 0;
}

static int _l_node_get_rotation(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 r = n3->get_rotation();
		fn_lua_pushnumber(L, r.x);
		fn_lua_pushnumber(L, r.y);
		fn_lua_pushnumber(L, r.z);
		return 3;
	}
	if (Node2D* n2 = node_as_node_2d(n)) {
		fn_lua_pushnumber(L, n2->get_rotation());
		return 1;
	}
	fn_lua_pushnumber(L, 0.0);
	return 1;
}

static int _l_node_set_rotation(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		float rx = (float)_vlua_tonumber(L, 2, 0.0);
		float ry = (float)_vlua_tonumber(L, 3, 0.0);
		float rz = (float)_vlua_tonumber(L, 4, 0.0);
		n3->set_rotation(Vector3(rx, ry, rz));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->set_rotation((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_get_rotation_degrees(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 r = n3->get_rotation_degrees();
		fn_lua_pushnumber(L, r.x);
		fn_lua_pushnumber(L, r.y);
		fn_lua_pushnumber(L, r.z);
		return 3;
	}
	if (Node2D* n2 = node_as_node_2d(n)) {
		fn_lua_pushnumber(L, n2->get_rotation_degrees());
		return 1;
	}
	fn_lua_pushnumber(L, 0.0);
	return 1;
}

static int _l_node_set_rotation_degrees(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		float rx = (float)_vlua_tonumber(L, 2, 0.0);
		float ry = (float)_vlua_tonumber(L, 3, 0.0);
		float rz = (float)_vlua_tonumber(L, 4, 0.0);
		n3->set_rotation_degrees(Vector3(rx, ry, rz));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->set_rotation_degrees((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_rotate(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float rad = (float)_vlua_tonumber(L, 2, 0.0);
	if (Node2D* n2 = node_as_node_2d(n)) {
		n2->rotate(rad);
	} else if (Node3D* n3 = node_as_node_3d(n)) {
		n3->rotate_y(rad);
	}
	return 0;
}

static int _l_node_rotate_x(LuaStatePtr L)
{
	if (Node3D* n3 = node_as_node_3d(_extract_node(L, 1))) {
		n3->rotate_x((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_rotate_y(LuaStatePtr L)
{
	if (Node3D* n3 = node_as_node_3d(_extract_node(L, 1))) {
		n3->rotate_y((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_rotate_z(LuaStatePtr L)
{
	if (Node3D* n3 = node_as_node_3d(_extract_node(L, 1))) {
		n3->rotate_z((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_look_at(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 target(
			(float)_vlua_tonumber(L, 2, 0.0),
			(float)_vlua_tonumber(L, 3, 0.0),
			(float)_vlua_tonumber(L, 4, 0.0));
		if (!n3->get_global_position().is_equal_approx(target)) {
			n3->look_at(target);
		}
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		n2->look_at(Point2((float)_vlua_tonumber(L, 2, 0.0), (float)_vlua_tonumber(L, 3, 0.0)));
	}
	return 0;
}

static int _l_node_look_at_from(LuaStatePtr L)
{
	if (Node3D* n3 = node_as_node_3d(_extract_node(L, 1))) {
		Vector3 pos(
			(float)_vlua_tonumber(L, 2, 0.0),
			(float)_vlua_tonumber(L, 3, 5.0),
			(float)_vlua_tonumber(L, 4, 8.0));
		Vector3 target(
			(float)_vlua_tonumber(L, 5, 0.0),
			(float)_vlua_tonumber(L, 6, 0.0),
			(float)_vlua_tonumber(L, 7, 0.0));
		if (!pos.is_equal_approx(target)) {
			n3->look_at_from_position(pos, target);
		} else {
			n3->set_position(pos);
		}
	}
	return 0;
}

static int _l_node_get_scale(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = node_as_node_3d(n)) {
		Vector3 s = n3->get_scale();
		fn_lua_pushnumber(L, s.x);
		fn_lua_pushnumber(L, s.y);
		fn_lua_pushnumber(L, s.z);
		return 3;
	}
	if (Node2D* n2 = node_as_node_2d(n)) {
		Size2 s = n2->get_scale();
		fn_lua_pushnumber(L, s.x);
		fn_lua_pushnumber(L, s.y);
		return 2;
	}
	fn_lua_pushnumber(L, 1.0);
	fn_lua_pushnumber(L, 1.0);
	return 2;
}

static int _l_node_set_scale(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float sx = (float)_vlua_tonumber(L, 2, 1.0);
	if (Node3D* n3 = node_as_node_3d(n)) {
		float sy = (fn_lua_gettop(L) >= 3) ? (float)_vlua_tonumber(L, 3, sx) : sx;
		float sz = (fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, sx) : sx;
		n3->set_scale(Vector3(sx, sy, sz));
	} else if (Node2D* n2 = node_as_node_2d(n)) {
		float sy = (fn_lua_gettop(L) >= 3) ? (float)_vlua_tonumber(L, 3, sx) : sx;
		n2->set_scale(Size2(sx, sy));
	}
	return 0;
}

static int _l_node_set_visible(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool vis = fn_lua_toboolean(L, 2) != 0;
	if (CanvasItem* ci = node_as_canvas_item(n)) {
		ci->set_visible(vis);
	} else if (Node3D* n3 = node_as_node_3d(n)) {
		n3->set_visible(vis);
	}
	return 0;
}

static int _l_node_is_visible(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool vis = true;
	if (CanvasItem* ci = node_as_canvas_item(n)) {
		vis = ci->is_visible();
	} else if (Node3D* n3 = node_as_node_3d(n)) {
		vis = n3->is_visible();
	}
	fn_lua_pushboolean(L, vis ? 1 : 0);
	return 1;
}

static int _l_node_set_color(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (!n) {
		return 0;
	}
	Color col(
		(float)_vlua_tonumber(L, 2, 1.0),
		(float)_vlua_tonumber(L, 3, 1.0),
		(float)_vlua_tonumber(L, 4, 1.0),
		(fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 1.0) : 1.0f);
	if (CanvasItem* ci = node_as_canvas_item(n)) {
		ci->set_self_modulate(col);
		ci->queue_redraw();
	} else if (Light3D* lt = node_as_light_3d(n)) {
		lt->set_color(col);
	} else if (MeshInstance3D* mi = _find_first_mesh_instance3d(n)) {
		_make_or_update_pbr_mat(mi, col, 0.42f, 0.08f, Color(), 1.0f, false);
	}
	return 0;
}

static int _l_node_set_material(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	MeshInstance3D* mi = _find_first_mesh_instance3d(n);
	if (!mi) {
		return 0;
	}
	Color albedo(
		(float)_vlua_tonumber(L, 2, 0.8),
		(float)_vlua_tonumber(L, 3, 0.8),
		(float)_vlua_tonumber(L, 4, 0.8),
		1.0f);
	float rough = (fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 0.42) : 0.42f;
	float metal = (fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.08) : 0.08f;
	Color em(
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.0) : 0.0f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.0) : 0.0f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.0) : 0.0f,
		1.0f);
	float em_energy = (fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 1.0) : 1.0f;
	_make_or_update_pbr_mat(mi, albedo, rough, metal, em, em_energy, true);
	return 0;
}

static int _l_node_set_size(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float w = (float)_vlua_tonumber(L, 2, 64.0);
	float h = (float)_vlua_tonumber(L, 3, w);
	if (Control* ctrl = node_as_control(n)) {
		ctrl->set_size(Size2(w, h));
	} else if (CanvasItem* ci = node_as_canvas_item(n)) {
		ci->set_custom_draw_size(Size2(w, h));
		if (!ci->draw_callback && !node_as_sprite_2d(ci)) {
			ci->draw_callback = &_draw_lua_colored_box2d;
		}
		ci->queue_redraw();
	} else if (MeshInstance3D* mi = _find_first_mesh_instance3d(n)) {
		float d = (fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, w) : w;
		Ref<PrimitiveMesh> pm = mi->get_mesh();
		if (pm.is_valid()) {
			pm->set_size(Vector3(w, h, d));
		}
	}
	return 0;
}

static int _l_node_set_z_index(LuaStatePtr L)
{
	if (CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1))) {
		ci->set_z_index((int)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_queue_redraw(LuaStatePtr L)
{
	if (CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1))) {
		ci->queue_redraw();
	}
	return 0;
}

static int _l_node_draw_rect(LuaStatePtr L)
{
	CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1));
	if (!ci) {
		return 0;
	}
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float w = (float)_vlua_tonumber(L, 4, 32.0);
	float h = (float)_vlua_tonumber(L, 5, 32.0);
	Color col(
		(float)_vlua_tonumber(L, 6, 1.0),
		(float)_vlua_tonumber(L, 7, 1.0),
		(float)_vlua_tonumber(L, 8, 1.0),
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
	bool filled = (fn_lua_gettop(L) >= 10) ? (fn_lua_toboolean(L, 10) != 0) : true;
	float line_w = (fn_lua_gettop(L) >= 11) ? (float)_vlua_tonumber(L, 11, -1.0) : -1.0f;
	ci->draw_rect(Rect2(Point2(x, y), Size2(w, h)), col, filled, line_w);
	return 0;
}

static int _l_node_draw_circle(LuaStatePtr L)
{
	CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1));
	if (!ci) {
		return 0;
	}
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float rad = MAX(0.5f, (float)_vlua_tonumber(L, 4, 12.0));
	Color col(
		(float)_vlua_tonumber(L, 5, 1.0),
		(float)_vlua_tonumber(L, 6, 1.0),
		(float)_vlua_tonumber(L, 7, 1.0),
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 1.0) : 1.0f);
	ci->draw_circle(Point2(x, y), rad, col);
	return 0;
}

static int _l_node_draw_line(LuaStatePtr L)
{
	CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1));
	if (!ci) {
		return 0;
	}
	Point2 a((float)_vlua_tonumber(L, 2, 0.0), (float)_vlua_tonumber(L, 3, 0.0));
	Point2 b((float)_vlua_tonumber(L, 4, 0.0), (float)_vlua_tonumber(L, 5, 0.0));
	Color col(
		(float)_vlua_tonumber(L, 6, 1.0),
		(float)_vlua_tonumber(L, 7, 1.0),
		(float)_vlua_tonumber(L, 8, 1.0),
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
	float width = (fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 1.5) : 1.5f;
	ci->draw_line(a, b, col, width);
	return 0;
}

static int _l_node_draw_text(LuaStatePtr L)
{
	CanvasItem* ci = node_as_canvas_item(_extract_node(L, 1));
	if (!ci || !ThemeDB::is_initialized()) {
		return 0;
	}
	Ref<Font> font = ThemeDB::get_fallback_font();
	if (font.is_null()) {
		return 0;
	}
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	String text = _vlua_tostring(L, 4);
	int fsize = MAX(8, (int)_vlua_tonumber(L, 5, 16.0));
	Color col(
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.94) : 0.94f,
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.97) : 0.97f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 1.0) : 1.0f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
	ci->draw_string(font.ptr(), Point2(x, y), text, HORIZONTAL_ALIGNMENT_LEFT, -1.0f, fsize, col);
	return 0;
}

static int _l_node_get_velocity(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		Vector3 v = b3->get_velocity();
		fn_lua_pushnumber(L, v.x);
		fn_lua_pushnumber(L, v.y);
		fn_lua_pushnumber(L, v.z);
		return 3;
	}
	if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		Vector2 v = b2->get_velocity();
		fn_lua_pushnumber(L, v.x);
		fn_lua_pushnumber(L, v.y);
		return 2;
	}
	fn_lua_pushnumber(L, 0.0);
	fn_lua_pushnumber(L, 0.0);
	return 2;
}

static int _l_node_set_velocity(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float vx = (float)_vlua_tonumber(L, 2, 0.0);
	float vy = (float)_vlua_tonumber(L, 3, 0.0);
	float vz = (float)_vlua_tonumber(L, 4, 0.0);
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		b3->set_velocity(Vector3(vx, vy, vz));
	} else if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		b2->set_velocity(Vector2(vx, vy));
	}
	return 0;
}

static int _l_node_move_and_slide(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool collided = false;
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		collided = b3->move_and_slide();
	} else if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		collided = b2->move_and_slide();
	}
	fn_lua_pushboolean(L, collided ? 1 : 0);
	return 1;
}

static int _l_node_is_on_floor(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool on_floor = false;
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		on_floor = b3->is_on_floor();
	} else if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		on_floor = b2->is_on_floor();
	}
	fn_lua_pushboolean(L, on_floor ? 1 : 0);
	return 1;
}

static int _l_node_is_on_wall(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool on_wall = false;
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		on_wall = b3->is_on_wall();
	} else if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		on_wall = b2->is_on_wall();
	}
	fn_lua_pushboolean(L, on_wall ? 1 : 0);
	return 1;
}

static int _l_node_apply_force(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float fx = (float)_vlua_tonumber(L, 2, 0.0);
	float fy = (float)_vlua_tonumber(L, 3, 0.0);
	float fz = (float)_vlua_tonumber(L, 4, 0.0);
	if (PhysicsBody3D* b3 = node_as_physics_body_3d(n)) {
		b3->apply_central_force(Vector3(fx, fy, fz));
	} else if (PhysicsBody2D* b2 = node_as_physics_body_2d(n)) {
		b2->apply_central_force(Vector2(fx, fy));
	}
	return 0;
}

// ---------------------------------------------------------------------------
// LuaScripting: Global `print` & `voltaire.*` Module
// ---------------------------------------------------------------------------

static int _l_global_print(LuaStatePtr L)
{
	int nargs = fn_lua_gettop(L);
	String line;
	for (int i = 1; i <= nargs; i++) {
		if (i > 1) {
			line += " ";
		}
		int tp = fn_lua_type(L, i);
		if (tp == VLUA_TNIL) {
			line += "nil";
		} else if (tp == VLUA_TBOOLEAN) {
			line += fn_lua_toboolean(L, i) ? "true" : "false";
		} else if (tp == VLUA_TSTRING || tp == VLUA_TNUMBER) {
			line += _vlua_tostring(L, i);
		} else if (Node* n = _extract_node(L, i)) {
			line += vformat("<%s:%s>", _describe_node_type(n), n->get_name());
		} else {
			_vlua_getglobal(L, "tostring");
			if (fn_lua_type(L, -1) == VLUA_TFUNCTION) {
				fn_lua_pushvalue(L, i);
				if ((fn_lua_pcallk ? fn_lua_pcallk(L, 1, 1, 0, 0, nullptr) : fn_lua_pcall51(L, 1, 1, 0)) == VLUA_OK) {
					line += _vlua_tostring(L, -1, "<value>");
				}
				_vlua_pop(L, 1);
			} else {
				_vlua_pop(L, 1);
				line += "<value>";
			}
		}
	}
	_lua_emit_log("[Lua] " + line);
	return 0;
}

static int _l_voltaire_root(LuaStatePtr L)
{
	_push_node(L, SceneTree::get_root());
	return 1;
}

static int _l_voltaire_get_node(LuaStatePtr L)
{
	Window* root = SceneTree::get_root();
	String path = _vlua_tostring(L, 1);
	if (!root || path.is_empty()) {
		fn_lua_pushnil(L);
		return 1;
	}
	Node* found = root->get_node_or_null(NodePath(path));
	if (!found && !path.contains_char('/')) {
		found = root->find_child(path, true, false);
	}
	_push_node(L, found);
	return 1;
}

static int _l_voltaire_get_nodes_in_group(LuaStatePtr L)
{
	String grp = _vlua_tostring(L, 1);
	Vector<Node*> nodes = grp.is_empty() ? Vector<Node*>() : SceneTree::get_nodes_in_group(grp);
	fn_lua_createtable(L, nodes.size(), 0);
	for (int i = 0; i < nodes.size(); i++) {
		_push_node(L, nodes[i]);
		fn_lua_rawseti(L, -2, (int64_t)(i + 1));
	}
	return 1;
}

static int _l_voltaire_key_down(LuaStatePtr L)
{
	if (!Input::is_initialized() || SceneTree::is_editor_preview()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	Key k = _parse_lua_key(L, 1);
	bool down = (k != Key::NONE) && Input::is_key_pressed(k);
	if (down) {
		s_curr_keys_down.insert((int)k);
	}
	fn_lua_pushboolean(L, down ? 1 : 0);
	return 1;
}

static int _l_voltaire_key_just_pressed(LuaStatePtr L)
{
	if (!Input::is_initialized() || SceneTree::is_editor_preview()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	Key k = _parse_lua_key(L, 1);
	bool down = (k != Key::NONE) && Input::is_key_pressed(k);
	if (down) {
		s_curr_keys_down.insert((int)k);
	}
	bool just = down && !s_prev_keys_down.has((int)k);
	fn_lua_pushboolean(L, just ? 1 : 0);
	return 1;
}

static int _l_voltaire_mouse_pos(LuaStatePtr L)
{
	Point2 mp = Input::is_initialized() ? Input::get_mouse_position() : Point2();
	fn_lua_pushnumber(L, mp.x);
	fn_lua_pushnumber(L, mp.y);
	return 2;
}

static int _l_voltaire_mouse_down(LuaStatePtr L)
{
	if (!Input::is_initialized() || SceneTree::is_editor_preview()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	MouseButton btn = MouseButton::LEFT;
	if (fn_lua_gettop(L) >= 1) {
		if (fn_lua_type(L, 1) == VLUA_TNUMBER) {
			int bi = (int)_vlua_tonumber(L, 1, 1.0);
			if (bi == 2) {
				btn = MouseButton::RIGHT;
			} else if (bi == 3) {
				btn = MouseButton::MIDDLE;
			}
		} else {
			String bs = _vlua_tostring(L, 1).to_lower();
			if (bs == "right") {
				btn = MouseButton::RIGHT;
			} else if (bs == "middle") {
				btn = MouseButton::MIDDLE;
			}
		}
	}
	fn_lua_pushboolean(L, Input::is_mouse_button_pressed(btn) ? 1 : 0);
	return 1;
}

static int _l_voltaire_window_size(LuaStatePtr L)
{
	Size2 sz(1152.0f, 648.0f);
	if (Window* root = SceneTree::get_root()) {
		Size2 vsz = root->get_visible_rect().size;
		if (vsz.x > 0.0f && vsz.y > 0.0f) {
			sz = vsz;
		} else {
			Size2i rsz = root->get_size();
			if (rsz.x > 0 && rsz.y > 0) {
				sz = Size2((float)rsz.x, (float)rsz.y);
			}
		}
	} else if (!SceneTree::is_editor_preview() && DisplayServer::is_initialized()) {
		Size2i dsz = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
		if (dsz.x > 0 && dsz.y > 0) {
			sz = Size2((float)dsz.x, (float)dsz.y);
		}
	}
	fn_lua_pushnumber(L, (double)sz.x);
	fn_lua_pushnumber(L, (double)sz.y);
	return 2;
}

static int _l_voltaire_time(LuaStatePtr L)
{
	fn_lua_pushnumber(L, s_elapsed_time);
	return 1;
}

static int _l_voltaire_is_editor_preview(LuaStatePtr L)
{
	fn_lua_pushboolean(L, SceneTree::is_editor_preview() ? 1 : 0);
	return 1;
}

static int _l_voltaire_set_title(LuaStatePtr L)
{
	if (!SceneTree::is_editor_preview()) {
		if (Window* root = SceneTree::get_root()) {
			root->set_title(_vlua_tostring(L, 1, "Voltaire Prototype"));
		}
	}
	return 0;
}

static int _l_voltaire_set_clear_color(LuaStatePtr L)
{
	Color col(
		(float)_vlua_tonumber(L, 1, 0.08),
		(float)_vlua_tonumber(L, 2, 0.10),
		(float)_vlua_tonumber(L, 3, 0.15),
		(fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, 1.0) : 1.0f);
	Renderer::set_default_clear_color(col);
	return 0;
}

static int _l_voltaire_quit(LuaStatePtr L)
{
	(void)L;
	if (!SceneTree::is_editor_preview()) {
		SceneTree::quit(EXIT_SUCCESS);
	}
	return 0;
}

static int _l_voltaire_setup_environment(LuaStatePtr L)
{
	Window* root = SceneTree::get_root();
	if (!root) {
		fn_lua_pushnil(L);
		return 1;
	}
	Color bg(
		(fn_lua_gettop(L) >= 1) ? (float)_vlua_tonumber(L, 1, 0.07) : 0.07f,
		(fn_lua_gettop(L) >= 2) ? (float)_vlua_tonumber(L, 2, 0.11) : 0.11f,
		(fn_lua_gettop(L) >= 3) ? (float)_vlua_tonumber(L, 3, 0.18) : 0.18f,
		1.0f);
	Color amb(
		(fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, 0.58) : 0.58f,
		(fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 0.68) : 0.68f,
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.84) : 0.84f,
		1.0f);
	float amb_energy = (fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.65) : 0.65f;

	Ref<Environment> env;
	env.instantiate();
	env->set_background(Environment::BG_COLOR);
	env->set_bg_color(bg);
	env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
	env->set_ambient_light_color(amb);
	env->set_ambient_light_energy(amb_energy);

	WorldEnvironment* we = memnew(WorldEnvironment);
	we->set_name("LuaWorldEnvironment");
	we->set_environment(env);
	_attach_spawned_node(we, root);
	_push_node(L, we);
	return 1;
}

static int _l_voltaire_spawn_node2d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Node2D");
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float w = (fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, 0.0) : 0.0f;
	float h = (fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, w) : w;

	Node2D* n = memnew(Node2D);
	n->set_name(name);
	n->set_position(Point2(x, y));
	if (w > 0.0f && h > 0.0f) {
		Color col(
			(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.20) : 0.20f,
			(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.78) : 0.78f,
			(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.96) : 0.96f,
			(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
		n->set_custom_draw_size(Size2(w, h));
		n->set_self_modulate(col);
		n->draw_callback = &_draw_lua_colored_box2d;
	}
	_attach_spawned_node(n, _default_spawn_parent(L, 10));
	if (w > 0.0f && h > 0.0f) {
		n->queue_redraw();
	}
	_push_node(L, n);
	return 1;
}

static int _l_voltaire_spawn_sprite2d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Sprite2D");
	String tex_path = _vlua_tostring(L, 2);
	float x = (float)_vlua_tonumber(L, 3, 0.0);
	float y = (float)_vlua_tonumber(L, 4, 0.0);
	float w = (fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 64.0) : 64.0f;
	float h = (fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, w) : w;

	Ref<ImageTexture> tex;
	if (!tex_path.is_empty()) {
		String resolved = tex_path;
		if (resolved.begins_with("res://") || !FileAccess::exists(resolved)) {
			String gp = ProjectSettings::globalize_path(tex_path);
			if (FileAccess::exists(gp)) {
				resolved = gp;
			}
		}
		if (FileAccess::exists(resolved)) {
			Ref<Image> img;
			img.instantiate();
			if (ImageLoader::load_image(resolved, img) == OK && img.is_valid() && !img->is_empty()) {
				tex = ImageTexture::create_from_image(img);
			}
		}
	}

	if (tex.is_valid()) {
		Sprite2D* sp = memnew(Sprite2D);
		sp->set_name(name);
		sp->set_texture(tex);
		sp->set_position(Point2(x, y));
		if (w > 0.0f && h > 0.0f && tex->get_width() > 0 && tex->get_height() > 0) {
			sp->set_scale(Size2(w / (float)tex->get_width(), h / (float)tex->get_height()));
		}
		_attach_spawned_node(sp, _default_spawn_parent(L, 7));
		_push_node(L, sp);
		return 1;
	}

	Node2D* fallback = memnew(Node2D);
	fallback->set_name(name);
	fallback->set_position(Point2(x, y));
	fallback->set_custom_draw_size(Size2(MAX(8.0f, w), MAX(8.0f, h)));
	fallback->set_self_modulate(Color(0.20f, 0.78f, 0.96f, 1.0f));
	fallback->draw_callback = &_draw_lua_colored_box2d;
	_attach_spawned_node(fallback, _default_spawn_parent(L, 7));
	fallback->queue_redraw();
	_push_node(L, fallback);
	return 1;
}

static int _l_voltaire_spawn_body2d(LuaStatePtr L)
{
	String mode_s = _vlua_tostring(L, 1, "static").to_lower();
	String name = _vlua_tostring(L, 2, "Body2D");
	float x = (float)_vlua_tonumber(L, 3, 0.0);
	float y = (float)_vlua_tonumber(L, 4, 0.0);
	float w = MAX(4.0f, (float)_vlua_tonumber(L, 5, 64.0));
	float h = MAX(4.0f, (float)_vlua_tonumber(L, 6, 64.0));
	Color col(
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.25) : 0.25f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.82) : 0.82f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.56) : 0.56f,
		1.0f);

	PhysicsBody2D::BodyMode bm = PhysicsBody2D::MODE_STATIC;
	if (mode_s == "character" || mode_s == "player") {
		bm = PhysicsBody2D::MODE_CHARACTER;
	} else if (mode_s == "rigid" || mode_s == "dynamic") {
		bm = PhysicsBody2D::MODE_RIGID;
	} else if (mode_s == "animatable" || mode_s == "kinematic") {
		bm = PhysicsBody2D::MODE_ANIMATABLE;
	}

	PhysicsBody2D* b = memnew(PhysicsBody2D(bm));
	b->set_name(name);
	b->set_position(Point2(x, y));

	CollisionShape2D* cs = memnew(CollisionShape2D);
	Ref<Shape2D> sh = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
	sh->set_size(Size2(w, h));
	cs->set_shape(sh);
	b->add_child(cs);

	b->set_custom_draw_size(Size2(w, h));
	b->set_self_modulate(col);
	b->draw_callback = &_draw_lua_colored_box2d;
	_attach_spawned_node(b, _default_spawn_parent(L, 10));
	b->queue_redraw();
	_push_node(L, b);
	return 1;
}

static int _l_voltaire_spawn_node3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Node3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 0.0),
		(float)_vlua_tonumber(L, 4, 0.0));
	Node3D* n = memnew(Node3D);
	n->set_name(name);
	n->set_position(pos);
	_attach_spawned_node(n, _default_spawn_parent(L, 5));
	_push_node(L, n);
	return 1;
}

static PhysicsBody3D::BodyMode _parse_body3d_mode(const String& p_mode, bool& r_is_body)
{
	String m = p_mode.strip_edges().to_lower();
	r_is_body = true;
	if (m == "static") {
		return PhysicsBody3D::MODE_STATIC;
	}
	if (m == "character" || m == "player") {
		return PhysicsBody3D::MODE_CHARACTER;
	}
	if (m == "rigid" || m == "dynamic") {
		return PhysicsBody3D::MODE_RIGID;
	}
	if (m == "animatable" || m == "kinematic") {
		return PhysicsBody3D::MODE_ANIMATABLE;
	}
	r_is_body = false;
	return PhysicsBody3D::MODE_STATIC;
}

static int _l_voltaire_spawn_box3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Box3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 0.0),
		(float)_vlua_tonumber(L, 4, 0.0));
	float sx = (fn_lua_gettop(L) >= 5) ? MAX(0.02f, (float)_vlua_tonumber(L, 5, 1.0)) : 1.0f;
	float sy = (fn_lua_gettop(L) >= 6) ? MAX(0.02f, (float)_vlua_tonumber(L, 6, sx)) : sx;
	float sz = (fn_lua_gettop(L) >= 7) ? MAX(0.02f, (float)_vlua_tonumber(L, 7, sx)) : sx;
	Color col(
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.22) : 0.22f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.78) : 0.78f,
		(fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 0.96) : 0.96f,
		1.0f);

	bool is_body = false;
	PhysicsBody3D::BodyMode bm = PhysicsBody3D::MODE_STATIC;
	if (fn_lua_gettop(L) >= 11 && fn_lua_type(L, 11) == VLUA_TSTRING) {
		bm = _parse_body3d_mode(_vlua_tostring(L, 11), is_body);
	}

	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> box = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	box->set_size(Vector3(sx, sy, sz));
	mi->set_mesh(box);
	_make_or_update_pbr_mat(mi, col, 0.42f, 0.08f, Color(), 1.0f, true);

	if (is_body) {
		PhysicsBody3D* body = memnew(PhysicsBody3D(bm));
		body->set_name(name);
		body->set_position(pos);

		CollisionShape3D* cs = memnew(CollisionShape3D);
		Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_BOX));
		sh->set_size(Vector3(sx, sy, sz));
		cs->set_shape(sh);
		body->add_child(cs);

		mi->set_name("Mesh");
		body->add_child(mi);
		_attach_spawned_node(body, _default_spawn_parent(L, 12));
		_push_node(L, body);
		return 1;
	}

	mi->set_name(name);
	mi->set_position(pos);
	_attach_spawned_node(mi, _default_spawn_parent(L, 12));
	_push_node(L, mi);
	return 1;
}

static int _l_voltaire_spawn_sphere3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Sphere3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 0.0),
		(float)_vlua_tonumber(L, 4, 0.0));
	float rad = (fn_lua_gettop(L) >= 5) ? MAX(0.02f, (float)_vlua_tonumber(L, 5, 0.5)) : 0.5f;
	Color col(
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.96) : 0.96f,
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.72) : 0.72f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.24) : 0.24f,
		1.0f);

	bool is_body = false;
	PhysicsBody3D::BodyMode bm = PhysicsBody3D::MODE_STATIC;
	if (fn_lua_gettop(L) >= 9 && fn_lua_type(L, 9) == VLUA_TSTRING) {
		bm = _parse_body3d_mode(_vlua_tostring(L, 9), is_body);
	}

	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> sph = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	sph->set_radius(rad);
	sph->set_height(rad * 2.0f);
	mi->set_mesh(sph);
	_make_or_update_pbr_mat(mi, col, 0.30f, 0.15f, Color(), 1.0f, true);

	if (is_body) {
		PhysicsBody3D* body = memnew(PhysicsBody3D(bm));
		body->set_name(name);
		body->set_position(pos);

		CollisionShape3D* cs = memnew(CollisionShape3D);
		Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_SPHERE));
		sh->set_radius(rad);
		cs->set_shape(sh);
		body->add_child(cs);

		mi->set_name("Mesh");
		body->add_child(mi);
		_attach_spawned_node(body, _default_spawn_parent(L, 10));
		_push_node(L, body);
		return 1;
	}

	mi->set_name(name);
	mi->set_position(pos);
	_attach_spawned_node(mi, _default_spawn_parent(L, 10));
	_push_node(L, mi);
	return 1;
}

static int _l_voltaire_spawn_light3d(LuaStatePtr L)
{
	String kind_s = _vlua_tostring(L, 1, "directional").to_lower();
	String name = _vlua_tostring(L, 2, "Light3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 3, 8.0),
		(float)_vlua_tonumber(L, 4, 14.0),
		(float)_vlua_tonumber(L, 5, 10.0));
	float energy = (fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 1.35) : 1.35f;
	Color col(
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 1.0) : 1.0f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.97) : 0.97f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.92) : 0.92f,
		1.0f);
	float range = (fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 14.0) : 14.0f;

	RSE::LightType lt_type = RSE::LIGHT_DIRECTIONAL;
	if (kind_s == "omni" || kind_s == "point") {
		lt_type = RSE::LIGHT_OMNI;
	} else if (kind_s == "spot") {
		lt_type = RSE::LIGHT_SPOT;
	}

	Light3D* lt = memnew(Light3D(lt_type));
	lt->set_name(name);
	lt->set_color(col);
	lt->set_param(Light3D::PARAM_ENERGY, energy);
	if (lt_type == RSE::LIGHT_DIRECTIONAL) {
		lt->set_shadow(true);
		_attach_spawned_node(lt, _default_spawn_parent(L, 11));
		if (!pos.is_zero_approx()) {
			lt->look_at_from_position(pos, Vector3(0.0f, 0.0f, 0.0f));
		}
	} else {
		lt->set_param(Light3D::PARAM_RANGE, MAX(0.5f, range));
		lt->set_position(pos);
		_attach_spawned_node(lt, _default_spawn_parent(L, 11));
	}
	_push_node(L, lt);
	return 1;
}

static int _l_voltaire_spawn_camera3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Camera3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 6.0),
		(float)_vlua_tonumber(L, 4, 10.0));
	Vector3 target(
		(fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 0.0) : 0.0f,
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 1.0) : 1.0f,
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.0) : 0.0f);
	float fov = (fn_lua_gettop(L) >= 8) ? CLAMP((float)_vlua_tonumber(L, 8, 66.0), 25.0f, 120.0f) : 66.0f;

	Camera3D* cam = memnew(Camera3D);
	cam->set_name(name);
	cam->set_perspective(fov, 0.1f, 350.0f);
	_attach_spawned_node(cam, _default_spawn_parent(L, 9));
	if (!pos.is_equal_approx(target)) {
		cam->look_at_from_position(pos, target);
	} else {
		cam->set_position(pos);
	}
	if (!SceneTree::is_editor_preview()) {
		cam->make_current();
	}
	_push_node(L, cam);
	return 1;
}

// ---------------------------------------------------------------------------
// LuaScripting: VM Initialization & Package Path Setup
// ---------------------------------------------------------------------------

static void _register_method_entry(LuaStatePtr L, const char* p_name, LuaCFunction p_fn)
{
	_vlua_push_cfunc(L, p_fn);
	fn_lua_setfield(L, -2, p_name);
}

// Per-node `self` instance table __index fallback:
// 1. Check Voltaire.Node method table so `self:translate(...)`, `self:set_color(...)` work directly!
// 2. Fallback to global `_G` so `print(...)`, `voltaire.*`, `math.*` work inside node scripts!
static int _l_node_self_index(LuaStatePtr L)
{
	// arg 1 = self table, arg 2 = key
	fn_lua_getfield(L, s_lua_registry_idx, "Voltaire.NodeMethods");
	if (fn_lua_type(L, -1) == VLUA_TTABLE) {
		size_t klen = 0;
		const char* kstr = fn_lua_tolstring(L, 2, &klen);
		if (kstr) {
			fn_lua_getfield(L, -1, kstr);
			if (fn_lua_type(L, -1) != VLUA_TNIL) {
				return 1;
			}
			_vlua_pop(L, 1);
		}
	}
	_vlua_pop(L, 1);

	size_t klen = 0;
	const char* kstr = fn_lua_tolstring(L, 2, &klen);
	if (kstr) {
		_vlua_getglobal(L, kstr);
		return 1;
	}
	fn_lua_pushnil(L);
	return 1;
}

static void _configure_lua_package_path(LuaStatePtr L, const String& p_project_dir)
{
	if (!L || p_project_dir.is_empty()) {
		return;
	}
	_vlua_getglobal(L, "package");
	if (fn_lua_type(L, -1) == VLUA_TTABLE) {
		fn_lua_getfield(L, -1, "path");
		String cur_path = _vlua_tostring(L, -1);
		_vlua_pop(L, 1);

		String proj = p_project_dir.replace("\\", "/");
		String prefix = proj + "/?.lua;" + proj + "/?/init.lua;" + proj + "/scripts/?.lua;";
		if (!cur_path.begins_with(prefix)) {
			_vlua_push_string(L, prefix + cur_path);
			fn_lua_setfield(L, -2, "path");
		}
	}
	_vlua_pop(L, 1);
}

static bool _ensure_vm(const String& p_project_dir)
{
	if (s_vm) {
		if (!p_project_dir.is_empty()) {
			_configure_lua_package_path(s_vm, p_project_dir);
		}
		return true;
	}
	if (!_ensure_lua_library_loaded()) {
		return false;
	}

	s_vm = fn_luaL_newstate();
	if (!s_vm) {
		_lua_emit_log("[Lua Error] Failed to allocate lua_State.");
		return false;
	}
	fn_luaL_openlibs(s_vm);

	// 1. Register Node method dictionary in registry ("Voltaire.NodeMethods")
	fn_lua_createtable(s_vm, 0, 44);
	_register_method_entry(s_vm, "is_valid", &_l_node_is_valid);
	_register_method_entry(s_vm, "get_name", &_l_node_get_name);
	_register_method_entry(s_vm, "set_name", &_l_node_set_name);
	_register_method_entry(s_vm, "get_type", &_l_node_get_type);
	_register_method_entry(s_vm, "get_parent", &_l_node_get_parent);
	_register_method_entry(s_vm, "get_child_count", &_l_node_get_child_count);
	_register_method_entry(s_vm, "get_child", &_l_node_get_child);
	_register_method_entry(s_vm, "get_children", &_l_node_get_children);
	_register_method_entry(s_vm, "find_child", &_l_node_find_child);
	_register_method_entry(s_vm, "get_node", &_l_node_get_node);
	_register_method_entry(s_vm, "add_child", &_l_node_add_child);
	_register_method_entry(s_vm, "add_to_group", &_l_node_add_to_group);
	_register_method_entry(s_vm, "is_in_group", &_l_node_is_in_group);
	_register_method_entry(s_vm, "attach_script", &_l_node_attach_script);
	_register_method_entry(s_vm, "queue_free", &_l_node_queue_free);
	_register_method_entry(s_vm, "free", &_l_node_queue_free);
	_register_method_entry(s_vm, "get_position", &_l_node_get_position);
	_register_method_entry(s_vm, "set_position", &_l_node_set_position);
	_register_method_entry(s_vm, "get_global_position", &_l_node_get_global_position);
	_register_method_entry(s_vm, "set_global_position", &_l_node_set_global_position);
	_register_method_entry(s_vm, "translate", &_l_node_translate);
	_register_method_entry(s_vm, "get_rotation", &_l_node_get_rotation);
	_register_method_entry(s_vm, "set_rotation", &_l_node_set_rotation);
	_register_method_entry(s_vm, "get_rotation_degrees", &_l_node_get_rotation_degrees);
	_register_method_entry(s_vm, "set_rotation_degrees", &_l_node_set_rotation_degrees);
	_register_method_entry(s_vm, "rotate", &_l_node_rotate);
	_register_method_entry(s_vm, "rotate_x", &_l_node_rotate_x);
	_register_method_entry(s_vm, "rotate_y", &_l_node_rotate_y);
	_register_method_entry(s_vm, "rotate_z", &_l_node_rotate_z);
	_register_method_entry(s_vm, "look_at", &_l_node_look_at);
	_register_method_entry(s_vm, "look_at_from", &_l_node_look_at_from);
	_register_method_entry(s_vm, "get_scale", &_l_node_get_scale);
	_register_method_entry(s_vm, "set_scale", &_l_node_set_scale);
	_register_method_entry(s_vm, "set_visible", &_l_node_set_visible);
	_register_method_entry(s_vm, "is_visible", &_l_node_is_visible);
	_register_method_entry(s_vm, "set_color", &_l_node_set_color);
	_register_method_entry(s_vm, "set_material", &_l_node_set_material);
	_register_method_entry(s_vm, "set_size", &_l_node_set_size);
	_register_method_entry(s_vm, "set_z_index", &_l_node_set_z_index);
	_register_method_entry(s_vm, "queue_redraw", &_l_node_queue_redraw);
	_register_method_entry(s_vm, "draw_rect", &_l_node_draw_rect);
	_register_method_entry(s_vm, "draw_circle", &_l_node_draw_circle);
	_register_method_entry(s_vm, "draw_line", &_l_node_draw_line);
	_register_method_entry(s_vm, "draw_text", &_l_node_draw_text);
	_register_method_entry(s_vm, "get_velocity", &_l_node_get_velocity);
	_register_method_entry(s_vm, "set_velocity", &_l_node_set_velocity);
	_register_method_entry(s_vm, "move_and_slide", &_l_node_move_and_slide);
	_register_method_entry(s_vm, "is_on_floor", &_l_node_is_on_floor);
	_register_method_entry(s_vm, "is_on_wall", &_l_node_is_on_wall);
	_register_method_entry(s_vm, "apply_force", &_l_node_apply_force);

	// Build "Voltaire.Node" userdata metatable with __index = NodeMethods and __tostring
	fn_luaL_newmetatable(s_vm, k_node_metatable);
	_vlua_push_cfunc(s_vm, &_l_node_tostring);
	fn_lua_setfield(s_vm, -2, "__tostring");
	fn_lua_pushvalue(s_vm, -2); // duplicate NodeMethods table
	fn_lua_setfield(s_vm, -2, "__index");
	_vlua_pop(s_vm, 1); // pop metatable

	// Store NodeMethods in registry for per-node `self` metatable lookup
	fn_lua_setfield(s_vm, s_lua_registry_idx, "Voltaire.NodeMethods");

	// Build "Voltaire.NodeSelf" metatable for per-node script instance tables
	fn_luaL_newmetatable(s_vm, "Voltaire.NodeSelf");
	_vlua_push_cfunc(s_vm, &_l_node_self_index);
	fn_lua_setfield(s_vm, -2, "__index");
	_vlua_pop(s_vm, 1);

	// 2. Override global `print` so logs appear directly in Voltaire's Editor OUTPUT console
	_vlua_push_cfunc(s_vm, &_l_global_print);
	_vlua_setglobal(s_vm, "print");

	// 3. Register global `voltaire` API table (and short alias `vltr`)
	fn_lua_createtable(s_vm, 0, 24);
	_register_method_entry(s_vm, "root", &_l_voltaire_root);
	_register_method_entry(s_vm, "get_node", &_l_voltaire_get_node);
	_register_method_entry(s_vm, "get_nodes_in_group", &_l_voltaire_get_nodes_in_group);
	_register_method_entry(s_vm, "key_down", &_l_voltaire_key_down);
	_register_method_entry(s_vm, "is_key_pressed", &_l_voltaire_key_down);
	_register_method_entry(s_vm, "key_just_pressed", &_l_voltaire_key_just_pressed);
	_register_method_entry(s_vm, "mouse_pos", &_l_voltaire_mouse_pos);
	_register_method_entry(s_vm, "mouse_down", &_l_voltaire_mouse_down);
	_register_method_entry(s_vm, "window_size", &_l_voltaire_window_size);
	_register_method_entry(s_vm, "time", &_l_voltaire_time);
	_register_method_entry(s_vm, "is_editor_preview", &_l_voltaire_is_editor_preview);
	_register_method_entry(s_vm, "set_title", &_l_voltaire_set_title);
	_register_method_entry(s_vm, "set_clear_color", &_l_voltaire_set_clear_color);
	_register_method_entry(s_vm, "quit", &_l_voltaire_quit);
	_register_method_entry(s_vm, "setup_environment", &_l_voltaire_setup_environment);
	_register_method_entry(s_vm, "spawn_node2d", &_l_voltaire_spawn_node2d);
	_register_method_entry(s_vm, "spawn_sprite2d", &_l_voltaire_spawn_sprite2d);
	_register_method_entry(s_vm, "spawn_body2d", &_l_voltaire_spawn_body2d);
	_register_method_entry(s_vm, "spawn_node3d", &_l_voltaire_spawn_node3d);
	_register_method_entry(s_vm, "spawn_box3d", &_l_voltaire_spawn_box3d);
	_register_method_entry(s_vm, "spawn_sphere3d", &_l_voltaire_spawn_sphere3d);
	_register_method_entry(s_vm, "spawn_light3d", &_l_voltaire_spawn_light3d);
	_register_method_entry(s_vm, "spawn_camera3d", &_l_voltaire_spawn_camera3d);

	fn_lua_pushvalue(s_vm, -1);
	_vlua_setglobal(s_vm, "vltr");
	_vlua_setglobal(s_vm, "voltaire");

	if (!p_project_dir.is_empty()) {
		_configure_lua_package_path(s_vm, p_project_dir);
	}
	return true;
}

static void _ensure_project_overlay_node(Window* p_root)
{
	if (!p_root || !s_vm) {
		return;
	}
	_vlua_getglobal(s_vm, "draw");
	bool has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
	_vlua_pop(s_vm, 1);
	if (!has_draw) {
		_vlua_getglobal(s_vm, "_draw");
		has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
		_vlua_pop(s_vm, 1);
	}
	if (!has_draw) {
		return;
	}

	Node2D* overlay = node_as_node_2d(_resolve_node_handle(s_overlay_node_handle));
	if (!overlay) {
		overlay = memnew(Node2D);
		overlay->set_name("LuaOverlay2D");
		overlay->set_z_index(25);
		overlay->draw_callback = &_draw_lua_project_overlay;
		s_overlay_node_handle = _register_node_handle(overlay);
		p_root->add_child(overlay);
	}
	overlay->queue_redraw();
}

static bool _call_optional_global_1arg_node(const char* p_fn1, const char* p_fn2, const char* p_fn3, Node* p_arg)
{
	if (!s_vm) {
		return false;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	const char* names[3] = { p_fn1, p_fn2, p_fn3 };
	const char* picked = nullptr;
	for (int i = 0; i < 3; i++) {
		if (!names[i]) {
			continue;
		}
		_vlua_getglobal(s_vm, names[i]);
		if (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION) {
			picked = names[i];
			break;
		}
		_vlua_pop(s_vm, 1);
	}
	if (!picked) {
		fn_lua_settop(s_vm, top0);
		return false;
	}
	_push_node(s_vm, p_arg);
	bool ok = _vlua_pcall_with_msgh(s_vm, 1, 0, msgh_idx, picked);
	fn_lua_settop(s_vm, top0);
	return ok;
}

static void _call_optional_global_dt(const char* p_fn1, const char* p_fn2, double p_delta)
{
	if (!s_vm || !s_project_script_loaded) {
		return;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	const char* picked = p_fn1;
	_vlua_getglobal(s_vm, p_fn1);
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		_vlua_pop(s_vm, 1);
		_vlua_getglobal(s_vm, p_fn2);
		picked = p_fn2;
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	fn_lua_pushnumber(s_vm, p_delta);
	_vlua_pcall_with_msgh(s_vm, 1, 0, msgh_idx, picked);
	fn_lua_settop(s_vm, top0);
}

// ---------------------------------------------------------------------------
// LuaScripting: Public LuaScripting Lifecycle API
// ---------------------------------------------------------------------------

bool is_available()
{
	return _ensure_lua_library_loaded();
}

String get_loaded_library_name()
{
	_ensure_lua_library_loaded();
	return s_lua_lib_name;
}

bool project_has_entry_script(const String& p_project_dir, String* r_script_path)
{
	if (p_project_dir.is_empty()) {
		return false;
	}
	// Check if project.vltr specifies a .lua main scene/script
	if (ProjectSettings::is_project_loaded()) {
		String cfg = String::utf8(ProjectSettings::get_project().config.main_scene).strip_edges();
		if (cfg.to_lower().ends_with(".lua")) {
			String rel = cfg.begins_with("res://") ? cfg.substr(6) : cfg;
			String full = p_project_dir.path_join(rel);
			if (FileAccess::exists(full)) {
				if (r_script_path) {
					*r_script_path = full;
				}
				return true;
			}
		}
	}

	static const char* const k_candidates[] = {
		"game.lua", "main.lua", "scripts/game.lua", "scripts/main.lua"
	};
	for (size_t i = 0; i < sizeof(k_candidates) / sizeof(k_candidates[0]); i++) {
		String full = p_project_dir.path_join(k_candidates[i]);
		if (FileAccess::exists(full)) {
			if (r_script_path) {
				*r_script_path = full;
			}
			return true;
		}
	}
	return false;
}

static void _clear_previous_project_spawns()
{
	for (uint32_t i = 0; i < s_project_spawned_handles.size(); i++) {
		Node* n = _resolve_node_handle(s_project_spawned_handles[i]);
		if (n && !node_as_window(n)) {
			if (n->get_parent()) {
				n->get_parent()->remove_child(n);
			}
			memdelete(n);
		}
	}
	s_project_spawned_handles.clear();

	if (Node* ov = _resolve_node_handle(s_overlay_node_handle)) {
		if (ov->get_parent()) {
			ov->get_parent()->remove_child(ov);
		}
		memdelete(ov);
	}
	s_overlay_node_handle = 0;
}

static bool _load_and_run_chunk(const String& p_path, const String& p_source)
{
	if (!s_vm) {
		return false;
	}
	CharString src_utf8 = p_source.utf8();
	String chunk_label = "@" + p_path.get_file();
	CharString label_utf8 = chunk_label.utf8();

	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	if (_vlua_loadbuffer(s_vm, src_utf8.get_data(), (size_t)src_utf8.length(), label_utf8.get_data()) != VLUA_OK) {
		String err = _vlua_tostring(s_vm, -1, "Syntax error");
		fn_lua_settop(s_vm, top0);
		_lua_emit_log("[Lua Syntax Error] (" + p_path.get_file() + "): " + err);
		return false;
	}
	bool ok = _vlua_pcall_with_msgh(s_vm, 0, 0, msgh_idx, p_path.get_file().utf8().get_data());
	fn_lua_settop(s_vm, top0);
	return ok;
}

bool start_project(const String& p_project_dir, Window* p_root, bool p_is_preview)
{
	(void)p_is_preview;
	String entry_path;
	if (!p_root || !project_has_entry_script(p_project_dir, &entry_path)) {
		return false;
	}
	Error err = OK;
	String src = FileAccess::get_file_as_string(entry_path, &err);
	if (err != OK) {
		_lua_emit_log("[Lua Error] Could not read " + entry_path);
		return false;
	}

	// Start with a clean project script state while keeping any already-attached per-node scripts intact
	_clear_previous_project_spawns();
	s_project_script_loaded = false;
	s_active_project_dir = p_project_dir;
	s_active_entry_script = entry_path;
	s_elapsed_time = 0.0;

	if (!_ensure_vm(p_project_dir)) {
		return false;
	}

	// Clear previous global callbacks before evaluating entry script
	static const char* const k_lifecycle_fns[] = {
		"init", "ready", "_ready", "process", "_process",
		"physics_process", "_physics_process", "draw", "_draw", "on_reload"
	};
	for (size_t i = 0; i < sizeof(k_lifecycle_fns) / sizeof(k_lifecycle_fns[0]); i++) {
		fn_lua_pushnil(s_vm);
		_vlua_setglobal(s_vm, k_lifecycle_fns[i]);
	}

	s_project_script_loaded = true;
	if (!_load_and_run_chunk(entry_path, src)) {
		s_project_script_loaded = false;
		return false;
	}

	_call_optional_global_1arg_node("init", "ready", "_ready", p_root);
	_ensure_project_overlay_node(p_root);
	return true;
}

static bool _compile_node_instance_methods(uint64_t p_handle, const String& p_label, const String& p_source);
static void _call_node_instance_method(uint64_t p_handle, const char* p_fn1, const char* p_fn2, bool p_has_dt, double p_dt);

bool reload_project(const String& p_project_dir, Window* p_root, bool p_is_preview)
{
	bool reloaded_any = false;

	// 1. Hot-reload any active per-node .lua scripts from disk in-place (preserving `self` fields!)
	LocalVector<uint64_t> active_handles;
	for (const KeyValue<uint64_t, NodeInstanceEntry>& E : s_node_instances) {
		active_handles.push_back(E.key);
	}
	for (uint32_t i = 0; i < active_handles.size(); i++) {
		uint64_t h = active_handles[i];
		Node* n = _resolve_node_handle(h);
		NodeInstanceEntry* entry = s_node_instances.getptr(h);
		if (!n || !entry || entry->second.second.is_empty()) {
			continue;
		}
		String spath = entry->second.second;
		Error err = OK;
		String src = FileAccess::get_file_as_string(spath, &err);
		if (err != OK) {
			src = FileAccess::get_file_as_string(ProjectSettings::globalize_path(spath), &err);
		}
		if (err == OK && !src.is_empty()) {
			n->set_script_source(src);
			if (_compile_node_instance_methods(h, spath, src)) {
				_call_node_instance_method(h, "on_reload", nullptr, false, 0.0);
				reloaded_any = true;
			}
		}
	}

	// 2. Hot-reload project entry script (game.lua / main.lua)
	String entry_path;
	if (p_root && project_has_entry_script(p_project_dir, &entry_path)) {
		if (!s_vm || !s_project_script_loaded || p_is_preview) {
			return start_project(p_project_dir, p_root, p_is_preview) || reloaded_any;
		}
		Error err = OK;
		String src = FileAccess::get_file_as_string(entry_path, &err);
		if (err != OK) {
			return reloaded_any;
		}

		// Re-run chunk in active VM; if script defines `on_reload(root)`, keep live scene & state;
		// otherwise rebuild spawned nodes cleanly via `init(root)`!
		if (!_load_and_run_chunk(entry_path, src)) {
			return reloaded_any;
		}
		_vlua_getglobal(s_vm, "on_reload");
		bool has_on_reload = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
		_vlua_pop(s_vm, 1);

		if (has_on_reload) {
			_call_optional_global_1arg_node("on_reload", nullptr, nullptr, p_root);
			_ensure_project_overlay_node(p_root);
		} else {
			_clear_previous_project_spawns();
			_call_optional_global_1arg_node("init", "ready", "_ready", p_root);
			_ensure_project_overlay_node(p_root);
		}
		reloaded_any = true;
	}

	return reloaded_any;
}

void process_tick(double p_delta)
{
	if (!s_vm) {
		return;
	}
	s_elapsed_time += p_delta;
	if (s_project_script_loaded) {
		_call_optional_global_dt("process", "_process", p_delta);
		if (Node2D* ov = node_as_node_2d(_resolve_node_handle(s_overlay_node_handle))) {
			ov->queue_redraw();
		}
	}
	s_prev_keys_down = s_curr_keys_down;
	s_curr_keys_down.clear();
}

void physics_tick(double p_delta)
{
	if (!s_vm || !s_project_script_loaded) {
		return;
	}
	_call_optional_global_dt("physics_process", "_physics_process", p_delta);
}

void stop_all()
{
	s_project_script_loaded = false;
	s_active_project_dir = String();
	s_active_entry_script = String();
	s_elapsed_time = 0.0;
	s_project_spawned_handles.clear();
	s_overlay_node_handle = 0;
	s_node_instances.clear();
	s_ptr_to_handle.clear();
	s_handle_to_ptr.clear();
	s_prev_keys_down.clear();
	s_curr_keys_down.clear();

	if (s_vm) {
		fn_lua_close(s_vm);
		s_vm = nullptr;
	}
}

// ---------------------------------------------------------------------------
// LuaScripting: Per-Node `.lua` Script Support
// ---------------------------------------------------------------------------

bool is_lua_node_script(const String& p_script_path, const String& p_script_source)
{
	if (p_script_path.to_lower().ends_with(".lua")) {
		return true;
	}
	String trimmed = p_script_source.strip_edges();
	if (trimmed.begins_with("--")) {
		return true;
	}
	if (trimmed.contains("function ") && trimmed.contains("end")) {
		return true;
	}
	return false;
}

static bool _compile_node_instance_methods(uint64_t p_handle, const String& p_label, const String& p_source)
{
	if (!s_vm) {
		return false;
	}
	Node* node = _resolve_node_handle(p_handle);
	NodeInstanceEntry* entry = s_node_instances.getptr(p_handle);
	if (!node || !entry) {
		return false;
	}

	// Wrap the node script inside `return function(_ENV) ... end` (Lua 5.2+) or `setfenv` compatible
	// loader? Even simpler and 100% unified across Lua 5.1/LuaJIT AND Lua 5.2/5.3/5.4:
	// Support BOTH styles in node scripts:
	//   Style A: `local M = {} function M:ready() ... end return M`
	//   Style B: `function ready(self) ... end function process(self, dt) ... end`
	// By snapshotting the 6 lifecycle names around chunk execution, copying any newly defined
	// lifecycle functions or returned module table methods onto the node's isolated `self` table!
	const int top0 = fn_lua_gettop(s_vm);
	static const char* const k_node_fns[] = {
		"ready", "_ready", "process", "_process",
		"physics_process", "_physics_process", "draw", "_draw", "on_reload"
	};
	constexpr int k_fn_count = (int)(sizeof(k_node_fns) / sizeof(k_node_fns[0]));
	int saved_refs[k_fn_count];
	for (int i = 0; i < k_fn_count; i++) {
		_vlua_getglobal(s_vm, k_node_fns[i]);
		saved_refs[i] = fn_luaL_ref(s_vm, s_lua_registry_idx);
		fn_lua_pushnil(s_vm);
		_vlua_setglobal(s_vm, k_node_fns[i]);
	}

	CharString src_utf8 = p_source.utf8();
	String chunk_name = "@" + (p_label.is_empty() ? node->get_name() : p_label.get_file());
	CharString name_utf8 = chunk_name.utf8();

	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	bool ok = true;
	if (_vlua_loadbuffer(s_vm, src_utf8.get_data(), (size_t)src_utf8.length(), name_utf8.get_data()) != VLUA_OK) {
		String err = _vlua_tostring(s_vm, -1, "Syntax error");
		_lua_emit_log("[Lua Syntax Error] (" + chunk_name.substr(1) + "): " + err);
		ok = false;
	} else {
		int rc = fn_lua_pcallk ? fn_lua_pcallk(s_vm, 0, 1, msgh_idx, 0, nullptr)
							   : fn_lua_pcall51(s_vm, 0, 1, msgh_idx);
		if (rc != VLUA_OK) {
			String err = _vlua_tostring(s_vm, -1, "Runtime error");
			_lua_emit_log("[Lua Error] (" + chunk_name.substr(1) + "): " + err);
			ok = false;
		}
	}

	if (ok) {
		const int ret_idx = fn_lua_gettop(s_vm);
		const bool returned_table = (fn_lua_type(s_vm, ret_idx) == VLUA_TTABLE);

		fn_lua_rawgeti(s_vm, s_lua_registry_idx, entry->first);
		const int self_idx = fn_lua_gettop(s_vm);

		for (int i = 0; i < k_fn_count; i++) {
			bool copied = false;
			if (returned_table) {
				fn_lua_getfield(s_vm, ret_idx, k_node_fns[i]);
				if (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION) {
					fn_lua_setfield(s_vm, self_idx, k_node_fns[i]);
					copied = true;
				} else {
					_vlua_pop(s_vm, 1);
				}
			}
			if (!copied) {
				_vlua_getglobal(s_vm, k_node_fns[i]);
				if (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION) {
					fn_lua_setfield(s_vm, self_idx, k_node_fns[i]);
				} else {
					_vlua_pop(s_vm, 1);
				}
			}
		}

		// Hook CanvasItem draw_callback if node script defines draw / _draw
		if (CanvasItem* ci = node_as_canvas_item(node)) {
			fn_lua_getfield(s_vm, self_idx, "draw");
			bool has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
			_vlua_pop(s_vm, 1);
			if (!has_draw) {
				fn_lua_getfield(s_vm, self_idx, "_draw");
				has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
				_vlua_pop(s_vm, 1);
			}
			if (has_draw) {
				ci->draw_callback = &_draw_lua_node_instance;
				ci->queue_redraw();
			}
		}
	}

	// Restore previous globals so project-level game.lua globals are never clobbered!
	for (int i = 0; i < k_fn_count; i++) {
		fn_lua_rawgeti(s_vm, s_lua_registry_idx, saved_refs[i]);
		_vlua_setglobal(s_vm, k_node_fns[i]);
		fn_luaL_unref(s_vm, s_lua_registry_idx, saved_refs[i]);
	}

	fn_lua_settop(s_vm, top0);
	return ok;
}

static bool _ensure_node_instance(Node* p_node)
{
	if (!p_node) {
		return false;
	}
	uint64_t h = _register_node_handle(p_node);
	if (s_node_instances.has(h)) {
		return true;
	}
	String proj_dir = s_active_project_dir.is_empty() ? ProjectSettings::get_resource_path() : s_active_project_dir;
	if (!_ensure_vm(proj_dir)) {
		return false;
	}

	const int top0 = fn_lua_gettop(s_vm);
	fn_lua_createtable(s_vm, 0, 8);
	_push_node(s_vm, p_node);
	fn_lua_pushvalue(s_vm, -1);
	fn_lua_setfield(s_vm, -3, "node");
	fn_lua_setfield(s_vm, -2, "__node_ud");
	fn_lua_getfield(s_vm, s_lua_registry_idx, "Voltaire.NodeSelf");
	fn_lua_setmetatable(s_vm, -2);

	int ref_id = fn_luaL_ref(s_vm, s_lua_registry_idx);
	fn_lua_settop(s_vm, top0);

	s_node_instances[h] = NodeInstanceEntry(ref_id, Pair<bool, String>(false, p_node->get_script_path()));
	return _compile_node_instance_methods(h, p_node->get_script_path(), p_node->get_script_source());
}

static void _call_node_instance_method(uint64_t p_handle, const char* p_fn1, const char* p_fn2, bool p_has_dt, double p_dt)
{
	if (!s_vm) {
		return;
	}
	NodeInstanceEntry* entry = s_node_instances.getptr(p_handle);
	if (!entry) {
		return;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	fn_lua_rawgeti(s_vm, s_lua_registry_idx, entry->first);
	if (fn_lua_type(s_vm, -1) != VLUA_TTABLE) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	const int self_idx = fn_lua_gettop(s_vm);
	const char* picked = p_fn1;
	fn_lua_getfield(s_vm, self_idx, p_fn1);
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION && p_fn2) {
		_vlua_pop(s_vm, 1);
		fn_lua_getfield(s_vm, self_idx, p_fn2);
		picked = p_fn2;
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}

	fn_lua_pushvalue(s_vm, self_idx);
	int nargs = 1;
	if (p_has_dt) {
		fn_lua_pushnumber(s_vm, p_dt);
		nargs = 2;
	}
	int rc = fn_lua_pcallk ? fn_lua_pcallk(s_vm, nargs, 0, msgh_idx, 0, nullptr)
						   : fn_lua_pcall51(s_vm, nargs, 0, msgh_idx);
	if (rc != VLUA_OK) {
		String err = _vlua_tostring(s_vm, -1, "Runtime error");
		_lua_emit_log(String("[Lua Error] (") + String::utf8(picked) + "): " + err);
	}
	fn_lua_settop(s_vm, top0);
}

void notify_node(Node* p_node, int p_what, double p_delta)
{
	if (!p_node) {
		return;
	}
	if (p_what == Node::NOTIFICATION_EXIT_TREE) {
		if (const uint64_t* hp = s_ptr_to_handle.getptr(p_node)) {
			if (NodeInstanceEntry* entry = s_node_instances.getptr(*hp)) {
				if (s_vm && entry->first >= 0) {
					fn_luaL_unref(s_vm, s_lua_registry_idx, entry->first);
				}
				s_node_instances.erase(*hp);
			}
		}
		return;
	}

	if (!_ensure_node_instance(p_node)) {
		return;
	}
	const uint64_t* hp = s_ptr_to_handle.getptr(p_node);
	if (!hp) {
		return;
	}
	NodeInstanceEntry* entry = s_node_instances.getptr(*hp);
	if (!entry) {
		return;
	}

	if (!entry->second.first) {
		entry->second.first = true;
		_call_node_instance_method(*hp, "ready", "_ready", false, 0.0);
	}

	if (SceneTree::is_editor_preview()) {
		return;
	}

	if (p_what == Node::NOTIFICATION_PROCESS) {
		_call_node_instance_method(*hp, "process", "_process", true, p_delta);
		if (CanvasItem* ci = node_as_canvas_item(p_node)) {
			if (ci->draw_callback == &_draw_lua_node_instance) {
				ci->queue_redraw();
			}
		}
	} else if (p_what == Node::NOTIFICATION_PHYSICS_PROCESS) {
		_call_node_instance_method(*hp, "physics_process", "_physics_process", true, p_delta);
	}
}

void on_node_destroyed(Node* p_node)
{
	if (!p_node) {
		return;
	}
	uint64_t* hp = s_ptr_to_handle.getptr(p_node);
	if (!hp) {
		return;
	}
	uint64_t h = *hp;
	if (NodeInstanceEntry* entry = s_node_instances.getptr(h)) {
		if (s_vm && entry->first >= 0) {
			fn_luaL_unref(s_vm, s_lua_registry_idx, entry->first);
		}
		s_node_instances.erase(h);
	}
	if (s_overlay_node_handle == h) {
		s_overlay_node_handle = 0;
	}
	s_handle_to_ptr.erase(h);
	s_ptr_to_handle.erase(p_node);
}

#else // Production Release builds (no TOOLS_ENABLED / DEBUG_ENABLED) or Web

bool is_available() { return false; }
String get_loaded_library_name() { return String(); }
bool project_has_entry_script(const String&, String*) { return false; }
bool start_project(const String&, Window*, bool) { return false; }
bool reload_project(const String&, Window*, bool) { return false; }
void process_tick(double) {}
void physics_tick(double) {}
void stop_all() {}
bool is_lua_node_script(const String&, const String&) { return false; }
void notify_node(Node*, int, double) {}
void on_node_destroyed(Node*) {}

#endif

} // namespace LuaScripting

// ---------------------------------------------------------------------------
// VoltaireCApi
// ---------------------------------------------------------------------------


namespace VoltaireCApi
{
// Per-node 2D immediate draw callback registration for the C99 ABI.
struct DrawCbEntry
{
	VltrDraw2DFn draw_fn = nullptr;
	void* user_data = nullptr;
};

// Per-node keyboard and mouse event callback registration for the C99 ABI.
struct InputCbEntry
{
	VltrKeyEventFn key_fn = nullptr;
	VltrMouseButtonEventFn mouse_button_fn = nullptr;
	VltrMouseMotionEventFn mouse_motion_fn = nullptr;
	void* user_data = nullptr;
};

// Per-node hardware-instanced MultiMesh3D state and reusable upload buffer.
struct MultiMesh3DEntry
{
	MultiMeshInstance3D* mmi = nullptr;
	Ref<MultiMesh> multimesh;
	Vector<float> upload_buffer;
	int32_t max_instances = 0;
	int32_t stride = 12;
};

static uint64_t s_next_node_handle = 1;
static uint64_t s_next_res_handle = 1;
static HashMap<Node*, uint64_t> s_ptr_to_handle;
static HashMap<uint64_t, Node*> s_handle_to_ptr;
static HashMap<uint64_t, Ref<Resource>> s_resources;
static HashMap<uint64_t, DrawCbEntry> s_draw_callbacks;
static HashMap<uint64_t, InputCbEntry> s_input_callbacks;
static HashMap<uint64_t, MultiMesh3DEntry> s_multimesh_entries;

uint64_t register_node(Node* p_node)
{
	if (!p_node) {
		return VLTR_NULL_NODE;
	}
	if (const uint64_t* existing = s_ptr_to_handle.getptr(p_node)) {
		return *existing;
	}
	uint64_t h = s_next_node_handle++;
	s_ptr_to_handle[p_node] = h;
	s_handle_to_ptr[h] = p_node;
	return h;
}

Node* resolve_node(VltrNode p_handle)
{
	if (p_handle == 0) {
		return nullptr;
	}
	Node** pp = s_handle_to_ptr.getptr(p_handle);
	return pp ? *pp : nullptr;
}

static VltrResource register_resource(const Ref<Resource>& p_res)
{
	if (p_res.is_null()) {
		return VLTR_NULL_RES;
	}
	uint64_t h = s_next_res_handle++;
	s_resources[h] = p_res;
	return h;
}

static Ref<Resource> resolve_resource(VltrResource p_handle)
{
	if (p_handle == 0) {
		return Ref<Resource>();
	}
	const Ref<Resource>* rp = s_resources.getptr(p_handle);
	return rp ? *rp : Ref<Resource>();
}

static Node* resolve_parent_or_root(VltrNode p_parent)
{
	if (p_parent != 0) {
		if (Node* pn = resolve_node(p_parent)) {
			return pn;
		}
	}
	return SceneTree::get_root();
}

static void attach_to_parent(Node* p_child, VltrNode p_parent, const char* p_name)
{
	if (!p_child) {
		return;
	}
	if (p_name && p_name[0] != '\0') {
		p_child->set_name(String::utf8(p_name));
	}
	if (Node* parent = resolve_parent_or_root(p_parent)) {
		parent->add_child(p_child);
	}
}

static void _c_canvas_draw_thunk(CanvasItem* p_item)
{
	if (!p_item) {
		return;
	}
	const uint64_t* hp = s_ptr_to_handle.getptr(p_item);
	if (!hp) {
		return;
	}
	const DrawCbEntry* cb = s_draw_callbacks.getptr(*hp);
	if (cb && cb->draw_fn) {
		cb->draw_fn(*hp, cb->user_data);
	}
}

static void _c_node_input_thunk(Node* p_node, const InputEvent& p_ev, void* p_ud)
{
	(void)p_ud;
	if (!p_node) {
		return;
	}
	const uint64_t* hp = s_ptr_to_handle.getptr(p_node);
	if (!hp) {
		return;
	}
	const InputCbEntry* cb = s_input_callbacks.getptr(*hp);
	if (!cb) {
		return;
	}
	void* user_data = cb->user_data;
	if (p_ev.type == InputEventType::KEY) {
		if (VltrKeyEventFn kfn = cb->key_fn) {
			int32_t kc = static_cast<int32_t>(
				(p_ev.key.keycode != Key::NONE) ? p_ev.key.keycode : p_ev.key.physical_keycode);
			kfn(kc, p_ev.pressed, p_ev.key.echo, user_data);
		}
	} else if (p_ev.type == InputEventType::MOUSE_BUTTON) {
		if (VltrMouseButtonEventFn bfn = cb->mouse_button_fn) {
			bfn(static_cast<int32_t>(p_ev.mouse_button.button_index), p_ev.pressed,
				p_ev.mouse_button.position.x, p_ev.mouse_button.position.y, user_data);
		}
	} else if (p_ev.type == InputEventType::MOUSE_MOTION) {
		if (VltrMouseMotionEventFn mfn = cb->mouse_motion_fn) {
			mfn(p_ev.mouse_motion.position.x, p_ev.mouse_motion.position.y,
				p_ev.mouse_motion.relative.x, p_ev.mouse_motion.relative.y, user_data);
		}
	}
}

void on_node_destroyed(Node* p_node)
{
	if (!p_node) {
		return;
	}
	if (uint64_t* hp = s_ptr_to_handle.getptr(p_node)) {
		uint64_t h = *hp;
		s_draw_callbacks.erase(h);
		s_input_callbacks.erase(h);
		s_multimesh_entries.erase(h);
		s_handle_to_ptr.erase(h);
		s_ptr_to_handle.erase(p_node);
	}
}

void reset_session()
{
	s_draw_callbacks.clear();
	s_input_callbacks.clear();
	s_multimesh_entries.clear();
	s_resources.clear();
	s_handle_to_ptr.clear();
	s_ptr_to_handle.clear();
}
} // namespace VoltaireCApi

extern "C" {

// ---------------------------------------------------------------------------
// VoltaireCApi: Core, Window & Input
// ---------------------------------------------------------------------------

VLTR_API uint32_t vltr_abi_version(void)
{
	return VLTR_ABI_VERSION;
}

VLTR_API void vltr_log(const char* utf8_msg)
{
	if (utf8_msg) {
		__print_line(String::utf8(utf8_msg));
	}
}

VLTR_API void vltr_log_error(const char* utf8_msg)
{
	if (utf8_msg) {
		ERR_PRINT(String::utf8(utf8_msg));
	}
}

VLTR_API double vltr_time_seconds(void)
{
	return static_cast<double>(OS::get_ticks_usec()) * 1e-6;
}

VLTR_API uint64_t vltr_time_usec(void)
{
	return OS::get_ticks_usec();
}

VLTR_API bool vltr_is_editor_preview(void)
{
	return SceneTree::is_editor_preview();
}

VLTR_API void vltr_quit(void)
{
	SceneTree::quit();
}

VLTR_API VltrNode vltr_root(void)
{
	return VoltaireCApi::register_node(SceneTree::get_root());
}

VLTR_API void vltr_window_set_title(const char* utf8_title)
{
	if (!utf8_title) {
		return;
	}
	if (Window* root = SceneTree::get_root()) {
		root->set_title(String::utf8(utf8_title));
	}
}

VLTR_API void vltr_window_get_size(float* r_width, float* r_height)
{
	Size2 sz(1152.0f, 648.0f);
	if (Window* root = SceneTree::get_root()) {
		Size2 vsz = root->get_visible_rect().size;
		if (vsz.x > 0.0f && vsz.y > 0.0f) {
			sz = vsz;
		} else {
			Size2i rsz = root->get_size();
			if (rsz.x > 0 && rsz.y > 0) {
				sz = Size2((float)rsz.x, (float)rsz.y);
			}
		}
	}
	if (r_width) {
		*r_width = sz.x;
	}
	if (r_height) {
		*r_height = sz.y;
	}
}

VLTR_API void vltr_viewport_set_msaa_3d(int32_t samples)
{
	if (Window* root = SceneTree::get_root()) {
		Viewport::MSAA mode = Viewport::MSAA_DISABLED;
		if (samples >= 8) {
			mode = Viewport::MSAA_8X;
		} else if (samples >= 4) {
			mode = Viewport::MSAA_4X;
		} else if (samples >= 2) {
			mode = Viewport::MSAA_2X;
		}
		root->set_msaa_3d(mode);
	}
}

VLTR_API bool vltr_key_down(int32_t keycode)
{
	if (!Input::is_initialized() || keycode <= 0) {
		return false;
	}
	if (keycode >= 'a' && keycode <= 'z') {
		keycode -= 32;
	}
	return Input::is_key_pressed(static_cast<Key>(keycode));
}

VLTR_API bool vltr_mouse_down(int32_t button)
{
	if (!Input::is_initialized() || button <= 0) {
		return false;
	}
	return (static_cast<int>(Input::get_mouse_button_mask()) & (1 << (button - 1))) != 0;
}

VLTR_API void vltr_mouse_position(float* r_x, float* r_y)
{
	Point2 mp;
	if (Window* root = SceneTree::get_root()) {
		mp = root->get_mouse_position();
	}
	if (r_x) {
		*r_x = mp.x;
	}
	if (r_y) {
		*r_y = mp.y;
	}
}

VLTR_API void vltr_node_set_key_callback(VltrNode node, VltrKeyEventFn fn, void* user_data)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n) {
		return;
	}
	VoltaireCApi::InputCbEntry entry;
	if (const VoltaireCApi::InputCbEntry* prev = VoltaireCApi::s_input_callbacks.getptr(node)) {
		entry = *prev;
	}
	entry.key_fn = fn;
	entry.user_data = user_data;
	VoltaireCApi::s_input_callbacks[node] = entry;
	n->set_input_callback(&VoltaireCApi::_c_node_input_thunk, nullptr);
}

VLTR_API void vltr_node_set_mouse_callbacks(
	VltrNode node, VltrMouseButtonEventFn button_fn, VltrMouseMotionEventFn motion_fn, void* user_data)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n) {
		return;
	}
	VoltaireCApi::InputCbEntry entry;
	if (const VoltaireCApi::InputCbEntry* prev = VoltaireCApi::s_input_callbacks.getptr(node)) {
		entry = *prev;
	}
	entry.mouse_button_fn = button_fn;
	entry.mouse_motion_fn = motion_fn;
	entry.user_data = user_data;
	VoltaireCApi::s_input_callbacks[node] = entry;
	n->set_input_callback(&VoltaireCApi::_c_node_input_thunk, nullptr);
}

// ---------------------------------------------------------------------------
// VoltaireCApi: Scene Tree & Generic Node Operations
// ---------------------------------------------------------------------------

VLTR_API bool vltr_node_is_valid(VltrNode node)
{
	return VoltaireCApi::resolve_node(node) != nullptr;
}

VLTR_API VltrNode vltr_node_create(const char* name, VltrNode parent)
{
	Node* n = memnew(Node);
	VoltaireCApi::attach_to_parent(n, parent, name);
	return VoltaireCApi::register_node(n);
}

VLTR_API VltrNode vltr_node_find(VltrNode from_or_zero, const char* path)
{
	if (!path || path[0] == '\0') {
		return VLTR_NULL_NODE;
	}
	Node* base = (from_or_zero != 0) ? VoltaireCApi::resolve_node(from_or_zero) : SceneTree::get_root();
	if (!base) {
		return VLTR_NULL_NODE;
	}
	Node* found = base->get_node_or_null(NodePath(String::utf8(path)));
	return VoltaireCApi::register_node(found);
}

VLTR_API VltrNode vltr_node_get_parent(VltrNode node)
{
	Node* n = VoltaireCApi::resolve_node(node);
	return n ? VoltaireCApi::register_node(n->get_parent()) : VLTR_NULL_NODE;
}

VLTR_API int32_t vltr_node_get_child_count(VltrNode node)
{
	Node* n = VoltaireCApi::resolve_node(node);
	return n ? static_cast<int32_t>(n->get_child_count(false)) : 0;
}

VLTR_API VltrNode vltr_node_get_child(VltrNode node, int32_t index)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n || index < 0 || index >= n->get_child_count(false)) {
		return VLTR_NULL_NODE;
	}
	return VoltaireCApi::register_node(n->get_child(index, false));
}

VLTR_API void vltr_node_add_child(VltrNode parent, VltrNode child)
{
	Node* p = VoltaireCApi::resolve_node(parent);
	Node* c = VoltaireCApi::resolve_node(child);
	if (!p || !c || p == c) {
		return;
	}
	if (c->get_parent()) {
		c->reparent(p, false);
	} else {
		p->add_child(c);
	}
}

VLTR_API void vltr_node_set_name(VltrNode node, const char* name)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (n && name) {
		n->set_name(String::utf8(name));
	}
}

VLTR_API int32_t vltr_node_get_name(VltrNode node, char* out_buf, int32_t buf_cap)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n) {
		if (out_buf && buf_cap > 0) {
			out_buf[0] = '\0';
		}
		return 0;
	}
	CharString utf8 = String(n->get_name()).utf8();
	int32_t len = static_cast<int32_t>(utf8.length());
	if (out_buf && buf_cap > 0) {
		int32_t copy_n = MIN(len, buf_cap - 1);
		if (copy_n > 0) {
			memcpy(out_buf, utf8.get_data(), (size_t)copy_n);
		}
		out_buf[copy_n] = '\0';
	}
	return len;
}

VLTR_API void vltr_node_set_visible(VltrNode node, bool visible)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n) {
		return;
	}
	if (Node3D* n3 = node_as_node_3d(n)) {
		n3->set_visible(visible);
	} else if (CanvasItem* ci = node_as_canvas_item(n)) {
		ci->set_visible(visible);
	}
}

VLTR_API bool vltr_node_is_visible(VltrNode node)
{
	Node* n = VoltaireCApi::resolve_node(node);
	if (!n) {
		return false;
	}
	if (Node3D* n3 = node_as_node_3d(n)) {
		return n3->is_visible();
	}
	if (CanvasItem* ci = node_as_canvas_item(n)) {
		return ci->is_visible();
	}
	return true;
}

VLTR_API void vltr_node_destroy(VltrNode node)
{
	if (Node* n = VoltaireCApi::resolve_node(node)) {
		if (n != SceneTree::get_root()) {
			n->queue_free();
		}
	}
}

// ---------------------------------------------------------------------------
// VoltaireCApi: 2D Nodes, Immediate Canvas Drawing, Sprites & 2D Physics
// ---------------------------------------------------------------------------

VLTR_API VltrNode vltr_node2d_create(const char* name, VltrNode parent)
{
	Node2D* n = memnew(Node2D);
	VoltaireCApi::attach_to_parent(n, parent, name);
	return VoltaireCApi::register_node(n);
}

VLTR_API void vltr_node2d_set_position(VltrNode node, float x, float y)
{
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		n->set_position(Point2(x, y));
	}
}

VLTR_API void vltr_node2d_get_position(VltrNode node, float* r_x, float* r_y)
{
	Point2 p;
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		p = n->get_position();
	}
	if (r_x) *r_x = p.x;
	if (r_y) *r_y = p.y;
}

VLTR_API void vltr_node2d_set_global_position(VltrNode node, float x, float y)
{
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		n->set_global_position(Point2(x, y));
	}
}

VLTR_API void vltr_node2d_get_global_position(VltrNode node, float* r_x, float* r_y)
{
	Point2 p;
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		p = n->get_global_position();
	}
	if (r_x) *r_x = p.x;
	if (r_y) *r_y = p.y;
}

VLTR_API void vltr_node2d_set_rotation(VltrNode node, float radians)
{
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		n->set_rotation(radians);
	}
}

VLTR_API float vltr_node2d_get_rotation(VltrNode node)
{
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		return n->get_rotation();
	}
	return 0.0f;
}

VLTR_API void vltr_node2d_set_scale(VltrNode node, float sx, float sy)
{
	if (Node2D* n = node_as_node_2d(VoltaireCApi::resolve_node(node))) {
		n->set_scale(Size2(sx, sy));
	}
}

VLTR_API void vltr_node2d_set_z_index(VltrNode node, int32_t z_index)
{
	if (CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(node))) {
		ci->set_z_index(z_index);
	}
}

VLTR_API void vltr_node2d_set_draw_callback(VltrNode node, VltrDraw2DFn fn, void* user_data)
{
	CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(node));
	if (!ci) {
		return;
	}
	if (fn) {
		VoltaireCApi::DrawCbEntry entry;
		entry.draw_fn = fn;
		entry.user_data = user_data;
		VoltaireCApi::s_draw_callbacks[node] = entry;
		ci->draw_callback = &VoltaireCApi::_c_canvas_draw_thunk;
		ci->queue_redraw();
	} else {
		VoltaireCApi::s_draw_callbacks.erase(node);
		ci->draw_callback = nullptr;
		ci->queue_redraw();
	}
}

VLTR_API void vltr_node2d_queue_redraw(VltrNode node)
{
	if (CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(node))) {
		ci->queue_redraw();
	}
}

VLTR_API void vltr_draw_rect(VltrNode canvas, float x, float y, float w, float h,
	float r, float g, float b, float a, bool filled, float stroke_width)
{
	if (CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(canvas))) {
		ci->draw_rect(Rect2(Point2(x, y), Size2(w, h)), Color(r, g, b, a), filled, filled ? -1.0f : stroke_width);
	}
}

VLTR_API void vltr_draw_circle(VltrNode canvas, float x, float y, float radius,
	float r, float g, float b, float a)
{
	if (CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(canvas))) {
		ci->draw_circle(Point2(x, y), radius, Color(r, g, b, a));
	}
}

VLTR_API void vltr_draw_line(VltrNode canvas, float x1, float y1, float x2, float y2,
	float r, float g, float b, float a, float width)
{
	if (CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(canvas))) {
		ci->draw_line(Point2(x1, y1), Point2(x2, y2), Color(r, g, b, a), width);
	}
}

VLTR_API void vltr_draw_text(VltrNode canvas, float x, float y, const char* utf8_text,
	int32_t font_size, float r, float g, float b, float a)
{
	if (!utf8_text) {
		return;
	}
	CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(canvas));
	Ref<Font> font = ThemeDB::is_initialized() ? ThemeDB::get_fallback_font() : Ref<Font>();
	if (ci && font.is_valid()) {
		ci->draw_string(font.ptr(), Point2(x, y), String::utf8(utf8_text),
			HORIZONTAL_ALIGNMENT_LEFT, -1.0f, MAX(8, font_size), Color(r, g, b, a));
	}
}

VLTR_API void vltr_draw_texture_rect(VltrNode canvas, VltrResource texture,
	float x, float y, float w, float h, float r, float g, float b, float a)
{
	CanvasItem* ci = node_as_canvas_item(VoltaireCApi::resolve_node(canvas));
	Ref<Texture2D> tex = VoltaireCApi::resolve_resource(texture);
	if (ci && tex.is_valid()) {
		ci->draw_texture_rect(tex.ptr(), Rect2(Point2(x, y), Size2(w, h)), false, Color(r, g, b, a));
	}
}

VLTR_API VltrResource vltr_texture2d_load(const char* res_or_abs_path)
{
	if (!res_or_abs_path || res_or_abs_path[0] == '\0') {
		return VLTR_NULL_RES;
	}
	String path = String::utf8(res_or_abs_path);
	String resolved = path.begins_with("res://") ? ProjectSettings::globalize_path(path) : path;
	if (!FileAccess::exists(resolved)) {
		resolved = ProjectSettings::globalize_path("res://" + path);
	}
	if (!FileAccess::exists(resolved)) {
		return VLTR_NULL_RES;
	}
	Ref<Image> img = Image::load_from_file(resolved);
	if (img.is_null() || img->is_empty()) {
		return VLTR_NULL_RES;
	}
	Ref<ImageTexture> tex = ImageTexture::create_from_image(img);
	return VoltaireCApi::register_resource(tex);
}

VLTR_API VltrNode vltr_sprite2d_create(const char* name, VltrResource texture, VltrNode parent)
{
	Sprite2D* sp = memnew(Sprite2D);
	Ref<Texture2D> tex = VoltaireCApi::resolve_resource(texture);
	if (tex.is_valid()) {
		sp->set_texture(tex);
	}
	VoltaireCApi::attach_to_parent(sp, parent, name);
	return VoltaireCApi::register_node(sp);
}

VLTR_API VltrNode vltr_body2d_create_box(const char* name, int32_t body_mode,
	float x, float y, float w, float h, VltrNode parent)
{
	PhysicsBody2D::BodyMode mode = static_cast<PhysicsBody2D::BodyMode>(CLAMP(body_mode, 0, 3));
	PhysicsBody2D* body = memnew(PhysicsBody2D(mode));
	body->set_position(Point2(x, y));
	CollisionShape2D* cs = memnew(CollisionShape2D);
	Ref<Shape2D> rect = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
	rect->set_size(Size2(MAX(0.01f, w), MAX(0.01f, h)));
	cs->set_shape(rect);
	body->add_child(cs);
	VoltaireCApi::attach_to_parent(body, parent, name);
	return VoltaireCApi::register_node(body);
}

VLTR_API VltrNode vltr_body2d_create_circle(const char* name, int32_t body_mode,
	float x, float y, float radius, VltrNode parent)
{
	PhysicsBody2D::BodyMode mode = static_cast<PhysicsBody2D::BodyMode>(CLAMP(body_mode, 0, 3));
	PhysicsBody2D* body = memnew(PhysicsBody2D(mode));
	body->set_position(Point2(x, y));
	CollisionShape2D* cs = memnew(CollisionShape2D);
	Ref<Shape2D> circle = memnew(Shape2D(Shape2D::SHAPE_CIRCLE));
	circle->set_radius(MAX(0.01f, radius));
	cs->set_shape(circle);
	body->add_child(cs);
	VoltaireCApi::attach_to_parent(body, parent, name);
	return VoltaireCApi::register_node(body);
}

VLTR_API void vltr_body2d_set_velocity(VltrNode body, float vx, float vy)
{
	if (PhysicsBody2D* b = node_as_physics_body_2d(VoltaireCApi::resolve_node(body))) {
		b->set_velocity(Vector2(vx, vy));
	}
}

VLTR_API void vltr_body2d_get_velocity(VltrNode body, float* r_vx, float* r_vy)
{
	Vector2 v;
	if (PhysicsBody2D* b = node_as_physics_body_2d(VoltaireCApi::resolve_node(body))) {
		v = b->get_velocity();
	}
	if (r_vx) *r_vx = v.x;
	if (r_vy) *r_vy = v.y;
}

VLTR_API bool vltr_body2d_move_and_slide(VltrNode body)
{
	if (PhysicsBody2D* b = node_as_physics_body_2d(VoltaireCApi::resolve_node(body))) {
		return b->move_and_slide();
	}
	return false;
}

VLTR_API bool vltr_body2d_is_on_floor(VltrNode body)
{
	if (PhysicsBody2D* b = node_as_physics_body_2d(VoltaireCApi::resolve_node(body))) {
		return b->is_on_floor();
	}
	return false;
}

// ---------------------------------------------------------------------------
// VoltaireCApi: 3D World, Environment, Lights, Camera3D, PBR Materials & Jolt Physics
// ---------------------------------------------------------------------------

VLTR_API VltrNode vltr_node3d_create(const char* name, VltrNode parent)
{
	Node3D* n = memnew(Node3D);
	VoltaireCApi::attach_to_parent(n, parent, name);
	return VoltaireCApi::register_node(n);
}

VLTR_API void vltr_node3d_set_position(VltrNode node, float x, float y, float z)
{
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		n->set_position(Vector3(x, y, z));
	}
}

VLTR_API void vltr_node3d_get_position(VltrNode node, float* r_x, float* r_y, float* r_z)
{
	Vector3 p;
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		p = n->get_position();
	}
	if (r_x) *r_x = p.x;
	if (r_y) *r_y = p.y;
	if (r_z) *r_z = p.z;
}

VLTR_API void vltr_node3d_set_global_position(VltrNode node, float x, float y, float z)
{
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		n->set_global_position(Vector3(x, y, z));
	}
}

VLTR_API void vltr_node3d_get_global_position(VltrNode node, float* r_x, float* r_y, float* r_z)
{
	Vector3 p;
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		p = n->get_global_position();
	}
	if (r_x) *r_x = p.x;
	if (r_y) *r_y = p.y;
	if (r_z) *r_z = p.z;
}

VLTR_API void vltr_node3d_set_rotation(VltrNode node, float rx, float ry, float rz)
{
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		n->set_rotation(Vector3(rx, ry, rz));
	}
}

VLTR_API void vltr_node3d_get_rotation(VltrNode node, float* r_rx, float* r_ry, float* r_rz)
{
	Vector3 r;
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		r = n->get_rotation();
	}
	if (r_rx) *r_rx = r.x;
	if (r_ry) *r_ry = r.y;
	if (r_rz) *r_rz = r.z;
}

VLTR_API void vltr_node3d_set_scale(VltrNode node, float sx, float sy, float sz)
{
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		n->set_scale(Vector3(sx, sy, sz));
	}
}

VLTR_API void vltr_node3d_look_at_from(VltrNode node,
	float eye_x, float eye_y, float eye_z, float target_x, float target_y, float target_z)
{
	if (Node3D* n = node_as_node_3d(VoltaireCApi::resolve_node(node))) {
		n->look_at_from_position(Vector3(eye_x, eye_y, eye_z), Vector3(target_x, target_y, target_z));
	}
}

VLTR_API VltrNode vltr_environment_create(const char* name,
	float bg_r, float bg_g, float bg_b,
	float amb_r, float amb_g, float amb_b, float amb_energy, VltrNode parent)
{
	Ref<Environment> env;
	env.instantiate();
	env->set_background(Environment::BG_COLOR);
	env->set_bg_color(Color(bg_r, bg_g, bg_b, 1.0f));
	env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
	env->set_ambient_light_color(Color(amb_r, amb_g, amb_b, 1.0f));
	env->set_ambient_light_energy(amb_energy);
	env->set_tonemapper(Environment::TONE_MAPPER_FILMIC);

	WorldEnvironment* we = memnew(WorldEnvironment);
	we->set_environment(env);
	VoltaireCApi::attach_to_parent(we, parent, (name && name[0]) ? name : "WorldEnvironment");
	return VoltaireCApi::register_node(we);
}

VLTR_API VltrNode vltr_camera3d_create(const char* name,
	float fov_deg, float near_z, float far_z, bool make_current, VltrNode parent)
{
	Camera3D* cam = memnew(Camera3D);
	cam->set_perspective(fov_deg, MAX(0.01f, near_z), MAX(1.0f, far_z));
	VoltaireCApi::attach_to_parent(cam, parent, (name && name[0]) ? name : "Camera3D");
	if (make_current) {
		cam->make_current();
	}
	return VoltaireCApi::register_node(cam);
}

VLTR_API void vltr_camera3d_set_current(VltrNode camera, bool current)
{
	if (Camera3D* cam = node_as_camera_3d(VoltaireCApi::resolve_node(camera))) {
		if (current) {
			cam->make_current();
		} else {
			cam->clear_current();
		}
	}
}

VLTR_API VltrNode vltr_light3d_create_directional(const char* name,
	float r, float g, float b, float energy, bool shadows, VltrNode parent)
{
	Light3D* sun = memnew(Light3D(RSE::LIGHT_DIRECTIONAL));
	sun->set_color(Color(r, g, b, 1.0f));
	sun->set_param(Light3D::PARAM_ENERGY, energy);
	sun->set_shadow(shadows);
	if (shadows) {
		sun->set_param(Light3D::PARAM_SHADOW_MAX_DISTANCE, 240.0f);
	}
	VoltaireCApi::attach_to_parent(sun, parent, (name && name[0]) ? name : "DirectionalLight3D");
	return VoltaireCApi::register_node(sun);
}

VLTR_API VltrNode vltr_light3d_create_omni(const char* name,
	float x, float y, float z, float r, float g, float b, float energy, float range, VltrNode parent)
{
	Light3D* omni = memnew(Light3D(RSE::LIGHT_OMNI));
	omni->set_position(Vector3(x, y, z));
	omni->set_color(Color(r, g, b, 1.0f));
	omni->set_param(Light3D::PARAM_ENERGY, energy);
	omni->set_param(Light3D::PARAM_RANGE, MAX(0.1f, range));
	VoltaireCApi::attach_to_parent(omni, parent, (name && name[0]) ? name : "OmniLight3D");
	return VoltaireCApi::register_node(omni);
}

VLTR_API void vltr_light3d_set_color_energy(VltrNode light, float r, float g, float b, float energy)
{
	if (Light3D* l = node_as_light_3d(VoltaireCApi::resolve_node(light))) {
		l->set_color(Color(r, g, b, 1.0f));
		l->set_param(Light3D::PARAM_ENERGY, energy);
	}
}

VLTR_API VltrResource vltr_material3d_create(
	float r, float g, float b, float roughness, float metallic,
	float em_r, float em_g, float em_b, float em_energy)
{
	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	mat->set_albedo(Color(r, g, b, 1.0f));
	mat->set_roughness(CLAMP(roughness, 0.0f, 1.0f));
	mat->set_metallic(CLAMP(metallic, 0.0f, 1.0f));
	if (em_r > 0.0f || em_g > 0.0f || em_b > 0.0f) {
		mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
		mat->set_emission(Color(em_r, em_g, em_b, 1.0f));
		mat->set_emission_energy_multiplier(em_energy);
	}
	return VoltaireCApi::register_resource(mat);
}

VLTR_API void vltr_material3d_set_albedo(VltrResource mat, float r, float g, float b, float a)
{
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		m->set_albedo(Color(r, g, b, a));
	}
}

VLTR_API void vltr_material3d_set_emission(VltrResource mat, float r, float g, float b, float energy)
{
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		const bool enable = (r > 0.0f || g > 0.0f || b > 0.0f) && energy > 0.0f;
		m->set_feature(StandardMaterial3D::FEATURE_EMISSION, enable);
		if (enable) {
			m->set_emission(Color(r, g, b, 1.0f));
			m->set_emission_energy_multiplier(energy);
		}
	}
}

VLTR_API void vltr_material3d_set_vertex_color(VltrResource mat, bool enable, bool unshaded)
{
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		m->set_flag(StandardMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, enable);
		m->set_flag(StandardMaterial3D::FLAG_SRGB_VERTEX_COLOR, enable);
		m->set_shading_mode(unshaded
			? StandardMaterial3D::SHADING_MODE_UNSHADED
			: StandardMaterial3D::SHADING_MODE_PER_PIXEL);
	}
}

static void _apply_material_to_node3d(Node* p_node, const Ref<StandardMaterial3D>& p_mat)
{
	if (!p_node) {
		return;
	}
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
		mi->set_material_override(p_mat);
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		if (MeshInstance3D* child_mi = node_as_mesh_instance_3d(p_node->get_child(i, false))) {
			child_mi->set_material_override(p_mat);
		}
	}
}

VLTR_API void vltr_node3d_set_material(VltrNode mesh_or_body, VltrResource mat)
{
	Node* n = VoltaireCApi::resolve_node(mesh_or_body);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (VoltaireCApi::MultiMesh3DEntry* mme = VoltaireCApi::s_multimesh_entries.getptr(mesh_or_body)) {
		if (mme->mmi) {
			mme->mmi->render_instance.set_material_override(m);
		}
		return;
	}
	_apply_material_to_node3d(n, m);
}

VLTR_API void vltr_node3d_set_cast_shadows(VltrNode mesh_or_multimesh, bool cast_shadows)
{
	const RenderInstance3D::ShadowCastingSetting setting = cast_shadows
		? RenderInstance3D::SHADOW_CASTING_SETTING_ON
		: RenderInstance3D::SHADOW_CASTING_SETTING_OFF;
	if (VoltaireCApi::MultiMesh3DEntry* mme =
			VoltaireCApi::s_multimesh_entries.getptr(mesh_or_multimesh)) {
		if (mme->mmi) {
			mme->mmi->render_instance.set_cast_shadows_setting(setting);
		}
		return;
	}
	Node* n = VoltaireCApi::resolve_node(mesh_or_multimesh);
	if (!n) {
		return;
	}
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(n)) {
		mi->set_cast_shadows_setting(setting);
	}
	for (int i = 0; i < n->get_child_count(false); i++) {
		if (MeshInstance3D* child_mi = node_as_mesh_instance_3d(n->get_child(i, false))) {
			child_mi->set_cast_shadows_setting(setting);
		}
	}
}

VLTR_API VltrNode vltr_mesh3d_create_box(
	const char* name, float sx, float sy, float sz, VltrResource mat, VltrNode parent)
{
	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> box = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	box->set_size(Vector3(MAX(0.005f, sx), MAX(0.005f, sy), MAX(0.005f, sz)));
	mi->set_mesh(box);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	VoltaireCApi::attach_to_parent(mi, parent, name);
	return VoltaireCApi::register_node(mi);
}

VLTR_API VltrNode vltr_mesh3d_create_sphere(
	const char* name, float radius, VltrResource mat, VltrNode parent)
{
	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> sph = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	float r = MAX(0.005f, radius);
	sph->set_radius(r);
	sph->set_height(r * 2.0f);
	mi->set_mesh(sph);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	VoltaireCApi::attach_to_parent(mi, parent, name);
	return VoltaireCApi::register_node(mi);
}

VLTR_API VltrNode vltr_mesh3d_create_capsule(
	const char* name, float radius, float height, VltrResource mat, VltrNode parent)
{
	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> cap = memnew(PrimitiveMesh(PrimitiveMesh::MESH_CAPSULE));
	float r = MAX(0.005f, radius);
	cap->set_radius(r);
	cap->set_height(MAX(r * 2.0f, height));
	mi->set_mesh(cap);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	VoltaireCApi::attach_to_parent(mi, parent, name);
	return VoltaireCApi::register_node(mi);
}

static VltrNode _create_multimesh3d_node(const char* name, int32_t max_instances,
	const Ref<PrimitiveMesh>& p_mesh, bool use_colors, VltrResource mat, VltrNode parent)
{
	const int32_t clamped_max = MAX(1, max_instances);
	const int32_t stride = use_colors ? 16 : 12;

	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		p_mesh->set_material(m);
	}

	Ref<MultiMesh> mm = memnew(MultiMesh);
	mm->set_transform_format(MultiMesh::TRANSFORM_3D);
	mm->set_use_colors(use_colors);
	mm->set_use_custom_data(false);
	mm->set_physics_interpolated(false);
	mm->set_mesh(p_mesh);
	mm->set_instance_count(clamped_max);
	mm->set_visible_instance_count(0);
	mm->set_custom_aabb(AABB(Vector3(-4096.0f, -4096.0f, -4096.0f), Vector3(8192.0f, 8192.0f, 8192.0f)));

	MultiMeshInstance3D* mmi = memnew(MultiMeshInstance3D);
	mmi->set_physics_interpolation_mode(Node::PHYSICS_INTERPOLATION_MODE_OFF);
	mmi->set_multimesh(mm);
	mmi->render_instance.set_extra_cull_margin(4096.0f);
	mmi->render_instance.set_ignore_occlusion_culling(true);
	if (m.is_valid()) {
		mmi->render_instance.set_material_override(m);
	}
	VoltaireCApi::attach_to_parent(mmi, parent, name);
	VltrNode handle = VoltaireCApi::register_node(mmi);

	VoltaireCApi::MultiMesh3DEntry entry;
	entry.mmi = mmi;
	entry.multimesh = mm;
	entry.max_instances = clamped_max;
	entry.stride = stride;
	entry.upload_buffer.resize(clamped_max * stride);
	memset(entry.upload_buffer.ptrw(), 0, static_cast<size_t>(clamped_max * stride) * sizeof(float));
	VoltaireCApi::s_multimesh_entries[handle] = entry;
	return handle;
}

VLTR_API VltrNode vltr_multimesh3d_create_box(const char* name, int32_t max_instances,
	float sx, float sy, float sz, bool use_colors, VltrResource mat, VltrNode parent)
{
	Ref<PrimitiveMesh> box = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	box->set_size(Vector3(MAX(0.005f, sx), MAX(0.005f, sy), MAX(0.005f, sz)));
	return _create_multimesh3d_node(name, max_instances, box, use_colors, mat, parent);
}

VLTR_API VltrNode vltr_multimesh3d_create_sphere(const char* name, int32_t max_instances,
	float radius, bool use_colors, VltrResource mat, VltrNode parent)
{
	Ref<PrimitiveMesh> sph = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	float r = MAX(0.005f, radius);
	sph->set_radius(r);
	sph->set_height(r * 2.0f);
	sph->set_radial_segments(10);
	sph->set_rings(5);
	return _create_multimesh3d_node(name, max_instances, sph, use_colors, mat, parent);
}

VLTR_API VltrNode vltr_multimesh3d_create_prism(const char* name, int32_t max_instances,
	float sx, float sy, float sz, bool use_colors, VltrResource mat, VltrNode parent)
{
	Ref<PrimitiveMesh> prism = memnew(PrimitiveMesh(PrimitiveMesh::MESH_PRISM));
	prism->set_size(Vector3(MAX(0.005f, sx), MAX(0.005f, sy), MAX(0.005f, sz)));
	return _create_multimesh3d_node(name, max_instances, prism, use_colors, mat, parent);
}

VLTR_API void vltr_multimesh3d_set_visible_count(VltrNode multimesh_node, int32_t visible_count)
{
	if (VoltaireCApi::MultiMesh3DEntry* e = VoltaireCApi::s_multimesh_entries.getptr(multimesh_node)) {
		if (e->multimesh.is_valid()) {
			int32_t clamped = visible_count < 0 ? -1 : MIN(visible_count, e->max_instances);
			e->multimesh->set_visible_instance_count(clamped);
		}
	}
}

VLTR_API void vltr_multimesh3d_set_buffer(
	VltrNode multimesh_node, const float* buffer_data, int32_t float_count)
{
	if (!buffer_data || float_count <= 0) {
		return;
	}
	VoltaireCApi::MultiMesh3DEntry* e = VoltaireCApi::s_multimesh_entries.getptr(multimesh_node);
	if (!e || e->multimesh.is_null() || e->stride <= 0) {
		return;
	}
	const int32_t cap_floats = e->max_instances * e->stride;
	if (e->upload_buffer.size() != cap_floats) {
		e->upload_buffer.resize(cap_floats);
	}
	const int32_t active_instances = MIN(float_count / e->stride, e->max_instances);
	const int32_t copy_floats = active_instances * e->stride;
	if (copy_floats > 0) {
		memcpy(e->upload_buffer.ptrw(), buffer_data, static_cast<size_t>(copy_floats) * sizeof(float));
	}
	e->multimesh->set_visible_instance_count(active_instances);
	Renderer::multimesh_set_buffer(e->multimesh->get_rid(), e->upload_buffer);
}

VLTR_API VltrNode vltr_body3d_create_box(const char* name, int32_t body_mode,
	float x, float y, float z, float sx, float sy, float sz, VltrResource mat, VltrNode parent)
{
	PhysicsBody3D::BodyMode mode = static_cast<PhysicsBody3D::BodyMode>(CLAMP(body_mode, 0, 3));
	PhysicsBody3D* body = memnew(PhysicsBody3D(mode));
	body->set_position(Vector3(x, y, z));
	Vector3 sz_vec(MAX(0.01f, sx), MAX(0.01f, sy), MAX(0.01f, sz));

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> box_sh = memnew(Shape3D(Shape3D::SHAPE_BOX));
	box_sh->set_size(sz_vec);
	cs->set_shape(box_sh);
	body->add_child(cs);

	MeshInstance3D* mi = memnew(MeshInstance3D);
	mi->set_name("BodyMesh");
	Ref<PrimitiveMesh> box_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	box_mesh->set_size(sz_vec);
	mi->set_mesh(box_mesh);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	body->add_child(mi);

	VoltaireCApi::attach_to_parent(body, parent, name);
	return VoltaireCApi::register_node(body);
}

VLTR_API VltrNode vltr_body3d_create_sphere(const char* name, int32_t body_mode,
	float x, float y, float z, float radius, VltrResource mat, VltrNode parent)
{
	PhysicsBody3D::BodyMode mode = static_cast<PhysicsBody3D::BodyMode>(CLAMP(body_mode, 0, 3));
	PhysicsBody3D* body = memnew(PhysicsBody3D(mode));
	body->set_position(Vector3(x, y, z));
	float r = MAX(0.01f, radius);

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_SPHERE));
	sh->set_radius(r);
	cs->set_shape(sh);
	body->add_child(cs);

	MeshInstance3D* mi = memnew(MeshInstance3D);
	mi->set_name("BodyMesh");
	Ref<PrimitiveMesh> sph_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	sph_mesh->set_radius(r);
	sph_mesh->set_height(r * 2.0f);
	mi->set_mesh(sph_mesh);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	body->add_child(mi);

	VoltaireCApi::attach_to_parent(body, parent, name);
	return VoltaireCApi::register_node(body);
}

VLTR_API VltrNode vltr_body3d_create_capsule(const char* name, int32_t body_mode,
	float x, float y, float z, float radius, float height, VltrResource mat, VltrNode parent)
{
	PhysicsBody3D::BodyMode mode = static_cast<PhysicsBody3D::BodyMode>(CLAMP(body_mode, 0, 3));
	PhysicsBody3D* body = memnew(PhysicsBody3D(mode));
	body->set_position(Vector3(x, y, z));
	if (mode == PhysicsBody3D::MODE_CHARACTER) {
		body->set_floor_snap_length(0.30f);
	}
	float r = MAX(0.01f, radius);
	float h = MAX(r * 2.0f, height);

	CollisionShape3D* cs = memnew(CollisionShape3D);
	Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_CAPSULE));
	sh->set_radius(r);
	sh->set_height(h);
	cs->set_shape(sh);
	body->add_child(cs);

	MeshInstance3D* mi = memnew(MeshInstance3D);
	mi->set_name("BodyMesh");
	Ref<PrimitiveMesh> cap_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_CAPSULE));
	cap_mesh->set_radius(r);
	cap_mesh->set_height(h);
	mi->set_mesh(cap_mesh);
	Ref<StandardMaterial3D> m = VoltaireCApi::resolve_resource(mat);
	if (m.is_valid()) {
		mi->set_material_override(m);
	}
	body->add_child(mi);

	VoltaireCApi::attach_to_parent(body, parent, name);
	return VoltaireCApi::register_node(body);
}

VLTR_API void vltr_body3d_set_velocity(VltrNode body, float vx, float vy, float vz)
{
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		b->set_velocity(Vector3(vx, vy, vz));
	}
}

VLTR_API void vltr_body3d_get_velocity(VltrNode body, float* r_vx, float* r_vy, float* r_vz)
{
	Vector3 v;
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		v = b->get_velocity();
	}
	if (r_vx) *r_vx = v.x;
	if (r_vy) *r_vy = v.y;
	if (r_vz) *r_vz = v.z;
}

VLTR_API bool vltr_body3d_move_and_slide(VltrNode body)
{
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		return b->move_and_slide();
	}
	return false;
}

VLTR_API bool vltr_body3d_is_on_floor(VltrNode body)
{
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		return b->is_on_floor();
	}
	return false;
}

VLTR_API void vltr_body3d_set_mass(VltrNode body, float mass)
{
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		b->set_mass(MAX(0.001f, mass));
	}
}

VLTR_API void vltr_body3d_apply_impulse(VltrNode body, float ix, float iy, float iz)
{
	if (PhysicsBody3D* b = node_as_physics_body_3d(VoltaireCApi::resolve_node(body))) {
		b->apply_central_impulse(Vector3(ix, iy, iz));
	}
}

VLTR_API void vltr_physics_flush_transforms(void)
{
	SceneTree::flush_transform_notifications();
}

// ---------------------------------------------------------------------------
// VoltaireCApi: Cross-Platform Runtime Function Loader (passed to vltr_game_init)
// ---------------------------------------------------------------------------

VLTR_API VltrProc vltr_get_proc_address(const char* proc_name)
{
	if (!proc_name || proc_name[0] == '\0') {
		return nullptr;
	}
#define VLTR_PROC_ENTRY(m_sym) \
	if (strcmp(proc_name, #m_sym) == 0) { \
		return reinterpret_cast<VltrProc>(&m_sym); \
	}

	VLTR_PROC_ENTRY(vltr_abi_version)
	VLTR_PROC_ENTRY(vltr_get_proc_address)
	VLTR_PROC_ENTRY(vltr_log)
	VLTR_PROC_ENTRY(vltr_log_error)
	VLTR_PROC_ENTRY(vltr_time_seconds)
	VLTR_PROC_ENTRY(vltr_time_usec)
	VLTR_PROC_ENTRY(vltr_is_editor_preview)
	VLTR_PROC_ENTRY(vltr_quit)
	VLTR_PROC_ENTRY(vltr_root)
	VLTR_PROC_ENTRY(vltr_window_set_title)
	VLTR_PROC_ENTRY(vltr_window_get_size)
	VLTR_PROC_ENTRY(vltr_viewport_set_msaa_3d)
	VLTR_PROC_ENTRY(vltr_key_down)
	VLTR_PROC_ENTRY(vltr_mouse_down)
	VLTR_PROC_ENTRY(vltr_mouse_position)
	VLTR_PROC_ENTRY(vltr_node_set_key_callback)
	VLTR_PROC_ENTRY(vltr_node_set_mouse_callbacks)
	VLTR_PROC_ENTRY(vltr_node_is_valid)
	VLTR_PROC_ENTRY(vltr_node_create)
	VLTR_PROC_ENTRY(vltr_node_find)
	VLTR_PROC_ENTRY(vltr_node_get_parent)
	VLTR_PROC_ENTRY(vltr_node_get_child_count)
	VLTR_PROC_ENTRY(vltr_node_get_child)
	VLTR_PROC_ENTRY(vltr_node_add_child)
	VLTR_PROC_ENTRY(vltr_node_set_name)
	VLTR_PROC_ENTRY(vltr_node_get_name)
	VLTR_PROC_ENTRY(vltr_node_set_visible)
	VLTR_PROC_ENTRY(vltr_node_is_visible)
	VLTR_PROC_ENTRY(vltr_node_destroy)
	VLTR_PROC_ENTRY(vltr_node2d_create)
	VLTR_PROC_ENTRY(vltr_node2d_set_position)
	VLTR_PROC_ENTRY(vltr_node2d_get_position)
	VLTR_PROC_ENTRY(vltr_node2d_set_global_position)
	VLTR_PROC_ENTRY(vltr_node2d_get_global_position)
	VLTR_PROC_ENTRY(vltr_node2d_set_rotation)
	VLTR_PROC_ENTRY(vltr_node2d_get_rotation)
	VLTR_PROC_ENTRY(vltr_node2d_set_scale)
	VLTR_PROC_ENTRY(vltr_node2d_set_z_index)
	VLTR_PROC_ENTRY(vltr_node2d_set_draw_callback)
	VLTR_PROC_ENTRY(vltr_node2d_queue_redraw)
	VLTR_PROC_ENTRY(vltr_draw_rect)
	VLTR_PROC_ENTRY(vltr_draw_circle)
	VLTR_PROC_ENTRY(vltr_draw_line)
	VLTR_PROC_ENTRY(vltr_draw_text)
	VLTR_PROC_ENTRY(vltr_draw_texture_rect)
	VLTR_PROC_ENTRY(vltr_texture2d_load)
	VLTR_PROC_ENTRY(vltr_sprite2d_create)
	VLTR_PROC_ENTRY(vltr_body2d_create_box)
	VLTR_PROC_ENTRY(vltr_body2d_create_circle)
	VLTR_PROC_ENTRY(vltr_body2d_set_velocity)
	VLTR_PROC_ENTRY(vltr_body2d_get_velocity)
	VLTR_PROC_ENTRY(vltr_body2d_move_and_slide)
	VLTR_PROC_ENTRY(vltr_body2d_is_on_floor)
	VLTR_PROC_ENTRY(vltr_node3d_create)
	VLTR_PROC_ENTRY(vltr_node3d_set_position)
	VLTR_PROC_ENTRY(vltr_node3d_get_position)
	VLTR_PROC_ENTRY(vltr_node3d_set_global_position)
	VLTR_PROC_ENTRY(vltr_node3d_get_global_position)
	VLTR_PROC_ENTRY(vltr_node3d_set_rotation)
	VLTR_PROC_ENTRY(vltr_node3d_get_rotation)
	VLTR_PROC_ENTRY(vltr_node3d_set_scale)
	VLTR_PROC_ENTRY(vltr_node3d_look_at_from)
	VLTR_PROC_ENTRY(vltr_environment_create)
	VLTR_PROC_ENTRY(vltr_camera3d_create)
	VLTR_PROC_ENTRY(vltr_camera3d_set_current)
	VLTR_PROC_ENTRY(vltr_light3d_create_directional)
	VLTR_PROC_ENTRY(vltr_light3d_create_omni)
	VLTR_PROC_ENTRY(vltr_light3d_set_color_energy)
	VLTR_PROC_ENTRY(vltr_material3d_create)
	VLTR_PROC_ENTRY(vltr_material3d_set_albedo)
	VLTR_PROC_ENTRY(vltr_material3d_set_emission)
	VLTR_PROC_ENTRY(vltr_material3d_set_vertex_color)
	VLTR_PROC_ENTRY(vltr_node3d_set_material)
	VLTR_PROC_ENTRY(vltr_node3d_set_cast_shadows)
	VLTR_PROC_ENTRY(vltr_mesh3d_create_box)
	VLTR_PROC_ENTRY(vltr_mesh3d_create_sphere)
	VLTR_PROC_ENTRY(vltr_mesh3d_create_capsule)
	VLTR_PROC_ENTRY(vltr_multimesh3d_create_box)
	VLTR_PROC_ENTRY(vltr_multimesh3d_create_sphere)
	VLTR_PROC_ENTRY(vltr_multimesh3d_create_prism)
	VLTR_PROC_ENTRY(vltr_multimesh3d_set_visible_count)
	VLTR_PROC_ENTRY(vltr_multimesh3d_set_buffer)
	VLTR_PROC_ENTRY(vltr_body3d_create_box)
	VLTR_PROC_ENTRY(vltr_body3d_create_sphere)
	VLTR_PROC_ENTRY(vltr_body3d_create_capsule)
	VLTR_PROC_ENTRY(vltr_body3d_set_velocity)
	VLTR_PROC_ENTRY(vltr_body3d_get_velocity)
	VLTR_PROC_ENTRY(vltr_body3d_move_and_slide)
	VLTR_PROC_ENTRY(vltr_body3d_is_on_floor)
	VLTR_PROC_ENTRY(vltr_body3d_set_mass)
	VLTR_PROC_ENTRY(vltr_body3d_apply_impulse)
	VLTR_PROC_ENTRY(vltr_physics_flush_transforms)
#undef VLTR_PROC_ENTRY
	return nullptr;
}

} // extern "C"

// ---------------------------------------------------------------------------
// GameModule: SDK Header Cache, Compiler Detection & Project Builder
// ---------------------------------------------------------------------------

namespace GameModule
{

String detect_engine_root()
{
	String env_root = OS::get_environment("VOLTAIRE_ROOT").strip_edges();
	if (!env_root.is_empty() && DirAccess::dir_exists_absolute(env_root)) {
		return env_root.simplify_path();
	}

	auto probe_upwards = [](const String& p_start) -> String {
		if (p_start.is_empty()) {
			return String();
		}
		String cur = p_start.simplify_path();
		for (int depth = 0; depth < 7 && !cur.is_empty(); depth++) {
			if (FileAccess::exists(cur.path_join("build/voltaire.ninja")) ||
				FileAccess::exists(cur.path_join("premake5.lua")) ||
				FileAccess::exists(cur.path_join("scene/main/scene_tree.hh"))) {
				return cur;
			}
			String parent = cur.get_base_dir();
			if (parent.is_empty() || parent == cur) {
				break;
			}
			cur = parent;
		}
		return String();
	};

	String found = probe_upwards(OS::get_executable_path().get_base_dir());
	if (!found.is_empty()) {
		return found;
	}
	found = probe_upwards(Main::get_initial_launch_cwd());
	if (!found.is_empty()) {
		return found;
	}
	return probe_upwards(OS::get_cwd());
}

static void _collect_game_cpp_sources_dir(const String& p_dir, bool p_recurse, Vector<String>& r_out)
{
	if (!DirAccess::dir_exists_absolute(p_dir)) {
		return;
	}
	Ref<DirAccess> da = DirAccess::open(p_dir);
	if (da.is_null()) {
		return;
	}
	Vector<String> files;
	Vector<String> subdirs;
	da->list_dir_begin();
	String item = da->get_next();
	while (!item.is_empty()) {
		if (item != "." && item != "..") {
			if (da->current_is_dir()) {
				if (p_recurse && !item.begins_with(".")) {
					subdirs.push_back(p_dir.path_join(item));
				}
			} else if (item.to_lower().ends_with(".cc") || item.to_lower().ends_with(".cpp") ||
					   item.to_lower().ends_with(".cxx") || item.to_lower().ends_with(".c")) {
				files.push_back(p_dir.path_join(item));
			}
		}
		item = da->get_next();
	}
	da->list_dir_end();
	files.sort();
	subdirs.sort();
	for (int i = 0; i < files.size(); i++) {
		r_out.push_back(files[i]);
	}
	for (int i = 0; i < subdirs.size(); i++) {
		_collect_game_cpp_sources_dir(subdirs[i], true, r_out);
	}
}

static void _split_ninja_shell_flags(const String& p_line, Vector<String>& r_tokens)
{
	String cur;
	bool in_single = false;
	bool in_double = false;
	const int len = p_line.length();
	for (int i = 0; i < len; i++) {
		const char32_t c = p_line[i];
		if (c == '\\' && !in_single && i + 1 < len) {
			const char32_t nxt = p_line[i + 1];
			if (in_double && (nxt == '"' || nxt == '\\' || nxt == '$' || nxt == '`')) {
				cur += String::chr(nxt);
				i++;
				continue;
			}
			if (!in_double) {
				cur += String::chr(nxt);
				i++;
				continue;
			}
		}
		if (c == '\'' && !in_double) {
			in_single = !in_single;
			continue;
		}
		if (c == '"' && !in_single) {
			in_double = !in_double;
			continue;
		}
		if (!in_single && !in_double && (c == ' ' || c == '\t' || c == '\r' || c == '\n')) {
			if (!cur.is_empty()) {
				r_tokens.push_back(cur);
				cur = String();
			}
			continue;
		}
		cur += String::chr(c);
	}
	if (!cur.is_empty()) {
		r_tokens.push_back(cur);
	}
}

static uint64_t _fnv1a_mix_str(uint64_t p_hash, const String& p_str)
{
	CharString utf8 = p_str.utf8();
	const uint8_t* ptr = reinterpret_cast<const uint8_t*>(utf8.get_data());
	const int n = utf8.length();
	for (int i = 0; i < n; i++) {
		p_hash ^= uint64_t(ptr[i]);
		p_hash *= 1099511628211ULL;
	}
	p_hash ^= 0xFFu;
	p_hash *= 1099511628211ULL;
	return p_hash;
}

static uint64_t _fnv1a_mix_u64(uint64_t p_hash, uint64_t p_val)
{
	for (int b = 0; b < 8; b++) {
		p_hash ^= (p_val >> (b * 8)) & 0xFFULL;
		p_hash *= 1099511628211ULL;
	}
	return p_hash;
}

uint64_t file_mtime_ns(const String& p_path)
{
#if defined(UNIX_ENABLED)
	CharString utf8 = p_path.utf8();
	struct stat st;
	if (::stat(utf8.get_data(), &st) == 0) {
#if defined(__APPLE__)
		return uint64_t(st.st_mtimespec.tv_sec) * 1000000000ULL + uint64_t(st.st_mtimespec.tv_nsec);
#else
		return uint64_t(st.st_mtim.tv_sec) * 1000000000ULL + uint64_t(st.st_mtim.tv_nsec);
#endif
	}
	return 0;
#else
	return FileAccess::exists(p_path) ? FileAccess::get_modified_time(p_path) * 1000000000ULL : 0;
#endif
}

static bool _depfile_inputs_up_to_date(const String& p_dep_path, uint64_t p_obj_mtime_ns)
{
	if (!FileAccess::exists(p_dep_path)) {
		return false;
	}
	String txt = FileAccess::get_file_as_string(p_dep_path);
	int colon = txt.find(":");
	if (colon < 0) {
		return false;
	}
	String rhs = txt.substr(colon + 1).replace("\\\r\n", " ").replace("\\\n", " ");
	Vector<String> deps;
	String cur;
	const int len = rhs.length();
	for (int i = 0; i < len; i++) {
		const char32_t c = rhs[i];
		if (c == '\\' && i + 1 < len && rhs[i + 1] == ' ') {
			cur += " ";
			i++;
			continue;
		}
		if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
			if (!cur.is_empty()) {
				deps.push_back(cur);
				cur = String();
			}
			continue;
		}
		cur += String::chr(c);
	}
	if (!cur.is_empty()) {
		deps.push_back(cur);
	}
	if (deps.is_empty()) {
		return false;
	}
	for (int i = 0; i < deps.size(); i++) {
		const String& dep = deps[i];
		if (dep.ends_with(".gch")) {
			continue;
		}
		uint64_t dep_mt = file_mtime_ns(dep);
		if (dep_mt == 0 || dep_mt > p_obj_mtime_ns) {
			return false;
		}
	}
	return true;
}

bool host_supports_cpp_builds()
{
#if defined(WEB_ENABLED) || defined(ANDROID_ENABLED) || defined(IOS_ENABLED) || defined(VISIONOS_ENABLED)
	return false;
#else
	return true;
#endif
}

const char* primary_game_module_relpath()
{
#if defined(WINDOWS_ENABLED)
	return "bin/game.dll";
#elif defined(MACOS_ENABLED)
	return "bin/libgame.dylib";
#elif defined(WEB_ENABLED)
	return "bin/libgame.wasm";
#elif defined(IOS_ENABLED) || defined(VISIONOS_ENABLED)
	return "Frameworks/libgame.framework";
#else
	return "bin/libgame.so";
#endif
}

const char* primary_build_script_name()
{
#if defined(WINDOWS_ENABLED)
	return "build_game.bat";
#else
	return "build_game.sh";
#endif
}

static String _voltaire_sdk_cache_base_dir(const String& p_fallback_dir)
{
	const char* env_keys[] = { "TMPDIR", "TEMP", "TMP" };
	for (size_t i = 0; i < sizeof(env_keys) / sizeof(env_keys[0]); i++) {
		String v = OS::get_environment(env_keys[i]).strip_edges();
		if (!v.is_empty() && DirAccess::dir_exists_absolute(v)) {
			return v.simplify_path();
		}
	}
	String cp = OS::get_cache_path().strip_edges();
	if (!cp.is_empty() && DirAccess::dir_exists_absolute(cp)) {
		return cp.simplify_path();
	}
#if defined(UNIX_ENABLED)
	if (DirAccess::dir_exists_absolute("/tmp")) {
		return "/tmp";
	}
#endif
	return p_fallback_dir;
}

// Compiler Detection & Foreign C-ABI Builders

String derive_c_compiler(const String& p_cxx_bin, bool p_use_msvc_cl)
{
	String env_cc = OS::get_environment("VOLTAIRE_CC").strip_edges();
	if (!env_cc.is_empty()) {
		return env_cc;
	}
	if (p_use_msvc_cl) {
		return p_cxx_bin;
	}
	if (p_cxx_bin.ends_with("clang++")) {
		return p_cxx_bin.substr(0, p_cxx_bin.length() - 2);
	}
	if (p_cxx_bin.ends_with("g++")) {
		return p_cxx_bin.substr(0, p_cxx_bin.length() - 3) + "gcc";
	}
	if (p_cxx_bin.ends_with("c++")) {
		return p_cxx_bin.substr(0, p_cxx_bin.length() - 3) + "cc";
	}
	env_cc = OS::get_environment("CC").strip_edges();
	if (!env_cc.is_empty()) {
		return env_cc;
	}
#if defined(MACOS_ENABLED)
	return "clang";
#else
	return "gcc";
#endif
}

void build_c_compile_args(const Vector<String>& p_sdk_flags, bool p_use_msvc_cl,
	const String& p_clean_dir, const String& p_src, const String& p_obj_path,
	const String& p_dep_path, List<String>& r_args)
{
	if (p_use_msvc_cl) {
		for (int i = 0; i < p_sdk_flags.size(); i++) {
			const String& f = p_sdk_flags[i];
			if (f.begins_with("/std:c++") || f.begins_with("/EH") || f.begins_with("/GR")) {
				continue;
			}
			r_args.push_back(f);
		}
		r_args.push_back("/TC");
		r_args.push_back("/I" + p_clean_dir);
		r_args.push_back("/c");
		r_args.push_back(p_src);
		r_args.push_back("/Fo" + p_obj_path);
	} else {
		r_args.push_back("-std=gnu11");
		for (int i = 0; i < p_sdk_flags.size(); i++) {
			const String& f = p_sdk_flags[i];
			if (f.begins_with("-std=") || f == "-fno-rtti" || f == "-frtti" ||
				f == "-fno-exceptions" || f == "-fexceptions" ||
				f.begins_with("-Wsuggest-override") || f.begins_with("-Wno-suggest-override") ||
				f.begins_with("-Wnon-virtual-dtor") || f.begins_with("-Wno-non-virtual-dtor") ||
				f.begins_with("-Woverloaded-virtual") || f.begins_with("-Wno-overloaded-virtual")) {
				continue;
			}
			r_args.push_back(f);
		}
		r_args.push_back("-I" + p_clean_dir);
		r_args.push_back("-MMD");
		r_args.push_back("-MF");
		r_args.push_back(p_dep_path);
		r_args.push_back("-c");
		r_args.push_back(p_src);
		r_args.push_back("-o");
		r_args.push_back(p_obj_path);
	}
}

static bool _copy_file_atomic(const String& p_src, const String& p_dst)
{
	if (!FileAccess::exists(p_src)) {
		return false;
	}
	Error err = OK;
	Vector<uint8_t> bytes = FileAccess::get_file_as_bytes(p_src, &err);
	if (err != OK || bytes.is_empty()) {
		return false;
	}
	String tmp = p_dst + ".tmp_" + itos(OS::get_process_id());
	{
		Ref<FileAccess> fa = FileAccess::open(tmp, FileAccess::WRITE);
		if (fa.is_null()) {
			return false;
		}
		fa->store_buffer(bytes.ptr(), (uint64_t)bytes.size());
		fa->close();
	}
#if defined(WINDOWS_ENABLED)
	std::remove(p_dst.utf8().get_data());
#endif
	if (std::rename(tmp.utf8().get_data(), p_dst.utf8().get_data()) != 0) {
		std::remove(tmp.utf8().get_data());
		return false;
	}
	return true;
}

static String _resolve_user_tool_binary(const char* p_env_var, const char* p_bin_name, const char* p_home_rel)
{
	if (p_env_var && p_env_var[0] != '\0') {
		String ev = OS::get_environment(p_env_var).strip_edges();
		if (!ev.is_empty()) {
			return ev;
		}
	}
	String home = OS::get_environment("HOME").strip_edges();
	if (home.is_empty()) {
		home = OS::get_environment("USERPROFILE").strip_edges();
	}
	if (!home.is_empty() && p_home_rel && p_home_rel[0] != '\0') {
		String cand = home.path_join(p_home_rel);
#if defined(WINDOWS_ENABLED)
		if (!cand.to_lower().ends_with(".exe") && FileAccess::exists(cand + ".exe")) {
			return cand + ".exe";
		}
#endif
		if (FileAccess::exists(cand)) {
			return cand;
		}
	}
	return String::utf8(p_bin_name);
}

bool try_build_foreign_c_abi_project(
	const String& p_clean_dir, const String& p_engine_root, const String& p_out_so, bool& r_attempted)
{
	r_attempted = false;
	DirAccess::make_dir_recursive_absolute(p_out_so.get_base_dir());

	// 1. Odin (*.odin in root)
	bool has_odin = false;
	if (Ref<DirAccess> da = DirAccess::open(p_clean_dir)) {
		da->list_dir_begin();
		String it = da->get_next();
		while (!it.is_empty()) {
			if (!da->current_is_dir() && it.to_lower().ends_with(".odin")) {
				has_odin = true;
				break;
			}
			it = da->get_next();
		}
		da->list_dir_end();
	}
	if (has_odin) {
		r_attempted = true;
		String odin_bin = _resolve_user_tool_binary("ODIN", "odin", ".local/bin/odin");
		OS::print("Building Odin C-ABI module -> %s ...\n", p_out_so.utf8().get_data());
		List<String> args;
		args.push_back("build");
		args.push_back(p_clean_dir);
		args.push_back("-build-mode:dll");
		args.push_back("-out:" + p_out_so);
		String out;
		int rc = 0;
		Error err = OS::execute(odin_bin, args, &out, &rc, true);
		if (!out.strip_edges().is_empty()) {
			OS::printerr("%s\n", out.utf8().get_data());
		}
		return err == OK && rc == 0 && FileAccess::exists(p_out_so);
	}

	// 2. Zig (game.zig / src/game.zig / src/root.zig)
	const char* zig_cands[] = { "game.zig", "src/game.zig", "src/root.zig" };
	for (size_t i = 0; i < sizeof(zig_cands) / sizeof(zig_cands[0]); i++) {
		String zpath = p_clean_dir.path_join(zig_cands[i]);
		if (FileAccess::exists(zpath)) {
			r_attempted = true;
			String zig_bin = _resolve_user_tool_binary("ZIG", "zig", ".local/bin/zig");
			OS::print("Building Zig C-ABI module (%s) -> %s ...\n",
				zig_cands[i], p_out_so.utf8().get_data());
			List<String> args;
			args.push_back("build-lib");
			args.push_back(zpath);
			args.push_back("-dynamic");
			args.push_back("-O");
			args.push_back("ReleaseFast");
			args.push_back("-lc");
			args.push_back("-I" + p_engine_root);
			args.push_back("-femit-bin=" + p_out_so);
			String out;
			int rc = 0;
			Error err = OS::execute(zig_bin, args, &out, &rc, true);
			if (!out.strip_edges().is_empty()) {
				OS::printerr("%s\n", out.utf8().get_data());
			}
			return err == OK && rc == 0 && FileAccess::exists(p_out_so);
		}
	}

	// 3. Rust (Cargo.toml or standalone game.rs / src/lib.rs)
	String cargo_toml = p_clean_dir.path_join("Cargo.toml");
	if (FileAccess::exists(cargo_toml)) {
		r_attempted = true;
		String cargo_bin = _resolve_user_tool_binary("CARGO", "cargo", ".cargo/bin/cargo");
		String target_dir = p_clean_dir.path_join("bin/.cargo_target");
		OS::print("Building Rust cdylib C-ABI module -> %s ...\n", p_out_so.utf8().get_data());
		String out;
		int rc = 0;
		Error err = FAILED;
		for (int attempt = 0; attempt < 2; attempt++) {
			List<String> args;
			args.push_back("build");
			args.push_back("--release");
			if (attempt == 0) {
				args.push_back("--offline");
			}
			args.push_back("--target-dir");
			args.push_back(target_dir);
			args.push_back("--manifest-path");
			args.push_back(cargo_toml);
			out = String();
			rc = 0;
			err = OS::execute(cargo_bin, args, &out, &rc, true);
			if (err == OK && rc == 0) {
				break;
			}
		}
		if (!out.strip_edges().is_empty() && (err != OK || rc != 0)) {
			OS::printerr("%s\n", out.utf8().get_data());
		}
		if (err == OK && rc == 0) {
			String rel_dir = target_dir.path_join("release");
			String ext = p_out_so.get_extension().to_lower();
			if (Ref<DirAccess> da = DirAccess::open(rel_dir)) {
				da->list_dir_begin();
				String it = da->get_next();
				while (!it.is_empty()) {
					if (!da->current_is_dir() && it.get_extension().to_lower() == ext) {
						da->list_dir_end();
						return _copy_file_atomic(rel_dir.path_join(it), p_out_so);
					}
					it = da->get_next();
				}
				da->list_dir_end();
			}
		}
		return false;
	}
	const char* rs_cands[] = { "game.rs", "src/game.rs", "src/lib.rs" };
	for (size_t i = 0; i < sizeof(rs_cands) / sizeof(rs_cands[0]); i++) {
		String rpath = p_clean_dir.path_join(rs_cands[i]);
		if (FileAccess::exists(rpath)) {
			r_attempted = true;
			String rustc_bin = _resolve_user_tool_binary("RUSTC", "rustc", ".cargo/bin/rustc");
			OS::print("Building Rust C-ABI module (%s) -> %s ...\n",
				rs_cands[i], p_out_so.utf8().get_data());
			List<String> args;
			args.push_back("--edition");
			args.push_back("2021");
			args.push_back("--crate-type");
			args.push_back("cdylib");
			args.push_back("-C");
			args.push_back("opt-level=2");
			args.push_back(rpath);
			args.push_back("-o");
			args.push_back(p_out_so);
			String out;
			int rc = 0;
			Error err = OS::execute(rustc_bin, args, &out, &rc, true);
			if (!out.strip_edges().is_empty()) {
				OS::printerr("%s\n", out.utf8().get_data());
			}
			return err == OK && rc == 0 && FileAccess::exists(p_out_so);
		}
	}

	// 4. Nim (game.nim / src/game.nim)
	const char* nim_cands[] = { "game.nim", "src/game.nim" };
	for (size_t i = 0; i < sizeof(nim_cands) / sizeof(nim_cands[0]); i++) {
		String npath = p_clean_dir.path_join(nim_cands[i]);
		if (FileAccess::exists(npath)) {
			r_attempted = true;
			OS::print("Building Nim C-ABI module (%s) -> %s ...\n",
				nim_cands[i], p_out_so.utf8().get_data());
			List<String> args;
			args.push_back("c");
			args.push_back("--app:lib");
			args.push_back("--passC:-I" + p_engine_root);
			args.push_back("-o:" + p_out_so);
			args.push_back(npath);
			String out;
			int rc = 0;
			Error err = OS::execute("nim", args, &out, &rc, true);
			if (!out.strip_edges().is_empty()) {
				OS::printerr("%s\n", out.utf8().get_data());
			}
			return err == OK && rc == 0 && FileAccess::exists(p_out_so);
		}
	}

	// 5. C3 (game.c3 / src/game.c3)
	const char* c3_cands[] = { "game.c3", "src/game.c3" };
	for (size_t i = 0; i < sizeof(c3_cands) / sizeof(c3_cands[0]); i++) {
		String cpath = p_clean_dir.path_join(c3_cands[i]);
		if (FileAccess::exists(cpath)) {
			r_attempted = true;
			OS::print("Building C3 C-ABI module (%s) -> %s ...\n",
				c3_cands[i], p_out_so.utf8().get_data());
			String out_stem = p_out_so.get_basename();
			List<String> args;
			args.push_back("dynamic-lib");
			args.push_back(cpath);
			args.push_back("-o");
			args.push_back(out_stem);
			String out;
			int rc = 0;
			Error err = OS::execute("c3c", args, &out, &rc, true);
			if (!out.strip_edges().is_empty()) {
				OS::printerr("%s\n", out.utf8().get_data());
			}
			return err == OK && rc == 0 && FileAccess::exists(p_out_so);
		}
	}

	return false;
}

// SDK Precompiled Header Cache & C/C++ Project Builder

bool build_project(const String& p_project_dir, const String& p_project_name)
{
	if (!host_supports_cpp_builds()) {
		OS::printerr("GameModule::build_project: On-device C++ compilation is not available on this platform.\n");
		return false;
	}
	String base_cwd = Main::get_initial_launch_cwd().is_empty() ? OS::get_cwd() : Main::get_initial_launch_cwd();
	String target_dir = p_project_dir.strip_edges();
	if (target_dir.is_empty()) {
		target_dir = base_cwd;
	} else if (target_dir.is_relative_path()) {
		target_dir = base_cwd.path_join(target_dir);
	}
	String clean_dir = target_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir)) {
		OS::printerr("GameModule::build_project: Project directory does not exist: %s\n",
			clean_dir.utf8().get_data());
		return false;
	}

	String vltr_path = clean_dir.path_join("project.vltr");
	if (!FileAccess::exists(vltr_path)) {
		VoltaireProjectFile pf;
		String title = p_project_name.strip_edges();
		if (title.is_empty()) {
			title = clean_dir.get_file();
		}
		vltr_project_init(&pf, title.utf8().get_data(), "res://main.vscn");
		pf.header.flags |= PROJECT_FLAG_USE_3D;
		Ref<FileAccess> vfa = FileAccess::open(vltr_path, FileAccess::WRITE);
		if (vfa.is_valid()) {
			vfa->store_buffer(reinterpret_cast<const uint8_t*>(&pf), sizeof(VoltaireProjectFile));
			vfa->close();
			OS::print("Wrote %s\n", vltr_path.utf8().get_data());
		}
	}

	String engine_root = detect_engine_root();
	if (engine_root.is_empty()) {
		OS::printerr("GameModule::build_project: Could not locate Voltaire engine root. Set VOLTAIRE_ROOT.\n");
		return false;
	}
	String out_dir = clean_dir.path_join("bin");
#if defined(WINDOWS_ENABLED)
	String out_so = out_dir.path_join("game.dll");
#elif defined(MACOS_ENABLED)
	String out_so = out_dir.path_join("libgame.dylib");
#else
	String out_so = out_dir.path_join("libgame.so");
#endif

	Vector<String> sources;
	_collect_game_cpp_sources_dir(clean_dir, false, sources);
	_collect_game_cpp_sources_dir(clean_dir.path_join("src"), true, sources);
	if (sources.is_empty()) {
		bool foreign_attempted = false;
		bool foreign_ok = try_build_foreign_c_abi_project(clean_dir, engine_root, out_so, foreign_attempted);
		if (foreign_attempted) {
			if (foreign_ok) {
				OS::print("Built %s\n", out_so.utf8().get_data());
			}
			return foreign_ok;
		}
		OS::print("No C/C++ or C-ABI module sources found in %s; nothing to compile yet.\n",
			clean_dir.utf8().get_data());
		return true;
	}
	bool any_cpp = false;
	for (int i = 0; i < sources.size(); i++) {
		if (!sources[i].to_lower().ends_with(".c")) {
			any_cpp = true;
			break;
		}
	}

	String raw_cxxflags;
	String ninja_cxx;
	String ninja_path = engine_root.path_join("build/voltaire.ninja");
	if (FileAccess::exists(ninja_path)) {
		Ref<FileAccess> nfa = FileAccess::open(ninja_path, FileAccess::READ);
		if (nfa.is_valid()) {
			while (!nfa->eof_reached()) {
				String ln = nfa->get_line().strip_edges();
				if (raw_cxxflags.is_empty() &&
					(ln.begins_with("cxxflags_voltaire_editor_") ||
						ln.begins_with("cxxflags_voltaire_debug_") ||
						ln.begins_with("cxxflags_voltaire_template_debug_"))) {
					int eq = ln.find("=");
					if (eq >= 0) {
						raw_cxxflags = ln.substr(eq + 1).strip_edges();
					}
				} else if (ninja_cxx.is_empty() && ln.begins_with("command = ") &&
						   (ln.contains("$cxxflags ") || ln.contains("$cxxflags_voltaire_"))) {
					String cmd_rhs = ln.substr(10).strip_edges();
					int sp = cmd_rhs.find(" ");
					if (sp > 0) {
						String cand_cc = cmd_rhs.substr(0, sp).strip_edges();
						if (!cand_cc.begins_with("$")) {
							ninja_cxx = cand_cc;
						}
					}
				}
				if (!raw_cxxflags.is_empty() && !ninja_cxx.is_empty()) {
					break;
				}
			}
		}
	}

	String cxx_bin = OS::get_environment("VOLTAIRE_CXX").strip_edges();
	if (cxx_bin.is_empty() && !ninja_cxx.is_empty()) {
		cxx_bin = ninja_cxx;
	}
	if (cxx_bin.is_empty()) {
		cxx_bin = OS::get_environment("CXX").strip_edges();
	}

	bool use_msvc_cl = false;
#if defined(WINDOWS_ENABLED)
	{
		String low_cc = cxx_bin.to_lower();
		if (low_cc == "cl" || low_cc == "cl.exe" || low_cc.ends_with("/cl.exe") ||
			low_cc.ends_with("\\cl.exe") || (cxx_bin.is_empty() && raw_cxxflags.begins_with("/"))) {
			use_msvc_cl = true;
		}
	}
#endif
	if (cxx_bin.is_empty()) {
		if (use_msvc_cl) {
			cxx_bin = "cl";
		} else {
#if defined(MACOS_ENABLED)
			cxx_bin = "clang++";
#else
			cxx_bin = "g++";
#endif
		}
	}
#if defined(UNIX_ENABLED) && !defined(MACOS_ENABLED)
	if (cxx_bin == "g++") {
		List<String> ver_args;
		ver_args.push_back("--version");
		String ver_out;
		int vrc = 0;
		if (OS::execute("g++", ver_args, &ver_out, &vrc, false) != OK || vrc != 0) {
			cxx_bin = "clang++";
		}
	}
#endif
	const bool is_clang = !use_msvc_cl && cxx_bin.to_lower().contains("clang");

	Vector<String> sdk_flags;
	if (!raw_cxxflags.is_empty()) {
		Vector<String> parsed_tokens;
		_split_ninja_shell_flags(raw_cxxflags, parsed_tokens);
		for (int i = 0; i < parsed_tokens.size(); i++) {
			const String& tok = parsed_tokens[i];
			if (use_msvc_cl) {
				if (tok.begins_with("/I") || tok.begins_with("-I") || tok == "/Zi" ||
					tok == "/Z7" || tok.begins_with("/Fd")) {
					continue;
				}
			} else {
				if (tok.begins_with("-I") || tok == "-g" || tok == "-gdwarf-4" || tok == "-g2") {
					continue;
				}
			}
			sdk_flags.push_back(tok);
		}
	} else if (use_msvc_cl) {
		sdk_flags.push_back("/nologo");
		sdk_flags.push_back("/std:c++17");
		sdk_flags.push_back("/O2");
		sdk_flags.push_back("/w");
		sdk_flags.push_back("/EHsc-");
		sdk_flags.push_back("/GR");
		sdk_flags.push_back("/MD");
		sdk_flags.push_back("/DVOLTAIRE_BUILD");
		sdk_flags.push_back("/DNDEBUG");
		sdk_flags.push_back("/DTHREADS_ENABLED");
		sdk_flags.push_back("/DTOOLS_ENABLED");
		sdk_flags.push_back("/DDEBUG_ENABLED");
		sdk_flags.push_back("/DWINDOWS_ENABLED");
#if defined(REAL_T_IS_DOUBLE)
		sdk_flags.push_back("/DREAL_T_IS_DOUBLE");
#endif
	} else {
		sdk_flags.push_back("-std=gnu++17");
		sdk_flags.push_back("-O2");
		sdk_flags.push_back("-w");
		sdk_flags.push_back("-fno-exceptions");
		sdk_flags.push_back("-DVOLTAIRE_BUILD");
		sdk_flags.push_back("-DNDEBUG");
		sdk_flags.push_back("-DTHREADS_ENABLED");
		sdk_flags.push_back("-DTOOLS_ENABLED");
		sdk_flags.push_back("-DDEBUG_ENABLED");
#if defined(MACOS_ENABLED)
		sdk_flags.push_back("-DMACOS_ENABLED");
		sdk_flags.push_back("-DUNIX_ENABLED");
#elif defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-DWINDOWS_ENABLED");
#else
		sdk_flags.push_back("-DLINUXBSD_ENABLED");
		sdk_flags.push_back("-DUNIX_ENABLED");
#endif
#if defined(REAL_T_IS_DOUBLE)
		sdk_flags.push_back("-DREAL_T_IS_DOUBLE");
#endif
	}

	if (use_msvc_cl) {
		sdk_flags.push_back("/DVOLTAIRE_GAME_MODULE");
		sdk_flags.push_back("/I" + engine_root);
		sdk_flags.push_back("/I" + engine_root.path_join("thirdparty/zlib"));
		sdk_flags.push_back("/I" + engine_root.path_join("platform/windows"));
	} else {
		sdk_flags.push_back("-g0");
#if !defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-fPIC");
#endif
#if defined(MACOS_ENABLED)
		if (!sdk_flags.has("-arch")) {
#if defined(__aarch64__) || defined(_M_ARM64)
			sdk_flags.push_back("-arch");
			sdk_flags.push_back("arm64");
#elif defined(__x86_64__) || defined(_M_X64)
			sdk_flags.push_back("-arch");
			sdk_flags.push_back("x86_64");
#endif
		}
#endif
		sdk_flags.push_back("-DVOLTAIRE_GAME_MODULE");
		sdk_flags.push_back("-I" + engine_root);
		sdk_flags.push_back("-I" + engine_root.path_join("thirdparty/zlib"));
#if defined(LINUXBSD_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/linuxbsd"));
#elif defined(MACOS_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/macos"));
#elif defined(WINDOWS_ENABLED)
		sdk_flags.push_back("-I" + engine_root.path_join("platform/windows"));
#endif
	}

	uint64_t h = 14695981039346656037ULL;
	h = _fnv1a_mix_str(h, cxx_bin);
	for (int i = 0; i < sdk_flags.size(); i++) {
		h = _fnv1a_mix_str(h, sdk_flags[i]);
	}
	static const char* const k_sdk_headers[] = {
		"core/voltaire_c.h",
		"core/voltaire_game.hh",
		"core/typedefs.hh",
		"core/os/memory.hh",
		"core/os/mutex.hh",
		"core/os/condition_variable.hh",
		"core/templates/list.hh",
		"core/templates/rb_set.hh",
		"core/math/vector2.hh",
		"core/string/ustring.hh",
		"core/math/math_3d.hh",
		"core/templates/hash_map.hh",
		"core/io/resource.hh",
		"core/math/geometry.hh",
		"core/io/ip.hh",
		"core/io/file_access.hh",
		"core/io/net_socket.hh",
		"core/io/packet_peer_udp.hh",
		"core/io/packet_peer_dtls.hh",
		"core/os/os.hh",
		"servers/display/display_text_server.hh",
		"servers/audio_server_enums.hh",
		"servers/rendering/rendering_server_types.hh",
		"servers/rendering/rendering_storage_types.hh",
		"servers/rendering/rendering_scene_cull.hh",
		"servers/rendering/rendering_shader_canvas.hh",
		"servers/rendering/rendering_rd_storage.hh",
		"servers/rendering/rendering_rd_scene.hh",
		"servers/rendering/rendering_forward_rd.hh",
		"servers/xr_camera_physics_servers.hh",
		"servers/physics_backends_2d_3d.hh",
		"servers/resources_2d_3d.hh",
		"servers/resources_meshes_shapes_nav.hh",
		"servers/display/display_server.hh",
		"scene/resources/scene_world_animation_resources.hh",
		"scene/main/scene_node_core.hh",
		"scene/main/scene_viewport_control_base.hh",
		"scene/main/scene_nodes_2d.hh",
		"scene/main/scene_nodes_3d.hh",
		"scene/main/scene_3d_ik_csg_animation.hh",
		"scene/main/scene_gui_widgets.hh",
		"scene/main/scene_gui_editors.hh",
		"scene/main/scene_tree.hh",
	};
	for (size_t i = 0; i < sizeof(k_sdk_headers) / sizeof(k_sdk_headers[0]); i++) {
		String hp = engine_root.path_join(k_sdk_headers[i]);
		uint64_t mt = file_mtime_ns(hp);
		h = _fnv1a_mix_str(h, k_sdk_headers[i]);
		h = _fnv1a_mix_u64(h, mt);
	}
	String sdk_hash_hex = String::num_uint64(h, 16);

	String obj_dir = out_dir.path_join(".obj_" + sdk_hash_hex);
	DirAccess::make_dir_recursive_absolute(obj_dir);

	String sdk_src_hdr = engine_root.path_join("core/voltaire_game.hh");
	String cache_base = _voltaire_sdk_cache_base_dir(out_dir);
	String pch_dir = cache_base.path_join("voltaire_game_sdk_" + sdk_hash_hex);
	String pch_hdr = pch_dir.path_join("core/voltaire_game.hh");
	String pch_gch = pch_hdr + (is_clang ? ".pch" : ".gch");
	bool has_pch = any_cpp && !use_msvc_cl && FileAccess::exists(pch_gch);
	if (any_cpp && !use_msvc_cl && !has_pch && FileAccess::exists(sdk_src_hdr)) {
		DirAccess::make_dir_recursive_absolute(pch_dir.path_join("core"));
		String hdr_contents = FileAccess::get_file_as_string(sdk_src_hdr);
		{
			Ref<FileAccess> pfa = FileAccess::open(pch_hdr, FileAccess::WRITE);
			if (pfa.is_valid()) {
				pfa->store_string(hdr_contents);
				pfa->close();
			}
		}
		OS::print("Caching Voltaire Game SDK precompiled header (%s) ...\n",
			sdk_hash_hex.utf8().get_data());
		String tmp_gch = pch_gch + ".tmp_" + itos(OS::get_process_id());
		List<String> pch_args;
		pch_args.push_back("-x");
		pch_args.push_back("c++-header");
		for (int i = 0; i < sdk_flags.size(); i++) {
			pch_args.push_back(sdk_flags[i]);
		}
		pch_args.push_back(pch_hdr);
		pch_args.push_back("-o");
		pch_args.push_back(tmp_gch);
		String pipe_out;
		int rc = 0;
		Error err = OS::execute(cxx_bin, pch_args, &pipe_out, &rc, true);
		if (err == OK && rc == 0 && FileAccess::exists(tmp_gch)) {
#if defined(WINDOWS_ENABLED)
			std::remove(pch_gch.utf8().get_data());
#endif
			if (std::rename(tmp_gch.utf8().get_data(), pch_gch.utf8().get_data()) == 0) {
				has_pch = true;
			} else {
				std::remove(tmp_gch.utf8().get_data());
				has_pch = FileAccess::exists(pch_gch);
			}
		} else {
			std::remove(tmp_gch.utf8().get_data());
			if (!pipe_out.is_empty()) {
				OS::printerr("%s\n", pipe_out.utf8().get_data());
			}
		}
	}

	uint64_t pch_mtime = has_pch ? file_mtime_ns(pch_gch) : 0;
	const char* obj_ext = use_msvc_cl ? ".obj" : ".o";

	Vector<String> obj_paths;
	Vector<int> dirty_indices;
	uint64_t max_obj_mtime = 0;
	String norm_clean = clean_dir.replace("\\", "/");
	for (int i = 0; i < sources.size(); i++) {
		const String& src = sources[i];
		String norm_src = src.replace("\\", "/");
		String rel = norm_src.begins_with(norm_clean + "/")
						 ? norm_src.substr(norm_clean.length() + 1)
						 : norm_src.get_file();
		String safe_name = rel.replace("/", "__").replace("\\", "__") + obj_ext;
		String obj_path = obj_dir.path_join(safe_name);
		String dep_path = obj_path + ".d";
		obj_paths.push_back(obj_path);

		bool up_to_date = false;
		uint64_t obj_mt = file_mtime_ns(obj_path);
		if (obj_mt > 0) {
			uint64_t src_mt = file_mtime_ns(src);
			if (obj_mt >= src_mt && (pch_mtime == 0 || obj_mt >= pch_mtime) &&
				(use_msvc_cl || _depfile_inputs_up_to_date(dep_path, obj_mt))) {
				up_to_date = true;
				if (obj_mt > max_obj_mtime) {
					max_obj_mtime = obj_mt;
				}
			}
		}
		if (!up_to_date) {
			dirty_indices.push_back(i);
		}
	}

	uint64_t out_so_mt = file_mtime_ns(out_so);
	if (dirty_indices.is_empty() && out_so_mt > 0 && out_so_mt >= max_obj_mtime) {
		OS::print("Up to date: %s\n", out_so.utf8().get_data());
		return true;
	}

	OS::print("Building %s (%d/%d source file(s) changed) ...\n",
		out_so.utf8().get_data(), dirty_indices.size(), sources.size());

	const String cc_bin = derive_c_compiler(cxx_bin, use_msvc_cl);
	for (int d = 0; d < dirty_indices.size(); d++) {
		int idx = dirty_indices[d];
		const String& src = sources[idx];
		const String& obj_path = obj_paths[idx];
		String dep_path = obj_path + ".d";
		const bool is_c_src = src.to_lower().ends_with(".c");

		List<String> c_args;
		if (is_c_src) {
			build_c_compile_args(sdk_flags, use_msvc_cl, clean_dir, src, obj_path, dep_path, c_args);
		} else if (use_msvc_cl) {
			for (int i = 0; i < sdk_flags.size(); i++) {
				c_args.push_back(sdk_flags[i]);
			}
			c_args.push_back("/I" + clean_dir);
			c_args.push_back("/c");
			c_args.push_back(src);
			c_args.push_back("/Fo" + obj_path);
		} else {
			if (has_pch) {
				if (is_clang) {
					c_args.push_back("-include-pch");
					c_args.push_back(pch_gch);
				} else {
					c_args.push_back("-I" + pch_dir);
					c_args.push_back("-include");
					c_args.push_back("core/voltaire_game.hh");
				}
			}
			for (int i = 0; i < sdk_flags.size(); i++) {
				c_args.push_back(sdk_flags[i]);
			}
			c_args.push_back("-I" + clean_dir);
			c_args.push_back("-MMD");
			c_args.push_back("-MF");
			c_args.push_back(dep_path);
			c_args.push_back("-c");
			c_args.push_back(src);
			c_args.push_back("-o");
			c_args.push_back(obj_path);
		}

		String pipe_out;
		int rc = 0;
		Error err = OS::execute(is_c_src ? cc_bin : cxx_bin, c_args, &pipe_out, &rc, true);
		if (!pipe_out.strip_edges().is_empty()) {
			OS::printerr("%s\n", pipe_out.utf8().get_data());
		}
		if (err != OK || rc != 0) {
			std::remove(obj_path.utf8().get_data());
			return false;
		}
	}

	String tmp_so = out_so + ".tmp_" + itos(OS::get_process_id());
	List<String> link_args;
	if (use_msvc_cl) {
		link_args.push_back("/nologo");
		link_args.push_back("/LD");
		for (int i = 0; i < obj_paths.size(); i++) {
			link_args.push_back(obj_paths[i]);
		}
		String implib = OS::get_executable_path().get_base_dir().path_join("voltaire.lib");
		if (FileAccess::exists(implib)) {
			link_args.push_back(implib);
		}
		link_args.push_back("/Fe" + tmp_so);
	} else {
#if defined(MACOS_ENABLED)
		link_args.push_back("-dynamiclib");
		link_args.push_back("-Wl,-undefined,dynamic_lookup");
#if defined(__aarch64__) || defined(_M_ARM64)
		link_args.push_back("-arch");
		link_args.push_back("arm64");
#elif defined(__x86_64__) || defined(_M_X64)
		link_args.push_back("-arch");
		link_args.push_back("x86_64");
#endif
#elif defined(WINDOWS_ENABLED)
		link_args.push_back("-shared");
#else
		link_args.push_back("-shared");
		link_args.push_back("-fPIC");
#endif
		for (int i = 0; i < obj_paths.size(); i++) {
			link_args.push_back(obj_paths[i]);
		}
#if defined(WINDOWS_ENABLED)
		String mingw_implib =
			OS::get_executable_path().get_base_dir().path_join("libvoltaire.dll.a");
		if (FileAccess::exists(mingw_implib)) {
			link_args.push_back(mingw_implib);
		}
#endif
		link_args.push_back("-o");
		link_args.push_back(tmp_so);
	}

	String link_out;
	int link_rc = 0;
	Error link_err = OS::execute(any_cpp ? cxx_bin : cc_bin, link_args, &link_out, &link_rc, true);
	if (!link_out.strip_edges().is_empty()) {
		OS::printerr("%s\n", link_out.utf8().get_data());
	}
	if (link_err != OK || link_rc != 0 || !FileAccess::exists(tmp_so)) {
		std::remove(tmp_so.utf8().get_data());
		return false;
	}
#if defined(WINDOWS_ENABLED)
	std::remove(out_so.utf8().get_data());
#endif
	if (std::rename(tmp_so.utf8().get_data(), out_so.utf8().get_data()) != 0) {
		std::remove(tmp_so.utf8().get_data());
		OS::printerr("GameModule::build_project: Failed to move %s into place.\n",
			out_so.utf8().get_data());
		return false;
	}

	OS::print("Built %s\n", out_so.utf8().get_data());
	return true;
}
} // namespace GameModule

// ---------------------------------------------------------------------------
// GameplayRuntime: SceneTree Lifecycle Hook Wiring
// ---------------------------------------------------------------------------

namespace GameplayRuntime
{
static void _on_scene_node_destroyed(Node* p_node)
{
	LuaScripting::on_node_destroyed(p_node);
	VoltaireCApi::on_node_destroyed(p_node);
}

static void _on_scene_clear_runtime()
{
	LuaScripting::stop_all();
	VoltaireCApi::reset_session();
}

void install_scene_hooks()
{
	Node::set_runtime_script_hooks(
		&_on_scene_node_destroyed,
		&LuaScripting::is_lua_node_script,
		&LuaScripting::notify_node);
	SceneTree::set_clear_runtime_hook(&_on_scene_clear_runtime);
}
} // namespace GameplayRuntime
