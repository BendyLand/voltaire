/**************************************************************************/
/*  editor_source_utils.hh                                                */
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
#ifndef EDITOR_SOURCE_UTILS_HH
#define EDITOR_SOURCE_UTILS_HH

#include "core/os/os.hh"
#include "core/io/resource_io.hh"

namespace EditorSourceSync
{
	bool sync_cpp_node_position_in_project(const String& p_project_dir,
		const String& p_open_file_path, const String& p_node_name, bool p_is_3d,
		const Vector3& p_old_local, const Vector3& p_new_local, const Vector3& p_old_global,
		const Vector3& p_new_global, String* r_mod_file, int* r_mod_line);

	bool sync_cpp_node_color_in_project(const String& p_project_dir,
		const String& p_open_file_path, const String& p_node_name, bool p_is_3d,
		const Vector3& p_node_local_pos, const Color& p_old_col, const Color& p_new_col,
		String* r_mod_file, int* r_mod_line);
} // namespace EditorSourceSync

#endif // EDITOR_SOURCE_UTILS_HH
