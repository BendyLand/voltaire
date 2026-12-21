/**************************************************************************/
/*  register_driver_types.cc                                              */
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

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "core/version_generated.gen.h"
#include "core/os/os.hh"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/io/file_access.hh"
#include "core/io/resource_io.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"

#include "servers/display/display_server.hh"
#include "drivers/gles3/gles3_rasterizer.hh"
#include "drivers/d3d12/rendering_d3d12.hh"
#include "drivers/metal/rendering_metal.hh"
#include "drivers/vulkan/rendering_context_vulkan.hh"
#include "drivers/os_file_drivers.hh"
#include "drivers/audio_midi_drivers.hh"

static Error _png_load_image(Ref<Image> p_image, Ref<FileAccess> f, uint32_t p_flags, float p_scale);
static Ref<Image> _png_load_mem(const uint8_t *p_png, int p_size);
static Ref<Image> _png_unpack_mem(const uint8_t *p_png, int p_size);
static Ref<Image> _png_lossless_unpack(const Vector<uint8_t> &p_data);
static Vector<uint8_t> _png_lossless_pack(const Ref<Image> &p_image);
static const char *const _png_exts[] = { "png", nullptr };

static Error _png_save_resource(const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags);
static Error _png_save_image(const String& p_path, const Ref<Image>& p_img);
static Vector<uint8_t> _png_save_image_to_buffer(const Ref<Image>& p_img);

// ---------------------------------------------------------------------------
// Driver Type Registration
// ---------------------------------------------------------------------------

static Ref<ImageFormatLoader> image_loader_png;
static Ref<ResourceFormatSaver> resource_saver_png;

static RenderingContextDriver* _create_default_rendering_context() {
	RenderingContextDriver* rcd = nullptr;
#if defined(VULKAN_ENABLED)
	rcd = memnew(RenderingContextDriverVulkan);
#endif
#ifdef D3D12_ENABLED
	if (rcd == nullptr) {
		rcd = memnew(RenderingContextDriverD3D12);
	}
#endif
#ifdef METAL_ENABLED
	if (rcd == nullptr) {
		GODOT_CLANG_WARNING_PUSH_AND_IGNORE("-Wunguarded-availability")
		rcd = memnew(RenderingContextDriverMetal);
		GODOT_CLANG_WARNING_POP
	}
#endif
	return rcd;
}

#if defined(D3D12_ENABLED)
static Ref<RenderingShaderContainer> _create_d3d12_shader_container(void* p_lib_d3d12) {
	return memnew(RenderingShaderContainerD3D12(p_lib_d3d12));
}
#endif

#if defined(METAL_ENABLED)
static Ref<RenderingShaderContainer> _create_metal_shader_container(bool p_export_mode, const void* p_device_profile) {
	GODOT_CLANG_WARNING_PUSH_AND_IGNORE("-Wunguarded-availability")
	Ref<RenderingShaderContainerMetal> result;
	result.instantiate();
	result->set_export_mode(p_export_mode);
	result->set_device_profile(static_cast<const MetalDeviceProfile*>(p_device_profile));
	return result;
	GODOT_CLANG_WARNING_POP
}
#endif

void register_core_driver_types() {

#if defined(GLES3_ENABLED)
	RendererCompositor::make_gles3_current = &RasterizerGLES3::make_current;
#endif
	DisplayServer::create_default_rendering_context = &_create_default_rendering_context;
#if defined(D3D12_ENABLED)
	RenderingShaderContainerFormat::create_d3d12_container = &_create_d3d12_shader_container;
#endif
#if defined(METAL_ENABLED)
	RenderingShaderContainerFormat::create_metal_container = &_create_metal_shader_container;
#endif

	Image::_png_mem_loader_func = _png_load_mem;
	Image::_png_mem_unpacker_func = _png_unpack_mem;
	Image::png_unpacker = _png_lossless_unpack;
	Image::png_packer = _png_lossless_pack;
	image_loader_png = Ref<ImageFormatLoader>(memnew(ImageFormatLoader(_png_load_image, _png_exts)));
	ImageLoader::add_image_format_loader(image_loader_png);

	Image::save_png_func = &_png_save_image;
	Image::save_png_buffer_func = &_png_save_image_to_buffer;
	resource_saver_png = Ref<ResourceFormatSaver>(memnew(ResourceFormatSaver(_png_save_resource)));
	ResourceSaver::add_resource_format_saver(resource_saver_png);
}

void unregister_core_driver_types() {
	ImageLoader::remove_image_format_loader(image_loader_png);
	image_loader_png.unref();

	ResourceSaver::remove_resource_format_saver(resource_saver_png);
	resource_saver_png.unref();
}

void register_driver_types() {
}

void unregister_driver_types() {
}

// ---------------------------------------------------------------------------
// EGL Context Manager (EGLManager)
// ---------------------------------------------------------------------------

#ifdef EGL_ENABLED

#ifdef WINDOWS_ENABLED
#endif

#if defined(EGL_STATIC)

#define GLAD_EGL_VERSION_1_5 true

#ifdef EGL_EXT_platform_base
#define GLAD_EGL_EXT_platform_base 1
#endif

#define KHRONOS_STATIC 1
extern "C" EGLAPI void EGLAPIENTRY eglSetBlobCacheFuncsANDROID(EGLDisplay dpy, EGLSetBlobFuncANDROID set, EGLGetBlobFuncANDROID get);
extern "C" EGLAPI EGLDisplay EGLAPIENTRY eglGetPlatformDisplayEXT(EGLenum platform, void *native_display, const EGLint *attrib_list);
#undef KHRONOS_STATIC

#endif // defined(EGL_STATIC)

#ifndef EGL_EXT_platform_base
#define GLAD_EGL_EXT_platform_base 0
#endif

#ifdef WINDOWS_ENABLED
// Unofficial ANGLE extension: EGL_ANGLE_surface_orientation
#ifndef EGL_OPTIMAL_SURFACE_ORIENTATION_ANGLE
#define EGL_OPTIMAL_SURFACE_ORIENTATION_ANGLE 0x33A7
#define EGL_SURFACE_ORIENTATION_ANGLE 0x33A8
#define EGL_SURFACE_ORIENTATION_INVERT_X_ANGLE 0x0001
#define EGL_SURFACE_ORIENTATION_INVERT_Y_ANGLE 0x0002
#endif
#endif

// Creates and caches a GLDisplay. Returns -1 on error.
int EGLManager::_get_gldisplay_id(void *p_display) {
	// Look for a cached GLDisplay.
	for (unsigned int i = 0; i < displays.size(); i++) {
		if (displays[i].display == p_display) {
			return i;
		}
	}

	// We didn't find any, so we'll have to create one, along with its own
	// EGLDisplay and EGLContext.
	GLDisplay new_gldisplay;
	new_gldisplay.display = p_display;

	if (GLAD_EGL_VERSION_1_5) {
		new_gldisplay.egl_display = eglGetPlatformDisplay(platform_extension_enum, new_gldisplay.display, (platform_display_attributes.size() > 0) ? platform_display_attributes.ptr() : nullptr);
	} else if (GLAD_EGL_EXT_platform_base) {
#ifdef EGL_EXT_platform_base
		Vector<EGLint> attribs;
		for (const EGLAttrib &attrib : platform_display_attributes) {
			attribs.push_back((EGLint)attrib);
		}

		new_gldisplay.egl_display = eglGetPlatformDisplayEXT(platform_extension_enum, new_gldisplay.display, (attribs.size() > 0) ? attribs.ptr() : nullptr);
#endif // EGL_EXT_platform_base
	} else {
		NativeDisplayType *native_display_type = (NativeDisplayType *)new_gldisplay.display;
		new_gldisplay.egl_display = eglGetDisplay(*native_display_type);
	}

	ERR_FAIL_COND_V(eglGetError() != EGL_SUCCESS, -1);

	ERR_FAIL_COND_V_MSG(new_gldisplay.egl_display == EGL_NO_DISPLAY, -1, "Can't create an EGL display.");

	if (!eglInitialize(new_gldisplay.egl_display, nullptr, nullptr)) {
		ERR_FAIL_V_MSG(-1, "Can't initialize an EGL display.");
	}

	if (!eglBindAPI(platform_api_enum)) {
		ERR_FAIL_V_MSG(-1, "OpenGL not supported.");
	}

	Error err = _gldisplay_create_context(new_gldisplay);

	if (err != OK) {
		eglTerminate(new_gldisplay.egl_display);
		ERR_FAIL_V(-1);
	}

#ifdef EGL_ANDROID_blob_cache
#if defined(EGL_STATIC)
	bool has_blob_cache = true;
#else
	bool has_blob_cache = (eglSetBlobCacheFuncsANDROID != nullptr);
#endif
	if (has_blob_cache && !shader_cache_dir.is_empty()) {
		eglSetBlobCacheFuncsANDROID(new_gldisplay.egl_display, &EGLManager::_set_cache, &EGLManager::_get_cache);
	}
#endif

#ifdef WINDOWS_ENABLED
	String client_extensions_string = eglQueryString(new_gldisplay.egl_display, EGL_EXTENSIONS);
	if (eglGetError() == EGL_SUCCESS) {
		Vector<String> egl_extensions = client_extensions_string.split(" ");

		if (egl_extensions.has("EGL_ANGLE_surface_orientation")) {
			new_gldisplay.has_EGL_ANGLE_surface_orientation = true;
			print_verbose("EGL: EGL_ANGLE_surface_orientation is supported.");
		}
	}
#endif

	displays.push_back(new_gldisplay);

	// Return the new GLDisplay's ID.
	return displays.size() - 1;
}

#ifdef EGL_ANDROID_blob_cache
String EGLManager::shader_cache_dir;

void EGLManager::_set_cache(const void *p_key, EGLsizeiANDROID p_key_size, const void *p_value, EGLsizeiANDROID p_value_size) {
	String name = CryptoCore::b64_encode_str((const uint8_t *)p_key, p_key_size).replace_char('/', '_');
	String path = shader_cache_dir.path_join(name) + ".cache";

	Error err = OK;
	Ref<FileAccess> file = FileAccess::open(path, FileAccess::WRITE, &err);
	if (err != OK) {
		return;
	}
	file->store_buffer((const uint8_t *)p_value, p_value_size);
}

EGLsizeiANDROID EGLManager::_get_cache(const void *p_key, EGLsizeiANDROID p_key_size, void *p_value, EGLsizeiANDROID p_value_size) {
	String name = CryptoCore::b64_encode_str((const uint8_t *)p_key, p_key_size).replace_char('/', '_');
	String path = shader_cache_dir.path_join(name) + ".cache";

	Error err = OK;
	Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ, &err);
	if (err != OK) {
		return 0;
	}
	EGLsizeiANDROID len = file->get_length();
	if (len <= p_value_size) {
		file->get_buffer((uint8_t *)p_value, len);
	}
	return len;
}
#endif

Error EGLManager::_gldisplay_create_context(GLDisplay &p_gldisplay) {
	EGLint attribs[] = {
		EGL_RED_SIZE,
		1,
		EGL_BLUE_SIZE,
		1,
		EGL_GREEN_SIZE,
		1,
		EGL_DEPTH_SIZE,
		24,
		EGL_NONE,
	};

	EGLint attribs_layered[] = {
		EGL_RED_SIZE,
		8,
		EGL_GREEN_SIZE,
		8,
		EGL_GREEN_SIZE,
		8,
		EGL_ALPHA_SIZE,
		8,
		EGL_DEPTH_SIZE,
		24,
		EGL_NONE,
	};

	EGLint config_count = 0;

	if (OS::is_layered_allowed()) {
		eglChooseConfig(p_gldisplay.egl_display, attribs_layered, &p_gldisplay.egl_config, 1, &config_count);
	} else {
		eglChooseConfig(p_gldisplay.egl_display, attribs, &p_gldisplay.egl_config, 1, &config_count);
	}

	ERR_FAIL_COND_V(eglGetError() != EGL_SUCCESS, ERR_BUG);
	ERR_FAIL_COND_V(config_count == 0, ERR_UNCONFIGURED);

	p_gldisplay.egl_context = eglCreateContext(p_gldisplay.egl_display, p_gldisplay.egl_config, EGL_NO_CONTEXT, (platform_context_attribs.size() > 0) ? platform_context_attribs.ptr() : nullptr);
	ERR_FAIL_COND_V_MSG(p_gldisplay.egl_context == EGL_NO_CONTEXT, ERR_CANT_CREATE, vformat("Can't create an EGL context. Error code: %d", eglGetError()));

	return OK;
}

Error EGLManager::open_display(void *p_display) {
	int gldisplay_id = _get_gldisplay_id(p_display);
	if (gldisplay_id < 0) {
		return ERR_CANT_CREATE;
	} else {
		return OK;
	}
}

int EGLManager::display_get_native_visual_id(void *p_display) {
	int gldisplay_id = _get_gldisplay_id(p_display);
	ERR_FAIL_COND_V(gldisplay_id < 0, ERR_CANT_CREATE);

	GLDisplay gldisplay = displays[gldisplay_id];

	EGLint native_visual_id = -1;

	if (!eglGetConfigAttrib(gldisplay.egl_display, gldisplay.egl_config, EGL_NATIVE_VISUAL_ID, &native_visual_id)) {
		ERR_FAIL_V(-1);
	}

	return native_visual_id;
}

Error EGLManager::window_create(DisplayServerEnums::WindowID p_window_id, void *p_display, void *p_native_window, int p_width, int p_height) {
	int gldisplay_id = _get_gldisplay_id(p_display);
	ERR_FAIL_COND_V(gldisplay_id < 0, ERR_CANT_CREATE);

	GLDisplay &gldisplay = displays[gldisplay_id];

	// In order to ensure a fast lookup, make sure we got enough elements in the
	// windows local vector to use the window id as an index.
	if (p_window_id >= (int)windows.size()) {
		windows.resize(p_window_id + 1);
	}

	GLWindow &glwindow = windows[p_window_id];
	glwindow.gldisplay_id = gldisplay_id;

	Vector<EGLAttrib> egl_attribs;

#ifdef WINDOWS_ENABLED
	if (gldisplay.has_EGL_ANGLE_surface_orientation) {
		EGLint optimal_orientation;
		if (eglGetConfigAttrib(gldisplay.egl_display, gldisplay.egl_config, EGL_OPTIMAL_SURFACE_ORIENTATION_ANGLE, &optimal_orientation)) {
			// We only need to support inverting Y for optimizing ANGLE on D3D11.
			if (optimal_orientation & EGL_SURFACE_ORIENTATION_INVERT_Y_ANGLE && !(optimal_orientation & EGL_SURFACE_ORIENTATION_INVERT_X_ANGLE)) {
				egl_attribs.push_back(EGL_SURFACE_ORIENTATION_ANGLE);
				egl_attribs.push_back(EGL_SURFACE_ORIENTATION_INVERT_Y_ANGLE);
			}
		} else {
			ERR_PRINT(vformat("Failed to get EGL_OPTIMAL_SURFACE_ORIENTATION_ANGLE, error: 0x%08X", eglGetError()));
		}
	}

	if (!egl_attribs.is_empty()) {
		egl_attribs.push_back(EGL_NONE);
	}
#endif

	if (GLAD_EGL_VERSION_1_5) {
		glwindow.egl_surface = eglCreatePlatformWindowSurface(gldisplay.egl_display, gldisplay.egl_config, p_native_window, egl_attribs.ptr());
	} else {
		EGLNativeWindowType *native_window_type = (EGLNativeWindowType *)p_native_window;
		glwindow.egl_surface = eglCreateWindowSurface(gldisplay.egl_display, gldisplay.egl_config, *native_window_type, nullptr);
	}

	if (glwindow.egl_surface == EGL_NO_SURFACE) {
		return ERR_CANT_CREATE;
	}

	glwindow.initialized = true;

#ifdef WINDOWS_ENABLED
	if (gldisplay.has_EGL_ANGLE_surface_orientation) {
		EGLint orientation;
		if (eglQuerySurface(gldisplay.egl_display, glwindow.egl_surface, EGL_SURFACE_ORIENTATION_ANGLE, &orientation)) {
			if (orientation & EGL_SURFACE_ORIENTATION_INVERT_Y_ANGLE && !(orientation & EGL_SURFACE_ORIENTATION_INVERT_X_ANGLE)) {
				glwindow.flipped_y = true;
				print_verbose("EGL: Using optimal surface orientation: Invert Y");
			}
		} else {
			ERR_PRINT(vformat("Failed to get EGL_SURFACE_ORIENTATION_ANGLE, error: 0x%08X", eglGetError()));
		}
	}
#endif

	window_make_current(p_window_id);

	return OK;
}

void EGLManager::window_destroy(DisplayServerEnums::WindowID p_window_id) {
	ERR_FAIL_INDEX(p_window_id, (int)windows.size());

	GLWindow &glwindow = windows[p_window_id];

	if (!glwindow.initialized) {
		return;
	}

	glwindow.initialized = false;

	ERR_FAIL_INDEX(glwindow.gldisplay_id, (int)displays.size());
	GLDisplay &gldisplay = displays[glwindow.gldisplay_id];

	if (glwindow.egl_surface != EGL_NO_SURFACE) {
		eglDestroySurface(gldisplay.egl_display, glwindow.egl_surface);
		glwindow.egl_surface = nullptr;
	}
}

void EGLManager::release_current() {
	if (!current_window) {
		return;
	}

	GLDisplay &current_display = displays[current_window->gldisplay_id];

	eglMakeCurrent(current_display.egl_display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
}

void EGLManager::swap_buffers() {
	if (!current_window) {
		return;
	}

	if (!current_window->initialized) {
		WARN_PRINT("Current OpenGL window is uninitialized!");
		return;
	}

	GLDisplay &current_display = displays[current_window->gldisplay_id];

	eglSwapBuffers(current_display.egl_display, current_window->egl_surface);
}

void EGLManager::window_make_current(DisplayServerEnums::WindowID p_window_id) {
	if (p_window_id == DisplayServerEnums::INVALID_WINDOW_ID) {
		return;
	}

	GLWindow &glwindow = windows[p_window_id];

	if (&glwindow == current_window || !glwindow.initialized) {
		return;
	}

	current_window = &glwindow;

	GLDisplay &current_display = displays[current_window->gldisplay_id];

	eglMakeCurrent(current_display.egl_display, current_window->egl_surface, current_window->egl_surface, current_display.egl_context);

#ifdef WINDOWS_ENABLED
	RasterizerGLES3::set_screen_flipped_y(glwindow.flipped_y);
#endif
}

void EGLManager::set_use_vsync(bool p_use) {
	// We need an active window to get a display to set the vsync.
	if (!current_window) {
		return;
	}

	GLDisplay &disp = displays[current_window->gldisplay_id];

	int swap_interval = p_use ? 1 : 0;

	if (!eglSwapInterval(disp.egl_display, swap_interval)) {
		WARN_PRINT("Could not set V-Sync mode.");
	}

	use_vsync = p_use;
}

bool EGLManager::is_using_vsync() const {
	return use_vsync;
}

EGLContext EGLManager::get_context(DisplayServerEnums::WindowID p_window_id) {
	GLWindow &glwindow = windows[p_window_id];

	if (!glwindow.initialized) {
		return EGL_NO_CONTEXT;
	}

	GLDisplay &display = displays[glwindow.gldisplay_id];

	return display.egl_context;
}

EGLDisplay EGLManager::get_display(DisplayServerEnums::WindowID p_window_id) {
	GLWindow &glwindow = windows[p_window_id];

	if (!glwindow.initialized) {
		return EGL_NO_CONTEXT;
	}

	GLDisplay &display = displays[glwindow.gldisplay_id];

	return display.egl_display;
}

EGLConfig EGLManager::get_config(DisplayServerEnums::WindowID p_window_id) {
	GLWindow &glwindow = windows[p_window_id];

	if (!glwindow.initialized) {
		return nullptr;
	}

	GLDisplay &display = displays[glwindow.gldisplay_id];

	return display.egl_config;
}

Error EGLManager::initialize(void *p_native_display) {
#if defined(GLAD_ENABLED) && !defined(EGL_STATIC)
	// Loading EGL with a new display gets us just the bare minimum API. We'll then
	// have to temporarily get a proper display and reload EGL once again to
	// initialize everything else.
	if (!gladLoaderLoadEGL(EGL_NO_DISPLAY)) {
		ERR_FAIL_V_MSG(ERR_UNAVAILABLE, "Can't load EGL dynamic library.");
	}

	EGLDisplay tmp_display = EGL_NO_DISPLAY;

	if (GLAD_EGL_EXT_platform_base) {
#ifdef EGL_EXT_platform_base
		// eglGetPlatformDisplayEXT wants its attributes as EGLint.
		Vector<EGLint> attribs;
		for (const EGLAttrib &attrib : platform_display_attributes) {
			attribs.push_back((EGLint)attrib);
		}
		tmp_display = eglGetPlatformDisplayEXT(platform_extension_enum, p_native_display, attribs.ptr());
#endif // EGL_EXT_platform_base
	} else {
		WARN_PRINT("EGL: EGL_EXT_platform_base not found during init, using default platform.");
		EGLNativeDisplayType *native_display_type = (EGLNativeDisplayType *)p_native_display;
		tmp_display = eglGetDisplay(*native_display_type);
	}

	if (tmp_display == EGL_NO_DISPLAY) {
		eglTerminate(tmp_display);
		ERR_FAIL_V_MSG(ERR_UNAVAILABLE, "Can't get a valid initial EGL display.");
	}

	eglInitialize(tmp_display, nullptr, nullptr);

	int version = gladLoaderLoadEGL(tmp_display);
	if (!version) {
		eglTerminate(tmp_display);
		ERR_FAIL_V_MSG(ERR_UNAVAILABLE, "Can't load EGL dynamic library.");
	}

	int major = GLAD_VERSION_MAJOR(version);
	int minor = GLAD_VERSION_MINOR(version);

	print_verbose(vformat("Loaded EGL %d.%d", major, minor));

	ERR_FAIL_COND_V_MSG(!GLAD_EGL_VERSION_1_4, ERR_UNAVAILABLE, vformat("EGL version is too old! %d.%d < 1.4", major, minor));

	eglTerminate(tmp_display);
#endif

#ifdef EGL_ANDROID_blob_cache
	shader_cache_dir = Engine::get_shader_cache_path();
	if (shader_cache_dir.is_empty()) {
		shader_cache_dir = "user://";
	}
	Error err = OK;
	Ref<DirAccess> da = DirAccess::open(shader_cache_dir);
	if (da.is_null()) {
		ERR_PRINT("EGL: Can't create shader cache folder, no shader caching will happen: " + shader_cache_dir);
		shader_cache_dir = String();
	} else {
		err = da->change_dir(String("shader_cache").path_join("EGL"));
		if (err != OK) {
			err = da->make_dir_recursive(String("shader_cache").path_join("EGL"));
		}
		if (err != OK) {
			ERR_PRINT("EGL: Can't create shader cache folder, no shader caching will happen: " + shader_cache_dir);
			shader_cache_dir = String();
		} else {
			shader_cache_dir = shader_cache_dir.path_join(String("shader_cache").path_join("EGL"));
		}
	}
#endif

	String client_extensions_string = eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);

	// If the above method fails, we don't support client extensions, so there's nothing to check.
	if (eglGetError() == EGL_SUCCESS) {
		const char *platform = platform_extension_name;
		if (!client_extensions_string.split(" ").has(platform)) {
			ERR_FAIL_V_MSG(ERR_UNAVAILABLE, vformat("EGL platform extension \"%s\" not found.", platform));
		}
	}

	return OK;
}

void EGLManager::window_resize(DisplayServerEnums::WindowID p_window_id, int p_width, int p_height) {
#if defined(WINDOWS_ENABLED) && defined(ANGLE_ENABLED)
	window_make_current(p_window_id);
	eglWaitNative(EGL_CORE_NATIVE_ENGINE);
#endif
}

EGLManager::EGLManager(const char *p_ext_name, EGLenum p_ext_enum, EGLenum p_api_enum, const Vector<EGLint> &p_attribs, const Vector<EGLAttrib> &p_display_attribs) :
		platform_extension_name(p_ext_name),
		platform_extension_enum(p_ext_enum),
		platform_api_enum(p_api_enum),
		platform_context_attribs(p_attribs),
		platform_display_attributes(p_display_attribs) {
}

EGLManager::~EGLManager() {
	for (unsigned int i = 0; i < displays.size(); i++) {
		eglTerminate(displays[i].egl_display);
	}
}

#endif // EGL_ENABLED

// ---------------------------------------------------------------------------
// PulseAudio Driver (AudioDriverPulseAudio)
// ---------------------------------------------------------------------------

#ifdef PULSEAUDIO_ENABLED

#ifdef ALSAMIDI_ENABLED
#ifdef SOWRAP_ENABLED
extern "C" {
extern int initialize_asound(int verbose);
}
#else
#include <alsa/asoundlib.h>
#endif
#endif

void AudioDriverPulseAudio::pa_state_cb(pa_context* c, void* userdata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	switch (pa_context_get_state(c)) {
	case PA_CONTEXT_TERMINATED:
		print_verbose("PulseAudio: context terminated");
		ad->pa_ready = -1;
		break;
	case PA_CONTEXT_FAILED:
		print_verbose("PulseAudio: context failed");
		ad->pa_ready = -1;
		break;
	case PA_CONTEXT_READY:
		print_verbose("PulseAudio: context ready");
		ad->pa_ready = 1;
		break;
	default:
		print_verbose("PulseAudio: context other");
		// TODO: Check if we want to handle some of the other
		// PA context states like PA_CONTEXT_UNCONNECTED.
		break;
	}
}

void AudioDriverPulseAudio::pa_sink_info_cb(
	pa_context* c, const pa_sink_info* l, int eol, void* userdata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	// If eol is set to a positive number, you're at the end of the list
	if (eol > 0) {
		return;
	}

	// If eol is set to a negative number there's an error.
	if (eol < 0) {
		ERR_PRINT("PulseAudio: sink info error: " + String(pa_strerror(pa_context_errno(c))));
		ad->pa_status--;
		return;
	}

	ad->pa_map = l->channel_map;
	ad->pa_status++;
}

void AudioDriverPulseAudio::pa_source_info_cb(
	pa_context* c, const pa_source_info* l, int eol, void* userdata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	// If eol is set to a positive number, you're at the end of the list
	if (eol > 0) {
		return;
	}

	// If eol is set to a negative number there's an error.
	if (eol < 0) {
		ERR_PRINT("PulseAudio: sink info error: " + String(pa_strerror(pa_context_errno(c))));
		ad->pa_status--;
		return;
	}

	ad->pa_rec_map = l->channel_map;
	ad->pa_status++;
}

void AudioDriverPulseAudio::pa_server_info_cb(
	pa_context* c, const pa_server_info* i, void* userdata)
{
	ERR_FAIL_NULL_MSG(i, "PulseAudio server info is null.");
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	ad->default_input_device = i->default_source_name;
	ad->default_output_device = i->default_sink_name;
	ad->pa_status++;
}

Error AudioDriverPulseAudio::detect_channels(bool input)
{
	pa_channel_map_init_stereo(input ? &pa_rec_map : &pa_map);

	String device = input ? input_device_name : output_device_name;
	if (device == "Default") {
		// Get the default output device name
		pa_status = 0;
		pa_operation* pa_op = pa_context_get_server_info(
			pa_ctx, &AudioDriverPulseAudio::pa_server_info_cb, (void*)this);
		if (pa_op) {
			while (pa_status == 0) {
				int ret = pa_mainloop_iterate(pa_ml, 1, nullptr);
				if (ret < 0) {
					ERR_PRINT("pa_mainloop_iterate error");
				}
			}

			pa_operation_unref(pa_op);
		}
		else {
			ERR_PRINT("pa_context_get_server_info error: " +
					  String(pa_strerror(pa_context_errno(pa_ctx))));
			return FAILED;
		}
	}

	if (device == "Default") {
		device = input ? default_input_device : default_output_device;
	}
	print_verbose("PulseAudio: Detecting channels for device: " + device);

	CharString device_utf8 = device.utf8();

	// Now using the device name get the amount of channels
	pa_status = 0;
	pa_operation* pa_op;
	if (input) {
		pa_op = pa_context_get_source_info_by_name(
			pa_ctx, device_utf8.get_data(), &AudioDriverPulseAudio::pa_source_info_cb, (void*)this);
	}
	else {
		pa_op = pa_context_get_sink_info_by_name(
			pa_ctx, device_utf8.get_data(), &AudioDriverPulseAudio::pa_sink_info_cb, (void*)this);
	}

	if (pa_op) {
		while (pa_status == 0) {
			int ret = pa_mainloop_iterate(pa_ml, 1, nullptr);
			if (ret < 0) {
				ERR_PRINT("pa_mainloop_iterate error");
			}
		}

		pa_operation_unref(pa_op);

		if (pa_status == -1) {
			return FAILED;
		}
	}
	else {
		if (input) {
			ERR_PRINT("pa_context_get_source_info_by_name error");
		}
		else {
			ERR_PRINT("pa_context_get_sink_info_by_name error");
		}
	}

	return OK;
}

Error AudioDriverPulseAudio::init_output_device()
{
	// If there is a specified output device, check that it is really present
	if (output_device_name != "Default") {
		PackedStringArray list = get_output_device_list();
		if (!list.has(output_device_name)) {
			output_device_name = "Default";
			new_output_device = "Default";
		}
	}

	// Detect the amount of channels PulseAudio is using
	// Note: If using an even amount of channels (2, 4, etc) channels and pa_map.channels will be
	// equal, if not then pa_map.channels will have the real amount of channels PulseAudio is using
	// and channels will have the amount of channels Godot is using (in this case it's
	// pa_map.channels + 1)
	Error err = detect_channels();
	if (err != OK) {
		// This most likely means there are no sinks.
		ERR_PRINT("PulseAudio: init_output_device failed to detect number of output channels");
		return err;
	}

	switch (pa_map.channels) {
	case 1: // Mono
	case 3: // Surround 2.1
	case 5: // Surround 5.0
	case 7: // Surround 7.0
		channels = pa_map.channels + 1;
		break;

	case 2: // Stereo
	case 4: // Surround 4.0
	case 6: // Surround 5.1
	case 8: // Surround 7.1
		channels = pa_map.channels;
		break;

	default:
		WARN_PRINT("PulseAudio: Unsupported number of output channels: " + itos(pa_map.channels));
		pa_channel_map_init_stereo(&pa_map);
		channels = 2;
		break;
	}

	int tmp_latency = Engine::get_audio_output_latency();
	buffer_frames = Math::closest_power_of_2(tmp_latency * mix_rate / 1000);
	pa_buffer_size = buffer_frames * pa_map.channels;

	print_verbose("PulseAudio: detected " + itos(pa_map.channels) + " output channels");
	print_verbose("PulseAudio: audio buffer frames: " + itos(buffer_frames) +
				  " calculated output latency: " + itos(buffer_frames * 1000 / mix_rate) + "ms");

	pa_sample_spec spec;
	spec.format = PA_SAMPLE_S16LE;
	spec.channels = pa_map.channels;
	spec.rate = mix_rate;
	pa_map.map[0] = PA_CHANNEL_POSITION_FRONT_LEFT;
	pa_map.map[1] = PA_CHANNEL_POSITION_FRONT_RIGHT;
	pa_map.map[2] = PA_CHANNEL_POSITION_FRONT_CENTER;
	pa_map.map[3] = PA_CHANNEL_POSITION_LFE;
	pa_map.map[4] = PA_CHANNEL_POSITION_REAR_LEFT;
	pa_map.map[5] = PA_CHANNEL_POSITION_REAR_RIGHT;
	pa_map.map[6] = PA_CHANNEL_POSITION_SIDE_LEFT;
	pa_map.map[7] = PA_CHANNEL_POSITION_SIDE_RIGHT;

	pa_str = pa_stream_new(pa_ctx, "Sound", &spec, &pa_map);
	if (pa_str == nullptr) {
		ERR_PRINT(
			"PulseAudio: pa_stream_new error: " + String(pa_strerror(pa_context_errno(pa_ctx))));
		ERR_FAIL_V(ERR_CANT_OPEN);
	}

	pa_buffer_attr attr;
	// set to appropriate buffer length (in bytes) from global settings
	// Note: PulseAudio defaults to 4 fragments, which means that the actual
	// latency is tlength / fragments. It seems that the PulseAudio has no way
	// to get the fragments number so we're hardcoding this to the default of 4
	const int fragments = 4;
	attr.tlength = pa_buffer_size * sizeof(int16_t) * fragments;
	// set them to be automatically chosen
	attr.prebuf = (uint32_t)-1;
	attr.maxlength = (uint32_t)-1;
	attr.minreq = (uint32_t)-1;

	CharString output_device_name_nondefault =
		output_device_name == "Default" ? CharString() : output_device_name.utf8();
	const char* dev = output_device_name_nondefault.ptr(); // nullptr on CharString()

	pa_stream_flags flags = pa_stream_flags(
		PA_STREAM_INTERPOLATE_TIMING | PA_STREAM_ADJUST_LATENCY | PA_STREAM_AUTO_TIMING_UPDATE);
	int error_code = pa_stream_connect_playback(pa_str, dev, &attr, flags, nullptr, nullptr);
	ERR_FAIL_COND_V(error_code < 0, ERR_CANT_OPEN);

	samples_in.resize(buffer_frames * channels);
	samples_out.resize(pa_buffer_size);

	// Reset audio input to keep synchronization.
	base.input_position = 0;
	base.input_size = 0;

	return OK;
}

Error AudioDriverPulseAudio::init()
{
#ifdef SOWRAP_ENABLED
#ifdef DEBUG_ENABLED
	int dylibloader_verbose = 1;
#else
	int dylibloader_verbose = 0;
#endif
#ifdef ALSAMIDI_ENABLED
	// If using PulseAudio with ALSA MIDI, we need to initialize ALSA as well
	initialize_asound(dylibloader_verbose);
#endif
	if (initialize_pulse(dylibloader_verbose)) {
		return ERR_CANT_OPEN;
	}
#endif
	bool ver_ok = false;
	String version = String::utf8(pa_get_library_version());
	Vector<String> ver_parts = version.split(".");
	if (ver_parts.size() >= 2) {
		ver_ok = (ver_parts[0].to_int() >= 8); // 8.0.0
	}
	print_verbose(vformat("PulseAudio %s detected.", version));
	if (!ver_ok) {
		print_verbose("Unsupported PulseAudio library version!");
		return ERR_CANT_OPEN;
	}

	active.clear();
	exit_thread.clear();

	mix_rate = _get_configured_mix_rate();

	pa_ml = pa_mainloop_new();
	ERR_FAIL_NULL_V(pa_ml, ERR_CANT_OPEN);

	String context_name;
	if (Engine::is_editor_hint()) {
		context_name = VLTR_VERSION_NAME " Editor";
	}
	else {
		if (context_name.is_empty()) {
			context_name = VLTR_VERSION_NAME " Project";
		}
	}

	pa_ctx = pa_context_new(pa_mainloop_get_api(pa_ml), context_name.utf8().ptr());
	ERR_FAIL_NULL_V(pa_ctx, ERR_CANT_OPEN);

	pa_ready = 0;
	pa_context_set_state_callback(pa_ctx, pa_state_cb, (void*)this);

	int ret = pa_context_connect(pa_ctx, nullptr, PA_CONTEXT_NOFLAGS, nullptr);
	if (ret < 0) {
		if (pa_ctx) {
			pa_context_unref(pa_ctx);
			pa_ctx = nullptr;
		}

		if (pa_ml) {
			pa_mainloop_free(pa_ml);
			pa_ml = nullptr;
		}

		return ERR_CANT_OPEN;
	}

	while (pa_ready == 0) {
		ret = pa_mainloop_iterate(pa_ml, 1, nullptr);
		if (ret < 0) {
			ERR_PRINT("pa_mainloop_iterate error");
		}
	}

	if (pa_ready < 0) {
		if (pa_ctx) {
			pa_context_disconnect(pa_ctx);
			pa_context_unref(pa_ctx);
			pa_ctx = nullptr;
		}

		if (pa_ml) {
			pa_mainloop_free(pa_ml);
			pa_ml = nullptr;
		}

		return ERR_CANT_OPEN;
	}

	init_output_device();
	thread.start(AudioDriverPulseAudio::thread_func, this);

	return OK;
}

float AudioDriverPulseAudio::get_latency()
{
	lock();

	if (pa_str == nullptr) {
		unlock();
		return 0;
	}

	pa_usec_t pa_lat = 0;
	if (pa_stream_get_state(pa_str) == PA_STREAM_READY) {
		int negative = 0;

		if (pa_stream_get_latency(pa_str, &pa_lat, &negative) >= 0) {
			if (negative) {
				pa_lat = 0;
			}
		}
	}

	if (pa_lat > 0) {
		latency = double(pa_lat) / 1000000.0;
	}

	unlock();
	return latency;
}

void AudioDriverPulseAudio::thread_func(void* p_udata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(p_udata);
	unsigned int write_ofs = 0;
	size_t avail_bytes = 0;
	uint64_t default_device_msec = OS::get_ticks_msec();
	int last_reported_errno = PA_OK;

	while (!ad->exit_thread.is_set()) {
		size_t read_bytes = 0;
		size_t written_bytes = 0;

		if (avail_bytes == 0) {
			ad->lock();
			ad->start_counting_ticks();

			if (!ad->active.is_set()) {
				ad->samples_out.fill(0);
			}
			else {
				ad->audio_server_process(ad->buffer_frames, ad->samples_in.ptrw());

				int16_t* out_ptr = ad->samples_out.ptrw();

				if (ad->channels == ad->pa_map.channels) {
					for (unsigned int i = 0; i < ad->pa_buffer_size; i++) {
						out_ptr[i] = ad->samples_in[i] >> 16;
					}
				}
				else {
					// Uneven amount of channels
					unsigned int in_idx = 0;
					unsigned int out_idx = 0;

					for (unsigned int i = 0; i < ad->buffer_frames; i++) {
						for (int j = 0; j < ad->pa_map.channels - 1; j++) {
							out_ptr[out_idx++] = ad->samples_in[in_idx++] >> 16;
						}
						uint32_t l = ad->samples_in[in_idx++] >> 16;
						uint32_t r = ad->samples_in[in_idx++] >> 16;
						out_ptr[out_idx++] = (l + r) / 2;
					}
				}
			}

			avail_bytes = ad->pa_buffer_size * sizeof(int16_t);
			write_ofs = 0;
			ad->stop_counting_ticks();
			ad->unlock();
		}

		ad->lock();
		ad->start_counting_ticks();

		int ret;
		do {
			ret = pa_mainloop_iterate(ad->pa_ml, 0, nullptr);
		} while (ret > 0);

		if (avail_bytes > 0 && pa_stream_get_state(ad->pa_str) == PA_STREAM_READY) {
			size_t bytes = pa_stream_writable_size(ad->pa_str);
			if (bytes > 0) {
				size_t bytes_to_write = MIN(bytes, avail_bytes);
				const void* ptr = ad->samples_out.ptr();
				ret = pa_stream_write(ad->pa_str, (char*)ptr + write_ofs, bytes_to_write, nullptr,
					0LL, PA_SEEK_RELATIVE);
				if (ret != 0) {
					ERR_PRINT("PulseAudio: pa_stream_write error: " + String(pa_strerror(ret)));
				}
				else {
					avail_bytes -= bytes_to_write;
					write_ofs += bytes_to_write;
					written_bytes += bytes_to_write;
				}
			}
		}

		// User selected a new output device, finish the current one so we'll init the new output
		// device
		if (ad->output_device_name != ad->new_output_device) {
			ad->output_device_name = ad->new_output_device;
			ad->finish_output_device();

			Error err = ad->init_output_device();
			if (err != OK) {
				ERR_PRINT("PulseAudio: init_output_device error");
				ad->output_device_name = "Default";
				ad->new_output_device = "Default";

				err = ad->init_output_device();
				if (err != OK) {
					ad->active.clear();
					ad->exit_thread.set();
					break;
				}
			}

			avail_bytes = 0;
			write_ofs = 0;
		}

		// If we're using the default output device, check that the current output device is still
		// the default
		if (ad->output_device_name == "Default") {
			uint64_t msec = OS::get_ticks_msec();
			if (msec > (default_device_msec + 1000)) {
				String old_default_device = ad->default_output_device;

				default_device_msec = msec;

				ad->pa_status = 0;
				pa_operation* pa_op = pa_context_get_server_info(
					ad->pa_ctx, &AudioDriverPulseAudio::pa_server_info_cb, (void*)ad);
				if (pa_op) {
					while (ad->pa_status == 0) {
						ret = pa_mainloop_iterate(ad->pa_ml, 1, nullptr);
						if (ret < 0) {
							ERR_PRINT("pa_mainloop_iterate error");
						}
					}

					pa_operation_unref(pa_op);
				}
				else {
					int pa_errno = pa_context_errno(ad->pa_ctx);
					if (pa_errno != last_reported_errno) {
						last_reported_errno = pa_errno;
						ERR_PRINT(
							"pa_context_get_server_info error: " + String(pa_strerror(pa_errno)));
					}
				}

				if (old_default_device != ad->default_output_device) {
					ad->finish_output_device();

					Error err = ad->init_output_device();
					if (err != OK) {
						ERR_PRINT("PulseAudio: init_output_device error");
						ad->active.clear();
						ad->exit_thread.set();
						break;
					}

					avail_bytes = 0;
					write_ofs = 0;
				}
			}
		}

		if (ad->pa_rec_str && pa_stream_get_state(ad->pa_rec_str) == PA_STREAM_READY) {
			size_t bytes = pa_stream_readable_size(ad->pa_rec_str);
			if (bytes > 0) {
				const void* ptr = nullptr;
				size_t maxbytes = ad->base.input_buffer.size() * sizeof(int16_t);

				bytes = MIN(bytes, maxbytes);
				ret = pa_stream_peek(ad->pa_rec_str, &ptr, &bytes);
				if (ret != 0) {
					ERR_PRINT("pa_stream_peek error");
				}
				else {
					int16_t* srcptr = (int16_t*)ptr;
					for (size_t i = bytes >> 1; i > 0; i--) {
						int32_t sample = int32_t(*srcptr++) << 16;
						ad->input_buffer_write(sample);

						if (ad->pa_rec_map.channels == 1) {
							// In case input device is single channel convert it to Stereo
							ad->input_buffer_write(sample);
						}
					}

					read_bytes += bytes;
					ret = pa_stream_drop(ad->pa_rec_str);
					if (ret != 0) {
						ERR_PRINT("pa_stream_drop error");
					}
				}
			}

			// User selected a new input device, finish the current one so we'll init the new input
			// device (If `AudioServer.set_input_device()` did not set the value when the microphone
			// was running,
			//  this section with its problematic error handling could be deleted.)
			if (ad->input_device_name != ad->new_input_device) {
				ad->input_device_name = ad->new_input_device;
				ad->finish_input_device();

				Error err = ad->init_input_device();
				if (err != OK) {
					ERR_PRINT("PulseAudio: init_input_device error");
					ad->input_device_name = "Default";
					ad->new_input_device = "Default";

					err = ad->init_input_device();
					if (err != OK) {
						ad->active.clear();
						ad->exit_thread.set();
						break;
					}
				}
			}
		}

		ad->stop_counting_ticks();
		ad->unlock();

		// Let the thread rest a while if we haven't read or write anything
		if (written_bytes == 0 && read_bytes == 0) {
			OS::delay_usec(1000);
		}
	}
}

void AudioDriverPulseAudio::start() { active.set(); }

int AudioDriverPulseAudio::get_mix_rate() const { return mix_rate; }

AudioDriver::SpeakerMode AudioDriverPulseAudio::get_speaker_mode() const
{
	return get_speaker_mode_by_total_channels(channels);
}

void AudioDriverPulseAudio::pa_sinklist_cb(
	pa_context* c, const pa_sink_info* l, int eol, void* userdata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	// If eol is set to a positive number, you're at the end of the list
	if (eol > 0) {
		return;
	}

	ad->pa_devices.push_back(l->name);
	ad->pa_status++;
}

PackedStringArray AudioDriverPulseAudio::get_output_device_list()
{
	pa_devices.clear();
	pa_devices.push_back("Default");

	if (pa_ctx == nullptr) {
		return pa_devices;
	}

	lock();

	// Get the output device list
	pa_status = 0;
	pa_operation* pa_op = pa_context_get_sink_info_list(pa_ctx, pa_sinklist_cb, (void*)this);
	if (pa_op) {
		while (pa_status == 0) {
			int ret = pa_mainloop_iterate(pa_ml, 1, nullptr);
			if (ret < 0) {
				ERR_PRINT("pa_mainloop_iterate error");
			}
		}

		pa_operation_unref(pa_op);
	}
	else {
		ERR_PRINT("pa_context_get_server_info error");
	}

	unlock();

	return pa_devices;
}

String AudioDriverPulseAudio::get_output_device() { return output_device_name; }

void AudioDriverPulseAudio::set_output_device(const String& p_name)
{
	lock();
	new_output_device = p_name;
	unlock();
}

void AudioDriverPulseAudio::lock() { mutex.lock(); }

void AudioDriverPulseAudio::unlock() { mutex.unlock(); }

void AudioDriverPulseAudio::finish_output_device()
{
	if (pa_str) {
		pa_stream_disconnect(pa_str);
		pa_stream_unref(pa_str);
		pa_str = nullptr;
	}
}

void AudioDriverPulseAudio::finish()
{
	if (!thread.is_started()) {
		return;
	}

	exit_thread.set();
	if (thread.is_started()) {
		thread.wait_to_finish();
	}

	finish_output_device();

	if (pa_ctx) {
		pa_context_disconnect(pa_ctx);
		pa_context_unref(pa_ctx);
		pa_ctx = nullptr;
	}

	if (pa_ml) {
		pa_mainloop_free(pa_ml);
		pa_ml = nullptr;
	}
}

Error AudioDriverPulseAudio::init_input_device()
{
	if (pa_rec_str) {
		return ERR_ALREADY_IN_USE;
	}

	// If there is a specified input device, check that it is really present
	if (input_device_name != "Default") {
		PackedStringArray list = get_input_device_list();
		if (!list.has(input_device_name)) {
			input_device_name = "Default";
			new_input_device = "Default";
		}
	}

	detect_channels(true);
	switch (pa_rec_map.channels) {
	case 1: // Mono
	case 2: // Stereo
		break;

	default:
		WARN_PRINT(
			"PulseAudio: Unsupported number of input channels: " + itos(pa_rec_map.channels));
		pa_channel_map_init_stereo(&pa_rec_map);
		break;
	}

	print_verbose("PulseAudio: detected " + itos(pa_rec_map.channels) + " input channels");

	pa_sample_spec spec;

	spec.format = PA_SAMPLE_S16LE;
	spec.channels = pa_rec_map.channels;
	spec.rate = mix_rate;

	int input_latency = 30;
	int input_buffer_frames = Math::closest_power_of_2(input_latency * mix_rate / 1000);
	int input_buffer_size = input_buffer_frames * spec.channels;

	pa_buffer_attr attr = {};
	attr.maxlength = (uint32_t)-1;
	attr.fragsize = input_buffer_size * sizeof(int16_t);

	pa_rec_str = pa_stream_new(pa_ctx, "Record", &spec, &pa_rec_map);
	if (pa_rec_str == nullptr) {
		ERR_PRINT(
			"PulseAudio: pa_stream_new error: " + String(pa_strerror(pa_context_errno(pa_ctx))));
		ERR_FAIL_V(ERR_CANT_OPEN);
	}

	CharString output_device_name_nondefault =
		output_device_name == "Default" ? CharString() : output_device_name.utf8();
	const char* dev = output_device_name_nondefault.ptr(); // nullptr on CharString()

	pa_stream_flags flags = pa_stream_flags(
		PA_STREAM_INTERPOLATE_TIMING | PA_STREAM_ADJUST_LATENCY | PA_STREAM_AUTO_TIMING_UPDATE);
	int error_code = pa_stream_connect_record(pa_rec_str, dev, &attr, flags);
	if (error_code < 0) {
		ERR_PRINT("PulseAudio: pa_stream_connect_record error: " + String(pa_strerror(error_code)));
		ERR_FAIL_V(ERR_CANT_OPEN);
	}

	input_buffer_init(input_buffer_frames);

	print_verbose("PulseAudio: detected " + itos(pa_rec_map.channels) + " input channels");
	print_verbose("PulseAudio: input buffer frames: " + itos(input_buffer_frames) +
				  " calculated latency: " + itos(input_buffer_frames * 1000 / mix_rate) + "ms");

	return OK;
}

void AudioDriverPulseAudio::finish_input_device()
{
	if (pa_rec_str) {
		int ret = pa_stream_disconnect(pa_rec_str);
		if (ret != 0) {
			ERR_PRINT("PulseAudio: pa_stream_disconnect error: " + String(pa_strerror(ret)));
		}
		pa_stream_unref(pa_rec_str);
		pa_rec_str = nullptr;
	}
}

Error AudioDriverPulseAudio::input_start()
{
	lock();
	Error err = init_input_device();
	unlock();

	return err;
}

Error AudioDriverPulseAudio::input_stop()
{
	lock();
	finish_input_device();
	unlock();

	return OK;
}

void AudioDriverPulseAudio::pa_sourcelist_cb(
	pa_context* c, const pa_source_info* l, int eol, void* userdata)
{
	AudioDriverPulseAudio* ad = static_cast<AudioDriverPulseAudio*>(userdata);

	// If eol is set to a positive number, you're at the end of the list
	if (eol > 0) {
		return;
	}

	if (l->monitor_of_sink == PA_INVALID_INDEX) {
		ad->pa_rec_devices.push_back(l->name);
	}

	ad->pa_status++;
}

PackedStringArray AudioDriverPulseAudio::get_input_device_list()
{
	pa_rec_devices.clear();
	pa_rec_devices.push_back("Default");

	if (pa_ctx == nullptr) {
		return pa_rec_devices;
	}

	lock();

	// Get the device list
	pa_status = 0;
	pa_operation* pa_op = pa_context_get_source_info_list(pa_ctx, pa_sourcelist_cb, (void*)this);
	if (pa_op) {
		while (pa_status == 0) {
			int ret = pa_mainloop_iterate(pa_ml, 1, nullptr);
			if (ret < 0) {
				ERR_PRINT("pa_mainloop_iterate error");
			}
		}

		pa_operation_unref(pa_op);
	}
	else {
		ERR_PRINT("pa_context_get_server_info error");
	}

	unlock();

	return pa_rec_devices;
}

String AudioDriverPulseAudio::get_input_device()
{
	lock();
	String name = input_device_name;
	unlock();

	return name;
}

void AudioDriverPulseAudio::set_input_device(const String& p_name)
{
	lock();
	new_input_device = p_name;
	unlock();
}

static const AudioDriverOps k_audio_driver_pulse_ops = {
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->get_name(); },
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->init(); },
	[](void* p_ud) { static_cast<AudioDriverPulseAudio*>(p_ud)->start(); },
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->get_mix_rate(); },
	nullptr,
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->get_speaker_mode(); },
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->get_latency(); },
	[](void* p_ud) { static_cast<AudioDriverPulseAudio*>(p_ud)->lock(); },
	[](void* p_ud) { static_cast<AudioDriverPulseAudio*>(p_ud)->unlock(); },
	[](void* p_ud) { static_cast<AudioDriverPulseAudio*>(p_ud)->finish(); },
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->get_output_device_list(); },
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->get_output_device(); },
	[](void* p_ud, const String& p_name) { static_cast<AudioDriverPulseAudio*>(p_ud)->set_output_device(p_name); },
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->input_start(); },
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->input_stop(); },
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->get_input_device_list(); },
	[](void* p_ud) { return static_cast<AudioDriverPulseAudio*>(p_ud)->get_input_device(); },
	[](void* p_ud, const String& p_name) { static_cast<AudioDriverPulseAudio*>(p_ud)->set_input_device(p_name); },
};

AudioDriverPulseAudio::AudioDriverPulseAudio()
{
	base.ops = &k_audio_driver_pulse_ops;
	base.userdata = this;
	samples_in.clear();
	samples_out.clear();
}

#endif // PULSEAUDIO_ENABLED

// ---------------------------------------------------------------------------
// Windows FileAccess (FileAccessWindows)
// ---------------------------------------------------------------------------

#ifdef WINDOWS_ENABLED

#include <io.h>
#include <share.h> // _SH_DENYNO
#include <shlwapi.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <tchar.h>

#include <cerrno>
#include <cwchar>

#ifdef _MSC_VER
#define S_ISREG(m) ((m) & _S_IFREG)
#endif

void FileAccessWindows::check_errors(bool p_write) const {
	ERR_FAIL_NULL(f);

	last_error = OK;
	if (ferror(f)) {
		if (p_write) {
			last_error = ERR_FILE_CANT_WRITE;
		} else {
			last_error = ERR_FILE_CANT_READ;
		}
	}
	if (!p_write && feof(f)) {
		last_error = ERR_FILE_EOF;
	}
}

bool FileAccessWindows::is_path_invalid(const String &p_path) {
	// Check for invalid operating system file.
	String fname = p_path.get_file().to_lower();
	if (fname.ends_with(".") || fname.ends_with(" ")) {
		return true;
	}

	int dot = fname.find_char('.');
	if (dot != -1) {
		fname = fname.substr(0, dot);
	}
	return invalid_files.has(fname);
}

String FileAccessWindows::fix_path(const String &p_path) const {
	String r_path = FileAccess::fix_path(p_path);

	if (r_path.is_relative_path()) {
		Char16String current_dir_name;
		size_t str_len = GetCurrentDirectoryW(0, nullptr);
		current_dir_name.resize_uninitialized(str_len + 1);
		GetCurrentDirectoryW(current_dir_name.size(), (LPWSTR)current_dir_name.ptrw());
		r_path = String::utf16((const char16_t *)current_dir_name.get_data()).trim_prefix(R"(\\?\)").replace_char('\\', '/').path_join(r_path);
	}
	r_path = r_path.simplify_path();
	r_path = r_path.replace_char('/', '\\');
	if (!r_path.is_network_share_path() && !r_path.begins_with(R"(\\?\)")) {
		r_path = R"(\\?\)" + r_path;
	}
	return r_path;
}

Error FileAccessWindows::open_internal(const String &p_path, int p_mode_flags) {
	if (is_path_invalid(p_path)) {
#ifdef DEBUG_ENABLED
		if (p_mode_flags != READ) {
			WARN_PRINT("The path :" + p_path + " is a reserved Windows system pipe, so it can't be used for creating files.");
		}
#endif
		return ERR_INVALID_PARAMETER;
	}

	_close();

	path_src = p_path;
	path = fix_path(p_path);

	const WCHAR *mode_string;

	if (p_mode_flags == READ) {
		mode_string = L"rb";
	} else if (p_mode_flags == WRITE) {
		mode_string = L"wb";
	} else if (p_mode_flags == READ_WRITE) {
		mode_string = L"rb+";
	} else if (p_mode_flags == WRITE_READ) {
		mode_string = L"wb+";
	} else {
		return ERR_INVALID_PARAMETER;
	}

	if (path.ends_with(":\\") || path.ends_with(":")) {
		return ERR_FILE_CANT_OPEN;
	}
	DWORD file_attr = GetFileAttributesW((LPCWSTR)(path.utf16().get_data()));
	if (file_attr != INVALID_FILE_ATTRIBUTES && (file_attr & FILE_ATTRIBUTE_DIRECTORY)) {
		return ERR_FILE_CANT_OPEN;
	}

#ifdef TOOLS_ENABLED
	// Windows is case insensitive in the default configuration, but other platforms can be sensitive to it
	// To ease cross-platform development, we issue a warning if users try to access
	// a file using the wrong case (which *works* on Windows, but won't on other
	// platforms), we only check for relative paths, or paths in res:// or user://,
	// other paths aren't likely to be portable anyway.
	if (p_mode_flags == READ && (p_path.is_relative_path() || get_access_type() != ACCESS_FILESYSTEM)) {
		String base_path = FileAccess::fix_path(p_path);
		String working_path;
		String proper_path;

		if (get_access_type() == ACCESS_RESOURCES) {
			if (ProjectSettings::is_initialized()) {
				working_path = ProjectSettings::get_resource_path();
				if (!working_path.is_empty()) {
					base_path = working_path.path_to_file(base_path);
				}
			}
			proper_path = "res://";
		} else if (get_access_type() == ACCESS_USERDATA) {
			working_path = OS::get_user_data_dir();
			if (!working_path.is_empty()) {
				base_path = working_path.path_to_file(base_path);
			}
			proper_path = "user://";
		}
		working_path = fix_path(working_path);

		WIN32_FIND_DATAW d;
		Vector<String> parts = base_path.simplify_path().split("/");

		bool mismatch = false;

		for (const String &part : parts) {
			working_path = working_path + "\\" + part;

			HANDLE fnd = FindFirstFileW((LPCWSTR)(working_path.utf16().get_data()), &d);
			if (fnd == INVALID_HANDLE_VALUE) {
				mismatch = false;
				break;
			}

			const String fname = String::utf16((const char16_t *)(d.cFileName));

			FindClose(fnd);

			if (!mismatch) {
				mismatch = (part != fname && part.findn(fname) == 0);
			}

			proper_path = proper_path.path_join(fname);
		}

		if (mismatch) {
			WARN_PRINT("Case mismatch opening requested file '" + p_path + "', stored as '" + proper_path + "' in the filesystem. This file will not open when exported to other case-sensitive platforms.");
		}
	}
#endif

	if (is_backup_save_enabled() && p_mode_flags == WRITE) {
		save_path = path;
		// Create a temporary file in the same directory as the target file.
		// Note: do not use GetTempFileNameW, it's not long path aware!
		String tmpfile;
		uint64_t id = OS::get_ticks_usec();
		while (true) {
			tmpfile = path + itos(id++) + ".tmp";
			HANDLE handle = CreateFileW((LPCWSTR)tmpfile.utf16().get_data(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (handle != INVALID_HANDLE_VALUE) {
				CloseHandle(handle);
				break;
			}
			if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_SHARING_VIOLATION) {
				last_error = ERR_FILE_CANT_WRITE;
				return FAILED;
			}
		}
		path = tmpfile;
	}

	f = _wfsopen((LPCWSTR)(path.utf16().get_data()), mode_string, is_backup_save_enabled() ? ((p_mode_flags == READ) ? _SH_DENYWR : _SH_DENYRW) : _SH_DENYNO);

	if (f == nullptr) {
		switch (errno) {
			case ENOENT: {
				last_error = ERR_FILE_NOT_FOUND;
			} break;
			default: {
				last_error = ERR_FILE_CANT_OPEN;
			} break;
		}
		return last_error;
	} else {
		last_error = OK;
		flags = p_mode_flags;
		return OK;
	}
}

void FileAccessWindows::_close() {
	if (!f) {
		return;
	}

	fclose(f);
	f = nullptr;

	if (!save_path.is_empty()) {
		// This workaround of trying multiple times is added to deal with paranoid Windows
		// antiviruses that love reading just written files even if they are not executable, thus
		// locking the file and preventing renaming from happening.

		bool rename_error = true;
		const Char16String &path_utf16 = path.utf16();
		const Char16String &save_path_utf16 = save_path.utf16();
		for (int i = 0; i < 1000; i++) {
			if (ReplaceFileW((LPCWSTR)(save_path_utf16.get_data()), (LPCWSTR)(path_utf16.get_data()), nullptr, REPLACEFILE_IGNORE_MERGE_ERRORS | REPLACEFILE_IGNORE_ACL_ERRORS, nullptr, nullptr)) {
				rename_error = false;
			} else {
				// Either the target exists and is locked (temporarily, hopefully)
				// or it doesn't exist; let's assume the latter before re-trying.
				rename_error = MoveFileW((LPCWSTR)(path_utf16.get_data()), (LPCWSTR)(save_path_utf16.get_data())) == 0;
			}

			if (!rename_error) {
				break;
			}

			OS::delay_usec(1000);
		}

		if (rename_error) {
			if (close_fail_notify) {
				close_fail_notify(save_path);
			}
		}

		save_path = "";

		ERR_FAIL_COND_MSG(rename_error, "Safe save failed. This may be a permissions problem, but also may happen because you are running a paranoid antivirus. If this is the case, please switch to Windows Defender or disable the 'safe save' option in editor settings. This makes it work, but increases the risk of file corruption in a crash.");
	}
}

String FileAccessWindows::get_path() const {
	return path_src;
}

String FileAccessWindows::get_path_absolute() const {
	return path.trim_prefix(R"(\\?\)").replace_char('\\', '/');
}

bool FileAccessWindows::is_open() const {
	return (f != nullptr);
}

void FileAccessWindows::seek(uint64_t p_position) {
	ERR_FAIL_NULL(f);

	if (_fseeki64(f, p_position, SEEK_SET)) {
		check_errors();
	}
	prev_op = 0;
}

void FileAccessWindows::seek_end(int64_t p_position) {
	ERR_FAIL_NULL(f);

	if (_fseeki64(f, p_position, SEEK_END)) {
		check_errors();
	}
	prev_op = 0;
}

uint64_t FileAccessWindows::get_position() const {
	ERR_FAIL_NULL_V_MSG(f, 0, "File must be opened before use.");

	int64_t aux_position = _ftelli64(f);
	if (aux_position < 0) {
		check_errors();
	}
	return aux_position;
}

uint64_t FileAccessWindows::get_length() const {
	ERR_FAIL_NULL_V(f, 0);

	uint64_t pos = get_position();
	_fseeki64(f, 0, SEEK_END);
	uint64_t size = get_position();
	_fseeki64(f, pos, SEEK_SET);

	return size;
}

bool FileAccessWindows::eof_reached() const {
	return feof(f);
}

uint64_t FileAccessWindows::get_buffer(uint8_t *p_dst, uint64_t p_length) const {
	ERR_FAIL_NULL_V(f, -1);
	ERR_FAIL_COND_V(!p_dst && p_length > 0, -1);

	if (flags == READ_WRITE || flags == WRITE_READ) {
		if (prev_op == WRITE) {
			fflush(f);
		}
		prev_op = READ;
	}

	uint64_t read = fread(p_dst, 1, p_length, f);
	check_errors();

	return read;
}

Error FileAccessWindows::get_error() const {
	return last_error;
}

Error FileAccessWindows::resize(int64_t p_length) {
	ERR_FAIL_NULL_V_MSG(f, FAILED, "File must be opened before use.");
	errno_t res = _chsize_s(_fileno(f), p_length);
	switch (res) {
		case 0:
			return OK;
		case EACCES:
		case EBADF:
			return ERR_FILE_CANT_OPEN;
		case ENOSPC:
			return ERR_OUT_OF_MEMORY;
		case EINVAL:
			return ERR_INVALID_PARAMETER;
		default:
			return FAILED;
	}
}

void FileAccessWindows::flush() {
	ERR_FAIL_NULL(f);

	fflush(f);
	if (prev_op == WRITE) {
		prev_op = 0;
	}
}

bool FileAccessWindows::store_buffer(const uint8_t *p_src, uint64_t p_length) {
	ERR_FAIL_NULL_V(f, false);
	ERR_FAIL_COND_V(!p_src && p_length > 0, false);

	if (flags == READ_WRITE || flags == WRITE_READ) {
		if (prev_op == READ) {
			if (last_error != ERR_FILE_EOF) {
				fseek(f, 0, SEEK_CUR);
			}
		}
		prev_op = WRITE;
	}

	bool res = fwrite(p_src, 1, p_length, f) == (size_t)p_length;
	check_errors(true);
	return res;
}

bool FileAccessWindows::file_exists(const String &p_name) {
	if (is_path_invalid(p_name)) {
		return false;
	}

	String filename = fix_path(p_name);
	DWORD file_attr = GetFileAttributesW((LPCWSTR)(filename.utf16().get_data()));
	return (file_attr != INVALID_FILE_ATTRIBUTES) && !(file_attr & FILE_ATTRIBUTE_DIRECTORY);
}

uint64_t FileAccessWindows::_get_modified_time(const String &p_file) {
	if (is_path_invalid(p_file)) {
		return 0;
	}

	String file = fix_path(p_file);
	if (file.ends_with("\\") && file != "\\") {
		file = file.substr(0, file.length() - 1);
	}

	HANDLE handle = CreateFileW((LPCWSTR)(file.utf16().get_data()), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

	if (handle != INVALID_HANDLE_VALUE) {
		FILETIME ft_create, ft_write;

		bool status = GetFileTime(handle, &ft_create, nullptr, &ft_write);

		CloseHandle(handle);

		if (status) {
			uint64_t ret = 0;

			// If write time is invalid, fallback to creation time.
			if (ft_write.dwHighDateTime == 0 && ft_write.dwLowDateTime == 0) {
				ret = ft_create.dwHighDateTime;
				ret <<= 32;
				ret |= ft_create.dwLowDateTime;
			} else {
				ret = ft_write.dwHighDateTime;
				ret <<= 32;
				ret |= ft_write.dwLowDateTime;
			}

			const uint64_t WINDOWS_TICKS_PER_SECOND = 10000000;
			const uint64_t TICKS_TO_UNIX_EPOCH = 116444736000000000LL;

			if (ret >= TICKS_TO_UNIX_EPOCH) {
				return (ret - TICKS_TO_UNIX_EPOCH) / WINDOWS_TICKS_PER_SECOND;
			}
		}
	}

	return 0;
}

uint64_t FileAccessWindows::_get_access_time(const String &p_file) {
	if (is_path_invalid(p_file)) {
		return 0;
	}

	String file = fix_path(p_file);
	if (file.ends_with("\\") && file != "\\") {
		file = file.substr(0, file.length() - 1);
	}

	HANDLE handle = CreateFileW((LPCWSTR)(file.utf16().get_data()), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

	if (handle != INVALID_HANDLE_VALUE) {
		FILETIME ft_create, ft_access;

		bool status = GetFileTime(handle, &ft_create, &ft_access, nullptr);

		CloseHandle(handle);

		if (status) {
			uint64_t ret = 0;

			// If access time is invalid, fallback to creation time.
			if (ft_access.dwHighDateTime == 0 && ft_access.dwLowDateTime == 0) {
				ret = ft_create.dwHighDateTime;
				ret <<= 32;
				ret |= ft_create.dwLowDateTime;
			} else {
				ret = ft_access.dwHighDateTime;
				ret <<= 32;
				ret |= ft_access.dwLowDateTime;
			}

			const uint64_t WINDOWS_TICKS_PER_SECOND = 10000000;
			const uint64_t TICKS_TO_UNIX_EPOCH = 116444736000000000LL;

			if (ret >= TICKS_TO_UNIX_EPOCH) {
				return (ret - TICKS_TO_UNIX_EPOCH) / WINDOWS_TICKS_PER_SECOND;
			}
		}
	}

	ERR_FAIL_V_MSG(0, "Failed to get access time for: " + p_file + "");
}

int64_t FileAccessWindows::_get_size(const String &p_file) {
	if (is_path_invalid(p_file)) {
		return 0;
	}

	String file = fix_path(p_file);
	if (file.ends_with("\\") && file != "\\") {
		file = file.substr(0, file.length() - 1);
	}

	DWORD file_attr = GetFileAttributesW((LPCWSTR)(file.utf16().get_data()));
	HANDLE handle = CreateFileW((LPCWSTR)(file.utf16().get_data()), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

	if (handle != INVALID_HANDLE_VALUE && !(file_attr & FILE_ATTRIBUTE_DIRECTORY)) {
		LARGE_INTEGER fsize;

		bool status = GetFileSizeEx(handle, &fsize);

		CloseHandle(handle);

		if (status) {
			return (int64_t)fsize.QuadPart;
		}
	}
	ERR_FAIL_V_MSG(-1, "Failed to get size for: " + p_file + "");
}

uint32_t FileAccessWindows::_get_unix_permissions(const String &p_file) {
	return 0;
}

Error FileAccessWindows::_set_unix_permissions(const String &p_file, uint32_t p_permissions) {
	return ERR_UNAVAILABLE;
}

bool FileAccessWindows::_get_hidden_attribute(const String &p_file) {
	String file = fix_path(p_file);

	DWORD attrib = GetFileAttributesW((LPCWSTR)file.utf16().get_data());
	ERR_FAIL_COND_V_MSG(attrib == INVALID_FILE_ATTRIBUTES, false, "Failed to get attributes for: " + p_file);
	return (attrib & FILE_ATTRIBUTE_HIDDEN);
}

Error FileAccessWindows::_set_hidden_attribute(const String &p_file, bool p_hidden) {
	String file = fix_path(p_file);
	const Char16String &file_utf16 = file.utf16();

	DWORD attrib = GetFileAttributesW((LPCWSTR)file_utf16.get_data());
	ERR_FAIL_COND_V_MSG(attrib == INVALID_FILE_ATTRIBUTES, FAILED, "Failed to get attributes for: " + p_file);
	BOOL ok;
	if (p_hidden) {
		ok = SetFileAttributesW((LPCWSTR)file_utf16.get_data(), attrib | FILE_ATTRIBUTE_HIDDEN);
	} else {
		ok = SetFileAttributesW((LPCWSTR)file_utf16.get_data(), attrib & ~FILE_ATTRIBUTE_HIDDEN);
	}
	ERR_FAIL_COND_V_MSG(!ok, FAILED, "Failed to set attributes for: " + p_file);

	return OK;
}

bool FileAccessWindows::_get_read_only_attribute(const String &p_file) {
	String file = fix_path(p_file);

	DWORD attrib = GetFileAttributesW((LPCWSTR)file.utf16().get_data());
	ERR_FAIL_COND_V_MSG(attrib == INVALID_FILE_ATTRIBUTES, false, "Failed to get attributes for: " + p_file);
	return (attrib & FILE_ATTRIBUTE_READONLY);
}

Error FileAccessWindows::_set_read_only_attribute(const String &p_file, bool p_ro) {
	String file = fix_path(p_file);
	const Char16String &file_utf16 = file.utf16();

	DWORD attrib = GetFileAttributesW((LPCWSTR)file_utf16.get_data());
	ERR_FAIL_COND_V_MSG(attrib == INVALID_FILE_ATTRIBUTES, FAILED, "Failed to get attributes for: " + p_file);
	BOOL ok;
	if (p_ro) {
		ok = SetFileAttributesW((LPCWSTR)file_utf16.get_data(), attrib | FILE_ATTRIBUTE_READONLY);
	} else {
		ok = SetFileAttributesW((LPCWSTR)file_utf16.get_data(), attrib & ~FILE_ATTRIBUTE_READONLY);
	}
	ERR_FAIL_COND_V_MSG(!ok, FAILED, "Failed to set attributes for: " + p_file);

	return OK;
}

PackedByteArray FileAccessWindows::_get_extended_attribute(const String &p_file, const String &p_attribute_name) {
	ERR_FAIL_COND_V(p_attribute_name.is_empty(), PackedByteArray());

	String file = fix_path(p_file);
	file += ":" + p_attribute_name;
	const Char16String &file_utf16 = file.utf16();

	PackedByteArray data;
	HANDLE h = CreateFileW((LPCWSTR)file_utf16.get_data(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h != INVALID_HANDLE_VALUE) {
		size_t bytes_in_buffer = 0;
		const int CHUNK_SIZE = 4096;

		DWORD read = 0;
		for (;;) {
			data.resize(bytes_in_buffer + CHUNK_SIZE);
			bool success = ReadFile(h, data.ptrw() + bytes_in_buffer, CHUNK_SIZE, &read, nullptr);
			if (!success || read == 0) {
				break;
			}
			bytes_in_buffer += read;
		}
		data.resize(bytes_in_buffer);
		CloseHandle(h);
	}
	return data;
}

Error FileAccessWindows::_set_extended_attribute(const String &p_file, const String &p_attribute_name, const PackedByteArray &p_data) {
	ERR_FAIL_COND_V(p_attribute_name.is_empty(), FAILED);

	String file = fix_path(p_file);
	file += ":" + p_attribute_name;
	const Char16String &file_utf16 = file.utf16();

	HANDLE h = CreateFileW((LPCWSTR)file_utf16.get_data(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h == INVALID_HANDLE_VALUE) {
		return FAILED;
	}

	DWORD written = 0;
	bool ok = true;
	if (p_data.size() > 0) {
		ok = WriteFile(h, p_data.ptr(), p_data.size(), &written, nullptr);
	}
	CloseHandle(h);

	ERR_FAIL_COND_V_MSG(!ok || written != p_data.size(), FAILED, "Failed to set extended attributes for: " + p_file);

	return OK;
}

Error FileAccessWindows::_remove_extended_attribute(const String &p_file, const String &p_attribute_name) {
	ERR_FAIL_COND_V(p_attribute_name.is_empty(), FAILED);

	String file = fix_path(p_file);
	file += ":" + p_attribute_name;
	const Char16String &file_utf16 = file.utf16();

	return DeleteFileW((LPCWSTR)(file_utf16.get_data())) != 0 ? OK : FAILED;
}

PackedStringArray FileAccessWindows::_get_extended_attributes_list(const String &p_file) {
	PackedStringArray ret;
	String file = fix_path(p_file);

	char info_block[65536] = {};
	PFILE_STREAM_INFO stream_info = (PFILE_STREAM_INFO)info_block;

	HANDLE h = CreateFileW((LPCWSTR)file.utf16().get_data(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) {
		return ret;
	}
	BOOL out = GetFileInformationByHandleEx(h, FileStreamInfo, info_block, sizeof(info_block));
	CloseHandle(h);
	if (!out) {
		return ret;
	}
	while (true) {
		if (stream_info->StreamNameLength != 0) {
			String name = String::utf16((const char16_t *)stream_info->StreamName, stream_info->StreamNameLength / sizeof(WCHAR));
			if (name.ends_with(":$DATA")) {
				name = name.trim_prefix(":").trim_suffix(":$DATA");
				if (!name.is_empty()) {
					ret.push_back(name);
				}
			}
		}
		if (stream_info->NextEntryOffset == 0) {
			break;
		}
		stream_info = (PFILE_STREAM_INFO)((LPBYTE)stream_info + stream_info->NextEntryOffset);
	}

	return ret;
}

void FileAccessWindows::close() {
	_close();
}

FileAccessWindows::~FileAccessWindows() {
	_close();
}

HashSet<String> FileAccessWindows::invalid_files;

void FileAccessWindows::initialize() {
	static const char *reserved_files[]{
		"con", "prn", "aux", "nul", "com0", "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9", "com¹", "com²", "com³", "lpt0", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9", "lpt¹", "lpt²", "lpt³", nullptr
	};
	int reserved_file_index = 0;
	while (reserved_files[reserved_file_index] != nullptr) {
		invalid_files.insert(String::utf8(reserved_files[reserved_file_index]));
		reserved_file_index++;
	}

	_setmaxstdio(8192);
	print_verbose(vformat("Maximum number of file handles: %d", _getmaxstdio()));
}

void FileAccessWindows::finalize() {
	invalid_files.clear();
}

#endif // WINDOWS_ENABLED

#ifdef _MSC_VER
#ifdef S_ISREG
#undef S_ISREG
#endif
#endif

// ---------------------------------------------------------------------------
// Windows DirAccess (DirAccessWindows)
// ---------------------------------------------------------------------------

#if defined(WINDOWS_ENABLED)

#include <windows.h>

#include <cstdio>
#include <cwchar>

typedef struct _NT_IO_STATUS_BLOCK {
	union {
		LONG Status;
		PVOID Pointer;
	} DUMMY;
	ULONG_PTR Information;
} NT_IO_STATUS_BLOCK;

typedef struct _NT_FILE_CASE_SENSITIVE_INFO {
	ULONG Flags;
} NT_FILE_CASE_SENSITIVE_INFO;

typedef enum _NT_FILE_INFORMATION_CLASS {
	FileCaseSensitiveInformation = 71,
} NT_FILE_INFORMATION_CLASS;

#define NT_FILE_CS_FLAG_CASE_SENSITIVE_DIR 0x00000001

extern "C" NTSYSAPI LONG NTAPI NtQueryInformationFile(HANDLE FileHandle, NT_IO_STATUS_BLOCK *IoStatusBlock, PVOID FileInformation, ULONG Length, NT_FILE_INFORMATION_CLASS FileInformationClass);


String DirAccessWindows::fix_path(const String &p_path) const {
	String r_path = DirAccess::fix_path(p_path.trim_prefix(R"(\\?\)").replace_char('\\', '/'));
	if (r_path.ends_with(":")) {
		r_path += "/";
	}
	if (r_path.is_relative_path()) {
		r_path = current_dir.trim_prefix(R"(\\?\)").replace_char('\\', '/').path_join(r_path);
	} else if (r_path == ".") {
		r_path = current_dir.trim_prefix(R"(\\?\)").replace_char('\\', '/');
	}
	r_path = r_path.simplify_path();
	r_path = r_path.replace_char('/', '\\');
	if (!r_path.is_network_share_path() && !r_path.begins_with(R"(\\?\)")) {
		r_path = R"(\\?\)" + r_path;
	}
	return r_path;
}

// CreateFolderAsync

Error DirAccessWindows::list_dir_begin() {
	_cisdir = false;
	_cishidden = false;

	list_dir_end();
	h = FindFirstFileExW((LPCWSTR)(String(current_dir + "\\*").utf16().get_data()), FindExInfoStandard, &fu, FindExSearchNameMatch, nullptr, 0);

	if (h == INVALID_HANDLE_VALUE) {
		return ERR_CANT_OPEN;
	}

	return OK;
}

String DirAccessWindows::get_next() {
	if (h == INVALID_HANDLE_VALUE) {
		return "";
	}

	_cisdir = (fu.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY);
	_cishidden = (fu.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN);

	String name = String::utf16((const char16_t *)(fu.cFileName));

	if (FindNextFileW(h, &fu) == 0) {
		FindClose(h);
		h = INVALID_HANDLE_VALUE;
	}

	return name;
}

bool DirAccessWindows::current_is_dir() const {
	return _cisdir;
}

bool DirAccessWindows::current_is_hidden() const {
	return _cishidden;
}

void DirAccessWindows::list_dir_end() {
	if (h != INVALID_HANDLE_VALUE) {
		FindClose(h);
		h = INVALID_HANDLE_VALUE;
	}
}

void DirAccessWindows::_update_drives() {
	drives.clear();
	DWORD mask = GetLogicalDrives();
	for (int i = 0; i < MAX_DRIVES; i++) {
		if (mask & (1 << i)) {
			String drive = String::chr('A' + i) + ':';
			String path = drive + '\\';
			String label;
			Char16String cs = path.utf16();
			UINT type = GetDriveTypeW((LPCWSTR)cs.get_data());
			if (type == DRIVE_REMOTE) {
				drives.push_back(DriveInfo(drive, "<network>"));
				continue;
			}
			char16_t wlabel[4096];
			if (GetVolumeInformationW((LPCWSTR)cs.get_data(), (LPWSTR)wlabel, 4096, nullptr, nullptr, nullptr, nullptr, 0)) {
				label = String::utf16(wlabel);
			}
			drives.push_back(DriveInfo(drive, label));
		}
	}
}

int DirAccessWindows::get_drive_count() {
	if (drives.size() == 0) {
		_update_drives();
	}
	return drives.size();
}

String DirAccessWindows::get_drive_label(int p_drive) {
	if (drives.size() == 0) {
		_update_drives();
	}
	if (p_drive < 0 || p_drive >= (int)drives.size()) {
		return String();
	}
	return drives[p_drive].second;
}

String DirAccessWindows::get_drive(int p_drive) {
	if (drives.size() == 0) {
		_update_drives();
	}
	if (p_drive < 0 || p_drive >= (int)drives.size()) {
		return String();
	}
	return drives[p_drive].first;
}

Error DirAccessWindows::change_dir(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	String dir = fix_path(p_dir);

	Char16String real_current_dir_name;
	size_t str_len = GetCurrentDirectoryW(0, nullptr);
	real_current_dir_name.resize_uninitialized(str_len + 1);
	GetCurrentDirectoryW(real_current_dir_name.size(), (LPWSTR)real_current_dir_name.ptrw());
	String prev_dir = String::utf16((const char16_t *)real_current_dir_name.get_data());

	SetCurrentDirectoryW((LPCWSTR)(current_dir.utf16().get_data()));
	bool worked = (SetCurrentDirectoryW((LPCWSTR)(dir.utf16().get_data())) != 0);

	String base = _get_root_path();
	if (!base.is_empty()) {
		str_len = GetCurrentDirectoryW(0, nullptr);
		real_current_dir_name.resize_uninitialized(str_len + 1);
		GetCurrentDirectoryW(real_current_dir_name.size(), (LPWSTR)real_current_dir_name.ptrw());
		String new_dir = String::utf16((const char16_t *)real_current_dir_name.get_data()).trim_prefix(R"(\\?\)").replace_char('\\', '/');
		if (!new_dir.begins_with(base)) {
			worked = false;
		}
	}

	if (worked) {
		str_len = GetCurrentDirectoryW(0, nullptr);
		real_current_dir_name.resize_uninitialized(str_len + 1);
		GetCurrentDirectoryW(real_current_dir_name.size(), (LPWSTR)real_current_dir_name.ptrw());
		current_dir = String::utf16((const char16_t *)real_current_dir_name.get_data());
	}

	SetCurrentDirectoryW((LPCWSTR)(prev_dir.utf16().get_data()));

	return worked ? OK : ERR_INVALID_PARAMETER;
}

Error DirAccessWindows::make_dir(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	if (FileAccessWindows::is_path_invalid(p_dir)) {
#ifdef DEBUG_ENABLED
		WARN_PRINT("The path :" + p_dir + " is a reserved Windows system pipe, so it can't be used for creating directories.");
#endif
		return ERR_INVALID_PARAMETER;
	}

	String dir = fix_path(p_dir);

	bool success;
	int err;

	success = CreateDirectoryW((LPCWSTR)(dir.utf16().get_data()), nullptr);
	err = GetLastError();

	if (success) {
		return OK;
	}

	if (err == ERROR_ALREADY_EXISTS || err == ERROR_ACCESS_DENIED) {
		return ERR_ALREADY_EXISTS;
	}

	return ERR_CANT_CREATE;
}

String DirAccessWindows::get_current_dir(bool p_include_drive) const {
	String cdir = current_dir.trim_prefix(R"(\\?\)").replace_char('\\', '/');
	String base = _get_root_path();
	if (!base.is_empty()) {
		String bd = cdir.replace_first(base, "");
		if (bd.begins_with("/")) {
			return _get_root_string() + bd.substr(1);
		} else {
			return _get_root_string() + bd;
		}
	}

	if (p_include_drive) {
		return cdir;
	} else {
		if (_get_root_string().is_empty()) {
			int pos = cdir.find_char(':');
			if (pos != -1) {
				return cdir.substr(pos + 1);
			}
		}
		return cdir;
	}
}

bool DirAccessWindows::file_exists(String p_file) {
	GLOBAL_LOCK_FUNCTION

	String file = fix_path(p_file);

	DWORD fileAttr;
	fileAttr = GetFileAttributesW((LPCWSTR)(file.utf16().get_data()));
	if (INVALID_FILE_ATTRIBUTES == fileAttr) {
		return false;
	}

	return !(fileAttr & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirAccessWindows::dir_exists(String p_dir) {
	GLOBAL_LOCK_FUNCTION

	String dir = fix_path(p_dir);

	DWORD fileAttr;
	fileAttr = GetFileAttributesW((LPCWSTR)(dir.utf16().get_data()));
	if (INVALID_FILE_ATTRIBUTES == fileAttr) {
		return false;
	}
	return (fileAttr & FILE_ATTRIBUTE_DIRECTORY);
}

Error DirAccessWindows::rename(String p_path, String p_new_path) {
	String path = fix_path(p_path);
	String new_path = fix_path(p_new_path);

	// If we're only changing file name case we need to do a little juggling
	if (path.to_lower() == new_path.to_lower()) {
		if (dir_exists(path)) {
			// The path is a dir; just rename
			return MoveFileW((LPCWSTR)(path.utf16().get_data()), (LPCWSTR)(new_path.utf16().get_data())) != 0 ? OK : FAILED;
		}
		// The path is a file; juggle
		// Note: do not use GetTempFileNameW, it's not long path aware!
		Char16String tmpfile_utf16;
		uint64_t id = OS::get_ticks_usec();
		while (true) {
			tmpfile_utf16 = (path + itos(id++) + ".tmp").utf16();
			HANDLE handle = CreateFileW((LPCWSTR)tmpfile_utf16.get_data(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
			if (handle != INVALID_HANDLE_VALUE) {
				CloseHandle(handle);
				break;
			}
			if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_SHARING_VIOLATION) {
				return FAILED;
			}
		}

		if (!::ReplaceFileW((LPCWSTR)tmpfile_utf16.get_data(), (LPCWSTR)(path.utf16().get_data()), nullptr, 0, nullptr, nullptr)) {
			DeleteFileW((LPCWSTR)tmpfile_utf16.get_data());
			return FAILED;
		}

		return MoveFileW((LPCWSTR)tmpfile_utf16.get_data(), (LPCWSTR)(new_path.utf16().get_data())) != 0 ? OK : FAILED;

	} else {
		if (file_exists(new_path)) {
			if (remove(new_path) != OK) {
				return FAILED;
			}
		}

		return MoveFileW((LPCWSTR)(path.utf16().get_data()), (LPCWSTR)(new_path.utf16().get_data())) != 0 ? OK : FAILED;
	}
}

Error DirAccessWindows::remove(String p_path) {
	String path = fix_path(p_path);
	const Char16String &path_utf16 = path.utf16();

	DWORD fileAttr;

	fileAttr = GetFileAttributesW((LPCWSTR)(path_utf16.get_data()));
	if (INVALID_FILE_ATTRIBUTES == fileAttr) {
		return FAILED;
	}
	if ((fileAttr & FILE_ATTRIBUTE_DIRECTORY)) {
		return RemoveDirectoryW((LPCWSTR)(path_utf16.get_data())) != 0 ? OK : FAILED;
	} else {
		return DeleteFileW((LPCWSTR)(path_utf16.get_data())) != 0 ? OK : FAILED;
	}
}

uint64_t DirAccessWindows::get_space_left() {
	uint64_t bytes = 0;

	String path = fix_path(current_dir);

	if (!path.ends_with("\\")) {
		path += "\\";
	}

	if (!GetDiskFreeSpaceExW((LPCWSTR)(path.utf16().get_data()), (PULARGE_INTEGER)&bytes, nullptr, nullptr)) {
		return 0;
	}

	// This is either 0 or a value in bytes.
	return bytes;
}

String DirAccessWindows::get_filesystem_type() const {
	String path = current_dir.trim_prefix(R"(\\?\)");

	if (path.is_network_share_path()) {
		return "Network Share";
	}

	int unit_end = path.find_char(':');
	ERR_FAIL_COND_V(unit_end == -1, String());
	String unit = path.substr(0, unit_end + 1) + "\\";

	WCHAR szVolumeName[100];
	WCHAR szFileSystemName[10];
	DWORD dwSerialNumber = 0;
	DWORD dwMaxFileNameLength = 0;
	DWORD dwFileSystemFlags = 0;

	if (::GetVolumeInformationW((LPCWSTR)(unit.utf16().get_data()),
				szVolumeName,
				sizeof(szVolumeName),
				&dwSerialNumber,
				&dwMaxFileNameLength,
				&dwFileSystemFlags,
				szFileSystemName,
				sizeof(szFileSystemName)) == TRUE) {
		return String::utf16((const char16_t *)szFileSystemName).to_upper();
	}

	ERR_FAIL_V("");
}

bool DirAccessWindows::is_case_sensitive(const String &p_path) const {
	String f = fix_path(p_path);

	HANDLE h_file = ::CreateFileW((LPCWSTR)(f.utf16().get_data()), 0,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

	if (h_file == INVALID_HANDLE_VALUE) {
		return false;
	}

	NT_IO_STATUS_BLOCK io_status_block;
	NT_FILE_CASE_SENSITIVE_INFO file_info;
	LONG out = NtQueryInformationFile(h_file, &io_status_block, &file_info, sizeof(NT_FILE_CASE_SENSITIVE_INFO), FileCaseSensitiveInformation);
	::CloseHandle(h_file);

	if (out >= 0) {
		return file_info.Flags & NT_FILE_CS_FLAG_CASE_SENSITIVE_DIR;
	} else {
		return false;
	}
}

typedef struct {
	ULONGLONG LowPart;
	ULONGLONG HighPart;
} GD_FILE_ID_128;

typedef struct {
	ULONGLONG VolumeSerialNumber;
	GD_FILE_ID_128 FileId;
} GD_FILE_ID_INFO;

bool DirAccessWindows::is_equivalent(const String &p_path_a, const String &p_path_b) const {
	GD_FILE_ID_INFO ex1;
	bool did_fallback1 = false;
	BY_HANDLE_FILE_INFORMATION fallback1 = {};

	String f1 = fix_path(p_path_a);
	HANDLE h1 = ::CreateFileW((LPCWSTR)(f1.utf16().get_data()), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
	if (h1 == INVALID_HANDLE_VALUE) {
		return DirAccess::is_equivalent(p_path_a, p_path_b);
	}
	if (!::GetFileInformationByHandleEx(h1, (FILE_INFO_BY_HANDLE_CLASS)0x12 /*FileIdInfo*/, &ex1, sizeof(ex1))) {
		// Try `GetFileInformationByHandle` since the Ex version is not supported by certain USB and network drives.
		did_fallback1 = true;
		if (!::GetFileInformationByHandle(h1, &fallback1)) {
			::CloseHandle(h1);
			return DirAccess::is_equivalent(p_path_a, p_path_b);
		}
	}

	GD_FILE_ID_INFO ex2;
	bool did_fallback2 = false;
	BY_HANDLE_FILE_INFORMATION fallback2 = {};

	String f2 = fix_path(p_path_b);
	HANDLE h2 = ::CreateFileW((LPCWSTR)(f2.utf16().get_data()), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
	if (h2 == INVALID_HANDLE_VALUE) {
		::CloseHandle(h1);
		return DirAccess::is_equivalent(p_path_a, p_path_b);
	}
	if (!::GetFileInformationByHandleEx(h2, (FILE_INFO_BY_HANDLE_CLASS)0x12 /*FileIdInfo*/, &ex2, sizeof(ex2))) {
		// Try `GetFileInformationByHandle` since the Ex version is not supported by certain USB and network drives.
		did_fallback2 = true;
		if (!::GetFileInformationByHandle(h2, &fallback2)) {
			::CloseHandle(h1);
			::CloseHandle(h2);
			return DirAccess::is_equivalent(p_path_a, p_path_b);
		}
	}

	// Keep both handles open while retrieving ids, since file ids are only unique for open handles.
	::CloseHandle(h1);
	::CloseHandle(h2);

	if (did_fallback1 != did_fallback2) {
		// Assuming different drives due to different syscall support.
		return false;
	}

	if (did_fallback1) {
		return fallback1.dwVolumeSerialNumber == fallback2.dwVolumeSerialNumber && fallback1.nFileIndexLow == fallback2.nFileIndexLow && fallback1.nFileIndexHigh == fallback2.nFileIndexHigh;
	}

	return ex1.VolumeSerialNumber == ex2.VolumeSerialNumber && ex1.FileId.LowPart == ex2.FileId.LowPart && ex1.FileId.HighPart == ex2.FileId.HighPart;
}

bool DirAccessWindows::is_link(String p_file) {
	String f = fix_path(p_file);

	DWORD attr = GetFileAttributesW((LPCWSTR)(f.utf16().get_data()));
	if (attr == INVALID_FILE_ATTRIBUTES) {
		return false;
	}

	return (attr & FILE_ATTRIBUTE_REPARSE_POINT);
}

String DirAccessWindows::read_link(String p_file) {
	String f = fix_path(p_file);

	HANDLE hfile = CreateFileW((LPCWSTR)(f.utf16().get_data()), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
	if (hfile == INVALID_HANDLE_VALUE) {
		return f;
	}

	DWORD ret = GetFinalPathNameByHandleW(hfile, nullptr, 0, VOLUME_NAME_DOS | FILE_NAME_NORMALIZED);
	if (ret == 0) {
		return f;
	}
	Char16String cs;
	cs.resize_uninitialized(ret + 1);
	GetFinalPathNameByHandleW(hfile, (LPWSTR)cs.ptrw(), ret, VOLUME_NAME_DOS | FILE_NAME_NORMALIZED);
	CloseHandle(hfile);

	return String::utf16((const char16_t *)cs.ptr(), ret).trim_prefix(R"(\\?\)").replace_char('\\', '/');
}

Error DirAccessWindows::create_link(String p_source, String p_target) {
	String source = fix_path(p_source);
	String target = fix_path(p_target);

	DWORD file_attr = GetFileAttributesW((LPCWSTR)(source.utf16().get_data()));
	bool is_dir = (file_attr & FILE_ATTRIBUTE_DIRECTORY);

	DWORD flags = ((is_dir) ? SYMBOLIC_LINK_FLAG_DIRECTORY : 0) | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
	if (CreateSymbolicLinkW((LPCWSTR)target.utf16().get_data(), (LPCWSTR)source.utf16().get_data(), flags) != 0) {
		return OK;
	} else {
		return FAILED;
	}
}

DirAccessWindows::DirAccessWindows() {
	h = INVALID_HANDLE_VALUE;

	Char16String real_current_dir_name;
	size_t str_len = GetCurrentDirectoryW(0, nullptr);
	real_current_dir_name.resize_uninitialized(str_len + 1);
	GetCurrentDirectoryW(real_current_dir_name.size(), (LPWSTR)real_current_dir_name.ptrw());
	current_dir = String::utf16((const char16_t *)real_current_dir_name.get_data());

	change_dir(".");
}

DirAccessWindows::~DirAccessWindows() {
	list_dir_end();
}

#endif // WINDOWS_ENABLED

#ifdef NT_FILE_CS_FLAG_CASE_SENSITIVE_DIR
#undef NT_FILE_CS_FLAG_CASE_SENSITIVE_DIR
#endif

// ---------------------------------------------------------------------------
// Windows Pipe Access (FileAccessPipe)
// ---------------------------------------------------------------------------

#ifdef WINDOWS_ENABLED

#include <winbase.h>

Error FileAccessPipe::open_existing(HANDLE p_rfd, HANDLE p_wfd, bool p_blocking) {
	// Open pipe using handles created by CreatePipe(rfd, wfd, NULL, 4096) call in the OS.execute_with_pipe.
	_close();

	path_src = String();
	ERR_FAIL_COND_V_MSG(fd[0] != nullptr || fd[1] != nullptr, ERR_ALREADY_IN_USE, "Pipe is already in use.");
	fd[0] = p_rfd;
	fd[1] = p_wfd;

	if (!p_blocking) {
		DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
		SetNamedPipeHandleState(fd[0], &mode, nullptr, nullptr);
		SetNamedPipeHandleState(fd[1], &mode, nullptr, nullptr);
	}

	last_error = OK;
	return OK;
}

Error FileAccessPipe::open_internal(const String &p_path, int p_mode_flags) {
	_close();

	path_src = p_path;
	ERR_FAIL_COND_V_MSG(fd[0] != nullptr || fd[1] != nullptr, ERR_ALREADY_IN_USE, "Pipe is already in use.");

	path = String("\\\\.\\pipe\\LOCAL\\") + p_path.replace("pipe://", "").replace_char('/', '_');

	HANDLE h = CreateFileW((LPCWSTR)path.utf16().get_data(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (h == INVALID_HANDLE_VALUE) {
		h = CreateNamedPipeW((LPCWSTR)path.utf16().get_data(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_NOWAIT, 1, 4096, 4096, 0, nullptr);
		if (h == INVALID_HANDLE_VALUE) {
			last_error = ERR_FILE_CANT_OPEN;
			return last_error;
		}
		ConnectNamedPipe(h, nullptr);
	}
	fd[0] = h;
	fd[1] = h;

	last_error = OK;
	return OK;
}

void FileAccessPipe::_close() {
	if (fd[0] == nullptr) {
		return;
	}
	if (fd[1] != fd[0]) {
		CloseHandle(fd[1]);
	}
	CloseHandle(fd[0]);
	fd[0] = nullptr;
	fd[1] = nullptr;
}

bool FileAccessPipe::is_open() const {
	return (fd[0] != nullptr || fd[1] != nullptr);
}

String FileAccessPipe::get_path() const {
	return path_src;
}

String FileAccessPipe::get_path_absolute() const {
	return path_src;
}

uint64_t FileAccessPipe::get_length() const {
	ERR_FAIL_COND_V_MSG(fd[0] == nullptr, -1, "Pipe must be opened before use.");

	DWORD buf_rem = 0;
	ERR_FAIL_COND_V(!PeekNamedPipe(fd[0], nullptr, 0, nullptr, &buf_rem, nullptr), 0);
	return buf_rem;
}

uint64_t FileAccessPipe::get_buffer(uint8_t *p_dst, uint64_t p_length) const {
	ERR_FAIL_COND_V_MSG(fd[0] == nullptr, -1, "Pipe must be opened before use.");
	ERR_FAIL_COND_V(!p_dst && p_length > 0, -1);

	DWORD read = 0;
	if (!ReadFile(fd[0], p_dst, p_length, &read, nullptr) || read != p_length) {
		last_error = ERR_FILE_CANT_READ;
	} else {
		last_error = OK;
	}
	return read;
}

Error FileAccessPipe::get_error() const {
	return last_error;
}

bool FileAccessPipe::store_buffer(const uint8_t *p_src, uint64_t p_length) {
	ERR_FAIL_COND_V_MSG(fd[1] == nullptr, false, "Pipe must be opened before use.");
	ERR_FAIL_COND_V(!p_src && p_length > 0, false);

	DWORD read = -1;
	bool ok = WriteFile(fd[1], p_src, p_length, &read, nullptr);
	if (!ok || read != p_length) {
		last_error = ERR_FILE_CANT_WRITE;
		return false;
	} else {
		last_error = OK;
		return true;
	}
}

void FileAccessPipe::close() {
	_close();
}

FileAccessPipe::~FileAccessPipe() {
	_close();
}

#endif // WINDOWS_ENABLED

// ---------------------------------------------------------------------------
// Windows IP, Winsock NetSocket & Threading
// ---------------------------------------------------------------------------

#if defined(WINDOWS_ENABLED)

#include <winsock2.h>
#include <ws2tcpip.h>
// Include winsock2 before iphlpapi.
#include <iphlpapi.h>

static IPAddress _sockaddr2ip(struct sockaddr *p_addr) {
	IPAddress ip;

	if (p_addr->sa_family == AF_INET) {
		struct sockaddr_in *addr = (struct sockaddr_in *)p_addr;
		ip.set_ipv4((uint8_t *)&(addr->sin_addr));
	} else if (p_addr->sa_family == AF_INET6) {
		struct sockaddr_in6 *addr6 = (struct sockaddr_in6 *)p_addr;
		ip.set_ipv6(addr6->sin6_addr.s6_addr);
	}

	return ip;
}

static void _ip_windows_resolve_hostname(
	List<IPAddress>& r_addresses, const String& p_hostname, IP::Type p_type)
{
	struct addrinfo hints;
	struct addrinfo* result = nullptr;

	memset(&hints, 0, sizeof(struct addrinfo));
	if (p_type == IP::TYPE_IPV4) {
		hints.ai_family = AF_INET;
	}
	else if (p_type == IP::TYPE_IPV6) {
		hints.ai_family = AF_INET6;
		hints.ai_flags = 0;
	}
	else {
		hints.ai_family = AF_UNSPEC;
		hints.ai_flags = AI_ADDRCONFIG;
	}
	hints.ai_flags &= ~AI_NUMERICHOST;

	int s = getaddrinfo(p_hostname.utf8().get_data(), nullptr, &hints, &result);
	if (s != 0) {
		print_verbose("getaddrinfo failed! Cannot resolve hostname.");
		return;
	}

	if (result == nullptr || result->ai_addr == nullptr) {
		print_verbose("Invalid response from getaddrinfo.");
		if (result) {
			freeaddrinfo(result);
		}
		return;
	}

	struct addrinfo *next = result;

	do {
		if (next->ai_addr == nullptr) {
			next = next->ai_next;
			continue;
		}
		IPAddress ip = _sockaddr2ip(next->ai_addr);
		if (ip.is_valid() && !r_addresses.find(ip)) {
			r_addresses.push_back(ip);
		}
		next = next->ai_next;
	} while (next);

	freeaddrinfo(result);
}

static void _ip_windows_get_local_interfaces(HashMap<String, IP::Interface_Info>* r_interfaces)
{
	ULONG buf_size = 1024;
	IP_ADAPTER_ADDRESSES* addrs;

	while (true) {
		addrs = (IP_ADAPTER_ADDRESSES*)memalloc(buf_size);
		int err = GetAdaptersAddresses(AF_UNSPEC,
			GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER |
				GAA_FLAG_SKIP_FRIENDLY_NAME,
			nullptr, addrs, &buf_size);
		if (err == NO_ERROR) {
			break;
		}
		memfree(addrs);
		if (err == ERROR_BUFFER_OVERFLOW) {
			continue; // Will go back and alloc the right size.
		}

		ERR_FAIL_MSG("Call to GetAdaptersAddresses failed with error " + itos(err) + ".");
	}

	IP_ADAPTER_ADDRESSES* adapter = addrs;

	while (adapter != nullptr) {
		IP::Interface_Info info;
		info.first.first = adapter->AdapterName;
		info.first.second = adapter->FriendlyName;
		info.second.first = String::num_uint64(adapter->IfIndex);

		IP_ADAPTER_UNICAST_ADDRESS* address = adapter->FirstUnicastAddress;
		while (address != nullptr) {
			int family = address->Address.lpSockaddr->sa_family;
			if (family != AF_INET && family != AF_INET6) {
				continue;
			}
			info.second.second.push_front(_sockaddr2ip(address->Address.lpSockaddr));
			address = address->Next;
		}
		adapter = adapter->Next;
		// Only add interface if it has at least one IP.
		if (info.second.second.size() > 0) {
			r_interfaces->insert(info.first.first, info);
		}
	}

	memfree(addrs);
}

void _ip_windows_make_default()
{
	IP::bind(&_ip_windows_resolve_hostname, &_ip_windows_get_local_interfaces);
}

#endif // WINDOWS_ENABLED

// ---------------------------------------------------------------------------
// Windows MIDI Driver (MIDIDriverWinMidi)
// ---------------------------------------------------------------------------

#ifdef WINMIDI_ENABLED

void MIDIDriverWinMidi::read(
	HMIDIIN hMidiIn, UINT wMsg, DWORD_PTR dwInstance, DWORD_PTR dwParam1, DWORD_PTR dwParam2)
{
	(void)hMidiIn;
	(void)dwParam2;
	if (wMsg == MIM_DATA) {
		// For MIM_DATA: dwParam1 = wMidiMessage, dwParam2 = dwTimestamp.
		// Windows implementation has already unpacked running status and dropped any SysEx,
		// so we can just forward straight to the event.
		const uint8_t* midi_msg = (uint8_t*)&dwParam1;
		MIDIDriver::send_event((int)dwInstance, midi_msg[0], &midi_msg[1], 2);
	}
}

void MIDIDriverWinMidi::initialize() {}

void MIDIDriverWinMidi::finalize()
{
	close();
}

Error MIDIDriverWinMidi::open()
{
	ERR_FAIL_NULL_V(MIDIDriver::data, ERR_UNCONFIGURED);

	int device_index = 0;
	for (UINT i = 0; i < midiInGetNumDevs(); i++) {
		HMIDIIN midi_in;
		MIDIINCAPS caps;

		MMRESULT open_res =
			midiInOpen(&midi_in, i, (DWORD_PTR)read, (DWORD_PTR)device_index, CALLBACK_FUNCTION);
		MMRESULT caps_res = midiInGetDevCaps(i, &caps, sizeof(MIDIINCAPS));

		if (open_res == MMSYSERR_NOERROR) {
			midiInStart(midi_in);
			MIDIDriver::data->winmidi_inputs.push_back((void*)midi_in);
			if (caps_res == MMSYSERR_NOERROR) {
				MIDIDriver::add_connected_input(caps.szPname);
			}
			else {
				MIDIDriver::add_connected_input("ERROR");
			}
			device_index++;
		}
		else {
			char err[256];
			midiInGetErrorText(open_res, err, 256);
			ERR_PRINT("midiInOpen error: " + String(err));

			if (caps_res == MMSYSERR_NOERROR) {
				ERR_PRINT("Can't open MIDI device \"" + String(caps.szPname) +
						  "\", is it being used by another application?");
			}
		}
	}

	return OK;
}

void MIDIDriverWinMidi::close()
{
	if (MIDIDriver::data == nullptr) {
		return;
	}

	for (int i = 0; i < MIDIDriver::data->winmidi_inputs.size(); i++) {
		HMIDIIN midi_in = (HMIDIIN)MIDIDriver::data->winmidi_inputs[i];
		midiInStop(midi_in);
		midiInClose(midi_in);
	}
	MIDIDriver::data->winmidi_inputs.clear();
	MIDIDriver::clear_connected_inputs();
}

#endif // WINMIDI_ENABLED

// ---------------------------------------------------------------------------
// PNG Image Loader & Resource Saver (PNGDriverCommon)
// ---------------------------------------------------------------------------

#include <png.h>

namespace PNGDriverCommon
{

// Print any warnings.
// On error, set explain and return true.
// Call should be wrapped in ERR_FAIL_COND
static bool check_error(const png_image& image)
{
	const png_uint_32 failed = PNG_IMAGE_FAILED(image);
	if (failed & PNG_IMAGE_ERROR) {
		return true;
	}
	else if (failed) {
#ifdef TOOLS_ENABLED
		// suppress this warning, to avoid log spam when opening assetlib
		const static char* const noisy = "iCCP: known incorrect sRGB profile";
		if (Engine::is_editor_hint() && !strcmp(image.message, noisy)) {
			return false;
		}
#endif
		WARN_PRINT(image.message);
	}
	return false;
}

Error png_to_image(const uint8_t* p_source, size_t p_size, bool p_force_linear, Ref<Image> p_image)
{
	png_image png_img;
	memset(&png_img, 0, sizeof(png_img));
	png_img.version = PNG_IMAGE_VERSION;

	// fetch image properties
	int success = png_image_begin_read_from_memory(&png_img, p_source, p_size);
	ERR_FAIL_COND_V_MSG(check_error(png_img), ERR_FILE_CORRUPT, png_img.message);
	ERR_FAIL_COND_V(!success, ERR_FILE_CORRUPT);

	// flags to be masked out of input format to give target format
	const png_uint_32 format_mask = ~(
		// convert component order to RGBA
		PNG_FORMAT_FLAG_BGR |
		PNG_FORMAT_FLAG_AFIRST
		// convert 16 bit components to 8 bit
		| PNG_FORMAT_FLAG_LINEAR
		// convert indexed image to direct color
		| PNG_FORMAT_FLAG_COLORMAP);

	png_img.format &= format_mask;

	Image::Format dest_format;
	switch (png_img.format) {
	case PNG_FORMAT_GRAY:
		dest_format = Image::FORMAT_L8;
		break;
	case PNG_FORMAT_GA:
		dest_format = Image::FORMAT_LA8;
		break;
	case PNG_FORMAT_RGB:
		dest_format = Image::FORMAT_RGB8;
		break;
	case PNG_FORMAT_RGBA:
		dest_format = Image::FORMAT_RGBA8;
		break;
	default:
		png_image_free(&png_img); // only required when we return before finish_read
		ERR_PRINT("Unsupported png format.");
		return ERR_UNAVAILABLE;
	}

	if (!p_force_linear) {
		// assume 16 bit pngs without sRGB or gAMA chunks are in sRGB format
		png_img.flags |= PNG_IMAGE_FLAG_16BIT_sRGB;
	}

	const png_uint_32 stride = PNG_IMAGE_ROW_STRIDE(png_img);
	Vector<uint8_t> buffer;
	Error err = buffer.resize(PNG_IMAGE_BUFFER_SIZE(png_img, stride));
	if (err) {
		png_image_free(&png_img); // only required when we return before finish_read
		return err;
	}
	uint8_t* writer = buffer.ptrw();

	// read image data to buffer and release libpng resources
	success = png_image_finish_read(&png_img, nullptr, writer, stride, nullptr);
	ERR_FAIL_COND_V_MSG(check_error(png_img), ERR_FILE_CORRUPT, png_img.message);
	ERR_FAIL_COND_V(!success, ERR_FILE_CORRUPT);

	p_image->set_data(png_img.width, png_img.height, false, dest_format, buffer);

	return OK;
}

Error image_to_png(const Ref<Image>& p_image, Vector<uint8_t>& p_buffer)
{
	ERR_FAIL_COND_V(p_image.is_null() || p_image->is_empty(), ERR_INVALID_PARAMETER);
	Ref<Image> source_image = Image::create_from_data(p_image->get_width(), p_image->get_height(),
		p_image->has_mipmaps(), p_image->get_format(), p_image->get_data());
	if (source_image->is_compressed()) {
		source_image->decompress();
	}
	ERR_FAIL_COND_V(source_image->is_compressed(), ERR_INVALID_PARAMETER);

	png_uint_32 png_format = 0;
	switch (source_image->get_format()) {
	case Image::FORMAT_L8:
		png_format = PNG_FORMAT_GRAY;
		break;
	case Image::FORMAT_LA8:
		png_format = PNG_FORMAT_GA;
		break;
	case Image::FORMAT_RGB8:
		png_format = PNG_FORMAT_RGB;
		break;
	case Image::FORMAT_RGBA8:
		png_format = PNG_FORMAT_RGBA;
		break;
	default:
		if (source_image->detect_alpha() != Image::ALPHA_NONE) {
			source_image->convert(Image::FORMAT_RGBA8);
			png_format = PNG_FORMAT_RGBA;
		} else {
			source_image->convert(Image::FORMAT_RGB8);
			png_format = PNG_FORMAT_RGB;
		}
		break;
	}

	png_image png_img;
	memset(&png_img, 0, sizeof(png_img));
	png_img.version = PNG_IMAGE_VERSION;
	png_img.width = source_image->get_width();
	png_img.height = source_image->get_height();
	png_img.format = png_format;

	const uint8_t* reader = source_image->ptr();
	png_alloc_size_t compressed_size = 0;
	int ok = png_image_write_to_memory(&png_img, nullptr, &compressed_size, 0, reader, 0, nullptr);
	ERR_FAIL_COND_V_MSG(check_error(png_img), FAILED, png_img.message);
	ERR_FAIL_COND_V(!ok || compressed_size == 0, FAILED);

	const size_t begin_ofs = p_buffer.size();
	Error err = p_buffer.resize(begin_ofs + compressed_size);
	if (err != OK) {
		png_image_free(&png_img);
		return err;
	}

	ok = png_image_write_to_memory(
		&png_img, p_buffer.ptrw() + begin_ofs, &compressed_size, 0, reader, 0, nullptr);
	ERR_FAIL_COND_V_MSG(check_error(png_img), FAILED, png_img.message);
	ERR_FAIL_COND_V(!ok, FAILED);

	p_buffer.resize(begin_ofs + compressed_size);
	return OK;
}

} // namespace PNGDriverCommon

static Error _png_load_image(Ref<Image> p_image, Ref<FileAccess> f, uint32_t p_flags, float p_scale) {
	const uint64_t buffer_size = f->get_length();
	Vector<uint8_t> file_buffer;
	Error err = file_buffer.resize(buffer_size);
	if (err) {
		return err;
	}
	{
		uint8_t *writer = file_buffer.ptrw();
		f->get_buffer(writer, buffer_size);
	}
	const uint8_t *reader = file_buffer.ptr();
	return PNGDriverCommon::png_to_image(reader, buffer_size, p_flags & ImageFormatLoader::FLAG_FORCE_LINEAR, p_image);
}

static Ref<Image> _png_load_mem(const uint8_t *p_png, int p_size) {
	Ref<Image> img;
	img.instantiate();
	Error err = PNGDriverCommon::png_to_image(p_png, p_size, false, img);
	ERR_FAIL_COND_V(err, Ref<Image>());
	return img;
}

static Ref<Image> _png_unpack_mem(const uint8_t *p_png, int p_size) {
	ERR_FAIL_COND_V(p_size < 4, Ref<Image>());
	ERR_FAIL_COND_V(p_png[0] != 'P' || p_png[1] != 'N' || p_png[2] != 'G' || p_png[3] != ' ', Ref<Image>());
	return _png_load_mem(&p_png[4], p_size - 4);
}

static Ref<Image> _png_lossless_unpack(const Vector<uint8_t> &p_data) {
	return _png_unpack_mem(p_data.ptr(), p_data.size());
}

static Vector<uint8_t> _png_lossless_pack(const Ref<Image> &p_image) {
	Vector<uint8_t> out_buffer;
	if (out_buffer.resize(4) != OK) {
		ERR_FAIL_V(Vector<uint8_t>());
	}
	{
		uint8_t *writer = out_buffer.ptrw();
		memcpy(writer, "PNG ", 4);
	}
	Error err = PNGDriverCommon::image_to_png(p_image, out_buffer);
	if (err) {
		ERR_FAIL_V(Vector<uint8_t>());
	}
	return out_buffer;
}

static Error _png_save_image(const String& p_path, const Ref<Image>& p_img)
{
	Vector<uint8_t> buffer;
	Error err = PNGDriverCommon::image_to_png(p_img, buffer);
	ERR_FAIL_COND_V_MSG(err, err, "Can't convert image to PNG.");
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(err, err, vformat("Can't save PNG at path: '%s'.", p_path));
	file->store_buffer(buffer.ptr(), buffer.size());
	if (file->get_error() != OK && file->get_error() != ERR_FILE_EOF) {
		return ERR_CANT_CREATE;
	}
	return OK;
}

static Vector<uint8_t> _png_save_image_to_buffer(const Ref<Image>& p_img)
{
	Vector<uint8_t> buffer;
	Error err = PNGDriverCommon::image_to_png(p_img, buffer);
	ERR_FAIL_COND_V_MSG(err, Vector<uint8_t>(), "Can't convert image to PNG.");
	return buffer;
}

static Error _png_save_resource(
	const Ref<Resource>& p_resource, const String& p_path, uint32_t p_flags)
{
	Ref<ImageTexture> texture = p_resource;
	ERR_FAIL_COND_V_MSG(texture.is_null(), ERR_INVALID_PARAMETER, "Can't save invalid texture as PNG.");
	ERR_FAIL_COND_V_MSG(!texture->get_width(), ERR_INVALID_PARAMETER, "Can't save empty texture as PNG.");
	return _png_save_image(p_path, texture->get_image());
}

// ---------------------------------------------------------------------------
// SDL3 Joypad Driver (JoypadSDL)
// ---------------------------------------------------------------------------

#if defined(SDL_ENABLED)

#ifdef SDL_ENABLED

#include <SDL3/SDL.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_joystick.h>

// Macro to skip the SDL joystick event handling if the device is an SDL gamepad, because
// there are separate events for SDL gamepads
#define SKIP_EVENT_FOR_GAMEPAD                                                                     \
	if (SDL_IsGamepad(sdl_event.jdevice.which)) {                                                  \
		continue;                                                                                  \
	}

JoypadSDL::~JoypadSDL()
{
	// Process any remaining input events
	process_events();
	for (int i = 0; i < Input::JOYPADS_MAX; i++) {
		if (joypads[i].attached) {
			close_joypad(i);
		}
	}
	SDL_Quit();
}

Error JoypadSDL::initialize()
{
	Input::joypad_features_ops.has_vibration = [](const void* p_f) -> bool { return joypad_has_vibration(*static_cast<const Joypad*>(p_f)); };
	Input::joypad_features_ops.has_light = [](const void* p_f) -> bool { return joypad_has_light(*static_cast<const Joypad*>(p_f)); };
	Input::joypad_features_ops.set_light = [](const void* p_f, const Color& p_c) { joypad_set_light(*static_cast<const Joypad*>(p_f), p_c); };
	Input::joypad_features_ops.has_motion_sensors = [](const void* p_f) -> bool { return joypad_has_motion_sensors(*static_cast<const Joypad*>(p_f)); };
	Input::joypad_features_ops.set_motion_sensors_enabled = [](const void* p_f, bool p_e) { joypad_set_motion_sensors_enabled(*static_cast<const Joypad*>(p_f), p_e); };
	Input::joypad_features_ops.get_num_touchpads = [](const void* p_f) -> int { return joypad_get_num_touchpads(*static_cast<const Joypad*>(p_f)); };
	SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
	ERR_FAIL_COND_V_MSG(!SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD), FAILED, SDL_GetError());

	// Add Godot's mapping database from memory
	int i = 0;
	while (DefaultControllerMappings::mappings[i]) {
		String mapping_string = DefaultControllerMappings::mappings[i++];
		CharString data = mapping_string.utf8();
		SDL_IOStream* rw = SDL_IOFromMem((void*)data.ptr(), data.size());
		SDL_AddGamepadMappingsFromIO(rw, true);
	}

	// Make sure that we handle already connected joypads when the driver is initialized.
	process_events();

	print_verbose("SDL: Init OK!");
	return OK;
}

void JoypadSDL::process_events()
{
	// Update rumble first for it to be applied when we handle SDL events
	for (int i = 0; i < Input::JOYPADS_MAX; i++) {
		Joypad& joy = joypads[i];
		if (joy.attached && joy.supports_force_feedback) {
			uint64_t timestamp = Input::get_joy_vibration_timestamp(i);

			// Update the joypad rumble only if there was a new vibration request
			if (timestamp > joy.ff_effect_timestamp) {
				joy.ff_effect_timestamp = timestamp;

				SDL_Joystick* sdl_joy = SDL_GetJoystickFromID(joypads[i].instance_id);
				Vector2 strength = Input::get_joy_vibration_strength(i);
				// Invalid values for strength are filtered by Input::start_joy_vibration().

				float duration = Input::get_joy_vibration_duration(i);
				Uint32 duration_ms = 0;
				if (duration < 0.0f) {
					continue; // Invalid duration.
				}
				else if (duration == 0.0f) {
					duration_ms = 0xFFFF; // SDL_MAX_RUMBLE_DURATION_MS
				}
				else {
					duration_ms = duration * 1000;
				}

				/*
					If the vibration was requested to start, SDL_RumbleJoystick will start it.
					If the vibration was requested to stop, strength and duration will be 0, so SDL
				   will stop the rumble.

					Here strength.y goes first and then strength.x, because
				   Input.get_joy_vibration_strength().x is vibration's weak magnitude (high
				   frequency rumble), and .y is strong magnitude (low frequency rumble),
					SDL_RumbleJoystick takes low frequency rumble first and then high frequency
				   rumble.

					Rumble strength goes from 0 to 0xFFFF.
				*/
				SDL_RumbleJoystick(
					sdl_joy, strength.y * UINT16_MAX, strength.x * UINT16_MAX, duration_ms);
			}
		}
	}

	SDL_Event sdl_event;
	while (SDL_PollEvent(&sdl_event)) {
		// A new joypad was attached
		if (sdl_event.type == SDL_EVENT_JOYSTICK_ADDED) {
			int joy_id = Input::get_unused_joy_id();
			if (joy_id == -1) {
				// There is no space for more joypads...
				print_error("A new joypad was attached but couldn't allocate a new id for it "
							"because joypad limit was reached.");
			}
			else {
				SDL_Joystick* joy = nullptr;
				SDL_Gamepad* gamepad = nullptr;
				String device_name;

				// Gamepads must be opened with SDL_OpenGamepad to get their special remapped events
				if (SDL_IsGamepad(sdl_event.jdevice.which)) {
					gamepad = SDL_OpenGamepad(sdl_event.jdevice.which);

					ERR_CONTINUE_MSG(!gamepad, vformat("Error opening gamepad at index %d: %s",
												   sdl_event.jdevice.which, SDL_GetError()));

					device_name = SDL_GetGamepadName(gamepad);
					joy = SDL_GetGamepadJoystick(gamepad);

					print_verbose(
						vformat("SDL: Gamepad %s connected", SDL_GetGamepadName(gamepad)));
				}
				else {
					joy = SDL_OpenJoystick(sdl_event.jdevice.which);
					ERR_CONTINUE_MSG(!joy, vformat("Error opening joystick at index %d: %s",
											   sdl_event.jdevice.which, SDL_GetError()));

					device_name = SDL_GetJoystickName(joy);

					print_verbose(vformat("SDL: Joystick %s connected", SDL_GetJoystickName(joy)));
				}

				const int MAX_GUID_SIZE = 64;
				char guid[MAX_GUID_SIZE] = {};
				SDL_GUID joy_guid = SDL_GetJoystickGUID(joy);
				SDL_GUIDToString(joy_guid, guid, MAX_GUID_SIZE);
				SDL_PropertiesID propertiesID = SDL_GetJoystickProperties(joy);

				joypads[joy_id].attached = true;
				joypads[joy_id].instance_id = sdl_event.jdevice.which;
				joypads[joy_id].supports_force_feedback = SDL_GetBooleanProperty(
					propertiesID, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false);
				joypads[joy_id].guid = String(String(guid));
				joypads[joy_id].has_sensors =
					SDL_GamepadHasSensor(gamepad, SDL_SENSOR_ACCEL) ||
					SDL_GamepadHasSensor(gamepad, SDL_SENSOR_GYRO);

				sdl_instance_id_to_joypad_id.insert(sdl_event.jdevice.which, joy_id);

				const String serial = String(SDL_GetJoystickSerial(joy));

#if defined(WINDOWS_ENABLED) || defined(LINUXBSD_ENABLED) || defined(MACOS_ENABLED)
				const uint64_t steam_handle = SDL_GetGamepadSteamHandle(gamepad);
#endif

#ifdef WINDOWS_ENABLED
				(void)SDL_GetJoystickPlayerIndex(joy);
#endif

				Input::set_joy_features(joy_id, &joypads[joy_id]);

				if (joypads[joy_id].has_sensors) {
					// Data rate for all sensors should be the same.
					Input::set_joy_motion_sensors_rate(
						joy_id, SDL_GetGamepadSensorDataRate(gamepad, SDL_SENSOR_ACCEL));
				}
			}
			// An event for an attached joypad
		}
		else if (sdl_event.type >= SDL_EVENT_JOYSTICK_AXIS_MOTION &&
				   sdl_event.type < SDL_EVENT_FINGER_DOWN &&
				   sdl_instance_id_to_joypad_id.has(sdl_event.jdevice.which)) {
			int joy_id = sdl_instance_id_to_joypad_id.get(sdl_event.jdevice.which);

			switch (sdl_event.type) {
			case SDL_EVENT_JOYSTICK_REMOVED:
				close_joypad(joy_id);
				break;

			case SDL_EVENT_JOYSTICK_AXIS_MOTION:
				SKIP_EVENT_FOR_GAMEPAD;

				Input::joy_axis(joy_id,
					static_cast<JoyAxis>(
						sdl_event.jaxis.axis), // Godot joy axis constants are already intentionally
											   // the same as SDL's
					((sdl_event.jaxis.value - SDL_JOYSTICK_AXIS_MIN) /
							(float)(SDL_JOYSTICK_AXIS_MAX - SDL_JOYSTICK_AXIS_MIN) -
						0.5f) *
						2.0f);
				break;

			case SDL_EVENT_JOYSTICK_BUTTON_UP:
			case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
				SKIP_EVENT_FOR_GAMEPAD;

				// Some devices report pressing buttons with indices like 232+, 241+, etc. that are
				// not valid, so we ignore them here.
				if (sdl_event.jbutton.button >= (int)JoyButton::MAX) {
					continue;
				}

				Input::joy_button(joy_id,
					static_cast<JoyButton>(
						sdl_event.jbutton
							.button), // Godot button constants are intentionally the same as SDL's,
									  // so we can just straight up use them
					sdl_event.jbutton.down);
				break;

			case SDL_EVENT_JOYSTICK_HAT_MOTION:
				SKIP_EVENT_FOR_GAMEPAD;

				Input::joy_hat(joy_id,
					(uint32_t)sdl_event.jhat.value // Godot hat masks are identical to SDL hat
												   // masks, so we can just use them as-is.
				);
				break;

			case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
				float axis_value;

				if (sdl_event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ||
					sdl_event.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
					// Gamepad triggers go from 0 to SDL_JOYSTICK_AXIS_MAX
					axis_value = sdl_event.gaxis.value / (float)SDL_JOYSTICK_AXIS_MAX;
				}
				else {
					// Other axis go from SDL_JOYSTICK_AXIS_MIN to SDL_JOYSTICK_AXIS_MAX
					axis_value = ((sdl_event.gaxis.value - SDL_JOYSTICK_AXIS_MIN) /
										 (float)(SDL_JOYSTICK_AXIS_MAX - SDL_JOYSTICK_AXIS_MIN) -
									 0.5f) *
								 2.0f;
				}

				Input::joy_axis(joy_id,
					static_cast<JoyAxis>(
						sdl_event.gaxis.axis), // Godot joy axis constants are already intentionally
											   // the same as SDL's
					axis_value);
			} break;

			// Do note SDL gamepads do not have separate events for the dpad
			case SDL_EVENT_GAMEPAD_BUTTON_UP:
			case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
				Input::joy_button(joy_id,
					static_cast<JoyButton>(
						sdl_event.gbutton
							.button), // Godot button constants are intentionally the same as SDL's,
									  // so we can just straight up use them
					sdl_event.gbutton.down);
				break;

			case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
			case SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION:
			case SDL_EVENT_GAMEPAD_TOUCHPAD_UP:
				Input::joy_touchpad(joy_id, sdl_event.gtouchpad.touchpad,
					sdl_event.gtouchpad.finger,
					Vector2(sdl_event.gtouchpad.x, sdl_event.gtouchpad.y),
					sdl_event.gtouchpad.pressure, sdl_event.type != SDL_EVENT_GAMEPAD_TOUCHPAD_UP);
				break;
			}
		}
	}

	for (int i = 0; i < Input::JOYPADS_MAX; i++) {
		Joypad& joy = joypads[i];
		if (!joy.attached || !joy.has_sensors) {
			continue;
		}
		SDL_Gamepad* gamepad = SDL_GetGamepadFromID(joy.instance_id);
		// gamepad should not be NULL since joy.has_sensors is true here.

		float accel_data[3];
		float gyro_data[3];
		SDL_GetGamepadSensorData(gamepad, SDL_SENSOR_ACCEL, accel_data, 3);
		SDL_GetGamepadSensorData(gamepad, SDL_SENSOR_GYRO, gyro_data, 3);

		Input::joy_motion_sensors(i,
			Vector3(-accel_data[0], -accel_data[1], -accel_data[2]),
			Vector3(gyro_data[0], gyro_data[1], gyro_data[2]));
	}
}

void JoypadSDL::close_joypad(int p_pad_idx)
{
	int sdl_instance_idx = joypads[p_pad_idx].instance_id;

	joypads[p_pad_idx].attached = false;
	sdl_instance_id_to_joypad_id.erase(sdl_instance_idx);

	if (SDL_IsGamepad(sdl_instance_idx)) {
		SDL_Gamepad* gamepad = SDL_GetGamepadFromID(sdl_instance_idx);
		SDL_CloseGamepad(gamepad);
	}
	else {
		SDL_Joystick* joy = SDL_GetJoystickFromID(sdl_instance_idx);
		SDL_CloseJoystick(joy);
	}
}

bool JoypadSDL::joypad_has_light(const Joypad& p_joy)
{
	SDL_Joystick* joystick = joypad_get_sdl_joystick(p_joy);
	SDL_PropertiesID properties_id = SDL_GetJoystickProperties(joystick);
	if (properties_id == 0) {
		return false;
	}
	return SDL_GetBooleanProperty(properties_id, SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN, false) ||
		   SDL_GetBooleanProperty(properties_id, SDL_PROP_JOYSTICK_CAP_MONO_LED_BOOLEAN, false);
}

void JoypadSDL::joypad_set_light(const Joypad& p_joy, const Color& p_color)
{
	SDL_SetJoystickLED(joypad_get_sdl_joystick(p_joy), p_color.get_r8(), p_color.get_g8(), p_color.get_b8());
}

bool JoypadSDL::joypad_has_motion_sensors(const Joypad& p_joy) { return p_joy.has_sensors; }

void JoypadSDL::joypad_set_motion_sensors_enabled(const Joypad& p_joy, bool p_enable)
{
	SDL_Gamepad* gamepad = joypad_get_sdl_gamepad(p_joy);
	SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_ACCEL, p_enable);
	SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_GYRO, p_enable);
}

bool JoypadSDL::joypad_has_vibration(const Joypad& p_joy) { return p_joy.supports_force_feedback; }

int JoypadSDL::joypad_get_num_touchpads(const Joypad& p_joy)
{
	return SDL_GetNumGamepadTouchpads(joypad_get_sdl_gamepad(p_joy));
}

SDL_Joystick* JoypadSDL::joypad_get_sdl_joystick(const Joypad& p_joy)
{
	return SDL_GetJoystickFromID(p_joy.instance_id);
}

SDL_Gamepad* JoypadSDL::joypad_get_sdl_gamepad(const Joypad& p_joy)
{
	return SDL_GetGamepadFromID(p_joy.instance_id);
}

#endif // SDL_ENABLED
#endif // defined(SDL_ENABLED)


// ---------------------------------------------------------------------------
// Vulkan Context Driver (RenderingContextDriverVulkan)
// ---------------------------------------------------------------------------

#ifdef VULKAN_ENABLED
#include <drivers/vulkan/godot_vulkan.h>
#ifdef VULKAN_ENABLED

#include <vk_enum_string_helper.h>

#if defined(VK_TRACK_DRIVER_MEMORY)
// Driver memory tracking
// Total driver memory and allocation amount.
SafeNumeric<size_t> driver_memory_total_memory;
SafeNumeric<size_t> driver_memory_total_alloc_count;
// Amount of driver memory for every object type.
SafeNumeric<size_t>
	driver_memory_tracker[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT]
						 [RenderingContextDriverVulkan::VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT];
// Amount of allocations for every object type.
SafeNumeric<uint32_t> driver_memory_allocation_count
	[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT]
	[RenderingContextDriverVulkan::VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT];
#endif

#if defined(VK_TRACK_DEVICE_MEMORY)
// Device memory report
// Total device memory and allocation amount.
HashMap<uint64_t, size_t> memory_report_table;
// Total memory and allocation amount.
SafeNumeric<uint64_t> memory_report_total_memory;
SafeNumeric<uint64_t> memory_report_total_alloc_count;
// Amount of device memory for every object type.
SafeNumeric<size_t>
	memory_report_mem_usage[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT];
// Amount of device memory allocations for every object type.
SafeNumeric<size_t>
	memory_report_allocation_count[RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_COUNT];
#endif

const char* RenderingContextDriverVulkan::get_tracked_object_name(uint32_t p_type_index) const
{
#if defined(VK_TRACK_DRIVER_MEMORY) || defined(VK_TRACK_DEVICE_MEMORY)
	static constexpr const char* vkTrackedObjectTypeNames[] = {"UNKNOWN", "INSTANCE",
		"PHYSICAL_DEVICE", "DEVICE", "QUEUE", "SEMAPHORE", "COMMAND_BUFFER", "FENCE",
		"DEVICE_MEMORY", "BUFFER", "IMAGE", "EVENT", "QUERY_POOL", "BUFFER_VIEW", "IMAGE_VIEW",
		"SHADER_MODULE", "PIPELINE_CACHE", "PIPELINE_LAYOUT", "RENDER_PASS", "PIPELINE",
		"DESCRIPTOR_SET_LAYOUT", "SAMPLER", "DESCRIPTOR_POOL", "DESCRIPTOR_SET", "FRAMEBUFFER",
		"COMMAND_POOL", "DESCRIPTOR_UPDATE_TEMPLATE_KHR", "SURFACE_KHR", "SWAPCHAIN_KHR",
		"DEBUG_UTILS_MESSENGER_EXT", "DEBUG_REPORT_CALLBACK_EXT", "ACCELERATION_STRUCTURE",
		"VMA_BUFFER_OR_IMAGE"};

	return vkTrackedObjectTypeNames[p_type_index];
#else
	return "VK_TRACK_*_MEMORY disabled at build time";
#endif
}

#if defined(VK_TRACK_DRIVER_MEMORY) || defined(VK_TRACK_DEVICE_MEMORY)
uint64_t RenderingContextDriverVulkan::get_tracked_object_type_count() const
{
	return VK_TRACKED_OBJECT_TYPE_COUNT;
}
#endif

#if defined(VK_TRACK_DRIVER_MEMORY) || defined(VK_TRACK_DEVICE_MEMORY)
RenderingContextDriverVulkan::VkTrackedObjectType vk_object_to_tracked_object(VkObjectType p_type)
{
	if (p_type > VK_OBJECT_TYPE_COMMAND_POOL &&
		p_type != (VkObjectType)RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_VMA) {
		switch (p_type) {
		case VK_OBJECT_TYPE_DESCRIPTOR_UPDATE_TEMPLATE:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_DESCRIPTOR_UPDATE_TEMPLATE_KHR;
		case VK_OBJECT_TYPE_SURFACE_KHR:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_SURFACE;
		case VK_OBJECT_TYPE_SWAPCHAIN_KHR:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_SWAPCHAIN;
		case VK_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT;
		case VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT;
		case VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_KHR:
		case VK_OBJECT_TYPE_ACCELERATION_STRUCTURE_NV:
			return RenderingContextDriverVulkan::VK_TRACKED_OBJECT_TYPE_ACCELERATION_STRUCTURE;
		default:
			_err_print_error(FUNCTION_STR, __FILE__, __LINE__,
				"Unknown VkObjectType enum value " + itos((uint32_t)p_type) +
					".Please add it to VkTrackedObjectType, switch statement in "
					"vk_object_to_tracked_object and get_tracked_object_name.",
				(int)p_type);
			return (RenderingContextDriverVulkan::VkTrackedObjectType)VK_OBJECT_TYPE_UNKNOWN;
		}
	}

	return (RenderingContextDriverVulkan::VkTrackedObjectType)p_type;
}
#endif

#if defined(VK_TRACK_DEVICE_MEMORY)
uint64_t RenderingContextDriverVulkan::get_device_total_memory() const
{
	return memory_report_total_memory.get();
}

uint64_t RenderingContextDriverVulkan::get_device_allocation_count() const
{
	return memory_report_total_alloc_count.get();
}

uint64_t RenderingContextDriverVulkan::get_device_memory_by_object_type(uint32_t p_type) const
{
	return memory_report_mem_usage[p_type].get();
}

uint64_t RenderingContextDriverVulkan::get_device_allocs_by_object_type(uint32_t p_type) const
{
	return memory_report_allocation_count[p_type].get();
}
#endif

#if defined(VK_TRACK_DRIVER_MEMORY)
uint64_t RenderingContextDriverVulkan::get_driver_total_memory() const
{
	return driver_memory_total_memory.get();
}

uint64_t RenderingContextDriverVulkan::get_driver_allocation_count() const
{
	return driver_memory_total_alloc_count.get();
}

uint64_t RenderingContextDriverVulkan::get_driver_memory_by_object_type(uint32_t p_type) const
{
	uint64_t ret = 0;
	for (uint32_t i = 0; i < VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT; i++) {
		ret += driver_memory_tracker[p_type][i].get();
	}

	return ret;
}

uint64_t RenderingContextDriverVulkan::get_driver_allocs_by_object_type(uint32_t p_type) const
{
	uint64_t ret = 0;
	for (uint32_t i = 0; i < VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT; i++) {
		ret += driver_memory_allocation_count[p_type][i].get();
	}

	return ret;
}
#endif

#if defined(VK_TRACK_DEVICE_MEMORY)
void RenderingContextDriverVulkan::memory_report_callback(
	const VkDeviceMemoryReportCallbackDataEXT* p_callback_data, void* p_user_data)
{
	if (!p_callback_data) {
		return;
	}
	const RenderingContextDriverVulkan::VkTrackedObjectType obj_type =
		vk_object_to_tracked_object(p_callback_data->objectType);
	uint64_t obj_id = p_callback_data->memoryObjectId;

	if (p_callback_data->type == VK_DEVICE_MEMORY_REPORT_EVENT_TYPE_ALLOCATE_EXT) {
		// Realloc, update size
		if (memory_report_table.has(obj_id)) {
			memory_report_total_memory.sub(memory_report_table[obj_id]);
			memory_report_mem_usage[obj_type].sub(memory_report_table[obj_id]);

			memory_report_total_memory.add(p_callback_data->size);
			memory_report_mem_usage[obj_type].add(p_callback_data->size);

			memory_report_table[p_callback_data->memoryObjectId] = p_callback_data->size;
		}
		else {
			memory_report_table[obj_id] = p_callback_data->size;

			memory_report_total_alloc_count.increment();
			memory_report_allocation_count[obj_type].increment();
			memory_report_mem_usage[obj_type].add(p_callback_data->size);
			memory_report_total_memory.add(p_callback_data->size);
		}
	}
	else if (p_callback_data->type == VK_DEVICE_MEMORY_REPORT_EVENT_TYPE_FREE_EXT) {
		if (memory_report_table.has(obj_id)) {
			memory_report_total_alloc_count.decrement();
			memory_report_allocation_count[obj_type].decrement();
			memory_report_mem_usage[obj_type].sub(p_callback_data->size);
			memory_report_total_memory.sub(p_callback_data->size);

			memory_report_table.remove(memory_report_table.find(obj_id));
		}
	}
}
#endif

VkAllocationCallbacks* RenderingContextDriverVulkan::get_allocation_callbacks(VkObjectType p_type)
{
#if !defined(VK_TRACK_DRIVER_MEMORY)
	return nullptr;
#else
	if (!Engine::is_extra_gpu_memory_tracking_enabled()) {
		return nullptr;
	}

#ifdef _MSC_VER
#define LAMBDA_VK_CALL_CONV
#else
#define LAMBDA_VK_CALL_CONV VKAPI_PTR
#endif

	using TrackedMemHeader = Pair<size_t, Pair<VkSystemAllocationScope, VkTrackedObjectType>>;

	VkAllocationCallbacks tracking_callbacks = {
		// Allocation function
		nullptr,
		[](void* p_user_data, size_t size, size_t alignment,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV -> void* {
			static constexpr size_t tracking_data_size = 32;
			VkTrackedObjectType type = static_cast<VkTrackedObjectType>(
				*reinterpret_cast<VkTrackedObjectType*>(p_user_data));

			driver_memory_total_memory.add(size);
			driver_memory_total_alloc_count.increment();
			driver_memory_tracker[type][allocation_scope].add(size);
			driver_memory_allocation_count[type][allocation_scope].increment();

			alignment = MAX(alignment, tracking_data_size);

			uint8_t* ret = reinterpret_cast<uint8_t*>(
				Memory::alloc_aligned_static(size + alignment, alignment));
			if (ret == nullptr) {
				return nullptr;
			}

			// Track allocation
			TrackedMemHeader* header = reinterpret_cast<TrackedMemHeader*>(ret);
			header->first = size;
			header->second.first = allocation_scope;
			header->second.second = type;
			*reinterpret_cast<size_t*>(ret + alignment - sizeof(size_t)) = alignment;

			// Return first available chunk of memory
			return ret + alignment;
		},

		// Reallocation function
		[](void* p_user_data, void* p_original, size_t size, size_t alignment,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV -> void* {
			if (p_original == nullptr) {
				VkObjectType type =
					static_cast<VkObjectType>(*reinterpret_cast<uint32_t*>(p_user_data));
				return get_allocation_callbacks(type)->pfnAllocation(
					p_user_data, size, alignment, allocation_scope);
			}

			uint8_t* mem = reinterpret_cast<uint8_t*>(p_original);
			// Retrieve alignment
			alignment = *reinterpret_cast<size_t*>(mem - sizeof(size_t));
			// Retrieve allocation data
			TrackedMemHeader* header = reinterpret_cast<TrackedMemHeader*>(mem - alignment);

			// Update allocation size
			driver_memory_total_memory.sub(header->first);
			driver_memory_total_memory.add(size);
			driver_memory_tracker[header->second.second][header->second.first].sub(header->first);
			driver_memory_tracker[header->second.second][header->second.first].add(size);

			uint8_t* ret = reinterpret_cast<uint8_t*>(Memory::realloc_aligned_static(
				header, size + alignment, header->first + alignment, alignment));
			if (ret == nullptr) {
				return nullptr;
			}
			// Update tracker
			header = reinterpret_cast<TrackedMemHeader*>(ret);
			header->first = size;
			return ret + alignment;
		},

		// Free function
		[](void* p_user_data, void* p_memory) LAMBDA_VK_CALL_CONV {
			if (!p_memory) {
				return;
			}

			uint8_t* mem = reinterpret_cast<uint8_t*>(p_memory);
			size_t alignment = *reinterpret_cast<size_t*>(mem - sizeof(size_t));
			TrackedMemHeader* header = reinterpret_cast<TrackedMemHeader*>(mem - alignment);

			driver_memory_total_alloc_count.decrement();
			driver_memory_total_memory.sub(header->first);
			driver_memory_tracker[header->second.second][header->second.first].sub(header->first);
			driver_memory_allocation_count[header->second.second][header->second.first].decrement();

			Memory::free_aligned_static(header);
		},
		// Internal allocation / deallocation. We don't track them as they cannot really be
		// controlled or optimized by the programmer.
		[](void* p_user_data, size_t size, VkInternalAllocationType allocation_type,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV {},
		[](void* p_user_data, size_t size, VkInternalAllocationType allocation_type,
			VkSystemAllocationScope allocation_scope) LAMBDA_VK_CALL_CONV {},
	};

	// Create a callback per object type
	static VkAllocationCallbacks object_callbacks[VK_TRACKED_OBJECT_TYPE_COUNT] = {};
	static uint32_t object_user_data[VK_TRACKED_OBJECT_TYPE_COUNT] = {};

	// Only build the first time
	if (!object_callbacks[0].pfnAllocation) {
		for (uint32_t c = 0; c < VK_TRACKED_OBJECT_TYPE_COUNT; ++c) {
			object_callbacks[c] = tracking_callbacks;
			object_user_data[c] = c;
			object_callbacks[c].pUserData = &object_user_data[c];

			for (uint32_t i = 0; i < VK_TRACKED_SYSTEM_ALLOCATION_SCOPE_COUNT; i++) {
				driver_memory_tracker[c][i].set(0);
				driver_memory_allocation_count[c][i].set(0);
			}
		}
	}

	uint32_t type_index = vk_object_to_tracked_object(p_type);
	return &object_callbacks[type_index];
#endif
}

RenderingContextDriverVulkan::RenderingContextDriverVulkan(SurfaceMode p_surface_mode) :
		surface_mode(p_surface_mode)
{
#ifdef WINDOWS_ENABLED
	if (surface_mode != SURFACE_NONE) {
		OS::set_environment("DISABLE_LAYER_AMD_SWITCHABLE_GRAPHICS_1", "1");
	}
#endif
}

RenderingContextDriverVulkan::~RenderingContextDriverVulkan()
{
	if (debug_messenger != VK_NULL_HANDLE && functions.DestroyDebugUtilsMessengerEXT != nullptr) {
		functions.DestroyDebugUtilsMessengerEXT(instance, debug_messenger,
			get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT));
	}

	if (debug_report != VK_NULL_HANDLE && functions.DestroyDebugReportCallbackEXT != nullptr) {
		functions.DestroyDebugReportCallbackEXT(instance, debug_report,
			get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT));
	}

	if (instance != VK_NULL_HANDLE) {
		vkDestroyInstance(instance, get_allocation_callbacks(VK_OBJECT_TYPE_INSTANCE));
	}
}

Error RenderingContextDriverVulkan::_initialize_vulkan_version()
{
	// https://www.khronos.org/registry/vulkan/specs/1.2-extensions/man/html/VkApplicationInfo.html#_description
	// For Vulkan 1.0 vkEnumerateInstanceVersion is not available, including not in the loader we
	// compile against on Android.
	typedef VkResult(VKAPI_PTR * _vkEnumerateInstanceVersion)(uint32_t*);
	_vkEnumerateInstanceVersion func =
		(_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(nullptr, "vkEnumerateInstanceVersion");
	if (func != nullptr) {
		uint32_t api_version;
		VkResult res = func(&api_version);
		if (res == VK_SUCCESS) {
			instance_api_version = api_version;
		}
		else {
			// According to the documentation this shouldn't fail with anything except a memory
			// allocation error in which case we're in deep trouble anyway.
			ERR_FAIL_V(ERR_CANT_CREATE);
		}
	}
	else {
		__print_line("vkEnumerateInstanceVersion not available, assuming Vulkan 1.0.");
		instance_api_version = VK_API_VERSION_1_0;
	}

	return OK;
}

void RenderingContextDriverVulkan::_register_requested_instance_extension(
	const CharString& p_extension_name, bool p_required)
{
	ERR_FAIL_COND(requested_instance_extensions.has(p_extension_name));
	requested_instance_extensions[p_extension_name] = p_required;
}

Error RenderingContextDriverVulkan::_initialize_instance_extensions()
{
	enabled_instance_extension_names.clear();

	// The surface extension and the platform-specific surface extension are core requirements.
	_register_requested_instance_extension(VK_KHR_SURFACE_EXTENSION_NAME, true);
	if (_get_platform_surface_extension()) {
		_register_requested_instance_extension(_get_platform_surface_extension(), true);
	}

	if (_use_validation_layers()) {
		_register_requested_instance_extension(VK_EXT_DEBUG_REPORT_EXTENSION_NAME, false);
	}

	// This extension allows us to use the properties2 features to query additional device
	// capabilities.
	_register_requested_instance_extension(
		VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME, false);

	// This extension allows us to use colorspaces other than SRGB.
	_register_requested_instance_extension(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME, false);

#if defined(USE_VOLK) && (defined(MACOS_ENABLED) || defined(IOS_ENABLED))
	_register_requested_instance_extension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME, true);
#endif

	// Only enable debug utils in verbose mode or DEV_ENABLED.
	// End users would get spammed with messages of varying verbosity due to the
	// mess that thirdparty layers/extensions and drivers seem to leave in their
	// wake, making the Windows registry a bottomless pit of broken layer JSON.
#ifdef DEV_ENABLED
	bool want_debug_utils = true;
#else
	bool want_debug_utils = OS::is_stdout_verbose();
#endif
	if (want_debug_utils) {
		_register_requested_instance_extension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME, false);
	}

	// Load instance extensions that are available.
	uint32_t instance_extension_count = 0;
	VkResult err =
		vkEnumerateInstanceExtensionProperties(nullptr, &instance_extension_count, nullptr);
	ERR_FAIL_COND_V(err != VK_SUCCESS && err != VK_INCOMPLETE, ERR_CANT_CREATE);
	ERR_FAIL_COND_V_MSG(
		instance_extension_count == 0, ERR_CANT_CREATE, "No instance extensions were found.");

	TightLocalVector<VkExtensionProperties> instance_extensions;
	instance_extensions.resize(instance_extension_count);
	err = vkEnumerateInstanceExtensionProperties(
		nullptr, &instance_extension_count, instance_extensions.ptr());
	if (err != VK_SUCCESS && err != VK_INCOMPLETE) {
		ERR_FAIL_V(ERR_CANT_CREATE);
	}

#ifdef DEV_ENABLED
	for (uint32_t i = 0; i < instance_extension_count; i++) {
		print_verbose(String("Vulkan: Found instance extension ") +
					  String::utf8(instance_extensions[i].extensionName) + String("."));
	}
#endif

	// Enable all extensions that are supported and requested.
	for (uint32_t i = 0; i < instance_extension_count; i++) {
		CharString extension_name(instance_extensions[i].extensionName);
		if (requested_instance_extensions.has(extension_name)) {
			enabled_instance_extension_names.insert(extension_name);
		}
	}

	// Now check our requested extensions.
	for (KeyValue<CharString, bool>& requested_extension : requested_instance_extensions) {
		if (!enabled_instance_extension_names.has(requested_extension.key)) {
			if (requested_extension.value) {
				ERR_FAIL_V_MSG(ERR_BUG, String("Required Vulkan instance extension ") +
											String::utf8(requested_extension.key) +
											String(" not found."));
			}
			else {
				print_verbose(String("Optional Vulkan instance extension ") +
							  String::utf8(requested_extension.key) + String(" not found."));
			}
		}
	}

	return OK;
}

Error RenderingContextDriverVulkan::_find_validation_layers(
	TightLocalVector<const char*>& r_layer_names) const
{
	r_layer_names.clear();

	uint32_t instance_layer_count = 0;
	VkResult err = vkEnumerateInstanceLayerProperties(&instance_layer_count, nullptr);
	ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);
	if (instance_layer_count > 0) {
		TightLocalVector<VkLayerProperties> layer_properties;
		layer_properties.resize(instance_layer_count);
		err = vkEnumerateInstanceLayerProperties(&instance_layer_count, layer_properties.ptr());
		ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);

		// Preferred set of validation layers.
		const std::initializer_list<const char*> preferred = {"VK_LAYER_KHRONOS_validation"};

		// Alternative (deprecated, removed in SDK 1.1.126.0) set of validation layers.
		const std::initializer_list<const char*> lunarg = {"VK_LAYER_LUNARG_standard_validation"};

		// Alternative (deprecated, removed in SDK 1.1.121.1) set of validation layers.
		const std::initializer_list<const char*> google = {"VK_LAYER_GOOGLE_threading",
			"VK_LAYER_LUNARG_parameter_validation", "VK_LAYER_LUNARG_object_tracker",
			"VK_LAYER_LUNARG_core_validation", "VK_LAYER_GOOGLE_unique_objects"};

		// Verify all the layers of the list are present.
		for (const std::initializer_list<const char*>& list : {preferred, lunarg, google}) {
			bool layers_found = false;
			for (const char* layer_name : list) {
				layers_found = false;

				for (const VkLayerProperties& properties : layer_properties) {
					if (!strcmp(properties.layerName, layer_name)) {
						layers_found = true;
						break;
					}
				}

				if (!layers_found) {
					break;
				}
			}

			if (layers_found) {
				r_layer_names.reserve(list.size());
				for (const char* layer_name : list) {
					r_layer_names.push_back(layer_name);
				}

				break;
			}
		}
	}

	return OK;
}

VKAPI_ATTR VkBool32 VKAPI_CALL RenderingContextDriverVulkan::_debug_messenger_callback(
	VkDebugUtilsMessageSeverityFlagBitsEXT p_message_severity,
	VkDebugUtilsMessageTypeFlagsEXT p_message_type,
	const VkDebugUtilsMessengerCallbackDataEXT* p_callback_data, void* p_user_data)
{
	// This error needs to be ignored because the AMD allocator will mix up memory types on IGP
	// processors.
	if (strstr(p_callback_data->pMessage, "Mapping an image with layout") != nullptr &&
		strstr(p_callback_data->pMessage,
			"can result in undefined behavior if this memory is used by the device") != nullptr) {
		return VK_FALSE;
	}
	// This needs to be ignored because Validator is wrong here.
	if (strstr(p_callback_data->pMessage, "Invalid SPIR-V binary version 1.3") != nullptr) {
		return VK_FALSE;
	}
	// This needs to be ignored because Validator is wrong here.
	if (strstr(p_callback_data->pMessage, "Shader requires flag") != nullptr) {
		return VK_FALSE;
	}

	// This needs to be ignored because Validator is wrong here.
	if (strstr(p_callback_data->pMessage, "SPIR-V module not valid: Pointer operand") != nullptr &&
		strstr(p_callback_data->pMessage, "must be a memory object") != nullptr) {
		return VK_FALSE;
	}

	// Suppress warning about incompatible drivers (-9), even though this should arguably be the
	// loader's responsibility. This was generating noise on Linux when Mesa Dozen is provided.
	if (strstr(p_callback_data->pMessage,
			"Received return code -9 from call to vkCreateInstance in ICD") != nullptr &&
		strstr(p_callback_data->pMessage, "Skipping this driver") != nullptr) {
		return VK_FALSE;
	}

	if (p_callback_data->pMessageIdName &&
		strstr(p_callback_data->pMessageIdName,
			"UNASSIGNED-CoreValidation-DrawState-ClearCmdBeforeDraw") != nullptr) {
		return VK_FALSE;
	}

	String type_string;
	switch (p_message_type) {
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT):
		type_string = "GENERAL";
		break;
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT):
		type_string = "VALIDATION";
		break;
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT):
		type_string = "PERFORMANCE";
		break;
	case (VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT &
		  VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT):
		type_string = "VALIDATION|PERFORMANCE";
		break;
	}

	String objects_string;
	if (p_callback_data->objectCount > 0) {
		objects_string = "\n\tObjects - " + String::num_int64(p_callback_data->objectCount);
		for (uint32_t object = 0; object < p_callback_data->objectCount; ++object) {
			objects_string += "\n\t\tObject[" + String::num_int64(object) + "]" + " - " +
							  string_VkObjectType(p_callback_data->pObjects[object].objectType) +
							  ", Handle " +
							  String::num_int64(p_callback_data->pObjects[object].objectHandle);

			if (p_callback_data->pObjects[object].pObjectName != nullptr &&
				strlen(p_callback_data->pObjects[object].pObjectName) > 0) {
				objects_string +=
					", Name \"" + String(p_callback_data->pObjects[object].pObjectName) + "\"";
			}
		}
	}

	String labels_string;
	if (p_callback_data->cmdBufLabelCount > 0) {
		labels_string =
			"\n\tCommand Buffer Labels - " + String::num_int64(p_callback_data->cmdBufLabelCount);
		for (uint32_t cmd_buf_label = 0; cmd_buf_label < p_callback_data->cmdBufLabelCount;
			 ++cmd_buf_label) {
			labels_string += "\n\t\tLabel[" + String::num_int64(cmd_buf_label) + "]" + " - " +
							 p_callback_data->pCmdBufLabels[cmd_buf_label].pLabelName + "{ ";

			for (int color_idx = 0; color_idx < 4; ++color_idx) {
				labels_string +=
					String::num(p_callback_data->pCmdBufLabels[cmd_buf_label].color[color_idx]);
				if (color_idx < 3) {
					labels_string += ", ";
				}
			}

			labels_string += " }";
		}
	}

	String error_message(type_string + " - Message Id Number: " +
						 String::num_int64(p_callback_data->messageIdNumber) +
						 " | Message Id Name: " + p_callback_data->pMessageIdName + "\n\t" +
						 p_callback_data->pMessage + objects_string + labels_string);

	// Convert VK severity to our own log macros.
	// Note: Which severity we receive depends on what's set in VkDebugUtilsMessengerCreateInfoEXT,
	// we don't enable everything by default.
	switch (p_message_severity) {
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT:
		print_verbose(error_message);
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
		__print_line(error_message);
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
		WARN_PRINT(error_message);
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
		ERR_PRINT(error_message);
		CRASH_COND_MSG(Engine::is_abort_on_gpu_errors_enabled(),
			"Crashing, because abort on GPU errors is enabled.");
		break;
	case VK_DEBUG_UTILS_MESSAGE_SEVERITY_FLAG_BITS_MAX_ENUM_EXT:
		break; // Shouldn't happen, only handling to make compilers happy.
	}

	return VK_FALSE;
}

VKAPI_ATTR VkBool32 VKAPI_CALL RenderingContextDriverVulkan::_debug_report_callback(
	VkDebugReportFlagsEXT p_flags, VkDebugReportObjectTypeEXT p_object_type, uint64_t p_object,
	size_t p_location, int32_t p_message_code, const char* p_layer_prefix, const char* p_message,
	void* p_user_data)
{
	String debug_message =
		String("Vulkan Debug Report: object - ") + String::num_int64(p_object) + "\n" + p_message;

	switch (p_flags) {
	case VK_DEBUG_REPORT_DEBUG_BIT_EXT:
	case VK_DEBUG_REPORT_INFORMATION_BIT_EXT:
		__print_line(debug_message);
		break;
	case VK_DEBUG_REPORT_WARNING_BIT_EXT:
	case VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT:
		WARN_PRINT(debug_message);
		break;
	case VK_DEBUG_REPORT_ERROR_BIT_EXT:
		ERR_PRINT(debug_message);
		break;
	}

	return VK_FALSE;
}

Error RenderingContextDriverVulkan::_initialize_instance()
{
	Error err;
	TightLocalVector<const char*> enabled_extension_names;
	enabled_extension_names.reserve(enabled_instance_extension_names.size());
	for (const CharString& extension_name : enabled_instance_extension_names) {
		enabled_extension_names.push_back(extension_name.ptr());
	}

	// We'll set application version to the Vulkan version we're developing against, even if our
	// instance is based on an older Vulkan version, devices can still support newer versions of
	// Vulkan. The exception is when we're on Vulkan 1.0, we should not set this to anything
	// but 1.0. Note that this value is only used by validation layers to warn us about version
	// issues.
	uint32_t application_api_version =
		instance_api_version == VK_API_VERSION_1_0 ? VK_API_VERSION_1_0 : VK_API_VERSION_1_2;

	VkApplicationInfo app_info = {};
	app_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
	app_info.pEngineName = VLTR_VERSION_NAME;
	app_info.engineVersion =
		VK_MAKE_VERSION(VLTR_VERSION_MAJOR, VLTR_VERSION_MINOR, VLTR_VERSION_PATCH);
	app_info.apiVersion = application_api_version;

	TightLocalVector<const char*> enabled_layer_names;
	if (_use_validation_layers()) {
		err = _find_validation_layers(enabled_layer_names);
		ERR_FAIL_COND_V(err != OK, err);
	}

	VkInstanceCreateInfo instance_info = {};
	instance_info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;

#if defined(USE_VOLK) && (defined(MACOS_ENABLED) || defined(IOS_ENABLED))
	instance_info.flags = VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
#endif

	instance_info.pApplicationInfo = &app_info;
	instance_info.enabledExtensionCount = enabled_extension_names.size();
	instance_info.ppEnabledExtensionNames = enabled_extension_names.ptr();
	instance_info.enabledLayerCount = enabled_layer_names.size();
	instance_info.ppEnabledLayerNames = enabled_layer_names.ptr();

	// This is info for a temp callback to use during CreateInstance. After the instance is created,
	// we use the instance-based function to register the final callback.
	VkDebugUtilsMessengerCreateInfoEXT debug_messenger_create_info = {};
	VkDebugReportCallbackCreateInfoEXT debug_report_callback_create_info = {};
	const bool has_debug_utils_extension =
		enabled_instance_extension_names.has(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
	const bool has_debug_report_extension =
		enabled_instance_extension_names.has(VK_EXT_DEBUG_REPORT_EXTENSION_NAME);
	if (has_debug_utils_extension) {
		debug_messenger_create_info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
		debug_messenger_create_info.pNext = nullptr;
		debug_messenger_create_info.flags = 0;
		debug_messenger_create_info.messageSeverity =
			VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
			VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
		debug_messenger_create_info.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
												  VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
												  VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
		debug_messenger_create_info.pfnUserCallback = _debug_messenger_callback;
		debug_messenger_create_info.pUserData = this;
		instance_info.pNext = &debug_messenger_create_info;
	}
	else if (has_debug_report_extension) {
		debug_report_callback_create_info.sType =
			VK_STRUCTURE_TYPE_DEBUG_REPORT_CALLBACK_CREATE_INFO_EXT;
		debug_report_callback_create_info.flags =
			VK_DEBUG_REPORT_INFORMATION_BIT_EXT | VK_DEBUG_REPORT_WARNING_BIT_EXT |
			VK_DEBUG_REPORT_PERFORMANCE_WARNING_BIT_EXT | VK_DEBUG_REPORT_ERROR_BIT_EXT |
			VK_DEBUG_REPORT_DEBUG_BIT_EXT;
		debug_report_callback_create_info.pfnCallback = _debug_report_callback;
		debug_report_callback_create_info.pUserData = this;
		instance_info.pNext = &debug_report_callback_create_info;
	}

	err = _create_vulkan_instance(&instance_info, &instance);
	ERR_FAIL_COND_V(err != OK, err);

#ifdef USE_VOLK
	volkLoadInstance(instance);
#endif

	// Physical device.
	if (enabled_instance_extension_names.has(
			VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME)) {
		functions.GetPhysicalDeviceFeatures2 = PFN_vkGetPhysicalDeviceFeatures2(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2"));
		functions.GetPhysicalDeviceProperties2 = PFN_vkGetPhysicalDeviceProperties2(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceProperties2"));

		// In Vulkan 1.0, the functions might be accessible under their original extension names.
		if (functions.GetPhysicalDeviceFeatures2 == nullptr) {
			functions.GetPhysicalDeviceFeatures2 = PFN_vkGetPhysicalDeviceFeatures2(
				vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2KHR"));
		}

		if (functions.GetPhysicalDeviceProperties2 == nullptr) {
			functions.GetPhysicalDeviceProperties2 = PFN_vkGetPhysicalDeviceProperties2(
				vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceProperties2KHR"));
		}
	}

	// Device.
	functions.GetDeviceProcAddr =
		PFN_vkGetDeviceProcAddr(vkGetInstanceProcAddr(instance, "vkGetDeviceProcAddr"));

	// Surfaces.
	functions.GetPhysicalDeviceSurfaceSupportKHR = PFN_vkGetPhysicalDeviceSurfaceSupportKHR(
		vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceSupportKHR"));
	functions.GetPhysicalDeviceSurfaceFormatsKHR = PFN_vkGetPhysicalDeviceSurfaceFormatsKHR(
		vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceFormatsKHR"));
	functions.GetPhysicalDeviceSurfaceCapabilitiesKHR =
		PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR"));
	functions.GetPhysicalDeviceSurfacePresentModesKHR =
		PFN_vkGetPhysicalDeviceSurfacePresentModesKHR(
			vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceSurfacePresentModesKHR"));

	// Debug utils and report.
	if (has_debug_utils_extension) {
		// Setup VK_EXT_debug_utils function pointers always (we use them for debug labels and
		// names).
		functions.CreateDebugUtilsMessengerEXT =
			(PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
				instance, "vkCreateDebugUtilsMessengerEXT");
		functions.DestroyDebugUtilsMessengerEXT =
			(PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
				instance, "vkDestroyDebugUtilsMessengerEXT");
		functions.CmdBeginDebugUtilsLabelEXT =
			(PFN_vkCmdBeginDebugUtilsLabelEXT)vkGetInstanceProcAddr(
				instance, "vkCmdBeginDebugUtilsLabelEXT");
		functions.CmdEndDebugUtilsLabelEXT = (PFN_vkCmdEndDebugUtilsLabelEXT)vkGetInstanceProcAddr(
			instance, "vkCmdEndDebugUtilsLabelEXT");
		functions.SetDebugUtilsObjectNameEXT =
			(PFN_vkSetDebugUtilsObjectNameEXT)vkGetInstanceProcAddr(
				instance, "vkSetDebugUtilsObjectNameEXT");

		if (!functions.debug_util_functions_available()) {
			ERR_FAIL_V_MSG(ERR_CANT_CREATE,
				"GetProcAddr: Failed to init VK_EXT_debug_utils\nGetProcAddr: Failure");
		}

		VkResult res = functions.CreateDebugUtilsMessengerEXT(instance,
			&debug_messenger_create_info,
			get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_UTILS_MESSENGER_EXT), &debug_messenger);
		switch (res) {
		case VK_SUCCESS:
			break;
		case VK_ERROR_OUT_OF_HOST_MEMORY:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugUtilsMessengerEXT: out of host "
											"memory\nCreateDebugUtilsMessengerEXT Failure");
			break;
		default:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugUtilsMessengerEXT: unknown "
											"failure\nCreateDebugUtilsMessengerEXT Failure");
			break;
		}
	}
	else if (has_debug_report_extension) {
		functions.CreateDebugReportCallbackEXT =
			(PFN_vkCreateDebugReportCallbackEXT)vkGetInstanceProcAddr(
				instance, "vkCreateDebugReportCallbackEXT");
		functions.DebugReportMessageEXT =
			(PFN_vkDebugReportMessageEXT)vkGetInstanceProcAddr(instance, "vkDebugReportMessageEXT");
		functions.DestroyDebugReportCallbackEXT =
			(PFN_vkDestroyDebugReportCallbackEXT)vkGetInstanceProcAddr(
				instance, "vkDestroyDebugReportCallbackEXT");

		if (!functions.debug_report_functions_available()) {
			ERR_FAIL_V_MSG(ERR_CANT_CREATE,
				"GetProcAddr: Failed to init VK_EXT_debug_report\nGetProcAddr: Failure");
		}

		VkResult res =
			functions.CreateDebugReportCallbackEXT(instance, &debug_report_callback_create_info,
				get_allocation_callbacks(VK_OBJECT_TYPE_DEBUG_REPORT_CALLBACK_EXT), &debug_report);
		switch (res) {
		case VK_SUCCESS:
			break;
		case VK_ERROR_OUT_OF_HOST_MEMORY:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugReportCallbackEXT: out of host "
											"memory\nCreateDebugReportCallbackEXT Failure");
			break;
		default:
			ERR_FAIL_V_MSG(ERR_CANT_CREATE, "CreateDebugReportCallbackEXT: unknown "
											"failure\nCreateDebugReportCallbackEXT Failure");
			break;
		}
	}

	return OK;
}

Error RenderingContextDriverVulkan::_initialize_devices()
{
	if (VulkanHooks::is_bound()) {
		VkPhysicalDevice physical_device;
		bool device_retrieved = VulkanHooks::get_physical_device(&physical_device);
		ERR_FAIL_COND_V(!device_retrieved, ERR_CANT_CREATE);

		// When a hook is active, pretend the device returned by the hook is the only device
		// available.
		driver_devices.resize(1);
		physical_devices.resize(1);
		device_queue_families.resize(1);
		physical_devices[0] = physical_device;

	}
	else {
		uint32_t physical_device_count = 0;
		VkResult err = vkEnumeratePhysicalDevices(instance, &physical_device_count, nullptr);
		ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);
		ERR_FAIL_COND_V_MSG(physical_device_count == 0, ERR_CANT_CREATE,
			"vkEnumeratePhysicalDevices reported zero accessible devices.\n\nDo you have a "
			"compatible Vulkan installable client driver (ICD) "
			"installed?\nvkEnumeratePhysicalDevices Failure.");

		driver_devices.resize(physical_device_count);
		physical_devices.resize(physical_device_count);
		device_queue_families.resize(physical_device_count);
		err = vkEnumeratePhysicalDevices(instance, &physical_device_count, physical_devices.ptr());
		ERR_FAIL_COND_V(err != VK_SUCCESS, ERR_CANT_CREATE);
	}

	// Fill the list of driver devices with the properties from the physical devices.
	for (uint32_t i = 0; i < physical_devices.size(); i++) {
		VkPhysicalDeviceProperties props;
		vkGetPhysicalDeviceProperties(physical_devices[i], &props);

		Device& driver_device = driver_devices[i];
		driver_device.name = String::utf8(props.deviceName);
		driver_device.vendor = props.vendorID;
		driver_device.type = DeviceType(props.deviceType);

		uint32_t queue_family_properties_count = 0;
		vkGetPhysicalDeviceQueueFamilyProperties(
			physical_devices[i], &queue_family_properties_count, nullptr);

		if (queue_family_properties_count > 0) {
			device_queue_families[i].resize(queue_family_properties_count);
			vkGetPhysicalDeviceQueueFamilyProperties(physical_devices[i],
				&queue_family_properties_count, device_queue_families[i].ptr());
		}
	}

	return OK;
}

bool RenderingContextDriverVulkan::_use_validation_layers() const
{
#ifdef ANDROID_ENABLED
	TightLocalVector<const char*> layer_names;
	Error err = _find_validation_layers(layer_names);
	return (err == OK) && !layer_names.is_empty();
#else
	return Engine::is_validation_layers_enabled();
#endif
}

Error RenderingContextDriverVulkan::_create_vulkan_instance(
	const VkInstanceCreateInfo* p_create_info, VkInstance* r_instance)
{
	if (VulkanHooks::is_bound()) {
		return VulkanHooks::create_vulkan_instance(p_create_info, r_instance)
				   ? OK
				   : ERR_CANT_CREATE;
	}
	else {
		VkResult err = vkCreateInstance(
			p_create_info, get_allocation_callbacks(VK_OBJECT_TYPE_INSTANCE), r_instance);
		ERR_FAIL_COND_V_MSG(err == VK_ERROR_INCOMPATIBLE_DRIVER, ERR_CANT_CREATE,
			"Cannot find a compatible Vulkan installable client driver (ICD).\n\n"
			"vkCreateInstance Failure");
		ERR_FAIL_COND_V_MSG(err == VK_ERROR_EXTENSION_NOT_PRESENT, ERR_CANT_CREATE,
			"Cannot find a specified extension library.\n"
			"Make sure your layers path is set appropriately.\n"
			"vkCreateInstance Failure");
		ERR_FAIL_COND_V_MSG(err, ERR_CANT_CREATE,
			"vkCreateInstance failed.\n\n"
			"Do you have a compatible Vulkan installable client driver (ICD) installed?\n"
			"Please look at the Getting Started guide for additional information.\n"
			"vkCreateInstance Failure");
	}

	return OK;
}

Error RenderingContextDriverVulkan::initialize()
{
	Error err;

#ifdef USE_VOLK
	if (volkInitialize() != VK_SUCCESS) {
		return FAILED;
	}
#endif

	err = _initialize_vulkan_version();
	ERR_FAIL_COND_V(err != OK, err);

	err = _initialize_instance_extensions();
	ERR_FAIL_COND_V(err != OK, err);

	err = _initialize_instance();
	ERR_FAIL_COND_V(err != OK, err);

	err = _initialize_devices();
	ERR_FAIL_COND_V(err != OK, err);

	return OK;
}

const RenderingContextDriver::Device& RenderingContextDriverVulkan::device_get(
	uint32_t p_device_index) const
{
	DEV_ASSERT(p_device_index < driver_devices.size());
	return driver_devices[p_device_index];
}

uint32_t RenderingContextDriverVulkan::device_get_count() const { return driver_devices.size(); }

bool RenderingContextDriverVulkan::device_supports_present(
	uint32_t p_device_index, SurfaceID p_surface) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());

	// Check if any of the queues supported by the device supports presenting to the window's
	// surface.
	const VkPhysicalDevice physical_device = physical_devices[p_device_index];
	const DeviceQueueFamilies& queue_families = device_queue_families[p_device_index];
	for (uint32_t i = 0; i < queue_families.size(); i++) {
		if ((queue_families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
			queue_family_supports_present(physical_device, i, p_surface)) {
			return true;
		}
	}

	return false;
}

const char* RenderingContextDriverVulkan::_get_platform_surface_extension() const
{
	return platform_get_surface_extension_func ? platform_get_surface_extension_func(surface_mode) : nullptr;
}

RenderingContextDriver::SurfaceID RenderingContextDriverVulkan::surface_create(
	const void* p_platform_data)
{
	return platform_surface_create_func ? platform_surface_create_func(this, surface_mode, p_platform_data) : SurfaceID();
}

void RenderingContextDriverVulkan::surface_set_size(
	SurfaceID p_surface, uint32_t p_width, uint32_t p_height)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<1>(*surface) = p_width;
	tuple_get<2>(*surface) = p_height;
	tuple_get<4>(*surface) = true;
}

void RenderingContextDriverVulkan::surface_set_vsync_mode(
	SurfaceID p_surface, DisplayServerEnums::VSyncMode p_vsync_mode)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<3>(*surface) = p_vsync_mode;
	tuple_get<4>(*surface) = true;
}

DisplayServerEnums::VSyncMode RenderingContextDriverVulkan::surface_get_vsync_mode(
	SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<3>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_enabled(
	SurfaceID p_surface, bool p_enabled)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<5>(*surface) = p_enabled;
	tuple_get<4>(*surface) = true;
}

bool RenderingContextDriverVulkan::surface_get_hdr_output_enabled(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<5>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_reference_luminance(
	SurfaceID p_surface, float p_reference_luminance)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<6>(*surface) = p_reference_luminance;
}

float RenderingContextDriverVulkan::surface_get_hdr_output_reference_luminance(
	SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<6>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_max_luminance(
	SurfaceID p_surface, float p_max_luminance)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<7>(*surface) = p_max_luminance;
}

float RenderingContextDriverVulkan::surface_get_hdr_output_max_luminance(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<7>(*surface);
}

void RenderingContextDriverVulkan::surface_set_hdr_output_linear_luminance_scale(
	SurfaceID p_surface, float p_linear_luminance_scale)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<8>(*surface) = p_linear_luminance_scale;
}

float RenderingContextDriverVulkan::surface_get_hdr_output_linear_luminance_scale(
	SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<8>(*surface);
}

float RenderingContextDriverVulkan::surface_get_hdr_output_max_value(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return MAX(tuple_get<7>(*surface) / MAX(tuple_get<6>(*surface), 1.0f), 1.0f);
}

uint32_t RenderingContextDriverVulkan::surface_get_width(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<1>(*surface);
}

uint32_t RenderingContextDriverVulkan::surface_get_height(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<2>(*surface);
}

void RenderingContextDriverVulkan::surface_set_needs_resize(
	SurfaceID p_surface, bool p_needs_resize)
{
	Surface* surface = (Surface*)(p_surface);
	tuple_get<4>(*surface) = p_needs_resize;
}

bool RenderingContextDriverVulkan::surface_get_needs_resize(SurfaceID p_surface) const
{
	Surface* surface = (Surface*)(p_surface);
	return tuple_get<4>(*surface);
}

void RenderingContextDriverVulkan::surface_destroy(SurfaceID p_surface)
{
	Surface* surface = (Surface*)(p_surface);
	vkDestroySurfaceKHR(
		instance, tuple_get<0>(*surface), get_allocation_callbacks(VK_OBJECT_TYPE_SURFACE_KHR));
	memdelete(surface);
}

bool RenderingContextDriverVulkan::is_debug_utils_enabled() const
{
	return enabled_instance_extension_names.has(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
}

bool RenderingContextDriverVulkan::is_colorspace_supported() const
{
	return enabled_instance_extension_names.has(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);
}

VkInstance RenderingContextDriverVulkan::instance_get() const { return instance; }

VkPhysicalDevice RenderingContextDriverVulkan::physical_device_get(uint32_t p_device_index) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());
	return physical_devices[p_device_index];
}

uint32_t RenderingContextDriverVulkan::queue_family_get_count(uint32_t p_device_index) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());
	return device_queue_families[p_device_index].size();
}

VkQueueFamilyProperties RenderingContextDriverVulkan::queue_family_get(
	uint32_t p_device_index, uint32_t p_queue_family_index) const
{
	DEV_ASSERT(p_device_index < physical_devices.size());
	DEV_ASSERT(p_queue_family_index < queue_family_get_count(p_device_index));
	return device_queue_families[p_device_index][p_queue_family_index];
}

bool RenderingContextDriverVulkan::queue_family_supports_present(
		VkPhysicalDevice p_physical_device, uint32_t p_queue_family_index, SurfaceID p_surface) const
{
	DEV_ASSERT(p_physical_device != VK_NULL_HANDLE);
	DEV_ASSERT(p_surface != 0);

	Surface *surface = (Surface *)(p_surface);
	VkBool32 present_supported = VK_FALSE;
	VkResult err = vkGetPhysicalDeviceSurfaceSupportKHR(
			p_physical_device, p_queue_family_index, tuple_get<0>(*surface), &present_supported);

	return (err == VK_SUCCESS) && (present_supported == VK_TRUE);
}

const RenderingContextDriverVulkan::Functions& RenderingContextDriverVulkan::functions_get() const
{
	return functions;
}

#endif // VULKAN_ENABLED

#ifdef LAMBDA_VK_CALL_CONV
#undef LAMBDA_VK_CALL_CONV
#endif
#ifdef None
#undef None
#endif
#ifdef Status
#undef Status
#endif
#ifdef Bool
#undef Bool
#endif
#ifdef True
#undef True
#endif
#ifdef False
#undef False
#endif
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef KeyPress
#undef KeyPress
#endif
#ifdef KeyRelease
#undef KeyRelease
#endif
#ifdef FocusIn
#undef FocusIn
#endif
#ifdef FocusOut
#undef FocusOut
#endif
#ifdef Expose
#undef Expose
#endif
#ifdef FontChange
#undef FontChange
#endif
#ifdef Unsorted
#undef Unsorted
#endif
#ifdef Always
#undef Always
#endif
#ifdef Above
#undef Above
#endif
#ifdef Below
#undef Below
#endif

// ---------------------------------------------------------------------------
// SPIR-V Shader Container (RenderingShaderContainer)
// ---------------------------------------------------------------------------

#include <thirdparty/misc/smolv.h>

uint32_t RenderingShaderContainer::_format() const { return 0x43565053; }

uint32_t RenderingShaderContainer::_format_version() const { return FORMAT_VERSION; }

bool RenderingShaderContainer::_set_code_from_spirv(const ReflectShader& p_shader)
{
	const LocalVector<ReflectShaderStage>& p_spirv = p_shader.shader_stages;

	PackedByteArray code_bytes;
	shaders.resize(p_spirv.size());
	for (uint64_t i = 0; i < p_spirv.size(); i++) {
		RenderingShaderContainer::Shader& shader = shaders.ptrw()[i];
		if (debug_info_enabled) {
			// Store SPIR-V as is when debug info is required.
			shader.code_compressed_bytes = p_spirv[i].spirv_data();
			shader.code_compression_flags = 0;
			shader.code_decompressed_size = 0;
		}
		else {
			// Encode into smolv.
			Span<uint8_t> spirv = p_spirv[i].spirv().reinterpret<uint8_t>();
			smolv::ByteArray smolv_bytes;
			bool smolv_encoded = smolv::Encode(
				spirv.ptr(), spirv.size(), smolv_bytes, smolv::kEncodeFlagStripDebugInfo);
			ERR_FAIL_COND_V_MSG(!smolv_encoded, false, "Failed to compress SPIR-V into smolv.");

			code_bytes.resize(smolv_bytes.size());
			memcpy(code_bytes.ptrw(), smolv_bytes.data(), code_bytes.size());

			// Compress.
			uint32_t compressed_size = 0;
			shader.code_decompressed_size = code_bytes.size();
			shader.code_compressed_bytes.resize(code_bytes.size());

			bool compressed = compress_code(code_bytes.ptr(), code_bytes.size(),
				shader.code_compressed_bytes.ptrw(), &compressed_size,
				&shader.code_compression_flags);
			ERR_FAIL_COND_V_MSG(!compressed, false,
				vformat("Failed to compress native code to native for SPIR-V #%d.", i));

			shader.code_compressed_bytes.resize(compressed_size);

			// Indicate it uses smolv for compression.
			shader.code_compression_flags |= COMPRESSION_FLAG_SMOLV;
		}

		shader.shader_stage = p_spirv[i].shader_stage;
	}

	return true;
}



#ifdef None
#undef None
#endif
#ifdef Status
#undef Status
#endif
#ifdef Bool
#undef Bool
#endif
#ifdef True
#undef True
#endif
#ifdef False
#undef False
#endif
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef KeyPress
#undef KeyPress
#endif
#ifdef KeyRelease
#undef KeyRelease
#endif
#ifdef FocusIn
#undef FocusIn
#endif
#ifdef FocusOut
#undef FocusOut
#endif
#ifdef Expose
#undef Expose
#endif
#ifdef FontChange
#undef FontChange
#endif
#ifdef Unsorted
#undef Unsorted
#endif
#ifdef Always
#undef Always
#endif
#ifdef Above
#undef Above
#endif
#ifdef Below
#undef Below
#endif

// ---------------------------------------------------------------------------
// Vulkan Extension Hooks (VulkanHooks)
// ---------------------------------------------------------------------------

// VulkanHooks::reset() is now inline in servers/xr_camera_physics_servers.hh.

#ifdef None
#undef None
#endif
#ifdef Status
#undef Status
#endif
#ifdef Bool
#undef Bool
#endif
#ifdef True
#undef True
#endif
#ifdef False
#undef False
#endif
#ifdef CursorShape
#undef CursorShape
#endif
#ifdef KeyPress
#undef KeyPress
#endif
#ifdef KeyRelease
#undef KeyRelease
#endif
#ifdef FocusIn
#undef FocusIn
#endif
#ifdef FocusOut
#undef FocusOut
#endif
#ifdef Expose
#undef Expose
#endif
#ifdef FontChange
#undef FontChange
#endif
#ifdef Unsorted
#undef Unsorted
#endif
#ifdef Always
#undef Always
#endif
#ifdef Above
#undef Above
#endif
#ifdef Below
#undef Below
#endif
#endif // VULKAN_ENABLED

