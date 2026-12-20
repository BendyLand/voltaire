/**************************************************************************/
/*  runtime_services.hh                                                   */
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
#ifndef MAIN_RUNTIME_SERVICES_HH
#define MAIN_RUNTIME_SERVICES_HH

#include "scene/main/scene_tree.hh"

// ---------------------------------------------------------------------------
// MainTimerSync & Performance Declarations
// ---------------------------------------------------------------------------

// Plain C struct describing one frame's process delta, fixed physics step count, and interpolation fraction.
struct MainFrameTime
{
	double process_step = 0.0;
	int physics_steps = 0;
	double interpolation_fraction = 0.0;
};

static inline void main_frame_time_clamp_process_step(
	MainFrameTime& r_ft, double min_process_step, double max_process_step)
{
	if (r_ft.process_step < min_process_step) {
		r_ft.process_step = min_process_step;
	} else if (r_ft.process_step > max_process_step) {
		r_ft.process_step = max_process_step;
	}
}

namespace MainTimerSync {
int64_t smooth_delta(int64_t p_delta);
void made_new_estimate();
void update_refresh_rate_estimator(int64_t p_delta);
bool fps_allows_smoothing(int64_t p_delta);

inline constexpr int MEASURE_FPS_OVER_NUM_FRAMES = 64;
inline int64_t _vsync_delta = 16666;
inline int64_t _leftover_time = 0;
inline int64_t _measurement_time = 0;
inline int64_t _measurement_frame_count = 0;
inline int64_t _measurement_end_frame = MEASURE_FPS_OVER_NUM_FRAMES;
inline int64_t _measurement_start_time = 0;
inline bool _measurement_allows_smoothing = true;
inline int32_t _estimated_fps = 0;
inline int32_t _hits_at_estimated = 0;
inline int32_t _hits_above_estimated = 0;
inline int32_t _hits_below_estimated = 0;
inline int32_t _hits_one_above_estimated = 0;
inline int32_t _hits_one_below_estimated = 0;
inline bool _estimate_complete = false;
inline bool _estimate_locked = false;
inline int64_t _estimator_total_delta = 0;
inline int32_t _estimator_delta_readings = 0;

inline uint64_t last_cpu_ticks_usec = 0;
inline uint64_t current_cpu_ticks_usec = 0;
inline double time_accum = 0;
inline double time_deficit = 0;

inline constexpr int CONTROL_STEPS = 12;
inline int accumulated_physics_steps[CONTROL_STEPS] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
inline int typical_physics_steps[CONTROL_STEPS] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
inline int fixed_fps = 0;

double get_physics_jitter_fix();
int get_average_physics_steps(double &p_min, double &p_max);
MainFrameTime advance_core(double p_physics_step, int p_physics_ticks_per_second, double p_process_step);
MainFrameTime advance_checked(double p_physics_step, int p_physics_ticks_per_second, double p_process_step);
double get_cpu_process_step();

void init(uint64_t p_cpu_ticks_usec);
void set_cpu_ticks_usec(uint64_t p_cpu_ticks_usec);
void set_fixed_fps(int p_fixed_fps);
MainFrameTime advance(double p_physics_step, int p_physics_ticks_per_second);
} // namespace MainTimerSync

template <typename T> class TypedArray;

namespace Performance
{
	inline bool _initialized = false;

	int _get_node_count();
	int _get_orphan_node_count();

	inline double _process_time = 0.0;
	inline double _physics_process_time = 0.0;
	inline double _navigation_process_time = 0.0;
	inline uint64_t _monitor_modification_time = 0;
	enum Monitor
	{
		TIME_FPS,
		TIME_PROCESS,
		TIME_PHYSICS_PROCESS,
		TIME_NAVIGATION_PROCESS,
		MEMORY_STATIC,
		MEMORY_STATIC_MAX,
		MEMORY_MESSAGE_BUFFER_MAX,
		OBJECT_COUNT,
		OBJECT_RESOURCE_COUNT,
		OBJECT_NODE_COUNT,
		OBJECT_ORPHAN_NODE_COUNT,
		RENDER_TOTAL_OBJECTS_IN_FRAME,
		RENDER_TOTAL_PRIMITIVES_IN_FRAME,
		RENDER_TOTAL_DRAW_CALLS_IN_FRAME,
		RENDER_VIDEO_MEM_USED,
		RENDER_TEXTURE_MEM_USED,
		RENDER_BUFFER_MEM_USED,
		PHYSICS_2D_ACTIVE_OBJECTS,
		PHYSICS_2D_COLLISION_PAIRS,
		PHYSICS_2D_ISLAND_COUNT,
		PHYSICS_3D_ACTIVE_OBJECTS,
		PHYSICS_3D_COLLISION_PAIRS,
		PHYSICS_3D_ISLAND_COUNT,
		AUDIO_OUTPUT_LATENCY,
		// Deprecated, use the 2D/3D specific ones instead.
		NAVIGATION_ACTIVE_MAPS,
		NAVIGATION_REGION_COUNT,
		NAVIGATION_AGENT_COUNT,
		NAVIGATION_LINK_COUNT,
		NAVIGATION_POLYGON_COUNT,
		NAVIGATION_EDGE_COUNT,
		NAVIGATION_EDGE_MERGE_COUNT,
		NAVIGATION_EDGE_CONNECTION_COUNT,
		NAVIGATION_EDGE_FREE_COUNT,
		NAVIGATION_OBSTACLE_COUNT,
		PIPELINE_COMPILATIONS_CANVAS,
		PIPELINE_COMPILATIONS_MESH,
		PIPELINE_COMPILATIONS_SURFACE,
		PIPELINE_COMPILATIONS_DRAW,
		PIPELINE_COMPILATIONS_SPECIALIZATION,
		NAVIGATION_2D_ACTIVE_MAPS,
		NAVIGATION_2D_REGION_COUNT,
		NAVIGATION_2D_AGENT_COUNT,
		NAVIGATION_2D_LINK_COUNT,
		NAVIGATION_2D_POLYGON_COUNT,
		NAVIGATION_2D_EDGE_COUNT,
		NAVIGATION_2D_EDGE_MERGE_COUNT,
		NAVIGATION_2D_EDGE_CONNECTION_COUNT,
		NAVIGATION_2D_EDGE_FREE_COUNT,
		NAVIGATION_2D_OBSTACLE_COUNT,
#ifndef _3D_DISABLED
		NAVIGATION_3D_ACTIVE_MAPS,
		NAVIGATION_3D_REGION_COUNT,
		NAVIGATION_3D_AGENT_COUNT,
		NAVIGATION_3D_LINK_COUNT,
		NAVIGATION_3D_POLYGON_COUNT,
		NAVIGATION_3D_EDGE_COUNT,
		NAVIGATION_3D_EDGE_MERGE_COUNT,
		NAVIGATION_3D_EDGE_CONNECTION_COUNT,
		NAVIGATION_3D_EDGE_FREE_COUNT,
		NAVIGATION_3D_OBSTACLE_COUNT,
#endif // _3D_DISABLED
		MONITOR_MAX
	};

	enum MonitorType
	{
		MONITOR_TYPE_QUANTITY,
		MONITOR_TYPE_MEMORY,
		MONITOR_TYPE_TIME,
		MONITOR_TYPE_PERCENTAGE,
	};

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return _initialized; }

	double get_monitor(Monitor p_monitor);
	String get_monitor_name(Monitor p_monitor);

	MonitorType get_monitor_type(Monitor p_monitor);

	void set_process_time(double p_pt);
	void set_physics_process_time(double p_pt);
	void set_navigation_process_time(double p_pt);

	uint64_t get_monitor_modification_time();
} // namespace Performance

#if defined(STEAMAPI_ENABLED)
namespace SteamTracker {
	void init();
	void shutdown();
} // namespace SteamTracker
#endif


#endif // MAIN_RUNTIME_SERVICES_HH
