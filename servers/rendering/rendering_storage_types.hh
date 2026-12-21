/**************************************************************************/
/*  rendering_storage_types.hh                                            */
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

#include "servers/rendering/rendering_server_types.hh"
#include "servers/display/display_window_server.hh"
#include "servers/xr_camera_servers.hh"

#ifndef VOLTAIRE_GAME_MODULE

#define RD_SETGET(m_type, m_member)                                                                \
	void set_##m_member(m_type p_##m_member)                                                       \
	{                                                                                              \
		base.m_member = p_##m_member;                                                              \
	}                                                                                              \
	m_type get_##m_member() const                                                                  \
	{                                                                                              \
		return base.m_member;                                                                      \
	}

#define RD_SETGET_SUB(m_type, m_sub, m_member)                                                     \
	void set_##m_sub##_##m_member(m_type p_##m_member)                                             \
	{                                                                                              \
		base.m_sub.m_member = p_##m_member;                                                        \
	}                                                                                              \
	m_type get_##m_sub##_##m_member() const                                                        \
	{                                                                                              \
		return base.m_sub.m_member;                                                                \
	}

using RDShaderSPIRV = Pair<FixedArray<Vector<uint8_t>, RDC::SHADER_STAGE_MAX>, FixedArray<String, RDC::SHADER_STAGE_MAX>>;

class RDShaderFile : public Resource
{
	HashMap<String, RDShaderSPIRV> versions;
	String base_error;

public:
	void set_bytecode(
		const RDShaderSPIRV& p_bytecode, const String& p_version = String())
	{
		versions[p_version] = p_bytecode;
		emit_changed();
	}

	Vector<RDC::ShaderStageSPIRVData> get_spirv_stages(
		const String& p_version = String()) const
	{
		ERR_FAIL_COND_V(!versions.has(p_version), Vector<RDC::ShaderStageSPIRVData>());
		const RDShaderSPIRV& bc = versions[p_version];
		Vector<RDC::ShaderStageSPIRVData> stages;
		for (int i = 0; i < RDC::SHADER_STAGE_MAX; i++) {
			if (bc.first[i].size()) {
				stages.push_back(RDC::ShaderStageSPIRVData(RDC::ShaderStage(i), {bc.first[i], Vector<uint64_t>()}));
			}
		}
		return stages;
	}

	void set_base_error(const String& p_error)
	{
		base_error = p_error;
		emit_changed();
	}

	String get_base_error() const { return base_error; }

	void print_errors(const String& p_file)
	{
		if (!base_error.is_empty()) {
			ERR_PRINT("Error parsing shader '" + p_file + "':\n\n" + base_error);
		}
		else {
			for (const KeyValue<String, RDShaderSPIRV>& E : versions) {
				for (int i = 0; i < RDC::SHADER_STAGE_MAX; i++) {
					const String& error = E.value.second[i];
					if (!error.is_empty()) {
						static const char* stage_str[RDC::SHADER_STAGE_MAX] = {"vertex", "fragment",
							"tesselation_control", "tesselation_evaluation", "compute"};
						print_error("Error parsing shader '" + p_file + "', version '" +
									String(E.key) + "', stage '" + stage_str[i] + "':\n\n" + error);
					}
				}
			}
		}
	}

	typedef String (*OpenIncludeFunction)(const String&, void* userdata);
	Error parse_versions_from_text(const String& p_text, const String p_defines = String(),
		OpenIncludeFunction p_include_func = nullptr, void* p_include_func_userdata = nullptr);
};
#endif // !VOLTAIRE_GAME_MODULE

#include <cstdint>


#ifndef VOLTAIRE_GAME_MODULE

class DependencyTracker;

class Dependency
{
public:
	enum DependencyChangedNotification
	{
		DEPENDENCY_CHANGED_AABB,
		DEPENDENCY_CHANGED_MATERIAL,
		DEPENDENCY_CHANGED_MESH,
		DEPENDENCY_CHANGED_MULTIMESH,
		DEPENDENCY_CHANGED_MULTIMESH_VISIBLE_INSTANCES,
		DEPENDENCY_CHANGED_PARTICLES,
		DEPENDENCY_CHANGED_PARTICLES_INSTANCES,
		DEPENDENCY_CHANGED_DECAL,
		DEPENDENCY_CHANGED_SKELETON_DATA,
		DEPENDENCY_CHANGED_SKELETON_BONES,
		DEPENDENCY_CHANGED_LIGHT,
		DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR,
		DEPENDENCY_CHANGED_REFLECTION_PROBE,
		DEPENDENCY_CHANGED_CULL_MASK,
	};

	void changed_notify(DependencyChangedNotification p_notification);
	void deleted_notify(const RID& p_rid);

	~Dependency();

private:
	friend class DependencyTracker;
	HashMap<DependencyTracker*, uint32_t> instances;
};

class DependencyTracker
{
public:
	void* userdata = nullptr;
	typedef void (*ChangedCallback)(Dependency::DependencyChangedNotification, DependencyTracker*);
	typedef void (*DeletedCallback)(const RID&, DependencyTracker*);

	ChangedCallback changed_callback = nullptr;
	DeletedCallback deleted_callback = nullptr;

	void update_begin()
	{ // call before updating dependencies
		instance_version++;
	}

	void update_dependency(Dependency* p_dependency)
	{ // called internally, can't be used directly, use update functions in Storage
		dependencies.insert(p_dependency);
		p_dependency->instances[this] = instance_version;
	}

	void update_end()
	{ // call after updating dependencies
		List<Pair<Dependency*, DependencyTracker*>> to_clean_up;

		for (Dependency* E : dependencies) {
			Dependency* dep = E;
			HashMap<DependencyTracker*, uint32_t>::Iterator F = dep->instances.find(this);
			ERR_CONTINUE(!F);
			if (F->value != instance_version) {
				Pair<Dependency*, DependencyTracker*> p;
				p.first = dep;
				p.second = F->key;
				to_clean_up.push_back(p);
			}
		}

		while (to_clean_up.size()) {
			to_clean_up.front()->get().first->instances.erase(to_clean_up.front()->get().second);
			dependencies.erase(to_clean_up.front()->get().first);
			to_clean_up.pop_front();
		}
	}

	void clear()
	{ // clear all dependencies
		for (Dependency* E : dependencies) {
			Dependency* dep = E;
			dep->instances.erase(this);
		}
		dependencies.clear();
	}

	~DependencyTracker() { clear(); }

private:
	friend class Dependency;
	uint32_t instance_version = 0;
	HashSet<Dependency*> dependencies;
};

class DependencyTracker;

namespace RendererUtilities
{
	inline bool capturing_timestamps = false;

	inline RID (*visibility_notifier_allocate)() = nullptr;
	inline void (*visibility_notifier_initialize)(RID) = nullptr;
	inline void (*visibility_notifier_free)(RID) = nullptr;
	inline void (*visibility_notifier_set_aabb)(RID, const AABB&) = nullptr;
	inline AABB (*visibility_notifier_get_aabb)(RID) = nullptr;
	inline void (*visibility_notifier_call)(RID, bool, bool) = nullptr;

	inline bool (*free)(RID) = nullptr;
	inline RSE::InstanceType (*get_base_type)(RID) = nullptr;
	inline void (*base_update_dependency)(RID, DependencyTracker*) = nullptr;

	inline void (*capture_timestamps_begin)() = nullptr;
	inline void (*capture_timestamp)(const String&) = nullptr;
	inline uint32_t (*get_captured_timestamps_count)() = nullptr;
	inline uint64_t (*get_captured_timestamps_frame)() = nullptr;
	inline uint64_t (*get_captured_timestamp_gpu_time)(uint32_t) = nullptr;
	inline uint64_t (*get_captured_timestamp_cpu_time)(uint32_t) = nullptr;
	inline String (*get_captured_timestamp_name)(uint32_t) = nullptr;

	inline void (*update_dirty_resources)() = nullptr;
	inline void (*set_debug_generate_wireframes)(bool) = nullptr;
	inline bool (*has_os_feature)(const String&) = nullptr;
	inline void (*update_memory_info)() = nullptr;

	inline uint64_t (*get_rendering_info)(RSE::RenderingInfo) = nullptr;
	inline String (*get_video_adapter_name)() = nullptr;
	inline String (*get_video_adapter_vendor)() = nullptr;
	inline RenderingDeviceEnums::DeviceType (*get_video_adapter_type)() = nullptr;
	inline String (*get_video_adapter_api_version)() = nullptr;

	inline Size2i (*get_maximum_viewport_size)() = nullptr;
	inline uint32_t (*get_maximum_shader_varyings)() = nullptr;
	inline uint64_t (*get_maximum_uniform_buffer_size)() = nullptr;
} // namespace RendererUtilities

#define RENDER_TIMESTAMP(m_text)                                                                   \
	if (RendererUtilities::capture_timestamp) {                                                    \
		RendererUtilities::capture_timestamp(m_text);                                              \
	}


#endif // !VOLTAIRE_GAME_MODULE

#ifndef VOLTAIRE_GAME_MODULE

typedef uint64_t PolygonID;

namespace RCR // RendererCanvasRender
{

struct Item
{
	static constexpr size_t COMMAND_BLOCK_MAX_SIZE = 4096;
	using CommandBlock = Pair<uint32_t, uint8_t*>;

	struct Command
	{
		enum Type
		{
			TYPE_RECT,
			TYPE_NINEPATCH,
			TYPE_POLYGON,
			TYPE_PRIMITIVE,
			TYPE_MESH,
			TYPE_MULTIMESH,
			TYPE_PARTICLES,
			TYPE_TRANSFORM,
			TYPE_CLIP_IGNORE,
			TYPE_ANIMATION_SLICE,
		};

		Command* next = nullptr;
		Type type = TYPE_RECT;

		Rect2 rect;
		Rect2 source;
		Color modulate;
		Color color;
		RID texture;
		RID mesh;
		RID mesh_instance;
		RID multimesh;
		RID particles;
		Transform2D transform;
		Transform2D xform;
		PolygonID polygon_id = 0;
		Vector2 points[4];
		Vector2 uvs[4];
		Color colors[4];
		double animation_length = 0;
		double slice_begin = 0;
		double slice_end = 0;
		double offset = 0;
		float margin[4] = {};
		float outline = 0;
		float px_range = 1;
		uint32_t point_count = 0;
		RSE::PrimitiveType primitive = RSE::PRIMITIVE_MAX;
		RSE::NinePatchAxisMode axis_x = RSE::NINE_PATCH_STRETCH;
		RSE::NinePatchAxisMode axis_y = RSE::NINE_PATCH_STRETCH;
		uint16_t flags = 0;
		bool draw_center = true;
		bool ignore = false;

		explicit Command(Type p_type = TYPE_RECT) : type(p_type) {}

		void create_polygon(const Vector<int>& p_indices, const Vector<Point2>& p_points,
			const Vector<Color>& p_colors, const Vector<Point2>& p_uvs = Vector<Point2>(),
			const Vector<int>& p_bones = Vector<int>(),
			const Vector<float>& p_weights = Vector<float>(), int p_count = -1);
	};

	using CommandRect = Command;
	using CommandNinePatch = Command;
	using CommandPolygon = Command;
	using CommandPrimitive = Command;
	using CommandMesh = Command;
	using CommandMultiMesh = Command;
	using CommandParticles = Command;
	using CommandTransform = Command;
	using CommandClipIgnore = Command;
	using CommandAnimationSlice = Command;


	Transform2D xform_curr;
	Transform2D xform_prev;

	bool clip : 1;
	bool visible : 1;
	bool behind : 1;
	bool update_when_visible : 1;
	bool on_interpolate_transform_list : 1;
	bool interpolated : 1;
	bool use_identity_transform : 1;

	using CanvasGroup = Pair<Pair<RSE::CanvasGroupMode, bool>, Pair<float, Pair<bool, float>>>;

	CanvasGroup* canvas_group = nullptr;
	bool use_canvas_group = false;
	int light_mask;
	int z_final;

	mutable bool custom_rect;
	mutable bool rect_dirty;
	mutable Rect2 rect;
	RID material;
	RID skeleton;

	int32_t instance_allocated_shader_uniforms_offset = -1;

	Item* next = nullptr;

	Rect2 copy_back_buffer_rect;
	bool has_copy_back_buffer = false;
	bool copy_back_buffer_full = false;

	Color final_modulate;
	Transform2D final_transform;
	Rect2 final_clip_rect;
	Item* final_clip_owner = nullptr;
	Item* material_owner = nullptr;
	Item* canvas_group_owner = nullptr;
	bool distance_field;
	bool light_masked;
	bool repeat_source;
	Point2 repeat_size;
	int repeat_times = 1;
	Item* repeat_source_item = nullptr;

	Rect2 global_rect_cache;

	const Rect2& get_rect() const;

	Command* commands = nullptr;
	Command* last_command = nullptr;
	Vector<CommandBlock> blocks;
	uint32_t current_block;
#ifdef DEBUG_ENABLED
	mutable double debug_redraw_time = 0;
#endif

	Command* alloc_command(Command::Type p_type)
	{
		Command* command = nullptr;
		if (commands == nullptr) {
			command = memnew_placement(memalloc(sizeof(Command)), Command(p_type));
			command->next = nullptr;
			commands = command;
			last_command = command;
		}
		else {
			while (true) {
				if (unlikely(current_block == (uint32_t)blocks.size())) {
					CommandBlock cb(0, (uint8_t*)memalloc(COMMAND_BLOCK_MAX_SIZE));
					blocks.push_back(cb);
				}

				CommandBlock* c = &blocks.write[current_block];
				size_t space_left = COMMAND_BLOCK_MAX_SIZE - c->first;
				if (space_left < sizeof(Command)) {
					current_block++;
					continue;
				}

				void* memory = c->second + c->first;
				command = memnew_placement(memory, Command(p_type));
				command->next = nullptr;
				last_command->next = command;
				last_command = command;
				c->first += sizeof(Command);
				break;
			}
		}

		rect_dirty = true;
		return command;
	}

	void clear();

	RSE::CanvasItemTextureFilter texture_filter;
	RSE::CanvasItemTextureRepeat texture_repeat;

	Item()
	{
		commands = nullptr;
		last_command = nullptr;
		current_block = 0;
		light_mask = 1;
		next = nullptr;
		final_clip_owner = nullptr;
		canvas_group_owner = nullptr;
		clip = false;
		final_modulate = Color(1, 1, 1, 1);
		visible = true;
		rect_dirty = true;
		custom_rect = false;
		behind = false;
		material_owner = nullptr;
		has_copy_back_buffer = false;
		distance_field = false;
		light_masked = false;
		update_when_visible = false;
		z_final = 0;
		texture_filter = RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT;
		texture_repeat = RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT;
		repeat_source = false;
		on_interpolate_transform_list = false;
		interpolated = true;
		use_identity_transform = false;
	}

	~Item()
	{
		clear();
		for (int i = 0; i < blocks.size(); i++) {
			memfree(blocks[i].second);
		}
	}
};

}; // namespace RCR
#endif // !VOLTAIRE_GAME_MODULE

#ifndef VOLTAIRE_GAME_MODULE
class RendererCanvasRender
{
public:
	RendererCanvasRender() = delete;
	RendererCanvasRender(const RendererCanvasRender&) = delete;
	~RendererCanvasRender() = delete;

	enum CanvasRectFlags
	{
		CANVAS_RECT_REGION = 1,
		CANVAS_RECT_TILE = 2,
		CANVAS_RECT_FLIP_H = 4,
		CANVAS_RECT_FLIP_V = 8,
		CANVAS_RECT_TRANSPOSE = 16,
		CANVAS_RECT_CLIP_UV = 32,
		CANVAS_RECT_IS_GROUP = 64,
		CANVAS_RECT_MSDF = 128,
		CANVAS_RECT_LCD = 256,
	};

	struct Light
	{
		bool enabled : 1;
		bool on_interpolate_transform_list : 1;
		bool interpolated : 1;
		Color color;
		Transform2D xform_curr;
		Transform2D xform_prev;
		float height;
		float energy;
		float scale;
		int z_min;
		int z_max;
		int layer_min;
		int layer_max;
		int item_mask;
		int item_shadow_mask;
		float directional_distance;
		RSE::CanvasLightMode mode;
		RSE::CanvasLightBlendMode blend_mode;
		RID texture;
		Vector2 texture_offset;
		RID canvas;
		bool use_shadow;
		int shadow_buffer_size;
		RSE::CanvasLightShadowFilter shadow_filter;
		Color shadow_color;
		float shadow_smooth;

		Rect2 rect_cache;
		Transform2D xform_cache;
		float radius_cache;

		Transform2D light_shader_xform;

		Light* shadows_next_ptr = nullptr;
		Light* filter_next_ptr = nullptr;
		Light* next_ptr = nullptr;
		Light* directional_next_ptr = nullptr;

		RID light_internal;
		uint64_t version;

		int32_t render_index_cache;

		Light()
		{
			version = 0;
			enabled = true;
			on_interpolate_transform_list = false;
			interpolated = true;
			color = Color(1, 1, 1);
			shadow_color = Color(0, 0, 0, 0);
			height = 0;
			z_min = -1024;
			z_max = 1024;
			layer_min = 0;
			layer_max = 0;
			item_mask = 1;
			scale = 1.0;
			energy = 1.0;
			item_shadow_mask = 1;
			mode = RSE::CANVAS_LIGHT_MODE_POINT;
			blend_mode = RSE::CANVAS_LIGHT_BLEND_MODE_ADD;
			next_ptr = nullptr;
			directional_next_ptr = nullptr;
			filter_next_ptr = nullptr;
			use_shadow = false;
			shadow_buffer_size = 2048;
			shadow_filter = RSE::CANVAS_LIGHT_FILTER_NONE;
			shadow_smooth = 0.0;
			render_index_cache = -1;
			directional_distance = 10000.0;
		}
	};

	static inline PolygonID (*request_polygon)(const Vector<int>& p_indices,
		const Vector<Point2>& p_points, const Vector<Color>& p_colors, const Vector<Point2>& p_uvs,
		const Vector<int>& p_bones, const Vector<float>& p_weights, int p_count) = nullptr;
	static inline void (*free_polygon)(PolygonID p_polygon) = nullptr;

	struct LightOccluderInstance
	{
		bool enabled : 1;
		bool on_interpolate_transform_list : 1;
		bool sdf_collision = false;
		bool interpolated : 1;
		RID canvas;
		RID polygon;
		RID occluder;
		Rect2 aabb_cache;
		Transform2D xform_curr;
		Transform2D xform_prev;
		Transform2D xform_cache;
		int light_mask;
		RSE::CanvasOccluderPolygonCullMode cull_cache;

		LightOccluderInstance* next = nullptr;

		LightOccluderInstance()
		{
			enabled = true;
			on_interpolate_transform_list = false;
			interpolated = false;
			sdf_collision = false;
			next = nullptr;
			light_mask = 1;
			cull_cache = RSE::CANVAS_OCCLUDER_POLYGON_CULL_DISABLED;
		}
	};

	// Lifecycle dispatch
	static inline void (*initialize)() = nullptr;
	static inline void (*finalize)() = nullptr;

	// Draw and update dispatch
	static inline void (*canvas_render_items)(RID p_to_render_target, RCR::Item* p_item_list,
		const Color& p_modulate, Light* p_light_list, Light* p_directional_list,
		const Transform2D& p_canvas_transform, RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
		bool& r_sdf_used, RenderingServerTypes::RenderInfo* r_render_info) = nullptr;

	static inline void (*set_time)(double p_time) = nullptr;
	static inline void (*update)() = nullptr;

	// Lighting and occluder dispatch
	static inline RID (*light_create)() = nullptr;
	static inline void (*light_set_texture)(RID p_rid, RID p_texture) = nullptr;
	static inline void (*light_set_use_shadow)(RID p_rid, bool p_enable) = nullptr;
	static inline void (*light_update_shadow)(RID p_rid, int p_shadow_index,
		const Transform2D& p_light_xform, int p_light_mask, float p_near, float p_far,
		LightOccluderInstance* p_occluders, const Rect2& p_light_rect) = nullptr;
	static inline void (*light_update_directional_shadow)(RID p_rid, int p_shadow_index,
		const Transform2D& p_light_xform, int p_light_mask, float p_cull_distance,
		const Rect2& p_clip_rect, LightOccluderInstance* p_occluders) = nullptr;

	static inline void (*render_sdf)(
		RID p_render_target, LightOccluderInstance* p_occluders) = nullptr;

	static inline RID (*occluder_polygon_create)() = nullptr;
	static inline void (*occluder_polygon_set_shape)(
		RID p_occluder, const Vector<Vector2>& p_points, bool p_closed) = nullptr;
	static inline void (*occluder_polygon_set_cull_mode)(
		RID p_occluder, RSE::CanvasOccluderPolygonCullMode p_mode) = nullptr;
	static inline void (*set_shadow_texture_size)(int p_size) = nullptr;

	// Resource cleanup and diagnostics
	static inline bool (*free)(RID p_rid) = nullptr;
	static inline void (*set_debug_redraw)(
		bool p_enabled, double p_time, const Color& p_color) = nullptr;
	static inline uint32_t (*get_pipeline_compilations)(RSE::PipelineSource p_source) = nullptr;

    template <typename T>
    static void bind()
    {
        initialize = &T::initialize;
        finalize = &T::finalize;

        request_polygon = &T::request_polygon;
        free_polygon = &T::free_polygon;

        canvas_render_items = &T::canvas_render_items;
        set_time = &T::set_time;
        update = &T::update;
        free = &T::free;
        set_debug_redraw = &T::set_debug_redraw;
        get_pipeline_compilations = &T::get_pipeline_compilations;

        light_create = &T::light_create;
        light_set_texture = &T::light_set_texture;
        light_set_use_shadow = &T::light_set_use_shadow;
        light_update_shadow = &T::light_update_shadow;
        light_update_directional_shadow = &T::light_update_directional_shadow;

        render_sdf = &T::render_sdf;

        occluder_polygon_create = &T::occluder_polygon_create;
        occluder_polygon_set_shape = &T::occluder_polygon_set_shape;
        occluder_polygon_set_cull_mode = &T::occluder_polygon_set_cull_mode;
        set_shadow_texture_size = &T::set_shadow_texture_size;
    }
};


class RendererSceneRender;


namespace RendererCompositor
{
    inline bool xr_enabled = false;
    inline bool back_end = false;
    inline bool low_end = false;

    Error create();
    bool is_xr_enabled();

    _ALWAYS_INLINE_ bool is_low_end() { return low_end; }

    inline void (*make_gles3_current)(bool p_gl_extensions) = nullptr;
    inline RendererCanvasRender* (*get_canvas)() = nullptr;

    inline void (*set_boot_image_with_stretch)(
        const Ref<Image>&, const Color&, RSE::SplashStretchMode, bool) = nullptr;
    inline void (*initialize)() = nullptr;
    inline bool (*is_initialized)() = nullptr;
    inline void (*begin_frame)(double) = nullptr;
    inline void (*blit_render_targets_to_screen)(
        DisplayServerEnums::WindowID, const RenderingServerTypes::BlitToScreen*, int) = nullptr;

    inline bool (*is_opengl)() = nullptr;
    inline void (*gl_end_frame)(bool) = nullptr;
    inline void (*end_frame)(bool) = nullptr;
    inline void (*finalize)() = nullptr;

    inline uint64_t (*get_frame_number)() = nullptr;
    inline double (*get_frame_delta_time)() = nullptr;
    inline double (*get_total_time)() = nullptr;
    inline bool (*can_create_resources_async)() = nullptr;

    template <typename Backend> void bind_compositor()
    {
        Backend::bind_utilities();
        Backend::bind_texture_storage();
        Backend::bind_material_storage();
        Backend::bind_mesh_storage();
        Backend::bind_light_storage();
        Backend::bind_particles_storage();
		Backend::bind_gi();
		Backend::bind_fog();
		Backend::bind_canvas();

        set_boot_image_with_stretch = &Backend::set_boot_image_with_stretch;
        initialize = &Backend::initialize;
        begin_frame = &Backend::begin_frame;
        blit_render_targets_to_screen = &Backend::blit_render_targets_to_screen;

        is_opengl = &Backend::is_opengl;
        gl_end_frame = &Backend::gl_end_frame;
        end_frame = &Backend::end_frame;
        finalize = &Backend::finalize;

        get_frame_number = &Backend::get_frame_number;
        get_frame_delta_time = &Backend::get_frame_delta_time;
        get_total_time = &Backend::get_total_time;
        can_create_resources_async = &Backend::can_create_resources_async;
    }
} // namespace RendererCompositor

namespace RC = RendererCompositor;


namespace RendererCameraAttributes
{

	struct CameraAttributes
	{
		float exposure_multiplier = 1.0;
		float exposure_normalization = 1.0;
		float exposure_sensitivity = 100.0; // In ISO.

		bool use_auto_exposure = false;
		float auto_exposure_min_sensitivity = 50.0;
		float auto_exposure_max_sensitivity = 800.0;
		float auto_exposure_adjust_speed = 1.0;
		float auto_exposure_scale = 1.0;
		uint64_t auto_exposure_version = 0;

		bool dof_blur_far_enabled = false;
		float dof_blur_far_distance = 10;
		float dof_blur_far_transition = 5;
		bool dof_blur_near_enabled = false;
		float dof_blur_near_distance = 2;
		float dof_blur_near_transition = 1;
		float dof_blur_amount = 0.1;
	};
	inline bool _initialized = false;

	inline RSE::DOFBlurQuality dof_blur_quality = RSE::DOF_BLUR_QUALITY_MEDIUM;
	inline RSE::DOFBokehShape dof_blur_bokeh_shape = RSE::DOF_BOKEH_HEXAGON;
	inline bool dof_blur_use_jitter = false;
	inline uint64_t auto_exposure_counter = 2;

	inline RID_Owner<CameraAttributes, true> camera_attributes_owner;
	void initialize();
	void finalize();

	inline bool is_initialized() { return _initialized; }

	inline CameraAttributes* get_camera_attributes(RID p_rid)
	{
		return camera_attributes_owner.get_or_null(p_rid);
	}
	inline bool owns_camera_attributes(RID p_rid) { return camera_attributes_owner.owns(p_rid); }

	RID camera_attributes_allocate();
	void camera_attributes_initialize(RID p_rid);
	void camera_attributes_free(RID p_rid);

	void camera_attributes_set_dof_blur_quality(
		RSE::DOFBlurQuality p_quality, bool p_use_jitter);
	void camera_attributes_set_dof_blur_bokeh_shape(RSE::DOFBokehShape p_shape);

	void camera_attributes_set_dof_blur(RID p_camera_attributes, bool p_far_enable,
		float p_far_distance, float p_far_transition, bool p_near_enable, float p_near_distance,
		float p_near_transition, float p_amount);
	bool camera_attributes_get_dof_far_enabled(RID p_camera_attributes);
	float camera_attributes_get_dof_far_distance(RID p_camera_attributes);
	float camera_attributes_get_dof_far_transition(RID p_camera_attributes);
	bool camera_attributes_get_dof_near_enabled(RID p_camera_attributes);
	float camera_attributes_get_dof_near_distance(RID p_camera_attributes);
	float camera_attributes_get_dof_near_transition(RID p_camera_attributes);
	float camera_attributes_get_dof_blur_amount(RID p_camera_attributes);

	_FORCE_INLINE_ bool camera_attributes_uses_dof(RID p_camera_attributes)
	{
		CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);

		return cam_attributes &&
			   (cam_attributes->dof_blur_near_enabled || cam_attributes->dof_blur_far_enabled) &&
			   cam_attributes->dof_blur_amount > 0.0;
	}

	void camera_attributes_set_exposure(
		RID p_camera_attributes, float p_multiplier, float p_exposure_normalization);
	float camera_attributes_get_exposure_normalization_factor(RID p_camera_attributes);

	void camera_attributes_set_auto_exposure(RID p_camera_attributes, bool p_enable,
		float p_min_sensitivity, float p_max_sensitivity, float p_speed, float p_scale);
	float camera_attributes_get_auto_exposure_min_sensitivity(RID p_camera_attributes);
	float camera_attributes_get_auto_exposure_max_sensitivity(RID p_camera_attributes);
	float camera_attributes_get_auto_exposure_adjust_speed(RID p_camera_attributes);
	float camera_attributes_get_auto_exposure_scale(RID p_camera_attributes);
	uint64_t camera_attributes_get_auto_exposure_version(RID p_camera_attributes);

	_FORCE_INLINE_ bool camera_attributes_uses_auto_exposure(RID p_camera_attributes)
	{
		CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);

		return cam_attributes && cam_attributes->use_auto_exposure;
	}

	_FORCE_INLINE_ RSE::DOFBlurQuality camera_attributes_get_dof_blur_quality()
	{
		return dof_blur_quality;
	}

	_FORCE_INLINE_ RSE::DOFBokehShape camera_attributes_get_dof_blur_bokeh_shape()
	{
		return dof_blur_bokeh_shape;
	}

	_FORCE_INLINE_ bool camera_attributes_get_dof_blur_use_jitter()
	{
		return dof_blur_use_jitter;
	}
} // namespace RendererCameraAttributes



// Base implementation of RenderGeometryInstance shared by internal renderers.
class RenderGeometryInstance {
public:
	// setup
	uint32_t base_flags = 0;
	uint32_t flags_cache = 0;

	// used during rendering
	float depth = 0;

	RID mesh_instance;

	Transform3D transform;
	bool mirror = false;
	AABB transformed_aabb;
	bool non_uniform_scale = false;
	float lod_model_scale = 1.0;
	float lod_bias = 0.0;
	float sorting_offset = 0.0;
	bool use_aabb_center = true;

	uint32_t layer_mask = 1;

	bool fade_near = false;
	float fade_near_begin = 0;
	float fade_near_end = 0;
	bool fade_far = false;
	float fade_far_begin = 0;
	float fade_far_end = 0;

	float parent_fade_alpha = 1.0;
	float force_alpha = 1.0;

	int32_t shader_uniforms_offset = -1;

	struct Data {
		//data used less often goes into regular heap
		RID base;
		RSE::InstanceType base_type;

		RID skeleton;
		Vector<RID> surface_materials;
		RID material_override;
		RID material_overlay;
		AABB aabb;

		bool use_baked_light = false;
		bool use_dynamic_gi = false;
		bool cast_double_sided_shadows = false;
		bool dirty_dependencies = false;

		DependencyTracker dependency_tracker;
	};

	Data *data = nullptr;

	virtual ~RenderGeometryInstance() {}

	virtual void _mark_dirty() {}

	void set_skeleton(RID p_skeleton);
	void set_material_override(RID p_override);
	void set_material_overlay(RID p_overlay);
	void set_surface_materials(const Vector<RID> &p_materials);
	void set_mesh_instance(RID p_mesh_instance);
	virtual void set_transform(const Transform3D &p_transform, const AABB &p_aabb, const AABB &p_transformed_aabb);
	void set_pivot_data(float p_sorting_offset, bool p_use_aabb_center);
	void set_lod_bias(float p_lod_bias);
	void set_layer_mask(uint32_t p_layer_mask);
	void set_fade_range(bool p_enable_near, float p_near_begin, float p_near_end, bool p_enable_far, float p_far_begin, float p_far_end);
	void set_parent_fade_alpha(float p_alpha);
	void set_transparency(float p_transparency);
	void set_use_baked_light(bool p_enable);
	void set_use_dynamic_gi(bool p_enable);
	virtual void set_use_lightmap(RID p_lightmap_instance, const Rect2 &p_lightmap_uv_scale, int p_lightmap_slice_index) {}
	virtual void set_lightmap_capture(const Color *p_sh9) {}
	void set_instance_shader_uniforms_offset(int32_t p_offset);
	void set_cast_double_sided_shadows(bool p_enable);

	virtual void reset_motion_vectors();

	Transform3D get_transform();
	AABB get_aabb();

	virtual void clear_light_instances() {}
	virtual void pair_light_instance(const RID p_light_instance, RSE::LightType light_type, uint32_t placement_idx) {}
	virtual void pair_reflection_probe_instances(const RID *p_reflection_probe_instances, uint32_t p_reflection_probe_instance_count) {}
	virtual void pair_decal_instances(const RID *p_decal_instances, uint32_t p_decal_instance_count) {}
	virtual void pair_voxel_gi_instances(const RID *p_voxel_gi_instances, uint32_t p_voxel_gi_instance_count) {}

	virtual void set_softshadow_projector_pairing(bool p_softshadow, bool p_projector) {}
};


namespace RendererCompositorStorage
{
	inline bool _initialized = false;
	inline int num_compositor_effects_with_motion_vectors = 0;

	// Compositor effect
	using CompositorEffect = Pair<bool, Pair<RSE::CompositorEffectCallbackType, uint32_t>>;

	inline RID_Owner<CompositorEffect, true> compositor_effects_owner;

	// Compositor
	using Compositor = Vector<RID>;

	inline RID_Owner<Compositor, true> compositor_owner;
	void initialize();
	void finalize();

	inline bool is_initialized() { return _initialized; }

	inline int get_num_compositor_effects_with_motion_vectors()
	{
		return num_compositor_effects_with_motion_vectors;
	}

	// Compositor effect
	RID compositor_effect_allocate();
	void compositor_effect_initialize(RID p_rid);
	void compositor_effect_free(RID p_rid);

	inline bool is_compositor_effect(RID p_effect)
	{
		return compositor_effects_owner.owns(p_effect);
	}

	void compositor_effect_set_enabled(RID p_effect, bool p_enabled);
	bool compositor_effect_get_enabled(RID p_effect);

	RSE::CompositorEffectCallbackType compositor_effect_get_callback_type(RID p_effect);

	void compositor_effect_set_flag(
		RID p_effect, RSE::CompositorEffectFlags p_flag, bool p_set);
	bool compositor_effect_get_flag(RID p_effect, RSE::CompositorEffectFlags p_flag);

	// Compositor
	RID compositor_allocate();
	void compositor_initialize(RID p_rid);
	void compositor_free(RID p_rid);

	inline bool is_compositor(RID p_compositor) { return compositor_owner.owns(p_compositor); }

	void compositor_set_compositor_effects(RID p_compositor, const Vector<RID>& p_effects);
	Vector<RID> compositor_get_compositor_effects(RID p_compositor,
		RSE::CompositorEffectCallbackType p_callback_type =
			RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_ANY,
		bool p_enabled_only = true);
} // namespace RendererCompositorStorage


namespace RendererEnvironmentStorage
{

	using TonemapParameters = FixedArray<float, 4>;
	inline bool _initialized = false;

	// Environment
	struct Environment
	{
		// Note, we capture and store all environment parameters received from Godot here.
		// Not all renderers support all effects and should just ignore the bits they don't support.

		// Background
		RSE::EnvironmentBG background = RSE::ENV_BG_CLEAR_COLOR;
		RID sky;
		float sky_custom_fov = 0.0;
		Basis sky_orientation;
		Color bg_color;
		float bg_energy_multiplier = 1.0;
		float bg_intensity = 1.0; // Measured in nits or candela/m^2. Default to 1.0 so this doesn't impact rendering when Physical Light Units disabled.
		int canvas_max_layer = 0;
		RSE::EnvironmentAmbientSource ambient_source = RSE::ENV_AMBIENT_SOURCE_BG;
		Color ambient_light;
		float ambient_light_energy = 1.0;
		float ambient_sky_contribution = 1.0;
		RSE::EnvironmentReflectionSource reflection_source = RSE::ENV_REFLECTION_SOURCE_BG;
		int camera_feed_id = 0;

		// Tonemap
		RSE::EnvironmentToneMapper tone_mapper;
		float exposure = 1.0;
		float white = 1.0;
		float tonemap_agx_contrast = 1.25; // Default to approximately Blender's AgX contrast
		float max_value = 1.0;

		// Fog
		bool fog_enabled = false;
		RSE::EnvironmentFogMode fog_mode = RSE::EnvironmentFogMode::ENV_FOG_MODE_EXPONENTIAL;
		Color fog_light_color = Color(0.518, 0.553, 0.608);
		float fog_light_energy = 1.0;
		float fog_sun_scatter = 0.0;
		float fog_density = 0.01;
		float fog_sky_affect = 1.0;
		float fog_height = 0.0;
		float fog_height_density = 0.0; //can be negative to invert effect
		float fog_aerial_perspective = 0.0;

		// Depth Fog
		float fog_depth_curve = 1.0;
		float fog_depth_begin = 10.0;
		float fog_depth_end = 100.0;

		// Volumetric Fog
		bool volumetric_fog_enabled = false;
		float volumetric_fog_density = 0.01;
		Color volumetric_fog_scattering = Color(1, 1, 1);
		Color volumetric_fog_emission = Color(0, 0, 0);
		float volumetric_fog_emission_energy = 0.0;
		float volumetric_fog_anisotropy = 0.2;
		float volumetric_fog_length = 64.0;
		float volumetric_fog_detail_spread = 2.0;
		float volumetric_fog_gi_inject = 1.0;
		float volumetric_fog_ambient_inject = 0.0;
		float volumetric_fog_sky_affect = 1.0;
		bool volumetric_fog_temporal_reprojection = true;
		float volumetric_fog_temporal_reprojection_amount = 0.9;

		// Glow
		bool glow_enabled = false;
		Vector<float> glow_levels;
		float glow_intensity = 0.3;
		float glow_strength = 1.0;
		float glow_bloom = 0.0;
		float glow_mix = 0.01;
		RSE::EnvironmentGlowBlendMode glow_blend_mode = RSE::ENV_GLOW_BLEND_MODE_SCREEN;
		float glow_hdr_bleed_threshold = 1.0;
		float glow_hdr_luminance_cap = 12.0;
		float glow_hdr_bleed_scale = 2.0;
		float glow_map_strength = 0.0f; // 1.0f in GLES3 ??
		RID glow_map;

		// SSR
		bool ssr_enabled = false;
		int ssr_max_steps = 64;
		float ssr_fade_in = 0.15;
		float ssr_fade_out = 2.0;
		float ssr_depth_tolerance = 0.5;

		// SSAO
		bool ssao_enabled = false;
		float ssao_radius = 1.0;
		float ssao_intensity = 2.0;
		float ssao_power = 1.5;
		float ssao_detail = 0.5;
		float ssao_horizon = 0.06;
		float ssao_sharpness = 0.98;
		float ssao_direct_light_affect = 0.0;
		float ssao_ao_channel_affect = 0.0;

		// SSIL
		bool ssil_enabled = false;
		float ssil_radius = 5.0;
		float ssil_intensity = 1.0;
		float ssil_sharpness = 0.98;
		float ssil_normal_rejection = 1.0;

		// SDFGI
		bool sdfgi_enabled = false;
		int sdfgi_cascades = 4;
		float sdfgi_min_cell_size = 0.2;
		bool sdfgi_use_occlusion = false;
		float sdfgi_bounce_feedback = 0.5;
		bool sdfgi_read_sky_light = true;
		float sdfgi_energy = 1.0;
		float sdfgi_normal_bias = 1.1;
		float sdfgi_probe_bias = 1.1;
		RSE::EnvironmentSDFGIYScale sdfgi_y_scale = RSE::ENV_SDFGI_Y_SCALE_75_PERCENT;

		// Adjustments
		bool adjustments_enabled = false;
		float adjustments_brightness = 1.0f;
		float adjustments_contrast = 1.0f;
		float adjustments_saturation = 1.0f;
		bool use_1d_color_correction = false;
		RID color_correction;
	};

	inline RID_Owner<Environment, true> environment_owner;
	void initialize();
	void finalize();

	inline bool is_initialized() { return _initialized; }

	// Environment
	RID environment_allocate();
	void environment_initialize(RID p_rid);
	void environment_free(RID p_rid);

	inline bool is_environment(RID p_environment) { return environment_owner.owns(p_environment); }

	// Background
	void environment_set_background(RID p_env, RSE::EnvironmentBG p_bg);
	void environment_set_sky(RID p_env, RID p_sky);
	void environment_set_sky_custom_fov(RID p_env, float p_scale);
	void environment_set_sky_orientation(RID p_env, const Basis& p_orientation);
	void environment_set_bg_color(RID p_env, const Color& p_color);
	void environment_set_bg_energy(RID p_env, float p_multiplier, float p_exposure_value);
	void environment_set_canvas_max_layer(RID p_env, int p_max_layer);
	void environment_set_ambient_light(RID p_env, const Color& p_color,
		RSE::EnvironmentAmbientSource p_ambient = RSE::ENV_AMBIENT_SOURCE_BG, float p_energy = 1.0,
		float p_sky_contribution = 0.0,
		RSE::EnvironmentReflectionSource p_reflection_source = RSE::ENV_REFLECTION_SOURCE_BG);
	void environment_set_camera_feed_id(RID p_env, int p_camera_feed_id);
	int environment_get_camera_feed_id(RID p_env);

	RSE::EnvironmentBG environment_get_background(RID p_env);
	RID environment_get_sky(RID p_env);
	float environment_get_sky_custom_fov(RID p_env);
	Basis environment_get_sky_orientation(RID p_env);
	Color environment_get_bg_color(RID p_env);
	float environment_get_bg_energy_multiplier(RID p_env);
	float environment_get_bg_intensity(RID p_env);
	int environment_get_canvas_max_layer(RID p_env);
	RSE::EnvironmentAmbientSource environment_get_ambient_source(RID p_env);
	Color environment_get_ambient_light(RID p_env);
	float environment_get_ambient_light_energy(RID p_env);
	float environment_get_ambient_sky_contribution(RID p_env);
	RSE::EnvironmentReflectionSource environment_get_reflection_source(RID p_env);

	// Tonemap
	void environment_set_tonemap(
		RID p_env, RSE::EnvironmentToneMapper p_tone_mapper, float p_exposure, float p_white);
	RSE::EnvironmentToneMapper environment_get_tone_mapper(RID p_env);
	float environment_get_exposure(RID p_env);
	float environment_get_white(RID p_env, bool p_limit_agx_white, float p_output_max_value);
	void environment_set_tonemap_agx_contrast(RID p_env, float p_agx_contrast);
	float environment_get_tonemap_agx_contrast(RID p_env);
	TonemapParameters environment_get_tonemap_parameters(
		RID p_env, bool p_limit_agx_white, float p_output_max_value);

	// Fog
	void environment_set_fog(RID p_env, bool p_enable, const Color& p_light_color,
		float p_light_energy, float p_sun_scatter, float p_density, float p_height,
		float p_height_density, float p_aerial_perspective, float p_sky_affect,
		RSE::EnvironmentFogMode p_mode);
	bool environment_get_fog_enabled(RID p_env);
	RSE::EnvironmentFogMode environment_get_fog_mode(RID p_env);
	Color environment_get_fog_light_color(RID p_env);
	float environment_get_fog_light_energy(RID p_env);
	float environment_get_fog_sun_scatter(RID p_env);
	float environment_get_fog_density(RID p_env);
	float environment_get_fog_sky_affect(RID p_env);
	float environment_get_fog_height(RID p_env);
	float environment_get_fog_height_density(RID p_env);
	float environment_get_fog_aerial_perspective(RID p_env);

	// Depth Fog
	void environment_set_fog_depth(RID p_env, float p_curve, float p_begin, float p_end);
	float environment_get_fog_depth_curve(RID p_env);
	float environment_get_fog_depth_begin(RID p_env);
	float environment_get_fog_depth_end(RID p_env);

	// Volumetric Fog
	void environment_set_volumetric_fog(RID p_env, bool p_enable, float p_density,
		const Color& p_albedo, const Color& p_emission, float p_emission_energy, float p_anisotropy,
		float p_length, float p_detail_spread, float p_gi_inject, bool p_temporal_reprojection,
		float p_temporal_reprojection_amount, float p_ambient_inject, float p_sky_affect);
	bool environment_get_volumetric_fog_enabled(RID p_env);
	float environment_get_volumetric_fog_density(RID p_env);
	Color environment_get_volumetric_fog_scattering(RID p_env);
	Color environment_get_volumetric_fog_emission(RID p_env);
	float environment_get_volumetric_fog_emission_energy(RID p_env);
	float environment_get_volumetric_fog_anisotropy(RID p_env);
	float environment_get_volumetric_fog_length(RID p_env);
	float environment_get_volumetric_fog_detail_spread(RID p_env);
	float environment_get_volumetric_fog_gi_inject(RID p_env);
	float environment_get_volumetric_fog_sky_affect(RID p_env);
	bool environment_get_volumetric_fog_temporal_reprojection(RID p_env);
	float environment_get_volumetric_fog_temporal_reprojection_amount(RID p_env);
	float environment_get_volumetric_fog_ambient_inject(RID p_env);

	// GLOW
	void environment_set_glow(RID p_env, bool p_enable, Vector<float> p_levels,
		float p_intensity, float p_strength, float p_mix, float p_bloom_threshold,
		RSE::EnvironmentGlowBlendMode p_blend_mode, float p_hdr_bleed_threshold,
		float p_hdr_bleed_scale, float p_hdr_luminance_cap, float p_glow_map_strength,
		RID p_glow_map);
	bool environment_get_glow_enabled(RID p_env);
	Vector<float> environment_get_glow_levels(RID p_env);
	float environment_get_glow_intensity(RID p_env);
	float environment_get_glow_strength(RID p_env);
	float environment_get_glow_bloom(RID p_env);
	float environment_get_glow_mix(RID p_env);
	RSE::EnvironmentGlowBlendMode environment_get_glow_blend_mode(RID p_env);
	float environment_get_glow_hdr_bleed_threshold(RID p_env);
	float environment_get_glow_hdr_luminance_cap(RID p_env);
	float environment_get_glow_hdr_bleed_scale(RID p_env);
	float environment_get_glow_map_strength(RID p_env);
	RID environment_get_glow_map(RID p_env);

	// SSR
	void environment_set_ssr(RID p_env, bool p_enable, int p_max_steps, float p_fade_int,
		float p_fade_out, float p_depth_tolerance);
	bool environment_get_ssr_enabled(RID p_env);
	int environment_get_ssr_max_steps(RID p_env);
	float environment_get_ssr_fade_in(RID p_env);
	float environment_get_ssr_fade_out(RID p_env);
	float environment_get_ssr_depth_tolerance(RID p_env);

	// SSAO
	void environment_set_ssao(RID p_env, bool p_enable, float p_radius, float p_intensity,
		float p_power, float p_detail, float p_horizon, float p_sharpness, float p_light_affect,
		float p_ao_channel_affect);
	bool environment_get_ssao_enabled(RID p_env);
	float environment_get_ssao_radius(RID p_env);
	float environment_get_ssao_intensity(RID p_env);
	float environment_get_ssao_power(RID p_env);
	float environment_get_ssao_detail(RID p_env);
	float environment_get_ssao_horizon(RID p_env);
	float environment_get_ssao_sharpness(RID p_env);
	float environment_get_ssao_direct_light_affect(RID p_env);
	float environment_get_ssao_ao_channel_affect(RID p_env);

	// SSIL
	void environment_set_ssil(RID p_env, bool p_enable, float p_radius, float p_intensity,
		float p_sharpness, float p_normal_rejection);
	bool environment_get_ssil_enabled(RID p_env);
	float environment_get_ssil_radius(RID p_env);
	float environment_get_ssil_intensity(RID p_env);
	float environment_get_ssil_sharpness(RID p_env);
	float environment_get_ssil_normal_rejection(RID p_env);

	// SDFGI
	void environment_set_sdfgi(RID p_env, bool p_enable, int p_cascades,
		float p_min_cell_size, RSE::EnvironmentSDFGIYScale p_y_scale, bool p_use_occlusion,
		float p_bounce_feedback, bool p_read_sky, float p_energy, float p_normal_bias,
		float p_probe_bias);
	bool environment_get_sdfgi_enabled(RID p_env);
	int environment_get_sdfgi_cascades(RID p_env);
	float environment_get_sdfgi_min_cell_size(RID p_env);
	bool environment_get_sdfgi_use_occlusion(RID p_env);
	float environment_get_sdfgi_bounce_feedback(RID p_env);
	bool environment_get_sdfgi_read_sky_light(RID p_env);
	float environment_get_sdfgi_energy(RID p_env);
	float environment_get_sdfgi_normal_bias(RID p_env);
	float environment_get_sdfgi_probe_bias(RID p_env);
	RSE::EnvironmentSDFGIYScale environment_get_sdfgi_y_scale(RID p_env);

	// Adjustment
	void environment_set_adjustment(RID p_env, bool p_enable, float p_brightness,
		float p_contrast, float p_saturation, bool p_use_1d_color_correction,
		RID p_color_correction);
	bool environment_get_adjustments_enabled(RID p_env);
	float environment_get_adjustments_brightness(RID p_env);
	float environment_get_adjustments_contrast(RID p_env);
	float environment_get_adjustments_saturation(RID p_env);
	bool environment_get_use_1d_color_correction(RID p_env);
	RID environment_get_color_correction(RID p_env);
} // namespace RendererEnvironmentStorage


class RenderSceneBuffersConfiguration final
{
	VOLTAIRE_REFCOUNT_BODY(RenderSceneBuffersConfiguration)

private:
	RID render_target;

	Size2i internal_size;
	Size2i target_size;
	uint32_t view_count = 1;

	RSE::ViewportScaling3DMode scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_OFF;
	RSE::ViewportMSAA msaa_3d = RSE::VIEWPORT_MSAA_DISABLED;
	RSE::ViewportScreenSpaceAA screen_space_aa = RSE::VIEWPORT_SCREEN_SPACE_AA_DISABLED;
	RSE::ViewportAnisotropicFiltering anisotropic_filtering_level = RSE::VIEWPORT_ANISOTROPY_4X;

	float fsr_sharpness = 0.0;
	float texture_mipmap_bias = 0.0;
	bool use_taa = false;
	bool use_debanding = false;

protected:

public:
	RID get_render_target() const { return render_target; }

	void set_render_target(RID p_render_target) { render_target = p_render_target; }

	Size2i get_internal_size() const { return internal_size; }

	void set_internal_size(Size2i p_internal_size) { internal_size = p_internal_size; }

	Size2i get_target_size() const { return target_size; }

	void set_target_size(Size2i p_target_size) { target_size = p_target_size; }

	uint32_t get_view_count() const { return view_count; }

	void set_view_count(uint32_t p_view_count) { view_count = p_view_count; }

	RSE::ViewportScaling3DMode get_scaling_3d_mode() const { return scaling_3d_mode; }

	void set_scaling_3d_mode(RSE::ViewportScaling3DMode p_scaling_3d_mode)
	{
		scaling_3d_mode = p_scaling_3d_mode;
	}

	RSE::ViewportMSAA get_msaa_3d() const { return msaa_3d; }

	void set_msaa_3d(RSE::ViewportMSAA p_msaa_3d) { msaa_3d = p_msaa_3d; }

	RSE::ViewportScreenSpaceAA get_screen_space_aa() const { return screen_space_aa; }

	void set_screen_space_aa(RSE::ViewportScreenSpaceAA p_screen_space_aa)
	{
		screen_space_aa = p_screen_space_aa;
	}

	float get_fsr_sharpness() const { return fsr_sharpness; }

	void set_fsr_sharpness(float p_fsr_sharpness) { fsr_sharpness = p_fsr_sharpness; }

	float get_texture_mipmap_bias() const { return texture_mipmap_bias; }

	void set_texture_mipmap_bias(float p_texture_mipmap_bias)
	{
		texture_mipmap_bias = p_texture_mipmap_bias;
	}

	RSE::ViewportAnisotropicFiltering get_anisotropic_filtering_level() const
	{
		return anisotropic_filtering_level;
	}

	void set_anisotropic_filtering_level(
		RSE::ViewportAnisotropicFiltering p_anisotropic_filtering_level)
	{
		anisotropic_filtering_level = p_anisotropic_filtering_level;
	}

	bool get_use_taa() const { return use_taa; }

	void set_use_taa(bool p_use_taa) { use_taa = p_use_taa; }

	bool get_use_debanding() const { return use_debanding; }

	void set_use_debanding(bool p_use_debanding) { use_debanding = p_use_debanding; }

	RenderSceneBuffersConfiguration() {}

	~RenderSceneBuffersConfiguration() {}
};

class RenderSceneBuffers
{
	VOLTAIRE_REFCOUNT_BODY(RenderSceneBuffers)

protected:

public:
	RenderSceneBuffers() {}

	virtual ~RenderSceneBuffers() {}

	virtual void configure(const RenderSceneBuffersConfiguration* p_config) = 0;

	// for those settings that are unlikely to require buffers to be recreated, we'll add setters
	virtual void set_fsr_sharpness(float p_fsr_sharpness) = 0;
	virtual void set_texture_mipmap_bias(float p_texture_mipmap_bias) = 0;
	virtual void set_anisotropic_filtering_level(
		RSE::ViewportAnisotropicFiltering p_anisotropic_filtering_level) = 0;
	virtual void set_use_debanding(bool p_use_debanding) = 0;
};

class RendererSceneRender
{
public:
	enum
	{
		MAX_DIRECTIONAL_LIGHTS = 8,
		MAX_DIRECTIONAL_LIGHT_CASCADES = 4,
		MAX_RENDER_VIEWS = 2
	};

	/* Geometry Instance */

	virtual RenderGeometryInstance* geometry_instance_create(RID p_base);
	virtual void geometry_instance_free(RenderGeometryInstance* p_geometry_instance);
	virtual uint32_t geometry_instance_get_pair_mask();

	/* Lights matched up to Geometry Instances */
	virtual uint32_t get_max_lights_total();
	virtual uint32_t get_max_lights_per_mesh();

	/* PIPELINES */

	virtual void mesh_generate_pipelines(RID p_mesh, bool p_background_compilation);
	virtual uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);

	/* SDFGI UPDATE */

	virtual void sdfgi_update(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_environment,
		const Vector3& p_world_position);
	virtual int sdfgi_get_pending_region_count(
		const Ref<RenderSceneBuffers>& p_render_buffers) const;
	virtual AABB sdfgi_get_pending_region_bounds(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region) const;
	virtual uint32_t sdfgi_get_pending_region_cascade(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region) const;

	/* SKY API */

	virtual RID sky_allocate();
	virtual void sky_initialize(RID p_rid);

	virtual void sky_set_radiance_size(RID p_sky, int p_radiance_size);
	virtual void sky_set_mode(RID p_sky, RSE::SkyMode p_samples);
	virtual void sky_set_material(RID p_sky, RID p_material);
	virtual Ref<Image> sky_bake_panorama(
		RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size);

	/* COMPOSITOR EFFECT API */

	static RID compositor_effect_allocate();
	static void compositor_effect_initialize(RID p_rid);
	static void compositor_effect_free(RID p_rid);

	static bool is_compositor_effect(RID p_compositor);
	static void compositor_effect_set_enabled(RID p_compositor, bool p_enabled);
	static void compositor_effect_set_flag(
		RID p_compositor, RSE::CompositorEffectFlags p_flag, bool p_set);

	/* COMPOSITOR API */

	static RID compositor_allocate();
	static void compositor_initialize(RID p_rid);
	static void compositor_free(RID p_rid);

	static bool is_compositor(RID p_compositor);

	/* ENVIRONMENT API */

	static RID environment_allocate();
	static void environment_initialize(RID p_rid);
	static void environment_free(RID p_rid);

	static bool is_environment(RID p_env);

	// Background
	static void environment_set_background(RID p_env, RSE::EnvironmentBG p_bg);
	static void environment_set_sky(RID p_env, RID p_sky);
	static void environment_set_sky_custom_fov(RID p_env, float p_scale);
	static void environment_set_sky_orientation(RID p_env, const Basis& p_orientation);
	static void environment_set_bg_color(RID p_env, const Color& p_color);
	static void environment_set_bg_energy(RID p_env, float p_multiplier, float p_exposure_value);
	static void environment_set_canvas_max_layer(RID p_env, int p_max_layer);
	static void environment_set_ambient_light(RID p_env, const Color& p_color,
		RSE::EnvironmentAmbientSource p_ambient = RSE::ENV_AMBIENT_SOURCE_BG, float p_energy = 1.0,
		float p_sky_contribution = 0.0,
		RSE::EnvironmentReflectionSource p_reflection_source = RSE::ENV_REFLECTION_SOURCE_BG);
	static void environment_set_camera_feed_id(RID p_env, int p_camera_feed_id);

	static RSE::EnvironmentBG environment_get_background(RID p_env);
	static RID environment_get_sky(RID p_env);
	static float environment_get_sky_custom_fov(RID p_env);
	static Basis environment_get_sky_orientation(RID p_env);
	static Color environment_get_bg_color(RID p_env);
	static float environment_get_bg_energy_multiplier(RID p_env);
	static float environment_get_bg_intensity(RID p_env);
	static int environment_get_canvas_max_layer(RID p_env);
	static RSE::EnvironmentAmbientSource environment_get_ambient_source(RID p_env);
	static Color environment_get_ambient_light(RID p_env);
	static float environment_get_ambient_light_energy(RID p_env);
	static float environment_get_ambient_sky_contribution(RID p_env);
	static RSE::EnvironmentReflectionSource environment_get_reflection_source(RID p_env);
	static int environment_get_camera_feed_id(RID p_env);

	// Tonemap
	static void environment_set_tonemap(
		RID p_env, RSE::EnvironmentToneMapper p_tone_mapper, float p_exposure, float p_white);
	static RSE::EnvironmentToneMapper environment_get_tone_mapper(RID p_env);
	static float environment_get_exposure(RID p_env);
	static float environment_get_white(RID p_env, bool p_limit_agx_white, float p_output_max_value);
	static void environment_set_tonemap_agx_contrast(RID p_env, float p_agx_contrast);
	static float environment_get_tonemap_agx_contrast(RID p_env);
	static RendererEnvironmentStorage::TonemapParameters environment_get_tonemap_parameters(
		RID p_env, bool p_limit_agx_white, float p_output_max_value);

	// Fog
	static void environment_set_fog(RID p_env, bool p_enable, const Color& p_light_color,
		float p_light_energy, float p_sun_scatter, float p_density, float p_height,
		float p_height_density, float p_aerial_perspective, float p_sky_affect,
		RSE::EnvironmentFogMode p_mode);
	static bool environment_get_fog_enabled(RID p_env);
	static RSE::EnvironmentFogMode environment_get_fog_mode(RID p_env);
	static Color environment_get_fog_light_color(RID p_env);
	static float environment_get_fog_light_energy(RID p_env);
	static float environment_get_fog_sun_scatter(RID p_env);
	static float environment_get_fog_density(RID p_env);
	static float environment_get_fog_sky_affect(RID p_env);
	static float environment_get_fog_height(RID p_env);
	static float environment_get_fog_height_density(RID p_env);
	static float environment_get_fog_aerial_perspective(RID p_env);

	// Depth Fog
	static void environment_set_fog_depth(RID p_env, float p_curve, float p_begin, float p_end);
	static float environment_get_fog_depth_curve(RID p_env);
	static float environment_get_fog_depth_begin(RID p_env);
	static float environment_get_fog_depth_end(RID p_env);

	// Volumetric Fog
	static void environment_set_volumetric_fog(RID p_env, bool p_enable, float p_density,
		const Color& p_albedo, const Color& p_emission, float p_emission_energy, float p_anisotropy,
		float p_length, float p_detail_spread, float p_gi_inject, bool p_temporal_reprojection,
		float p_temporal_reprojection_amount, float p_ambient_inject, float p_sky_affect);
	static bool environment_get_volumetric_fog_enabled(RID p_env);
	static float environment_get_volumetric_fog_density(RID p_env);
	static Color environment_get_volumetric_fog_scattering(RID p_env);
	static Color environment_get_volumetric_fog_emission(RID p_env);
	static float environment_get_volumetric_fog_emission_energy(RID p_env);
	static float environment_get_volumetric_fog_anisotropy(RID p_env);
	static float environment_get_volumetric_fog_length(RID p_env);
	static float environment_get_volumetric_fog_detail_spread(RID p_env);
	static float environment_get_volumetric_fog_gi_inject(RID p_env);
	static float environment_get_volumetric_fog_sky_affect(RID p_env);
	static bool environment_get_volumetric_fog_temporal_reprojection(RID p_env);
	static float environment_get_volumetric_fog_temporal_reprojection_amount(RID p_env);
	static float environment_get_volumetric_fog_ambient_inject(RID p_env);

	virtual void environment_set_volumetric_fog_volume_size(int p_size, int p_depth);
	virtual void environment_set_volumetric_fog_filter_active(bool p_enable);

	// GLOW
	static void environment_set_glow(RID p_env, bool p_enable, Vector<float> p_levels, float p_intensity,
		float p_strength, float p_mix, float p_bloom_threshold,
		RSE::EnvironmentGlowBlendMode p_blend_mode, float p_hdr_bleed_threshold,
		float p_hdr_bleed_scale, float p_hdr_luminance_cap, float p_glow_map_strength,
		RID p_glow_map);
	static bool environment_get_glow_enabled(RID p_env);
	static Vector<float> environment_get_glow_levels(RID p_env);
	static float environment_get_glow_intensity(RID p_env);
	static float environment_get_glow_strength(RID p_env);
	static float environment_get_glow_bloom(RID p_env);
	static float environment_get_glow_mix(RID p_env);
	static RSE::EnvironmentGlowBlendMode environment_get_glow_blend_mode(RID p_env);
	static float environment_get_glow_hdr_bleed_threshold(RID p_env);
	static float environment_get_glow_hdr_luminance_cap(RID p_env);
	static float environment_get_glow_hdr_bleed_scale(RID p_env);
	static float environment_get_glow_map_strength(RID p_env);
	static RID environment_get_glow_map(RID p_env);

	virtual void environment_glow_set_use_bicubic_upscale(bool p_enable);

	// SSR
	static void environment_set_ssr(RID p_env, bool p_enable, int p_max_steps, float p_fade_int,
		float p_fade_out, float p_depth_tolerance);
	static bool environment_get_ssr_enabled(RID p_env);
	static int environment_get_ssr_max_steps(RID p_env);
	static float environment_get_ssr_fade_in(RID p_env);
	static float environment_get_ssr_fade_out(RID p_env);
	static float environment_get_ssr_depth_tolerance(RID p_env);

	virtual void environment_set_ssr_half_size(bool p_half_size);
	virtual void environment_set_ssr_roughness_quality(
		RSE::EnvironmentSSRRoughnessQuality p_quality);

	// SSAO
	static void environment_set_ssao(RID p_env, bool p_enable, float p_radius, float p_intensity,
		float p_power, float p_detail, float p_horizon, float p_sharpness, float p_light_affect,
		float p_ao_channel_affect);
	static bool environment_get_ssao_enabled(RID p_env);
	static float environment_get_ssao_radius(RID p_env);
	static float environment_get_ssao_intensity(RID p_env);
	static float environment_get_ssao_power(RID p_env);
	static float environment_get_ssao_detail(RID p_env);
	static float environment_get_ssao_horizon(RID p_env);
	static float environment_get_ssao_sharpness(RID p_env);
	static float environment_get_ssao_direct_light_affect(RID p_env);
	static float environment_get_ssao_ao_channel_affect(RID p_env);

	virtual void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to);

	// SSIL
	static void environment_set_ssil(RID p_env, bool p_enable, float p_radius, float p_intensity,
		float p_sharpness, float p_normal_rejection);
	static bool environment_get_ssil_enabled(RID p_env);
	static float environment_get_ssil_radius(RID p_env);
	static float environment_get_ssil_intensity(RID p_env);
	static float environment_get_ssil_sharpness(RID p_env);
	static float environment_get_ssil_normal_rejection(RID p_env);

	virtual void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to);

	// SDFGI
	static void environment_set_sdfgi(RID p_env, bool p_enable, int p_cascades, float p_min_cell_size,
		RSE::EnvironmentSDFGIYScale p_y_scale, bool p_use_occlusion, float p_bounce_feedback,
		bool p_read_sky, float p_energy, float p_normal_bias, float p_probe_bias);
	static bool environment_get_sdfgi_enabled(RID p_env);
	static int environment_get_sdfgi_cascades(RID p_env);
	static float environment_get_sdfgi_min_cell_size(RID p_env);
	static bool environment_get_sdfgi_use_occlusion(RID p_env);
	static float environment_get_sdfgi_bounce_feedback(RID p_env);
	static bool environment_get_sdfgi_read_sky_light(RID p_env);
	static float environment_get_sdfgi_energy(RID p_env);
	static float environment_get_sdfgi_normal_bias(RID p_env);
	static float environment_get_sdfgi_probe_bias(RID p_env);
	static RSE::EnvironmentSDFGIYScale environment_get_sdfgi_y_scale(RID p_env);

	virtual void environment_set_sdfgi_ray_count(RSE::EnvironmentSDFGIRayCount p_ray_count);
	virtual void environment_set_sdfgi_frames_to_converge(
		RSE::EnvironmentSDFGIFramesToConverge p_frames);
	virtual void environment_set_sdfgi_frames_to_update_light(
		RSE::EnvironmentSDFGIFramesToUpdateLight p_update);

	// Adjustment
	static void environment_set_adjustment(RID p_env, bool p_enable, float p_brightness, float p_contrast,
		float p_saturation, bool p_use_1d_color_correction, RID p_color_correction);
	static bool environment_get_adjustments_enabled(RID p_env);
	static float environment_get_adjustments_brightness(RID p_env);
	static float environment_get_adjustments_contrast(RID p_env);
	static float environment_get_adjustments_saturation(RID p_env);
	static bool environment_get_use_1d_color_correction(RID p_env);
	static RID environment_get_color_correction(RID p_env);

	virtual Ref<Image> environment_bake_panorama(
		RID p_env, bool p_bake_irradiance, const Size2i& p_size);

	virtual void positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality);
	virtual void directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality);

	virtual RID fog_volume_instance_create(RID p_fog_volume);
	virtual void fog_volume_instance_set_transform(
		RID p_fog_volume_instance, const Transform3D& p_transform);
	virtual void fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active);
	virtual RID fog_volume_instance_get_volume(RID p_fog_volume_instance) const;
	virtual Vector3 fog_volume_instance_get_position(RID p_fog_volume_instance) const;

	virtual RID voxel_gi_instance_create(RID p_voxel_gi);
	virtual void voxel_gi_instance_set_transform_to_data(
		RID p_probe, const Transform3D& p_xform);
	virtual bool voxel_gi_needs_update(RID p_probe) const;
	virtual void voxel_gi_update(RID p_probe, bool p_update_light_instances,
		const Vector<RID>& p_light_instances,
		const PagedArray<RenderGeometryInstance*>& p_dynamic_objects);

	virtual void voxel_gi_set_quality(RSE::VoxelGIQuality);

	using RenderShadowData = Pair<Pair<RID, int>, PagedArray<RenderGeometryInstance*>>;

	using RenderSDFGIData = Pair<int, PagedArray<RenderGeometryInstance*>>;

	using RenderSDFGIUpdateData = FlatTuple<bool, uint32_t, uint32_t*, PagedArray<RID>*, const Vector<RID>*, const RID*, uint32_t>;

	struct CameraData
	{
		// flags
		uint32_t view_count;
		bool is_orthogonal;
		uint32_t visible_layers;
		bool vaspect;

		// Main/center projection
		Transform3D main_transform;
		Projection main_projection;

		Transform3D view_offset[RendererSceneRender::MAX_RENDER_VIEWS];
		Projection view_projection[RendererSceneRender::MAX_RENDER_VIEWS];
		Vector2 taa_jitter;
		float taa_frame_count = 0.0f;

		void set_camera(const Transform3D p_transform, const Projection p_projection,
			bool p_is_orthogonal, bool p_vaspect, const Vector2& p_taa_jitter = Vector2(),
			float p_taa_frame_count = 0.0f, uint32_t p_visible_layers = 0xFFFFFFFF);
		void set_multiview_camera(uint32_t p_view_count, const Transform3D* p_transforms,
			const Projection* p_projections, bool p_is_orthogonal, bool p_vaspect,
			uint32_t p_visible_layers = 0xFFFFFFFF);
	};

	virtual void render_scene(const Ref<RenderSceneBuffers>& p_render_buffers,
		const CameraData* p_camera_data, const CameraData* p_prev_camera_data,
		const PagedArray<RenderGeometryInstance*>& p_instances, const PagedArray<RID>& p_lights,
		const PagedArray<RID>& p_reflection_probes, const PagedArray<RID>& p_voxel_gi_instances,
		const PagedArray<RID>& p_decals, const PagedArray<RID>& p_lightmaps,
		const PagedArray<RID>& p_fog_volumes, RID p_environment, RID p_camera_attributes,
		RID p_compositor, RID p_shadow_atlas, RID p_occluder_debug_tex, RID p_reflection_atlas,
		RID p_reflection_probe, int p_reflection_probe_pass, float p_screen_mesh_lod_threshold,
		const RenderShadowData* p_render_shadows, int p_render_shadow_count,
		const RenderSDFGIData* p_render_sdfgi_regions, int p_render_sdfgi_region_count,
		float p_window_output_max_value, const RenderSDFGIUpdateData* p_sdfgi_update_data = nullptr,
		RenderingServerTypes::RenderInfo* r_render_info = nullptr);

	virtual void render_material(const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, bool p_cam_orthogonal,
		const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
		const Rect2i& p_region);
	virtual void render_particle_collider_heightfield(RID p_collider,
		const Transform3D& p_transform, const PagedArray<RenderGeometryInstance*>& p_instances);

	virtual void set_scene_pass(uint64_t p_pass);
	virtual void set_time(double p_time, double p_step);
	virtual void set_debug_draw_mode(RSE::ViewportDebugDraw p_debug_draw);

	virtual Ref<RenderSceneBuffers> render_buffers_create();
	virtual void gi_set_use_half_resolution(bool p_enable);

	virtual void screen_space_roughness_limiter_set_active(
		bool p_enable, float p_amount, float p_limit);
	static bool screen_space_roughness_limiter_is_active();

	virtual void sub_surface_scattering_set_quality(RSE::SubSurfaceScatteringQuality p_quality);
	virtual void sub_surface_scattering_set_scale(float p_scale, float p_depth_scale);

	virtual bool free(RID p_rid);

	virtual void sdfgi_set_debug_probe_select(const Vector3& p_position, const Vector3& p_dir);

	virtual void decals_set_filter(RSE::DecalFilter p_filter);
	virtual void light_projectors_set_filter(RSE::LightProjectorFilter p_filter);
	virtual void lightmaps_set_bicubic_filter(bool p_enable);
	virtual void material_set_use_debanding(bool p_enable);

	virtual void update();

	virtual ~RendererSceneRender() {
	    printf("[LIFECYCLE 2] ~RendererSceneRender running on %p, vptr=%p\n", (void*)this, *(void**)this);
	    fflush(stdout);
	}
};

#include <initializer_list>
#include <type_traits>

template <typename T, typename P> T construct_vector(const std::initializer_list<P>& values)
{
	T vector{};
	int index = 0;
	for (P v : values) {
		vector[index++] = v;
		if (index >= T::AXIS_COUNT) {
			break;
		}
	}
	return vector;
}

template <typename T> constexpr int std140_elements()
{
	if constexpr (std::is_same_v<T, float> || std::is_same_v<T, int32_t> || std::is_same_v<T, uint32_t>) {
		return 1;
	}
	else if constexpr (std::is_same_v<T, Basis>) {
		return 9;
	}
	else if constexpr (std::is_same_v<T, Transform2D>) {
		return 12;
	}
	else if constexpr (std::is_same_v<T, Transform3D> || std::is_same_v<T, Projection>) {
		return 16;
	}
	else {
		return T::AXIS_COUNT;
	}
}

template <typename T, typename P>
void convert_item_std140(const T& p_item, P* p_write, bool p_compact = false)
{
	if constexpr (std::is_same_v<T, float> || std::is_same_v<T, int32_t> || std::is_same_v<T, uint32_t>) {
		p_write[0] = p_item;
	}
	else if constexpr (std::is_same_v<T, Basis>) {
		int i = 0;
		p_write[i++] = p_item.rows[0][0];
		p_write[i++] = p_item.rows[1][0];
		p_write[i++] = p_item.rows[2][0];
		if (!p_compact) {
			p_write[i++] = 0;
		}
		p_write[i++] = p_item.rows[0][1];
		p_write[i++] = p_item.rows[1][1];
		p_write[i++] = p_item.rows[2][1];
		if (!p_compact) {
			p_write[i++] = 0;
		}
		p_write[i++] = p_item.rows[0][2];
		p_write[i++] = p_item.rows[1][2];
		p_write[i++] = p_item.rows[2][2];
		if (!p_compact) {
			p_write[i++] = 0;
		}
	}
	else if constexpr (std::is_same_v<T, Transform2D>) {
		p_write[0] = p_item.columns[0][0];
		p_write[1] = p_item.columns[0][1];
		p_write[2] = 0;
		p_write[3] = 0;
		p_write[4] = p_item.columns[1][0];
		p_write[5] = p_item.columns[1][1];
		p_write[6] = 0;
		p_write[7] = 0;
		p_write[8] = p_item.columns[2][0];
		p_write[9] = p_item.columns[2][1];
		p_write[10] = 1;
		p_write[11] = 0;
	}
	else if constexpr (std::is_same_v<T, Transform3D>) {
		p_write[0] = p_item.basis.rows[0][0];
		p_write[1] = p_item.basis.rows[1][0];
		p_write[2] = p_item.basis.rows[2][0];
		p_write[3] = 0;
		p_write[4] = p_item.basis.rows[0][1];
		p_write[5] = p_item.basis.rows[1][1];
		p_write[6] = p_item.basis.rows[2][1];
		p_write[7] = 0;
		p_write[8] = p_item.basis.rows[0][2];
		p_write[9] = p_item.basis.rows[1][2];
		p_write[10] = p_item.basis.rows[2][2];
		p_write[11] = 0;
		p_write[12] = p_item.origin.x;
		p_write[13] = p_item.origin.y;
		p_write[14] = p_item.origin.z;
		p_write[15] = 1;
	}
	else if constexpr (std::is_same_v<T, Projection>) {
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				p_write[i * 4 + j] = p_item.columns[i][j];
			}
		}
	}
	else {
		for (int i = 0; i < T::AXIS_COUNT; i++) {
			p_write[i] = p_item[i];
		}
	}
}

template <typename T, typename From, typename To>
void write_array_std140(const Vector<From>& p_values, To* p_write, int p_array_size, int p_stride)
{
	constexpr int elements = std140_elements<T>();
	const int src_count = p_values.size();
	const int dst_count = elements * p_array_size;
	const int stride_count = p_stride * p_array_size;
	const From* read = p_values.ptr();
	const T default_value{};

	memset(p_write, 0, sizeof(To) * stride_count);

	for (int i = 0, j = 0; i < dst_count; i += elements, j += p_stride) {
		if (i + elements - 1 < src_count) {
			for (int e = 0; e < elements; e++) {
				DEV_ASSERT(j + e < stride_count && i + e < src_count);
				p_write[j + e] = read[i + e];
			}
		}
		else {
			convert_item_std140(default_value, p_write + j);
		}
	}
}

namespace RendererLightStorage
{

	/* Light API */
	inline RID (*_fp_directional_light_allocate)() = nullptr;
	inline void (*_fp_directional_light_initialize)(RID p_rid) = nullptr;

	inline RID (*_fp_omni_light_allocate)() = nullptr;
	inline void (*_fp_omni_light_initialize)(RID p_rid) = nullptr;

	inline RID (*_fp_spot_light_allocate)() = nullptr;
	inline void (*_fp_spot_light_initialize)(RID p_rid) = nullptr;

	inline RID (*_fp_area_light_allocate)() = nullptr;
	inline void (*_fp_area_light_initialize)(RID p_rid) = nullptr;

	inline void (*_fp_light_free)(RID p_rid) = nullptr;

	inline void (*_fp_light_set_color)(RID p_light, const Color& p_color) = nullptr;
	inline void (*_fp_light_set_param)(RID p_light, RSE::LightParam p_param, float p_value) = nullptr;
	inline void (*_fp_light_set_shadow)(RID p_light, bool p_enabled) = nullptr;
	inline void (*_fp_light_set_projector)(RID p_light, RID p_texture) = nullptr;
	inline void (*_fp_light_set_negative)(RID p_light, bool p_enable) = nullptr;
	inline void (*_fp_light_set_cull_mask)(RID p_light, uint32_t p_mask) = nullptr;
	inline void (*_fp_light_set_distance_fade)(
		RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length) = nullptr;
	inline void (*_fp_light_set_reverse_cull_face_mode)(RID p_light, bool p_enabled) = nullptr;
	inline void (*_fp_light_set_shadow_caster_mask)(RID p_light, uint32_t p_caster_mask) = nullptr;
	inline uint32_t (*_fp_light_get_shadow_caster_mask)(RID p_light) = nullptr;
	inline void (*_fp_light_set_bake_mode)(RID p_light, RSE::LightBakeMode p_bake_mode) = nullptr;
	inline void (*_fp_light_set_max_sdfgi_cascade)(RID p_light, uint32_t p_cascade) = nullptr;

	inline void (*_fp_light_omni_set_shadow_mode)(RID p_light, RSE::LightOmniShadowMode p_mode) = nullptr;

	inline void (*_fp_light_directional_set_shadow_mode)(
		RID p_light, RSE::LightDirectionalShadowMode p_mode) = nullptr;
	inline void (*_fp_light_directional_set_blend_splits)(RID p_light, bool p_enable) = nullptr;
	inline bool (*_fp_light_directional_get_blend_splits)(RID p_light) = nullptr;
	inline void (*_fp_light_directional_set_sky_mode)(
		RID p_light, RSE::LightDirectionalSkyMode p_mode) = nullptr;
	inline RSE::LightDirectionalSkyMode (*_fp_light_directional_get_sky_mode)(RID p_light) = nullptr;

	inline RSE::LightDirectionalShadowMode (*_fp_light_directional_get_shadow_mode)(RID p_light) = nullptr;
	inline RSE::LightOmniShadowMode (*_fp_light_omni_get_shadow_mode)(RID p_light) = nullptr;

	inline void (*_fp_light_area_set_size)(RID p_light, const Vector2& p_size) = nullptr;
	inline Vector2 (*_fp_light_area_get_size)(RID p_light) = nullptr;
	inline void (*_fp_light_area_set_normalize_energy)(RID p_light, bool p_enabled) = nullptr;
	inline bool (*_fp_light_area_get_normalize_energy)(RID p_light) = nullptr;
	inline void (*_fp_light_area_set_texture)(RID p_light, RID p_texture) = nullptr;
	inline RID (*_fp_light_area_get_texture)(RID p_light) = nullptr;

	inline bool (*_fp_light_has_shadow)(RID p_light) = nullptr;
	inline bool (*_fp_light_has_projector)(RID p_light) = nullptr;

	inline RSE::LightType (*_fp_light_get_type)(RID p_light) = nullptr;
	inline AABB (*_fp_light_get_aabb)(RID p_light) = nullptr;
	inline float (*_fp_light_get_param)(RID p_light, RSE::LightParam p_param) = nullptr;
	inline Color (*_fp_light_get_color)(RID p_light) = nullptr;
	inline bool (*_fp_light_get_reverse_cull_face_mode)(RID p_light) = nullptr;
	inline RSE::LightBakeMode (*_fp_light_get_bake_mode)(RID p_light) = nullptr;
	inline uint32_t (*_fp_light_get_max_sdfgi_cascade)(RID p_light) = nullptr;
	inline uint64_t (*_fp_light_get_version)(RID p_light) = nullptr;
	inline uint32_t (*_fp_light_get_cull_mask)(RID p_light) = nullptr;

	/* Light Instance API */
	inline RID (*_fp_light_instance_create)(RID p_light) = nullptr;
	inline void (*_fp_light_instance_free)(RID p_light_instance) = nullptr;
	inline void (*_fp_light_instance_set_transform)(
		RID p_light_instance, const Transform3D& p_transform) = nullptr;
	inline void (*_fp_light_instance_set_aabb)(RID p_light_instance, const AABB& p_aabb) = nullptr;
	inline void (*_fp_light_instance_set_shadow_transform)(RID p_light_instance,
		const Projection& p_projection, const Transform3D& p_transform, float p_far, float p_split,
		int p_pass, float p_shadow_texel_size, float p_bias_scale, float p_range_begin,
		const Vector2& p_uv_scale) = nullptr;
	inline void (*_fp_light_instance_mark_visible)(RID p_light_instance) = nullptr;
	inline bool (*_fp_light_instance_is_shadow_visible_at_position)(
		RID p_light, const Vector3& p_position) = nullptr;

	/* Probe API */
	inline RID (*_fp_reflection_probe_allocate)() = nullptr;
	inline void (*_fp_reflection_probe_initialize)(RID p_rid) = nullptr;
	inline void (*_fp_reflection_probe_free)(RID p_rid) = nullptr;

	inline void (*_fp_reflection_probe_set_update_mode)(
		RID p_probe, RSE::ReflectionProbeUpdateMode p_mode) = nullptr;
	inline void (*_fp_reflection_probe_set_resolution)(RID p_probe, int p_resolution) = nullptr;
	inline void (*_fp_reflection_probe_set_intensity)(RID p_probe, float p_intensity) = nullptr;
	inline void (*_fp_reflection_probe_set_blend_distance)(RID p_probe, float p_blend_distance) = nullptr;
	inline void (*_fp_reflection_probe_set_ambient_mode)(
		RID p_probe, RSE::ReflectionProbeAmbientMode p_mode) = nullptr;
	inline void (*_fp_reflection_probe_set_ambient_color)(RID p_probe, const Color& p_color) = nullptr;
	inline void (*_fp_reflection_probe_set_ambient_energy)(RID p_probe, float p_energy) = nullptr;
	inline void (*_fp_reflection_probe_set_max_distance)(RID p_probe, float p_distance) = nullptr;
	inline void (*_fp_reflection_probe_set_size)(RID p_probe, const Vector3& p_size) = nullptr;
	inline void (*_fp_reflection_probe_set_origin_offset)(RID p_probe, const Vector3& p_offset) = nullptr;
	inline void (*_fp_reflection_probe_set_as_interior)(RID p_probe, bool p_enable) = nullptr;
	inline void (*_fp_reflection_probe_set_enable_box_projection)(RID p_probe, bool p_enable) = nullptr;
	inline void (*_fp_reflection_probe_set_enable_shadows)(RID p_probe, bool p_enable) = nullptr;
	inline void (*_fp_reflection_probe_set_cull_mask)(RID p_probe, uint32_t p_layers) = nullptr;
	inline void (*_fp_reflection_probe_set_reflection_mask)(RID p_probe, uint32_t p_layers) = nullptr;
	inline void (*_fp_reflection_probe_set_mesh_lod_threshold)(RID p_probe, float p_ratio) = nullptr;

	inline AABB (*_fp_reflection_probe_get_aabb)(RID p_probe) = nullptr;
	inline RSE::ReflectionProbeUpdateMode (*_fp_reflection_probe_get_update_mode)(RID p_probe) = nullptr;
	inline uint32_t (*_fp_reflection_probe_get_cull_mask)(RID p_probe) = nullptr;
	inline uint32_t (*_fp_reflection_probe_get_reflection_mask)(RID p_probe) = nullptr;
	inline Vector3 (*_fp_reflection_probe_get_size)(RID p_probe) = nullptr;
	inline Vector3 (*_fp_reflection_probe_get_origin_offset)(RID p_probe) = nullptr;
	inline float (*_fp_reflection_probe_get_origin_max_distance)(RID p_probe) = nullptr;
	inline bool (*_fp_reflection_probe_renders_shadows)(RID p_probe) = nullptr;
	inline float (*_fp_reflection_probe_get_mesh_lod_threshold)(RID p_probe) = nullptr;

	/* Reflection Atlas */
	inline RID (*_fp_reflection_atlas_create)() = nullptr;
	inline void (*_fp_reflection_atlas_free)(RID p_ref_atlas) = nullptr;
	inline void (*_fp_reflection_atlas_set_size)(
		RID p_ref_atlas, int p_reflection_size, int p_reflection_count) = nullptr;
	inline int (*_fp_reflection_atlas_get_size)(RID p_ref_atlas) = nullptr;

	/* Reflection Probe Instance */
	inline RID (*_fp_reflection_probe_instance_create)(RID p_probe) = nullptr;
	inline void (*_fp_reflection_probe_instance_free)(RID p_instance) = nullptr;
	inline void (*_fp_reflection_probe_instance_set_transform)(
		RID p_instance, const Transform3D& p_transform) = nullptr;
	inline bool (*_fp_reflection_probe_has_atlas_index)(RID p_instance) = nullptr;
	inline void (*_fp_reflection_probe_release_atlas_index)(RID p_instance) = nullptr;
	inline bool (*_fp_reflection_probe_instance_needs_redraw)(RID p_instance) = nullptr;
	inline bool (*_fp_reflection_probe_instance_has_reflection)(RID p_instance) = nullptr;
	inline bool (*_fp_reflection_probe_instance_begin_render)(
		RID p_instance, RID p_reflection_atlas) = nullptr;
	inline bool (*_fp_reflection_probe_instance_end_render)(RID p_instance, RID p_reflection_atlas) = nullptr;
	inline Ref<RenderSceneBuffers> (*_fp_reflection_probe_atlas_get_render_buffers)(
		RID p_reflection_atlas) = nullptr;
	inline bool (*_fp_reflection_probe_instance_postprocess_step)(RID p_instance) = nullptr;

	/* Lightmap */
	inline RID (*_fp_lightmap_allocate)() = nullptr;
	inline void (*_fp_lightmap_initialize)(RID p_rid) = nullptr;
	inline void (*_fp_lightmap_free)(RID p_rid) = nullptr;

	inline void (*_fp_lightmap_set_textures)(
		RID p_lightmap, RID p_light, bool p_uses_spherical_harmonics) = nullptr;
	inline void (*_fp_lightmap_set_probe_bounds)(RID p_lightmap, const AABB& p_bounds) = nullptr;
	inline void (*_fp_lightmap_set_probe_interior)(RID p_lightmap, bool p_interior) = nullptr;
	inline void (*_fp_lightmap_set_probe_capture_data)(RID p_lightmap, const PackedVector3Array& p_points,
		const PackedColorArray& p_point_sh, const PackedInt32Array& p_tetrahedra,
		const PackedInt32Array& p_bsp_tree) = nullptr;
	inline void (*_fp_lightmap_set_baked_exposure_normalization)(RID p_lightmap, float p_exposure) = nullptr;
	inline PackedVector3Array (*_fp_lightmap_get_probe_capture_points)(RID p_lightmap) = nullptr;
	inline PackedColorArray (*_fp_lightmap_get_probe_capture_sh)(RID p_lightmap) = nullptr;
	inline PackedInt32Array (*_fp_lightmap_get_probe_capture_tetrahedra)(RID p_lightmap) = nullptr;
	inline PackedInt32Array (*_fp_lightmap_get_probe_capture_bsp_tree)(RID p_lightmap) = nullptr;
	inline AABB (*_fp_lightmap_get_aabb)(RID p_lightmap) = nullptr;
	inline void (*_fp_lightmap_tap_sh_light)(RID p_lightmap, const Vector3& p_point, Color* r_sh) = nullptr;
	inline bool (*_fp_lightmap_is_interior)(RID p_lightmap) = nullptr;
	inline void (*_fp_lightmap_set_probe_capture_update_speed)(float p_speed) = nullptr;
	inline float (*_fp_lightmap_get_probe_capture_update_speed)() = nullptr;

	inline void (*_fp_lightmap_set_shadowmask_textures)(RID p_lightmap, RID p_shadow) = nullptr;
	inline RSE::ShadowmaskMode (*_fp_lightmap_get_shadowmask_mode)(RID p_lightmap) = nullptr;
	inline void (*_fp_lightmap_set_shadowmask_mode)(RID p_lightmap, RSE::ShadowmaskMode p_mode) = nullptr;

	/* Lightmap Instance */
	inline RID (*_fp_lightmap_instance_create)(RID p_lightmap) = nullptr;
	inline void (*_fp_lightmap_instance_free)(RID p_lightmap) = nullptr;
	inline void (*_fp_lightmap_instance_set_transform)(
		RID p_lightmap, const Transform3D& p_transform) = nullptr;

	/* Shadow Atlas */
	inline RID (*_fp_shadow_atlas_create)() = nullptr;
	inline void (*_fp_shadow_atlas_free)(RID p_atlas) = nullptr;
	inline void (*_fp_shadow_atlas_set_size)(RID p_atlas, int p_size, bool p_use_16_bits) = nullptr;
	inline void (*_fp_shadow_atlas_set_quadrant_subdivision)(
		RID p_atlas, int p_quadrant, int p_subdivision) = nullptr;
	inline bool (*_fp_shadow_atlas_update_light)(
		RID p_atlas, RID p_light_instance, float p_coverage, uint64_t p_light_version) = nullptr;
	inline void (*_fp_shadow_atlas_update)(RID p_atlas) = nullptr;

	inline void (*_fp_directional_shadow_atlas_set_size)(int p_size, bool p_16_bits) = nullptr;
	inline int (*_fp_get_directional_light_shadow_size)(RID p_light_instance) = nullptr;
	inline void (*_fp_set_directional_shadow_count)(int p_count) = nullptr;

	template <typename StorageImpl> inline void bind()
	{
		/* Light API */
		_fp_directional_light_allocate = &StorageImpl::directional_light_allocate;
		_fp_directional_light_initialize = &StorageImpl::directional_light_initialize;
		_fp_omni_light_allocate = &StorageImpl::omni_light_allocate;
		_fp_omni_light_initialize = &StorageImpl::omni_light_initialize;
		_fp_spot_light_allocate = &StorageImpl::spot_light_allocate;
		_fp_spot_light_initialize = &StorageImpl::spot_light_initialize;
		_fp_area_light_allocate = &StorageImpl::area_light_allocate;
		_fp_area_light_initialize = &StorageImpl::area_light_initialize;
		_fp_light_free = &StorageImpl::light_free;

		_fp_light_set_color = &StorageImpl::light_set_color;
		_fp_light_set_param = &StorageImpl::light_set_param;
		_fp_light_set_shadow = &StorageImpl::light_set_shadow;
		_fp_light_set_projector = &StorageImpl::light_set_projector;
		_fp_light_set_negative = &StorageImpl::light_set_negative;
		_fp_light_set_cull_mask = &StorageImpl::light_set_cull_mask;
		_fp_light_set_distance_fade = &StorageImpl::light_set_distance_fade;
		_fp_light_set_reverse_cull_face_mode = &StorageImpl::light_set_reverse_cull_face_mode;
		_fp_light_set_shadow_caster_mask = &StorageImpl::light_set_shadow_caster_mask;
		_fp_light_get_shadow_caster_mask = &StorageImpl::light_get_shadow_caster_mask;
		_fp_light_set_bake_mode = &StorageImpl::light_set_bake_mode;
		_fp_light_set_max_sdfgi_cascade = &StorageImpl::light_set_max_sdfgi_cascade;

		_fp_light_omni_set_shadow_mode = &StorageImpl::light_omni_set_shadow_mode;

		_fp_light_directional_set_shadow_mode = &StorageImpl::light_directional_set_shadow_mode;
		_fp_light_directional_set_blend_splits = &StorageImpl::light_directional_set_blend_splits;
		_fp_light_directional_get_blend_splits = &StorageImpl::light_directional_get_blend_splits;
		_fp_light_directional_set_sky_mode = &StorageImpl::light_directional_set_sky_mode;
		_fp_light_directional_get_sky_mode = &StorageImpl::light_directional_get_sky_mode;

		_fp_light_directional_get_shadow_mode = &StorageImpl::light_directional_get_shadow_mode;
		_fp_light_omni_get_shadow_mode = &StorageImpl::light_omni_get_shadow_mode;

		_fp_light_area_set_size = &StorageImpl::light_area_set_size;
		_fp_light_area_get_size = &StorageImpl::light_area_get_size;
		_fp_light_area_set_normalize_energy = &StorageImpl::light_area_set_normalize_energy;
		_fp_light_area_get_normalize_energy = &StorageImpl::light_area_get_normalize_energy;
		_fp_light_area_set_texture = &StorageImpl::light_area_set_texture;
		_fp_light_area_get_texture = &StorageImpl::light_area_get_texture;

		_fp_light_has_shadow = &StorageImpl::light_has_shadow;
		_fp_light_has_projector = &StorageImpl::light_has_projector;

		_fp_light_get_type = &StorageImpl::light_get_type;
		_fp_light_get_aabb = &StorageImpl::light_get_aabb;
		_fp_light_get_param = &StorageImpl::light_get_param;
		_fp_light_get_color = &StorageImpl::light_get_color;
		_fp_light_get_reverse_cull_face_mode = &StorageImpl::light_get_reverse_cull_face_mode;
		_fp_light_get_bake_mode = &StorageImpl::light_get_bake_mode;
		_fp_light_get_max_sdfgi_cascade = &StorageImpl::light_get_max_sdfgi_cascade;
		_fp_light_get_version = &StorageImpl::light_get_version;
		_fp_light_get_cull_mask = &StorageImpl::light_get_cull_mask;

		/* Light Instance API */
		_fp_light_instance_create = &StorageImpl::light_instance_create;
		_fp_light_instance_free = &StorageImpl::light_instance_free;
		_fp_light_instance_set_transform = &StorageImpl::light_instance_set_transform;
		_fp_light_instance_set_aabb = &StorageImpl::light_instance_set_aabb;
		_fp_light_instance_set_shadow_transform = &StorageImpl::light_instance_set_shadow_transform;
		_fp_light_instance_mark_visible = &StorageImpl::light_instance_mark_visible;
		_fp_light_instance_is_shadow_visible_at_position =
			&StorageImpl::light_instance_is_shadow_visible_at_position;

		/* Probe API */
		_fp_reflection_probe_allocate = &StorageImpl::reflection_probe_allocate;
		_fp_reflection_probe_initialize = &StorageImpl::reflection_probe_initialize;
		_fp_reflection_probe_free = &StorageImpl::reflection_probe_free;

		_fp_reflection_probe_set_update_mode = &StorageImpl::reflection_probe_set_update_mode;
		_fp_reflection_probe_set_resolution = &StorageImpl::reflection_probe_set_resolution;
		_fp_reflection_probe_set_intensity = &StorageImpl::reflection_probe_set_intensity;
		_fp_reflection_probe_set_blend_distance = &StorageImpl::reflection_probe_set_blend_distance;
		_fp_reflection_probe_set_ambient_mode = &StorageImpl::reflection_probe_set_ambient_mode;
		_fp_reflection_probe_set_ambient_color = &StorageImpl::reflection_probe_set_ambient_color;
		_fp_reflection_probe_set_ambient_energy = &StorageImpl::reflection_probe_set_ambient_energy;
		_fp_reflection_probe_set_max_distance = &StorageImpl::reflection_probe_set_max_distance;
		_fp_reflection_probe_set_size = &StorageImpl::reflection_probe_set_size;
		_fp_reflection_probe_set_origin_offset = &StorageImpl::reflection_probe_set_origin_offset;
		_fp_reflection_probe_set_as_interior = &StorageImpl::reflection_probe_set_as_interior;
		_fp_reflection_probe_set_enable_box_projection =
			&StorageImpl::reflection_probe_set_enable_box_projection;
		_fp_reflection_probe_set_enable_shadows = &StorageImpl::reflection_probe_set_enable_shadows;
		_fp_reflection_probe_set_cull_mask = &StorageImpl::reflection_probe_set_cull_mask;
		_fp_reflection_probe_set_reflection_mask =
			&StorageImpl::reflection_probe_set_reflection_mask;
		_fp_reflection_probe_set_mesh_lod_threshold =
			&StorageImpl::reflection_probe_set_mesh_lod_threshold;

		_fp_reflection_probe_get_aabb = &StorageImpl::reflection_probe_get_aabb;
		_fp_reflection_probe_get_update_mode = &StorageImpl::reflection_probe_get_update_mode;
		_fp_reflection_probe_get_cull_mask = &StorageImpl::reflection_probe_get_cull_mask;
		_fp_reflection_probe_get_reflection_mask =
			&StorageImpl::reflection_probe_get_reflection_mask;
		_fp_reflection_probe_get_size = &StorageImpl::reflection_probe_get_size;
		_fp_reflection_probe_get_origin_offset = &StorageImpl::reflection_probe_get_origin_offset;
		_fp_reflection_probe_get_origin_max_distance =
			&StorageImpl::reflection_probe_get_origin_max_distance;
		_fp_reflection_probe_renders_shadows = &StorageImpl::reflection_probe_renders_shadows;
		_fp_reflection_probe_get_mesh_lod_threshold =
			&StorageImpl::reflection_probe_get_mesh_lod_threshold;

		/* Reflection Atlas */
		_fp_reflection_atlas_create = &StorageImpl::reflection_atlas_create;
		_fp_reflection_atlas_free = &StorageImpl::reflection_atlas_free;
		_fp_reflection_atlas_set_size = &StorageImpl::reflection_atlas_set_size;
		_fp_reflection_atlas_get_size = &StorageImpl::reflection_atlas_get_size;

		/* Reflection Probe Instance */
		_fp_reflection_probe_instance_create = &StorageImpl::reflection_probe_instance_create;
		_fp_reflection_probe_instance_free = &StorageImpl::reflection_probe_instance_free;
		_fp_reflection_probe_instance_set_transform =
			&StorageImpl::reflection_probe_instance_set_transform;
		_fp_reflection_probe_has_atlas_index = &StorageImpl::reflection_probe_has_atlas_index;
		_fp_reflection_probe_release_atlas_index =
			&StorageImpl::reflection_probe_release_atlas_index;
		_fp_reflection_probe_instance_needs_redraw =
			&StorageImpl::reflection_probe_instance_needs_redraw;
		_fp_reflection_probe_instance_has_reflection =
			&StorageImpl::reflection_probe_instance_has_reflection;
		_fp_reflection_probe_instance_begin_render =
			&StorageImpl::reflection_probe_instance_begin_render;
		_fp_reflection_probe_instance_end_render =
			&StorageImpl::reflection_probe_instance_end_render;
		_fp_reflection_probe_atlas_get_render_buffers =
			&StorageImpl::reflection_probe_atlas_get_render_buffers;
		_fp_reflection_probe_instance_postprocess_step =
			&StorageImpl::reflection_probe_instance_postprocess_step;

		/* Lightmap */
		_fp_lightmap_allocate = &StorageImpl::lightmap_allocate;
		_fp_lightmap_initialize = &StorageImpl::lightmap_initialize;
		_fp_lightmap_free = &StorageImpl::lightmap_free;

		_fp_lightmap_set_textures = &StorageImpl::lightmap_set_textures;
		_fp_lightmap_set_probe_bounds = &StorageImpl::lightmap_set_probe_bounds;
		_fp_lightmap_set_probe_interior = &StorageImpl::lightmap_set_probe_interior;
		_fp_lightmap_set_probe_capture_data = &StorageImpl::lightmap_set_probe_capture_data;
		_fp_lightmap_set_baked_exposure_normalization =
			&StorageImpl::lightmap_set_baked_exposure_normalization;
		_fp_lightmap_get_probe_capture_points = &StorageImpl::lightmap_get_probe_capture_points;
		_fp_lightmap_get_probe_capture_sh = &StorageImpl::lightmap_get_probe_capture_sh;
		_fp_lightmap_get_probe_capture_tetrahedra =
			&StorageImpl::lightmap_get_probe_capture_tetrahedra;
		_fp_lightmap_get_probe_capture_bsp_tree = &StorageImpl::lightmap_get_probe_capture_bsp_tree;
		_fp_lightmap_get_aabb = &StorageImpl::lightmap_get_aabb;
		_fp_lightmap_tap_sh_light = &StorageImpl::lightmap_tap_sh_light;
		_fp_lightmap_is_interior = &StorageImpl::lightmap_is_interior;
		_fp_lightmap_set_probe_capture_update_speed =
			&StorageImpl::lightmap_set_probe_capture_update_speed;
		_fp_lightmap_get_probe_capture_update_speed =
			&StorageImpl::lightmap_get_probe_capture_update_speed;

		_fp_lightmap_set_shadowmask_textures = &StorageImpl::lightmap_set_shadowmask_textures;
		_fp_lightmap_get_shadowmask_mode = &StorageImpl::lightmap_get_shadowmask_mode;
		_fp_lightmap_set_shadowmask_mode = &StorageImpl::lightmap_set_shadowmask_mode;

		/* Lightmap Instance */
		_fp_lightmap_instance_create = &StorageImpl::lightmap_instance_create;
		_fp_lightmap_instance_free = &StorageImpl::lightmap_instance_free;
		_fp_lightmap_instance_set_transform = &StorageImpl::lightmap_instance_set_transform;

		/* Shadow Atlas */
		_fp_shadow_atlas_create = &StorageImpl::shadow_atlas_create;
		_fp_shadow_atlas_free = &StorageImpl::shadow_atlas_free;
		_fp_shadow_atlas_set_size = &StorageImpl::shadow_atlas_set_size;
		_fp_shadow_atlas_set_quadrant_subdivision =
			&StorageImpl::shadow_atlas_set_quadrant_subdivision;
		_fp_shadow_atlas_update_light = &StorageImpl::shadow_atlas_update_light;
		_fp_shadow_atlas_update = &StorageImpl::shadow_atlas_update;

		_fp_directional_shadow_atlas_set_size = &StorageImpl::directional_shadow_atlas_set_size;
		_fp_get_directional_light_shadow_size = &StorageImpl::get_directional_light_shadow_size;
		_fp_set_directional_shadow_count = &StorageImpl::set_directional_shadow_count;
	}

	/* Light API */
	_FORCE_INLINE_ RID directional_light_allocate()
	{
		return _fp_directional_light_allocate();
	}

	_FORCE_INLINE_ void directional_light_initialize(RID p_rid)
	{
		_fp_directional_light_initialize(p_rid);
	}

	_FORCE_INLINE_ RID omni_light_allocate() { return _fp_omni_light_allocate(); }

	_FORCE_INLINE_ void omni_light_initialize(RID p_rid)
	{
		_fp_omni_light_initialize(p_rid);
	}

	_FORCE_INLINE_ RID spot_light_allocate() { return _fp_spot_light_allocate(); }

	_FORCE_INLINE_ void spot_light_initialize(RID p_rid)
	{
		_fp_spot_light_initialize(p_rid);
	}

	_FORCE_INLINE_ RID area_light_allocate() { return _fp_area_light_allocate(); }

	_FORCE_INLINE_ void area_light_initialize(RID p_rid)
	{
		_fp_area_light_initialize(p_rid);
	}

	_FORCE_INLINE_ void light_free(RID p_rid) { _fp_light_free(p_rid); }

	_FORCE_INLINE_ void light_set_color(RID p_light, const Color& p_color)
	{
		_fp_light_set_color(p_light, p_color);
	}

	_FORCE_INLINE_ void light_set_param(RID p_light, RSE::LightParam p_param, float p_value)
	{
		_fp_light_set_param(p_light, p_param, p_value);
	}

	_FORCE_INLINE_ void light_set_shadow(RID p_light, bool p_enabled)
	{
		_fp_light_set_shadow(p_light, p_enabled);
	}

	_FORCE_INLINE_ void light_set_projector(RID p_light, RID p_texture)
	{
		_fp_light_set_projector(p_light, p_texture);
	}

	_FORCE_INLINE_ void light_set_negative(RID p_light, bool p_enable)
	{
		_fp_light_set_negative(p_light, p_enable);
	}

	_FORCE_INLINE_ void light_set_cull_mask(RID p_light, uint32_t p_mask)
	{
		_fp_light_set_cull_mask(p_light, p_mask);
	}

	_FORCE_INLINE_ void light_set_distance_fade(
		RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length)
	{
		_fp_light_set_distance_fade(p_light, p_enabled, p_begin, p_shadow, p_length);
	}

	_FORCE_INLINE_ void light_set_reverse_cull_face_mode(RID p_light, bool p_enabled)
	{
		_fp_light_set_reverse_cull_face_mode(p_light, p_enabled);
	}

	_FORCE_INLINE_ void light_set_shadow_caster_mask(RID p_light, uint32_t p_caster_mask)
	{
		_fp_light_set_shadow_caster_mask(p_light, p_caster_mask);
	}

	_FORCE_INLINE_ uint32_t light_get_shadow_caster_mask(RID p_light)
	{
		return _fp_light_get_shadow_caster_mask(p_light);
	}

	_FORCE_INLINE_ void light_set_bake_mode(RID p_light, RSE::LightBakeMode p_bake_mode)
	{
		_fp_light_set_bake_mode(p_light, p_bake_mode);
	}

	_FORCE_INLINE_ void light_set_max_sdfgi_cascade(RID p_light, uint32_t p_cascade)
	{
		_fp_light_set_max_sdfgi_cascade(p_light, p_cascade);
	}

	_FORCE_INLINE_ void light_omni_set_shadow_mode(
		RID p_light, RSE::LightOmniShadowMode p_mode)
	{
		_fp_light_omni_set_shadow_mode(p_light, p_mode);
	}

	_FORCE_INLINE_ void light_directional_set_shadow_mode(
		RID p_light, RSE::LightDirectionalShadowMode p_mode)
	{
		_fp_light_directional_set_shadow_mode(p_light, p_mode);
	}

	_FORCE_INLINE_ void light_directional_set_blend_splits(RID p_light, bool p_enable)
	{
		_fp_light_directional_set_blend_splits(p_light, p_enable);
	}

	_FORCE_INLINE_ bool light_directional_get_blend_splits(RID p_light)
	{
		return _fp_light_directional_get_blend_splits(p_light);
	}

	_FORCE_INLINE_ void light_directional_set_sky_mode(
		RID p_light, RSE::LightDirectionalSkyMode p_mode)
	{
		_fp_light_directional_set_sky_mode(p_light, p_mode);
	}

	_FORCE_INLINE_ RSE::LightDirectionalSkyMode light_directional_get_sky_mode(RID p_light)
	{
		return _fp_light_directional_get_sky_mode(p_light);
	}

	_FORCE_INLINE_ RSE::LightDirectionalShadowMode light_directional_get_shadow_mode(
		RID p_light)
	{
		return _fp_light_directional_get_shadow_mode(p_light);
	}

	_FORCE_INLINE_ RSE::LightOmniShadowMode light_omni_get_shadow_mode(RID p_light)
	{
		return _fp_light_omni_get_shadow_mode(p_light);
	}

	_FORCE_INLINE_ void light_area_set_size(RID p_light, const Vector2& p_size)
	{
		_fp_light_area_set_size(p_light, p_size);
	}

	_FORCE_INLINE_ Vector2 light_area_get_size(RID p_light)
	{
		return _fp_light_area_get_size(p_light);
	}

	_FORCE_INLINE_ void light_area_set_normalize_energy(RID p_light, bool p_enabled)
	{
		_fp_light_area_set_normalize_energy(p_light, p_enabled);
	}

	_FORCE_INLINE_ bool light_area_get_normalize_energy(RID p_light)
	{
		return _fp_light_area_get_normalize_energy(p_light);
	}

	_FORCE_INLINE_ void light_area_set_texture(RID p_light, RID p_texture)
	{
		_fp_light_area_set_texture(p_light, p_texture);
	}

	_FORCE_INLINE_ RID light_area_get_texture(RID p_light)
	{
		return _fp_light_area_get_texture(p_light);
	}

	_FORCE_INLINE_ bool light_has_shadow(RID p_light)
	{
		return _fp_light_has_shadow(p_light);
	}

	_FORCE_INLINE_ bool light_has_projector(RID p_light)
	{
		return _fp_light_has_projector(p_light);
	}

	_FORCE_INLINE_ RSE::LightType light_get_type(RID p_light)
	{
		return _fp_light_get_type(p_light);
	}

	_FORCE_INLINE_ AABB light_get_aabb(RID p_light) { return _fp_light_get_aabb(p_light); }

	_FORCE_INLINE_ float light_get_param(RID p_light, RSE::LightParam p_param)
	{
		return _fp_light_get_param(p_light, p_param);
	}

	_FORCE_INLINE_ Color light_get_color(RID p_light)
	{
		return _fp_light_get_color(p_light);
	}

	_FORCE_INLINE_ bool light_get_reverse_cull_face_mode(RID p_light)
	{
		return _fp_light_get_reverse_cull_face_mode(p_light);
	}

	_FORCE_INLINE_ RSE::LightBakeMode light_get_bake_mode(RID p_light)
	{
		return _fp_light_get_bake_mode(p_light);
	}

	_FORCE_INLINE_ uint32_t light_get_max_sdfgi_cascade(RID p_light)
	{
		return _fp_light_get_max_sdfgi_cascade(p_light);
	}

	_FORCE_INLINE_ uint64_t light_get_version(RID p_light)
	{
		return _fp_light_get_version(p_light);
	}

	_FORCE_INLINE_ uint32_t light_get_cull_mask(RID p_light)
	{
		return _fp_light_get_cull_mask(p_light);
	}

	/* Light Instance API */
	_FORCE_INLINE_ RID light_instance_create(RID p_light)
	{
		return _fp_light_instance_create(p_light);
	}

	_FORCE_INLINE_ void light_instance_free(RID p_light_instance)
	{
		_fp_light_instance_free(p_light_instance);
	}

	_FORCE_INLINE_ void light_instance_set_transform(
		RID p_light_instance, const Transform3D& p_transform)
	{
		_fp_light_instance_set_transform(p_light_instance, p_transform);
	}

	_FORCE_INLINE_ void light_instance_set_aabb(RID p_light_instance, const AABB& p_aabb)
	{
		_fp_light_instance_set_aabb(p_light_instance, p_aabb);
	}

	_FORCE_INLINE_ void light_instance_set_shadow_transform(RID p_light_instance,
		const Projection& p_projection, const Transform3D& p_transform, float p_far, float p_split,
		int p_pass, float p_shadow_texel_size, float p_bias_scale = 1.0, float p_range_begin = 0,
		const Vector2& p_uv_scale = Vector2())
	{
		_fp_light_instance_set_shadow_transform(p_light_instance, p_projection, p_transform, p_far,
			p_split, p_pass, p_shadow_texel_size, p_bias_scale, p_range_begin, p_uv_scale);
	}

	_FORCE_INLINE_ void light_instance_mark_visible(RID p_light_instance)
	{
		_fp_light_instance_mark_visible(p_light_instance);
	}

	_FORCE_INLINE_ bool light_instances_can_render_shadow_cube() { return true; }

	_FORCE_INLINE_ bool light_instance_is_shadow_visible_at_position(
		RID p_light, const Vector3& p_position)
	{
		return _fp_light_instance_is_shadow_visible_at_position(p_light, p_position);
	}

	/* Probe API */
	_FORCE_INLINE_ RID reflection_probe_allocate()
	{
		return _fp_reflection_probe_allocate();
	}

	_FORCE_INLINE_ void reflection_probe_initialize(RID p_rid)
	{
		_fp_reflection_probe_initialize(p_rid);
	}

	_FORCE_INLINE_ void reflection_probe_free(RID p_rid)
	{
		_fp_reflection_probe_free(p_rid);
	}

	_FORCE_INLINE_ void reflection_probe_set_update_mode(
		RID p_probe, RSE::ReflectionProbeUpdateMode p_mode)
	{
		_fp_reflection_probe_set_update_mode(p_probe, p_mode);
	}

	_FORCE_INLINE_ void reflection_probe_set_resolution(RID p_probe, int p_resolution)
	{
		_fp_reflection_probe_set_resolution(p_probe, p_resolution);
	}

	_FORCE_INLINE_ void reflection_probe_set_intensity(RID p_probe, float p_intensity)
	{
		_fp_reflection_probe_set_intensity(p_probe, p_intensity);
	}

	_FORCE_INLINE_ void reflection_probe_set_blend_distance(
		RID p_probe, float p_blend_distance)
	{
		_fp_reflection_probe_set_blend_distance(p_probe, p_blend_distance);
	}

	_FORCE_INLINE_ void reflection_probe_set_ambient_mode(
		RID p_probe, RSE::ReflectionProbeAmbientMode p_mode)
	{
		_fp_reflection_probe_set_ambient_mode(p_probe, p_mode);
	}

	_FORCE_INLINE_ void reflection_probe_set_ambient_color(RID p_probe, const Color& p_color)
	{
		_fp_reflection_probe_set_ambient_color(p_probe, p_color);
	}

	_FORCE_INLINE_ void reflection_probe_set_ambient_energy(RID p_probe, float p_energy)
	{
		_fp_reflection_probe_set_ambient_energy(p_probe, p_energy);
	}

	_FORCE_INLINE_ void reflection_probe_set_max_distance(RID p_probe, float p_distance)
	{
		_fp_reflection_probe_set_max_distance(p_probe, p_distance);
	}

	_FORCE_INLINE_ void reflection_probe_set_size(RID p_probe, const Vector3& p_size)
	{
		_fp_reflection_probe_set_size(p_probe, p_size);
	}

	_FORCE_INLINE_ void reflection_probe_set_origin_offset(
		RID p_probe, const Vector3& p_offset)
	{
		_fp_reflection_probe_set_origin_offset(p_probe, p_offset);
	}

	_FORCE_INLINE_ void reflection_probe_set_as_interior(RID p_probe, bool p_enable)
	{
		_fp_reflection_probe_set_as_interior(p_probe, p_enable);
	}

	_FORCE_INLINE_ void reflection_probe_set_enable_box_projection(
		RID p_probe, bool p_enable)
	{
		_fp_reflection_probe_set_enable_box_projection(p_probe, p_enable);
	}

	_FORCE_INLINE_ void reflection_probe_set_enable_shadows(RID p_probe, bool p_enable)
	{
		_fp_reflection_probe_set_enable_shadows(p_probe, p_enable);
	}

	_FORCE_INLINE_ void reflection_probe_set_cull_mask(RID p_probe, uint32_t p_layers)
	{
		_fp_reflection_probe_set_cull_mask(p_probe, p_layers);
	}

	_FORCE_INLINE_ void reflection_probe_set_reflection_mask(RID p_probe, uint32_t p_layers)
	{
		_fp_reflection_probe_set_reflection_mask(p_probe, p_layers);
	}

	_FORCE_INLINE_ void reflection_probe_set_mesh_lod_threshold(RID p_probe, float p_ratio)
	{
		_fp_reflection_probe_set_mesh_lod_threshold(p_probe, p_ratio);
	}

	_FORCE_INLINE_ AABB reflection_probe_get_aabb(RID p_probe)
	{
		return _fp_reflection_probe_get_aabb(p_probe);
	}

	_FORCE_INLINE_ RSE::ReflectionProbeUpdateMode reflection_probe_get_update_mode(
		RID p_probe)
	{
		return _fp_reflection_probe_get_update_mode(p_probe);
	}

	_FORCE_INLINE_ uint32_t reflection_probe_get_cull_mask(RID p_probe)
	{
		return _fp_reflection_probe_get_cull_mask(p_probe);
	}

	_FORCE_INLINE_ uint32_t reflection_probe_get_reflection_mask(RID p_probe)
	{
		return _fp_reflection_probe_get_reflection_mask(p_probe);
	}

	_FORCE_INLINE_ Vector3 reflection_probe_get_size(RID p_probe)
	{
		return _fp_reflection_probe_get_size(p_probe);
	}

	_FORCE_INLINE_ Vector3 reflection_probe_get_origin_offset(RID p_probe)
	{
		return _fp_reflection_probe_get_origin_offset(p_probe);
	}

	_FORCE_INLINE_ float reflection_probe_get_origin_max_distance(RID p_probe)
	{
		return _fp_reflection_probe_get_origin_max_distance(p_probe);
	}

	_FORCE_INLINE_ bool reflection_probe_renders_shadows(RID p_probe)
	{
		return _fp_reflection_probe_renders_shadows(p_probe);
	}

	_FORCE_INLINE_ float reflection_probe_get_mesh_lod_threshold(RID p_probe)
	{
		return _fp_reflection_probe_get_mesh_lod_threshold(p_probe);
	}

	/* Reflection Atlas */
	_FORCE_INLINE_ RID reflection_atlas_create() { return _fp_reflection_atlas_create(); }

	_FORCE_INLINE_ void reflection_atlas_free(RID p_ref_atlas)
	{
		_fp_reflection_atlas_free(p_ref_atlas);
	}

	_FORCE_INLINE_ void reflection_atlas_set_size(
		RID p_ref_atlas, int p_reflection_size, int p_reflection_count)
	{
		_fp_reflection_atlas_set_size(p_ref_atlas, p_reflection_size, p_reflection_count);
	}

	_FORCE_INLINE_ int reflection_atlas_get_size(RID p_ref_atlas)
	{
		return _fp_reflection_atlas_get_size(p_ref_atlas);
	}

	/* Reflection Probe Instance */
	_FORCE_INLINE_ RID reflection_probe_instance_create(RID p_probe)
	{
		return _fp_reflection_probe_instance_create(p_probe);
	}

	_FORCE_INLINE_ void reflection_probe_instance_free(RID p_instance)
	{
		_fp_reflection_probe_instance_free(p_instance);
	}

	_FORCE_INLINE_ void reflection_probe_instance_set_transform(
		RID p_instance, const Transform3D& p_transform)
	{
		_fp_reflection_probe_instance_set_transform(p_instance, p_transform);
	}

	_FORCE_INLINE_ bool reflection_probe_has_atlas_index(RID p_instance)
	{
		return _fp_reflection_probe_has_atlas_index(p_instance);
	}

	_FORCE_INLINE_ void reflection_probe_release_atlas_index(RID p_instance)
	{
		_fp_reflection_probe_release_atlas_index(p_instance);
	}

	_FORCE_INLINE_ bool reflection_probe_instance_needs_redraw(RID p_instance)
	{
		return _fp_reflection_probe_instance_needs_redraw(p_instance);
	}

	_FORCE_INLINE_ bool reflection_probe_instance_has_reflection(RID p_instance)
	{
		return _fp_reflection_probe_instance_has_reflection(p_instance);
	}

	_FORCE_INLINE_ bool reflection_probe_instance_begin_render(
		RID p_instance, RID p_reflection_atlas)
	{
		return _fp_reflection_probe_instance_begin_render(p_instance, p_reflection_atlas);
	}

	_FORCE_INLINE_ bool reflection_probe_instance_end_render(
		RID p_instance, RID p_reflection_atlas)
	{
		return _fp_reflection_probe_instance_end_render(p_instance, p_reflection_atlas);
	}

	_FORCE_INLINE_ Ref<RenderSceneBuffers> reflection_probe_atlas_get_render_buffers(
		RID p_reflection_atlas)
	{
		return _fp_reflection_probe_atlas_get_render_buffers(p_reflection_atlas);
	}

	_FORCE_INLINE_ bool reflection_probe_instance_postprocess_step(RID p_instance)
	{
		return _fp_reflection_probe_instance_postprocess_step(p_instance);
	}

	/* Lightmap */
	_FORCE_INLINE_ RID lightmap_allocate() { return _fp_lightmap_allocate(); }

	_FORCE_INLINE_ void lightmap_initialize(RID p_rid) { _fp_lightmap_initialize(p_rid); }

	_FORCE_INLINE_ void lightmap_free(RID p_rid) { _fp_lightmap_free(p_rid); }

	_FORCE_INLINE_ void lightmap_set_textures(
		RID p_lightmap, RID p_light, bool p_uses_spherical_harmonics)
	{
		_fp_lightmap_set_textures(p_lightmap, p_light, p_uses_spherical_harmonics);
	}

	_FORCE_INLINE_ void lightmap_set_probe_bounds(RID p_lightmap, const AABB& p_bounds)
	{
		_fp_lightmap_set_probe_bounds(p_lightmap, p_bounds);
	}

	_FORCE_INLINE_ void lightmap_set_probe_interior(RID p_lightmap, bool p_interior)
	{
		_fp_lightmap_set_probe_interior(p_lightmap, p_interior);
	}

	_FORCE_INLINE_ void lightmap_set_probe_capture_data(RID p_lightmap,
		const PackedVector3Array& p_points, const PackedColorArray& p_point_sh,
		const PackedInt32Array& p_tetrahedra, const PackedInt32Array& p_bsp_tree)
	{
		_fp_lightmap_set_probe_capture_data(
			p_lightmap, p_points, p_point_sh, p_tetrahedra, p_bsp_tree);
	}

	_FORCE_INLINE_ void lightmap_set_baked_exposure_normalization(
		RID p_lightmap, float p_exposure)
	{
		_fp_lightmap_set_baked_exposure_normalization(p_lightmap, p_exposure);
	}

	_FORCE_INLINE_ PackedVector3Array lightmap_get_probe_capture_points(RID p_lightmap)
	{
		return _fp_lightmap_get_probe_capture_points(p_lightmap);
	}

	_FORCE_INLINE_ PackedColorArray lightmap_get_probe_capture_sh(RID p_lightmap)
	{
		return _fp_lightmap_get_probe_capture_sh(p_lightmap);
	}

	_FORCE_INLINE_ PackedInt32Array lightmap_get_probe_capture_tetrahedra(RID p_lightmap)
	{
		return _fp_lightmap_get_probe_capture_tetrahedra(p_lightmap);
	}

	_FORCE_INLINE_ PackedInt32Array lightmap_get_probe_capture_bsp_tree(RID p_lightmap)
	{
		return _fp_lightmap_get_probe_capture_bsp_tree(p_lightmap);
	}

	_FORCE_INLINE_ AABB lightmap_get_aabb(RID p_lightmap)
	{
		return _fp_lightmap_get_aabb(p_lightmap);
	}

	_FORCE_INLINE_ void lightmap_tap_sh_light(
		RID p_lightmap, const Vector3& p_point, Color* r_sh)
	{
		_fp_lightmap_tap_sh_light(p_lightmap, p_point, r_sh);
	}

	_FORCE_INLINE_ bool lightmap_is_interior(RID p_lightmap)
	{
		return _fp_lightmap_is_interior(p_lightmap);
	}

	_FORCE_INLINE_ void lightmap_set_probe_capture_update_speed(float p_speed)
	{
		_fp_lightmap_set_probe_capture_update_speed(p_speed);
	}

	_FORCE_INLINE_ float lightmap_get_probe_capture_update_speed()
	{
		return _fp_lightmap_get_probe_capture_update_speed();
	}

	_FORCE_INLINE_ void lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow)
	{
		_fp_lightmap_set_shadowmask_textures(p_lightmap, p_shadow);
	}

	_FORCE_INLINE_ RSE::ShadowmaskMode lightmap_get_shadowmask_mode(RID p_lightmap)
	{
		return _fp_lightmap_get_shadowmask_mode(p_lightmap);
	}

	_FORCE_INLINE_ void lightmap_set_shadowmask_mode(
		RID p_lightmap, RSE::ShadowmaskMode p_mode)
	{
		_fp_lightmap_set_shadowmask_mode(p_lightmap, p_mode);
	}

	/* Lightmap Instance */

	_FORCE_INLINE_ RID lightmap_instance_create(RID p_lightmap)
	{
		return _fp_lightmap_instance_create(p_lightmap);
	}

	_FORCE_INLINE_ void lightmap_instance_free(RID p_lightmap)
	{
		_fp_lightmap_instance_free(p_lightmap);
	}

	_FORCE_INLINE_ void lightmap_instance_set_transform(
		RID p_lightmap, const Transform3D& p_transform)
	{
		_fp_lightmap_instance_set_transform(p_lightmap, p_transform);
	}

	/* Shadow Atlas */
	_FORCE_INLINE_ RID shadow_atlas_create() { return _fp_shadow_atlas_create(); }

	_FORCE_INLINE_ void shadow_atlas_free(RID p_atlas) { _fp_shadow_atlas_free(p_atlas); }

	_FORCE_INLINE_ void shadow_atlas_set_size(
		RID p_atlas, int p_size, bool p_use_16_bits = true)
	{
		_fp_shadow_atlas_set_size(p_atlas, p_size, p_use_16_bits);
	}

	_FORCE_INLINE_ void shadow_atlas_set_quadrant_subdivision(
		RID p_atlas, int p_quadrant, int p_subdivision)
	{
		_fp_shadow_atlas_set_quadrant_subdivision(p_atlas, p_quadrant, p_subdivision);
	}

	_FORCE_INLINE_ bool shadow_atlas_update_light(
		RID p_atlas, RID p_light_instance, float p_coverage, uint64_t p_light_version)
	{
		return _fp_shadow_atlas_update_light(
			p_atlas, p_light_instance, p_coverage, p_light_version);
	}

	_FORCE_INLINE_ void shadow_atlas_update(RID p_atlas)
	{
		_fp_shadow_atlas_update(p_atlas);
	}

	_FORCE_INLINE_ void directional_shadow_atlas_set_size(int p_size, bool p_16_bits = true)
	{
		_fp_directional_shadow_atlas_set_size(p_size, p_16_bits);
	}

	_FORCE_INLINE_ int get_directional_light_shadow_size(RID p_light_instance)
	{
		return _fp_get_directional_light_shadow_size(p_light_instance);
	}

	_FORCE_INLINE_ void set_directional_shadow_count(int p_count)
	{
		_fp_set_directional_shadow_count(p_count);
	}
} // namespace RendererLightStorage



namespace RendererMaterialStorage
{

	/* GLOBAL SHADER UNIFORM API */
	inline void (*_fp_global_shader_parameter_remove)(const String& p_name) = nullptr;
	inline Vector<String> (*_fp_global_shader_parameter_get_list)() = nullptr;
	inline RSE::GlobalShaderParameterType (*_fp_global_shader_parameter_get_type)(
		const String& p_name) = nullptr;
	inline void (*_fp_global_shader_parameters_load_settings)(bool p_load_textures) = nullptr;
	inline void (*_fp_global_shader_parameters_clear)() = nullptr;
	inline int32_t (*_fp_global_shader_parameters_instance_allocate)(RID p_instance) = nullptr;
	inline void (*_fp_global_shader_parameters_instance_free)(RID p_instance) = nullptr;
	inline void (*_fp_finalize)() = nullptr;

	/* SHADER API */
	inline RID (*_fp_shader_allocate)() = nullptr;
	inline void (*_fp_shader_initialize)(RID p_rid, bool p_embedded) = nullptr;
	inline void (*_fp_shader_free)(RID p_rid) = nullptr;
	inline void (*_fp_shader_set_code)(RID p_shader, const String& p_code) = nullptr;
	inline void (*_fp_shader_set_path_hint)(RID p_shader, const String& p_path) = nullptr;
	inline String (*_fp_shader_get_code)(RID p_shader) = nullptr;
	inline void (*_fp_shader_set_default_texture_parameter)(
		RID p_shader, const String& p_name, RID p_texture, int p_index) = nullptr;
	inline RID(*_fp_shader_get_default_texture_parameter)
	(RID p_shader, const String& p_name, int p_index) = nullptr;
	inline RenderingServerTypes::ShaderNativeSourceCode (*_fp_shader_get_native_source_code)(
		RID p_shader) = nullptr;
	inline void (*_fp_shader_embedded_set_lock)() = nullptr;
	inline const HashSet<RID>& (*_fp_shader_embedded_set_get)() = nullptr;
	inline void (*_fp_shader_embedded_set_unlock)() = nullptr;

	/* MATERIAL API */
	inline RID (*_fp_material_allocate)() = nullptr;
	inline void (*_fp_material_initialize)(RID p_rid) = nullptr;
	inline void (*_fp_material_free)(RID p_rid) = nullptr;
	inline void (*_fp_material_set_render_priority)(RID p_material, int priority) = nullptr;
	inline void (*_fp_material_set_shader)(RID p_shader_material, RID p_shader) = nullptr;
	inline void (*_fp_material_set_next_pass)(RID p_material, RID p_next_material) = nullptr;
	inline bool (*_fp_material_is_animated)(RID p_material) = nullptr;
	inline bool (*_fp_material_casts_shadows)(RID p_material) = nullptr;
	inline RSE::CullMode (*_fp_material_get_cull_mode)(RID p_material) = nullptr;
	inline void (*_fp_material_set_param_ubo)(
		RID p_material, const uint8_t* p_data, uint32_t p_size) = nullptr;

	inline void (*_fp_material_update_dependency)(RID p_material, DependencyTracker* p_instance) = nullptr;

    template <typename StorageImpl>
    inline void bind()
    {
        /* GLOBAL SHADER UNIFORM API */
        _fp_global_shader_parameter_remove = &StorageImpl::global_shader_parameter_remove;
        _fp_global_shader_parameter_get_list = &StorageImpl::global_shader_parameter_get_list;
        _fp_global_shader_parameter_get_type = &StorageImpl::global_shader_parameter_get_type;
        _fp_global_shader_parameters_load_settings = &StorageImpl::global_shader_parameters_load_settings;
        _fp_global_shader_parameters_clear = &StorageImpl::global_shader_parameters_clear;
        _fp_global_shader_parameters_instance_allocate = &StorageImpl::global_shader_parameters_instance_allocate;
        _fp_global_shader_parameters_instance_free = &StorageImpl::global_shader_parameters_instance_free;
        _fp_finalize = &StorageImpl::finalize;

        /* SHADER API */
        _fp_shader_allocate = &StorageImpl::shader_allocate;
        _fp_shader_initialize = &StorageImpl::shader_initialize;
        _fp_shader_free = &StorageImpl::shader_free;
        _fp_shader_set_code = &StorageImpl::shader_set_code;
        _fp_shader_set_path_hint = &StorageImpl::shader_set_path_hint;
        _fp_shader_get_code = &StorageImpl::shader_get_code;
        _fp_shader_set_default_texture_parameter = &StorageImpl::shader_set_default_texture_parameter;
        _fp_shader_get_default_texture_parameter = &StorageImpl::shader_get_default_texture_parameter;
        _fp_shader_get_native_source_code = &StorageImpl::shader_get_native_source_code;
        _fp_shader_embedded_set_lock = &StorageImpl::shader_embedded_set_lock;
        _fp_shader_embedded_set_get = &StorageImpl::shader_embedded_set_get;
        _fp_shader_embedded_set_unlock = &StorageImpl::shader_embedded_set_unlock;

        /* MATERIAL API */
        _fp_material_allocate = &StorageImpl::material_allocate;
        _fp_material_initialize = &StorageImpl::material_initialize;
        _fp_material_free = &StorageImpl::material_free;
        _fp_material_set_render_priority = &StorageImpl::material_set_render_priority;
        _fp_material_set_shader = &StorageImpl::material_set_shader;
        _fp_material_set_next_pass = &StorageImpl::material_set_next_pass;
        _fp_material_is_animated = &StorageImpl::material_is_animated;
        _fp_material_casts_shadows = &StorageImpl::material_casts_shadows;
        _fp_material_get_cull_mode = &StorageImpl::material_get_cull_mode;
        _fp_material_set_param_ubo = &StorageImpl::material_set_param_ubo;
        _fp_material_update_dependency = &StorageImpl::material_update_dependency;
    }

    /* GLOBAL SHADER UNIFORM API */
    _FORCE_INLINE_ void global_shader_parameter_remove(const String& p_name)
    {
        _fp_global_shader_parameter_remove(p_name);
    }

    _FORCE_INLINE_ Vector<String> global_shader_parameter_get_list()
    {
        return _fp_global_shader_parameter_get_list();
    }

    _FORCE_INLINE_ RSE::GlobalShaderParameterType global_shader_parameter_get_type(
        const String& p_name)
    {
        return _fp_global_shader_parameter_get_type(p_name);
    }

    _FORCE_INLINE_ void global_shader_parameters_load_settings(bool p_load_textures = true)
    {
        _fp_global_shader_parameters_load_settings(p_load_textures);
    }

    _FORCE_INLINE_ void global_shader_parameters_clear()
    {
        _fp_global_shader_parameters_clear();
    }

    _FORCE_INLINE_ int32_t global_shader_parameters_instance_allocate(RID p_instance)
    {
        return _fp_global_shader_parameters_instance_allocate(p_instance);
    }

    _FORCE_INLINE_ void global_shader_parameters_instance_free(RID p_instance)
    {
        _fp_global_shader_parameters_instance_free(p_instance);
    }

    /* SHADER API */
    _FORCE_INLINE_ RID shader_allocate()
    {
        return _fp_shader_allocate();
    }

    _FORCE_INLINE_ void shader_initialize(RID p_rid, bool p_embedded = true)
    {
        _fp_shader_initialize(p_rid, p_embedded);
    }

    _FORCE_INLINE_ void shader_free(RID p_rid)
    {
        _fp_shader_free(p_rid);
    }

    _FORCE_INLINE_ void shader_set_code(RID p_shader, const String& p_code)
    {
        _fp_shader_set_code(p_shader, p_code);
    }

    _FORCE_INLINE_ void shader_set_path_hint(RID p_shader, const String& p_path)
    {
        _fp_shader_set_path_hint(p_shader, p_path);
    }

    _FORCE_INLINE_ String shader_get_code(RID p_shader)
    {
        return _fp_shader_get_code(p_shader);
    }

    _FORCE_INLINE_ void shader_set_default_texture_parameter(
        RID p_shader, const String& p_name, RID p_texture, int p_index)
    {
        _fp_shader_set_default_texture_parameter(p_shader, p_name, p_texture, p_index);
    }

    _FORCE_INLINE_ RID shader_get_default_texture_parameter(
        RID p_shader, const String& p_name, int p_index)
    {
        return _fp_shader_get_default_texture_parameter(p_shader, p_name, p_index);
    }

    _FORCE_INLINE_ RenderingServerTypes::ShaderNativeSourceCode shader_get_native_source_code(
        RID p_shader)
    {
        return _fp_shader_get_native_source_code(p_shader);
    }

    _FORCE_INLINE_ void shader_embedded_set_lock()
    {
        _fp_shader_embedded_set_lock();
    }

    _FORCE_INLINE_ const HashSet<RID>& shader_embedded_set_get()
    {
        return _fp_shader_embedded_set_get();
    }

    _FORCE_INLINE_ void shader_embedded_set_unlock()
    {
        _fp_shader_embedded_set_unlock();
    }

    /* MATERIAL API */
    _FORCE_INLINE_ RID material_allocate()
    {
        return _fp_material_allocate();
    }

    _FORCE_INLINE_ void material_initialize(RID p_rid)
    {
        _fp_material_initialize(p_rid);
    }

    _FORCE_INLINE_ void material_free(RID p_rid)
    {
        _fp_material_free(p_rid);
    }

    _FORCE_INLINE_ void material_set_render_priority(RID p_material, int priority)
    {
        _fp_material_set_render_priority(p_material, priority);
    }

    _FORCE_INLINE_ void material_set_shader(RID p_shader_material, RID p_shader)
    {
        _fp_material_set_shader(p_shader_material, p_shader);
    }

    _FORCE_INLINE_ void material_set_next_pass(RID p_material, RID p_next_material)
    {
        _fp_material_set_next_pass(p_material, p_next_material);
    }

    _FORCE_INLINE_ bool material_is_animated(RID p_material)
    {
        return _fp_material_is_animated(p_material);
    }

    _FORCE_INLINE_ bool material_casts_shadows(RID p_material)
    {
        return _fp_material_casts_shadows(p_material);
    }

    _FORCE_INLINE_ void material_set_param_ubo(
        RID p_material, const uint8_t* p_data, uint32_t p_size)
    {
        _fp_material_set_param_ubo(p_material, p_data, p_size);
    }

    _FORCE_INLINE_ RSE::CullMode material_get_cull_mode(RID p_material)
    {
        return _fp_material_get_cull_mode(p_material);
    }



    _FORCE_INLINE_ void material_update_dependency(RID p_material, DependencyTracker* p_instance)
    {
        _fp_material_update_dependency(p_material, p_instance);
    }

    _FORCE_INLINE_ void finalize()
    {
        if (_fp_finalize) {
            _fp_finalize();
        }
    }
} // namespace RendererMaterialStorage

using InterpolationData = Pair<LocalVector<RID>, Pair<FixedArray<LocalVector<RID>, 2>, uint32_t>>;
inline void interpolation_data_notify_free_multimesh(InterpolationData& r_data, RID p_rid)
{
	r_data.first.erase_multiple_unordered(p_rid);
	r_data.second.first[0].erase_multiple_unordered(p_rid);
	r_data.second.first[1].erase_multiple_unordered(p_rid);
}

namespace RendererMeshStorage
{

    /* MESH API */

    inline RID (*mesh_allocate)() = nullptr;
    inline void (*mesh_initialize)(RID p_rid) = nullptr;
    inline void (*mesh_free)(RID p_rid) = nullptr;

    inline void (*mesh_set_blend_shape_count)(RID p_mesh, int p_blend_shape_count) = nullptr;
    inline bool (*mesh_needs_instance)(RID p_mesh, bool p_has_skeleton) = nullptr;

    inline void (*mesh_add_surface)(
        RID p_mesh, const RenderingServerTypes::SurfaceData& p_surface) = nullptr;

    inline int (*mesh_get_blend_shape_count)(RID p_mesh) = nullptr;

    inline void (*mesh_set_blend_shape_mode)(RID p_mesh, RSE::BlendShapeMode p_mode) = nullptr;
    inline RSE::BlendShapeMode (*mesh_get_blend_shape_mode)(RID p_mesh) = nullptr;

    inline void (*mesh_surface_update_vertex_region)(
        RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data) = nullptr;
    inline void (*mesh_surface_update_attribute_region)(
        RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data) = nullptr;
    inline void (*mesh_surface_update_skin_region)(
        RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data) = nullptr;
    inline void (*mesh_surface_update_index_region)(
        RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data) = nullptr;

    inline void (*mesh_surface_set_material)(RID p_mesh, int p_surface, RID p_material) = nullptr;
    inline RID (*mesh_surface_get_material)(RID p_mesh, int p_surface) = nullptr;

    inline RenderingServerTypes::SurfaceData (*mesh_get_surface)(RID p_mesh, int p_surface) = nullptr;

    inline RID (*mesh_surface_get_vertex_buffer_rd_rid)(RID p_mesh, int p_surface) = nullptr;
    inline RID (*mesh_surface_get_attribute_buffer_rd_rid)(RID p_mesh, int p_surface) = nullptr;
    inline RID (*mesh_surface_get_skin_buffer_rd_rid)(RID p_mesh, int p_surface) = nullptr;
    inline RID (*mesh_surface_get_index_buffer_rd_rid)(RID p_mesh, int p_surface) = nullptr;

    inline int (*mesh_get_surface_count)(RID p_mesh) = nullptr;

    inline void (*mesh_set_custom_aabb)(RID p_mesh, const AABB& p_aabb) = nullptr;
    inline AABB (*mesh_get_custom_aabb)(RID p_mesh) = nullptr;
    inline AABB (*mesh_get_aabb)(RID p_mesh, RID p_skeleton) = nullptr;

    inline void (*mesh_set_path)(RID p_mesh, const String& p_path) = nullptr;
    inline String (*mesh_get_path)(RID p_mesh) = nullptr;
    inline void (*mesh_set_shadow_mesh)(RID p_mesh, RID p_shadow_mesh) = nullptr;

    inline void (*mesh_clear)(RID p_mesh) = nullptr;
    inline void (*mesh_surface_remove)(RID p_mesh, int p_surface) = nullptr;
    inline void (*mesh_debug_usage)(List<RenderingServerTypes::MeshInfo>* r_info) = nullptr;

    /* MESH INSTANCE API */

    inline RID (*mesh_instance_create)(RID p_base) = nullptr;
    inline void (*mesh_instance_free)(RID p_mesh_instance) = nullptr;
    inline void (*mesh_instance_set_skeleton)(RID p_mesh_instance, RID p_skeleton) = nullptr;
    inline void (*mesh_instance_set_blend_shape_weight)(
        RID p_mesh_instance, int p_shape, float p_weight) = nullptr;
    inline void (*mesh_instance_check_for_update)(RID p_mesh_instance) = nullptr;
    inline void (*mesh_instance_set_canvas_item_transform)(
        RID p_mesh_instance, const Transform2D& p_transform) = nullptr;
    inline void (*update_mesh_instances)() = nullptr;

    /* MULTIMESH STRUCTS & BACKEND DISPATCH HOOKS */

    using MultiMeshInterpolator = FlatTuple<RSE::MultimeshTransformFormat, bool, bool, int, int, int, int, int, int, bool, bool, bool, Vector<float>, Vector<float>, Vector<float>>;
    inline MultiMeshInterpolator make_multimesh_interpolator()
    {
        return MultiMeshInterpolator(RSE::MULTIMESH_TRANSFORM_3D, false, false, 0, 0, 0, 0, 0, 0, false, false, false, Vector<float>(), Vector<float>(), Vector<float>());
    }

    inline RID (*_multimesh_allocate)() = nullptr;
    inline void (*_multimesh_initialize)(RID p_rid) = nullptr;
    inline void (*_multimesh_free)(RID p_rid) = nullptr;

    inline void (*_multimesh_allocate_data)(RID p_multimesh, int p_instances,
        RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors,
        bool p_use_custom_data, bool p_use_indirect) = nullptr;

    inline int (*_multimesh_get_instance_count)(RID p_multimesh) = nullptr;

    inline void (*_multimesh_set_mesh)(RID p_multimesh, RID p_mesh) = nullptr;
    inline void (*_multimesh_instance_set_transform)(
        RID p_multimesh, int p_index, const Transform3D& p_transform) = nullptr;
    inline void (*_multimesh_instance_set_transform_2d)(
        RID p_multimesh, int p_index, const Transform2D& p_transform) = nullptr;
    inline void (*_multimesh_instance_set_color)(
        RID p_multimesh, int p_index, const Color& p_color) = nullptr;
    inline void (*_multimesh_instance_set_custom_data)(
        RID p_multimesh, int p_index, const Color& p_color) = nullptr;

    inline void (*_multimesh_set_custom_aabb)(RID p_multimesh, const AABB& p_aabb) = nullptr;
    inline AABB (*_multimesh_get_custom_aabb)(RID p_multimesh) = nullptr;

    inline RID (*_multimesh_get_mesh)(RID p_multimesh) = nullptr;

    inline Transform3D (*_multimesh_instance_get_transform)(RID p_multimesh, int p_index) = nullptr;
    inline Transform2D (*_multimesh_instance_get_transform_2d)(RID p_multimesh, int p_index) = nullptr;
    inline Color (*_multimesh_instance_get_color)(RID p_multimesh, int p_index) = nullptr;
    inline Color (*_multimesh_instance_get_custom_data)(RID p_multimesh, int p_index) = nullptr;

    inline void (*_multimesh_set_buffer)(RID p_multimesh, const Vector<float>& p_buffer) = nullptr;
    inline RID (*_multimesh_get_command_buffer_rd_rid)(RID p_multimesh) = nullptr;
    inline RID (*_multimesh_get_buffer_rd_rid)(RID p_multimesh) = nullptr;
    inline Vector<float> (*_multimesh_get_buffer)(RID p_multimesh) = nullptr;

    inline void (*_multimesh_set_visible_instances)(RID p_multimesh, int p_visible) = nullptr;
    inline int (*_multimesh_get_visible_instances)(RID p_multimesh) = nullptr;

    inline AABB (*_multimesh_get_aabb)(RID p_multimesh) = nullptr;

    inline MultiMeshInterpolator* (*_multimesh_get_interpolator)(RID p_multimesh) = nullptr;

    /* MULTIMESH PUBLIC FRONTEND API */

    _FORCE_INLINE_ RID multimesh_allocate() { return _multimesh_allocate(); }
    _FORCE_INLINE_ void multimesh_initialize(RID p_rid) { _multimesh_initialize(p_rid); }
    _FORCE_INLINE_ void multimesh_free(RID p_rid) { _multimesh_free(p_rid); }

    void multimesh_allocate_data(RID p_multimesh, int p_instances,
        RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors = false,
        bool p_use_custom_data = false, bool p_use_indirect = false);

    int multimesh_get_instance_count(RID p_multimesh);

    void multimesh_set_mesh(RID p_multimesh, RID p_mesh);
    void multimesh_instance_set_transform(
        RID p_multimesh, int p_index, const Transform3D& p_transform);
    void multimesh_instance_set_transform_2d(
        RID p_multimesh, int p_index, const Transform2D& p_transform);
    void multimesh_instance_set_color(RID p_multimesh, int p_index, const Color& p_color);
    void multimesh_instance_set_custom_data(
        RID p_multimesh, int p_index, const Color& p_color);

    void multimesh_set_custom_aabb(RID p_multimesh, const AABB& p_aabb);
    AABB multimesh_get_custom_aabb(RID p_multimesh);

    RID multimesh_get_mesh(RID p_multimesh);

    Transform3D multimesh_instance_get_transform(RID p_multimesh, int p_index);
    Transform2D multimesh_instance_get_transform_2d(RID p_multimesh, int p_index);
    Color multimesh_instance_get_color(RID p_multimesh, int p_index);
    Color multimesh_instance_get_custom_data(RID p_multimesh, int p_index);

    void multimesh_set_buffer(RID p_multimesh, const Vector<float>& p_buffer);
    RID multimesh_get_command_buffer_rd_rid(RID p_multimesh);
    RID multimesh_get_buffer_rd_rid(RID p_multimesh);
    Vector<float> multimesh_get_buffer(RID p_multimesh);

    void multimesh_set_buffer_interpolated(
        RID p_multimesh, const Vector<float>& p_buffer, const Vector<float>& p_buffer_prev);
    void multimesh_set_physics_interpolated(RID p_multimesh, bool p_interpolated);
    void multimesh_set_physics_interpolation_quality(
        RID p_multimesh, RSE::MultimeshPhysicsInterpolationQuality p_quality);
    void multimesh_instance_reset_physics_interpolation(RID p_multimesh, int p_index);
    void multimesh_instances_reset_physics_interpolation(RID p_multimesh);

    void multimesh_set_visible_instances(RID p_multimesh, int p_visible);
    int multimesh_get_visible_instances(RID p_multimesh);

    AABB multimesh_get_aabb(RID p_multimesh);
    void _multimesh_add_to_interpolation_lists(RID p_multimesh, MultiMeshInterpolator& r_mmi);
    /* SKELETON API */

    inline RID (*skeleton_allocate)() = nullptr;
    inline void (*skeleton_initialize)(RID p_rid) = nullptr;
    inline void (*skeleton_free)(RID p_rid) = nullptr;

    inline void (*skeleton_allocate_data)(
        RID p_skeleton, int p_bones, bool p_2d_skeleton) = nullptr;
    inline void (*skeleton_set_base_transform_2d)(
        RID p_skeleton, const Transform2D& p_base_transform) = nullptr;
    inline int (*skeleton_get_bone_count)(RID p_skeleton) = nullptr;
    inline void (*skeleton_bone_set_transform)(
        RID p_skeleton, int p_bone, const Transform3D& p_transform) = nullptr;
    inline Transform3D (*skeleton_bone_get_transform)(RID p_skeleton, int p_bone) = nullptr;
    inline void (*skeleton_bone_set_transform_2d)(
        RID p_skeleton, int p_bone, const Transform2D& p_transform) = nullptr;
    inline Transform2D (*skeleton_bone_get_transform_2d)(RID p_skeleton, int p_bone) = nullptr;

    inline void (*skeleton_update_dependency)(RID p_base, DependencyTracker* p_instance) = nullptr;

    /* INTERPOLATION */

    inline InterpolationData _interpolation_data;

    void update_interpolation_tick(bool p_process = true);
    void update_interpolation_frame(bool p_process = true);
} // namespace RendererMeshStorage

namespace RendererParticlesStorage
{
	/* PARTICLES FUNCTION POINTERS */
	inline RID (*particles_allocate)() = nullptr;
	inline void (*particles_initialize)(RID p_rid) = nullptr;
	inline void (*particles_free)(RID p_rid) = nullptr;

	inline void (*particles_set_mode)(RID p_particles, RSE::ParticlesMode p_mode) = nullptr;

	inline void (*particles_set_emitting)(RID p_particles, bool p_emitting) = nullptr;
	inline bool (*particles_get_emitting)(RID p_particles) = nullptr;

	inline void (*particles_set_amount)(RID p_particles, int p_amount) = nullptr;
	inline void (*particles_set_amount_ratio)(RID p_particles, float p_amount_ratio) = nullptr;
	inline void (*particles_set_lifetime)(RID p_particles, double p_lifetime) = nullptr;
	inline void (*particles_set_one_shot)(RID p_particles, bool p_one_shot) = nullptr;
	inline void (*particles_set_pre_process_time)(RID p_particles, double p_time) = nullptr;
	inline void (*particles_request_process_time)(
		RID p_particles, real_t p_request_process_time, real_t p_request_process_time_residual) = nullptr;
	inline void (*particles_set_explosiveness_ratio)(RID p_particles, real_t p_ratio) = nullptr;
	inline void (*particles_set_randomness_ratio)(RID p_particles, real_t p_ratio) = nullptr;
	inline void (*particles_set_custom_aabb)(RID p_particles, const AABB &p_aabb) = nullptr;
	inline void (*particles_set_speed_scale)(RID p_particles, double p_scale) = nullptr;
	inline void (*particles_set_use_local_coordinates)(RID p_particles, bool p_enable) = nullptr;
	inline void (*particles_set_process_material)(RID p_particles, RID p_material) = nullptr;
	inline RID (*particles_get_process_material)(RID p_particles) = nullptr;
	inline void (*particles_set_fixed_fps)(RID p_particles, int p_fps) = nullptr;
	inline void (*particles_set_interpolate)(RID p_particles, bool p_enable) = nullptr;
	inline void (*particles_set_fractional_delta)(RID p_particles, bool p_enable) = nullptr;
	inline void (*particles_set_collision_base_size)(RID p_particles, real_t p_size) = nullptr;

	inline void (*particles_set_transform_align)(
		RID p_particles, RSE::ParticlesTransformAlign p_transform_align) = nullptr;
	inline void (*particles_set_transform_align_channel_filter)(
		RID p_particles, RSE::ParticlesTransformAlignCustomSrc p_channel_filter) = nullptr;
	inline void (*particles_set_transform_align_axis)(
		RID p_particles, RSE::ParticlesTransformAlignAxis p_rotation_axis) = nullptr;

	inline void (*particles_set_seed)(RID p_particles, uint32_t p_seed) = nullptr;

	inline void (*particles_set_trails)(RID p_particles, bool p_enable, double p_length) = nullptr;
	inline void (*particles_set_trail_bind_poses)(
		RID p_particles, const Vector<Transform3D> &p_bind_poses) = nullptr;

	inline void (*particles_restart)(RID p_particles) = nullptr;
	inline void (*particles_emit)(
		RID p_particles, const Transform3D &p_transform, const Vector3 &p_velocity,
		const Color &p_color, const Color &p_custom, uint32_t p_emit_flags) = nullptr;
	inline void (*particles_set_subemitter)(RID p_particles, RID p_subemitter_particles) = nullptr;

	inline bool (*particles_is_inactive)(RID p_particles) = nullptr;

	inline void (*particles_set_draw_order)(RID p_particles, RSE::ParticlesDrawOrder p_order) = nullptr;

	inline void (*particles_set_draw_passes)(RID p_particles, int p_count) = nullptr;
	inline void (*particles_set_draw_pass_mesh)(RID p_particles, int p_pass, RID p_mesh) = nullptr;

	inline void (*particles_request_process)(RID p_particles) = nullptr;
	inline AABB (*particles_get_current_aabb)(RID p_particles) = nullptr;
	inline AABB (*particles_get_aabb)(RID p_particles) = nullptr;

	inline void (*particles_set_emission_transform)(
		RID p_particles, const Transform3D &p_transform) = nullptr;
	inline void (*particles_set_emitter_velocity)(RID p_particles, const Vector3 &p_velocity) = nullptr;
	inline void (*particles_set_interp_to_end)(RID p_particles, float p_interp_to_end) = nullptr;

	inline int (*particles_get_draw_passes)(RID p_particles) = nullptr;
	inline RID (*particles_get_draw_pass_mesh)(RID p_particles, int p_pass) = nullptr;

	inline void (*particles_set_view_axis)(
		RID p_particles, const Vector3 &p_axis, const Vector3 &p_up_axis) = nullptr;

	inline void (*particles_add_collision)(RID p_particles, RID p_particles_collision_instance) = nullptr;
	inline void (*particles_remove_collision)(RID p_particles, RID p_particles_collision_instance) = nullptr;

	inline void (*update_particles)() = nullptr;

	/* PARTICLES COLLISION FUNCTION POINTERS */
	inline RID (*particles_collision_allocate)() = nullptr;
	inline void (*particles_collision_initialize)(RID p_rid) = nullptr;
	inline void (*particles_collision_free)(RID p_rid) = nullptr;

	inline void (*particles_collision_set_collision_type)(
		RID p_particles_collision, RSE::ParticlesCollisionType p_type) = nullptr;
	inline void (*particles_collision_set_cull_mask)(
		RID p_particles_collision, uint32_t p_cull_mask) = nullptr;
	inline void (*particles_collision_set_sphere_radius)(
		RID p_particles_collision, real_t p_radius) = nullptr;
	inline void (*particles_collision_set_box_extents)(
		RID p_particles_collision, const Vector3 &p_extents) = nullptr;
	inline void (*particles_collision_set_attractor_strength)(
		RID p_particles_collision, real_t p_strength) = nullptr;
	inline void (*particles_collision_set_attractor_directionality)(
		RID p_particles_collision, real_t p_directionality) = nullptr;
	inline void (*particles_collision_set_attractor_attenuation)(
		RID p_particles_collision, real_t p_curve) = nullptr;
	inline void (*particles_collision_set_field_texture)(
		RID p_particles_collision, RID p_texture) = nullptr;
	inline void (*particles_collision_height_field_update)(RID p_particles_collision) = nullptr;
	inline void (*particles_collision_set_height_field_resolution)(
		RID p_particles_collision, RSE::ParticlesCollisionHeightfieldResolution p_resolution) = nullptr;
	inline AABB (*particles_collision_get_aabb)(RID p_particles_collision) = nullptr;
	inline bool (*particles_collision_is_heightfield)(RID p_particles_collision) = nullptr;
	inline uint32_t (*particles_collision_get_height_field_mask)(RID p_particles_collision) = nullptr;
	inline void (*particles_collision_set_height_field_mask)(
		RID p_particles_collision, uint32_t p_heightfield_mask) = nullptr;
	inline uint32_t (*particles_collision_get_cull_mask)(RID p_particles_collision) = nullptr;

	inline RID (*particles_collision_instance_create)(RID p_collision) = nullptr;
	inline void (*particles_collision_instance_free)(RID p_rid) = nullptr;
	inline void (*particles_collision_instance_set_transform)(
		RID p_collision_instance, const Transform3D &p_transform) = nullptr;
	inline void (*particles_collision_instance_set_active)(
		RID p_collision_instance, bool p_active) = nullptr;

	/* BIND TEMPLATE */
	template <typename T>
	inline void bind()
	{
		particles_allocate = T::particles_allocate;
		particles_initialize = T::particles_initialize;
		particles_free = T::particles_free;

		particles_set_mode = T::particles_set_mode;

		particles_set_emitting = T::particles_set_emitting;
		particles_get_emitting = T::particles_get_emitting;

		particles_set_amount = T::particles_set_amount;
		particles_set_amount_ratio = T::particles_set_amount_ratio;
		particles_set_lifetime = T::particles_set_lifetime;
		particles_set_one_shot = T::particles_set_one_shot;
		particles_set_pre_process_time = T::particles_set_pre_process_time;
		particles_request_process_time = T::particles_request_process_time;
		particles_set_explosiveness_ratio = T::particles_set_explosiveness_ratio;
		particles_set_randomness_ratio = T::particles_set_randomness_ratio;
		particles_set_custom_aabb = T::particles_set_custom_aabb;
		particles_set_speed_scale = T::particles_set_speed_scale;
		particles_set_use_local_coordinates = T::particles_set_use_local_coordinates;
		particles_set_process_material = T::particles_set_process_material;
		particles_get_process_material = T::particles_get_process_material;
		particles_set_fixed_fps = T::particles_set_fixed_fps;
		particles_set_interpolate = T::particles_set_interpolate;
		particles_set_fractional_delta = T::particles_set_fractional_delta;
		particles_set_collision_base_size = T::particles_set_collision_base_size;

		particles_set_transform_align = T::particles_set_transform_align;
		particles_set_transform_align_channel_filter = T::particles_set_transform_align_channel_filter;
		particles_set_transform_align_axis = T::particles_set_transform_align_axis;

		particles_set_seed = T::particles_set_seed;

		particles_set_trails = T::particles_set_trails;
		particles_set_trail_bind_poses = T::particles_set_trail_bind_poses;

		particles_restart = T::particles_restart;
		particles_emit = T::particles_emit;
		particles_set_subemitter = T::particles_set_subemitter;

		particles_is_inactive = T::particles_is_inactive;

		particles_set_draw_order = T::particles_set_draw_order;

		particles_set_draw_passes = T::particles_set_draw_passes;
		particles_set_draw_pass_mesh = T::particles_set_draw_pass_mesh;

		particles_request_process = T::particles_request_process;
		particles_get_current_aabb = T::particles_get_current_aabb;
		particles_get_aabb = T::particles_get_aabb;

		particles_set_emission_transform = T::particles_set_emission_transform;
		particles_set_emitter_velocity = T::particles_set_emitter_velocity;
		particles_set_interp_to_end = T::particles_set_interp_to_end;

		particles_get_draw_passes = T::particles_get_draw_passes;
		particles_get_draw_pass_mesh = T::particles_get_draw_pass_mesh;

		particles_set_view_axis = T::particles_set_view_axis;

		particles_add_collision = T::particles_add_collision;
		particles_remove_collision = T::particles_remove_collision;

		update_particles = T::update_particles;

		particles_collision_allocate = T::particles_collision_allocate;
		particles_collision_initialize = T::particles_collision_initialize;
		particles_collision_free = T::particles_collision_free;

		particles_collision_set_collision_type = T::particles_collision_set_collision_type;
		particles_collision_set_cull_mask = T::particles_collision_set_cull_mask;
		particles_collision_set_sphere_radius = T::particles_collision_set_sphere_radius;
		particles_collision_set_box_extents = T::particles_collision_set_box_extents;
		particles_collision_set_attractor_strength = T::particles_collision_set_attractor_strength;
		particles_collision_set_attractor_directionality = T::particles_collision_set_attractor_directionality;
		particles_collision_set_attractor_attenuation = T::particles_collision_set_attractor_attenuation;
		particles_collision_set_field_texture = T::particles_collision_set_field_texture;
		particles_collision_height_field_update = T::particles_collision_height_field_update;
		particles_collision_set_height_field_resolution = T::particles_collision_set_height_field_resolution;
		particles_collision_get_aabb = T::particles_collision_get_aabb;
		particles_collision_is_heightfield = T::particles_collision_is_heightfield;
		particles_collision_get_height_field_mask = T::particles_collision_get_height_field_mask;
		particles_collision_set_height_field_mask = T::particles_collision_set_height_field_mask;
		particles_collision_get_cull_mask = T::particles_collision_get_cull_mask;

		particles_collision_instance_create = T::particles_collision_instance_create;
		particles_collision_instance_free = T::particles_collision_instance_free;
		particles_collision_instance_set_transform = T::particles_collision_instance_set_transform;
		particles_collision_instance_set_active = T::particles_collision_instance_set_active;
	}
} // namespace RendererParticlesStorage


template <typename ElemT, typename InfoT = uint8_t>
struct SceneRenderList
{
	LocalVector<ElemT*> elements;
	LocalVector<InfoT> element_info;

	void clear()
	{
		elements.clear();
		element_info.clear();
	}

	void sort_by_key_range(uint32_t p_from, uint32_t p_size)
	{
		auto cmp = [](const ElemT* A, const ElemT* B) {
			return (A->sort_keys[1] == B->sort_keys[1]) ? (A->sort_keys[0] < B->sort_keys[0]) : (A->sort_keys[1] < B->sort_keys[1]);
		};
		SortArray<ElemT*, decltype(cmp)> sorter{ cmp };
		sorter.sort(elements.ptr() + p_from, p_size);
	}

	void sort_by_key() { sort_by_key_range(0, elements.size()); }

	template <typename T = ElemT>
	void sort_by_key_and_stencil()
	{
		auto cmp = [](const T* A, const T* B) {
			bool a_stencil = A->flags & T::FLAG_USES_STENCIL;
			bool b_stencil = B->flags & T::FLAG_USES_STENCIL;
			if (a_stencil != b_stencil) {
				return a_stencil < b_stencil;
			}
			return (A->sort_keys[1] == B->sort_keys[1]) ? (A->sort_keys[0] < B->sort_keys[0]) : (A->sort_keys[1] < B->sort_keys[1]);
		};
		SortArray<T*, decltype(cmp)> sorter{ cmp };
		sorter.sort(elements.ptr(), elements.size());
	}

	void sort_by_depth()
	{
		auto cmp = [](const ElemT* A, const ElemT* B) { return A->owner->depth < B->owner->depth; };
		SortArray<ElemT*, decltype(cmp)> sorter{ cmp };
		sorter.sort(elements.ptr(), elements.size());
	}

	void sort_by_reverse_depth_and_priority()
	{
		auto cmp = [](const ElemT* A, const ElemT* B) {
			return (A->sort_priority() == B->sort_priority()) ? (A->owner->depth > B->owner->depth) : (A->sort_priority() < B->sort_priority());
		};
		SortArray<ElemT*, decltype(cmp)> sorter{ cmp };
		sorter.sort(elements.ptr(), elements.size());
	}

	_FORCE_INLINE_ void add_element(ElemT* p_element) { elements.push_back(p_element); }
};

struct RendererLightmap
{
	RID light_texture;
	RID shadow_texture;
	RSE::ShadowmaskMode shadowmask_mode = RSE::SHADOWMASK_MODE_NONE;
	bool uses_spherical_harmonics = false;
	bool interior = false;
	AABB bounds = AABB(Vector3(), Vector3(1, 1, 1));
	float baked_exposure = 1.0;
	Vector2i light_texture_size;
	int32_t array_index = -1;
	PackedVector3Array points;
	PackedColorArray point_sh;
	PackedInt32Array tetrahedra;
	PackedInt32Array bsp_tree;

	struct BSP
	{
		static const int32_t EMPTY_LEAF = INT32_MIN;
		float plane[4];
		int32_t over = EMPTY_LEAF, under = EMPTY_LEAF;
	};

	Dependency dependency;
};

using RendererLightmapInstance = Pair<RID, Transform3D>;

struct RendererLight
{
	RSE::LightType type;
	float param[RSE::LIGHT_PARAM_MAX];
	Color color = Color(1, 1, 1, 1);
	RID projector;
	bool shadow = false;
	bool negative = false;
	bool reverse_cull = false;
	RSE::LightBakeMode bake_mode = RSE::LIGHT_BAKE_DYNAMIC;
	uint32_t max_sdfgi_cascade = 2;
	uint32_t cull_mask = 0xFFFFFFFF;
	uint32_t shadow_caster_mask = 0xFFFFFFFF;
	bool distance_fade = false;
	real_t distance_fade_begin = 40.0;
	real_t distance_fade_shadow = 50.0;
	real_t distance_fade_length = 10.0;
	RSE::LightOmniShadowMode omni_shadow_mode = RSE::LIGHT_OMNI_SHADOW_DUAL_PARABOLOID;
	RSE::LightDirectionalShadowMode directional_shadow_mode =
		RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL;
	bool directional_blend_splits = false;
	RSE::LightDirectionalSkyMode directional_sky_mode =
		RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_AND_SKY;
	Vector2 area_size = Vector2(1, 1);
	bool area_normalize_energy = true;
	RID area_texture;
	uint64_t version = 0;

	Dependency dependency;
};

using RendererShadowAtlasShadow = FlatTuple<RID, bool, uint64_t, uint64_t, uint64_t>;
template <typename GLHandleT = uint32_t>
using RendererShadowAtlasQuadrantT = FlatTuple<uint32_t, Vector<RendererShadowAtlasShadow>, LocalVector<GLHandleT>, LocalVector<GLHandleT>>;
template <typename GLHandleT = uint32_t>
using RendererShadowAtlasT = FlatTuple<FixedArray<RendererShadowAtlasQuadrantT<GLHandleT>, 4>, FixedArray<int, 4>, uint32_t, int, bool, RID, RID, GLHandleT, GLHandleT, HashMap<RID, uint32_t>>;
template <typename GLHandleT = uint32_t>
inline RendererShadowAtlasT<GLHandleT> make_renderer_shadow_atlas()
{
	return RendererShadowAtlasT<GLHandleT>(FixedArray<RendererShadowAtlasQuadrantT<GLHandleT>, 4>{}, FixedArray<int, 4>{{0, 1, 2, 3}}, 0, 0, true, RID(), RID(), 0, 0, HashMap<RID, uint32_t>());
}

struct RendererCanvasLightUniform
{
	float matrix[8];
	float shadow_matrix[8];
	float color[4];

	uint8_t shadow_color[4];
	uint32_t flags;
	float shadow_pixel_size;
	float height;

	float position[2];
	float shadow_z_far_inv;
	float shadow_y_ofs;

	float atlas_rect[4];
};

template <typename GLHandleT = uint32_t>
struct RendererSkeletonT
{
	bool use_2d = false;
	int size = 0;
	int height = 0;
	LocalVector<float> data;
	RID buffer;

	bool dirty = false;
	RendererSkeletonT* dirty_list = nullptr;
	Transform2D base_transform_2d;

	RID uniform_set_3d;
	RID uniform_set_mi;
	GLHandleT transforms_texture = 0;

	uint64_t version = 1;

	Dependency dependency;
};

using RendererReflectionProbeInstance = FlatTuple<RID, int, RID, bool, bool, int, uint64_t, uint32_t, int32_t, Transform3D>;
inline RendererReflectionProbeInstance make_reflection_probe_instance()
{
	return RendererReflectionProbeInstance(RID(), -1, RID(), true, false, 0, 0, 0, -1, Transform3D());
}

template <typename HandleT>
using RendererCanvasOccluderPolygonT = FlatTuple<RSE::CanvasOccluderPolygonCullMode, int, HandleT, HandleT, HandleT, HandleT, int, int, HandleT, HandleT, HandleT, HandleT, bool>;

template <typename TexHandleT>
using RendererParticlesCollisionT = FlatTuple<RSE::ParticlesCollisionType, uint32_t, float, Vector3, float, float, float, TexHandleT, TexHandleT, TexHandleT, Size2i, uint32_t, RSE::ParticlesCollisionHeightfieldResolution, Dependency>;
template <typename TexHandleT>
inline RendererParticlesCollisionT<TexHandleT> make_renderer_particles_collision()
{
	return RendererParticlesCollisionT<TexHandleT>(RSE::PARTICLES_COLLISION_TYPE_SPHERE_ATTRACT, 0xFFFFFFFF, 1.0f, Vector3(1, 1, 1), 1.0f, 1.0f, 0.0f, TexHandleT{}, TexHandleT{}, TexHandleT{}, Size2i(), (1 << 20) - 1, RSE::PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_1024, Dependency());
}

using RendererParticlesCollisionInstance = Pair<Pair<RID, Transform3D>, bool>;

using RendererVisibilityNotifier = Pair<AABB, Dependency>;

template <typename ShaderT>
using PushConstantUbershaderT = Pair<typename ShaderT::ShaderSpecialization, typename ShaderT::UbershaderConstants>;

template <typename PassModeT>
using SceneShadowPassT = FlatTuple<uint32_t, uint32_t, PassModeT, RID, float, float, RID, Rect2i, bool, bool, uint32_t>;

template <typename ShaderDataT>
using SurfacePipelineDataT = FlatTuple<void*, void*, ShaderDataT*, ShaderDataT*, bool, bool, bool, bool, bool>;

template <typename T, typename BaseT = T>
struct InstanceSort
{
	float depth = 0.0f;
	T* instance = nullptr;
	BaseT* base = nullptr;

	bool operator<(const InstanceSort& p_sort) const { return depth < p_sort.depth; }
};

#else
class RendererCanvasRender;
#endif // !VOLTAIRE_GAME_MODULE



