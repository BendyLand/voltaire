/**************************************************************************/
/*  os_visionos.mm                                                        */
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
#define VOLTAIRE_BACKEND_DRIVERS 1

// ---------------------------------------------------------------------------
// OS_VisionOS & DisplayServerVisionOS Declarations
// ---------------------------------------------------------------------------

#ifdef VISIONOS_ENABLED

#import "servers/display/display_server.hh"

class OS_VisionOS final
{
public:
	OS_VisionOS() = delete;
	~OS_VisionOS() = delete;
	OS_VisionOS(const OS_VisionOS&) = delete;
	OS_VisionOS& operator=(const OS_VisionOS&) = delete;

	static void setup();
	static String get_name();
};

#endif // VISIONOS_ENABLED

#include "servers/display/display_server.hh"
#include "platform/macos_apple_drivers.hh"
#include "main/main_runtime.hh"

using DisplayServerVisionOS = DisplayServerAppleEmbedded;
static void register_visionos_display_driver();

@interface GDTMetalLayer : CAMetalLayer <GDTDisplayLayer>
@end

// ---------------------------------------------------------------------------
// OS_VisionOS
// ---------------------------------------------------------------------------


#ifdef VISIONOS_ENABLED

void OS_VisionOS::setup() {
	OS_AppleEmbedded::setup();
	register_visionos_display_driver();
}

String OS_VisionOS::get_name() {
	return "visionOS";
}

String OS::get_name() {
	return OS_VisionOS::get_name();
}

#endif // VISIONOS_ENABLED

// ---------------------------------------------------------------------------
// GDTMetalLayer
// ---------------------------------------------------------------------------

@implementation GDTMetalLayer

- (void)initializeDisplayLayer {
}

- (void)layoutDisplayLayer {
}

- (void)startRenderDisplayLayer {
}

- (void)stopRenderDisplayLayer {
}

@end

// ---------------------------------------------------------------------------
// DisplayServerVisionOS
// ---------------------------------------------------------------------------

static int visionos_screen_get_dpi(const DisplayServerAppleEmbedded *p_ds, int p_screen) {
	p_screen = p_ds->_get_screen_index(p_screen);
	int screen_count = p_ds->get_screen_count();
	ERR_FAIL_INDEX_V(p_screen, screen_count, 72);

	// TODO(Apple): Compute this properly from SwiftUI Metric APIs
	return 72;
}

static float visionos_screen_get_refresh_rate(const DisplayServerAppleEmbedded *p_ds, int p_screen) {
	p_screen = p_ds->_get_screen_index(p_screen);
	int screen_count = p_ds->get_screen_count();
	ERR_FAIL_INDEX_V(p_screen, screen_count, DisplayServerDriver::SCREEN_REFRESH_RATE_FALLBACK);

	return 90;
}

static float visionos_screen_get_scale(const DisplayServerAppleEmbedded *p_ds, int p_screen) {
	p_screen = p_ds->_get_screen_index(p_screen);
	int screen_count = p_ds->get_screen_count();
	ERR_FAIL_INDEX_V(p_screen, screen_count, 1.0f);

	return 1;
}

static bool visionos_screen_hdr_is_supported() {
	return true;
}

static float visionos_screen_potential_edr_headroom() {
	// Current Apple Vision Pro hardware supports an EDR headroom of 2.0 (two times the SDR range).
	// See https://developer.apple.com/videos/play/wwdc2023/10089?time=603
	return 2.0f;
}

static float visionos_screen_current_edr_headroom() {
	// Current Apple Vision Pro hardware supports an EDR headroom of 2.0 (two times the SDR range).
	// See https://developer.apple.com/videos/play/wwdc2023/10089?time=603
	return 2.0f;
}

static void register_visionos_display_driver() {
	DisplayServerAppleEmbedded::PlatformConfig &cfg = DisplayServerAppleEmbedded::platform_config;
	cfg.name = "visionOS";
	cfg.reference_luminance_nits = 100.0f;
	cfg.get_dpi = &visionos_screen_get_dpi;
	cfg.get_scale = &visionos_screen_get_scale;
	cfg.get_refresh_rate = &visionos_screen_get_refresh_rate;
	cfg.hdr_is_supported = &visionos_screen_hdr_is_supported;
	cfg.potential_edr_headroom = &visionos_screen_potential_edr_headroom;
	cfg.current_edr_headroom = &visionos_screen_current_edr_headroom;
	DisplayServer::register_create_function("visionOS", DisplayServerAppleEmbedded::create_func, DisplayServerAppleEmbedded::get_rendering_drivers_func);
}

// ---------------------------------------------------------------------------
// GDTViewVisionOS
// ---------------------------------------------------------------------------

#include "servers/display/display_server.hh"

@interface GDTViewVisionOS : GDTView

@end


#include "core/typedefs.hh"

#import <GameController/GameController.h>

@interface GDTViewVisionOS ()

GODOT_CLANG_WARNING_PUSH_AND_IGNORE("-Wobjc-property-synthesis")
@property(strong, nonatomic) CALayer<GDTDisplayLayer> *renderingLayer;
GODOT_CLANG_WARNING_POP

@end

@implementation GDTViewVisionOS

- (void)godot_commonInit {
	[super godot_commonInit];

	// Enable GamePad handler
	GCEventInteraction *gamepadInteraction = [[GCEventInteraction alloc] init];
	gamepadInteraction.handledEventTypes = GCUIEventTypeGamepad;
	[self addInteraction:gamepadInteraction];
}

- (CALayer<GDTDisplayLayer> *)initializeRenderingForDriver:(NSString *)driverName {
	if (self.renderingLayer) {
		return self.renderingLayer;
	}

	CALayer<GDTDisplayLayer> *layer = [GDTMetalLayer layer];

	layer.frame = self.bounds;
	layer.contentsScale = self.contentScaleFactor;

	[self.layer addSublayer:layer];
	self.renderingLayer = layer;

	[layer initializeDisplayLayer];

	return self.renderingLayer;
}

@end

GDTView *GDTViewCreate() {
	GDTViewVisionOS *view = [GDTViewVisionOS new];
	view.preferredFrameRate = 90;
	return view;
}

// ---------------------------------------------------------------------------
// visionOS Entry Point
// ---------------------------------------------------------------------------

#include "core/os/os.hh"
#import "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#import <UIKit/UIKit.h>

#include <cstdio>

int apple_embedded_main(int argc, char **argv) {
	change_to_launch_dir(argv);

	OS_VisionOS::setup();
	OS::initialize_core();
	OS::initialize();

	// We must override main when testing is enabled
	TEST_MAIN_OVERRIDE

	char *fargv[64];
	argc = process_args(argc, argv, fargv);

	godot_init_profiler();

	Error err = Main::setup(fargv[0], argc - 1, &fargv[1], false);

	if (err != OK) {
		if (err == ERR_HELP) { // Returned by --help and --version, so success.
			return EXIT_SUCCESS;
		}
		return EXIT_FAILURE;
	}

	OS_AppleEmbedded::initialize_modules();

	return OS::get_exit_code();
}

void apple_embedded_finish() {
	Main::cleanup();
	godot_cleanup_profiler();
	OS::finalize();
	OS::finalize_core();
}
