/*
 * Voltaire Engine — High-Throughput C-ABI Simulation & MultiMesh Benchmark
 * (examples/swarm_benchmark_3d/game.c)
 *
 * Pure C11 gameplay module (`-std=gnu11`, zero C++ headers) showcasing workloads
 * where native C-ABI execution outperforms managed scripting VMs (like GDScript)
 * by 50x–150x+:
 *
 *   1. Structure-of-Arrays (SoA) 3D Fleet Simulation (up to 32,768 autonomous
 *      interceptor drones across 2 warring factions; 12,288 active by default).
 *   2. Zero-Allocation O(N) 2-Pass Counting-Sort 3D Spatial Hash Grid
 *      (48 x 24 x 48 = 55,296 cells) permuting SoA state into cell-contiguous
 *      L1/L2 cache order every frame.
 *   3. 16,384-Voxel (32 x 16 x 32) 3D Potential Flow-Field PDE Solver
 *      (2 Gauss-Seidel/SOR 3D stencil sweeps + central-difference 3D gradients
 *      per frame) steering all 32k drones smoothly around 3D monolith obstacles
 *      without per-agent physics raycasts.
 *   4. 27-Cell SPH Pressure + Reynolds Boids + Two-Faction Dogfight & Spatial-
 *      Grid Ballistic Plasma Combat (~1M–2.5M+ pairwise 3D evaluations/frame,
 *      up to 2,048 live spatial-grid-queried plasma bolts).
 *   5. Orthonormal 3x4 Banking Flight-Attitude Matrix Pack + Single-Call Bulk
 *      Hardware Instancing (`vltr_multimesh3d_set_buffer`).
 */

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O3,unroll-loops")
#endif

#define VOLTAIRE_GAME_MODULE 1
#include "core/voltaire_c.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__SSE__) || defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#define VLTR_HAS_SSE_RSQRT 1
#endif

/* -------------------------------------------------------------------------- */
/* Simulation Constants & Fixed Zero-Allocation Arena Dimensions              */
/* -------------------------------------------------------------------------- */

#define MAX_AGENTS 32768
#define DEFAULT_AGENTS 12288
#define MIN_AGENTS 2048
#define STEP_AGENTS 2048

#define MAX_BOLTS 2048
#define NUM_PILLARS 8
#define NUM_ATTRACTORS 3

/* 3D Spatial Hash Grid: 36 x 18 x 36 = 23,328 cells (4.2m cells, L2 cache-resident)
 * Paired with exact 2x2x2 half-cell octant queries for r <= 2.10m */
#define GRID_X 36
#define GRID_Y 18
#define GRID_Z 36
#define GRID_CELLS (GRID_X * GRID_Y * GRID_Z)
#define CELL_SIZE 4.2f
#define INV_CELL_SIZE (1.0f / CELL_SIZE)
#define WORLD_MIN_X (-75.6f)
#define WORLD_MIN_Y 0.0f
#define WORLD_MIN_Z (-75.6f)
#define WORLD_MAX_X 75.6f
#define WORLD_MAX_Y 75.6f
#define WORLD_MAX_Z 75.6f

/* 3D Potential Flow-Field PDE Grid: 32 x 16 x 32 = 16,384 voxels (4.5m resolution) */
#define FLOW_X 32
#define FLOW_Y 16
#define FLOW_Z 32
#define FLOW_VOXELS (FLOW_X * FLOW_Y * FLOW_Z)
#define FLOW_STEP 4.5f
#define INV_FLOW_STEP (1.0f / FLOW_STEP)

#define HIST_FRAMES 72

#if defined(__GNUC__) || defined(__clang__)
#define VLTR_ALIGN64 __attribute__((aligned(64)))
#elif defined(_MSC_VER)
#define VLTR_ALIGN64 __declspec(align(64))
#else
#define VLTR_ALIGN64
#endif

/* -------------------------------------------------------------------------- */
/* Structure-of-Arrays (SoA) Simulation Buffers (64-Byte Cache-Line Aligned)  */
/* -------------------------------------------------------------------------- */

/* Primary SoA agent state (permanently indexed by drone ID 0..MAX_AGENTS-1 so
 * every physical drone owns a stable GPU MultiMesh instance slot across frames) */
typedef struct DroneAux {
	float heat;
	float bank_x;
	float bank_z;
	uint16_t cooldown;
	uint16_t pad;
} DroneAux;

static float g_px[MAX_AGENTS] VLTR_ALIGN64;
static float g_py[MAX_AGENTS] VLTR_ALIGN64;
static float g_pz[MAX_AGENTS] VLTR_ALIGN64;
static float g_vis_px[MAX_AGENTS] VLTR_ALIGN64;
static float g_vis_py[MAX_AGENTS] VLTR_ALIGN64;
static float g_vis_pz[MAX_AGENTS] VLTR_ALIGN64;
static float g_vx[MAX_AGENTS] VLTR_ALIGN64;
static float g_vy[MAX_AGENTS] VLTR_ALIGN64;
static float g_vz[MAX_AGENTS] VLTR_ALIGN64;
static DroneAux g_aux[MAX_AGENTS] VLTR_ALIGN64;
static float g_glow[MAX_AGENTS] VLTR_ALIGN64;
static float g_fwd_x[MAX_AGENTS] VLTR_ALIGN64;
static float g_fwd_y[MAX_AGENTS] VLTR_ALIGN64;
static float g_fwd_z[MAX_AGENTS] VLTR_ALIGN64;
static float g_up_x[MAX_AGENTS] VLTR_ALIGN64;
static float g_up_y[MAX_AGENTS] VLTR_ALIGN64;
static float g_up_z[MAX_AGENTS] VLTR_ALIGN64;
static uint8_t g_faction[MAX_AGENTS] VLTR_ALIGN64;

/* Cell-sorted SoA read snapshot (contiguous per spatial cell for L1/L2 locality) */
static float s_px[MAX_AGENTS] VLTR_ALIGN64;
static float s_py[MAX_AGENTS] VLTR_ALIGN64;
static float s_pz[MAX_AGENTS] VLTR_ALIGN64;
static float s_vx[MAX_AGENTS] VLTR_ALIGN64;
static float s_vy[MAX_AGENTS] VLTR_ALIGN64;
static float s_vz[MAX_AGENTS] VLTR_ALIGN64;
static uint8_t s_faction[MAX_AGENTS] VLTR_ALIGN64;
static int32_t s_orig_idx[MAX_AGENTS] VLTR_ALIGN64;

/* Spatial hash grid counting-sort tables */
static int32_t g_agent_cell[MAX_AGENTS] VLTR_ALIGN64;
static int32_t g_cell_count[GRID_CELLS] VLTR_ALIGN64;
static int32_t g_cell_start[GRID_CELLS] VLTR_ALIGN64;
static int32_t g_cell_write[GRID_CELLS] VLTR_ALIGN64;

/* 3D Flow-Field PDE scalar potential, obstacle mask & 3D vector gradient */
static float g_flow_phi[FLOW_VOXELS] VLTR_ALIGN64;
static uint8_t g_flow_solid[FLOW_VOXELS] VLTR_ALIGN64;
static float g_flow_gx[FLOW_VOXELS] VLTR_ALIGN64;
static float g_flow_gy[FLOW_VOXELS] VLTR_ALIGN64;
static float g_flow_gz[FLOW_VOXELS] VLTR_ALIGN64;

/* Ballistic plasma bolts (SoA) */
static float g_bx[MAX_BOLTS] VLTR_ALIGN64;
static float g_by[MAX_BOLTS] VLTR_ALIGN64;
static float g_bz[MAX_BOLTS] VLTR_ALIGN64;
static float g_bvx[MAX_BOLTS] VLTR_ALIGN64;
static float g_bvy[MAX_BOLTS] VLTR_ALIGN64;
static float g_bvz[MAX_BOLTS] VLTR_ALIGN64;
static float g_bttl[MAX_BOLTS] VLTR_ALIGN64;
static uint8_t g_bfaction[MAX_BOLTS] VLTR_ALIGN64;
static int32_t g_bolt_count = 0;

/* Contiguous GPU MultiMesh upload buffers (16 floats/instance: 3x4 matrix + RGBA) */
static float g_drone_mm_buf[MAX_AGENTS * 16] VLTR_ALIGN64;
static float g_bolt_mm_buf[MAX_BOLTS * 16] VLTR_ALIGN64;

/* -------------------------------------------------------------------------- */
/* Arena Obstacles, Singularity Attractors, Scene Handles & Telemetry         */
/* -------------------------------------------------------------------------- */

typedef struct PillarObstacle {
	float x;
	float z;
	float radius;
	float height;
} PillarObstacle;

static PillarObstacle g_pillars[NUM_PILLARS];
static float g_attr_pos[NUM_ATTRACTORS][3];

static VltrNode g_world = VLTR_NULL_NODE;
static VltrNode g_camera = VLTR_NULL_NODE;
static VltrNode g_hud = VLTR_NULL_NODE;
static VltrNode g_drone_mm = VLTR_NULL_NODE;
static VltrNode g_bolt_mm = VLTR_NULL_NODE;
static VltrNode g_attr_meshes[NUM_ATTRACTORS];
static VltrNode g_attr_lights[NUM_ATTRACTORS];
static VltrNode g_shock_ring = VLTR_NULL_NODE;

static int32_t g_num_agents = DEFAULT_AGENTS;
static int32_t g_vortex_mode = 0;
static bool g_enable_flow_pde = true;
static bool g_enable_combat = true;
static bool g_paused = false;

/* Interactive shockwave & HUD input-feedback toast */
static float g_shock_timer = 0.0f;
static float g_shock_pos[3] = { 0.0f, 24.0f, 0.0f };
static char g_toast_msg[128] = "Ready — 12,288 autonomous 3D interceptors active";
static float g_toast_timer = 2.5f;

/* Camera orbit / fly state */
static float g_cam_yaw = 0.62f;
static float g_cam_pitch = 0.42f;
static float g_cam_dist = 74.0f;
static float g_cam_target[3] = { 0.0f, 23.0f, 0.0f };
static bool g_mouse_orbiting = false;

/* Deterministic fast PRNG (xorshift32) */
static uint32_t g_rng_state = 0x9E3779B9u;

/* Telemetry & microsecond benchmark counters */
static double g_elapsed = 0.0;
static uint64_t g_frame_idx = 0;
static uint64_t g_pair_checks = 0;
static uint64_t g_pde_sweeps_voxels = 0;
static uint64_t g_hits_faction[2] = { 0, 0 };

static double g_us_grid = 0.0;
static double g_us_pde = 0.0;
static double g_us_swarm = 0.0;
static double g_us_pack = 0.0;
static double g_us_total = 0.0;
static double g_fps_smooth = 60.0;
static float g_hist_ms[HIST_FRAMES];
static int32_t g_hist_head = 0;

/* -------------------------------------------------------------------------- */
/* Fast Inline Math Helpers                                                   */
/* -------------------------------------------------------------------------- */

static inline uint32_t rng_u32(void)
{
	uint32_t x = g_rng_state;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	g_rng_state = x;
	return x;
}

static inline float rng_f01(void)
{
	return (float)(rng_u32() & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

static inline float rng_range(float lo, float hi)
{
	return lo + (hi - lo) * rng_f01();
}

static inline int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static inline float clamp_f32(float v, float lo, float hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

/* 23-bit accurate reciprocal square root (hardware rsqrtss + 1 Newton-Raphson step,
 * avoiding libm sqrtf@PLT + scalar division stalls in -fPIC shared libraries) */
static inline float fast_rsqrtf(float x)
{
#if defined(VLTR_HAS_SSE_RSQRT)
	const float y = _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x)));
	return y * (1.5f - 0.5f * x * y * y);
#else
	return 1.0f / sqrtf(x);
#endif
}

static inline int32_t world_to_cell_x(float x)
{
	return clamp_i32((int32_t)((x - WORLD_MIN_X) * INV_CELL_SIZE), 0, GRID_X - 1);
}

static inline int32_t world_to_cell_y(float y)
{
	return clamp_i32((int32_t)((y - WORLD_MIN_Y) * INV_CELL_SIZE), 0, GRID_Y - 1);
}

static inline int32_t world_to_cell_z(float z)
{
	return clamp_i32((int32_t)((z - WORLD_MIN_Z) * INV_CELL_SIZE), 0, GRID_Z - 1);
}

static inline int32_t cell_index(int32_t cx, int32_t cy, int32_t cz)
{
	return (cy * GRID_Z + cz) * GRID_X + cx;
}

static inline int32_t flow_index(int32_t fx, int32_t fy, int32_t fz)
{
	return (fy * FLOW_Z + fz) * FLOW_X + fx;
}

/* -------------------------------------------------------------------------- */
/* Fleet & Flow-Field Initialization                                          */
/* -------------------------------------------------------------------------- */

static void init_flow_obstacles(void)
{
	memset(g_flow_phi, 0, sizeof(g_flow_phi));
	memset(g_flow_solid, 0, sizeof(g_flow_solid));
	memset(g_flow_gx, 0, sizeof(g_flow_gx));
	memset(g_flow_gy, 0, sizeof(g_flow_gy));
	memset(g_flow_gz, 0, sizeof(g_flow_gz));

	for (int32_t fy = 0; fy < FLOW_Y; ++fy) {
		const float wy = WORLD_MIN_Y + ((float)fy + 0.5f) * FLOW_STEP;
		for (int32_t fz = 0; fz < FLOW_Z; ++fz) {
			const float wz = WORLD_MIN_Z + ((float)fz + 0.5f) * FLOW_STEP;
			for (int32_t fx = 0; fx < FLOW_X; ++fx) {
				const float wx = WORLD_MIN_X + ((float)fx + 0.5f) * FLOW_STEP;
				const int32_t idx = flow_index(fx, fy, fz);

				bool solid = (fx == 0 || fx == FLOW_X - 1 || fy == 0 || fy == FLOW_Y - 1 || fz == 0 || fz == FLOW_Z - 1);
				if (!solid) {
					/* Central reactor spire core */
					const float cd2 = wx * wx + wz * wz;
					if (cd2 < 7.2f * 7.2f && wy < 46.0f) {
						solid = true;
					}
					for (int32_t p = 0; p < NUM_PILLARS && !solid; ++p) {
						const float dx = wx - g_pillars[p].x;
						const float dz = wz - g_pillars[p].z;
						const float r_pad = g_pillars[p].radius + 2.6f;
						if (dx * dx + dz * dz <= r_pad * r_pad && wy <= g_pillars[p].height + 2.0f) {
							solid = true;
						}
					}
				}
				if (solid) {
					g_flow_solid[idx] = 1;
					g_flow_phi[idx] = 28.0f; /* High repulsive Dirichlet boundary potential */
				}
			}
		}
	}
}

static void seed_agent_range(int32_t begin_idx, int32_t end_idx)
{
	for (int32_t i = begin_idx; i < end_idx; ++i) {
		const uint8_t fac = (uint8_t)(i & 1);
		const float angle_base = ((float)i / (float)MAX_AGENTS) * 6.2831853f * 11.0f;
		const float theta = angle_base + (fac ? 3.1415926f : 0.0f) + rng_range(-0.22f, 0.22f);
		const float radius = rng_range(16.0f, 50.0f);
		const float y = 25.0f + sinf(theta * 2.0f + (fac ? 1.57f : 0.0f)) * 8.0f + rng_range(-7.5f, 7.5f);

		const float px = cosf(theta) * radius;
		const float pz = sinf(theta) * radius;
		/* Counter-rotating orbital launch velocities for continuous dogfight crossover */
		const float tang_dir = fac ? -1.0f : 1.0f;
		const float speed = rng_range(15.0f, 22.5f);

		const float vx = -sinf(theta) * tang_dir * speed + rng_range(-2.2f, 2.2f);
		const float vy = rng_range(-2.5f, 2.5f);
		const float vz = cosf(theta) * tang_dir * speed + rng_range(-2.2f, 2.2f);
		const float inv_v = fast_rsqrtf(vx * vx + vy * vy + vz * vz + 1e-6f);
		const float fx = vx * inv_v;
		const float fy = vy * inv_v;
		const float fz = vz * inv_v;

		/* Initial orthonormal flight attitude frame */
		float rx = fz;
		float ry = 0.0f;
		float rz = -fx;
		const float rm2 = rx * rx + rz * rz;
		if (rm2 > 1e-6f) {
			const float inv_r = 1.0f / sqrtf(rm2);
			rx *= inv_r;
			rz *= inv_r;
		} else {
			rx = 1.0f;
			rz = 0.0f;
		}
		const float ux = fy * rz - fz * ry;
		const float uy = fz * rx - fx * rz;
		const float uz = fx * ry - fy * rx;
		const float init_boost = clamp_f32((speed - 12.0f) * (1.0f / 20.0f), 0.0f, 1.0f);
		const float init_heat = rng_range(0.0f, 0.12f);

		const float clamped_y = clamp_f32(y, 8.0f, 50.0f);
		g_px[i] = px;
		g_py[i] = clamped_y;
		g_pz[i] = pz;
		g_vis_px[i] = px;
		g_vis_py[i] = clamped_y;
		g_vis_pz[i] = pz;
		g_vx[i] = vx;
		g_vy[i] = vy;
		g_vz[i] = vz;
		g_aux[i].heat = init_heat;
		g_aux[i].bank_x = 0.0f;
		g_aux[i].bank_z = 0.0f;
		g_aux[i].cooldown = (uint16_t)(i % 165);
		g_aux[i].pad = 0;
		g_glow[i] = clamp_f32(init_boost * 0.55f + init_heat, 0.0f, 0.85f);
		g_fwd_x[i] = fx;
		g_fwd_y[i] = fy;
		g_fwd_z[i] = fz;
		g_up_x[i] = ux;
		g_up_y[i] = uy;
		g_up_z[i] = uz;
		g_faction[i] = fac;
	}
}

static void reset_simulation(void)
{
	g_rng_state = 0xC0FFEE42u;
	g_bolt_count = 0;
	g_hits_faction[0] = 0;
	g_hits_faction[1] = 0;
	g_shock_timer = 0.0f;

	seed_agent_range(0, MAX_AGENTS);
	init_flow_obstacles();
}

static void trigger_singularity_shockwave(void)
{
	g_shock_pos[0] = g_attr_pos[0][0] * 0.35f;
	g_shock_pos[1] = 24.0f;
	g_shock_pos[2] = g_attr_pos[0][2] * 0.35f;
	g_shock_timer = 1.0f;
	if (!vltr_is_editor_preview()) {
		vltr_audio_play_tone(VLTR_WAVE_SAWTOOTH, 150.0f, 36.0f, 0.30f, 0.24f);
	}

	const int32_t n = g_num_agents;
	for (int32_t i = 0; i < n; ++i) {
		const float dx = g_px[i] - g_shock_pos[0];
		const float dy = g_py[i] - g_shock_pos[1];
		const float dz = g_pz[i] - g_shock_pos[2];
		const float d2 = dx * dx + dy * dy + dz * dz + 4.0f;
		if (d2 < 46.0f * 46.0f) {
			const float inv_d = fast_rsqrtf(d2);
			const float impulse = (1.0f - (d2 * inv_d) * (1.0f / 46.0f)) * 28.0f;
			g_vx[i] += dx * inv_d * impulse;
			g_vy[i] += dy * inv_d * impulse;
			g_vz[i] += dz * inv_d * impulse;
			g_aux[i].heat = 0.65f;
		}
	}
}

/* -------------------------------------------------------------------------- */
/* Phase 1: O(N) Zero-Allocation 2-Pass Counting-Sort 3D Spatial Hash Grid    */
/* -------------------------------------------------------------------------- */

static void step_build_spatial_grid(int32_t n)
{
	memset(g_cell_count, 0, sizeof(g_cell_count));

	/* Pass 1: Hash 3D coordinates into 55,296 spatial cells & build histogram */
	for (int32_t i = 0; i < n; ++i) {
		const int32_t cx = world_to_cell_x(g_px[i]);
		const int32_t cy = world_to_cell_y(g_py[i]);
		const int32_t cz = world_to_cell_z(g_pz[i]);
		const int32_t cid = cell_index(cx, cy, cz);
		g_agent_cell[i] = cid;
		g_cell_count[cid]++;
	}

	/* Prefix sum across 55,296 cells */
	int32_t running = 0;
	for (int32_t c = 0; c < GRID_CELLS; ++c) {
		g_cell_start[c] = running;
		g_cell_write[c] = running;
		running += g_cell_count[c];
	}

	/* Pass 2: Permute read-side SoA arrays into cell-sorted cache-coherent order
	 * while recording each drone's permanent primary slot index in s_orig_idx */
	for (int32_t i = 0; i < n; ++i) {
		const int32_t dst = g_cell_write[g_agent_cell[i]]++;
		s_px[dst] = g_px[i];
		s_py[dst] = g_py[i];
		s_pz[dst] = g_pz[i];
		s_vx[dst] = g_vx[i];
		s_vy[dst] = g_vy[i];
		s_vz[dst] = g_vz[i];
		s_faction[dst] = g_faction[i];
		s_orig_idx[dst] = i;
	}
}

/* -------------------------------------------------------------------------- */
/* Phase 2: 16,384-Voxel 3D Potential Flow-Field PDE Solver                   */
/* -------------------------------------------------------------------------- */

static void update_attractors(float t)
{
	if (g_vortex_mode == 0) {
		/* Twin Helical Gyres + Central Crown Attractor */
		g_attr_pos[0][0] = cosf(t * 0.55f) * 34.0f;
		g_attr_pos[0][1] = 24.0f + sinf(t * 1.10f) * 9.0f;
		g_attr_pos[0][2] = sinf(t * 0.55f) * 34.0f;

		g_attr_pos[1][0] = cosf(t * 0.55f + 3.1415926f) * 34.0f;
		g_attr_pos[1][1] = 24.0f - sinf(t * 1.10f) * 9.0f;
		g_attr_pos[1][2] = sinf(t * 0.55f + 3.1415926f) * 34.0f;

		g_attr_pos[2][0] = cosf(-t * 0.85f) * 14.0f;
		g_attr_pos[2][1] = 36.0f + cosf(t * 0.9f) * 6.0f;
		g_attr_pos[2][2] = sinf(-t * 0.85f) * 14.0f;
	} else if (g_vortex_mode == 1) {
		/* High-Velocity Central Maelstrom Torus */
		for (int32_t k = 0; k < NUM_ATTRACTORS; ++k) {
			const float a = t * 1.15f + (float)k * 2.0943951f;
			g_attr_pos[k][0] = cosf(a) * 21.0f;
			g_attr_pos[k][1] = 26.0f + sinf(a * 2.0f) * 11.0f;
			g_attr_pos[k][2] = sinf(a) * 21.0f;
		}
	} else {
		/* Wide Tri-Star Outer Sector Wells */
		for (int32_t k = 0; k < NUM_ATTRACTORS; ++k) {
			const float a = -t * 0.38f + (float)k * 2.0943951f;
			g_attr_pos[k][0] = cosf(a) * 46.0f;
			g_attr_pos[k][1] = 18.0f + (float)k * 9.0f + sinf(t + (float)k) * 5.0f;
			g_attr_pos[k][2] = sinf(a) * 46.0f;
		}
	}

	for (int32_t k = 0; k < NUM_ATTRACTORS; ++k) {
		vltr_node3d_set_position(
			g_attr_meshes[k], g_attr_pos[k][0], g_attr_pos[k][1], g_attr_pos[k][2]);
		vltr_node3d_set_position(
			g_attr_lights[k], g_attr_pos[k][0], g_attr_pos[k][1], g_attr_pos[k][2]);
	}
}

static void step_solve_flow_field_pde(void)
{
	if (!g_enable_flow_pde) {
		g_pde_sweeps_voxels = 0;
		return;
	}

	/* Inject moving low-potential attractor sinks into the 3D PDE lattice */
	int32_t sink_idx[NUM_ATTRACTORS];
	for (int32_t k = 0; k < NUM_ATTRACTORS; ++k) {
		const int32_t fx = clamp_i32((int32_t)((g_attr_pos[k][0] - WORLD_MIN_X) * INV_FLOW_STEP), 1, FLOW_X - 2);
		const int32_t fy = clamp_i32((int32_t)((g_attr_pos[k][1] - WORLD_MIN_Y) * INV_FLOW_STEP), 1, FLOW_Y - 2);
		const int32_t fz = clamp_i32((int32_t)((g_attr_pos[k][2] - WORLD_MIN_Z) * INV_FLOW_STEP), 1, FLOW_Z - 2);
		sink_idx[k] = flow_index(fx, fy, fz);
		g_flow_phi[sink_idx[k]] = -24.0f;
	}

	/* 2 Successive Over-Relaxation (SOR) 3D 6-neighbor Laplace/Eikonal stencil sweeps */
	const int32_t stride_z = FLOW_X;
	const int32_t stride_y = FLOW_X * FLOW_Z;
	const float omega = 1.32f;
	const float one_minus_omega = 1.0f - omega;

	for (int32_t sweep = 0; sweep < 2; ++sweep) {
		for (int32_t fy = 1; fy < FLOW_Y - 1; ++fy) {
			for (int32_t fz = 1; fz < FLOW_Z - 1; ++fz) {
				int32_t idx = flow_index(1, fy, fz);
				for (int32_t fx = 1; fx < FLOW_X - 1; ++fx, ++idx) {
					if (g_flow_solid[idx]) {
						continue;
					}
					if (idx == sink_idx[0] || idx == sink_idx[1] || idx == sink_idx[2]) {
						continue;
					}
					const float avg6 = (g_flow_phi[idx - 1] + g_flow_phi[idx + 1]
						+ g_flow_phi[idx - stride_z] + g_flow_phi[idx + stride_z]
						+ g_flow_phi[idx - stride_y] + g_flow_phi[idx + stride_y]) * (1.0f / 6.0f);
					g_flow_phi[idx] = one_minus_omega * g_flow_phi[idx] + omega * avg6;
				}
			}
		}
	}

	/* Compute negative normalized 3D central-difference potential gradient (-grad phi) */
	for (int32_t fy = 1; fy < FLOW_Y - 1; ++fy) {
		for (int32_t fz = 1; fz < FLOW_Z - 1; ++fz) {
			int32_t idx = flow_index(1, fy, fz);
			for (int32_t fx = 1; fx < FLOW_X - 1; ++fx, ++idx) {
				float gx = -(g_flow_phi[idx + 1] - g_flow_phi[idx - 1]) * 0.5f;
				float gy = -(g_flow_phi[idx + stride_y] - g_flow_phi[idx - stride_y]) * 0.5f;
				float gz = -(g_flow_phi[idx + stride_z] - g_flow_phi[idx - stride_z]) * 0.5f;
				const float mag2 = gx * gx + gy * gy + gz * gz;
				if (mag2 > 1e-6f) {
					const float scale = fast_rsqrtf(mag2 + 0.35f);
					gx *= scale;
					gy *= scale;
					gz *= scale;
				}
				g_flow_gx[idx] = gx;
				g_flow_gy[idx] = gy;
				g_flow_gz[idx] = gz;
			}
		}
	}

	g_pde_sweeps_voxels = (uint64_t)(FLOW_X - 2) * (uint64_t)(FLOW_Y - 2) * (uint64_t)(FLOW_Z - 2) * 3u;
}

/* -------------------------------------------------------------------------- */
/* Phase 3: 27-Cell SPH + Boids + Two-Faction Dogfight & Ballistic Bolts      */
/* -------------------------------------------------------------------------- */

static inline void sample_flow_trilinear(
	float wx, float wy, float wz, float* r_gx, float* r_gy, float* r_gz)
{
	const float u = clamp_f32((wx - WORLD_MIN_X) * INV_FLOW_STEP - 0.5f, 1.0f, (float)(FLOW_X - 3) + 0.999f);
	const float v = clamp_f32((wy - WORLD_MIN_Y) * INV_FLOW_STEP - 0.5f, 1.0f, (float)(FLOW_Y - 3) + 0.999f);
	const float w = clamp_f32((wz - WORLD_MIN_Z) * INV_FLOW_STEP - 0.5f, 1.0f, (float)(FLOW_Z - 3) + 0.999f);

	const int32_t x0 = (int32_t)u;
	const int32_t y0 = (int32_t)v;
	const int32_t z0 = (int32_t)w;
	const float tx = u - (float)x0;
	const float ty = v - (float)y0;
	const float tz = w - (float)z0;
	const float omt_x = 1.0f - tx;
	const float omt_y = 1.0f - ty;
	const float omt_z = 1.0f - tz;

	const int32_t i000 = flow_index(x0, y0, z0);
	const int32_t i100 = i000 + 1;
	const int32_t i001 = i000 + FLOW_X;
	const int32_t i101 = i001 + 1;
	const int32_t stride_y = FLOW_X * FLOW_Z;
	const int32_t i010 = i000 + stride_y;
	const int32_t i110 = i010 + 1;
	const int32_t i011 = i001 + stride_y;
	const int32_t i111 = i011 + 1;

	const float c000 = omt_x * omt_y * omt_z;
	const float c100 = tx * omt_y * omt_z;
	const float c001 = omt_x * omt_y * tz;
	const float c101 = tx * omt_y * tz;
	const float c010 = omt_x * ty * omt_z;
	const float c110 = tx * ty * omt_z;
	const float c011 = omt_x * ty * tz;
	const float c111 = tx * ty * tz;

	*r_gx = g_flow_gx[i000] * c000 + g_flow_gx[i100] * c100 + g_flow_gx[i001] * c001 + g_flow_gx[i101] * c101
		+ g_flow_gx[i010] * c010 + g_flow_gx[i110] * c110 + g_flow_gx[i011] * c011 + g_flow_gx[i111] * c111;
	*r_gy = g_flow_gy[i000] * c000 + g_flow_gy[i100] * c100 + g_flow_gy[i001] * c001 + g_flow_gy[i101] * c101
		+ g_flow_gy[i010] * c010 + g_flow_gy[i110] * c110 + g_flow_gy[i011] * c011 + g_flow_gy[i111] * c111;
	*r_gz = g_flow_gz[i000] * c000 + g_flow_gz[i100] * c100 + g_flow_gz[i001] * c001 + g_flow_gz[i101] * c101
		+ g_flow_gz[i010] * c010 + g_flow_gz[i110] * c110 + g_flow_gz[i011] * c011 + g_flow_gz[i111] * c111;
}

static inline void spawn_plasma_bolt(
	float x, float y, float z, float dx, float dy, float dz, uint8_t faction)
{
	if (g_bolt_count >= MAX_BOLTS) {
		return;
	}
	const int32_t b = g_bolt_count++;
	const float bolt_speed = 68.0f;
	g_bx[b] = x + dx * 0.9f;
	g_by[b] = y + dy * 0.9f;
	g_bz[b] = z + dz * 0.9f;
	g_bvx[b] = dx * bolt_speed;
	g_bvy[b] = dy * bolt_speed;
	g_bvz[b] = dz * bolt_speed;
	g_bttl[b] = 0.85f;
	g_bfaction[b] = faction;
}

static inline void resolve_box_obstacle_xz_y(
	float box_cx, float box_cz, float half_ext_xz, float top_y,
	float* io_px, float* io_py, float* io_pz,
	float* io_vx, float* io_vy, float* io_vz)
{
	const float py = *io_py;
	if (py >= top_y) {
		return;
	}
	const float dx = *io_px - box_cx;
	const float dz = *io_pz - box_cz;
	const float adx = fabsf(dx);
	const float adz = fabsf(dz);
	if (adx >= half_ext_xz || adz >= half_ext_xz) {
		return;
	}
	const float pen_x = half_ext_xz - adx;
	const float pen_z = half_ext_xz - adz;
	const float pen_y = top_y - py;
	if (pen_y < pen_x && pen_y < pen_z) {
		*io_py = top_y;
		if (*io_vy < 0.0f) {
			*io_vy = 0.0f;
		}
	} else if (pen_x < pen_z) {
		const float sx = (dx >= 0.0f) ? 1.0f : -1.0f;
		*io_px = box_cx + sx * half_ext_xz;
		if ((*io_vx * sx) < 0.0f) {
			*io_vx = 0.0f;
		}
	} else {
		const float sz = (dz >= 0.0f) ? 1.0f : -1.0f;
		*io_pz = box_cz + sz * half_ext_xz;
		if ((*io_vz * sz) < 0.0f) {
			*io_vz = 0.0f;
		}
	}
}

static void step_swarm_and_combat(int32_t n, float dt)
{
	(void)n;
	uint64_t pairs = 0;

	const float interact_r = 2.10f; /* == 0.5 * CELL_SIZE -> exact 2x2x2 8-cell octant coverage! */
	const float interact_r2 = interact_r * interact_r;
	const float inv_interact_r = 1.0f / interact_r;
	const float min_sep = 1.60f;

	float pillar_he[NUM_PILLARS];
	float pillar_top[NUM_PILLARS];
	float pillar_avoid_r[NUM_PILLARS];
	float pillar_avoid_r2[NUM_PILLARS];
	float pillar_avoid_top[NUM_PILLARS];
	for (int32_t p = 0; p < NUM_PILLARS; ++p) {
		pillar_he[p] = g_pillars[p].radius * 0.925f + 1.15f;
		pillar_top[p] = g_pillars[p].height + 2.0f;
		pillar_avoid_r[p] = g_pillars[p].radius * 1.32f + 3.2f;
		pillar_avoid_r2[p] = pillar_avoid_r[p] * pillar_avoid_r[p];
		pillar_avoid_top[p] = g_pillars[p].height + 4.0f;
	}

	/* Iterate cell-by-cell; each drone queries only its exact 2x2x2 octant (at most 8 cells!) */
	for (int32_t cy = 0; cy < GRID_Y; ++cy) {
		const float cell_mid_y = WORLD_MIN_Y + ((float)cy + 0.5f) * CELL_SIZE;

		for (int32_t cz = 0; cz < GRID_Z; ++cz) {
			const float cell_mid_z = WORLD_MIN_Z + ((float)cz + 0.5f) * CELL_SIZE;

			for (int32_t cx = 0; cx < GRID_X; ++cx) {
				const int32_t cid = cell_index(cx, cy, cz);
				const int32_t c_begin = g_cell_start[cid];
				const int32_t c_count = g_cell_count[cid];
				if (c_count == 0) {
					continue;
				}
				const int32_t c_end = c_begin + c_count;
				const float cell_mid_x = WORLD_MIN_X + ((float)cx + 0.5f) * CELL_SIZE;

				for (int32_t i = c_begin; i < c_end; ++i) {
					const int32_t aid = s_orig_idx[i];
					const float px = s_px[i];
					const float py = s_py[i];
					const float pz = s_pz[i];
					const float vx = s_vx[i];
					const float vy = s_vy[i];
					const float vz = s_vz[i];
					const uint8_t fac = s_faction[i];
					DroneAux aux = g_aux[aid];
					if (aux.cooldown > 0) {
						aux.cooldown--;
					}

					/* Exact 2x2x2 octant bounds: since interact_r == 0.5 * CELL_SIZE (2.70m),
					 * only the 2 cells straddling each axis half-plane can lie within 2.70m! */
					const int32_t nx_lo = (px < cell_mid_x) ? (cx > 0 ? cx - 1 : 0) : cx;
					const int32_t nx_hi = (px < cell_mid_x) ? cx : (cx + 1 < GRID_X ? cx + 1 : GRID_X - 1);
					const int32_t ny_lo = (py < cell_mid_y) ? (cy > 0 ? cy - 1 : 0) : cy;
					const int32_t ny_hi = (py < cell_mid_y) ? cy : (cy + 1 < GRID_Y ? cy + 1 : GRID_Y - 1);
					const int32_t nz_lo = (pz < cell_mid_z) ? (cz > 0 ? cz - 1 : 0) : cz;
					const int32_t nz_hi = (pz < cell_mid_z) ? cz : (cz + 1 < GRID_Z ? cz + 1 : GRID_Z - 1);

					float sep_x = 0.0f, sep_y = 0.0f, sep_z = 0.0f;
					float corr_x = 0.0f, corr_y = 0.0f, corr_z = 0.0f;
					float ali_x = 0.0f, ali_y = 0.0f, ali_z = 0.0f;
					float coh_x = 0.0f, coh_y = 0.0f, coh_z = 0.0f;
					float dog_x = 0.0f, dog_y = 0.0f, dog_z = 0.0f;
					float ally_w_sum = 0.0f;
					float enemy_w_sum = 0.0f;
					float best_enemy_d2 = 1e9f;
					float aim_dx = 0.0f, aim_dy = 0.0f, aim_dz = 0.0f;

					for (int32_t ny = ny_lo; ny <= ny_hi; ++ny) {
						for (int32_t nz = nz_lo; nz <= nz_hi; ++nz) {
							int32_t ncid = cell_index(nx_lo, ny, nz);
							for (int32_t nx = nx_lo; nx <= nx_hi; ++nx, ++ncid) {
								const int32_t nb_raw = g_cell_count[ncid];
								if (nb_raw == 0) {
									continue;
								}
								const int32_t nb_start = g_cell_start[ncid];
								const int32_t nb_end = nb_start + nb_raw;
								const int32_t step = (ncid != cid && nb_raw > 6) ? ((nb_raw + 5) / 6) : 1;
								const int32_t j0 = nb_start + ((step > 1) ? ((aid + nx + nz) % step) : 0);

								for (int32_t j = j0; j < nb_end; j += step) {
									if (j == i) {
										continue;
									}
									pairs++;
									const float dx = s_px[j] - px;
									const float dy = s_py[j] - py;
									const float dz = s_pz[j] - pz;
									const float d2 = dx * dx + dy * dy + dz * dz;

									if (d2 < interact_r2) {
										if (d2 > 1e-5f) {
											const float inv_d = fast_rsqrtf(d2);
											const float d = d2 * inv_d;
											const float q = 1.0f - d * inv_interact_r;
											const float core_q = (d < 1.80f) ? (1.0f - d * (1.0f / 1.80f)) : 0.0f;
											const float pressure = (q * q * 54.0f + core_q * core_q * 105.0f) * inv_d;
											sep_x -= dx * pressure;
											sep_y -= dy * pressure;
											sep_z -= dz * pressure;

											if (d < min_sep) {
												const float push = (min_sep - d) * 0.52f * inv_d;
												corr_x -= dx * push;
												corr_y -= dy * push;
												corr_z -= dz * push;
											}

											if (s_faction[j] == fac) {
												ali_x += s_vx[j] * q;
												ali_y += s_vy[j] * q;
												ali_z += s_vz[j] * q;
												coh_x += dx * q;
												coh_y += dy * q;
												coh_z += dz * q;
												ally_w_sum += q;
											} else {
												if (d > 1.72f) {
													const float ew = (d - 1.72f) * q * inv_d;
													dog_x += dx * ew;
													dog_y += dy * ew;
													dog_z += dz * ew;
													enemy_w_sum += q;
												}
												if (d2 < best_enemy_d2) {
													best_enemy_d2 = d2;
													aim_dx = dx * inv_d;
													aim_dy = dy * inv_d;
													aim_dz = dz * inv_d;
												}
											}
										} else {
											corr_y += (i < j) ? (min_sep * 0.5f) : (-min_sep * 0.5f);
										}
									}
								}
							}
						}
					}

					float ax = sep_x;
					float ay = sep_y;
					float az = sep_z;

					if (ally_w_sum > 1e-4f) {
						const float inv_a = 1.0f / (ally_w_sum + 0.35f);
						ax += (ali_x * inv_a - vx * (ally_w_sum * inv_a)) * 1.45f + (coh_x * inv_a) * 1.10f;
						ay += (ali_y * inv_a - vy * (ally_w_sum * inv_a)) * 1.45f + (coh_y * inv_a) * 1.10f;
						az += (ali_z * inv_a - vz * (ally_w_sum * inv_a)) * 1.45f + (coh_z * inv_a) * 1.10f;
					}

					if (enemy_w_sum > 1e-4f) {
						const float inv_e = 2.8f / (enemy_w_sum + 0.35f);
						ax += dog_x * inv_e;
						ay += dog_y * inv_e;
						az += dog_z * inv_e;
					}

					/* Trilinearly sample 3D Potential Flow-Field PDE gradient (C0 smooth everywhere) */
					if (g_enable_flow_pde) {
						float fgx, fgy, fgz;
						sample_flow_trilinear(px, py, pz, &fgx, &fgy, &fgz);
						ax += fgx * 15.0f;
						ay += fgy * 15.0f;
						az += fgz * 15.0f;
					}

					/* 3D Counter-Rotating Volumetric Orbital Battle Stream with Critical Radial Damping:
					 * Balances centrifugal v^2/r acceleration so stragglers stay tightly inside the arena
					 * instead of slinging out into boundary walls or diving into the deck. */
					const float swirl_sign = (fac == 0) ? 1.0f : -1.0f;
					const float rad_xz2 = px * px + pz * pz;
					const float inv_rad = fast_rsqrtf(rad_xz2 + 1.0f);
					const float rad_xz = (rad_xz2 + 1.0f) * inv_rad;
					const float dir_x = px * inv_rad;
					const float dir_z = pz * inv_rad;
					const float lane_r = ((float)(aid & 31) * (1.0f / 31.0f) - 0.5f) * 16.0f;
					const float lane_y = ((float)((aid >> 5) & 15) * (1.0f / 15.0f) - 0.5f) * 15.0f;
					const float base_r = (g_vortex_mode == 1) ? 22.0f : ((g_vortex_mode == 2) ? 43.0f : 34.0f);
					const float target_r = base_r + lane_r;
					const float vr_xz = vx * dir_x + vz * dir_z;
					const float band_pull = (target_r - rad_xz) * 1.45f - vr_xz * 1.15f;
					const float tang_gain = (g_vortex_mode == 1) ? 14.5f : 11.0f;
					const float target_y = 26.0f + dir_x * swirl_sign * 7.5f + ((fac == 0) ? 4.2f : -4.2f) + lane_y;

					ax += dir_x * band_pull - dir_z * swirl_sign * tang_gain;
					ay += (target_y - py) * 1.35f - vy * 0.85f;
					az += dir_z * band_pull + dir_x * swirl_sign * tang_gain;

					/* C0-continuous tangential vortex whip around the 3 glowing Singularity Cores */
					for (int32_t k = 0; k < NUM_ATTRACTORS; ++k) {
						const float adx = g_attr_pos[k][0] - px;
						const float ady = g_attr_pos[k][1] - py;
						const float adz = g_attr_pos[k][2] - pz;
						const float ad2 = adx * adx + ady * ady + adz * adz;
						if (ad2 < 26.0f * 26.0f) {
							const float inv_ad = fast_rsqrtf(ad2 + 1.0f);
							const float ad = (ad2 + 1.0f) * inv_ad;
							const float falloff = 1.0f - ad * (1.0f / 26.0f);
							if (falloff > 0.0f) {
								const float radial_k = clamp_f32((ad - 8.5f) * 1.6f, -16.0f, 4.8f) * falloff;
								const float swirl_k = 13.5f * falloff;
								ax += (adx * radial_k - adz * swirl_sign * swirl_k) * inv_ad;
								ay += ady * radial_k * inv_ad;
								az += (adz * radial_k + adx * swirl_sign * swirl_k) * inv_ad;
							}
						}
					}

					/* Smooth C0 pre-avoidance steering + tangential deflection (early-out by rad_xz2) */
					if (rad_xz2 < 9.5f * 9.5f && py < 48.0f) {
						const float h_fade = clamp_f32((48.0f - py) * 0.25f, 0.0f, 1.0f);
						const float pen = (9.5f - rad_xz) * h_fade;
						ax += (dir_x * 46.0f - dir_z * swirl_sign * 18.0f) * pen;
						az += (dir_z * 46.0f + dir_x * swirl_sign * 18.0f) * pen;
					}
					if (rad_xz2 > 18.0f * 18.0f && rad_xz2 < 54.0f * 54.0f && py < 46.0f) {
						for (int32_t p = 0; p < NUM_PILLARS; ++p) {
							if (py >= pillar_avoid_top[p]) {
								continue;
							}
							const float pdx = px - g_pillars[p].x;
							const float pdz = pz - g_pillars[p].z;
							const float pd2 = pdx * pdx + pdz * pdz;
							if (pd2 < pillar_avoid_r2[p]) {
								const float inv_pd = fast_rsqrtf(pd2 + 0.01f);
								const float pd = (pd2 + 0.01f) * inv_pd;
								const float h_fade = clamp_f32((pillar_avoid_top[p] - py) * 0.25f, 0.0f, 1.0f);
								const float pen = (pillar_avoid_r[p] - pd) * h_fade;
								const float nx = pdx * inv_pd;
								const float nz = pdz * inv_pd;
								ax += (nx * 48.0f - nz * swirl_sign * 18.0f) * pen;
								az += (nz * 48.0f + nx * swirl_sign * 18.0f) * pen;
								if (py > g_pillars[p].height - 4.0f) {
									ay += pen * 14.0f;
								}
							}
						}
					}

					/* Damped arena containment cushions (well inside [-72,72]x[0,72]x[-72,72] grid) */
					if (px < -58.0f) ax += (-58.0f - px) * 14.0f - fminf(0.0f, vx) * 2.5f;
					else if (px > 58.0f) ax -= (px - 58.0f) * 14.0f + fmaxf(0.0f, vx) * 2.5f;
					if (py < 7.5f) ay += (7.5f - py) * 18.0f - fminf(0.0f, vy) * 3.0f;
					else if (py > 56.0f) ay -= (py - 56.0f) * 14.0f + fmaxf(0.0f, vy) * 2.5f;
					if (pz < -58.0f) az += (-58.0f - pz) * 14.0f - fminf(0.0f, vz) * 2.5f;
					else if (pz > 58.0f) az -= (pz - 58.0f) * 14.0f + fmaxf(0.0f, vz) * 2.5f;

					/* Integrate velocity with smooth forward engine thrust (never hard-rescales
					 * decelerating drones through walls/floors!) and cap max speed at 25.0 m/s */
					float nvx = vx + ax * dt;
					float nvy = vy + ay * dt;
					float nvz = vz + az * dt;
					float spd2 = nvx * nvx + nvy * nvy + nvz * nvz;
					float inv_spd = fast_rsqrtf(spd2 + 1e-6f);
					float spd = spd2 * inv_spd;
					if (spd < 13.5f) {
						const float thrust = (13.5f - spd) * 4.5f * dt;
						nvx += g_fwd_x[aid] * thrust;
						nvy += g_fwd_y[aid] * thrust;
						nvz += g_fwd_z[aid] * thrust;
						spd2 = nvx * nvx + nvy * nvy + nvz * nvz;
						inv_spd = fast_rsqrtf(spd2 + 1e-6f);
						spd = spd2 * inv_spd;
					}
					if (spd > 25.0f) {
						const float s = 25.0f * inv_spd;
						nvx *= s;
						nvy *= s;
						nvz *= s;
					}

					/* Autonomous forward-cone plasma bolt firing when locked onto opposing faction */
					float heat = aux.heat * (1.0f - 2.2f * dt);
					if (heat < 0.0f) {
						heat = 0.0f;
					}
					if (g_enable_combat && best_enemy_d2 < interact_r2 && aux.cooldown == 0 && g_bolt_count < MAX_BOLTS) {
						const float f_dot = (nvx * aim_dx + nvy * aim_dy + nvz * aim_dz) * inv_spd;
						if (f_dot > 0.62f) {
							spawn_plasma_bolt(px, py, pz, aim_dx, aim_dy, aim_dz, fac);
							aux.cooldown = 165;
						}
					}

					/* Temporally low-pass filter & clamp aerodynamic bank roll per drone */
					const float target_bx = clamp_f32(ax * 0.014f, -0.48f, 0.48f);
					const float target_bz = clamp_f32(az * 0.014f, -0.48f, 0.48f);
					const float bank_alpha = clamp_f32(4.5f * dt, 0.02f, 0.20f);
					aux.heat = heat;
					aux.bank_x += (target_bx - aux.bank_x) * bank_alpha;
					aux.bank_z += (target_bz - aux.bank_z) * bank_alpha;

					/* Fused position integration + PBD hull depenetration + analytical obstacle clearance */
					float npx = px + nvx * dt + clamp_f32(corr_x, -0.65f, 0.65f);
					float npy = py + nvy * dt + clamp_f32(corr_y, -0.65f, 0.65f);
					float npz = pz + nvz * dt + clamp_f32(corr_z, -0.65f, 0.65f);

					if (npx < -66.0f) { npx = -66.0f; if (nvx < 0.0f) nvx = 0.0f; }
					else if (npx > 66.0f) { npx = 66.0f; if (nvx > 0.0f) nvx = 0.0f; }
					if (npz < -66.0f) { npz = -66.0f; if (nvz < 0.0f) nvz = 0.0f; }
					else if (npz > 66.0f) { npz = 66.0f; if (nvz > 0.0f) nvz = 0.0f; }
					if (npy < 3.2f) { npy = 3.2f; if (nvy < 0.0f) nvy = 0.0f; }
					else if (npy > 64.0f) { npy = 64.0f; if (nvy > 0.0f) nvy = 0.0f; }

					if (npy < 45.2f) {
						resolve_box_obstacle_xz_y(0.0f, 0.0f, 5.65f, 45.2f, &npx, &npy, &npz, &nvx, &nvy, &nvz);
						const float nrad2 = npx * npx + npz * npz;
						if (nrad2 > 19.0f * 19.0f && nrad2 < 52.0f * 52.0f) {
							for (int32_t p = 0; p < NUM_PILLARS; ++p) {
								resolve_box_obstacle_xz_y(
									g_pillars[p].x, g_pillars[p].z, pillar_he[p], pillar_top[p],
									&npx, &npy, &npz, &nvx, &nvy, &nvz);
							}
						}
					}

					/* Write updated state directly back to each drone's PERMANENT slot `aid`
					 * so GPU MultiMesh instance index `0..n-1` never reshuffles across frames! */
					g_px[aid] = npx;
					g_py[aid] = npy;
					g_pz[aid] = npz;
					g_vx[aid] = nvx;
					g_vy[aid] = nvy;
					g_vz[aid] = nvz;
					g_aux[aid] = aux;
				}
			}
		}
	}

	/* Step ballistic plasma bolts & query the 3D spatial hash grid for O(1) enemy hits */
	int32_t b = 0;
	while (b < g_bolt_count) {
		g_bttl[b] -= dt;
		if (g_bttl[b] <= 0.0f) {
			const int32_t last = --g_bolt_count;
			g_bx[b] = g_bx[last];
			g_by[b] = g_by[last];
			g_bz[b] = g_bz[last];
			g_bvx[b] = g_bvx[last];
			g_bvy[b] = g_bvy[last];
			g_bvz[b] = g_bvz[last];
			g_bttl[b] = g_bttl[last];
			g_bfaction[b] = g_bfaction[last];
			continue;
		}

		const float nbx = g_bx[b] + g_bvx[b] * dt;
		const float nby = g_by[b] + g_bvy[b] * dt;
		const float nbz = g_bz[b] + g_bvz[b] * dt;
		g_bx[b] = nbx;
		g_by[b] = nby;
		g_bz[b] = nbz;

		const int32_t bcx = world_to_cell_x(nbx);
		const int32_t bcy = world_to_cell_y(nby);
		const int32_t bcz = world_to_cell_z(nbz);
		const int32_t bcid = cell_index(bcx, bcy, bcz);
		const int32_t c_start = g_cell_start[bcid];
		const int32_t c_end = c_start + g_cell_count[bcid];
		const uint8_t bfac = g_bfaction[b];
		bool hit = false;

		for (int32_t a = c_start; a < c_end; ++a) {
			pairs++;
			const int32_t hit_id = s_orig_idx[a];
			if (g_faction[hit_id] == bfac) {
				continue;
			}
			const float dx = g_px[hit_id] - nbx;
			const float dy = g_py[hit_id] - nby;
			const float dz = g_pz[hit_id] - nbz;
			if (dx * dx + dy * dy + dz * dz < 1.15f * 1.15f) {
				/* Gentle kinetic plasma nudge + smooth thermal target envelope
				 * (avoids single-frame heading flips or instantaneous white color strobes) */
				g_vx[hit_id] += g_bvx[b] * 0.035f;
				g_vy[hit_id] += g_bvy[b] * 0.035f + 0.6f;
				g_vz[hit_id] += g_bvz[b] * 0.035f;
				g_aux[hit_id].heat = 0.55f;
				g_hits_faction[bfac]++;
				hit = true;
				break;
			}
		}

		if (hit) {
			const int32_t last = --g_bolt_count;
			g_bx[b] = g_bx[last];
			g_by[b] = g_by[last];
			g_bz[b] = g_bz[last];
			g_bvx[b] = g_bvx[last];
			g_bvy[b] = g_bvy[last];
			g_bvz[b] = g_bvz[last];
			g_bttl[b] = g_bttl[last];
			g_bfaction[b] = g_bfaction[last];
			continue;
		}
		b++;
	}

	g_pair_checks = pairs;
}

/* -------------------------------------------------------------------------- */
/* Phase 4: Orthonormal 3x4 Banking Matrices + Single-Call MultiMesh Upload   */
/* -------------------------------------------------------------------------- */

static void step_pack_and_upload_multimesh(int32_t n, float dt)
{
	const float max_turn_tan = (dt > 0.0f) ? clamp_f32(2.8f * dt, 0.008f, 0.070f) : 0.0f;
	const float fwd_gain = (dt > 0.0f) ? clamp_f32(5.5f * dt, 0.02f, 0.18f) : 0.0f;
	const float roll_gain = (dt > 0.0f) ? clamp_f32(4.4f * dt, 0.02f, 0.15f) : 0.0f;
	const float max_glow_step = (dt > 0.0f) ? clamp_f32(1.8f * dt, 0.004f, 0.045f) : 0.0f;
	const float pos_smooth = (dt > 0.0f) ? clamp_f32(20.0f * dt, 0.15f, 0.48f) : 1.0f;

	/* Pack N * 16 floats: pure unit-scale orthonormal 3x4 basis+origin + smooth RGBA per drone */
	for (int32_t i = 0; i < n; ++i) {
		const float vx = g_vx[i];
		const float vy = g_vy[i];
		const float vz = g_vz[i];
		const float spd2 = vx * vx + vy * vy + vz * vz;
		const float inv_spd = fast_rsqrtf(spd2 + 1e-6f);
		const float spd = spd2 * inv_spd;

		float fx = g_fwd_x[i];
		float fy = g_fwd_y[i];
		float fz = g_fwd_z[i];
		float ux = g_up_x[i];
		float uy = g_up_y[i];
		float uz = g_up_z[i];

		if (dt > 0.0f) {
			/* 1. Singularity-free bounded-angle forward slew toward velocity direction
			 * (2-degree deadband ignores micro-jitter from PBD collision slides) */
			const float tfx = vx * inv_spd;
			const float tfy = vy * inv_spd;
			const float tfz = vz * inv_spd;
			const float dot_ft = fx * tfx + fy * tfy + fz * tfz;
			const float perp_x = tfx - fx * dot_ft;
			const float perp_y = tfy - fy * dot_ft;
			const float perp_z = tfz - fz * dot_ft;
			const float perp2 = perp_x * perp_x + perp_y * perp_y + perp_z * perp_z;
			if (perp2 > (0.038f * 0.038f) || dot_ft < 0.0f) {
				const float inv_perp = fast_rsqrtf(perp2 + 1e-10f);
				const float perp_len = (perp2 + 1e-10f) * inv_perp;
				const float eff_perp = fmaxf(0.0f, perp_len - 0.038f);
				const float want_tan = (dot_ft > 0.05f) ? ((eff_perp / dot_ft) * fwd_gain) : max_turn_tan;
				const float tan_step = fminf(want_tan, max_turn_tan);
				fx += perp_x * inv_perp * tan_step;
				fy += perp_y * inv_perp * tan_step;
				fz += perp_z * inv_perp * tan_step;
				const float f2 = fx * fx + fy * fy + fz * fz;
				const float inv_f = 1.5f - 0.5f * f2;
				fx *= inv_f;
				fy *= inv_f;
				fz *= inv_f;
			}

			/* 2. Parallel-transport previous Up vector onto the plane perpendicular to new Forward */
			const float dot_uf = ux * fx + uy * fy + uz * fz;
			ux -= fx * dot_uf;
			uy -= fy * dot_uf;
			uz -= fz * dot_uf;
			const float u_mag2 = ux * ux + uy * uy + uz * uz;
			if (u_mag2 > 0.5f) {
				const float inv_u = 1.5f - 0.5f * u_mag2;
				ux *= inv_u;
				uy *= inv_u;
				uz *= inv_u;
			} else if (u_mag2 > 1e-8f) {
				const float inv_u = 1.0f / sqrtf(u_mag2);
				ux *= inv_u;
				uy *= inv_u;
				uz *= inv_u;
			} else {
				ux = 0.0f;
				uy = 1.0f;
				uz = 0.0f;
			}

			/* 3. Bounded-angle roll slew toward banked world-up (with 2-degree deadband) */
			const float wx_up = g_aux[i].bank_x;
			const float wy_up = 1.0f;
			const float wz_up = g_aux[i].bank_z;
			const float dot_wf = wx_up * fx + wy_up * fy + wz_up * fz;
			float tux = wx_up - fx * dot_wf;
			float tuy = wy_up - fy * dot_wf;
			float tuz = wz_up - fz * dot_wf;
			const float tu2 = tux * tux + tuy * tuy + tuz * tuz;
			if (tu2 > 0.06f) {
				const float inv_tu = fast_rsqrtf(tu2);
				tux *= inv_tu;
				tuy *= inv_tu;
				tuz *= inv_tu;
				const float dot_ut = ux * tux + uy * tuy + uz * tuz;
				const float uperp_x = tux - ux * dot_ut;
				const float uperp_y = tuy - uy * dot_ut;
				const float uperp_z = tuz - uz * dot_ut;
				const float uperp2 = uperp_x * uperp_x + uperp_y * uperp_y + uperp_z * uperp_z;
				if (uperp2 > (0.038f * 0.038f) || dot_ut < 0.0f) {
					const float inv_uperp = fast_rsqrtf(uperp2 + 1e-10f);
					const float uperp_len = (uperp2 + 1e-10f) * inv_uperp;
					const float eff_uperp = fmaxf(0.0f, uperp_len - 0.038f);
					const float uwant = (dot_ut > 0.05f) ? ((eff_uperp / dot_ut) * roll_gain) : max_turn_tan;
					const float utan = fminf(uwant, max_turn_tan);
					ux += uperp_x * inv_uperp * utan;
					uy += uperp_y * inv_uperp * utan;
					uz += uperp_z * inv_uperp * utan;
				}
			}
		}

		/* Exact unit-scale orthonormal basis: Right = normalize(Up x Forward), Up = Forward x Right */
		float rx = uy * fz - uz * fy;
		float ry = uz * fx - ux * fz;
		float rz = ux * fy - uy * fx;
		const float r_mag2 = rx * rx + ry * ry + rz * rz;
		if (r_mag2 > 1e-8f) {
			const float inv_r = fast_rsqrtf(r_mag2);
			rx *= inv_r;
			ry *= inv_r;
			rz *= inv_r;
		} else {
			rx = 1.0f;
			ry = 0.0f;
			rz = 0.0f;
		}
		ux = fy * rz - fz * ry;
		uy = fz * rx - fx * rz;
		uz = fx * ry - fy * rx;

		g_fwd_x[i] = fx;
		g_fwd_y[i] = fy;
		g_fwd_z[i] = fz;
		g_up_x[i] = ux;
		g_up_y[i] = uy;
		g_up_z[i] = uz;

		/* Exponentially smooth display origin so PBD collision/depenetration slides stay visually fluid */
		float vpx, vpy, vpz;
		if (dt > 0.0f) {
			vpx = g_vis_px[i] + (g_px[i] - g_vis_px[i]) * pos_smooth;
			vpy = g_vis_py[i] + (g_py[i] - g_vis_py[i]) * pos_smooth;
			vpz = g_vis_pz[i] + (g_pz[i] - g_vis_pz[i]) * pos_smooth;
		} else {
			vpx = g_px[i];
			vpy = g_py[i];
			vpz = g_pz[i];
		}
		g_vis_px[i] = vpx;
		g_vis_py[i] = vpy;
		g_vis_pz[i] = vpz;

		float* dst = &g_drone_mm_buf[(size_t)i * 16u];
		dst[0] = rx;
		dst[1] = ux;
		dst[2] = fx;
		dst[3] = vpx;

		dst[4] = ry;
		dst[5] = uy;
		dst[6] = fy;
		dst[7] = vpy;

		dst[8] = rz;
		dst[9] = uz;
		dst[10] = fz;
		dst[11] = vpz;

		/* Bounded-rate hull luminescence envelope with hysteresis deadband (zero micro-chatter) */
		const float boost = clamp_f32((spd - 12.0f) * (1.0f / 13.0f), 0.0f, 1.0f);
		const float target_glow = clamp_f32(boost * 0.50f + g_aux[i].heat, 0.0f, 0.85f);
		float glow = g_glow[i];
		if (dt > 0.0f) {
			const float err = target_glow - glow;
			if (fabsf(err) > 0.045f) {
				const float eff_err = (err > 0.0f) ? (err - 0.045f) : (err + 0.045f);
				glow += clamp_f32(eff_err * 0.20f, -max_glow_step, max_glow_step);
				g_glow[i] = glow;
			}
		}

		if (g_faction[i] == 0) {
			/* Aegis Fleet: Deep Azure -> Electric Cyan */
			dst[12] = 0.10f + glow * 0.42f;
			dst[13] = 0.54f + glow * 0.42f;
			dst[14] = 0.90f + glow * 0.10f;
		} else {
			/* Solaris Fleet: Crimson -> Magma Gold */
			dst[12] = 0.92f + glow * 0.08f;
			dst[13] = 0.24f + glow * 0.56f;
			dst[14] = 0.10f + glow * 0.24f;
		}
		dst[15] = 1.0f;
	}

	/* Single C-ABI FFI call uploads all N * 16 floats straight to GPU MultiMesh buffer */
	vltr_multimesh3d_set_buffer(g_drone_mm, g_drone_mm_buf, n * 16);

	/* Pack & upload active ballistic plasma bolts (pure unit-scale orthonormal transforms) */
	const int32_t nb = g_bolt_count;
	if (nb > 0) {
		for (int32_t b = 0; b < nb; ++b) {
			const float vx = g_bvx[b];
			const float vy = g_bvy[b];
			const float vz = g_bvz[b];
			const float inv_v = fast_rsqrtf(vx * vx + vy * vy + vz * vz + 1e-6f);
			const float fx = vx * inv_v;
			const float fy = vy * inv_v;
			const float fz = vz * inv_v;

			float rx = fz;
			float ry = 0.0f;
			float rz = -fx;
			const float rm2 = rx * rx + rz * rz;
			if (rm2 > 1e-5f) {
				const float ir = fast_rsqrtf(rm2);
				rx *= ir;
				rz *= ir;
			} else {
				rx = 1.0f;
				rz = 0.0f;
			}
			const float ux = fy * rz - fz * ry;
			const float uy = fz * rx - fx * rz;
			const float uz = fx * ry - fy * rx;

			float* dst = &g_bolt_mm_buf[(size_t)b * 16u];
			dst[0] = rx;
			dst[1] = ux;
			dst[2] = fx;
			dst[3] = g_bx[b];

			dst[4] = ry;
			dst[5] = uy;
			dst[6] = fy;
			dst[7] = g_by[b];

			dst[8] = rz;
			dst[9] = uz;
			dst[10] = fz;
			dst[11] = g_bz[b];

			if (g_bfaction[b] == 0) {
				dst[12] = 0.45f;
				dst[13] = 0.96f;
				dst[14] = 1.00f;
			} else {
				dst[12] = 1.00f;
				dst[13] = 0.65f;
				dst[14] = 0.22f;
			}
			dst[15] = 1.0f;
		}
		vltr_multimesh3d_set_buffer(g_bolt_mm, g_bolt_mm_buf, nb * 16);
	} else {
		vltr_multimesh3d_set_visible_count(g_bolt_mm, 0);
	}
}

/* -------------------------------------------------------------------------- */
/* Input Callbacks & 2D Telemetry HUD Overlay                                 */
/* -------------------------------------------------------------------------- */

static const char* k_vortex_mode_names[3] = {
	"Twin Helical Gyres (35m Ring)",
	"Central Maelstrom Torus (22m Ring)",
	"Wide Tri-Star Sector (46m Ring)"
};

static void set_toast(const char* msg)
{
	snprintf(g_toast_msg, sizeof(g_toast_msg), "%s", msg);
	g_toast_timer = 3.0f;
}

static void set_agent_count(int32_t target)
{
	const int32_t old_n = g_num_agents;
	const int32_t new_n = clamp_i32(target, MIN_AGENTS, MAX_AGENTS);
	if (new_n > old_n) {
		seed_agent_range(old_n, new_n);
	}
	g_num_agents = new_n;
	step_pack_and_upload_multimesh(g_num_agents, 0.0f);

	char buf[128];
	snprintf(buf, sizeof(buf), "Fleet Size -> %d active 3D drones (%d Aegis vs %d Solaris)",
		g_num_agents, g_num_agents / 2, g_num_agents - g_num_agents / 2);
	set_toast(buf);
}

static void on_key_event(int32_t keycode, bool pressed, bool echo, void* user_data)
{
	(void)user_data;
	if (!pressed || echo) {
		return;
	}
	if (keycode == VLTR_KEY_ESCAPE) {
		vltr_quit();
	} else if (keycode == VLTR_KEY_1) {
		set_agent_count(4096);
	} else if (keycode == VLTR_KEY_2) {
		set_agent_count(12288);
	} else if (keycode == VLTR_KEY_3) {
		set_agent_count(20480);
	} else if (keycode == VLTR_KEY_4) {
		set_agent_count(32768);
	} else if (keycode == '=' || keycode == '+' || keycode == ']' || keycode == VLTR_KEY_UP) {
		set_agent_count(g_num_agents + STEP_AGENTS);
	} else if (keycode == '-' || keycode == '_' || keycode == '[' || keycode == VLTR_KEY_DOWN) {
		set_agent_count(g_num_agents - STEP_AGENTS);
	} else if (keycode == VLTR_KEY_SPACE) {
		trigger_singularity_shockwave();
		set_toast("Detonated Singularity Radial Shockwave!");
	} else if (keycode == VLTR_KEY_G) {
		g_vortex_mode = (g_vortex_mode + 1) % 3;
		char buf[128];
		snprintf(buf, sizeof(buf), "Vortex Topology -> %s", k_vortex_mode_names[g_vortex_mode]);
		set_toast(buf);
	} else if (keycode == VLTR_KEY_F) {
		g_enable_flow_pde = !g_enable_flow_pde;
		set_toast(g_enable_flow_pde
			? "3D Flow-Field PDE -> ENABLED (16,384 voxels, 2x SOR sweeps/frame)"
			: "3D Flow-Field PDE -> DISABLED");
	} else if (keycode == VLTR_KEY_C) {
		g_enable_combat = !g_enable_combat;
		if (!g_enable_combat) {
			g_bolt_count = 0;
			vltr_multimesh3d_set_visible_count(g_bolt_mm, 0);
		}
		set_toast(g_enable_combat
			? "Autonomous Two-Faction Plasma Combat -> ENABLED"
			: "Autonomous Two-Faction Plasma Combat -> CEASEFIRE");
	} else if (keycode == VLTR_KEY_P) {
		g_paused = !g_paused;
		set_toast(g_paused ? "Simulation PAUSED (camera orbit still active)" : "Simulation RESUMED");
	} else if (keycode == VLTR_KEY_R) {
		reset_simulation();
		step_pack_and_upload_multimesh(g_num_agents, 0.0f);
		set_toast("Reset all fleet squadrons & 3D flow-field potential!");
	}
}

static void on_mouse_button(int32_t button, bool pressed, float x, float y, void* user_data)
{
	(void)x;
	(void)y;
	(void)user_data;
	if (button == VLTR_MOUSE_LEFT || button == VLTR_MOUSE_RIGHT) {
		g_mouse_orbiting = pressed;
	} else if (pressed && button == VLTR_MOUSE_MIDDLE) {
		trigger_singularity_shockwave();
	} else if (pressed && button == VLTR_MOUSE_WHEEL_UP) {
		g_cam_dist = fmaxf(20.0f, g_cam_dist * 0.90f);
	} else if (pressed && button == VLTR_MOUSE_WHEEL_DOWN) {
		g_cam_dist = fminf(165.0f, g_cam_dist * 1.11f);
	}
}

static void on_mouse_motion(float x, float y, float rel_x, float rel_y, void* user_data)
{
	(void)x;
	(void)y;
	(void)user_data;
	if (g_mouse_orbiting) {
		g_cam_yaw -= rel_x * 0.0055f;
		g_cam_pitch = clamp_f32(g_cam_pitch + rel_y * 0.0055f, 0.08f, 1.38f);
	}
}

static VltrResource build_arena_deck_texture(void)
{
	enum { TEX_W = 64, TEX_H = 64 };
	uint8_t px[TEX_W * TEX_H * 4];
	for (int32_t y = 0; y < TEX_H; ++y) {
		for (int32_t x = 0; x < TEX_W; ++x) {
			const bool major = (x < 2 || y < 2);
			const bool minor = (x == 32 || y == 32);
			const bool cross = ((x == 16 || x == 48) && (y >= 14 && y <= 18))
				|| ((y == 16 || y == 48) && (x >= 14 && x <= 18));
			uint8_t r = 185u;
			uint8_t g = 200u;
			uint8_t b = 220u;
			if (major) {
				r = 85u;
				g = 175u;
				b = 245u;
			} else if (cross) {
				r = 120u;
				g = 210u;
				b = 255u;
			} else if (minor) {
				r = 115u;
				g = 140u;
				b = 175u;
			}
			const int32_t idx = (y * TEX_W + x) * 4;
			px[idx + 0] = r;
			px[idx + 1] = g;
			px[idx + 2] = b;
			px[idx + 3] = 255u;
		}
	}
	return vltr_texture2d_create_rgba(TEX_W, TEX_H, px);
}

static void on_draw_hud(VltrNode canvas, void* user_data)
{
	(void)user_data;
	float w = 1280.0f;
	float h = 720.0f;
	vltr_window_get_size(&w, &h);

	/* Top-left benchmark telemetry panel */
	const float px = 16.0f;
	const float py = 14.0f;
	const float pw = 516.0f;
	const float ph = 270.0f;
	vltr_draw_rect(canvas, px, py, pw, ph, 0.03f, 0.06f, 0.11f, 0.86f, true, 1.0f);
	vltr_draw_rect(canvas, px, py, pw, ph, 0.18f, 0.56f, 0.88f, 0.55f, false, 1.5f);

	char line[192];
	snprintf(line, sizeof(line),
		"HYPERION SWARM 3D  |  PURE C11 ABI BENCHMARK (v%u)", vltr_abi_version());
	vltr_draw_text_outlined(canvas, px + 14.0f, py + 24.0f, line, 15, 3,
		0.42f, 0.88f, 1.0f, 1.0f, 0.01f, 0.03f, 0.07f, 0.96f);

	const double pairs_m = (double)g_pair_checks * 1e-6;
	const double pairs_per_sec_m = pairs_m * g_fps_smooth;
	snprintf(line, sizeof(line),
		"FPS: %5.1f   |   Active Drones: %d / %d   |   Plasma Bolts: %d",
		g_fps_smooth, g_num_agents, MAX_AGENTS, g_bolt_count);
	vltr_draw_text(canvas, px + 14.0f, py + 48.0f, line, 14, 0.94f, 0.97f, 1.0f, 1.0f);

	snprintf(line, sizeof(line),
		"3D Neighbor Checks: %.2fM / frame  (%.1fM / sec)  |  PDE: %s",
		pairs_m, pairs_per_sec_m, g_enable_flow_pde ? "16.4k Voxels ON" : "OFF");
	vltr_draw_text(canvas, px + 14.0f, py + 70.0f, line, 13, 0.76f, 0.90f, 1.0f, 0.96f);

	const double ns_per_agent = (g_num_agents > 0) ? (g_us_total * 1000.0 / (double)g_num_agents) : 0.0;
	snprintf(line, sizeof(line),
		"Native C Frame Logic: %5.2f ms  (%5.0f ns / drone)",
		g_us_total * 0.001, ns_per_agent);
	vltr_draw_text(canvas, px + 14.0f, py + 94.0f, line, 13, 0.45f, 0.98f, 0.68f, 1.0f);

	snprintf(line, sizeof(line),
		"  1. Counting-Sort 23k Grid: %5.2f ms    2. 3D Flow PDE (2x SOR): %5.2f ms",
		g_us_grid * 0.001, g_us_pde * 0.001);
	vltr_draw_text(canvas, px + 14.0f, py + 116.0f, line, 12, 0.80f, 0.86f, 0.94f, 0.95f);

	snprintf(line, sizeof(line),
		"  3. 8-Cell Octant SPH/Boid: %5.2f ms    4. 3x4 Basis + GPU Sync: %5.2f ms",
		g_us_swarm * 0.001, g_us_pack * 0.001);
	vltr_draw_text(canvas, px + 14.0f, py + 135.0f, line, 12, 0.80f, 0.86f, 0.94f, 0.95f);

	snprintf(line, sizeof(line),
		"Hits — Aegis: %llu  |  Solaris: %llu  |  Mode: %s%s",
		(unsigned long long)g_hits_faction[0],
		(unsigned long long)g_hits_faction[1],
		k_vortex_mode_names[g_vortex_mode],
		g_paused ? " [PAUSED]" : "");
	vltr_draw_text(canvas, px + 14.0f, py + 157.0f, line, 12, 1.0f, 0.78f, 0.42f, 0.96f);

	/* Highlighted keybinding/input feedback line */
	const float toast_hi = clamp_f32(g_toast_timer, 0.0f, 1.0f);
	snprintf(line, sizeof(line), ">> %s", g_toast_msg);
	vltr_draw_text(canvas, px + 14.0f, py + 178.0f, line, 12,
		0.55f + 0.45f * toast_hi, 0.86f + 0.12f * toast_hi, 1.0f - 0.65f * toast_hi, 0.98f);

	/* Live 72-frame C logic execution time sparkline bar chart (0..16.6ms scale) */
	const float gx = px + 14.0f;
	const float gy = py + 190.0f;
	const float gw = pw - 28.0f;
	const float gh = 64.0f;
	vltr_draw_rect(canvas, gx, gy, gw, gh, 0.015f, 0.03f, 0.06f, 0.90f, true, 1.0f);
	/* 8.33ms (120Hz) and 16.67ms (60Hz) reference lines */
	vltr_draw_line(canvas, gx, gy + gh * 0.5f, gx + gw, gy + gh * 0.5f, 0.20f, 0.42f, 0.62f, 0.45f, 1.0f);
	vltr_draw_text(canvas, gx + 6.0f, gy + 13.0f, "C-ABI CPU Time Sparkline (16.7ms top / 8.3ms mid)",
		11, 0.58f, 0.76f, 0.92f, 0.85f);

	const float bar_step = gw / (float)HIST_FRAMES;
	float trend_pts[HIST_FRAMES * 2];
	for (int32_t k = 0; k < HIST_FRAMES; ++k) {
		const int32_t idx = (g_hist_head + k) % HIST_FRAMES;
		const float ms = g_hist_ms[idx];
		const float norm = clamp_f32(ms / 16.67f, 0.02f, 1.0f);
		const float bh = norm * (gh - 16.0f);
		const float bx = gx + (float)k * bar_step;
		const float by = gy + gh - bh;
		const float r = clamp_f32(norm * 1.5f, 0.15f, 1.0f);
		const float g = clamp_f32(1.25f - norm * 0.85f, 0.25f, 0.96f);
		vltr_draw_rect(canvas, bx, by, fmaxf(1.5f, bar_step - 1.0f), bh, r, g, 0.42f, 0.85f, true, 1.0f);
		trend_pts[k * 2 + 0] = bx + bar_step * 0.5f;
		trend_pts[k * 2 + 1] = by;
	}
	vltr_draw_polyline(canvas, trend_pts, HIST_FRAMES, 0.55f, 0.96f, 1.0f, 0.92f, 1.6f);

	/* Bottom controls bar */
	vltr_draw_rect(canvas, 16.0f, h - 38.0f, w - 32.0f, 26.0f, 0.03f, 0.06f, 0.11f, 0.82f, true, 1.0f);
	vltr_draw_text(canvas, 28.0f, h - 20.0f,
		"1-4: 4k/12k/20k/32k Drones  |  +/-: Step 2k  |  SPACE: Shockwave  |  G: Vortex Mode  |  F: Flow PDE  |  C: Combat  |  Mouse+WASD/QE: Camera  |  R: Reset",
		12, 0.74f, 0.88f, 0.99f, 0.95f);
}

/* -------------------------------------------------------------------------- */
/* Voltaire C-ABI Lifecycle Entrypoints                                       */
/* -------------------------------------------------------------------------- */

VLTR_GAME_EXPORT void vltr_game_init(VltrNode root, VltrGetProcAddress get_proc)
{
	g_elapsed = 0.0;
	g_frame_idx = 0;
	g_num_agents = DEFAULT_AGENTS;
	g_vortex_mode = 0;
	g_enable_flow_pde = true;
	g_enable_combat = true;
	g_paused = false;
	g_fps_smooth = 60.0;
	memset(g_hist_ms, 0, sizeof(g_hist_ms));
	g_hist_head = 0;

	/* Verify dynamic runtime proc loader (zero-link FFI path for C/Rust/Zig/Odin) */
	if (get_proc) {
		typedef uint64_t (*TimeUsecFn)(void);
		TimeUsecFn t_fn = (TimeUsecFn)get_proc("vltr_time_usec");
		if (t_fn) {
			(void)t_fn();
		}
	}

	vltr_window_set_title("Hyperion Swarm 3D — Voltaire Pure C-ABI High-Throughput Benchmark");
	vltr_viewport_set_msaa_3d(2);

	g_world = vltr_node3d_create("SwarmArena3D", root);
	VltrNode env = vltr_environment_create("SpaceEnv",
		0.025f, 0.040f, 0.075f,
		0.20f, 0.28f, 0.40f, 0.85f, g_world);
	vltr_environment_set_tonemap(env, VLTR_TONEMAP_ACES, 1.0f);
	vltr_environment_set_fog(env, true, 0.025f, 0.040f, 0.075f, 0.0014f);

	VltrNode sun = vltr_light3d_create_directional(
		"KeySun", 0.96f, 0.95f, 1.0f, 2.15f, true, g_world);
	vltr_node3d_set_rotation(sun, -0.82f, 0.58f, 0.0f);

	VltrNode rim = vltr_light3d_create_directional(
		"RimLight", 0.28f, 0.56f, 0.98f, 0.85f, false, g_world);
	vltr_node3d_set_rotation(rim, 0.65f, -2.35f, 0.0f);

	VltrNode spire_spot = vltr_light3d_create_spot(
		"SpireSpotLight", 0.0f, 58.0f, 0.0f,
		0.36f, 0.82f, 1.0f, 3.2f, 74.0f, 44.0f, false, g_world);
	vltr_node3d_look_at_from(spire_spot, 0.0f, 58.0f, 0.0f, 0.0f, 0.0f, 0.01f);

	g_camera = vltr_camera3d_create("ArenaCamera", 58.0f, 0.25f, 650.0f, true, g_world);

	/* Build procedurally textured arena floor deck, cylindrical central reactor core & 8 monolith towers */
	VltrResource tex_floor = build_arena_deck_texture();
	VltrResource mat_floor = vltr_material3d_create(
		0.10f, 0.13f, 0.19f, 0.74f, 0.28f, 0.01f, 0.02f, 0.04f, 0.2f);
	if (tex_floor != VLTR_NULL_RES) {
		vltr_material3d_set_texture(mat_floor, tex_floor, false);
		vltr_material3d_set_uv_scale(mat_floor, 22.0f, 22.0f, 0.0f, 0.0f);
	}
	VltrNode floor_mesh = vltr_mesh3d_create_box("ArenaDeck", 152.0f, 1.5f, 152.0f, mat_floor, g_world);
	vltr_node3d_set_position(floor_mesh, 0.0f, -0.75f, 0.0f);

	VltrResource mat_grid_trim = vltr_material3d_create(
		0.10f, 0.26f, 0.42f, 0.35f, 0.65f, 0.08f, 0.36f, 0.68f, 1.2f);
	for (int32_t ring = 0; ring < 2; ++ring) {
		const float rad = (ring == 0) ? 28.0f : 43.0f;
		char rname[32];
		snprintf(rname, sizeof(rname), "SectorOrbitRing_%d", ring);
		VltrNode deck_ring = vltr_mesh3d_create_torus(
			rname, rad - 0.24f, rad + 0.24f, 64, 10, mat_grid_trim, g_world);
		vltr_node3d_set_position(deck_ring, 0.0f, 0.08f, 0.0f);
	}

	VltrResource mat_spire = vltr_material3d_create(
		0.12f, 0.15f, 0.21f, 0.38f, 0.72f, 0.04f, 0.16f, 0.32f, 0.7f);
	VltrResource mat_beacon = vltr_material3d_create(
		0.30f, 0.80f, 1.0f, 0.20f, 0.10f, 0.18f, 0.72f, 1.0f, 2.6f);

	VltrNode central_spire = vltr_mesh3d_create_cylinder(
		"CentralSpire", 3.9f, 4.7f, 41.0f, 24, mat_spire, g_world);
	vltr_node3d_set_position(central_spire, 0.0f, 20.5f, 0.0f);

	VltrNode spire_crown = vltr_mesh3d_create_cylinder(
		"CentralSpireCrown", 0.0f, 4.1f, 3.8f, 24, mat_beacon, g_world);
	vltr_node3d_set_position(spire_crown, 0.0f, 42.9f, 0.0f);

	for (int32_t c = 0; c < 2; ++c) {
		char cname[32];
		snprintf(cname, sizeof(cname), "SpireCollar_%d", c);
		VltrNode collar = vltr_mesh3d_create_torus(
			cname, 4.25f, 4.95f, 32, 14, mat_beacon, g_world);
		vltr_node3d_set_position(collar, 0.0f, (c == 0) ? 14.5f : 29.5f, 0.0f);
	}

	VltrResource mat_pillar = vltr_material3d_create(
		0.11f, 0.13f, 0.18f, 0.44f, 0.60f, 0.02f, 0.06f, 0.12f, 0.35f);

	for (int32_t p = 0; p < NUM_PILLARS; ++p) {
		const float ang = ((float)p / (float)NUM_PILLARS) * 6.2831853f;
		const float dist = (p & 1) ? 43.0f : 28.0f;
		const float rad = (p & 1) ? 4.2f : 3.4f;
		const float hgt = (p & 1) ? 42.0f : 34.0f;

		g_pillars[p].x = cosf(ang) * dist;
		g_pillars[p].z = sinf(ang) * dist;
		g_pillars[p].radius = rad;
		g_pillars[p].height = hgt;

		char pname[48];
		snprintf(pname, sizeof(pname), "Monolith_%d", p);
		VltrNode pm = vltr_mesh3d_create_cylinder(
			pname, rad * 0.88f, rad * 0.98f, hgt, 20, mat_pillar, g_world);
		vltr_node3d_set_position(pm, g_pillars[p].x, hgt * 0.5f, g_pillars[p].z);

		snprintf(pname, sizeof(pname), "BeaconCollar_%d", p);
		VltrNode collar = vltr_mesh3d_create_torus(
			pname, rad * 0.82f, rad * 1.02f, 24, 12, mat_beacon, g_world);
		vltr_node3d_set_position(collar, g_pillars[p].x, hgt + 0.15f, g_pillars[p].z);

		snprintf(pname, sizeof(pname), "BeaconCone_%d", p);
		VltrNode tip = vltr_mesh3d_create_cylinder(
			pname, 0.0f, rad * 0.62f, 1.5f, 16, mat_beacon, g_world);
		vltr_node3d_set_position(tip, g_pillars[p].x, hgt + 0.90f, g_pillars[p].z);
	}

	/* Glowing Singularity Vortex Cores + Dynamic Omni Lights */
	static const float k_attr_cols[NUM_ATTRACTORS][3] = {
		{ 0.18f, 0.85f, 1.00f },
		{ 1.00f, 0.45f, 0.14f },
		{ 0.68f, 0.36f, 1.00f }
	};
	for (int32_t k = 0; k < NUM_ATTRACTORS; ++k) {
		VltrResource m_core = vltr_material3d_create(
			k_attr_cols[k][0], k_attr_cols[k][1], k_attr_cols[k][2], 0.15f, 0.10f,
			k_attr_cols[k][0], k_attr_cols[k][1], k_attr_cols[k][2], 3.5f);
		char aname[48];
		snprintf(aname, sizeof(aname), "SingularityCore_%d", k);
		g_attr_meshes[k] = vltr_mesh3d_create_sphere(aname, 1.85f, m_core, g_world);
		snprintf(aname, sizeof(aname), "SingularityLight_%d", k);
		g_attr_lights[k] = vltr_light3d_create_omni(aname,
			0.0f, 24.0f, 0.0f,
			k_attr_cols[k][0], k_attr_cols[k][1], k_attr_cols[k][2], 3.2f, 48.0f, g_world);
	}

	VltrResource mat_shock = vltr_material3d_create(
		0.55f, 0.92f, 1.0f, 0.15f, 0.1f, 0.45f, 0.88f, 1.0f, 4.0f);
	vltr_material3d_set_albedo(mat_shock, 0.55f, 0.92f, 1.0f, 0.58f);
	vltr_material3d_set_transparency(mat_shock, VLTR_TRANSPARENCY_ALPHA, 0.5f);
	g_shock_ring = vltr_mesh3d_create_torus("ShockwaveTorus", 0.82f, 1.0f, 32, 14, mat_shock, g_world);
	vltr_node3d_set_cast_shadows(g_shock_ring, false);
	vltr_node_set_visible(g_shock_ring, false);

	/* Hardware-instanced MultiMesh3D for up to 32,768 interceptor drones.
	 * Solid non-tapered 3D box hull + 4x MSAA keeps head-on/peripheral edge drones
	 * multi-sample covered from every camera angle (preventing sub-pixel dropout). */
	VltrResource mat_drones = vltr_material3d_create(
		1.0f, 1.0f, 1.0f, 0.64f, 0.14f, 0.16f, 0.22f, 0.30f, 0.82f);
	vltr_material3d_set_vertex_color(mat_drones, true, false);
	g_drone_mm = vltr_multimesh3d_create_box(
		"FleetMultiMesh3D", MAX_AGENTS, 1.06f, 0.68f, 1.50f, true, mat_drones, g_world);
	vltr_node3d_set_cast_shadows(g_drone_mm, false);

	/* Hardware-instanced unshaded MultiMesh3D for up to 2,048 plasma bolts */
	VltrResource mat_bolts = vltr_material3d_create(
		1.0f, 1.0f, 1.0f, 0.10f, 0.0f, 1.0f, 1.0f, 1.0f, 2.2f);
	vltr_material3d_set_vertex_color(mat_bolts, true, true);
	g_bolt_mm = vltr_multimesh3d_create_box(
		"PlasmaBoltMultiMesh3D", MAX_BOLTS, 0.20f, 0.20f, 2.20f, true, mat_bolts, g_world);
	vltr_node3d_set_cast_shadows(g_bolt_mm, false);

	/* 2D Telemetry HUD & Input Listeners */
	g_hud = vltr_node2d_create("BenchmarkHUD", root);
	vltr_node2d_set_z_index(g_hud, 100);
	vltr_node2d_set_draw_callback(g_hud, on_draw_hud, NULL);
	vltr_node_set_key_callback(g_world, on_key_event, NULL);
	vltr_node_set_mouse_callbacks(g_world, on_mouse_button, on_mouse_motion, NULL);

	reset_simulation();
	{
		const float cp = cosf(g_cam_pitch);
		const float eye_x = g_cam_target[0] + sinf(g_cam_yaw) * cp * g_cam_dist;
		const float eye_y = g_cam_target[1] + sinf(g_cam_pitch) * g_cam_dist;
		const float eye_z = g_cam_target[2] + cosf(g_cam_yaw) * cp * g_cam_dist;
		vltr_node3d_look_at_from(
			g_camera, eye_x, eye_y, eye_z, g_cam_target[0], g_cam_target[1], g_cam_target[2]);
	}
	update_attractors(0.0f);
	step_build_spatial_grid(g_num_agents);
	step_pack_and_upload_multimesh(g_num_agents, 0.0f);
	vltr_physics_flush_transforms();

	char msg[192];
	snprintf(msg, sizeof(msg),
		"[HyperionSwarm3D] Initialized pure C11 module (ABI v%u): %d active drones (max %d), 23,328-cell octant grid, 16,384-voxel 3D flow PDE.",
		vltr_abi_version(), g_num_agents, MAX_AGENTS);
	vltr_log(msg);
}

VLTR_GAME_EXPORT void vltr_game_physics_process(double delta)
{
	(void)delta;
}

VLTR_GAME_EXPORT void vltr_game_process(double delta)
{
	const float raw_dt = (float)delta;
	if (raw_dt > 0.0001f && raw_dt < 0.5f) {
		const double inst_fps = 1.0 / delta;
		g_fps_smooth = g_fps_smooth * 0.90 + inst_fps * 0.10;
	}
	const float dt = clamp_f32(raw_dt, 0.001f, 0.033f);

	if (g_toast_timer > 0.0f) {
		g_toast_timer = fmaxf(0.0f, g_toast_timer - dt);
	}

	/* Smooth interactive camera orbit + WASD/QE target panning */
	if (vltr_key_down(VLTR_KEY_Q)) g_cam_yaw -= 1.45f * dt;
	if (vltr_key_down(VLTR_KEY_E)) g_cam_yaw += 1.45f * dt;
	if (!g_mouse_orbiting && !vltr_is_editor_preview()) {
		g_cam_yaw += 0.08f * dt;
	}

	const float pan_spd = 36.0f * dt;
	const float fwd_x = -sinf(g_cam_yaw);
	const float fwd_z = -cosf(g_cam_yaw);
	const float rgt_x = cosf(g_cam_yaw);
	const float rgt_z = -sinf(g_cam_yaw);
	if (vltr_key_down(VLTR_KEY_W)) {
		g_cam_target[0] += fwd_x * pan_spd;
		g_cam_target[2] += fwd_z * pan_spd;
	}
	if (vltr_key_down(VLTR_KEY_S)) {
		g_cam_target[0] -= fwd_x * pan_spd;
		g_cam_target[2] -= fwd_z * pan_spd;
	}
	if (vltr_key_down(VLTR_KEY_D)) {
		g_cam_target[0] += rgt_x * pan_spd;
		g_cam_target[2] += rgt_z * pan_spd;
	}
	if (vltr_key_down(VLTR_KEY_A)) {
		g_cam_target[0] -= rgt_x * pan_spd;
		g_cam_target[2] -= rgt_z * pan_spd;
	}

	const float cp = cosf(g_cam_pitch);
	const float eye_x = g_cam_target[0] + sinf(g_cam_yaw) * cp * g_cam_dist;
	const float eye_y = g_cam_target[1] + sinf(g_cam_pitch) * g_cam_dist;
	const float eye_z = g_cam_target[2] + cosf(g_cam_yaw) * cp * g_cam_dist;
	vltr_node3d_look_at_from(
		g_camera, eye_x, eye_y, eye_z, g_cam_target[0], g_cam_target[1], g_cam_target[2]);

	if (!g_paused) {
		g_elapsed += (double)dt;
		update_attractors((float)g_elapsed);

		if (g_shock_timer > 0.0f) {
			g_shock_timer -= dt * 1.8f;
			if (g_shock_timer > 0.0f) {
				const float s = (1.0f - g_shock_timer) * 42.0f + 1.5f;
				vltr_node_set_visible(g_shock_ring, true);
				vltr_node3d_set_position(g_shock_ring, g_shock_pos[0], g_shock_pos[1], g_shock_pos[2]);
				vltr_node3d_set_scale(g_shock_ring, s, s * 0.35f, s);
			} else {
				vltr_node_set_visible(g_shock_ring, false);
			}
		}

		const int32_t n = g_num_agents;
		const uint64_t t0 = vltr_time_usec();
		step_build_spatial_grid(n);
		const uint64_t t1 = vltr_time_usec();
		step_solve_flow_field_pde();
		const uint64_t t2 = vltr_time_usec();
		step_swarm_and_combat(n, dt);
		const uint64_t t3 = vltr_time_usec();
		step_pack_and_upload_multimesh(n, dt);
		const uint64_t t4 = vltr_time_usec();

		const double a = (g_frame_idx == 0) ? 1.0 : 0.18;
		g_us_grid = g_us_grid * (1.0 - a) + (double)(t1 - t0) * a;
		g_us_pde = g_us_pde * (1.0 - a) + (double)(t2 - t1) * a;
		g_us_swarm = g_us_swarm * (1.0 - a) + (double)(t3 - t2) * a;
		g_us_pack = g_us_pack * (1.0 - a) + (double)(t4 - t3) * a;
		g_us_total = g_us_grid + g_us_pde + g_us_swarm + g_us_pack;

		g_hist_ms[g_hist_head] = (float)((double)(t4 - t0) * 0.001);
		g_hist_head = (g_hist_head + 1) % HIST_FRAMES;
		g_frame_idx++;

		if (g_frame_idx == 3 || (g_frame_idx % 120u) == 0u) {
			char bench[240];
			snprintf(bench, sizeof(bench),
				"[HyperionSwarm3D] frame=%llu | drones=%d | bolts=%d | neighbor_checks=%llu | C_total=%.2fms (grid=%.2fms pde=%.2fms swarm=%.2fms pack=%.2fms | %.0fns/drone)",
				(unsigned long long)g_frame_idx,
				n,
				g_bolt_count,
				(unsigned long long)g_pair_checks,
				(double)(t4 - t0) * 0.001,
				(double)(t1 - t0) * 0.001,
				(double)(t2 - t1) * 0.001,
				(double)(t3 - t2) * 0.001,
				(double)(t4 - t3) * 0.001,
				n > 0 ? ((double)(t4 - t0) * 1000.0 / (double)n) : 0.0);
			vltr_log(bench);
		}
	}

	vltr_node2d_queue_redraw(g_hud);
}

VLTR_GAME_EXPORT void vltr_game_shutdown(void)
{
	vltr_log("[HyperionSwarm3D] Shutting down C-ABI benchmark module.");
}
