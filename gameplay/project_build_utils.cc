/**************************************************************************/
/*  project_build_utils.cc                                                */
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

#include <cstdio>
#include <cstdlib>
#include <cstring>

#if defined(UNIX_ENABLED) || defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#include <sys/stat.h>
#endif
#if defined(WINDOWS_ENABLED) || defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include "gameplay/project_build_utils.hh"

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
	found = probe_upwards(OS::_initial_launch_cwd);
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
	String base_cwd = OS::_initial_launch_cwd.is_empty() ? OS::get_cwd() : OS::_initial_launch_cwd;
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
		"core/primitives.hh",
		"core/version_generated.gen.h",
		"core/voltaire_c.h",
		"core/typedefs.hh",
		"core/os/memory.hh",
		"core/templates/list.hh",
		"core/templates/rb_set.hh",
		"core/templates/ref_counted.hh",
		"core/string/ustring.hh",
		"core/os/mutex.hh",
		"core/os/time.hh",
		"core/math/vector2.hh",
		"core/os/condition_variable.hh",
		"core/math/math_3d.hh",
		"core/templates/hash_map.hh",
		"core/math/geometry.hh",
		"core/io/ip.hh",
		"core/io/file_access.hh",
		"core/io/resource.hh",
		"core/io/resource_io.hh",
		"core/io/net_socket.hh",
		"core/os/os.hh",
		"servers/display/display_enums.hh",
		"servers/rendering/rendering_enums.hh",
		"servers/audio_server.hh",
		"servers/text_server.hh",
		"servers/resources_data.hh",
		"servers/resources_visual.hh",
		"servers/rendering/rendering_server_types.hh",
		"servers/navigation_servers.hh",
		"servers/physics_2d.hh",
		"servers/physics_3d.hh",
		"servers/display/display_window_server.hh",
		"servers/xr_camera_servers.hh",
		"servers/rendering/rendering_storage_types.hh",
		"servers/rendering/rendering_scene_cull.hh",
		"servers/rendering/rendering_shader_canvas.hh",
		"servers/rendering/rendering_rd_storage.hh",
		"servers/rendering/rendering_rd_scene.hh",
		"servers/rendering/rendering_forward_rd.hh",
		"servers/display/display_server.hh",
		"scene/theme/default_theme_assets.gen.h",
		"scene/resources/scene_world_animation_resources.hh",
		"scene/main/scene_node_core.hh",
		"scene/main/scene_nodes_2d.hh",
		"scene/main/scene_nodes_3d.hh",
		"scene/main/scene_gui_widgets.hh",
		"scene/main/scene_gui_editors.hh",
		"scene/main/scene_tree.hh",
		"core/voltaire_game.hh",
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
// ProjectBuild: Project File Metadata, Build Scripts & Starter Templates
// ---------------------------------------------------------------------------

namespace ProjectBuild
{

bool read_voltaire_project(const String& p_dir, VoltaireProjectFile* r_out)
{
	if (!r_out) {
		return false;
	}
	String proj_file = p_dir.path_join("project.vltr");
	Ref<FileAccess> fa = FileAccess::open(proj_file, FileAccess::READ);
	if (fa.is_null() || fa->get_length() < (int64_t)sizeof(VoltaireProjectFile)) {
		return false;
	}
	fa->get_buffer((uint8_t*)r_out, sizeof(VoltaireProjectFile));
	return vltr_project_valid(r_out);
}

String read_project_name(const String& p_dir)
{
	VoltaireProjectFile proj;
	if (read_voltaire_project(p_dir, &proj) && proj.config.project_name[0] != '\0') {
		return String::utf8(proj.config.project_name);
	}
	String fallback = p_dir.get_file();
	return fallback.is_empty() ? p_dir : fallback;
}

bool ensure_project_build_script(const String& p_project_dir, const String& p_project_name)
{
	(void)p_project_name;
	if (p_project_dir.is_empty() || p_project_dir.begins_with("res://")) {
		return false;
	}
	String clean_dir = p_project_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir)) {
		return false;
	}

	String raw_root = GameModule::detect_engine_root();
	String sh_root = raw_root.replace("\\", "/").replace("\"", "\\\"");
	String bat_root = raw_root.replace("/", "\\").replace("\"", "");
	bool wrote_any = false;

	String sh_path = clean_dir.path_join("build_game.sh");
	bool write_sh = !FileAccess::exists(sh_path);
	if (!write_sh) {
		String existing = FileAccess::get_file_as_string(sh_path);
		if (existing.contains("on a single low-priority CPU core.") || existing.contains("python3 - ")) {
			write_sh = true;
		}
	}
	if (write_sh) {
		Ref<FileAccess> fa = FileAccess::open(sh_path, FileAccess::WRITE);
		if (fa.is_valid()) {
			String sh_txt =
				"#!/bin/sh\n"
				"# Compiles C++ game module sources in this Voltaire project (Linux, macOS, *BSD & MSYS2).\n"
				"# Delegates to Voltaire's built-in incremental + precompiled-SDK builder (--build-game).\n"
				"set -eu\n\n"
				"SCRIPT_DIR=\"$(CDPATH= cd -- \"$(dirname -- \"$0\")\" && pwd)\"\n"
				"DEFAULT_VOLTAIRE_ROOT=\"" + sh_root + "\"\n"
				"ROOT_DIR=\"${VOLTAIRE_ROOT:-${DEFAULT_VOLTAIRE_ROOT}}\"\n"
				"if [ -z \"${ROOT_DIR}\" ] || [ ! -d \"${ROOT_DIR}\" ]; then\n"
				"    ROOT_DIR=\"$(CDPATH= cd -- \"${SCRIPT_DIR}/../..\" && pwd)\"\n"
				"fi\n\n"
				"for CAND in \"${VOLTAIRE_BIN:-}\" \\\n"
				"    \"${ROOT_DIR}\"/bin/*/editor/voltaire \\\n"
				"    \"${ROOT_DIR}\"/bin/*/editor/voltaire.exe \\\n"
				"    \"${ROOT_DIR}\"/bin/*/editor/Voltaire.app/Contents/MacOS/* \\\n"
				"    \"${ROOT_DIR}\"/bin/*/debug/voltaire \\\n"
				"    \"${ROOT_DIR}\"/bin/*/template_debug/voltaire; do\n"
				"    if [ -n \"${CAND}\" ] && [ -f \"${CAND}\" ] && [ -x \"${CAND}\" ]; then\n"
				"        if grep -aq -- \"--build-game\" \"${CAND}\" 2>/dev/null || strings \"${CAND}\" 2>/dev/null | grep -q -- \"--build-game\"; then\n"
				"            VOLTAIRE_ROOT=\"${ROOT_DIR}\" exec \"${CAND}\" --build-game \"${SCRIPT_DIR}\"\n"
				"        fi\n"
				"    fi\n"
				"done\n\n"
				"mkdir -p \"${SCRIPT_DIR}/bin\"\n"
				"UNAME_S=\"$(uname -s 2>/dev/null || echo Linux)\"\n"
				"case \"${UNAME_S}\" in\n"
				"    Darwin*)\n"
				"        CXX_BIN=\"${CXX:-clang++}\"; PLAT_DEF=\"-DMACOS_ENABLED -DUNIX_ENABLED\"\n"
				"        PLAT_INC=\"-I${ROOT_DIR}/platform/macos\"; SHARED_FLAGS=\"-dynamiclib -Wl,-undefined,dynamic_lookup -fPIC\"\n"
				"        OUT_LIB=\"${SCRIPT_DIR}/bin/libgame.dylib\" ;;\n"
				"    MINGW*|MSYS*|CYGWIN*)\n"
				"        CXX_BIN=\"${CXX:-g++}\"; PLAT_DEF=\"-DWINDOWS_ENABLED\"\n"
				"        PLAT_INC=\"-I${ROOT_DIR}/platform/windows\"; SHARED_FLAGS=\"-shared\"\n"
				"        OUT_LIB=\"${SCRIPT_DIR}/bin/game.dll\" ;;\n"
				"    *)\n"
				"        if [ -n \"${CXX:-}\" ]; then CXX_BIN=\"${CXX}\"; elif command -v g++ >/dev/null 2>&1; then CXX_BIN=\"g++\"; else CXX_BIN=\"clang++\"; fi\n"
				"        PLAT_DEF=\"-DLINUXBSD_ENABLED -DUNIX_ENABLED\"\n"
				"        PLAT_INC=\"-I${ROOT_DIR}/platform/linuxbsd\"; SHARED_FLAGS=\"-shared -fPIC\"\n"
				"        OUT_LIB=\"${SCRIPT_DIR}/bin/libgame.so\" ;;\n"
				"esac\n"
				"set --\n"
				"for SRC in \"${SCRIPT_DIR}\"/*.cc \"${SCRIPT_DIR}\"/*.cpp \"${SCRIPT_DIR}\"/src/*.cc \"${SCRIPT_DIR}\"/src/*.cpp \"${SCRIPT_DIR}\"/src/*/*.cc \"${SCRIPT_DIR}\"/src/*/*.cpp; do\n"
				"    [ -f \"${SRC}\" ] && set -- \"$@\" \"${SRC}\"\n"
				"done\n"
				"[ \"$#\" -eq 0 ] && { echo \"No C++ sources found in ${SCRIPT_DIR}.\"; exit 0; }\n"
				"\"${CXX_BIN}\" -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED \\\n"
				"    -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE ${PLAT_DEF} -I\"${ROOT_DIR}\" ${PLAT_INC} -I\"${SCRIPT_DIR}\" \\\n"
				"    ${SHARED_FLAGS} \"$@\" -o \"${OUT_LIB}\"\n"
				"echo \"Built ${OUT_LIB}\"\n";
			fa->store_string(sh_txt);
			fa->close();
#if defined(UNIX_ENABLED)
			FileAccess::set_unix_permissions(sh_path, 0755);
#endif
			wrote_any = true;
		}
	}

	String bat_path = clean_dir.path_join("build_game.bat");
	if (!FileAccess::exists(bat_path)) {
		Ref<FileAccess> bfa = FileAccess::open(bat_path, FileAccess::WRITE);
		if (bfa.is_valid()) {
			String bat_txt =
				"@echo off\r\n"
				"setlocal EnableExtensions EnableDelayedExpansion\r\n"
				"if \"%~1\"==\"--editor-bg\" (\r\n"
				"    set \"VOLTAIRE_BIN=%~2\"\r\n"
				"    call \"%~f0\" > \"%~3\" 2>&1\r\n"
				"    > \"%~4\" echo !ERRORLEVEL!\r\n"
				"    exit /b !ERRORLEVEL!\r\n"
				")\r\n"
				"set \"SCRIPT_DIR=%~dp0\"\r\n"
				"if \"%SCRIPT_DIR:~-1%\"==\"\\\" set \"SCRIPT_DIR=%SCRIPT_DIR:~0,-1%\"\r\n"
				"set \"DEFAULT_VOLTAIRE_ROOT=" + bat_root + "\"\r\n"
				"if defined VOLTAIRE_ROOT (set \"ROOT_DIR=%VOLTAIRE_ROOT%\") else (set \"ROOT_DIR=%DEFAULT_VOLTAIRE_ROOT%\")\r\n"
				"if not exist \"%ROOT_DIR%\\core\\voltaire_c.h\" for %%I in (\"%SCRIPT_DIR%\\..\\..\") do set \"ROOT_DIR=%%~fI\"\r\n"
				"if defined VOLTAIRE_BIN if exist \"%VOLTAIRE_BIN%\" (\r\n"
				"    \"%VOLTAIRE_BIN%\" --build-game \"%SCRIPT_DIR%\"\r\n"
				"    exit /b !ERRORLEVEL!\r\n"
				")\r\n"
				"for %%A in (x86_64 arm64 x86_32 arm32) do for %%C in (editor debug template_debug) do for %%E in (voltaire.console.exe voltaire.exe) do (\r\n"
				"    if exist \"%ROOT_DIR%\\bin\\%%A\\%%C\\%%E\" (\r\n"
				"        \"%ROOT_DIR%\\bin\\%%A\\%%C\\%%E\" --build-game \"%SCRIPT_DIR%\"\r\n"
				"        exit /b !ERRORLEVEL!\r\n"
				"    )\r\n"
				")\r\n"
				"if not exist \"%SCRIPT_DIR%\\bin\" mkdir \"%SCRIPT_DIR%\\bin\"\r\n"
				"set \"SRCS=\"\r\n"
				"for %%F in (\"%SCRIPT_DIR%\\*.cc\" \"%SCRIPT_DIR%\\*.cpp\") do set \"SRCS=!SRCS! \"%%~fF\"\"\r\n"
				"if exist \"%SCRIPT_DIR%\\src\" for /r \"%SCRIPT_DIR%\\src\" %%F in (*.cc *.cpp) do set \"SRCS=!SRCS! \"%%~fF\"\"\r\n"
				"if \"!SRCS!\"==\"\" (echo No C++ sources found in %SCRIPT_DIR%. & exit /b 0)\r\n"
				"where g++ >nul 2>&1 && (g++ -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE -DWINDOWS_ENABLED -I\"%ROOT_DIR%\" -I\"%ROOT_DIR%\\platform\\windows\" -I\"%SCRIPT_DIR%\" -shared !SRCS! -o \"%SCRIPT_DIR%\\bin\\game.dll\" & exit /b !ERRORLEVEL!)\r\n"
				"where clang++ >nul 2>&1 && (clang++ -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE -DWINDOWS_ENABLED -I\"%ROOT_DIR%\" -I\"%ROOT_DIR%\\platform\\windows\" -I\"%SCRIPT_DIR%\" -shared !SRCS! -o \"%SCRIPT_DIR%\\bin\\game.dll\" & exit /b !ERRORLEVEL!)\r\n"
				"where cl >nul 2>&1 && (cl /nologo /std:c++17 /O2 /w /EHsc- /GR /MD /DNDEBUG /DTOOLS_ENABLED /DDEBUG_ENABLED /DVOLTAIRE_BUILD /DVOLTAIRE_GAME_MODULE /DWINDOWS_ENABLED /I\"%ROOT_DIR%\" /I\"%ROOT_DIR%\\platform\\windows\" /I\"%SCRIPT_DIR%\" /LD !SRCS! /Fe:\"%SCRIPT_DIR%\\bin\\game.dll\" & exit /b !ERRORLEVEL!)\r\n"
				"echo Error: Could not find voltaire.exe or a C++ compiler (g++, clang++, or cl.exe).\r\n"
				"exit /b 1\r\n";
			bfa->store_string(bat_txt);
			bfa->close();
			wrote_any = true;
		}
	}
	return wrote_any;
}

bool project_has_cpp_sources(const String& p_clean_dir)
{
	if (FileAccess::exists(p_clean_dir.path_join("game.cc")) ||
		FileAccess::exists(p_clean_dir.path_join("game.cpp")) ||
		FileAccess::exists(p_clean_dir.path_join("game.c")) ||
		FileAccess::exists(p_clean_dir.path_join("Cargo.toml")) ||
		FileAccess::exists(p_clean_dir.path_join("build.zig"))) {
		return true;
	}
	const String dirs_to_check[2] = { p_clean_dir, p_clean_dir.path_join("src") };
	for (int d = 0; d < 2; d++) {
		if (!DirAccess::dir_exists_absolute(dirs_to_check[d])) {
			continue;
		}
		Ref<DirAccess> da = DirAccess::open(dirs_to_check[d]);
		if (da.is_null()) {
			continue;
		}
		da->list_dir_begin();
		String item = da->get_next();
		while (!item.is_empty()) {
			if (!da->current_is_dir() && is_native_module_source_name(item.to_lower())) {
				da->list_dir_end();
				return true;
			}
			item = da->get_next();
		}
		da->list_dir_end();
	}
	return false;
}

bool ensure_project_starter_game_source(const String& p_project_dir, const String& p_project_name)
{
	if (p_project_dir.is_empty() || p_project_dir.begins_with("res://")) {
		return false;
	}
	String clean_dir = p_project_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir) ||
		!FileAccess::exists(clean_dir.path_join("project.vltr"))) {
		return false;
	}
	if (project_has_cpp_sources(clean_dir)) {
		return false;
	}

	String game_cpp_path = clean_dir.path_join("game.cc");
	Ref<FileAccess> fa = FileAccess::open(game_cpp_path, FileAccess::WRITE);
	if (fa.is_null()) {
		return false;
	}

	String proj_title = p_project_name.strip_edges();
	if (proj_title.is_empty()) {
		proj_title = read_project_name(clean_dir);
	}
	if (proj_title.is_empty()) {
		proj_title = clean_dir.get_file();
	}
	String escaped_title = proj_title.replace("\\", "\\\\").replace("\"", "\\\"");

	String content =
		"// " + proj_title + " - Voltaire Engine C++ Game Module (2D + 3D Starter)\n"
		"// Compile with: ./build_game.sh (Linux/macOS/BSD) or build_game.bat (Windows)\n"
		"\n"
		"// ===========================================================================\n"
		"// Voltaire Public Game SDK Header (Core, Display, Audio, Physics & SceneTree)\n"
		"// ===========================================================================\n"
		"#include \"core/voltaire_game.hh\"\n"
		"\n"
		"// ===========================================================================\n"
		"// Starter Sample: 3D Third-Person Cube + 2D Canvas Node & HUD\n"
		"// ===========================================================================\n"
		"namespace {\n"
		"\n"
		"constexpr float ARENA_W = 1152.0f;\n"
		"constexpr float ARENA_H = 648.0f;\n"
		"constexpr float FLOOR_HALF_EXTENT = 6.5f;\n"
		"constexpr float CUBE_REST_Y = 0.5f;\n"
		"\n"
		"double g_elapsed = 0.0;\n"
		"\n"
		"// 3D scene nodes & third-person controller state\n"
		"Node3D* g_world_3d = nullptr;\n"
		"MeshInstance3D* g_cube_3d = nullptr;\n"
		"Camera3D* g_camera_3d = nullptr;\n"
		"float g_cam_yaw = 0.0f;\n"
		"float g_cube_vel_y = 0.0f;\n"
		"\n"
		"// 2D canvas nodes\n"
		"Node2D* g_player_2d = nullptr;\n"
		"Node2D* g_hud_2d = nullptr;\n"
		"\n"
		"// ---------------------------------------------------------------------------\n"
		"// 3D Example: Third-person cube movement (WASD), camera orbit (Q/E) & hop (Space)\n"
		"// ---------------------------------------------------------------------------\n"
		"void on_cube_3d_physics(Node* p_node, double p_delta, void* p_ud) {\n"
		"\t(void)p_ud;\n"
		"\tNode3D* self = static_cast<Node3D*>(p_node);\n"
		"\tconst float dt = static_cast<float>(CLAMP(p_delta, 0.0, 0.05));\n"
		"\n"
		"\tVector3 move_input;\n"
		"\tbool want_jump = false;\n"
		"\tif (Input::is_initialized()) {\n"
		"\t\tif (Input::is_key_pressed(Key::Q)) {\n"
		"\t\t\tg_cam_yaw += 1.9f * dt;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::E)) {\n"
		"\t\t\tg_cam_yaw -= 1.9f * dt;\n"
		"\t\t}\n"
		"\t\tconst Vector3 forward(-std::sin(g_cam_yaw), 0.0f, -std::cos(g_cam_yaw));\n"
		"\t\tconst Vector3 right(std::cos(g_cam_yaw), 0.0f, -std::sin(g_cam_yaw));\n"
		"\t\tif (Input::is_key_pressed(Key::W)) {\n"
		"\t\t\tmove_input += forward;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::S)) {\n"
		"\t\t\tmove_input -= forward;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::A)) {\n"
		"\t\t\tmove_input -= right;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::D)) {\n"
		"\t\t\tmove_input += right;\n"
		"\t\t}\n"
		"\t\twant_jump = Input::is_key_pressed(Key::SPACE);\n"
		"\t}\n"
		"\n"
		"\tVector3 pos = self->get_position();\n"
		"\tif (move_input.length_squared() > 0.0001f) {\n"
		"\t\tmove_input = move_input.normalized();\n"
		"\t\tpos += move_input * (5.5f * dt);\n"
		"\t\tpos.x = CLAMP(pos.x, -FLOOR_HALF_EXTENT, FLOOR_HALF_EXTENT);\n"
		"\t\tpos.z = CLAMP(pos.z, -FLOOR_HALF_EXTENT, FLOOR_HALF_EXTENT);\n"
		"\t\tconst float facing_yaw = std::atan2(-move_input.x, -move_input.z);\n"
		"\t\tself->set_rotation(Vector3(0.0f, facing_yaw, 0.0f));\n"
		"\t}\n"
		"\n"
		"\tif (pos.y <= CUBE_REST_Y + 0.001f && want_jump) {\n"
		"\t\tg_cube_vel_y = 5.8f;\n"
		"\t}\n"
		"\tg_cube_vel_y -= 16.5f * dt;\n"
		"\tpos.y += g_cube_vel_y * dt;\n"
		"\tif (pos.y < CUBE_REST_Y) {\n"
		"\t\tpos.y = CUBE_REST_Y;\n"
		"\t\tg_cube_vel_y = 0.0f;\n"
		"\t}\n"
		"\tself->set_position(pos);\n"
		"\n"
		"\tif (g_camera_3d && g_camera_3d->is_inside_tree()) {\n"
		"\t\tconst Vector3 cam_offset(std::sin(g_cam_yaw) * 6.0f, 3.4f, std::cos(g_cam_yaw) * 6.0f);\n"
		"\t\tconst Vector3 desired_cam = pos + cam_offset;\n"
		"\t\tconst float follow = 1.0f - std::exp(-10.0f * dt);\n"
		"\t\tconst Vector3 cam_pos = g_camera_3d->get_position().lerp(desired_cam, follow);\n"
		"\t\tg_camera_3d->look_at_from_position(cam_pos, pos + Vector3(0.0f, 0.35f, 0.0f));\n"
		"\t}\n"
		"}\n"
		"\n"
		"// ---------------------------------------------------------------------------\n"
		"// 2D Example: Custom-drawn Node2D moved with Arrow keys + 2D HUD overlay\n"
		"// ---------------------------------------------------------------------------\n"
		"void draw_player_2d(CanvasItem* p_item) {\n"
		"\tfloat pulse = 24.0f + 3.0f * std::sin(static_cast<float>(g_elapsed * 5.0));\n"
		"\tp_item->draw_circle(Point2(), pulse, Color(0.18f, 0.82f, 0.98f, 0.22f));\n"
		"\tp_item->draw_rect(Rect2(Point2(-16.0f, -16.0f), Size2(32.0f, 32.0f)), Color(0.20f, 0.85f, 0.98f, 1.0f));\n"
		"\tp_item->draw_rect(Rect2(Point2(-6.0f, -6.0f), Size2(12.0f, 12.0f)), Color(0.95f, 0.98f, 1.0f, 1.0f));\n"
		"}\n"
		"\n"
		"void on_player_2d_physics(Node* p_node, double p_delta, void* p_ud) {\n"
		"\t(void)p_ud;\n"
		"\tNode2D* self = static_cast<Node2D*>(p_node);\n"
		"\tVector2 dir;\n"
		"\tif (Input::is_initialized()) {\n"
		"\t\tif (Input::is_key_pressed(Key::LEFT)) {\n"
		"\t\t\tdir.x -= 1.0f;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::RIGHT)) {\n"
		"\t\t\tdir.x += 1.0f;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::UP)) {\n"
		"\t\t\tdir.y -= 1.0f;\n"
		"\t\t}\n"
		"\t\tif (Input::is_key_pressed(Key::DOWN)) {\n"
		"\t\t\tdir.y += 1.0f;\n"
		"\t\t}\n"
		"\t}\n"
		"\tif (dir.length_squared() > 0.0f) {\n"
		"\t\tdir = dir.normalized();\n"
		"\t}\n"
		"\tconst float speed = 360.0f;\n"
		"\tPoint2 pos = self->get_position() + dir * (speed * static_cast<float>(p_delta));\n"
		"\tpos.x = CLAMP(pos.x, 28.0f, ARENA_W - 28.0f);\n"
		"\tpos.y = CLAMP(pos.y, 72.0f, ARENA_H - 28.0f);\n"
		"\tself->set_position(pos);\n"
		"\tself->queue_redraw();\n"
		"}\n"
		"\n"
		"void on_game_input(Node* p_node, const InputEvent& p_event, void* p_ud) {\n"
		"\t(void)p_node;\n"
		"\t(void)p_ud;\n"
		"\tif (p_event.type == InputEventType::KEY && p_event.pressed && !p_event.key.echo &&\n"
		"\t\tp_event.key.keycode == Key::ESCAPE) {\n"
		"\t\tSceneTree::quit();\n"
		"\t}\n"
		"}\n"
		"\n"
		"void draw_hud_2d(CanvasItem* p_item) {\n"
		"\tp_item->draw_rect(Rect2(Point2(16.0f, 12.0f), Size2(ARENA_W - 32.0f, 38.0f)),\n"
		"\t\tColor(0.06f, 0.09f, 0.16f, 0.86f));\n"
		"\tRef<Font> font = ThemeDB::is_initialized() ? ThemeDB::get_fallback_font() : Ref<Font>();\n"
		"\tif (font.is_valid()) {\n"
		"\t\tp_item->draw_string(font.ptr(), Point2(28.0f, 36.0f),\n"
		"\t\t\tString::utf8(\"" + escaped_title + "  |  WASD + Space + Q/E: 3D Cube & Cam   Arrows: 2D Node   ESC: Quit\"),\n"
		"\t\t\tHORIZONTAL_ALIGNMENT_LEFT, -1.0f, 15, Color(0.90f, 0.96f, 1.0f, 1.0f));\n"
		"\t}\n"
		"}\n"
		"\n"
		"} // namespace\n"
		"// --- End Starter Sample ---\n"
		"\n"
		"// ===========================================================================\n"
		"// Voltaire Dynamic Game Module Entrypoints\n"
		"// ===========================================================================\n"
		"\n"
		"extern \"C\" void voltaire_game_init(Window* p_root) {\n"
		"\tg_elapsed = 0.0;\n"
		"\tg_cam_yaw = 0.0f;\n"
		"\tg_cube_vel_y = 0.0f;\n"
		"\tp_root->set_title(\"" + escaped_title + "\");\n"
		"\n"
		"\t// 1. 3D World (Environment, Directional Light, Floor, Player Cube & Third-Person Camera)\n"
		"\tg_world_3d = memnew(Node3D);\n"
		"\tg_world_3d->set_name(\"World3D\");\n"
		"\tp_root->add_child(g_world_3d);\n"
		"\n"
		"\tRef<Environment> env;\n"
		"\tenv.instantiate();\n"
		"\tenv->set_background(Environment::BG_COLOR);\n"
		"\tenv->set_bg_color(Color(0.08f, 0.11f, 0.17f, 1.0f));\n"
		"\tenv->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);\n"
		"\tenv->set_ambient_light_color(Color(0.60f, 0.68f, 0.84f, 1.0f));\n"
		"\tenv->set_ambient_light_energy(0.75f);\n"
		"\tWorldEnvironment* world_env = memnew(WorldEnvironment);\n"
		"\tworld_env->set_name(\"WorldEnvironment\");\n"
		"\tworld_env->set_environment(env);\n"
		"\tg_world_3d->add_child(world_env);\n"
		"\n"
		"\tLight3D* sun = memnew(Light3D(RSE::LIGHT_DIRECTIONAL));\n"
		"\tsun->set_name(\"SunLight3D\");\n"
		"\tsun->set_color(Color(1.0f, 0.96f, 0.90f, 1.0f));\n"
		"\tsun->set_param(Light3D::PARAM_ENERGY, 1.30f);\n"
		"\tsun->look_at_from_position(Vector3(8.0f, 14.0f, 10.0f), Vector3(0.0f, 0.0f, 0.0f));\n"
		"\tg_world_3d->add_child(sun);\n"
		"\n"
		"\tMeshInstance3D* floor_3d = memnew(MeshInstance3D);\n"
		"\tfloor_3d->set_name(\"Floor3D\");\n"
		"\tfloor_3d->set_position(Vector3(0.0f, -0.2f, 0.0f));\n"
		"\tRef<PrimitiveMesh> floor_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));\n"
		"\tfloor_mesh->set_size(Vector3(14.0f, 0.4f, 14.0f));\n"
		"\tfloor_3d->set_mesh(floor_mesh);\n"
		"\tRef<StandardMaterial3D> floor_mat;\n"
		"\tfloor_mat.instantiate();\n"
		"\tfloor_mat->set_albedo(Color(0.18f, 0.22f, 0.30f, 1.0f));\n"
		"\tfloor_mat->set_roughness(0.75f);\n"
		"\tfloor_3d->set_material_override(floor_mat);\n"
		"\tg_world_3d->add_child(floor_3d);\n"
		"\n"
		"\tg_cube_3d = memnew(MeshInstance3D);\n"
		"\tg_cube_3d->set_name(\"PlayerCube3D\");\n"
		"\tg_cube_3d->set_position(Vector3(0.0f, CUBE_REST_Y, 0.0f));\n"
		"\tRef<PrimitiveMesh> cube_mesh = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));\n"
		"\tcube_mesh->set_size(Vector3(1.0f, 1.0f, 1.0f));\n"
		"\tg_cube_3d->set_mesh(cube_mesh);\n"
		"\tRef<StandardMaterial3D> cube_mat;\n"
		"\tcube_mat.instantiate();\n"
		"\tcube_mat->set_albedo(Color(0.20f, 0.82f, 0.98f, 1.0f));\n"
		"\tcube_mat->set_roughness(0.32f);\n"
		"\tg_cube_3d->set_material_override(cube_mat);\n"
		"\tg_cube_3d->set_physics_process_callback(&on_cube_3d_physics, nullptr);\n"
		"\tg_world_3d->add_child(g_cube_3d);\n"
		"\n"
		"\tg_camera_3d = memnew(Camera3D);\n"
		"\tg_camera_3d->set_name(\"ThirdPersonCamera3D\");\n"
		"\tg_camera_3d->set_perspective(60.0f, 0.1f, 200.0f);\n"
		"\tg_camera_3d->look_at_from_position(Vector3(0.0f, 3.9f, 6.0f), Vector3(0.0f, 0.85f, 0.0f));\n"
		"\tg_camera_3d->make_current();\n"
		"\tg_world_3d->add_child(g_camera_3d);\n"
		"\n"
		"\t// 2. 2D Canvas Nodes (Interactive 2D Node + Top HUD Overlay)\n"
		"\tg_player_2d = memnew(Node2D);\n"
		"\tg_player_2d->set_name(\"Player2D\");\n"
		"\tg_player_2d->set_position(Point2(140.0f, 540.0f));\n"
		"\tg_player_2d->set_custom_draw_size(Size2(40.0f, 40.0f));\n"
		"\tg_player_2d->draw_callback = &draw_player_2d;\n"
		"\tg_player_2d->set_physics_process_callback(&on_player_2d_physics, nullptr);\n"
		"\tg_player_2d->set_input_callback(&on_game_input, nullptr);\n"
		"\tp_root->add_child(g_player_2d);\n"
		"\n"
		"\tg_hud_2d = memnew(Node2D);\n"
		"\tg_hud_2d->set_name(\"Hud2D\");\n"
		"\tg_hud_2d->set_z_index(10);\n"
		"\tg_hud_2d->draw_callback = &draw_hud_2d;\n"
		"\tp_root->add_child(g_hud_2d);\n"
		"\tg_hud_2d->queue_redraw();\n"
		"}\n"
		"\n"
		"extern \"C\" void voltaire_game_process(double p_delta) {\n"
		"\tg_elapsed += p_delta;\n"
		"\tif (g_player_2d && g_player_2d->is_inside_tree()) {\n"
		"\t\tg_player_2d->queue_redraw();\n"
		"\t}\n"
		"}\n"
		"\n"
		"extern \"C\" void voltaire_game_physics_process(double p_delta) {\n"
		"\t(void)p_delta;\n"
		"}\n"
		"\n"
		"extern \"C\" void voltaire_game_shutdown() {\n"
		"\tg_world_3d = nullptr;\n"
		"\tg_cube_3d = nullptr;\n"
		"\tg_camera_3d = nullptr;\n"
		"\tg_player_2d = nullptr;\n"
		"\tg_hud_2d = nullptr;\n"
		"}\n";

	fa->store_string(content);
	fa->close();
	return true;
}

bool start_project_build_process(const String& p_project_dir, const String& p_project_name,
	ProcessID* r_pid, String* r_log_path, String* r_error_msg)
{
	if (r_pid) {
		*r_pid = 0;
	}
	if (!GameModule::host_supports_cpp_builds()) {
		if (r_error_msg) {
			*r_error_msg = "On-device C++ compilation is not supported on this platform; prebuild the game module on desktop.";
		}
		return false;
	}
	if (p_project_dir.is_empty() || p_project_dir.begins_with("res://")) {
		if (r_error_msg) {
			*r_error_msg = "Invalid project directory.";
		}
		return false;
	}
	String clean_dir = p_project_dir.simplify_path();
	if (!DirAccess::dir_exists_absolute(clean_dir)) {
		if (r_error_msg) {
			*r_error_msg = "Project directory does not exist: " + clean_dir;
		}
		return false;
	}

	ensure_project_build_script(clean_dir, p_project_name);
	String script_name = GameModule::primary_build_script_name();
	String script_path = clean_dir.path_join(script_name);
	if (!FileAccess::exists(script_path)) {
		if (r_error_msg) {
			*r_error_msg = "Could not find or generate " + script_name + " in " + clean_dir;
		}
		return false;
	}

	String bin_dir = clean_dir.path_join("bin");
	DirAccess::make_dir_recursive_absolute(bin_dir);
	String log_path = bin_dir.path_join(".voltaire_build.log");
	String exit_path = log_path + ".exit";
	{
		Ref<FileAccess> log_fa = FileAccess::open(log_path, FileAccess::WRITE);
		if (log_fa.is_valid()) {
			log_fa->close();
		}
		if (FileAccess::exists(exit_path)) {
			Ref<DirAccess> da = DirAccess::open(bin_dir);
			if (da.is_valid()) {
				da->remove(exit_path.get_file());
			}
		}
	}

	List<String> args;
	ProcessID pid = 0;
#if defined(WINDOWS_ENABLED)
	String cmd_exe = OS::get_environment("ComSpec").strip_edges();
	if (cmd_exe.is_empty()) {
		cmd_exe = "cmd.exe";
	}
	args.push_back("/C");
	args.push_back(script_path);
	args.push_back("--editor-bg");
	args.push_back(OS::get_executable_path());
	args.push_back(log_path);
	args.push_back(exit_path);
	Error err = OS::create_process(cmd_exe, args, &pid, false);
#else
	args.push_back("-c");
	args.push_back("cd \"$1\" && VOLTAIRE_BIN=\"$5\" /bin/sh \"$2\" > \"$3\" 2>&1; rc=$?; printf '%d\\n' \"$rc\" > \"$4\"; exit \"$rc\"");
	args.push_back("voltaire_build");
	args.push_back(clean_dir);
	args.push_back(script_path);
	args.push_back(log_path);
	args.push_back(exit_path);
	args.push_back(OS::get_executable_path());
	Error err = OS::create_process("/bin/sh", args, &pid);
#endif
	if (err != OK || pid == 0) {
		if (r_error_msg) {
			*r_error_msg = "Failed to spawn build runner for " + script_name + ".";
		}
		return false;
	}

	if (r_pid) {
		*r_pid = pid;
	}
	if (r_log_path) {
		*r_log_path = log_path;
	}
	return true;
}

void drain_build_log_lines(
	const String& p_log_path, int64_t& r_offset, bool p_flush_partial, Vector<String>& r_lines)
{
	if (p_log_path.is_empty() || !FileAccess::exists(p_log_path)) {
		return;
	}
	Ref<FileAccess> fa = FileAccess::open(p_log_path, FileAccess::READ);
	if (fa.is_null()) {
		return;
	}
	int64_t total_len = (int64_t)fa->get_length();
	if (total_len <= r_offset) {
		return;
	}
	fa->seek((uint64_t)r_offset);
	int64_t to_read = total_len - r_offset;
	Vector<uint8_t> buf;
	buf.resize((int)to_read);
	int64_t got = (int64_t)fa->get_buffer(buf.ptrw(), (uint64_t)to_read);
	if (got <= 0) {
		return;
	}

	int64_t consumed = 0;
	if (!p_flush_partial) {
		for (int64_t i = got - 1; i >= 0; i--) {
			if (buf[(int)i] == '\n') {
				consumed = i + 1;
				break;
			}
		}
		if (consumed <= 0) {
			return;
		}
	} else {
		consumed = got;
	}

	// Strip ANSI CSI sequences (e.g. GCC_COLORS) and sanitize any non-UTF-8 bytes so
	// compiler output never triggers String::append_utf8 errors or prints raw escape codes.
	Vector<uint8_t> clean;
	clean.reserve((int)consumed);
	const uint8_t* src = buf.ptr();
	int64_t idx = 0;
	while (idx < consumed) {
		uint8_t c = src[idx];
		if (c == 0x1b && idx + 1 < consumed && src[idx + 1] == '[') {
			idx += 2;
			while (idx < consumed && !(src[idx] >= 0x40 && src[idx] <= 0x7e)) {
				idx++;
			}
			if (idx < consumed) {
				idx++;
			}
			continue;
		}
		if (c == 0) {
			idx++;
			continue;
		}
		if (c < 0x80) {
			clean.push_back(c);
			idx++;
		} else if ((c >= 0xc2 && c <= 0xdf) && idx + 1 < consumed &&
				   (src[idx + 1] & 0xc0) == 0x80) {
			clean.push_back(c);
			clean.push_back(src[idx + 1]);
			idx += 2;
		} else if ((c >= 0xe0 && c <= 0xef) && idx + 2 < consumed &&
				   (src[idx + 1] & 0xc0) == 0x80 && (src[idx + 2] & 0xc0) == 0x80 &&
				   !(c == 0xe0 && src[idx + 1] < 0xa0) && !(c == 0xed && src[idx + 1] > 0x9f)) {
			clean.push_back(c);
			clean.push_back(src[idx + 1]);
			clean.push_back(src[idx + 2]);
			idx += 3;
		} else if ((c >= 0xf0 && c <= 0xf4) && idx + 3 < consumed &&
				   (src[idx + 1] & 0xc0) == 0x80 && (src[idx + 2] & 0xc0) == 0x80 &&
				   (src[idx + 3] & 0xc0) == 0x80 &&
				   !(c == 0xf0 && src[idx + 1] < 0x90) && !(c == 0xf4 && src[idx + 1] > 0x8f)) {
			clean.push_back(c);
			clean.push_back(src[idx + 1]);
			clean.push_back(src[idx + 2]);
			clean.push_back(src[idx + 3]);
			idx += 4;
		} else {
			clean.push_back('?');
			idx++;
		}
	}

	String chunk = clean.is_empty() ? String() : String::utf8((const char*)clean.ptr(), clean.size());
	r_offset += consumed;
	Vector<String> split = chunk.split("\n", false);
	for (int i = 0; i < split.size(); i++) {
		String line = split[i].trim_suffix("\r").strip_edges(false, true);
		if (!line.is_empty()) {
			r_lines.push_back(line);
		}
	}
}

int read_build_exit_code(const String& p_log_path)
{
	String exit_path = p_log_path + ".exit";
	if (p_log_path.is_empty() || !FileAccess::exists(exit_path)) {
		return -1;
	}
	Error err = OK;
	String txt = FileAccess::get_file_as_string(exit_path, &err).strip_edges();
	if (err != OK || txt.is_empty()) {
		return -1;
	}
	return (int)txt.to_int();
}

} // namespace ProjectBuild
