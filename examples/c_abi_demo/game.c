/*
 * Voltaire Engine — Pure C11 Gameplay ABI Example (examples/c_abi_demo/game.c)
 *
 * Compiled strictly with a C compiler (gcc / clang / cl /TC) — zero C++ headers!
 * Any language targeting the C ABI (C, C++, Odin, Zig, Rust, Nim, C3) exports
 * these same 4 functions (`vltr_game_init`, `vltr_game_process`,
 * `vltr_game_physics_process`, `vltr_game_shutdown`) and calls `vltr_*`.
 */

#define VOLTAIRE_GAME_MODULE 1
#include "core/voltaire_c.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define NUM_CRATES 4
#define NUM_ORBS 4

static VltrNode g_world = VLTR_NULL_NODE;
static VltrNode g_camera = VLTR_NULL_NODE;
static VltrNode g_player = VLTR_NULL_NODE;
static VltrNode g_platform = VLTR_NULL_NODE;
static VltrNode g_hud = VLTR_NULL_NODE;
static VltrNode g_crates[NUM_CRATES];
static VltrNode g_orbs[NUM_ORBS];
static float g_orb_pos[NUM_ORBS][3];
static bool g_orb_taken[NUM_ORBS];

static VltrResource g_mat_player = VLTR_NULL_RES;

static float g_cam_yaw = 0.0f;
static float g_cam_pitch = 0.48f;
static float g_cam_dist = 9.0f;
static bool g_mouse_orbiting = false;

static float g_plat_prev_x = 0.0f;
static double g_elapsed = 0.0;
static int g_score = 0;
static int g_frames = 0;
static int g_phys_frames = 0;

static void reset_player(void)
{
	vltr_node3d_set_global_position(g_player, 0.0f, 1.5f, 4.0f);
	vltr_body3d_set_velocity(g_player, 0.0f, 0.0f, 0.0f);
}

static void on_key_event(int32_t keycode, bool pressed, bool echo, void* user_data)
{
	(void)user_data;
	if (!pressed || echo) {
		return;
	}
	if (keycode == VLTR_KEY_ESCAPE) {
		vltr_quit();
	} else if (keycode == VLTR_KEY_R) {
		reset_player();
	}
}

static void on_mouse_button(int32_t button, bool pressed, float x, float y, void* user_data)
{
	(void)x;
	(void)y;
	(void)user_data;
	if (button == VLTR_MOUSE_LEFT || button == VLTR_MOUSE_RIGHT || button == VLTR_MOUSE_MIDDLE) {
		g_mouse_orbiting = pressed;
	} else if (pressed && button == VLTR_MOUSE_WHEEL_UP) {
		g_cam_dist = fmaxf(4.5f, g_cam_dist * 0.90f);
	} else if (pressed && button == VLTR_MOUSE_WHEEL_DOWN) {
		g_cam_dist = fminf(18.0f, g_cam_dist * 1.11f);
	}
}

static void on_mouse_motion(float x, float y, float rel_x, float rel_y, void* user_data)
{
	(void)x;
	(void)y;
	(void)user_data;
	if (g_mouse_orbiting) {
		g_cam_yaw -= rel_x * 0.006f;
		g_cam_pitch = fminf(1.25f, fmaxf(0.15f, g_cam_pitch + rel_y * 0.006f));
	}
}

static void on_draw_hud(VltrNode canvas, void* user_data)
{
	(void)user_data;
	float w = 1152.0f;
	float h = 648.0f;
	vltr_window_get_size(&w, &h);

	vltr_draw_rect(canvas, 16.0f, 14.0f, 520.0f, 44.0f, 0.04f, 0.08f, 0.14f, 0.84f, true, 1.0f);
	char banner[160];
	snprintf(banner, sizeof(banner),
		"VOLTAIRE PURE C ABI (v%u)   |   ORBS: %d/%d   |   TIME: %.1fs",
		vltr_abi_version(), g_score, NUM_ORBS, g_elapsed);
	vltr_draw_text(canvas, 28.0f, 42.0f, banner, 15, 0.92f, 0.97f, 1.0f, 1.0f);

	vltr_draw_rect(canvas, 16.0f, h - 38.0f, w - 32.0f, 26.0f, 0.04f, 0.08f, 0.14f, 0.74f, true, 1.0f);
	vltr_draw_text(canvas, 28.0f, h - 20.0f,
		"WASD / Arrows: Move   SPACE: Jump   Mouse Drag / Q / E: Orbit Camera   R: Reset   ESC: Quit",
		13, 0.72f, 0.86f, 0.98f, 0.94f);
}

VLTR_GAME_EXPORT void vltr_game_init(VltrNode root, VltrGetProcAddress get_proc)
{
	g_elapsed = 0.0;
	g_score = 0;
	g_frames = 0;
	g_phys_frames = 0;
	g_cam_yaw = 0.0f;
	g_cam_pitch = 0.48f;
	g_cam_dist = 9.0f;

	/* Verify runtime proc loader (used by standalone Windows/Zig/Rust/Odin DLLs too) */
	if (get_proc) {
		typedef uint32_t (*AbiVerFn)(void);
		AbiVerFn ver_fn = (AbiVerFn)get_proc("vltr_abi_version");
		if (ver_fn && ver_fn() != VLTR_ABI_VERSION) {
			vltr_log_error("C ABI version mismatch!");
		}
	}

	vltr_window_set_title("Voltaire Pure C ABI Sandbox");

	g_world = vltr_node3d_create("CAbiWorld3D", root);
	vltr_environment_create("WorldEnvironment",
		0.07f, 0.11f, 0.18f,
		0.58f, 0.68f, 0.84f, 0.78f, g_world);

	VltrNode sun = vltr_light3d_create_directional(
		"SunLight3D", 1.0f, 0.96f, 0.88f, 1.35f, true, g_world);
	vltr_node3d_look_at_from(sun, 12.0f, 20.0f, 12.0f, 0.0f, 0.0f, -4.0f);

	VltrResource mat_floor = vltr_material3d_create(0.20f, 0.25f, 0.33f, 0.60f, 0.12f, 0.0f, 0.0f, 0.0f, 1.0f);
	VltrResource mat_plat = vltr_material3d_create(0.32f, 0.30f, 0.56f, 0.45f, 0.20f, 0.05f, 0.04f, 0.14f, 1.0f);
	VltrResource mat_crate = vltr_material3d_create(0.90f, 0.58f, 0.22f, 0.52f, 0.10f, 0.0f, 0.0f, 0.0f, 1.0f);
	VltrResource mat_orb = vltr_material3d_create(1.0f, 0.84f, 0.22f, 0.20f, 0.55f, 0.72f, 0.48f, 0.06f, 1.45f);
	g_mat_player = vltr_material3d_create(0.18f, 0.84f, 0.98f, 0.28f, 0.22f, 0.04f, 0.28f, 0.42f, 1.0f);

	/* Static arena floor + elevated deck */
	vltr_body3d_create_box("MainArenaFloor", VLTR_BODY_STATIC,
		0.0f, -0.5f, 0.0f, 14.0f, 1.0f, 14.0f, mat_floor, g_world);
	vltr_body3d_create_box("NorthGoalDeck", VLTR_BODY_STATIC,
		0.0f, 0.6f, -15.5f, 10.0f, 1.0f, 7.0f, mat_floor, g_world);

	/* Kinematic ferry bridging the arena and the elevated goal deck */
	g_platform = vltr_body3d_create_box("MovingBridge3D", VLTR_BODY_ANIMATABLE,
		0.0f, 0.15f, -9.5f, 4.6f, 0.7f, 4.2f, mat_plat, g_world);
	g_plat_prev_x = 0.0f;

	/* Dynamic Jolt 3D rigid physics crates */
	for (int i = 0; i < NUM_CRATES; i++) {
		char cname[32];
		snprintf(cname, sizeof(cname), "RigidCrate_%d", i + 1);
		float cx = -1.65f + (float)i * 1.10f;
		g_crates[i] = vltr_body3d_create_box(cname, VLTR_BODY_RIGID,
			cx, 0.75f, -1.5f, 0.95f, 0.95f, 0.95f, mat_crate, g_world);
		vltr_body3d_set_mass(g_crates[i], 0.65f);
	}

	/* Floating collectible orbs */
	const float orb_coords[NUM_ORBS][3] = {
		{ -3.5f, 1.15f,  1.5f },
		{  3.5f, 1.15f,  1.5f },
		{  0.0f, 1.45f, -9.5f },
		{  0.0f, 2.05f, -15.5f }
	};
	for (int i = 0; i < NUM_ORBS; i++) {
		char oname[32];
		snprintf(oname, sizeof(oname), "EnergyOrb_%d", i + 1);
		g_orb_pos[i][0] = orb_coords[i][0];
		g_orb_pos[i][1] = orb_coords[i][1];
		g_orb_pos[i][2] = orb_coords[i][2];
		g_orb_taken[i] = false;
		g_orbs[i] = vltr_mesh3d_create_sphere(oname, 0.30f, mat_orb, g_world);
		vltr_node3d_set_position(g_orbs[i], orb_coords[i][0], orb_coords[i][1], orb_coords[i][2]);
	}

	/* Jolt 3D character controller */
	g_player = vltr_body3d_create_capsule("PlayerCapsule3D", VLTR_BODY_CHARACTER,
		0.0f, 1.5f, 4.0f, 0.42f, 1.70f, g_mat_player, g_world);

	g_camera = vltr_camera3d_create("FollowCamera3D", 60.0f, 0.35f, 180.0f, true, g_world);
	vltr_node3d_look_at_from(g_camera, 0.0f, 5.5f, 11.5f, 0.0f, 1.0f, 2.0f);

	/* 2D HUD overlay + input callbacks */
	g_hud = vltr_node2d_create("HudOverlay2D", root);
	vltr_node2d_set_z_index(g_hud, 20);
	vltr_node2d_set_draw_callback(g_hud, &on_draw_hud, NULL);
	vltr_node_set_key_callback(g_hud, &on_key_event, NULL);
	vltr_node_set_mouse_callbacks(g_hud, &on_mouse_button, &on_mouse_motion, NULL);
}

VLTR_GAME_EXPORT void vltr_game_process(double delta)
{
	g_frames++;
	float dt = (float)(delta > 0.05 ? 0.05 : (delta < 0.0 ? 0.0 : delta));
	g_elapsed += dt;

	if (vltr_key_down(VLTR_KEY_Q)) {
		g_cam_yaw += 1.6f * dt;
	}
	if (vltr_key_down(VLTR_KEY_E)) {
		g_cam_yaw -= 1.6f * dt;
	}

	/* Bob uncollected orbs */
	for (int i = 0; i < NUM_ORBS; i++) {
		if (!g_orb_taken[i]) {
			float bob = 0.14f * sinf((float)g_elapsed * 2.8f + (float)i * 1.1f);
			vltr_node3d_set_position(
				g_orbs[i], g_orb_pos[i][0], g_orb_pos[i][1] + bob, g_orb_pos[i][2]);
		}
	}

	/* Orbit follow camera around player */
	float px = 0.0f, py = 0.0f, pz = 0.0f;
	vltr_node3d_get_global_position(g_player, &px, &py, &pz);
	float cp = cosf(g_cam_pitch);
	float sp = sinf(g_cam_pitch);
	float eye_x = px + sinf(g_cam_yaw) * cp * g_cam_dist;
	float eye_y = py + sp * g_cam_dist;
	float eye_z = pz + cosf(g_cam_yaw) * cp * g_cam_dist;
	vltr_node3d_look_at_from(g_camera, eye_x, eye_y, eye_z, px, py + 0.6f, pz);

	vltr_node2d_queue_redraw(g_hud);
}

VLTR_GAME_EXPORT void vltr_game_physics_process(double delta)
{
	g_phys_frames++;
	float dt = (float)(delta > 0.05 ? 0.05 : (delta < 0.001 ? 0.001 : delta));

	/* Oscillate kinematic bridge & carry player when standing on it */
	float next_x = sinf((float)g_elapsed * 1.35f) * 2.4f;
	float plat_dx = next_x - g_plat_prev_x;
	vltr_node3d_set_global_position(g_platform, next_x, 0.15f, -9.5f);
	vltr_physics_flush_transforms();

	float px = 0.0f, py = 0.0f, pz = 0.0f;
	vltr_node3d_get_global_position(g_player, &px, &py, &pz);
	bool on_floor = vltr_body3d_is_on_floor(g_player);
	if (on_floor && fabsf(px - g_plat_prev_x) <= 2.6f && fabsf(pz - (-9.5f)) <= 2.4f && py > 0.5f) {
		px += plat_dx;
		vltr_node3d_set_global_position(g_player, px, py, pz);
	}
	g_plat_prev_x = next_x;

	/* Character movement relative to camera yaw */
	float in_x = 0.0f;
	float in_z = 0.0f;
	if (vltr_key_down(VLTR_KEY_A) || vltr_key_down(VLTR_KEY_LEFT))  in_x -= 1.0f;
	if (vltr_key_down(VLTR_KEY_D) || vltr_key_down(VLTR_KEY_RIGHT)) in_x += 1.0f;
	if (vltr_key_down(VLTR_KEY_W) || vltr_key_down(VLTR_KEY_UP))    in_z -= 1.0f;
	if (vltr_key_down(VLTR_KEY_S) || vltr_key_down(VLTR_KEY_DOWN))  in_z += 1.0f;
	float len = sqrtf(in_x * in_x + in_z * in_z);
	if (len > 1.0f) {
		in_x /= len;
		in_z /= len;
	}

	float cy = cosf(g_cam_yaw);
	float sy = sinf(g_cam_yaw);
	float wish_x = (in_x * cy + in_z * sy) * 7.8f;
	float wish_z = (-in_x * sy + in_z * cy) * 7.8f;

	float vx = 0.0f, vy = 0.0f, vz = 0.0f;
	vltr_body3d_get_velocity(g_player, &vx, &vy, &vz);
	float accel = (on_floor ? 40.0f : 16.0f) * dt;
	float dvx = wish_x - vx;
	float dvz = wish_z - vz;
	float dlen = sqrtf(dvx * dvx + dvz * dvz);
	if (dlen <= accel || dlen < 1e-5f) {
		vx = wish_x;
		vz = wish_z;
	} else {
		vx += (dvx / dlen) * accel;
		vz += (dvz / dlen) * accel;
	}

	if (!on_floor) {
		vy -= 25.0f * dt;
	} else if (vltr_key_down(VLTR_KEY_SPACE)) {
		vy = 9.4f;
	} else if (vy < 0.0f) {
		vy = -0.5f;
	}

	vltr_body3d_set_velocity(g_player, vx, vy, vz);
	vltr_body3d_move_and_slide(g_player);

	vltr_node3d_get_global_position(g_player, &px, &py, &pz);
	if (py < -6.0f) {
		reset_player();
		return;
	}

	/* Push rigid crates on contact */
	for (int i = 0; i < NUM_CRATES; i++) {
		float cx = 0.0f, cy_p = 0.0f, cz = 0.0f;
		vltr_node3d_get_global_position(g_crates[i], &cx, &cy_p, &cz);
		float dx = cx - px;
		float dy = cy_p - py;
		float dz = cz - pz;
		float dist = sqrtf(dx * dx + dy * dy + dz * dz);
		if (dist > 0.01f && dist < 1.35f) {
			vltr_body3d_apply_impulse(g_crates[i], (dx / dist) * 35.0f * dt, 8.0f * dt, (dz / dist) * 35.0f * dt);
		}
	}

	/* Collect orbs */
	for (int i = 0; i < NUM_ORBS; i++) {
		if (!g_orb_taken[i]) {
			float dx = g_orb_pos[i][0] - px;
			float dy = g_orb_pos[i][1] - py;
			float dz = g_orb_pos[i][2] - pz;
			if (dx * dx + dy * dy + dz * dz < 1.5f) {
				g_orb_taken[i] = true;
				g_score++;
				vltr_node_set_visible(g_orbs[i], false);
			}
		}
	}
}

VLTR_GAME_EXPORT void vltr_game_shutdown(void)
{
	const char* rep = getenv("VLTR_C_ABI_REPORT");
	if (rep && rep[0] != '\0') {
		FILE* f = fopen(rep, "w");
		if (f) {
			fprintf(f, "abi_version=%u\nframes=%d\nphys_frames=%d\n",
				vltr_abi_version(), g_frames, g_phys_frames);
			fclose(f);
		}
	}
}
