/**************************************************************************/
/*  scene_physics_nav_2d.cc                                               */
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

#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/typedefs.hh"
#include "core/version_generated.gen.h"
#include "core/os/memory.hh"
#include "core/os/mutex.hh"
#include "core/os/condition_variable.hh"
#include "core/os/os.hh"
#include "core/string/ustring.hh"
#include "core/math/vector2.hh"
#include "core/templates/rb_set.hh"
#include "core/io/file_access.hh"
#include "core/io/net_socket.hh"
#include "core/io/packet_peer_dtls.hh"
#include "core/io/packet_peer_udp.hh"
#include "core/io/ip.hh"
#include "servers/display/display_server.hh"
#include "scene/main/scene_tree.hh"

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// TileMap
// ---------------------------------------------------------------------------

class Control;
#ifndef NAVIGATION_2D_DISABLED
class NavigationMeshSourceGeometryData2D;
#endif // NAVIGATION_2D_DISABLED
class TileMapLayer;
class TerrainConstraint;

enum TileMapDataFormat
{
	TILE_MAP_DATA_FORMAT_1 = 0,
	TILE_MAP_DATA_FORMAT_2,
	TILE_MAP_DATA_FORMAT_3,
	TILE_MAP_DATA_FORMAT_MAX,
};

class TileMap : public Node2D
{
public:
	// Kept for compatibility, but should use TileMapLayer::VisibilityMode instead.
	enum VisibilityMode
	{
		VISIBILITY_MODE_DEFAULT,
		VISIBILITY_MODE_FORCE_SHOW,
		VISIBILITY_MODE_FORCE_HIDE,
	};

private:
	// A compatibility enum to specify how is the data if formatted.
	mutable TileMapDataFormat format = TileMapDataFormat::TILE_MAP_DATA_FORMAT_3;

	// Properties.
	Ref<TileSet> tile_set;
	int rendering_quadrant_size = 16;
	bool collision_animatable = false;
	VisibilityMode collision_visibility_mode = VISIBILITY_MODE_DEFAULT;
#ifndef NAVIGATION_2D_DISABLED
	VisibilityMode navigation_visibility_mode = VISIBILITY_MODE_DEFAULT;
#endif // NAVIGATION_2D_DISABLED

	// Layers.
	LocalVector<TileMapLayer*> layers;

	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;

	// Transforms for collision_animatable.
	Transform2D last_valid_transform;
	Transform2D new_transform;

	void _emit_changed();

	// Kept for compatibility with TileMap. With TileMapLayers as individual nodes, the format is
	// stored directly in the array.
	void _set_tile_map_data_using_compatibility_format(
		int p_layer, TileMapDataFormat p_format, const Vector<int>& p_data);
	Vector<int> _get_tile_map_data_using_compatibility_format(int p_layer) const;
	void _set_layer_tile_data(int p_layer, const PackedInt32Array& p_data);

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(TileMap, Node2D)

#ifndef DISABLE_DEPRECATED
	Rect2i _get_used_rect_bind_compat_78328();
	void _set_quadrant_size_bind_compat_81070(int p_quadrant_size);
	int _get_quadrant_size_bind_compat_81070() const;
	VisibilityMode _get_collision_visibility_mode_bind_compat_87115();
#ifndef NAVIGATION_2D_DISABLED
	VisibilityMode _get_navigation_visibility_mode_bind_compat_87115();
#endif // NAVIGATION_2D_DISABLED

	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
#endif // DEBUG_ENABLED

#ifndef DISABLE_DEPRECATED
	void force_update(int p_layer);
#endif // DISABLE_DEPRECATED

	void set_rendering_quadrant_size(int p_size);
	int get_rendering_quadrant_size() const;

	// Accessors.
	void set_tileset(const Ref<TileSet>& p_tileset);
	Ref<TileSet> get_tileset() const;

	// Layers management.
	int get_layers_count() const;
	void add_layer(int p_to_pos);
	void move_layer(int p_layer, int p_to_pos);
	void remove_layer(int p_layer);

	void set_layer_name(int p_layer, String p_name);
	String get_layer_name(int p_layer) const;
	void set_layer_enabled(int p_layer, bool p_visible);
	bool is_layer_enabled(int p_layer) const;
	void set_layer_modulate(int p_layer, Color p_modulate);
	Color get_layer_modulate(int p_layer) const;
	bool is_layer_y_sort_enabled(int p_layer) const;
	int get_layer_y_sort_origin(int p_layer) const;
	void set_layer_z_index(int p_layer, int p_z_index);
	int get_layer_z_index(int p_layer) const;
#ifndef NAVIGATION_2D_DISABLED
	void set_layer_navigation_enabled(int p_layer, bool p_enabled);
	bool is_layer_navigation_enabled(int p_layer) const;
	void set_layer_navigation_map(int p_layer, RID p_map);
	RID get_layer_navigation_map(int p_layer) const;
#endif // NAVIGATION_2D_DISABLED

	void set_collision_animatable(bool p_collision_animatable);
	bool is_collision_animatable() const;

	// Debug visibility modes.
	void set_collision_visibility_mode(VisibilityMode p_show_collision);
	VisibilityMode get_collision_visibility_mode() const;

#ifndef NAVIGATION_2D_DISABLED
	void set_navigation_visibility_mode(VisibilityMode p_show_navigation);
	VisibilityMode get_navigation_visibility_mode() const;
#endif // NAVIGATION_2D_DISABLED

	// Cells accessors.
	void set_cell(int p_layer, const Vector2i& p_coords, int p_source_id = TileSet::INVALID_SOURCE,
		const Vector2i p_atlas_coords = TileSetSource::INVALID_ATLAS_COORDS,
		int p_alternative_tile = 0);
	void erase_cell(int p_layer, const Vector2i& p_coords);
	int get_cell_source_id(int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	Vector2i get_cell_atlas_coords(
		int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	int get_cell_alternative_tile(
		int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	// Helper method to make accessing the data easier.
	TileData* get_cell_tile_data(
		int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;

	bool is_cell_flipped_h(int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	bool is_cell_flipped_v(int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	bool is_cell_transposed(
		int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;

	// Patterns.
	Ref<TileMapPattern> get_pattern(int p_layer, TypedArray<Vector2i> p_coords_array);
	Vector2i map_pattern(const Vector2i& p_position_in_tilemap, const Vector2i& p_coords_in_pattern,
		Ref<TileMapPattern> p_pattern);
	void set_pattern(int p_layer, const Vector2i& p_position, const Ref<TileMapPattern> p_pattern);

	// Terrains (Not exposed).
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_constraints(int p_layer,
		const Vector<Vector2i>& p_to_replace, int p_terrain_set,
		const RBSet<TerrainConstraint>& p_constraints);
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_connect(int p_layer,
		const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true);
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_path(int p_layer,
		const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
		bool p_ignore_empty_terrains = true);
	HashMap<Vector2i, TileSet::TerrainsPattern> terrain_fill_pattern(int p_layer,
		const Vector<Vector2i>& p_coords_array, int p_terrain_set,
		TileSet::TerrainsPattern p_terrains_pattern, bool p_ignore_empty_terrains = true);

	// Terrains (exposed).
	void set_cells_terrain_connect(int p_layer, TypedArray<Vector2i> p_cells, int p_terrain_set,
		int p_terrain, bool p_ignore_empty_terrains = true);
	void set_cells_terrain_path(int p_layer, TypedArray<Vector2i> p_path, int p_terrain_set,
		int p_terrain, bool p_ignore_empty_terrains = true);

	// Not exposed to users.
	TileMapCell get_cell(int p_layer, const Vector2i& p_coords, bool p_use_proxies = false) const;
	int get_effective_quadrant_size(int p_layer) const;

	Vector2 map_to_local(const Vector2i& p_pos) const;
	Vector2i local_to_map(const Vector2& p_pos) const;
	bool is_existing_neighbor(TileSet::CellNeighbor p_cell_neighbor) const;
	Vector2i get_neighbor_cell(
		const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const;

	TypedArray<Vector2i> get_used_cells(int p_layer) const;
	TypedArray<Vector2i> get_used_cells_by_id(int p_layer,
		int p_source_id = TileSet::INVALID_SOURCE,
		const Vector2i p_atlas_coords = TileSetSource::INVALID_ATLAS_COORDS,
		int p_alternative_tile = TileSetSource::INVALID_TILE_ALTERNATIVE) const;
	Rect2i get_used_rect() const;

	// Override some methods of the CanvasItem class to pass the changes to the quadrants
	// CanvasItems.
	virtual void set_light_mask(int p_light_mask) override;
	virtual void set_self_modulate(const Color& p_self_modulate) override;
	virtual void set_texture_filter(CanvasItem::TextureFilter p_texture_filter) override;
	virtual void set_texture_repeat(CanvasItem::TextureRepeat p_texture_repeat) override;

#ifndef PHYSICS_2D_DISABLED
	// For finding tiles from collision.
	Vector2i get_coords_for_body_rid(RID p_physics_body);
	// For getting their layers as well.
	int get_layer_for_body_rid(RID p_physics_body);
#endif // PHYSICS_2D_DISABLED

	// Fixing and clearing methods.
	void fix_invalid_tiles();

#ifdef TOOLS_ENABLED
	// Moving layers outside of TileMap.
	TileMapLayer* duplicate_layer_from_internal(int p_layer);
#endif // TOOLS_ENABLED

	// Clears tiles from a given layer.
	void clear_layer(int p_layer);
	void clear();

	// Force a TileMap update.
	void update_internals();
	void notify_runtime_tile_data_update(int p_layer = -1);

	// Helpers?
	TypedArray<Vector2i> get_surrounding_cells(const Vector2i& p_coords);

	// Configuration warnings.
	PackedStringArray get_configuration_warnings() const override;

#ifndef NAVIGATION_2D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

#ifndef NAVIGATION_2D_DISABLED
public:
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationPolygon>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData2D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_2D_DISABLED

	TileMap();
};

#ifndef DISABLE_DEPRECATED

Rect2i TileMap::_get_used_rect_bind_compat_78328() { return get_used_rect(); }

void TileMap::_set_quadrant_size_bind_compat_81070(int p_quadrant_size)
{
	set_rendering_quadrant_size(p_quadrant_size);
}

int TileMap::_get_quadrant_size_bind_compat_81070() const { return get_rendering_quadrant_size(); }

TileMap::VisibilityMode TileMap::_get_collision_visibility_mode_bind_compat_87115()
{
	return get_collision_visibility_mode();
}

#ifndef NAVIGATION_2D_DISABLED
TileMap::VisibilityMode TileMap::_get_navigation_visibility_mode_bind_compat_87115()
{
	return get_navigation_visibility_mode();
}
#endif // NAVIGATION_2D_DISABLED

void TileMap::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.hh"
#endif // NAVIGATION_2D_DISABLED

#define TILEMAP_CALL_FOR_LAYER(layer, function, ...)                                               \
	if (layer < 0) {                                                                               \
		layer = layers.size() + layer;                                                             \
	};                                                                                             \
	ERR_FAIL_INDEX(layer, (int)layers.size());                                                     \
	layers[layer]->function(__VA_ARGS__);

#define TILEMAP_CALL_FOR_LAYER_V(layer, err_value, function, ...)                                  \
	if (layer < 0) {                                                                               \
		layer = layers.size() + layer;                                                             \
	};                                                                                             \
	ERR_FAIL_INDEX_V(layer, (int)layers.size(), err_value);                                        \
	return layers[layer]->function(__VA_ARGS__);

#ifndef NAVIGATION_2D_DISABLED
RID TileMap::_navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

Vector<int> TileMap::_get_tile_map_data_using_compatibility_format(int p_layer) const
{
	ERR_FAIL_INDEX_V(p_layer, (int)layers.size(), Vector<int>());

	// Export tile data to raw format.
	const HashMap<Vector2i, CellData> tile_map_layer_data(
		layers[p_layer]->get_tile_map_layer_data());
	Vector<int> tile_data;
	tile_data.resize(tile_map_layer_data.size() * 3);
	int* w = tile_data.ptrw();

	// Save in highest format.

	int idx = 0;
	for (const KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
		uint8_t* ptr = (uint8_t*)&w[idx];
		encode_uint16((int16_t)(E.key.x), &ptr[0]);
		encode_uint16((int16_t)(E.key.y), &ptr[2]);
		encode_uint16(E.value.cell._i16[0], &ptr[4]);
		encode_uint16(E.value.cell._i16[1], &ptr[6]);
		encode_uint16(E.value.cell._i16[2], &ptr[8]);
		encode_uint16(E.value.cell._i16[3], &ptr[10]);
		idx += 3;
	}

	return tile_data;
}

void TileMap::_set_layer_tile_data(int p_layer, const PackedInt32Array& p_data)
{
	_set_tile_map_data_using_compatibility_format(p_layer, format, p_data);
}

void TileMap::_notification(int p_what)
{
	switch (p_what) {
	case TileMap::NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		// This is only executed when collision_animatable is enabled.

		bool in_editor = false;
#ifdef TOOLS_ENABLED
		in_editor = Engine::is_editor_hint();
#endif // TOOLS_ENABLED
		if (is_inside_tree() && collision_animatable && !in_editor) {
			// Update transform on the physics tick when in animatable mode.
			last_valid_transform = new_transform;
			set_notify_local_transform(false);
			set_global_transform(new_transform);
			set_notify_local_transform(true);
		}
	} break;

	case TileMap::NOTIFICATION_LOCAL_TRANSFORM_CHANGED: {
		// This is only executed when collision_animatable is enabled.

		bool in_editor = false;
#ifdef TOOLS_ENABLED
		in_editor = Engine::is_editor_hint();
#endif // TOOLS_ENABLED

		if (is_inside_tree() && collision_animatable && !in_editor) {
			// Store last valid transform.
			new_transform = get_global_transform();

			// ... but then revert changes.
			set_notify_local_transform(false);
			set_global_transform(last_valid_transform);
			set_notify_local_transform(true);
		}
	} break;
	}
}

#ifndef DISABLE_DEPRECATED
void TileMap::force_update(int p_layer)
{
	notify_runtime_tile_data_update(p_layer);
	update_internals();
}
#endif // DISABLE_DEPRECATED

void TileMap::set_rendering_quadrant_size(int p_size)
{
	ERR_FAIL_COND_MSG(p_size < 1, "TileMapQuadrant size cannot be smaller than 1.");

	rendering_quadrant_size = p_size;
	for (TileMapLayer* layer : layers) {
		layer->set_rendering_quadrant_size(p_size);
	}
	_emit_changed();
}

int TileMap::get_rendering_quadrant_size() const { return rendering_quadrant_size; }

Ref<TileSet> TileMap::get_tileset() const { return tile_set; }

int TileMap::get_layers_count() const { return layers.size(); }

void TileMap::set_layer_name(int p_layer, String p_name)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_name, p_name);
}

String TileMap::get_layer_name(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, "", get_name);
}

void TileMap::set_layer_enabled(int p_layer, bool p_enabled)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_enabled, p_enabled);
}

bool TileMap::is_layer_enabled(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, false, is_enabled);
}

void TileMap::set_layer_modulate(int p_layer, Color p_modulate)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_modulate, p_modulate);
}

Color TileMap::get_layer_modulate(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, Color(), get_modulate);
}

bool TileMap::is_layer_y_sort_enabled(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, false, is_y_sort_enabled);
}

int TileMap::get_layer_y_sort_origin(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, 0, get_y_sort_origin);
}

void TileMap::set_layer_z_index(int p_layer, int p_z_index)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_z_index, p_z_index);
}

int TileMap::get_layer_z_index(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, 0, get_z_index);
}

#ifndef NAVIGATION_2D_DISABLED
void TileMap::set_layer_navigation_enabled(int p_layer, bool p_enabled)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_navigation_enabled, p_enabled);
}

bool TileMap::is_layer_navigation_enabled(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, false, is_navigation_enabled);
}

void TileMap::set_layer_navigation_map(int p_layer, RID p_map)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_navigation_map, p_map);
}

RID TileMap::get_layer_navigation_map(int p_layer) const
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, RID(), get_navigation_map);
}
#endif // NAVIGATION_2D_DISABLED

void TileMap::set_collision_animatable(bool p_collision_animatable)
{
	if (collision_animatable == p_collision_animatable) {
		return;
	}
	collision_animatable = p_collision_animatable;
	set_notify_local_transform(p_collision_animatable);
	set_physics_process_internal(p_collision_animatable);
	for (TileMapLayer* layer : layers) {
		layer->set_use_kinematic_bodies(layer);
	}
}

bool TileMap::is_collision_animatable() const { return collision_animatable; }

void TileMap::set_collision_visibility_mode(TileMap::VisibilityMode p_show_collision)
{
	if (collision_visibility_mode == p_show_collision) {
		return;
	}
	collision_visibility_mode = p_show_collision;
	for (TileMapLayer* layer : layers) {
		layer->set_collision_visibility_mode(TileMapLayer::DebugVisibilityMode(p_show_collision));
	}
	_emit_changed();
}

TileMap::VisibilityMode TileMap::get_collision_visibility_mode() const
{
	return collision_visibility_mode;
}

#ifndef NAVIGATION_2D_DISABLED
void TileMap::set_navigation_visibility_mode(TileMap::VisibilityMode p_show_navigation)
{
	if (navigation_visibility_mode == p_show_navigation) {
		return;
	}
	navigation_visibility_mode = p_show_navigation;
	for (TileMapLayer* layer : layers) {
		layer->set_navigation_visibility_mode(TileMapLayer::DebugVisibilityMode(p_show_navigation));
	}
	_emit_changed();
}

TileMap::VisibilityMode TileMap::get_navigation_visibility_mode() const
{
	return navigation_visibility_mode;
}
#endif // NAVIGATION_2D_DISABLED

void TileMap::set_cell(int p_layer, const Vector2i& p_coords, int p_source_id,
	const Vector2i p_atlas_coords, int p_alternative_tile)
{
	TILEMAP_CALL_FOR_LAYER(
		p_layer, set_cell, p_coords, p_source_id, p_atlas_coords, p_alternative_tile);
}

void TileMap::erase_cell(int p_layer, const Vector2i& p_coords)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_cell, p_coords, TileSet::INVALID_SOURCE,
		TileSetSource::INVALID_ATLAS_COORDS, TileSetSource::INVALID_TILE_ALTERNATIVE);
}

bool TileMap::is_cell_flipped_h(int p_layer, const Vector2i& p_coords, bool p_use_proxies) const
{
	return get_cell_alternative_tile(p_layer, p_coords, p_use_proxies) &
		   TileSetAtlasSource::TRANSFORM_FLIP_H;
}

bool TileMap::is_cell_flipped_v(int p_layer, const Vector2i& p_coords, bool p_use_proxies) const
{
	return get_cell_alternative_tile(p_layer, p_coords, p_use_proxies) &
		   TileSetAtlasSource::TRANSFORM_FLIP_V;
}

bool TileMap::is_cell_transposed(int p_layer, const Vector2i& p_coords, bool p_use_proxies) const
{
	return get_cell_alternative_tile(p_layer, p_coords, p_use_proxies) &
		   TileSetAtlasSource::TRANSFORM_TRANSPOSE;
}

Vector2i TileMap::map_pattern(const Vector2i& p_position_in_tilemap,
	const Vector2i& p_coords_in_pattern, Ref<TileMapPattern> p_pattern)
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->map_pattern(p_position_in_tilemap, p_coords_in_pattern, p_pattern);
}

void TileMap::set_pattern(
	int p_layer, const Vector2i& p_position, const Ref<TileMapPattern> p_pattern)
{
	TILEMAP_CALL_FOR_LAYER(p_layer, set_pattern, p_position, p_pattern);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMap::terrain_fill_constraints(int p_layer,
	const Vector<Vector2i>& p_to_replace, int p_terrain_set,
	const RBSet<TerrainConstraint>& p_constraints)
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, (HashMap<Vector2i, TileSet::TerrainsPattern>()),
		terrain_fill_constraints, p_to_replace, p_terrain_set, p_constraints);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMap::terrain_fill_connect(int p_layer,
	const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
	bool p_ignore_empty_terrains)
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, (HashMap<Vector2i, TileSet::TerrainsPattern>()),
		terrain_fill_connect, p_coords_array, p_terrain_set, p_terrain, p_ignore_empty_terrains);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMap::terrain_fill_path(int p_layer,
	const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
	bool p_ignore_empty_terrains)
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, (HashMap<Vector2i, TileSet::TerrainsPattern>()),
		terrain_fill_path, p_coords_array, p_terrain_set, p_terrain, p_ignore_empty_terrains);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMap::terrain_fill_pattern(int p_layer,
	const Vector<Vector2i>& p_coords_array, int p_terrain_set,
	TileSet::TerrainsPattern p_terrains_pattern, bool p_ignore_empty_terrains)
{
	TILEMAP_CALL_FOR_LAYER_V(p_layer, (HashMap<Vector2i, TileSet::TerrainsPattern>()),
		terrain_fill_pattern, p_coords_array, p_terrain_set, p_terrains_pattern,
		p_ignore_empty_terrains);
}

TileMapCell TileMap::get_cell(int p_layer, const Vector2i& p_coords, bool p_use_proxies) const
{
	if (p_use_proxies) {
		WARN_DEPRECATED_MSG("use_proxies is deprecated.");
	}
	TILEMAP_CALL_FOR_LAYER_V(p_layer, TileMapCell(), get_cell, p_coords);
}

#ifndef PHYSICS_2D_DISABLED
Vector2i TileMap::get_coords_for_body_rid(RID p_physics_body)
{
	for (const TileMapLayer* layer : layers) {
		if (layer->has_body_rid(p_physics_body)) {
			return layer->get_coords_for_body_rid(p_physics_body);
		}
	}
	ERR_FAIL_V_MSG(
		Vector2i(), vformat("No tiles for the given body RID %d.", p_physics_body.get_id()));
}

int TileMap::get_layer_for_body_rid(RID p_physics_body)
{
	for (uint32_t i = 0; i < layers.size(); i++) {
		if (layers[i]->has_body_rid(p_physics_body)) {
			return i;
		}
	}
	ERR_FAIL_V_MSG(-1, vformat("No tiles for the given body RID %d.", p_physics_body.get_id()));
}
#endif // PHYSICS_2D_DISABLED

void TileMap::fix_invalid_tiles()
{
	for (TileMapLayer* layer : layers) {
		layer->fix_invalid_tiles();
	}
}

void TileMap::clear_layer(int p_layer) { TILEMAP_CALL_FOR_LAYER(p_layer, clear) }

void TileMap::clear()
{
	for (TileMapLayer* layer : layers) {
		layer->clear();
	}
}

void TileMap::update_internals()
{
	for (TileMapLayer* layer : layers) {
		layer->update_internals();
	}
}

void TileMap::notify_runtime_tile_data_update(int p_layer)
{
	if (p_layer >= 0) {
		TILEMAP_CALL_FOR_LAYER(p_layer, notify_runtime_tile_data_update);
	}
	else {
		for (TileMapLayer* layer : layers) {
			layer->notify_runtime_tile_data_update();
		}
	}
}

#ifdef DEBUG_ENABLED
Rect2 TileMap::_edit_get_rect() const
{
	// Return the visible rect of the tilemap.
	if (layers.is_empty()) {
		return Rect2();
	}

	bool any_changed = false;
	bool changed = false;
	Rect2 rect = layers[0]->get_rect(changed);
	any_changed |= changed;
	for (uint32_t i = 1; i < layers.size(); i++) {
		rect = rect.merge(layers[i]->get_rect(changed));
		any_changed |= changed;
	}
	const_cast<TileMap*>(this)->item_rect_changed(any_changed);
	return rect;
}
#endif // DEBUG_ENABLED

Vector2 TileMap::map_to_local(const Vector2i& p_pos) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2());
	return tile_set->map_to_local(p_pos);
}

Vector2i TileMap::local_to_map(const Vector2& p_pos) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->local_to_map(p_pos);
}

bool TileMap::is_existing_neighbor(TileSet::CellNeighbor p_cell_neighbor) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), false);
	return tile_set->is_existing_neighbor(p_cell_neighbor);
}

Vector2i TileMap::get_neighbor_cell(
	const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->get_neighbor_cell(p_coords, p_cell_neighbor);
}

Rect2i TileMap::get_used_rect() const
{
	// Return the visible rect of the tilemap.
	bool first = true;
	Rect2i rect = Rect2i();
	for (const TileMapLayer* layer : layers) {
		Rect2i layer_rect = layer->get_used_rect();
		if (layer_rect == Rect2i()) {
			continue;
		}
		if (first) {
			rect = layer_rect;
			first = false;
		}
		else {
			rect = rect.merge(layer_rect);
		}
	}
	return rect;
}

// CanvasItem overrides forwarded to quadrant items.

void TileMap::set_light_mask(int p_light_mask)
{
	// Set light mask for occlusion and applies it to all layers too.
	CanvasItem::set_light_mask(p_light_mask);
	for (TileMapLayer* layer : layers) {
		layer->set_light_mask(p_light_mask);
	}
}

void TileMap::set_self_modulate(const Color& p_self_modulate)
{
	// Set self_modulation and applies it to all layers too.
	CanvasItem::set_self_modulate(p_self_modulate);
	for (TileMapLayer* layer : layers) {
		layer->set_self_modulate(p_self_modulate);
	}
}

void TileMap::set_texture_filter(TextureFilter p_texture_filter)
{
	// Set a default texture filter and applies it to all layers too.
	CanvasItem::set_texture_filter(p_texture_filter);
	for (TileMapLayer* layer : layers) {
		layer->set_texture_filter(p_texture_filter);
	}
}

void TileMap::set_texture_repeat(CanvasItem::TextureRepeat p_texture_repeat)
{
	// Set a default texture repeat and applies it to all layers too.
	CanvasItem::set_texture_repeat(p_texture_repeat);
	for (TileMapLayer* layer : layers) {
		layer->set_texture_repeat(p_texture_repeat);
	}
}

PackedStringArray TileMap::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	warnings.push_back(
		RTR("The TileMap node is deprecated as it is superseded by the use of multiple "
			"TileMapLayer nodes.\nTo convert a TileMap to a set of TileMapLayer nodes, open the "
			"TileMap bottom panel with this node selected, click the toolbox icon in the top-right "
			"corner and choose \"Extract TileMap layers as individual TileMapLayer nodes\"."));

	// Retrieve the set of Z index values with a Y-sorted layer.
	RBSet<int> y_sorted_z_index;
	for (const TileMapLayer* layer : layers) {
		if (layer->is_y_sort_enabled()) {
			y_sorted_z_index.insert(layer->get_z_index());
		}
	}

	// Check if we have a non-sorted layer in a Z-index with a Y-sorted layer.
	for (const TileMapLayer* layer : layers) {
		if (!layer->is_y_sort_enabled() && y_sorted_z_index.has(layer->get_z_index())) {
			warnings.push_back(
				RTR("A Y-sorted layer has the same Z-index value as a not Y-sorted layer.\nThis "
					"may lead to unwanted behaviors, as a layer that is not Y-sorted will be "
					"Y-sorted as a whole with tiles from Y-sorted layers."));
			break;
		}
	}

	if (!is_y_sort_enabled()) {
		// Check if Y-sort is enabled on a layer but not on the node.
		for (const TileMapLayer* layer : layers) {
			if (layer->is_y_sort_enabled()) {
				warnings.push_back(RTR("A TileMap layer is set as Y-sorted, but Y-sort is not "
									   "enabled on the TileMap node itself."));
				break;
			}
		}
	}
	else {
		// Check if Y-sort is enabled on the node, but not on any of the layers.
		bool need_warning = true;
		for (const TileMapLayer* layer : layers) {
			if (layer->is_y_sort_enabled()) {
				need_warning = false;
				break;
			}
		}
		if (need_warning) {
			warnings.push_back(
				RTR("The TileMap node is set as Y-sorted, but Y-sort is not enabled on any of the "
					"TileMap's layers.\nThis may lead to unwanted behaviors, as a layer that is "
					"not Y-sorted will be Y-sorted as a whole."));
		}
	}

	// Check if we are in isometric mode without Y-sort enabled.
	if (tile_set.is_valid() && tile_set->get_tile_shape() == TileSet::TILE_SHAPE_ISOMETRIC) {
		bool warn = !is_y_sort_enabled();
		if (!warn) {
			for (const TileMapLayer* layer : layers) {
				if (!layer->is_y_sort_enabled()) {
					warn = true;
					break;
				}
			}
		}
		if (warn) {
			warnings.push_back(RTR("Isometric TileSet will likely not look as intended without "
								   "Y-sort enabled for the TileMap and all of its layers."));
		}
	}
	return warnings;
}

#undef TILEMAP_CALL_FOR_LAYER
#undef TILEMAP_CALL_FOR_LAYER_V

int TileMap::get_cell_alternative_tile(int, Vector2i const&, bool) const {}

void TileMap::_emit_changed() {}

void TileMap::_set_tile_map_data_using_compatibility_format(int, TileMapDataFormat, Vector<int> const&) {}

// ---------------------------------------------------------------------------
// TileMapLayer
// ---------------------------------------------------------------------------

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifndef PHYSICS_2D_DISABLED
#include "servers/display/display_server.hh"
#endif // PHYSICS_3D_DISABLED

#ifndef NAVIGATION_2D_DISABLED
#include "servers/display/display_server.hh"
RID TileMapLayer::_navmesh_source_geometry_parser;
#endif // NAVIGATION_2D_DISABLED

Vector2i TileMapLayer::_coords_to_quadrant_coords(
	const Vector2i& p_coords, const int p_quadrant_size) const
{
	return Vector2i(p_coords.x > 0 ? p_coords.x / p_quadrant_size
								   : (p_coords.x - (p_quadrant_size - 1)) / p_quadrant_size,
		p_coords.y > 0 ? p_coords.y / p_quadrant_size
					   : (p_coords.y - (p_quadrant_size - 1)) / p_quadrant_size);
}

#ifdef DEBUG_ENABLED
constexpr int TILE_MAP_DEBUG_QUADRANT_SIZE = 16;

void TileMapLayer::_debug_update(bool) {}

#endif // DEBUG_ENABLED

Color TileMapLayer::_highlight_color(const Color& p_modulate) const
{
	if (highlight_mode == HIGHLIGHT_MODE_BELOW) {
		return p_modulate.darkened(0.5);
	}
	if (highlight_mode == HIGHLIGHT_MODE_ABOVE) {
		Color c = p_modulate.darkened(0.5);
		c.a *= 0.3;
		return c;
	}
	return p_modulate;
}

void TileMapLayer::_rendering_notification(int p_what)
{
	if (p_what == NOTIFICATION_TRANSFORM_CHANGED || p_what == NOTIFICATION_ENTER_CANVAS ||
		p_what == NOTIFICATION_VISIBILITY_CHANGED) {
		if (tile_set.is_valid()) {
			Transform2D tilemap_xform = get_global_transform();
			for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
				const CellData& cell_data = kv.value;
				for (const LocalVector<RID>& polygons : cell_data.occluders) {
					for (const RID& rid : polygons) {
						if (rid.is_null()) {
							continue;
						}
						Transform2D xform(0, tile_set->map_to_local(kv.key));
						Renderer::canvas_light_occluder_attach_to_canvas(rid, get_canvas());
						Renderer::canvas_light_occluder_set_transform(rid, tilemap_xform * xform);
					}
				}
			}
		}
	}
	else if (p_what == NOTIFICATION_RESET_PHYSICS_INTERPOLATION) {
		if (is_physics_interpolated_and_enabled() && is_visible_in_tree()) {
			for (const KeyValue<Vector2i, Ref<RenderingQuadrant>>& kv : rendering_quadrant_map) {
				for (const RID& ci : kv.value->canvas_items) {
					if (ci.is_valid()) {
						Renderer::canvas_item_reset_physics_interpolation(ci);
					}
				}
			}
		}
	}
}

void TileMapLayer::_rendering_occluders_clear_cell(CellData& r_cell_data)
{
	// Free the occluders.
	for (const LocalVector<RID>& polygons : r_cell_data.occluders) {
		for (const RID& rid : polygons) {
			Renderer::free_rid(rid);
		}
	}
	r_cell_data.occluders.clear();
}

#ifndef NAVIGATION_2D_DISABLED

void TileMapLayer::_navigation_update(bool p_force_cleanup)
{
	ERR_FAIL_COND(!NavigationServer2D::is_initialized());

	// Check if we should cleanup everything.
	bool forced_cleanup = p_force_cleanup || !enabled || !navigation_enabled || !is_inside_tree() ||
						  tile_set.is_null();
	if (forced_cleanup && _navigation_was_cleaned_up) {
		return;
	}

	// Layer-level processing (kept for compatibility with the TileMap node; otherwise, layers
	// use the World2D navigation map or define a custom one with set_navigation_map(...)).
	if (tile_map_node) {
		if (forced_cleanup) {
			if (navigation_map_override.is_valid()) {
				NavigationServer2D::free_rid(navigation_map_override);
				navigation_map_override = RID();
			}
		}
		else {
			// Update navigation maps.
			if (!navigation_map_override.is_valid()) {
				if (layer_index_in_tile_map_node > 0) {
					// Create a dedicated map for each layer.
					RID new_layer_map = NavigationServer2D::map_create();
					// Set the default NavigationPolygon cell_size on the new map as a mismatch
					// causes an error.
					NavigationServer2D::map_set_cell_size(new_layer_map, NavigationDefaults2D::NAV_MESH_CELL_SIZE);
					NavigationServer2D::map_set_active(new_layer_map, true);
					navigation_map_override = new_layer_map;
				}
			}
		}
	}

	// Navigation regions processing.
	if (forced_cleanup) {
		// Clean everything.
		for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
			_navigation_clear_cell(kv.value);
		}
	}
	else {
		if (_navigation_was_cleaned_up || dirty_flags[DIRTY_FLAGS_TILE_SET] ||
			dirty_flags[DIRTY_FLAGS_LAYER_IN_TREE] ||
			dirty_flags[DIRTY_FLAGS_LAYER_NAVIGATION_MAP]) {
			// Update all cells.
			for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
				_navigation_update_cell(kv.value);
			}
		}
		else {
			// Update dirty cells.
			for (SelfList<CellData>* cell_data_list_element = dirty_cell_list.first();
				 cell_data_list_element; cell_data_list_element = cell_data_list_element->next()) {
				CellData& cell_data = *cell_data_list_element->self();
				_navigation_update_cell(cell_data);
			}
		}
	}

	// Mark the navigation state as up to date.
	_navigation_was_cleaned_up = forced_cleanup;
}

void TileMapLayer::_navigation_notification(int p_what)
{
	if (p_what == NOTIFICATION_TRANSFORM_CHANGED) {
		if (tile_set.is_valid()) {
			Transform2D tilemap_xform = get_global_transform();
			for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
				const CellData& cell_data = kv.value;
				// Update navigation regions transform.
				for (const RID& region : cell_data.navigation_regions) {
					if (!region.is_valid()) {
						continue;
					}
					Transform2D tile_transform;
					tile_transform.set_origin(tile_set->map_to_local(kv.key));
					NavigationServer2D::region_set_transform(
						region, tilemap_xform * tile_transform);
				}
			}
		}
	}
}

void TileMapLayer::_navigation_clear_cell(CellData& r_cell_data)
{
	// Clear navigation shapes.
	for (uint32_t i = 0; i < r_cell_data.navigation_regions.size(); i++) {
		const RID& region = r_cell_data.navigation_regions[i];
		if (region.is_valid()) {
			NavigationServer2D::region_set_map(region, RID());
			NavigationServer2D::free_rid(region);
		}
	}
	r_cell_data.navigation_regions.clear();
}

#ifdef DEBUG_ENABLED

#endif // DEBUG_ENABLED
#endif // NAVIGATION_2D_DISABLED

void TileMapLayer::_scenes_update(bool p_force_cleanup)
{
	// Check if we should cleanup everything.
	bool forced_cleanup = p_force_cleanup || !enabled || !is_inside_tree() || tile_set.is_null();
	if (forced_cleanup && _scenes_was_cleaned_up) {
		return;
	}

	if (forced_cleanup) {
		// Clean everything.
		for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
			_scenes_clear_cell(kv.value);
		}
	}
	else {
		if (_scenes_was_cleaned_up || dirty_flags[DIRTY_FLAGS_TILE_SET] ||
			dirty_flags[DIRTY_FLAGS_LAYER_IN_TREE] ||
			dirty_flags[DIRTY_FLAGS_LAYER_HIGHLIGHT_MODE]) {
			// Update all cells.
			for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
				_scenes_update_cell(kv.value);
			}
		}
		else {
			// Update dirty cells.
			for (SelfList<CellData>* cell_data_list_element = dirty_cell_list.first();
				 cell_data_list_element; cell_data_list_element = cell_data_list_element->next()) {
				CellData& cell_data = *cell_data_list_element->self();
				_scenes_update_cell(cell_data);
			}
		}
	}

	// Mark the scenes state as up to date.
	_scenes_was_cleaned_up = forced_cleanup;
}

void TileMapLayer::_scenes_clear_cell(CellData& r_cell_data)
{
	// Cleanup existing scene.
	Node* node = nullptr;
	if (tile_map_node) {
		// Compatibility with TileMap.
		node = tile_map_node->get_node_or_null(r_cell_data.scene);
	}
	else {
		node = get_node_or_null(r_cell_data.scene);
	}
	if (node) {
		node->queue_free();
	}
	r_cell_data.scene = "";
}

#ifdef DEBUG_ENABLED

#endif // DEBUG_ENABLED

void TileMapLayer::_set_scene_transform_with_alternative(
	Node2D* p_scene, const Vector2& p_cell_position, const int p_alternative_id)
{
	// Determine the transformations based on the alternative ID.
	bool transform_flip_h = p_alternative_id & TileSetAtlasSource::TRANSFORM_FLIP_H;
	bool transform_flip_v = p_alternative_id & TileSetAtlasSource::TRANSFORM_FLIP_V;
	bool transform_transpose = p_alternative_id & TileSetAtlasSource::TRANSFORM_TRANSPOSE;

	int axis_h = transform_transpose ? 1 : 0;
	int axis_v = 1 - axis_h;

	Transform2D xform;
	xform[axis_h].x = transform_flip_h ? -1.0f : 1.0f;
	xform[axis_h].y = 0.0f;
	xform[axis_v].x = 0.0f;
	xform[axis_v].y = transform_flip_v ? -1.0f : 1.0f;
	xform.set_origin(p_cell_position);

	p_scene->set_transform(xform * p_scene->get_transform());
}

void TileMapLayer::_build_runtime_update_tile_data(bool p_force_cleanup)
{
	// Check if we should cleanup everything.
	bool forced_cleanup =
		p_force_cleanup || !enabled || tile_set.is_null() || !is_visible_in_tree();
	if (!forced_cleanup) {
		if (_runtime_update_tile_data_was_cleaned_up || dirty_flags[DIRTY_FLAGS_TILE_SET]) {
			_runtime_update_needs_all_cells_cleaned_up = true;
			for (KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
				_build_runtime_update_tile_data_for_cell(E.value, false);
			}
		}
		else if (dirty_flags[DIRTY_FLAGS_LAYER_RUNTIME_UPDATE]) {
			for (KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
				_build_runtime_update_tile_data_for_cell(E.value, false, true);
			}
		}
		else {
			for (SelfList<CellData>* cell_data_list_element = dirty_cell_list.first();
				 cell_data_list_element; cell_data_list_element = cell_data_list_element->next()) {
				CellData& cell_data = *cell_data_list_element->self();
				_build_runtime_update_tile_data_for_cell(cell_data, false);
			}
		}
	}

	// Mark the tile data state as up to date.
	_runtime_update_tile_data_was_cleaned_up = forced_cleanup;
}

void TileMapLayer::_clear_runtime_update_tile_data()
{
	if (_runtime_update_needs_all_cells_cleaned_up) {
		for (KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
			_clear_runtime_update_tile_data_for_cell(E.value);
		}
		_runtime_update_needs_all_cells_cleaned_up = false;
	}
	else {
		for (SelfList<CellData>* cell_data_list_element = dirty_cell_list.first();
			 cell_data_list_element; cell_data_list_element = cell_data_list_element->next()) {
			CellData& r_cell_data = *cell_data_list_element->self();
			_clear_runtime_update_tile_data_for_cell(r_cell_data);
		}
	}
}

void TileMapLayer::_clear_runtime_update_tile_data_for_cell(CellData& r_cell_data)
{
	// Clear the runtime tile data.
	if (r_cell_data.runtime_tile_data_cache) {
		memdelete(r_cell_data.runtime_tile_data_cache);
		r_cell_data.runtime_tile_data_cache = nullptr;
	}
}

TileSet::TerrainsPattern TileMapLayer::_get_best_terrain_pattern_for_constraints(int p_terrain_set,
	const Vector2i& p_position, const RBSet<TerrainConstraint>& p_constraints,
	TileSet::TerrainsPattern p_current_pattern) const
{
	if (tile_set.is_null()) {
		return TileSet::TerrainsPattern();
	}
	// Returns all tiles compatible with the given constraints.
	RBMap<TileSet::TerrainsPattern, int> terrain_pattern_score;
	RBSet<TileSet::TerrainsPattern> pattern_set = tile_set->get_terrains_pattern_set(p_terrain_set);
	ERR_FAIL_COND_V(pattern_set.is_empty(), TileSet::TerrainsPattern());
	for (TileSet::TerrainsPattern& terrain_pattern : pattern_set) {
		int score = 0;

		// Check the center bit constraint.
		TerrainConstraint terrain_constraint =
			TerrainConstraint(tile_set, p_position, terrain_pattern.get_terrain());
		const RBSet<TerrainConstraint>::Element* in_set_constraint_element =
			p_constraints.find(terrain_constraint);
		if (in_set_constraint_element) {
			if (in_set_constraint_element->get().get_terrain() !=
				terrain_constraint.get_terrain()) {
				score += in_set_constraint_element->get().get_priority();
			}
		}
		else if (p_current_pattern.get_terrain() != terrain_pattern.get_terrain()) {
			continue; // Ignore a pattern that cannot keep bits without constraints unmodified.
		}

		// Check the surrounding bits
		bool invalid_pattern = false;
		for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(i);
			if (tile_set->is_valid_terrain_peering_bit(p_terrain_set, bit)) {
				// Check if the bit is compatible with the constraints.
				TerrainConstraint terrain_bit_constraint = TerrainConstraint(
					tile_set, p_position, bit, terrain_pattern.get_terrain_peering_bit(bit));
				in_set_constraint_element = p_constraints.find(terrain_bit_constraint);
				if (in_set_constraint_element) {
					if (in_set_constraint_element->get().get_terrain() !=
						terrain_bit_constraint.get_terrain()) {
						score += in_set_constraint_element->get().get_priority();
					}
				}
				else if (p_current_pattern.get_terrain_peering_bit(bit) !=
						   terrain_pattern.get_terrain_peering_bit(bit)) {
					invalid_pattern = true; // Ignore a pattern that cannot keep bits without
											// constraints unmodified.
					break;
				}
			}
		}
		if (invalid_pattern) {
			continue;
		}

		terrain_pattern_score[terrain_pattern] = score;
	}

	// Compute the minimum score.
	TileSet::TerrainsPattern min_score_pattern = p_current_pattern;
	int min_score = INT32_MAX;
	for (KeyValue<TileSet::TerrainsPattern, int> E : terrain_pattern_score) {
		if (E.value < min_score) {
			min_score_pattern = E.key;
			min_score = E.value;
		}
	}

	return min_score_pattern;
}

RBSet<TerrainConstraint> TileMapLayer::_get_terrain_constraints_from_added_pattern(
	const Vector2i& p_position, int p_terrain_set,
	TileSet::TerrainsPattern p_terrains_pattern) const
{
	if (tile_set.is_null()) {
		return RBSet<TerrainConstraint>();
	}

	// Compute the constraints needed from the surrounding tiles.
	RBSet<TerrainConstraint> output;
	output.insert(TerrainConstraint(tile_set, p_position, p_terrains_pattern.get_terrain()));

	for (uint32_t i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) {
		TileSet::CellNeighbor side = TileSet::CellNeighbor(i);
		if (tile_set->is_valid_terrain_peering_bit(p_terrain_set, side)) {
			TerrainConstraint c = TerrainConstraint(
				tile_set, p_position, side, p_terrains_pattern.get_terrain_peering_bit(side));
			output.insert(c);
		}
	}

	return output;
}

RBSet<TerrainConstraint> TileMapLayer::_get_terrain_constraints_from_painted_cells_list(
	const RBSet<Vector2i>& p_painted, int p_terrain_set, bool p_ignore_empty_terrains) const
{
	if (tile_set.is_null()) {
		return RBSet<TerrainConstraint>();
	}

	ERR_FAIL_INDEX_V(p_terrain_set, tile_set->get_terrain_sets_count(), RBSet<TerrainConstraint>());

	// Build a set of dummy constraints to get the constrained points.
	RBSet<TerrainConstraint> dummy_constraints;
	for (const Vector2i& E : p_painted) {
		for (int i = 0; i < TileSet::CELL_NEIGHBOR_MAX; i++) { // Iterates over neighbor bits.
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(i);
			if (tile_set->is_valid_terrain_peering_bit(p_terrain_set, bit)) {
				dummy_constraints.insert(TerrainConstraint(tile_set, E, bit, -1));
			}
		}
	}

	// For each constrained point, we get all overlapping tiles, and select the most adequate
	// terrain for it.
	RBSet<TerrainConstraint> constraints;
	for (const TerrainConstraint& E_constraint : dummy_constraints) {
		HashMap<int, int> terrain_count;

		// Count the number of occurrences per terrain.
		HashMap<Vector2i, TileSet::CellNeighbor> overlapping_terrain_bits =
			E_constraint.get_overlapping_coords_and_peering_bits();
		for (const KeyValue<Vector2i, TileSet::CellNeighbor>& E_overlapping :
			overlapping_terrain_bits) {
			TileData* neighbor_tile_data = nullptr;
			TileMapCell neighbor_cell = get_cell(E_overlapping.key);
			if (neighbor_cell._i16[0] != TileSet::INVALID_SOURCE) {
				Ref<TileSetSource> source = tile_set->get_source(neighbor_cell._i16[0]);
				if (source.is_valid() && source->get_source_kind() == TileSetSource::KIND_ATLAS) {
					TileData* tile_data = source->get_tile_data(
						neighbor_cell.get_atlas_coords(), neighbor_cell._i16[3]);
					if (tile_data && tile_data->get_terrain_set() == p_terrain_set) {
						neighbor_tile_data = tile_data;
					}
				}
			}

			int terrain = neighbor_tile_data ? neighbor_tile_data->get_terrain_peering_bit(
												   TileSet::CellNeighbor(E_overlapping.value))
											 : -1;
			if (!p_ignore_empty_terrains || terrain >= 0) {
				if (!terrain_count.has(terrain)) {
					terrain_count[terrain] = 0;
				}
				terrain_count[terrain] += 1;
			}
		}

		// Get the terrain with the max number of occurrences.
		int max = 0;
		int max_terrain = -1;
		for (const KeyValue<int, int>& E_terrain_count : terrain_count) {
			if (E_terrain_count.value > max) {
				max = E_terrain_count.value;
				max_terrain = E_terrain_count.key;
			}
		}

		// Set the adequate terrain.
		if (max > 0) {
			TerrainConstraint c = E_constraint;
			c.set_terrain(max_terrain);
			constraints.insert(c);
		}
	}

	// Add the centers as constraints.
	for (Vector2i E_coords : p_painted) {
		TileData* tile_data = nullptr;
		TileMapCell cell = get_cell(E_coords);
		if (cell._i16[0] != TileSet::INVALID_SOURCE) {
			Ref<TileSetSource> source = tile_set->get_source(cell._i16[0]);
			if (source.is_valid() && source->get_source_kind() == TileSetSource::KIND_ATLAS) {
				tile_data =
					source->get_tile_data(cell.get_atlas_coords(), cell._i16[3]);
			}
		}

		int terrain = (tile_data && tile_data->get_terrain_set() == p_terrain_set)
						  ? tile_data->get_terrain()
						  : -1;
		if (!p_ignore_empty_terrains || terrain >= 0) {
			constraints.insert(TerrainConstraint(tile_set, E_coords, terrain));
		}
	}

	return constraints;
}

void TileMapLayer::_update_notify_local_transform()
{
	bool notify = is_using_kinematic_bodies() || is_y_sort_enabled();
	if (!notify) {
		if (is_y_sort_enabled()) {
			notify = true;
		}
	}
	set_notify_local_transform(notify);
}

void TileMapLayer::_deferred_internal_update()
{
	// Other updates.
	if (!pending_update) {
		return;
	}

	// Update dirty quadrants on layers.
	_internal_update(false);
}

void TileMapLayer::_internal_update(bool p_force_cleanup)
{
	// Find TileData that need a runtime modification.
	// This may add cells to the dirty list if a runtime modification has been notified.
	_build_runtime_update_tile_data(p_force_cleanup);

	// Callback for implementing custom subsystems.
	// This may add to the dirty list if some cells are changed inside _update_cells.
	_update_cells_callback(p_force_cleanup);

	// Update all subsystems.
	_rendering_update(p_force_cleanup);
#ifndef PHYSICS_2D_DISABLED
	_physics_update(p_force_cleanup);
#endif // PHYSICS_2D_DISABLED
#ifndef NAVIGATION_2D_DISABLED
	_navigation_update(p_force_cleanup);
#endif // NAVIGATION_2D_DISABLED
	_scenes_update(p_force_cleanup);
#ifdef DEBUG_ENABLED
	_debug_update(p_force_cleanup);
#endif // DEBUG_ENABLED

	_clear_runtime_update_tile_data();

	// Clear the "what is dirty" flags.
	for (int i = 0; i < DIRTY_FLAGS_MAX; i++) {
		dirty_flags[i] = false;
	}

	// List the cells to delete definitely.
	Vector<Vector2i> to_delete;
	for (SelfList<CellData>* cell_data_list_element = dirty_cell_list.first();
		 cell_data_list_element; cell_data_list_element = cell_data_list_element->next()) {
		CellData& cell_data = *cell_data_list_element->self();
		// Select the cell from tile_map if it is invalid.
		if (cell_data.cell._i16[0] == TileSet::INVALID_SOURCE) {
			to_delete.push_back(cell_data.coords);
		}
	}

	// Remove cells that are empty after the cleanup.
	for (const Vector2i& coords : to_delete) {
		tile_map_layer_data.erase(coords);
	}

	// Clear the dirty cells list.
	dirty_cell_list.clear();

	pending_update = false;
}

void TileMapLayer::_physics_interpolated_changed()
{
	bool interpolated = is_physics_interpolated();
	bool needs_reset = interpolated && is_visible_in_tree();

	for (const KeyValue<Vector2i, Ref<RenderingQuadrant>>& kv : rendering_quadrant_map) {
		for (const RID& ci : kv.value->canvas_items) {
			if (ci.is_valid()) {
				Renderer::canvas_item_set_interpolated(ci, interpolated);
				if (needs_reset) {
					Renderer::canvas_item_reset_physics_interpolation(ci);
				}
			}
		}
	}

	for (const KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
		for (const LocalVector<RID>& polygons : E.value.occluders) {
			for (const RID& occluder_id : polygons) {
				if (occluder_id.is_valid()) {
					Renderer::canvas_light_occluder_set_interpolated(occluder_id, interpolated);
					if (needs_reset) {
						Renderer::canvas_light_occluder_reset_physics_interpolation(occluder_id);
					}
				}
			}
		}
	}
}

#ifdef TOOLS_ENABLED
bool TileMapLayer::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	return tile_set.is_valid() &&
		   get_cell_source_id(local_to_map(p_point)) != TileSet::INVALID_SOURCE;
}
#endif

Rect2 TileMapLayer::get_rect(bool& r_changed) const
{
	if (tile_set.is_null()) {
		r_changed = rect_cache != Rect2();
		return Rect2();
	}

	// Compute the displayed area of the tilemap.
	r_changed = false;
#ifdef DEBUG_ENABLED

	if (rect_cache_dirty) {
		Rect2 r_total;
		bool first = true;
		for (const KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
			Rect2 r;
			r.position = tile_set->map_to_local(E.key);
			r.size = Size2();
			if (first) {
				r_total = r;
				first = false;
			}
			else {
				r_total = r_total.merge(r);
			}
		}

		r_changed = rect_cache != r_total;

		rect_cache = r_total;
		rect_cache_dirty = false;
	}
#endif
	return rect_cache;
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMapLayer::terrain_fill_constraints(
	const Vector<Vector2i>& p_to_replace, int p_terrain_set,
	const RBSet<TerrainConstraint>& p_constraints) const
{
	return HashMap<Vector2i, TileSet::TerrainsPattern>();
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMapLayer::terrain_fill_connect(
	const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
	bool p_ignore_empty_terrains) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), (HashMap<Vector2i, TileSet::TerrainsPattern>()));
	ERR_FAIL_INDEX_V(p_terrain_set, tile_set->get_terrain_sets_count(),
		(HashMap<Vector2i, TileSet::TerrainsPattern>()));

	// Build list and set of tiles that can be modified (painted and their surroundings).
	Vector<Vector2i> can_modify_list;
	RBSet<Vector2i> can_modify_set;
	RBSet<Vector2i> painted_set;
	for (int i = p_coords_array.size() - 1; i >= 0; i--) {
		const Vector2i& coords = p_coords_array[i];
		can_modify_list.push_back(coords);
		can_modify_set.insert(coords);
		painted_set.insert(coords);
	}
	for (Vector2i coords : p_coords_array) {
		// Find the adequate neighbor.
		for (int j = 0; j < TileSet::CELL_NEIGHBOR_MAX; j++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(j);
			if (tile_set->is_existing_neighbor(bit)) {
				Vector2i neighbor = tile_set->get_neighbor_cell(coords, bit);
				if (!can_modify_set.has(neighbor)) {
					can_modify_list.push_back(neighbor);
					can_modify_set.insert(neighbor);
				}
			}
		}
	}

	// Build a set, out of the possibly modified tiles, of the one with a center bit that is set (or
	// will be) to the painted terrain.
	RBSet<Vector2i> cells_with_terrain_center_bit;
	for (Vector2i coords : can_modify_set) {
		bool connect = false;
		if (painted_set.has(coords)) {
			connect = true;
		}
		else {
			// Get the center bit of the cell.
			TileData* tile_data = nullptr;
			TileMapCell cell = get_cell(coords);
			if (cell._i16[0] != TileSet::INVALID_SOURCE) {
				Ref<TileSetSource> source = tile_set->get_source(cell._i16[0]);
				if (source.is_valid() && source->get_source_kind() == TileSetSource::KIND_ATLAS) {
					tile_data =
						source->get_tile_data(cell.get_atlas_coords(), cell._i16[3]);
				}
			}

			if (tile_data && tile_data->get_terrain_set() == p_terrain_set &&
				tile_data->get_terrain() == p_terrain) {
				connect = true;
			}
		}
		if (connect) {
			cells_with_terrain_center_bit.insert(coords);
		}
	}

	RBSet<TerrainConstraint> constraints;

	// Add new constraints from the path drawn.
	for (Vector2i coords : p_coords_array) {
		// Constraints on the center bit.
		TerrainConstraint c = TerrainConstraint(tile_set, coords, p_terrain);
		c.set_priority(10);
		constraints.insert(c);

		// Constraints on the connecting bits.
		for (int j = 0; j < TileSet::CELL_NEIGHBOR_MAX; j++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(j);
			if (tile_set->is_valid_terrain_peering_bit(p_terrain_set, bit)) {
				c = TerrainConstraint(tile_set, coords, bit, p_terrain);
				c.set_priority(10);
				if ((int(bit) % 2) == 0) {
					// Side peering bits: add the constraint if the center is of the same terrain.
					Vector2i neighbor = tile_set->get_neighbor_cell(coords, bit);
					if (cells_with_terrain_center_bit.has(neighbor)) {
						constraints.insert(c);
					}
				}
				else {
					// Corner peering bits: add the constraint if all tiles on the constraint has
					// the same center bit.
					HashMap<Vector2i, TileSet::CellNeighbor> overlapping_terrain_bits =
						c.get_overlapping_coords_and_peering_bits();
					bool valid = true;
					for (KeyValue<Vector2i, TileSet::CellNeighbor> kv : overlapping_terrain_bits) {
						if (!cells_with_terrain_center_bit.has(kv.key)) {
							valid = false;
							break;
						}
					}
					if (valid) {
						constraints.insert(c);
					}
				}
			}
		}
	}

	// Fills in the constraint list from existing tiles.
	for (TerrainConstraint c : _get_terrain_constraints_from_painted_cells_list(
			 painted_set, p_terrain_set, p_ignore_empty_terrains)) {
		constraints.insert(c);
	}

	// Fill the terrains.
	return terrain_fill_constraints(can_modify_list, p_terrain_set, constraints);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMapLayer::terrain_fill_path(
	const Vector<Vector2i>& p_coords_array, int p_terrain_set, int p_terrain,
	bool p_ignore_empty_terrains) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), (HashMap<Vector2i, TileSet::TerrainsPattern>()));
	ERR_FAIL_INDEX_V(p_terrain_set, tile_set->get_terrain_sets_count(),
		(HashMap<Vector2i, TileSet::TerrainsPattern>()));
	HashMap<Vector2i, TileSet::TerrainsPattern> output;

	// Make sure the path is correct and build the peering bit list while doing it.
	Vector<TileSet::CellNeighbor> neighbor_list;
	for (int i = 0; i < p_coords_array.size() - 1; i++) {
		// Find the adequate neighbor.
		TileSet::CellNeighbor found_bit = TileSet::CELL_NEIGHBOR_MAX;
		for (int j = 0; j < TileSet::CELL_NEIGHBOR_MAX; j++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(j);
			if (tile_set->is_existing_neighbor(bit)) {
				if (tile_set->get_neighbor_cell(p_coords_array[i], bit) == p_coords_array[i + 1]) {
					found_bit = bit;
					break;
				}
			}
		}
		ERR_FAIL_COND_V_MSG(found_bit == TileSet::CELL_NEIGHBOR_MAX, output,
			vformat("Invalid terrain path, %s is not a neighboring tile of %s",
				p_coords_array[i + 1], p_coords_array[i]));
		neighbor_list.push_back(found_bit);
	}

	// Build list and set of tiles that can be modified (painted and their surroundings).
	Vector<Vector2i> can_modify_list;
	RBSet<Vector2i> can_modify_set;
	RBSet<Vector2i> painted_set;
	for (int i = p_coords_array.size() - 1; i >= 0; i--) {
		const Vector2i& coords = p_coords_array[i];
		can_modify_list.push_back(coords);
		can_modify_set.insert(coords);
		painted_set.insert(coords);
	}
	for (Vector2i coords : p_coords_array) {
		// Find the adequate neighbor.
		for (int j = 0; j < TileSet::CELL_NEIGHBOR_MAX; j++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(j);
			if (tile_set->is_valid_terrain_peering_bit(p_terrain_set, bit)) {
				Vector2i neighbor = tile_set->get_neighbor_cell(coords, bit);
				if (!can_modify_set.has(neighbor)) {
					can_modify_list.push_back(neighbor);
					can_modify_set.insert(neighbor);
				}
			}
		}
	}

	RBSet<TerrainConstraint> constraints;

	// Add new constraints from the path drawn.
	for (Vector2i coords : p_coords_array) {
		// Constraints on the center bit.
		TerrainConstraint c = TerrainConstraint(tile_set, coords, p_terrain);
		c.set_priority(10);
		constraints.insert(c);
	}
	for (int i = 0; i < p_coords_array.size() - 1; i++) {
		// Constraints on the peering bits.
		TerrainConstraint c =
			TerrainConstraint(tile_set, p_coords_array[i], neighbor_list[i], p_terrain);
		c.set_priority(10);
		constraints.insert(c);
	}

	// Fills in the constraint list from existing tiles.
	for (TerrainConstraint c : _get_terrain_constraints_from_painted_cells_list(
			 painted_set, p_terrain_set, p_ignore_empty_terrains)) {
		constraints.insert(c);
	}

	// Fill the terrains.
	return terrain_fill_constraints(can_modify_list, p_terrain_set, constraints);
}

HashMap<Vector2i, TileSet::TerrainsPattern> TileMapLayer::terrain_fill_pattern(
	const Vector<Vector2i>& p_coords_array, int p_terrain_set,
	TileSet::TerrainsPattern p_terrains_pattern, bool p_ignore_empty_terrains) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), (HashMap<Vector2i, TileSet::TerrainsPattern>()));
	ERR_FAIL_INDEX_V(p_terrain_set, tile_set->get_terrain_sets_count(),
		(HashMap<Vector2i, TileSet::TerrainsPattern>()));

	// Build list and set of tiles that can be modified (painted and their surroundings).
	Vector<Vector2i> can_modify_list;
	RBSet<Vector2i> can_modify_set;
	RBSet<Vector2i> painted_set;
	for (int i = p_coords_array.size() - 1; i >= 0; i--) {
		const Vector2i& coords = p_coords_array[i];
		can_modify_list.push_back(coords);
		can_modify_set.insert(coords);
		painted_set.insert(coords);
	}
	for (Vector2i coords : p_coords_array) {
		// Find the adequate neighbor.
		for (int j = 0; j < TileSet::CELL_NEIGHBOR_MAX; j++) {
			TileSet::CellNeighbor bit = TileSet::CellNeighbor(j);
			if (tile_set->is_existing_neighbor(bit)) {
				Vector2i neighbor = tile_set->get_neighbor_cell(coords, bit);
				if (!can_modify_set.has(neighbor)) {
					can_modify_list.push_back(neighbor);
					can_modify_set.insert(neighbor);
				}
			}
		}
	}

	// Add constraint by the new ones.
	RBSet<TerrainConstraint> constraints;

	// Add new constraints from the path drawn.
	for (Vector2i coords : p_coords_array) {
		// Constraints on the center bit.
		RBSet<TerrainConstraint> added_constraints =
			_get_terrain_constraints_from_added_pattern(coords, p_terrain_set, p_terrains_pattern);
		for (TerrainConstraint c : added_constraints) {
			c.set_priority(10);
			constraints.insert(c);
		}
	}

	// Fills in the constraint list from modified tiles border.
	for (TerrainConstraint c : _get_terrain_constraints_from_painted_cells_list(
			 painted_set, p_terrain_set, p_ignore_empty_terrains)) {
		constraints.insert(c);
	}

	// Fill the terrains.
	return terrain_fill_constraints(can_modify_list, p_terrain_set, constraints);
}

TileMapCell TileMapLayer::get_cell(const Vector2i& p_coords) const
{
	if (!tile_map_layer_data.has(p_coords)) {
		return TileMapCell();
	}
	else {
		return tile_map_layer_data.find(p_coords)->value.cell;
	}
}

void TileMapLayer::compute_transformed_tile_dest_rect(Rect2& r_dest_rect, bool& r_transpose,
	const Vector2& p_position, const Vector2& p_dest_rect_size, const TileData* p_tile_data,
	int p_alternative_tile)
{
	DEV_ASSERT(p_tile_data);
	// Conceptually the order of transformations is (starting from the tile centered at the origin):
	// - Per TileSet-tile transforms (transpose then flips).
	// - Translation so texture origin is at the origin.
	// - Per TileMapLayer-cell transforms (transpose then flips).
	// - Translation to target position.

	const bool tile_transpose = p_tile_data->get_transpose();
	const bool tile_flip_h = p_tile_data->get_flip_h();
	const bool tile_flip_v = p_tile_data->get_flip_v();

	const Vector2 texture_origin = p_tile_data->get_texture_origin();

	const bool cell_transpose = bool(p_alternative_tile & TileSetAtlasSource::TRANSFORM_TRANSPOSE);
	const bool cell_flip_h = bool(p_alternative_tile & TileSetAtlasSource::TRANSFORM_FLIP_H);
	const bool cell_flip_v = bool(p_alternative_tile & TileSetAtlasSource::TRANSFORM_FLIP_V);

	const bool final_transpose = tile_transpose != cell_transpose;
	const bool final_flip_h = cell_flip_h != (cell_transpose ? tile_flip_v : tile_flip_h);
	const bool final_flip_v = cell_flip_v != (cell_transpose ? tile_flip_h : tile_flip_v);

	// Rect draw commands swap the size based on the passed transpose, so the size is left
	// non-tranposed here. Position calculations need to use transposed size though.
	Rect2 dest_rect;
	dest_rect.size = p_dest_rect_size;
	dest_rect.size.x += FP_ADJUST;
	dest_rect.size.y += FP_ADJUST;
	Vector2 transposed_size =
		final_transpose ? Vector2(dest_rect.size.y, dest_rect.size.x) : dest_rect.size;
	if (final_flip_h) {
		dest_rect.size.x = -dest_rect.size.x;
	}
	if (final_flip_v) {
		dest_rect.size.y = -dest_rect.size.y;
	}

	dest_rect.position = -0.5f * transposed_size;
	dest_rect.position -=
		cell_transpose ? Vector2(texture_origin.y, texture_origin.x) : texture_origin;
	if (cell_flip_h) {
		dest_rect.position.x = -(dest_rect.position.x + transposed_size.x);
	}
	if (cell_flip_v) {
		dest_rect.position.y = -(dest_rect.position.y + transposed_size.y);
	}
	dest_rect.position += p_position;

	r_dest_rect = dest_rect;
	r_transpose = final_transpose;
}

void TileMapLayer::set_cell(const Vector2i& p_coords, int p_source_id,
	const Vector2i& p_atlas_coords, int p_alternative_tile)
{
	// Set the current cell tile (using integer position).
	Vector2i pk(p_coords);
	HashMap<Vector2i, CellData>::Iterator E = tile_map_layer_data.find(pk);

	int source_id = p_source_id;
	Vector2i atlas_coords = p_atlas_coords;
	int alternative_tile = p_alternative_tile;

	if ((source_id == TileSet::INVALID_SOURCE ||
			atlas_coords == TileSetSource::INVALID_ATLAS_COORDS ||
			alternative_tile == TileSetSource::INVALID_TILE_ALTERNATIVE) &&
		(source_id != TileSet::INVALID_SOURCE ||
			atlas_coords != TileSetSource::INVALID_ATLAS_COORDS ||
			alternative_tile != TileSetSource::INVALID_TILE_ALTERNATIVE)) {
		source_id = TileSet::INVALID_SOURCE;
		atlas_coords = TileSetSource::INVALID_ATLAS_COORDS;
		alternative_tile = TileSetSource::INVALID_TILE_ALTERNATIVE;
	}

	if (!E) {
		if (source_id == TileSet::INVALID_SOURCE) {
			return; // Nothing to do, the tile is already empty.
		}

		// Insert a new cell in the tile map.
		CellData new_cell_data;
		new_cell_data.coords = pk;
		E = tile_map_layer_data.insert(pk, new_cell_data);
	}
	else {
		if (E->value.cell._i16[0] == source_id &&
			E->value.cell.get_atlas_coords() == atlas_coords &&
			E->value.cell._i16[3] == alternative_tile) {
			return; // Nothing changed.
		}
	}

	TileMapCell& c = E->value.cell;
	c._i16[0] = source_id;
	c.set_atlas_coords(atlas_coords);
	c._i16[3] = alternative_tile;

	// Make the given cell dirty.
	if (!E->value.dirty_list_element.in_list()) {
		dirty_cell_list.add(&(E->value.dirty_list_element));
	}
	_queue_internal_update();

	used_rect_cache_dirty = true;
}

void TileMapLayer::erase_cell(const Vector2i& p_coords)
{
	set_cell(p_coords, TileSet::INVALID_SOURCE, TileSetSource::INVALID_ATLAS_COORDS,
		TileSetSource::INVALID_TILE_ALTERNATIVE);
}

void TileMapLayer::clear()
{
	// Remove all tiles.
	for (KeyValue<Vector2i, CellData>& kv : tile_map_layer_data) {
		erase_cell(kv.key);
	}
	used_rect_cache_dirty = true;
}

int TileMapLayer::get_cell_source_id(const Vector2i& p_coords) const
{
	// Get a cell source id from position.
	HashMap<Vector2i, CellData>::ConstIterator E = tile_map_layer_data.find(p_coords);

	if (!E) {
		return TileSet::INVALID_SOURCE;
	}

	return E->value.cell._i16[0];
}

Vector2i TileMapLayer::get_cell_atlas_coords(const Vector2i& p_coords) const
{
	// Get a cell source id from position.
	HashMap<Vector2i, CellData>::ConstIterator E = tile_map_layer_data.find(p_coords);

	if (!E) {
		return TileSetSource::INVALID_ATLAS_COORDS;
	}

	return E->value.cell.get_atlas_coords();
}

int TileMapLayer::get_cell_alternative_tile(const Vector2i& p_coords) const
{
	// Get a cell source id from position.
	HashMap<Vector2i, CellData>::ConstIterator E = tile_map_layer_data.find(p_coords);

	if (!E) {
		return TileSetSource::INVALID_TILE_ALTERNATIVE;
	}

	return E->value.cell._i16[3];
}

TileData* TileMapLayer::get_cell_tile_data(const Vector2i& p_coords) const
{
	int source_id = get_cell_source_id(p_coords);
	if (source_id == TileSet::INVALID_SOURCE) {
		return nullptr;
	}

	Ref<TileSetSource> source = tile_set->get_source(source_id);
	if (source.is_valid() && source->get_source_kind() == TileSetSource::KIND_ATLAS) {
		return source->get_tile_data(
			get_cell_atlas_coords(p_coords), get_cell_alternative_tile(p_coords));
	}

	return nullptr;
}

Rect2i TileMapLayer::get_used_rect() const
{
	// Return the rect of the currently used area.
	if (used_rect_cache_dirty) {
		used_rect_cache = Rect2i();

		bool first = true;
		for (const KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
			const TileMapCell& c = E.value.cell;
			if (c._i16[0] == TileSet::INVALID_SOURCE) {
				continue;
			}
			if (first) {
				used_rect_cache = Rect2i(E.key, Size2i());
				first = false;
			}
			else {
				used_rect_cache.expand_to(E.key);
			}
		}
		if (!first) {
			// Only if we have at least one cell.
			// The cache expands to top-left coordinate, so we add one full tile.
			used_rect_cache.size += Vector2i(1, 1);
		}
		used_rect_cache_dirty = false;
	}

	return used_rect_cache;
}

bool TileMapLayer::is_cell_flipped_h(const Vector2i& p_coords) const
{
	return get_cell_alternative_tile(p_coords) & TileSetAtlasSource::TRANSFORM_FLIP_H;
}

bool TileMapLayer::is_cell_flipped_v(const Vector2i& p_coords) const
{
	return get_cell_alternative_tile(p_coords) & TileSetAtlasSource::TRANSFORM_FLIP_V;
}

bool TileMapLayer::is_cell_transposed(const Vector2i& p_coords) const
{
	return get_cell_alternative_tile(p_coords) & TileSetAtlasSource::TRANSFORM_TRANSPOSE;
}

#ifndef PHYSICS_2D_DISABLED
bool TileMapLayer::has_body_rid(RID p_physics_body) const
{
	return bodies_coords.has(p_physics_body);
}

Vector2i TileMapLayer::get_coords_for_body_rid(RID p_physics_body) const
{
	const Vector2i* found = bodies_coords.getptr(p_physics_body);
	ERR_FAIL_NULL_V(found, Vector2i());
	return *found;
}
#endif // PHYSICS_2D_DISABLED

void TileMapLayer::update_internals() { _internal_update(false); }

Vector2i TileMapLayer::map_pattern(const Vector2i& p_position_in_tilemap,
	const Vector2i& p_coords_in_pattern, Ref<TileMapPattern> p_pattern)
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->map_pattern(p_position_in_tilemap, p_coords_in_pattern, p_pattern);
}

Vector2i TileMapLayer::get_neighbor_cell(
	const Vector2i& p_coords, TileSet::CellNeighbor p_cell_neighbor) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->get_neighbor_cell(p_coords, p_cell_neighbor);
}

Vector2 TileMapLayer::map_to_local(const Vector2i& p_pos) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2());
	return tile_set->map_to_local(p_pos);
}

Vector2i TileMapLayer::local_to_map(const Vector2& p_pos) const
{
	ERR_FAIL_COND_V(tile_set.is_null(), Vector2i());
	return tile_set->local_to_map(p_pos);
}

bool TileMapLayer::is_enabled() const { return enabled; }

Ref<TileSet> TileMapLayer::get_tile_set() const { return tile_set; }

void TileMapLayer::set_highlight_mode(HighlightMode p_highlight_mode)
{
	if (p_highlight_mode == highlight_mode) {
		return;
	}
	highlight_mode = p_highlight_mode;
	dirty_flags[DIRTY_FLAGS_LAYER_HIGHLIGHT_MODE] = true;
	_queue_internal_update();
}

TileMapLayer::HighlightMode TileMapLayer::get_highlight_mode() const { return highlight_mode; }

void TileMapLayer::set_tile_map_data_from_array(const Vector<uint8_t>& p_data)
{
	if (p_data.is_empty()) {
		clear();
		return;
	}

	const int cell_data_struct_size = 12;

	int size = p_data.size();
	const uint8_t* ptr = p_data.ptr();

	// Index in the array.
	int index = 0;

	// First extract the data version.
	ERR_FAIL_COND_MSG(size < 2, "Corrupted tile map data: not enough bytes.");
	uint16_t format = decode_uint16(&ptr[index]);
	index += 2;
	ERR_FAIL_COND_MSG(format >= TileMapLayerDataFormat::TILE_MAP_LAYER_DATA_FORMAT_MAX,
		vformat("Unsupported tile map data format: %s. Expected format ID lower or equal to: %s",
			format, TileMapLayerDataFormat::TILE_MAP_LAYER_DATA_FORMAT_MAX - 1));

	// Clear the TileMap.
	clear();

	while (index < size) {
		ERR_FAIL_COND_MSG(index + cell_data_struct_size > size,
			vformat("Corrupted tile map data: tiles might be missing."));

		// Get a pointer at the start of the cell data.
		const uint8_t* cell_data_ptr = &ptr[index];

		// Extracts position in TileMap.
		int16_t x = decode_uint16(&cell_data_ptr[0]);
		int16_t y = decode_uint16(&cell_data_ptr[2]);

		// Extracts the tile identifiers.
		uint16_t source_id = decode_uint16(&cell_data_ptr[4]);
		uint16_t atlas_coords_x = decode_uint16(&cell_data_ptr[6]);
		uint16_t atlas_coords_y = decode_uint16(&cell_data_ptr[8]);
		uint16_t alternative_tile = decode_uint16(&cell_data_ptr[10]);

		set_cell(
			Vector2i(x, y), source_id, Vector2i(atlas_coords_x, atlas_coords_y), alternative_tile);
		index += cell_data_struct_size;
	}
}

Vector<uint8_t> TileMapLayer::get_tile_map_data_as_array() const
{
	const int cell_data_struct_size = 12;

	Vector<uint8_t> tile_map_data_array;
	if (tile_map_layer_data.is_empty()) {
		return tile_map_data_array;
	}

	tile_map_data_array.resize(2 + tile_map_layer_data.size() * cell_data_struct_size);
	uint8_t* ptr = tile_map_data_array.ptrw();

	// Index in the array.
	int index = 0;

	// Save the version.
	encode_uint16(TileMapLayerDataFormat::TILE_MAP_LAYER_DATA_FORMAT_MAX - 1, &ptr[index]);
	index += 2;

	// Save in highest format.
	for (const KeyValue<Vector2i, CellData>& E : tile_map_layer_data) {
		// Get a pointer at the start of the cell data.
		uint8_t* cell_data_ptr = (uint8_t*)&ptr[index];

		// Store position in TileMap.
		encode_uint16((int16_t)(E.key.x), &cell_data_ptr[0]);
		encode_uint16((int16_t)(E.key.y), &cell_data_ptr[2]);

		// Store the tile identifiers.
		encode_uint16(E.value.cell._i16[0], &cell_data_ptr[4]);
		encode_uint16(E.value.cell._i16[1], &cell_data_ptr[6]);
		encode_uint16(E.value.cell._i16[2], &cell_data_ptr[8]);
		encode_uint16(E.value.cell._i16[3], &cell_data_ptr[10]);

		index += cell_data_struct_size;
	}

	return tile_map_data_array;
}

int TileMapLayer::get_y_sort_origin() const { return y_sort_origin; }

bool TileMapLayer::is_x_draw_order_reversed() const { return x_draw_order_reversed; }

int TileMapLayer::get_rendering_quadrant_size() const { return rendering_quadrant_size; }

bool TileMapLayer::is_collision_enabled() const { return collision_enabled; }

bool TileMapLayer::is_using_kinematic_bodies() const { return use_kinematic_bodies; }

TileMapLayer::DebugVisibilityMode TileMapLayer::get_collision_visibility_mode() const
{
	return collision_visibility_mode;
}

int TileMapLayer::get_physics_quadrant_size() const { return physics_quadrant_size; }

bool TileMapLayer::is_occlusion_enabled() const { return occlusion_enabled; }

#ifndef NAVIGATION_2D_DISABLED

bool TileMapLayer::is_navigation_enabled() const { return navigation_enabled; }

RID TileMapLayer::get_navigation_map() const
{
	if (navigation_map_override.is_valid()) {
		return navigation_map_override;
	}
	else if (is_inside_tree()) {
		return get_world_2d()->get_navigation_map();
	}
	return RID();
}

TileMapLayer::DebugVisibilityMode TileMapLayer::get_navigation_visibility_mode() const
{
	return navigation_visibility_mode;
}

#endif // NAVIGATION_2D_DISABLED

TileMapLayer::TileMapLayer() { set_notify_transform(true); }

TileMapLayer::~TileMapLayer()
{
	clear();
	_internal_update(true);
}

void TileMapLayer::_build_runtime_update_tile_data_for_cell(CellData&, bool, bool) {}

void TileMapLayer::_scenes_update_cell(CellData&) {}

void TileMapLayer::_queue_internal_update() {}

void TileMapLayer::notify_runtime_tile_data_update() {}

void TileMapLayer::_navigation_update_cell(CellData&) {}

void TileMapLayer::draw_tile(
	RID, Vector2 const&, Ref<TileSet>, int, Vector2i const&, int, int, TileData const*, float)
{
}

void TileMapLayer::_update_cells_callback(bool) {}

void TileMapLayer::set_use_kinematic_bodies(bool) {}

void TileMapLayer::set_rendering_quadrant_size(int) {}

void TileMapLayer::set_pattern(Vector2i const&, Ref<TileMapPattern>) {}

void TileMapLayer::set_navigation_visibility_mode(TileMapLayer::DebugVisibilityMode) {}

void TileMapLayer::set_navigation_map(RID) {}

void TileMapLayer::set_navigation_enabled(bool) {}

void TileMapLayer::set_enabled(bool) {}

void TileMapLayer::set_collision_visibility_mode(TileMapLayer::DebugVisibilityMode) {}

void TileMapLayer::_scenes_draw_cell_debug(RID const&, Vector2 const&, CellData const&) {}

void TileMapLayer::_rendering_update(bool) {}

void TileMapLayer::_rendering_draw_cell_debug(RID const&, Vector2 const&, CellData const&) {}

void TileMapLayer::_physics_update(bool) {}

void TileMapLayer::_navigation_draw_cell_debug(RID const&, Vector2 const&, CellData const&) {}

void TileMapLayer::fix_invalid_tiles() {}

void TileMapLayer::_update_self_texture_repeat(RSE::CanvasItemTextureRepeat p_texture_repeat) {}

void TileMapLayer::_update_self_texture_filter(RSE::CanvasItemTextureFilter p_texture_filter) {}

void TileMapLayer::set_z_index(int p_z_index) {}

void TileMapLayer::set_y_sort_enabled(bool p_y_sort_enabled) {}

void TileMapLayer::set_self_modulate(const Color& p_self_modulate) {}

void TileMapLayer::set_light_mask(int p_light_mask) {}

// ---------------------------------------------------------------------------
// TerrainConstraint
// ---------------------------------------------------------------------------

HashMap<Vector2i, TileSet::CellNeighbor>
TerrainConstraint::get_overlapping_coords_and_peering_bits() const
{
	ERR_FAIL_COND_V(is_center_bit(), (HashMap<Vector2i, TileSet::CellNeighbor>()));
	ERR_FAIL_COND_V(tile_set.is_null(), (HashMap<Vector2i, TileSet::CellNeighbor>()));
	HashMap<Vector2i, TileSet::CellNeighbor> output;

	TileSet::TileShape shape = tile_set->get_tile_shape();
	if (shape == TileSet::TILE_SHAPE_SQUARE) {
		switch (bit) {
		case 1:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_RIGHT_SIDE;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_LEFT_SIDE;
			break;
		case 2:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER;
			output[tile_set->get_neighbor_cell(
				base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER)] =
				TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER;
			break;
		case 3:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_SIDE;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_SIDE;
			break;
		default:
			ERR_FAIL_V(output);
		}
	}
	else if (shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		switch (bit) {
		case 1:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE;
			break;
		case 2:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_CORNER;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_LEFT_CORNER;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_CORNER)] = TileSet::CELL_NEIGHBOR_TOP_CORNER;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE)] = TileSet::CELL_NEIGHBOR_RIGHT_CORNER;
			break;
		case 3:
			output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE;
			output[tile_set->get_neighbor_cell(base_cell_coords,
				TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE;
			break;
		default:
			ERR_FAIL_V(output);
		}
	}
	else {
		// Half offset shapes.
		TileSet::TileOffsetAxis offset_axis = tile_set->get_tile_offset_axis();
		if (offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
			switch (bit) {
			case 1:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_RIGHT_SIDE;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_LEFT_SIDE;
				break;
			case 2:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_CORNER;
				break;
			case 3:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE;
				break;
			case 4:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_CORNER;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER;
				break;
			case 5:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE;
				break;
			default:
				ERR_FAIL_V(output);
			}
		}
		else {
			switch (bit) {
			case 1:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_RIGHT_CORNER;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE)] =
					TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER;
				break;
			case 2:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE;
				break;
			case 3:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE)] = TileSet::CELL_NEIGHBOR_LEFT_CORNER;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER;
				break;
			case 4:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_SIDE;
				output[tile_set->get_neighbor_cell(base_cell_coords,
					TileSet::CELL_NEIGHBOR_BOTTOM_SIDE)] = TileSet::CELL_NEIGHBOR_TOP_SIDE;
				break;
			case 5:
				output[base_cell_coords] = TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE;
				output[tile_set->get_neighbor_cell(
					base_cell_coords, TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE)] =
					TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE;
				break;
			default:
				ERR_FAIL_V(output);
			}
		}
	}
	return output;
}

TerrainConstraint::TerrainConstraint(
	Ref<TileSet> p_tile_set, const Vector2i& p_position, int p_terrain)
{
	ERR_FAIL_COND(p_tile_set.is_null());
	tile_set = p_tile_set;
	bit = 0;
	base_cell_coords = p_position;
	terrain = p_terrain;
}

TerrainConstraint::TerrainConstraint(Ref<TileSet> p_tile_set, const Vector2i& p_position,
	const TileSet::CellNeighbor& p_bit, int p_terrain)
{
	// The way we build the constraint make it easy to detect conflicting constraints.
	ERR_FAIL_COND(p_tile_set.is_null());
	tile_set = p_tile_set;

	TileSet::TileShape shape = tile_set->get_tile_shape();
	if (shape == TileSet::TILE_SHAPE_SQUARE) {
		switch (p_bit) {
		case TileSet::CELL_NEIGHBOR_RIGHT_SIDE:
			bit = 1;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
			bit = 2;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_SIDE:
			bit = 3;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_LEFT_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_LEFT_SIDE:
			bit = 1;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_LEFT_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_SIDE:
			bit = 3;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_SIDE);
			break;
		default:
			ERR_FAIL();
			break;
		}
	}
	else if (shape == TileSet::TILE_SHAPE_ISOMETRIC) {
		switch (p_bit) {
		case TileSet::CELL_NEIGHBOR_RIGHT_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
			bit = 1;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_CORNER:
			bit = 2;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
			bit = 3;
			base_cell_coords = p_position;
			break;
		case TileSet::CELL_NEIGHBOR_LEFT_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
			bit = 1;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_CORNER:
			bit = 2;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_CORNER);
			break;
		case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
			bit = 3;
			base_cell_coords =
				tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE);
			break;
		default:
			ERR_FAIL();
			break;
		}
	}
	else {
		// Half-offset shapes.
		TileSet::TileOffsetAxis offset_axis = tile_set->get_tile_offset_axis();
		if (offset_axis == TileSet::TILE_OFFSET_AXIS_HORIZONTAL) {
			switch (p_bit) {
			case TileSet::CELL_NEIGHBOR_RIGHT_SIDE:
				bit = 1;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
				bit = 2;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
				bit = 3;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_CORNER:
				bit = 4;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
				bit = 5;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
				bit = 2;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_LEFT_SIDE:
				bit = 1;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
				bit = 4;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
				bit = 3;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_CORNER:
				bit = 2;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
				bit = 5;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
				bit = 4;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE);
				break;
			default:
				ERR_FAIL();
				break;
			}
		}
		else {
			switch (p_bit) {
			case TileSet::CELL_NEIGHBOR_RIGHT_CORNER:
				bit = 1;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE:
				bit = 2;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER:
				bit = 3;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_SIDE:
				bit = 4;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_CORNER:
				bit = 1;
				base_cell_coords = tile_set->get_neighbor_cell(
					p_position, TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_BOTTOM_LEFT_SIDE:
				bit = 5;
				base_cell_coords = p_position;
				break;
			case TileSet::CELL_NEIGHBOR_LEFT_CORNER:
				bit = 3;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE:
				bit = 2;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_LEFT_CORNER:
				bit = 1;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_LEFT_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_SIDE:
				bit = 4;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_RIGHT_CORNER:
				bit = 3;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_SIDE);
				break;
			case TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE:
				bit = 5;
				base_cell_coords =
					tile_set->get_neighbor_cell(p_position, TileSet::CELL_NEIGHBOR_TOP_RIGHT_SIDE);
				break;
			default:
				ERR_FAIL();
				break;
			}
		}
	}
	terrain = p_terrain;
}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Joint2D
// ---------------------------------------------------------------------------

class PhysicsBody2D;

class Joint2D : public Node2D {
public:
	enum JointType {
		JOINT_PIN,
		JOINT_GROOVE,
		JOINT_DAMPED_SPRING,
	};

private:
	JointType joint_type = JOINT_PIN;
	RID joint;
	RID ba, bb;

	NodePath a;
	NodePath b;
	real_t bias = 0.0f;
	bool exclude_from_collision = true;
	bool configured = false;
	String warning;

	// Pin parameters.
	real_t softness = 0.0f;
	real_t angular_limit_lower = 0.0f;
	real_t angular_limit_upper = 0.0f;
	real_t motor_target_velocity = 0.0f;
	bool motor_enabled = false;
	bool angular_limit_enabled = false;

	// Groove & Spring parameters.
	real_t length = 50.0f;
	real_t initial_offset = 25.0f;
	real_t rest_length = 0.0f;
	real_t stiffness = 20.0f;
	real_t damping = 1.0f;

	void _disconnect_signals();
	void _update_joint(bool p_only_free = false);
	void _configure_joint(RID p_joint, PhysicsBody2D *body_a, PhysicsBody2D *body_b);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(Joint2D, Node2D)
	_FORCE_INLINE_ bool is_configured() const { return configured; }

public:
	Joint2D(JointType p_type = JOINT_PIN);
	~Joint2D();

	void set_joint_type(JointType p_type);
	JointType get_joint_type() const { return joint_type; }

	virtual PackedStringArray get_configuration_warnings() const override;

	void set_node_a(const NodePath &p_node_a);
	NodePath get_node_a() const;

	void set_node_b(const NodePath &p_node_b);
	NodePath get_node_b() const;

	void set_bias(real_t p_bias);
	real_t get_bias() const;

	void set_exclude_nodes_from_collision(bool p_enable);
	bool get_exclude_nodes_from_collision() const;

	// Pin parameters.
	void set_softness(real_t p_softness);
	real_t get_softness() const { return softness; }
	void set_angular_limit_lower(real_t p_angular_limit_lower);
	real_t get_angular_limit_lower() const { return angular_limit_lower; }
	void set_angular_limit_upper(real_t p_angular_limit_upper);
	real_t get_angular_limit_upper() const { return angular_limit_upper; }
	void set_motor_target_velocity(real_t p_motor_target_velocity);
	real_t get_motor_target_velocity() const { return motor_target_velocity; }
	void set_motor_enabled(bool p_motor_enabled);
	bool is_motor_enabled() const { return motor_enabled; }
	void set_angular_limit_enabled(bool p_angular_limit_enabled);
	bool is_angular_limit_enabled() const { return angular_limit_enabled; }

	// Groove & DampedSpring parameters.
	void set_length(real_t p_length);
	real_t get_length() const { return length; }
	void set_initial_offset(real_t p_initial_offset);
	real_t get_initial_offset() const { return initial_offset; }
	void set_rest_length(real_t p_rest_length);
	real_t get_rest_length() const { return rest_length; }
	void set_stiffness(real_t p_stiffness);
	real_t get_stiffness() const { return stiffness; }
	void set_damping(real_t p_damping);
	real_t get_damping() const { return damping; }

	RID get_rid() const { return joint; }
};

#include "servers/display/display_server.hh"

Joint2D::Joint2D(JointType p_type) :
		joint_type(p_type) {
	joint = PhysicsServer2D::joint_create();
	set_hide_clip_children(true);
}

Joint2D::~Joint2D() {
	ERR_FAIL_COND(!PhysicsServer2D::is_initialized());
	PhysicsServer2D::free_rid(joint);
}

void Joint2D::set_joint_type(JointType p_type) {
	if (joint_type == p_type) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	_update_joint(true);
	joint_type = p_type;
	_update_joint();
	queue_redraw();
}

void Joint2D::set_node_a(const NodePath &p_node_a) {
	if (a == p_node_a) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	a = p_node_a;
	_update_joint();
}

NodePath Joint2D::get_node_a() const {
	return a;
}

void Joint2D::set_node_b(const NodePath &p_node_b) {
	if (b == p_node_b) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	b = p_node_b;
	_update_joint();
}

NodePath Joint2D::get_node_b() const {
	return b;
}

void Joint2D::_disconnect_signals() {}

void Joint2D::_update_joint(bool p_only_free) {
	warning = String();
	if (ba.is_valid() && bb.is_valid() && exclude_from_collision) {
		PhysicsServer2D::body_remove_collision_exception(ba, bb);
	}
	ba = RID();
	bb = RID();
	configured = false;

	if (p_only_free || !is_inside_tree()) {
		PhysicsServer2D::joint_clear(joint);
		update_configuration_warnings();
		return;
	}

	Node *node_a = a.is_empty() ? nullptr : get_node_or_null(a);
	Node *node_b = b.is_empty() ? nullptr : get_node_or_null(b);

	PhysicsBody2D *body_a = node_as_physics_body_2d(node_a);
	PhysicsBody2D *body_b = node_as_physics_body_2d(node_b);

	if (!body_a && body_b) {
		SWAP(body_a, body_b);
	}

	if (!body_a || (joint_type != JOINT_PIN && !body_b)) {
		PhysicsServer2D::joint_clear(joint);
		update_configuration_warnings();
		return;
	}

	_configure_joint(joint, body_a, body_b);
	PhysicsServer2D::joint_set_param(joint, PS2DE::JOINT_PARAM_BIAS, bias);

	ba = body_a->get_rid();
	bb = body_b ? body_b->get_rid() : RID();
	if (ba.is_valid() && bb.is_valid() && exclude_from_collision) {
		PhysicsServer2D::body_add_collision_exception(ba, bb);
	}
	configured = true;
	update_configuration_warnings();
}

void Joint2D::_configure_joint(RID p_joint, PhysicsBody2D *body_a, PhysicsBody2D *body_b) {
	switch (joint_type) {
		case JOINT_PIN: {
			PhysicsServer2D::joint_make_pin(p_joint, get_global_position(), body_a->get_rid(), body_b ? body_b->get_rid() : RID());
			PhysicsServer2D::pin_joint_set_param(p_joint, PS2DE::PIN_JOINT_SOFTNESS, softness);
			PhysicsServer2D::pin_joint_set_param(p_joint, PS2DE::PIN_JOINT_LIMIT_UPPER, angular_limit_upper);
			PhysicsServer2D::pin_joint_set_param(p_joint, PS2DE::PIN_JOINT_LIMIT_LOWER, angular_limit_lower);
			PhysicsServer2D::pin_joint_set_param(p_joint, PS2DE::PIN_JOINT_MOTOR_TARGET_VELOCITY, motor_target_velocity);
			PhysicsServer2D::pin_joint_set_flag(p_joint, PS2DE::PIN_JOINT_FLAG_MOTOR_ENABLED, motor_enabled);
			PhysicsServer2D::pin_joint_set_flag(p_joint, PS2DE::PIN_JOINT_FLAG_ANGULAR_LIMIT_ENABLED, angular_limit_enabled);
		} break;
		case JOINT_GROOVE: {
			Transform2D gt = get_global_transform();
			Vector2 groove_A1 = gt.get_origin();
			Vector2 groove_A2 = gt.xform(Vector2(0, length));
			Vector2 anchor_B = gt.xform(Vector2(0, initial_offset));
			PhysicsServer2D::joint_make_groove(p_joint, groove_A1, groove_A2, anchor_B, body_a->get_rid(), body_b->get_rid());
		} break;
		case JOINT_DAMPED_SPRING: {
			Transform2D gt = get_global_transform();
			Vector2 anchor_A = gt.get_origin();
			Vector2 anchor_B = gt.xform(Vector2(0, length));
			PhysicsServer2D::joint_make_damped_spring(p_joint, anchor_A, anchor_B, body_a->get_rid(), body_b->get_rid());
			if (rest_length) {
				PhysicsServer2D::damped_spring_joint_set_param(p_joint, PS2DE::DAMPED_SPRING_REST_LENGTH, rest_length);
			}
			PhysicsServer2D::damped_spring_joint_set_param(p_joint, PS2DE::DAMPED_SPRING_STIFFNESS, stiffness);
			PhysicsServer2D::damped_spring_joint_set_param(p_joint, PS2DE::DAMPED_SPRING_DAMPING, damping);
		} break;
	}
}

void Joint2D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_POST_ENTER_TREE: {
			if (is_configured()) {
				_disconnect_signals();
			}
			_update_joint();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			if (is_configured()) {
				_disconnect_signals();
			}
			_update_joint(true);
		} break;
		case NOTIFICATION_DRAW: {
			if (!is_inside_tree()) {
				break;
			}
			if (!Engine::is_editor_hint() && !SceneTree::is_debugging_collisions_hint()) {
				break;
			}
			if (joint_type == JOINT_PIN) {
				draw_line(Point2(-10, 0), Point2(+10, 0), Color(0.7, 0.6, 0.0, 0.5), 3);
				draw_line(Point2(0, -10), Point2(0, +10), Color(0.7, 0.6, 0.0, 0.5), 3);
			} else {
				draw_line(Point2(-10, 0), Point2(+10, 0), Color(0.7, 0.6, 0.0, 0.5), 3);
				draw_line(Point2(-10, length), Point2(+10, length), Color(0.7, 0.6, 0.0, 0.5), 3);
				draw_line(Point2(0, 0), Point2(0, length), Color(0.7, 0.6, 0.0, 0.5), 3);
				if (joint_type == JOINT_GROOVE) {
					draw_line(Point2(-10, initial_offset), Point2(+10, initial_offset), Color(0.8, 0.8, 0.9, 0.5), 5);
				}
			}
		} break;
	}
}

void Joint2D::set_bias(real_t p_bias) {
	bias = p_bias;
	if (joint.is_valid()) {
		PhysicsServer2D::joint_set_param(joint, PS2DE::JOINT_PARAM_BIAS, bias);
	}
}

real_t Joint2D::get_bias() const {
	return bias;
}

void Joint2D::set_exclude_nodes_from_collision(bool p_enable) {
	if (exclude_from_collision == p_enable) {
		return;
	}
	if (is_configured()) {
		_disconnect_signals();
	}
	_update_joint(true);
	exclude_from_collision = p_enable;
	_update_joint();
}

bool Joint2D::get_exclude_nodes_from_collision() const {
	return exclude_from_collision;
}

void Joint2D::set_softness(real_t p_softness) {
	softness = p_softness;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_param(joint, PS2DE::PIN_JOINT_SOFTNESS, p_softness);
	}
}

void Joint2D::set_angular_limit_lower(real_t p_angular_limit_lower) {
	angular_limit_lower = p_angular_limit_lower;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_param(joint, PS2DE::PIN_JOINT_LIMIT_LOWER, p_angular_limit_lower);
	}
}

void Joint2D::set_angular_limit_upper(real_t p_angular_limit_upper) {
	angular_limit_upper = p_angular_limit_upper;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_param(joint, PS2DE::PIN_JOINT_LIMIT_UPPER, p_angular_limit_upper);
	}
}

void Joint2D::set_motor_target_velocity(real_t p_motor_target_velocity) {
	motor_target_velocity = p_motor_target_velocity;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_param(joint, PS2DE::PIN_JOINT_MOTOR_TARGET_VELOCITY, p_motor_target_velocity);
	}
}

void Joint2D::set_motor_enabled(bool p_motor_enabled) {
	motor_enabled = p_motor_enabled;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_flag(joint, PS2DE::PIN_JOINT_FLAG_MOTOR_ENABLED, p_motor_enabled);
	}
}

void Joint2D::set_angular_limit_enabled(bool p_angular_limit_enabled) {
	angular_limit_enabled = p_angular_limit_enabled;
	if (is_configured() && joint_type == JOINT_PIN) {
		PhysicsServer2D::pin_joint_set_flag(joint, PS2DE::PIN_JOINT_FLAG_ANGULAR_LIMIT_ENABLED, p_angular_limit_enabled);
	}
}

void Joint2D::set_length(real_t p_length) {
	length = p_length;
	queue_redraw();
	if (is_configured() && joint_type != JOINT_PIN) {
		_update_joint();
	}
}

void Joint2D::set_initial_offset(real_t p_initial_offset) {
	initial_offset = p_initial_offset;
	queue_redraw();
	if (is_configured() && joint_type == JOINT_GROOVE) {
		_update_joint();
	}
}

void Joint2D::set_rest_length(real_t p_rest_length) {
	rest_length = p_rest_length;
	if (is_configured() && joint_type == JOINT_DAMPED_SPRING) {
		PhysicsServer2D::damped_spring_joint_set_param(joint, PS2DE::DAMPED_SPRING_REST_LENGTH, p_rest_length ? p_rest_length : length);
	}
}

void Joint2D::set_stiffness(real_t p_stiffness) {
	stiffness = p_stiffness;
	if (is_configured() && joint_type == JOINT_DAMPED_SPRING) {
		PhysicsServer2D::damped_spring_joint_set_param(joint, PS2DE::DAMPED_SPRING_STIFFNESS, p_stiffness);
	}
}

void Joint2D::set_damping(real_t p_damping) {
	damping = p_damping;
	if (is_configured() && joint_type == JOINT_DAMPED_SPRING) {
		PhysicsServer2D::damped_spring_joint_set_param(joint, PS2DE::DAMPED_SPRING_DAMPING, p_damping);
	}
}

PackedStringArray Joint2D::get_configuration_warnings() const {
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (!warning.is_empty()) {
		warnings.push_back(warning);
	}
	return warnings;
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// PhysicsBody2D
// ---------------------------------------------------------------------------

PhysicsBody2D::PhysicsBody2D(BodyMode p_mode) :
		mode(p_mode) {
	node_type_flags |= NODE_FLAG_PHYSICS_BODY_2D;
	collision_state.init(false, PS2DE::BODY_MODE_STATIC);
	set_notify_transform(true);
	_apply_server_body_mode();
	if (mode == MODE_PHYSICAL_BONE) {
		PhysicsServer2D::body_set_collision_layer(get_rid(), 0);
		PhysicsServer2D::body_set_collision_mask(get_rid(), 0);
		PhysicsServer2D::body_set_mode(get_rid(), PS2DE::BODY_MODE_STATIC);
	}
}

PhysicsBody2D::~PhysicsBody2D() {
	collision_state.free_rid();
}

void PhysicsBody2D::set_body_mode(BodyMode p_mode) {
	if (mode == p_mode) {
		return;
	}
	mode = p_mode;
	_apply_server_body_mode();
	update_configuration_warnings();
}

void PhysicsBody2D::_apply_server_body_mode() {
	switch (mode) {
		case MODE_STATIC: {
			collision_state.set_body_mode(this, PS2DE::BODY_MODE_STATIC);
		} break;
		case MODE_ANIMATABLE:
		case MODE_CHARACTER: {
			collision_state.set_body_mode(this, PS2DE::BODY_MODE_KINEMATIC);
		} break;
		case MODE_RIGID:
		case MODE_PHYSICAL_BONE: {
			if (mode == MODE_PHYSICAL_BONE && !pbs_internal_simulate_physics) {
				collision_state.set_body_mode(this, PS2DE::BODY_MODE_STATIC);
				break;
			}
			if (freeze) {
				collision_state.set_body_mode(this, freeze_mode == FREEZE_MODE_STATIC ? PS2DE::BODY_MODE_STATIC : PS2DE::BODY_MODE_KINEMATIC);
			} else if (lock_rotation) {
				collision_state.set_body_mode(this, PS2DE::BODY_MODE_RIGID_LINEAR);
			} else {
				collision_state.set_body_mode(this, PS2DE::BODY_MODE_RIGID);
			}
		} break;
	}
}

void PhysicsBody2D::_reload_physics_characteristics() {}

void PhysicsBody2D::_body_state_changed_callback(void *p_instance, PhysicsDirectBodyState2D *p_state) {
	PhysicsBody2D *body = static_cast<PhysicsBody2D *>(p_instance);
	body->_body_state_changed(p_state);
}

void PhysicsBody2D::_body_state_changed(PhysicsDirectBodyState2D *p_state) {
	if (mode == MODE_ANIMATABLE) {
		if (!sync_to_physics) {
			return;
		}
		last_valid_transform = p_state->get_transform();
		set_notify_local_transform(false);
		set_global_transform(last_valid_transform);
		set_notify_local_transform(true);
		return;
	}

	linear_velocity = p_state->get_linear_velocity();
	angular_velocity = p_state->get_angular_velocity();
	sleeping = p_state->is_sleeping();
	contact_count = p_state->get_contact_count();

	Transform2D new_xform = p_state->get_transform();
	if (new_xform != get_global_transform()) {
		set_block_transform_notify(true);
		set_global_transform(new_xform);
		set_block_transform_notify(false);
	}
}

void PhysicsBody2D::_notification(int p_what) {
	collision_state.handle_notification(this, p_what);

	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
#ifdef TOOLS_ENABLED
			if (Engine::is_editor_hint() && (mode == MODE_RIGID || mode == MODE_PHYSICAL_BONE)) {
				set_notify_local_transform(true);
			}
#endif
			if (mode == MODE_RIGID || mode == MODE_ANIMATABLE) {
				set_physics_process_internal(true);
			}
		} break;
		case NOTIFICATION_READY: {
			if (mode == MODE_PHYSICAL_BONE) {
				if (pbs_simulate_physics) {
					_start_bone_physics_simulation();
				} else {
					_stop_bone_physics_simulation();
				}
				set_physics_process_internal(true);
			}
		} break;
		case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
			if (mode == MODE_RIGID && !freeze) {
				PhysicsDirectBodyState2D *st = PhysicsServer2D::body_get_direct_state(get_rid());
				if (st) {
					_body_state_changed(st);
				}
			} else if (mode == MODE_PHYSICAL_BONE) {
				if (pbs_follow_bone_when_simulating) {
					_position_at_bone2d();
				}
				if (pbs_child_joint && pbs_auto_configure_joint) {
					pbs_child_joint->set_global_position(get_global_position());
				}
			}
		} break;
	}
}

// Common motion & exceptions.

bool PhysicsBody2D::move_and_collide(const PS2DT::MotionParameters &p_parameters, PS2DT::MotionResult &r_result, bool p_test_only, bool p_cancel_sliding) {
	bool colliding = PhysicsServer2D::body_test_motion(get_rid(), p_parameters, &r_result);

	if (p_cancel_sliding) {
		real_t motion_length = tuple_get<0>(p_parameters).length();
		real_t precision = 0.001f;
		if (colliding) {
			precision += motion_length * (tuple_get<7>(r_result) - tuple_get<6>(r_result));
			if (tuple_get<5>(r_result) > tuple_get<1>(p_parameters) + precision) {
				p_cancel_sliding = false;
			}
		}
		if (p_cancel_sliding) {
			Vector2 motion_normal;
			if (motion_length > CMP_EPSILON) {
				motion_normal = tuple_get<0>(p_parameters) / motion_length;
			}
			real_t projected_length = tuple_get<0>(r_result).dot(motion_normal);
			Vector2 recovery = tuple_get<0>(r_result) - motion_normal * projected_length;
			if (recovery.length() < tuple_get<1>(p_parameters) + precision) {
				tuple_get<0>(r_result) = motion_normal * projected_length;
				tuple_get<1>(r_result) = tuple_get<0>(p_parameters) - tuple_get<0>(r_result);
			}
		}
	}

	if (!p_test_only) {
		Transform2D gt = get_global_transform();
		gt.columns[2] += tuple_get<0>(r_result);
		set_global_transform(gt);
	}
	return colliding;
}

bool PhysicsBody2D::test_move(const Transform2D &p_from, const Vector2 &p_motion, PS2DT::MotionResult *r_result, real_t p_margin, bool p_recovery_as_collision) {
	(void)p_from;
	ERR_FAIL_COND_V(!is_inside_tree(), false);
	PS2DT::MotionResult temp_result;
	PS2DT::MotionResult *r = r_result ? r_result : &temp_result;
	PS2DT::MotionParameters parameters = PS2DT::make_motion_params();
	tuple_get<0>(parameters) = p_motion;
	tuple_get<1>(parameters) = p_margin;
	tuple_get<4>(parameters) = p_recovery_as_collision;
	return PhysicsServer2D::body_test_motion(get_rid(), parameters, r);
}

Vector2 PhysicsBody2D::get_gravity() const {
	PhysicsDirectBodyState2D *state = PhysicsServer2D::body_get_direct_state(get_rid());
	ERR_FAIL_NULL_V(state, Vector2());
	return state->get_total_gravity();
}

void PhysicsBody2D::add_collision_exception_with(Node *rp_node) {
	ERR_FAIL_NULL(rp_node);
	PhysicsBody2D *other = node_as_physics_body_2d(rp_node);
	ERR_FAIL_NULL_MSG(other, "Collision exception target must be a PhysicsBody2D.");
	PhysicsServer2D::body_add_collision_exception(get_rid(), other->get_rid());
}

void PhysicsBody2D::remove_collision_exception_with(Node *rp_node) {
	ERR_FAIL_NULL(rp_node);
	PhysicsBody2D *other = node_as_physics_body_2d(rp_node);
	ERR_FAIL_NULL_MSG(other, "Collision exception target must be a PhysicsBody2D.");
	PhysicsServer2D::body_remove_collision_exception(get_rid(), other->get_rid());
}

// Static / Animatable API.

void PhysicsBody2D::set_physics_material_override(const Ref<PhysicsMaterial> &p_physics_material_override) {
	physics_material_override = p_physics_material_override;
	_reload_physics_characteristics();
}

void PhysicsBody2D::set_constant_linear_velocity(const Vector2 &p_vel) {
	constant_linear_velocity = p_vel;
}

void PhysicsBody2D::set_constant_angular_velocity(real_t p_vel) {
	constant_angular_velocity = p_vel;
}

void PhysicsBody2D::set_sync_to_physics(bool p_enable) {
	sync_to_physics = p_enable;
	collision_state.only_update_transform_changes = p_enable && (mode == MODE_ANIMATABLE);
}

// RigidBody API.

void PhysicsBody2D::set_lock_rotation_enabled(bool p_lock_rotation) {
	if (lock_rotation == p_lock_rotation) {
		return;
	}
	lock_rotation = p_lock_rotation;
	_apply_server_body_mode();
}

void PhysicsBody2D::set_freeze_enabled(bool p_freeze) {
	if (freeze == p_freeze) {
		return;
	}
	freeze = p_freeze;
	_apply_server_body_mode();
}

void PhysicsBody2D::set_freeze_mode(FreezeMode p_freeze_mode) {
	if (freeze_mode == p_freeze_mode) {
		return;
	}
	freeze_mode = p_freeze_mode;
	_apply_server_body_mode();
}

void PhysicsBody2D::set_mass(real_t p_mass) {
	ERR_FAIL_COND(p_mass <= 0);
	mass = p_mass;
}

void PhysicsBody2D::set_inertia(real_t p_inertia) {
	ERR_FAIL_COND(p_inertia < 0);
	inertia = p_inertia;
}

void PhysicsBody2D::set_center_of_mass_mode(CenterOfMassMode p_mode) {
	if (center_of_mass_mode == p_mode) {
		return;
	}
	center_of_mass_mode = p_mode;
	if (center_of_mass_mode == CENTER_OF_MASS_MODE_AUTO) {
		PhysicsServer2D::body_reset_mass_properties(get_rid());
	}
}

void PhysicsBody2D::set_center_of_mass(const Vector2 &p_center_of_mass) {
	center_of_mass = p_center_of_mass;
}

void PhysicsBody2D::set_gravity_scale(real_t p_gravity_scale) {
	gravity_scale = p_gravity_scale;
}

void PhysicsBody2D::set_linear_damp_mode(DampMode p_mode) {
	linear_damp_mode = p_mode;
}

void PhysicsBody2D::set_angular_damp_mode(DampMode p_mode) {
	angular_damp_mode = p_mode;
}

void PhysicsBody2D::set_linear_damp(real_t p_linear_damp) {
	linear_damp = p_linear_damp;
}

void PhysicsBody2D::set_angular_damp(real_t p_angular_damp) {
	angular_damp = p_angular_damp;
}

void PhysicsBody2D::set_linear_velocity(const Vector2 &p_velocity) {
	linear_velocity = p_velocity;
}

void PhysicsBody2D::set_axis_velocity(const Vector2 &p_axis) {
	PhysicsServer2D::body_set_axis_velocity(get_rid(), p_axis);
}

void PhysicsBody2D::set_angular_velocity(real_t p_velocity) {
	angular_velocity = p_velocity;
}

void PhysicsBody2D::set_use_custom_integrator(bool p_enable) {
	if (custom_integrator == p_enable) {
		return;
	}
	custom_integrator = p_enable;
	PhysicsServer2D::body_set_omit_force_integration(get_rid(), p_enable);
}

void PhysicsBody2D::set_sleeping(bool p_sleeping) {
	sleeping = p_sleeping;
}

void PhysicsBody2D::set_can_sleep(bool p_active) {
	can_sleep = p_active;
}

void PhysicsBody2D::set_max_contacts_reported(int p_amount) {
	ERR_FAIL_INDEX_MSG(p_amount, PS2DC::MAX_CONTACTS_REPORTED_2D_MAX, "Max contacts reported is too high.");
	max_contacts_reported = p_amount;
	PhysicsServer2D::body_set_max_contacts_reported(get_rid(), p_amount);
}

void PhysicsBody2D::set_continuous_collision_detection_mode(CCDMode p_mode) {
	ccd_mode = p_mode;
	PhysicsServer2D::body_set_continuous_collision_detection_mode(get_rid(), PS2DE::CCDMode(p_mode));
}

void PhysicsBody2D::apply_central_impulse(const Vector2 &p_impulse) {
	PhysicsServer2D::body_apply_central_impulse(get_rid(), p_impulse);
}

void PhysicsBody2D::apply_impulse(const Vector2 &p_impulse, const Vector2 &p_position) {
	PhysicsServer2D::body_apply_impulse(get_rid(), p_impulse, p_position);
}

void PhysicsBody2D::apply_torque_impulse(real_t p_torque) {
	PhysicsServer2D::body_apply_torque_impulse(get_rid(), p_torque);
}

void PhysicsBody2D::apply_central_force(const Vector2 &p_force) {
	PhysicsServer2D::body_apply_central_force(get_rid(), p_force);
}

void PhysicsBody2D::apply_force(const Vector2 &p_force, const Vector2 &p_position) {
	PhysicsServer2D::body_apply_force(get_rid(), p_force, p_position);
}

void PhysicsBody2D::apply_torque(real_t p_torque) {
	PhysicsServer2D::body_apply_torque(get_rid(), p_torque);
}

void PhysicsBody2D::add_constant_central_force(const Vector2 &p_force) {
	PhysicsServer2D::body_add_constant_central_force(get_rid(), p_force);
}

void PhysicsBody2D::add_constant_force(const Vector2 &p_force, const Vector2 &p_position) {
	PhysicsServer2D::body_add_constant_force(get_rid(), p_force, p_position);
}

void PhysicsBody2D::add_constant_torque(real_t p_torque) {
	PhysicsServer2D::body_add_constant_torque(get_rid(), p_torque);
}

void PhysicsBody2D::set_constant_force(const Vector2 &p_force) {
	PhysicsServer2D::body_set_constant_force(get_rid(), p_force);
}

Vector2 PhysicsBody2D::get_constant_force() const {
	return PhysicsServer2D::body_get_constant_force(get_rid());
}

void PhysicsBody2D::set_constant_torque(real_t p_torque) {
	PhysicsServer2D::body_set_constant_torque(get_rid(), p_torque);
}

real_t PhysicsBody2D::get_constant_torque() const {
	return PhysicsServer2D::body_get_constant_torque(get_rid());
}

// CharacterMover2D API.

bool PhysicsBody2D::move_and_slide() {
	double delta = Engine::is_in_physics_frame() ? get_physics_process_delta_time() : get_process_delta_time();
	if (Math::is_zero_approx(delta)) {
		return false;
	}
	cm_previous_position = get_global_transform().columns[2];
	cm_motion_results.clear();
	cm_on_floor = false;
	cm_on_wall = false;
	cm_on_ceiling = false;
	cm_last_motion = Vector2();

	Vector2 motion = cm_velocity * delta;
	for (int slide = 0; slide < cm_max_slides && !motion.is_zero_approx(); slide++) {
		PS2DT::MotionParameters params = PS2DT::make_motion_params();
		tuple_get<0>(params) = motion;
		tuple_get<1>(params) = cm_margin;
		PS2DT::MotionResult res;
		if (!move_and_collide(params, res, false, false)) {
			cm_last_motion = motion;
			break;
		}
		cm_motion_results.push_back(res);
		cm_last_motion = tuple_get<0>(res);
		if (cm_motion_mode == MOTION_MODE_GROUNDED && !cm_up_direction.is_zero_approx()) {
			real_t angle = Math::acos(CLAMP(tuple_get<3>(res).dot(cm_up_direction), -1.0f, 1.0f));
			if (angle <= cm_floor_max_angle + 0.01f) {
				cm_on_floor = true;
				cm_floor_normal = tuple_get<3>(res);
			} else if (Math::acos(CLAMP(tuple_get<3>(res).dot(-cm_up_direction), -1.0f, 1.0f)) <= cm_floor_max_angle + 0.01f) {
				cm_on_ceiling = true;
			} else {
				cm_on_wall = true;
				cm_wall_normal = tuple_get<3>(res);
			}
		}
		motion = tuple_get<1>(res).slide(tuple_get<3>(res));
		cm_velocity = cm_velocity.slide(tuple_get<3>(res));
	}
	cm_real_velocity = (get_global_transform().columns[2] - cm_previous_position) / delta;
	return !cm_motion_results.is_empty();
}

void PhysicsBody2D::apply_floor_snap() {
	if (cm_on_floor || cm_up_direction.is_zero_approx()) {
		return;
	}
	real_t len = MAX(cm_floor_snap_length, cm_margin);
	PS2DT::MotionParameters params = PS2DT::make_motion_params();
	tuple_get<0>(params) = -cm_up_direction * len;
	tuple_get<1>(params) = cm_margin;
	tuple_get<4>(params) = true;
	PS2DT::MotionResult res;
	if (move_and_collide(params, res, true, false)) {
		real_t angle = Math::acos(CLAMP(tuple_get<3>(res).dot(cm_up_direction), -1.0f, 1.0f));
		if (angle <= cm_floor_max_angle + 0.01f) {
			cm_on_floor = true;
			cm_floor_normal = tuple_get<3>(res);
			Transform2D gt = get_global_transform();
			gt.columns[2] += cm_up_direction * cm_up_direction.dot(tuple_get<0>(res));
			set_global_transform(gt);
		}
	}
}

void PhysicsBody2D::set_up_direction(const Vector2 &p_up_direction) {
	ERR_FAIL_COND_MSG(p_up_direction == Vector2(), "up_direction can't be equal to Vector2.ZERO.");
	cm_up_direction = p_up_direction.normalized();
}

real_t PhysicsBody2D::get_floor_angle(const Vector2 &p_up_direction) const {
	ERR_FAIL_COND_V(p_up_direction == Vector2(), 0);
	return Math::acos(cm_floor_normal.dot(p_up_direction));
}

PS2DT::MotionResult PhysicsBody2D::get_slide_collision(int p_bounce) const {
	ERR_FAIL_INDEX_V(p_bounce, cm_motion_results.size(), PS2DT::MotionResult());
	return cm_motion_results[p_bounce];
}

void PhysicsBody2D::set_max_slides(int p_max_slides) {
	ERR_FAIL_COND(p_max_slides < 1);
	cm_max_slides = p_max_slides;
}

void PhysicsBody2D::set_floor_snap_length(real_t p_len) {
	ERR_FAIL_COND(p_len < 0);
	cm_floor_snap_length = p_len;
}

// PhysicalBoneState2D API.

void PhysicsBody2D::_position_at_bone2d() {
	if (pbs_parent_skeleton) {
		Bone2D *bone_to_use = pbs_parent_skeleton->get_bone(pbs_bone2d_index);
		ERR_FAIL_NULL(bone_to_use);
		set_global_transform(bone_to_use->get_global_transform());
	}
}

void PhysicsBody2D::_start_bone_physics_simulation() {
	if (pbs_internal_simulate_physics) {
		return;
	}
	_position_at_bone2d();
	PhysicsServer2D::body_set_collision_layer(get_rid(), get_collision_layer());
	PhysicsServer2D::body_set_collision_mask(get_rid(), get_collision_mask());
	PhysicsServer2D::body_set_collision_priority(get_rid(), get_collision_priority());
	pbs_internal_simulate_physics = true;
	_apply_server_body_mode();
	set_physics_process_internal(true);
}

void PhysicsBody2D::_stop_bone_physics_simulation() {
	if (pbs_internal_simulate_physics) {
		pbs_internal_simulate_physics = false;
		_position_at_bone2d();
		set_physics_process_internal(false);
		PhysicsServer2D::body_set_collision_layer(get_rid(), 0);
		PhysicsServer2D::body_set_collision_mask(get_rid(), 0);
		PhysicsServer2D::body_set_collision_priority(get_rid(), 1.0);
		PhysicsServer2D::body_set_mode(get_rid(), PS2DE::BODY_MODE_STATIC);
	}
}

void PhysicsBody2D::set_auto_configure_joint(bool p_auto_configure) {
	pbs_auto_configure_joint = p_auto_configure;
}

void PhysicsBody2D::set_simulate_physics(bool p_simulate) {
	if (pbs_simulate_physics == p_simulate) {
		return;
	}
	pbs_simulate_physics = p_simulate;
	if (pbs_simulate_physics) {
		_start_bone_physics_simulation();
	} else {
		_stop_bone_physics_simulation();
	}
}

void PhysicsBody2D::set_follow_bone_when_simulating(bool p_follow) {
	pbs_follow_bone_when_simulating = p_follow;
	if (pbs_internal_simulate_physics) {
		_stop_bone_physics_simulation();
		_start_bone_physics_simulation();
	}
}

PackedStringArray PhysicsBody2D::get_configuration_warnings() const {
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (!collision_state.has_any_shapes()) {
		warnings.push_back(RTR("This node has no shape, so it can't collide or interact with other objects.\nAdd inline shapes or a CollisionShape2D / CollisionPolygon2D child."));
	}
	if (SceneTree::is_fti_enabled_in_project() && !is_physics_interpolated()) {
		warnings.push_back(RTR("PhysicsBody2D will not work correctly on a non-interpolated branch of the SceneTree."));
	}
	if (mode == MODE_RIGID) {
		Transform2D t = get_transform();
		if (Math::abs(t.columns[0].length() - 1.0) > 0.05 || Math::abs(t.columns[1].length() - 1.0) > 0.05) {
			warnings.push_back(RTR("Size changes to a rigid PhysicsBody2D will be overridden by the physics engine when running."));
		}
	}
	return warnings;
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CollisionState2D
// ---------------------------------------------------------------------------

void CollisionState2D::init(bool p_area, PS2DE::BodyMode p_mode) {
	area = p_area;
	body_mode = p_mode;
	if (area) {
		rid = PhysicsServer2D::area_create();
	} else {
		rid = PhysicsServer2D::body_create();
		PhysicsServer2D::body_set_mode(rid, body_mode);
	}
}

void CollisionState2D::free_rid() {
	if (rid.is_valid() && PhysicsServer2D::is_initialized()) {
		PhysicsServer2D::free_rid(rid);
	}
	rid = RID();
}

void CollisionState2D::handle_notification(Node2D *p_owner, int p_what) {
	switch (p_what) {
		case Node::NOTIFICATION_ENTER_TREE: {
			p_owner->set_notify_transform(true);
			if (area) {
				PhysicsServer2D::area_set_transform(rid, p_owner->get_global_transform());
			} else {
				PhysicsDirectBodyState2D *st = PhysicsServer2D::body_get_direct_state(rid);
				if (st) {
					st->set_transform(p_owner->get_global_transform());
				}
			}
			if (p_owner->is_enabled()) {
				RID space = p_owner->get_world_2d()->get_space();
				if (area) {
					PhysicsServer2D::area_set_space(rid, space);
				} else {
					PhysicsServer2D::body_set_space(rid, space);
				}
			}
			update_pickable(p_owner);
		} break;
		case CanvasItem::NOTIFICATION_TRANSFORM_CHANGED: {
			if (!only_update_transform_changes) {
				if (area) {
					PhysicsServer2D::area_set_transform(rid, p_owner->get_global_transform());
				} else if (!p_owner->is_block_transform_notify_enabled()) {
					PhysicsDirectBodyState2D *st = PhysicsServer2D::body_get_direct_state(rid);
					if (st) {
						st->set_transform(p_owner->get_global_transform());
					}
				}
			}
		} break;
		case CanvasItem::NOTIFICATION_VISIBILITY_CHANGED: {
			update_pickable(p_owner);
		} break;
		case Node::NOTIFICATION_EXIT_TREE: {
			if (callback_lock == 0) {
				if (area) {
					PhysicsServer2D::area_set_space(rid, RID());
				} else {
					PhysicsServer2D::body_set_space(rid, RID());
				}
			}
		} break;
		case Node::NOTIFICATION_DISABLED: {
			apply_disabled(p_owner);
		} break;
		case Node::NOTIFICATION_ENABLED: {
			apply_enabled(p_owner);
		} break;
	}
}

void CollisionState2D::set_collision_layer(uint32_t p_layer) {
	collision_layer = p_layer;
	if (area) {
		PhysicsServer2D::area_set_collision_layer(rid, p_layer);
	} else {
		PhysicsServer2D::body_set_collision_layer(rid, p_layer);
	}
}

void CollisionState2D::set_collision_mask(uint32_t p_mask) {
	collision_mask = p_mask;
	if (area) {
		PhysicsServer2D::area_set_collision_mask(rid, p_mask);
	} else {
		PhysicsServer2D::body_set_collision_mask(rid, p_mask);
	}
}

void CollisionState2D::set_collision_layer_value(int p_layer_number, bool p_value) {
	ERR_FAIL_COND_MSG(p_layer_number < 1 || p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t layer_new = collision_layer;
	if (p_value) {
		layer_new |= 1 << (p_layer_number - 1);
	} else {
		layer_new &= ~(1 << (p_layer_number - 1));
	}
	set_collision_layer(layer_new);
}

bool CollisionState2D::get_collision_layer_value(int p_layer_number) const {
	ERR_FAIL_COND_V_MSG(p_layer_number < 1 || p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return collision_layer & (1 << (p_layer_number - 1));
}

void CollisionState2D::set_collision_mask_value(int p_layer_number, bool p_value) {
	ERR_FAIL_COND_MSG(p_layer_number < 1 || p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = collision_mask;
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	} else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool CollisionState2D::get_collision_mask_value(int p_layer_number) const {
	ERR_FAIL_COND_V_MSG(p_layer_number < 1 || p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return collision_mask & (1 << (p_layer_number - 1));
}

void CollisionState2D::set_collision_priority(real_t p_priority) {
	collision_priority = p_priority;
	if (!area) {
		PhysicsServer2D::body_set_collision_priority(rid, p_priority);
	}
}

void CollisionState2D::set_disable_mode(Node2D *p_owner, DisableMode p_mode) {
	if (disable_mode == p_mode) {
		return;
	}
	bool disabled = p_owner->is_inside_tree() && !p_owner->is_enabled();
	if (disabled) {
		apply_enabled(p_owner);
	}
	disable_mode = p_mode;
	if (disabled) {
		apply_disabled(p_owner);
	}
}

void CollisionState2D::apply_disabled(Node2D *p_owner) {
	switch (disable_mode) {
		case DISABLE_MODE_REMOVE: {
			if (p_owner->is_inside_tree()) {
				if (callback_lock > 0) {
					ERR_PRINT("Disabling a collision node during a physics callback is not allowed.");
				} else {
					if (area) {
						PhysicsServer2D::area_set_space(rid, RID());
					} else {
						PhysicsServer2D::body_set_space(rid, RID());
					}
				}
			}
		} break;
		case DISABLE_MODE_MAKE_STATIC: {
			if (!area && (body_mode != PS2DE::BODY_MODE_STATIC)) {
				PhysicsServer2D::body_set_mode(rid, PS2DE::BODY_MODE_STATIC);
			}
		} break;
		case DISABLE_MODE_KEEP_ACTIVE: {
		} break;
	}
}

void CollisionState2D::apply_enabled(Node2D *p_owner) {
	switch (disable_mode) {
		case DISABLE_MODE_REMOVE: {
			if (p_owner->is_inside_tree()) {
				RID space = p_owner->get_world_2d()->get_space();
				if (area) {
					PhysicsServer2D::area_set_space(rid, space);
				} else {
					PhysicsServer2D::body_set_space(rid, space);
				}
			}
		} break;
		case DISABLE_MODE_MAKE_STATIC: {
			if (!area && (body_mode != PS2DE::BODY_MODE_STATIC)) {
				PhysicsServer2D::body_set_mode(rid, body_mode);
			}
		} break;
		case DISABLE_MODE_KEEP_ACTIVE: {
		} break;
	}
}

void CollisionState2D::set_body_mode(const Node2D *p_owner, PS2DE::BodyMode p_mode) {
	ERR_FAIL_COND(area);
	if (body_mode == p_mode) {
		return;
	}
	body_mode = p_mode;
	if (p_owner->is_inside_tree() && !p_owner->is_enabled() && (disable_mode == DISABLE_MODE_MAKE_STATIC)) {
		return;
	}
	PhysicsServer2D::body_set_mode(rid, p_mode);
}

void CollisionState2D::set_pickable(const Node2D *p_owner, bool p_enabled) {
	if (pickable == p_enabled) {
		return;
	}
	pickable = p_enabled;
	update_pickable(p_owner);
}

void CollisionState2D::update_pickable(const Node2D *p_owner) {
	if (!p_owner->is_inside_tree()) {
		return;
	}
	bool is_pick = pickable && p_owner->is_visible_in_tree();
	if (area) {
		PhysicsServer2D::area_set_pickable(rid, is_pick);
	} else {
		PhysicsServer2D::body_set_pickable(rid, is_pick);
	}
}

// Inline shape slots.

int CollisionState2D::add_inline_shape(const Ref<Shape2D> &p_shape, const Transform2D &p_xform, bool p_disabled) {
	ShapeSlot slot;
	slot.first.first = p_xform;
	slot.first.second = p_shape;
	slot.second.first = p_disabled;
	slot.second.second = create_shape_owner();
	shape_owner_set_transform(slot.second.second, p_xform);
	shape_owner_set_disabled(slot.second.second, p_disabled);
	if (p_shape.is_valid()) {
		shape_owner_add_shape(slot.second.second, const_cast<Shape2D *>(p_shape.ptr()));
	}
	int idx = (int)inline_shapes.size();
	inline_shapes.push_back(slot);
	return idx;
}

void CollisionState2D::set_inline_shape(int p_index, const Ref<Shape2D> &p_shape) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	ShapeSlot &slot = inline_shapes[p_index];
	slot.first.second = p_shape;
	shape_owner_clear_shapes(slot.second.second);
	if (p_shape.is_valid()) {
		shape_owner_add_shape(slot.second.second, const_cast<Shape2D *>(p_shape.ptr()));
	}
}

Ref<Shape2D> CollisionState2D::get_inline_shape(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)inline_shapes.size(), Ref<Shape2D>());
	return inline_shapes[p_index].first.second;
}

void CollisionState2D::set_inline_shape_transform(int p_index, const Transform2D &p_xform) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	inline_shapes[p_index].first.first = p_xform;
	shape_owner_set_transform(inline_shapes[p_index].second.second, p_xform);
}

Transform2D CollisionState2D::get_inline_shape_transform(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)inline_shapes.size(), Transform2D());
	return inline_shapes[p_index].first.first;
}

void CollisionState2D::set_inline_shape_disabled(int p_index, bool p_disabled) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	inline_shapes[p_index].second.first = p_disabled;
	shape_owner_set_disabled(inline_shapes[p_index].second.second, p_disabled);
}

bool CollisionState2D::is_inline_shape_disabled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)inline_shapes.size(), false);
	return inline_shapes[p_index].second.first;
}

void CollisionState2D::remove_inline_shape(int p_index) {
	ERR_FAIL_INDEX(p_index, (int)inline_shapes.size());
	remove_shape_owner(inline_shapes[p_index].second.second);
	inline_shapes.remove_at(p_index);
}

void CollisionState2D::clear_inline_shapes() {
	for (uint32_t i = 0; i < inline_shapes.size(); i++) {
		remove_shape_owner(inline_shapes[i].second.second);
	}
	inline_shapes.clear();
}

// Shape owners.

uint32_t CollisionState2D::create_shape_owner(Node *p_owner) {
	uint32_t id = next_owner_id++;
	ShapeData sd = make_shape_data(p_owner);
	shapes[id] = sd;
	return id;
}

void CollisionState2D::remove_shape_owner(uint32_t p_owner) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	shape_owner_clear_shapes(p_owner);
	shapes.erase(p_owner);
}

void CollisionState2D::get_shape_owners(List<uint32_t> *r_owners) const {
	for (const KeyValue<uint32_t, ShapeData> &E : shapes) {
		r_owners->push_back(E.key);
	}
}

PackedInt32Array CollisionState2D::get_shape_owners_array() const {
	PackedInt32Array ret;
	for (const KeyValue<uint32_t, ShapeData> &E : shapes) {
		ret.push_back(E.key);
	}
	return ret;
}

void CollisionState2D::shape_owner_set_transform(uint32_t p_owner, const Transform2D &p_transform) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	tuple_get<0>(sd) = p_transform;
	for (int i = 0; i < tuple_get<2>(sd).size(); i++) {
		if (area) {
			PhysicsServer2D::area_set_shape_transform(rid, tuple_get<2>(sd)[i].second, tuple_get<0>(sd));
		} else {
			PhysicsServer2D::body_set_shape_transform(rid, tuple_get<2>(sd)[i].second, tuple_get<0>(sd));
		}
	}
}

Transform2D CollisionState2D::shape_owner_get_transform(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), Transform2D());
	return tuple_get<0>(shapes[p_owner]);
}

void CollisionState2D::shape_owner_set_disabled(uint32_t p_owner, bool p_disabled) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	tuple_get<3>(sd) = p_disabled;
	for (int i = 0; i < tuple_get<2>(sd).size(); i++) {
		if (area) {
			PhysicsServer2D::area_set_shape_disabled(rid, tuple_get<2>(sd)[i].second, p_disabled);
		} else {
			PhysicsServer2D::body_set_shape_disabled(rid, tuple_get<2>(sd)[i].second, p_disabled);
		}
	}
}

bool CollisionState2D::is_shape_owner_disabled(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), false);
	return tuple_get<3>(shapes[p_owner]);
}

void CollisionState2D::shape_owner_set_one_way_collision(uint32_t p_owner, bool p_enable) {
	if (area) {
		return;
	}
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	tuple_get<4>(sd) = p_enable;
	for (int i = 0; i < tuple_get<2>(sd).size(); i++) {
		PhysicsServer2D::body_set_shape_as_one_way_collision(rid, tuple_get<2>(sd)[i].second, tuple_get<4>(sd), tuple_get<5>(sd), tuple_get<6>(sd));
	}
}

bool CollisionState2D::is_shape_owner_one_way_collision_enabled(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), false);
	return tuple_get<4>(shapes[p_owner]);
}

void CollisionState2D::shape_owner_set_one_way_collision_margin(uint32_t p_owner, real_t p_margin) {
	if (area) {
		return;
	}
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	tuple_get<5>(sd) = p_margin;
	for (int i = 0; i < tuple_get<2>(sd).size(); i++) {
		PhysicsServer2D::body_set_shape_as_one_way_collision(rid, tuple_get<2>(sd)[i].second, tuple_get<4>(sd), tuple_get<5>(sd), tuple_get<6>(sd));
	}
}

real_t CollisionState2D::get_shape_owner_one_way_collision_margin(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), 0);
	return tuple_get<5>(shapes[p_owner]);
}

void CollisionState2D::shape_owner_set_one_way_collision_direction(uint32_t p_owner, const Vector2 &p_direction) {
	if (area) {
		return;
	}
	ERR_FAIL_COND(!shapes.has(p_owner));
	ShapeData &sd = shapes[p_owner];
	tuple_get<6>(sd) = p_direction.normalized();
	for (int i = 0; i < tuple_get<2>(sd).size(); i++) {
		PhysicsServer2D::body_set_shape_as_one_way_collision(rid, tuple_get<2>(sd)[i].second, tuple_get<4>(sd), tuple_get<5>(sd), tuple_get<6>(sd));
	}
}

Vector2 CollisionState2D::get_shape_owner_one_way_collision_direction(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), Vector2());
	return tuple_get<6>(shapes[p_owner]);
}

void CollisionState2D::shape_owner_add_shape(uint32_t p_owner, Shape2D *rp_shape) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ERR_FAIL_NULL(rp_shape);
	ShapeData &sd = shapes[p_owner];
	ShapeEntry s(rp_shape, total_subshapes);
	if (area) {
		PhysicsServer2D::area_add_shape(rid, rp_shape->get_rid(), tuple_get<0>(sd), tuple_get<3>(sd));
	} else {
		PhysicsServer2D::body_add_shape(rid, rp_shape->get_rid(), tuple_get<0>(sd), tuple_get<3>(sd));
		if (tuple_get<4>(sd)) {
			PhysicsServer2D::body_set_shape_as_one_way_collision(rid, s.second, tuple_get<4>(sd), tuple_get<5>(sd), tuple_get<6>(sd));
		}
	}
	tuple_get<2>(sd).push_back(s);
	total_subshapes++;
}

int CollisionState2D::shape_owner_get_shape_count(uint32_t p_owner) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), 0);
	return tuple_get<2>(shapes[p_owner]).size();
}

Ref<Shape2D> CollisionState2D::shape_owner_get_shape(uint32_t p_owner, int p_shape) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), Ref<Shape2D>());
	ERR_FAIL_INDEX_V(p_shape, tuple_get<2>(shapes[p_owner]).size(), Ref<Shape2D>());
	return tuple_get<2>(shapes[p_owner])[p_shape].first;
}

int CollisionState2D::shape_owner_get_shape_index(uint32_t p_owner, int p_shape) const {
	ERR_FAIL_COND_V(!shapes.has(p_owner), -1);
	ERR_FAIL_INDEX_V(p_shape, tuple_get<2>(shapes[p_owner]).size(), -1);
	return tuple_get<2>(shapes[p_owner])[p_shape].second;
}

void CollisionState2D::shape_owner_remove_shape(uint32_t p_owner, int p_shape) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	ERR_FAIL_INDEX(p_shape, tuple_get<2>(shapes[p_owner]).size());

	int index_to_remove = tuple_get<2>(shapes[p_owner])[p_shape].second;
	if (area) {
		PhysicsServer2D::area_remove_shape(rid, index_to_remove);
	} else {
		PhysicsServer2D::body_remove_shape(rid, index_to_remove);
	}

	tuple_get<2>(shapes[p_owner]).remove_at(p_shape);

	for (KeyValue<uint32_t, ShapeData> &E : shapes) {
		for (int i = 0; i < tuple_get<2>(E.value).size(); i++) {
			if (tuple_get<2>(E.value)[i].second > index_to_remove) {
				tuple_get<2>(E.value).write[i].second -= 1;
			}
		}
	}
	total_subshapes--;
}

void CollisionState2D::shape_owner_clear_shapes(uint32_t p_owner) {
	ERR_FAIL_COND(!shapes.has(p_owner));
	while (shape_owner_get_shape_count(p_owner) > 0) {
		shape_owner_remove_shape(p_owner, 0);
	}
}

uint32_t CollisionState2D::shape_find_owner(int p_shape_index) const {
	ERR_FAIL_INDEX_V(p_shape_index, total_subshapes, UINT32_MAX);
	for (const KeyValue<uint32_t, ShapeData> &E : shapes) {
		for (int i = 0; i < tuple_get<2>(E.value).size(); i++) {
			if (tuple_get<2>(E.value)[i].second == p_shape_index) {
				return E.key;
			}
		}
	}
	ERR_FAIL_V_MSG(UINT32_MAX, "Can't find owner for shape index " + itos(p_shape_index) + ".");
}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Area2D
// ---------------------------------------------------------------------------

Area2D::Area2D() {
	collision_state.init(true);
	set_notify_transform(true);
	set_monitoring(true);
	set_monitorable(true);
}

Area2D::~Area2D() {
	collision_state.free_rid();
}

void Area2D::_notification(int p_what) {
	collision_state.handle_notification(this, p_what);
	if (p_what == NOTIFICATION_EXIT_TREE || p_what == NOTIFICATION_DISABLED) {
		_clear_monitoring();
	}
}

void Area2D::set_gravity_space_override_mode(SpaceOverride p_mode) {
	gravity_space_override = p_mode;
}

Area2D::SpaceOverride Area2D::get_gravity_space_override_mode() const {
	return gravity_space_override;
}

void Area2D::set_gravity_is_point(bool p_enabled) {
	gravity_is_point = p_enabled;
}

bool Area2D::is_gravity_a_point() const {
	return gravity_is_point;
}

void Area2D::set_gravity_point_unit_distance(real_t p_scale) {
	gravity_point_unit_distance = p_scale;
}

real_t Area2D::get_gravity_point_unit_distance() const {
	return gravity_point_unit_distance;
}

void Area2D::set_gravity_point_center(const Vector2 &p_center) {
	gravity_vec = p_center;
}

const Vector2 &Area2D::get_gravity_point_center() const {
	return gravity_vec;
}

void Area2D::set_gravity_direction(const Vector2 &p_direction) {
	gravity_vec = p_direction;
}

const Vector2 &Area2D::get_gravity_direction() const {
	return gravity_vec;
}

void Area2D::set_gravity(real_t p_gravity) {
	gravity = p_gravity;
}

real_t Area2D::get_gravity() const {
	return gravity;
}

void Area2D::set_linear_damp_space_override_mode(SpaceOverride p_mode) {
	linear_damp_space_override = p_mode;
}

Area2D::SpaceOverride Area2D::get_linear_damp_space_override_mode() const {
	return linear_damp_space_override;
}

void Area2D::set_angular_damp_space_override_mode(SpaceOverride p_mode) {
	angular_damp_space_override = p_mode;
}

Area2D::SpaceOverride Area2D::get_angular_damp_space_override_mode() const {
	return angular_damp_space_override;
}

void Area2D::set_linear_damp(real_t p_linear_damp) {
	linear_damp = p_linear_damp;
}

real_t Area2D::get_linear_damp() const {
	return linear_damp;
}

void Area2D::set_angular_damp(real_t p_angular_damp) {
	angular_damp = p_angular_damp;
}

real_t Area2D::get_angular_damp() const {
	return angular_damp;
}

void Area2D::set_priority(int p_priority) {
	priority = p_priority;
}

int Area2D::get_priority() const {
	return priority;
}

void Area2D::set_monitoring(bool p_enable) {
	if (p_enable == monitoring) {
		return;
	}
	monitoring = p_enable;
	if (!monitoring) {
		_clear_monitoring();
	}
}

bool Area2D::is_monitoring() const {
	return monitoring;
}

void Area2D::set_monitorable(bool p_enable) {
	ERR_FAIL_COND_MSG(locked || (is_inside_tree() && PhysicsServer2D::is_flushing_queries()),
			"Function blocked during in/out signal. Use set_deferred(\"monitorable\", true/false).");
	if (p_enable == monitorable) {
		return;
	}
	monitorable = p_enable;
	PhysicsServer2D::area_set_monitorable(get_rid(), monitorable);
}

bool Area2D::is_monitorable() const {
	return monitorable;
}

bool Area2D::has_overlapping_bodies() const {
	return false;
}

bool Area2D::has_overlapping_areas() const {
	return false;
}

bool Area2D::overlaps_area(Node *rp_area) const {
	return false;
}

bool Area2D::overlaps_body(Node *rp_body) const {
	return false;
}

void Area2D::set_audio_bus_override(bool p_override) {
	audio_bus_override = p_override;
}

bool Area2D::is_overriding_audio_bus() const {
	return audio_bus_override;
}

void Area2D::set_audio_bus_name(const String &p_audio_bus) {
	audio_bus = p_audio_bus;
}

String Area2D::get_audio_bus_name() const {
	for (int i = 0; i < AudioServer::get_bus_count(); i++) {
		if (AudioServer::get_bus_name(i) == audio_bus) {
			return audio_bus;
		}
	}
	return SceneString(Master);
}

void Area2D::_clear_monitoring() {}

PackedStringArray Area2D::get_configuration_warnings() const {
	PackedStringArray warnings = Node2D::get_configuration_warnings();
	if (!collision_state.has_any_shapes()) {
		warnings.push_back(RTR("This node has no shape, so it can't collide or interact with other objects.\nAdd inline shapes or a CollisionShape2D / CollisionPolygon2D child."));
	}
	return warnings;
}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CollisionShape2D
// ---------------------------------------------------------------------------

void CollisionShape2D::_update_in_shape_owner(bool p_xform_only) {
	if (!collision_state) {
		return;
	}
	collision_state->shape_owner_set_transform(owner_id, get_transform());
	if (p_xform_only) {
		return;
	}
	collision_state->shape_owner_set_disabled(owner_id, disabled);
	collision_state->shape_owner_set_one_way_collision(owner_id, one_way_collision);
	collision_state->shape_owner_set_one_way_collision_margin(owner_id, one_way_collision_margin);
	collision_state->shape_owner_set_one_way_collision_direction(owner_id, one_way_collision_direction);
}

void CollisionShape2D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_PARENTED: {
			Node2D *parent_2d = node_as_node_2d(get_parent());
			collision_state = parent_2d ? parent_2d->get_collision_state_2d() : nullptr;
			if (collision_state) {
				owner_id = collision_state->create_shape_owner(this);
				if (shape.is_valid()) {
					collision_state->shape_owner_add_shape(owner_id, shape.ptr());
				}
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_ENTER_TREE: {
			if (collision_state) {
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_LOCAL_TRANSFORM_CHANGED: {
			if (collision_state) {
				_update_in_shape_owner(true);
			}
		} break;
		case NOTIFICATION_UNPARENTED: {
			if (collision_state) {
				collision_state->remove_shape_owner(owner_id);
			}
			owner_id = 0;
			collision_state = nullptr;
		} break;
	}
}

void CollisionShape2D::_shape_changed() {
	queue_redraw();
}

void CollisionShape2D::set_shape(const Ref<Shape2D> &p_shape) {
	if (shape == p_shape) {
		return;
	}
	shape = p_shape;
	queue_redraw();
	if (collision_state) {
		collision_state->shape_owner_clear_shapes(owner_id);
		if (shape.is_valid()) {
			collision_state->shape_owner_add_shape(owner_id, shape.ptr());
		}
		_update_in_shape_owner();
	}
	update_configuration_warnings();
}

Ref<Shape2D> CollisionShape2D::get_shape() const {
	return shape;
}

bool CollisionShape2D::_edit_is_selected_on_click(const Point2 &p_point, double p_tolerance) const {
	if (shape.is_null()) {
		return false;
	}
	return shape->_edit_is_selected_on_click(p_point, p_tolerance);
}

void CollisionShape2D::set_disabled(bool p_disabled) {
	disabled = p_disabled;
	queue_redraw();
	if (collision_state) {
		collision_state->shape_owner_set_disabled(owner_id, p_disabled);
	}
}

bool CollisionShape2D::is_disabled() const {
	return disabled;
}

void CollisionShape2D::set_one_way_collision(bool p_enable) {
	one_way_collision = p_enable;
	queue_redraw();
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision(owner_id, p_enable);
	}
}

bool CollisionShape2D::is_one_way_collision_enabled() const {
	return one_way_collision;
}

void CollisionShape2D::set_one_way_collision_margin(real_t p_margin) {
	one_way_collision_margin = p_margin;
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision_margin(owner_id, one_way_collision_margin);
	}
}

real_t CollisionShape2D::get_one_way_collision_margin() const {
	return one_way_collision_margin;
}

void CollisionShape2D::set_one_way_collision_direction(const Vector2 &p_direction) {
	one_way_collision_direction = p_direction;
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision_direction(owner_id, one_way_collision_direction);
	}
}

Vector2 CollisionShape2D::get_one_way_collision_direction() const {
	return one_way_collision_direction;
}

Color CollisionShape2D::_get_default_debug_color() const {
	return SceneTree::get_debug_collisions_color();
}

void CollisionShape2D::set_debug_color(const Color &p_color) {
	debug_color = p_color;
	queue_redraw();
}

Color CollisionShape2D::get_debug_color() const {
	return debug_color;
}

#ifdef DEBUG_ENABLED
bool CollisionShape2D::_property_can_revert(const String &p_name) const {
	return p_name == "debug_color";
}
#endif // DEBUG_ENABLED

CollisionShape2D::CollisionShape2D() {
	node_type_flags |= NODE_FLAG_COLLISION_SHAPE_2D;
	set_notify_local_transform(true);
	set_hide_clip_children(true);
	debug_color = _get_default_debug_color();
}

PackedStringArray CollisionShape2D::get_configuration_warnings() const {
	return PackedStringArray();
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// CollisionPolygon2D
// ---------------------------------------------------------------------------

class CollisionPolygon2D : public Node2D {
public:
	enum BuildMode {
		BUILD_SOLIDS,
		BUILD_SEGMENTS,
	};

protected:
	Rect2 aabb = Rect2(-10, -10, 20, 20);
	BuildMode build_mode = BUILD_SOLIDS;
	Vector<Point2> polygon;
	uint32_t owner_id = 0;
	CollisionState2D *collision_state = nullptr;
	bool disabled = false;
	bool one_way_collision = false;
	real_t one_way_collision_margin = 1.0f;
	Vector2 one_way_collision_direction = Vector2(0.0f, 1.0f);

	Vector<Vector<Vector2>> _decompose_in_convex();
	void _build_polygon();
	void _update_in_shape_owner(bool p_xform_only = false);
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CollisionPolygon2D, Node2D)

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
	virtual bool _edit_is_selected_on_click(const Point2 &p_point, double p_tolerance) const override;
#endif

	void set_build_mode(BuildMode p_mode);
	BuildMode get_build_mode() const;

	void set_polygon(const Vector<Point2> &p_polygon);
	Vector<Point2> get_polygon() const;

	PackedStringArray get_configuration_warnings() const override;

	void set_disabled(bool p_disabled);
	bool is_disabled() const;

	void set_one_way_collision(bool p_enable);
	bool is_one_way_collision_enabled() const;

	void set_one_way_collision_margin(real_t p_margin);
	real_t get_one_way_collision_margin() const;

	void set_one_way_collision_direction(const Vector2 &p_direction);
	Vector2 get_one_way_collision_direction() const;

	CollisionPolygon2D();
};

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

void CollisionPolygon2D::_build_polygon() {
	if (!collision_state) {
		return;
	}
	collision_state->shape_owner_clear_shapes(owner_id);

	if (build_mode == BUILD_SOLIDS) {
		if (polygon.size() < 3) {
			return;
		}
		Vector<Vector<Vector2>> decomp = _decompose_in_convex();
		for (int i = 0; i < decomp.size(); i++) {
			Ref<Shape2D> convex = memnew(Shape2D(Shape2D::SHAPE_CONVEX_POLYGON));
			convex->set_points(decomp[i]);
			collision_state->shape_owner_add_shape(owner_id, convex.ptr());
		}
	} else {
		if (polygon.size() < 2) {
			return;
		}
		Ref<Shape2D> concave = memnew(Shape2D(Shape2D::SHAPE_CONCAVE_POLYGON));
		Vector<Vector2> segments;
		segments.resize(polygon.size() * 2);
		Vector2 *w = segments.ptrw();
		for (int i = 0; i < polygon.size(); i++) {
			w[(i << 1) + 0] = polygon[i];
			w[(i << 1) + 1] = polygon[(i + 1) % polygon.size()];
		}
		concave->set_segments(segments);
		collision_state->shape_owner_add_shape(owner_id, concave.ptr());
	}
}

Vector<Vector<Vector2>> CollisionPolygon2D::_decompose_in_convex() {
	return Geometry2D::decompose_polygon_in_convex(polygon);
}

void CollisionPolygon2D::_update_in_shape_owner(bool p_xform_only) {
	if (!collision_state) {
		return;
	}
	collision_state->shape_owner_set_transform(owner_id, get_transform());
	if (p_xform_only) {
		return;
	}
	collision_state->shape_owner_set_disabled(owner_id, disabled);
	collision_state->shape_owner_set_one_way_collision(owner_id, one_way_collision);
	collision_state->shape_owner_set_one_way_collision_margin(owner_id, one_way_collision_margin);
	collision_state->shape_owner_set_one_way_collision_direction(owner_id, one_way_collision_direction);
}

void CollisionPolygon2D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_PARENTED: {
			Node2D *parent_2d = node_as_node_2d(get_parent());
			collision_state = parent_2d ? parent_2d->get_collision_state_2d() : nullptr;
			if (collision_state) {
				owner_id = collision_state->create_shape_owner(this);
				_build_polygon();
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_ENTER_TREE: {
			if (collision_state) {
				_update_in_shape_owner();
			}
		} break;
		case NOTIFICATION_LOCAL_TRANSFORM_CHANGED: {
			if (collision_state) {
				_update_in_shape_owner(true);
			}
		} break;
		case NOTIFICATION_UNPARENTED: {
			if (collision_state) {
				collision_state->remove_shape_owner(owner_id);
			}
			owner_id = 0;
			collision_state = nullptr;
		} break;
	}
}

void CollisionPolygon2D::set_polygon(const Vector<Point2> &p_polygon) {
	polygon = p_polygon;
	if (collision_state) {
		_build_polygon();
		_update_in_shape_owner();
	}
	queue_redraw();
}

Vector<Point2> CollisionPolygon2D::get_polygon() const {
	return polygon;
}

void CollisionPolygon2D::set_build_mode(BuildMode p_mode) {
	ERR_FAIL_INDEX((int)p_mode, 2);
	build_mode = p_mode;
	if (collision_state) {
		_build_polygon();
		_update_in_shape_owner();
	}
	queue_redraw();
}

CollisionPolygon2D::BuildMode CollisionPolygon2D::get_build_mode() const {
	return build_mode;
}

#ifdef DEBUG_ENABLED
Rect2 CollisionPolygon2D::_edit_get_rect() const {
	return aabb;
}

bool CollisionPolygon2D::_edit_use_rect() const {
	return true;
}

bool CollisionPolygon2D::_edit_is_selected_on_click(const Vector2 &p_point, double p_tolerance) const {
	return false;
}
#endif

void CollisionPolygon2D::set_disabled(bool p_disabled) {
	disabled = p_disabled;
	queue_redraw();
	if (collision_state) {
		collision_state->shape_owner_set_disabled(owner_id, p_disabled);
	}
}

bool CollisionPolygon2D::is_disabled() const {
	return disabled;
}

void CollisionPolygon2D::set_one_way_collision(bool p_enable) {
	one_way_collision = p_enable;
	queue_redraw();
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision(owner_id, p_enable);
	}
}

bool CollisionPolygon2D::is_one_way_collision_enabled() const {
	return one_way_collision;
}

void CollisionPolygon2D::set_one_way_collision_margin(real_t p_margin) {
	one_way_collision_margin = p_margin;
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision_margin(owner_id, one_way_collision_margin);
	}
}

real_t CollisionPolygon2D::get_one_way_collision_margin() const {
	return one_way_collision_margin;
}

void CollisionPolygon2D::set_one_way_collision_direction(const Vector2 &p_direction) {
	one_way_collision_direction = p_direction;
	if (collision_state) {
		collision_state->shape_owner_set_one_way_collision_direction(owner_id, one_way_collision_direction);
	}
}

Vector2 CollisionPolygon2D::get_one_way_collision_direction() const {
	return one_way_collision_direction;
}

CollisionPolygon2D::CollisionPolygon2D() {
	set_notify_local_transform(true);
	set_hide_clip_children(true);
}

PackedStringArray CollisionPolygon2D::get_configuration_warnings() const {
	return PackedStringArray();
}

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// RayCast2D
// ---------------------------------------------------------------------------

class RayCast2D : public Node2D
{
	bool enabled = true;
	bool collided = false;
	RID against_rid;
	int against_shape = 0;
	Vector2 collision_point;
	Vector2 collision_normal;
	HashSet<RID> exclude;
	uint32_t collision_mask = 1;
	bool exclude_parent_body = true;

	Vector2 target_position = Vector2(0, 50);

	bool collide_with_areas = false;
	bool collide_with_bodies = true;

	bool hit_from_inside = false;

	void _draw_debug_shape();

protected:
	void _update_raycast_state();

public:
	void set_collide_with_areas(bool p_clip);
	bool is_collide_with_areas_enabled() const;

	void set_collide_with_bodies(bool p_clip);
	bool is_collide_with_bodies_enabled() const;

	void set_hit_from_inside(bool p_enable);
	bool is_hit_from_inside_enabled() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	void set_target_position(const Vector2& p_point);
	Vector2 get_target_position() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_exclude_parent_body(bool p_exclude_parent_body);
	bool get_exclude_parent_body() const;

	void force_raycast_update();

	bool is_colliding() const;
	RID get_collider_rid() const;
	int get_collider_shape() const;
	Vector2 get_collision_point() const;
	Vector2 get_collision_normal() const;

	void add_exception_rid(const RID& p_rid);
	void add_exception(const Node2D* rp_node);
	void remove_exception_rid(const RID& p_rid);
	void remove_exception(const Node2D* rp_node);
	void clear_exceptions();

	RayCast2D();
};

#include "servers/display/display_server.hh"

Vector2 RayCast2D::get_target_position() const { return target_position; }

void RayCast2D::set_collision_mask(uint32_t p_mask) { collision_mask = p_mask; }

uint32_t RayCast2D::get_collision_mask() const { return collision_mask; }

void RayCast2D::set_collision_mask_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = get_collision_mask();
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	}
	else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool RayCast2D::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

bool RayCast2D::is_colliding() const { return collided; }

RID RayCast2D::get_collider_rid() const { return against_rid; }

int RayCast2D::get_collider_shape() const { return against_shape; }

Vector2 RayCast2D::get_collision_point() const { return collision_point; }

Vector2 RayCast2D::get_collision_normal() const { return collision_normal; }

bool RayCast2D::is_enabled() const { return enabled; }

bool RayCast2D::get_exclude_parent_body() const { return exclude_parent_body; }

void RayCast2D::_draw_debug_shape()
{
	Color draw_col = collided ? Color(1.0, 0.01, 0) : SceneTree::get_debug_collisions_color();
	if (!enabled) {
		const float g = draw_col.get_v();
		draw_col.r = g;
		draw_col.g = g;
		draw_col.b = g;
	}

	// Draw an arrow indicating where the RayCast is pointing to
	const real_t max_arrow_size = 6;
	const real_t line_width = 1.4;
	bool no_line = target_position.length() < line_width;
	real_t arrow_size = CLAMP(target_position.length() * 2 / 3, line_width, max_arrow_size);

	if (no_line) {
		arrow_size = target_position.length();
	}
	else {
		draw_line(Vector2(), target_position - target_position.normalized() * arrow_size, draw_col,
			line_width);
	}

	Transform2D xf;
	xf.rotate(target_position.angle());
	xf.translate_local(Vector2(no_line ? 0 : target_position.length() - arrow_size, 0));

	Vector<Vector2> pts = {xf.xform(Vector2(arrow_size, 0)), xf.xform(Vector2(0, 0.5 * arrow_size)),
		xf.xform(Vector2(0, -0.5 * arrow_size))};

	Vector<Color> cols = {draw_col, draw_col, draw_col};

	draw_primitive(pts, cols, Vector<Vector2>());
}

void RayCast2D::force_raycast_update() { _update_raycast_state(); }

void RayCast2D::add_exception_rid(const RID& p_rid) { exclude.insert(p_rid); }

void RayCast2D::add_exception(const Node2D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState2D* cs = rp_node->get_collision_state_2d();
	ERR_FAIL_NULL(cs);
	add_exception_rid(cs->rid);
}

void RayCast2D::remove_exception_rid(const RID& p_rid) { exclude.erase(p_rid); }

void RayCast2D::remove_exception(const Node2D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState2D* cs = rp_node->get_collision_state_2d();
	ERR_FAIL_NULL(cs);
	remove_exception_rid(cs->rid);
}

void RayCast2D::set_collide_with_areas(bool p_enabled) { collide_with_areas = p_enabled; }

bool RayCast2D::is_collide_with_areas_enabled() const { return collide_with_areas; }

void RayCast2D::set_collide_with_bodies(bool p_enabled) { collide_with_bodies = p_enabled; }

bool RayCast2D::is_collide_with_bodies_enabled() const { return collide_with_bodies; }

void RayCast2D::set_hit_from_inside(bool p_enabled) { hit_from_inside = p_enabled; }

bool RayCast2D::is_hit_from_inside_enabled() const { return hit_from_inside; }

RayCast2D::RayCast2D() { set_hide_clip_children(true); }

void RayCast2D::_update_raycast_state() {}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// ShapeCast2D
// ---------------------------------------------------------------------------

class ShapeCast2D : public Node2D
{
	bool enabled = true;

	Ref<Shape2D> shape;
	RID shape_rid;
	Vector2 target_position = Vector2(0, 50);

	HashSet<RID> exclude;
	real_t margin = 0.0;
	uint32_t collision_mask = 1;
	bool exclude_parent_body = true;
	bool collide_with_areas = false;
	bool collide_with_bodies = true;

	// Result
	int max_results = 32;
	Vector<PS2DT::ShapeRestInfo> result;
	bool collided = false;
	real_t collision_safe_fraction = 1.0;
	real_t collision_unsafe_fraction = 1.0;

	void _shape_changed();

protected:
	void _update_shapecast_state();

public:
	void set_collide_with_areas(bool p_clip);
	bool is_collide_with_areas_enabled() const;

	void set_collide_with_bodies(bool p_clip);
	bool is_collide_with_bodies_enabled() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	void set_shape(const Ref<Shape2D>& p_shape);
	Ref<Shape2D> get_shape() const;

	void set_target_position(const Vector2& p_point);
	Vector2 get_target_position() const;

	void set_margin(real_t p_margin);
	real_t get_margin() const;

	void set_max_results(int p_max_results);
	int get_max_results() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_exclude_parent_body(bool p_exclude_parent_body);
	bool get_exclude_parent_body() const;

	void force_shapecast_update();
	bool is_colliding() const;

	int get_collision_count() const;
	RID get_collider_rid(int p_idx) const;
	int get_collider_shape(int p_idx) const;
	Vector2 get_collision_point(int p_idx) const;
	Vector2 get_collision_normal(int p_idx) const;

	real_t get_closest_collision_safe_fraction() const;
	real_t get_closest_collision_unsafe_fraction() const;

	void add_exception_rid(const RID& p_rid);
	void add_exception(const Node2D* rp_node);
	void remove_exception(const Node2D* rp_node);
	void remove_exception_rid(const RID& p_rid);
	void clear_exceptions();

	PackedStringArray get_configuration_warnings() const override;

	ShapeCast2D();
};

Vector2 ShapeCast2D::get_target_position() const { return target_position; }

void ShapeCast2D::set_margin(real_t p_margin) { margin = p_margin; }

real_t ShapeCast2D::get_margin() const { return margin; }

void ShapeCast2D::set_max_results(int p_max_results) { max_results = p_max_results; }

int ShapeCast2D::get_max_results() const { return max_results; }

void ShapeCast2D::set_collision_mask(uint32_t p_mask) { collision_mask = p_mask; }

uint32_t ShapeCast2D::get_collision_mask() const { return collision_mask; }

void ShapeCast2D::set_collision_mask_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = get_collision_mask();
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	}
	else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool ShapeCast2D::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

int ShapeCast2D::get_collision_count() const { return result.size(); }

bool ShapeCast2D::is_colliding() const { return collided; }

RID ShapeCast2D::get_collider_rid(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), RID(), "No collider RID found.");
	return tuple_get<2>(result[p_idx]);
}

int ShapeCast2D::get_collider_shape(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), -1, "No collider shape found.");
	return tuple_get<3>(result[p_idx]);
}

Vector2 ShapeCast2D::get_collision_point(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), Vector2(), "No collision point found.");
	return tuple_get<0>(result[p_idx]);
}

Vector2 ShapeCast2D::get_collision_normal(int p_idx) const
{
	ERR_FAIL_INDEX_V_MSG(p_idx, result.size(), Vector2(), "No collision normal found.");
	return tuple_get<1>(result[p_idx]);
}

real_t ShapeCast2D::get_closest_collision_safe_fraction() const { return collision_safe_fraction; }

real_t ShapeCast2D::get_closest_collision_unsafe_fraction() const
{
	return collision_unsafe_fraction;
}

bool ShapeCast2D::is_enabled() const { return enabled; }

Ref<Shape2D> ShapeCast2D::get_shape() const { return shape; }

bool ShapeCast2D::get_exclude_parent_body() const { return exclude_parent_body; }

void ShapeCast2D::force_shapecast_update() { _update_shapecast_state(); }

void ShapeCast2D::add_exception_rid(const RID& p_rid) { exclude.insert(p_rid); }

void ShapeCast2D::add_exception(const Node2D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState2D* cs = rp_node->get_collision_state_2d();
	ERR_FAIL_NULL(cs);
	add_exception_rid(cs->rid);
}

void ShapeCast2D::remove_exception_rid(const RID& p_rid) { exclude.erase(p_rid); }

void ShapeCast2D::remove_exception(const Node2D* rp_node)
{
	ERR_FAIL_NULL(rp_node);
	const CollisionState2D* cs = rp_node->get_collision_state_2d();
	ERR_FAIL_NULL(cs);
	remove_exception_rid(cs->rid);
}

void ShapeCast2D::clear_exceptions() { exclude.clear(); }

void ShapeCast2D::set_collide_with_areas(bool p_clip) { collide_with_areas = p_clip; }

bool ShapeCast2D::is_collide_with_areas_enabled() const { return collide_with_areas; }

void ShapeCast2D::set_collide_with_bodies(bool p_clip) { collide_with_bodies = p_clip; }

bool ShapeCast2D::is_collide_with_bodies_enabled() const { return collide_with_bodies; }

PackedStringArray ShapeCast2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (shape.is_null()) {
		warnings.push_back(
			RTR("This node cannot interact with other objects unless a Shape2D is assigned."));
	}
	return warnings;
}

ShapeCast2D::ShapeCast2D() { set_hide_clip_children(true); }

void ShapeCast2D::_update_shapecast_state() {}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// TouchScreenButton
// ---------------------------------------------------------------------------

class TouchScreenButton : public Node2D
{
public:
	enum VisibilityMode
	{
		VISIBILITY_ALWAYS,
		VISIBILITY_TOUCHSCREEN_ONLY
	};

private:
	Ref<Texture2D> texture_normal;
	Ref<Texture2D> texture_pressed;
	Ref<BitMap> bitmask;
	Ref<Shape2D> shape;
	bool shape_centered = true;
	bool shape_visible = true;

	Ref<Shape2D> unit_rect;

	String action;
	bool passby_press = false;
	int finger_pressed = -1;

	VisibilityMode visibility = VISIBILITY_ALWAYS;

	virtual void input(const InputEvent& p_event) override;

	bool _is_point_inside(const Point2& p_point);

	void _press(int p_finger_pressed);
	void _release(bool p_exiting_tree = false);

protected:

public:
#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void set_texture_normal(const Ref<Texture2D>& p_texture);
	Ref<Texture2D> get_texture_normal() const;

	void set_texture_pressed(const Ref<Texture2D>& p_texture_pressed);
	Ref<Texture2D> get_texture_pressed() const;

	void set_bitmask(const Ref<BitMap>& p_bitmask);
	Ref<BitMap> get_bitmask() const;

	void set_shape(const Ref<Shape2D>& p_shape);
	Ref<Shape2D> get_shape() const;

	void set_shape_centered(bool p_shape_centered);
	bool is_shape_centered() const;

	void set_shape_visible(bool p_shape_visible);
	bool is_shape_visible() const;

	void set_action(const String& p_action);
	String get_action() const;

	void set_passby_press(bool p_enable);
	bool is_passby_press_enabled() const;

	void set_visibility_mode(VisibilityMode p_mode);
	VisibilityMode get_visibility_mode() const;

	bool is_pressed() const;

	virtual Rect2 get_anchorable_rect() const override;

	TouchScreenButton();
};

Ref<Texture2D> TouchScreenButton::get_texture_normal() const { return texture_normal; }

Ref<Texture2D> TouchScreenButton::get_texture_pressed() const { return texture_pressed; }

void TouchScreenButton::set_bitmask(const Ref<BitMap>& p_bitmask) { bitmask = p_bitmask; }

Ref<BitMap> TouchScreenButton::get_bitmask() const { return bitmask; }

Ref<Shape2D> TouchScreenButton::get_shape() const { return shape; }

bool TouchScreenButton::is_shape_visible() const { return shape_visible; }

bool TouchScreenButton::is_shape_centered() const { return shape_centered; }

bool TouchScreenButton::is_pressed() const { return finger_pressed != -1; }

void TouchScreenButton::set_action(const String& p_action) { action = p_action; }

String TouchScreenButton::get_action() const { return action; }

bool TouchScreenButton::_is_point_inside(const Point2& p_point)
{
	Point2 coord = (get_global_transform_with_canvas()).affine_inverse().xform(p_point);

	bool touched = false;
	bool check_rect = true;

	if (shape.is_valid()) {
		check_rect = false;

		Vector2 pos;
		if (shape_centered && texture_normal.is_valid()) {
			pos = texture_normal->get_size() * 0.5;
		}

		touched = shape->collide(Transform2D().translated_local(pos), unit_rect.ptr(),
			Transform2D(0, coord + Vector2(0.5, 0.5)));
	}

	if (bitmask.is_valid()) {
		check_rect = false;
		if (!touched && Rect2(Point2(), bitmask->get_size()).has_point(coord)) {
			if (bitmask->get_bitv(coord)) {
				touched = true;
			}
		}
	}

	if (!touched && check_rect) {
		if (texture_normal.is_valid()) {
			touched = Rect2(Size2(), texture_normal->get_size()).has_point(coord);
		}
	}

	return touched;
}

#ifdef DEBUG_ENABLED
Rect2 TouchScreenButton::_edit_get_rect() const
{
	if (texture_normal.is_null()) {
		return CanvasItem::_edit_get_rect();
	}

	return Rect2(Size2(), texture_normal->get_size());
}

bool TouchScreenButton::_edit_use_rect() const { return texture_normal.is_valid(); }
#endif // DEBUG_ENABLED

Rect2 TouchScreenButton::get_anchorable_rect() const
{
	if (texture_normal.is_null()) {
		return CanvasItem::get_anchorable_rect();
	}

	return Rect2(Size2(), texture_normal->get_size());
}

TouchScreenButton::VisibilityMode TouchScreenButton::get_visibility_mode() const
{
	return visibility;
}

void TouchScreenButton::set_passby_press(bool p_enable) { passby_press = p_enable; }

bool TouchScreenButton::is_passby_press_enabled() const { return passby_press; }

TouchScreenButton::TouchScreenButton()
{
	unit_rect = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
	unit_rect->set_size(Vector2(1, 1));
}

void TouchScreenButton::input(const InputEvent& p_event) {}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// Shape2D
// ---------------------------------------------------------------------------

RID Shape2D::_create_shape_rid(ShapeType p_type)
{
	switch (p_type) {
	case SHAPE_WORLD_BOUNDARY:
		return PhysicsServer2D::world_boundary_shape_create();
	case SHAPE_SEPARATION_RAY:
		return PhysicsServer2D::separation_ray_shape_create();
	case SHAPE_SEGMENT:
		return PhysicsServer2D::segment_shape_create();
	case SHAPE_CIRCLE:
		return PhysicsServer2D::circle_shape_create();
	case SHAPE_RECTANGLE:
		return PhysicsServer2D::rectangle_shape_create();
	case SHAPE_CAPSULE:
		return PhysicsServer2D::capsule_shape_create();
	case SHAPE_CONVEX_POLYGON:
		return PhysicsServer2D::convex_polygon_shape_create();
	case SHAPE_CONCAVE_POLYGON:
		return PhysicsServer2D::concave_polygon_shape_create();
	}
	return RID();
}

void physics_2d_sync_shape_params(RID p_shape, int p_type, const Vector2& p_normal,
	real_t p_distance, real_t p_length, bool p_slide_on_slope, const Vector2& p_a,
	const Vector2& p_b, real_t p_radius, real_t p_height, const Size2& p_size,
	const Vector<Vector2>& p_points, const Vector<Vector2>& p_segments);

void Shape2D::_update_shape()
{
	if (shape.is_valid() && PhysicsServer2D::is_initialized()) {
		physics_2d_sync_shape_params(shape, (int)shape_type, normal, distance, length,
			slide_on_slope, a, b, radius, height, size, points, segments);
	}
	emit_changed();
}

void Shape2D::set_shape_type(ShapeType p_type)
{
	if (shape_type == p_type) {
		return;
	}
	if (shape.is_valid() && PhysicsServer2D::is_initialized()) {
		PhysicsServer2D::free_rid(shape);
	}
	shape_type = p_type;
	shape = _create_shape_rid(shape_type);
	if (custom_bias != 0.0) {
		PhysicsServer2D::shape_set_custom_solver_bias(shape, custom_bias);
	}
	_update_shape();
}

RID Shape2D::get_rid() const { return shape; }

// World boundary

void Shape2D::set_normal(const Vector2& p_normal)
{
	ERR_FAIL_COND(p_normal.is_zero_approx());
	if (normal == p_normal) {
		return;
	}
	normal = p_normal;
	_update_shape();
}

Vector2 Shape2D::get_normal() const { return normal; }

void Shape2D::set_distance(real_t p_distance)
{
	if (distance == p_distance) {
		return;
	}
	distance = p_distance;
	_update_shape();
}

real_t Shape2D::get_distance() const { return distance; }

// Separation ray

void Shape2D::set_length(real_t p_length)
{
	if (length == p_length) {
		return;
	}
	length = p_length;
	_update_shape();
}

real_t Shape2D::get_length() const { return length; }

void Shape2D::set_slide_on_slope(bool p_active)
{
	if (slide_on_slope == p_active) {
		return;
	}
	slide_on_slope = p_active;
	_update_shape();
}

bool Shape2D::get_slide_on_slope() const { return slide_on_slope; }

// Segment

void Shape2D::set_a(const Vector2& p_a)
{
	if (a == p_a) {
		return;
	}
	a = p_a;
	_update_shape();
}

Vector2 Shape2D::get_a() const { return a; }

void Shape2D::set_b(const Vector2& p_b)
{
	if (b == p_b) {
		return;
	}
	b = p_b;
	_update_shape();
}

Vector2 Shape2D::get_b() const { return b; }

// Circle / Capsule

Vector<Vector2> Shape2D::_get_capsule_points() const
{
	Vector<Vector2> capsule_points;
	const real_t turn_step = Math::TAU / 24.0;
	for (int i = 0; i < 24; i++) {
		Vector2 ofs =
			Vector2(0, (i > 6 && i <= 18) ? -height * 0.5f + radius : height * 0.5f - radius);

		capsule_points.push_back(
			Vector2(Math::sin(i * turn_step), Math::cos(i * turn_step)) * radius + ofs);
		if (i == 6 || i == 18) {
			capsule_points.push_back(
				Vector2(Math::sin(i * turn_step), Math::cos(i * turn_step)) * radius - ofs);
		}
	}

	return capsule_points;
}

void Shape2D::set_radius(real_t p_radius)
{
	ERR_FAIL_COND_MSG(p_radius < 0.0f, "Shape2D radius cannot be negative.");
	if (radius == p_radius) {
		return;
	}
	radius = p_radius;
	if (shape_type == SHAPE_CAPSULE && height < radius * 2.0f) {
		height = radius * 2.0f;
	}
	_update_shape();
}

real_t Shape2D::get_radius() const { return radius; }

void Shape2D::set_height(real_t p_height)
{
	ERR_FAIL_COND_MSG(p_height < 0.0f, "Shape2D height cannot be negative.");
	if (height == p_height) {
		return;
	}
	height = p_height;
	if (shape_type == SHAPE_CAPSULE && radius > height * 0.5f) {
		radius = height * 0.5f;
	}
	_update_shape();
}

real_t Shape2D::get_height() const { return height; }

void Shape2D::set_mid_height(real_t p_mid_height)
{
	ERR_FAIL_COND_MSG(p_mid_height < 0.0f, "Shape2D mid-height cannot be negative.");
	height = p_mid_height + radius * 2.0f;
	_update_shape();
}

real_t Shape2D::get_mid_height() const { return height - radius * 2.0f; }

// Rectangle

void Shape2D::set_size(const Size2& p_size)
{
	ERR_FAIL_COND_MSG(p_size.x < 0 || p_size.y < 0, "Shape2D size cannot be negative.");
	if (size == p_size) {
		return;
	}
	size = p_size;
	_update_shape();
}

Size2 Shape2D::get_size() const { return size; }

// Convex polygon

void Shape2D::set_point_cloud(const Vector<Vector2>& p_points)
{
	Vector<Point2> hull = Geometry2D::convex_hull(p_points);
	ERR_FAIL_COND(hull.size() < 3);
	set_points(hull);
}

void Shape2D::set_points(const Vector<Vector2>& p_points)
{
	points = p_points;
	_update_shape();
}

Vector<Vector2> Shape2D::get_points() const { return points; }

// Concave polygon

void Shape2D::set_segments(const Vector<Vector2>& p_segments)
{
	segments = p_segments;
	_update_shape();
}

Vector<Vector2> Shape2D::get_segments() const { return segments; }

// Solver bias & collision

void Shape2D::set_custom_solver_bias(real_t p_bias)
{
	custom_bias = p_bias;
	PhysicsServer2D::shape_set_custom_solver_bias(shape, custom_bias);
}

real_t Shape2D::get_custom_solver_bias() const { return custom_bias; }

bool Shape2D::collide_with_motion(const Transform2D& p_local_xform, const Vector2& p_local_motion,
	Shape2D* rp_shape, const Transform2D& p_shape_xform,
	const Vector2& p_shape_motion)
{
	int r;
	return PhysicsServer2D::shape_collide(get_rid(), p_local_xform, p_local_motion,
		rp_shape->get_rid(), p_shape_xform, p_shape_motion, nullptr, 0, r);
}

bool Shape2D::collide(
	const Transform2D& p_local_xform, Shape2D* rp_shape, const Transform2D& p_shape_xform)
{
	int r;
	return PhysicsServer2D::shape_collide(get_rid(), p_local_xform, Vector2(),
		rp_shape->get_rid(), p_shape_xform, Vector2(), nullptr, 0, r);
}

PackedVector2Array Shape2D::collide_with_motion_and_get_contacts(const Transform2D& p_local_xform,
	const Vector2& p_local_motion, Shape2D* rp_shape, const Transform2D& p_shape_xform,
	const Vector2& p_shape_motion)
{
	const int max_contacts = 16;
	Vector2 result[max_contacts * 2];
	int contacts = 0;

	if (!PhysicsServer2D::shape_collide(get_rid(), p_local_xform, p_local_motion,
			rp_shape->get_rid(), p_shape_xform, p_shape_motion, result, max_contacts, contacts)) {
		return PackedVector2Array();
	}

	PackedVector2Array results;
	results.resize(contacts * 2);
	for (int i = 0; i < contacts * 2; i++) {
		results.write[i] = result[i];
	}

	return results;
}

PackedVector2Array Shape2D::collide_and_get_contacts(const Transform2D& p_local_xform,
	Shape2D* rp_shape, const Transform2D& p_shape_xform)
{
	const int max_contacts = 16;
	Vector2 result[max_contacts * 2];
	int contacts = 0;

	if (!PhysicsServer2D::shape_collide(get_rid(), p_local_xform, Vector2(),
			rp_shape->get_rid(), p_shape_xform, Vector2(), result, max_contacts, contacts)) {
		return PackedVector2Array();
	}

	PackedVector2Array results;
	results.resize(contacts * 2);
	for (int i = 0; i < contacts * 2; i++) {
		results.write[i] = result[i];
	}

	return results;
}

// Selection, drawing, bounds

bool Shape2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY: {
		const Vector2 shape_center = distance * normal;
		const Vector2 ortho_segment_a = shape_center - normal.orthogonal() * 100;
		const Vector2 ortho_segment_b = shape_center + normal.orthogonal() * 100;
		const Vector2 ortho_closest =
			Geometry2D::get_closest_point_to_segment(p_point, ortho_segment_a, ortho_segment_b);
		if (p_point.distance_to(ortho_closest) < p_tolerance) {
			return true;
		}
		const Vector2 normal_segment_a = shape_center;
		const Vector2 normal_segment_b = shape_center + normal * 30;
		const Vector2 normal_closest =
			Geometry2D::get_closest_point_to_segment(p_point, normal_segment_a, normal_segment_b);
		if (p_point.distance_to(normal_closest) < p_tolerance) {
			return true;
		}
		return false;
	}
	case SHAPE_SEGMENT: {
		Vector2 closest = Geometry2D::get_closest_point_to_segment(p_point, a, b);
		return p_point.distance_to(closest) < p_tolerance;
	}
	case SHAPE_CIRCLE: {
		return p_point.length() < radius + p_tolerance;
	}
	case SHAPE_CAPSULE: {
		return Geometry2D::is_point_in_polygon(p_point, _get_capsule_points());
	}
	case SHAPE_CONVEX_POLYGON: {
		return Geometry2D::is_point_in_polygon(p_point, points);
	}
	case SHAPE_CONCAVE_POLYGON: {
		int len = segments.size();
		if (len == 0 || (len % 2) == 1) {
			return false;
		}
		const Vector2* r = segments.ptr();
		for (int i = 0; i < len; i += 2) {
			Vector2 closest = Geometry2D::get_closest_point_to_segment(p_point, r[i], r[i + 1]);
			if (p_point.distance_to(closest) < p_tolerance) {
				return true;
			}
		}
		return false;
	}
	case SHAPE_SEPARATION_RAY:
	case SHAPE_RECTANGLE:
	default:
		return get_rect().has_point(p_point);
	}
}

void Shape2D::draw(const RID& p_to_rid, const Color& p_color)
{
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY: {
		Vector2 point = distance * normal;
		real_t line_width = 3.0;

		PackedVector2Array line_points = {point - normal.orthogonal() * 100,
			point - normal.orthogonal() * 60, point + normal.orthogonal() * 60,
			point + normal.orthogonal() * 100};

		Color transparent_color = Color(p_color, 0);
		PackedColorArray line_colors = {transparent_color, p_color, p_color, transparent_color};

		Renderer::canvas_item_add_polyline(p_to_rid, line_points, line_colors, line_width);

		Color arrow_color = p_color.inverted();

		Transform2D xf;
		xf.rotate(normal.angle());

		Vector<Vector2> arrow_points = {
			xf.xform(Vector2(distance + line_width / 2, -2.5)),
			xf.xform(Vector2(distance + 20, -2.5)),
			xf.xform(Vector2(distance + 20, -10)),
			xf.xform(Vector2(distance + 40, 0)),
			xf.xform(Vector2(distance + 20, 10)),
			xf.xform(Vector2(distance + 20, 2.5)),
			xf.xform(Vector2(distance + line_width / 2, 2.5)),
		};

		Renderer::canvas_item_add_polyline(
			p_to_rid, arrow_points, {arrow_color}, line_width / 2);
	} break;

	case SHAPE_SEPARATION_RAY: {
		const Vector2 target_position = Vector2(0, length);

		const float max_arrow_size = 6;
		const float line_width = 1.4;
		bool no_line = target_position.length() < line_width;
		float arrow_size = CLAMP(target_position.length() * 2 / 3, line_width, max_arrow_size);

		if (no_line) {
			arrow_size = target_position.length();
		}
		else {
			Renderer::canvas_item_add_line(p_to_rid, Vector2(),
				target_position - target_position.normalized() * arrow_size, p_color, line_width);
		}

		Transform2D xf;
		xf.rotate(target_position.angle());
		xf.translate_local(Vector2(no_line ? 0 : target_position.length() - arrow_size, 0));

		Vector<Vector2> pts = {xf.xform(Vector2(arrow_size, 0)),
			xf.xform(Vector2(0, 0.5 * arrow_size)),
			xf.xform(Vector2(0, -0.5 * arrow_size))};

		Vector<Color> cols = {p_color, p_color, p_color};

		Renderer::canvas_item_add_primitive(p_to_rid, pts, cols, Vector<Point2>(), RID());
	} break;

	case SHAPE_SEGMENT: {
		Renderer::canvas_item_add_line(p_to_rid, a, b, p_color, 3);
	} break;

	case SHAPE_CIRCLE: {
		Vector<Vector2> circle_points;
		circle_points.resize(24);

		const real_t turn_step = Math::TAU / 24.0;
		for (int i = 0; i < 24; i++) {
			circle_points.write[i] =
				Vector2(Math::cos(i * turn_step), Math::sin(i * turn_step)) * radius;
		}

		Vector<Color> col = {p_color};
		Renderer::canvas_item_add_polygon(p_to_rid, circle_points, col);

		if (is_collision_outline_enabled()) {
			circle_points.push_back(circle_points[0]);
			col = {Color(p_color, 1.0)};
			Renderer::canvas_item_add_polyline(p_to_rid, circle_points, col);
		}
	} break;

	case SHAPE_RECTANGLE: {
		Renderer::canvas_item_add_rect(
			p_to_rid, Rect2(-size * 0.5, size), p_color);
		if (is_collision_outline_enabled()) {
			Vector<Vector2> stroke_points;
			stroke_points.resize(5);
			stroke_points.write[0] = -size * 0.5;
			stroke_points.write[1] = Vector2(size.x, -size.y) * 0.5;
			stroke_points.write[2] = size * 0.5;
			stroke_points.write[3] = Vector2(-size.x, size.y) * 0.5;
			stroke_points.write[4] = -size * 0.5;

			Vector<Color> stroke_colors = {Color(p_color, 1.0)};

			Renderer::canvas_item_add_polyline(
				p_to_rid, stroke_points, stroke_colors);
		}
	} break;

	case SHAPE_CAPSULE: {
		Vector<Vector2> capsule_points = _get_capsule_points();
		Vector<Color> col = {p_color};
		Renderer::canvas_item_add_polygon(p_to_rid, capsule_points, col);

		if (is_collision_outline_enabled()) {
			capsule_points.push_back(capsule_points[0]);
			col = {Color(p_color, 1.0f)};
			Renderer::canvas_item_add_polyline(p_to_rid, capsule_points, col);
		}
	} break;

	case SHAPE_CONVEX_POLYGON: {
		if (points.size() < 3) {
			return;
		}

		Vector<Color> col = {p_color};
		Renderer::canvas_item_add_polygon(p_to_rid, points, col);

		if (is_collision_outline_enabled()) {
			col = {Color(p_color, 1.0)};
			Renderer::canvas_item_add_polyline(p_to_rid, points, col);
			Renderer::canvas_item_add_line(
				p_to_rid, points[points.size() - 1], points[0], Color(p_color, 1.0));
		}
	} break;

	case SHAPE_CONCAVE_POLYGON: {
		int len = segments.size();
		if (len == 0 || (len % 2) == 1) {
			return;
		}

		const Vector2* r = segments.ptr();
		for (int i = 0; i < len; i += 2) {
			Renderer::canvas_item_add_line(
				p_to_rid, r[i], r[i + 1], p_color, 2);
		}
	} break;
	}
}

Rect2 Shape2D::get_rect() const
{
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY: {
		Vector2 point = distance * normal;
		Vector2 l1[2] = {point - normal.orthogonal() * 100, point + normal.orthogonal() * 100};
		Vector2 l2[2] = {point, point + normal * 30};
		Rect2 rect;
		rect.position = l1[0];
		rect.expand_to(l1[1]);
		rect.expand_to(l2[0]);
		rect.expand_to(l2[1]);
		return rect;
	}
	case SHAPE_SEPARATION_RAY: {
		Rect2 rect;
		rect.position = Vector2();
		rect.expand_to(Vector2(0, length));
		rect = rect.grow(Math::SQRT12 * 4);
		return rect;
	}
	case SHAPE_SEGMENT: {
		Rect2 rect;
		rect.position = a;
		rect.expand_to(b);
		return rect;
	}
	case SHAPE_CIRCLE: {
		Rect2 rect;
		rect.position = -Point2(radius, radius);
		rect.size = Point2(radius, radius) * 2.0;
		return rect;
	}
	case SHAPE_RECTANGLE: {
		return Rect2(-size * 0.5, size);
	}
	case SHAPE_CAPSULE: {
		const Vector2 half_size = Vector2(radius, height * 0.5f);
		return Rect2(-half_size, half_size * 2.0f);
	}
	case SHAPE_CONVEX_POLYGON: {
		Rect2 rect;
		for (int i = 0; i < points.size(); i++) {
			if (i == 0) {
				rect.position = points[i];
			}
			else {
				rect.expand_to(points[i]);
			}
		}
		return rect;
	}
	case SHAPE_CONCAVE_POLYGON: {
		int len = segments.size();
		if (len == 0) {
			return Rect2();
		}
		Rect2 rect;
		const Vector2* r = segments.ptr();
		for (int i = 0; i < len; i++) {
			if (i == 0) {
				rect.position = r[i];
			}
			else {
				rect.expand_to(r[i]);
			}
		}
		return rect;
	}
	}
	return Rect2();
}

real_t Shape2D::get_enclosing_radius() const
{
	switch (shape_type) {
	case SHAPE_WORLD_BOUNDARY:
		return distance;
	case SHAPE_SEPARATION_RAY:
		return length;
	case SHAPE_SEGMENT:
		return (a + b).length();
	case SHAPE_CIRCLE:
		return radius;
	case SHAPE_RECTANGLE:
		return size.length() / 2;
	case SHAPE_CAPSULE:
		return height * 0.5f;
	case SHAPE_CONVEX_POLYGON: {
		real_t r = 0.0;
		for (int i = 0; i < points.size(); i++) {
			r = MAX(points[i].length_squared(), r);
		}
		return Math::sqrt(r);
	}
	case SHAPE_CONCAVE_POLYGON: {
		const Vector2* read = segments.ptr();
		real_t r = 0.0;
		for (int i = 0; i < segments.size(); i++) {
			r = MAX(read[i].length_squared(), r);
		}
		return Math::sqrt(r);
	}
	}
	return 0.0;
}

bool Shape2D::is_collision_outline_enabled()
{
	return GLOBAL_GET_CACHED(bool, "debug/shapes/collision/draw_2d_outlines");
}

Shape2D::Shape2D(ShapeType p_type) : shape_type(p_type)
{
	shape = _create_shape_rid(shape_type);
	_update_shape();
}

Shape2D::~Shape2D()
{
	ERR_FAIL_COND(!PhysicsServer2D::is_initialized());
	PhysicsServer2D::free_rid(shape);
}

#if !defined(NAVIGATION_2D_DISABLED)
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// NavigationAgent2D
// ---------------------------------------------------------------------------

void NavigationAgent2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_POST_ENTER_TREE: {
		// need to use POST_ENTER_TREE cause with normal ENTER_TREE not all required Nodes are
		// ready. cannot use READY as ready does not get called if Node is re-added to SceneTree
		set_agent_parent(get_parent());
		set_physics_process_internal(true);

		if (agent_parent && avoidance_enabled) {
			NavigationServer2D::agent_set_position(
				agent, agent_parent->get_global_position());
		}

#ifdef DEBUG_ENABLED
		if (NavigationServer2D::get_debug_enabled()) {
			debug_path_dirty = true;
		}
#endif // DEBUG_ENABLED

	} break;

	case NOTIFICATION_PARENTED: {
		if (is_inside_tree() && (get_parent() != agent_parent)) {
			// only react to PARENTED notifications when already inside_tree and parent changed,
			// e.g. users switch nodes around PARENTED notification fires also when Node is added in
			// scripts to a parent this would spam transforms fails and world fails while Node is
			// outside SceneTree when node gets reparented when joining the tree POST_ENTER_TREE
			// takes care of this
			set_agent_parent(get_parent());
			set_physics_process_internal(true);
		}
	} break;

	case NOTIFICATION_UNPARENTED: {
		// if agent has no parent no point in processing it until reparented
		set_agent_parent(nullptr);
		set_physics_process_internal(false);
	} break;

	case NOTIFICATION_EXIT_TREE: {
		set_agent_parent(nullptr);
		set_physics_process_internal(false);

#ifdef DEBUG_ENABLED
		if (debug_path_instance.is_valid()) {
			Renderer::canvas_item_set_visible(debug_path_instance, false);
		}
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_SUSPENDED:
	case NOTIFICATION_PAUSED: {
		if (agent_parent) {
			NavigationServer2D::agent_set_paused(
				get_rid(), !agent_parent->can_process());
		}
	} break;

	case NOTIFICATION_UNSUSPENDED: {
		if (SceneTree::is_paused()) {
			break;
		}
		[[fallthrough]];
	}

	case NOTIFICATION_UNPAUSED: {
		if (agent_parent) {
			NavigationServer2D::agent_set_paused(
				get_rid(), !agent_parent->can_process());
		}
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (agent_parent && avoidance_enabled) {
			NavigationServer2D::agent_set_position(
				agent, agent_parent->get_global_position());
		}
		if (agent_parent && target_position_submitted) {
			if (velocity_submitted) {
				velocity_submitted = false;
				if (avoidance_enabled) {
					NavigationServer2D::agent_set_velocity(agent, velocity);
				}
			}
			if (velocity_forced_submitted) {
				velocity_forced_submitted = false;
				if (avoidance_enabled) {
					NavigationServer2D::agent_set_velocity_forced(
						agent, velocity_forced);
				}
			}
		}
#ifdef DEBUG_ENABLED
		if (debug_path_dirty) {
			_update_debug_path();
		}
#endif // DEBUG_ENABLED
	} break;
	}
}

bool NavigationAgent2D::get_avoidance_enabled() const { return avoidance_enabled; }

void NavigationAgent2D::set_navigation_layers(uint32_t p_navigation_layers)
{
	if (navigation_layers == p_navigation_layers) {
		return;
	}

	navigation_layers = p_navigation_layers;

	if (target_position_submitted) {
		_request_repath();
	}
}

uint32_t NavigationAgent2D::get_navigation_layers() const { return navigation_layers; }

void NavigationAgent2D::set_navigation_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Navigation layer number must be between 1 and 32 inclusive.");
	uint32_t _navigation_layers = get_navigation_layers();
	if (p_value) {
		_navigation_layers |= 1 << (p_layer_number - 1);
	}
	else {
		_navigation_layers &= ~(1 << (p_layer_number - 1));
	}
	set_navigation_layers(_navigation_layers);
}

bool NavigationAgent2D::get_navigation_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Navigation layer number must be between 1 and 32 inclusive.");
	return get_navigation_layers() & (1 << (p_layer_number - 1));
}

void NavigationAgent2D::set_pathfinding_algorithm(
	const NavigationPathQueryParameters2D::PathfindingAlgorithm p_pathfinding_algorithm)
{
	if (pathfinding_algorithm == p_pathfinding_algorithm) {
		return;
	}

	pathfinding_algorithm = p_pathfinding_algorithm;

	navigation_query->set_pathfinding_algorithm(pathfinding_algorithm);
}

void NavigationAgent2D::set_path_postprocessing(
	const NavigationPathQueryParameters2D::PathPostProcessing p_path_postprocessing)
{
	if (path_postprocessing == p_path_postprocessing) {
		return;
	}

	path_postprocessing = p_path_postprocessing;

	navigation_query->set_path_postprocessing(path_postprocessing);
}

void NavigationAgent2D::set_simplify_path(bool p_enabled)
{
	simplify_path = p_enabled;
	navigation_query->set_simplify_path(simplify_path);
}

bool NavigationAgent2D::get_simplify_path() const { return simplify_path; }

void NavigationAgent2D::set_simplify_epsilon(real_t p_epsilon)
{
	simplify_epsilon = MAX(0.0, p_epsilon);
	navigation_query->set_simplify_epsilon(simplify_epsilon);
}

real_t NavigationAgent2D::get_simplify_epsilon() const { return simplify_epsilon; }

void NavigationAgent2D::set_path_return_max_length(float p_length)
{
	path_return_max_length = MAX(0.0, p_length);
	navigation_query->set_path_return_max_length(path_return_max_length);
}

float NavigationAgent2D::get_path_return_max_length() const { return path_return_max_length; }

void NavigationAgent2D::set_path_return_max_radius(float p_radius)
{
	path_return_max_radius = MAX(0.0, p_radius);
	navigation_query->set_path_return_max_radius(path_return_max_radius);
}

float NavigationAgent2D::get_path_return_max_radius() const { return path_return_max_radius; }

void NavigationAgent2D::set_path_search_max_polygons(int p_max_polygons)
{
	path_search_max_polygons = p_max_polygons;
	navigation_query->set_path_search_max_polygons(path_search_max_polygons);
}

int NavigationAgent2D::get_path_search_max_polygons() const { return path_search_max_polygons; }

void NavigationAgent2D::set_path_search_max_distance(float p_distance)
{
	path_search_max_distance = MAX(0.0, p_distance);
	navigation_query->set_path_search_max_distance(path_search_max_distance);
}

float NavigationAgent2D::get_path_search_max_distance() const { return path_search_max_distance; }

float NavigationAgent2D::get_path_length() const { return navigation_result->get_path_length(); }

void NavigationAgent2D::set_path_metadata_flags(uint32_t p_path_metadata_flags)
{
	if (path_metadata_flags == p_path_metadata_flags) {
		return;
	}

	path_metadata_flags = p_path_metadata_flags;
}

void NavigationAgent2D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}

	map_override = p_navigation_map;

	NavigationServer2D::agent_set_map(agent, map_override);
	if (target_position_submitted) {
		_request_repath();
	}
}

RID NavigationAgent2D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (agent_parent != nullptr) {
		return agent_parent->get_world_2d()->get_navigation_map();
	}
	return RID();
}

void NavigationAgent2D::set_path_desired_distance(real_t p_path_desired_distance)
{
	if (Math::is_equal_approx(path_desired_distance, p_path_desired_distance)) {
		return;
	}

	path_desired_distance = p_path_desired_distance;
}

void NavigationAgent2D::set_target_desired_distance(real_t p_target_desired_distance)
{
	if (Math::is_equal_approx(target_desired_distance, p_target_desired_distance)) {
		return;
	}

	target_desired_distance = p_target_desired_distance;
}

void NavigationAgent2D::set_radius(real_t p_radius)
{
	ERR_FAIL_COND_MSG(p_radius < 0.0, "Radius must be positive.");
	if (Math::is_equal_approx(radius, p_radius)) {
		return;
	}

	radius = p_radius;

	NavigationServer2D::agent_set_radius(agent, radius);
}

void NavigationAgent2D::set_neighbor_distance(real_t p_distance)
{
	if (Math::is_equal_approx(neighbor_distance, p_distance)) {
		return;
	}

	neighbor_distance = p_distance;

	NavigationServer2D::agent_set_neighbor_distance(agent, neighbor_distance);
}

void NavigationAgent2D::set_max_neighbors(int p_count)
{
	if (max_neighbors == p_count) {
		return;
	}

	max_neighbors = p_count;

	NavigationServer2D::agent_set_max_neighbors(agent, max_neighbors);
}

void NavigationAgent2D::set_time_horizon_agents(real_t p_time_horizon)
{
	ERR_FAIL_COND_MSG(p_time_horizon < 0.0, "Time horizon must be positive.");
	if (Math::is_equal_approx(time_horizon_agents, p_time_horizon)) {
		return;
	}
	time_horizon_agents = p_time_horizon;
	NavigationServer2D::agent_set_time_horizon_agents(agent, time_horizon_agents);
}

void NavigationAgent2D::set_time_horizon_obstacles(real_t p_time_horizon)
{
	ERR_FAIL_COND_MSG(p_time_horizon < 0.0, "Time horizon must be positive.");
	if (Math::is_equal_approx(time_horizon_obstacles, p_time_horizon)) {
		return;
	}
	time_horizon_obstacles = p_time_horizon;
	NavigationServer2D::agent_set_time_horizon_obstacles(
		agent, time_horizon_obstacles);
}

void NavigationAgent2D::set_max_speed(real_t p_max_speed)
{
	ERR_FAIL_COND_MSG(p_max_speed < 0.0, "Max speed must be positive.");
	if (Math::is_equal_approx(max_speed, p_max_speed)) {
		return;
	}
	max_speed = p_max_speed;

	NavigationServer2D::agent_set_max_speed(agent, max_speed);
}

void NavigationAgent2D::set_path_max_distance(real_t p_path_max_distance)
{
	if (Math::is_equal_approx(path_max_distance, p_path_max_distance)) {
		return;
	}

	path_max_distance = p_path_max_distance;
}

real_t NavigationAgent2D::get_path_max_distance() { return path_max_distance; }

void NavigationAgent2D::set_target_position(Vector2 p_position)
{
	// Intentionally not checking for equality of the parameter, as we want to update the path even
	// if the target position is the same in case the world changed. Revisit later when the
	// navigation server can update the path without requesting a new path.

	target_position = p_position;
	target_position_submitted = true;

	_request_repath();
}

Vector2 NavigationAgent2D::get_target_position() const { return target_position; }

Vector2 NavigationAgent2D::get_next_path_position()
{
	_update_navigation();

	const Vector<Vector2>& navigation_path = navigation_result->get_path();
	if (navigation_path.is_empty()) {
		ERR_FAIL_NULL_V_MSG(agent_parent, Vector2(), "The agent has no parent.");
		return agent_parent->get_global_position();
	}
	else {
		return navigation_path[navigation_path_index];
	}
}

real_t NavigationAgent2D::distance_to_target() const
{
	ERR_FAIL_NULL_V_MSG(agent_parent, 0.0, "The agent has no parent.");
	return agent_parent->get_global_position().distance_to(target_position);
}

bool NavigationAgent2D::is_target_reached() const { return target_reached; }

bool NavigationAgent2D::is_target_reachable()
{
	_update_navigation();
	return _is_target_reachable();
}

bool NavigationAgent2D::_is_target_reachable() const
{
	return target_desired_distance >= _get_final_position().distance_to(target_position);
}

bool NavigationAgent2D::is_navigation_finished()
{
	_update_navigation();
	return navigation_finished;
}

Vector2 NavigationAgent2D::get_final_position()
{
	_update_navigation();
	return _get_final_position();
}

Vector2 NavigationAgent2D::_get_final_position() const
{
	const Vector<Vector2>& navigation_path = navigation_result->get_path();
	if (navigation_path.is_empty()) {
		return Vector2();
	}
	return navigation_path[navigation_path.size() - 1];
}

void NavigationAgent2D::set_velocity_forced(Vector2 p_velocity)
{
	// Intentionally not checking for equality of the parameter.
	// We need to always submit the velocity to the navigation server, even when it is the same, in
	// order to run avoidance every frame. Revisit later when the navigation server can update
	// avoidance without users resubmitting the velocity.

	velocity_forced = p_velocity;
	velocity_forced_submitted = true;
}

void NavigationAgent2D::set_velocity(const Vector2 p_velocity)
{
	velocity = p_velocity;
	velocity_submitted = true;
}

void NavigationAgent2D::_advance_waypoints(const Vector2& p_origin)
{
	if (last_waypoint_reached) {
		return;
	}

	// Advance to the farthest possible waypoint.
	while (_is_within_waypoint_distance(p_origin)) {
		_trigger_waypoint_reached();

		if (_is_last_waypoint()) {
			last_waypoint_reached = true;
			break;
		}

		_move_to_next_waypoint();
	}
}

void NavigationAgent2D::_request_repath()
{
	navigation_result->reset();
	target_reached = false;
	navigation_finished = false;
	last_waypoint_reached = false;
}

bool NavigationAgent2D::_is_last_waypoint() const
{
	return navigation_path_index == navigation_result->get_path().size() - 1;
}

void NavigationAgent2D::_move_to_next_waypoint() { navigation_path_index += 1; }

bool NavigationAgent2D::_is_within_waypoint_distance(const Vector2& p_origin) const
{
	const Vector<Vector2>& navigation_path = navigation_result->get_path();
	return p_origin.distance_to(navigation_path[navigation_path_index]) < path_desired_distance;
}

bool NavigationAgent2D::_is_within_target_distance(const Vector2& p_origin) const
{
	return p_origin.distance_to(target_position) < target_desired_distance;
}

void NavigationAgent2D::_transition_to_navigation_finished()
{
	navigation_finished = true;
	target_position_submitted = false;

	if (avoidance_enabled) {
		NavigationServer2D::agent_set_position(
			agent, agent_parent->get_global_position());
		NavigationServer2D::agent_set_velocity(agent, Vector2(0.0, 0.0));
		NavigationServer2D::agent_set_velocity_forced(agent, Vector2(0.0, 0.0));
	}
}

void NavigationAgent2D::set_avoidance_layers(uint32_t p_layers)
{
	avoidance_layers = p_layers;
	NavigationServer2D::agent_set_avoidance_layers(get_rid(), avoidance_layers);
}

uint32_t NavigationAgent2D::get_avoidance_layers() const { return avoidance_layers; }

void NavigationAgent2D::set_avoidance_mask(uint32_t p_mask)
{
	avoidance_mask = p_mask;
	NavigationServer2D::agent_set_avoidance_mask(get_rid(), p_mask);
}

uint32_t NavigationAgent2D::get_avoidance_mask() const { return avoidance_mask; }

void NavigationAgent2D::set_avoidance_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Avoidance layer number must be between 1 and 32 inclusive.");
	uint32_t avoidance_layers_new = get_avoidance_layers();
	if (p_value) {
		avoidance_layers_new |= 1 << (p_layer_number - 1);
	}
	else {
		avoidance_layers_new &= ~(1 << (p_layer_number - 1));
	}
	set_avoidance_layers(avoidance_layers_new);
}

bool NavigationAgent2D::get_avoidance_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	return get_avoidance_layers() & (1 << (p_layer_number - 1));
}

void NavigationAgent2D::set_avoidance_mask_value(int p_mask_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_mask_number < 1, "Avoidance mask number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_mask_number > 32, "Avoidance mask number must be between 1 and 32 inclusive.");
	uint32_t mask = get_avoidance_mask();
	if (p_value) {
		mask |= 1 << (p_mask_number - 1);
	}
	else {
		mask &= ~(1 << (p_mask_number - 1));
	}
	set_avoidance_mask(mask);
}

bool NavigationAgent2D::get_avoidance_mask_value(int p_mask_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_mask_number < 1, false, "Avoidance mask number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_mask_number > 32, false, "Avoidance mask number must be between 1 and 32 inclusive.");
	return get_avoidance_mask() & (1 << (p_mask_number - 1));
}

void NavigationAgent2D::set_avoidance_priority(real_t p_priority)
{
	ERR_FAIL_COND_MSG(
		p_priority < 0.0, "Avoidance priority must be between 0.0 and 1.0 inclusive.");
	ERR_FAIL_COND_MSG(
		p_priority > 1.0, "Avoidance priority must be between 0.0 and 1.0 inclusive.");
	avoidance_priority = p_priority;
	NavigationServer2D::agent_set_avoidance_priority(get_rid(), p_priority);
}

real_t NavigationAgent2D::get_avoidance_priority() const { return avoidance_priority; }

void NavigationAgent2D::set_debug_enabled(bool p_enabled)
{
#ifdef DEBUG_ENABLED
	if (debug_enabled == p_enabled) {
		return;
	}

	debug_enabled = p_enabled;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

bool NavigationAgent2D::get_debug_enabled() const { return debug_enabled; }

void NavigationAgent2D::set_debug_use_custom(bool p_enabled)
{
#ifdef DEBUG_ENABLED
	if (debug_use_custom == p_enabled) {
		return;
	}

	debug_use_custom = p_enabled;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

bool NavigationAgent2D::get_debug_use_custom() const { return debug_use_custom; }

void NavigationAgent2D::set_debug_path_custom_color(Color p_color)
{
#ifdef DEBUG_ENABLED
	if (debug_path_custom_color == p_color) {
		return;
	}

	debug_path_custom_color = p_color;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

Color NavigationAgent2D::get_debug_path_custom_color() const { return debug_path_custom_color; }

void NavigationAgent2D::set_debug_path_custom_point_size(float p_point_size)
{
#ifdef DEBUG_ENABLED
	if (Math::is_equal_approx(debug_path_custom_point_size, p_point_size)) {
		return;
	}

	debug_path_custom_point_size = MAX(0.0, p_point_size);
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

float NavigationAgent2D::get_debug_path_custom_point_size() const
{
	return debug_path_custom_point_size;
}

void NavigationAgent2D::set_debug_path_custom_line_width(float p_line_width)
{
#ifdef DEBUG_ENABLED
	if (Math::is_equal_approx(debug_path_custom_line_width, p_line_width)) {
		return;
	}

	debug_path_custom_line_width = p_line_width;
	debug_path_dirty = true;
#endif // DEBUG_ENABLED
}

float NavigationAgent2D::get_debug_path_custom_line_width() const
{
	return debug_path_custom_line_width;
}

#ifdef DEBUG_ENABLED
void NavigationAgent2D::_navigation_debug_changed() { debug_path_dirty = true; }

void NavigationAgent2D::_update_debug_path()
{
	if (!debug_path_dirty) {
		return;
	}
	debug_path_dirty = false;

	if (!debug_path_instance.is_valid()) {
		debug_path_instance = Renderer::canvas_item_create();
	}

	Renderer::canvas_item_clear(debug_path_instance);

	if (!(debug_enabled &&
			NavigationServer2D::get_debug_navigation_enable_agent_paths())) {
		return;
	}

	if (!(agent_parent && agent_parent->is_inside_tree())) {
		return;
	}

	Renderer::canvas_item_set_parent(
		debug_path_instance, agent_parent->get_canvas());
	Renderer::canvas_item_set_z_index(
		debug_path_instance, RSE::CANVAS_ITEM_Z_MAX - 1);
	Renderer::canvas_item_set_visible(
		debug_path_instance, agent_parent->is_visible_in_tree());

	const Vector<Vector2>& navigation_path = navigation_result->get_path();

	if (navigation_path.size() <= 1) {
		return;
	}

	Color debug_path_color =
		NavigationServer2D::get_debug_navigation_agent_path_color();
	if (debug_use_custom) {
		debug_path_color = debug_path_custom_color;
	}

	Vector<Color> debug_path_colors;
	debug_path_colors.resize(navigation_path.size());
	debug_path_colors.fill(debug_path_color);

	Renderer::canvas_item_add_polyline(debug_path_instance, navigation_path,
		debug_path_colors, debug_path_custom_line_width, false);

	if (debug_path_custom_point_size <= 0.0) {
		return;
	}

	float point_size =
		NavigationServer2D::get_debug_navigation_agent_path_point_size();
	float half_point_size = point_size * 0.5;

	if (debug_use_custom) {
		point_size = debug_path_custom_point_size;
		half_point_size = debug_path_custom_point_size * 0.5;
	}

	for (int i = 0; i < navigation_path.size(); i++) {
		const Vector2& vert = navigation_path[i];
		Rect2 path_point_rect =
			Rect2(vert.x - half_point_size, vert.y - half_point_size, point_size, point_size);
		Renderer::canvas_item_add_rect(
			debug_path_instance, path_point_rect, debug_path_color);
	}
}
#endif // DEBUG_ENABLED

void NavigationAgent2D::_update_navigation() {}

void NavigationAgent2D::set_agent_parent(Node*) {}

void NavigationAgent2D::_trigger_waypoint_reached() {}

NavigationAgent2D::NavigationAgent2D() {}
NavigationAgent2D::~NavigationAgent2D() {}
PackedStringArray NavigationAgent2D::get_configuration_warnings() const { return PackedStringArray(); }

// ---------------------------------------------------------------------------
// NavigationLink2D
// ---------------------------------------------------------------------------

void NavigationLink2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_link_enter_navigation_map();
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		_link_update_transform();
	} break;

	case NOTIFICATION_EXIT_TREE: {
		_link_exit_navigation_map();
	} break;
	case NOTIFICATION_DRAW: {
#ifdef DEBUG_ENABLED
		_update_debug_mesh();
#endif // DEBUG_ENABLED
	} break;
	}
}

#ifdef DEBUG_ENABLED
Rect2 NavigationLink2D::_edit_get_rect() const
{
	if (!is_inside_tree()) {
		return Rect2();
	}

	real_t radius = NavigationServer2D::map_get_link_connection_radius(
		get_world_2d()->get_navigation_map());

	Rect2 rect(get_start_position(), Size2());
	rect.expand_to(get_end_position());
	rect.grow_by(radius);
	return rect;
}

bool NavigationLink2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	Vector2 closest_point =
		Geometry2D::get_closest_point_to_segment(p_point, get_start_position(), get_end_position());
	return p_point.distance_to(closest_point) < p_tolerance;
}
#endif // DEBUG_ENABLED

RID NavigationLink2D::get_rid() const { return link; }

void NavigationLink2D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}

	map_override = p_navigation_map;

	NavigationServer2D::link_set_map(link, map_override);
}

RID NavigationLink2D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_2d()->get_navigation_map();
	}
	return RID();
}

void NavigationLink2D::set_navigation_layers(uint32_t p_navigation_layers)
{
	if (navigation_layers == p_navigation_layers) {
		return;
	}

	navigation_layers = p_navigation_layers;

	NavigationServer2D::link_set_navigation_layers(link, navigation_layers);
}

void NavigationLink2D::set_navigation_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Navigation layer number must be between 1 and 32 inclusive.");

	uint32_t _navigation_layers = get_navigation_layers();

	if (p_value) {
		_navigation_layers |= 1 << (p_layer_number - 1);
	}
	else {
		_navigation_layers &= ~(1 << (p_layer_number - 1));
	}

	set_navigation_layers(_navigation_layers);
}

bool NavigationLink2D::get_navigation_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Navigation layer number must be between 1 and 32 inclusive.");

	return get_navigation_layers() & (1 << (p_layer_number - 1));
}

void NavigationLink2D::set_global_start_position(Vector2 p_position)
{
	if (is_inside_tree()) {
		set_start_position(to_local(p_position));
	}
	else {
		set_start_position(p_position);
	}
}

Vector2 NavigationLink2D::get_global_start_position() const
{
	if (is_inside_tree()) {
		return to_global(start_position);
	}
	else {
		return start_position;
	}
}

void NavigationLink2D::set_global_end_position(Vector2 p_position)
{
	if (is_inside_tree()) {
		set_end_position(to_local(p_position));
	}
	else {
		set_end_position(p_position);
	}
}

Vector2 NavigationLink2D::get_global_end_position() const
{
	if (is_inside_tree()) {
		return to_global(end_position);
	}
	else {
		return end_position;
	}
}

void NavigationLink2D::set_enter_cost(real_t p_enter_cost)
{
	ERR_FAIL_COND_MSG(p_enter_cost < 0.0, "The enter_cost must be positive.");
	if (Math::is_equal_approx(enter_cost, p_enter_cost)) {
		return;
	}

	enter_cost = p_enter_cost;

	NavigationServer2D::link_set_enter_cost(link, enter_cost);
}

void NavigationLink2D::set_travel_cost(real_t p_travel_cost)
{
	ERR_FAIL_COND_MSG(p_travel_cost < 0.0, "The travel_cost must be positive.");
	if (Math::is_equal_approx(travel_cost, p_travel_cost)) {
		return;
	}

	travel_cost = p_travel_cost;

	NavigationServer2D::link_set_travel_cost(link, travel_cost);
}

PackedStringArray NavigationLink2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (start_position.is_equal_approx(end_position)) {
		warnings.push_back(RTR("NavigationLink2D start position should be different than the end "
							   "position to be useful."));
	}

	return warnings;
}

void NavigationLink2D::_link_exit_navigation_map()
{
	NavigationServer2D::link_set_map(link, RID());
}

#ifdef DEBUG_ENABLED
void NavigationLink2D::_update_debug_mesh()
{
	if (!is_inside_tree()) {
		return;
	}

	if (!Engine::is_editor_hint() &&
		!NavigationServer2D::get_debug_enabled()) {
		return;
	}

	Color color;
	if (enabled) {
		color = NavigationServer2D::get_debug_navigation_link_connection_color();
	}
	else {
		color = NavigationServer2D::get_debug_navigation_link_connection_disabled_color();
	}

	real_t radius = NavigationServer2D::map_get_link_connection_radius(
		get_world_2d()->get_navigation_map());

	draw_line(get_start_position(), get_end_position(), color);
	draw_arc(get_start_position(), radius, 0, Math::TAU, 10, color);
	draw_arc(get_end_position(), radius, 0, Math::TAU, 10, color);

	const Vector2 link_segment = end_position - start_position;
	const float arror_len = 5.0;

	{
		Vector2 anchor = start_position + (link_segment * 0.75);
		Vector2 direction = start_position.direction_to(end_position);
		Vector2 arrow_dir = -direction.orthogonal();
		draw_line(anchor, anchor + (arrow_dir - direction) * arror_len, color);

		arrow_dir = direction.orthogonal();
		draw_line(anchor, anchor + (arrow_dir - direction) * arror_len, color);
	}

	if (is_bidirectional()) {
		Vector2 anchor = start_position + (link_segment * 0.25);
		Vector2 direction = end_position.direction_to(start_position);
		Vector2 arrow_dir = -direction.orthogonal();
		draw_line(anchor, anchor + (arrow_dir - direction) * arror_len, color);

		arrow_dir = direction.orthogonal();
		draw_line(anchor, anchor + (arrow_dir - direction) * arror_len, color);
	}
}
#endif // DEBUG_ENABLED

NavigationLink2D::NavigationLink2D()
{
	link = NavigationServer2D::link_create();

	NavigationServer2D::link_set_enter_cost(link, enter_cost);
	NavigationServer2D::link_set_travel_cost(link, travel_cost);
	NavigationServer2D::link_set_navigation_layers(link, navigation_layers);
	NavigationServer2D::link_set_bidirectional(link, bidirectional);
	NavigationServer2D::link_set_enabled(link, enabled);

	set_notify_transform(true);
	set_hide_clip_children(true);
}

NavigationLink2D::~NavigationLink2D()
{
	ERR_FAIL_COND(!NavigationServer2D::is_initialized());
	NavigationServer2D::free_rid(link);
	link = RID();
}

void NavigationLink2D::set_start_position(Vector2) {}

void NavigationLink2D::set_end_position(Vector2) {}

void NavigationLink2D::_link_update_transform() {}

void NavigationLink2D::_link_enter_navigation_map() {}

// ---------------------------------------------------------------------------
// NavigationObstacle2D
// ---------------------------------------------------------------------------

RID NavigationObstacle2D::_navmesh_source_geometry_parser;

void NavigationObstacle2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_POST_ENTER_TREE: {
		if (map_override.is_valid()) {
			_update_map(map_override);
		}
		else if (is_inside_tree()) {
			_update_map(get_world_2d()->get_navigation_map());
		}
		else {
			_update_map(RID());
		}
		previous_transform = get_global_transform();
		// need to trigger map controlled agent assignment somehow for the fake_agent since
		// obstacles use no callback like regular agents
		NavigationServer2D::obstacle_set_avoidance_enabled(
			obstacle, avoidance_enabled);
		_update_transform();
		set_physics_process_internal(true);
#ifdef DEBUG_ENABLED
		Renderer::canvas_item_set_parent(
			debug_canvas_item, get_world_2d()->get_canvas());
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_EXIT_TREE: {
		set_physics_process_internal(false);
		_update_map(RID());
#ifdef DEBUG_ENABLED
		Renderer::canvas_item_set_parent(debug_canvas_item, RID());
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_SUSPENDED:
	case NOTIFICATION_PAUSED: {
		if (!can_process()) {
			map_before_pause = map_current;
			_update_map(RID());
		}
		else if (can_process() && !(map_before_pause == RID())) {
			_update_map(map_before_pause);
			map_before_pause = RID();
		}
		NavigationServer2D::obstacle_set_paused(obstacle, !can_process());
	} break;

	case NOTIFICATION_UNSUSPENDED: {
		if (SceneTree::is_paused()) {
			break;
		}
		[[fallthrough]];
	}

	case NOTIFICATION_UNPAUSED: {
		if (!can_process()) {
			map_before_pause = map_current;
			_update_map(RID());
		}
		else if (can_process() && !(map_before_pause == RID())) {
			_update_map(map_before_pause);
			map_before_pause = RID();
		}
		NavigationServer2D::obstacle_set_paused(obstacle, !can_process());
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
#ifdef DEBUG_ENABLED
		Renderer::canvas_item_set_visible(debug_canvas_item, is_visible_in_tree());
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (is_inside_tree()) {
			_update_transform();

			if (velocity_submitted) {
				velocity_submitted = false;
				// only update if there is a noticeable change, else the rvo agent preferred
				// velocity stays the same
				if (!previous_velocity.is_equal_approx(velocity)) {
					NavigationServer2D::obstacle_set_velocity(obstacle, velocity);
				}
				previous_velocity = velocity;
			}
		}
	} break;

	case NOTIFICATION_DRAW: {
#ifdef DEBUG_ENABLED
		if (is_inside_tree()) {
			bool is_debug_enabled = false;
			if (Engine::is_editor_hint()) {
				is_debug_enabled = true;
			}
			else if (NavigationServer2D::get_debug_enabled() &&
					   NavigationServer2D::get_debug_avoidance_enabled()) {
				is_debug_enabled = true;
			}

			if (is_debug_enabled) {
				Renderer::canvas_item_clear(debug_canvas_item);
				Renderer::canvas_item_set_transform(debug_canvas_item, Transform2D());
				_update_fake_agent_radius_debug();
				_update_static_obstacle_debug();
			}
		}
#endif // DEBUG_ENABLED
	} break;
	}
}

NavigationObstacle2D::NavigationObstacle2D()
{
	obstacle = NavigationServer2D::obstacle_create();

	NavigationServer2D::obstacle_set_radius(obstacle, radius);
	NavigationServer2D::obstacle_set_vertices(obstacle, vertices);
	NavigationServer2D::obstacle_set_avoidance_layers(obstacle, avoidance_layers);
	NavigationServer2D::obstacle_set_avoidance_enabled(
		obstacle, avoidance_enabled);

#ifdef DEBUG_ENABLED
	debug_canvas_item = Renderer::canvas_item_create();
	debug_mesh_rid = Renderer::mesh_create();
#endif // DEBUG_ENABLED
}

NavigationObstacle2D::~NavigationObstacle2D()
{
	ERR_FAIL_COND(!NavigationServer2D::is_initialized());

	NavigationServer2D::free_rid(obstacle);
	obstacle = RID();

#ifdef DEBUG_ENABLED
	if (debug_mesh_rid.is_valid()) {
		Renderer::free_rid(debug_mesh_rid);
		debug_mesh_rid = RID();
	}
	if (debug_canvas_item.is_valid()) {
		Renderer::free_rid(debug_canvas_item);
		debug_canvas_item = RID();
	}
#endif // DEBUG_ENABLED
}

void NavigationObstacle2D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}
	map_override = p_navigation_map;
	_update_map(map_override);
}

RID NavigationObstacle2D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_2d()->get_navigation_map();
	}
	return RID();
}

void NavigationObstacle2D::set_avoidance_layers(uint32_t p_layers)
{
	if (avoidance_layers == p_layers) {
		return;
	}
	avoidance_layers = p_layers;
	NavigationServer2D::obstacle_set_avoidance_layers(obstacle, avoidance_layers);
}

uint32_t NavigationObstacle2D::get_avoidance_layers() const { return avoidance_layers; }

void NavigationObstacle2D::set_avoidance_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Avoidance layer number must be between 1 and 32 inclusive.");
	uint32_t avoidance_layers_new = get_avoidance_layers();
	if (p_value) {
		avoidance_layers_new |= 1 << (p_layer_number - 1);
	}
	else {
		avoidance_layers_new &= ~(1 << (p_layer_number - 1));
	}
	set_avoidance_layers(avoidance_layers_new);
}

bool NavigationObstacle2D::get_avoidance_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Avoidance layer number must be between 1 and 32 inclusive.");
	return get_avoidance_layers() & (1 << (p_layer_number - 1));
}

bool NavigationObstacle2D::get_avoidance_enabled() const { return avoidance_enabled; }

void NavigationObstacle2D::set_velocity(const Vector2 p_velocity)
{
	velocity = p_velocity;
	velocity_submitted = true;
}

void NavigationObstacle2D::set_affect_navigation_mesh(bool p_enabled)
{
	affect_navigation_mesh = p_enabled;
}

bool NavigationObstacle2D::get_affect_navigation_mesh() const { return affect_navigation_mesh; }

void NavigationObstacle2D::set_carve_navigation_mesh(bool p_enabled)
{
	carve_navigation_mesh = p_enabled;
}

bool NavigationObstacle2D::get_carve_navigation_mesh() const { return carve_navigation_mesh; }

PackedStringArray NavigationObstacle2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	const Vector2 global_scale = get_global_scale();
	if (global_scale.x < 0.001 || global_scale.y < 0.001) {
		warnings.push_back(RTR("NavigationObstacle2D does not support negative or zero scaling."));
	}

	if (radius > 0.0 && !get_global_transform().is_conformal()) {
		warnings.push_back(
			RTR("The agent radius can only be scaled uniformly. The largest value along the two "
				"axes of the global scale will be used to scale the radius. This value may change "
				"in unexpected ways when the node is rotated."));
	}

	if (radius > 0.0 && get_global_skew() != 0.0) {
		warnings.push_back(RTR("Skew has no effect on the agent radius."));
	}

	return warnings;
}

void NavigationObstacle2D::_update_map(RID p_map)
{
	map_current = p_map;
	NavigationServer2D::obstacle_set_map(obstacle, p_map);
}

#ifdef DEBUG_ENABLED
void NavigationObstacle2D::_update_fake_agent_radius_debug()
{
	if (radius > 0.0 && NavigationServer2D::get_debug_navigation_avoidance_enable_obstacles_radius()) {
		Color debug_radius_color = NavigationServer2D::get_debug_navigation_avoidance_obstacles_radius_color();
		// Prevent non-positive scaling.
		const Vector2 safe_scale = get_global_scale().abs().maxf(0.001);
		// Agent radius is a scalar value and does not support non-uniform scaling, choose the
		// largest axis.
		const float scaling_max_value = safe_scale[safe_scale.max_axis_index()];
		Renderer::canvas_item_add_circle(debug_canvas_item, get_global_position(),
			scaling_max_value * radius, debug_radius_color);
	}
}
#endif // DEBUG_ENABLED

void NavigationObstacle2D::_update_transform() {}

#ifdef DEBUG_ENABLED
void NavigationObstacle2D::_update_static_obstacle_debug() {}
#endif // DEBUG_ENABLED

// ---------------------------------------------------------------------------
// NavigationRegion2D
// ---------------------------------------------------------------------------

RID NavigationRegion2D::get_rid() const { return region; }

bool NavigationRegion2D::is_enabled() const { return enabled; }

void NavigationRegion2D::set_use_edge_connections(bool p_enabled)
{
	if (use_edge_connections == p_enabled) {
		return;
	}

	use_edge_connections = p_enabled;

	NavigationServer2D::region_set_use_edge_connections(
		region, use_edge_connections);
}

bool NavigationRegion2D::get_use_edge_connections() const { return use_edge_connections; }

void NavigationRegion2D::set_navigation_layers(uint32_t p_navigation_layers)
{
	if (navigation_layers == p_navigation_layers) {
		return;
	}

	navigation_layers = p_navigation_layers;

	NavigationServer2D::region_set_navigation_layers(region, navigation_layers);
}

uint32_t NavigationRegion2D::get_navigation_layers() const { return navigation_layers; }

void NavigationRegion2D::set_navigation_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Navigation layer number must be between 1 and 32 inclusive.");

	uint32_t _navigation_layers = get_navigation_layers();

	if (p_value) {
		_navigation_layers |= 1 << (p_layer_number - 1);
	}
	else {
		_navigation_layers &= ~(1 << (p_layer_number - 1));
	}

	set_navigation_layers(_navigation_layers);
}

bool NavigationRegion2D::get_navigation_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Navigation layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Navigation layer number must be between 1 and 32 inclusive.");

	return get_navigation_layers() & (1 << (p_layer_number - 1));
}

void NavigationRegion2D::set_enter_cost(real_t p_enter_cost)
{
	ERR_FAIL_COND_MSG(p_enter_cost < 0.0, "The enter_cost must be positive.");
	if (Math::is_equal_approx(enter_cost, p_enter_cost)) {
		return;
	}

	enter_cost = p_enter_cost;

	NavigationServer2D::region_set_enter_cost(region, enter_cost);
}

real_t NavigationRegion2D::get_enter_cost() const { return enter_cost; }

void NavigationRegion2D::set_travel_cost(real_t p_travel_cost)
{
	ERR_FAIL_COND_MSG(p_travel_cost < 0.0, "The travel_cost must be positive.");
	if (Math::is_equal_approx(travel_cost, p_travel_cost)) {
		return;
	}

	travel_cost = p_travel_cost;

	NavigationServer2D::region_set_travel_cost(region, travel_cost);
}

real_t NavigationRegion2D::get_travel_cost() const { return travel_cost; }

RID NavigationRegion2D::get_region_rid() const { return get_rid(); }

#ifdef DEBUG_ENABLED
Rect2 NavigationRegion2D::_edit_get_rect() const
{
	return navigation_polygon.is_valid() ? navigation_polygon->_edit_get_rect() : Rect2();
}

bool NavigationRegion2D::_edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const
{
	return navigation_polygon.is_valid()
			   ? navigation_polygon->_edit_is_selected_on_click(p_point, p_tolerance)
			   : false;
}
#endif // DEBUG_ENABLED

void NavigationRegion2D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_region_enter_navigation_map();
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		_region_update_transform();
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
#ifdef DEBUG_ENABLED
		_set_debug_visible(is_visible_in_tree());
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_EXIT_TREE: {
		_region_exit_navigation_map();
#ifdef DEBUG_ENABLED
		_set_debug_visible(false);
#endif // DEBUG_ENABLED
	} break;

	case NOTIFICATION_DRAW: {
#ifdef DEBUG_ENABLED
		if (is_inside_tree() &&
			(Engine::is_editor_hint() ||
				(NavigationServer2D::get_debug_enabled() &&
					NavigationServer2D::get_debug_navigation_enabled())) &&
			navigation_polygon.is_valid()) {
			_update_debug_mesh();
			_update_debug_edge_connections_mesh();
			_update_debug_baking_rect();
		}
#endif // DEBUG_ENABLED
	} break;
	}
}

Ref<NavigationPolygon> NavigationRegion2D::get_navigation_polygon() const
{
	return navigation_polygon;
}

void NavigationRegion2D::set_navigation_map(RID p_navigation_map)
{
	if (map_override == p_navigation_map) {
		return;
	}

	map_override = p_navigation_map;

	NavigationServer2D::region_set_map(region, map_override);
}

RID NavigationRegion2D::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_2d()->get_navigation_map();
	}
	return RID();
}

PackedStringArray NavigationRegion2D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node2D::get_configuration_warnings();

	if (is_visible_in_tree() && is_inside_tree()) {
		if (navigation_polygon.is_null()) {
			warnings.push_back(RTR("A NavigationPolygon resource must be set or created for this "
								   "node to work. Please set a property or draw a polygon."));
		}
	}

	return warnings;
}

void NavigationRegion2D::_region_exit_navigation_map()
{
	NavigationServer2D::region_set_map(region, RID());
}

#ifdef DEBUG_ENABLED
void NavigationRegion2D::_update_debug_edge_connections_mesh()
{
	bool enable_edge_connections =
		use_edge_connections && NavigationServer2D::get_debug_navigation_enable_edge_connections() &&
		NavigationServer2D::map_get_use_edge_connections(get_world_2d()->get_navigation_map());

	if (enable_edge_connections) {
		Color debug_edge_connection_color = NavigationServer2D::get_debug_navigation_edge_connection_color();
		// Draw the region edge connections.
		Transform2D xform = get_global_transform();
		real_t radius =
			NavigationServer2D::map_get_edge_connection_margin(get_world_2d()->get_navigation_map()) / 2.0;
		for (int i = 0; i < NavigationServer2D::region_get_connections_count(region); i++) {
			// Two main points
			Vector2 a = NavigationServer2D::region_get_connection_pathway_start(region, i);
			a = xform.affine_inverse().xform(a);
			Vector2 b = NavigationServer2D::region_get_connection_pathway_end(region, i);
			b = xform.affine_inverse().xform(b);
			draw_line(a, b, debug_edge_connection_color);

			// Draw a circle to illustrate the margins.
			real_t angle = a.angle_to_point(b);
			draw_arc(a, radius, angle + Math::PI / 2.0, angle - Math::PI / 2.0 + Math::TAU, 10,
				debug_edge_connection_color);
			draw_arc(b, radius, angle - Math::PI / 2.0, angle + Math::PI / 2.0, 10,
				debug_edge_connection_color);
		}
	}
}
#endif // DEBUG_ENABLED

#ifdef DEBUG_ENABLED
void NavigationRegion2D::_update_debug_baking_rect()
{
	Rect2 baking_rect = get_navigation_polygon()->get_baking_rect();
	if (baking_rect.has_area()) {
		Vector2 baking_rect_offset = get_navigation_polygon()->get_baking_rect_offset();
		Rect2 debug_baking_rect = Rect2(baking_rect.position.x + baking_rect_offset.x,
			baking_rect.position.y + baking_rect_offset.y, baking_rect.size.x, baking_rect.size.y);
		Color debug_baking_rect_color = Color(0.8, 0.5, 0.7, 0.1);
		draw_rect(debug_baking_rect, debug_baking_rect_color);
	}
}
#endif // DEBUG_ENABLED

#ifdef DEBUG_ENABLED
void NavigationRegion2D::_set_debug_visible(bool p_visible)
{
	ERR_FAIL_NULL(Renderer::data);
	if (debug_instance_rid.is_valid()) {
		Renderer::canvas_item_set_visible(debug_instance_rid, p_visible);
	}
}
#endif // DEBUG_ENABLED

void NavigationRegion2D::_update_bounds()
{
	if (navigation_polygon.is_null()) {
		bounds = Rect2();
		return;
	}

	const Vector<Vector2>& vertices = navigation_polygon->get_vertices();
	if (vertices.is_empty()) {
		bounds = Rect2();
		return;
	}

	const Transform2D gt = is_inside_tree() ? get_global_transform() : get_transform();

	Rect2 new_bounds;
	new_bounds.position = gt.xform(vertices[0]);

	for (const Vector2& vertex : vertices) {
		new_bounds.expand_to(gt.xform(vertex));
	}
	bounds = new_bounds;
}

#ifdef DEBUG_ENABLED
void NavigationRegion2D::_update_debug_mesh() {}
#endif // DEBUG_ENABLED

void NavigationRegion2D::set_navigation_polygon(Ref<NavigationPolygon> const&) {}

void NavigationRegion2D::_region_update_transform() {}

void NavigationRegion2D::_region_enter_navigation_map() {}

NavigationRegion2D::NavigationRegion2D()
{
	set_notify_transform(true);
}

NavigationRegion2D::~NavigationRegion2D()
{
	if (NavigationServer2D::is_initialized() && region.is_valid()) {
		NavigationServer2D::free_rid(region);
		region = RID();
	}
#ifdef DEBUG_ENABLED
	if (Renderer::data) {
		if (debug_instance_rid.is_valid()) {
			Renderer::free_rid(debug_instance_rid);
			debug_instance_rid = RID();
		}
		if (debug_mesh_rid.is_valid()) {
			Renderer::free_rid(debug_mesh_rid);
			debug_mesh_rid = RID();
		}
	}
#endif // DEBUG_ENABLED
}

#include <thirdparty/misc/polypartition.h>
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// NavigationPolygon
// ---------------------------------------------------------------------------

NavigationPolygon::NavigationPolygon() :
		cell_size(NavigationDefaults2D::NAV_MESH_CELL_SIZE) {
}

#ifdef DEBUG_ENABLED
Rect2 NavigationPolygon::_edit_get_rect() const
{
	RWLockRead read_lock(rwlock);
	if (rect_cache_dirty) {
		item_rect = Rect2();
		bool first = true;

		for (int i = 0; i < outlines.size(); i++) {
			const Vector<Vector2>& outline = outlines[i];
			const int outline_size = outline.size();
			if (outline_size < 3) {
				continue;
			}
			const Vector2* p = outline.ptr();
			for (int j = 0; j < outline_size; j++) {
				if (first) {
					item_rect = Rect2(p[j], Vector2(0, 0));
					first = false;
				}
				else {
					item_rect.expand_to(p[j]);
				}
			}
		}

		rect_cache_dirty = false;
	}
	return item_rect;
}

#endif // DEBUG_ENABLED

void NavigationPolygon::set_vertices(const Vector<Vector2>& p_vertices)
{
	RWLockWrite write_lock(rwlock);
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
	vertices = p_vertices;
	rect_cache_dirty = true;
}

const Vector<Vector2>& NavigationPolygon::get_vertices() const
{
	RWLockRead read_lock(rwlock);
	return vertices;
}

void NavigationPolygon::add_polygon(const Vector<int>& p_polygon)
{
	RWLockWrite write_lock(rwlock);
	polygons.push_back(p_polygon);
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

void NavigationPolygon::add_outline_at_index(const Vector<Vector2>& p_outline, int p_index)
{
	RWLockWrite write_lock(rwlock);
	outlines.insert(p_index, p_outline);
	rect_cache_dirty = true;
}

int NavigationPolygon::get_polygon_count() const
{
	RWLockRead read_lock(rwlock);
	return polygons.size();
}

Vector<int> NavigationPolygon::get_polygon(int p_idx)
{
	RWLockRead read_lock(rwlock);
	ERR_FAIL_INDEX_V(p_idx, polygons.size(), Vector<int>());
	return polygons[p_idx];
}

void NavigationPolygon::clear_polygons()
{
	RWLockWrite write_lock(rwlock);
	polygons.clear();
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

void NavigationPolygon::clear()
{
	RWLockWrite write_lock(rwlock);
	polygons.clear();
	vertices.clear();
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

void NavigationPolygon::set_data(
	const Vector<Vector2>& p_vertices, const Vector<Vector<int>>& p_polygons)
{
	RWLockWrite write_lock(rwlock);
	vertices = p_vertices;
	polygons = p_polygons;
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

void NavigationPolygon::set_data(const Vector<Vector2>& p_vertices,
	const Vector<Vector<int>>& p_polygons, const Vector<Vector<Vector2>>& p_outlines)
{
	RWLockWrite write_lock(rwlock);
	vertices = p_vertices;
	polygons = p_polygons;
	outlines = p_outlines;
	rect_cache_dirty = true;
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

void NavigationPolygon::get_data(Vector<Vector2>& r_vertices, Vector<Vector<int>>& r_polygons)
{
	RWLockRead read_lock(rwlock);
	r_vertices = vertices;
	r_polygons = polygons;
}

void NavigationPolygon::get_data(Vector<Vector2>& r_vertices, Vector<Vector<int>>& r_polygons,
	Vector<Vector<Vector2>>& r_outlines)
{
	RWLockRead read_lock(rwlock);
	r_vertices = vertices;
	r_polygons = polygons;
	r_outlines = outlines;
}

Ref<NavigationMesh> NavigationPolygon::get_navigation_mesh()
{
	MutexLock lock(navigation_mesh_generation);

	if (navigation_mesh.is_null()) {
		navigation_mesh.instantiate();
		Vector<Vector3> verts;
		Vector<Vector<int>> polys;
		{
			verts.resize(get_vertices().size());
			Vector3* w = verts.ptrw();

			const Vector2* r = get_vertices().ptr();

			for (int i(0); i < get_vertices().size(); i++) {
				w[i] = Vector3(r[i].x, 0.0, r[i].y);
			}
		}

		for (int i(0); i < get_polygon_count(); i++) {
			polys.push_back(get_polygon(i));
		}

		navigation_mesh->set_data(verts, polys);
		navigation_mesh->set_cell_size(
			cell_size); // Needed to not fail the cell size check on the server
	}

	return navigation_mesh;
}

void NavigationPolygon::set_outlines(const Vector<Vector<Vector2>>& p_outlines)
{
	RWLockWrite write_lock(rwlock);
	outlines = p_outlines;
	rect_cache_dirty = true;
}

Vector<Vector<Vector2>> NavigationPolygon::get_outlines() const
{
	RWLockRead read_lock(rwlock);
	return outlines;
}

void NavigationPolygon::set_polygons(const Vector<Vector<int>>& p_polygons)
{
	RWLockWrite write_lock(rwlock);
	polygons = p_polygons;
	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
}

Vector<Vector<int>> NavigationPolygon::get_polygons() const
{
	RWLockRead read_lock(rwlock);
	return polygons;
}

void NavigationPolygon::add_outline(const Vector<Vector2>& p_outline)
{
	RWLockWrite write_lock(rwlock);
	outlines.push_back(p_outline);
	rect_cache_dirty = true;
}

int NavigationPolygon::get_outline_count() const
{
	RWLockRead read_lock(rwlock);
	return outlines.size();
}

void NavigationPolygon::set_outline(int p_idx, const Vector<Vector2>& p_outline)
{
	RWLockWrite write_lock(rwlock);
	ERR_FAIL_INDEX(p_idx, outlines.size());
	outlines.write[p_idx] = p_outline;
	rect_cache_dirty = true;
}

void NavigationPolygon::remove_outline(int p_idx)
{
	RWLockWrite write_lock(rwlock);
	ERR_FAIL_INDEX(p_idx, outlines.size());
	outlines.remove_at(p_idx);
	rect_cache_dirty = true;
}

Vector<Vector2> NavigationPolygon::get_outline(int p_idx) const
{
	RWLockRead read_lock(rwlock);
	ERR_FAIL_INDEX_V(p_idx, outlines.size(), Vector<Vector2>());
	return outlines[p_idx];
}

void NavigationPolygon::clear_outlines()
{
	RWLockWrite write_lock(rwlock);
	outlines.clear();
	rect_cache_dirty = true;
}

#ifndef DISABLE_DEPRECATED
void NavigationPolygon::make_polygons_from_outlines()
{
	RWLockWrite write_lock(rwlock);
	WARN_PRINT("Function make_polygons_from_outlines() is deprecated."
			   "\nUse NavigationServer2D.parse_source_geometry_data() and "
			   "NavigationServer2D.bake_from_source_geometry_data() instead.");

	{
		MutexLock lock(navigation_mesh_generation);
		navigation_mesh.unref();
	}
	List<TPPLPoly> in_poly, out_poly;

	Vector2 outside_point(-1e10, -1e10);

	for (int i = 0; i < outlines.size(); i++) {
		Vector<Vector2> ol = outlines[i];
		int olsize = ol.size();
		if (olsize < 3) {
			continue;
		}
		const Vector2* r = ol.ptr();
		for (int j = 0; j < olsize; j++) {
			outside_point = outside_point.max(r[j]);
		}
	}

	outside_point += Vector2(0.7239784, 0.819238); // avoid precision issues

	for (int i = 0; i < outlines.size(); i++) {
		Vector<Vector2> ol = outlines[i];
		int olsize = ol.size();
		if (olsize < 3) {
			continue;
		}
		const Vector2* r = ol.ptr();

		int interscount = 0;
		// test if this is an outer outline
		for (int k = 0; k < outlines.size(); k++) {
			if (i == k) {
				continue; // no self intersect
			}

			Vector<Vector2> ol2 = outlines[k];
			int olsize2 = ol2.size();
			if (olsize2 < 3) {
				continue;
			}
			const Vector2* r2 = ol2.ptr();

			for (int l = 0; l < olsize2; l++) {
				if (Geometry2D::segment_intersects_segment(
						r[0], outside_point, r2[l], r2[(l + 1) % olsize2], nullptr)) {
					interscount++;
				}
			}
		}

		bool outer = (interscount % 2) == 0;

		TPPLPoly tp;
		tp.Init(olsize);
		for (int j = 0; j < olsize; j++) {
			tp[j] = r[j];
		}

		if (outer) {
			tp.SetOrientation(TPPL_ORIENTATION_CCW);
		}
		else {
			tp.SetOrientation(TPPL_ORIENTATION_CW);
			tp.SetHole(true);
		}

		in_poly.push_back(tp);
	}

	TPPLPartition tpart;
	if (tpart.ConvexPartition_HM(&in_poly, &out_poly) == 0) { // failed!
		ERR_PRINT("NavigationPolygon: Convex partition failed! Failed to convert outlines to a "
				  "valid NavigationPolygon."
				  "\nNavigationPolygon outlines can not overlap vertices or edges inside same "
				  "outline or with other outlines or have any intersections."
				  "\nAdd the outmost and largest outline first. To add holes inside this outline "
				  "add the smaller outlines with same winding order.");
		return;
	}

	polygons.clear();
	vertices.clear();

	HashMap<Vector2, int> points;
	for (const TPPLPoly& tp : out_poly) {
		Vector<int> p;

		for (int64_t i = 0; i < tp.GetNumPoints(); i++) {
			HashMap<Vector2, int>::Iterator E = points.find(tp[i]);
			if (!E) {
				E = points.insert(tp[i], vertices.size());
				vertices.push_back(tp[i]);
			}
			p.push_back(E->value);
		}

		polygons.push_back(p);
	}

	emit_changed();
}
#endif // DISABLE_DEPRECATED

void NavigationPolygon::set_cell_size(real_t p_cell_size)
{
	cell_size = p_cell_size;
	get_navigation_mesh()->set_cell_size(cell_size);
}

real_t NavigationPolygon::get_cell_size() const { return cell_size; }

void NavigationPolygon::set_border_size(real_t p_value)
{
	ERR_FAIL_COND(p_value < 0.0);
	border_size = p_value;
}

real_t NavigationPolygon::get_border_size() const { return border_size; }

void NavigationPolygon::set_sample_partition_type(SamplePartitionType p_value)
{
	ERR_FAIL_INDEX(p_value, SAMPLE_PARTITION_MAX);
	partition_type = p_value;
}

NavigationPolygon::SamplePartitionType NavigationPolygon::get_sample_partition_type() const
{
	return partition_type;
}

NavigationPolygon::ParsedGeometryType NavigationPolygon::get_parsed_geometry_type() const
{
	return parsed_geometry_type;
}

void NavigationPolygon::set_parsed_collision_mask(uint32_t p_mask)
{
	parsed_collision_mask = p_mask;
}

uint32_t NavigationPolygon::get_parsed_collision_mask() const { return parsed_collision_mask; }

void NavigationPolygon::set_parsed_collision_mask_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = get_parsed_collision_mask();
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	}
	else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_parsed_collision_mask(mask);
}

bool NavigationPolygon::get_parsed_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_parsed_collision_mask() & (1 << (p_layer_number - 1));
}

NavigationPolygon::SourceGeometryMode NavigationPolygon::get_source_geometry_mode() const
{
	return source_geometry_mode;
}

void NavigationPolygon::set_source_geometry_group_name(const String& p_group_name)
{
	source_geometry_group_name = p_group_name;
}

String NavigationPolygon::get_source_geometry_group_name() const
{
	return source_geometry_group_name;
}

void NavigationPolygon::set_agent_radius(real_t p_value)
{
	ERR_FAIL_COND(p_value < 0);
	agent_radius = p_value;
}

real_t NavigationPolygon::get_agent_radius() const { return agent_radius; }

void NavigationPolygon::set_baking_rect(const Rect2& p_rect)
{
	baking_rect = p_rect;
	emit_changed();
}

Rect2 NavigationPolygon::get_baking_rect() const { return baking_rect; }

void NavigationPolygon::set_baking_rect_offset(const Vector2& p_rect_offset)
{
	baking_rect_offset = p_rect_offset;
	emit_changed();
}

Vector2 NavigationPolygon::get_baking_rect_offset() const { return baking_rect_offset; }

bool NavigationPolygon::_edit_is_selected_on_click(Vector2 const&, double) const { return false; }

// ---------------------------------------------------------------------------
// NavigationMeshSourceGeometryData2D
// ---------------------------------------------------------------------------

#include "servers/display/display_server.hh"

void NavigationMeshSourceGeometryData2D::clear()
{
	RWLockWrite write_lock(geometry_rwlock);
	traversable_outlines.clear();
	obstruction_outlines.clear();
	_projected_obstructions.clear();
	bounds_dirty = true;
}

bool NavigationMeshSourceGeometryData2D::has_data()
{
	RWLockRead read_lock(geometry_rwlock);
	return traversable_outlines.size();
}

void NavigationMeshSourceGeometryData2D::clear_projected_obstructions()
{
	RWLockWrite write_lock(geometry_rwlock);
	_projected_obstructions.clear();
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData2D::_set_traversable_outlines(
	const Vector<Vector<Vector2>>& p_traversable_outlines)
{
	RWLockWrite write_lock(geometry_rwlock);
	traversable_outlines = p_traversable_outlines;
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData2D::_set_obstruction_outlines(
	const Vector<Vector<Vector2>>& p_obstruction_outlines)
{
	RWLockWrite write_lock(geometry_rwlock);
	obstruction_outlines = p_obstruction_outlines;
	bounds_dirty = true;
}

const Vector<Vector<Vector2>>& NavigationMeshSourceGeometryData2D::_get_traversable_outlines() const
{
	RWLockRead read_lock(geometry_rwlock);
	return traversable_outlines;
}

const Vector<Vector<Vector2>>& NavigationMeshSourceGeometryData2D::_get_obstruction_outlines() const
{
	RWLockRead read_lock(geometry_rwlock);
	return obstruction_outlines;
}

void NavigationMeshSourceGeometryData2D::_add_traversable_outline(
	const Vector<Vector2>& p_shape_outline)
{
	if (p_shape_outline.size() > 1) {
		RWLockWrite write_lock(geometry_rwlock);
		traversable_outlines.push_back(p_shape_outline);
		bounds_dirty = true;
	}
}

void NavigationMeshSourceGeometryData2D::_add_obstruction_outline(
	const Vector<Vector2>& p_shape_outline)
{
	if (p_shape_outline.size() > 1) {
		RWLockWrite write_lock(geometry_rwlock);
		obstruction_outlines.push_back(p_shape_outline);
		bounds_dirty = true;
	}
}

void NavigationMeshSourceGeometryData2D::add_traversable_outline(
	const PackedVector2Array& p_shape_outline)
{
	if (p_shape_outline.size() > 1) {
		RWLockWrite write_lock(geometry_rwlock);
		Vector<Vector2> traversable_outline;
		traversable_outline.resize(p_shape_outline.size());
		for (int i = 0; i < p_shape_outline.size(); i++) {
			traversable_outline.write[i] = p_shape_outline[i];
		}
		traversable_outlines.push_back(traversable_outline);
		bounds_dirty = true;
	}
}

void NavigationMeshSourceGeometryData2D::add_obstruction_outline(
	const PackedVector2Array& p_shape_outline)
{
	if (p_shape_outline.size() > 1) {
		RWLockWrite write_lock(geometry_rwlock);
		Vector<Vector2> obstruction_outline;
		obstruction_outline.resize(p_shape_outline.size());
		for (int i = 0; i < p_shape_outline.size(); i++) {
			obstruction_outline.write[i] = p_shape_outline[i];
		}
		obstruction_outlines.push_back(obstruction_outline);
		bounds_dirty = true;
	}
}

void NavigationMeshSourceGeometryData2D::merge(
	const Ref<NavigationMeshSourceGeometryData2D>& p_other_geometry)
{
	ERR_FAIL_COND(p_other_geometry.is_null());

	Vector<Vector<Vector2>> other_traversable_outlines;
	Vector<Vector<Vector2>> other_obstruction_outlines;
	Vector<ProjectedObstruction> other_projected_obstructions;

	p_other_geometry->get_data(
		other_traversable_outlines, other_obstruction_outlines, other_projected_obstructions);

	RWLockWrite write_lock(geometry_rwlock);
	traversable_outlines.append_array(other_traversable_outlines);
	obstruction_outlines.append_array(other_obstruction_outlines);
	_projected_obstructions.append_array(other_projected_obstructions);
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData2D::add_projected_obstruction(
	const Vector<Vector2>& p_vertices, bool p_carve)
{
	ERR_FAIL_COND(p_vertices.size() < 2);

	ProjectedObstruction projected_obstruction;
	projected_obstruction.first.first.resize(p_vertices.size() * 2);
	projected_obstruction.first.second = p_carve;

	float* obstruction_vertices_ptrw = projected_obstruction.first.first.ptrw();

	int vertex_index = 0;
	for (const Vector2& vertex : p_vertices) {
		obstruction_vertices_ptrw[vertex_index++] = vertex.x;
		obstruction_vertices_ptrw[vertex_index++] = vertex.y;
	}

	RWLockWrite write_lock(geometry_rwlock);
	_projected_obstructions.push_back(projected_obstruction);
	bounds_dirty = true;
}

Vector<NavigationMeshSourceGeometryData2D::ProjectedObstruction>
NavigationMeshSourceGeometryData2D::_get_projected_obstructions() const
{
	RWLockRead read_lock(geometry_rwlock);
	return _projected_obstructions;
}

void NavigationMeshSourceGeometryData2D::set_data(
	const Vector<Vector<Vector2>>& p_traversable_outlines,
	const Vector<Vector<Vector2>>& p_obstruction_outlines,
	Vector<ProjectedObstruction>& p_projected_obstructions)
{
	RWLockWrite write_lock(geometry_rwlock);
	traversable_outlines = p_traversable_outlines;
	obstruction_outlines = p_obstruction_outlines;
	_projected_obstructions = p_projected_obstructions;
	bounds_dirty = true;
}

void NavigationMeshSourceGeometryData2D::get_data(Vector<Vector<Vector2>>& r_traversable_outlines,
	Vector<Vector<Vector2>>& r_obstruction_outlines,
	Vector<ProjectedObstruction>& r_projected_obstructions)
{
	RWLockRead read_lock(geometry_rwlock);
	r_traversable_outlines = traversable_outlines;
	r_obstruction_outlines = obstruction_outlines;
	r_projected_obstructions = _projected_obstructions;
}

Rect2 NavigationMeshSourceGeometryData2D::get_bounds()
{
	geometry_rwlock.read_lock();

	if (bounds_dirty) {
		geometry_rwlock.read_unlock();
		RWLockWrite write_lock(geometry_rwlock);

		bounds_dirty = false;
		bounds = Rect2();
		bool first_vertex = true;

		for (const Vector<Vector2>& traversable_outline : traversable_outlines) {
			for (const Vector2& traversable_point : traversable_outline) {
				if (first_vertex) {
					first_vertex = false;
					bounds.position = traversable_point;
				}
				else {
					bounds.expand_to(traversable_point);
				}
			}
		}

		for (const Vector<Vector2>& obstruction_outline : obstruction_outlines) {
			for (const Vector2& obstruction_point : obstruction_outline) {
				if (first_vertex) {
					first_vertex = false;
					bounds.position = obstruction_point;
				}
				else {
					bounds.expand_to(obstruction_point);
				}
			}
		}

		for (const ProjectedObstruction& projected_obstruction : _projected_obstructions) {
			for (int i = 0; i < projected_obstruction.first.first.size() / 2; i++) {
				const Vector2 vertex = Vector2(projected_obstruction.first.first[i * 2],
					projected_obstruction.first.first[i * 2 + 1]);
				if (first_vertex) {
					first_vertex = false;
					bounds.position = vertex;
				}
				else {
					bounds.expand_to(vertex);
				}
			}
		}
	}
	else {
		geometry_rwlock.read_unlock();
	}

	RWLockRead read_lock(geometry_rwlock);
	return bounds;
}

// ---------------------------------------------------------------------------
// PolygonPathFinder
// ---------------------------------------------------------------------------

#include "servers/display/display_server.hh"

class PolygonPathFinder : public Resource {

	using Point = Pair<Pair<Vector2, HashSet<int>>, Pair<Pair<float, float>, int>>;

	union Edge {
		int32_t points[2];
		uint64_t key = 0;

		_FORCE_INLINE_ bool operator==(const Edge &p_edge) const {
			return key == p_edge.key;
		}
		_FORCE_INLINE_ static uint32_t hash(const Edge &p_edge) {
			return hash_one_uint64(p_edge.key);
		}

		Edge(int a = 0, int b = 0) {
			if (a > b) {
				SWAP(a, b);
			}
			points[0] = a;
			points[1] = b;
		}
	};

	Vector2 outside_point;
	Rect2 bounds;

	Vector<Point> points;
	HashSet<Edge, Edge> edges;

	bool _is_point_inside(const Vector2 &p_point) const;

public:
	void setup(const Vector<Vector2> &p_points, const Vector<int> &p_connections);
	Vector<Vector2> find_path(const Vector2 &p_from, const Vector2 &p_to);

	void set_point_penalty(int p_point, float p_penalty);
	float get_point_penalty(int p_point) const;

	bool is_point_inside(const Vector2 &p_point) const;
	Vector2 get_closest_point(const Vector2 &p_point) const;
	Vector<Vector2> get_intersections(const Vector2 &p_from, const Vector2 &p_to) const;
	Rect2 get_bounds() const;

	PolygonPathFinder();
};

bool PolygonPathFinder::_is_point_inside(const Vector2& p_point) const
{
	int crosses = 0;

	for (const Edge& E : edges) {
		const Edge& e = E;

		Vector2 a = points[e.points[0]].first.first;
		Vector2 b = points[e.points[1]].first.first;

		if (Geometry2D::segment_intersects_segment(a, b, p_point, outside_point, nullptr)) {
			crosses++;
		}
	}

	return crosses & 1;
}

void PolygonPathFinder::setup(const Vector<Vector2>& p_points, const Vector<int>& p_connections)
{
	ERR_FAIL_COND(p_connections.size() & 1);

	points.clear();
	edges.clear();

	// insert points

	int point_count = p_points.size();
	points.resize(point_count + 2);
	bounds = Rect2();

	for (int i = 0; i < p_points.size(); i++) {
		points.write[i].first.first = p_points[i];
		points.write[i].second.first.second = 0;

		outside_point = i == 0 ? p_points[0] : p_points[i].max(outside_point);

		if (i == 0) {
			bounds.position = points[i].first.first;
		}
		else {
			bounds.expand_to(points[i].first.first);
		}
	}

	outside_point.x += 20.451 + Math::randf() * 10.2039;
	outside_point.y += 21.193 + Math::randf() * 12.5412;

	// insert edges (which are also connections)

	for (int i = 0; i < p_connections.size(); i += 2) {
		Edge e(p_connections[i], p_connections[i + 1]);
		ERR_FAIL_INDEX(e.points[0], point_count);
		ERR_FAIL_INDEX(e.points[1], point_count);
		points.write[p_connections[i]].first.second.insert(p_connections[i + 1]);
		points.write[p_connections[i + 1]].first.second.insert(p_connections[i]);
		edges.insert(e);
	}

	// fill the remaining connections based on visibility

	for (int i = 0; i < point_count; i++) {
		for (int j = i + 1; j < point_count; j++) {
			if (edges.has(Edge(i, j))) {
				continue; // if in edge ignore
			}

			Vector2 from = points[i].first.first;
			Vector2 to = points[j].first.first;

			if (!_is_point_inside(
					from * 0.5 + to * 0.5)) { // connection between points in inside space
				continue;
			}

			bool valid = true;

			for (const Edge& E : edges) {
				const Edge& e = E;
				if (e.points[0] == i || e.points[1] == i || e.points[0] == j || e.points[1] == j) {
					continue;
				}

				Vector2 a = points[e.points[0]].first.first;
				Vector2 b = points[e.points[1]].first.first;

				if (Geometry2D::segment_intersects_segment(a, b, from, to, nullptr)) {
					valid = false;
					break;
				}
			}

			if (valid) {
				points.write[i].first.second.insert(j);
				points.write[j].first.second.insert(i);
			}
		}
	}
}

Vector<Vector2> PolygonPathFinder::find_path(const Vector2& p_from, const Vector2& p_to)
{
	Vector<Vector2> path;

	Vector2 from = p_from;
	Vector2 to = p_to;
	Edge ignore_from_edge(-1, -1);
	Edge ignore_to_edge(-1, -1);

	if (!_is_point_inside(from)) {
		float closest_dist = 1e20f;
		Vector2 closest_point;

		for (const Edge& E : edges) {
			const Edge& e = E;
			const Vector2 segment_a = points[e.points[0]].first.first;
			const Vector2 segment_b = points[e.points[1]].first.first;
			Vector2 closest = Geometry2D::get_closest_point_to_segment(from, segment_a, segment_b);
			float d = from.distance_squared_to(closest);

			if (d < closest_dist) {
				ignore_from_edge = E;
				closest_dist = d;
				closest_point = closest;
			}
		}

		from = closest_point;
	};

	if (!_is_point_inside(to)) {
		float closest_dist = 1e20f;
		Vector2 closest_point;

		for (const Edge& E : edges) {
			const Edge& e = E;
			const Vector2 segment_a = points[e.points[0]].first.first;
			const Vector2 segment_b = points[e.points[1]].first.first;
			Vector2 closest = Geometry2D::get_closest_point_to_segment(to, segment_a, segment_b);
			float d = to.distance_squared_to(closest);

			if (d < closest_dist) {
				ignore_to_edge = E;
				closest_dist = d;
				closest_point = closest;
			}
		}

		to = closest_point;
	};

	// test direct connection
	{
		bool can_see_eachother = true;

		for (const Edge& E : edges) {
			const Edge& e = E;
			if (e.points[0] == ignore_from_edge.points[0] &&
				e.points[1] == ignore_from_edge.points[1]) {
				continue;
			}
			if (e.points[0] == ignore_to_edge.points[0] &&
				e.points[1] == ignore_to_edge.points[1]) {
				continue;
			}

			Vector2 a = points[e.points[0]].first.first;
			Vector2 b = points[e.points[1]].first.first;

			if (Geometry2D::segment_intersects_segment(a, b, from, to, nullptr)) {
				can_see_eachother = false;
				break;
			}
		}

		if (can_see_eachother) {
			path.push_back(from);
			path.push_back(to);
			return path;
		}
	}

	// add to graph

	int aidx = points.size() - 2;
	int bidx = points.size() - 1;
	points.write[aidx].first.first = from;
	points.write[bidx].first.first = to;
	points.write[aidx].second.first.first = 0;
	points.write[bidx].second.first.first = 0;
	points.write[aidx].second.second = -1;
	points.write[bidx].second.second = -1;
	points.write[aidx].second.first.second = 0;
	points.write[bidx].second.first.second = 0;

	for (int i = 0; i < points.size() - 2; i++) {
		bool valid_a = true;
		bool valid_b = true;
		points.write[i].second.second = -1;
		points.write[i].second.first.first = 0;

		if (!_is_point_inside(from * 0.5 + points[i].first.first * 0.5)) {
			valid_a = false;
		}

		if (!_is_point_inside(to * 0.5 + points[i].first.first * 0.5)) {
			valid_b = false;
		}

		for (const Edge& E : edges) {
			const Edge& e = E;

			if (e.points[0] == i || e.points[1] == i) {
				continue;
			}

			Vector2 a = points[e.points[0]].first.first;
			Vector2 b = points[e.points[1]].first.first;

			if (valid_a) {
				if (e.points[0] != ignore_from_edge.points[1] &&
					e.points[1] != ignore_from_edge.points[1] &&
					e.points[0] != ignore_from_edge.points[0] &&
					e.points[1] != ignore_from_edge.points[0]) {
					if (Geometry2D::segment_intersects_segment(
							a, b, from, points[i].first.first, nullptr)) {
						valid_a = false;
					}
				}
			}

			if (valid_b) {
				if (e.points[0] != ignore_to_edge.points[1] &&
					e.points[1] != ignore_to_edge.points[1] &&
					e.points[0] != ignore_to_edge.points[0] &&
					e.points[1] != ignore_to_edge.points[0]) {
					if (Geometry2D::segment_intersects_segment(a, b, to, points[i].first.first, nullptr)) {
						valid_b = false;
					}
				}
			}

			if (!valid_a && !valid_b) {
				break;
			}
		}

		if (valid_a) {
			points.write[i].first.second.insert(aidx);
			points.write[aidx].first.second.insert(i);
		}

		if (valid_b) {
			points.write[i].first.second.insert(bidx);
			points.write[bidx].first.second.insert(i);
		}
	}
	// solve graph

	HashSet<int> open_list;

	points.write[aidx].second.first.first = 0;
	points.write[aidx].second.second = aidx;
	for (const int& E : points[aidx].first.second) {
		open_list.insert(E);
		points.write[E].second.first.first = from.distance_to(points[E].first.first);
		points.write[E].second.second = aidx;
	}

	bool found_route = false;

	while (true) {
		if (open_list.is_empty()) {
			print_verbose("Open list empty.");
			break;
		}
		// check open list

		int least_cost_point = -1;
		float least_cost = 1e30;

		// this could be faster (cache previous results)
		for (const int& E : open_list) {
			const Point& p = points[E];
			float cost = p.second.first.first;
			cost += p.first.first.distance_to(to);
			cost += p.second.first.second;

			if (cost < least_cost) {
				least_cost_point = E;
				least_cost = cost;
			}
		}

		const Point& np = points[least_cost_point];
		// open the neighbors for search

		for (const int& E : np.first.second) {
			Point& p = points.write[E];
			float distance = np.first.first.distance_to(p.first.first) + np.second.first.first;

			if (p.second.second != -1) {
				// oh this was visited already, can we win the cost?

				if (p.second.first.first > distance) {
					p.second.second = least_cost_point; // reassign previous
					p.second.first.first = distance;
				}
			}
			else {
				// add to open neighbors

				p.second.second = least_cost_point;
				p.second.first.first = distance;
				open_list.insert(E);

				if (E == bidx) {
					// oh my reached end! stop algorithm
					found_route = true;
					break;
				}
			}
		}

		if (found_route) {
			break;
		}

		open_list.erase(least_cost_point);
	}

	if (found_route) {
		int at = bidx;
		path.push_back(points[at].first.first);
		do {
			at = points[at].second.second;
			path.push_back(points[at].first.first);
		} while (at != aidx);

		path.reverse();
	}

	for (int i = 0; i < points.size() - 2; i++) {
		points.write[i].first.second.erase(aidx);
		points.write[i].first.second.erase(bidx);
		points.write[i].second.second = -1;
		points.write[i].second.first.first = 0;
	}

	points.write[aidx].first.second.clear();
	points.write[aidx].second.second = -1;
	points.write[aidx].second.first.first = 0;
	points.write[bidx].first.second.clear();
	points.write[bidx].second.second = -1;
	points.write[bidx].second.first.first = 0;

	return path;
}

bool PolygonPathFinder::is_point_inside(const Vector2& p_point) const
{
	return _is_point_inside(p_point);
}

Vector2 PolygonPathFinder::get_closest_point(const Vector2& p_point) const
{
	float closest_dist = 1e20f;
	Vector2 closest_point;

	for (const Edge& E : edges) {
		const Edge& e = E;
		const Vector2 segment_a = points[e.points[0]].first.first;
		const Vector2 segment_b = points[e.points[1]].first.first;
		Vector2 closest = Geometry2D::get_closest_point_to_segment(p_point, segment_a, segment_b);
		float d = p_point.distance_squared_to(closest);

		if (d < closest_dist) {
			closest_dist = d;
			closest_point = closest;
		}
	}

	ERR_FAIL_COND_V(Math::is_equal_approx(closest_dist, 1e20f), Vector2());

	return closest_point;
}

Vector<Vector2> PolygonPathFinder::get_intersections(
	const Vector2& p_from, const Vector2& p_to) const
{
	Vector<Vector2> inters;

	for (const Edge& E : edges) {
		Vector2 a = points[E.points[0]].first.first;
		Vector2 b = points[E.points[1]].first.first;

		Vector2 res;
		if (Geometry2D::segment_intersects_segment(a, b, p_from, p_to, &res)) {
			inters.push_back(res);
		}
	}

	return inters;
}

Rect2 PolygonPathFinder::get_bounds() const { return bounds; }

void PolygonPathFinder::set_point_penalty(int p_point, float p_penalty)
{
	ERR_FAIL_INDEX(p_point, points.size() - 2);
	points.write[p_point].second.first.second = p_penalty;
}

float PolygonPathFinder::get_point_penalty(int p_point) const
{
	ERR_FAIL_INDEX_V(p_point, points.size() - 2, 0);
	return points[p_point].second.first.second;
}

PolygonPathFinder::PolygonPathFinder() {}
#endif // !defined(NAVIGATION_2D_DISABLED)

