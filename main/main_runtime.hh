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

#include "core/io/ip.hh"
#include "core/os/os.hh"


template <typename T>
class Vector;

namespace Main {
enum CLIOptionAvailability {
	CLI_OPTION_AVAILABILITY_EDITOR,
	CLI_OPTION_AVAILABILITY_TEMPLATE_DEBUG,
	CLI_OPTION_AVAILABILITY_TEMPLATE_RELEASE,
	CLI_OPTION_AVAILABILITY_TEMPLATE_UNSAFE,
	CLI_OPTION_AVAILABILITY_HIDDEN,
};

void print_header(bool p_rich);
void print_help_copyright(const char *p_notice);
void print_help_title(const char *p_title);
void print_help_option(const char *p_option, const char *p_description, CLIOptionAvailability p_availability = CLI_OPTION_AVAILABILITY_TEMPLATE_RELEASE);
String format_help_option(const char *p_option);
void print_help(const char *p_binary);
extern uint64_t last_ticks;
extern uint32_t hide_print_fps_attempts;
extern uint32_t frames;
extern uint32_t frame;
extern bool force_redraw_requested;
extern int iterating;

bool is_cmdline_tool();
#ifdef TOOLS_ENABLED
enum CLIScope {
	CLI_SCOPE_TOOL, // Editor and project manager.
	CLI_SCOPE_PROJECT,
};
const Vector<String> &get_forwardable_cli_arguments(CLIScope p_scope);
#endif

int test_entrypoint(int argc, char *argv[], bool &tests_need_run);
Error setup(const char *execpath, int argc, char *argv[], bool p_second_phase = true);
Error setup2(bool p_show_boot_logo = true); // The thread calling setup2() will effectively become the main thread.
String get_locale_override();
void setup_boot_logo();
Error test_setup();
void test_cleanup();
int start();

bool iteration();
void force_redraw();

bool is_iterating();
const String &get_initial_launch_cwd();

void cleanup(bool p_force = false);
} // namespace Main

// Test main override is for the testing behavior.
#define TEST_MAIN_OVERRIDE \
	bool run_test = false; \
	int return_code = Main::test_entrypoint(argc, argv, run_test); \
	if (run_test) { \
		godot_cleanup_profiler(); \
		return return_code; \
	}

#define TEST_MAIN_PARAM_OVERRIDE(argc, argv) \
	bool run_test = false; \
	int return_code = Main::test_entrypoint(argc, argv, run_test); \
	if (run_test) { \
		godot_cleanup_profiler(); \
		return return_code; \
	}

void register_core_types();
void register_core_settings();
void register_core_extensions();
void register_early_core_singletons();
void register_core_singletons();
void unregister_core_types();
void unregister_core_extensions();

void register_core_driver_types();
void unregister_core_driver_types();

void register_driver_types();
void unregister_driver_types();

void register_scene_types();
void unregister_scene_types();
void register_scene_singletons();

void register_server_types();
void unregister_server_types();

#ifdef MODULE_OPENXR_ENABLED
#define MODULE_OPENXR_HAS_PREREGISTER
#endif
#ifdef MODULE_GLSLANG_ENABLED
#define MODULE_GLSLANG_HAS_PREREGISTER
#endif

inline void initialize_freetype_module(ModuleInitializationLevel p_level) {}
inline void uninitialize_freetype_module(ModuleInitializationLevel p_level) {}
inline void initialize_msdfgen_module(ModuleInitializationLevel p_level) {}
inline void uninitialize_msdfgen_module(ModuleInitializationLevel p_level) {}

void initialize_text_server_adv_module(ModuleInitializationLevel p_level);
void uninitialize_text_server_adv_module(ModuleInitializationLevel p_level);

int test_main(int argc, char *argv[]);

#endif // MAIN_RUNTIME_HH
