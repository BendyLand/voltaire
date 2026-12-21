/**************************************************************************/
/*  navigation_servers.hh                                                 */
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

#include "servers/resources_visual.hh"

namespace NavigationEnums2D {

enum PathfindingAlgorithm {
	PATHFINDING_ALGORITHM_ASTAR = 0,
};

enum PathPostProcessing {
	PATH_POSTPROCESSING_CORRIDORFUNNEL = 0,
	PATH_POSTPROCESSING_EDGECENTERED,
	PATH_POSTPROCESSING_NONE,
};

enum PathSegmentType {
	PATH_SEGMENT_TYPE_REGION = 0,
	PATH_SEGMENT_TYPE_LINK
};

enum PathMetadataFlags {
	PATH_INCLUDE_NONE = 0,
	PATH_INCLUDE_TYPES = 1,
	PATH_INCLUDE_RIDS = 2,
	PATH_INCLUDE_OWNERS = 4,
	PATH_INCLUDE_ALL = PATH_INCLUDE_TYPES | PATH_INCLUDE_RIDS | PATH_INCLUDE_OWNERS
};

} // namespace NavigationEnums2D

namespace NavigationDefaults2D {

// Rasterization.

// Same as in 3D but larger since 1px is treated as 1m.
constexpr float NAV_MESH_CELL_SIZE = 1.0f; // Must match ProjectSettings default 2D cell_size.
constexpr float NAV_MESH_CELL_SIZE_MIN = 0.01f;
constexpr const char *const NAV_MESH_CELL_SIZE_HINT = "0.001,100,0.001,or_greater";

// Map.

constexpr float EDGE_CONNECTION_MARGIN = 1.0f;
constexpr float LINK_CONNECTION_RADIUS = 4.0f;
constexpr int path_search_max_polygons = 4096;

// Agent.

constexpr float AVOIDANCE_AGENT_RADIUS = 10.0;
constexpr float AVOIDANCE_AGENT_MAX_SPEED = 100.0;
constexpr float AVOIDANCE_AGENT_TIME_HORIZON_AGENTS = 1.0;
constexpr float AVOIDANCE_AGENT_TIME_HORIZON_OBSTACLES = 0.0;
constexpr int AVOIDANCE_AGENT_MAX_NEIGHBORS = 10;
constexpr float AVOIDANCE_AGENT_NEIGHBOR_DISTANCE = 500.0;

} // namespace NavigationDefaults2D

class NavigationPathQueryParameters2D final
{
	VOLTAIRE_REFCOUNT_BODY(NavigationPathQueryParameters2D)
public:
	enum PathfindingAlgorithm
	{
		PATHFINDING_ALGORITHM_ASTAR = NavigationEnums2D::PATHFINDING_ALGORITHM_ASTAR,
	};

	enum PathPostProcessing
	{
		PATH_POSTPROCESSING_CORRIDORFUNNEL = NavigationEnums2D::PATH_POSTPROCESSING_CORRIDORFUNNEL,
		PATH_POSTPROCESSING_EDGECENTERED = NavigationEnums2D::PATH_POSTPROCESSING_EDGECENTERED,
		PATH_POSTPROCESSING_NONE = NavigationEnums2D::PATH_POSTPROCESSING_NONE,
	};

	enum PathMetadataFlags
	{
		PATH_METADATA_INCLUDE_NONE = NavigationEnums2D::PathMetadataFlags::PATH_INCLUDE_NONE,
		PATH_METADATA_INCLUDE_TYPES = NavigationEnums2D::PathMetadataFlags::PATH_INCLUDE_TYPES,
		PATH_METADATA_INCLUDE_RIDS = NavigationEnums2D::PathMetadataFlags::PATH_INCLUDE_RIDS,
		PATH_METADATA_INCLUDE_OWNERS = NavigationEnums2D::PathMetadataFlags::PATH_INCLUDE_OWNERS,
		PATH_METADATA_INCLUDE_ALL = NavigationEnums2D::PathMetadataFlags::PATH_INCLUDE_ALL
	};

private:
	PathfindingAlgorithm pathfinding_algorithm = PATHFINDING_ALGORITHM_ASTAR;
	PathPostProcessing path_postprocessing = PATH_POSTPROCESSING_CORRIDORFUNNEL;
	RID map;
	Vector2 start_position;
	Vector2 target_position;
	uint32_t navigation_layers = 1;
	uint32_t metadata_flags = PATH_METADATA_INCLUDE_ALL;
	bool simplify_path = false;
	real_t simplify_epsilon = 0.0;

	LocalVector<RID> _excluded_regions;
	LocalVector<RID> _included_regions;

	float path_return_max_length = 0.0;
	float path_return_max_radius = 0.0;
	int path_search_max_polygons = NavigationDefaults2D::path_search_max_polygons;
	float path_search_max_distance = 0.0;

public:
	void set_pathfinding_algorithm(const PathfindingAlgorithm p_pathfinding_algorithm);
	PathfindingAlgorithm get_pathfinding_algorithm() const;

	void set_path_postprocessing(const PathPostProcessing p_path_postprocessing);
	PathPostProcessing get_path_postprocessing() const;

	void set_map(RID p_map);
	RID get_map() const;

	void set_start_position(const Vector2 p_start_position);
	Vector2 get_start_position() const;

	void set_target_position(const Vector2 p_target_position);
	Vector2 get_target_position() const;

	void set_navigation_layers(uint32_t p_navigation_layers);
	uint32_t get_navigation_layers() const;

	void set_metadata_flags(uint32_t p_flags);
	uint32_t get_metadata_flags() const;

	void set_simplify_path(bool p_enabled);
	bool get_simplify_path() const;

	void set_simplify_epsilon(real_t p_epsilon);
	real_t get_simplify_epsilon() const;

	void set_path_return_max_length(float p_length);
	float get_path_return_max_length() const;

	void set_path_return_max_radius(float p_radius);
	float get_path_return_max_radius() const;

	void set_path_search_max_polygons(int p_max_polygons);
	int get_path_search_max_polygons() const;

	void set_path_search_max_distance(float p_distance);
	float get_path_search_max_distance() const;
};

class NavigationPathQueryResult2D final
{
	VOLTAIRE_REFCOUNT_BODY(NavigationPathQueryResult2D)
private:
	Vector<Vector2> path;
	Vector<int32_t> path_types;
	Vector<int64_t> path_owner_ids;
	float path_length = 0.0;

public:
	enum PathSegmentType
	{
		PATH_SEGMENT_TYPE_REGION = NavigationEnums2D::PathSegmentType::PATH_SEGMENT_TYPE_REGION,
		PATH_SEGMENT_TYPE_LINK = NavigationEnums2D::PathSegmentType::PATH_SEGMENT_TYPE_LINK,
	};

	void set_path(const Vector<Vector2>& p_path);
	const Vector<Vector2>& get_path() const;

	void set_path_types(const Vector<int32_t>& p_path_types);
	const Vector<int32_t>& get_path_types() const;

	void set_path_owner_ids(const Vector<int64_t>& p_path_owner_ids);
	const Vector<int64_t>& get_path_owner_ids() const;

	void set_path_length(float p_length);
	float get_path_length() const;

	void reset();

	void set_data(const LocalVector<Vector2>& p_path, const LocalVector<int32_t>& p_path_types,
		const LocalVector<RID>& p_path_rids, const LocalVector<int64_t>& p_path_owner_ids);
};

namespace NavigationServer2D
{
	inline BinaryMutex _thread_safe_mutex;
	enum ProcessInfo
	{
		INFO_ACTIVE_MAPS,
		INFO_REGION_COUNT,
		INFO_AGENT_COUNT,
		INFO_LINK_COUNT,
		INFO_POLYGON_COUNT,
		INFO_EDGE_COUNT,
		INFO_EDGE_MERGE_COUNT,
		INFO_EDGE_CONNECTION_COUNT,
		INFO_EDGE_FREE_COUNT,
		INFO_OBSTACLE_COUNT,
	};
	inline bool _initialized = false;
	inline bool active = true;
	inline bool debug_enabled = false;

#ifdef DEBUG_ENABLED
	inline bool debug_navigation_enable_agent_radius = false;
	inline bool debug_navigation_enable_obstacles = false;
	inline bool debug_dirty = true;
	inline bool debug_navigation_enabled = false;
	inline bool navigation_debug_dirty = true;
	inline bool debug_avoidance_enabled = false;
	inline bool avoidance_debug_dirty = true;

	inline Color debug_navigation_edge_connection_color = Color(1.0, 0.0, 1.0, 1.0);
	inline Color debug_navigation_geometry_edge_color = Color(0.5, 1.0, 1.0, 1.0);
	inline Color debug_navigation_geometry_face_color = Color(0.5, 1.0, 1.0, 0.4);
	inline Color debug_navigation_geometry_edge_disabled_color = Color(0.5, 0.5, 0.5, 1.0);
	inline Color debug_navigation_geometry_face_disabled_color = Color(0.5, 0.5, 0.5, 0.4);
	inline Color debug_navigation_link_connection_color = Color(1.0, 0.5, 1.0, 1.0);
	inline Color debug_navigation_link_connection_disabled_color = Color(0.5, 0.5, 0.5, 1.0);
	inline Color debug_navigation_agent_path_color = Color(1.0, 0.0, 0.0, 1.0);

	inline real_t debug_navigation_agent_path_point_size = 4.0;

	inline Color debug_navigation_avoidance_agents_radius_color = Color(1.0, 1.0, 0.0, 0.25);
	inline Color debug_navigation_avoidance_obstacles_radius_color = Color(1.0, 0.5, 0.0, 0.25);

	inline Color debug_navigation_avoidance_static_obstacle_pushin_face_color =
		Color(1.0, 0.0, 0.0, 0.0);
	inline Color debug_navigation_avoidance_static_obstacle_pushout_face_color =
		Color(1.0, 1.0, 0.0, 0.5);
	inline Color debug_navigation_avoidance_static_obstacle_pushin_edge_color =
		Color(1.0, 0.0, 0.0, 1.0);
	inline Color debug_navigation_avoidance_static_obstacle_pushout_edge_color =
		Color(1.0, 1.0, 0.0, 1.0);

	inline bool debug_navigation_enable_edge_connections = true;
	inline bool debug_navigation_enable_edge_lines = true;
	inline bool debug_navigation_enable_geometry_face_random_color = true;
	inline bool debug_navigation_enable_link_connections = true;
	inline bool debug_navigation_enable_agent_paths = true;

	inline bool debug_navigation_avoidance_enable_agents_radius = true;
	inline bool debug_navigation_avoidance_enable_obstacles_radius = true;
	inline bool debug_navigation_avoidance_enable_obstacles_static = true;
#endif // DEBUG_ENABLED

	/* SERVER LIFECYCLE */

	void initialize();
	void finalize();

	inline bool is_initialized() { return _initialized; }

	void set_active(bool p_active);
	void sync();
	void process(double p_delta_time);
	void physics_process(double p_delta_time);
	void free_rid(RID p_rid);

	int get_process_info(ProcessInfo p_info);

	/* MAP API */

	RID map_create();
	void map_set_active(RID p_map, bool p_active);
	bool map_is_active(RID p_map);

	void map_set_cell_size(RID p_map, real_t p_cell_size);
	real_t map_get_cell_size(RID p_map);

	void map_set_merge_rasterizer_cell_scale(RID p_map, float p_value);
	float map_get_merge_rasterizer_cell_scale(RID p_map);

	void map_set_use_edge_connections(RID p_map, bool p_enabled);
	bool map_get_use_edge_connections(RID p_map);

	void map_set_edge_connection_margin(RID p_map, real_t p_connection_margin);
	real_t map_get_edge_connection_margin(RID p_map);

	void map_set_link_connection_radius(RID p_map, real_t p_connection_radius);
	real_t map_get_link_connection_radius(RID p_map);

	Vector<Vector2> map_get_path(RID p_map, Vector2 p_origin, Vector2 p_destination,
		bool p_optimize, uint32_t p_navigation_layers = 1);
	Vector2 map_get_closest_point(RID p_map, const Vector2& p_point);
	RID map_get_closest_point_owner(RID p_map, const Vector2& p_point);

	void map_force_update(RID p_map);
	uint32_t map_get_iteration_id(RID p_map);

	void map_set_use_async_iterations(RID p_map, bool p_enabled);
	bool map_get_use_async_iterations(RID p_map);

	Vector2 map_get_random_point(RID p_map, uint32_t p_navigation_layers, bool p_uniformly);

	/* REGION API */

	RID region_create();
	uint32_t region_get_iteration_id(RID p_region);

	void region_set_use_async_iterations(RID p_region, bool p_enabled);
	bool region_get_use_async_iterations(RID p_region);

	void region_set_enabled(RID p_region, bool p_enabled);
	bool region_get_enabled(RID p_region);

	void region_set_use_edge_connections(RID p_region, bool p_enabled);
	bool region_get_use_edge_connections(RID p_region);

	void region_set_enter_cost(RID p_region, real_t p_enter_cost);
	real_t region_get_enter_cost(RID p_region);

	void region_set_travel_cost(RID p_region, real_t p_travel_cost);
	real_t region_get_travel_cost(RID p_region);

	bool region_owns_point(RID p_region, const Vector2& p_point);

	void region_set_map(RID p_region, RID p_map);
	RID region_get_map(RID p_region);

	void region_set_navigation_layers(RID p_region, uint32_t p_navigation_layers);
	uint32_t region_get_navigation_layers(RID p_region);

	void region_set_transform(RID p_region, Transform2D p_transform);
	Transform2D region_get_transform(RID p_region);

	void region_set_navigation_polygon(
		RID p_region, Ref<NavigationPolygon> p_navigation_polygon);

	int region_get_connections_count(RID p_region);
	Vector2 region_get_connection_pathway_start(RID p_region, int p_connection_id);
	Vector2 region_get_connection_pathway_end(RID p_region, int p_connection_id);

	Vector2 region_get_closest_point(RID p_region, const Vector2& p_point);
	Vector2 region_get_random_point(
		RID p_region, uint32_t p_navigation_layers, bool p_uniformly);
	Rect2 region_get_bounds(RID p_region);

	/* LINK API */

	RID link_create();
	uint32_t link_get_iteration_id(RID p_link);

	void link_set_map(RID p_link, RID p_map);
	RID link_get_map(RID p_link);

	void link_set_enabled(RID p_link, bool p_enabled);
	bool link_get_enabled(RID p_link);

	void link_set_bidirectional(RID p_link, bool p_bidirectional);
	bool link_is_bidirectional(RID p_link);

	void link_set_navigation_layers(RID p_link, uint32_t p_navigation_layers);
	uint32_t link_get_navigation_layers(RID p_link);

	void link_set_start_position(RID p_link, Vector2 p_position);
	Vector2 link_get_start_position(RID p_link);

	void link_set_end_position(RID p_link, Vector2 p_position);
	Vector2 link_get_end_position(RID p_link);

	void link_set_enter_cost(RID p_link, real_t p_enter_cost);
	real_t link_get_enter_cost(RID p_link);

	void link_set_travel_cost(RID p_link, real_t p_travel_cost);
	real_t link_get_travel_cost(RID p_link);

	/* AGENT API */

	RID agent_create();

	void agent_set_map(RID p_agent, RID p_map);
	RID agent_get_map(RID p_agent);

	void agent_set_paused(RID p_agent, bool p_paused);
	bool agent_get_paused(RID p_agent);

	void agent_set_avoidance_enabled(RID p_agent, bool p_enabled);
	bool agent_get_avoidance_enabled(RID p_agent);

	void agent_set_neighbor_distance(RID p_agent, real_t p_distance);
	real_t agent_get_neighbor_distance(RID p_agent);

	void agent_set_max_neighbors(RID p_agent, int p_count);
	int agent_get_max_neighbors(RID p_agent);

	void agent_set_time_horizon_agents(RID p_agent, real_t p_time_horizon);
	real_t agent_get_time_horizon_agents(RID p_agent);

	void agent_set_time_horizon_obstacles(RID p_agent, real_t p_time_horizon);
	real_t agent_get_time_horizon_obstacles(RID p_agent);

	void agent_set_radius(RID p_agent, real_t p_radius);
	real_t agent_get_radius(RID p_agent);

	void agent_set_max_speed(RID p_agent, real_t p_max_speed);
	real_t agent_get_max_speed(RID p_agent);

	void agent_set_velocity_forced(RID p_agent, Vector2 p_velocity);
	void agent_set_velocity(RID p_agent, Vector2 p_velocity);
	Vector2 agent_get_velocity(RID p_agent);

	void agent_set_position(RID p_agent, Vector2 p_position);
	Vector2 agent_get_position(RID p_agent);

	bool agent_is_map_changed(RID p_agent);
	bool agent_has_avoidance_callback(RID p_agent);

	void agent_set_avoidance_layers(RID p_agent, uint32_t p_layers);
	uint32_t agent_get_avoidance_layers(RID p_agent);

	void agent_set_avoidance_mask(RID p_agent, uint32_t p_mask);
	uint32_t agent_get_avoidance_mask(RID p_agent);

	void agent_set_avoidance_priority(RID p_agent, real_t p_priority);
	real_t agent_get_avoidance_priority(RID p_agent);

	/* OBSTACLE API */

	RID obstacle_create();

	void obstacle_set_avoidance_enabled(RID p_obstacle, bool p_enabled);
	bool obstacle_get_avoidance_enabled(RID p_obstacle);

	void obstacle_set_map(RID p_obstacle, RID p_map);
	RID obstacle_get_map(RID p_obstacle);

	void obstacle_set_paused(RID p_obstacle, bool p_paused);
	bool obstacle_get_paused(RID p_obstacle);

	void obstacle_set_radius(RID p_obstacle, real_t p_radius);
	real_t obstacle_get_radius(RID p_obstacle);

	void obstacle_set_velocity(RID p_obstacle, Vector2 p_velocity);
	Vector2 obstacle_get_velocity(RID p_obstacle);

	void obstacle_set_position(RID p_obstacle, Vector2 p_position);
	Vector2 obstacle_get_position(RID p_obstacle);

	void obstacle_set_vertices(RID p_obstacle, const Vector<Vector2>& p_vertices);
	Vector<Vector2> obstacle_get_vertices(RID p_obstacle);

	void obstacle_set_avoidance_layers(RID p_obstacle, uint32_t p_layers);
	uint32_t obstacle_get_avoidance_layers(RID p_obstacle);

	/* PATH QUERY & UTILITIES */

	void query_path(const Ref<NavigationPathQueryParameters2D>& p_query_parameters,
		Ref<NavigationPathQueryResult2D> p_query_result);
	Vector<Vector2> simplify_path(const Vector<Vector2>& p_path, real_t p_epsilon);

	/* DEBUG API */

	void set_debug_enabled(bool p_enabled);
	bool get_debug_enabled();

#ifdef DEBUG_ENABLED
	void set_debug_navigation_enabled(bool p_enabled);
	bool get_debug_navigation_enabled();

	void set_debug_avoidance_enabled(bool p_enabled);
	bool get_debug_avoidance_enabled();

	void set_debug_navigation_edge_connection_color(const Color& p_color);
	Color get_debug_navigation_edge_connection_color();

	void set_debug_navigation_geometry_face_color(const Color& p_color);
	Color get_debug_navigation_geometry_face_color();

	void set_debug_navigation_geometry_face_disabled_color(const Color& p_color);
	Color get_debug_navigation_geometry_face_disabled_color();

	void set_debug_navigation_geometry_edge_color(const Color& p_color);
	Color get_debug_navigation_geometry_edge_color();

	void set_debug_navigation_enable_obstacles(bool p_enable);
	bool get_debug_navigation_enable_obstacles();

	void set_debug_navigation_geometry_edge_disabled_color(const Color& p_color);
	Color get_debug_navigation_geometry_edge_disabled_color();

	void set_debug_navigation_link_connection_color(const Color& p_color);
	Color get_debug_navigation_link_connection_color();

	void set_debug_navigation_link_connection_disabled_color(const Color& p_color);
	Color get_debug_navigation_link_connection_disabled_color();

	void set_debug_navigation_enable_edge_connections(bool p_value);
	bool get_debug_navigation_enable_edge_connections();

	void set_debug_navigation_enable_geometry_face_random_color(bool p_value);
	bool get_debug_navigation_enable_geometry_face_random_color();

	void set_debug_navigation_enable_link_connections(bool p_enable);
	bool get_debug_navigation_enable_link_connections();

	void set_debug_navigation_enable_edge_lines(bool p_value);
	bool get_debug_navigation_enable_edge_lines();

	void set_debug_navigation_agent_path_color(const Color& p_color);
	Color get_debug_navigation_agent_path_color();

	void set_debug_navigation_enable_agent_radius(bool p_enable);
	bool get_debug_navigation_enable_agent_radius();

	void set_debug_navigation_enable_agent_paths(bool p_value);
	bool get_debug_navigation_enable_agent_paths();

	void set_debug_navigation_agent_path_point_size(real_t p_point_size);
	real_t get_debug_navigation_agent_path_point_size();

	void set_debug_navigation_avoidance_enable_agents_radius(bool p_value);
	bool get_debug_navigation_avoidance_enable_agents_radius();

	void set_debug_navigation_avoidance_enable_obstacles_radius(bool p_value);
	bool get_debug_navigation_avoidance_enable_obstacles_radius();

	void set_debug_navigation_avoidance_agents_radius_color(const Color& p_color);
	Color get_debug_navigation_avoidance_agents_radius_color();

	void set_debug_navigation_avoidance_obstacles_radius_color(const Color& p_color);
	Color get_debug_navigation_avoidance_obstacles_radius_color();

	void set_debug_navigation_avoidance_static_obstacle_pushin_face_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushin_face_color();

	void set_debug_navigation_avoidance_static_obstacle_pushout_face_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushout_face_color();

	void set_debug_navigation_avoidance_static_obstacle_pushin_edge_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushin_edge_color();

	void set_debug_navigation_avoidance_static_obstacle_pushout_edge_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushout_edge_color();

	void set_debug_navigation_avoidance_enable_obstacles_static(bool p_value);
	bool get_debug_navigation_avoidance_enable_obstacles_static();
#endif // DEBUG_ENABLED

	/* LIFECYCLE DISALLOWANCE */
} // namespace NavigationServer2D


// This file contains Heap which is used by both 2D and 3D navigation.


#ifdef CLIPPER2_ENABLED


namespace NavMeshGenerator2D
{
	inline bool _initialized = false;

	extern Mutex baking_navmesh_mutex;
	extern Mutex generator_task_mutex;

	extern bool use_threads;
	extern bool baking_use_multiple_threads;
	extern bool baking_use_high_priority_threads;

	enum TaskStatus
	{
		BAKING_STARTED,
		BAKING_FINISHED,
		BAKING_FAILED,
		CALLBACK_DISPATCHED,
		CALLBACK_FAILED,
	};
	using NavMeshGeneratorTask2D = Pair<Pair<Ref<NavigationPolygon>, Ref<NavigationMeshSourceGeometryData2D>>, TaskStatus>;

	void generator_thread_bake(void* p_arg);

	extern HashSet<Ref<NavigationPolygon>> baking_navmeshes;

	void generator_bake_from_source_geometry_data(Ref<NavigationPolygon> p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data);

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return _initialized; }

	void sync();
	void cleanup();
	void finish();

	bool is_baking(Ref<NavigationPolygon> p_navigation_polygon);
} // namespace NavMeshGenerator2D

#endif // CLIPPER2_ENABLED

namespace NavigationEnums3D {

enum PathfindingAlgorithm {
	PATHFINDING_ALGORITHM_ASTAR = 0,
};

enum PathPostProcessing {
	PATH_POSTPROCESSING_CORRIDORFUNNEL = 0,
	PATH_POSTPROCESSING_EDGECENTERED,
	PATH_POSTPROCESSING_NONE,
};

enum PathSegmentType {
	PATH_SEGMENT_TYPE_REGION = 0,
	PATH_SEGMENT_TYPE_LINK
};

enum PathMetadataFlags {
	PATH_INCLUDE_NONE = 0,
	PATH_INCLUDE_TYPES = 1,
	PATH_INCLUDE_RIDS = 2,
	PATH_INCLUDE_OWNERS = 4,
	PATH_INCLUDE_ALL = PATH_INCLUDE_TYPES | PATH_INCLUDE_RIDS | PATH_INCLUDE_OWNERS
};

} // namespace NavigationEnums3D

namespace NavigationDefaults3D {

// Rasterization.

// To find the polygons edges the vertices are displaced in a grid where
// each cell has the following cell_size and cell_height.
constexpr float NAV_MESH_CELL_HEIGHT = 0.25f; // Must match ProjectSettings default 3D cell_height and NavigationMesh cell_height.
constexpr float NAV_MESH_CELL_SIZE = 0.25f; // Must match ProjectSettings default 3D cell_size and NavigationMesh cell_size.
constexpr float NAV_MESH_CELL_SIZE_MIN = 0.01f;
constexpr const char *const NAV_MESH_CELL_SIZE_HINT = "0.001,100,0.001,or_greater";

// Map.

constexpr float EDGE_CONNECTION_MARGIN = 0.25f;
constexpr float LINK_CONNECTION_RADIUS = 1.0f;
constexpr int path_search_max_polygons = 4096;

// Agent.

constexpr float AVOIDANCE_AGENT_HEIGHT = 1.0;
constexpr float AVOIDANCE_AGENT_RADIUS = 0.5;
constexpr float AVOIDANCE_AGENT_MAX_SPEED = 10.0;
constexpr float AVOIDANCE_AGENT_TIME_HORIZON_AGENTS = 1.0;
constexpr float AVOIDANCE_AGENT_TIME_HORIZON_OBSTACLES = 0.0;
constexpr int AVOIDANCE_AGENT_MAX_NEIGHBORS = 10;
constexpr float AVOIDANCE_AGENT_NEIGHBOR_DISTANCE = 50.0;

} // namespace NavigationDefaults3D

class NavigationPathQueryParameters3D final
{
	VOLTAIRE_REFCOUNT_BODY(NavigationPathQueryParameters3D)
public:
	enum PathfindingAlgorithm
	{
		PATHFINDING_ALGORITHM_ASTAR = NavigationEnums3D::PATHFINDING_ALGORITHM_ASTAR,
	};

	enum PathPostProcessing
	{
		PATH_POSTPROCESSING_CORRIDORFUNNEL = NavigationEnums3D::PATH_POSTPROCESSING_CORRIDORFUNNEL,
		PATH_POSTPROCESSING_EDGECENTERED = NavigationEnums3D::PATH_POSTPROCESSING_EDGECENTERED,
		PATH_POSTPROCESSING_NONE = NavigationEnums3D::PATH_POSTPROCESSING_NONE,
	};

	enum PathMetadataFlags
	{
		PATH_METADATA_INCLUDE_NONE = NavigationEnums3D::PathMetadataFlags::PATH_INCLUDE_NONE,
		PATH_METADATA_INCLUDE_TYPES = NavigationEnums3D::PathMetadataFlags::PATH_INCLUDE_TYPES,
		PATH_METADATA_INCLUDE_RIDS = NavigationEnums3D::PathMetadataFlags::PATH_INCLUDE_RIDS,
		PATH_METADATA_INCLUDE_OWNERS = NavigationEnums3D::PathMetadataFlags::PATH_INCLUDE_OWNERS,
		PATH_METADATA_INCLUDE_ALL = NavigationEnums3D::PathMetadataFlags::PATH_INCLUDE_ALL
	};

private:
	PathfindingAlgorithm pathfinding_algorithm = PATHFINDING_ALGORITHM_ASTAR;
	PathPostProcessing path_postprocessing = PATH_POSTPROCESSING_CORRIDORFUNNEL;
	RID map;
	Vector3 start_position;
	Vector3 target_position;
	uint32_t navigation_layers = 1;
	uint32_t metadata_flags = PATH_METADATA_INCLUDE_ALL;
	bool simplify_path = false;
	real_t simplify_epsilon = 0.0;

	LocalVector<RID> _excluded_regions;
	LocalVector<RID> _included_regions;

	float path_return_max_length = 0.0;
	float path_return_max_radius = 0.0;
	int path_search_max_polygons = NavigationDefaults3D::path_search_max_polygons;
	float path_search_max_distance = 0.0;

public:
	void set_pathfinding_algorithm(const PathfindingAlgorithm p_pathfinding_algorithm);
	PathfindingAlgorithm get_pathfinding_algorithm() const;

	void set_path_postprocessing(const PathPostProcessing p_path_postprocessing);
	PathPostProcessing get_path_postprocessing() const;

	void set_map(RID p_map);
	RID get_map() const;

	void set_start_position(Vector3 p_start_position);
	Vector3 get_start_position() const;

	void set_target_position(Vector3 p_target_position);
	Vector3 get_target_position() const;

	void set_navigation_layers(uint32_t p_navigation_layers);
	uint32_t get_navigation_layers() const;

	void set_metadata_flags(uint32_t p_flags);
	uint32_t get_metadata_flags() const;

	void set_simplify_path(bool p_enabled);
	bool get_simplify_path() const;

	void set_simplify_epsilon(real_t p_epsilon);
	real_t get_simplify_epsilon() const;

	void set_path_return_max_length(float p_length);
	float get_path_return_max_length() const;

	void set_path_return_max_radius(float p_radius);
	float get_path_return_max_radius() const;

	void set_path_search_max_polygons(int p_max_polygons);
	int get_path_search_max_polygons() const;

	void set_path_search_max_distance(float p_distance);
	float get_path_search_max_distance() const;
};

class NavigationPathQueryResult3D final
{
	VOLTAIRE_REFCOUNT_BODY(NavigationPathQueryResult3D)
private:
	Vector<Vector3> path;
	Vector<int32_t> path_types;
	Vector<int64_t> path_owner_ids;
	float path_length = 0.0;

public:
	enum PathSegmentType
	{
		PATH_SEGMENT_TYPE_REGION = NavigationEnums3D::PathSegmentType::PATH_SEGMENT_TYPE_REGION,
		PATH_SEGMENT_TYPE_LINK = NavigationEnums3D::PathSegmentType::PATH_SEGMENT_TYPE_LINK,
	};

	void set_path(const Vector<Vector3>& p_path);
	const Vector<Vector3>& get_path() const;

	void set_path_types(const Vector<int32_t>& p_path_types);
	const Vector<int32_t>& get_path_types() const;

	void set_path_owner_ids(const Vector<int64_t>& p_path_owner_ids);
	const Vector<int64_t>& get_path_owner_ids() const;

	void set_path_length(float p_length);
	float get_path_length() const;

	void reset();

	void set_data(const LocalVector<Vector3>& p_path, const LocalVector<int32_t>& p_path_types,
		const LocalVector<RID>& p_path_rids, const LocalVector<int64_t>& p_path_owner_ids);
};

namespace NavigationServer3D
{
	inline BinaryMutex _thread_safe_mutex;
	enum ProcessInfo
	{
		INFO_ACTIVE_MAPS,
		INFO_REGION_COUNT,
		INFO_AGENT_COUNT,
		INFO_LINK_COUNT,
		INFO_POLYGON_COUNT,
		INFO_EDGE_COUNT,
		INFO_EDGE_MERGE_COUNT,
		INFO_EDGE_CONNECTION_COUNT,
		INFO_EDGE_FREE_COUNT,
		INFO_OBSTACLE_COUNT,
	};
	inline bool _initialized = false;
	inline bool active = true;
	inline bool debug_enabled = false;

#ifdef DEBUG_ENABLED
	inline bool debug_dirty = true;
	inline bool debug_navigation_enabled = false;
	inline bool navigation_debug_dirty = true;
	inline bool debug_avoidance_enabled = false;
	inline bool avoidance_debug_dirty = true;

	inline Color debug_navigation_edge_connection_color = Color(1.0, 0.0, 1.0, 1.0);
	inline Color debug_navigation_geometry_edge_color = Color(0.5, 1.0, 1.0, 1.0);
	inline Color debug_navigation_geometry_face_color = Color(0.5, 1.0, 1.0, 0.4);
	inline Color debug_navigation_geometry_edge_disabled_color = Color(0.5, 0.5, 0.5, 1.0);
	inline Color debug_navigation_geometry_face_disabled_color = Color(0.5, 0.5, 0.5, 0.4);
	inline Color debug_navigation_link_connection_color = Color(1.0, 0.5, 1.0, 1.0);
	inline Color debug_navigation_link_connection_disabled_color = Color(0.5, 0.5, 0.5, 1.0);
	inline Color debug_navigation_agent_path_color = Color(1.0, 0.0, 0.0, 1.0);

	inline real_t debug_navigation_agent_path_point_size = 4.0;

	inline Color debug_navigation_avoidance_agents_radius_color = Color(1.0, 1.0, 0.0, 0.25);
	inline Color debug_navigation_avoidance_obstacles_radius_color = Color(1.0, 0.5, 0.0, 0.25);

	inline Color debug_navigation_avoidance_static_obstacle_pushin_face_color =
		Color(1.0, 0.0, 0.0, 0.0);
	inline Color debug_navigation_avoidance_static_obstacle_pushout_face_color =
		Color(1.0, 1.0, 0.0, 0.5);
	inline Color debug_navigation_avoidance_static_obstacle_pushin_edge_color =
		Color(1.0, 0.0, 0.0, 1.0);
	inline Color debug_navigation_avoidance_static_obstacle_pushout_edge_color =
		Color(1.0, 1.0, 0.0, 1.0);

	inline bool debug_navigation_enable_edge_connections = true;
	inline bool debug_navigation_enable_edge_connections_xray = true;
	inline bool debug_navigation_enable_edge_lines = true;
	inline bool debug_navigation_enable_edge_lines_xray = true;
	inline bool debug_navigation_enable_geometry_face_random_color = true;
	inline bool debug_navigation_enable_link_connections = true;
	inline bool debug_navigation_enable_link_connections_xray = true;
	inline bool debug_navigation_enable_agent_paths = true;
	inline bool debug_navigation_enable_agent_paths_xray = true;

	inline bool debug_navigation_avoidance_enable_agents_radius = true;
	inline bool debug_navigation_avoidance_enable_obstacles_radius = true;
	inline bool debug_navigation_avoidance_enable_obstacles_static = true;

#endif // DEBUG_ENABLED

	/* SERVER LIFECYCLE */

	void initialize();
	void finalize();

	inline bool is_initialized() { return _initialized; }

	void set_active(bool p_active);
	void sync();
	void process(double p_delta_time);
	void physics_process(double p_delta_time);
	void free_rid(RID p_rid);

	int get_process_info(ProcessInfo p_info);

	/* MAP API */

	RID map_create();
	void map_set_active(RID p_map, bool p_active);
	bool map_is_active(RID p_map);

	void map_set_up(RID p_map, Vector3 p_up);
	Vector3 map_get_up(RID p_map);

	void map_set_cell_size(RID p_map, real_t p_cell_size);
	real_t map_get_cell_size(RID p_map);

	void map_set_cell_height(RID p_map, real_t p_height);
	real_t map_get_cell_height(RID p_map);

	void map_set_merge_rasterizer_cell_scale(RID p_map, float p_value);
	float map_get_merge_rasterizer_cell_scale(RID p_map);

	void map_set_use_edge_connections(RID p_map, bool p_enabled);
	bool map_get_use_edge_connections(RID p_map);

	void map_set_edge_connection_margin(RID p_map, real_t p_connection_margin);
	real_t map_get_edge_connection_margin(RID p_map);

	void map_set_link_connection_radius(RID p_map, real_t p_connection_radius);
	real_t map_get_link_connection_radius(RID p_map);

	Vector<Vector3> map_get_path(RID p_map, Vector3 p_origin, Vector3 p_destination,
		bool p_optimize, uint32_t p_navigation_layers = 1);

	Vector3 map_get_closest_point_to_segment(
		RID p_map, const Vector3& p_from, const Vector3& p_to, const bool p_use_collision = false);
	Vector3 map_get_closest_point(RID p_map, const Vector3& p_point);
	Vector3 map_get_closest_point_normal(RID p_map, const Vector3& p_point);
	RID map_get_closest_point_owner(RID p_map, const Vector3& p_point);

	void map_force_update(RID p_map);
	uint32_t map_get_iteration_id(RID p_map);

	void map_set_use_async_iterations(RID p_map, bool p_enabled);
	bool map_get_use_async_iterations(RID p_map);

	Vector3 map_get_random_point(RID p_map, uint32_t p_navigation_layers, bool p_uniformly);

	/* REGION API */

	RID region_create();
	uint32_t region_get_iteration_id(RID p_region);

	void region_set_use_async_iterations(RID p_region, bool p_enabled);
	bool region_get_use_async_iterations(RID p_region);

	void region_set_enabled(RID p_region, bool p_enabled);
	bool region_get_enabled(RID p_region);

	void region_set_use_edge_connections(RID p_region, bool p_enabled);
	bool region_get_use_edge_connections(RID p_region);

	void region_set_enter_cost(RID p_region, real_t p_enter_cost);
	real_t region_get_enter_cost(RID p_region);

	void region_set_travel_cost(RID p_region, real_t p_travel_cost);
	real_t region_get_travel_cost(RID p_region);

	bool region_owns_point(RID p_region, const Vector3& p_point);

	void region_set_map(RID p_region, RID p_map);
	RID region_get_map(RID p_region);

	void region_set_navigation_layers(RID p_region, uint32_t p_navigation_layers);
	uint32_t region_get_navigation_layers(RID p_region);

	void region_set_transform(RID p_region, Transform3D p_transform);
	Transform3D region_get_transform(RID p_region);

	void region_set_navigation_mesh(RID p_region, Ref<NavigationMesh> p_navigation_mesh);

	int region_get_connections_count(RID p_region);
	Vector3 region_get_connection_pathway_start(RID p_region, int p_connection_id);
	Vector3 region_get_connection_pathway_end(RID p_region, int p_connection_id);

	Vector3 region_get_closest_point_to_segment(
		RID p_region, const Vector3& p_from, const Vector3& p_to, bool p_use_collision = false);
	Vector3 region_get_closest_point(RID p_region, const Vector3& p_point);
	Vector3 region_get_closest_point_normal(RID p_region, const Vector3& p_point);
	Vector3 region_get_random_point(
		RID p_region, uint32_t p_navigation_layers, bool p_uniformly);

	AABB region_get_bounds(RID p_region);

	/* LINK API */

	RID link_create();
	uint32_t link_get_iteration_id(RID p_link);

	void link_set_map(RID p_link, RID p_map);
	RID link_get_map(RID p_link);

	void link_set_enabled(RID p_link, bool p_enabled);
	bool link_get_enabled(RID p_link);

	void link_set_bidirectional(RID p_link, bool p_bidirectional);
	bool link_is_bidirectional(RID p_link);

	void link_set_navigation_layers(RID p_link, uint32_t p_navigation_layers);
	uint32_t link_get_navigation_layers(RID p_link);

	void link_set_start_position(RID p_link, Vector3 p_position);
	Vector3 link_get_start_position(RID p_link);

	void link_set_end_position(RID p_link, Vector3 p_position);
	Vector3 link_get_end_position(RID p_link);

	void link_set_enter_cost(RID p_link, real_t p_enter_cost);
	real_t link_get_enter_cost(RID p_link);

	void link_set_travel_cost(RID p_link, real_t p_travel_cost);
	real_t link_get_travel_cost(RID p_link);

	/* AGENT API */

	RID agent_create();

	void agent_set_map(RID p_agent, RID p_map);
	RID agent_get_map(RID p_agent);

	void agent_set_paused(RID p_agent, bool p_paused);
	bool agent_get_paused(RID p_agent);

	void agent_set_avoidance_enabled(RID p_agent, bool p_enabled);
	bool agent_get_avoidance_enabled(RID p_agent);

	void agent_set_use_3d_avoidance(RID p_agent, bool p_enabled);
	bool agent_get_use_3d_avoidance(RID p_agent);

	void agent_set_neighbor_distance(RID p_agent, real_t p_distance);
	real_t agent_get_neighbor_distance(RID p_agent);

	void agent_set_max_neighbors(RID p_agent, int p_count);
	int agent_get_max_neighbors(RID p_agent);

	void agent_set_time_horizon_agents(RID p_agent, real_t p_time_horizon);
	real_t agent_get_time_horizon_agents(RID p_agent);

	void agent_set_time_horizon_obstacles(RID p_agent, real_t p_time_horizon);
	real_t agent_get_time_horizon_obstacles(RID p_agent);

	void agent_set_radius(RID p_agent, real_t p_radius);
	real_t agent_get_radius(RID p_agent);

	void agent_set_height(RID p_agent, real_t p_height);
	real_t agent_get_height(RID p_agent);

	void agent_set_max_speed(RID p_agent, real_t p_max_speed);
	real_t agent_get_max_speed(RID p_agent);

	void agent_set_velocity_forced(RID p_agent, Vector3 p_velocity);
	void agent_set_velocity(RID p_agent, Vector3 p_velocity);
	Vector3 agent_get_velocity(RID p_agent);

	void agent_set_position(RID p_agent, Vector3 p_position);
	Vector3 agent_get_position(RID p_agent);

	bool agent_is_map_changed(RID p_agent);
	bool agent_has_avoidance_callback(RID p_agent);

	void agent_set_avoidance_layers(RID p_agent, uint32_t p_layers);
	uint32_t agent_get_avoidance_layers(RID p_agent);

	void agent_set_avoidance_mask(RID p_agent, uint32_t p_mask);
	uint32_t agent_get_avoidance_mask(RID p_agent);

	void agent_set_avoidance_priority(RID p_agent, real_t p_priority);
	real_t agent_get_avoidance_priority(RID p_agent);

	/* OBSTACLE API */

	RID obstacle_create();

	void obstacle_set_map(RID p_obstacle, RID p_map);
	RID obstacle_get_map(RID p_obstacle);

	void obstacle_set_paused(RID p_obstacle, bool p_paused);
	bool obstacle_get_paused(RID p_obstacle);

	void obstacle_set_avoidance_enabled(RID p_obstacle, bool p_enabled);
	bool obstacle_get_avoidance_enabled(RID p_obstacle);

	void obstacle_set_use_3d_avoidance(RID p_obstacle, bool p_enabled);
	bool obstacle_get_use_3d_avoidance(RID p_obstacle);

	void obstacle_set_radius(RID p_obstacle, real_t p_radius);
	real_t obstacle_get_radius(RID p_obstacle);

	void obstacle_set_height(RID p_obstacle, real_t p_height);
	real_t obstacle_get_height(RID p_obstacle);

	void obstacle_set_velocity(RID p_obstacle, Vector3 p_velocity);
	Vector3 obstacle_get_velocity(RID p_obstacle);

	void obstacle_set_position(RID p_obstacle, Vector3 p_position);
	Vector3 obstacle_get_position(RID p_obstacle);

	void obstacle_set_vertices(RID p_obstacle, const Vector<Vector3>& p_vertices);
	Vector<Vector3> obstacle_get_vertices(RID p_obstacle);

	void obstacle_set_avoidance_layers(RID p_obstacle, uint32_t p_layers);
	uint32_t obstacle_get_avoidance_layers(RID p_obstacle);

	/* PATH QUERY & UTILITIES */

	void query_path(const Ref<NavigationPathQueryParameters3D>& p_query_parameters,
		Ref<NavigationPathQueryResult3D> p_query_result);
	Vector<Vector3> simplify_path(const Vector<Vector3>& p_path, real_t p_epsilon);

	/* DEBUG API */

	void set_debug_enabled(bool p_enabled);
	bool get_debug_enabled();

#ifdef DEBUG_ENABLED
	void set_debug_navigation_enabled(bool p_enabled);
	bool get_debug_navigation_enabled();

	void set_debug_avoidance_enabled(bool p_enabled);
	bool get_debug_avoidance_enabled();

	void set_debug_navigation_edge_connection_color(const Color& p_color);
	Color get_debug_navigation_edge_connection_color();

	void set_debug_navigation_geometry_edge_color(const Color& p_color);
	Color get_debug_navigation_geometry_edge_color();

	void set_debug_navigation_geometry_face_color(const Color& p_color);
	Color get_debug_navigation_geometry_face_color();

	void set_debug_navigation_geometry_edge_disabled_color(const Color& p_color);
	Color get_debug_navigation_geometry_edge_disabled_color();

	void set_debug_navigation_geometry_face_disabled_color(const Color& p_color);
	Color get_debug_navigation_geometry_face_disabled_color();

	void set_debug_navigation_link_connection_color(const Color& p_color);
	Color get_debug_navigation_link_connection_color();

	void set_debug_navigation_link_connection_disabled_color(const Color& p_color);
	Color get_debug_navigation_link_connection_disabled_color();

	void set_debug_navigation_agent_path_color(const Color& p_color);
	Color get_debug_navigation_agent_path_color();

	void set_debug_navigation_avoidance_agents_radius_color(const Color& p_color);
	Color get_debug_navigation_avoidance_agents_radius_color();

	void set_debug_navigation_avoidance_obstacles_radius_color(const Color& p_color);
	Color get_debug_navigation_avoidance_obstacles_radius_color();

	void set_debug_navigation_avoidance_static_obstacle_pushin_face_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushin_face_color();

	void set_debug_navigation_avoidance_static_obstacle_pushout_face_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushout_face_color();

	void set_debug_navigation_avoidance_static_obstacle_pushin_edge_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushin_edge_color();

	void set_debug_navigation_avoidance_static_obstacle_pushout_edge_color(
		const Color& p_color);
	Color get_debug_navigation_avoidance_static_obstacle_pushout_edge_color();

	void set_debug_navigation_enable_edge_connections(bool p_value);
	bool get_debug_navigation_enable_edge_connections();

	void set_debug_navigation_enable_edge_connections_xray(bool p_value);
	bool get_debug_navigation_enable_edge_connections_xray();

	void set_debug_navigation_enable_edge_lines(bool p_value);
	bool get_debug_navigation_enable_edge_lines();

	void set_debug_navigation_enable_edge_lines_xray(bool p_value);
	bool get_debug_navigation_enable_edge_lines_xray();

	void set_debug_navigation_enable_geometry_face_random_color(bool p_value);
	bool get_debug_navigation_enable_geometry_face_random_color();

	void set_debug_navigation_enable_link_connections(bool p_value);
	bool get_debug_navigation_enable_link_connections();

	void set_debug_navigation_enable_link_connections_xray(bool p_value);
	bool get_debug_navigation_enable_link_connections_xray();

	void set_debug_navigation_enable_agent_paths(bool p_value);
	bool get_debug_navigation_enable_agent_paths();

	void set_debug_navigation_enable_agent_paths_xray(bool p_value);
	bool get_debug_navigation_enable_agent_paths_xray();

	void set_debug_navigation_agent_path_point_size(real_t p_point_size);
	real_t get_debug_navigation_agent_path_point_size();

	void set_debug_navigation_avoidance_enable_agents_radius(bool p_value);
	bool get_debug_navigation_avoidance_enable_agents_radius();

	void set_debug_navigation_avoidance_enable_obstacles_radius(bool p_value);
	bool get_debug_navigation_avoidance_enable_obstacles_radius();

	void set_debug_navigation_avoidance_enable_obstacles_static(bool p_value);
	bool get_debug_navigation_avoidance_enable_obstacles_static();

	Ref<StandardMaterial3D> get_debug_navigation_geometry_face_material();
	Ref<StandardMaterial3D> get_debug_navigation_geometry_edge_material();
	Ref<StandardMaterial3D> get_debug_navigation_geometry_face_disabled_material();
	Ref<StandardMaterial3D> get_debug_navigation_geometry_edge_disabled_material();
	Ref<StandardMaterial3D> get_debug_navigation_edge_connections_material();
	Ref<StandardMaterial3D> get_debug_navigation_link_connections_material();
	Ref<StandardMaterial3D> get_debug_navigation_link_connections_disabled_material();

	Ref<StandardMaterial3D> get_debug_navigation_agent_path_line_material();
	Ref<StandardMaterial3D> get_debug_navigation_agent_path_point_material();

	Ref<StandardMaterial3D> get_debug_navigation_avoidance_agents_radius_material();
	Ref<StandardMaterial3D> get_debug_navigation_avoidance_obstacles_radius_material();

	Ref<StandardMaterial3D>
	get_debug_navigation_avoidance_static_obstacle_pushin_face_material();
	Ref<StandardMaterial3D>
	get_debug_navigation_avoidance_static_obstacle_pushout_face_material();
	Ref<StandardMaterial3D>
	get_debug_navigation_avoidance_static_obstacle_pushin_edge_material();
	Ref<StandardMaterial3D>
	get_debug_navigation_avoidance_static_obstacle_pushout_edge_material();
#endif // DEBUG_ENABLED

	/* LIFECYCLE DISALLOWANCE */
} // namespace NavigationServer3D



