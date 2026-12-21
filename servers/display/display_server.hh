/**************************************************************************/
/*  display_server.hh                                                     */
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

// Always include servers/display/display_server.hh; do not use #pragma once here because WANT_OPENXR_PLATFORM_INC re-enters this file.
#ifndef SERVERS_DISPLAY_SERVER_H
#define SERVERS_DISPLAY_SERVER_H

#include "servers/display/display_enums.hh"
#include "servers/rendering/rendering_enums.hh"
#include "servers/audio_server.hh"
#include "servers/text_server.hh"
#include "servers/resources_data.hh"
#include "servers/resources_visual.hh"
#include "servers/rendering/rendering_server_types.hh"
#include "servers/display/display_window_server.hh"
#include "servers/xr_camera_servers.hh"
#include "servers/rendering/rendering_storage_types.hh"
#include "servers/physics_2d.hh"
#include "servers/physics_3d.hh"
#include "servers/navigation_servers.hh"
#include "servers/rendering/rendering_scene_cull.hh"
#include "servers/rendering/rendering_shader_canvas.hh"
#include "servers/rendering/rendering_rd_storage.hh"
#include "servers/rendering/rendering_rd_scene.hh"
#include "servers/rendering/rendering_forward_rd.hh"

void register_server_types();
void unregister_server_types();

#ifdef MODULE_OPENXR_ENABLED
#define MODULE_OPENXR_HAS_PREREGISTER
#endif
#ifdef MODULE_GLSLANG_ENABLED
#define MODULE_GLSLANG_HAS_PREREGISTER
#endif

inline void initialize_freetype_module(ModuleInitializationLevel p_level) { (void)p_level; }
inline void uninitialize_freetype_module(ModuleInitializationLevel p_level) { (void)p_level; }
inline void initialize_msdfgen_module(ModuleInitializationLevel p_level) { (void)p_level; }
inline void uninitialize_msdfgen_module(ModuleInitializationLevel p_level) { (void)p_level; }

void initialize_text_server_adv_module(ModuleInitializationLevel p_level);
void uninitialize_text_server_adv_module(ModuleInitializationLevel p_level);

#endif // SERVERS_DISPLAY_SERVER_H

#ifdef WANT_OPENXR_PLATFORM_INC
#undef WANT_OPENXR_PLATFORM_INC
#ifndef OPENXR_PLATFORM_INC_EMITTED
#define OPENXR_PLATFORM_INC_EMITTED
// In various places we need to include platform definitions but we can't
// include these in our normal header files as we'll end up with issues.

// IWYU pragma: begin_keep

#ifdef VULKAN_ENABLED
#endif

#ifdef X11_ENABLED
#define Window OpenXRX11Window
#define Font OpenXRX11Font
#define Time OpenXRX11Time
#endif

#ifdef VULKAN_ENABLED
#define XR_USE_GRAPHICS_API_VULKAN
#endif // VULKAN_ENABLED

#ifdef METAL_ENABLED
#define XR_USE_GRAPHICS_API_METAL
#endif // METAL_ENABLED

#if defined(GLES3_ENABLED) && !defined(MACOS_ENABLED)
#ifdef ANDROID_ENABLED
#define XR_USE_GRAPHICS_API_OPENGL_ES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES3/gl3ext.h>
#else
#define XR_USE_GRAPHICS_API_OPENGL
#endif // ANDROID_ENABLED
#if defined(LINUXBSD_ENABLED) && defined(EGL_ENABLED)
#ifdef GLAD_ENABLED
#include <thirdparty/glad/glad/egl.h>
#else
#include <EGL/egl.h>
#endif // GLAD_ENABLED
#endif // defined(LINUXBSD_ENABLED) && defined(EGL_ENABLED)
#ifdef X11_ENABLED
#define GL_GLEXT_PROTOTYPES 1
#define GL3_PROTOTYPES 1
#include <thirdparty/glad/glad/gl.h>
#include <thirdparty/glad/glad/glx.h>
#endif // X11_ENABLED
#endif // defined(GLES3_ENABLED) && !defined(MACOS_ENABLED)

#ifdef D3D12_ENABLED
#define XR_USE_GRAPHICS_API_D3D12
#endif // D3D12_ENABLED

#ifdef X11_ENABLED
#include <X11/Xlib.h>
#endif // X11_ENABLED

#ifdef WINDOWS_ENABLED
#define COM_NO_WINDOWS_H
#include <objbase.h>
#include <unknwn.h> // codespell:ignore unknwn
#endif // WINDOWS_ENABLED

#ifdef ANDROID_ENABLED
// The jobject type from jni.h is used by openxr_platform.h on Android.
#include <jni.h>
#endif // ANDROID_ENABLED

// Include platform dependent structs.
#include <openxr/openxr_platform.h>

#ifdef X11_ENABLED
#undef Time
#undef Font
#undef Window
#ifdef CursorShape
#undef CursorShape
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
#ifdef Always
#undef Always
#endif
#endif // X11_ENABLED

// IWYU pragma: end_keep


#endif // OPENXR_PLATFORM_INC_EMITTED
#endif // WANT_OPENXR_PLATFORM_INC
