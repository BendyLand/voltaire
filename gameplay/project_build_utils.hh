/**************************************************************************/
/*  project_build_utils.hh                                                */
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
#ifndef GAMEPLAY_PROJECT_BUILD_UTILS_HH
#define GAMEPLAY_PROJECT_BUILD_UTILS_HH

#include "core/voltaire_c.h"
#include "core/os/os.hh"
#include "core/io/resource_io.hh"

namespace GameModule
{
	String detect_engine_root();
	uint64_t file_mtime_ns(const String& p_path);
	bool host_supports_cpp_builds();
	const char* primary_game_module_relpath();
	const char* primary_build_script_name();
	bool build_project(const String& p_project_dir, const String& p_project_name = String());
} // namespace GameModule

namespace ProjectBuild
{
	using ProcessID = int64_t;

	inline bool is_native_module_source_name(const String& p_lower)
	{
		return p_lower.ends_with(".c") || p_lower.ends_with(".cc") || p_lower.ends_with(".cpp") ||
			p_lower.ends_with(".cxx") || p_lower.ends_with(".odin") || p_lower.ends_with(".zig") ||
			p_lower.ends_with(".rs") || p_lower.ends_with(".nim") || p_lower.ends_with(".c3");
	}

	bool read_voltaire_project(const String& p_dir, VoltaireProjectFile* r_out);
	String read_project_name(const String& p_dir);
	bool ensure_project_build_script(const String& p_project_dir, const String& p_project_name = String());
	bool project_has_cpp_sources(const String& p_clean_dir);
	bool ensure_project_starter_game_source(const String& p_project_dir, const String& p_project_name = String());
	bool start_project_build_process(const String& p_project_dir, const String& p_project_name,
		ProcessID* r_pid, String* r_log_path, String* r_error_msg);
	void drain_build_log_lines(
		const String& p_log_path, int64_t& r_offset, bool p_flush_partial, Vector<String>& r_lines);
	int read_build_exit_code(const String& p_log_path);
} // namespace ProjectBuild

#endif // GAMEPLAY_PROJECT_BUILD_UTILS_HH
