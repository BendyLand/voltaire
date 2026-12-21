/**************************************************************************/
/*  main_runtime.hh                                                       */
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
#ifndef MAIN_RUNTIME_HH
#define MAIN_RUNTIME_HH

#include "core/os/os.hh"


// Top-level engine lifecycle & frame loop controller (implemented across main/main.cc and main/main_loop.cc).
//
// Standard desktop execution sequence (Main::execute):
//   1. OS::initialize_core()
//   2. Main::setup(execpath, argc, argv) -> chains into Main::setup2()
//   3. Main::start()                     -> boots GameModule / Lua / .vscn, EditorUI, or ProjectManager
//   4. Main::run()                       -> pumps DisplayServer::process_events() & Main::iteration()
//   5. Main::cleanup()                   -> tears down SceneTree, servers, drivers, and OS
namespace Main
{
	enum CLIOptionAvailability
	{
		CLI_OPTION_AVAILABILITY_EDITOR,
		CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG,
		CLI_OPTION_AVAILABILITY_TEMPLATE_RELEASE,
		CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE,
		CLI_OPTION_AVAILABILITY_HIDDEN,
	};

#ifdef TOOLS_ENABLED
	enum CLIScope
	{
		CLI_SCOPE_TOOL,
		CLI_SCOPE_PROJECT,
	};
	const Vector<String>& get_forwardable_cli_arguments(CLIScope p_scope);
#endif

	extern uint64_t last_ticks;
	extern uint32_t hide_print_fps_attempts;
	extern uint32_t frames;
	extern uint32_t frame;
	extern bool force_redraw_requested;
	extern int iterating;

	// CLI banner & `--help` formatting
	void print_header(bool p_rich);
	void print_help_copyright(const char* p_notice);
	void print_help_title(const char* p_title);
	void print_help_option(const char* p_option, const char* p_description,
		CLIOptionAvailability p_availability = CLI_OPTION_AVAILABILITY_TEMPLATE_RELEASE);
	String format_help_option(const char* p_option);
	void print_help(const char* p_binary);

	// Lifecycle phases
	Error setup(const char* execpath, int argc, char* argv[], bool p_second_phase = true);
	Error setup2(bool p_show_boot_logo = true);
	void setup_boot_logo();
	int start();
	void run();
	int execute(const char* execpath, int argc, char* argv[]);
	bool iteration();
	void cleanup(bool p_force = false);

	// Runtime state queries
	bool is_cmdline_tool();
	bool is_iterating();
	void force_redraw();
	String get_locale_override();
	const String& get_initial_launch_cwd();
} // namespace Main

#endif // MAIN_RUNTIME_HH

void register_platform_apis();
void unregister_platform_apis();

void register_android_api();
void unregister_android_api();

#if defined(IOS_ENABLED)
extern void godot_apple_embedded_plugins_initialize();
extern void godot_apple_embedded_plugins_deinitialize();
#endif

void register_ios_api();
void unregister_ios_api();

#if defined(VISIONOS_ENABLED)
extern void godot_apple_embedded_plugins_initialize();
extern void godot_apple_embedded_plugins_deinitialize();
#endif

void register_visionos_api();
void unregister_visionos_api();

void register_web_api();
void unregister_web_api();

