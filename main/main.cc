/**************************************************************************/
/*  main.cc                                                               */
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
/*
 * Voltaire Engine — Canonical Process Entrypoint & Frame Loop Driver
 *
 * Architectural Subsystems & Strict Upward 48-Level Dependency DAG (`scripts/verify_tiers.py`):
 *   1. core/      (Levels  1..12) — Level 1 language primitives (`core/primitives.hh`), C99 ABI (`core/voltaire_c.h`),
 *                                   memory, containers, strings, 2D/3D math, file/network/crypto I/O, and OS base
 *   2. servers/   (Levels 13..25) — Audio, Text, Display, Rendering (RD/Forward+/Canvas), Physics (2D & Jolt 3D), XR, Navigation
 *   3. drivers/   (Levels 26..29) — Vulkan, D3D12, Metal, OpenGL 3.3/GLES3, ALSA, PulseAudio, CoreAudio, WASAPI, Unix/Win32 OS & SDL
 *   4. platform/  (Levels 30..33) — Per-OS windowing, display servers, and entrypoints (`linuxbsd`, `windows`, `macos`, `android`, `ios`, `visionos`, `web`)
 *   5. scene/     (Levels 34..39) — Scene resources, flat `Node` tree (`Control`, `Viewport`, `Node2D`, `Node3D`, GUI widgets/editors), `SceneTree`
 *   6. gameplay/  (Levels 40..42) — Single-header C++17 SDK (`core/voltaire_game.hh`), `--build-game` builder (`project_build_utils`), C ABI + Lua host
 *   7. editor/    (Levels 43..46) — Immediate-mode `EditorUI`, `ProjectManager`, source writeback, and asset importers (`TOOLS_ENABLED`)
 *   8. main/      (Levels 47..48) — Canonical process entrypoint (`main.cc`), startup/frame loop (`main_loop.cc`), and runtime metrics (`runtime_services.cc`)
 *
 * Execution Flow:
 *   main() -> Main::execute(execpath, argc, argv)
 *     1. OS::initialize_core()                      — Bootstrap low-level OS, filesystem, clock, and threads
 *     2. Main::setup(execpath, argc, argv)          — Initialize platform drivers, parse CLI, load project.vltr, open window/GPU
 *     3. Main::start()                              — Boot standalone Game (C ABI / Lua / .vscn), EditorUI, or ProjectManager
 *     4. Main::run()                                — Pump DisplayServer events & step Main::iteration() until quit
 *     5. Main::cleanup()                            — Tear down SceneTree, GameModule/Lua, Renderer, Physics, Audio & OS
 */

#include <clocale>
#include <cstdio>
#include <cstdlib>
#include "core/os/os.hh"
#include "main/main_runtime.hh"
#include "scene/main/scene_tree.hh"
#include "servers/display/display_server.hh"
#if defined(LINUXBSD_ENABLED)
#include <climits>
#include <unistd.h>
#if defined(ASAN_ENABLED)
#include <sys/resource.h>
#endif
#elif defined(WINDOWS_ENABLED)
#include "platform/windows/windows_drivers.hh"
#elif defined(WEB_ENABLED)
#include "platform/web/web_drivers.hh"
#elif defined(MACOS_ENABLED)
extern "C" int voltaire_macos_entry_main(int argc, char** argv);
#endif


namespace {
struct _MainLifecycleRegistrar {
	_MainLifecycleRegistrar() {
		OS::MainLifecycleCallbacks cb;
		cb.setup = &Main::setup;
		cb.setup2 = &Main::setup2;
		cb.setup_boot_logo = &Main::setup_boot_logo;
		cb.start = &Main::start;
		cb.run = &Main::run;
		cb.iteration = &Main::iteration;
		cb.force_redraw = &Main::force_redraw;
		cb.cleanup = &Main::cleanup;
		cb.execute = &Main::execute;
		OS::set_main_lifecycle_callbacks(cb);
	}
} _s_main_lifecycle_registrar;
} // namespace

void Main::run()
{
	if (!SceneTree::is_initialized()) {
		return;
	}
	while (!OS::is_quit_requested()) {
		if (DisplayServer::is_initialized()) {
			DisplayServer::process_events();
		}
		if (OS::is_quit_requested() || Main::iteration()) {
			break;
		}
	}
	SceneTree::finalize_tree();
}

int Main::execute(const char* execpath, int argc, char* argv[])
{
	OS::initialize_core();
	const Error err = Main::setup(execpath, argc, argv);
	if (err != OK) {
		return (err == ERR_HELP) ? EXIT_SUCCESS : EXIT_FAILURE;
	}
	if (Main::start() == EXIT_SUCCESS) {
		Main::run();
	}
	else {
		OS::set_exit_code(EXIT_FAILURE);
	}
	Main::cleanup();
	return OS::get_exit_code();
}

#if defined(LINUXBSD_ENABLED)
#if defined(__x86_64) || defined(__x86_64__)
static void query_x86_cpuid(int* r_cpuinfo, int p_info)
{
	__asm__ __volatile__(
	"xchgq %%rbx, %q1;"
	"cpuid;"
	"xchgq %%rbx, %q1;"
		: "=a"(r_cpuinfo[0]), "=r"(r_cpuinfo[1]), "=c"(r_cpuinfo[2]), "=d"(r_cpuinfo[3])
		: "0"(p_info));
}

static void verify_x86_64_sse42_support()
{
	int cpuinfo[4] = {0, 0, 0, 0};
	query_x86_cpuid(cpuinfo, 0x01);
	if (cpuinfo[2] & (1 << 20)) {
		return;
	}
	printf("A CPU with SSE4.2 instruction set support is required to run Voltaire Engine.\n");
	int ret = system(
		"zenity --warning --title \"Voltaire Engine\" --text \"A CPU with SSE4.2 "
		"instruction set support is required.\" 2> /dev/null"
	);
	if (ret != 0) {
		ret = system(
			"kdialog --title \"Voltaire Engine\" --sorry \"A CPU with SSE4.2 instruction "
			"set support is required.\" 2> /dev/null"
		);
	}
	if (ret != 0) {
		ret = system(
			"Xdialog --title \"Voltaire Engine\" --msgbox \"A CPU with SSE4.2 "
			"instruction set support is required.\" 0 0 2> /dev/null"
		);
	}
	if (ret != 0) {
		(void)system(
			"xmessage -center -title \"Voltaire Engine\" \"A CPU with SSE4.2 instruction "
			"set support is required.\" 2> /dev/null"
		);
	}
	abort();
}
#endif
// Export template section marker patched by the binary packager when bundling embedded PCK data.
#if !defined(TOOLS_ENABLED) && defined(__GNUC__)
static const char s_pck_section_marker[8]
__attribute__((section("pck"), used)) = {0};
extern "C" const char* pck_section_dummy_call()__attribute__((used));

extern "C" const char* pck_section_dummy_call()
{
	return &s_pck_section_marker[0];
}
#endif

int main(int argc, char* argv[])
{
#if defined(__x86_64) || defined(__x86_64__)
	verify_x86_64_sse42_support();
#endif
#if defined(ASAN_ENABLED)
	struct rlimit stack_lim = {
		0x1E00000,
		0x1E00000
	};
	setrlimit(RLIMIT_STACK, &stack_lim);
#endif
	setlocale(LC_CTYPE, "");
	char* launch_cwd = (char*)malloc(PATH_MAX);
	ERR_FAIL_NULL_V(launch_cwd, ERR_OUT_OF_MEMORY);
	char* saved_cwd = getcwd(launch_cwd, PATH_MAX);
	const int exit_code = Main::execute(argv[0], argc - 1, &argv[1]);
	if (saved_cwd && chdir(launch_cwd) != 0) {
		ERR_PRINT("Couldn't return to previous working directory.");
	}
	free(launch_cwd);
	return exit_code;
}
#elif defined(WINDOWS_ENABLED)
int main(int argc, char** argv)
{
	(void)argc;
	(void)argv;
	return OS_Windows::entry_main(nullptr);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	(void)hPrevInstance;
	(void)lpCmdLine;
	(void)nCmdShow;
	return OS_Windows::entry_main(hInstance);
}
#elif defined(MACOS_ENABLED)
__attribute__((visibility("default"))) int main(int argc, char** argv)
{
	return voltaire_macos_entry_main(argc, argv);
}
#elif defined(WEB_ENABLED)
int main(int argc, char* argv[])
{
	return OS_Web::entry_main(argc, argv);
}
#endif

/*
 * Mobile/Spatial host lifecycle entrypoints (driven by OS framework callbacks rather than C `main()`):
 *   - Android:      platform/android/os_android.cc        (JNI activity lifecycle drives Main::setup/start/iteration)
 *   - iOS:          platform/ios/os_ios.mm                (UIApplication / CADisplayLink drives Main::iteration)
 *   - visionOS:     platform/visionos/os_visionos.mm      (SwiftUI / CADisplayLink drives Main::iteration)
 */

