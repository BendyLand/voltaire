/**************************************************************************/
/*  voltaire_c.h                                                          */
/**************************************************************************/
/*                         This file is part of:                          */
/*                            VOLTAIRE ENGINE                             */
/*                https://github.com/BendyLand/Voltaire                   */
/**************************************************************************/
/* Pure C99 Gameplay ABI & Primitive Toolkit for Voltaire Engine          */
/*                                                                        */
/* Any language that can compile a C-ABI shared library (.so/.dylib/.dll) */
/* — including C, C++, Odin, Zig, Rust, Nim, and C3 — can implement a     */
/* Voltaire game module by including this single header (or declaring its */
/* flat scalar symbols) and exporting:                                    */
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

#include <math.h>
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
#define VLTR_NULL_RESOURCE ((VltrResource)0)

/* Runtime function-pointer loader & event callback signatures */
typedef void (*VltrProc)(void);
typedef VltrProc (*VltrGetProcAddress)(const char* proc_name);
typedef void (*VltrDraw2DFn)(VltrNode canvas_node, void* user_data);
typedef void (*VltrKeyEventFn)(int32_t keycode, bool pressed, bool echo, void* user_data);
typedef void (*VltrMouseButtonEventFn)(int32_t button, bool pressed, float x, float y, void* user_data);
typedef void (*VltrMouseMotionEventFn)(float x, float y, float rel_x, float rel_y, void* user_data);
typedef void (*VltrTimerFn)(VltrNode timer_node, void* user_data);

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

/* Cursor / mouse capture modes (for FPS mouselook, RTS confining, or menus) */
enum VltrMouseMode {
	VLTR_MOUSE_MODE_VISIBLE = 0,
	VLTR_MOUSE_MODE_HIDDEN = 1,
	VLTR_MOUSE_MODE_CAPTURED = 2,
	VLTR_MOUSE_MODE_CONFINED = 3,
	VLTR_MOUSE_MODE_CONFINED_HIDDEN = 4
};

/* Gamepad / controller button & analog axis constants (SDL / XInput layout) */
enum VltrGamepadButton {
	VLTR_PAD_A = 0,
	VLTR_PAD_B = 1,
	VLTR_PAD_X = 2,
	VLTR_PAD_Y = 3,
	VLTR_PAD_BACK = 4,
	VLTR_PAD_GUIDE = 5,
	VLTR_PAD_START = 6,
	VLTR_PAD_LEFT_STICK = 7,
	VLTR_PAD_RIGHT_STICK = 8,
	VLTR_PAD_LEFT_SHOULDER = 9,
	VLTR_PAD_RIGHT_SHOULDER = 10,
	VLTR_PAD_DPAD_UP = 11,
	VLTR_PAD_DPAD_DOWN = 12,
	VLTR_PAD_DPAD_LEFT = 13,
	VLTR_PAD_DPAD_RIGHT = 14
};

enum VltrGamepadAxis {
	VLTR_PAD_AXIS_LEFT_X = 0,
	VLTR_PAD_AXIS_LEFT_Y = 1,
	VLTR_PAD_AXIS_RIGHT_X = 2,
	VLTR_PAD_AXIS_RIGHT_Y = 3,
	VLTR_PAD_AXIS_TRIGGER_LEFT = 4,
	VLTR_PAD_AXIS_TRIGGER_RIGHT = 5
};

/* 3D material transparency, face-culling, billboard & texture filter modes */
enum VltrTransparencyMode {
	VLTR_TRANSPARENCY_DISABLED = 0,
	VLTR_TRANSPARENCY_ALPHA = 1,
	VLTR_TRANSPARENCY_ALPHA_SCISSOR = 2,
	VLTR_TRANSPARENCY_ALPHA_HASH = 3
};

enum VltrCullMode {
	VLTR_CULL_BACK = 0,
	VLTR_CULL_FRONT = 1,
	VLTR_CULL_DISABLED = 2
};

enum VltrBillboardMode {
	VLTR_BILLBOARD_DISABLED = 0,
	VLTR_BILLBOARD_ENABLED = 1,
	VLTR_BILLBOARD_FIXED_Y = 2
};

enum VltrTonemapMode {
	VLTR_TONEMAP_LINEAR = 0,
	VLTR_TONEMAP_REINHARDT = 1,
	VLTR_TONEMAP_FILMIC = 2,
	VLTR_TONEMAP_ACES = 3,
	VLTR_TONEMAP_AGX = 4
};

/* Custom 3D mesh primitive topology */
enum VltrMeshPrimitive {
	VLTR_PRIMITIVE_POINTS = 0,
	VLTR_PRIMITIVE_LINES = 1,
	VLTR_PRIMITIVE_LINE_STRIP = 2,
	VLTR_PRIMITIVE_TRIANGLES = 3,
	VLTR_PRIMITIVE_TRIANGLE_STRIP = 4
};

/* 3D rigid/character physics axis lock bitflags */
enum VltrBodyAxisLock {
	VLTR_AXIS_LOCK_LINEAR_X = (1 << 0),
	VLTR_AXIS_LOCK_LINEAR_Y = (1 << 1),
	VLTR_AXIS_LOCK_LINEAR_Z = (1 << 2),
	VLTR_AXIS_LOCK_ANGULAR_X = (1 << 3),
	VLTR_AXIS_LOCK_ANGULAR_Y = (1 << 4),
	VLTR_AXIS_LOCK_ANGULAR_Z = (1 << 5)
};

/* Procedural audio synthesizer waveforms */
enum VltrWaveform {
	VLTR_WAVE_SINE = 0,
	VLTR_WAVE_SQUARE = 1,
	VLTR_WAVE_TRIANGLE = 2,
	VLTR_WAVE_SAWTOOTH = 3,
	VLTR_WAVE_NOISE = 4
};

/* Raycast query hit results (passed by pointer for cross-compiler C ABI safety) */
typedef struct VltrRaycastHit2D {
	VltrNode collider;
	float position[2];
	float normal[2];
	float distance;
	int32_t shape_index;
} VltrRaycastHit2D;

typedef struct VltrRaycastHit3D {
	VltrNode collider;
	float position[3];
	float normal[3];
	float distance;
	int32_t shape_index;
} VltrRaycastHit3D;

/* Keyboard keycode constants (printable ASCII keys 'A'..'Z', '0'..'9', ' ' work directly too) */
enum VltrKey {
	VLTR_KEY_NONE = 0,
	VLTR_KEY_SPACE = 0x0020,
	VLTR_KEY_MINUS = 0x002D,
	VLTR_KEY_PERIOD = 0x002E,
	VLTR_KEY_SLASH = 0x002F,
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
	VLTR_KEY_EQUAL = 0x003D,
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
	VLTR_KEY_INSERT = (1 << 22) | 0x07,
	VLTR_KEY_DELETE = (1 << 22) | 0x08,
	VLTR_KEY_PAUSE = (1 << 22) | 0x09,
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
/* 1. Core Lifecycle, Timing, Window, Cursor, Input, Gamepad & Save Storage   */
/* -------------------------------------------------------------------------- */

VLTR_API uint32_t vltr_abi_version(void);
VLTR_API VltrProc vltr_get_proc_address(const char* proc_name);
VLTR_API void vltr_log(const char* utf8_msg);
VLTR_API void vltr_log_error(const char* utf8_msg);
VLTR_API double vltr_time_seconds(void);
VLTR_API uint64_t vltr_time_usec(void);
VLTR_API void vltr_engine_set_time_scale(double scale);
VLTR_API double vltr_engine_get_time_scale(void);
VLTR_API double vltr_engine_get_fps(void);
VLTR_API bool vltr_is_editor_preview(void);
VLTR_API void vltr_quit(void);
VLTR_API void vltr_resource_release(VltrResource res);

VLTR_API VltrNode vltr_root(void);
VLTR_API void vltr_window_set_title(const char* utf8_title);
VLTR_API void vltr_window_get_size(float* r_width, float* r_height);
VLTR_API void vltr_window_set_size(int32_t width, int32_t height);
VLTR_API void vltr_window_set_fullscreen(bool fullscreen);
VLTR_API bool vltr_window_is_fullscreen(void);
VLTR_API void vltr_window_set_vsync(bool enabled);
VLTR_API void vltr_viewport_set_msaa_3d(int32_t samples);

VLTR_API bool vltr_key_down(int32_t keycode);
VLTR_API bool vltr_key_just_pressed(int32_t keycode);
VLTR_API bool vltr_key_just_released(int32_t keycode);
VLTR_API bool vltr_mouse_down(int32_t button);
VLTR_API bool vltr_mouse_just_pressed(int32_t button);
VLTR_API bool vltr_mouse_just_released(int32_t button);
VLTR_API void vltr_mouse_position(float* r_x, float* r_y);
VLTR_API void vltr_mouse_delta(float* r_dx, float* r_dy);
VLTR_API float vltr_mouse_wheel_delta(void);
VLTR_API void vltr_mouse_set_mode(int32_t mouse_mode);
VLTR_API int32_t vltr_mouse_get_mode(void);

VLTR_API bool vltr_gamepad_is_connected(int32_t device);
VLTR_API bool vltr_gamepad_button_down(int32_t device, int32_t button);
VLTR_API bool vltr_gamepad_button_just_pressed(int32_t device, int32_t button);
VLTR_API float vltr_gamepad_axis(int32_t device, int32_t axis);

VLTR_API void vltr_node_set_key_callback(VltrNode node, VltrKeyEventFn fn, void* user_data);
VLTR_API void vltr_node_set_mouse_callbacks(
	VltrNode node, VltrMouseButtonEventFn button_fn, VltrMouseMotionEventFn motion_fn, void* user_data);

/* Persistent file & save-data storage (`user://save.dat`, `res://level.txt`, or relative path) */
VLTR_API bool vltr_storage_exists(const char* path);
VLTR_API bool vltr_storage_write_text(const char* path, const char* utf8_text);
VLTR_API int32_t vltr_storage_read_text(const char* path, char* out_buf, int32_t buf_cap);
VLTR_API bool vltr_storage_write_bytes(const char* path, const uint8_t* data, int32_t byte_count);
VLTR_API int32_t vltr_storage_read_bytes(const char* path, uint8_t* out_buf, int32_t buf_cap);

/* -------------------------------------------------------------------------- */
/* 2. Scene Tree, `.vscn` Scene Loading, Timers & Generic Node Operations     */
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

/* Instantiate a `.vscn` scene created inside Voltaire Editor under `parent` (returns node count) */
VLTR_API int32_t vltr_scene_load_vscn(const char* res_or_abs_path, VltrNode parent);

/* Lightweight SceneTree Timer node */
VLTR_API VltrNode vltr_timer_create(const char* name, double wait_sec, bool one_shot,
	bool autostart, VltrTimerFn callback, void* user_data, VltrNode parent);
VLTR_API void vltr_timer_start(VltrNode timer, double wait_sec_or_neg1);
VLTR_API void vltr_timer_stop(VltrNode timer);
VLTR_API double vltr_timer_get_time_left(VltrNode timer);

/* -------------------------------------------------------------------------- */
/* 3. 2D Nodes, Vector Canvas Drawing, Procedural Textures, Camera2D, Physics */
/* -------------------------------------------------------------------------- */

VLTR_API VltrNode vltr_node2d_create(const char* name, VltrNode parent);
VLTR_API void vltr_node2d_set_position(VltrNode node, float x, float y);
VLTR_API void vltr_node2d_get_position(VltrNode node, float* r_x, float* r_y);
VLTR_API void vltr_node2d_set_global_position(VltrNode node, float x, float y);
VLTR_API void vltr_node2d_get_global_position(VltrNode node, float* r_x, float* r_y);
VLTR_API void vltr_node2d_set_rotation(VltrNode node, float radians);
VLTR_API float vltr_node2d_get_rotation(VltrNode node);
VLTR_API void vltr_node2d_set_scale(VltrNode node, float sx, float sy);
VLTR_API void vltr_node2d_get_scale(VltrNode node, float* r_sx, float* r_sy);
VLTR_API void vltr_node2d_set_modulate(VltrNode node, float r, float g, float b, float a);
VLTR_API void vltr_node2d_set_z_index(VltrNode node, int32_t z_index);
VLTR_API void vltr_node2d_set_draw_callback(VltrNode node, VltrDraw2DFn fn, void* user_data);
VLTR_API void vltr_node2d_queue_redraw(VltrNode node);

/* Immediate 2D drawing commands (call inside a VltrDraw2DFn callback) */
VLTR_API void vltr_draw_rect(VltrNode canvas, float x, float y, float w, float h,
	float r, float g, float b, float a, bool filled, float stroke_width);
VLTR_API void vltr_draw_circle(VltrNode canvas, float x, float y, float radius,
	float r, float g, float b, float a);
VLTR_API void vltr_draw_circle_ex(VltrNode canvas, float x, float y, float radius,
	float r, float g, float b, float a, bool filled, float stroke_width);
VLTR_API void vltr_draw_ellipse(VltrNode canvas, float x, float y, float rx, float ry,
	float r, float g, float b, float a, bool filled, float stroke_width);
VLTR_API void vltr_draw_arc(VltrNode canvas, float x, float y, float radius,
	float start_angle_rad, float end_angle_rad, int32_t segments,
	float r, float g, float b, float a, float width);
VLTR_API void vltr_draw_line(VltrNode canvas, float x1, float y1, float x2, float y2,
	float r, float g, float b, float a, float width);
VLTR_API void vltr_draw_polyline(VltrNode canvas, const float* points_xy, int32_t point_count,
	float r, float g, float b, float a, float width);
VLTR_API void vltr_draw_triangle(VltrNode canvas,
	float x1, float y1, float x2, float y2, float x3, float y3,
	float r, float g, float b, float a, bool filled, float stroke_width);
VLTR_API void vltr_draw_polygon(VltrNode canvas, const float* points_xy, int32_t point_count,
	float r, float g, float b, float a);
VLTR_API void vltr_draw_text(VltrNode canvas, float x, float y, const char* utf8_text,
	int32_t font_size, float r, float g, float b, float a);
VLTR_API void vltr_draw_text_outlined(VltrNode canvas, float x, float y, const char* utf8_text,
	int32_t font_size, int32_t outline_px,
	float r, float g, float b, float a, float out_r, float out_g, float out_b, float out_a);
VLTR_API void vltr_measure_text(const char* utf8_text, int32_t font_size,
	float* r_width, float* r_height);
VLTR_API void vltr_draw_texture_rect(VltrNode canvas, VltrResource texture,
	float x, float y, float w, float h, float r, float g, float b, float a);
VLTR_API void vltr_draw_texture_region(VltrNode canvas, VltrResource texture,
	float dst_x, float dst_y, float dst_w, float dst_h,
	float src_x, float src_y, float src_w, float src_h,
	float r, float g, float b, float a);
VLTR_API void vltr_draw_set_transform(
	VltrNode canvas, float offset_x, float offset_y, float rotation_rad, float scale_x, float scale_y);

/* 2D Textures (load from disk OR create/update procedurally from raw RGBA8 pixels) */
VLTR_API VltrResource vltr_texture2d_load(const char* res_or_abs_path);
VLTR_API VltrResource vltr_texture2d_create_rgba(
	int32_t width, int32_t height, const uint8_t* rgba8_pixels);
VLTR_API bool vltr_texture2d_update_rgba(
	VltrResource texture, int32_t width, int32_t height, const uint8_t* rgba8_pixels);
VLTR_API void vltr_texture2d_get_size(VltrResource texture, int32_t* r_width, int32_t* r_height);
VLTR_API bool vltr_texture2d_save_png(VltrResource texture, const char* res_or_abs_path);

/* Sprite2D & Spritesheet / Atlas helpers */
VLTR_API VltrNode vltr_sprite2d_create(const char* name, VltrResource texture, VltrNode parent);
VLTR_API void vltr_sprite2d_set_texture(VltrNode sprite, VltrResource texture);
VLTR_API void vltr_sprite2d_set_flip(VltrNode sprite, bool flip_h, bool flip_v);
VLTR_API void vltr_sprite2d_set_region(
	VltrNode sprite, bool enabled, float x, float y, float w, float h);
VLTR_API void vltr_sprite2d_set_frames(
	VltrNode sprite, int32_t hframes, int32_t vframes, int32_t frame);

/* Scrolling Camera2D */
VLTR_API VltrNode vltr_camera2d_create(const char* name, bool make_current, VltrNode parent);
VLTR_API void vltr_camera2d_set_current(VltrNode camera, bool current);
VLTR_API void vltr_camera2d_set_zoom(VltrNode camera, float zoom_x, float zoom_y);
VLTR_API void vltr_camera2d_set_limits(
	VltrNode camera, int32_t left, int32_t top, int32_t right, int32_t bottom);
VLTR_API void vltr_camera2d_set_smoothing(VltrNode camera, bool enabled, float speed);

/* 2D Physics Bodies, Forces & Spatial Raycast / Overlap Queries */
VLTR_API VltrNode vltr_body2d_create_box(const char* name, int32_t body_mode,
	float x, float y, float w, float h, VltrNode parent);
VLTR_API VltrNode vltr_body2d_create_circle(const char* name, int32_t body_mode,
	float x, float y, float radius, VltrNode parent);
VLTR_API VltrNode vltr_body2d_create_capsule(const char* name, int32_t body_mode,
	float x, float y, float radius, float height, VltrNode parent);
VLTR_API VltrNode vltr_body2d_create_polygon(const char* name, int32_t body_mode,
	float x, float y, const float* points_xy, int32_t point_count, VltrNode parent);
VLTR_API void vltr_body2d_set_velocity(VltrNode body, float vx, float vy);
VLTR_API void vltr_body2d_get_velocity(VltrNode body, float* r_vx, float* r_vy);
VLTR_API void vltr_body2d_set_angular_velocity(VltrNode body, float omega_rad);
VLTR_API float vltr_body2d_get_angular_velocity(VltrNode body);
VLTR_API bool vltr_body2d_move_and_slide(VltrNode body);
VLTR_API bool vltr_body2d_is_on_floor(VltrNode body);
VLTR_API bool vltr_body2d_is_on_wall(VltrNode body);
VLTR_API bool vltr_body2d_is_on_ceiling(VltrNode body);
VLTR_API void vltr_body2d_get_floor_normal(VltrNode body, float* r_nx, float* r_ny);
VLTR_API void vltr_body2d_set_mass(VltrNode body, float mass);
VLTR_API void vltr_body2d_set_gravity_scale(VltrNode body, float gravity_scale);
VLTR_API void vltr_body2d_set_damping(VltrNode body, float linear_damp, float angular_damp);
VLTR_API void vltr_body2d_set_physics_material(VltrNode body, float friction, float bounce);
VLTR_API void vltr_body2d_set_collision_layer_mask(VltrNode body, uint32_t layer, uint32_t mask);
VLTR_API void vltr_body2d_apply_impulse(VltrNode body, float ix, float iy);
VLTR_API void vltr_body2d_apply_force(VltrNode body, float fx, float fy);
VLTR_API void vltr_body2d_apply_torque_impulse(VltrNode body, float torque);

VLTR_API bool vltr_physics2d_raycast(float from_x, float from_y, float to_x, float to_y,
	uint32_t collision_mask, VltrNode exclude_body, VltrRaycastHit2D* r_hit);
VLTR_API int32_t vltr_physics2d_overlap_circle(float x, float y, float radius,
	uint32_t collision_mask, VltrNode exclude_body, VltrNode* out_bodies, int32_t max_results);

/* -------------------------------------------------------------------------- */
/* 4. 3D World, Meshes, Materials, Lights, Environment, Camera3D & Jolt 3D    */
/* -------------------------------------------------------------------------- */

VLTR_API VltrNode vltr_node3d_create(const char* name, VltrNode parent);
VLTR_API void vltr_node3d_set_position(VltrNode node, float x, float y, float z);
VLTR_API void vltr_node3d_get_position(VltrNode node, float* r_x, float* r_y, float* r_z);
VLTR_API void vltr_node3d_set_global_position(VltrNode node, float x, float y, float z);
VLTR_API void vltr_node3d_get_global_position(VltrNode node, float* r_x, float* r_y, float* r_z);
VLTR_API void vltr_node3d_set_rotation(VltrNode node, float rx, float ry, float rz);
VLTR_API void vltr_node3d_get_rotation(VltrNode node, float* r_rx, float* r_ry, float* r_rz);
VLTR_API void vltr_node3d_set_scale(VltrNode node, float sx, float sy, float sz);
VLTR_API void vltr_node3d_get_scale(VltrNode node, float* r_sx, float* r_sy, float* r_sz);
VLTR_API void vltr_node3d_get_basis(VltrNode node, float out_basis_9[9]);
VLTR_API void vltr_node3d_set_basis(VltrNode node, const float basis_9[9]);
VLTR_API void vltr_node3d_rotate_axis(VltrNode node, float axis_x, float axis_y, float axis_z, float angle_rad);
VLTR_API void vltr_node3d_look_at_from(VltrNode node,
	float eye_x, float eye_y, float eye_z, float target_x, float target_y, float target_z);

/* 3D Environment, Fog, Glow/Bloom, Tonemapping & SSAO */
VLTR_API VltrNode vltr_environment_create(const char* name,
	float bg_r, float bg_g, float bg_b,
	float amb_r, float amb_g, float amb_b, float amb_energy, VltrNode parent);
VLTR_API void vltr_environment_set_bg_color(VltrNode env_node, float r, float g, float b);
VLTR_API void vltr_environment_set_ambient(
	VltrNode env_node, float r, float g, float b, float energy);
VLTR_API void vltr_environment_set_fog(
	VltrNode env_node, bool enabled, float r, float g, float b, float density);
VLTR_API void vltr_environment_set_glow(
	VltrNode env_node, bool enabled, float intensity, float bloom, float hdr_threshold);
VLTR_API void vltr_environment_set_tonemap(
	VltrNode env_node, int32_t tonemap_mode, float exposure);
VLTR_API void vltr_environment_set_ssao(
	VltrNode env_node, bool enabled, float radius, float intensity);

/* Camera3D (Perspective, Orthographic, Screen-to-World Ray & World-to-Screen Projection) */
VLTR_API VltrNode vltr_camera3d_create(const char* name,
	float fov_deg, float near_z, float far_z, bool make_current, VltrNode parent);
VLTR_API void vltr_camera3d_set_current(VltrNode camera, bool current);
VLTR_API void vltr_camera3d_set_perspective(
	VltrNode camera, float fov_deg, float near_z, float far_z);
VLTR_API void vltr_camera3d_set_orthogonal(
	VltrNode camera, float size, float near_z, float far_z);
VLTR_API bool vltr_camera3d_project_ray(VltrNode camera, float screen_x, float screen_y,
	float* r_origin_x, float* r_origin_y, float* r_origin_z,
	float* r_dir_x, float* r_dir_y, float* r_dir_z);
VLTR_API bool vltr_camera3d_unproject(VltrNode camera,
	float world_x, float world_y, float world_z,
	float* r_screen_x, float* r_screen_y, bool* r_is_behind);

/* 3D Lights (Directional, Omni & Spot) */
VLTR_API VltrNode vltr_light3d_create_directional(const char* name,
	float r, float g, float b, float energy, bool shadows, VltrNode parent);
VLTR_API VltrNode vltr_light3d_create_omni(const char* name,
	float x, float y, float z, float r, float g, float b, float energy, float range, VltrNode parent);
VLTR_API VltrNode vltr_light3d_create_spot(const char* name,
	float x, float y, float z, float r, float g, float b, float energy,
	float range, float spot_angle_deg, bool shadows, VltrNode parent);
VLTR_API void vltr_light3d_set_color_energy(VltrNode light, float r, float g, float b, float energy);
VLTR_API void vltr_light3d_set_shadows(VltrNode light, bool enabled);
VLTR_API void vltr_light3d_set_range(VltrNode light, float range, float attenuation);
VLTR_API void vltr_light3d_set_spot_angle(VltrNode light, float spot_angle_deg, float spot_attenuation);

/* 3D PBR Materials (Albedo, Textures, UV Tiling, Transparency, Culling, Unshaded & Billboards) */
VLTR_API VltrResource vltr_material3d_create(
	float r, float g, float b, float roughness, float metallic,
	float em_r, float em_g, float em_b, float em_energy);
VLTR_API void vltr_material3d_set_albedo(VltrResource mat, float r, float g, float b, float a);
VLTR_API void vltr_material3d_set_roughness_metallic(
	VltrResource mat, float roughness, float metallic);
VLTR_API void vltr_material3d_set_emission(VltrResource mat, float r, float g, float b, float energy);
VLTR_API void vltr_material3d_set_texture(VltrResource mat, VltrResource texture2d, bool nearest_filter);
VLTR_API void vltr_material3d_set_normal_map(VltrResource mat, VltrResource normal_texture2d, float scale);
VLTR_API void vltr_material3d_set_emission_texture(VltrResource mat, VltrResource emission_texture2d);
VLTR_API void vltr_material3d_set_ao_texture(VltrResource mat, VltrResource ao_texture2d, float light_affect);
VLTR_API void vltr_material3d_set_uv_scale(
	VltrResource mat, float u_scale, float v_scale, float u_offset, float v_offset);
VLTR_API void vltr_material3d_set_transparency(
	VltrResource mat, int32_t transparency_mode, float scissor_threshold);
VLTR_API void vltr_material3d_set_cull_mode(VltrResource mat, int32_t cull_mode);
VLTR_API void vltr_material3d_set_unshaded(VltrResource mat, bool unshaded);
VLTR_API void vltr_material3d_set_billboard(VltrResource mat, int32_t billboard_mode);
VLTR_API void vltr_material3d_set_vertex_color(VltrResource mat, bool enable, bool unshaded);
VLTR_API void vltr_node3d_set_material(VltrNode mesh_or_body, VltrResource mat);
VLTR_API void vltr_node3d_set_cast_shadows(VltrNode mesh_or_multimesh, bool cast_shadows);

/* 3D Mesh Primitives (Box, Sphere, Capsule, Cylinder/Cone, Plane, Quad, Prism/Wedge, Torus, Text3D & Custom Mesh) */
VLTR_API VltrNode vltr_mesh3d_create_box(
	const char* name, float sx, float sy, float sz, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_mesh3d_create_sphere(
	const char* name, float radius, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_mesh3d_create_capsule(
	const char* name, float radius, float height, VltrResource mat, VltrNode parent);
/* Note: set `top_radius = 0.0f` on `vltr_mesh3d_create_cylinder` to create a Cone / Pyramid */
VLTR_API VltrNode vltr_mesh3d_create_cylinder(const char* name,
	float top_radius, float bottom_radius, float height, int32_t radial_segments,
	VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_mesh3d_create_plane(const char* name,
	float width, float depth, int32_t subdiv_w, int32_t subdiv_d, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_mesh3d_create_quad(
	const char* name, float width, float height, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_mesh3d_create_prism(const char* name,
	float left_to_right, float sx, float sy, float sz, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_mesh3d_create_torus(const char* name,
	float inner_radius, float outer_radius, int32_t rings, int32_t ring_segments,
	VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_mesh3d_create_text(const char* name, const char* utf8_text,
	int32_t font_size, float pixel_size, float depth, VltrResource mat, VltrNode parent);

/* Custom procedural 3D geometry (terrain, heightmaps, procedural levels, custom polygons/lines):
 * - `vertices_xyz`: required `vertex_count * 3` floats
 * - `normals_xyz`: optional `vertex_count * 3` floats (if NULL for TRIANGLES, flat normals are computed)
 * - `uvs_xy`: optional `vertex_count * 2` floats (may be NULL)
 * - `colors_rgba`: optional `vertex_count * 4` floats (may be NULL)
 * - `indices`: optional `index_count` int32 triangle/line indices (if NULL, vertices are emitted sequentially) */
VLTR_API VltrNode vltr_mesh3d_create_custom(const char* name, int32_t primitive_type,
	const float* vertices_xyz, const float* normals_xyz, const float* uvs_xy,
	const float* colors_rgba, int32_t vertex_count,
	const int32_t* indices, int32_t index_count,
	VltrResource mat, VltrNode parent);
VLTR_API bool vltr_mesh3d_update_custom(VltrNode custom_mesh_node, int32_t primitive_type,
	const float* vertices_xyz, const float* normals_xyz, const float* uvs_xy,
	const float* colors_rgba, int32_t vertex_count,
	const int32_t* indices, int32_t index_count);

/* Imported 3D Complex Meshes & Full DCC Models (.glb, .gltf, .fbx, .obj + .mtl, .stl, .ply):
 * - `vltr_mesh3d_load`: loads & caches a multi-surface 3D Mesh resource (with embedded PBR materials)
 * - `vltr_mesh3d_create_instance`: spawns a MeshInstance3D displaying a loaded `VltrResource` mesh
 * - `vltr_model3d_instantiate`: spawns the full hierarchical 3D scene (nodes, PBR materials/textures,
 *   Skeleton3D + Skin, blend shapes, lights, cameras, AnimationPlayer, and `-col`/`-convcol` colliders) */
VLTR_API VltrResource vltr_mesh3d_load(const char* res_or_abs_path);
VLTR_API int32_t vltr_mesh3d_get_surface_count(VltrResource mesh);
VLTR_API bool vltr_mesh3d_get_bounds(VltrResource mesh, float r_min_xyz[3], float r_max_xyz[3]);
VLTR_API VltrNode vltr_mesh3d_create_instance(
	const char* name, VltrResource mesh, VltrResource mat_override_or_zero, VltrNode parent);
VLTR_API void vltr_mesh3d_set_surface_material(
	VltrNode mesh_instance, int32_t surface_index, VltrResource mat);
VLTR_API void vltr_mesh3d_set_blend_shape(
	VltrNode mesh_or_model, const char* shape_name, float weight);

VLTR_API VltrNode vltr_model3d_instantiate(
	const char* name, const char* res_or_abs_path, VltrNode parent);
VLTR_API int32_t vltr_model3d_get_animation_count(VltrNode model_root);
VLTR_API int32_t vltr_model3d_get_animation_name(
	VltrNode model_root, int32_t index, char* out_buf, int32_t buf_cap);
VLTR_API bool vltr_model3d_play_animation(
	VltrNode model_root, const char* anim_name_or_empty, float speed_scale, bool loop);
VLTR_API void vltr_model3d_stop_animation(VltrNode model_root);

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
VLTR_API VltrNode vltr_multimesh3d_create_cylinder(const char* name, int32_t max_instances,
	float top_radius, float bottom_radius, float height, int32_t radial_segments,
	bool use_colors, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_multimesh3d_create_quad(const char* name, int32_t max_instances,
	float width, float height, bool use_colors, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_multimesh3d_create_from_mesh(const char* name, int32_t max_instances,
	VltrResource mesh, bool use_colors, VltrResource mat_override_or_zero, VltrNode parent);
VLTR_API void vltr_multimesh3d_set_visible_count(VltrNode multimesh_node, int32_t visible_count);
VLTR_API void vltr_multimesh3d_set_buffer(
	VltrNode multimesh_node, const float* buffer_data, int32_t float_count);

/* Jolt 3D Physics Bodies, Compound Shapes, Forces & Raycast / Sphere-Overlap Queries */
VLTR_API VltrNode vltr_body3d_create_box(const char* name, int32_t body_mode,
	float x, float y, float z, float sx, float sy, float sz, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_body3d_create_sphere(const char* name, int32_t body_mode,
	float x, float y, float z, float radius, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_body3d_create_capsule(const char* name, int32_t body_mode,
	float x, float y, float z, float radius, float height, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_body3d_create_cylinder(const char* name, int32_t body_mode,
	float x, float y, float z, float radius, float height, VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_body3d_create_convex(const char* name, int32_t body_mode,
	float x, float y, float z, const float* points_xyz, int32_t point_count,
	VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_body3d_create_trimesh(const char* name, int32_t body_mode,
	float x, float y, float z, const float* triangle_vertices_xyz, int32_t vertex_count,
	VltrResource mat, VltrNode parent);
VLTR_API VltrNode vltr_body3d_create_mesh_collider(const char* name, int32_t body_mode,
	float x, float y, float z, VltrResource mesh, bool convex_hull,
	VltrResource mat_override_or_zero, VltrNode parent);
VLTR_API void vltr_body3d_add_box_shape(
	VltrNode body, float local_x, float local_y, float local_z, float sx, float sy, float sz);
VLTR_API void vltr_body3d_add_sphere_shape(
	VltrNode body, float local_x, float local_y, float local_z, float radius);
VLTR_API void vltr_body3d_add_capsule_shape(
	VltrNode body, float local_x, float local_y, float local_z, float radius, float height);
VLTR_API void vltr_body3d_add_cylinder_shape(
	VltrNode body, float local_x, float local_y, float local_z, float radius, float height);

VLTR_API void vltr_body3d_set_velocity(VltrNode body, float vx, float vy, float vz);
VLTR_API void vltr_body3d_get_velocity(VltrNode body, float* r_vx, float* r_vy, float* r_vz);
VLTR_API void vltr_body3d_set_angular_velocity(VltrNode body, float wx, float wy, float wz);
VLTR_API void vltr_body3d_get_angular_velocity(VltrNode body, float* r_wx, float* r_wy, float* r_wz);
VLTR_API bool vltr_body3d_move_and_slide(VltrNode body);
VLTR_API bool vltr_body3d_is_on_floor(VltrNode body);
VLTR_API bool vltr_body3d_is_on_wall(VltrNode body);
VLTR_API bool vltr_body3d_is_on_ceiling(VltrNode body);
VLTR_API void vltr_body3d_get_floor_normal(VltrNode body, float* r_nx, float* r_ny, float* r_nz);
VLTR_API void vltr_body3d_set_mass(VltrNode body, float mass);
VLTR_API void vltr_body3d_set_gravity_scale(VltrNode body, float gravity_scale);
VLTR_API void vltr_body3d_set_damping(VltrNode body, float linear_damp, float angular_damp);
VLTR_API void vltr_body3d_set_physics_material(VltrNode body, float friction, float bounce);
VLTR_API void vltr_body3d_set_axis_lock(VltrNode body, uint32_t axis_lock_mask);
VLTR_API void vltr_body3d_set_collision_layer_mask(VltrNode body, uint32_t layer, uint32_t mask);
VLTR_API void vltr_body3d_apply_impulse(VltrNode body, float ix, float iy, float iz);
VLTR_API void vltr_body3d_apply_force(VltrNode body, float fx, float fy, float fz);
VLTR_API void vltr_body3d_apply_torque_impulse(VltrNode body, float tx, float ty, float tz);
VLTR_API void vltr_physics_flush_transforms(void);

VLTR_API bool vltr_physics3d_raycast(
	float from_x, float from_y, float from_z, float to_x, float to_y, float to_z,
	uint32_t collision_mask, VltrNode exclude_body, VltrRaycastHit3D* r_hit);
VLTR_API int32_t vltr_physics3d_overlap_sphere(
	float x, float y, float z, float radius,
	uint32_t collision_mask, VltrNode exclude_body, VltrNode* out_bodies, int32_t max_results);

/* -------------------------------------------------------------------------- */
/* 5. Audio Synthesis, WAV/OGG/MP3 Loading & 2D/3D Spatial Sound Playback     */
/* -------------------------------------------------------------------------- */

VLTR_API VltrResource vltr_audio_load(const char* res_or_abs_path, bool loop);
VLTR_API VltrResource vltr_audio_create_pcm16(
	const int16_t* samples, int32_t frame_count, int32_t sample_rate, bool stereo, bool loop);
VLTR_API VltrResource vltr_audio_create_tone(
	int32_t waveform, float start_hz, float end_hz, float duration_sec, float volume);
VLTR_API bool vltr_audio_save_wav(VltrResource stream, const char* res_or_abs_path);

VLTR_API void vltr_audio_play_one_shot(VltrResource stream, float volume_db, float pitch_scale);
VLTR_API void vltr_audio_play_tone(
	int32_t waveform, float start_hz, float end_hz, float duration_sec, float volume);
VLTR_API void vltr_audio_set_master_volume(float volume_db, bool muted);

VLTR_API VltrNode vltr_audio_player_create(
	const char* name, VltrResource stream, VltrNode parent);
VLTR_API VltrNode vltr_audio_player2d_create(
	const char* name, VltrResource stream, float max_distance, VltrNode parent);
VLTR_API VltrNode vltr_audio_player3d_create(
	const char* name, VltrResource stream, float unit_size, float max_distance, VltrNode parent);
VLTR_API void vltr_audio_player_set_stream(VltrNode player, VltrResource stream);
VLTR_API void vltr_audio_player_play(VltrNode player, float from_sec);
VLTR_API void vltr_audio_player_stop(VltrNode player);
VLTR_API bool vltr_audio_player_is_playing(VltrNode player);
VLTR_API void vltr_audio_player_set_volume_pitch(
	VltrNode player, float volume_db, float pitch_scale);

/* -------------------------------------------------------------------------- */
/* 6. Game Module Entrypoints (Exported by User Shared Library)               */
/* -------------------------------------------------------------------------- */

#if defined(VOLTAIRE_GAME_MODULE)
VLTR_GAME_EXPORT void vltr_game_init(VltrNode root, VltrGetProcAddress get_proc);
VLTR_GAME_EXPORT void vltr_game_process(double delta);
VLTR_GAME_EXPORT void vltr_game_physics_process(double delta);
VLTR_GAME_EXPORT void vltr_game_shutdown(void);
#endif

/* -------------------------------------------------------------------------- */
/* 7. Header-Only Pure C99 Vector & Scalar Math Primitives                    */
/*    (Disable by defining VLTR_NO_MATH_HELPERS before including voltaire_c.h)*/
/* -------------------------------------------------------------------------- */

#ifndef VLTR_NO_MATH_HELPERS

#define VLTR_PI 3.14159265358979323846f
#define VLTR_TAU 6.28318530717958647692f

typedef struct VltrVec2 {
	float x;
	float y;
} VltrVec2;

typedef struct VltrVec3 {
	float x;
	float y;
	float z;
} VltrVec3;

typedef struct VltrColor {
	float r;
	float g;
	float b;
	float a;
} VltrColor;

static inline float vltr_clampf(float v, float lo, float hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}
static inline float vltr_lerpf(float a, float b, float t) {
	return a + (b - a) * t;
}
static inline float vltr_deg2rad(float deg) {
	return deg * (VLTR_PI / 180.0f);
}
static inline float vltr_rad2deg(float rad) {
	return rad * (180.0f / VLTR_PI);
}
static inline float vltr_move_towardf(float cur, float target, float max_delta) {
	float d = target - cur;
	if (fabsf(d) <= max_delta) {
		return target;
	}
	return cur + (d > 0.0f ? max_delta : -max_delta);
}

static inline VltrVec2 vltr_vec2(float x, float y) {
	VltrVec2 r = { x, y };
	return r;
}
static inline VltrVec2 vltr_vec2_add(VltrVec2 a, VltrVec2 b) {
	return vltr_vec2(a.x + b.x, a.y + b.y);
}
static inline VltrVec2 vltr_vec2_sub(VltrVec2 a, VltrVec2 b) {
	return vltr_vec2(a.x - b.x, a.y - b.y);
}
static inline VltrVec2 vltr_vec2_scale(VltrVec2 v, float s) {
	return vltr_vec2(v.x * s, v.y * s);
}
static inline float vltr_vec2_dot(VltrVec2 a, VltrVec2 b) {
	return a.x * b.x + a.y * b.y;
}
static inline float vltr_vec2_len(VltrVec2 v) {
	return sqrtf(v.x * v.x + v.y * v.y);
}
static inline VltrVec2 vltr_vec2_norm(VltrVec2 v) {
	float l = vltr_vec2_len(v);
	return l > 1e-6f ? vltr_vec2(v.x / l, v.y / l) : vltr_vec2(0.0f, 0.0f);
}
static inline VltrVec2 vltr_vec2_lerp(VltrVec2 a, VltrVec2 b, float t) {
	return vltr_vec2(vltr_lerpf(a.x, b.x, t), vltr_lerpf(a.y, b.y, t));
}

static inline VltrVec3 vltr_vec3(float x, float y, float z) {
	VltrVec3 r = { x, y, z };
	return r;
}
static inline VltrVec3 vltr_vec3_add(VltrVec3 a, VltrVec3 b) {
	return vltr_vec3(a.x + b.x, a.y + b.y, a.z + b.z);
}
static inline VltrVec3 vltr_vec3_sub(VltrVec3 a, VltrVec3 b) {
	return vltr_vec3(a.x - b.x, a.y - b.y, a.z - b.z);
}
static inline VltrVec3 vltr_vec3_scale(VltrVec3 v, float s) {
	return vltr_vec3(v.x * s, v.y * s, v.z * s);
}
static inline float vltr_vec3_dot(VltrVec3 a, VltrVec3 b) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}
static inline VltrVec3 vltr_vec3_cross(VltrVec3 a, VltrVec3 b) {
	return vltr_vec3(
		a.y * b.z - a.z * b.y,
		a.z * b.x - a.x * b.z,
		a.x * b.y - a.y * b.x);
}
static inline float vltr_vec3_len(VltrVec3 v) {
	return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}
static inline float vltr_vec3_dist(VltrVec3 a, VltrVec3 b) {
	return vltr_vec3_len(vltr_vec3_sub(a, b));
}
static inline VltrVec3 vltr_vec3_norm(VltrVec3 v) {
	float l = vltr_vec3_len(v);
	return l > 1e-6f ? vltr_vec3(v.x / l, v.y / l, v.z / l) : vltr_vec3(0.0f, 0.0f, 0.0f);
}
static inline VltrVec3 vltr_vec3_lerp(VltrVec3 a, VltrVec3 b, float t) {
	return vltr_vec3(vltr_lerpf(a.x, b.x, t), vltr_lerpf(a.y, b.y, t), vltr_lerpf(a.z, b.z, t));
}

static inline VltrColor vltr_rgba(float r, float g, float b, float a) {
	VltrColor c = { r, g, b, a };
	return c;
}

#endif /* !VLTR_NO_MATH_HELPERS */

#ifdef __cplusplus
}
#endif

#endif /* VOLTAIRE_C_H */
