/**************************************************************************/
/*  scene_canvas_mesh.hh                                                  */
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

#ifndef SCENE_TREE_H
#include "scene/main/scene_tree.hh"
#endif

#ifndef SCENE_CANVAS_MESH_H
#define SCENE_CANVAS_MESH_H

#include "core/io/ip.hh"
#include "core/io/net_socket.hh"
#include "core/templates/rb_set.hh"

class Node;
class MultiplayerSynchronizer;

class SceneReplicationConfig final : public Resource
{
public:
	enum ReplicationMode
	{
		REPLICATION_MODE_NEVER,
		REPLICATION_MODE_ALWAYS,
		REPLICATION_MODE_ON_CHANGE,
	};

private:
	using ReplicationProperty = Pair<NodePath, Pair<bool, ReplicationMode>>;

	List<ReplicationProperty> properties;
	List<ReplicationProperty>::Element* _find_prop(const NodePath& p_path)
	{
		for (List<ReplicationProperty>::Element* E = properties.front(); E; E = E->next()) {
			if (E->get().first == p_path) {
				return E;
			}
		}
		return nullptr;
	}
	List<NodePath> spawn_props;
	List<NodePath> sync_props;
	List<NodePath> watch_props;
	bool dirty = false;

	void _update();

public:
	virtual void reset_state() override; // Required since we use variable amount of properties.

	void add_property(const NodePath& p_path, int p_index = -1);
	void remove_property(const NodePath& p_path);
	bool has_property(const NodePath& p_path) const;

	int property_get_index(const NodePath& p_path) const;
	bool property_get_spawn(const NodePath& p_path);
	void property_set_spawn(const NodePath& p_path, bool p_enabled);

	bool property_get_sync(const NodePath& p_path);
	void property_set_sync(const NodePath& p_path, bool p_enabled);

	bool property_get_watch(const NodePath& p_path);
	void property_set_watch(const NodePath& p_path, bool p_enabled);

	ReplicationMode property_get_replication_mode(const NodePath& p_path);
	void property_set_replication_mode(const NodePath& p_path, ReplicationMode p_mode);

	const List<NodePath>& get_spawn_properties();
	const List<NodePath>& get_sync_properties();
	const List<NodePath>& get_watch_properties();

	SceneReplicationConfig() {}
};


#include "core/string/ustring.hh"

class MultiplayerSynchronizer final : public Node
{
public:
	enum Mode
	{
		MODE_SYNCHRONIZER,
		MODE_SPAWNER,
	};

	enum VisibilityUpdateMode
	{
		VISIBILITY_PROCESS_IDLE,
		VISIBILITY_PROCESS_PHYSICS,
		VISIBILITY_PROCESS_NONE,
	};

	enum
	{
		INVALID_ID = 0xFF,
	};

private:
	Mode mode = MODE_SYNCHRONIZER;

	// Synchronizer state.
	Ref<SceneReplicationConfig> replication_config;
	NodePath root_path = NodePath(".."); // Start with parent, like with AnimationPlayer.
	uint64_t sync_interval_usec = 0;
	uint64_t delta_interval_usec = 0;
	VisibilityUpdateMode visibility_update_mode = VISIBILITY_PROCESS_IDLE;
	HashSet<int> peer_visibility;
	uint64_t last_watch_usec = 0;

	uint64_t last_sync_usec = 0;
	uint16_t last_inbound_sync = 0;
	uint32_t net_id = 0;
	bool sync_started = false;

	// Spawner state.
	LocalVector<String> spawnable_scenes;
	HashSet<ResourceUID::ID> spawnable_ids;
	NodePath spawn_path;
	uint32_t spawn_limit = 0;

	void _start();
	void _stop();
	void _update_process();
	Error _watch_changes(uint64_t p_usec);

	void _update_spawn_node();
	void _node_added(Node* p_node);

	Vector<String> _get_spawnable_scenes() const;
	void _set_spawnable_scenes(const Vector<String>& p_scenes);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(MultiplayerSynchronizer, Node)

public:
	void set_mode(Mode p_mode) { mode = p_mode; }
	Mode get_mode() const { return mode; }

	void reset();
	Node* get_root_node();

	uint32_t get_net_id() const;
	void set_net_id(uint32_t p_net_id);

	bool update_outbound_sync_time(uint64_t p_usec);
	bool update_inbound_sync_time(uint16_t p_network_time);

	PackedStringArray get_configuration_warnings() const override;

	void set_replication_interval(double p_interval);
	double get_replication_interval() const;

	void set_delta_interval(double p_interval);
	double get_delta_interval() const;

	void set_replication_config(Ref<SceneReplicationConfig> p_config);
	Ref<SceneReplicationConfig> get_replication_config();

	NodePath get_root_path() const;
	virtual void set_multiplayer_authority(int p_peer_id, bool p_recursive = true) override;

	bool is_visibility_public() const;
	void set_visibility_public(bool p_public);
	bool is_visible_to(int p_peer);
	void set_visibility_for(int p_peer, bool p_visible);
	bool get_visibility_for(int p_peer) const;
	void update_visibility(int p_for_peer);
	void set_visibility_update_mode(VisibilityUpdateMode p_mode);
	VisibilityUpdateMode get_visibility_update_mode() const;

	List<NodePath> get_delta_properties(uint64_t p_indexes);
	SceneReplicationConfig* get_replication_config_ptr() const;

	// Spawner API.
	void add_spawnable_scene(const String& p_path);
	int get_spawnable_scene_count() const;
	String get_spawnable_scene(int p_idx) const;
	void clear_spawnable_scenes();

	NodePath get_spawn_path() const;

	uint32_t get_spawn_limit() const { return spawn_limit; }
	void set_spawn_limit(uint32_t p_limit) { spawn_limit = p_limit; }

	int find_spawnable_scene_index_from_path(const String& p_path) const;
	Node* instantiate_scene(int p_idx);

	MultiplayerSynchronizer();
};

class CanvasLayer;
class Font;
class Material;
class Mesh;
class MultiMesh;
class StyleBox;
class Window;
class World2D;

class CanvasItem : public Node
{
	friend class CanvasLayer;
	friend class Node2D;

public:
	using DrawCallback = void (*)(CanvasItem*);
    DrawCallback draw_callback = nullptr;

	RID canvas_item;

	enum TextureFilter
	{
		TEXTURE_FILTER_PARENT_NODE,
		TEXTURE_FILTER_NEAREST,
		TEXTURE_FILTER_LINEAR,
		TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
		TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
		TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
		TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
		TEXTURE_FILTER_MAX
	};

	enum TextureRepeat
	{
		TEXTURE_REPEAT_PARENT_NODE,
		TEXTURE_REPEAT_DISABLED,
		TEXTURE_REPEAT_ENABLED,
		TEXTURE_REPEAT_MIRROR,
		TEXTURE_REPEAT_MAX,
	};

	enum ClipChildrenMode
	{
		CLIP_CHILDREN_DISABLED,
		CLIP_CHILDREN_ONLY,
		CLIP_CHILDREN_AND_DRAW,
		CLIP_CHILDREN_MAX,
	};

	enum OversamplingWithScale
	{
		OVERSAMPLING_WITH_SCALE_PARENT_NODE,
		OVERSAMPLING_WITH_SCALE_DISABLED,
		OVERSAMPLING_WITH_SCALE_ENABLED,
		OVERSAMPLING_WITH_SCALE_MAX,
	};

private:
	mutable SelfList<Node> xform_change{this};

	String canvas_group;

	CanvasLayer* canvas_layer = nullptr;

	Color modulate = Color(1, 1, 1, 1);
	Color self_modulate = Color(1, 1, 1, 1);


	int light_mask = 1;
	uint32_t visibility_layer = 1;

	int z_index = 0;
	bool z_relative = true;
	bool y_sort_enabled = false;

	static constexpr int DEFAULT_FONT_SIZE = 16; // Keep synced with font.h.

	Window* window = nullptr;
	bool visible = true;
	bool parent_visible_in_tree = false;
	bool pending_update = false;
	bool draw_commands_dirty = false;
	bool top_level = false;
	bool block_transform_notify = false;
	bool behind = false;
	bool use_parent_material = false;
	bool notify_local_transform = false;
	bool notify_transform = false;
	bool hide_clip_children = false;
#ifdef TOOLS_ENABLED
	mutable HashMap<String, String> instance_parameter_cache;
#endif
	OversamplingWithScale oversampling_with_scale = OVERSAMPLING_WITH_SCALE_PARENT_NODE;
	double oversampling_override = -1.0;
	bool is_oversampling_with_scale_cache = false;
	double oversampling_override_cache = -1.0;

	void _update_oversampling(bool p_propagate = false);
	bool _is_oversampling_with_scale() const;

	ClipChildrenMode clip_children_mode = CLIP_CHILDREN_DISABLED;

	mutable RSE::CanvasItemTextureFilter texture_filter_cache =
		RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	mutable RSE::CanvasItemTextureRepeat texture_repeat_cache =
		RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;
	TextureFilter texture_filter = TEXTURE_FILTER_PARENT_NODE;
	TextureRepeat texture_repeat = TEXTURE_REPEAT_PARENT_NODE;

	Ref<Material> material;

	mutable Transform2D global_transform;
	mutable MTFlag global_invalid;

	_FORCE_INLINE_ bool _is_global_invalid() const
	{
		return is_group_processing() ? global_invalid.mt.is_set() : global_invalid.st;
	}

	void _set_global_invalid(bool p_invalid) const;

	void _top_level_raise_self();

	void _propagate_visibility_changed(bool p_parent_visible_in_tree);
	void _handle_visibility_change(bool p_visible);

	virtual void _top_level_changed();
	virtual void _top_level_changed_on_parent();

	void _redraw_callback();

	void _enter_canvas();
	void _exit_canvas();

	void _window_visibility_changed();

	static CanvasItem* current_item_drawn;
	friend class Viewport;
	void _refresh_texture_repeat_cache() const;
	void _update_texture_repeat_changed(bool p_propagate);
	void _refresh_texture_filter_cache() const;
	void _update_texture_filter_changed(bool p_propagate);

	void _notify_transform_deferred();
	const String* _instance_shader_parameter_get_remap(const String& p_name) const;

protected:
#ifdef TOOLS_ENABLED
	bool _property_can_revert(const String& p_name) const;
#endif

	virtual void _physics_interpolated_changed() override;

	virtual void _update_self_texture_repeat(RSE::CanvasItemTextureRepeat p_texture_repeat);
	virtual void _update_self_texture_filter(RSE::CanvasItemTextureFilter p_texture_filter);

	void item_rect_changed(bool p_size_changed = true);

	void set_canvas_item_use_identity_transform(bool p_enable);

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CanvasItem, Node)
	static void _bind_methods();

#ifndef DISABLE_DEPRECATED
	void _draw_string_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_multiline_string_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_string_outline_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
		const String& p_text, HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT,
		float p_width = -1, int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_multiline_string_outline_bind_compat_104872(const Ref<Font>& p_font,
		const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL) const;
	void _draw_char_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
		const String& p_char, int p_font_size = DEFAULT_FONT_SIZE,
		const Color& p_modulate = Color(1.0, 1.0, 1.0)) const;
	void _draw_char_outline_bind_compat_104872(const Ref<Font>& p_font, const Point2& p_pos,
		const String& p_char, int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0)) const;
	void _draw_circle_bind_compat_84472(const Point2& p_pos, real_t p_radius, const Color& p_color);
	void _draw_rect_bind_compat_84523(
		const Rect2& p_rect, const Color& p_color, bool p_filled, real_t p_width);
	void _draw_dashed_line_bind_compat_84523(const Point2& p_from, const Point2& p_to,
		const Color& p_color, real_t p_width, real_t p_dash, bool p_aligned);
	void _draw_multiline_bind_compat_84523(
		const Vector<Point2>& p_points, const Color& p_color, real_t p_width);
	void _draw_multiline_colors_bind_compat_84523(
		const Vector<Point2>& p_points, const Vector<Color>& p_colors, real_t p_width);
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

	_FORCE_INLINE_ void set_hide_clip_children(bool p_value) { hide_clip_children = p_value; }

public:
	bool drawing = false;
	enum
	{
		NOTIFICATION_TRANSFORM_CHANGED = 2000, // Keep in sync with SceneTree.
		NOTIFICATION_DRAW = 30,
		NOTIFICATION_VISIBILITY_CHANGED = 31,
		NOTIFICATION_ENTER_CANVAS = 32,
		NOTIFICATION_EXIT_CANVAS = 33,
		NOTIFICATION_LOCAL_TRANSFORM_CHANGED = 35,
		NOTIFICATION_WORLD_2D_CHANGED = 36,
	};

	/* EDITOR AND DEBUGGING */

#ifdef TOOLS_ENABLED
	// Save and restore a CanvasItem state

	// Used to move the node
	virtual void _edit_set_position(const Point2& p_position);
	virtual Point2 _edit_get_position() const;

	// Used to scale the node
	virtual void _edit_set_scale(const Size2& p_scale);
	virtual Size2 _edit_get_scale() const;

	// Used to rotate the node
	virtual bool _edit_use_rotation() const { return false; }

	virtual void _edit_set_rotation(real_t p_rotation) {}

	virtual real_t _edit_get_rotation() const { return 0.0; }

	// Used to resize/move the node
	virtual void _edit_set_rect(const Rect2& p_rect) {}

	virtual Size2 _edit_get_minimum_size() const { return Size2(-1, -1); } // LOOKS WEIRD

	// Used to set a pivot
	virtual bool _edit_use_pivot() const { return false; }

	virtual void _edit_set_pivot(const Point2& p_pivot) {}

	virtual Point2 _edit_get_pivot() const { return Point2(); }

	virtual Transform2D _edit_get_transform() const;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	// Those need to be available in debug runtime, to allow for node selection.

	// Select the node.
	virtual bool _edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const;

	// Used to resize/move the node.
	virtual bool _edit_use_rect() const
	{
		return false;
	} // Maybe replace with _edit_get_editmode().

	virtual Rect2 _edit_get_rect() const { return Rect2(0, 0, 0, 0); }
#endif // DEBUG_ENABLED

	void update_draw_order();

	/* VISIBILITY */

	void set_visible(bool p_visible);
	bool is_visible() const;
	bool is_visible_in_tree() const;
	void show();
	void hide();

	void queue_redraw();
	void move_to_front();

	void set_clip_children_mode(ClipChildrenMode p_clip_mode);
	ClipChildrenMode get_clip_children_mode() const;

	virtual void set_light_mask(int p_light_mask);
	int get_light_mask() const;

	void set_modulate(const Color& p_modulate);
	Color get_modulate() const;
	Color get_modulate_in_tree() const;

	virtual void set_self_modulate(const Color& p_self_modulate);
	Color get_self_modulate() const;

	void set_visibility_layer(uint32_t p_visibility_layer);
	uint32_t get_visibility_layer() const;

	void set_visibility_layer_bit(uint32_t p_visibility_layer, bool p_enable);
	bool get_visibility_layer_bit(uint32_t p_visibility_layer) const;

	/* ORDERING */

	virtual void set_z_index(int p_z);
	int get_z_index() const;
	int get_effective_z_index() const;

	void set_z_as_relative(bool p_enabled);
	bool is_z_relative() const;

	virtual void set_y_sort_enabled(bool p_enabled);
	virtual bool is_y_sort_enabled() const;

	/* DRAWING API */

	void draw_dashed_line(const Point2& p_from, const Point2& p_to, const Color& p_color,
		real_t p_width = -1.0, real_t p_dash = 2.0, bool p_aligned = true,
		bool p_antialiased = false);
	void draw_line(const Point2& p_from, const Point2& p_to, const Color& p_color,
		real_t p_width = -1.0, bool p_antialiased = false);
	void draw_polyline(const Vector<Point2>& p_points, const Color& p_color, real_t p_width = -1.0,
		bool p_antialiased = false);
	void draw_polyline_colors(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		real_t p_width = -1.0, bool p_antialiased = false);
	void draw_ellipse_arc(const Vector2& p_center, real_t p_major, real_t p_minor,
		real_t p_start_angle, real_t p_end_angle, int p_point_count, const Color& p_color,
		real_t p_width = -1.0, bool p_antialiased = false);
	void draw_arc(const Vector2& p_center, real_t p_radius, real_t p_start_angle,
		real_t p_end_angle, int p_point_count, const Color& p_color, real_t p_width = -1.0,
		bool p_antialiased = false);
	void draw_multiline(const Vector<Point2>& p_points, const Color& p_color, real_t p_width = -1.0,
		bool p_antialiased = false);
	void draw_multiline_colors(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		real_t p_width = -1.0, bool p_antialiased = false);
	void draw_rect(const Rect2& p_rect, const Color& p_color, bool p_filled = true,
		real_t p_width = -1.0, bool p_antialiased = false);
	void draw_ellipse(const Point2& p_pos, real_t p_major, real_t p_minor, const Color& p_color,
		bool p_filled = true, real_t p_width = -1.0, bool p_antialiased = false);
	void draw_circle(const Point2& p_pos, real_t p_radius, const Color& p_color,
		bool p_filled = true, real_t p_width = -1.0, bool p_antialiased = false);
	void draw_texture(
		Texture2D* rp_texture, const Point2& p_pos, const Color& p_modulate = Color(1, 1, 1, 1));
	void draw_texture_rect(Texture2D* rp_texture, const Rect2& p_rect, bool p_tile = false,
		const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false);
	void draw_texture_rect_region(Texture2D* rp_texture, const Rect2& p_rect,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = false);
	void draw_msdf_texture_rect_region(Texture2D* rp_texture, const Rect2& p_rect,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1), double p_outline = 0.0,
		double p_pixel_range = 4.0, double p_scale = 1.0);
	void draw_lcd_texture_rect_region(Texture2D* rp_texture, const Rect2& p_rect,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1));
	void draw_style_box(StyleBox* rp_style_box, const Rect2& p_rect);
	void draw_primitive(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		const Vector<Point2>& p_uvs, Ref<Texture2D> p_texture = Ref<Texture2D>());
	void draw_polygon(const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		const Vector<Point2>& p_uvs = Vector<Point2>(),
		Ref<Texture2D> p_texture = Ref<Texture2D>());
	void draw_colored_polygon(const Vector<Point2>& p_points, const Color& p_color,
		const Vector<Point2>& p_uvs = Vector<Point2>(),
		Ref<Texture2D> p_texture = Ref<Texture2D>());

	void draw_mesh(Mesh* rp_mesh, const Ref<Texture2D>& p_texture,
		const Transform2D& p_transform = Transform2D(), const Color& p_modulate = Color(1, 1, 1));
	void draw_multimesh(MultiMesh* rp_multimesh, const Ref<Texture2D>& p_texture);

	void draw_string(Font* rp_font, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;
	void draw_multiline_string(Font* rp_font, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;

	void draw_string_outline(Font* rp_font, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;
	void draw_multiline_string_outline(Font* rp_font, const Point2& p_pos, const String& p_text,
		HorizontalAlignment p_alignment = HORIZONTAL_ALIGNMENT_LEFT, float p_width = -1,
		int p_font_size = DEFAULT_FONT_SIZE, int p_max_lines = -1, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0),
		uint32_t p_brk_flags = TextServer::BREAK_MANDATORY | TextServer::BREAK_WORD_BOUND,
		uint32_t p_jst_flags = TextServer::JUSTIFICATION_KASHIDA |
							   TextServer::JUSTIFICATION_WORD_BOUND,
		TextServer::Direction p_direction = TextServer::DIRECTION_AUTO,
		TextServer::Orientation p_orientation = TextServer::ORIENTATION_HORIZONTAL,
		float p_oversampling = 0.0) const;

	void draw_char(Font* rp_font, const Point2& p_pos, const String& p_char,
		int p_font_size = DEFAULT_FONT_SIZE, const Color& p_modulate = Color(1.0, 1.0, 1.0),
		float p_oversampling = 0.0) const;
	void draw_char_outline(Font* rp_font, const Point2& p_pos, const String& p_char,
		int p_font_size = DEFAULT_FONT_SIZE, int p_size = 1,
		const Color& p_modulate = Color(1.0, 1.0, 1.0), float p_oversampling = 0.0) const;

	void draw_set_transform(
		const Point2& p_offset, real_t p_rot = 0.0, const Size2& p_scale = Size2(1.0, 1.0));
	void draw_set_transform_matrix(const Transform2D& p_matrix);
	void draw_animation_slice(
		double p_animation_length, double p_slice_begin, double p_slice_end, double p_offset = 0);
	void draw_end_animation();

	static CanvasItem* get_current_item_drawn();

	/* RECT / TRANSFORM */

	void set_as_top_level(bool p_top_level);
	bool is_set_as_top_level() const;

	void set_draw_behind_parent(bool p_enable);
	bool is_draw_behind_parent_enabled() const;

	CanvasItem* get_parent_item() const;

	virtual Transform2D get_transform() const;

	virtual Transform2D get_global_transform() const;
	virtual Transform2D get_global_transform_const() const;
	virtual Transform2D get_global_transform_with_canvas() const;
	virtual Transform2D get_screen_transform() const;

	CanvasItem* get_top_level() const;

	_FORCE_INLINE_ RID get_canvas_item() const { return canvas_item; }

	void set_block_transform_notify(bool p_enable);
	bool is_block_transform_notify_enabled() const;

	Transform2D get_canvas_transform() const;
	Transform2D get_viewport_transform() const;
	Rect2 get_viewport_rect() const;
	RID get_viewport_rid() const;
	RID get_canvas() const;
	Ref<World2D> get_world_2d() const;

	virtual void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	virtual void set_use_parent_material(bool p_use_parent_material);
	bool get_use_parent_material() const;

	InputEvent make_input_local(const InputEvent& p_event) const;
	Vector2 make_canvas_position_local(const Vector2& screen_point) const;

	Vector2 get_global_mouse_position() const;
	Vector2 get_local_mouse_position() const;

	void set_notify_local_transform(bool p_enable);
	bool is_local_transform_notification_enabled() const;

	void set_notify_transform(bool p_enable);
	bool is_transform_notification_enabled() const;

	void force_update_transform();

	virtual void set_texture_filter(TextureFilter p_texture_filter);
	TextureFilter get_texture_filter() const;

	virtual void set_texture_repeat(TextureRepeat p_texture_repeat);
	TextureRepeat get_texture_repeat() const;

	TextureFilter get_texture_filter_in_tree() const;
	TextureRepeat get_texture_repeat_in_tree() const;

	OversamplingWithScale get_oversampling_with_scale() const;
	void set_oversampling_with_scale(OversamplingWithScale p_mode);

	// Used by control nodes to retrieve the parent's anchorable area
	virtual Rect2 get_anchorable_rect() const { return Rect2(0, 0, 0, 0); }

	int get_canvas_layer() const;
	CanvasLayer* get_canvas_layer_node() const;

	virtual PackedStringArray get_configuration_warnings() const override;

	CanvasItem();
	~CanvasItem();
};

inline CanvasItem* node_as_canvas_item(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CANVAS_ITEM)) ? static_cast<CanvasItem*>(p_node) : nullptr; }
inline const CanvasItem* node_as_canvas_item(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CANVAS_ITEM)) ? static_cast<const CanvasItem*>(p_node) : nullptr; }

class Viewport;

class CanvasLayer : public Node
{
	mutable bool locrotscale_dirty = false;
	mutable Vector2 ofs;
	mutable Size2 scale = Vector2(1, 1);
	mutable real_t rot = 0.0;
	int layer = 1;
	Transform2D transform;
	RID canvas;

	Viewport* custom_viewport = nullptr;

	RID viewport;
	Viewport* vp = nullptr;

	int sort_index = 0;
	bool visible = true;

	bool follow_viewport = false;
	float follow_viewport_scale = 1.0;

	bool parallax_enabled = false;
	Point2 parallax_offset;
	real_t parallax_scale = 1.0;
	Point2 parallax_base_offset;
	Point2 parallax_base_scale = Vector2(1, 1);
	Point2 parallax_screen_offset;
	String parallax_group_name;
	Point2 parallax_limit_begin;
	Point2 parallax_limit_end;
	Point2 parallax_final_offset;
	bool parallax_ignore_camera_zoom = false;

	void _update_xform();
	void _update_locrotscale() const;
	void _update_follow_viewport(bool p_force_exit = false);
	void _update_scroll();

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CanvasLayer, Node)

public:
	void update_draw_order();

	void set_layer(int p_xform);
	int get_layer() const;

	void set_visible(bool p_visible);
	bool is_visible() const;
	void show();
	void hide();

	void set_transform(const Transform2D& p_xform);
	Transform2D get_transform() const;
	Transform2D get_final_transform() const;

	void set_offset(const Vector2& p_offset);
	Vector2 get_offset() const;

	void set_rotation(real_t p_radians);
	real_t get_rotation() const;

	void set_scale(const Size2& p_scale);
	Size2 get_scale() const;

	Size2 get_viewport_size() const;

	RID get_viewport() const;

	void set_custom_viewport(Node* p_viewport);
	Node* get_custom_viewport() const;

	void reset_sort_index();
	int get_sort_index();

	void set_follow_viewport(bool p_enable);
	bool is_following_viewport() const;

	void set_follow_viewport_scale(float p_ratio);
	float get_follow_viewport_scale() const;

	RID get_canvas() const;

	// Parallax background support.
	void set_parallax_enabled(bool p_enabled);
	bool is_parallax_enabled() const { return parallax_enabled; }

	void _camera_moved(const Transform2D& p_transform, const Point2& p_screen_offset,
		const Point2& p_adj_screen_offset);

	void set_scroll_offset(const Point2& p_ofs);
	Point2 get_scroll_offset() const;

	void set_scroll_scale(real_t p_scale);
	real_t get_scroll_scale() const;

	void set_scroll_base_offset(const Point2& p_ofs);
	Point2 get_scroll_base_offset() const;

	void set_scroll_base_scale(const Point2& p_ofs);
	Point2 get_scroll_base_scale() const;

	void set_limit_begin(const Point2& p_ofs);
	Point2 get_limit_begin() const;

	void set_limit_end(const Point2& p_ofs);
	Point2 get_limit_end() const;

	void set_ignore_camera_zoom(bool p_ignore);
	bool is_ignore_camera_zoom() const;

	Vector2 get_final_offset() const;

	CanvasLayer(bool p_parallax = false);
	~CanvasLayer();
};

inline CanvasLayer* node_as_canvas_layer(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CANVAS_LAYER)) ? static_cast<CanvasLayer*>(p_node) : nullptr; }
inline const CanvasLayer* node_as_canvas_layer(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CANVAS_LAYER)) ? static_cast<const CanvasLayer*>(p_node) : nullptr; }

class Label;
class Panel;
class ThemeContext;
class ThemeOwner;
class Viewport;
struct Transform2D;

class Control : public CanvasItem
{
#ifdef TOOLS_ENABLED
	bool saving = false;
#endif // TOOLS_ENABLED

public:
	enum Anchor
	{
		ANCHOR_BEGIN = 0,
		ANCHOR_END = 1
	};

	enum GrowDirection
	{
		GROW_DIRECTION_BEGIN,
		GROW_DIRECTION_END,
		GROW_DIRECTION_BOTH
	};

	enum FocusMode
	{
		FOCUS_NONE,
		FOCUS_CLICK,
		FOCUS_ALL,
		FOCUS_ACCESSIBILITY,
	};

	enum FocusBehaviorRecursive
	{
		FOCUS_BEHAVIOR_INHERITED,
		FOCUS_BEHAVIOR_DISABLED,
		FOCUS_BEHAVIOR_ENABLED,
	};

	enum SizeFlags
	{
		SIZE_SHRINK_BEGIN = 0,
		SIZE_FILL = 1,
		SIZE_EXPAND = 2,
		SIZE_SHRINK_CENTER = 4,
		SIZE_SHRINK_END = 8,

		SIZE_EXPAND_FILL = SIZE_EXPAND | SIZE_FILL,
	};

	enum MouseFilter
	{
		MOUSE_FILTER_STOP,
		MOUSE_FILTER_PASS,
		MOUSE_FILTER_IGNORE
	};

	enum MouseBehaviorRecursive
	{
		MOUSE_BEHAVIOR_INHERITED,
		MOUSE_BEHAVIOR_DISABLED,
		MOUSE_BEHAVIOR_ENABLED,
	};

	// Keep synced with InputClassEnums and DisplayServerEnums enums.
	enum CursorShape
	{
		CURSOR_ARROW,
		CURSOR_IBEAM,
		CURSOR_POINTING_HAND,
		CURSOR_CROSS,
		CURSOR_WAIT,
		CURSOR_BUSY,
		CURSOR_DRAG,
		CURSOR_CAN_DROP,
		CURSOR_FORBIDDEN,
		CURSOR_VSIZE,
		CURSOR_HSIZE,
		CURSOR_BDIAGSIZE,
		CURSOR_FDIAGSIZE,
		CURSOR_MOVE,
		CURSOR_VSPLIT,
		CURSOR_HSPLIT,
		CURSOR_HELP,
		CURSOR_MAX
	};

	enum LayoutPreset
	{
		PRESET_TOP_LEFT,
		PRESET_TOP_RIGHT,
		PRESET_BOTTOM_LEFT,
		PRESET_BOTTOM_RIGHT,
		PRESET_CENTER_LEFT,
		PRESET_CENTER_TOP,
		PRESET_CENTER_RIGHT,
		PRESET_CENTER_BOTTOM,
		PRESET_CENTER,
		PRESET_LEFT_WIDE,
		PRESET_TOP_WIDE,
		PRESET_RIGHT_WIDE,
		PRESET_BOTTOM_WIDE,
		PRESET_VCENTER_WIDE,
		PRESET_HCENTER_WIDE,
		PRESET_FULL_RECT
	};

	enum LayoutPresetMode
	{
		PRESET_MODE_MINSIZE,
		PRESET_MODE_KEEP_WIDTH,
		PRESET_MODE_KEEP_HEIGHT,
		PRESET_MODE_KEEP_SIZE
	};

	enum LayoutMode
	{
		LAYOUT_MODE_POSITION,
		LAYOUT_MODE_ANCHORS,
		LAYOUT_MODE_CONTAINER,
		LAYOUT_MODE_UNCONTROLLED,
	};

	enum LayoutDirection
	{
		LAYOUT_DIRECTION_INHERITED,
		LAYOUT_DIRECTION_APPLICATION_LOCALE,
		LAYOUT_DIRECTION_LTR,
		LAYOUT_DIRECTION_RTL,
		LAYOUT_DIRECTION_SYSTEM_LOCALE,
		LAYOUT_DIRECTION_MAX,
#ifndef DISABLE_DEPRECATED
		LAYOUT_DIRECTION_LOCALE = LAYOUT_DIRECTION_APPLICATION_LOCALE,
#endif // DISABLE_DEPRECATED
	};

	enum TextDirection
	{
		TEXT_DIRECTION_AUTO = TextServer::DIRECTION_AUTO,
		TEXT_DIRECTION_LTR = TextServer::DIRECTION_LTR,
		TEXT_DIRECTION_RTL = TextServer::DIRECTION_RTL,
		TEXT_DIRECTION_INHERITED = TextServer::DIRECTION_INHERITED,
	};

	enum LayoutType
	{
		LAYOUT_NONE,
		LAYOUT_BOX,
		LAYOUT_GRID,
		LAYOUT_FLOW,
		LAYOUT_MARGIN,
		LAYOUT_CENTER,
		LAYOUT_ASPECT_RATIO,
		LAYOUT_SPLIT,
	};

	enum AlignmentMode
	{
		ALIGNMENT_BEGIN,
		ALIGNMENT_CENTER,
		ALIGNMENT_END,
	};

	enum LastWrapAlignmentMode
	{
		LAST_WRAP_ALIGNMENT_INHERIT,
		LAST_WRAP_ALIGNMENT_BEGIN,
		LAST_WRAP_ALIGNMENT_CENTER,
		LAST_WRAP_ALIGNMENT_END,
	};

	enum StretchMode
	{
		STRETCH_WIDTH_CONTROLS_HEIGHT,
		STRETCH_HEIGHT_CONTROLS_WIDTH,
		STRETCH_FIT,
		STRETCH_COVER,
	};

	enum SortableVisibilityMode
	{
		SORTABLE_VISIBILITY_VISIBLE,
		SORTABLE_VISIBILITY_VISIBLE_IN_TREE,
		SORTABLE_VISIBILITY_IGNORE,
	};

	LayoutType layout_type = LAYOUT_NONE;
	Orientation layout_orientation = HORIZONTAL;
	AlignmentMode layout_alignment = ALIGNMENT_BEGIN;
	AlignmentMode layout_v_alignment = ALIGNMENT_CENTER;
	LastWrapAlignmentMode layout_last_wrap_alignment = LAST_WRAP_ALIGNMENT_INHERIT;
	StretchMode layout_stretch_mode = STRETCH_FIT;
	int layout_columns = 1;
	int layout_separation = 0;
	int layout_h_separation = 0;
	int layout_v_separation = 0;
	int layout_margins[4] = {0, 0, 0, 0};
	float layout_ratio = 1.0f;
	bool layout_reverse_fill = false;
	bool layout_use_top_left = false;
	bool layout_accessibility_region = false;
	bool layout_pending_sort = false;

private:
	// This Data struct is to avoid namespace pollution in derived classes.
	struct Data
	{
		bool initialized = false;

		// Global relations.

		List<Control*>::Element* RI = nullptr;

		Control* parent_control = nullptr;
		Window* parent_window = nullptr;
		CanvasItem* parent_canvas_item = nullptr;

		// Positioning and sizing.
		LayoutMode stored_layout_mode = LayoutMode::LAYOUT_MODE_POSITION;
		bool stored_use_custom_anchors = false;

		real_t offset[4] = {0.0, 0.0, 0.0, 0.0};
		real_t anchor[4] = {ANCHOR_BEGIN, ANCHOR_BEGIN, ANCHOR_BEGIN, ANCHOR_BEGIN};
		FocusMode focus_mode = FOCUS_NONE;
		FocusBehaviorRecursive focus_behavior_recursive = FOCUS_BEHAVIOR_INHERITED;
		bool parent_focus_behavior_recursive_enabled = false;
		GrowDirection h_grow = GROW_DIRECTION_END;
		GrowDirection v_grow = GROW_DIRECTION_END;

		real_t rotation = 0.0;
		Vector2 scale = Vector2(1, 1);
		Vector2 pivot_offset;
		Vector2 pivot_offset_ratio;

		Point2 pos_cache;
		Size2 size_cache;

		mutable Size2 maximum_size_cache;
		mutable bool maximum_size_valid = false;

		mutable Size2 parent_maximum_size_cache = Size2(-1, -1);

		Size2 last_maximum_size;
		bool updating_last_maximum_size = false;
		bool block_maximum_size_adjust = false;

		mutable Size2 minimum_size_cache;
		mutable bool minimum_size_valid = false;

		Size2 last_minimum_size;
		bool updating_last_minimum_size = false;
		bool block_minimum_size_adjust = false;

		mutable Size2 desired_size_cache;
		mutable bool desired_size_valid = false;

		Size2 last_desired_size;
		bool updating_last_desired_size = false;

		bool expanded_by_desired_size = false;

		bool layout_pending = false;

		bool size_warning = true;

		// Container sizing.

		uint32_t h_size_flags = SIZE_FILL;
		uint32_t v_size_flags = SIZE_FILL;
		real_t expand = 1.0;
		Size2 custom_maximum_size = Size2(-1, -1);
		Size2 custom_minimum_size;

		bool propagate_maximum_size = false;

		// Input events and rendering.

		MouseFilter mouse_filter = MOUSE_FILTER_STOP;
		MouseBehaviorRecursive mouse_behavior_recursive = MOUSE_BEHAVIOR_INHERITED;
		bool parent_mouse_behavior_recursive_enabled = true;
		bool force_pass_scroll_events = true;

		bool clip_contents = false;
		bool disable_visibility_clip = false;

		CursorShape default_cursor = CURSOR_ARROW;

		// Focus.

		NodePath focus_neighbor[4];
		NodePath focus_next;
		NodePath focus_prev;

		// Accessibility.

		String accessibility_name;
		String accessibility_description;
		AccessibilityServerEnums::AccessibilityLiveMode accessibility_live =
			AccessibilityServerEnums::AccessibilityLiveMode::LIVE_OFF;

		Vector<NodePath> accessibility_controls_nodes;
		Vector<NodePath> accessibility_described_by_nodes;
		Vector<NodePath> accessibility_labeled_by_nodes;
		Vector<NodePath> accessibility_flow_to_nodes;

		// Theming.

		ThemeOwner* theme_owner = nullptr;
		Ref<Theme> theme;
		String theme_type_variation;

		bool bulk_theme_override = false;
		Theme::ThemeIconMap theme_icon_override;
		Theme::ThemeStyleMap theme_style_override;
		Theme::ThemeFontMap theme_font_override;
		Theme::ThemeFontSizeMap theme_font_size_override;
		Theme::ThemeColorMap theme_color_override;
		Theme::ThemeConstantMap theme_constant_override;

		mutable HashMap<String, Theme::ThemeIconMap> theme_icon_cache;
		mutable HashMap<String, Theme::ThemeStyleMap> theme_style_cache;
		mutable HashMap<String, Theme::ThemeFontMap> theme_font_cache;
		mutable HashMap<String, Theme::ThemeFontSizeMap> theme_font_size_cache;
		mutable HashMap<String, Theme::ThemeColorMap> theme_color_cache;
		mutable HashMap<String, Theme::ThemeConstantMap> theme_constant_cache;

		// Internationalization.

		LayoutDirection layout_dir = LAYOUT_DIRECTION_INHERITED;
		mutable bool is_rtl_dirty = true;
		mutable bool is_rtl = false;

		bool localize_numeral_system = true;

		// Extra properties.

		String tooltip;
		String translation_context;
		AutoTranslateMode tooltip_auto_translate_mode = AUTO_TRANSLATE_MODE_INHERIT;

	} data;

	// Dynamic properties.

	static constexpr unsigned properties_managed_by_container_count = 12;
	static String properties_managed_by_container[properties_managed_by_container_count];

	// Global relations.

	friend class Viewport;

	// Positioning and sizing.

	void _update_canvas_item_transform();
	Transform2D _get_internal_transform() const;

	void _set_anchor(Side p_side, real_t p_anchor);
	void _set_position(const Point2& p_point);
	void _set_global_position(const Point2& p_point);
	void _set_size(const Size2& p_size);

	void _compute_layout_rect(Rect2 p_rect, bool p_keep_offsets = false);

	void _set_layout_mode(LayoutMode p_mode);
	void _update_layout_mode();
	LayoutMode _get_layout_mode() const;
	LayoutMode _get_default_layout_mode() const;
	void _set_anchors_layout_preset(int p_preset);
	int _get_anchors_layout_preset() const;

	void _update_maximum_size_cache() const;
	void _update_maximum_size();
	void _update_minimum_size_cache() const;
	void _update_minimum_size();
	void _update_desired_size_cache() const;
	void _update_desired_size();
	void _grow_to_desired_size();
	void _size_changed();

	void _top_level_changed() override {
	} // Controls don't need to do anything, only other CanvasItems.

	void _top_level_changed_on_parent() override;

	void _clear_size_warning();

	// Input events.

	void _call_gui_input(const InputEvent& p_event);

	// Mouse Filter.

	bool _is_mouse_filter_enabled() const;
	void _update_mouse_behavior_recursive();
	void _propagate_mouse_behavior_recursive_recursively(bool p_enabled, bool p_skip_non_inherited);

	// Focus.

	void _window_find_focus_neighbor(const Vector2& p_dir, Node* p_at, const Rect2& p_rect,
		const Rect2& p_clamp, real_t p_min, real_t& r_closest_dist_squared, Control** r_closest);
	Control* _get_focus_neighbor(Side p_side, int p_count = 0);
	bool _is_focus_mode_enabled() const;
	void _update_focus_behavior_recursive();
	void _propagate_focus_behavior_recursive_recursively(bool p_enabled, bool p_skip_non_inherited);

	// Theming.

	void _theme_changed();
	void _notify_theme_override_changed();
	void _invalidate_theme_cache();


	// Extra properties.

	static int root_layout_direction;

protected:
	bool _property_can_revert(const String& p_name) const;

	// Localization

	virtual String _get_translation_context_with_override(
		const String& p_context) const override;

	// Theming.

	virtual void _update_theme_item_cache();

	// Base object overrides.

	void _notification(int p_notification);
	VOLTAIRE_NOTIFICATION(Control, CanvasItem)
	static void _bind_methods();

#ifndef DISABLE_DEPRECATED
	bool _has_focus_bind_compat_110250() const;
	void _grab_focus_bind_compat_110250();
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

	// Focus.
	bool _is_focusable() const;

	// Node overrides.

	virtual void add_child_notify(Node* p_child) override;
	virtual void remove_child_notify(Node* p_child) override;

public:
	enum
	{
		NOTIFICATION_RESIZED = 40,
		NOTIFICATION_MOUSE_ENTER = 41,
		NOTIFICATION_MOUSE_EXIT = 42,
		NOTIFICATION_FOCUS_ENTER = 43,
		NOTIFICATION_FOCUS_EXIT = 44,
		NOTIFICATION_THEME_CHANGED = 45,
		NOTIFICATION_SCROLL_BEGIN = 47,
		NOTIFICATION_SCROLL_END = 48,
		NOTIFICATION_LAYOUT_DIRECTION_CHANGED = 49,
		NOTIFICATION_PRE_SORT_CHILDREN = 50,
		NOTIFICATION_SORT_CHILDREN = 51,
		NOTIFICATION_MOUSE_ENTER_SELF = 60,
		NOTIFICATION_MOUSE_EXIT_SELF = 61,
	};

	// Editor plugin interoperability.

	// TODO: Decouple controls from their editor plugin and get rid of this.
#ifdef TOOLS_ENABLED
	virtual void _edit_set_position(const Point2& p_position) override;
	virtual Point2 _edit_get_position() const override;

	virtual void _edit_set_scale(const Size2& p_scale) override;
	virtual Size2 _edit_get_scale() const override;

	virtual void _edit_set_rect(const Rect2& p_edit_rect) override;

	virtual void _edit_set_rotation(real_t p_rotation) override;
	virtual real_t _edit_get_rotation() const override;
	virtual bool _edit_use_rotation() const override;

	virtual void _edit_set_pivot(const Point2& p_pivot) override;
	virtual Point2 _edit_get_pivot() const override;
	virtual bool _edit_use_pivot() const override;

	virtual Size2 _edit_get_minimum_size() const override;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void reparent(Node* p_parent, bool p_keep_global_transform = true);

	// Editor integration.

	static void set_root_layout_direction(int p_root_dir);

	PackedStringArray get_configuration_warnings() const override;
	PackedStringArray get_accessibility_configuration_warnings() const ;
#ifdef TOOLS_ENABLED
	virtual void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif // TOOLS_ENABLED

	virtual bool is_text_field() const;

	// Global relations.

	Control* get_parent_control() const;
	Window* get_parent_window() const;
	Control* get_root_parent_control() const;

	Size2 get_parent_area_size() const;
	Rect2 get_parent_anchorable_rect() const;

	// Positioning and sizing.

	virtual Transform2D get_transform() const override;

	void set_anchor(Side p_side, real_t p_anchor, bool p_keep_offset = true,
		bool p_push_opposite_anchor = true);
	real_t get_anchor(Side p_side) const;
	void set_offset(Side p_side, real_t p_value);
	real_t get_offset(Side p_side) const;
	void set_anchor_and_offset(
		Side p_side, real_t p_anchor, real_t p_pos, bool p_push_opposite_anchor = true);

	// TODO: Rename to set_begin/end_offsets ?
	void set_begin(const Point2& p_point);
	Point2 get_begin() const;
	void set_end(const Point2& p_point);
	Point2 get_end() const;

	void set_h_grow_direction(GrowDirection p_direction);
	GrowDirection get_h_grow_direction() const;
	void set_v_grow_direction(GrowDirection p_direction);
	GrowDirection get_v_grow_direction() const;

	void set_anchors_preset(LayoutPreset p_preset, bool p_keep_offsets = true);
	void set_offsets_preset(LayoutPreset p_preset,
		LayoutPresetMode p_resize_mode = PRESET_MODE_MINSIZE, int p_margin = 0);
	void set_anchors_and_offsets_preset(LayoutPreset p_preset,
		LayoutPresetMode p_resize_mode = PRESET_MODE_MINSIZE, int p_margin = 0);
	void set_grow_direction_preset(LayoutPreset p_preset);

	void set_position(const Point2& p_point, bool p_keep_offsets = false);
	void set_global_position(const Point2& p_point, bool p_keep_offsets = false);
	Point2 get_position() const;
	Point2 get_global_position() const;
	Point2 get_screen_position() const;

	void set_size(const Size2& p_size, bool p_keep_offsets = false);
	Size2 get_size() const;
	void reset_size();

	void set_rect(const Rect2&
			p_rect); // Reset anchors to begin and set rect, for faster container children sorting.
	Rect2 get_rect() const;
	Rect2 get_global_rect() const;
	Rect2 get_screen_rect() const;
	Rect2 get_anchorable_rect() const override;

	void set_scale(const Vector2& p_scale);
	Vector2 get_scale() const;
	void set_rotation(real_t p_radians);
	void set_rotation_degrees(real_t p_degrees);
	real_t get_rotation() const;
	real_t get_rotation_degrees() const;
	void set_pivot_offset_ratio(const Vector2& p_ratio);
	Vector2 get_pivot_offset_ratio() const;
	void set_pivot_offset(const Vector2& p_pivot);
	Vector2 get_pivot_offset() const;
	Vector2 get_combined_pivot_offset() const;

	void set_propagate_maximum_size(bool p_propagate);
	bool is_propagating_maximum_size();

	void update_maximum_size();
	void update_minimum_size();
	void update_desired_size();

	void grow_to_desired_size();
	bool is_expanded_by_desired_size() const;

	void set_block_maximum_size_adjust(bool p_block);
	void set_block_minimum_size_adjust(bool p_block);

	virtual Size2 get_maximum_size() const;
	virtual Size2 get_combined_maximum_size() const;
	virtual Size2 get_inner_combined_maximum_size() const;

	void set_custom_maximum_size(const Size2& p_custom);
	Size2 get_custom_maximum_size() const;

	void set_parent_maximum_size_cache(const Size2& p_size);

	virtual Size2 get_minimum_size() const;
	virtual Size2 get_combined_minimum_size() const;

	void set_custom_minimum_size(const Size2& p_custom);
	Size2 get_custom_minimum_size() const;

	virtual Size2 get_bound_minimum_size() const;

	Size2 get_bound_desired_size() const;
	virtual Size2 get_desired_size() const;

	bool is_layout_pending() const;
	bool is_layout_pending_in_tree() const;
	void layout_pending_start();
	void layout_pending_finish();
	Control* get_layout_pending_control_in_tree() const;

	// Container sizing & composed layout.

	void set_h_size_flags(uint32_t p_flags);
	uint32_t get_h_size_flags() const;
	void set_v_size_flags(uint32_t p_flags);
	uint32_t get_v_size_flags() const;
	void set_stretch_ratio(real_t p_ratio);
	real_t get_stretch_ratio() const;

	void set_layout_type(LayoutType p_type);
	LayoutType get_layout_type() const { return layout_type; }
	void queue_sort();
	void fit_child_in_rect(Control* p_child, const Rect2& p_rect);
	Control* as_sortable_control(Node* p_node,
		SortableVisibilityMode p_visibility_mode =
			SORTABLE_VISIBILITY_VISIBLE_IN_TREE) const;
	Control* add_spacer(bool p_begin = false);

	static Control* create_box(Orientation p_orientation,
		AlignmentMode p_alignment = ALIGNMENT_BEGIN);
	static Control* create_hbox(
		AlignmentMode p_alignment = ALIGNMENT_BEGIN)
	{
		return create_box(HORIZONTAL, p_alignment);
	}
	static Control* create_vbox(
		AlignmentMode p_alignment = ALIGNMENT_BEGIN)
	{
		return create_box(VERTICAL, p_alignment);
	}
	static Control* create_grid(int p_columns = 1);
	static Control* create_flow(Orientation p_orientation = HORIZONTAL);
	static Control* create_margin(
		int p_left = 0, int p_top = 0, int p_right = 0, int p_bottom = 0);

	virtual Vector<int> get_allowed_size_flags_horizontal() const;
	virtual Vector<int> get_allowed_size_flags_vertical() const;

	// Offset transform.

	void set_offset_transform_enabled(bool p_enabled);
	bool is_offset_transform_enabled() const;
	void set_offset_transform_position(const Vector2& p_offset);
	Vector2 get_offset_transform_position() const;
	void set_offset_transform_position_ratio(const Vector2& p_offset);
	Vector2 get_offset_transform_position_ratio() const;
	void set_offset_transform_scale(const Vector2& p_scale);
	Vector2 get_offset_transform_scale() const;
	void set_offset_transform_rotation(real_t p_rotation);
	real_t get_offset_transform_rotation() const;
	void set_offset_transform_pivot(const Vector2& p_pivot);
	Vector2 get_offset_transform_pivot() const;
	void set_offset_transform_pivot_ratio(const Vector2& p_pivot);
	Vector2 get_offset_transform_pivot_ratio() const;
	void set_offset_transform_visual_only(bool p_enabled);
	bool is_offset_transform_visual_only() const;
	Transform2D get_offset_transform() const;

	// Input events.
	void accept_event();

	virtual bool has_point(const Point2& p_point) const;

	void set_mouse_filter(MouseFilter p_filter);
	MouseFilter get_mouse_filter() const;
	MouseFilter get_mouse_filter_with_override() const;

	void set_mouse_behavior_recursive(MouseBehaviorRecursive p_mouse_behavior_recursive);
	MouseBehaviorRecursive get_mouse_behavior_recursive() const;

	void set_force_pass_scroll_events(bool p_force_pass_scroll_events);
	bool is_force_pass_scroll_events() const;

	void warp_mouse(const Point2& p_position);

	bool is_focus_owner_in_shortcut_context() const;
	void set_shortcut_context(const Node* p_node);
	Node* get_shortcut_context() const;

	// Drag and drop handling.

	void set_drag_preview(Control* p_control);
	void accessibility_drag();
	void accessibility_drop();
	bool is_drag_successful() const;

	// Focus.

	void set_focus_mode(FocusMode p_focus_mode);
	FocusMode get_focus_mode() const;
	FocusMode get_focus_mode_with_override() const;
	void set_focus_behavior_recursive(FocusBehaviorRecursive p_focus_behavior_recursive);
	FocusBehaviorRecursive get_focus_behavior_recursive() const;
	bool has_focus(bool p_ignore_hidden_focus = false) const;
	void grab_focus(bool p_hide_focus = false);
	void grab_click_focus();
	void release_focus();

	Control* find_next_valid_focus() const;
	Control* find_prev_valid_focus() const;
	Control* find_valid_focus_neighbor(Side p_size) const;

	void set_focus_neighbor(Side p_side, const NodePath& p_neighbor);
	NodePath get_focus_neighbor(Side p_side) const;

	void set_focus_next(const NodePath& p_next);
	NodePath get_focus_next() const;
	void set_focus_previous(const NodePath& p_prev);
	NodePath get_focus_previous() const;

	// Accessibility.

	virtual String get_accessibility_container_name(const Node* p_node) const;

	void set_accessibility_name(const String& p_name);
	String get_accessibility_name() const;

	virtual String _get_accessibility_name() const;

	void set_accessibility_description(const String& p_description);
	String get_accessibility_description() const;

	void set_accessibility_live(AccessibilityServerEnums::AccessibilityLiveMode p_mode);
	AccessibilityServerEnums::AccessibilityLiveMode get_accessibility_live() const;

	void set_accessibility_controls_nodes(const TypedArray<NodePath>& p_node_path);
	TypedArray<NodePath> get_accessibility_controls_nodes() const;

	void set_accessibility_described_by_nodes(const TypedArray<NodePath>& p_node_path);
	TypedArray<NodePath> get_accessibility_described_by_nodes() const;

	void set_accessibility_labeled_by_nodes(const TypedArray<NodePath>& p_node_path);
	TypedArray<NodePath> get_accessibility_labeled_by_nodes() const;

	void set_accessibility_flow_to_nodes(const TypedArray<NodePath>& p_node_path);
	TypedArray<NodePath> get_accessibility_flow_to_nodes() const;

	virtual Transform2D get_accessibility_transform() const override { return get_transform(); }

	// Rendering.

	void set_default_cursor_shape(CursorShape p_shape);
	CursorShape get_default_cursor_shape() const;
	virtual CursorShape get_cursor_shape(const Point2& p_pos = Point2()) const;

	void set_clip_contents(bool p_clip);
	bool is_clipping_contents();

	void set_disable_visibility_clip(bool p_ignore);
	bool is_visibility_clip_disabled() const;

	// Theming.

	void set_theme_owner_node(Node* p_node);
	Node* get_theme_owner_node() const;
	bool has_theme_owner_node() const;

	void set_theme_context(ThemeContext* p_context, bool p_propagate = true);

	void set_theme(const Ref<Theme>& p_theme);
	Ref<Theme> get_theme() const;

	void set_theme_type_variation(const String& p_theme_type);
	String get_theme_type_variation() const;

	void begin_bulk_theme_override();
	void end_bulk_theme_override();

	void add_theme_icon_override(const String& p_name, Texture2D* rp_icon);
	void add_theme_style_override(const String& p_name, StyleBox* rp_style);
	void add_theme_font_override(const String& p_name, Font* rp_font);
	void add_theme_font_size_override(const String& p_name, int p_font_size);
	void add_theme_color_override(const String& p_name, const Color& p_color);
	void add_theme_constant_override(const String& p_name, int p_constant);

	void remove_theme_icon_override(const String& p_name);
	void remove_theme_style_override(const String& p_name);
	void remove_theme_font_override(const String& p_name);
	void remove_theme_font_size_override(const String& p_name);
	void remove_theme_color_override(const String& p_name);
	void remove_theme_constant_override(const String& p_name);

	Ref<Texture2D> get_theme_icon(
		const String& p_name, const String& p_theme_type = String()) const;
	Ref<StyleBox> get_theme_stylebox(
		const String& p_name, const String& p_theme_type = String()) const;
	Ref<Font> get_theme_font(
		const String& p_name, const String& p_theme_type = String()) const;
	int get_theme_font_size(
		const String& p_name, const String& p_theme_type = String()) const;
	Color get_theme_color(
		const String& p_name, const String& p_theme_type = String()) const;
	int get_theme_constant(
		const String& p_name, const String& p_theme_type = String()) const;
#ifdef TOOLS_ENABLED
	Ref<Texture2D> get_editor_theme_icon(const String& p_name) const;
#endif // TOOLS_ENABLED

	bool has_theme_icon_override(const String& p_name) const;
	bool has_theme_stylebox_override(const String& p_name) const;
	bool has_theme_font_override(const String& p_name) const;
	bool has_theme_font_size_override(const String& p_name) const;
	bool has_theme_color_override(const String& p_name) const;
	bool has_theme_constant_override(const String& p_name) const;

	bool has_theme_icon(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_stylebox(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_font(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_font_size(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_color(
		const String& p_name, const String& p_theme_type = String()) const;
	bool has_theme_constant(
		const String& p_name, const String& p_theme_type = String()) const;

	float get_theme_default_base_scale() const;
	Ref<Font> get_theme_default_font() const;
	int get_theme_default_font_size() const;

	// Internationalization.

	void set_layout_direction(LayoutDirection p_direction);
	LayoutDirection get_layout_direction() const;
	virtual bool is_layout_rtl() const;

	void set_localize_numeral_system(bool p_enable);
	bool is_localizing_numeral_system() const;

#ifndef DISABLE_DEPRECATED
	void set_auto_translate(bool p_enable);
	bool is_auto_translating() const;
#endif // DISABLE_DEPRECATED

	void set_tooltip_auto_translate_mode(AutoTranslateMode p_mode);
	AutoTranslateMode get_tooltip_auto_translate_mode() const;
	virtual AutoTranslateMode get_tooltip_auto_translate_mode_at(const Vector2& p_at) const;

	// Extra properties.

	String get_tooltip_text() const;
	void set_tooltip_text(const String& text);
	String get_translation_context() const;
	void set_translation_context(const String& p_context);
	virtual Control* make_custom_tooltip(const String& p_text) const;

	virtual String accessibility_get_contextual_info() const;

	Control() { node_type_flags |= NODE_FLAG_CONTROL; }
	~Control() = default;
};

inline Control* node_as_control(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CONTROL)) ? static_cast<Control*>(p_node) : nullptr; }
inline const Control* node_as_control(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_CONTROL)) ? static_cast<const Control*>(p_node) : nullptr; }

// G = get_drag_data_fw, C = can_drop_data_fw, D = drop_data_fw, U = underscore
#define SET_DRAG_FORWARDING_CD(from, to)                                                           \
	from->set_drag_forwarding(Callable(), callable_mp(this, &to::can_drop_data_fw).bind(from),     \
		callable_mp(this, &to::drop_data_fw).bind(from));
#define SET_DRAG_FORWARDING_CDU(from, to)                                                          \
	from->set_drag_forwarding(Callable(), callable_mp(this, &to::_can_drop_data_fw).bind(from),    \
		callable_mp(this, &to::_drop_data_fw).bind(from));
#define SET_DRAG_FORWARDING_GCD(from, to)                                                          \
	from->set_drag_forwarding(callable_mp(this, &to::get_drag_data_fw).bind(from),                 \
		callable_mp(this, &to::can_drop_data_fw).bind(from),                                       \
		callable_mp(this, &to::drop_data_fw).bind(from));
#define SET_DRAG_FORWARDING_GCDU(from, to)                                                         \
	from->set_drag_forwarding(callable_mp(this, &to::_get_drag_data_fw).bind(from),                \
		callable_mp(this, &to::_can_drop_data_fw).bind(from),                                      \
		callable_mp(this, &to::_drop_data_fw).bind(from));

struct CollisionState2D;

class Node2D : public CanvasItem
{
	mutable MTFlag xform_dirty;
	mutable Point2 position;
	mutable real_t rotation = 0.0;
	mutable Size2 scale = Vector2(1, 1);
	mutable real_t skew = 0.0;

	Transform2D transform;

	_FORCE_INLINE_ bool _is_xform_dirty() const
	{
		return is_group_processing() ? xform_dirty.mt.is_set() : xform_dirty.st;
	}

	void _set_xform_dirty(bool p_dirty) const;

	void _update_transform();

	void _update_xform_values() const;

protected:
	void _notification(int p_notification);
	VOLTAIRE_NOTIFICATION(Node2D, CanvasItem)

public:
	void reparent(Node* p_parent, bool p_keep_global_transform);

	void set_position(const Point2& p_pos);
	void set_rotation(real_t p_radians);
	void set_rotation_degrees(real_t p_degrees);
	void set_skew(real_t p_radians);
	void set_scale(const Size2& p_scale);

	void rotate(real_t p_radians);
	void move_x(real_t p_delta, bool p_scaled = false);
	void move_y(real_t p_delta, bool p_scaled = false);
	void translate(const Vector2& p_amount);
	void global_translate(const Vector2& p_amount);
	void apply_scale(const Size2& p_amount);

	Point2 get_position() const;
	real_t get_rotation() const;
	real_t get_rotation_degrees() const;
	real_t get_skew() const;
	Size2 get_scale() const;

	Point2 get_global_position() const;
	real_t get_global_rotation() const;
	real_t get_global_rotation_degrees() const;
	real_t get_global_skew() const;
	Size2 get_global_scale() const;

	void set_transform(const Transform2D& p_transform);
	void set_global_transform(const Transform2D& p_transform);
	void set_global_position(const Point2& p_pos);
	void set_global_rotation(const real_t p_radians);
	void set_global_rotation_degrees(const real_t p_degrees);
	void set_global_skew(const real_t p_radians);
	void set_global_scale(const Size2& p_scale);

	void look_at(const Vector2& p_pos);
	real_t get_angle_to(const Vector2& p_pos) const;

	Point2 to_local(const Point2& p_global) const;
	Point2 to_global(const Point2& p_local) const;

	Transform2D get_relative_transform_to_parent(const Node* rp_parent) const;

	Transform2D get_transform() const override;

	virtual CollisionState2D* get_collision_state_2d() { return nullptr; }
	virtual const CollisionState2D* get_collision_state_2d() const { return nullptr; }

	Node2D() { node_type_flags |= NODE_FLAG_NODE_2D; }
};

inline Node2D* node_as_node_2d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_NODE_2D)) ? static_cast<Node2D*>(p_node) : nullptr; }
inline const Node2D* node_as_node_2d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_NODE_2D)) ? static_cast<const Node2D*>(p_node) : nullptr; }

class Camera2D : public Node2D
{
public:
	enum AnchorMode
	{
		ANCHOR_MODE_FIXED_TOP_LEFT,
		ANCHOR_MODE_DRAG_CENTER
	};

	enum Camera2DProcessCallback
	{
		CAMERA2D_PROCESS_PHYSICS,
		CAMERA2D_PROCESS_IDLE
	};

protected:
	Point2 camera_pos;
	Point2 smoothed_camera_pos;
	bool first = true;
	bool just_exited_tree = false;

	Viewport* custom_viewport = nullptr;
	Viewport* viewport = nullptr;

	String group_name;
	String canvas_group_name;
	RID canvas;
	Vector2 offset;
	Vector2 zoom = Vector2(1, 1);
	Vector2 zoom_scale = Vector2(1, 1);
	AnchorMode anchor_mode = ANCHOR_MODE_DRAG_CENTER;
	bool ignore_rotation = true;
	bool enabled = true;
	real_t position_smoothing_speed = 5.0;
	bool position_smoothing_enabled = false;

	real_t camera_angle = 0.0;
	real_t rotation_smoothing_speed = 5.0;
	bool rotation_smoothing_enabled = false;

	bool limit_enabled = true;
	int limit[4] = {-10000000, -10000000, 10000000, 10000000}; // Left, top, right, bottom.
	bool limit_smoothing_enabled = false;

	real_t drag_margin[4] = {0.2, 0.2, 0.2, 0.2};
	bool drag_horizontal_enabled = false;
	bool drag_vertical_enabled = false;
	real_t drag_horizontal_offset = 0.0;
	real_t drag_vertical_offset = 0.0;
	bool drag_horizontal_offset_changed = false;
	bool drag_vertical_offset_changed = false;

	Point2 camera_screen_center;
	bool _is_editing_in_editor() const;
	void _update_process_callback();
	void _update_scroll();

#ifdef TOOLS_ENABLED
	void _project_settings_changed();
#endif

	void _reset_just_exited() { just_exited_tree = false; }

	void _update_process_internal_for_smoothing();

	bool screen_drawing_enabled = true;
	bool limit_drawing_enabled = false;
	bool margin_drawing_enabled = false;

	Camera2DProcessCallback process_callback = CAMERA2D_PROCESS_IDLE;

public:
	using Node2DInterpolationData = Pair<Pair<Transform2D, Transform2D>, Pair<uint32_t, bool>>;

private:
	Node2DInterpolationData _interpolation_data = {{}, {UINT32_MAX, false}};

	void _ensure_update_interpolation_data();

	Size2 _get_camera_screen_size() const;

protected:
	virtual Transform2D get_camera_transform();


public:
	void set_limit_rect(const Rect2i& p_limit_rect);
	Rect2i get_limit_rect() const;

	void set_offset(const Vector2& p_offset);
	Vector2 get_offset() const;

	void set_anchor_mode(AnchorMode p_anchor_mode);
	AnchorMode get_anchor_mode() const;

	void set_ignore_rotation(bool p_ignore);
	bool is_ignoring_rotation() const;

	void set_limit_enabled(bool p_limit_enabled);
	bool is_limit_enabled() const;

	void set_limit(Side p_side, int p_limit);
	int get_limit(Side p_side) const;

	void set_limit_smoothing_enabled(bool p_enabled);
	bool is_limit_smoothing_enabled() const;

	void set_drag_horizontal_enabled(bool p_enabled);
	bool is_drag_horizontal_enabled() const;

	void set_drag_vertical_enabled(bool p_enabled);
	bool is_drag_vertical_enabled() const;

	void set_drag_margin(Side p_side, real_t p_drag_margin);
	real_t get_drag_margin(Side p_side) const;

	void set_drag_horizontal_offset(real_t p_offset);
	real_t get_drag_horizontal_offset() const;

	void set_drag_vertical_offset(real_t p_offset);
	real_t get_drag_vertical_offset() const;

	void set_position_smoothing_enabled(bool p_enabled);
	bool is_position_smoothing_enabled() const;

	void set_position_smoothing_speed(real_t p_speed);
	real_t get_position_smoothing_speed() const;

	void set_rotation_smoothing_speed(real_t p_speed);
	real_t get_rotation_smoothing_speed() const;

	void set_rotation_smoothing_enabled(bool p_enabled);
	bool is_rotation_smoothing_enabled() const;

	void set_process_callback(Camera2DProcessCallback p_mode);
	Camera2DProcessCallback get_process_callback() const;

	void set_enabled(bool p_enabled);
	bool is_enabled() const;

	void make_current();
	void clear_current();
	bool is_current() const;

	void set_zoom(const Vector2& p_zoom);
	Vector2 get_zoom() const;

	Point2 get_camera_screen_center() const;
	real_t get_screen_rotation() const;

	void set_custom_viewport(Node* p_viewport);
	Node* get_custom_viewport() const;

	Vector2 get_camera_position() const;
	void force_update_scroll();
	void reset_smoothing();
	void align();

	void set_screen_drawing_enabled(bool p_enabled);
	bool is_screen_drawing_enabled() const;

	void set_limit_drawing_enabled(bool p_enabled);
	bool is_limit_drawing_enabled() const;

	void set_margin_drawing_enabled(bool p_enabled);
	bool is_margin_drawing_enabled() const;

	Camera2D();
};

class AudioListener2D : public Node2D
{
private:
	bool current = false;

	friend class Viewport;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AudioListener2D, Node2D)

public:
	void make_current();
	void clear_current();
	bool is_current() const;

	AudioListener2D();
};

struct AudioFrame;
class AudioStream;
class AudioStreamPlayback;
class AudioStreamPlayerInternal;

class AudioStreamPlayer2D : public Node2D
{
private:
	enum
	{
		MAX_OUTPUTS = 8,
		MAX_INTERSECT_AREAS = 32

	};

	AudioStreamPlayerInternal* internal = nullptr;

	SafeNumeric<float> setplay{-1.0};
	Ref<AudioStreamPlayback> setplayback;

	Vector<AudioFrame> volume_vector;

	uint64_t last_mix_count = -1;
	bool force_update_panning = false;

	AudioServer::PlaybackType playback_type = AudioServer::PlaybackType::PLAYBACK_TYPE_DEFAULT;

	void _set_playing(bool p_enable);
	bool _is_active() const;

	String _get_actual_bus();
	void _update_panning();

	static void _listener_changed_cb(void* self)
	{
		reinterpret_cast<AudioStreamPlayer2D*>(self)->force_update_panning = true;
	}

	uint32_t area_mask = 0;

	float max_distance = 2000.0;
	float attenuation = 1.0;

	float panning_strength = 1.0f;
	float cached_global_panning_strength = 0.5f;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AudioStreamPlayer2D, Node2D)

#ifndef DISABLE_DEPRECATED
	bool _is_autoplay_enabled_bind_compat_86907();
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	void set_stream(Ref<AudioStream> p_stream);
	Ref<AudioStream> get_stream() const;

	void set_volume_db(float p_volume);
	float get_volume_db() const;

	void set_volume_linear(float p_volume);
	float get_volume_linear() const;

	void set_pitch_scale(float p_pitch_scale);
	float get_pitch_scale() const;

	void play(float p_from_pos = 0.0);
	void seek(float p_seconds);
	void stop();
	bool is_playing() const;
	float get_playback_position();

	void set_bus(const String& p_bus);
	String get_bus() const;

	void set_autoplay(bool p_enable);
	bool is_autoplay_enabled() const;

	void set_max_distance(float p_pixels);
	float get_max_distance() const;

	void set_attenuation(float p_curve);
	float get_attenuation() const;

	void set_area_mask(uint32_t p_mask);
	uint32_t get_area_mask() const;

	void set_stream_paused(bool p_pause);
	bool get_stream_paused() const;

	void set_max_polyphony(int p_max_polyphony);
	int get_max_polyphony() const;

	void set_panning_strength(float p_panning_strength);
	float get_panning_strength() const;

	bool has_stream_playback();
	Ref<AudioStreamPlayback> get_stream_playback();

	AudioServer::PlaybackType get_playback_type() const;
	void set_playback_type(AudioServer::PlaybackType p_playback_type);

	AudioStreamPlayer2D();
	~AudioStreamPlayer2D();
};

class CanvasGroup : public Node2D
{
	real_t fit_margin = 10.0;
	real_t clear_margin = 10.0;
	bool use_mipmaps = false;

protected:

public:
	void set_fit_margin(real_t p_fit_margin);
	real_t get_fit_margin() const;

	void set_clear_margin(real_t p_clear_margin);
	real_t get_clear_margin() const;

	void set_use_mipmaps(bool p_use_mipmaps);
	bool is_using_mipmaps() const;

	virtual PackedStringArray get_configuration_warnings() const override;

	CanvasGroup();
	~CanvasGroup();
};

class Viewport;

class VisibleOnScreenNotifier2D : public Node2D
{
public:
	enum EnableMode
	{
		ENABLE_MODE_INHERIT,
		ENABLE_MODE_ALWAYS,
		ENABLE_MODE_WHEN_PAUSED,
	};

private:
	Rect2 rect;
	bool show_rect = true;
	bool on_screen = false;
	bool enabler_enabled = false;
	EnableMode enable_mode = ENABLE_MODE_INHERIT;
	NodePath enable_node_path = NodePath("..");

	void _visibility_enter();
	void _visibility_exit();
	void _update_enable_mode(bool p_enable);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(VisibleOnScreenNotifier2D, Node2D)

public:
#ifdef TOOLS_ENABLED
	virtual Vector2 _edit_get_minimum_size() const override { return Vector2(); }
	virtual void _edit_set_rect(const Rect2& p_edit_rect) override;
#endif // TOOLS_ENABLED

#ifdef DEBUG_ENABLED
	virtual Rect2 _edit_get_rect() const override;
	virtual bool _edit_use_rect() const override;
#endif // DEBUG_ENABLED

	void set_rect(const Rect2& p_rect);
	Rect2 get_rect() const;

	void set_show_rect(bool p_show_rect);
	bool is_showing_rect() const;

	bool is_on_screen() const;

	void set_enabler_enabled(bool p_enabled);
	bool is_enabler_enabled() const { return enabler_enabled; }

	void set_enable_mode(EnableMode p_mode);
	EnableMode get_enable_mode() const { return enable_mode; }

	void set_enable_node_path(const NodePath& p_path);
	NodePath get_enable_node_path() const { return enable_node_path; }

	VisibleOnScreenNotifier2D(bool p_enabler = false);
};

#include "core/string/ustring.hh"
#include "core/io/ip.hh"
#include "core/io/ip.hh"

class Shape2D : public Resource
{
public:
	enum ShapeType
	{
		SHAPE_WORLD_BOUNDARY,
		SHAPE_SEPARATION_RAY,
		SHAPE_SEGMENT,
		SHAPE_CIRCLE,
		SHAPE_RECTANGLE,
		SHAPE_CAPSULE,
		SHAPE_CONVEX_POLYGON,
		SHAPE_CONCAVE_POLYGON,
	};

private:
	ShapeType shape_type = SHAPE_RECTANGLE;
	RID shape;
	real_t custom_bias = 0.0;

	// World boundary parameters
	Vector2 normal = Vector2(0, -1);
	real_t distance = 0.0;

	// Separation ray parameters
	real_t length = 20.0;
	bool slide_on_slope = false;

	// Segment parameters
	Vector2 a;
	Vector2 b = Vector2(0, 10);

	// Circle / Capsule parameters
	real_t radius = 10.0;
	real_t height = 30.0;

	// Rectangle parameters
	Size2 size = Size2(20, 20);

	// Convex polygon parameters
	Vector<Vector2> points;

	// Concave polygon parameters
	Vector<Vector2> segments;

	static RID _create_shape_rid(ShapeType p_type);
	void _update_shape();
	Vector<Vector2> _get_capsule_points() const;

public:
	ShapeType get_shape_type() const { return shape_type; }
	void set_shape_type(ShapeType p_type);

	// World boundary
	void set_normal(const Vector2& p_normal);
	Vector2 get_normal() const;
	void set_distance(real_t p_distance);
	real_t get_distance() const;

	// Separation ray
	void set_length(real_t p_length);
	real_t get_length() const;
	void set_slide_on_slope(bool p_active);
	bool get_slide_on_slope() const;

	// Segment
	void set_a(const Vector2& p_a);
	Vector2 get_a() const;
	void set_b(const Vector2& p_b);
	Vector2 get_b() const;

	// Circle / Capsule
	void set_radius(real_t p_radius);
	real_t get_radius() const;
	void set_height(real_t p_height);
	real_t get_height() const;
	void set_mid_height(real_t p_mid_height);
	real_t get_mid_height() const;

	// Rectangle
	void set_size(const Size2& p_size);
	Size2 get_size() const;

	// Convex polygon
	void set_point_cloud(const Vector<Vector2>& p_points);
	void set_points(const Vector<Vector2>& p_points);
	Vector<Vector2> get_points() const;

	// Concave polygon
	void set_segments(const Vector<Vector2>& p_segments);
	Vector<Vector2> get_segments() const;

	bool _edit_is_selected_on_click(const Point2& p_point, double p_tolerance) const;

	void set_custom_solver_bias(real_t p_bias);
	real_t get_custom_solver_bias() const;

	bool collide_with_motion(const Transform2D& p_local_xform, const Vector2& p_local_motion,
		Shape2D* rp_shape, const Transform2D& p_shape_xform,
		const Vector2& p_shape_motion);
	bool collide(const Transform2D& p_local_xform, Shape2D* rp_shape,
		const Transform2D& p_shape_xform);

	PackedVector2Array collide_with_motion_and_get_contacts(const Transform2D& p_local_xform,
		const Vector2& p_local_motion, Shape2D* rp_shape,
		const Transform2D& p_shape_xform, const Vector2& p_shape_motion);
	PackedVector2Array collide_and_get_contacts(const Transform2D& p_local_xform,
		Shape2D* rp_shape, const Transform2D& p_shape_xform);

	void draw(const RID& p_to_rid, const Color& p_color);
	Rect2 get_rect() const;

	/// Returns the radius of a circle that fully encloses this shape.
	real_t get_enclosing_radius() const;
	virtual RID get_rid() const override;

	static bool is_collision_outline_enabled();

	Shape2D(ShapeType p_type = SHAPE_RECTANGLE);
	~Shape2D();
};
#include "core/io/ip.hh"

#ifndef PHYSICS_3D_DISABLED
#include "core/io/ip.hh"

class Image;
class Material;

class Shape3D : public Resource
{
public:
	enum ShapeType
	{
		SHAPE_WORLD_BOUNDARY,
		SHAPE_SEPARATION_RAY,
		SHAPE_SPHERE,
		SHAPE_BOX,
		SHAPE_CAPSULE,
		SHAPE_CYLINDER,
		SHAPE_CONVEX_POLYGON,
		SHAPE_CONCAVE_POLYGON,
		SHAPE_HEIGHTMAP,
	};

private:
	using DrawEdge = Pair<Vector3, Vector3>;
	static DrawEdge make_draw_edge(Vector3 a, Vector3 b)
	{
		if (a < b) {
			SWAP(a, b);
		}
		return DrawEdge(a, b);
	}

	ShapeType shape_type = SHAPE_BOX;
	RID shape;
	real_t custom_bias = 0.0;
	real_t margin = 0.04;

	Ref<Mesh> debug_mesh_cache;

	// Not wrapped in `#ifdef DEBUG_ENABLED` as it is used for rendering.
	Color debug_color = Color(0.0, 0.0, 0.0, 0.0);
	bool debug_fill = true;
#ifdef DEBUG_ENABLED
	bool debug_properties_edited = false;
#endif // DEBUG_ENABLED

	// World boundary parameters
	Plane plane = Plane(0, 1, 0, 0);

	// Separation ray parameters
	float length = 1.0f;
	bool slide_on_slope = false;

	// Sphere / Capsule / Cylinder parameters
	float radius = 0.5f;
	float height = 2.0f;

	// Box parameters
	Vector3 size = Vector3(1, 1, 1);

	// Convex polygon parameters
	Vector<Vector3> points;

	// Concave polygon parameters
	Vector<Vector3> faces;
	bool backface_collision = false;

	// Heightmap parameters
	int map_width = 2;
	int map_depth = 2;
	Vector<real_t> map_data;
	real_t min_height = 0.0;
	real_t max_height = 0.0;

	static RID _create_shape_rid(ShapeType p_type);
	void _ensure_heightmap_initialized();
	void _update_shape();

public:
	ShapeType get_shape_type() const { return shape_type; }
	void set_shape_type(ShapeType p_type);

	virtual RID get_rid() const override { return shape; }

	// World boundary
	void set_plane(const Plane& p_plane);
	const Plane& get_plane() const;

	// Separation ray
	void set_length(float p_length);
	float get_length() const;
	void set_slide_on_slope(bool p_active);
	bool get_slide_on_slope() const;

	// Sphere / Capsule / Cylinder
	void set_radius(float p_radius);
	float get_radius() const;
	void set_height(float p_height);
	float get_height() const;
	void set_mid_height(real_t p_mid_height);
	real_t get_mid_height() const;

	// Box
	void set_size(const Vector3& p_size);
	Vector3 get_size() const;

	// Convex polygon
	void set_points(const Vector<Vector3>& p_points);
	Vector<Vector3> get_points() const;

	// Concave polygon
	void set_faces(const Vector<Vector3>& p_faces);
	Vector<Vector3> get_faces() const;
	void set_backface_collision_enabled(bool p_enabled);
	bool is_backface_collision_enabled() const;

	// Heightmap
	void set_map_width(int p_new);
	int get_map_width() const;
	void set_map_depth(int p_new);
	int get_map_depth() const;
	void set_map_data(Vector<real_t> p_new);
	Vector<real_t> get_map_data() const;
	real_t get_min_height() const;
	real_t get_max_height() const;
	void update_map_data_from_image(
		const Ref<Image>& p_image, real_t p_height_min, real_t p_height_max);

	Ref<Mesh> get_debug_mesh();
	Vector<Vector3> get_debug_mesh_lines() const;
	Ref<Mesh> get_debug_arraymesh_faces(const Color& p_modulate) const;
	/// Returns the radius of a sphere that fully encloses this shape.
	real_t get_enclosing_radius() const;

	void add_vertices_to_array(Vector<Vector3>& array, const Transform3D& p_xform);

	void set_custom_solver_bias(real_t p_bias);
	real_t get_custom_solver_bias() const;

	real_t get_margin() const;
	void set_margin(real_t p_margin);

	void set_debug_color(const Color& p_color);
	Color get_debug_color() const;

	void set_debug_fill(bool p_fill);
	bool get_debug_fill() const;

#ifdef DEBUG_ENABLED
	_FORCE_INLINE_ bool are_debug_properties_edited() const { return debug_properties_edited; }
#endif // DEBUG_ENABLED

	Shape3D(ShapeType p_type = SHAPE_BOX);
	~Shape3D();
};

class Shape3D;
#endif // PHYSICS_3D_DISABLED
class MeshConvexDecompositionSettings;

class Mesh final : public Resource
{
public:
	enum Kind
	{
		KIND_ARRAY = 0,
		KIND_PRIMITIVE,
		KIND_IMMEDIATE,
		KIND_PLACEHOLDER,
	};

	enum PrimitiveType
	{
		PRIMITIVE_POINTS = RSE::PRIMITIVE_POINTS,
		PRIMITIVE_LINES = RSE::PRIMITIVE_LINES,
		PRIMITIVE_LINE_STRIP = RSE::PRIMITIVE_LINE_STRIP,
		PRIMITIVE_TRIANGLES = RSE::PRIMITIVE_TRIANGLES,
		PRIMITIVE_TRIANGLE_STRIP = RSE::PRIMITIVE_TRIANGLE_STRIP,
		PRIMITIVE_MAX = RSE::PRIMITIVE_MAX,
	};

	enum
	{
		NO_INDEX_ARRAY = RSE::NO_INDEX_ARRAY,
		ARRAY_WEIGHTS_SIZE = RSE::ARRAY_WEIGHTS_SIZE
	};

	enum BlendShapeMode
	{
		BLEND_SHAPE_MODE_NORMALIZED = RSE::BLEND_SHAPE_MODE_NORMALIZED,
		BLEND_SHAPE_MODE_RELATIVE = RSE::BLEND_SHAPE_MODE_RELATIVE,
	};

	enum ArrayType
	{
		ARRAY_VERTEX = RSE::ARRAY_VERTEX,
		ARRAY_NORMAL = RSE::ARRAY_NORMAL,
		ARRAY_TANGENT = RSE::ARRAY_TANGENT,
		ARRAY_COLOR = RSE::ARRAY_COLOR,
		ARRAY_TEX_UV = RSE::ARRAY_TEX_UV,
		ARRAY_TEX_UV2 = RSE::ARRAY_TEX_UV2,
		ARRAY_CUSTOM0 = RSE::ARRAY_CUSTOM0,
		ARRAY_CUSTOM1 = RSE::ARRAY_CUSTOM1,
		ARRAY_CUSTOM2 = RSE::ARRAY_CUSTOM2,
		ARRAY_CUSTOM3 = RSE::ARRAY_CUSTOM3,
		ARRAY_BONES = RSE::ARRAY_BONES,
		ARRAY_WEIGHTS = RSE::ARRAY_WEIGHTS,
		ARRAY_INDEX = RSE::ARRAY_INDEX,
		ARRAY_MAX = RSE::ARRAY_MAX
	};

	enum ArrayCustomFormat
	{
		ARRAY_CUSTOM_RGBA8_UNORM = RSE::ARRAY_CUSTOM_RGBA8_UNORM,
		ARRAY_CUSTOM_RGBA8_SNORM = RSE::ARRAY_CUSTOM_RGBA8_SNORM,
		ARRAY_CUSTOM_RG_HALF = RSE::ARRAY_CUSTOM_RG_HALF,
		ARRAY_CUSTOM_RGBA_HALF = RSE::ARRAY_CUSTOM_RGBA_HALF,
		ARRAY_CUSTOM_R_FLOAT = RSE::ARRAY_CUSTOM_R_FLOAT,
		ARRAY_CUSTOM_RG_FLOAT = RSE::ARRAY_CUSTOM_RG_FLOAT,
		ARRAY_CUSTOM_RGB_FLOAT = RSE::ARRAY_CUSTOM_RGB_FLOAT,
		ARRAY_CUSTOM_RGBA_FLOAT = RSE::ARRAY_CUSTOM_RGBA_FLOAT,
		ARRAY_CUSTOM_MAX = RSE::ARRAY_CUSTOM_MAX
	};

	enum ArrayFormat : uint64_t
	{
		ARRAY_FORMAT_VERTEX = RSE::ARRAY_FORMAT_VERTEX,
		ARRAY_FORMAT_NORMAL = RSE::ARRAY_FORMAT_NORMAL,
		ARRAY_FORMAT_TANGENT = RSE::ARRAY_FORMAT_TANGENT,
		ARRAY_FORMAT_COLOR = RSE::ARRAY_FORMAT_COLOR,
		ARRAY_FORMAT_TEX_UV = RSE::ARRAY_FORMAT_TEX_UV,
		ARRAY_FORMAT_TEX_UV2 = RSE::ARRAY_FORMAT_TEX_UV2,
		ARRAY_FORMAT_CUSTOM0 = RSE::ARRAY_FORMAT_CUSTOM0,
		ARRAY_FORMAT_CUSTOM1 = RSE::ARRAY_FORMAT_CUSTOM1,
		ARRAY_FORMAT_CUSTOM2 = RSE::ARRAY_FORMAT_CUSTOM2,
		ARRAY_FORMAT_CUSTOM3 = RSE::ARRAY_FORMAT_CUSTOM3,
		ARRAY_FORMAT_BONES = RSE::ARRAY_FORMAT_BONES,
		ARRAY_FORMAT_WEIGHTS = RSE::ARRAY_FORMAT_WEIGHTS,
		ARRAY_FORMAT_INDEX = RSE::ARRAY_FORMAT_INDEX,

		ARRAY_FORMAT_BLEND_SHAPE_MASK = RSE::ARRAY_FORMAT_BLEND_SHAPE_MASK,

		ARRAY_FORMAT_CUSTOM_BASE = RSE::ARRAY_FORMAT_CUSTOM_BASE,
		ARRAY_FORMAT_CUSTOM_BITS = RSE::ARRAY_FORMAT_CUSTOM_BITS,
		ARRAY_FORMAT_CUSTOM0_SHIFT = RSE::ARRAY_FORMAT_CUSTOM0_SHIFT,
		ARRAY_FORMAT_CUSTOM1_SHIFT = RSE::ARRAY_FORMAT_CUSTOM1_SHIFT,
		ARRAY_FORMAT_CUSTOM2_SHIFT = RSE::ARRAY_FORMAT_CUSTOM2_SHIFT,
		ARRAY_FORMAT_CUSTOM3_SHIFT = RSE::ARRAY_FORMAT_CUSTOM3_SHIFT,

		ARRAY_FORMAT_CUSTOM_MASK = RSE::ARRAY_FORMAT_CUSTOM_MASK,
		ARRAY_COMPRESS_FLAGS_BASE = RSE::ARRAY_COMPRESS_FLAGS_BASE,

		ARRAY_FLAG_USE_2D_VERTICES = RSE::ARRAY_FLAG_USE_2D_VERTICES,
		ARRAY_FLAG_USE_DYNAMIC_UPDATE = RSE::ARRAY_FLAG_USE_DYNAMIC_UPDATE,
		ARRAY_FLAG_USE_8_BONE_WEIGHTS = RSE::ARRAY_FLAG_USE_8_BONE_WEIGHTS,

		ARRAY_FLAG_USES_EMPTY_VERTEX_ARRAY = RSE::ARRAY_FLAG_USES_EMPTY_VERTEX_ARRAY,
		ARRAY_FLAG_COMPRESS_ATTRIBUTES = RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES,
		ARRAY_FLAG_USE_STORAGE_BUFFER = RSE::ARRAY_FLAG_USE_STORAGE_BUFFER,

		ARRAY_FLAG_FORMAT_VERSION_BASE = RSE::ARRAY_FLAG_FORMAT_VERSION_BASE,
		ARRAY_FLAG_FORMAT_VERSION_SHIFT = RSE::ARRAY_FLAG_FORMAT_VERSION_SHIFT,
		ARRAY_FLAG_FORMAT_VERSION_1 = RSE::ARRAY_FLAG_FORMAT_VERSION_1,
		ARRAY_FLAG_FORMAT_VERSION_2 = (uint64_t)RSE::ARRAY_FLAG_FORMAT_VERSION_2,
		ARRAY_FLAG_FORMAT_CURRENT_VERSION = (uint64_t)RSE::ARRAY_FLAG_FORMAT_CURRENT_VERSION,
		ARRAY_FLAG_FORMAT_VERSION_MASK = RSE::ARRAY_FLAG_FORMAT_VERSION_MASK,
	};

	enum MeshType
	{
		MESH_BOX,
		MESH_CAPSULE,
		MESH_CYLINDER,
		MESH_PLANE,
		MESH_QUAD,
		MESH_PRISM,
		MESH_SPHERE,
		MESH_TORUS,
		MESH_POINT,
		MESH_TUBE_TRAIL,
		MESH_RIBBON_TRAIL,
		MESH_TEXT,
	};

	enum Orientation
	{
		FACE_X,
		FACE_Y,
		FACE_Z,
	};

	enum RibbonShape
	{
		SHAPE_FLAT,
		SHAPE_CROSS,
	};

	// Multi-surface vertex-array mesh state (KIND_ARRAY).
	struct ArrayData
	{
		struct Surface
		{
			uint64_t format = 0;
			int array_length = 0;
			int index_array_length = 0;
			PrimitiveType primitive = PRIMITIVE_TRIANGLES;
			String name;
			AABB aabb;
			Ref<Material> material;
			bool is_2d = false;
		};

		Ref<Mesh> shadow_mesh;
		Vector<Surface> surfaces;
		mutable RID mesh;
		AABB aabb;
		BlendShapeMode blend_shape_mode = BLEND_SHAPE_MODE_RELATIVE;
		Vector<String> blend_shapes;
		AABB custom_aabb;
		bool surface_index_0 = false;
	};

	// Lightweight placeholder mesh state (KIND_PLACEHOLDER).
	struct PlaceholderData
	{
		RID rid;
		AABB aabb;
	};

	// Immediate-mode dynamic geometry mesh state (KIND_IMMEDIATE).
	struct ImmediateData
	{
		struct Surface
		{
			PrimitiveType primitive = PRIMITIVE_POINTS;
			Ref<Material> material;
			bool vertex_2d = false;
			int array_len = 0;
			uint64_t format = 0;
			AABB aabb;
		};

		RID mesh;
		bool uses_colors = false;
		bool uses_normals = false;
		bool uses_tangents = false;
		bool uses_uvs = false;
		bool uses_uv2s = false;

		Color current_color;
		Vector3 current_normal;
		Plane current_tangent;
		Vector2 current_uv;
		Vector2 current_uv2;

		LocalVector<Color> colors;
		LocalVector<Vector3> normals;
		LocalVector<Plane> tangents;
		LocalVector<Vector2> uvs;
		LocalVector<Vector2> uv2s;
		LocalVector<Vector3> vertices;

		LocalVector<Surface> surfaces;
		bool surface_active = false;
		Surface active_surface_data;

		Vector<uint8_t> surface_vertex_create_cache;
		Vector<uint8_t> surface_attribute_create_cache;
	};

	// 3D extruded text state for KIND_PRIMITIVE (MESH_TEXT).
	struct TextMeshState
	{
		RID text_rid;
		Vector<RID> lines_rid;
		String text;
		String xl_text;
		int font_size = 16;
		Ref<Font> font_override;
		TextServer::AutowrapMode autowrap_mode = TextServer::AUTOWRAP_OFF;
		uint32_t jst_flags = TextServer::JUSTIFICATION_WORD_BOUND |
							 TextServer::JUSTIFICATION_KASHIDA |
							 TextServer::JUSTIFICATION_SKIP_LAST_LINE |
							 TextServer::JUSTIFICATION_DO_NOT_SKIP_SINGLE_LINE;
		float width = 500.0f;
		float line_spacing = 0.0f;
		Point2 lbl_offset;
		HorizontalAlignment horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER;
		VerticalAlignment vertical_alignment = VERTICAL_ALIGNMENT_CENTER;
		bool uppercase = false;
		String language;
		TextServer::Direction direction = TextServer::DIRECTION_AUTO;
		TextServer::StructuredTextParser st_parser = TextServer::STRUCTURED_TEXT_DEFAULT;
		real_t depth = 0.05;
		real_t pixel_size = 0.01;
		real_t curve_step = 0.5;
		bool dirty_lines = true;
		bool dirty_text = true;
		bool dirty_font = true;
		bool dirty_cache = true;
	};

	// Parameterized procedural primitive mesh state (KIND_PRIMITIVE).
	struct PrimitiveData
	{
		MeshType mesh_type = MESH_BOX;
		RID mesh;
		mutable AABB aabb;
		AABB custom_aabb;
		mutable int array_len = 0;
		mutable int index_array_len = 0;
		Ref<Material> material;
		bool flip_faces = false;
		bool add_uv2 = false;
		float uv2_padding = 2.0f;
		mutable bool pending_request = true;
		PrimitiveType primitive_type = PRIMITIVE_TRIANGLES;
		float texel_size = 0.2f;

		Vector3 box_prism_size = Vector3(1.0f, 1.0f, 1.0f);
		float box_prism_left_to_right = 0.5f;
		int box_prism_subdivide_w = 0;
		int box_prism_subdivide_h = 0;
		int box_prism_subdivide_d = 0;
		Size2 plane_size = Size2(2.0f, 2.0f);
		Vector3 plane_center_offset;
		Orientation plane_orientation = FACE_Y;
		float radial_radius = 0.5f;
		float radial_top_radius = 0.5f;
		float radial_bottom_radius = 0.5f;
		float radial_inner_radius = 0.5f;
		float radial_outer_radius = 1.0f;
		float radial_height = 2.0f;
		int radial_radial_segments = 64;
		int radial_rings = 8;
		int radial_ring_segments = 32;
		bool radial_cap_top = true;
		bool radial_cap_bottom = true;
		bool radial_is_hemisphere = false;
		float trail_ribbon_size = 1.0f;
		int trail_radial_steps = 8;
		int trail_sections = 5;
		float trail_section_length = 0.2f;
		int trail_section_rings = 3;
		int trail_section_segments = 3;
		RibbonShape trail_ribbon_shape = SHAPE_CROSS;
		Ref<Curve> trail_curve;
		TextMeshState* text_state = nullptr;
	};

private:
	Kind kind = KIND_ARRAY;
	ArrayData* array_data = nullptr;
	PlaceholderData* placeholder_data = nullptr;
	ImmediateData* imm_data = nullptr;
	PrimitiveData* prim_data = nullptr;

	mutable Ref<TriangleMesh> triangle_mesh;				   // cached
	mutable Vector<Ref<TriangleMesh>> surface_triangle_meshes; // cached
	mutable Vector<Vector3> debug_lines;
	Size2i lightmap_size_hint;

	Vector<Vector3> _get_faces() const;

	// KIND_ARRAY helpers
	PackedStringArray _get_blend_shape_names() const;
	void _set_blend_shape_names(const PackedStringArray& p_names);
	_FORCE_INLINE_ void _create_if_empty() const;
	void _recompute_aabb();

	// KIND_PRIMITIVE helpers
	void _apply_mesh_type_defaults(MeshType p_type);
	TextMeshState& _ensure_text_state();
	const TextMeshState& _get_text_state() const;
	Vector2 get_uv2_scale(Vector2 p_margin_scale = Vector2(1.0f, 1.0f)) const;
	float get_lightmap_texel_size() const;
	void _update_primitive() const;
	void _update_lightmap_size();
	void _on_settings_changed();
	void _curve_changed();
	void _font_changed();

public:
	Kind get_mesh_kind() const { return kind; }

	RID get_rid() const override;
	void reset_state() override;
	void reload_from_file() override;

	int get_surface_count() const;
	int surface_get_array_len(int p_idx) const;
	int surface_get_array_index_len(int p_idx) const;
	uint32_t surface_get_format(int p_idx) const;
	PrimitiveType surface_get_primitive_type(int p_idx) const;
	void surface_set_material(int p_idx, const Ref<Material>& p_material);
	Ref<Material> surface_get_material(int p_idx) const;
	int get_blend_shape_count() const;
	String get_blend_shape_name(int p_index) const;
	void set_blend_shape_name(int p_index, const String& p_name);
	AABB get_aabb() const;

	Vector<Face3> get_faces() const;
	Vector<Face3> get_surface_faces(int p_surface) const;
	Ref<TriangleMesh> generate_triangle_mesh() const;
	Ref<TriangleMesh> generate_surface_triangle_mesh(int p_surface) const;
	void generate_debug_mesh_lines(Vector<Vector3>& r_lines);
	void generate_debug_mesh_indices(Vector<Vector3>& r_points);

	Ref<Mesh> create_outline(float p_margin) const;

	void set_lightmap_size_hint(const Size2i& p_size);
	Size2i get_lightmap_size_hint() const;
	void clear_cache() const;

#ifndef PHYSICS_3D_DISABLED
	typedef Vector<Vector<Vector3>> (*ConvexDecompositionFunc)(const real_t* p_vertices,
		int p_vertex_count, const uint32_t* p_triangles, int p_triangle_count,
		const Ref<MeshConvexDecompositionSettings>& p_settings,
		Vector<Vector<uint32_t>>* r_convex_indices);

	static ConvexDecompositionFunc convex_decomposition_function;

	Vector<Ref<Shape3D>> convex_decompose(
		const Ref<MeshConvexDecompositionSettings>& p_settings) const;
	Ref<Shape3D> create_convex_shape(bool p_clean = true, bool p_simplify = false) const;
	Ref<Shape3D> create_trimesh_shape() const;
#endif // PHYSICS_3D_DISABLED

	int get_builtin_bind_pose_count() const;
	Transform3D get_builtin_bind_pose(int p_index) const;
	Ref<Resource> create_placeholder() const;

	// Shared KIND_ARRAY & KIND_IMMEDIATE API
	void clear_surfaces();

	// Shared KIND_ARRAY & KIND_PRIMITIVE API
	void set_custom_aabb(const AABB& p_custom);
	AABB get_custom_aabb() const;

	// KIND_ARRAY API
	void add_surface(uint32_t p_format, PrimitiveType p_primitive,
		const Vector<uint8_t>& p_array, const Vector<uint8_t>& p_attribute_array,
		const Vector<uint8_t>& p_skin_array, int p_vertex_count,
		const Vector<uint8_t>& p_index_array, int p_index_count, const AABB& p_aabb,
		const Vector<uint8_t>& p_blend_shape_data = Vector<uint8_t>(),
		const Vector<AABB>& p_bone_aabbs = Vector<AABB>(),
		const Vector<RenderingServerTypes::SurfaceData::LOD>& p_lods =
			Vector<RenderingServerTypes::SurfaceData::LOD>(),
		const Vector4 p_uv_scale = Vector4());

	void add_blend_shape(const String& p_name);
	void clear_blend_shapes();
	void set_blend_shape_mode(BlendShapeMode p_mode);
	BlendShapeMode get_blend_shape_mode() const;

	void surface_update_vertex_region(int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	void surface_update_attribute_region(
		int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	void surface_update_skin_region(int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	void surface_remove(int p_surface);
	void surface_set_custom_aabb(int p_idx, const AABB& p_aabb);
	int surface_find_by_name(const String& p_name) const;
	void surface_set_name(int p_idx, const String& p_name);
	String surface_get_name(int p_idx) const;

	void regen_normal_maps();
	Error lightmap_unwrap(
		const Transform3D& p_base_transform = Transform3D(), float p_texel_size = 0.05);
	Error lightmap_unwrap_cached(const Transform3D& p_base_transform, float p_texel_size,
		const Vector<uint8_t>& p_src_cache, Vector<uint8_t>& r_dst_cache,
		bool p_generate_cache = true);

	void set_shadow_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_shadow_mesh() const;

	// KIND_PLACEHOLDER API
	void set_aabb(const AABB& p_aabb);

	// KIND_IMMEDIATE API
	void surface_begin(
		PrimitiveType p_primitive, const Ref<Material>& p_material = Ref<Material>());
	void surface_set_color(const Color& p_color);
	void surface_set_normal(const Vector3& p_normal);
	void surface_set_tangent(const Plane& p_tangent);
	void surface_set_uv(const Vector2& p_uv);
	void surface_set_uv2(const Vector2& p_uv2);
	void surface_add_vertex(const Vector3& p_vertex);
	void surface_add_vertex_2d(const Vector2& p_vertex);
	void surface_end();

	// KIND_PRIMITIVE API
	void set_mesh_type(MeshType p_type);
	MeshType get_mesh_type() const { return prim_data ? prim_data->mesh_type : MESH_BOX; }

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;
	void set_flip_faces(bool p_enable);
	bool get_flip_faces() const;
	void set_add_uv2(bool p_enable);
	bool get_add_uv2() const { return prim_data ? prim_data->add_uv2 : false; }
	void set_uv2_padding(float p_padding);
	float get_uv2_padding() const { return prim_data ? prim_data->uv2_padding : 2.0f; }
	void request_update();

	void set_size(const Vector3& p_size);
	Vector3 get_size() const;
	void set_plane_size(const Size2& p_size);
	Size2 get_plane_size() const;
	void set_size(const Size2& p_size) { set_plane_size(p_size); }
	void set_subdivide_width(int p_divisions);
	int get_subdivide_width() const;
	void set_subdivide_height(int p_divisions);
	int get_subdivide_height() const;
	void set_subdivide_depth(int p_divisions);
	int get_subdivide_depth() const;
	void set_center_offset(const Vector3& p_offset);
	Vector3 get_center_offset() const;
	void set_orientation(Orientation p_orientation);
	Orientation get_orientation() const;
	void set_left_to_right(float p_left_to_right);
	float get_left_to_right() const;

	void set_radius(float p_radius);
	float get_radius() const;
	void set_top_radius(float p_radius);
	float get_top_radius() const;
	void set_bottom_radius(float p_radius);
	float get_bottom_radius() const;
	void set_inner_radius(float p_inner_radius);
	float get_inner_radius() const;
	void set_outer_radius(float p_outer_radius);
	float get_outer_radius() const;
	void set_height(float p_height);
	float get_height() const;
	void set_radial_segments(int p_segments);
	int get_radial_segments() const;
	void set_rings(int p_rings);
	int get_rings() const;
	void set_ring_segments(int p_ring_segments);
	int get_ring_segments() const;
	void set_cap_top(bool p_cap_top);
	bool is_cap_top() const;
	void set_cap_bottom(bool p_cap_bottom);
	bool is_cap_bottom() const;
	void set_is_hemisphere(bool p_is_hemisphere);
	bool get_is_hemisphere() const;

	void set_radial_steps(int p_radial_steps);
	int get_radial_steps() const;
	void set_sections(int p_sections);
	int get_sections() const;
	void set_section_length(float p_section_length);
	float get_section_length() const;
	void set_section_rings(int p_section_rings);
	int get_section_rings() const;
	void set_section_segments(int p_section_segments);
	int get_section_segments() const;
	void set_ribbon_size(float p_size);
	float get_ribbon_size() const;
	void set_ribbon_shape(RibbonShape p_shape);
	RibbonShape get_ribbon_shape() const;
	void set_shape(RibbonShape p_shape) { set_ribbon_shape(p_shape); }
	RibbonShape get_shape() const { return get_ribbon_shape(); }
	void set_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_curve() const;

	void set_horizontal_alignment(HorizontalAlignment p_alignment);
	HorizontalAlignment get_horizontal_alignment() const;
	void set_vertical_alignment(VerticalAlignment p_alignment);
	VerticalAlignment get_vertical_alignment() const;
	void set_text(const String& p_string);
	String get_text() const;
	void set_font(const Ref<Font>& p_font);
	Ref<Font> get_font() const;
	Ref<Font> _get_font_or_default() const;
	void set_font_size(int p_size);
	int get_font_size() const;
	void set_line_spacing(float p_line_spacing);
	float get_line_spacing() const;
	void set_autowrap_mode(TextServer::AutowrapMode p_mode);
	TextServer::AutowrapMode get_autowrap_mode() const;
	void set_justification_flags(uint32_t p_flags);
	uint32_t get_justification_flags() const;
	void set_text_direction(TextServer::Direction p_text_direction);
	TextServer::Direction get_text_direction() const;
	void set_language(const String& p_language);
	String get_language() const;
	void set_structured_text_bidi_override(TextServer::StructuredTextParser p_parser);
	TextServer::StructuredTextParser get_structured_text_bidi_override() const;
	void set_uppercase(bool p_uppercase);
	bool is_uppercase() const;
	void set_width(real_t p_width);
	real_t get_width() const;
	void set_depth(real_t p_depth);
	real_t get_depth() const;
	void set_curve_step(real_t p_step);
	real_t get_curve_step() const;
	void set_pixel_size(real_t p_amount);
	real_t get_pixel_size() const;
	void set_offset(const Point2& p_offset);
	Point2 get_offset() const;

	Mesh(Kind p_kind = KIND_ARRAY);
	Mesh(MeshType p_primitive_type);
	~Mesh();
};

using ArrayMesh = Mesh;
using PlaceholderMesh = Mesh;
using ImmediateMesh = Mesh;
using PrimitiveMesh = Mesh;

class MeshConvexDecompositionSettings : public RefCounted
{
public:
	enum Mode : int
	{
		CONVEX_DECOMPOSITION_MODE_VOXEL = 0,
		CONVEX_DECOMPOSITION_MODE_TETRAHEDRON = 1
	};

private:
	Mode mode = CONVEX_DECOMPOSITION_MODE_VOXEL;

	/// Maximum concavity. [Range: 0.0 -> 1.0]
	real_t max_concavity = 1.0;
	/// Controls the bias toward clipping along symmetry planes. [Range: 0.0 -> 1.0]
	real_t symmetry_planes_clipping_bias = 0.05;
	/// Controls the bias toward clipping along revolution axes. [Range: 0.0 -> 1.0]
	real_t revolution_axes_clipping_bias = 0.05;
	real_t min_volume_per_convex_hull = 0.0001;
	/// Maximum number of voxels generated during the voxelization stage.
	uint32_t resolution = 10'000;
	uint32_t max_num_vertices_per_convex_hull = 32;
	/// Controls the granularity of the search for the "best" clipping plane.
	/// [Range: 1 -> 16]
	uint32_t plane_downsampling = 4;
	/// Controls the precision of the convex-hull generation process during the
	/// clipping plane selection stage.
	/// [Range: 1 -> 16]
	uint32_t convex_hull_downsampling = 4;
	/// enable/disable normalizing the mesh before applying the convex decomposition.
	bool normalize_mesh = false;

	bool convex_hull_approximation = true;
	/// This is the maximum number of convex hulls to produce from the merge operation.
	uint32_t max_convex_hulls = 1;
	bool project_hull_vertices = true;

protected:

public:
	void set_max_concavity(real_t p_max_concavity);
	real_t get_max_concavity() const;

	void set_symmetry_planes_clipping_bias(real_t p_symmetry_planes_clipping_bias);
	real_t get_symmetry_planes_clipping_bias() const;

	void set_revolution_axes_clipping_bias(real_t p_revolution_axes_clipping_bias);
	real_t get_revolution_axes_clipping_bias() const;

	void set_min_volume_per_convex_hull(real_t p_min_volume_per_convex_hull);
	real_t get_min_volume_per_convex_hull() const;

	void set_resolution(uint32_t p_resolution);
	uint32_t get_resolution() const;

	void set_max_num_vertices_per_convex_hull(uint32_t p_max_num_vertices_per_convex_hull);
	uint32_t get_max_num_vertices_per_convex_hull() const;

	void set_plane_downsampling(uint32_t p_plane_downsampling);
	uint32_t get_plane_downsampling() const;

	void set_convex_hull_downsampling(uint32_t p_convex_hull_downsampling);
	uint32_t get_convex_hull_downsampling() const;

	void set_normalize_mesh(bool p_normalize_mesh);
	bool get_normalize_mesh() const;

	void set_mode(Mode p_mode);
	Mode get_mode() const;

	void set_convex_hull_approximation(bool p_convex_hull_approximation);
	bool get_convex_hull_approximation() const;

	void set_max_convex_hulls(uint32_t p_max_convex_hulls);
	uint32_t get_max_convex_hulls() const;

	void set_project_hull_vertices(bool p_project_hull_vertices);
	bool get_project_hull_vertices() const;
};

#include "core/io/ip.hh"
#include "core/string/ustring.hh"

class SurfaceTool : public RefCounted
{
	static const uint32_t custom_mask[RSE::ARRAY_CUSTOM_COUNT];
	static const uint32_t custom_shift[RSE::ARRAY_CUSTOM_COUNT];

public:
	struct TangentVertex
	{
		float position[3];
		float normal[3];
		float uv[2];
	};
	struct Vertex
	{
		// Trivial data for which the hash is computed using hash_buffer.
		// ----------------------------------------------------------------
		uint32_t smooth_group = 0; // Must be first.

		Color color;
		Vector3 normal;
		Vector4 tangent; // xyz tangent, w orientation.
		Vector2 uv;
		Vector2 uv2;
		Color custom[RSE::ARRAY_CUSTOM_COUNT];

		Vector3 vertex; // Must be last.
		// ----------------------------------------------------------------

		Vector<int> bones;
		Vector<float> weights;

		bool operator==(const Vertex& p_vertex) const;
		uint32_t hash() const;
	};

	enum CustomFormat
	{
		CUSTOM_RGBA8_UNORM = RSE::ARRAY_CUSTOM_RGBA8_UNORM,
		CUSTOM_RGBA8_SNORM = RSE::ARRAY_CUSTOM_RGBA8_SNORM,
		CUSTOM_RG_HALF = RSE::ARRAY_CUSTOM_RG_HALF,
		CUSTOM_RGBA_HALF = RSE::ARRAY_CUSTOM_RGBA_HALF,
		CUSTOM_R_FLOAT = RSE::ARRAY_CUSTOM_R_FLOAT,
		CUSTOM_RG_FLOAT = RSE::ARRAY_CUSTOM_RG_FLOAT,
		CUSTOM_RGB_FLOAT = RSE::ARRAY_CUSTOM_RGB_FLOAT,
		CUSTOM_RGBA_FLOAT = RSE::ARRAY_CUSTOM_RGBA_FLOAT,
		CUSTOM_MAX = RSE::ARRAY_CUSTOM_MAX
	};

	enum SkinWeightCount
	{
		SKIN_4_WEIGHTS,
		SKIN_8_WEIGHTS
	};

	enum
	{
		/* Do not move vertices that are located on the topological border (vertices on triangle
		   edges that don't have a paired triangle). Useful for simplifying portions of the larger
		   mesh. */
		SIMPLIFY_LOCK_BORDER = 1 << 0, // From meshopt_SimplifyLockBorder
		/* Improve simplification performance assuming input indices are a sparse subset of the
		   mesh. Note that error becomes relative to subset extents. */
		SIMPLIFY_SPARSE = 1 << 1, // From meshopt_SimplifySparse
		/* Treat error limit and resulting error as absolute instead of relative to mesh extents. */
		SIMPLIFY_ERROR_ABSOLUTE = 1 << 2, // From meshopt_SimplifyErrorAbsolute
		/* Remove disconnected parts of the mesh during simplification incrementally, regardless of
		   the topological restrictions inside components. */
		SIMPLIFY_PRUNE = 1 << 3, // From meshopt_SimplifyPrune
		/* Produce more regular triangle sizes and shapes during simplification, at some cost to
		   geometric quality. */
		SIMPLIFY_REGULARIZE = 1 << 4, // From meshopt_SimplifyRegularize
		/* Allow collapses across attribute discontinuities, except for vertices that are tagged
		   with 0x02 in vertex_lock. */
		SIMPLIFY_PERMISSIVE = 1 << 5, // From meshopt_SimplifyPermissive
		/* Produce tangents compatible with MikkTSpace (same weighting and fallbacks) at the cost of
		   reduced quality. Not recommended unless normal maps are baked. */
		TANGENT_COMPATIBLE = 1 << 0, // From meshopt_TangentCompatible
	};

	typedef void (*OptimizeVertexCacheFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, size_t vertex_count);
	static OptimizeVertexCacheFunc optimize_vertex_cache_func;
	typedef size_t (*OptimizeVertexFetchRemapFunc)(unsigned int* destination,
		const unsigned int* indices, size_t index_count, size_t vertex_count);
	static OptimizeVertexFetchRemapFunc optimize_vertex_fetch_remap_func;
	typedef size_t (*SimplifyFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const float* vertex_positions, size_t vertex_count,
		size_t vertex_positions_stride, size_t target_index_count, float target_error,
		unsigned int options, float* r_error);
	static SimplifyFunc simplify_func;
	typedef size_t (*SimplifyWithAttribFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const float* vertex_data, size_t vertex_count, size_t vertex_stride,
		const float* attributes, size_t attribute_stride, const float* attribute_weights,
		size_t attribute_count, const unsigned char* vertex_lock, size_t target_index_count,
		float target_error, unsigned int options, float* result_error);
	static SimplifyWithAttribFunc simplify_with_attrib_func;
	typedef float (*SimplifyScaleFunc)(
		const float* vertex_positions, size_t vertex_count, size_t vertex_positions_stride);
	static SimplifyScaleFunc simplify_scale_func;
	typedef size_t (*GenerateRemapFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const void* vertices, size_t vertex_count, size_t vertex_size);
	static GenerateRemapFunc generate_remap_func;
	typedef void (*RemapVertexFunc)(void* destination, const void* vertices, size_t vertex_count,
		size_t vertex_size, const unsigned int* remap);
	static RemapVertexFunc remap_vertex_func;
	typedef void (*RemapIndexFunc)(unsigned int* destination, const unsigned int* indices,
		size_t index_count, const unsigned int* remap);
	static RemapIndexFunc remap_index_func;
	typedef void (*GenerateTangentsFunc)(float* result, const unsigned int* indices,
		size_t index_count, const float* vertex_positions, size_t vertex_count,
		size_t vertex_positions_stride, const float* vertex_normals, size_t vertex_normals_stride,
		const float* vertex_uvs, size_t vertex_uvs_stride, unsigned int options);
	static GenerateTangentsFunc generate_tangents_func;
	static void strip_mesh_arrays(PackedVector3Array& r_vertices, PackedInt32Array& r_indices);

private:
	using SmoothGroupVertex = Pair<Vector3, uint32_t>;

	bool begun = false;
	bool first = false;
	Mesh::PrimitiveType primitive = Mesh::PRIMITIVE_LINES;
	uint64_t format = 0;
	Ref<Material> material;
	// arrays
	LocalVector<Vertex> vertex_array;
	LocalVector<int> index_array;

	// memory
	Color last_color;
	Vector3 last_normal;
	Vector2 last_uv;
	Vector2 last_uv2;
	Vector<int> last_bones;
	Vector<float> last_weights;
	Vector4 last_tangent;
	uint32_t last_smooth_group = 0;

	SkinWeightCount skin_weights = SKIN_4_WEIGHTS;

	Color last_custom[RSE::ARRAY_CUSTOM_COUNT];

	CustomFormat last_custom_format[RSE::ARRAY_CUSTOM_COUNT];

	void _create_list(const Ref<Mesh>& p_existing, int p_surface, LocalVector<Vertex>* r_vertex,
		LocalVector<int>* r_index, uint64_t& lformat);

	void _generate_tangents_bind();

protected:

public:
	void set_skin_weight_count(SkinWeightCount p_weights);
	SkinWeightCount get_skin_weight_count() const;

	void set_custom_format(int p_channel_index, CustomFormat p_format);
	CustomFormat get_custom_format(int p_channel_index) const;

	Mesh::PrimitiveType get_primitive_type() const;

	void begin(Mesh::PrimitiveType p_primitive);

	void set_color(Color p_color);
	void set_normal(const Vector3& p_normal);
	void set_tangent(const Plane& p_tangent);
	void set_uv(const Vector2& p_uv);
	void set_uv2(const Vector2& p_uv2);
	void set_custom(int p_channel_index, const Color& p_custom);
	void set_bones(const Vector<int>& p_bones);
	void set_weights(const Vector<float>& p_weights);
	void set_smooth_group(uint32_t p_group);

	void add_vertex(const Vector3& p_vertex);

	void add_triangle_fan(const Vector<Vector3>& p_vertices,
		const Vector<Vector2>& p_uvs = Vector<Vector2>(),
		const Vector<Color>& p_colors = Vector<Color>(),
		const Vector<Vector2>& p_uv2s = Vector<Vector2>(),
		const Vector<Vector3>& p_normals = Vector<Vector3>(),
		const Vector<Plane>& p_tangents = Vector<Plane>());

	void add_index(int p_index);

	void index();
	void deindex();
	void generate_normals(bool p_flip = false);
	void generate_tangents(bool p_split = false);

	void optimize_indices_for_cache();
	AABB get_aabb() const;
	Vector<int> generate_lod(float p_threshold, int p_target_index_count = 3);

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	void clear();

	LocalVector<Vertex>& get_vertex_array() { return vertex_array; }

	void create_from(const Ref<Mesh>& p_existing, int p_surface);
	void create_from_blend_shape(
		const Ref<Mesh>& p_existing, int p_surface, const String& p_blend_shape_name);
	void append_from(const Ref<Mesh>& p_existing, int p_surface, const Transform3D& p_xform);
	Ref<ArrayMesh> commit(
		const Ref<ArrayMesh>& p_existing = Ref<ArrayMesh>(), uint64_t p_compress_flags = 0);

	SurfaceTool();
};

#include "core/os/mutex.hh"

class NavigationMesh : public Resource
{
	RWLock rwlock;

	Vector<Vector3> vertices;
	Vector<Vector<int>> polygons;
	Ref<ArrayMesh> debug_mesh;

protected:

public:
	enum SamplePartitionType
	{
		SAMPLE_PARTITION_WATERSHED = 0,
		SAMPLE_PARTITION_MONOTONE,
		SAMPLE_PARTITION_LAYERS,
		SAMPLE_PARTITION_MAX
	};

	enum ParsedGeometryType
	{
		PARSED_GEOMETRY_MESH_INSTANCES = 0,
		PARSED_GEOMETRY_STATIC_COLLIDERS,
		PARSED_GEOMETRY_BOTH,
		PARSED_GEOMETRY_MAX
	};

	enum SourceGeometryMode
	{
		SOURCE_GEOMETRY_ROOT_NODE_CHILDREN = 0,
		SOURCE_GEOMETRY_GROUPS_WITH_CHILDREN,
		SOURCE_GEOMETRY_GROUPS_EXPLICIT,
		SOURCE_GEOMETRY_MAX
	};

protected:
	float cell_size = 0.25f;
	float cell_height = 0.25f;
	float border_size = 0.0f;
	float agent_height = 1.5f;
	float agent_radius = 0.5f;
	float agent_max_climb = 0.25f;
	float agent_max_slope = 45.0f;
	float region_min_size = 2.0f;
	float region_merge_size = 20.0f;
	float edge_max_length = 0.0f;
	float edge_max_error = 1.3f;
	float vertices_per_polygon = 6.0f;
	float detail_sample_distance = 6.0f;
	float detail_sample_max_error = 1.0f;

	SamplePartitionType partition_type = SAMPLE_PARTITION_WATERSHED;
	ParsedGeometryType parsed_geometry_type = PARSED_GEOMETRY_BOTH;
	uint32_t collision_mask = 0xFFFFFFFF;

	SourceGeometryMode source_geometry_mode = SOURCE_GEOMETRY_ROOT_NODE_CHILDREN;
	String source_group_name = "navigation_mesh_source_group";

	bool filter_low_hanging_obstacles = false;
	bool filter_ledge_spans = false;
	bool filter_walkable_low_height_spans = false;
	AABB filter_baking_aabb;
	Vector3 filter_baking_aabb_offset;

public:
	NavigationMesh();

	// Recast settings
	void set_sample_partition_type(SamplePartitionType p_value);
	SamplePartitionType get_sample_partition_type() const;

	void set_parsed_geometry_type(ParsedGeometryType p_value);
	ParsedGeometryType get_parsed_geometry_type() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_source_geometry_mode(SourceGeometryMode p_geometry_mode);
	SourceGeometryMode get_source_geometry_mode() const;

	void set_source_group_name(const String& p_group_name);
	String get_source_group_name() const;

	void set_cell_size(float p_value);
	float get_cell_size() const;

	void set_cell_height(float p_value);
	float get_cell_height() const;

	void set_border_size(float p_value);
	float get_border_size() const;

	void set_agent_height(float p_value);
	float get_agent_height() const;

	void set_agent_radius(float p_value);
	float get_agent_radius();

	void set_agent_max_climb(float p_value);
	float get_agent_max_climb() const;

	void set_agent_max_slope(float p_value);
	float get_agent_max_slope() const;

	void set_region_min_size(float p_value);
	float get_region_min_size() const;

	void set_region_merge_size(float p_value);
	float get_region_merge_size() const;

	void set_edge_max_length(float p_value);
	float get_edge_max_length() const;

	void set_edge_max_error(float p_value);
	float get_edge_max_error() const;

	void set_vertices_per_polygon(float p_value);
	float get_vertices_per_polygon() const;

	void set_detail_sample_distance(float p_value);
	float get_detail_sample_distance() const;

	void set_detail_sample_max_error(float p_value);
	float get_detail_sample_max_error() const;

	void set_filter_low_hanging_obstacles(bool p_value);
	bool get_filter_low_hanging_obstacles() const;

	void set_filter_ledge_spans(bool p_value);
	bool get_filter_ledge_spans() const;

	void set_filter_walkable_low_height_spans(bool p_value);
	bool get_filter_walkable_low_height_spans() const;

	void set_filter_baking_aabb(const AABB& p_aabb);
	AABB get_filter_baking_aabb() const;

	void set_filter_baking_aabb_offset(const Vector3& p_aabb_offset);
	Vector3 get_filter_baking_aabb_offset() const;

	void create_from_mesh(const Ref<Mesh>& p_mesh);

	void set_vertices(const Vector<Vector3>& p_vertices);
	Vector<Vector3> get_vertices() const;

	void add_polygon(const Vector<int>& p_polygon);
	int get_polygon_count() const;
	Vector<int> get_polygon(int p_idx);
	void clear_polygons();
	void set_polygons(const Vector<Vector<int>>& p_polygons);
	Vector<Vector<int>> get_polygons() const;

	void clear();

	void set_data(const Vector<Vector3>& p_vertices, const Vector<Vector<int>>& p_polygons);
	void get_data(Vector<Vector3>& r_vertices, Vector<Vector<int>>& r_polygons);

#ifdef DEBUG_ENABLED
	Ref<ArrayMesh> get_debug_mesh();
#endif // DEBUG_ENABLED
};

#include "core/io/ip.hh"

#ifndef PHYSICS_3D_DISABLED

#endif // PHYSICS_3D_DISABLED

// The following classes are used by importers instead of ArrayMesh and MeshInstance3D
// so the data is not registered (hence, quality loss), importing happens faster and
// its easier to modify before saving

using BlendShape = Pair<uint32_t, uint32_t>;

class ImporterMesh : public Resource
{
	using SurfaceLOD = Pair<Vector<int>, float>;
	using Surface = FlatTuple<Mesh::PrimitiveType, Vector<BlendShape>, Vector<SurfaceLOD>, Ref<Material>, String, uint64_t>;

	Vector<Surface> surfaces;
	Vector<String> blend_shapes;
	Mesh::BlendShapeMode blend_shape_mode = Mesh::BLEND_SHAPE_MODE_NORMALIZED;

	Ref<ArrayMesh> mesh;

	Ref<ImporterMesh> shadow_mesh;

	Size2i lightmap_size_hint;

protected:

public:
	void add_blend_shape(const String& p_name);
	int get_blend_shape_count() const;
	String get_blend_shape_name(int p_blend_shape) const;

	static String validate_blend_shape_name(const String& p_name);

	int get_surface_count() const;

	void set_blend_shape_mode(Mesh::BlendShapeMode p_blend_shape_mode);
	Mesh::BlendShapeMode get_blend_shape_mode() const;

	Mesh::PrimitiveType get_surface_primitive_type(int p_surface);
	String get_surface_name(int p_surface) const;
	void set_surface_name(int p_surface, const String& p_name);
	int get_surface_lod_count(int p_surface) const;
	Vector<int> get_surface_lod_indices(int p_surface, int p_lod) const;
	float get_surface_lod_size(int p_surface, int p_lod) const;
	Ref<Material> get_surface_material(int p_surface) const;
	uint64_t get_surface_format(int p_surface) const;

	void set_surface_material(int p_surface, const Ref<Material>& p_material);

	void optimize_indices();

	void create_shadow_mesh();
	Ref<ImporterMesh> get_shadow_mesh() const;

	Vector<Face3> get_faces() const;
#ifndef PHYSICS_3D_DISABLED
	Vector<Ref<Shape3D>> convex_decompose(
		const Ref<MeshConvexDecompositionSettings>& p_settings) const;
	Ref<Shape3D> create_convex_shape(
		bool p_clean = true, bool p_simplify = false) const;
	Ref<Shape3D> create_trimesh_shape() const;
#endif // PHYSICS_3D_DISABLED
	Ref<NavigationMesh> create_navigation_mesh();
	Error lightmap_unwrap_cached(const Transform3D& p_base_transform, float p_texel_size,
		const Vector<uint8_t>& p_src_cache, Vector<uint8_t>& r_dst_cache);

	void set_lightmap_size_hint(const Size2i& p_size);
	Size2i get_lightmap_size_hint() const;

	bool has_mesh() const;
	Ref<ArrayMesh> get_mesh(const Ref<ArrayMesh>& p_base = Ref<ArrayMesh>());
	static Ref<ImporterMesh> from_mesh(const Ref<Mesh>& p_mesh);
	void clear();
};

#include "core/io/ip.hh"

#ifndef PHYSICS_3D_DISABLED

#endif // PHYSICS_3D_DISABLED

class MeshLibrary : public Resource
{
	static inline PropertyListHelper base_property_helper;
	PropertyListHelper property_helper;
	bool init_property = false;

	bool _validate_index(int p_idx);

public:
#ifndef PHYSICS_3D_DISABLED
	using ShapeData = Pair<Ref<Shape3D>, Transform3D>;
#endif // PHYSICS_3D_DISABLED

	using Item = FlatTuple<String, String, Ref<Mesh>, Transform3D, RSE::ShadowCastingSetting, Vector<ShapeData>, Ref<Texture2D>, Ref<NavigationMesh>, Transform3D, uint32_t>;
	static inline Item make_item()
	{
		return Item(String(), String(), Ref<Mesh>(), Transform3D(), RSE::SHADOW_CASTING_SETTING_ON, Vector<ShapeData>(), Ref<Texture2D>(), Ref<NavigationMesh>(), Transform3D(), 1);
	}

private:
	RBMap<int, Item> item_map;

protected:
	bool _property_can_revert(const String& p_name) const
	{
		return property_helper.property_can_revert(p_name);
	}

	virtual void reset_state() override;

public:
	void create_item(int p_item);
	void set_item_name(int p_item, const String& p_name);
	void set_item_category(int p_item, const String& p_category);
	void set_item_mesh(int p_item, const Ref<Mesh>& p_mesh);
	void set_item_mesh_transform(int p_item, const Transform3D& p_transform);
	void set_item_mesh_cast_shadow(int p_item, RSE::ShadowCastingSetting p_shadow_casting_setting);
#ifndef NAVIGATION_3D_DISABLED
	void set_item_navigation_mesh(int p_item, const Ref<NavigationMesh>& p_navigation_mesh);
	void set_item_navigation_mesh_transform(int p_item, const Transform3D& p_transform);
	void set_item_navigation_layers(int p_item, uint32_t p_navigation_layers);
#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_3D_DISABLED
	void set_item_shapes(int p_item, const Vector<ShapeData>& p_shapes);
#endif // PHYSICS_3D_DISABLED
	void set_item_preview(int p_item, const Ref<Texture2D>& p_preview);

	String get_item_name(int p_item) const;
	String get_item_category(int p_item) const;
	Ref<Mesh> get_item_mesh(int p_item) const;
	Transform3D get_item_mesh_transform(int p_item) const;
	RSE::ShadowCastingSetting get_item_mesh_cast_shadow(int p_item) const;
	Ref<NavigationMesh> get_item_navigation_mesh(int p_item) const;
	Transform3D get_item_navigation_mesh_transform(int p_item) const;
	uint32_t get_item_navigation_layers(int p_item) const;
#ifndef PHYSICS_3D_DISABLED
	Vector<ShapeData> get_item_shapes(int p_item) const;
#endif // PHYSICS_3D_DISABLED
	Ref<Texture2D> get_item_preview(int p_item) const;

	void remove_item(int p_item);
	bool has_item(int p_item) const;

	void clear();

	int find_item_by_name(const String& p_name) const;

	Vector<int> get_item_list() const;

	int get_item_count() const { return item_map.size(); }

	int get_last_unused_item_id() const;

	MeshLibrary();
};

#include "core/math/vector2.hh"
#include "core/io/ip.hh"
#include "core/math/vector2.hh"

template <typename VecT>
using PhysicsRayParametersT = FlatTuple<VecT, VecT, HashSet<RID>, uint32_t, bool, bool, bool, bool, bool>;
template <typename VecT>
inline PhysicsRayParametersT<VecT> make_physics_ray_params()
{
	return PhysicsRayParametersT<VecT>(VecT(), VecT(), HashSet<RID>(), UINT32_MAX, true, false, false, true, false);
}

template <typename VecT>
using PhysicsRayResultT = FlatTuple<VecT, VecT, RID, int, int>;
template <typename VecT>
inline PhysicsRayResultT<VecT> make_physics_ray_result()
{
	return PhysicsRayResultT<VecT>(VecT(), VecT(), RID(), 0, -1);
}

using PhysicsShapeResult = Pair<RID, int>;

template <typename VecT, typename XformT = Transform2D>
using PhysicsShapeParametersT = FlatTuple<RID, XformT, VecT, real_t, HashSet<RID>, uint32_t, bool, bool>;
template <typename VecT, typename XformT = Transform2D>
inline PhysicsShapeParametersT<VecT, XformT> make_physics_shape_params()
{
	return PhysicsShapeParametersT<VecT, XformT>(RID(), XformT(), VecT(), 0.0, HashSet<RID>(), UINT32_MAX, true, false);
}

template <typename VecT>
using PhysicsPointParametersT = FlatTuple<VecT, HashSet<RID>, uint32_t, bool, bool, bool>;
template <typename VecT>
inline PhysicsPointParametersT<VecT> make_physics_point_params()
{
	return PhysicsPointParametersT<VecT>(VecT(), HashSet<RID>(), UINT32_MAX, true, false, false);
}

template <typename VecT>
using PhysicsShapeRestInfoT = FlatTuple<VecT, VecT, RID, int, VecT>;

namespace PhysicsServer2DTypes
{

using RayParameters = PhysicsRayParametersT<Vector2>;
using RayResult = PhysicsRayResultT<Vector2>;
using ShapeResult = PhysicsShapeResult;
using PointParameters = PhysicsPointParametersT<Vector2>;
using ShapeParameters = PhysicsShapeParametersT<Vector2, Transform2D>;
using ShapeRestInfo = PhysicsShapeRestInfoT<Vector2>;

using MotionParameters = FlatTuple<Vector2, real_t, bool, HashSet<RID>, bool>;
inline MotionParameters make_motion_params(const Vector2& p_motion = Vector2(), real_t p_margin = 0.08, bool p_recovery = false)
{
	return MotionParameters(p_motion, p_margin, false, HashSet<RID>(), p_recovery);
}

using MotionResult = FlatTuple<Vector2, Vector2, Vector2, Vector2, Vector2, real_t, real_t, real_t, int, RID, int>;

#ifndef DISABLE_DEPRECATED
// Graveyard.
#endif

} // namespace PhysicsServer2DTypes

// Alias to make it easier to use.
#define PS2DT PhysicsServer2DTypes

#include "core/io/ip.hh"

template <typename T> class TypedArray;

#include "core/io/ip.hh"

class Resource;
template <typename T> class Ref;

class GodotSpace2D;

class PhysicsDirectSpaceState2D final
{
	GodotSpace2D* space = nullptr;

public:
	PhysicsDirectSpaceState2D() = default;
	explicit PhysicsDirectSpaceState2D(GodotSpace2D* p_space);

	bool intersect_ray(
		const PS2DT::RayParameters& p_parameters, PS2DT::RayResult& r_result);

	int intersect_point(const PS2DT::PointParameters& p_parameters,
		PS2DT::ShapeResult* r_results, int p_result_max);

	int intersect_shape(const PS2DT::ShapeParameters& p_parameters,
		PS2DT::ShapeResult* r_results, int p_result_max);
	bool cast_motion(const PS2DT::ShapeParameters& p_parameters, real_t& p_closest_safe,
		real_t& p_closest_unsafe);
	bool collide_shape(const PS2DT::ShapeParameters& p_parameters, Vector2* r_results,
		int p_result_max, int& r_result_count);
	bool rest_info(
		const PS2DT::ShapeParameters& p_parameters, PS2DT::ShapeRestInfo* r_info);

	GodotSpace2D& get_space() const { return *space; }
};

class GodotBody2D;

class PhysicsDirectBodyState2D final
{
	GodotBody2D* body = nullptr;

public:
	PhysicsDirectBodyState2D() = default;
	explicit PhysicsDirectBodyState2D(GodotBody2D* p_body);

	Vector2 get_total_gravity() const;
	real_t get_total_linear_damp() const;
	real_t get_total_angular_damp() const;

	Vector2 get_center_of_mass() const;
	Vector2 get_center_of_mass_local() const;
	real_t get_inverse_mass() const;
	real_t get_inverse_inertia() const;

	void set_linear_velocity(const Vector2& p_velocity);
	Vector2 get_linear_velocity() const;

	void set_angular_velocity(real_t p_velocity);
	real_t get_angular_velocity() const;

	void set_transform(const Transform2D& p_transform);
	Transform2D get_transform() const;

	Vector2 get_velocity_at_local_position(const Vector2& p_position) const;

	void apply_central_impulse(const Vector2& p_impulse);
	void apply_torque_impulse(real_t p_torque);
	void apply_impulse(const Vector2& p_impulse, const Vector2& p_position = Vector2());

	void apply_central_force(const Vector2& p_force);
	void apply_force(const Vector2& p_force, const Vector2& p_position = Vector2());
	void apply_torque(real_t p_torque);

	void add_constant_central_force(const Vector2& p_force);
	void add_constant_force(const Vector2& p_force, const Vector2& p_position = Vector2());
	void add_constant_torque(real_t p_torque);

	void set_constant_force(const Vector2& p_force);
	Vector2 get_constant_force() const;

	void set_constant_torque(real_t p_torque);
	real_t get_constant_torque() const;

	void set_sleep_state(bool p_enable);
	bool is_sleeping() const;

	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	int get_contact_count() const;

	Vector2 get_contact_local_position(int p_contact_idx) const;
	Vector2 get_contact_local_normal(int p_contact_idx) const;
	int get_contact_local_shape(int p_contact_idx) const;
	Vector2 get_contact_local_velocity_at_position(int p_contact_idx) const;

	RID get_contact_collider(int p_contact_idx) const;
	Vector2 get_contact_collider_position(int p_contact_idx) const;
	int get_contact_collider_shape(int p_contact_idx) const;
	Vector2 get_contact_collider_velocity_at_position(int p_contact_idx) const;
	Vector2 get_contact_impulse(int p_contact_idx) const;

	real_t get_step() const;
	void integrate_forces();

	PhysicsDirectSpaceState2D* get_space_state();
};

namespace PhysicsServer2DEnums {

/* SHAPE API */

enum ShapeType {
	SHAPE_WORLD_BOUNDARY, ///< plane:"plane"
	SHAPE_SEPARATION_RAY, ///< float:"length"
	SHAPE_SEGMENT, ///< float:"length"
	SHAPE_CIRCLE, ///< float:"radius"
	SHAPE_RECTANGLE, ///< vec3:"extents"
	SHAPE_CAPSULE,
	SHAPE_CONVEX_POLYGON, ///< array of planes:"planes"
	SHAPE_CONCAVE_POLYGON, ///< Vector2 array:"triangles" , or Dictionary with "indices" (int array) and "triangles" (Vector2 array)
	SHAPE_CUSTOM, ///< Server-Implementation based custom shape, calling shape_create() with this value will result in an error
};

/* SPACE API */

enum SpaceParameter {
	SPACE_PARAM_CONTACT_RECYCLE_RADIUS,
	SPACE_PARAM_CONTACT_MAX_SEPARATION,
	SPACE_PARAM_CONTACT_MAX_ALLOWED_PENETRATION,
	SPACE_PARAM_CONTACT_DEFAULT_BIAS,
	SPACE_PARAM_BODY_LINEAR_VELOCITY_SLEEP_THRESHOLD,
	SPACE_PARAM_BODY_ANGULAR_VELOCITY_SLEEP_THRESHOLD,
	SPACE_PARAM_BODY_TIME_TO_SLEEP,
	SPACE_PARAM_CONSTRAINT_DEFAULT_BIAS,
	SPACE_PARAM_SOLVER_ITERATIONS,
};

/* AREA API */

enum AreaParameter {
	AREA_PARAM_GRAVITY_OVERRIDE_MODE,
	AREA_PARAM_GRAVITY,
	AREA_PARAM_GRAVITY_VECTOR,
	AREA_PARAM_GRAVITY_IS_POINT,
	AREA_PARAM_GRAVITY_POINT_UNIT_DISTANCE,
	AREA_PARAM_LINEAR_DAMP_OVERRIDE_MODE,
	AREA_PARAM_LINEAR_DAMP,
	AREA_PARAM_ANGULAR_DAMP_OVERRIDE_MODE,
	AREA_PARAM_ANGULAR_DAMP,
	AREA_PARAM_PRIORITY
};

enum AreaSpaceOverrideMode {
	AREA_SPACE_OVERRIDE_DISABLED,
	AREA_SPACE_OVERRIDE_COMBINE,
	AREA_SPACE_OVERRIDE_COMBINE_REPLACE, // Combines, then discards all subsequent calculations
	AREA_SPACE_OVERRIDE_REPLACE,
	AREA_SPACE_OVERRIDE_REPLACE_COMBINE // Discards all previous calculations, then keeps combining
};

/* BODY API */

enum BodyMode {
	BODY_MODE_STATIC,
	BODY_MODE_KINEMATIC,
	BODY_MODE_RIGID,
	BODY_MODE_RIGID_LINEAR,
};

enum BodyDampMode {
	BODY_DAMP_MODE_COMBINE,
	BODY_DAMP_MODE_REPLACE,
};

// common body variables
enum BodyParameter {
	BODY_PARAM_BOUNCE,
	BODY_PARAM_FRICTION,
	BODY_PARAM_MASS, ///< unused for static, always infinite
	BODY_PARAM_INERTIA,
	BODY_PARAM_CENTER_OF_MASS,
	BODY_PARAM_GRAVITY_SCALE,
	BODY_PARAM_LINEAR_DAMP_MODE,
	BODY_PARAM_ANGULAR_DAMP_MODE,
	BODY_PARAM_LINEAR_DAMP,
	BODY_PARAM_ANGULAR_DAMP,
	BODY_PARAM_MAX,
};

enum BodyState {
	BODY_STATE_TRANSFORM,
	BODY_STATE_LINEAR_VELOCITY,
	BODY_STATE_ANGULAR_VELOCITY,
	BODY_STATE_SLEEPING,
	BODY_STATE_CAN_SLEEP,
};

enum CCDMode {
	CCD_MODE_DISABLED,
	CCD_MODE_CAST_RAY,
	CCD_MODE_CAST_SHAPE,
};

/* JOINT API */

enum JointType {
	JOINT_TYPE_PIN,
	JOINT_TYPE_GROOVE,
	JOINT_TYPE_DAMPED_SPRING,
	JOINT_TYPE_MAX
};

enum JointParam {
	JOINT_PARAM_BIAS,
	JOINT_PARAM_MAX_BIAS,
	JOINT_PARAM_MAX_FORCE,
};

enum PinJointParam {
	PIN_JOINT_SOFTNESS,
	PIN_JOINT_LIMIT_UPPER,
	PIN_JOINT_LIMIT_LOWER,
	PIN_JOINT_MOTOR_TARGET_VELOCITY
};

enum PinJointFlag {
	PIN_JOINT_FLAG_ANGULAR_LIMIT_ENABLED,
	PIN_JOINT_FLAG_MOTOR_ENABLED
};

enum DampedSpringParam {
	DAMPED_SPRING_REST_LENGTH,
	DAMPED_SPRING_STIFFNESS,
	DAMPED_SPRING_DAMPING
};

/* QUERY API */

enum AreaBodyStatus {
	AREA_BODY_ADDED,
	AREA_BODY_REMOVED
};

enum ProcessInfo {
	INFO_ACTIVE_OBJECTS,
	INFO_COLLISION_PAIRS,
	INFO_ISLAND_COUNT
};

#ifndef DISABLE_DEPRECATED
// Graveyard.
#endif

} // namespace PhysicsServer2DEnums

// Alias to make it easier to use.
#define PS2DE PhysicsServer2DEnums

#include "core/io/ip.hh"

class GodotPhysicsServer2D;
class PhysicsDirectSpaceState2D;
template <typename T> class TypedArray;

template <typename T> class Ref;

namespace PhysicsServer2D
{
	inline GodotPhysicsServer2D* server = nullptr;

	void initialize(bool p_using_threads = false);
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return server != nullptr; }
	_FORCE_INLINE_ GodotPhysicsServer2D* get_driver() { return server; }

	RID world_boundary_shape_create();
	RID separation_ray_shape_create();
	RID segment_shape_create();
	RID circle_shape_create();
	RID rectangle_shape_create();
	RID capsule_shape_create();
	RID convex_polygon_shape_create();
	RID concave_polygon_shape_create();
	void shape_set_custom_solver_bias(RID p_shape, real_t p_bias);
	PS2DE::ShapeType shape_get_type(RID p_shape);
	real_t shape_get_custom_solver_bias(RID p_shape);
	bool shape_collide(RID p_shape_A, const Transform2D& p_xform_A, const Vector2& p_motion_A, RID p_shape_B, const Transform2D& p_xform_B, const Vector2& p_motion_B, Vector2* r_results, int p_result_max, int& r_result_count);
	RID space_create();
	void space_set_active(RID p_space, bool p_active);
	bool space_is_active(RID p_space);
	void space_set_param(RID p_space, PS2DE::SpaceParameter p_param, real_t p_value);
	real_t space_get_param(RID p_space, PS2DE::SpaceParameter p_param);
	PhysicsDirectSpaceState2D* space_get_direct_state(RID p_space);
	void space_set_debug_contacts(RID p_space, int p_max_contacts);
	Vector<Vector2> space_get_contacts(RID p_space);
	int space_get_contact_count(RID p_space);
	RID area_create();
	void area_set_space(RID p_area, RID p_space);
	RID area_get_space(RID p_area);
	void area_add_shape(RID p_area, RID p_shape, const Transform2D& p_transform = Transform2D(), bool p_disabled = false);
	void area_set_shape(RID p_area, int p_shape_idx, RID p_shape);
	void area_set_shape_transform(RID p_area, int p_shape_idx, const Transform2D& p_transform);
	int area_get_shape_count(RID p_area);
	RID area_get_shape(RID p_area, int p_shape_idx);
	Transform2D area_get_shape_transform(RID p_area, int p_shape_idx);
	void area_remove_shape(RID p_area, int p_shape_idx);
	void area_clear_shapes(RID p_area);
	void area_set_shape_disabled(RID p_area, int p_shape, bool p_disabled);
	void area_set_transform(RID p_area, const Transform2D& p_transform);
	Transform2D area_get_transform(RID p_area);
	void area_set_collision_layer(RID p_area, uint32_t p_layer);
	uint32_t area_get_collision_layer(RID p_area);
	void area_set_collision_mask(RID p_area, uint32_t p_mask);
	uint32_t area_get_collision_mask(RID p_area);
	void area_set_monitorable(RID p_area, bool p_monitorable);
	void area_set_pickable(RID p_area, bool p_pickable);
	RID body_create();
	void body_set_space(RID p_body, RID p_space);
	RID body_get_space(RID p_body);
	void body_set_mode(RID p_body, PS2DE::BodyMode p_mode);
	PS2DE::BodyMode body_get_mode(RID p_body);
	void body_add_shape(RID p_body, RID p_shape, const Transform2D& p_transform = Transform2D(), bool p_disabled = false);
	void body_set_shape(RID p_body, int p_shape_idx, RID p_shape);
	void body_set_shape_transform(RID p_body, int p_shape_idx, const Transform2D& p_transform);
	int body_get_shape_count(RID p_body);
	RID body_get_shape(RID p_body, int p_shape_idx);
	Transform2D body_get_shape_transform(RID p_body, int p_shape_idx);
	void body_set_shape_disabled(RID p_body, int p_shape, bool p_disabled);
	void body_set_shape_as_one_way_collision(RID p_body, int p_shape, bool p_enabled, real_t p_margin = 0, const Vector2& p_direction = Vector2(0, 1));
	void body_remove_shape(RID p_body, int p_shape_idx);
	void body_clear_shapes(RID p_body);
	void body_set_continuous_collision_detection_mode(RID p_body, PS2DE::CCDMode p_mode);
	PS2DE::CCDMode body_get_continuous_collision_detection_mode(RID p_body);
	void body_set_collision_layer(RID p_body, uint32_t p_layer);
	uint32_t body_get_collision_layer(RID p_body);
	void body_set_collision_mask(RID p_body, uint32_t p_mask);
	uint32_t body_get_collision_mask(RID p_body);
	void body_set_collision_priority(RID p_body, real_t p_priority);
	real_t body_get_collision_priority(RID p_body);
	void body_reset_mass_properties(RID p_body);
	void body_apply_central_impulse(RID p_body, const Vector2& p_impulse);
	void body_apply_torque_impulse(RID p_body, real_t p_torque);
	void body_apply_impulse(RID p_body, const Vector2& p_impulse, const Vector2& p_position = Vector2());
	void body_apply_central_force(RID p_body, const Vector2& p_force);
	void body_apply_force(RID p_body, const Vector2& p_force, const Vector2& p_position = Vector2());
	void body_apply_torque(RID p_body, real_t p_torque);
	void body_add_constant_central_force(RID p_body, const Vector2& p_force);
	void body_add_constant_force(RID p_body, const Vector2& p_force, const Vector2& p_position = Vector2());
	void body_add_constant_torque(RID p_body, real_t p_torque);
	void body_set_constant_force(RID p_body, const Vector2& p_force);
	Vector2 body_get_constant_force(RID p_body);
	void body_set_constant_torque(RID p_body, real_t p_torque);
	real_t body_get_constant_torque(RID p_body);
	void body_set_axis_velocity(RID p_body, const Vector2& p_axis_velocity);
	void body_add_collision_exception(RID p_body, RID p_body_b);
	void body_remove_collision_exception(RID p_body, RID p_body_b);
	void body_get_collision_exceptions(RID p_body, List<RID>* p_exceptions);
	void body_set_max_contacts_reported(RID p_body, int p_contacts);
	int body_get_max_contacts_reported(RID p_body);
	void body_set_contacts_reported_depth_threshold(RID p_body, real_t p_threshold);
	real_t body_get_contacts_reported_depth_threshold(RID p_body);
	void body_set_omit_force_integration(RID p_body, bool p_omit);
	bool body_is_omitting_force_integration(RID p_body);
	bool body_collide_shape(RID p_body, int p_body_shape, RID p_shape, const Transform2D& p_shape_xform, const Vector2& p_motion, Vector2* r_results, int p_result_max, int& r_result_count);
	void body_set_pickable(RID p_body, bool p_pickable);
	PhysicsDirectBodyState2D* body_get_direct_state(RID p_body);
	bool body_test_motion(RID p_body, const PS2DT::MotionParameters& p_parameters, PS2DT::MotionResult* r_result = nullptr);
	RID joint_create();
	void joint_clear(RID p_joint);
	void joint_set_param(RID p_joint, PS2DE::JointParam p_param, real_t p_value);
	real_t joint_get_param(RID p_joint, PS2DE::JointParam p_param);
	void joint_disable_collisions_between_bodies(RID p_joint, const bool p_disable);
	bool joint_is_disabled_collisions_between_bodies(RID p_joint);
	void joint_make_pin(RID p_joint, const Vector2& p_anchor, RID p_body_a, RID p_body_b = RID());
	void joint_make_groove(RID p_joint, const Vector2& p_a_groove1, const Vector2& p_a_groove2, const Vector2& p_b_anchor, RID p_body_a, RID p_body_b);
	void joint_make_damped_spring(RID p_joint, const Vector2& p_anchor_a, const Vector2& p_anchor_b, RID p_body_a, RID p_body_b = RID());
	void pin_joint_set_param(RID p_joint, PS2DE::PinJointParam p_param, real_t p_value);
	real_t pin_joint_get_param(RID p_joint, PS2DE::PinJointParam p_param);
	void pin_joint_set_flag(RID p_joint, PS2DE::PinJointFlag p_flag, bool p_enabled);
	bool pin_joint_get_flag(RID p_joint, PS2DE::PinJointFlag p_flag);
	void damped_spring_joint_set_param(RID p_joint, PS2DE::DampedSpringParam p_param, real_t p_value);
	real_t damped_spring_joint_get_param(RID p_joint, PS2DE::DampedSpringParam p_param);
	PS2DE::JointType joint_get_type(RID p_joint);
	void free_rid(RID p_rid);
	void set_active(bool p_active);
	void init();
	void step(real_t p_step);
	void sync();
	void flush_queries();
	void end_sync();
	void finish();
	bool is_flushing_queries();
	int get_process_info(PS2DE::ProcessInfo p_info);
#ifndef DISABLE_DEPRECATED
	[[deprecated("Use `free_rid()` instead.")]] inline void free(RID p_rid) { free_rid(p_rid); }
#endif // DISABLE_DEPRECATED

} // namespace PhysicsServer2D

namespace PhysicsServer2DConstants {

constexpr int MAX_CONTACTS_REPORTED_2D_MAX = 4096;

} // namespace PhysicsServer2DConstants

// Alias to make it easier to use.
#define PS2DC PhysicsServer2DConstants

#endif // SCENE_CANVAS_MESH_H
