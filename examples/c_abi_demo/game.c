/*
 * Voltaire Engine — Pure C11 Gameplay ABI Example (examples/c_abi_demo/game.c)
 *
 * Compiled strictly with a C compiler (gcc / clang / cl /TC) — zero C++ headers!
 * Any language targeting the C ABI (C, C++, Odin, Zig, Rust, Nim, C3) exports
 * these same 4 functions (`vltr_game_init`, `vltr_game_process`,
 * `vltr_game_physics_process`, `vltr_game_shutdown`) and calls `vltr_*`.
 *
 * Primitives demonstrated from single-header `core/voltaire_c.h`:
 *   - Header-only C99 vector/scalar math (`VltrVec3`, `vltr_vec3_*`, `vltr_clampf`)
 *   - Procedural RGBA8 GPU textures (`vltr_texture2d_create_rgba`) & UV tiling
 *   - 3D meshes (`cylinder`, `cone`, `prism`, `torus`, `text`, `sphere`) & `SpotLight3D`
 *   - Environment ACES tonemapping & atmospheric depth fog
 *   - Jolt 3D physics (`box`, `capsule`, `cylinder`, materials, damping, `raycast`, `overlap_sphere`)
 *   - Edge-triggered input (`vltr_key_just_pressed`) & procedural waveform SFX (`vltr_audio_play_tone`)
 *   - 2D Canvas HUD (`vltr_draw_arc`, `vltr_draw_circle_ex`, `vltr_draw_text_outlined`)
 */

#define VOLTAIRE_GAME_MODULE 1
#include "core/voltaire_c.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define NUM_CRATES 3
#define NUM_BARRELS 2
#define NUM_ORBS 4

static VltrNode g_world = VLTR_NULL_NODE;
static VltrNode g_camera = VLTR_NULL_NODE;
static VltrNode g_player = VLTR_NULL_NODE;
static VltrNode g_drop_shadow = VLTR_NULL_NODE;
static VltrNode g_platform = VLTR_NULL_NODE;
static VltrNode g_goal_ring = VLTR_NULL_NODE;
static VltrNode g_goal_inner_ring = VLTR_NULL_NODE;
static VltrNode g_goal_core = VLTR_NULL_NODE;
static VltrNode g_goal_pad = VLTR_NULL_NODE;
static VltrNode g_goal_spot = VLTR_NULL_NODE;
static VltrNode g_hud = VLTR_NULL_NODE;
static VltrNode g_crates[NUM_CRATES];
static VltrNode g_barrels[NUM_BARRELS];
static VltrNode g_orbs[NUM_ORBS];
static VltrVec3 g_orb_pos[NUM_ORBS];
static bool g_orb_taken[NUM_ORBS];

static VltrResource g_mat_player = VLTR_NULL_RES;
static VltrResource g_mat_goal = VLTR_NULL_RES;
static VltrResource g_mat_portal_core = VLTR_NULL_RES;

static const VltrVec3 k_goal_portal_pos = { 0.0f, 2.35f, -17.6f };

static float g_cam_yaw = 0.0f;
static float g_cam_pitch = 0.48f;
static float g_cam_dist = 9.2f;
static VltrVec3 g_cam_pos = { 0.0f, 5.75f, 12.16f };
static VltrVec3 g_cam_look = { 0.0f, 2.10f, 4.0f };
static bool g_mouse_orbiting = false;

static float g_plat_prev_x = 0.0f;
static double g_elapsed = 0.0;
static double g_run_time = 0.0;
static double g_finish_time = 0.0;
static double g_phys_elapsed = 0.0;
static int g_score = 0;
static bool g_portal_active = false;
static bool g_goal_reached = false;
static int g_frames = 0;
static int g_phys_frames = 0;

static VltrResource create_deck_grid_texture(void)
{
	enum { SZ = 64 };
	uint8_t px[SZ * SZ * 4];
	for (int y = 0; y < SZ; y++) {
		for (int x = 0; x < SZ; x++) {
			bool border = (x == 0 || y == 0 || x == SZ - 1 || y == SZ - 1);
			bool sub = ((x % 16) == 0 || (y % 16) == 0);
			uint8_t v = border ? 235 : (sub ? 196 : 168);
			int idx = (y * SZ + x) * 4;
			px[idx + 0] = (uint8_t)(v * 0.85f);
			px[idx + 1] = (uint8_t)(v * 0.93f);
			px[idx + 2] = v;
			px[idx + 3] = 255;
		}
	}
	return vltr_texture2d_create_rgba(SZ, SZ, px);
}

static void update_portal_visuals(void)
{
	if (g_goal_reached) {
		if (g_mat_goal) {
			vltr_material3d_set_albedo(g_mat_goal, 1.0f, 0.88f, 0.34f, 1.0f);
			vltr_material3d_set_emission(g_mat_goal, 0.86f, 0.62f, 0.14f, 2.25f);
		}
		if (g_mat_portal_core) {
			vltr_material3d_set_albedo(g_mat_portal_core, 1.0f, 0.92f, 0.48f, 0.62f);
			vltr_material3d_set_emission(g_mat_portal_core, 0.95f, 0.76f, 0.22f, 2.20f);
		}
		if (g_mat_player) {
			vltr_material3d_set_albedo(g_mat_player, 1.0f, 0.90f, 0.38f, 1.0f);
			vltr_material3d_set_emission(g_mat_player, 0.62f, 0.46f, 0.10f, 1.60f);
		}
		if (g_goal_inner_ring) {
			vltr_node_set_visible(g_goal_inner_ring, true);
		}
		if (g_goal_core) {
			vltr_node_set_visible(g_goal_core, true);
		}
		if (g_goal_spot) {
			vltr_light3d_set_color_energy(g_goal_spot, 1.0f, 0.90f, 0.46f, 4.0f);
		}
	} else if (g_portal_active) {
		if (g_mat_goal) {
			vltr_material3d_set_albedo(g_mat_goal, 0.24f, 0.96f, 0.66f, 1.0f);
			vltr_material3d_set_emission(g_mat_goal, 0.14f, 0.78f, 0.46f, 1.85f);
		}
		if (g_mat_portal_core) {
			vltr_material3d_set_albedo(g_mat_portal_core, 0.26f, 1.0f, 0.76f, 0.48f);
			vltr_material3d_set_emission(g_mat_portal_core, 0.18f, 0.90f, 0.62f, 1.90f);
		}
		if (g_mat_player) {
			vltr_material3d_set_albedo(g_mat_player, 0.18f, 0.84f, 0.98f, 1.0f);
			vltr_material3d_set_emission(g_mat_player, 0.04f, 0.28f, 0.42f, 1.0f);
		}
		if (g_goal_inner_ring) {
			vltr_node_set_visible(g_goal_inner_ring, true);
		}
		if (g_goal_core) {
			vltr_node_set_visible(g_goal_core, true);
		}
		if (g_goal_spot) {
			vltr_light3d_set_color_energy(g_goal_spot, 0.34f, 1.0f, 0.74f, 3.4f);
		}
	} else {
		if (g_mat_goal) {
			vltr_material3d_set_albedo(g_mat_goal, 0.28f, 0.36f, 0.48f, 1.0f);
			vltr_material3d_set_emission(g_mat_goal, 0.03f, 0.07f, 0.13f, 0.45f);
		}
		if (g_mat_player) {
			vltr_material3d_set_albedo(g_mat_player, 0.18f, 0.84f, 0.98f, 1.0f);
			vltr_material3d_set_emission(g_mat_player, 0.04f, 0.28f, 0.42f, 1.0f);
		}
		if (g_goal_inner_ring) {
			vltr_node_set_visible(g_goal_inner_ring, false);
		}
		if (g_goal_core) {
			vltr_node_set_visible(g_goal_core, false);
		}
		if (g_goal_spot) {
			vltr_light3d_set_color_energy(g_goal_spot, 0.30f, 0.46f, 0.72f, 0.80f);
		}
	}
}

static void reset_player(void)
{
	vltr_node3d_set_global_position(g_player, 0.0f, 0.87f, 4.0f);
	vltr_body3d_set_velocity(g_player, 0.0f, 0.0f, 0.0f);
	if (g_drop_shadow) {
		vltr_node_set_visible(g_drop_shadow, false);
	}
}

static void reset_run(void)
{
	g_score = 0;
	g_run_time = 0.0;
	g_finish_time = 0.0;
	g_portal_active = false;
	g_goal_reached = false;
	for (int i = 0; i < NUM_ORBS; i++) {
		g_orb_taken[i] = false;
		if (g_orbs[i]) {
			vltr_node_set_visible(g_orbs[i], true);
			vltr_node3d_set_position(g_orbs[i], g_orb_pos[i].x, g_orb_pos[i].y, g_orb_pos[i].z);
		}
	}
	for (int i = 0; i < NUM_CRATES; i++) {
		if (g_crates[i]) {
			float cx = -1.2f + (float)i * 1.2f;
			vltr_node3d_set_global_position(g_crates[i], cx, 0.47f, -1.5f);
			vltr_node3d_set_rotation(g_crates[i], 0.0f, 0.0f, 0.0f);
			vltr_body3d_set_velocity(g_crates[i], 0.0f, 0.0f, 0.0f);
			vltr_body3d_set_angular_velocity(g_crates[i], 0.0f, 0.0f, 0.0f);
		}
	}
	for (int i = 0; i < NUM_BARRELS; i++) {
		if (g_barrels[i]) {
			float bx = (i == 0) ? -2.8f : 2.8f;
			vltr_node3d_set_global_position(g_barrels[i], bx, 0.585f, -1.5f);
			vltr_node3d_set_rotation(g_barrels[i], 0.0f, 0.0f, 0.0f);
			vltr_body3d_set_velocity(g_barrels[i], 0.0f, 0.0f, 0.0f);
			vltr_body3d_set_angular_velocity(g_barrels[i], 0.0f, 0.0f, 0.0f);
		}
	}
	update_portal_visuals();
	reset_player();
	vltr_physics_flush_transforms();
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
		if (g_goal_reached) {
			reset_run();
		} else {
			reset_player();
		}
		if (!vltr_is_editor_preview()) {
			vltr_audio_play_tone(VLTR_WAVE_TRIANGLE, 420.0f, 260.0f, 0.12f, 0.25f);
		}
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
		g_cam_dist = vltr_clampf(g_cam_dist * 0.90f, 4.5f, 18.0f);
	} else if (pressed && button == VLTR_MOUSE_WHEEL_DOWN) {
		g_cam_dist = vltr_clampf(g_cam_dist * 1.11f, 4.5f, 18.0f);
	}
}

static void on_mouse_motion(float x, float y, float rel_x, float rel_y, void* user_data)
{
	(void)x;
	(void)y;
	(void)user_data;
	if (g_mouse_orbiting) {
		g_cam_yaw -= rel_x * 0.006f;
		g_cam_pitch = vltr_clampf(g_cam_pitch + rel_y * 0.006f, 0.15f, 1.25f);
	}
}

static void on_draw_hud(VltrNode canvas, void* user_data)
{
	(void)user_data;
	float w = 1152.0f;
	float h = 648.0f;
	vltr_window_get_size(&w, &h);

	vltr_draw_rect(canvas, 16.0f, 14.0f, 676.0f, 48.0f, 0.04f, 0.08f, 0.14f, 0.86f, true, 1.0f);
	vltr_draw_rect(canvas, 16.0f, 14.0f, 676.0f, 48.0f, 0.20f, 0.72f, 0.96f, 0.55f, false, 1.5f);

	/* Circular orb completion gauge using 2D circle & arc primitives */
	const float gx = 42.0f;
	const float gy = 38.0f;
	const float pct = (float)g_score / (float)NUM_ORBS;
	vltr_draw_circle_ex(canvas, gx, gy, 13.0f, 0.18f, 0.26f, 0.38f, 0.95f, false, 3.0f);
	if (pct > 0.001f) {
		vltr_draw_arc(canvas, gx, gy, 13.0f, -VLTR_PI * 0.5f,
			-VLTR_PI * 0.5f + VLTR_TAU * pct, 24,
			g_goal_reached ? 1.0f : (pct >= 0.999f ? 0.28f : 0.22f),
			g_goal_reached ? 0.88f : (pct >= 0.999f ? 0.98f : 0.86f),
			g_goal_reached ? 0.34f : 0.66f, 1.0f, 3.2f);
	}

	const char* portal_status = g_goal_reached ? "CLEAR" : (g_portal_active ? "ACTIVE" : "LOCKED");
	double shown_time = g_goal_reached ? g_finish_time : g_run_time;
	char banner[192];
	snprintf(banner, sizeof(banner),
		"VOLTAIRE PURE C ABI (v%u)   |   ORBS: %d/%d   |   PORTAL: %s   |   TIME: %.1fs",
		vltr_abi_version(), g_score, NUM_ORBS, portal_status, shown_time);
	vltr_draw_text_outlined(canvas, 66.0f, 43.0f, banner, 15, 2,
		0.93f, 0.98f, 1.0f, 1.0f, 0.02f, 0.04f, 0.08f, 0.90f);

	if (g_goal_reached) {
		const float mw = 480.0f;
		const float mh = 136.0f;
		const float mx = (w - mw) * 0.5f;
		const float my = (h - mh) * 0.42f;
		vltr_draw_rect(canvas, mx, my, mw, mh, 0.04f, 0.10f, 0.15f, 0.92f, true, 1.0f);
		vltr_draw_rect(canvas, mx, my, mw, mh, 1.0f, 0.86f, 0.32f, 0.90f, false, 2.0f);

		const char* title = "PORTAL CLEAR — STAGE COMPLETE!";
		float tw = 0.0f, th = 0.0f;
		vltr_measure_text(title, 22, &tw, &th);
		vltr_draw_text_outlined(canvas, mx + (mw - tw) * 0.5f, my + 42.0f, title, 22, 2,
			1.0f, 0.90f, 0.36f, 1.0f, 0.04f, 0.04f, 0.02f, 0.95f);

		char stats[128];
		snprintf(stats, sizeof(stats), "Clear Time: %.2fs   |   Orbs Collected: %d/%d",
			g_finish_time, g_score, NUM_ORBS);
		vltr_measure_text(stats, 16, &tw, &th);
		vltr_draw_text_outlined(canvas, mx + (mw - tw) * 0.5f, my + 80.0f, stats, 16, 2,
			0.88f, 0.96f, 1.0f, 1.0f, 0.02f, 0.04f, 0.08f, 0.92f);

		const char* prompt = "Press R to Play Again   or   ESC to Quit";
		vltr_measure_text(prompt, 15, &tw, &th);
		vltr_draw_text_outlined(canvas, mx + (mw - tw) * 0.5f, my + 112.0f, prompt, 15, 2,
			0.36f, 1.0f, 0.72f, 1.0f, 0.02f, 0.06f, 0.04f, 0.95f);
	} else if (g_portal_active) {
		const char* win_msg = "ALL ORBS COLLECTED — ENTER THE NORTH GOAL PORTAL!";
		float tw = 0.0f, th = 0.0f;
		vltr_measure_text(win_msg, 18, &tw, &th);
		float bx = (w - (tw + 36.0f)) * 0.5f;
		vltr_draw_rect(canvas, bx, 72.0f, tw + 36.0f, 36.0f, 0.05f, 0.18f, 0.14f, 0.88f, true, 1.0f);
		vltr_draw_rect(canvas, bx, 72.0f, tw + 36.0f, 36.0f, 0.28f, 0.96f, 0.66f, 0.75f, false, 1.5f);
		vltr_draw_text_outlined(canvas, bx + 18.0f, 96.0f, win_msg, 18, 2,
			0.32f, 1.0f, 0.68f, 1.0f, 0.02f, 0.06f, 0.04f, 0.95f);
	}

	vltr_draw_rect(canvas, 16.0f, h - 38.0f, w - 32.0f, 26.0f, 0.04f, 0.08f, 0.14f, 0.76f, true, 1.0f);
	vltr_draw_text(canvas, 28.0f, h - 20.0f,
		"WASD / Arrows: Move   SPACE: Jump   Mouse Drag / Q / E: Orbit Camera   R: Reset   ESC: Quit",
		13, 0.74f, 0.88f, 0.98f, 0.95f);
}

VLTR_GAME_EXPORT void vltr_game_init(VltrNode root, VltrGetProcAddress get_proc)
{
	g_elapsed = 0.0;
	g_run_time = 0.0;
	g_finish_time = 0.0;
	g_phys_elapsed = 0.0;
	g_score = 0;
	g_portal_active = false;
	g_goal_reached = false;
	g_frames = 0;
	g_phys_frames = 0;
	g_cam_yaw = 0.0f;
	g_cam_pitch = 0.48f;
	g_cam_dist = 9.2f;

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
	VltrNode env = vltr_environment_create("WorldEnvironment",
		0.06f, 0.10f, 0.17f,
		0.50f, 0.60f, 0.78f, 0.64f, g_world);
	vltr_environment_set_tonemap(env, VLTR_TONEMAP_ACES, 1.0f);
	vltr_environment_set_fog(env, true, 0.07f, 0.11f, 0.19f, 0.0045f);

	VltrNode sun = vltr_light3d_create_directional(
		"SunLight3D", 1.0f, 0.96f, 0.88f, 1.42f, true, g_world);
	vltr_node3d_look_at_from(sun, 12.0f, 20.0f, 12.0f, 0.0f, 0.0f, -4.0f);

	/* Procedural RGBA8 deck texture + PBR materials */
	VltrResource deck_tex = create_deck_grid_texture();
	VltrResource mat_floor = vltr_material3d_create(0.24f, 0.30f, 0.40f, 0.58f, 0.14f, 0.0f, 0.0f, 0.0f, 1.0f);
	vltr_material3d_set_texture(mat_floor, deck_tex, false);
	vltr_material3d_set_uv_scale(mat_floor, 7.0f, 7.0f, 0.0f, 0.0f);

	VltrResource mat_plat = vltr_material3d_create(0.32f, 0.30f, 0.58f, 0.42f, 0.22f, 0.05f, 0.04f, 0.14f, 1.0f);
	VltrResource mat_ramp = vltr_material3d_create(0.26f, 0.46f, 0.62f, 0.46f, 0.18f, 0.0f, 0.0f, 0.0f, 1.0f);
	VltrResource mat_pillar = vltr_material3d_create(0.84f, 0.90f, 0.96f, 0.32f, 0.38f, 0.0f, 0.0f, 0.0f, 1.0f);
	g_mat_goal = vltr_material3d_create(0.28f, 0.36f, 0.48f, 0.26f, 0.35f, 0.03f, 0.07f, 0.13f, 0.45f);
	g_mat_portal_core = vltr_material3d_create(0.26f, 1.0f, 0.76f, 0.15f, 0.10f, 0.18f, 0.90f, 0.62f, 1.90f);
	vltr_material3d_set_albedo(g_mat_portal_core, 0.26f, 1.0f, 0.76f, 0.48f);
	vltr_material3d_set_transparency(g_mat_portal_core, VLTR_TRANSPARENCY_ALPHA, 0.5f);
	vltr_material3d_set_cull_mode(g_mat_portal_core, VLTR_CULL_DISABLED);
	vltr_material3d_set_unshaded(g_mat_portal_core, true);

	VltrResource mat_crate = vltr_material3d_create(0.90f, 0.58f, 0.22f, 0.52f, 0.10f, 0.0f, 0.0f, 0.0f, 1.0f);
	VltrResource mat_barrel = vltr_material3d_create(0.30f, 0.76f, 0.92f, 0.38f, 0.30f, 0.0f, 0.0f, 0.0f, 1.0f);
	VltrResource mat_orb = vltr_material3d_create(1.0f, 0.84f, 0.22f, 0.20f, 0.55f, 0.72f, 0.48f, 0.06f, 1.45f);
	VltrResource mat_reticle = vltr_material3d_create(0.20f, 0.90f, 1.0f, 0.25f, 0.20f, 0.12f, 0.72f, 0.92f, 1.45f);
	vltr_material3d_set_albedo(mat_reticle, 0.20f, 0.90f, 1.0f, 0.62f);
	vltr_material3d_set_transparency(mat_reticle, VLTR_TRANSPARENCY_ALPHA, 0.5f);
	vltr_material3d_set_unshaded(mat_reticle, true);

	g_mat_player = vltr_material3d_create(0.18f, 0.84f, 0.98f, 0.28f, 0.22f, 0.04f, 0.28f, 0.42f, 1.0f);

	/* Static arena floor + elevated north goal deck */
	vltr_body3d_create_box("MainArenaFloor", VLTR_BODY_STATIC,
		0.0f, -0.5f, 0.0f, 14.0f, 1.0f, 14.0f, mat_floor, g_world);
	vltr_body3d_create_box("NorthGoalDeck", VLTR_BODY_STATIC,
		0.0f, 0.6f, -15.5f, 10.0f, 1.0f, 7.0f, mat_floor, g_world);

	/* Decorative wedge prism jump-apron flanking the north edge + cylindrical beacon columns */
	VltrNode ramp = vltr_mesh3d_create_prism("BridgeApronPrism", 0.5f, 4.6f, 0.36f, 1.4f, mat_ramp, g_world);
	vltr_node3d_set_position(ramp, 0.0f, 0.18f, -6.2f);

	for (int s = -1; s <= 1; s += 2) {
		float px = (float)s * 3.8f;
		VltrNode col = vltr_mesh3d_create_cylinder(
			s < 0 ? "GoalColumnL" : "GoalColumnR", 0.32f, 0.38f, 3.2f, 24, mat_pillar, g_world);
		vltr_node3d_set_position(col, px, 2.7f, -17.6f);

		/* Tapered cone cap (`top_radius = 0.0f`) */
		VltrNode cap = vltr_mesh3d_create_cylinder(
			s < 0 ? "GoalConeCapL" : "GoalConeCapR", 0.0f, 0.50f, 0.75f, 24, g_mat_goal, g_world);
		vltr_node3d_set_position(cap, px, 4.68f, -17.6f);
	}

	/* Goal portal arch, threshold pad, inner energy vortex (unlocked at 4/4 orbs) & SpotLight3D */
	g_goal_pad = vltr_mesh3d_create_torus("GoalPortalPad", 1.08f, 1.30f, 32, 12, g_mat_goal, g_world);
	vltr_node3d_set_cast_shadows(g_goal_pad, false);
	vltr_node3d_set_position(g_goal_pad, k_goal_portal_pos.x, 1.13f, k_goal_portal_pos.z);

	g_goal_ring = vltr_mesh3d_create_torus("GoalPortalTorus", 0.98f, 1.26f, 12, 16, g_mat_goal, g_world);
	vltr_node3d_set_cast_shadows(g_goal_ring, false);
	vltr_node3d_set_position(g_goal_ring, k_goal_portal_pos.x, k_goal_portal_pos.y, k_goal_portal_pos.z);
	vltr_node3d_set_rotation(g_goal_ring, VLTR_PI * 0.5f, 0.0f, 0.0f);

	g_goal_inner_ring = vltr_mesh3d_create_torus("GoalPortalInnerRing", 0.78f, 0.92f, 6, 12, g_mat_goal, g_world);
	vltr_node3d_set_cast_shadows(g_goal_inner_ring, false);
	vltr_node3d_set_position(g_goal_inner_ring, k_goal_portal_pos.x, k_goal_portal_pos.y, k_goal_portal_pos.z);
	vltr_node3d_set_rotation(g_goal_inner_ring, VLTR_PI * 0.5f, 0.0f, 0.0f);

	g_goal_core = vltr_mesh3d_create_cylinder("GoalPortalCore", 0.86f, 0.86f, 0.05f, 32, g_mat_portal_core, g_world);
	vltr_node3d_set_cast_shadows(g_goal_core, false);
	vltr_node3d_set_position(g_goal_core, k_goal_portal_pos.x, k_goal_portal_pos.y, k_goal_portal_pos.z);
	vltr_node3d_set_rotation(g_goal_core, VLTR_PI * 0.5f, 0.0f, 0.0f);

	VltrNode banner3d = vltr_mesh3d_create_text("GoalTitle3D", "C ABI", 28, 0.022f, 0.14f, g_mat_goal, g_world);
	vltr_node3d_set_cast_shadows(banner3d, false);
	vltr_node3d_set_position(banner3d, 0.0f, 4.45f, -17.6f);

	g_goal_spot = vltr_light3d_create_spot("GoalSpotLight",
		0.0f, 6.8f, -13.2f, 0.30f, 0.46f, 0.72f, 0.80f, 16.0f, 40.0f, true, g_world);
	vltr_node3d_look_at_from(g_goal_spot, 0.0f, 6.8f, -13.2f, 0.0f, 1.8f, -17.2f);
	update_portal_visuals();

	/* Kinematic ferry bridging the arena and the elevated goal deck */
	g_platform = vltr_body3d_create_box("MovingBridge3D", VLTR_BODY_ANIMATABLE,
		0.0f, 0.15f, -9.5f, 4.6f, 0.7f, 4.2f, mat_plat, g_world);
	g_plat_prev_x = 0.0f;

	/* Dynamic Jolt 3D rigid physics crates & cylindrical barrels */
	for (int i = 0; i < NUM_CRATES; i++) {
		char cname[32];
		snprintf(cname, sizeof(cname), "RigidCrate_%d", i + 1);
		float cx = -1.2f + (float)i * 1.2f;
		g_crates[i] = vltr_body3d_create_box(cname, VLTR_BODY_RIGID,
			cx, 0.47f, -1.5f, 0.92f, 0.92f, 0.92f, mat_crate, g_world);
		vltr_body3d_set_mass(g_crates[i], 0.65f);
		vltr_body3d_set_physics_material(g_crates[i], 0.65f, 0.15f);
		vltr_body3d_set_damping(g_crates[i], 0.10f, 0.14f);
	}
	for (int i = 0; i < NUM_BARRELS; i++) {
		char bname[32];
		snprintf(bname, sizeof(bname), "RigidBarrel_%d", i + 1);
		float bx = (i == 0) ? -2.8f : 2.8f;
		g_barrels[i] = vltr_body3d_create_cylinder(bname, VLTR_BODY_RIGID,
			bx, 0.585f, -1.5f, 0.44f, 1.15f, mat_barrel, g_world);
		vltr_body3d_set_mass(g_barrels[i], 0.55f);
		vltr_body3d_set_physics_material(g_barrels[i], 0.55f, 0.25f);
		vltr_body3d_set_damping(g_barrels[i], 0.10f, 0.14f);
	}

	/* Floating collectible orbs */
	const VltrVec3 orb_coords[NUM_ORBS] = {
		{ -3.5f, 1.15f,  1.5f },
		{  3.5f, 1.15f,  1.5f },
		{  0.0f, 1.45f, -9.5f },
		{  0.0f, 2.05f, -15.5f }
	};
	for (int i = 0; i < NUM_ORBS; i++) {
		char oname[32];
		snprintf(oname, sizeof(oname), "EnergyOrb_%d", i + 1);
		g_orb_pos[i] = orb_coords[i];
		g_orb_taken[i] = false;
		g_orbs[i] = vltr_mesh3d_create_sphere(oname, 0.30f, mat_orb, g_world);
		vltr_node3d_set_position(g_orbs[i], orb_coords[i].x, orb_coords[i].y, orb_coords[i].z);
	}

	/* Jolt 3D character controller + airborne raycast jump-landing ring */
	g_player = vltr_body3d_create_capsule("PlayerCapsule3D", VLTR_BODY_CHARACTER,
		0.0f, 0.87f, 4.0f, 0.42f, 1.70f, g_mat_player, g_world);

	g_drop_shadow = vltr_mesh3d_create_torus("PlayerLandingRing", 0.34f, 0.44f, 24, 10, mat_reticle, g_world);
	vltr_node3d_set_cast_shadows(g_drop_shadow, false);
	vltr_node_set_visible(g_drop_shadow, false);

	float init_cp = cosf(g_cam_pitch);
	float init_sp = sinf(g_cam_pitch);
	g_cam_pos = vltr_vec3(
		sinf(g_cam_yaw) * init_cp * g_cam_dist,
		1.5f + init_sp * g_cam_dist,
		4.0f + cosf(g_cam_yaw) * init_cp * g_cam_dist);
	g_cam_look = vltr_vec3(0.0f, 2.1f, 4.0f);
	g_camera = vltr_camera3d_create("FollowCamera3D", 60.0f, 0.35f, 180.0f, true, g_world);
	vltr_node3d_look_at_from(
		g_camera, g_cam_pos.x, g_cam_pos.y, g_cam_pos.z, g_cam_look.x, g_cam_look.y, g_cam_look.z);

	/* 2D HUD overlay + input callbacks */
	g_hud = vltr_node2d_create("HudOverlay2D", root);
	vltr_node2d_set_z_index(g_hud, 20);
	vltr_node2d_set_draw_callback(g_hud, &on_draw_hud, NULL);
	vltr_node_set_key_callback(g_hud, &on_key_event, NULL);
	vltr_node_set_mouse_callbacks(g_hud, &on_mouse_button, &on_mouse_motion, NULL);
	vltr_physics_flush_transforms();
}

VLTR_GAME_EXPORT void vltr_game_process(double delta)
{
	g_frames++;
	float dt = vltr_clampf((float)delta, 0.0f, 0.05f);
	g_elapsed += dt;
	if (!vltr_is_editor_preview() && !g_goal_reached) {
		g_run_time += dt;
	}

	if (vltr_key_down(VLTR_KEY_Q)) {
		g_cam_yaw += 1.6f * dt;
	}
	if (vltr_key_down(VLTR_KEY_E)) {
		g_cam_yaw -= 1.6f * dt;
	}

	/* Bob uncollected orbs & animate the goal portal archway */
	for (int i = 0; i < NUM_ORBS; i++) {
		if (!g_orb_taken[i]) {
			float bob = 0.14f * sinf((float)g_elapsed * 2.8f + (float)i * 1.1f);
			vltr_node3d_set_position(
				g_orbs[i], g_orb_pos[i].x, g_orb_pos[i].y + bob, g_orb_pos[i].z);
		}
	}
	if (g_goal_ring) {
		float ring_speed = g_goal_reached ? 2.80f : (g_portal_active ? 1.85f : 0.35f);
		vltr_node3d_set_rotation(g_goal_ring, VLTR_PI * 0.5f, 0.0f, 0.0f);
		vltr_node3d_rotate_axis(g_goal_ring, 0.0f, 0.0f, 1.0f, (float)g_elapsed * ring_speed);
	}
	if (g_portal_active) {
		float pulse = 0.5f + 0.5f * sinf((float)g_elapsed * 4.2f);
		if (g_goal_inner_ring) {
			float inner_speed = g_goal_reached ? -3.60f : -2.40f;
			vltr_node3d_set_rotation(g_goal_inner_ring, VLTR_PI * 0.5f, 0.0f, 0.0f);
			vltr_node3d_rotate_axis(g_goal_inner_ring, 0.0f, 0.0f, 1.0f, (float)g_elapsed * inner_speed);
		}
		if (g_goal_core) {
			float s = 0.94f + 0.08f * pulse;
			vltr_node3d_set_scale(g_goal_core, s, 1.0f, s);
		}
		if (g_mat_portal_core) {
			if (g_goal_reached) {
				vltr_material3d_set_albedo(g_mat_portal_core, 1.0f, 0.92f, 0.48f, 0.54f + 0.18f * pulse);
			} else {
				vltr_material3d_set_albedo(g_mat_portal_core, 0.26f, 1.0f, 0.76f, 0.38f + 0.22f * pulse);
			}
		}
		if (g_mat_goal) {
			if (g_goal_reached) {
				vltr_material3d_set_emission(g_mat_goal, 0.86f, 0.62f, 0.14f, 1.95f + 0.55f * pulse);
			} else {
				vltr_material3d_set_emission(g_mat_goal, 0.14f, 0.78f, 0.46f, 1.55f + 0.55f * pulse);
			}
		}
	}

	/* Smoothly damped 3rd-person orbit camera around the player */
	VltrVec3 p = vltr_vec3(0.0f, 0.0f, 0.0f);
	vltr_node3d_get_global_position(g_player, &p.x, &p.y, &p.z);

	float cp = cosf(g_cam_pitch);
	float sp = sinf(g_cam_pitch);
	VltrVec3 desired_eye = vltr_vec3(
		p.x + sinf(g_cam_yaw) * cp * g_cam_dist,
		p.y + sp * g_cam_dist,
		p.z + cosf(g_cam_yaw) * cp * g_cam_dist);
	VltrVec3 desired_look = vltr_vec3(p.x, p.y + 0.6f, p.z);
	float cam_t = (dt > 0.0f) ? (1.0f - expf(-12.0f * dt)) : 1.0f;
	g_cam_pos = vltr_vec3_lerp(g_cam_pos, desired_eye, cam_t);
	g_cam_look = vltr_vec3_lerp(g_cam_look, desired_look, cam_t);
	vltr_node3d_look_at_from(
		g_camera, g_cam_pos.x, g_cam_pos.y, g_cam_pos.z, g_cam_look.x, g_cam_look.y, g_cam_look.z);

	vltr_node2d_queue_redraw(g_hud);
}

VLTR_GAME_EXPORT void vltr_game_physics_process(double delta)
{
	if (vltr_is_editor_preview()) {
		return;
	}
	g_phys_frames++;
	float dt = vltr_clampf((float)delta, 0.001f, 0.05f);
	g_phys_elapsed += (double)dt;

	/* Oscillate kinematic bridge on dedicated physics clock & carry player when standing on it */
	float next_x = sinf((float)g_phys_elapsed * 1.35f) * 2.4f;
	float plat_dx = next_x - g_plat_prev_x;
	vltr_node3d_set_global_position(g_platform, next_x, 0.15f, -9.5f);
	vltr_physics_flush_transforms();

	VltrVec3 p = vltr_vec3(0.0f, 0.0f, 0.0f);
	vltr_node3d_get_global_position(g_player, &p.x, &p.y, &p.z);
	bool on_floor = vltr_body3d_is_on_floor(g_player);
	if (on_floor && fabsf(p.x - g_plat_prev_x) <= 2.6f && fabsf(p.z - (-9.5f)) <= 2.4f && p.y > 0.5f) {
		p.x += plat_dx;
		vltr_node3d_set_global_position(g_player, p.x, p.y, p.z);
	}
	g_plat_prev_x = next_x;

	if (g_goal_reached) {
		VltrVec3 v = vltr_vec3(0.0f, 0.0f, 0.0f);
		vltr_body3d_get_velocity(g_player, &v.x, &v.y, &v.z);
		v.x = vltr_move_towardf(v.x, 0.0f, 45.0f * dt);
		v.z = vltr_move_towardf(v.z, 0.0f, 45.0f * dt);
		v.y = on_floor ? -0.5f : (v.y - 25.0f * dt);
		vltr_body3d_set_velocity(g_player, v.x, v.y, v.z);
		vltr_body3d_move_and_slide(g_player);
		if (g_drop_shadow) {
			vltr_node_set_visible(g_drop_shadow, false);
		}
		return;
	}

	/* Character movement relative to camera yaw using VltrVec2/VltrVec3 math helpers */
	VltrVec2 in_v = vltr_vec2(0.0f, 0.0f);
	if (vltr_key_down(VLTR_KEY_A) || vltr_key_down(VLTR_KEY_LEFT))  in_v.x -= 1.0f;
	if (vltr_key_down(VLTR_KEY_D) || vltr_key_down(VLTR_KEY_RIGHT)) in_v.x += 1.0f;
	if (vltr_key_down(VLTR_KEY_W) || vltr_key_down(VLTR_KEY_UP))    in_v.y -= 1.0f;
	if (vltr_key_down(VLTR_KEY_S) || vltr_key_down(VLTR_KEY_DOWN))  in_v.y += 1.0f;
	if (vltr_vec2_len(in_v) > 1.0f) {
		in_v = vltr_vec2_norm(in_v);
	}

	float cy = cosf(g_cam_yaw);
	float sy = sinf(g_cam_yaw);
	float wish_x = (in_v.x * cy + in_v.y * sy) * 7.8f;
	float wish_z = (-in_v.x * sy + in_v.y * cy) * 7.8f;

	VltrVec3 vel = vltr_vec3(0.0f, 0.0f, 0.0f);
	vltr_body3d_get_velocity(g_player, &vel.x, &vel.y, &vel.z);
	float accel = (on_floor ? 40.0f : 16.0f) * dt;
	VltrVec2 hvel = vltr_vec2(
		vltr_move_towardf(vel.x, wish_x, accel),
		vltr_move_towardf(vel.z, wish_z, accel));
	vel.x = hvel.x;
	vel.z = hvel.y;

	if (!on_floor) {
		vel.y -= 25.0f * dt;
	} else if (vltr_key_just_pressed(VLTR_KEY_SPACE) || vltr_key_down(VLTR_KEY_SPACE)) {
		vel.y = 9.4f;
		vltr_audio_play_tone(VLTR_WAVE_SQUARE, 240.0f, 540.0f, 0.12f, 0.22f);
	} else if (vel.y < 0.0f) {
		vel.y = -0.5f;
	}

	vltr_body3d_set_velocity(g_player, vel.x, vel.y, vel.z);
	vltr_body3d_move_and_slide(g_player);

	vltr_node3d_get_global_position(g_player, &p.x, &p.y, &p.z);
	if (p.y < -6.0f) {
		vltr_audio_play_tone(VLTR_WAVE_SAWTOOTH, 280.0f, 110.0f, 0.20f, 0.26f);
		reset_player();
		return;
	}

	/* Downward Jolt 3D raycast to project an airborne jump-landing ring (hidden when grounded so real sun shadows stay crisp) */
	if (g_drop_shadow) {
		VltrRaycastHit3D hit;
		bool grounded_now = vltr_body3d_is_on_floor(g_player);
		if (!grounded_now &&
			vltr_physics3d_raycast(p.x, p.y, p.z, p.x, p.y - 12.0f, p.z, 0xFFFFFFFFu, g_player, &hit) &&
			hit.distance >= 1.12f) {
			float s = vltr_clampf(1.0f - (hit.distance - 0.85f) * 0.08f, 0.40f, 1.0f);
			vltr_node_set_visible(g_drop_shadow, true);
			vltr_node3d_set_global_position(
				g_drop_shadow, hit.position[0], hit.position[1] + 0.04f, hit.position[2]);
			vltr_node3d_set_scale(g_drop_shadow, s, 0.35f, s);
		} else {
			vltr_node_set_visible(g_drop_shadow, false);
		}
	}

	/* Push nearby Jolt 3D rigid bodies only on actual capsule-to-surface contact (player radius = 0.42m) */
	VltrNode nearby[12];
	int32_t near_n = vltr_physics3d_overlap_sphere(
		p.x, p.y - 0.25f, p.z, 0.48f, 0xFFFFFFFFu, g_player, nearby, 12);
	VltrVec2 push_intent = vltr_vec2(wish_x + vel.x * 0.5f, wish_z + vel.z * 0.5f);
	for (int32_t k = 0; k < near_n; k++) {
		bool is_dynamic = false;
		for (int i = 0; i < NUM_CRATES && !is_dynamic; i++) {
			if (nearby[k] == g_crates[i]) is_dynamic = true;
		}
		for (int i = 0; i < NUM_BARRELS && !is_dynamic; i++) {
			if (nearby[k] == g_barrels[i]) is_dynamic = true;
		}
		if (is_dynamic) {
			VltrVec3 cp = vltr_vec3(0.0f, 0.0f, 0.0f);
			vltr_node3d_get_global_position(nearby[k], &cp.x, &cp.y, &cp.z);
			/* Don't kick crates out from underneath the player when standing on top of them */
			if (p.y - 0.72f >= cp.y + 0.42f) {
				continue;
			}
			VltrVec2 hdir = vltr_vec2_norm(vltr_vec2(cp.x - p.x, cp.z - p.z));
			if (vltr_vec2_dot(push_intent, hdir) > 0.15f) {
				vltr_body3d_apply_impulse(
					nearby[k], hdir.x * 22.0f * dt, 1.4f * dt, hdir.y * 22.0f * dt);
			}
		}
	}

	/* Collect orbs & ignite the end portal once all 4 orbs are gathered */
	for (int i = 0; i < NUM_ORBS; i++) {
		if (!g_orb_taken[i] && vltr_vec3_dist(g_orb_pos[i], p) < 1.25f) {
			g_orb_taken[i] = true;
			g_score++;
			vltr_node_set_visible(g_orbs[i], false);
			if (g_score == NUM_ORBS) {
				g_portal_active = true;
				update_portal_visuals();
				vltr_audio_play_tone(VLTR_WAVE_SINE, 523.25f, 1046.5f, 0.28f, 0.32f);
			} else {
				vltr_audio_play_tone(VLTR_WAVE_SINE, 580.0f + (float)g_score * 90.0f,
					880.0f + (float)g_score * 110.0f, 0.15f, 0.28f);
			}
		}
	}

	/* Trigger stage completion when the player steps into the activated end portal */
	if (g_portal_active && !g_goal_reached) {
		float dx = p.x - k_goal_portal_pos.x;
		float dz = p.z - k_goal_portal_pos.z;
		if (fabsf(dx) <= 1.25f && fabsf(dz) <= 0.85f && p.y >= 1.20f && p.y <= 4.20f) {
			g_goal_reached = true;
			g_finish_time = g_run_time;
			vltr_body3d_set_velocity(g_player, 0.0f, 0.0f, 0.0f);
			if (g_drop_shadow) {
				vltr_node_set_visible(g_drop_shadow, false);
			}
			update_portal_visuals();
			vltr_audio_play_tone(VLTR_WAVE_TRIANGLE, 523.25f, 1318.5f, 0.42f, 0.34f);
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
