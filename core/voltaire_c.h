/**************************************************************************/
/*  voltaire_c.h                                                          */
/**************************************************************************/
/*                         This file is part of:                          */
/*                            VOLTAIRE ENGINE                             */
/*                https://github.com/BendyLand/Voltaire                   */
/**************************************************************************/
/* Pure C99 Gameplay ABI for Voltaire Engine                              */
/*                                                                        */
/* Any language that can compile a C-ABI shared library (.so/.dylib/.dll) */
/* — including C, C++, Odin, Zig, Rust, Nim, and C3 — can implement a     */
/* Voltaire game module by exporting:                                     */
/*                                                                        */
/*   void vltr_game_init(VltrNode root, VltrGetProcAddress get_proc);     */
/*   void vltr_game_process(double delta);              // optional       */
/*   void vltr_game_physics_process(double delta);      // optional       */
/*   void vltr_game_shutdown(void);                     // optional       */
/*                                                                        */
/* Calling engine functions from other languages:                         */
/*   1. Direct FFI symbol import (Linux -rdynamic, macOS dynamic_lookup,  */
/*      Windows voltaire.lib): declare `extern "C"` / `foreign import`    */
/*      for any `vltr_*` function below.                                  */
/*   2. Zero-link runtime loader (works everywhere, including standalone  */
/*      Windows DLLs built by Zig/Rust/Odin/C without an import .lib):    */
/*      resolve any `vltr_*` function by name via `get_proc("vltr_...")`. */
/**************************************************************************/

#ifndef VOLTAIRE_C_H
#define VOLTAIRE_C_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VLTR_ABI_VERSION 1u

#if defined(_WIN32) || defined(__CYGWIN__)
#define VLTR_GAME_EXPORT __declspec(dllexport)
#if defined(VOLTAIRE_BUILD) && !defined(VOLTAIRE_GAME_MODULE)
#define VLTR_API __declspec(dllexport)
#else
#define VLTR_API
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define VLTR_GAME_EXPORT __attribute__((visibility("default")))
#define VLTR_API __attribute__((visibility("default")))
#else
#define VLTR_GAME_EXPORT
#define VLTR_API
#endif

/* Opaque generation-checked handles (0 = null/invalid).
 * Using flat 64-bit integer handles avoids C struct-by-value ABI differences
 * across x86_64 SysV, Win64, ARM64, and WebAssembly FFI toolchains. */
typedef uint64_t VltrNode;
typedef uint64_t VltrResource;

#define VLTR_NULL_NODE ((VltrNode)0)
#define VLTR_NULL_RES ((VltrResource)0)

/* Runtime function-pointer loader & event callback signatures */
typedef void (*VltrProc)(void);
typedef VltrProc (*VltrGetProcAddress)(const char* proc_name);
typedef void (*VltrDraw2DFn)(VltrNode canvas_node, void* user_data);
typedef void (*VltrKeyEventFn)(int32_t keycode, bool pressed, bool echo, void* user_data);
typedef void (*VltrMouseButtonEventFn)(int32_t button, bool pressed, float x, float y, void* user_data);
typedef void (*VltrMouseMotionEventFn)(float x, float y, float rel_x, float rel_y, void* user_data);

/* Physics body modes (shared across 2D and 3D physics bodies) */
enum VltrBodyMode {
	VLTR_BODY_STATIC = 0,
	VLTR_BODY_ANIMATABLE = 1,
	VLTR_BODY_KINEMATIC = 1,
	VLTR_BODY_CHARACTER = 2,
	VLTR_BODY_RIGID = 3
};

/* Mouse button constants (matches Voltaire MouseButton enum) */
enum VltrMouseButton {
	VLTR_MOUSE_NONE = 0,
	VLTR_MOUSE_LEFT = 1,
	VLTR_MOUSE_RIGHT = 2,
	VLTR_MOUSE_MIDDLE = 3,
	VLTR_MOUSE_WHEEL_UP = 4,
	VLTR_MOUSE_WHEEL_DOWN = 5
};

/* Keyboard keycode constants (printable ASCII keys 'A'..'Z', '0'..'9', ' ' work directly too) */
enum VltrKey {
	VLTR_KEY_NONE = 0,
	VLTR_KEY_SPACE = 0x0020,
	VLTR_KEY_0 = 0x0030,
	VLTR_KEY_1 = 0x0031,
	VLTR_KEY_2 = 0x0032,
	VLTR_KEY_3 = 0x0033,
	VLTR_KEY_4 = 0x0034,
	VLTR_KEY_5 = 0x0035,
	VLTR_KEY_6 = 0x0036,
	VLTR_KEY_7 = 0x0037,
	VLTR_KEY_8 = 0x0038,
	VLTR_KEY_9 = 0x0039,
	VLTR_KEY_A = 0x0041,
	VLTR_KEY_B = 0x0042,
	VLTR_KEY_C = 0x0043,
	VLTR_KEY_D = 0x0044,
	VLTR_KEY_E = 0x0045,
	VLTR_KEY_F = 0x0046,
	VLTR_KEY_G = 0x0047,
	VLTR_KEY_H = 0x0048,
	VLTR_KEY_I = 0x0049,
	VLTR_KEY_J = 0x004A,
	VLTR_KEY_K = 0x004B,
	VLTR_KEY_L = 0x004C,
	VLTR_KEY_M = 0x004D,
	VLTR_KEY_N = 0x004E,
	VLTR_KEY_O = 0x004F,
	VLTR_KEY_P = 0x0050,
	VLTR_KEY_Q = 0x0051,
	VLTR_KEY_R = 0x0052,
	VLTR_KEY_S = 0x0053,
	VLTR_KEY_T = 0x0054,
	VLTR_KEY_U = 0x0055,
	VLTR_KEY_V = 0x0056,
	VLTR_KEY_W = 0x0057,
	VLTR_KEY_X = 0x0058,
	VLTR_KEY_Y = 0x0059,
	VLTR_KEY_Z = 0x005A,

	VLTR_KEY_SPECIAL = (1 << 22),
	VLTR_KEY_ESCAPE = (1 << 22) | 0x01,
	VLTR_KEY_TAB = (1 << 22) | 0x02,
	VLTR_KEY_BACKSPACE = (1 << 22) | 0x04,
	VLTR_KEY_ENTER = (1 << 22) | 0x05,
	VLTR_KEY_KP_ENTER = (1 << 22) | 0x06,
	VLTR_KEY_DELETE = (1 << 22) | 0x08,
	VLTR_KEY_HOME = (1 << 22) | 0x0D,
	VLTR_KEY_END = (1 << 22) | 0x0E,
	VLTR_KEY_LEFT = (1 << 22) | 0x0F,
	VLTR_KEY_UP = (1 << 22) | 0x10,
	VLTR_KEY_RIGHT = (1 << 22) | 0x11,
	VLTR_KEY_DOWN = (1 << 22) | 0x12,
	VLTR_KEY_PAGEUP = (1 << 22) | 0x13,
	VLTR_KEY_PAGEDOWN = (1 << 22) | 0x14,
	VLTR_KEY_SHIFT = (1 << 22) | 0x15,
	VLTR_KEY_CTRL = (1 << 22) | 0x16,
	VLTR_KEY_META = (1 << 22) | 0x17,
	VLTR_KEY_ALT = (1 << 22) | 0x18,
	VLTR_KEY_F1 = (1 << 22) | 0x1C,
	VLTR_KEY_F2 = (1 << 22) | 0x1D,
	VLTR_KEY_F3 = (1 << 22) | 0x1E,
	VLTR_KEY_F4 = (1 << 22) | 0x1F,
	VLTR_KEY_F5 = (1 << 22) | 0x20,
	VLTR_KEY_F6 = (1 << 22) | 0x21,
	VLTR_KEY_F7 = (1 << 22) | 0x22,
	VLTR_KEY_F8 = (1 << 22) | 0x23,
	VLTR_KEY_F9 = (1 << 22) | 0x24,
	VLTR_KEY_F10 = (1 << 22) | 0x25,
	VLTR_KEY_F11 = (1 << 22) | 0x26,
	VLTR_KEY_F12 = (1 << 22) | 0x27
};

/* -------------------------------------------------------------------------- */
/* 1. Core Lifecycle, Logging, Window & Input                                 */
/* -------------------------------------------------------------------------- */

VLTR_API uint32_t vltr_abi_version(void);
VLTR_API VltrProc vltr_get_proc_address(const char* proc_name);
VLTR_API void vltr_log(const char* utf8_msg);
VLTR_API void vltr_log_error(const char* utf8_msg);
VLTR_API double vltr_time_seconds(void);
VLTR_API uint64_t vltr_time_usec(void);
VLTR_API bool vltr_is_editor_preview(void);
VLTR_API void vltr_quit(void);

VLTR_API VltrNode vltr_root(void);
VLTR_API void vltr_window_set_title(const char* utf8_title);
VLTR_API void vltr_window_get_size(float* r_width, float* r_height);
VLTR_API void vltr_viewport_set_msaa_3d(int32_t samples);

VLTR_API bool vltr_key_down(int32_t keycode);
VLTR_API bool vltr_mouse_down(int32_t button);
VLTR_API void vltr_mouse_position(float* r_x, float* r_y);
VLTR_API void vltr_node_set_key_callback(VltrNode node, VltrKeyEventFn fn, void* user_data);
VLTR_API void vltr_node_set_mouse_callbacks(
	VltrNode node, VltrMouseButtonEventFn button_fn, VltrMouseMotionEventFn motion_fn, void* user_data);

/* -------------------------------------------------------------------------- */
/* 2. Scene Tree & Generic Node Operations                                    */
/* -------------------------------------------------------------------------- */

VLTR_API bool vltr_node_is_valid(VltrNode node);
VLTR_API VltrNode vltr_node_create(const char* name, VltrNode parent);
VLTR_API VltrNode vltr_node_find(VltrNode from_or_zero, const char* path);
VLTR_API VltrNode vltr_node_get_parent(VltrNode node);
VLTR_API int32_t vltr_node_get_child_count(VltrNode node);
VLTR_API VltrNode vltr_node_get_child(VltrNode node, int32_t index);
VLTR_API void vltr_node_add_child(VltrNode parent, VltrNode child);
VLTR_API void vltr_node_set_name(VltrNode node, const char* name);
VLTR_API int32_t vltr_node_get_name(VltrNode node, char* out_buf, int32_t buf_cap);
VLTR_API void vltr_node_set_visible(VltrNode node, bool visible);
VLTR_API bool vltr_node_is_visible(VltrNode node);
VLTR_API void vltr_node_destroy(VltrNode node);

/* -------------------------------------------------------------------------- */
/* 3. 2D Nodes, Immediate Canvas Drawing, Sprites & 2D Physics                */
/* -------------------------------------------------------------------------- */

VLTR_API VltrNode vltr_node2d_create(const char* name, VltrNode parent);
VLTR_API void vltr_node2d_set_position(VltrNode node, float x, float y);
VLTR_API void vltr_node2d_get_position(VltrNode node, float* r_x, float* r_y);
VLTR_API void vltr_node2d_set_global_position(VltrNode node, float x, float y);
VLTR_API void vltr_node2d_get_global_position(VltrNode node, float* r_x, float* r_y);
VLTR_API void vltr_node2d_set_rotation(VltrNode node, float radians);
VLTR_API float vltr_node2d_get_rotation(VltrNode node);
VLTR_API void vltr_node2d_set_scale(VltrNode node, float sx, float sy);
VLTR_API void vltr_node2d_set_z_index(VltrNode node, int32_t z_index);
VLTR_API void vltr_node2d_set_draw_callback(VltrNode node, VltrDraw2DFn fn, void* user_data);
VLTR_API void vltr_node2d_queue_redraw(VltrNode node);

/* Immediate 2D drawing commands (call inside a VltrDraw2DFn callback) */
VLTR_API void vltr_draw_rect(VltrNode canvas, float x, float y, float w, float h,
	float r, float g, float b, float a, bool filled, float stroke_width);
VLTR_API void vltr_draw_circle(VltrNode canvas, float x, float y, float radius,
	float r, float g, float b, float a);
VLTR_API void vltr_draw_line(VltrNode canvas, float x1, float y1, float x2, float y2,
	float r, float g, float b, float a, float width);
VLTR_API void vltr_draw_text(VltrNode canvas, float x, float y, const char* utf8_text,
	int32_t font_size, float r, float g, float b, float a);
VLTR_API void vltr_draw_texture_rect(VltrNode canvas, VltrResource texture,
	float x, float y, float w, float h, float r, float g, float b, float a);

VLTR_API VltrResource vltr_texture2d_load(const char* res_or_abs_path);
VLTR_API VltrNode vltr_sprite2d_create(const char* name, VltrResource texture, VltrNode parent);

VLTR_API VltrNode vltr_body2d_create_box(const char* name, int32_t body_mode,
	float x, float y, float w, float h, VltrNode parent);
VLTR_API VltrNode vltr_body2d_create_circle(const char* name, int32_t body_mode,
	float x, float y, float radius, VltrNode parent);
VLTR_API void vltr_body2d_set_velocity(VltrNode body, float vx, float vy);
VLTR_API void vltr_body2d_get_velocity(VltrNode body, float* r_vx, float* r_vy);
VLTR_API bool vltr_body2d_move_and_slide(VltrNode body);
VLTR_API bool vltr_body2d_is_on_floor(VltrNode body);

/* -------------------------------------------------------------------------- */
/* 4. 3D World, Environment, Lights, Camera3D, PBR Materials & Jolt Physics   */
/* -------------------------------------------------------------------------- */

VLTR_API VltrNode vltr_node3d_create(const char* name, VltrNode parent);
VLTR_API void vltr_node3d_set_position(VltrNode node, float x, float y, float z);
VLTR_API void vltr_node3d_get_position(VltrNode node, float* r_x, float* r_y, float* r_z);
VLTR_API void vltr_node3d_set_global_position(VltrNode node, float x, float y, float z);
VLTR_API void vltr_node3d_get_global_position(VltrNode node, float* r_x, float* r_y, float* r_z);
VLTR_API void vltr_node3d_set_rotation(VltrNode node, float rx, float ry, float rz);
VLTR_API void vltr_node3d_get_rotation(VltrNode node, float* r_rx, float* r_ry, float* r_rz);
VLTR_API void vltr_node3d_set_scale(VltrNode node, float sx, float sy, float sz);
VLTR_API void vltr_node3d_look_at_from(VltrNode node,
	float eye_x, float eye_y, float eye_z, float target_x, float target_y, float target_z);

VLTR_API VltrNode vltr_environment_create(const char* name,
	float bg_r, float bg_g, float bg_b,
	float amb_r, float amb_g, float amb_b, float amb_energy, VltrNode parent);
VLTR_API VltrNode vltr_camera3d_create(const char* name,
	float fov_deg, float near_z, float far_z, bool make_current, VltrNode parent);
VLTR_API void vltr_camera3d_set_current(VltrNode camera, bool current);

VLTR_API VltrNode vltr_light3d_create_directional(const char* name,
	float r, float g, float b, float energy, bool shadows, VltrNode parent);
VLTR_API VltrNode vltr_light3d_create_omni(const char* name,
	float x, float y, float z, float r, float g, float b, float energy, float range, VltrNode parent);
VLTR_API void vltr_light3d_set_color_energy(VltrNode light, float r, float g, float b, float energy);

VLTR_API VltrResource vltr_material3d_create(
	float r, float g, float b, float roughness, float metallic,
	float em_r, float em_g, float em_b, float em_energy);
VLTR_API void vltr_material3d_set_albedo(VltrResource mat, float r, float g, float b, float a);
VLTR_API void vltr_material3d_set_emission(VltrResource mat, float r, float g, float b, float energy);
VLTR_API void vltr_material3d_set_vertex_color(VltrResource mat, bool enable, bool unshaded);
VLTR_API void vltr_node3d_set_material(VltrNode mesh_or_body, VltrResource mat);
VLTR_API void vltr_node3d_set_cast_shadows(VltrNode mesh_or_multimesh, bool cast_shadows);

VLTR_API VltrNode vltr_mesh3d_create_box(
	const char* name, float sx, float sy, float sz, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_mesh3d_create_sphere(
	const char* name, float radius, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_mesh3d_create_capsule(
	const char* name, float radius, float height, VltrResource mat, VltrNode parent);

/* Bulk hardware-instanced 3D MultiMesh API:
 * Buffer layout per instance is 12 floats (row-major 3x4 affine transform:
 *   basis_xx, basis_xy, basis_xz, origin_x,
 *   basis_yx, basis_yy, basis_yz, origin_y,
 *   basis_zx, basis_zy, basis_zz, origin_z)
 * followed by 4 floats (r, g, b, a) when `use_colors` is true (16 floats/instance). */
VLTR_API VltrNode vltr_multimesh3d_create_box(const char* name, int32_t max_instances,
	float sx, float sy, float sz, bool use_colors, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_multimesh3d_create_sphere(const char* name, int32_t max_instances,
	float radius, bool use_colors, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_multimesh3d_create_prism(const char* name, int32_t max_instances,
	float sx, float sy, float sz, bool use_colors, VltrResource mat, VltrNode parent);
VLTR_API void vltr_multimesh3d_set_visible_count(VltrNode multimesh_node, int32_t visible_count);
VLTR_API void vltr_multimesh3d_set_buffer(
	VltrNode multimesh_node, const float* buffer_data, int32_t float_count);

VLTR_API VltrNode vltr_body3d_create_box(const char* name, int32_t body_mode,
	float x, float y, float z, float sx, float sy, float sz, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_body3d_create_sphere(const char* name, int32_t body_mode,
	float x, float y, float z, float radius, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_body3d_create_capsule(const char* name, int32_t body_mode,
	float x, float y, float z, float radius, float height, VltrResource mat, VltrNode parent);
VLTR_API void vltr_body3d_set_velocity(VltrNode body, float vx, float vy, float vz);
VLTR_API void vltr_body3d_get_velocity(VltrNode body, float* r_vx, float* r_vy, float* r_vz);
VLTR_API bool vltr_body3d_move_and_slide(VltrNode body);
VLTR_API bool vltr_body3d_is_on_floor(VltrNode body);
VLTR_API void vltr_body3d_set_mass(VltrNode body, float mass);
VLTR_API void vltr_body3d_apply_impulse(VltrNode body, float ix, float iy, float iz);
VLTR_API void vltr_physics_flush_transforms(void);

/* -------------------------------------------------------------------------- */
/* 5. Game Module Entrypoints (Exported by User Shared Library)               */
/* -------------------------------------------------------------------------- */

#if defined(VOLTAIRE_GAME_MODULE)
VLTR_GAME_EXPORT void vltr_game_init(VltrNode root, VltrGetProcAddress get_proc);
VLTR_GAME_EXPORT void vltr_game_process(double delta);
VLTR_GAME_EXPORT void vltr_game_physics_process(double delta);
VLTR_GAME_EXPORT void vltr_game_shutdown(void);
#endif

#ifdef __cplusplus
}
#endif

#endif /* VOLTAIRE_C_H */
