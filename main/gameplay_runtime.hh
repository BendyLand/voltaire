/**************************************************************************/
/*  gameplay_runtime.hh                                                   */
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
#ifndef MAIN_GAMEPLAY_RUNTIME_HH
#define MAIN_GAMEPLAY_RUNTIME_HH

#include "core/voltaire_c.h"
#include "scene/main/scene_tree.hh"
#include "main/project_build_utils.hh"

namespace VoltaireCApi
{
	uint64_t register_node(Node* p_node);
	Node* resolve_node(uint64_t p_handle);
	void on_node_destroyed(Node* p_node);
	void end_frame();
	void reset_session();
} // namespace VoltaireCApi

namespace GameModule
{
	using InitFunc = void (*)(Window* p_root);
	using TickFunc = void (*)(double p_delta);
	using ShutdownFunc = void (*)();

	bool load(const String& p_library_path);
	bool try_autoload_for_project(const String& p_project_dir, const String& p_explicit_lib = String());
	bool is_loaded();
	void initialize_root(Window* p_root);
	void frame_tick(double p_delta);
	void physics_tick(double p_delta);
	void unload();
} // namespace GameModule

namespace LuaScripting
{
	using LogCallback = void (*)(const String&);

	void set_log_callback(LogCallback p_cb);
	bool is_available();
	String get_loaded_library_name();

	bool project_has_entry_script(const String& p_project_dir, String* r_script_path = nullptr);
	bool start_project(const String& p_project_dir, Window* p_root, bool p_is_preview);
	bool reload_project(const String& p_project_dir, Window* p_root, bool p_is_preview);
	void process_tick(double p_delta);
	void physics_tick(double p_delta);
	void stop_all();

	bool is_lua_node_script(const String& p_script_path, const String& p_script_source);
	void notify_node(Node* p_node, int p_what, double p_delta = 0.0);
	void on_node_destroyed(Node* p_node);
} // namespace LuaScripting

namespace GameplayRuntime
{
	void install_scene_hooks();
} // namespace GameplayRuntime

#endif // MAIN_GAMEPLAY_RUNTIME_HH
