/**************************************************************************/
/*  rendering_rd_storage.h                                                */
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

#ifndef SERVERS_DISPLAY_SERVER_H
#include "servers/display/display_server.hh"
#endif

#ifndef SERVERS_RENDERING_RD_STORAGE_H
#define SERVERS_RENDERING_RD_STORAGE_H

#ifndef VOLTAIRE_GAME_MODULE
class RasterizerSceneDummy final : public RendererSceneRender
{
public:
	PagedAllocator<RenderGeometryInstance> geometry_instance_alloc;

public:
	RenderGeometryInstance* geometry_instance_create(RID p_base) override
	{
		RSE::InstanceType type = RasterizerDummy::get_base_type(p_base);
		ERR_FAIL_COND_V(!((1 << type) & RSE::INSTANCE_GEOMETRY_MASK), nullptr);

		return geometry_instance_alloc.alloc();
	}

	void geometry_instance_free(RenderGeometryInstance* p_geometry_instance) override
	{
		ERR_FAIL_NULL(p_geometry_instance);
		geometry_instance_alloc.free(p_geometry_instance);
	}

	uint32_t geometry_instance_get_pair_mask() override { return 0; }

	virtual uint32_t get_max_lights_total() override { return 0; }

	virtual uint32_t get_max_lights_per_mesh() override { return 0; }

	/* PIPELINES */

	virtual void mesh_generate_pipelines(RID p_mesh, bool p_background_compilation) override {}

	virtual uint32_t get_pipeline_compilations(RSE::PipelineSource p_source) override { return 0; }

	/* SDFGI UPDATE */

	void sdfgi_update(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_environment,
		const Vector3& p_world_position) override
	{
	}

	int sdfgi_get_pending_region_count(
		const Ref<RenderSceneBuffers>& p_render_buffers) const override
	{
		return 0;
	}

	AABB sdfgi_get_pending_region_bounds(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region) const override
	{
		return AABB();
	}

	uint32_t sdfgi_get_pending_region_cascade(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region) const override
	{
		return 0;
	}

	/* SKY API */

	RID sky_allocate() override { return RID(); }

	void sky_initialize(RID p_rid) override {}

	void sky_set_radiance_size(RID p_sky, int p_radiance_size) override {}

	void sky_set_mode(RID p_sky, RSE::SkyMode p_samples) override {}

	void sky_set_material(RID p_sky, RID p_material) override {}

	Ref<Image> sky_bake_panorama(
		RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size) override
	{
		return Ref<Image>();
	}

	/* ENVIRONMENT API */

	void environment_glow_set_use_bicubic_upscale(bool p_enable) override {}

	void environment_set_ssr_half_size(bool p_half_size) override {}

	void environment_set_ssr_roughness_quality(
		RSE::EnvironmentSSRRoughnessQuality p_quality) override
	{
	}

	void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality, bool p_half_size,
		float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to) override
	{
	}

	void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality, bool p_half_size,
		float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to) override
	{
	}

	void environment_set_sdfgi_ray_count(RSE::EnvironmentSDFGIRayCount p_ray_count) override {}

	void environment_set_sdfgi_frames_to_converge(
		RSE::EnvironmentSDFGIFramesToConverge p_frames) override
	{
	}

	void environment_set_sdfgi_frames_to_update_light(
		RSE::EnvironmentSDFGIFramesToUpdateLight p_update) override
	{
	}

	void environment_set_volumetric_fog_volume_size(int p_size, int p_depth) override {}

	void environment_set_volumetric_fog_filter_active(bool p_enable) override {}

	Ref<Image> environment_bake_panorama(
		RID p_env, bool p_bake_irradiance, const Size2i& p_size) override
	{
		return Ref<Image>();
	}

	void positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality) override {}

	void directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality) override {}

	RID fog_volume_instance_create(RID p_fog_volume) override { return RID(); }

	void fog_volume_instance_set_transform(
		RID p_fog_volume_instance, const Transform3D& p_transform) override
	{
	}

	void fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active) override {}

	RID fog_volume_instance_get_volume(RID p_fog_volume_instance) const override { return RID(); }

	Vector3 fog_volume_instance_get_position(RID p_fog_volume_instance) const override
	{
		return Vector3();
	}

	RID voxel_gi_instance_create(RID p_voxel_gi) override { return RID(); }

	void voxel_gi_instance_set_transform_to_data(RID p_probe, const Transform3D& p_xform) override
	{
	}

	bool voxel_gi_needs_update(RID p_probe) const override { return false; }

	void voxel_gi_update(RID p_probe, bool p_update_light_instances,
		const Vector<RID>& p_light_instances,
		const PagedArray<RenderGeometryInstance*>& p_dynamic_objects) override
	{
	}

	void voxel_gi_set_quality(RSE::VoxelGIQuality) override {}

	void render_scene(const Ref<RenderSceneBuffers>& p_render_buffers,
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
		RenderingServerTypes::RenderInfo* r_info = nullptr) override
	{
	}

	void render_material(const Transform3D& p_cam_transform, const Projection& p_cam_projection,
		bool p_cam_orthogonal, const PagedArray<RenderGeometryInstance*>& p_instances,
		RID p_framebuffer, const Rect2i& p_region) override
	{
	}

	void render_particle_collider_heightfield(RID p_collider, const Transform3D& p_transform,
		const PagedArray<RenderGeometryInstance*>& p_instances) override
	{
	}

	void set_scene_pass(uint64_t p_pass) override {}

	void set_time(double p_time, double p_step) override {}

	void set_debug_draw_mode(RSE::ViewportDebugDraw p_debug_draw) override {}

	Ref<RenderSceneBuffers> render_buffers_create() override { return Ref<RenderSceneBuffers>(); }

	void gi_set_use_half_resolution(bool p_enable) override {}

	void screen_space_roughness_limiter_set_active(
		bool p_enable, float p_amount, float p_curve) override
	{
	}

	bool screen_space_roughness_limiter_is_active() const { return false; }

	void sub_surface_scattering_set_quality(RSE::SubSurfaceScatteringQuality p_quality) override {}

	void sub_surface_scattering_set_scale(float p_scale, float p_depth_scale) override {}

	bool free(RID p_rid) override;

	void update() override {}

	void sdfgi_set_debug_probe_select(const Vector3& p_position, const Vector3& p_dir) override {}

	virtual void decals_set_filter(RSE::DecalFilter p_filter) override {}

	virtual void light_projectors_set_filter(RSE::LightProjectorFilter p_filter) override {}

	virtual void lightmaps_set_bicubic_filter(bool p_enable) override {}

	virtual void material_set_use_debanding(bool p_enable) override {}

	RasterizerSceneDummy() {}

	~RasterizerSceneDummy() {}
};

using RDummy = RasterizerDummy;

#include "core/io/net_socket.hh"

#include "core/io/ip.hh"
#define DEFINE_RD_SHADERS_GEN
#include "main/splash.gen.h"
#include "core/io/ip.hh"
#include "core/string/ustring.hh"
#include "core/io/ip.hh"
#include "core/string/ustring.hh"
#include "main/splash.gen.h"

template <bool SortByWidth>
struct RendererAtlasSortItemT
{
	RID texture;
	Point2i pos;
	Size2i size;
	Size2i pixel_size;

	bool operator<(const RendererAtlasSortItemT& p_item) const
	{
		if constexpr (SortByWidth) {
			return size.width > p_item.size.width;
		} else {
			return size.height > p_item.size.height;
		}
	}
};

namespace RendererRD
{

using TextureAtlasSortItem = RendererAtlasSortItemT<true>;
using TextureAtlasMipMap = Pair<Pair<RID, RID>, Size2i>;
using TextureAtlasTexture = Pair<Pair<uint32_t, uint32_t>, Rect2>;
using TextureAtlasRD = std::tuple<HashMap<RID, TextureAtlasTexture>, RID, RID, Vector<TextureAtlasMipMap>, int, Size2i, bool>;
inline TextureAtlasRD make_texture_atlas_rd()
{
	return TextureAtlasRD({}, RID(), RID(), {}, 1, Size2i(), false);
}



class TextureStorage final
{
public:
	typedef void (*InvalidationCallback)(bool, void*);
	typedef InvalidationCallback CanvasTextureInvalidationCallback;

	static inline ShaderRD tex_blit_shader{BlitShaderRD()};
	static inline ShaderCompiler tex_blit_shader_compiler;
	static inline RID tex_blit_shader_default_shader;
	static inline RID tex_blit_shader_default_material;
	static inline bool tex_blit_shader_initialized = false;

	enum
	{
		SAMPLERS_BINDING_FIRST_INDEX = 1,
	};

	struct RenderTargetSDFPushConstant
	{
		int32_t size[2];
		int32_t stride = 0;
		int32_t shift = 0;
		int32_t base_size[2];
		float pad[2];
	};

	static inline ShaderRD rt_sdf_shader{CanvasSdfShaderRD()};
	static inline ShaderCompiler rt_sdf_compiler;
	static inline RID rt_sdf_shader_version;
	static inline RID rt_sdf_pipeline;

	enum TextureType
	{
		TYPE_2D,
		TYPE_LAYERED,
		TYPE_3D,
	};

	using CanvasTextureInfo = std::tuple<RID, RID, RID, RID, Size2i, Color, float, bool, bool>;

	enum DefaultRDTexture
	{
		DEFAULT_RD_TEXTURE_WHITE,
		DEFAULT_RD_TEXTURE_BLACK,
		DEFAULT_RD_TEXTURE_TRANSPARENT,
		DEFAULT_RD_TEXTURE_NORMAL,
		DEFAULT_RD_TEXTURE_ANISO,
		DEFAULT_RD_TEXTURE_DEPTH,
		DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE,
		DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK,
		DEFAULT_RD_TEXTURE_2D_ARRAY_TRANSPARENT,
		DEFAULT_RD_TEXTURE_2D_ARRAY_NORMAL,
		DEFAULT_RD_TEXTURE_2D_ARRAY_DEPTH,
		DEFAULT_RD_TEXTURE_3D_WHITE,
		DEFAULT_RD_TEXTURE_3D_BLACK,
		DEFAULT_RD_TEXTURE_3D_TRANSPARENT,
		DEFAULT_RD_TEXTURE_CUBEMAP_WHITE,
		DEFAULT_RD_TEXTURE_CUBEMAP_BLACK,
		DEFAULT_RD_TEXTURE_CUBEMAP_TRANSPARENT,
		DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_WHITE,
		DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_BLACK,
		DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_TRANSPARENT,
		DEFAULT_RD_TEXTURE_MAX,
		DEFAULT_RD_TEXTURE_ROUGHNESS,
		DEFAULT_RD_TEXTURE_METALLIC,
		DEFAULT_RD_TEXTURE_FLOWMAP,
	};

	using CanvasTextureCache = std::array<RID, 3>;

	struct CanvasTexture
	{
		RID self;
		RID diffuse;
		RID normal_map;
		RID specular;
		Color specular_color = Color(1, 1, 1, 1);
		real_t shininess = 1.0;
		RSE::CanvasItemTextureFilter texture_filter = RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT;
		RSE::CanvasItemTextureRepeat texture_repeat = RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT;

		CanvasTextureCache info_cache[2];
		Size2i size_cache = Size2i(1, 1);
		bool use_normal_cache = false;
		bool use_specular_cache = false;

		InvalidationCallback invalidated_callback = nullptr;
		void* invalidated_callback_userdata = nullptr;

		void clear_cache();
		~CanvasTexture();
	};

	struct RenderTarget
	{
		RID self;
		Size2i size;
		Point2i position;
		RID color;
		RID depth;
		RID rd_framebuffer;
		Vector<RID> color_slices;
		RID color_multisample;

		RenderingDeviceCommons::DataFormat color_format =
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_UNORM;
		RenderingDeviceCommons::DataFormat color_format_srgb =
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_SRGB;
		Image::Format image_format = Image::FORMAT_RGBA8;

		RID backbuffer;
		RID backbuffer_mipmap0;
		RID backbuffer_fb;
		Vector<RID> backbuffer_mipmaps;

		RID framebuffer_uniform_set;
		RID backbuffer_uniform_set;

		bool direct_to_screen = false;
		bool is_transparent = false;
		bool was_used = false;
		bool clear_requested = false;
		Color clear_color;
		RSE::ViewportMSAA msaa = RSE::VIEWPORT_MSAA_DISABLED;
		bool msaa_needs_resolve = false;
		bool use_hdr = false;
		bool use_debanding = false;

		Rect2i render_region;

		RID texture;

		RSE::ViewportSDFOversize sdf_oversize = RSE::VIEWPORT_SDF_OVERSIZE_100_PERCENT;
		RSE::ViewportSDFScale sdf_scale = RSE::VIEWPORT_SDF_SCALE_100_PERCENT;
		bool sdf_enabled = false;
		RID sdf_buffer_read;
		RID sdf_buffer_write;
		RID sdf_buffer_write_fb;
		RID sdf_buffer_process[2];
		RID sdf_buffer_process_uniform_sets[2];

		using SliceKey = Pair<RID, uint32_t>;
		RID overridden_color;
		RID overridden_depth;
		RID overridden_velocity;
		RID overridden_velocity_depth;
		HashMap<SliceKey, RID> overridden_cached_slices;

		uint32_t view_count = 1;
		static inline Size2i velocity_target_size;

		RSE::ViewportVRSMode vrs_mode = RSE::VIEWPORT_VRS_DISABLED;
		RSE::ViewportVRSUpdateMode vrs_update_mode = RSE::VIEWPORT_VRS_UPDATE_ONCE;
		RID vrs_texture;
		bool subsampled_enabled = false;
		bool subsampled_allowed = false;

		RID get_framebuffer();
	};

	struct Texture
	{
		HashSet<RID> lightmap_users;
		TextureType type = TYPE_2D;

		RID self;
		Image::Format format = Image::FORMAT_L8;
		Image::Format real_format = Image::FORMAT_L8;
		Image::Format validated_format = Image::FORMAT_L8;
		int width = 0;
		int height = 0;
		int depth = 0;
		int layers = 0;
		int mipmaps = 1;
		int width_2d = 0;
		int height_2d = 0;

		Ref<Image> image;
		Ref<Image> image_cache_2d;
		String path;
		bool is_render_target = false;
		bool is_proxy = false;
		RID proxy_to;
		Vector<RID> proxies;

		CanvasTexture* canvas_texture = nullptr;
		RenderTarget* render_target = nullptr;

		RenderingDeviceCommons::TextureType rd_type = RenderingDeviceCommons::TEXTURE_TYPE_2D;
		RenderingDeviceCommons::DataFormat rd_format =
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_UNORM;
		RenderingDeviceCommons::DataFormat rd_format_srgb =
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_SRGB;
		RD::TextureView rd_view;
		RID rd_texture;
		RID rd_texture_srgb;

		using BufferSlice3D = Pair<Pair<uint32_t, uint32_t>, Size2i>;

		uint32_t buffer_size_3d = 0;
		Vector<BufferSlice3D> buffer_slices_3d;

		RSE::TextureLayeredType layered_type = RSE::TEXTURE_LAYERED_2D_ARRAY;
		RSE::TextureDrawableFormat drawable_type = RSE::TEXTURE_DRAWABLE_FORMAT_RGBA8;

		RenderingServerTypes::TextureDetectCallback detect_3d_callback = nullptr;
		void* detect_3d_callback_ud = nullptr;
		RenderingServerTypes::TextureDetectCallback detect_normal_callback = nullptr;
		void* detect_normal_callback_ud = nullptr;
		RenderingServerTypes::TextureDetectRoughnessCallback detect_roughness_callback = nullptr;
		void* detect_roughness_callback_ud = nullptr;
		bool redraw_if_visible = false;

		void cleanup();
	};

	using Decal = std::tuple<Dependency, Vector3, std::array<RID, RSE::DECAL_TEXTURE_MAX>, float, float, Color, uint32_t, bool, float, float, float, float, float>;
	static inline Decal make_decal()
	{
		return Decal(Dependency(), Vector3(2, 2, 2), {}, 1.0f, 1.0f, Color(1, 1, 1, 1), 0xFFFFFFFF, false, 40.0f, 10.0f, 0.3f, 0.3f, 0.0f);
	}

	using DecalInstance = Pair<Pair<RID, Transform3D>, Pair<float, Pair<uint32_t, uint32_t>>>;


	struct DecalData
	{
		float xform[16];
		float inv_xform[16];
		float normal_xform[12];
		float modulate[4];
		float emission[4];
		float emission_energy;
		float albedo_mix;
		float normal_factor;
		float specular;
		float metallic;
		float roughness;
		float normal_scale;
		uint32_t cull_mask;
		float normal[3];
		float normal_fade;
		float albedo_rect[4];
		float normal_rect[4];
		float orm_rect[4];
		float emission_rect[4];
		uint32_t mask;
		float upper_fade;
		float lower_fade;
	};

	using TextureFromRDFormat = std::tuple<RenderingDeviceCommons::DataFormat, RenderingDeviceCommons::DataFormat, Image::Format, RenderingDeviceCommons::TextureSwizzle, RenderingDeviceCommons::TextureSwizzle, RenderingDeviceCommons::TextureSwizzle, RenderingDeviceCommons::TextureSwizzle>;
	static TextureFromRDFormat make_texture_from_rd_format()
	{
		return TextureFromRDFormat(
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_UNORM,
			RenderingDeviceCommons::DATA_FORMAT_R8G8B8A8_SRGB,
			Image::FORMAT_RGBA8,
			RenderingDeviceCommons::TEXTURE_SWIZZLE_IDENTITY,
			RenderingDeviceCommons::TEXTURE_SWIZZLE_IDENTITY,
			RenderingDeviceCommons::TEXTURE_SWIZZLE_IDENTITY,
			RenderingDeviceCommons::TEXTURE_SWIZZLE_IDENTITY);
	}

	static inline TextureAtlasRD area_light_atlas = make_texture_atlas_rd();
	static inline TextureAtlasRD decal_atlas = make_texture_atlas_rd();
	static inline uint32_t decal_count = 0;
	static inline uint32_t max_decals = 0;
	static inline InstanceSort<DecalInstance, Decal>* decal_sort = nullptr;
	static inline DecalData* decals = nullptr;
	static inline RID decal_buffer;

	static inline Ref<Image> texture_2d_placeholder;
	static inline Vector<Ref<Image>> texture_2d_array_placeholder;
	static inline Vector<Ref<Image>> cubemap_placeholder;
	static inline Vector<Ref<Image>> texture_3d_placeholder;

	static inline RID_Owner<RenderTarget, true> render_target_owner;
	static inline RID_Owner<Texture, true> texture_owner;
	static inline RID_Owner<CanvasTexture, true> canvas_texture_owner;
	static inline RID_Owner<Decal, true> decal_owner;
	static inline RID_Owner<DecalInstance> decal_instance_owner;

	static inline RID default_rd_textures[DEFAULT_RD_TEXTURE_MAX];
	static inline Color default_clear_color = Color(0, 0, 0, 1);
	static inline void set_default_clear_color(const Color &p_color) { default_clear_color = p_color; }
	static inline Color get_default_clear_color() { return default_clear_color; }

	TextureStorage() = delete;
	TextureStorage(const TextureStorage&) = delete;
	TextureStorage& operator=(const TextureStorage&) = delete;
	~TextureStorage() = delete;

	static bool free(RID p_rid);

	static void _tex_blit_shader_initialize();
	static void _tex_blit_shader_free();

	static void _texture_format_from_rd(
		RenderingDeviceCommons::DataFormat p_rd_format, TextureFromRDFormat& r_format);
	static Size2i texture_2d_get_size(RID p_texture);

	// Decal atlas & buffers
	static RID decal_atlas_get_texture();
	static RID decal_atlas_get_texture_srgb();

	static Rect2 decal_atlas_get_texture_rect(RID p_texture)
	{
		if (std::get<0>(decal_atlas).has(p_texture)) {
			return std::get<0>(decal_atlas)[p_texture].second;
		}
		return Rect2();
	}

	static void update_decal_atlas();
	static void decal_atlas_mark_dirty_on_texture(RID p_texture);
	static void decal_atlas_remove_texture(RID p_texture);
	static Dependency* decal_get_dependency(RID p_decal);

	static RID get_decal_buffer() { return decal_buffer; }

	static uint32_t decal_instance_get_forward_id(RID p_decal_instance);
	static void update_decal_buffer(
		const PagedArray<RID>& p_decals, const Transform3D& p_cam_transform);
	static void free_decal_data();
	static void set_max_decals(const uint32_t p_max_decals);

	// Area light atlas queries
	static RID area_light_atlas_get_texture();

	static Rect2 area_light_atlas_get_texture_rect(RID p_texture)
	{
		if (std::get<0>(area_light_atlas).has(p_texture)) {
			return std::get<0>(area_light_atlas)[p_texture].second;
		}
		return Rect2();
	}

	static Size2i area_light_atlas_get_size() { return std::get<5>(area_light_atlas); }

	static int area_light_atlas_get_mipmaps() { return std::get<4>(area_light_atlas); }

	static void update_area_light_atlas();
	static void area_light_atlas_mark_dirty_on_texture(RID p_texture);
	static void area_light_atlas_remove_texture(RID p_texture);

	// Render target format & slice overrides
	static RenderingDeviceCommons::DataFormat render_target_get_color_format(
		bool p_hdr, bool p_is_multiview = false);
	static uint32_t render_target_get_color_usage_bits(bool p_vrs);
	static RID render_target_get_override_depth_slice(RID p_render_target, uint32_t p_layer);
	static RID render_target_get_override_velocity_slice(RID p_render_target, uint32_t p_layer);

	// Default RD Texture fallback
	static RID texture_rd_get_default(DefaultRDTexture p_texture)
	{
		ERR_FAIL_INDEX_V(p_texture, DEFAULT_RD_TEXTURE_MAX, RID());
		return default_rd_textures[p_texture];
	}

	static CanvasTextureInfo canvas_texture_get_info(RID p_texture,
		RenderingServerEnums::CanvasItemTextureFilter p_filter,
		RenderingServerEnums::CanvasItemTextureRepeat p_repeat, bool p_use_linear_colors,
		bool p_is_data);
	static TextureType texture_get_type(RID p_texture);

	// Canvas texture helpers
	static void canvas_texture_set_invalidation_callback(
		RID p_texture, CanvasTextureInvalidationCallback p_callback, void* p_userdata);

	// Render Target RD textures, backbuffers, and framebuffers
	static RID render_target_get_rd_texture(RID p_render_target);
	static RID render_target_get_rd_texture_msaa(RID p_render_target);
	static RID render_target_get_rd_texture_slice(RID p_render_target, uint32_t p_layer);
	static RID render_target_get_rd_backbuffer(RID p_render_target);
	static RID render_target_get_rd_framebuffer(RID p_render_target);
	static RID render_target_get_sdf_texture(RID p_render_target);
	static bool render_target_is_sdf_enabled(RID p_render_target);

	// Render Target uniform sets and backbuffer operations
	static void render_target_set_backbuffer_uniform_set(RID p_render_target, RID p_uniform_set);
	static void render_target_set_framebuffer_uniform_set(RID p_render_target, RID p_uniform_set);
	static void render_target_copy_to_back_buffer(
		RID p_render_target, const Rect2i& p_region, bool p_gen_mipmaps);
	static void render_target_clear_back_buffer(
		RID p_render_target, const Rect2i& p_region, const Color& p_color);
	static void render_target_gen_back_buffer_mipmaps(RID p_render_target, const Rect2i& p_region);

	// Render Target internal helpers implemented in texture_storage.cpp
	static void _clear_render_target(RenderTarget* rt);
	static void _update_render_target(RenderTarget* rt);
	static void _create_render_target_backbuffer(RenderTarget* rt);
	static Rect2i _render_target_get_sdf_rect(const RenderTarget* rt);
	static void _render_target_clear_sdf(RenderTarget* rt);
	static void _render_target_allocate_sdf(RenderTarget* rt);
	static RID render_target_get_sdf_framebuffer(RID p_render_target);
	static void render_target_sdf_process(RID p_render_target);
	static RID render_target_get_framebuffer_uniform_set(RID p_render_target);
	static RID render_target_get_backbuffer_uniform_set(RID p_render_target);
	static RID render_target_get_rd_backbuffer_framebuffer(RID p_render_target);

	// Texture queries
	static int texture_get_layers(RID p_texture);

	static void initialize();
	static void finalize();

	/* CANVAS TEXTURE API */

	static RID canvas_texture_allocate();
	static void canvas_texture_initialize(RID p_rid);
	static void canvas_texture_free(RID p_rid);

	static void canvas_texture_set_channel(
		RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture);
	static void canvas_texture_set_shading_parameters(
		RID p_canvas_texture, const Color& p_base_color, float p_shininess);
	static void canvas_texture_set_texture_filter(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter);
	static void canvas_texture_set_texture_repeat(
		RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat);

	/* TEXTURE API */

	static RID texture_allocate();
	static void texture_free(RID p_rid);

	static void texture_external_initialize(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer);
	static void texture_proxy_initialize(RID p_texture, RID p_base);
	static RID texture_create_from_native_handle(RSE::TextureType p_type, Image::Format p_format,
		uint64_t p_native_handle, int p_width, int p_height, int p_depth, int p_layers = 1,
		RSE::TextureLayeredType p_layered_type = RSE::TEXTURE_LAYERED_2D_ARRAY);

	static void texture_external_update(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer);
	static void texture_proxy_update(RID p_proxy, RID p_base);

	static void texture_2d_initialize(RID p_texture, const Ref<Image>& p_image);
	static void texture_2d_update(RID p_texture, const Ref<Image>& p_image, int p_layer = 0);
	static void texture_2d_placeholder_initialize(RID p_texture);
	static void texture_2d_layered_initialize(
		RID p_texture, const Vector<Ref<Image>>& p_layers, RSE::TextureLayeredType p_layered_type);
	static void texture_2d_layered_placeholder_initialize(
		RID p_texture, RSE::TextureLayeredType p_layered_type);

	static void texture_3d_initialize(RID p_texture, Image::Format p_format, int p_width,
		int p_height, int p_depth, bool p_mipmaps, const Vector<Ref<Image>>& p_data);
	static void texture_3d_update(RID p_texture, const Vector<Ref<Image>>& p_data);
	static void texture_3d_placeholder_initialize(RID p_texture);

	static Ref<Image> texture_2d_get(RID p_texture);
	static Ref<Image> texture_2d_layer_get(RID p_texture, int p_layer);
	static Vector<Ref<Image>> texture_3d_get(RID p_texture);

	static void texture_drawable_initialize(RID p_texture, int p_width, int p_height,
		RSE::TextureDrawableFormat p_format, const Color& p_color = Color(),
		bool p_has_mipmaps = false);
	static void texture_drawable_generate_mipmaps(RID p_texture);
	static RID texture_drawable_get_default_material();

	static void texture_replace(RID p_texture, RID p_by_texture);
	static void texture_set_size_override(RID p_texture, int p_width, int p_height);

	static void texture_set_path(RID p_texture, const String& p_path);
	static String texture_get_path(RID p_texture);

	static void texture_set_format(RID p_texture, Image::Format p_format);
	static Image::Format texture_get_format(RID p_texture);

	static void texture_set_detect_3d_callback(
		RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata);
	static void texture_set_detect_normal_callback(
		RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata);
	static void texture_set_detect_roughness_callback(RID p_texture,
		RenderingServerTypes::TextureDetectRoughnessCallback p_callback, void* p_userdata);

	static void texture_debug_usage(List<RenderingServerTypes::TextureInfo>* r_info);
	static void texture_set_force_redraw_if_visible(RID p_texture, bool p_enable);

	static Size2 texture_size_with_proxy(RID p_proxy);

	static void texture_rd_initialize(
		RID p_texture, const RID& p_rd_texture, RSE::TextureLayeredType p_layered_type);
	static RID texture_get_rd_texture(RID p_texture, bool p_srgb = false);
	static uint64_t texture_get_native_handle(RID p_texture, bool p_srgb = false);

	static void texture_add_to_area_light_atlas(RID p_texture);
	static void texture_remove_from_area_light_atlas(RID p_texture);

	static void texture_add_to_decal_atlas(RID p_texture, bool p_panorama_to_dp = false);
	static void texture_remove_from_decal_atlas(RID p_texture, bool p_panorama_to_dp = false);

	/* DECAL API */

	static RID decal_allocate();
	static void decal_initialize(RID p_decal);
	static void decal_free(RID p_rid);

	static void decal_set_size(RID p_decal, const Vector3& p_size);
	static void decal_set_texture(RID p_decal, RSE::DecalTexture p_type, RID p_texture);
	static void decal_set_emission_energy(RID p_decal, float p_energy);
	static void decal_set_albedo_mix(RID p_decal, float p_mix);
	static void decal_set_modulate(RID p_decal, const Color& p_modulate);
	static void decal_set_cull_mask(RID p_decal, uint32_t p_layers);
	static void decal_set_distance_fade(RID p_decal, bool p_enabled, float p_begin, float p_length);
	static void decal_set_fade(RID p_decal, float p_above, float p_below);
	static void decal_set_normal_fade(RID p_decal, float p_fade);

	static AABB decal_get_aabb(RID p_decal);
	static uint32_t decal_get_cull_mask(RID p_decal);

	static RID decal_instance_create(RID p_decal);
	static void decal_instance_free(RID p_decal_instance);
	static void decal_instance_set_transform(RID p_decal_instance, const Transform3D& p_transform);
	static void decal_instance_set_sorting_offset(RID p_decal_instance, float p_sorting_offset);

	/* RENDER TARGET API */

	static RID render_target_create();
	static void render_target_free(RID p_rid);

	static void render_target_set_position(RID p_render_target, int p_x, int p_y);
	static Point2i render_target_get_position(RID p_render_target);

	static void render_target_set_size(
		RID p_render_target, int p_width, int p_height, uint32_t p_view_count);
	static Size2i render_target_get_size(RID p_render_target);

	static void render_target_set_transparent(RID p_render_target, bool p_is_transparent);
	static bool render_target_get_transparent(RID p_render_target);

	static void render_target_set_direct_to_screen(RID p_render_target, bool p_direct_to_screen);
	static bool render_target_get_direct_to_screen(RID p_render_target);

	static bool render_target_was_used(RID p_render_target);
	static void render_target_set_as_unused(RID p_render_target);

	static void render_target_set_msaa(RID p_render_target, RSE::ViewportMSAA p_msaa);
	static RSE::ViewportMSAA render_target_get_msaa(RID p_render_target);

	static void render_target_set_msaa_needs_resolve(RID p_render_target, bool p_needs_resolve);
	static bool render_target_get_msaa_needs_resolve(RID p_render_target);
	static void render_target_do_msaa_resolve(RID p_render_target);

	static void render_target_set_use_hdr(RID p_render_target, bool p_use_hdr);
	static bool render_target_is_using_hdr(RID p_render_target);

	static void render_target_set_use_debanding(RID p_render_target, bool p_use_debanding);
	static bool render_target_is_using_debanding(RID p_render_target);

	static void render_target_request_clear(RID p_render_target, const Color& p_clear_color);
	static bool render_target_is_clear_requested(RID p_render_target);
	static Color render_target_get_clear_request_color(RID p_render_target);
	static void render_target_disable_clear_request(RID p_render_target);
	static void render_target_do_clear_request(RID p_render_target);

	static void render_target_set_sdf_size_and_scale(
		RID p_render_target, RSE::ViewportSDFOversize p_size, RSE::ViewportSDFScale p_scale);
	static Rect2i render_target_get_sdf_rect(RID p_render_target);
	static void render_target_mark_sdf_enabled(RID p_render_target, bool p_enabled);

	static void render_target_set_vrs_mode(RID p_render_target, RSE::ViewportVRSMode p_mode);
	static RSE::ViewportVRSMode render_target_get_vrs_mode(RID p_render_target);
	static void render_target_set_vrs_update_mode(
		RID p_render_target, RSE::ViewportVRSUpdateMode p_mode);
	static RSE::ViewportVRSUpdateMode render_target_get_vrs_update_mode(RID p_render_target);
	static void render_target_set_vrs_texture(RID p_render_target, RID p_texture);
	static RID render_target_get_vrs_texture(RID p_render_target);

	static void render_target_set_override(RID p_render_target, RID p_color_texture,
		RID p_depth_texture, RID p_velocity = RID(), RID p_velocity_depth = RID());
	static RID render_target_get_override_color(RID p_render_target);
	static RID render_target_get_override_depth(RID p_render_target);
	static RID render_target_get_override_velocity(RID p_render_target);
	static RID render_target_get_override_velocity_depth(RID p_render_target);

	static void render_target_set_render_region(RID p_render_target, const Rect2i& p_render_region);
	static Rect2i render_target_get_render_region(RID p_render_target);

	static void render_target_set_subsampled_enabled(RID p_render_target, bool p_enabled);
	static bool render_target_is_subsampled_enabled(RID p_render_target);
	static void render_target_set_subsampled_allowed(RID p_render_target, bool p_allowed);
	static bool render_target_is_subsampled_allowed(RID p_render_target);

	static RID render_target_get_texture(RID p_render_target);

	static void render_target_set_velocity_target_size(
		RID p_render_target, const Size2i& p_target_size)
	{}

	static Size2i render_target_get_velocity_target_size(RID p_render_target)
	{
		return RenderTarget::velocity_target_size;
	}

	static RenderTarget* get_render_target(RID p_rid)
	{
		return render_target_owner.get_or_null(p_rid);
	}

	static bool owns_render_target(RID p_rid) { return render_target_owner.owns(p_rid); }

	static Texture* get_texture(RID p_rid) { return texture_owner.get_or_null(p_rid); }

	static bool owns_texture(RID p_rid) { return texture_owner.owns(p_rid); }

	static CanvasTexture* get_canvas_texture(RID p_rid)
	{
		return canvas_texture_owner.get_or_null(p_rid);
	}

	static bool owns_canvas_texture(RID p_rid) { return canvas_texture_owner.owns(p_rid); }

	static Decal* get_decal(RID p_rid) { return decal_owner.get_or_null(p_rid); }

	static bool owns_decal(RID p_rid) { return decal_owner.owns(p_rid); }

	static DecalInstance* get_decal_instance(RID p_rid)
	{
		return decal_instance_owner.get_or_null(p_rid);
	}

	static bool owns_decal_instance(RID p_rid) { return decal_instance_owner.owns(p_rid); }
};

} // namespace RendererRD

#include "core/io/ip.hh"

struct Projection;

namespace RendererRD
{

template <typename BufferT>
struct RendererGlobalShaderUniformsT
{
	enum
	{
		BUFFER_DIRTY_REGION_SIZE = 1024
	};

	using Variable = std::tuple<HashSet<RID>, RSE::GlobalShaderParameterType, int32_t, int32_t>;

	HashMap<String, Variable> variables;

	struct Value
	{
		float x;
		float y;
		float z;
		float w;
	};

	List<RID> materials_using_buffer;
	List<RID> materials_using_texture;

	BufferT buffer = BufferT();
	Value* buffer_values = nullptr;
	uint32_t* buffer_usage = nullptr;
	bool* buffer_dirty_regions = nullptr;
	uint32_t buffer_dirty_region_count = 0;

	uint32_t buffer_size = 0;

	bool must_update_texture_materials = false;
	bool must_update_buffer_materials = false;

	HashMap<RID, int32_t> instance_buffer_pos;
};

using GlobalShaderUniforms = RendererGlobalShaderUniformsT<RID>;

struct Samplers
{
	RID rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_MAX][RSE::CANVAS_ITEM_TEXTURE_REPEAT_MAX];
	float mipmap_bias = 0.0f;
	bool use_nearest_mipmap_filter = false;
	int anisotropic_filtering_level = 2;

	_FORCE_INLINE_ RID get_sampler(
		RSE::CanvasItemTextureFilter p_filter, RSE::CanvasItemTextureRepeat p_repeat) const
	{
		return rids[p_filter][p_repeat];
	}

	template <typename Collection>
	void append_uniforms(Collection& p_uniforms, int p_first_index) const;
	bool is_valid() const;
	bool is_null() const;
};

} // namespace RendererRD

class PipelineCacheRD final
{
	SpinLock spin_lock;

	RID shader;

	RDC::RenderPrimitive render_primitive;
	RDC::PipelineRasterizationState rasterization_state;
	RDC::PipelineMultisampleState multisample_state;
	RDC::PipelineDepthStencilState depth_stencil_state;
	RDC::PipelineColorBlendState blend_state;
	int dynamic_state_flags = 0;
	Vector<RDC::PipelineSpecializationConstant> base_specialization_constants;

	using Version = std::tuple<RD::VertexFormatID, RD::FramebufferFormatID, uint32_t, bool, uint32_t, RID>;
	TightLocalVector<Version> versions;

	RID _generate_version(RD::VertexFormatID p_vertex_format_id,
		RD::FramebufferFormatID p_framebuffer_format_id, bool p_wireframe, uint32_t p_render_pass,
		uint32_t p_bool_specializations = 0);

	void _clear();

public:
	void setup(RID p_shader, RDC::RenderPrimitive p_primitive,
		const RDC::PipelineRasterizationState& p_rasterization_state,
		RDC::PipelineMultisampleState p_multisample,
		const RDC::PipelineDepthStencilState& p_depth_stencil_state,
		const RDC::PipelineColorBlendState& p_blend_state, int p_dynamic_state_flags = 0,
		const Vector<RDC::PipelineSpecializationConstant>& p_base_specialization_constants =
			Vector<RDC::PipelineSpecializationConstant>());
	void update_specialization_constants(
		const Vector<RDC::PipelineSpecializationConstant>& p_base_specialization_constants);
	void update_shader(RID p_shader);

	_FORCE_INLINE_ RID get_render_pipeline(RD::VertexFormatID p_vertex_format_id,
		RD::FramebufferFormatID p_framebuffer_format_id, bool p_wireframe = false,
		uint32_t p_render_pass = 0, uint32_t p_bool_specializations = 0)
	{
#ifdef DEBUG_ENABLED
		ERR_FAIL_COND_V_MSG(
			shader.is_null(), RID(), "Attempted to use an unused shader variant (shader is null),");
#endif

		spin_lock.lock();
		p_wireframe |= rasterization_state.wireframe;

		RID result;
		for (uint32_t i = 0; i < versions.size(); i++) {
			if (std::get<0>(versions[i]) == p_vertex_format_id &&
				std::get<1>(versions[i]) == p_framebuffer_format_id &&
				std::get<3>(versions[i]) == p_wireframe && std::get<2>(versions[i]) == p_render_pass &&
				std::get<4>(versions[i]) == p_bool_specializations) {
				result = std::get<5>(versions[i]);
				spin_lock.unlock();
				return result;
			}
		}
		result = _generate_version(p_vertex_format_id, p_framebuffer_format_id, p_wireframe,
			p_render_pass, p_bool_specializations);
		spin_lock.unlock();
		return result;
	}

	_FORCE_INLINE_ uint64_t get_vertex_input_mask()
	{
		ERR_FAIL_COND_V(shader.is_null(), 0);
		return RD::shader_get_vertex_input_attribute_mask(shader);
	}

	void clear();
	PipelineCacheRD();
	~PipelineCacheRD();
};

class PipelineDeferredRD final
{
protected:
	RID pipeline;

public:
	PipelineDeferredRD() = default;

	~PipelineDeferredRD()
	{
#ifdef DEV_ENABLED
		ERR_FAIL_COND_MSG(
			pipeline.is_valid(), "'free()' must be called manually before deconstruction and "
								 "before the corresponding shader is freed.");
#endif
	}

	void create_render_pipeline(RID p_shader, RD::FramebufferFormatID p_framebuffer_format,
		RD::VertexFormatID p_vertex_format, RDC::RenderPrimitive p_render_primitive,
		const RDC::PipelineRasterizationState& p_rasterization_state,
		const RDC::PipelineMultisampleState& p_multisample_state,
		const RDC::PipelineDepthStencilState& p_depth_stencil_state,
		const RDC::PipelineColorBlendState& p_blend_state, uint32_t())
	{
		free();
	}

	void create_compute_pipeline(
		RID p_shader, const Vector<RDC::PipelineSpecializationConstant>& p_specialization_constants =
						  Vector<RDC::PipelineSpecializationConstant>())
	{
		free();
	}

	RID get_rid() { return pipeline; }

	void free()
	{
		if (pipeline.is_valid()) {
#ifdef DEV_ENABLED
			ERR_FAIL_COND_MSG(!(RD::render_pipeline_is_valid(pipeline) ||
								  RD::compute_pipeline_is_valid(pipeline)),
				"`free()` must be called  manually before the dependent shader is freed.");
#endif
			RD::free_rid(pipeline);
			pipeline = RID();
		}
	}
};

namespace RendererRD
{

class MaterialStorage final
{
public:
	enum ShaderType
	{
		SHADER_TYPE_2D,
		SHADER_TYPE_3D,
		SHADER_TYPE_PARTICLES,
		SHADER_TYPE_SKY,
		SHADER_TYPE_FOG,
		SHADER_TYPE_TEXTURE_BLIT,
		SHADER_TYPE_MAX
	};

	struct ShaderData
	{
		enum BlendMode
		{
			BLEND_MODE_MIX,
			BLEND_MODE_ADD,
			BLEND_MODE_SUB,
			BLEND_MODE_MUL,
			BLEND_MODE_ALPHA_TO_COVERAGE,
			BLEND_MODE_PREMULTIPLIED_ALPHA,
			BLEND_MODE_DISABLED
		};

		String path;
		HashMap<String, ShaderLanguage::ShaderNode::Uniform> uniforms;
		HashMap<String, HashMap<int, RID>> default_texture_params;

		enum Backend3DKind : uint8_t
		{
			BACKEND_3D_NONE = 0,
			BACKEND_3D_FORWARD_CLUSTERED = 1,
			BACKEND_3D_FORWARD_MOBILE = 2,
		};

		ShaderType shader_type = SHADER_TYPE_MAX;
		Backend3DKind backend_3d_kind = BACKEND_3D_NONE;
		bool valid = false;
		RID version;
		PipelineDeferredRD pipeline;
		PipelineCacheRD pipelines[9];
		Vector<ShaderCompiler::GeneratedCodeTexture> texture_uniforms;
		Vector<uint32_t> ubo_offsets;
		uint32_t ubo_size = 0;
		String code;
		bool uses_time = false;
		bool uses_position = false;
		bool uses_half_res = false;
		bool uses_quarter_res = false;
		bool uses_light = false;
		bool uses_collision = false;
		bool userdatas_used[6] = {};
		uint32_t userdata_count = 0;

		explicit ShaderData(ShaderType p_type = SHADER_TYPE_MAX) : shader_type(p_type) {}

		virtual void set_path_hint(const String& p_hint);
		virtual void set_default_texture_parameter(
			const String& p_name, RID p_texture, int p_index);

		virtual bool is_parameter_texture(const String& p_param) const;

		virtual void set_code(const String& p_Code);
		virtual bool is_animated() const;
		virtual bool casts_shadows() const;
		virtual RenderingServerTypes::ShaderNativeSourceCode get_native_source_code() const;
		virtual Pair<ShaderRD*, RID> get_native_shader_and_version() const;

		virtual ~ShaderData();

		static RDC::PipelineColorBlendState::Attachment blend_mode_to_blend_attachment(
			BlendMode p_mode);
		static bool blend_mode_uses_blend_alpha(BlendMode p_mode);
	};

	struct MaterialData
	{
		Vector<RendererRD::TextureStorage::RenderTarget*> render_target_cache;
		bool is_tex_blit = false;
		ShaderData* tex_blit_shader_data = nullptr;
		RID tex_blit_uniform_set;
		bool tex_blit_uniform_set_updated = false;

		void set_as_used();
		RID get_default_texture_id(
			ShaderLanguage::DataType p_type, ShaderLanguage::ShaderNode::Uniform::Hint p_hint);

		virtual void set_render_priority(int p_priority) {}
		virtual void set_next_pass(RID p_pass) {}
		virtual ~MaterialData();

		void free_parameters_uniform_set(RID p_uniform_set);

	private:
		friend class MaterialStorage;

		RID self;
		List<RID>::Element* global_buffer_E = nullptr;
		List<RID>::Element* global_texture_E = nullptr;
		uint64_t global_textures_pass = 0;
		HashMap<String, uint64_t> used_global_textures;

		Vector<uint8_t> ubo_data[2];
		RID uniform_buffer[2];
		Vector<RID> texture_cache;
	};

	template <typename ShaderDataT, bool HasPriorityPass = false>
	struct TypedMaterialData : public MaterialData
	{
		ShaderDataT* shader_data = nullptr;
		RID uniform_set;
		RID uniform_set_srgb;
		RID next_pass;
		uint64_t last_pass = 0;
		uint32_t index = 0;
		uint8_t priority = 0;
		bool uniform_set_updated = false;

		virtual void set_render_priority(int p_priority) override
		{
			if constexpr (HasPriorityPass) {
				priority = p_priority - RSE::MATERIAL_RENDER_PRIORITY_MIN;
			}
		}

		virtual void set_next_pass(RID p_pass) override
		{
			if constexpr (HasPriorityPass) {
				next_pass = p_pass;
			}
		}

		virtual ~TypedMaterialData() override
		{
			free_parameters_uniform_set(uniform_set);
			free_parameters_uniform_set(uniform_set_srgb);
		}
	};

	/* Texture Blit Shader */

	static ShaderData* _create_tex_blit_shader_func();

	static MaterialStorage::ShaderData* _create_tex_blit_shader_funcs()
	{
		return _create_tex_blit_shader_func();
	}

	static MaterialData* _create_tex_blit_material_func(ShaderData* p_shader);

	static MaterialStorage::MaterialData* _create_tex_blit_material_funcs(
		MaterialStorage::ShaderData* p_shader)
	{
		return _create_tex_blit_material_func(p_shader);
	}

private:
	/* Samplers */

	static inline Samplers default_samplers;

	/* Buffers */

	static inline RID quad_index_buffer;
	static inline RID quad_index_array;

	/* GLOBAL SHADER UNIFORM API */

	static inline GlobalShaderUniforms global_shader_uniforms;

	static int32_t _global_shader_uniform_allocate(uint32_t p_elements);
	static void _global_shader_uniform_mark_buffer_dirty(int32_t p_index, int32_t p_elements);

	/* SHADER API */

	struct Material;

	using Shader = std::tuple<Mutex*, ShaderData*, String, String, ShaderType, HashMap<String, HashMap<int, RID>>, HashSet<Material*>, bool>;

	typedef ShaderData* (*ShaderDataRequestFunction)();
	static inline ShaderDataRequestFunction shader_data_request_func[SHADER_TYPE_MAX] = {};

	static inline RID_Owner<Shader, true> shader_owner;
	static inline HashSet<RID> embedded_set;
	static inline Mutex embedded_set_mutex;

	static Shader* get_shader(RID p_rid) { return shader_owner.get_or_null(p_rid); }

	/* MATERIAL API */

	typedef MaterialData* (*MaterialDataRequestFunction)(ShaderData*);

	struct Material
	{
		RID self;
		MaterialData* data = nullptr;
		Shader* shader = nullptr;
		ShaderType shader_type = SHADER_TYPE_MAX;
		uint32_t shader_id = 0;
		bool uniform_dirty = false;
		bool texture_dirty = false;
		int32_t priority = 0;
		RID next_pass;
		SelfList<Material> update_element;

		Dependency dependency;

		Material() : update_element(this) {}
	};

	static inline MaterialDataRequestFunction material_data_request_func[SHADER_TYPE_MAX] = {};
	static inline RID_Owner<Material, true> material_owner;

	static Material* get_material(RID p_rid) { return material_owner.get_or_null(p_rid); }

	static inline SelfList<Material>::List material_update_list;
	static inline Mutex material_update_list_mutex;

	static void _material_uniform_set_erased(void* p_material);

public:
	// Lifecycle
	static void initialize();
	static void finalize();

	MaterialStorage() = delete;
	MaterialStorage(const MaterialStorage&) = delete;
	MaterialStorage& operator=(const MaterialStorage&) = delete;
	~MaterialStorage() = delete;

	static bool free(RID p_rid);

	/* Helpers */

	static _FORCE_INLINE_ void store_transform(const Transform3D& p_mtx, float* p_array)
	{
		p_array[0] = p_mtx.basis.rows[0][0];
		p_array[1] = p_mtx.basis.rows[1][0];
		p_array[2] = p_mtx.basis.rows[2][0];
		p_array[3] = 0;
		p_array[4] = p_mtx.basis.rows[0][1];
		p_array[5] = p_mtx.basis.rows[1][1];
		p_array[6] = p_mtx.basis.rows[2][1];
		p_array[7] = 0;
		p_array[8] = p_mtx.basis.rows[0][2];
		p_array[9] = p_mtx.basis.rows[1][2];
		p_array[10] = p_mtx.basis.rows[2][2];
		p_array[11] = 0;
		p_array[12] = p_mtx.origin.x;
		p_array[13] = p_mtx.origin.y;
		p_array[14] = p_mtx.origin.z;
		p_array[15] = 1;
	}

	static _FORCE_INLINE_ void store_basis_3x4(const Basis& p_mtx, float* p_array)
	{
		p_array[0] = p_mtx.rows[0][0];
		p_array[1] = p_mtx.rows[1][0];
		p_array[2] = p_mtx.rows[2][0];
		p_array[3] = 0;
		p_array[4] = p_mtx.rows[0][1];
		p_array[5] = p_mtx.rows[1][1];
		p_array[6] = p_mtx.rows[2][1];
		p_array[7] = 0;
		p_array[8] = p_mtx.rows[0][2];
		p_array[9] = p_mtx.rows[1][2];
		p_array[10] = p_mtx.rows[2][2];
		p_array[11] = 0;
	}

	static _FORCE_INLINE_ void store_transform_3x3(const Basis& p_mtx, float* p_array)
	{
		p_array[0] = p_mtx.rows[0][0];
		p_array[1] = p_mtx.rows[1][0];
		p_array[2] = p_mtx.rows[2][0];
		p_array[3] = 0;
		p_array[4] = p_mtx.rows[0][1];
		p_array[5] = p_mtx.rows[1][1];
		p_array[6] = p_mtx.rows[2][1];
		p_array[7] = 0;
		p_array[8] = p_mtx.rows[0][2];
		p_array[9] = p_mtx.rows[1][2];
		p_array[10] = p_mtx.rows[2][2];
		p_array[11] = 0;
	}

	static _FORCE_INLINE_ void store_transform_transposed_3x4(
		const Transform3D& p_mtx, float* p_array)
	{
		p_array[0] = p_mtx.basis.rows[0][0];
		p_array[1] = p_mtx.basis.rows[0][1];
		p_array[2] = p_mtx.basis.rows[0][2];
		p_array[3] = p_mtx.origin.x;
		p_array[4] = p_mtx.basis.rows[1][0];
		p_array[5] = p_mtx.basis.rows[1][1];
		p_array[6] = p_mtx.basis.rows[1][2];
		p_array[7] = p_mtx.origin.y;
		p_array[8] = p_mtx.basis.rows[2][0];
		p_array[9] = p_mtx.basis.rows[2][1];
		p_array[10] = p_mtx.basis.rows[2][2];
		p_array[11] = p_mtx.origin.z;
	}

	static _FORCE_INLINE_ void store_camera(const Projection& p_mtx, float* p_array)
	{
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				p_array[i * 4 + j] = p_mtx.columns[i][j];
			}
		}
	}

	static _FORCE_INLINE_ void store_soft_shadow_kernel(const float* p_kernel, float* p_array)
	{
		for (int i = 0; i < 128; i++) {
			p_array[i] = p_kernel[i];
		}
	}

#ifdef REAL_T_IS_DOUBLE
	static _FORCE_INLINE_ void split_double(double a, float* a_hi, float* a_lo)
	{
		const double SPLITTER = (1 << 29) + 1;
		double t = a * SPLITTER;
		double t_hi = t - (t - a);
		double t_lo = a - t_hi;
		*a_hi = (float)t_hi;
		*a_lo = (float)t_lo;
	}
#endif

	/* Samplers */

	static Samplers samplers_rd_allocate(
		float p_mipmap_bias = 0.0f, RSE::ViewportAnisotropicFiltering anisotropic_filtering_level =
										RSE::ViewportAnisotropicFiltering::VIEWPORT_ANISOTROPY_4X);
	static void samplers_rd_free(Samplers& p_samplers);

	static _FORCE_INLINE_ RID sampler_rd_get_default(
		RSE::CanvasItemTextureFilter p_filter, RSE::CanvasItemTextureRepeat p_repeat)
	{
		return default_samplers.get_sampler(p_filter, p_repeat);
	}

	static _FORCE_INLINE_ const Samplers& samplers_rd_get_default() { return default_samplers; }

	/* Buffers */

	static RID get_quad_index_array() { return quad_index_array; }

	/* GLOBAL SHADER UNIFORM API */

	static void _update_global_shader_uniforms();

	static void global_shader_parameter_remove(const String& p_name);
	static Vector<String> global_shader_parameter_get_list();

	static RSE::GlobalShaderParameterType global_shader_parameter_get_type(
		const String& p_name);
	static RSE::GlobalShaderParameterType global_shader_parameter_get_type_internal(
		const String& p_name);

	static void global_shader_parameters_load_settings(bool p_load_textures = true);
	static void global_shader_parameters_clear();

	static int32_t global_shader_parameters_instance_allocate(RID p_instance);
	static void global_shader_parameters_instance_free(RID p_instance);

	static RID global_shader_uniforms_get_storage_buffer();

	/* SHADER API */

	static bool owns_shader(RID p_rid) { return shader_owner.owns(p_rid); }

	static RID shader_allocate();
	static void shader_initialize(RID p_shader, bool p_embedded = true);
	static void shader_free(RID p_rid);

	static void shader_set_code(RID p_shader, const String& p_code);
	static void shader_set_path_hint(RID p_shader, const String& p_path);
	static String shader_get_code(RID p_shader);

	static void shader_set_default_texture_parameter(
		RID p_shader, const String& p_name, RID p_texture, int p_index);
	static RID shader_get_default_texture_parameter(
		RID p_shader, const String& p_name, int p_index);
	static void shader_set_data_request_function(
		ShaderType p_shader_type, ShaderDataRequestFunction p_function);
	static ShaderData* shader_get_data(RID p_shader);

	static RenderingServerTypes::ShaderNativeSourceCode shader_get_native_source_code(RID p_shader);
	static void shader_embedded_set_lock();
	static const HashSet<RID>& shader_embedded_set_get();
	static void shader_embedded_set_unlock();

	/* MATERIAL API */

	static bool owns_material(RID p_rid) { return material_owner.owns(p_rid); }

	static void _material_queue_update(Material* material, bool p_uniform, bool p_texture);
	static void _update_queued_materials();

	static RID material_allocate();
	static void material_initialize(RID p_material);
	static void material_free(RID p_rid);

	static void material_set_shader(RID p_material, RID p_shader);
	static ShaderData* material_get_shader_data(RID p_material);

	static void material_set_next_pass(RID p_material, RID p_next_material);
	static void material_set_render_priority(RID p_material, int priority);

	static bool material_is_animated(RID p_material);
	static bool material_casts_shadows(RID p_material);
	static RSE::CullMode material_get_cull_mode(RID p_material);

	static void material_set_param_ubo(RID p_material, const uint8_t* p_data, uint32_t p_size);

	static void material_update_dependency(RID p_material, DependencyTracker* p_instance);

	static void material_set_data_request_function(
		ShaderType p_shader_type, MaterialDataRequestFunction p_function);
	static MaterialDataRequestFunction material_get_data_request_function(ShaderType p_shader_type);

	static _FORCE_INLINE_ uint32_t material_get_shader_id(RID p_material)
	{
		Material* material = material_owner.get_or_null(p_material);
		return material->shader_id;
	}

	static _FORCE_INLINE_ MaterialData* material_get_data(RID p_material, ShaderType p_shader_type)
	{
		Material* material = material_owner.get_or_null(p_material);
		if (!material || material->shader_type != p_shader_type) {
			return nullptr;
		}
		else {
			return material->data;
		}
	}
};

} // namespace RendererRD

#include "core/string/ustring.hh"

#include "main/splash.gen.h"

#include "core/string/ustring.hh"
#include "core/io/ip.hh"

#include "core/os/mutex.hh"
#include "core/io/ip.hh"
#include "core/templates/rb_set.hh"
#include "core/math/vector2.hh"
#include "core/string/ustring.hh"

namespace FramebufferCacheRD
{

    struct Cache
    {
        Cache* prev = nullptr;
        Cache* next = nullptr;
        uint32_t hash = 0;
        RID cache;
        LocalVector<RID> textures;
        LocalVector<RD::FramebufferPass> passes;
        uint32_t views = 0;
    };

    enum
    {
        HASH_TABLE_SIZE = 16381 // Prime
    };

    using Data = Pair<PagedAllocator<Cache>, Pair<std::array<Cache*, HASH_TABLE_SIZE>, uint32_t>>;

    inline Data* data = nullptr;

    void initialize();
    void finalize();
    inline bool is_initialized() { return data != nullptr; }

    _FORCE_INLINE_ uint32_t _hash_pass(const RD::FramebufferPass& p, uint32_t h)
    {
        h = hash_murmur3_one_32(p.depth_attachment, h);
        h = hash_murmur3_one_32(p.depth_resolve_attachment, h);

        h = hash_murmur3_one_32(p.color_attachments.size(), h);
        for (int i = 0; i < p.color_attachments.size(); i++) {
            h = hash_murmur3_one_32(p.color_attachments[i], h);
        }

        h = hash_murmur3_one_32(p.resolve_attachments.size(), h);
        for (int i = 0; i < p.resolve_attachments.size(); i++) {
            h = hash_murmur3_one_32(p.resolve_attachments[i], h);
        }

        h = hash_murmur3_one_32(p.preserve_attachments.size(), h);
        for (int i = 0; i < p.preserve_attachments.size(); i++) {
            h = hash_murmur3_one_32(p.preserve_attachments[i], h);
        }

        return h;
    }

    _FORCE_INLINE_ bool _compare_pass(
        const RD::FramebufferPass& a, const RD::FramebufferPass& b)
    {
        if (a.depth_attachment != b.depth_attachment) {
            return false;
        }

        if (a.depth_resolve_attachment != b.depth_resolve_attachment) {
            return false;
        }

        if (a.color_attachments.size() != b.color_attachments.size()) {
            return false;
        }

        for (int i = 0; i < a.color_attachments.size(); i++) {
            if (a.color_attachments[i] != b.color_attachments[i]) {
                return false;
            }
        }

        if (a.resolve_attachments.size() != b.resolve_attachments.size()) {
            return false;
        }

        for (int i = 0; i < a.resolve_attachments.size(); i++) {
            if (a.resolve_attachments[i] != b.resolve_attachments[i]) {
                return false;
            }
        }

        if (a.preserve_attachments.size() != b.preserve_attachments.size()) {
            return false;
        }

        for (int i = 0; i < a.preserve_attachments.size(); i++) {
            if (a.preserve_attachments[i] != b.preserve_attachments[i]) {
                return false;
            }
        }

        return true;
    }

    _FORCE_INLINE_ uint32_t _hash_rids(uint32_t h, const RID& arg)
    {
        return hash_murmur3_one_64(arg.get_id(), h);
    }

    template <typename... Args> static uint32_t _hash_rids(uint32_t h, const RID& arg, Args... args)
    {
        h = hash_murmur3_one_64(arg.get_id(), h);
        return _hash_rids(h, args...);
    }

    _FORCE_INLINE_ bool _compare_args(
        uint32_t idx, const LocalVector<RID>& textures, const RID& arg)
    {
        return textures[idx] == arg;
    }

    template <typename... Args>
    _FORCE_INLINE_ bool _compare_args(
        uint32_t idx, const LocalVector<RID>& textures, const RID& arg, Args... args)
    {
        if (textures[idx] != arg) {
            return false;
        }
        return _compare_args(idx + 1, textures, args...);
    }

    void _invalidate(Cache* p_cache);
    void _framebuffer_invalidation_callback(void* p_userdata);

    inline RID _allocate_from_data(uint32_t p_views, uint32_t p_hash, uint32_t p_table_idx,
        const Vector<RID>& p_textures, const Vector<RD::FramebufferPass>& p_passes)
    {
        ERR_FAIL_COND_V(data == nullptr, RID());

        RID rid;
        if (p_passes.size()) {
            rid = RD::framebuffer_create_multipass(
                p_textures, p_passes, RDC::INVALID_ID, p_views);
        }
        else {
            rid = RD::framebuffer_create(p_textures, RDC::INVALID_ID, p_views);
        }

        ERR_FAIL_COND_V(rid.is_null(), rid);

        Cache* c = data->first.alloc();
        c->views = p_views;
        c->cache = rid;
        c->hash = p_hash;
        c->textures.resize(p_textures.size());
        for (uint32_t i = 0; i < c->textures.size(); i++) {
            c->textures[i] = p_textures[i];
        }
        c->passes.resize(p_passes.size());
        for (uint32_t i = 0; i < c->passes.size(); i++) {
            c->passes[i] = p_passes[i];
        }
        c->prev = nullptr;
        c->next = data->second.first[p_table_idx];
        if (data->second.first[p_table_idx]) {
            data->second.first[p_table_idx]->prev = c;
        }
        data->second.first[p_table_idx] = c;

        RD::framebuffer_set_invalidation_callback(
            rid, _framebuffer_invalidation_callback, c);

        data->second.second++;

        return rid;
    }

    template <typename... Args> static RID get_cache(Args... args)
    {
        ERR_FAIL_COND_V(data == nullptr, RID());

        uint32_t h = hash_murmur3_one_32(1); // 1 view
        h = hash_murmur3_one_32(sizeof...(Args), h);
        h = _hash_rids(h, args...);
        h = hash_murmur3_one_32(0, h); // 0 passes
        h = hash_fmix32(h);

        uint32_t table_idx = h % HASH_TABLE_SIZE;
        {
            const Cache* c = data->second.first[table_idx];

            while (c) {
                if (c->hash == h && c->passes.is_empty() && c->textures.size() == sizeof...(Args) &&
                    c->views == 1 && _compare_args(0, c->textures, args...)) {
                    return c->cache;
                }
                c = c->next;
            }
        }

        // Not in cache, create:
        return _allocate_from_data(
            1, h, table_idx, Vector<RID>{args...}, Vector<RD::FramebufferPass>());
    }

    template <typename... Args> static RID get_cache_multiview(uint32_t p_views, Args... args)
    {
        ERR_FAIL_COND_V(data == nullptr, RID());

        uint32_t h = hash_murmur3_one_32(p_views);
        h = hash_murmur3_one_32(sizeof...(Args), h);
        h = _hash_rids(h, args...);
        h = hash_murmur3_one_32(0, h); // 0 passes
        h = hash_fmix32(h);

        uint32_t table_idx = h % HASH_TABLE_SIZE;
        {
            const Cache* c = data->second.first[table_idx];

            while (c) {
                if (c->hash == h && c->passes.is_empty() && c->textures.size() == sizeof...(Args) &&
                    c->views == p_views && _compare_args(0, c->textures, args...)) {
                    return c->cache;
                }
                c = c->next;
            }
        }

        // Not in cache, create:
        return _allocate_from_data(
            p_views, h, table_idx, Vector<RID>{args...}, Vector<RD::FramebufferPass>());
    }

    inline RID get_cache_multipass(const Vector<RID>& p_textures,
        const Vector<RD::FramebufferPass>& p_passes, uint32_t p_views = 1)
    {
        ERR_FAIL_COND_V(data == nullptr, RID());

        uint32_t h = hash_murmur3_one_32(p_views);
        h = hash_murmur3_one_32(p_textures.size(), h);
        for (int i = 0; i < p_textures.size(); i++) {
            h = hash_murmur3_one_64(p_textures[i].get_id(), h);
        }
        h = hash_murmur3_one_32(p_passes.size(), h);
        for (int i = 0; i < p_passes.size(); i++) {
            h = _hash_pass(p_passes[i], h);
        }

        h = hash_fmix32(h);

        uint32_t table_idx = h % HASH_TABLE_SIZE;
        {
            const Cache* c = data->second.first[table_idx];

            while (c) {
                if (c->hash == h && c->views == p_views &&
                    c->textures.size() == (uint32_t)p_textures.size() &&
                    c->passes.size() == (uint32_t)p_passes.size()) {
                    bool all_ok = true;

                    for (int i = 0; i < p_textures.size(); i++) {
                        if (p_textures[i] != c->textures[i]) {
                            all_ok = false;
                            break;
                        }
                    }

                    if (all_ok) {
                        for (int i = 0; i < p_passes.size(); i++) {
                            if (!_compare_pass(p_passes[i], c->passes[i])) {
                                all_ok = false;
                                break;
                            }
                        }
                    }

                    if (all_ok) {
                        return c->cache;
                    }
                }
                c = c->next;
            }
        }

        // Not in cache, create:
        return _allocate_from_data(p_views, h, table_idx, p_textures, p_passes);
    }

} // namespace FramebufferCacheRD


namespace UniformSetCacheRD
{

	struct Cache
	{
		Cache* prev = nullptr;
		Cache* next = nullptr;
		uint32_t hash = 0;
		RID shader;
		uint32_t set = 0;
		RID cache;
		LocalVector<RD::Uniform> uniforms;
	};

	enum
	{
		HASH_TABLE_SIZE = 16381 // Prime
	};

	using Data = Pair<PagedAllocator<Cache>, Pair<std::array<Cache*, HASH_TABLE_SIZE>, uint32_t>>;

	inline Data* data = nullptr;

	void initialize();
	void finalize();
	inline bool is_initialized() { return data != nullptr; }

	_FORCE_INLINE_ uint32_t _hash_uniform(const RD::Uniform& u, uint32_t h)
	{
		h = hash_murmur3_one_32(u.uniform_type, h);
		h = hash_murmur3_one_32(u.binding, h);
		uint32_t rsize = u.get_id_count();
		for (uint32_t j = 0; j < rsize; j++) {
			h = hash_murmur3_one_64(u.get_id(j).get_id(), h);
		}
		return hash_fmix32(h);
	}

	_FORCE_INLINE_ bool _compare_uniform(const RD::Uniform& a, const RD::Uniform& b)
	{
		if (a.binding != b.binding) {
			return false;
		}
		if (a.uniform_type != b.uniform_type) {
			return false;
		}
		uint32_t rsize = a.get_id_count();
		if (rsize != b.get_id_count()) {
			return false;
		}
		for (uint32_t j = 0; j < rsize; j++) {
			if (a.get_id(j) != b.get_id(j)) {
				return false;
			}
		}
		return true;
	}

	_FORCE_INLINE_ uint32_t _hash_args(uint32_t h, const RD::Uniform& arg)
	{
		return _hash_uniform(arg, h);
	}

	template <typename... Args>
	inline uint32_t _hash_args(uint32_t h, const RD::Uniform& arg, Args... args)
	{
		h = _hash_uniform(arg, h);
		return _hash_args(h, args...);
	}

	_FORCE_INLINE_ bool _compare_args(
		uint32_t idx, const LocalVector<RD::Uniform>& uniforms, const RD::Uniform& arg)
	{
		return _compare_uniform(uniforms[idx], arg);
	}

	template <typename... Args>
	_FORCE_INLINE_ bool _compare_args(uint32_t idx, const LocalVector<RD::Uniform>& uniforms,
		const RD::Uniform& arg, Args... args)
	{
		if (!_compare_uniform(uniforms[idx], arg)) {
			return false;
		}
		return _compare_args(idx + 1, uniforms, args...);
	}

	void _invalidate(Cache* p_cache);
	void _uniform_set_invalidation_callback(void* p_userdata);

	template <typename Collection>
	inline RID _allocate_from_uniforms(RID p_shader, uint32_t p_set, uint32_t p_hash,
		uint32_t p_table_idx, const Collection& p_uniforms)
	{
		ERR_FAIL_COND_V(data == nullptr, RID());

		RID rid = RD::uniform_set_create(p_uniforms, p_shader, p_set);
		ERR_FAIL_COND_V(rid.is_null(), rid);

		Cache* c = data->first.alloc();
		c->hash = p_hash;
		c->set = p_set;
		c->shader = p_shader;
		c->cache = rid;
		c->uniforms.resize(p_uniforms.size());
		for (uint32_t i = 0; i < c->uniforms.size(); i++) {
			c->uniforms[i] = p_uniforms[i];
		}
		c->prev = nullptr;
		c->next = data->second.first[p_table_idx];
		if (data->second.first[p_table_idx]) {
			data->second.first[p_table_idx]->prev = c;
		}
		data->second.first[p_table_idx] = c;

		RD::uniform_set_set_invalidation_callback(rid, _uniform_set_invalidation_callback, c);

		data->second.second++;

		return rid;
	}

	template <typename... Args> static RID get_cache(RID p_shader, uint32_t p_set, Args... args)
	{
		ERR_FAIL_COND_V(data == nullptr, RID());

		uint32_t h = hash_murmur3_one_64(p_shader.get_id());
		h = hash_murmur3_one_32(p_set, h);
		h = _hash_args(h, args...);

		uint32_t table_idx = h % HASH_TABLE_SIZE;
		{
			const Cache* c = data->second.first[table_idx];

			while (c) {
				if (c->hash == h && c->set == p_set && c->shader == p_shader &&
					sizeof...(Args) == c->uniforms.size() &&
					_compare_args(0, c->uniforms, args...)) {
					return c->cache;
				}
				c = c->next;
			}
		}

		// Not in cache, create:
		return _allocate_from_uniforms(p_shader, p_set, h, table_idx, Vector<RD::Uniform>{args...});
	}

	inline RID get_cache_vec(
		RID p_shader, uint32_t p_set, const LocalVector<RD::Uniform>& p_uniforms)
	{
		ERR_FAIL_COND_V(data == nullptr, RID());

		uint32_t h = hash_murmur3_one_64(p_shader.get_id());
		h = hash_murmur3_one_32(p_set, h);
		for (uint32_t i = 0; i < p_uniforms.size(); i++) {
			h = _hash_uniform(p_uniforms[i], h);
		}

		h = hash_fmix32(h);

		uint32_t table_idx = h % HASH_TABLE_SIZE;
		{
			const Cache* c = data->second.first[table_idx];

			while (c) {
				if (c->hash == h && c->set == p_set && c->shader == p_shader &&
					(uint32_t)p_uniforms.size() == c->uniforms.size()) {
					bool all_ok = true;
					for (uint32_t i = 0; i < p_uniforms.size(); i++) {
						if (!_compare_uniform(p_uniforms[i], c->uniforms[i])) {
							all_ok = false;
							break;
						}
					}

					if (all_ok) {
						return c->cache;
					}
				}
				c = c->next;
			}
		}

		// Not in cache, create:
		return _allocate_from_uniforms(p_shader, p_set, h, table_idx, p_uniforms);
	}

} // namespace UniformSetCacheRD

// Helper class for automatically deferring compilation of a pipeline to a background task.
// When attempting to retrieve the pipeline with the getter, the caller will automatically
// wait for it to be ready.


#define PRINT_PIPELINE_COMPILATION_KEYS 0

template <typename Key, typename CreationClass, typename CreationFunction> class PipelineHashMapRD final
{
private:
	CreationClass* creation_object = nullptr;
	CreationFunction creation_function = nullptr;
	Mutex* compilations_mutex = nullptr;
	uint32_t* compilations = nullptr;
	RBMap<uint32_t, RID> hash_map;
	LocalVector<Pair<uint32_t, RID>> compiled_queue;
	Mutex compiled_queue_mutex;
	RBSet<uint32_t> compilation_set;
	Mutex local_mutex;

	bool _add_new_pipelines_to_map()
	{
		bool added = false;
		MutexLock lock(compiled_queue_mutex);
		for (const Pair<uint32_t, RID>& pair : compiled_queue) {
			hash_map[pair.first] = pair.second;
			added = true;
		}
		compiled_queue.clear();
		return added;
	}

public:
	void add_compiled_pipeline(uint32_t p_hash, RID p_pipeline)
	{
		compiled_queue_mutex.lock();
		compiled_queue.push_back({p_hash, p_pipeline});
		compiled_queue_mutex.unlock();
	}

	// Start compilation of a pipeline ahead of time in the background. Returns true if the
	// compilation was started, false if it wasn't required. Source is only used for collecting
	// statistics.
	void compile_pipeline(
		const Key& p_key, uint32_t p_key_hash, RSE::PipelineSource p_source, bool p_high_priority)
	{
		DEV_ASSERT(
			(creation_object != nullptr) && (creation_function != nullptr) &&
			"Creation object and function was not set before attempting to compile a pipeline.");

		{
			MutexLock local_lock(local_mutex);
			if (compilation_set.has(p_key_hash)) {
				// Check if the pipeline was already submitted.
				return;
			}

			// Record the pipeline as submitted, a task can't be started for it again.
			compilation_set.insert(p_key_hash);

			if (compilations_mutex != nullptr) {
				MutexLock compilations_lock(*compilations_mutex);
				compilations[p_source]++;
			}
		}

#if PRINT_PIPELINE_COMPILATION_KEYS
		String source_name = "UNKNOWN";
		switch (p_source) {
		case RSE::PIPELINE_SOURCE_CANVAS:
			source_name = "CANVAS";
			break;
		case RSE::PIPELINE_SOURCE_MESH:
			source_name = "MESH";
			break;
		case RSE::PIPELINE_SOURCE_SURFACE:
			source_name = "SURFACE";
			break;
		case RSE::PIPELINE_SOURCE_DRAW:
			source_name = "DRAW";
			break;
		case RSE::PIPELINE_SOURCE_SPECIALIZATION:
			source_name = "SPECIALIZATION";
			break;
		}

		print_line("HASH:", p_key_hash, "SOURCE:", source_name);
#endif

		(creation_object->*creation_function)(p_key);
	}

	RID get_pipeline(const Key& p_key, uint32_t p_key_hash, bool p_wait_for_compilation,
		RSE::PipelineSource p_source)
	{
		RBMap<uint32_t, RID>::Element* e = hash_map.find(p_key_hash);

		if (e == nullptr) {
			if (_add_new_pipelines_to_map()) {
				e = hash_map.find(p_key_hash);
			}
		}

		if (e == nullptr) {
			compile_pipeline(p_key, p_key_hash, p_source, p_wait_for_compilation);
			_add_new_pipelines_to_map();

			e = hash_map.find(p_key_hash);
			if (e != nullptr) {
				return e->value();
			}
			else if (p_wait_for_compilation) {
				hash_map[p_key_hash] = RID();
				return RID();
			}
			else {
				return RID();
			}
		}
		else {
			return e->value();
		}
	}

	void clear_pipelines()
	{
		_add_new_pipelines_to_map();

		if (RD::is_initialized()) {
			for (KeyValue<uint32_t, RID> entry : hash_map) {
				if (entry.value.is_valid()) {
					RD::free_rid(entry.value);
				}
			}
		}

		hash_map.clear();
		compilation_set.clear();
	}

	// Set the external pipeline compilations array to increase the counters on every time a
	// pipeline is compiled.
	void set_compilations(uint32_t* p_compilations, Mutex* p_compilations_mutex)
	{
		compilations = p_compilations;
		compilations_mutex = p_compilations_mutex;
	}

	void set_creation_object_and_function(
		CreationClass* p_creation_object, CreationFunction p_creation_function)
	{
		creation_object = p_creation_object;
		creation_function = p_creation_function;
	}

	PipelineHashMapRD() {}

	~PipelineHashMapRD() { clear_pipelines(); }
};

// Forward declare RendererSceneRenderRD so we can pass it into some of our methods, these classes
// are pretty tightly bound
class RendererSceneRenderRD;
class RenderDataRD;
class RenderSceneBuffersRD;

namespace RendererRD
{

class SkyRD final
{
public:
	enum SkySet
	{
		SKY_SET_UNIFORMS,
		SKY_SET_MATERIAL,
		SKY_SET_TEXTURES,
		SKY_SET_FOG,
	};

	const int SAMPLERS_BINDING_FIRST_INDEX = 4;

	// Skys need less info from Directional Lights than the normal shaders
	struct SkyDirectionalLightData
	{
		float direction[3];
		float energy;
		float color[3];
		float size;
		uint32_t enabled;
		uint32_t pad[3];
	};

private:
	RDC::DataFormat texture_format = RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;

	enum SkyTextureSetVersion
	{
		SKY_TEXTURE_SET_BACKGROUND,
		SKY_TEXTURE_SET_HALF_RES,
		SKY_TEXTURE_SET_QUARTER_RES,
		SKY_TEXTURE_SET_OCTMAP,
		SKY_TEXTURE_SET_OCTMAP_HALF_RES,
		SKY_TEXTURE_SET_OCTMAP_QUARTER_RES,
		SKY_TEXTURE_SET_MAX
	};

	enum SkyVersion
	{
		SKY_VERSION_BACKGROUND,
		SKY_VERSION_HALF_RES,
		SKY_VERSION_QUARTER_RES,
		SKY_VERSION_OCTMAP,
		SKY_VERSION_OCTMAP_HALF_RES,
		SKY_VERSION_OCTMAP_QUARTER_RES,

		SKY_VERSION_BACKGROUND_MULTIVIEW,
		SKY_VERSION_HALF_RES_MULTIVIEW,
		SKY_VERSION_QUARTER_RES_MULTIVIEW,

		SKY_VERSION_MAX
	};

	struct SkyPushConstant
	{
		float orientation[12];		 // 48 - 48
		float projection[4];		 // 16 - 64
		float position[3];			 // 12 - 76
		float time;					 // 4 - 80
		float border_size[2];		 // 8 - 88
		float luminance_multiplier;	 // 4 - 92
		float brightness_multiplier; // 4 - 96
		// 128 is the max size of a push constant. We can replace "pad" but we can't add any more.
	};

	using SkyShaderData = RendererRD::MaterialStorage::ShaderData;

	void _render_sky(RD::DrawListID p_list, float p_time, RID p_fb, PipelineCacheRD* p_pipeline,
		RID p_uniform_set, RID p_texture_set, const Projection& p_projection,
		const Basis& p_orientation, const Vector3& p_position, float p_luminance_multiplier,
		float p_brightness_modifier, float p_border_size = 0.0);

public:
	struct SkySceneUBO
	{
		float combined_reprojection[RendererSceneRender::MAX_RENDER_VIEWS][16];
		float view_inv_projections[RendererSceneRender::MAX_RENDER_VIEWS][16];
		float view_eye_offsets[RendererSceneRender::MAX_RENDER_VIEWS][4];
		uint32_t volumetric_fog_enabled;
		float volumetric_fog_inv_length;
		float volumetric_fog_detail_spread;
		float volumetric_fog_sky_affect;
		uint32_t fog_enabled;
		float fog_sky_affect;
		float fog_density;
		float fog_sun_scatter;
		float fog_light_color[3];
		float fog_aerial_perspective;
		float z_far;
		uint32_t directional_light_count;
		uint32_t fog_use_legacy_blending;
		uint32_t pad1;
	};

	SkySceneUBO sky_scene_state_ubo;
	uint32_t sky_scene_state_view_count = 1;
	Transform3D sky_scene_state_cam_transform;
	Projection sky_scene_state_cam_projection;
	SkyDirectionalLightData* sky_scene_state_directional_lights = nullptr;
	SkyDirectionalLightData* sky_scene_state_last_frame_directional_lights = nullptr;
	uint32_t sky_scene_state_max_directional_lights;
	uint32_t sky_scene_state_last_frame_directional_light_count;
	RID sky_scene_state_directional_light_buffer;
	RID sky_scene_state_uniform_set;
	RID sky_scene_state_uniform_buffer;
	RID sky_scene_state_fog_uniform_set;
	RID sky_scene_state_default_fog_uniform_set;
	RID sky_scene_state_fog_shader;
	RID sky_scene_state_fog_material;
	RID sky_scene_state_fog_only_texture_uniform_set;
	RID sky_scene_state_fog_only_texture_multiview_uniform_set;
	RID sky_scene_state_get_fog_only_texture_uniform_set(RID p_default_shader_rd, bool p_is_multiview);

	struct ReflectionData
	{
		using Mipmap = Pair<RID, RID>;
		using Layer = LocalVector<Mipmap>;

		RID radiance_base_octmap;
		RID downsampled_radiance_octmap;
		RID coefficient_buffer;

		bool dirty = true;
		float uv_border_size = 0.0; // Border size in UV space.

		LocalVector<Layer> layers;

		void clear_reflection_data();
		void update_reflection_data(int p_size, int p_mipmaps, bool p_use_array, RID p_base_oct,
			int p_base_layer, bool p_low_quality, int p_roughness_layers,
			RDC::DataFormat p_texture_format, float p_border_size);
		void create_reflection_fast_filter(bool p_use_arrays);
		void create_reflection_importance_sample(
			bool p_use_arrays, int p_base_layer, uint32_t p_sky_ggx_samples_quality);
		void update_reflection_mipmaps(int p_start, int p_end);
	};

	/* Sky shader */

	ShaderRD sky_shader{SkyShaderRD()};
	ShaderCompiler sky_shader_compiler;
	RID sky_shader_default_shader;
	RID sky_shader_default_material;
	RID sky_shader_default_shader_rd;
	RID sky_shader_default_multiview_shader_rd;
	RID sky_shader_get_default_shader_rd(bool p_is_multiview = false);

	using SkyMaterialData = RendererRD::MaterialStorage::TypedMaterialData<SkyShaderData>;

private:
	SkyMaterialData* _get_sky_material_data(RID p_env);

public:
	struct Sky
	{
		static inline const int REAL_TIME_SIZE = 256;
		static inline const int REAL_TIME_ROUGHNESS_LAYERS = 7;

		RID radiance;
		RID radiance_first_layer_slice;
		RID quarter_res_pass;
		RID quarter_res_framebuffer;
		Size2i screen_size;

		RID uniform_set;

		RID material;
		RID uniform_buffer;

		int radiance_size = REAL_TIME_SIZE;
		float uv_border_size = 0.0; // Border size in UV space.

		RSE::SkyMode mode = RSE::SKY_MODE_AUTOMATIC;
		RSE::SkyMode internal_mode = RSE::SKY_MODE_INCREMENTAL; // When using SKY_MODE_AUTOMATIC,
																// this is the mode used internally.

		ReflectionData reflection;
		bool dirty = false;
		int processing_layer = 0;
		Sky* dirty_list = nullptr;
		float baked_exposure = 1.0;

		// State to track when radiance octmap needs updating.
		SkyMaterialData* prev_material_data = nullptr;
		Vector3 prev_position;
		float prev_time;
		float prev_fog_aerial_perspective = 0.0;
		Color prev_fog_light_color;
		float prev_fog_sun_scatter = 0.0;
		bool prev_fog_enabled = false;
		float prev_fog_density = 0.0;
		float prev_fog_sky_affect = 0.0;
		float prev_fog_light_energy = 0.0;

		void free_radiance();

		void free();

		RID get_textures(SkyTextureSetVersion p_version, RID p_default_shader_rd,
			bool p_is_multiview, Ref<RenderSceneBuffersRD> p_render_buffers);
		bool set_radiance_size(int p_radiance_size);
		int get_radiance_size() const;
		bool set_mode(RSE::SkyMode p_mode);
		bool set_material(RID p_material);
		Ref<Image> bake_panorama(float p_energy, int p_roughness_layers, const Size2i& p_size);
	};

	uint32_t sky_ggx_samples_quality;
	bool sky_use_octmap_array;

	Sky* dirty_sky_list = nullptr;
	mutable RID_Owner<Sky, true> sky_owner;
	int roughness_layers;

	RendererRD::MaterialStorage::ShaderData* _create_sky_shader_func();
	static RendererRD::MaterialStorage::ShaderData* _create_sky_shader_funcs();

	RendererRD::MaterialStorage::MaterialData* _create_sky_material_func(SkyShaderData* p_shader);
	static RendererRD::MaterialStorage::MaterialData* _create_sky_material_funcs(
		RendererRD::MaterialStorage::ShaderData* p_shader);

	SkyRD();
	void init();
	void set_texture_format(RDC::DataFormat p_texture_format);
	~SkyRD();

	void setup_sky(const RenderDataRD* p_render_data, const Size2i p_screen_size);
	void update_radiance_buffers(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_env,
		const Vector3& p_global_pos, double p_time, float p_luminance_multiplier = 1.0,
		float p_brightness_multiplier = 1.0);
	void update_res_buffers(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_env, double p_time,
		float p_luminance_multiplier = 1.0, float p_brightness_multiplier = 1.0);
	void draw_sky(RD::DrawListID p_draw_list, Ref<RenderSceneBuffersRD> p_render_buffers, RID p_env,
		RID p_fb, double p_time, float p_luminance_multiplier = 1.0,
		float p_brightness_multiplier = 1.0);

	void invalidate_sky(Sky* p_sky);
	void update_dirty_skys();

	RID sky_get_material(RID p_sky) const;
	RID sky_get_radiance_texture_rd(RID p_sky) const;
	float sky_get_baked_exposure(RID p_sky) const;

	RID allocate_sky_rid();
	void initialize_sky_rid(RID p_rid);
	Sky* get_sky(RID p_sky) const;
	void free_sky(RID p_sky);
	void sky_set_radiance_size(RID p_sky, int p_radiance_size);
	int sky_get_radiance_size(RID p_sky) const;
	void sky_set_mode(RID p_sky, RSE::SkyMode p_mode);
	void sky_set_material(RID p_sky, RID p_material);
	Ref<Image> sky_bake_panorama(
		RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size);
	float sky_get_uv_border_size(RID p_sky);
};

} // namespace RendererRD

#define RB_SCOPE_GI SNAME("rbgi")
#define RB_SCOPE_SDFGI SNAME("sdfgi")

#define RB_TEX_AMBIENT SNAME("ambient")
#define RB_TEX_REFLECTION SNAME("reflection")

class RenderDataRD;
class RenderSceneBuffersRD;
class RendererSceneRenderRD;

namespace RendererRD
{

class GI final
{
public:
	GI() = delete;
	~GI() = delete;
	GI(const GI&) = delete;
	GI& operator=(const GI&) = delete;

	/* VOXEL GI STORAGE */

	struct VoxelGI
	{
		RID octree_buffer;
		RID data_buffer;
		RID sdf_texture;

		uint32_t octree_buffer_size = 0;
		uint32_t data_buffer_size = 0;

		Vector<int> level_counts;

		int cell_count = 0;

		Transform3D to_cell_xform;
		AABB bounds;
		Vector3i octree_size;

		float dynamic_range = 2.0;
		float energy = 1.0;
		float baked_exposure = 1.0;
		float bias = 1.4;
		float normal_bias = 0.0;
		float propagation = 0.5;
		bool interior = false;
		bool use_two_bounces = true;

		uint32_t version = 1;
		uint32_t data_version = 1;

		Dependency dependency;
	};

	/* VOXEL_GI INSTANCE */

	struct VoxelGIInstance
	{
		RID probe;
		RID texture;
		RID write_buffer;

		using Mipmap = Pair<uint32_t, uint32_t>;

		Vector<Mipmap> mipmaps;


		int slot = -1;
		uint32_t last_probe_version = 0;
		uint32_t last_probe_data_version = 0;

		uint32_t render_index = 0;

		bool has_dynamic_object_data = false;

		Transform3D transform;

		void update(bool p_update_light_instances, const Vector<RID>& p_light_instances,
			const PagedArray<RenderGeometryInstance*>& p_dynamic_objects);
		void debug(RD::DrawListID p_draw_list, RID p_framebuffer,
			const Projection& p_camera_with_transform, bool p_lighting, bool p_emission,
			float p_alpha);
		void free_resources();
	};

private:
	static inline bool _initialized = false;

	/* VOXEL GI STORAGE */

	static inline RID_Owner<VoxelGI, true> voxel_gi_owner;

	/* VOXEL_GI INSTANCE */

	static inline RID_Owner<VoxelGIInstance> voxel_gi_instance_owner;


	static inline uint32_t voxel_gi_max_lights = 32;
	static inline RID voxel_gi_lights_uniform;

	enum
	{
		VOXEL_GI_SHADER_VERSION_COMPUTE_LIGHT,
		VOXEL_GI_SHADER_VERSION_COMPUTE_SECOND_BOUNCE,
		VOXEL_GI_SHADER_VERSION_COMPUTE_MIPMAP,
		VOXEL_GI_SHADER_VERSION_WRITE_TEXTURE,
		VOXEL_GI_SHADER_VERSION_DYNAMIC_OBJECT_LIGHTING,
		VOXEL_GI_SHADER_VERSION_DYNAMIC_SHRINK_WRITE,
		VOXEL_GI_SHADER_VERSION_DYNAMIC_SHRINK_PLOT,
		VOXEL_GI_SHADER_VERSION_DYNAMIC_SHRINK_WRITE_PLOT,
		VOXEL_GI_SHADER_VERSION_MAX
	};

	static inline ShaderRD voxel_gi_shader{VoxelGiShaderRD()};
	static inline RID voxel_gi_lighting_shader_version;
	static inline RID voxel_gi_lighting_shader_version_shaders[VOXEL_GI_SHADER_VERSION_MAX];
	static inline PipelineDeferredRD
		voxel_gi_lighting_shader_version_pipelines[VOXEL_GI_SHADER_VERSION_MAX];

	enum
	{
		VOXEL_GI_DEBUG_COLOR,
		VOXEL_GI_DEBUG_LIGHT,
		VOXEL_GI_DEBUG_EMISSION,
		VOXEL_GI_DEBUG_LIGHT_FULL,
		VOXEL_GI_DEBUG_MAX
	};

	struct VoxelGIDebugPushConstant
	{
		float projection[16];
		uint32_t cell_offset;
		float dynamic_range;
		float alpha;
		uint32_t level;
		int32_t bounds[3];
		uint32_t pad;
	};

	static inline ShaderRD voxel_gi_debug_shader{VoxelGiDebugShaderRD()};
	static inline RID voxel_gi_debug_shader_version;
	static inline RID voxel_gi_debug_shader_version_shaders[VOXEL_GI_DEBUG_MAX];
	static inline PipelineCacheRD voxel_gi_debug_shader_version_pipelines[VOXEL_GI_DEBUG_MAX];
	static inline RID voxel_gi_debug_uniform_set;

	/* SDFGI */

	enum SDFGIPreprocessShaderVersion
	{
		PRE_PROCESS_SCROLL,
		PRE_PROCESS_SCROLL_OCCLUSION,
		PRE_PROCESS_JUMP_FLOOD_INITIALIZE,
		PRE_PROCESS_JUMP_FLOOD_INITIALIZE_HALF,
		PRE_PROCESS_JUMP_FLOOD,
		PRE_PROCESS_JUMP_FLOOD_OPTIMIZED,
		PRE_PROCESS_JUMP_FLOOD_UPSCALE,
		PRE_PROCESS_OCCLUSION,
		PRE_PROCESS_STORE,
		PRE_PROCESS_MAX
	};

	enum ProbeDebugMode
	{
		PROBE_DEBUG_PROBES,
		PROBE_DEBUG_PROBES_MULTIVIEW,
		PROBE_DEBUG_VISIBILITY,
		PROBE_DEBUG_VISIBILITY_MULTIVIEW,
		PROBE_DEBUG_MAX
	};


	enum
	{
		DIRECT_LIGHT_MODE_STATIC,
		DIRECT_LIGHT_MODE_DYNAMIC,
		DIRECT_LIGHT_MODE_MAX,
		INTEGRATE_MODE_PROCESS = 0,
		INTEGRATE_MODE_STORE,
		INTEGRATE_MODE_SCROLL,
		INTEGRATE_MODE_SCROLL_STORE,
		INTEGRATE_MODE_MAX
	};

	static inline ShaderRD sdfgi_shader_preprocess{SdfgiPreprocessShaderRD()};
	static inline RID sdfgi_shader_preprocess_shader;
	static inline PipelineDeferredRD sdfgi_shader_preprocess_pipeline[PRE_PROCESS_MAX];
	static inline ShaderRD sdfgi_shader_debug{SdfgiDebugShaderRD()};
	static inline RID sdfgi_shader_debug_shader;
	static inline RID sdfgi_shader_debug_shader_version;
	static inline PipelineDeferredRD sdfgi_shader_debug_pipeline;
	static inline ShaderRD sdfgi_shader_debug_probes{SdfgiDebugProbesShaderRD()};
	static inline RID sdfgi_shader_debug_probes_shader;
	static inline RID sdfgi_shader_debug_probes_shader_version;
	static inline PipelineCacheRD sdfgi_shader_debug_probes_pipeline[PROBE_DEBUG_MAX];
	static inline ShaderRD sdfgi_shader_direct_light{SdfgiDirectLightShaderRD()};
	static inline RID sdfgi_shader_direct_light_shader;
	static inline PipelineDeferredRD sdfgi_shader_direct_light_pipeline[DIRECT_LIGHT_MODE_MAX];
	static inline ShaderRD sdfgi_shader_integrate{SdfgiIntegrateShaderRD()};
	static inline RID sdfgi_shader_integrate_shader;
	static inline PipelineDeferredRD sdfgi_shader_integrate_pipeline[INTEGRATE_MODE_MAX];
	static inline RID sdfgi_shader_integrate_default_sky_uniform_set;

public:
	static bool is_initialized() { return _initialized; }

	static bool free(RID p_rid);

	/* GI */

	enum
	{
		MAX_VOXEL_GI_INSTANCES = 8
	};

	class RenderBuffersGI final : public RefCounted
	{
	private:
		RID voxel_gi_buffer;

	public:
		RID voxel_gi_textures[MAX_VOXEL_GI_INSTANCES];

		RID full_buffer;
		RID full_dispatch;
		RID full_mask;

		bool using_half_size_gi = false;

		RID uniform_set[RendererSceneRender::MAX_RENDER_VIEWS];
		RID scene_data_ubo;

		RID get_voxel_gi_buffer();

		void configure(RenderSceneBuffersRD* p_render_buffers) {}

		void free_data();
	};

	/* VOXEL GI API */

	static bool owns_voxel_gi(RID p_rid) { return voxel_gi_owner.owns(p_rid); }

	static RID voxel_gi_allocate();
	static void voxel_gi_free(RID p_voxel_gi);
	static void voxel_gi_initialize(RID p_voxel_gi);

	static void voxel_gi_allocate_data(RID p_voxel_gi, const Transform3D& p_to_cell_xform,
		const AABB& p_aabb, const Vector3i& p_octree_size, const Vector<uint8_t>& p_octree_cells,
		const Vector<uint8_t>& p_data_cells, const Vector<uint8_t>& p_distance_field,
		const Vector<int>& p_level_counts);

	static AABB voxel_gi_get_bounds(RID p_voxel_gi);
	static Vector3i voxel_gi_get_octree_size(RID p_voxel_gi);
	static Vector<uint8_t> voxel_gi_get_octree_cells(RID p_voxel_gi);
	static Vector<uint8_t> voxel_gi_get_data_cells(RID p_voxel_gi);
	static Vector<uint8_t> voxel_gi_get_distance_field(RID p_voxel_gi);

	static Vector<int> voxel_gi_get_level_counts(RID p_voxel_gi);
	static Transform3D voxel_gi_get_to_cell_xform(RID p_voxel_gi);

	static void voxel_gi_set_dynamic_range(RID p_voxel_gi, float p_range);
	static float voxel_gi_get_dynamic_range(RID p_voxel_gi);

	static void voxel_gi_set_propagation(RID p_voxel_gi, float p_range);
	static float voxel_gi_get_propagation(RID p_voxel_gi);

	static void voxel_gi_set_energy(RID p_voxel_gi, float p_energy);
	static float voxel_gi_get_energy(RID p_voxel_gi);

	static void voxel_gi_set_baked_exposure_normalization(RID p_voxel_gi, float p_baked_exposure);
	static float voxel_gi_get_baked_exposure_normalization(RID p_voxel_gi);

	static void voxel_gi_set_bias(RID p_voxel_gi, float p_bias);
	static float voxel_gi_get_bias(RID p_voxel_gi);

	static void voxel_gi_set_normal_bias(RID p_voxel_gi, float p_range);
	static float voxel_gi_get_normal_bias(RID p_voxel_gi);

	static void voxel_gi_set_interior(RID p_voxel_gi, bool p_enable);
	static bool voxel_gi_is_interior(RID p_voxel_gi);

	static void voxel_gi_set_use_two_bounces(RID p_voxel_gi, bool p_enable);
	static bool voxel_gi_is_using_two_bounces(RID p_voxel_gi);

	static uint32_t voxel_gi_get_version(RID p_probe);
	static uint32_t voxel_gi_get_data_version(RID p_probe);

	static RID voxel_gi_get_octree_buffer(RID p_voxel_gi);
	static RID voxel_gi_get_data_buffer(RID p_voxel_gi);

	static RID voxel_gi_get_sdf_texture(RID p_voxel_gi);

	static Dependency* voxel_gi_get_dependency(RID p_voxel_gi);

	/* VOXEL_GI INSTANCE */

	static _FORCE_INLINE_ RID voxel_gi_instance_get_texture(RID p_probe)
	{
		VoxelGIInstance* voxel_gi = voxel_gi_instance_owner.get_or_null(p_probe);
		ERR_FAIL_NULL_V(voxel_gi, RID());
		return voxel_gi->texture;
	}

	static _FORCE_INLINE_ void voxel_gi_instance_set_render_index(RID p_probe, uint32_t p_index)
	{
		VoxelGIInstance* voxel_gi = voxel_gi_instance_owner.get_or_null(p_probe);
		ERR_FAIL_NULL(voxel_gi);

		voxel_gi->render_index = p_index;
	}

	static bool voxel_gi_instance_owns(RID p_rid) { return voxel_gi_instance_owner.owns(p_rid); }

	static void voxel_gi_instance_free(RID p_rid);

	static inline RSE::VoxelGIQuality voxel_gi_quality = RSE::VOXEL_GI_QUALITY_LOW;

	/* SDFGI */

	class SDFGI final : public RefCounted
	{
	public:
		enum
		{
			MAX_CASCADES = 8,
			CASCADE_SIZE = 128,
			PROBE_DIVISOR = 16,
			ANISOTROPY_SIZE = 6,
			MAX_DYNAMIC_LIGHTS = 128,
			MAX_STATIC_LIGHTS = 1024,
			LIGHTPROBE_OCT_SIZE = 6,
			SH_SIZE = 16
		};

		struct Cascade
		{
			struct UBO
			{
				float offset[3];
				float to_cell;
				int32_t probe_offset[3];
				uint32_t pad;
				float pad2[4];
			};

			RID sdf_tex;
			RID light_tex;
			RID light_aniso_0_tex;
			RID light_aniso_1_tex;

			RID light_data;
			RID light_aniso_0_data;
			RID light_aniso_1_data;


			RID solid_cell_dispatch_buffer_storage;
			RID solid_cell_dispatch_buffer_call;
			RID solid_cell_buffer;

			RID lightprobe_history_tex;
			RID lightprobe_average_tex;

			float cell_size;
			Vector3i position;

			static const Vector3i DIRTY_ALL;
			Vector3i dirty_regions;

			RID sdf_store_uniform_set;
			RID sdf_direct_light_static_uniform_set;
			RID sdf_direct_light_dynamic_uniform_set;
			RID scroll_uniform_set;
			RID scroll_occlusion_uniform_set;
			RID integrate_uniform_set;
			RID lights_buffer;

			float baked_exposure_normalization = 1.0;

			bool all_dynamic_lights_dirty = true;
		};

		RID render_albedo;
		RID render_emission;
		RID render_emission_aniso;
		RID render_occlusion[8];
		RID render_geom_facing;

		RID render_sdf[2];
		RID render_sdf_half[2];

		RID sdf_initialize_uniform_set;
		RID sdf_initialize_half_uniform_set;
		RID jump_flood_uniform_set[2];
		RID jump_flood_half_uniform_set[2];
		RID sdf_upscale_uniform_set;
		int upscale_jfa_uniform_set_index;
		RID occlusion_uniform_set;

		uint32_t cascade_size = 128;

		LocalVector<Cascade> cascades;

		RID lightprobe_texture;
		RID lightprobe_data;
		RID occlusion_texture;
		RID occlusion_data;
		RID ambient_texture;

		RID lightprobe_history_scroll;
		RID lightprobe_average_scroll;

		uint32_t history_size = 0;
		float solid_cell_ratio = 0;
		uint32_t solid_cell_count = 0;

		int num_cascades = 6;
		float min_cell_size = 0;
		uint32_t probe_axis_count = 0;

		RID debug_uniform_set[RendererSceneRender::MAX_RENDER_VIEWS];
		RID debug_probes_scene_data_ubo;
		RID debug_probes_uniform_set;
		RID cascades_ubo;

		bool uses_occlusion = false;
		float bounce_feedback = 0.5;
		bool reads_sky = true;
		float energy = 1.0;
		float normal_bias = 1.1;
		float probe_bias = 1.1;
		RSE::EnvironmentSDFGIYScale y_scale_mode = RSE::ENV_SDFGI_Y_SCALE_75_PERCENT;

		float y_mult = 1.0;

		uint32_t version = 0;
		uint32_t render_pass = 0;

		int32_t cascade_dynamic_light_count[SDFGI::MAX_CASCADES];
		RID integrate_sky_uniform_set;

		void configure(RenderSceneBuffersRD* p_render_buffers) {}

		void free_data();
		~SDFGI();

		void create(RID p_env, const Vector3& p_world_position, uint32_t p_requested_history_size);
		void update(RID p_env, const Vector3& p_world_position);
		void update_light();
		void update_probes(RID p_env, RendererRD::SkyRD::Sky* p_sky);
		void store_probes();
		int get_pending_region_data(
			int p_region, Vector3i& r_local_offset, Vector3i& r_local_size, AABB& r_bounds) const;
		void update_cascades();

		void debug_draw(uint32_t p_view_count, const Projection* p_projections,
			const Transform3D& p_transform, int p_width, int p_height, RID p_render_target,
			RID p_texture, const Vector<RID>& p_texture_views);
		void debug_probes(RID p_framebuffer, const uint32_t p_view_count,
			const Projection* p_camera_with_transforms);

		void pre_process_gi(const Transform3D& p_transform, RenderDataRD* p_render_data);
		void render_region(Ref<RenderSceneBuffersRD> p_render_buffers, int p_region,
			const PagedArray<RenderGeometryInstance*>& p_instances, float p_exposure_normalization);
		void render_static_lights(RenderDataRD* p_render_data,
			Ref<RenderSceneBuffersRD> p_render_buffers, uint32_t p_cascade_count,
			const uint32_t* p_cascade_indices,
			const PagedArray<RID>* p_positional_light_cull_result);
	};

	static inline RSE::EnvironmentSDFGIRayCount sdfgi_ray_count = RSE::ENV_SDFGI_RAY_COUNT_16;
	static inline RSE::EnvironmentSDFGIFramesToConverge sdfgi_frames_to_converge =
		RSE::ENV_SDFGI_CONVERGE_IN_30_FRAMES;
	static inline RSE::EnvironmentSDFGIFramesToUpdateLight sdfgi_frames_to_update_light =
		RSE::ENV_SDFGI_UPDATE_LIGHT_IN_4_FRAMES;

	static inline float sdfgi_solid_cell_ratio = 0.25;
	static inline Vector3 sdfgi_debug_probe_pos;
	static inline Vector3 sdfgi_debug_probe_dir;
	static inline bool sdfgi_debug_probe_enabled = false;
	static inline Vector3i sdfgi_debug_probe_index;
	static inline uint32_t sdfgi_current_version = 0;

	/* SDFGI UPDATE */

	static int sdfgi_get_lightprobe_octahedron_size() { return SDFGI::LIGHTPROBE_OCT_SIZE; }

static void sdfgi_reset();

	struct SDFGIData
	{
		float grid_size[3];
		uint32_t max_cascades;

		uint32_t use_occlusion;
		int32_t probe_axis_size;
		float probe_to_uvw;
		float normal_bias;

		float lightprobe_tex_pixel_size[3];
		float energy;

		float lightprobe_uv_offset[3];
		float y_mult;

		float occlusion_clamp[3];
		uint32_t pad3;

		float occlusion_renormalize[3];
		uint32_t pad4;

		float cascade_probe_size[3];
		uint32_t pad5;

		struct ProbeCascadeData
		{
			float position[3];
			float to_probe;
			int32_t probe_world_offset[3];
			float to_cell;
			float pad[3];
			float exposure_normalization;
		};

		ProbeCascadeData cascades[SDFGI::MAX_CASCADES];
	};

	struct VoxelGIData
	{
		float xform[16];
		float bounds[3];
		float dynamic_range;

		float bias;
		float normal_bias;
		uint32_t blend_ambient;
		uint32_t mipmaps;

		float pad[3];
		float exposure_normalization;
	};



	static inline RID sdfgi_ubo;

	enum Group
	{
		GROUP_NORMAL,
		GROUP_VRS,
	};

	enum Mode
	{
		MODE_VOXEL_GI,
		MODE_VOXEL_GI_WITHOUT_SAMPLER,
		MODE_SDFGI,
		MODE_COMBINED,
		MODE_COMBINED_WITHOUT_SAMPLER,
		MODE_MAX
	};

	enum ShaderSpecializations
	{
		SHADER_SPECIALIZATION_HALF_RES = 1 << 0,
		SHADER_SPECIALIZATION_USE_FULL_PROJECTION_MATRIX = 1 << 1,
		SHADER_SPECIALIZATION_USE_VRS = 1 << 2,
		SHADER_SPECIALIZATION_VARIATIONS = 8,
	};

	static inline RID default_voxel_gi_buffer;

	static inline bool half_resolution = false;
	static inline ShaderRD shader{GiShaderRD()};
	static inline RID shader_version;
	static inline PipelineDeferredRD pipelines[SHADER_SPECIALIZATION_VARIATIONS][MODE_MAX];

	static void initialize(RendererRD::SkyRD* p_sky = nullptr);
	// static void initialize();
	static void finalize();

	static void init(RendererRD::SkyRD* p_sky);
	static void free();

	static Ref<SDFGI> create_sdfgi(
		RID p_env, const Vector3& p_world_position, uint32_t p_requested_history_size);

	static void setup_voxel_gi_instances(RenderDataRD* p_render_data,
		Ref<RenderSceneBuffersRD> p_render_buffers, const Transform3D& p_transform,
		const PagedArray<RID>& p_voxel_gi_instances, uint32_t& r_voxel_gi_instances_used);
	static void process_gi(Ref<RenderSceneBuffersRD> p_render_buffers,
		const RID* p_normal_roughness_slices, RID p_voxel_gi_buffer, RID p_environment,
		uint32_t p_view_count, const Projection* p_projections, const Vector3* p_eye_offsets,
		const Transform3D& p_cam_transform, const PagedArray<RID>& p_voxel_gi_instances);

	static RID voxel_gi_instance_create(RID p_base);
	static void voxel_gi_instance_set_transform_to_data(RID p_probe, const Transform3D& p_xform);
	static bool voxel_gi_needs_update(RID p_probe);
	static void voxel_gi_update(RID p_probe, bool p_update_light_instances,
		const Vector<RID>& p_light_instances,
		const PagedArray<RenderGeometryInstance*>& p_dynamic_objects);
	static void debug_voxel_gi(RID p_voxel_gi, RD::DrawListID p_draw_list, RID p_framebuffer,
		const Projection& p_camera_with_transform, bool p_lighting, bool p_emission, float p_alpha);

	static void enable_vrs_shader_group();
};

} // namespace RendererRD

#define RB_SCOPE_FOG SNAME("Fog")

class ClusterBuilderRD;

namespace RendererRD
{

class Fog final
{
public:
	Fog() = delete;
	~Fog() = delete;
	Fog(const Fog&) = delete;
	Fog& operator=(const Fog&) = delete;

	/* FOG VOLUMES */

	using FogVolume = Pair<Pair<RID, Vector3>, Pair<RSE::FogVolumeShape, Dependency>>;

	using FogVolumeInstance = Pair<Pair<RID, Transform3D>, bool>;

	/* Volumetric Fog */
	enum ShaderGroup
	{
		SHADER_GROUP_BASE,
		SHADER_GROUP_NO_ATOMICS,
		SHADER_GROUP_VULKAN_MEMORY_MODEL,
		SHADER_GROUP_VULKAN_MEMORY_MODEL_NO_ATOMICS,
	};

	enum FogSet
	{
		FOG_SET_BASE,
		FOG_SET_UNIFORMS,
		FOG_SET_MATERIAL,
		FOG_SET_MAX,
	};

	enum
	{
		VOLUMETRIC_FOG_PROCESS_SHADER_DENSITY,
		VOLUMETRIC_FOG_PROCESS_SHADER_DENSITY_WITH_SDFGI,
		VOLUMETRIC_FOG_PROCESS_SHADER_FILTER,
		VOLUMETRIC_FOG_PROCESS_SHADER_FOG,
		VOLUMETRIC_FOG_PROCESS_SHADER_COPY,
		VOLUMETRIC_FOG_PROCESS_SHADER_MAX,
	};

	static inline ShaderCompiler volumetric_fog_compiler;
	static inline ShaderRD volumetric_fog_shader{VolumetricFogShaderRD()};
	static inline RID volumetric_fog_volume_ubo;
	static inline RID volumetric_fog_default_shader;
	static inline RID volumetric_fog_default_material;
	static inline RID volumetric_fog_default_shader_rd;
	static inline RID volumetric_fog_base_uniform_set;
	static inline RID volumetric_fog_params_ubo;
	static inline ShaderRD volumetric_fog_process_shader{VolumetricFogProcessShaderRD()};
	static inline RID volumetric_fog_process_shader_version;
	static inline PipelineDeferredRD volumetric_fog_process_pipelines[VOLUMETRIC_FOG_PROCESS_SHADER_MAX];

	using FogShaderData = RendererRD::MaterialStorage::ShaderData;

	using FogMaterialData = RendererRD::MaterialStorage::TypedMaterialData<FogShaderData>;

	/* Volumetric FOG Render Buffer Data */
	class VolumetricFog final : public RefCounted
	{
	public:
		enum
		{
			MAX_TEMPORAL_FRAMES = 16
		};

		uint32_t width = 0;
		uint32_t height = 0;
		uint32_t depth = 0;

		float length;
		float spread;

		RID light_density_map;
		RID prev_light_density_map;
		RID fog_map;
		RID density_map;
		RID light_map;
		RID emissive_map;

		RID fog_uniform_set;
		RID copy_uniform_set;

		RID gi_dependent_sets_process_uniform_set_density;
		RID gi_dependent_sets_process_uniform_set;
		RID gi_dependent_sets_process_uniform_set2;

		RID sdfgi_uniform_set;
		RID sky_uniform_set;

		int last_shadow_filter = -1;

		RDC::UniformType atomic_type = RDC::UNIFORM_TYPE_IMAGE;

		void configure(RenderSceneBuffersRD* p_render_buffers) {}

		void free_data() {}

		bool sync_gi_dependent_sets_validity(bool p_ensure_freed = false);

		void init(const Vector3i& fog_size, RID p_sky_shader);
		~VolumetricFog();
	};

	using VolumetricFogSettings = std::tuple<Vector2i, double, bool, uint32_t, bool, RID, RID, RID, RID, RID, RID, RID, RID, RID, Ref<VolumetricFog>, ClusterBuilderRD*, Ref<GI::SDFGI>, Ref<GI::RenderBuffersGI>, RID, SkyRD*>;

private:
	static inline bool _initialized = false;

	static int _get_fog_shader_group();
	static int _get_fog_variant();
	static int _get_fog_process_variant(int p_idx);

	/* FOG VOLUMES */

	static inline RID_Owner<FogVolume, true> fog_volume_owner;
	static inline RID_Owner<FogVolumeInstance> fog_volume_instance_owner;

	static constexpr int SAMPLERS_BINDING_FIRST_INDEX = 3;


	static Vector3i _point_get_position_in_froxel_volume(const Vector3& p_point, float fog_end,
		const Vector2& fog_near_size, const Vector2& fog_far_size,
		float volumetric_fog_detail_spread, const Vector3& fog_size,
		const Transform3D& p_cam_transform);

	static RendererRD::MaterialStorage::ShaderData* _create_fog_shader_func();
	static RendererRD::MaterialStorage::ShaderData* _create_fog_shader_funcs();

	static RendererRD::MaterialStorage::MaterialData* _create_fog_material_func(
		FogShaderData* p_shader);
	static RendererRD::MaterialStorage::MaterialData* _create_fog_material_funcs(
		RendererRD::MaterialStorage::ShaderData* p_shader);

public:
	static void initialize();
	static void finalize();

	static bool is_initialized() { return _initialized; }

	static bool free(RID p_rid);

	/* FOG VOLUMES */

	static bool owns_fog_volume(RID p_rid)
	{
		if (!_initialized) {
			return false;
		}
		return fog_volume_owner.owns(p_rid);
	}

	static RID fog_volume_allocate();
	static void fog_volume_initialize(RID p_rid);
	static void fog_volume_free(RID p_rid);
	static Dependency* fog_volume_get_dependency(RID p_fog_volume);

	static void fog_volume_set_shape(RID p_fog_volume, RSE::FogVolumeShape p_shape);
	static void fog_volume_set_size(RID p_fog_volume, const Vector3& p_size);
	static void fog_volume_set_material(RID p_fog_volume, RID p_material);
	static RSE::FogVolumeShape fog_volume_get_shape(RID p_fog_volume);
	static RID fog_volume_get_material(RID p_fog_volume);
	static AABB fog_volume_get_aabb(RID p_fog_volume);
	static Vector3 fog_volume_get_size(RID p_fog_volume);

	/* FOG VOLUMES INSTANCE */

	static bool owns_fog_volume_instance(RID p_rid)
	{
		if (!_initialized) {
			return false;
		}
		return fog_volume_instance_owner.owns(p_rid);
	}

	static RID fog_volume_instance_create(RID p_fog_volume);
	static void fog_instance_free(RID p_rid);

	static void fog_volume_instance_set_transform(
		RID p_fog_volume_instance, const Transform3D& p_transform)
	{
		Fog::FogVolumeInstance* fvi = fog_volume_instance_owner.get_or_null(p_fog_volume_instance);
		ERR_FAIL_NULL(fvi);
		fvi->first.second = p_transform;
	}

	static void fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active)
	{
		Fog::FogVolumeInstance* fvi = fog_volume_instance_owner.get_or_null(p_fog_volume_instance);
		ERR_FAIL_NULL(fvi);
		fvi->second = p_active;
	}

	static RID fog_volume_instance_get_volume(RID p_fog_volume_instance)
	{
		Fog::FogVolumeInstance* fvi = fog_volume_instance_owner.get_or_null(p_fog_volume_instance);
		ERR_FAIL_NULL_V(fvi, RID());
		return fvi->first.first;
	}

	static Vector3 fog_volume_instance_get_position(RID p_fog_volume_instance)
	{
		Fog::FogVolumeInstance* fvi = fog_volume_instance_owner.get_or_null(p_fog_volume_instance);
		ERR_FAIL_NULL_V(fvi, Vector3());
		return fvi->first.second.get_origin();
	}

	/* Volumetric FOG API */

	static void init_fog_shader(uint32_t p_max_directional_lights, int p_roughness_layers,
		bool p_is_using_radiance_octmap_array);
	static void free_fog_shader();

	static void volumetric_fog_update(const VolumetricFogSettings& p_settings,
		const Projection& p_cam_projection, const Transform3D& p_cam_transform,
		const Transform3D& p_prev_cam_inv_transform, RID p_shadow_atlas,
		int p_directional_light_count, bool p_use_directional_shadows, int p_positional_light_count,
		int p_voxel_gi_count, const PagedArray<RID>& p_fog_volumes);
};

} // namespace RendererRD

#include "core/io/ip.hh"

#include "core/io/ip.hh"

#include "main/splash.gen.h"

class RenderSceneBuffersRD;

namespace RendererRD
{

namespace CopyEffects
{
	enum RasterEffects
	{
		RASTER_EFFECT_COPY = 1 << 0,
		RASTER_EFFECT_GAUSSIAN_BLUR = 1 << 1,
		RASTER_EFFECT_OCTMAP = 1 << 2,
	};
	enum BlurRasterMode
	{
		BLUR_MIPMAP,
		BLUR_MODE_GAUSSIAN_BLUR,
		BLUR_MODE_GAUSSIAN_GLOW_GATHER,
		BLUR_MODE_GAUSSIAN_GLOW_DOWNSAMPLE,
		BLUR_MODE_GAUSSIAN_GLOW_UPSAMPLE,
		BLUR_MODE_COPY,
		BLUR_MODE_SET_COLOR,
		BLUR_MODE_MAX
	};

	enum
	{
		BLUR_FLAG_USE_ORTHOGONAL_PROJECTION = (1 << 1),
	};

	enum CopyMode
	{
		COPY_MODE_GAUSSIAN_COPY,
		COPY_MODE_GAUSSIAN_COPY_8BIT,
		COPY_MODE_GAUSSIAN_GLOW,
		COPY_MODE_GAUSSIAN_GLOW_AUTO_EXPOSURE,
		COPY_MODE_SIMPLY_COPY,
		COPY_MODE_SIMPLY_COPY_8BIT,
		COPY_MODE_SIMPLY_COPY_DEPTH,
		COPY_MODE_SET_COLOR,
		COPY_MODE_SET_COLOR_8BIT,
		COPY_MODE_MIPMAP,
		COPY_MODE_LINEARIZE_DEPTH,
		COPY_MODE_OCTMAP_TO_PANORAMA,
		COPY_MODE_OCTMAP_ARRAY_TO_PANORAMA,
		COPY_MODE_MAX,
	};

	enum
	{
		COPY_FLAG_HORIZONTAL = (1 << 0),
		COPY_FLAG_USE_COPY_SECTION = (1 << 1),
		COPY_FLAG_USE_ORTHOGONAL_PROJECTION = (1 << 2),
		COPY_FLAG_DOF_NEAR_FIRST_TAP = (1 << 3),
		COPY_FLAG_GLOW_FIRST_PASS = (1 << 4),
		COPY_FLAG_FLIP_Y = (1 << 5),
		COPY_FLAG_FORCE_LUMINANCE = (1 << 6),
		COPY_FLAG_ALL_SOURCE = (1 << 7),
		COPY_FLAG_ALPHA_TO_ONE = (1 << 8),
		COPY_FLAG_SANITIZE_INF_NAN = (1 << 9),
	};

	enum CopyToFBMode
	{
		COPY_TO_FB_COPY,
		COPY_TO_FB_COPY_PANORAMA_TO_DP,
		COPY_TO_FB_COPY2,
		COPY_TO_FB_SET_COLOR,
		COPY_TO_FB_MULTIVIEW,
		COPY_TO_FB_MULTIVIEW_WITH_DEPTH,
		COPY_TO_FB_MAX,
	};

	enum CopyToFBFlags
	{
		COPY_TO_FB_FLAG_FLIP_Y = (1 << 0),
		COPY_TO_FB_FLAG_USE_SECTION = (1 << 1),
		COPY_TO_FB_FLAG_FORCE_LUMINANCE = (1 << 2),
		COPY_TO_FB_FLAG_ALPHA_TO_ZERO = (1 << 3),
		COPY_TO_FB_FLAG_SRGB = (1 << 4),
		COPY_TO_FB_FLAG_ALPHA_TO_ONE = (1 << 5),
		COPY_TO_FB_FLAG_LINEAR = (1 << 6),
		COPY_TO_FB_FLAG_NORMAL = (1 << 7),
		COPY_TO_FB_FLAG_USE_SRC_SECTION = (1 << 8),
	};

	enum OctmapDownsamplerMode
	{
		DOWNSAMPLER_MODE_FLAG_RGB10_A2 = (1 << 0),
		DOWNSAMPLER_MODE_COMPUTE_MAX = (DOWNSAMPLER_MODE_FLAG_RGB10_A2 + 1),
		DOWNSAMPLER_MODE_RASTER_MAX = 1,
	};

	enum OctmapFilterMode
	{
		FILTER_MODE_FLAG_HIGH_QUALITY = (1 << 0),
		FILTER_MODE_FLAG_ARRAY = (1 << 1),
		FILTER_MODE_FLAG_RGB10_A2 = (1 << 2),
		FILTER_MODE_COMPUTE_MAX = ((FILTER_MODE_FLAG_HIGH_QUALITY | FILTER_MODE_FLAG_ARRAY | FILTER_MODE_FLAG_RGB10_A2) + 1),
		FILTER_MODE_RASTER_MAX = (FILTER_MODE_FLAG_HIGH_QUALITY + 1),
	};



	enum OctmapRoughnessMode
	{
		ROUGHNESS_MODE_RGBA16F,
		ROUGHNESS_MODE_RGB10_A2,
		ROUGHNESS_MODE_MAX,
	};

	enum SpecularMergeMode
	{
		SPECULAR_MERGE_ADD,
		SPECULAR_MERGE_SSR,
		SPECULAR_MERGE_ADDITIVE_ADD,
		SPECULAR_MERGE_ADDITIVE_SSR,
		SPECULAR_MERGE_ADD_MULTIVIEW,
		SPECULAR_MERGE_SSR_MULTIVIEW,
		SPECULAR_MERGE_ADDITIVE_ADD_MULTIVIEW,
		SPECULAR_MERGE_ADDITIVE_SSR_MULTIVIEW,
		SPECULAR_MERGE_MAX
	};

	struct Data
	{
		uint32_t raster_effects = 0;

		ShaderRD blur_raster_shader{BlurRasterShaderRD()};
		RID blur_raster_shader_version;
		PipelineCacheRD blur_raster_pipelines[BLUR_MODE_MAX];
		RID blur_raster_glow_sampler;

		ShaderRD copy_shader{CopyShaderRD()};
		RID copy_shader_version;
		PipelineDeferredRD copy_pipelines[COPY_MODE_MAX];

		ShaderRD copy_to_fb_shader{CopyToFbShaderRD()};
		RID copy_to_fb_shader_version;
		PipelineCacheRD copy_to_fb_pipelines[COPY_TO_FB_MAX];

		ShaderRD cube_to_dp_shader{CubeToDpShaderRD()};
		RID cube_to_dp_shader_version;
		PipelineCacheRD cube_to_dp_pipeline;

		ShaderRD cube_to_octmap_shader{CubeToOctmapShaderRD()};
		RID cube_to_octmap_shader_version;
		PipelineCacheRD cube_to_octmap_pipeline;

		ShaderRD octmap_downsampler_compute_shader{OctmapDownsamplerShaderRD()};
		ShaderRD octmap_downsampler_raster_shader{OctmapDownsamplerRasterShaderRD()};
		RID octmap_downsampler_shader_version;
		PipelineDeferredRD octmap_downsampler_compute_pipelines[DOWNSAMPLER_MODE_COMPUTE_MAX];
		PipelineCacheRD octmap_downsampler_raster_pipeline;

		ShaderRD filter_compute_shader{OctmapFilterShaderRD()};
		ShaderRD filter_raster_shader{OctmapFilterRasterShaderRD()};
		RID filter_shader_version;
		PipelineDeferredRD filter_compute_pipelines[FILTER_MODE_COMPUTE_MAX];
		PipelineCacheRD filter_raster_pipelines[FILTER_MODE_RASTER_MAX];
		RID filter_uniform_set;
		RID filter_coefficient_buffer;
		bool filter_use_high_quality = false;

		ShaderRD roughness_compute_shader{OctmapRoughnessShaderRD()};
		ShaderRD roughness_raster_shader{OctmapRoughnessRasterShaderRD()};
		RID roughness_shader_version;
		PipelineDeferredRD roughness_compute_pipelines[ROUGHNESS_MODE_MAX];
		PipelineCacheRD roughness_raster_pipeline;

		ShaderRD specular_merge_shader{SpecularMergeShaderRD()};
		RID specular_merge_shader_version;
		PipelineCacheRD specular_merge_pipelines[SPECULAR_MERGE_MAX];
	};

	inline Data* data = nullptr;
	void initialize(uint32_t p_raster_effects = 0);
	void finalize();
	inline bool is_initialized() { return data != nullptr; }

	inline uint32_t get_raster_effects() { return data ? data->raster_effects : 0; }

	void copy_to_rect(RID p_source_rd_texture, RID p_dest_texture, const Rect2i& p_rect,
		bool p_flip_y = false, bool p_force_luminance = false, bool p_all_source = false,
		bool p_8_bit_dst = false, bool p_alpha_to_one = false, bool p_sanitize_inf_nan = false);
	void copy_octmap_to_panorama(RID p_source_octmap, RID p_dest_panorama,
		const Size2i& p_panorama_size, float p_lod, bool p_is_array,
		const Size2& p_source_octmap_border_size);
	void copy_depth_to_rect(RID p_source_rd_texture, RID p_dest_framebuffer,
		const Rect2i& p_rect, bool p_flip_y = false);
	void copy_depth_to_rect_and_linearize(RID p_source_rd_texture, RID p_dest_texture,
		const Rect2i& p_rect, bool p_flip_y, float p_z_near, float p_z_far);
	void copy_to_fb_rect(RID p_source_rd_texture, RID p_dest_framebuffer,
		const Rect2i& p_rect, bool p_flip_y = false, bool p_force_luminance = false,
		bool p_alpha_to_zero = false, bool p_srgb = false, RID p_secondary = RID(),
		bool p_multiview = false, bool alpha_to_one = false, bool p_linear = false,
		bool p_normal = false, const Rect2& p_src_rect = Rect2(),
		float p_linear_luminance_multiplier = 1.0, bool p_bilinear_filtering = true);
	void copy_to_atlas_fb(RID p_source_rd_texture, RID p_dest_framebuffer,
		const Rect2& p_uv_rect, RD::DrawListID p_draw_list, bool p_flip_y = false,
		bool p_panorama = false);
	void copy_to_drawlist(RD::DrawListID p_draw_list, RD::FramebufferFormatID p_fb_format,
		RID p_source_rd_texture, bool p_linear = false, float p_linear_luminance_multiplier = 1.0);
	void copy_raster(RID p_source_texture, RID p_dest_framebuffer);

	void gaussian_blur(RID p_source_rd_texture, RID p_texture, const Rect2i& p_region,
		const Size2i& p_size, bool p_8bit_dst = false);
	void gaussian_blur_raster(
		RID p_source_rd_texture, RID p_dest_texture, const Rect2i& p_region, const Size2i& p_size);
	void gaussian_glow(RID p_source_rd_texture, RID p_back_texture, const Size2i& p_size,
		float p_strength = 1.0, bool p_first_pass = false, float p_luminance_cap = 16.0,
		float p_exposure = 1.0, float p_bloom = 0.0, float p_hdr_bleed_threshold = 1.0,
		float p_hdr_bleed_scale = 1.0, RID p_auto_exposure = RID(),
		float p_auto_exposure_scale = 1.0);
	void gaussian_glow_downsample_raster(RID p_source_rd_texture, RID p_dest_texture,
		float p_luminance_multiplier, const Size2i& p_size, float p_strength = 1.0,
		bool p_first_pass = false, float p_luminance_cap = 16.0, float p_exposure = 1.0,
		float p_bloom = 0.0, float p_hdr_bleed_threshold = 1.0, float p_hdr_bleed_scale = 1.0);
	void gaussian_glow_upsample_raster(RID p_source_rd_texture, RID p_dest_texture,
		RID p_blend_texture, float p_luminance_multiplier, const Size2i& p_source_size,
		const Size2i& p_dest_size, float p_level, float p_base_strength, bool p_use_debanding);

	void make_mipmap(RID p_source_rd_texture, RID p_dest_texture, const Size2i& p_size);
	void make_mipmap_raster(
		RID p_source_rd_texture, RID p_dest_texture, const Size2i& p_size);

	void set_color(
		RID p_dest_texture, const Color& p_color, const Rect2i& p_region, bool p_8bit_dst = false);
	void set_color_raster(RID p_dest_texture, const Color& p_color, const Rect2i& p_region);

	void copy_cubemap_to_dp(RID p_source_rd_texture, RID p_dst_framebuffer,
		const Rect2& p_rect, const Vector2& p_dst_size, float p_z_near, float p_z_far,
		bool p_dp_flip);
	void copy_cubemap_to_octmap(
		RID p_source_rd_texture, RID p_dst_framebuffer, float p_border_size);
	void octmap_downsample(
		RID p_source_octmap, RID p_dest_octmap, const Size2i& p_size, float p_border_size);
	void octmap_downsample_raster(
		RID p_source_octmap, RID p_dest_framebuffer, const Size2i& p_size, float p_border_size);
	void octmap_filter(RID p_source_octmap, const Vector<RID>& p_dest_octmap,
		bool p_use_array, float p_border_size);
	void octmap_filter_raster(
		RID p_source_octmap, RID p_dest_framebuffer, uint32_t p_mip_level, float p_border_size);
	void octmap_roughness(RID p_source_rd_texture, RID p_dest_texture,
		uint32_t p_sample_count, float p_roughness, uint32_t p_source_size, uint32_t p_dest_size,
		float p_border_size);
	void octmap_roughness_raster(RID p_source_rd_texture, RID p_dest_framebuffer,
		uint32_t p_sample_count, float p_roughness, uint32_t p_source_size, uint32_t p_dest_size,
		float p_border_size);

	void merge_specular(RID p_dest_framebuffer, RID p_specular, RID p_base,
		RID p_reflection, uint32_t p_view_count);
} // namespace CopyEffects

class Resolve final
{
private:
	bool prefer_raster_effects;

	enum ResolveMode
	{
		RESOLVE_MODE_GI,
		RESOLVE_MODE_GI_VOXEL_GI,
		RESOLVE_MODE_DEPTH,
		RESOLVE_MODE_MAX
	};

	ShaderRD resolve_shader{ResolveShaderRD()};
	RID resolve_shader_version;
	RID resolve_pipelines[RESOLVE_MODE_MAX];

	ShaderRD resolve_raster_shader{ResolveRasterShaderRD()};
	RID resolve_raster_shader_version;
	PipelineCacheRD resolve_raster_pipeline;

public:
	Resolve(bool p_prefer_raster_effects);
	~Resolve();

	void resolve_gi(RID p_source_depth, RID p_source_normal_roughness, RID p_source_voxel_gi,
		RID p_dest_depth, RID p_dest_normal_roughness, RID p_dest_voxel_gi, Vector2i p_screen_size,
		int p_samples);
	void resolve_depth(RID p_source_depth, RID p_dest_depth, Vector2i p_screen_size, int p_samples);
	void resolve_depth_raster(RID p_source_rd_texture, RID p_dest_framebuffer, int p_samples);
};

class MotionVectorsStore final
{
	ShaderRD motion_shader{MotionVectorsStoreShaderRD()};
	RID shader_version;
	RID pipeline;

public:
	MotionVectorsStore();
	~MotionVectorsStore();

	void process(Ref<RenderSceneBuffersRD> p_render_buffers, const Projection& p_current_projection,
		const Transform3D& p_current_transform, const Projection& p_previous_projection,
		const Transform3D& p_previous_transform);
};

} // namespace RendererRD

#include "core/io/ip.hh"

#include "main/splash.gen.h"

#define RB_LUMINANCE_BUFFERS SNAME("luminance_buffers")

#define RB_SCOPE_SMAA SNAME("rb_smaa")

#ifndef RB_EDGES
#define RB_EDGES SNAME("edges")
#endif
#define RB_BLEND SNAME("blend")
#define RB_STENCIL SNAME("stencil")

class RenderSceneBuffersRD;

namespace RendererRD
{

class BokehDOF final
{
private:
	bool prefer_raster_effects;

	enum BokehMode
	{
		BOKEH_GEN_BLUR_SIZE,
		BOKEH_GEN_BOKEH_BOX,
		BOKEH_GEN_BOKEH_BOX_NOWEIGHT,
		BOKEH_GEN_BOKEH_HEXAGONAL,
		BOKEH_GEN_BOKEH_HEXAGONAL_NOWEIGHT,
		BOKEH_GEN_BOKEH_CIRCULAR,
		BOKEH_COMPOSITE,
		BOKEH_MAX
	};

	ShaderRD compute_shader{BokehDofShaderRD()};
	ShaderRD raster_shader{BokehDofRasterShaderRD()};
	RID shader_version;
	PipelineDeferredRD compute_pipelines[BOKEH_MAX];
	PipelineCacheRD raster_pipelines[BOKEH_MAX];

public:
	using BokehBuffers = std::tuple<Size2i, RID, RID, RID, std::array<RID, 2>, RID, RID, std::array<RID, 2>, RID, std::array<RID, 4>>;

	BokehDOF(bool p_prefer_raster_effects);
	~BokehDOF();

	void bokeh_dof_compute(const BokehBuffers& p_buffers, RID p_camera_attributes,
		float p_cam_znear, float p_cam_zfar, bool p_cam_orthogonal);
	void bokeh_dof_raster(const BokehBuffers& p_buffers, RID p_camera_attributes, float p_cam_znear,
		float p_cam_zfar, bool p_cam_orthogonal);
};

class ToneMapper final
{
private:
	bool using_mobile_version = false;

	enum TonemapMode
	{
		TONEMAP_MODE_NORMAL,
		TONEMAP_MODE_BICUBIC_GLOW_FILTER,
		TONEMAP_MODE_1D_LUT,
		TONEMAP_MODE_BICUBIC_GLOW_FILTER_1D_LUT,

		TONEMAP_MODE_NORMAL_MULTIVIEW,
		TONEMAP_MODE_BICUBIC_GLOW_FILTER_MULTIVIEW,
		TONEMAP_MODE_1D_LUT_MULTIVIEW,
		TONEMAP_MODE_BICUBIC_GLOW_FILTER_1D_LUT_MULTIVIEW,

		TONEMAP_MODE_MAX
	};

	enum TonemapModeMobile
	{
		TONEMAP_MOBILE_MODE_NORMAL,
		TONEMAP_MOBILE_MODE_1D_LUT,
		TONEMAP_MOBILE_MODE_SUBPASS,
		TONEMAP_MOBILE_MODE_SUBPASS_1D_LUT,

		TONEMAP_MOBILE_MODE_NORMAL_MULTIVIEW,
		TONEMAP_MOBILE_MODE_1D_LUT_MULTIVIEW,
		TONEMAP_MOBILE_MODE_SUBPASS_MULTIVIEW,
		TONEMAP_MOBILE_MODE_SUBPASS_1D_LUT_MULTIVIEW,

		TONEMAP_MOBILE_MODE_MAX
	};

	enum Flags
	{
		TONEMAP_FLAG_USE_BCS = (1 << 0),
		TONEMAP_FLAG_USE_GLOW = (1 << 1),
		TONEMAP_FLAG_USE_AUTO_EXPOSURE = (1 << 2),
		TONEMAP_FLAG_USE_COLOR_CORRECTION = (1 << 3),
		TONEMAP_FLAG_USE_FXAA = (1 << 4),
		TONEMAP_FLAG_USE_8_BIT_DEBANDING = (1 << 5),
		TONEMAP_FLAG_CONVERT_TO_SRGB = (1 << 6),
	};

	enum FlagsMobile
	{
		TONEMAP_MOBILE_FLAG_USE_BCS = (1 << 0),
		TONEMAP_MOBILE_FLAG_USE_GLOW = (1 << 1),
		TONEMAP_MOBILE_FLAG_USE_GLOW_MAP = (1 << 2),
		TONEMAP_MOBILE_FLAG_USE_COLOR_CORRECTION = (1 << 3),
		TONEMAP_MOBILE_FLAG_USE_FXAA = (1 << 4),
		TONEMAP_MOBILE_FLAG_USE_8_BIT_DEBANDING = (1 << 5),
		TONEMAP_MOBILE_FLAG_USE_10_BIT_DEBANDING = (1 << 6),
		TONEMAP_MOBILE_FLAG_CONVERT_TO_SRGB = (1 << 7),

		TONEMAP_MOBILE_FLAG_TONEMAPPER_LINEAR = (1 << 8),
		TONEMAP_MOBILE_FLAG_TONEMAPPER_REINHARD = (1 << 9),
		TONEMAP_MOBILE_FLAG_TONEMAPPER_FILMIC = (1 << 10),
		TONEMAP_MOBILE_FLAG_TONEMAPPER_ACES = (1 << 11),
		TONEMAP_MOBILE_FLAG_TONEMAPPER_AGX = (1 << 12),

		TONEMAP_MOBILE_FLAG_GLOW_MODE_ADD = (1 << 13),
		TONEMAP_MOBILE_FLAG_GLOW_MODE_SCREEN = (1 << 14),
		TONEMAP_MOBILE_FLAG_GLOW_MODE_SOFTLIGHT = (1 << 15),
		TONEMAP_MOBILE_FLAG_GLOW_MODE_REPLACE = (1 << 16),
		TONEMAP_MOBILE_FLAG_GLOW_MODE_MIX = (1 << 17),
		TONEMAP_MOBILE_ADRENO_BUG = (1 << 18), // Needs to be last so we force the pipeline cache to
											   // specify specializations for all variants.
	};

	/* tonemap actually writes to a framebuffer, which is
	 * better to do using the raster pipeline rather than
	 * compute, as that framebuffer might be in different formats
	 */
	ShaderRD tonemap_shader{TonemapShaderRD()};
	RID tonemap_shader_version;
	PipelineCacheRD tonemap_pipelines[TONEMAP_MODE_MAX];

	ShaderRD tonemap_mobile_shader{TonemapMobileShaderRD()};
	RID tonemap_mobile_shader_version;
	PipelineCacheRD tonemap_mobile_pipelines[TONEMAP_MOBILE_MODE_MAX];

public:
	ToneMapper(bool p_use_mobile_version);
	~ToneMapper();

	enum DebandingMode
	{
		DEBANDING_MODE_DISABLED,
		DEBANDING_MODE_8_BIT,
		DEBANDING_MODE_10_BIT,
	};

	using TonemapSettings = std::tuple<bool, RSE::EnvironmentGlowBlendMode, float, float, std::array<float, 7>, Vector2i, bool, RID, RID, RSE::EnvironmentToneMapper, std::array<float, 4>, float, float, float, bool, float, RID, float, bool, float, float, float, bool, bool, RID, bool, DebandingMode, Vector2i, Vector2i, uint32_t, bool, bool>;
	static inline TonemapSettings make_tonemap_settings()
	{
		return TonemapSettings(false, RSE::ENV_GLOW_BLEND_MODE_SCREEN, 0.3f, 0.0f, {1.0f, 0.8f, 0.4f, 0.1f, 0.0f, 0.0f, 0.0f}, Vector2i(), false, RID(), RID(), RSE::ENV_TONE_MAPPER_LINEAR, {0.0f, 0.0f, 0.0f, 0.0f}, 1.0f, 1.0f, 1.0f, false, 0.5f, RID(), 1.0f, false, 1.0f, 1.0f, 1.0f, false, false, RID(), false, DEBANDING_MODE_DISABLED, Vector2i(), Vector2i(), 1, true, false);
	}

	void tonemapper(RID p_source_color, RID p_dst_framebuffer, const TonemapSettings& p_settings);
	void tonemapper_mobile(
		RID p_source_color, RID p_dst_framebuffer, const TonemapSettings& p_settings);
	void tonemapper_subpass(RD::DrawListID p_subpass_draw_list, RID p_source_color,
		RD::FramebufferFormatID p_dst_format_id, const TonemapSettings& p_settings);
};

class Luminance final
{
private:
	bool prefer_raster_effects;

	enum LuminanceReduceMode
	{
		LUMINANCE_REDUCE_READ,
		LUMINANCE_REDUCE,
		LUMINANCE_REDUCE_WRITE,
		LUMINANCE_REDUCE_MAX
	};


	ShaderRD luminance_reduce_shader{LuminanceReduceShaderRD()};
	RID luminance_reduce_shader_version;
	RID luminance_reduce_pipelines[LUMINANCE_REDUCE_MAX];

	enum LuminanceReduceRasterMode
	{
		LUMINANCE_REDUCE_FRAGMENT_FIRST,
		LUMINANCE_REDUCE_FRAGMENT,
		LUMINANCE_REDUCE_FRAGMENT_FINAL,
		LUMINANCE_REDUCE_FRAGMENT_MAX
	};


	ShaderRD luminance_reduce_raster_shader{LuminanceReduceRasterShaderRD()};
	RID luminance_reduce_raster_shader_version;
	PipelineCacheRD luminance_reduce_raster_pipelines[LUMINANCE_REDUCE_FRAGMENT_MAX];

public:
	class LuminanceBuffers final : public RefCounted
	{
	private:
		bool prefer_raster_effects;

	public:
		Vector<RID> reduce;
		RID current;

		void configure(RenderSceneBuffersRD* p_render_buffers);
		void free_data();

		void set_prefer_raster_effects(bool p_prefer_raster_effects);
	};

	Ref<LuminanceBuffers> get_luminance_buffers(Ref<RenderSceneBuffersRD> p_render_buffers);
	RID get_current_luminance_buffer(Ref<RenderSceneBuffersRD> p_render_buffers);
	void luminance_reduction(RID p_source_texture, const Size2i p_source_size,
		Ref<LuminanceBuffers> p_luminance_buffers, float p_min_luminance, float p_max_luminance,
		float p_adjust, bool p_set = false);

	Luminance(bool p_prefer_raster_effects);
	~Luminance();
};

class SMAA final
{
private:
	enum SMAAMode
	{
		SMAA_EDGE_DETECTION_COLOR,
		SMAA_WEIGHT_FULL,
		SMAA_BLENDING,
		SMAA_MAX,
	};

	enum SMAABlendFlags
	{
		SMAA_BLEND_FLAG_USE_8_BIT_DEBANDING = (1 << 0),
		SMAA_BLEND_FLAG_USE_10_BIT_DEBANDING = (1 << 1),
	};

	ShaderRD edge_shader{SmaaEdgeDetectionShaderRD()};
	RID edge_shader_version;
	ShaderRD weight_shader{SmaaWeightCalculationShaderRD()};
	RID weight_shader_version;
	ShaderRD blend_shader{SmaaBlendingShaderRD()};
	RID blend_shader_version;
	RID search_tex;
	RID area_tex;
	RDC::DataFormat stencil_format;
	PipelineCacheRD pipelines[SMAA_MAX];

	float edge_detection_threshold;

public:
	SMAA();
	~SMAA();

	void allocate_render_targets(Ref<RenderSceneBuffersRD> p_render_buffers);
	void process(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_source_color,
		RID p_dst_framebuffer, bool p_use_debanding);
};

class DebugEffects final
{
private:
	RD::VertexFormatID frustum_vertex_format;
	RID frustum_vertex_buffer;
	RID frustum_vertex_array;
	RID frustum_index_buffer;
	RID frustum_index_array;
	RID frustum_lines_buffer;
	RID frustum_lines_array;


	enum ShadowFrustumPipelines
	{
		SFP_TRANSPARENT,
		SFP_WIREFRAME,
		SFP_MAX
	};

	ShaderRD shadow_frustum_shader{ShadowFrustumShaderRD()};
	RID shadow_frustum_shader_version;
	PipelineCacheRD shadow_frustum_pipelines[SFP_MAX];

	ShaderRD motion_vectors_shader{MotionVectorsShaderRD()};
	RID motion_vectors_shader_version;
	PipelineCacheRD motion_vectors_pipeline;

	void _create_frustum_arrays();

public:
	DebugEffects();
	~DebugEffects();

	void draw_shadow_frustum(RID p_light, const Projection& p_cam_projection,
		const Transform3D& p_cam_transform, RID p_dest_fb, const Rect2 p_rect);
	void draw_motion_vectors(RID p_velocity, RID p_depth, RID p_dest_fb,
		const Projection& p_current_projection, const Transform3D& p_current_transform,
		const Projection& p_previous_projection, const Transform3D& p_previous_transform,
		Size2i p_resolution);
};

class VRS final
{
private:
	enum VRSMode
	{
		VRS_DEFAULT,
		VRS_MULTIVIEW,
		VRS_RG,
		VRS_RG_MULTIVIEW,
		VRS_MAX,
	};

	ShaderRD shader{VrsShaderRD()};
	RID shader_version;
	PipelineCacheRD pipelines[VRS_MAX];

public:
	VRS();
	~VRS();

	void copy_vrs(RID p_source_rd_texture, RID p_dest_framebuffer, bool p_multiview = false);

	Size2i get_vrs_texture_size(const Size2i p_base_size) const;
	void update_vrs_texture(RID p_vrs_fb, RID p_render_target);
};

} // namespace RendererRD

#include "main/splash.gen.h"

#define RB_SCOPE_SSLF SNAME("rb_sslf")
#define RB_SCOPE_SSDS SNAME("rb_ssds")
#define RB_SCOPE_SSIL SNAME("rb_ssil")
#define RB_SCOPE_SSAO SNAME("rb_ssao")
#define RB_SCOPE_SSR SNAME("rb_ssr")

#define RB_LINEAR_DEPTH SNAME("linear_depth")
#define RB_FINAL SNAME("final")
#define RB_LAST_FRAME SNAME("last_frame")
#define RB_DEINTERLEAVED SNAME("deinterleaved")
#define RB_DEINTERLEAVED_PONG SNAME("deinterleaved_pong")
#ifndef RB_EDGES
#define RB_EDGES SNAME("edges")
#endif
#define RB_IMPORTANCE_MAP SNAME("importance_map")
#define RB_IMPORTANCE_PONG SNAME("importance_pong")

#define RB_NORMAL_ROUGHNESS SNAME("normal_roughness")
#define RB_HIZ SNAME("hiz")
#define RB_SSR SNAME("ssr")
#define RB_MIP_LEVEL SNAME("mip_level")

class RenderSceneBuffersRD;

namespace RendererRD
{

namespace SSEffects
{

	void initialize();
	void finalize();

	/* Last Frame */

	void allocate_last_frame_buffer(
		Ref<RenderSceneBuffersRD> p_render_buffers, bool p_use_ssil, bool p_use_ssr);
	void copy_internal_texture_to_last_frame(Ref<RenderSceneBuffersRD> p_render_buffers);

	/* SS Downsampler */

	void downsample_depth(
		Ref<RenderSceneBuffersRD> p_render_buffers, uint32_t p_view, const Projection& p_projection);

	/* SSIL */
	void ssil_set_quality(RSE::EnvironmentSSILQuality p_quality, bool p_half_size,
		float p_adaptive_target, int p_blur_passes, float p_fadeout_from, float p_fadeout_to);

	using SSRenderBuffers = Pair<bool, Pair<Size2i, Size2i>>;

	void ssil_allocate_buffers(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRenderBuffers& p_ssil_buffers, const Size2i& p_full_screen_size);
	void screen_space_indirect_lighting(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRenderBuffers& p_ssil_buffers, uint32_t p_view, RID p_normal_buffer,
		const Projection& p_projection, const Projection& p_last_projection);

	/* SSAO */
	void ssao_set_quality(RSE::EnvironmentSSAOQuality p_quality, bool p_half_size,
		float p_adaptive_target, int p_blur_passes, float p_fadeout_from, float p_fadeout_to);

	void ssao_allocate_buffers(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRenderBuffers& p_ssao_buffers, const Size2i& p_full_screen_size);
	void generate_ssao(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRenderBuffers& p_ssao_buffers, uint32_t p_view, RID p_normal_buffer,
		const Projection& p_projection);

	/* Screen Space Reflection */
	void ssr_set_half_size(bool p_half_size);

	using SSRRenderBuffers = Pair<Size2i, Pair<uint32_t, bool>>;

	void ssr_allocate_buffers(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRRenderBuffers& p_ssr_buffers, const RDC::DataFormat p_color_format);
	void screen_space_reflection(Ref<RenderSceneBuffersRD> p_render_buffers,
		SSRRenderBuffers& p_ssr_buffers, const RID* p_normal_roughness_slices, int p_max_steps,
		float p_fade_in, float p_fade_out, float p_tolerance, const Projection* p_projections,
		const Projection* p_reprojections, const Vector3* p_eye_offsets);

	/* subsurface scattering */
	void sss_set_quality(RSE::SubSurfaceScatteringQuality p_quality);
	RSE::SubSurfaceScatteringQuality sss_get_quality();
	void sss_set_scale(float p_scale, float p_depth_scale);

	void sub_surface_scattering(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_diffuse,
		RID p_depth, const Projection& p_camera, const Size2i& p_screen_size);
	/* SS Downsampler */

	enum SSEffectsMode
	{
		SS_EFFECTS_DOWNSAMPLE,
		SS_EFFECTS_DOWNSAMPLE_HALF_RES,
		SS_EFFECTS_DOWNSAMPLE_MIPMAP,
		SS_EFFECTS_DOWNSAMPLE_MIPMAP_HALF_RES,
		SS_EFFECTS_DOWNSAMPLE_HALF,
		SS_EFFECTS_DOWNSAMPLE_HALF_RES_HALF,
		SS_EFFECTS_DOWNSAMPLE_FULL_MIPS,
		SS_EFFECTS_MAX
	};


	/* SSIL */

	enum SSILMode
	{
		SSIL_GATHER,
		SSIL_GATHER_BASE,
		SSIL_GATHER_ADAPTIVE,
		SSIL_GENERATE_IMPORTANCE_MAP,
		SSIL_PROCESS_IMPORTANCE_MAPA,
		SSIL_PROCESS_IMPORTANCE_MAPB,
		SSIL_BLUR_PASS,
		SSIL_BLUR_PASS_SMART,
		SSIL_BLUR_PASS_WIDE,
		SSIL_INTERLEAVE,
		SSIL_INTERLEAVE_SMART,
		SSIL_INTERLEAVE_HALF,
		SSIL_MAX
	};


	/* SSAO */

	enum SSAOMode
	{
		SSAO_GATHER,
		SSAO_GATHER_BASE,
		SSAO_GATHER_ADAPTIVE,
		SSAO_GENERATE_IMPORTANCE_MAP,
		SSAO_PROCESS_IMPORTANCE_MAPA,
		SSAO_PROCESS_IMPORTANCE_MAPB,
		SSAO_BLUR_PASS,
		SSAO_BLUR_PASS_SMART,
		SSAO_BLUR_PASS_WIDE,
		SSAO_INTERLEAVE,
		SSAO_INTERLEAVE_SMART,
		SSAO_INTERLEAVE_HALF,
		SSAO_MAX
	};


	/* Screen Space Reflection */

	enum ScreenSpaceReflectionDownsampleMode
	{
		SCREEN_SPACE_REFLECTION_DOWNSAMPLE_DEFAULT,
		SCREEN_SPACE_REFLECTION_DOWNSAMPLE_ODD_WIDTH,
		SCREEN_SPACE_REFLECTION_DOWNSAMPLE_ODD_HEIGHT,
		SCREEN_SPACE_REFLECTION_DOWNSAMPLE_ODD_WIDTH_AND_HEIGHT,
		SCREEN_SPACE_REFLECTION_DOWNSAMPLE_MAX
	};


	enum ScreenSpaceReflectionHizMode
	{
		SCREEN_SPACE_REFLECTION_HIZ_DEFAULT,
		SCREEN_SPACE_REFLECTION_HIZ_ODD_WIDTH,
		SCREEN_SPACE_REFLECTION_HIZ_ODD_HEIGHT,
		SCREEN_SPACE_REFLECTION_HIZ_ODD_WIDTH_AND_HEIGHT,
		SCREEN_SPACE_REFLECTION_HIZ_MAX
	};






	/* Subsurface scattering */

	enum SSSMode
	{
		SUBSURFACE_SCATTERING_MODE_LOW_QUALITY,
		SUBSURFACE_SCATTERING_MODE_MEDIUM_QUALITY,
		SUBSURFACE_SCATTERING_MODE_HIGH_QUALITY,
		SUBSURFACE_SCATTERING_MODE_MAX
	};

	struct Data
	{
		RSE::EnvironmentSSAOQuality ssao_quality = RSE::ENV_SSAO_QUALITY_MEDIUM;
		bool ssao_half_size = false;
		float ssao_adaptive_target = 0.5f;
		int ssao_blur_passes = 2;
		float ssao_fadeout_from = 50.0f;
		float ssao_fadeout_to = 300.0f;

		RSE::EnvironmentSSILQuality ssil_quality = RSE::ENV_SSIL_QUALITY_MEDIUM;
		bool ssil_half_size = false;
		float ssil_adaptive_target = 0.5f;
		int ssil_blur_passes = 4;
		float ssil_fadeout_from = 50.0f;
		float ssil_fadeout_to = 300.0f;

		bool ssr_half_size = false;

		RSE::SubSurfaceScatteringQuality sss_quality = RSE::SUB_SURFACE_SCATTERING_QUALITY_MEDIUM;
		float sss_scale = 0.05f;
		float sss_depth_scale = 0.01f;

		ShaderRD ss_effects_downsample_shader{SsEffectsDownsampleShaderRD()};
		RID ss_effects_downsample_shader_version;
		bool ss_effects_used_half_size_last_frame = false;
		bool ss_effects_used_mips_last_frame = false;
		bool ss_effects_used_full_mips_last_frame = false;
		RID ss_effects_gather_constants_buffer;
		RID ss_effects_mirror_sampler;
		PipelineDeferredRD ss_effects_pipelines[SS_EFFECTS_MAX];

		ShaderRD ssil_gather_shader{SsilShaderRD()};
		RID ssil_gather_shader_version;
		RID ssil_projection_uniform_buffer;
		ShaderRD ssil_importance_map_shader{SsilImportanceMapShaderRD()};
		RID ssil_importance_map_shader_version;
		RID ssil_importance_map_load_counter;
		RID ssil_counter_uniform_set;
		ShaderRD ssil_blur_shader{SsilBlurShaderRD()};
		RID ssil_blur_shader_version;
		ShaderRD ssil_interleave_shader{SsilInterleaveShaderRD()};
		RID ssil_interleave_shader_version;
		PipelineDeferredRD ssil_pipelines[SSIL_MAX];

		ShaderRD ssao_gather_shader{SsaoShaderRD()};
		RID ssao_gather_shader_version;
		ShaderRD ssao_importance_map_shader{SsaoImportanceMapShaderRD()};
		RID ssao_importance_map_shader_version;
		RID ssao_importance_map_load_counter;
		RID ssao_counter_uniform_set;
		ShaderRD ssao_blur_shader{SsaoBlurShaderRD()};
		RID ssao_blur_shader_version;
		ShaderRD ssao_interleave_shader{SsaoInterleaveShaderRD()};
		RID ssao_interleave_shader_version;
		PipelineDeferredRD ssao_pipelines[SSAO_MAX];

		ShaderRD ssr_downsample_shader{ScreenSpaceReflectionDownsampleShaderRD()};
		RID ssr_downsample_shader_version;
		PipelineDeferredRD ssr_downsample_pipelines[SCREEN_SPACE_REFLECTION_DOWNSAMPLE_MAX];
		ShaderRD ssr_hiz_shader{ScreenSpaceReflectionHizShaderRD()};
		RID ssr_hiz_shader_version;
		PipelineDeferredRD ssr_hiz_pipelines[SCREEN_SPACE_REFLECTION_HIZ_MAX];
		ShaderRD ssr_ssr_shader{ScreenSpaceReflectionShaderRD()};
		RID ssr_ssr_shader_version;
		PipelineDeferredRD ssr_ssr_pipeline;
		RID ssr_ubo;
		ShaderRD ssr_filter_shader{ScreenSpaceReflectionFilterShaderRD()};
		RID ssr_filter_shader_version;
		PipelineDeferredRD ssr_filter_pipeline;
		ShaderRD ssr_resolve_shader{ScreenSpaceReflectionResolveShaderRD()};
		RID ssr_resolve_shader_version;
		PipelineDeferredRD ssr_resolve_pipeline;

		ShaderRD sss_shader{SubsurfaceScatteringShaderRD()};
		RID sss_shader_version;
		PipelineDeferredRD sss_pipelines[SUBSURFACE_SCATTERING_MODE_MAX];
	};

	inline Data* data = nullptr;
	inline bool is_initialized() { return data != nullptr; }
} // namespace SSEffects

} // namespace RendererRD

#include "core/io/ip.hh"

#include "main/splash.gen.h"

#if defined(METAL_ENABLED) && !defined(VISIONOS_ENABLED)
#define METAL_MFXTEMPORAL_ENABLED
#endif

#ifdef METAL_ENABLED
#include "core/io/ip.hh"

namespace MTLFX
{
class SpatialScalerBase;
class TemporalScalerBase;
} // namespace MTLFX
#endif

// This flag doesn't actually control anything GCC specific in FSR2. It determines
// if symbols should be exported, which is not required for Godot.
#ifndef FFX_GCC
#define FFX_GCC
#endif

#include <thirdparty/amd-fsr2/ffx_fsr2.h>

#define FSR2_MAX_QUEUED_FRAMES (4)
#define FSR2_MAX_UNIFORM_BUFFERS (4)
#define FSR2_MAX_BUFFERED_DESCRIPTORS (FFX_FSR2_PASS_COUNT * FSR2_MAX_QUEUED_FRAMES)
#define FSR2_UBO_RING_BUFFER_SIZE (FSR2_MAX_BUFFERED_DESCRIPTORS * FSR2_MAX_UNIFORM_BUFFERS)

class RenderSceneBuffersRD;

namespace RendererRD
{

#ifdef METAL_ENABLED
using MFXSpatialContext = MTLFX::SpatialScalerBase;
#endif

/**
 * Plain C-style tagged spatial upscaler data type (replaces SpatialUpscaler / FSR /
 * MFXSpatialEffect virtual inheritance hierarchy).
 */
class SpatialUpscaler final
{
public:
	enum Kind
	{
		KIND_FSR = 0,
		KIND_METALFX = 1,
	};

	enum FSRShaderVariant
	{
		FSR_SHADER_VARIANT_NORMAL,
		FSR_SHADER_VARIANT_FALLBACK,
	};

	enum FSRUpscalePass
	{
		FSR_UPSCALE_PASS_EASU = 0,
		FSR_UPSCALE_PASS_RCAS = 1
	};

	// Plain C-style data record for FidelityFX Super Resolution 1.0 shader state (KIND_FSR).
	struct FSRData
	{
		ShaderRD fsr_shader{FsrUpscaleShaderRD()};
		RID shader_version;
		PipelineDeferredRD pipeline;
	};

#ifdef METAL_ENABLED
	using CreateParams = Pair<Pair<Vector2i, Vector2i>, Pair<RDD::DataFormat, RDD::DataFormat>>;

	// Plain C-style callback payload for MetalFX spatial upscaling command buffer dispatch.
	struct MetalFXCallbackArgs
	{
		SpatialUpscaler* upscaler = nullptr;
		MTLFX::SpatialScalerBase* scaler = nullptr;
		RDD::TextureID src_texture;
		RDD::TextureID dst_texture;
	};

	// Plain C-style data record for MetalFX spatial upscaler allocator state (KIND_METALFX).
	struct MetalFXData
	{
		PagedAllocator<MetalFXCallbackArgs, true, 16> args_allocator;
	};
#endif

private:
	Kind kind = KIND_FSR;
	FSRData* fsr_data = nullptr;
#ifdef METAL_ENABLED
	MetalFXData* metalfx_data = nullptr;

	static void _free_metalfx_callback_args(MetalFXCallbackArgs** p_args)
	{
		(*p_args)->upscaler->metalfx_data->args_allocator.free(*p_args);
		*p_args = nullptr;
	}

	static void _metalfx_callback(
		RDD* p_driver, RDD::CommandBufferID p_command_buffer, MetalFXCallbackArgs* p_userdata);
#endif

public:
	Kind get_kind() const { return kind; }
	const Span<char> get_label() const;
	void ensure_context(Ref<RenderSceneBuffersRD> p_render_buffers);
	void process(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_source_rd_texture,
		RID p_destination_texture);

#ifdef METAL_ENABLED
	MFXSpatialContext* create_context(CreateParams p_params) const;
#endif

	explicit SpatialUpscaler(Kind p_kind = KIND_FSR);
	~SpatialUpscaler();
};

class FSR2Context final
{
public:
	enum ResourceID : uint32_t
	{
		RESOURCE_ID_DYNAMIC = 0xFFFFFFFF
	};

	struct Scratch
	{
		LocalVector<RID> rids;
		LocalVector<LocalVector<RID>> mip_slice_rids;
		LocalVector<uint32_t> ids;
		LocalVector<FfxResourceDescription> descriptions;
		LocalVector<uint32_t> dynamic_list;
		LocalVector<uint32_t> free_list;
		LocalVector<FfxGpuJobDescription> gpu_jobs;
		RID ubo_ring_buffer[FSR2_UBO_RING_BUFFER_SIZE];
		uint32_t ubo_ring_buffer_index = 0;
		FfxDevice device = nullptr;

		uint32_t add_resource(
			RID p_rid, bool p_dynamic, uint32_t p_id, FfxResourceDescription p_description)
		{
			uint32_t ret_index;
			if (free_list.is_empty()) {
				ret_index = rids.size();
				uint32_t new_size = ret_index + 1;
				rids.resize(new_size);
				mip_slice_rids.resize(new_size);
				ids.resize(new_size);
				descriptions.resize(new_size);
			}
			else {
				uint32_t end_index = free_list.size() - 1;
				ret_index = free_list[end_index];
				free_list.resize(end_index);
			}

			rids[ret_index] = p_rid;
			mip_slice_rids[ret_index].clear();
			ids[ret_index] = p_id;
			descriptions[ret_index] = p_description;

			if (p_dynamic) {
				dynamic_list.push_back(ret_index);
			}

			return ret_index;
		}

		void remove_resource(uint32_t p_index)
		{
			DEV_ASSERT(p_index < rids.size());
			free_list.push_back(p_index);
			rids[p_index] = RID();
			mip_slice_rids[p_index].clear();
			ids[p_index] = 0;
			descriptions[p_index] = {};
			dynamic_list.erase(p_index);
		}
	};

	Scratch scratch;
	FfxFsr2Context fsr_context;
	FfxFsr2ContextDescription fsr_desc;

	~FSR2Context();
};

class FSR2Effect final
{
public:
	using Pass = std::tuple<ShaderRD*, RID, uint32_t, Vector<FfxResourceBinding>, Vector<FfxResourceBinding>, Vector<FfxResourceBinding>>;

	Pass passes[FFX_FSR2_PASS_COUNT];
	FfxDeviceCapabilities capabilities = {};
	RID point_clamp_sampler;
	RID linear_clamp_sampler;

	using Parameters = std::tuple<FSR2Context*, Size2i, RID, RID, RID, RID, RID, RID, float, float, float, Vector2, float, float, bool, Projection>;

	FSR2Effect();
	~FSR2Effect();
	FSR2Context* create_context(Size2i p_internal_size, Size2i p_target_size);
	void upscale(const Parameters& p_params);

private:
	ShaderRD shader_depth_clip{Fsr2DepthClipPassShaderRD()};
	ShaderRD shader_reconstruct_previous_depth{Fsr2ReconstructPreviousDepthPassShaderRD()};
	ShaderRD shader_lock{Fsr2LockPassShaderRD()};
	ShaderRD shader_accumulate{Fsr2AccumulatePassShaderRD()};
	ShaderRD shader_accumulate_sharpen{Fsr2AccumulatePassShaderRD()};
	ShaderRD shader_rcas{Fsr2RcasPassShaderRD()};
	ShaderRD shader_compute_luminance_pyramid{Fsr2ComputeLuminancePyramidPassShaderRD()};
	ShaderRD shader_autogen_reactive{Fsr2AutogenReactivePassShaderRD()};
	ShaderRD shader_tcr_autogen{Fsr2TcrAutogenPassShaderRD()};

};

class TAA final
{
public:
	TAA();
	~TAA();

	void process(Ref<RenderSceneBuffersRD> p_render_buffers, RDC::DataFormat p_format,
		float p_z_near, float p_z_far);

private:

	ShaderRD taa_shader{TaaResolveShaderRD()};
	RID shader_version;
	RID pipeline;

	void resolve(RID p_frame, RID p_temp, RID p_depth, RID p_velocity, RID p_prev_velocity,
		RID p_history, Size2 p_resolution, float p_z_near, float p_z_far);
};

#ifdef METAL_ENABLED

#ifdef METAL_MFXTEMPORAL_ENABLED

using MFXTemporalContext = MTLFX::TemporalScalerBase;

class MFXTemporalEffect final
{
	using CallbackArgs = std::tuple<MFXTemporalEffect*, MTLFX::TemporalScalerBase*, RDD::TextureID, RDD::TextureID, RDD::TextureID, RDD::TextureID, Vector2, RDD::TextureID, bool>;
	static void free_callback_args(CallbackArgs** p_args)
	{
		std::get<0>(**p_args)->args_allocator.free(*p_args);
		*p_args = nullptr;
	}

	PagedAllocator<CallbackArgs, true, 16> args_allocator;

	static void callback(
		RDD* p_driver, RDD::CommandBufferID p_command_buffer, CallbackArgs* p_userdata);

public:
	MFXTemporalEffect();
	~MFXTemporalEffect();

	using CreateParams = Pair<Pair<Pair<Vector2i, Vector2i>, Vector2>, std::array<RDD::DataFormat, 5>>;

	MFXTemporalContext* create_context(CreateParams p_params) const;

	using Params = std::tuple<RID, RID, RID, RID, RID, Vector2, bool>;

	void process(MFXTemporalContext* p_ctx, Params p_params);
};

#endif // METAL_MFXTEMPORAL_ENABLED

#endif // METAL_ENABLED

} // namespace RendererRD

#define RB_SCOPE_BUFFERS SNAME("render_buffers")
#define RB_SCOPE_VRS SNAME("VRS")

#define RB_TEXTURE SNAME("texture")
#define RB_TEX_COLOR SNAME("color")
#define RB_TEX_COLOR_MSAA SNAME("color_msaa")
#define RB_TEX_COLOR_UPSCALED SNAME("color_upscaled")
#define RB_TEX_COLOR_SUBSAMPLED SNAME("color_subsampled")
#define RB_TEX_COLOR_MSAA_SUBSAMPLED SNAME("color_msaa_subsampled")
#define RB_TEX_DEPTH SNAME("depth")
#define RB_TEX_DEPTH_MSAA SNAME("depth_msaa")
#define RB_TEX_DEPTH_SUBSAMPLED SNAME("depth_subsampled")
#define RB_TEX_DEPTH_MSAA_SUBSAMPLED SNAME("depth_msaa_subsampled")
#define RB_TEX_VELOCITY SNAME("velocity")
#define RB_TEX_VELOCITY_MSAA SNAME("velocity_msaa")

#define RB_TEX_BLUR_0 SNAME("blur_0")
#define RB_TEX_BLUR_1 SNAME("blur_1")

#define RB_TEX_BACK_COLOR SNAME("back_color")
#define RB_TEX_BACK_DEPTH SNAME("back_depth")

class RenderSceneBuffersRD : public RenderSceneBuffers
{
private:
	bool can_be_storage = true;
	bool force_hdr = false;
	uint32_t max_cluster_elements = 512;
	RDC::DataFormat preferred_data_format = RDC::DATA_FORMAT_MAX;
	RendererRD::VRS* vrs = nullptr;
	uint64_t auto_exposure_version = 1;
	RSE::ViewportVRSMode vrs_mode = RSE::VIEWPORT_VRS_DISABLED;

	// Our render target represents our final destination that we display on screen.
	RID render_target;
	Size2i target_size = Size2i(0, 0);
	uint32_t view_count = 1;

	// The internal size of the textures we render 3D to in case we render at a lower resolution and
	// upscale
	Size2i internal_size = Size2i(0, 0);
	RSE::ViewportScaling3DMode scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_OFF;
	float fsr_sharpness = 0.2f;
	float texture_mipmap_bias = 0.0f;
	RSE::ViewportAnisotropicFiltering anisotropic_filtering_level = RSE::VIEWPORT_ANISOTROPY_4X;

#ifdef METAL_ENABLED
	RendererRD::MFXSpatialContext* mfx_spatial_context = nullptr;
#endif

	// Aliasing settings
	RSE::ViewportMSAA msaa_3d = RSE::VIEWPORT_MSAA_DISABLED;
	RSE::ViewportScreenSpaceAA screen_space_aa = RSE::VIEWPORT_SCREEN_SPACE_AA_DISABLED;
	bool use_taa = false;
	bool use_debanding = false;
	RDC::TextureSamples texture_samples = RDC::TEXTURE_SAMPLES_1;

	// Named Textures

	using NTKey = Pair<String, String>;

	struct NTSliceKey
	{
		uint32_t layer;
		uint32_t layers;
		uint32_t mipmap;
		uint32_t mipmaps;
		RD::TextureView texture_view;

		bool operator==(const NTSliceKey& p_val) const
		{
			return (layer == p_val.layer) && (layers == p_val.layers) && (mipmap == p_val.mipmap) &&
				   (mipmaps == p_val.mipmaps) && (texture_view == p_val.texture_view);
		}

		static uint32_t hash(const NTSliceKey& p_val)
		{
			uint32_t h = hash_murmur3_one_32(p_val.layer);
			h = hash_murmur3_one_32(p_val.layers, h);
			h = hash_murmur3_one_32(p_val.mipmap, h);
			h = hash_murmur3_one_32(p_val.mipmaps, h);
			h = hash_murmur3_one_32(p_val.texture_view.format_override, h);
			h = hash_murmur3_one_32(p_val.texture_view.swizzle_r, h);
			h = hash_murmur3_one_32(p_val.texture_view.swizzle_g, h);
			h = hash_murmur3_one_32(p_val.texture_view.swizzle_b, h);
			h = hash_murmur3_one_32(p_val.texture_view.swizzle_a, h);
			return hash_fmix32(h);
		}

		NTSliceKey() {}

		NTSliceKey(uint32_t p_layer, uint32_t p_layers, uint32_t p_mipmap, uint32_t p_mipmaps,
			RD::TextureView p_texture_view)
		{
			layer = p_layer;
			layers = p_layers;
			mipmap = p_mipmap;
			mipmaps = p_mipmaps;
			texture_view = p_texture_view;
		}
	};

	using NamedTexture = Pair<Pair<RDC::TextureFormat, bool>, Pair<RID, Pair<HashMap<NTSliceKey, RID, NTSliceKey>, Vector<Size2i>>>>;

	mutable HashMap<NTKey, NamedTexture> named_textures;
	void update_sizes(NamedTexture& p_named_texture);
	void free_named_texture(NamedTexture& p_named_texture);

	using CustomDataEntry = Pair<Ref<RefCounted>, Pair<void (*)(RefCounted*, RenderSceneBuffersRD*), void (*)(RefCounted*)>>;

	// Data buffers
	mutable HashMap<String, CustomDataEntry> data_buffers;

	// Samplers.
	RendererRD::Samplers samplers;

	void update_samplers();

protected:

public:
	RenderSceneBuffersRD();
	virtual ~RenderSceneBuffersRD();

	// info from our renderer
	void set_can_be_storage(const bool p_can_be_storage) { can_be_storage = p_can_be_storage; }

	bool get_can_be_storage() const { return can_be_storage; }

	void set_max_cluster_elements(const uint32_t p_max_elements)
	{
		max_cluster_elements = p_max_elements;
	}

	uint32_t get_max_cluster_elements() { return max_cluster_elements; }

	void set_preferred_data_format(const RDC::DataFormat p_preferred_data_format)
	{
		preferred_data_format = p_preferred_data_format;
	}

	RDC::DataFormat get_preferred_data_format() const { return preferred_data_format; }

	RDC::DataFormat get_base_data_format() const
	{
		return force_hdr ? RDC::DATA_FORMAT_R16G16B16A16_SFLOAT : preferred_data_format;
	}

	float get_luminance_multiplier() const;

	void set_vrs(RendererRD::VRS* p_vrs) { vrs = p_vrs; }

	RSE::ViewportVRSMode get_vrs_mode() { return vrs_mode; }

	void cleanup();
	virtual void configure(const RenderSceneBuffersConfiguration* p_config) override;
	void configure_for_reflections(const Size2i p_reflection_size);
	virtual void set_fsr_sharpness(float p_fsr_sharpness) override;
	virtual void set_texture_mipmap_bias(float p_texture_mipmap_bias) override;
	virtual void set_anisotropic_filtering_level(
		RSE::ViewportAnisotropicFiltering p_anisotropic_filtering_level) override;
	virtual void set_use_debanding(bool p_use_debanding) override;

#ifdef METAL_ENABLED
	void ensure_mfx(RendererRD::SpatialUpscaler* p_effect);

	_FORCE_INLINE_ RendererRD::MFXSpatialContext* get_mfx_spatial_context() const
	{
		return mfx_spatial_context;
	}
#endif

	// Named Textures

	bool has_texture(const String& p_context, const String& p_texture_name) const;
	RID create_texture(const String& p_context, const String& p_texture_name,
		const RDC::DataFormat p_data_format, const uint32_t p_usage_bits,
		const RDC::TextureSamples p_texture_samples = RDC::TEXTURE_SAMPLES_1,
		const Size2i p_size = Size2i(0, 0), const uint32_t p_layers = 0,
		const uint32_t p_mipmaps = 1, bool p_unique = true, bool p_discardable = false);
	RID create_texture_from_format(const String& p_context, const String& p_texture_name,
		const RDC::TextureFormat& p_texture_format, RD::TextureView p_view = RD::TextureView(),
		bool p_unique = true);
	RID create_texture_view(const String& p_context, const String& p_texture_name,
		const String& p_view_name, RD::TextureView p_view = RD::TextureView());
	RID get_texture(const String& p_context, const String& p_texture_name) const;
	const RDC::TextureFormat get_texture_format(
		const String& p_context, const String& p_texture_name) const;
	RID get_texture_slice(const String& p_context, const String& p_texture_name,
		const uint32_t p_layer, const uint32_t p_mipmap, const uint32_t p_layers = 1,
		const uint32_t p_mipmaps = 1);
	RID get_texture_slice_view(const String& p_context, const String& p_texture_name,
		const uint32_t p_layer, const uint32_t p_mipmap, const uint32_t p_layers = 1,
		const uint32_t p_mipmaps = 1, RD::TextureView p_view = RD::TextureView());
	Size2i get_texture_slice_size(
		const String& p_context, const String& p_texture_name, const uint32_t p_mipmap);

	void clear_context(const String& p_context);

	// Allocate shared buffers
	void allocate_blur_textures();

	// Custom data
	bool has_custom_data(const String& p_name) const;

	template <typename T>
	void set_custom_data(const String& p_name, const Ref<T>& p_data)
	{
		static_assert(std::is_base_of_v<RefCounted, T>, "Custom data must inherit RefCounted.");
		if (p_data.is_valid()) {
			data_buffers[p_name] = {
				p_data,
				{+[](RefCounted* p_obj, RenderSceneBuffersRD* p_rb) {
					static_cast<T*>(p_obj)->configure(p_rb);
				},
				+[](RefCounted* p_obj) { static_cast<T*>(p_obj)->free_data(); }}};
		}
		else if (data_buffers.has(p_name)) {
			data_buffers.erase(p_name);
		}
	}

	Ref<RefCounted> get_custom_data(const String& p_name) const;

	// Getters

	_FORCE_INLINE_ RID get_render_target() const { return render_target; }

	_FORCE_INLINE_ uint32_t get_view_count() const { return view_count; }

	_FORCE_INLINE_ Size2i get_internal_size() const { return internal_size; }

	_FORCE_INLINE_ Size2i get_target_size() const { return target_size; }

	_FORCE_INLINE_ RSE::ViewportScaling3DMode get_scaling_3d_mode() const
	{
		return scaling_3d_mode;
	}

	_FORCE_INLINE_ float get_fsr_sharpness() const { return fsr_sharpness; }

	_FORCE_INLINE_ RSE::ViewportMSAA get_msaa_3d() const { return msaa_3d; }

	_FORCE_INLINE_ RDC::TextureSamples get_texture_samples() const { return texture_samples; }

	_FORCE_INLINE_ RSE::ViewportScreenSpaceAA get_screen_space_aa() const
	{
		return screen_space_aa;
	}

	_FORCE_INLINE_ bool get_use_taa() const { return use_taa; }

	_FORCE_INLINE_ bool get_use_debanding() const { return use_debanding; }

	uint64_t get_auto_exposure_version() const { return auto_exposure_version; }

	void set_auto_exposure_version(const uint64_t p_auto_exposure_version)
	{
		auto_exposure_version = p_auto_exposure_version;
	}

	// For our internal textures we provide some easy access methods.

	_FORCE_INLINE_ bool has_internal_texture() const
	{
		return has_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR);
	}

	_FORCE_INLINE_ RID get_internal_texture() const
	{
		return get_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR);
	}

	_FORCE_INLINE_ RID get_internal_texture(const uint32_t p_layer)
	{
		return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_COLOR, p_layer, 0);
	}

	_FORCE_INLINE_ RID get_internal_texture_reactive(const uint32_t p_layer)
	{
		RD::TextureView alpha_only_view;
		alpha_only_view.swizzle_r = RDC::TEXTURE_SWIZZLE_A;
		alpha_only_view.swizzle_g = RDC::TEXTURE_SWIZZLE_A;
		alpha_only_view.swizzle_b = RDC::TEXTURE_SWIZZLE_A;
		alpha_only_view.swizzle_a = RDC::TEXTURE_SWIZZLE_A;
		return get_texture_slice_view(
			RB_SCOPE_BUFFERS, RB_TEX_COLOR, p_layer, 0, 1, 1, alpha_only_view);
	}

	_FORCE_INLINE_ RID get_color_msaa() const
	{
		return get_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA);
	}

	_FORCE_INLINE_ RID get_color_msaa(uint32_t p_layer)
	{
		return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA, p_layer, 0);
	}

	bool has_depth_texture();
	RID get_depth_texture();
	RID get_depth_texture(const uint32_t p_layer);

	RID get_depth_msaa() const { return get_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA); }

	RID get_depth_msaa(uint32_t p_layer)
	{
		return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA, p_layer, 0);
	}

	RID get_color_subsampled();
	RID get_color_msaa_subsampled();
	RID get_depth_subsampled();
	RID get_depth_msaa_subsampled();

	// back buffer (color)
	RID get_back_buffer_texture() const
	{
		// Prefer returning the dedicated backbuffer color texture if it was created. Return the
		// reused blur texture otherwise.
		if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_COLOR)) {
			return get_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_COLOR);
		}
		else if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0)) {
			return get_texture(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0);
		}
		else {
			return RID();
		}
	}

	// Upscaled.
	void ensure_upscaled();

	_FORCE_INLINE_ bool has_upscaled_texture() const
	{
		return has_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_UPSCALED);
	}

	_FORCE_INLINE_ RID get_upscaled_texture() const
	{
		return get_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_UPSCALED);
	}

	_FORCE_INLINE_ RID get_upscaled_texture(const uint32_t p_layer)
	{
		return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_COLOR_UPSCALED, p_layer, 0);
	}

	// Velocity, currently only used by TAA (Clustered) but we'll be using this in other places soon
	// too.

	void ensure_velocity();
	bool has_velocity_buffer(bool p_has_msaa);
	RID get_velocity_buffer(bool p_get_msaa);
	RID get_velocity_buffer(bool p_get_msaa, uint32_t p_layer);

	RID get_velocity_depth_buffer();

	// Samplers adjusted with the mipmap bias that is best fit for the configuration of these render
	// buffers.

	_FORCE_INLINE_ RendererRD::Samplers get_samplers() const { return samplers; }

	_FORCE_INLINE_ static RDC::TextureSamples msaa_to_samples(RSE::ViewportMSAA p_msaa)
	{
		switch (p_msaa) {
		case RSE::VIEWPORT_MSAA_DISABLED:
			return RDC::TEXTURE_SAMPLES_1;
		case RSE::VIEWPORT_MSAA_2X:
			return RDC::TEXTURE_SAMPLES_2;
		case RSE::VIEWPORT_MSAA_4X:
			return RDC::TEXTURE_SAMPLES_4;
		case RSE::VIEWPORT_MSAA_8X:
			return RDC::TEXTURE_SAMPLES_8;
		default:
			DEV_ASSERT(false && "Unknown MSAA option.");
			return RDC::TEXTURE_SAMPLES_1;
		}
	}

	static uint32_t get_color_usage_bits(bool p_resolve, bool p_msaa, bool p_storage);
	static RDC::DataFormat get_depth_format(bool p_resolve, bool p_msaa, bool p_storage);
	static uint32_t get_depth_usage_bits(bool p_resolve, bool p_msaa, bool p_storage);
	static RDC::DataFormat get_velocity_format();
	static uint32_t get_velocity_usage_bits(bool p_resolve, bool p_msaa, bool p_storage);
	static RDC::DataFormat get_vrs_format();
	static uint32_t get_vrs_usage_bits();

private:

	// For color and depth as exposed to extensions:
	// - we need separately named functions to access the layer,
	// - we don't output an error for missing buffers but just return an empty RID.
	RID _get_color_texture(bool p_msaa = false)
	{
		if (p_msaa) {
			if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA)) {
				return get_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA);
			}
			else {
				return RID();
			}
		}
		else if (has_internal_texture()) {
			return get_internal_texture();
		}
		else {
			return RID();
		}
	}

	RID _get_color_layer(const uint32_t p_layer, bool p_msaa = false)
	{
		if (p_msaa) {
			if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA)) {
				return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA, p_layer, 0);
			}
			else {
				return RID();
			}
		}
		else if (has_internal_texture()) {
			return get_internal_texture(p_layer);
		}
		else {
			return RID();
		}
	}

	RID _get_depth_texture(bool p_msaa = false)
	{
		if (p_msaa) {
			if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA)) {
				return get_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA);
			}
			else {
				return RID();
			}
		}
		else if (has_depth_texture()) {
			return get_depth_texture();
		}
		else {
			return RID();
		}
	}

	RID _get_depth_layer(const uint32_t p_layer, bool p_msaa = false)
	{
		if (p_msaa) {
			if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA)) {
				return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA, p_layer, 0);
			}
			else {
				return RID();
			}
		}
		else if (has_depth_texture()) {
			return get_depth_texture(p_layer);
		}
		else {
			return RID();
		}
	}

	RID _get_velocity_texture(bool p_msaa = false)
	{
		if (has_velocity_buffer(p_msaa)) {
			return get_velocity_buffer(p_msaa);
		}
		else {
			return RID();
		}
	}

	RID _get_velocity_layer(const uint32_t p_layer, bool p_msaa = false)
	{
		if (has_velocity_buffer(p_msaa)) {
			return get_velocity_buffer(p_msaa, p_layer);
		}
		else {
			return RID();
		}
	}

public:
	using WeightBuffers = Pair<RID, RID>;

	// 2 full size, 2 half size
	WeightBuffers weight_buffers[4]; // Only used in raster
};

#include "core/io/ip.hh"

#include <cstdint>

class RendererSceneRenderRD;

namespace RendererRD
{

typedef int32_t ForwardID;

enum ForwardIDType
{
	FORWARD_ID_TYPE_OMNI_LIGHT,
	FORWARD_ID_TYPE_SPOT_LIGHT,
	FORWARD_ID_TYPE_REFLECTION_PROBE,
	FORWARD_ID_TYPE_DECAL,
	FORWARD_ID_TYPE_AREA_LIGHT,
	FORWARD_ID_MAX,
};

namespace ForwardIDStorage
{
using ForwardIDAllocator = Pair<LocalVector<bool>, Pair<LocalVector<uint8_t>, LocalVector<uint64_t>>>;

inline ForwardIDAllocator* allocators = nullptr;

void initialize();
void reset();
_FORCE_INLINE_ bool uses_forward_ids() { return allocators != nullptr; }
ForwardID allocate_forward_id(ForwardIDType p_type);
void free_forward_id(ForwardIDType p_type, ForwardID p_id);
void map_forward_id(ForwardIDType p_type, ForwardID p_id, uint32_t p_index, uint64_t p_last_pass);
} // namespace ForwardIDStorage

} // namespace RendererRD

class ClusterBuilderRD;
class ClusterBuilderSharedDataRD;
class RenderDataRD;

namespace RendererRD
{


class LightStorage
{
public:
	enum ShadowAtlastQuadrant : uint32_t
	{
		QUADRANT_SHIFT = 27,
		OMNI_LIGHT_FLAG = 1 << 26,
		SHADOW_INDEX_MASK = OMNI_LIGHT_FLAG - 1,
		SHADOW_INVALID = 0xFFFFFFFF
	};

	using Light = RendererLight;

	using RendererShadowTransform = std::tuple<Projection, Transform3D, float, float, float, float, float, Rect2, Vector2>;

	struct LightInstance
	{
		using ShadowTransform = RendererShadowTransform;

		RSE::LightType light_type = RSE::LIGHT_DIRECTIONAL;
		ShadowTransform shadow_transform[6];

		AABB aabb;
		RID self;
		RID light;
		Transform3D transform;

		Vector3 light_vector;
		Vector3 spot_vector;
		float linear_att = 0.0;

		uint64_t shadow_pass = 0;
		uint64_t last_scene_pass = 0;
		uint64_t last_scene_shadow_pass = 0;
		uint64_t last_pass = 0;
		uint32_t cull_mask = 0;
		uint32_t light_directional_index = 0;

		Rect2 directional_rect;
		HashSet<RID> shadow_atlases;
		ForwardID forward_id = -1;

		LightInstance() {}
	};

	struct LightData
	{
		float position[3];
		float inv_radius;
		float direction[3];
		float size;
		float color[3];
		float attenuation;
		float area_width[3];
		float inv_spot_attenuation;
		float area_height[3];
		float cos_spot_angle;
		float specular_amount;
		float shadow_opacity;
		float pad[2];
		float atlas_rect[4];
		float shadow_matrix[16];
		float shadow_bias;
		float shadow_normal_bias;
		float transmittance_bias;
		float soft_shadow_size;
		float soft_shadow_scale;
		uint32_t mask;
		float volumetric_fog_energy;
		uint32_t bake_mode;
		float projector_rect[4];
	};


	struct DirectionalLightData
	{
		float direction[3];
		float energy;
		float color[3];
		float size;
		float specular;
		uint32_t mask;
		float softshadow_angle;
		float soft_shadow_scale;
		uint32_t blend_splits;
		float shadow_opacity;
		float fade_from;
		float fade_to;
		uint32_t pad[2];
		uint32_t bake_mode;
		float volumetric_fog_energy;
		float shadow_bias[4];
		float shadow_normal_bias[4];
		float shadow_transmittance_bias[4];
		float shadow_z_range[4];
		float shadow_range_begin[4];
		float shadow_split_offsets[4];
		float shadow_matrices[4][16];
		float uv_scale1[2];
		float uv_scale2[2];
		float uv_scale3[2];
		float uv_scale4[2];
	};

	struct ReflectionProbe
	{
		RSE::ReflectionProbeUpdateMode update_mode = RSE::REFLECTION_PROBE_UPDATE_ONCE;
		float intensity = 1.0;
		float blend_distance = 1.0;
		RSE::ReflectionProbeAmbientMode ambient_mode = RSE::REFLECTION_PROBE_AMBIENT_ENVIRONMENT;
		Color ambient_color;
		float ambient_color_energy = 1.0;
		float max_distance = 0;
		Vector3 size = Vector3(20, 20, 20);
		Vector3 origin_offset;
		bool interior = false;
		bool box_projection = false;
		bool enable_shadows = false;
		uint32_t cull_mask = (1 << 20) - 1;
		uint32_t reflection_mask = (1 << 20) - 1;
		float mesh_lod_threshold = 0.01;
		float baked_exposure = 1.0;

		Dependency dependency;
	};

	using ReflectionAtlasReflection = Pair<RID, RendererRD::SkyRD::ReflectionData>;
	using ReflectionAtlas = std::tuple<int, int, int, float, bool, RID, RID, std::array<RID, 6>, std::array<RID, 6>, RID, RID, Vector<ReflectionAtlasReflection>, Ref<RenderSceneBuffersRD>, ClusterBuilderRD*>;

	using ReflectionProbeInstance = RendererReflectionProbeInstance;

	enum
	{
		REFLECTION_AMBIENT_DISABLED = 0,
		REFLECTION_AMBIENT_ENVIRONMENT = 1,
		REFLECTION_AMBIENT_COLOR = 2,
	};

	struct ReflectionData
	{
		float box_extents[3];
		float index;
		float box_offset[3];
		uint32_t mask;
		float ambient[3];
		float intensity;
		float blend_distance;
		uint32_t exterior;
		uint32_t box_project;
		uint32_t ambient_mode;
		float exposure_normalization;
		uint32_t pad0;
		uint32_t pad1;
		uint32_t pad2;
		float local_matrix[16];
	};


	using Lightmap = RendererLightmap;
	using LightmapInstance = RendererLightmapInstance;


	using ShadowAtlas = RendererShadowAtlasT<uint32_t>;

	using ShadowCubemap = Pair<RID, std::array<RID, 6>>;

	/* Static Storage State */
	static inline uint32_t max_cluster_elements = 512;
	static inline RID_Owner<Light, true> light_owner;
	static inline RID_Owner<LightInstance> light_instance_owner;

	static inline uint32_t max_lights = 0;
	static inline uint32_t omni_light_count = 0;
	static inline uint32_t spot_light_count = 0;
	static inline uint32_t area_light_count = 0;
	static inline LightData* omni_lights = nullptr;
	static inline LightData* spot_lights = nullptr;
	static inline LightData* area_lights = nullptr;
	static inline InstanceSort<LightInstance, Light>* omni_light_sort = nullptr;
	static inline InstanceSort<LightInstance, Light>* spot_light_sort = nullptr;
	static inline InstanceSort<LightInstance, Light>* area_light_sort = nullptr;
	static inline RID omni_light_buffer;
	static inline RID spot_light_buffer;
	static inline RID area_light_buffer;

	static inline uint32_t max_directional_lights = 0;
	static inline DirectionalLightData* directional_lights = nullptr;
	static inline RID directional_light_buffer;

	static inline RID_Owner<ReflectionProbe, true> reflection_probe_owner;
	static inline RID_Owner<ReflectionAtlas> reflection_atlas_owner;
	static inline RID_Owner<ReflectionProbeInstance> reflection_probe_instance_owner;

	static inline uint32_t max_reflections = 0;
	static inline uint32_t reflection_count = 0;
	static inline ReflectionData* reflections = nullptr;
	static inline InstanceSort<ReflectionProbeInstance>* reflection_sort = nullptr;
	static inline RID reflection_buffer;

	static inline bool using_lightmap_array = false;
	static inline Vector<RID> lightmap_textures;
	static inline uint64_t lightmap_array_version = 0;
	static inline float lightmap_probe_capture_update_speed = 4;
	static inline RID_Owner<Lightmap, true> lightmap_owner;
	static inline Vector<RID> shadowmask_textures;
	static inline RID_Owner<LightmapInstance> lightmap_instance_owner;

	static inline uint64_t shadow_atlas_realloc_tolerance_msec = 500;
	static inline RID_Owner<ShadowAtlas> shadow_atlas_owner;
	static inline RID directional_shadow_depth;
	static inline RID directional_shadow_fb;
	static inline int directional_shadow_light_count = 0;
	static inline int directional_shadow_size = 0;
	static inline bool directional_shadow_use_16_bits = true;
	static inline int directional_shadow_current_light = 0;
	static inline HashMap<int, ShadowCubemap> shadow_cubemaps;

	static inline bool shadow_cubemaps_used = false;
	static inline bool shadow_dual_paraboloid_used = false;

	/* Internal static helper functions */
	static ForwardIDType _light_type_to_forward_id_type(RSE::LightType p_type);
	static void _reflection_atlas_clear(ReflectionAtlas* p_reflection_atlas);
	static void _update_shadow_atlas(ShadowAtlas* shadow_atlas);
	static void _shadow_atlas_invalidate_shadow(RendererShadowAtlasShadow* p_shadow,
		RID p_atlas, ShadowAtlas* p_shadow_atlas, uint32_t p_quadrant, uint32_t p_shadow_idx);
	static bool _shadow_atlas_find_shadow(ShadowAtlas* shadow_atlas, int* p_in_quadrants,
		int p_quadrant_count, int p_current_subdiv, uint64_t p_tick, int& r_quadrant,
		int& r_shadow);
	static bool _shadow_atlas_find_omni_shadows(ShadowAtlas* shadow_atlas, int* p_in_quadrants,
		int p_quadrant_count, int p_current_subdiv, uint64_t p_tick, int& r_quadrant,
		int& r_shadow);
	static ShadowCubemap* _get_shadow_cubemap(int p_size);

public:
	LightStorage() = delete;
	LightStorage(const LightStorage&) = delete;
	LightStorage& operator=(const LightStorage&) = delete;
	~LightStorage() = delete;

	static void initialize();
    static void finalize();
	static bool free(RID p_rid);

	static void set_max_cluster_elements(const uint32_t p_max_cluster_elements)
	{
		max_cluster_elements = p_max_cluster_elements;
		set_max_reflection_probes(p_max_cluster_elements);
		set_max_lights(p_max_cluster_elements);
	}

	static uint32_t get_max_cluster_elements() { return max_cluster_elements; }

	/* Light API */
	static Light* get_light(RID p_rid) { return light_owner.get_or_null(p_rid); }

	static bool owns_light(RID p_rid) { return light_owner.owns(p_rid); }

	static void _light_initialize(RID p_rid, RSE::LightType p_type);

	static RID directional_light_allocate();
	static void directional_light_initialize(RID p_light);
	static RID omni_light_allocate();
	static void omni_light_initialize(RID p_light);
	static RID spot_light_allocate();
	static void spot_light_initialize(RID p_light);
	static RID area_light_allocate();
	static void area_light_initialize(RID p_light);

	static void light_free(RID p_rid);
	static void light_set_color(RID p_light, const Color& p_color);
	static void light_set_param(RID p_light, RSE::LightParam p_param, float p_value);
	static void light_set_shadow(RID p_light, bool p_enabled);
	static void light_set_projector(RID p_light, RID p_texture);
	static void light_set_negative(RID p_light, bool p_enable);
	static void light_set_cull_mask(RID p_light, uint32_t p_mask);
	static void light_set_distance_fade(
		RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length);
	static void light_set_reverse_cull_face_mode(RID p_light, bool p_enabled);
	static void light_set_shadow_caster_mask(RID p_light, uint32_t p_caster_mask);
	static uint32_t light_get_shadow_caster_mask(RID p_light);
	static void light_set_bake_mode(RID p_light, RSE::LightBakeMode p_bake_mode);
	static void light_set_max_sdfgi_cascade(RID p_light, uint32_t p_cascade);

	static void light_omni_set_shadow_mode(RID p_light, RSE::LightOmniShadowMode p_mode);
	static void light_directional_set_shadow_mode(
		RID p_light, RSE::LightDirectionalShadowMode p_mode);
	static void light_directional_set_blend_splits(RID p_light, bool p_enable);
	static bool light_directional_get_blend_splits(RID p_light);
	static void light_directional_set_sky_mode(RID p_light, RSE::LightDirectionalSkyMode p_mode);
	static RSE::LightDirectionalSkyMode light_directional_get_sky_mode(RID p_light);

	static RSE::LightDirectionalShadowMode light_directional_get_shadow_mode(RID p_light);
	static RSE::LightOmniShadowMode light_omni_get_shadow_mode(RID p_light);
	static void light_area_set_size(RID p_light, const Vector2& p_size);
	static Vector2 light_area_get_size(RID p_light);
	static void light_area_set_normalize_energy(RID p_light, bool p_enabled);
	static bool light_area_get_normalize_energy(RID p_light);
	static void light_area_set_texture(RID p_light, RID p_texture);
	static RID light_area_get_texture(RID p_light);

	static RSE::LightType light_get_type(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, RSE::LIGHT_DIRECTIONAL);
		return light->type;
	}

	static AABB light_get_aabb(RID p_light);

	static float light_get_param(RID p_light, RSE::LightParam p_param)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, 0);
		return light->param[p_param];
	}

	_FORCE_INLINE_ static RID light_get_projector(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, RID());
		return light->projector;
	}

	static Color light_get_color(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, Color());
		return light->color;
	}

	_FORCE_INLINE_ static bool light_is_distance_fade_enabled(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		return light ? light->distance_fade : false;
	}

	_FORCE_INLINE_ static float light_get_distance_fade_begin(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		return light ? light->distance_fade_begin : 0.0f;
	}

	_FORCE_INLINE_ static float light_get_distance_fade_shadow(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		return light ? light->distance_fade_shadow : 0.0f;
	}

	_FORCE_INLINE_ static float light_get_distance_fade_length(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		return light ? light->distance_fade_length : 0.0f;
	}

	static bool light_has_shadow(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, false);
		return light->shadow;
	}

	static bool light_has_projector(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, false);
		return TextureStorage::owns_texture(light->projector);
	}

	_FORCE_INLINE_ static bool light_is_negative(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, false);
		return light->negative;
	}

	_FORCE_INLINE_ static float light_get_transmittance_bias(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, 0.0);
		return light->param[RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS];
	}

	static bool light_get_reverse_cull_face_mode(RID p_light)
	{
		const Light* light = light_owner.get_or_null(p_light);
		ERR_FAIL_NULL_V(light, false);
		return light->reverse_cull;
	}

	static RSE::LightBakeMode light_get_bake_mode(RID p_light);
	static uint32_t light_get_max_sdfgi_cascade(RID p_light);
	static uint64_t light_get_version(RID p_light);
	static uint32_t light_get_cull_mask(RID p_light);
	static Dependency* light_get_dependency(RID p_light);

	/* Light Instance API */
	static LightInstance* get_light_instance(RID p_rid)
	{
		return light_instance_owner.get_or_null(p_rid);
	}

	static bool owns_light_instance(RID p_rid) { return light_instance_owner.owns(p_rid); }

	static RID light_instance_create(RID p_light);
	static void light_instance_free(RID p_light);
	static void light_instance_set_transform(RID p_light_instance, const Transform3D& p_transform);
	static void light_instance_set_aabb(RID p_light_instance, const AABB& p_aabb);
	static void light_instance_set_shadow_transform(RID p_light_instance,
		const Projection& p_projection, const Transform3D& p_transform, float p_far, float p_split,
		int p_pass, float p_shadow_texel_size, float p_bias_scale = 1.0, float p_range_begin = 0,
		const Vector2& p_uv_scale = Vector2());
	static void light_instance_mark_visible(RID p_light_instance);

	static bool light_instance_is_shadow_visible_at_position(
		RID p_light_instance, const Vector3& p_position)
	{
		const LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
		ERR_FAIL_NULL_V(light_instance, false);
		const Light* light = light_owner.get_or_null(light_instance->light);
		ERR_FAIL_NULL_V(light, false);
		if (!light->shadow) {
			return false;
		}
		if (!light->distance_fade) {
			return true;
		}
		real_t distance = p_position.distance_to(light_instance->transform.origin);
		if (distance > light->distance_fade_shadow + light->distance_fade_length) {
			return false;
		}
		return true;
	}

	_FORCE_INLINE_ static RID light_instance_get_base_light(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->light : RID();
	}

	_FORCE_INLINE_ static Transform3D light_instance_get_base_transform(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->transform : Transform3D();
	}

	_FORCE_INLINE_ static AABB light_instance_get_base_aabb(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->aabb : AABB();
	}

	_FORCE_INLINE_ static void light_instance_set_cull_mask(
		RID p_light_instance, uint32_t p_cull_mask)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			li->cull_mask = p_cull_mask;
		}
	}

	_FORCE_INLINE_ static uint32_t light_instance_get_cull_mask(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->cull_mask : 0;
	}

	_FORCE_INLINE_ static Rect2 light_instance_get_shadow_atlas_rect(
		RID p_light_instance, RID p_shadow_atlas, Vector2i& r_omni_offset)
	{
		ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_shadow_atlas);
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		ERR_FAIL_NULL_V(shadow_atlas, Rect2());
		ERR_FAIL_NULL_V(li, Rect2());
		uint32_t key = std::get<9>(*shadow_atlas)[li->self];

		uint32_t quadrant = (key >> QUADRANT_SHIFT) & 0x3;
		uint32_t shadow = key & SHADOW_INDEX_MASK;
		ERR_FAIL_COND_V(
			shadow >= (uint32_t)std::get<1>(std::get<0>(*shadow_atlas)[quadrant]).size(), Rect2());

		uint32_t atlas_size = std::get<3>(*shadow_atlas);
		uint32_t quadrant_size = atlas_size >> 1;
		uint32_t x = (quadrant & 1) * quadrant_size;
		uint32_t y = (quadrant >> 1) * quadrant_size;

		uint32_t shadow_size = (quadrant_size / std::get<0>(std::get<0>(*shadow_atlas)[quadrant]));
		x += (shadow % std::get<0>(std::get<0>(*shadow_atlas)[quadrant])) * shadow_size;
		y += (shadow / std::get<0>(std::get<0>(*shadow_atlas)[quadrant])) * shadow_size;

		if (key & OMNI_LIGHT_FLAG) {
			if (((shadow + 1) % std::get<0>(std::get<0>(*shadow_atlas)[quadrant])) == 0) {
				r_omni_offset.x = 1 - int(std::get<0>(std::get<0>(*shadow_atlas)[quadrant]));
				r_omni_offset.y = 1;
			}
			else {
				r_omni_offset.x = 1;
				r_omni_offset.y = 0;
			}
		}
		uint32_t width = shadow_size;
		uint32_t height = shadow_size;
		return Rect2(x / float(std::get<3>(*shadow_atlas)), y / float(std::get<3>(*shadow_atlas)),
			width / float(std::get<3>(*shadow_atlas)), height / float(std::get<3>(*shadow_atlas)));
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_texel_size(
		RID p_light_instance, RID p_shadow_atlas)
	{
		ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_shadow_atlas);
		ERR_FAIL_NULL_V(shadow_atlas, 0);
		uint32_t key = std::get<9>(*shadow_atlas)[p_light_instance];
		uint32_t quadrant = (key >> QUADRANT_SHIFT) & 0x3;
		uint32_t quadrant_size = std::get<3>(*shadow_atlas) >> 1;
		uint32_t shadow_size = (quadrant_size / std::get<0>(std::get<0>(*shadow_atlas)[quadrant]));
		return float(1.0) / shadow_size;
	}

	_FORCE_INLINE_ static Projection light_instance_get_shadow_camera(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<0>(li->shadow_transform[p_index]) : Projection();
	}

	_FORCE_INLINE_ static Transform3D light_instance_get_shadow_transform(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<1>(li->shadow_transform[p_index]) : Transform3D();
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_bias_scale(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<4>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_range(RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<2>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_range_begin(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<6>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static Vector2 light_instance_get_shadow_uv_scale(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<8>(li->shadow_transform[p_index]) : Vector2();
	}

	_FORCE_INLINE_ static void light_instance_set_directional_shadow_atlas_rect(
		RID p_light_instance, int p_index, const Rect2 p_atlas_rect)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			std::get<7>(li->shadow_transform[p_index]) = p_atlas_rect;
		}
	}

	_FORCE_INLINE_ static Rect2 light_instance_get_directional_shadow_atlas_rect(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<7>(li->shadow_transform[p_index]) : Rect2();
	}

	_FORCE_INLINE_ static float light_instance_get_directional_shadow_split(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<3>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static float light_instance_get_directional_shadow_texel_size(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? std::get<5>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static void light_instance_set_render_pass(RID p_light_instance, uint64_t p_pass)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			li->last_pass = p_pass;
		}
	}

	_FORCE_INLINE_ static uint64_t light_instance_get_render_pass(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->last_pass : 0;
	}

	_FORCE_INLINE_ static void light_instance_set_shadow_pass(RID p_light_instance, uint64_t p_pass)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			li->last_scene_shadow_pass = p_pass;
		}
	}

	_FORCE_INLINE_ static uint64_t light_instance_get_shadow_pass(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->last_scene_shadow_pass : 0;
	}

	_FORCE_INLINE_ static ForwardID light_instance_get_forward_id(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->forward_id : -1;
	}

	_FORCE_INLINE_ static RSE::LightType light_instance_get_type(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->light_type : RSE::LIGHT_DIRECTIONAL;
	}

	_FORCE_INLINE_ static void light_instance_set_directional_rect(
		RID p_light_instance, const Rect2& p_directional_rect)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			li->directional_rect = p_directional_rect;
		}
	}

	_FORCE_INLINE_ static Rect2 light_instance_get_directional_rect(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->directional_rect : Rect2();
	}

	/* Light Data */
	static void free_light_data();
	static void set_max_lights(const uint32_t p_max_lights);

	static RID get_omni_light_buffer() { return omni_light_buffer; }

	static RID get_spot_light_buffer() { return spot_light_buffer; }

	static RID get_area_light_buffer() { return area_light_buffer; }

	static RID get_directional_light_buffer() { return directional_light_buffer; }

	static uint32_t get_max_directional_lights() { return max_directional_lights; }

	static uint32_t get_directional_light_blend_splits(uint32_t p_directional_light_count);
	static bool has_directional_shadows(const uint32_t p_directional_light_count);
	static void update_light_buffers(RenderDataRD* p_render_data, const PagedArray<RID>& p_lights,
		const Transform3D& p_camera_transform, RID p_shadow_atlas, bool p_using_shadows,
		uint32_t& r_directional_light_count, uint32_t& r_positional_light_count,
		bool& r_directional_light_soft_shadows);

	/* Reflection Probe API */
	static ReflectionProbe* get_reflection_probe(RID p_rid)
	{
		return reflection_probe_owner.get_or_null(p_rid);
	}

	static bool owns_reflection_probe(RID p_rid) { return reflection_probe_owner.owns(p_rid); }

	static RID reflection_probe_allocate();
	static void reflection_probe_initialize(RID p_reflection_probe);
	static void reflection_probe_free(RID p_rid);

	static void reflection_probe_set_update_mode(
		RID p_probe, RSE::ReflectionProbeUpdateMode p_mode);
	static void reflection_probe_set_intensity(RID p_probe, float p_intensity);
	static void reflection_probe_set_blend_distance(RID p_probe, float p_blend_distance);
	static void reflection_probe_set_ambient_mode(
		RID p_probe, RSE::ReflectionProbeAmbientMode p_mode);
	static void reflection_probe_set_ambient_color(RID p_probe, const Color& p_color);
	static void reflection_probe_set_ambient_energy(RID p_probe, float p_energy);
	static void reflection_probe_set_max_distance(RID p_probe, float p_distance);
	static void reflection_probe_set_size(RID p_probe, const Vector3& p_size);
	static void reflection_probe_set_origin_offset(RID p_probe, const Vector3& p_offset);
	static void reflection_probe_set_as_interior(RID p_probe, bool p_enable);
	static void reflection_probe_set_enable_box_projection(RID p_probe, bool p_enable);
	static void reflection_probe_set_enable_shadows(RID p_probe, bool p_enable);
	static void reflection_probe_set_cull_mask(RID p_probe, uint32_t p_layers);
	static void reflection_probe_set_reflection_mask(RID p_probe, uint32_t p_layers);
	static void reflection_probe_set_resolution(RID p_probe, int p_resolution);
	static void reflection_probe_set_mesh_lod_threshold(RID p_probe, float p_ratio);
	static void reflection_probe_set_baked_exposure(RID p_probe, float p_exposure);

	static AABB reflection_probe_get_aabb(RID p_probe);
	static RSE::ReflectionProbeUpdateMode reflection_probe_get_update_mode(RID p_probe);
	static uint32_t reflection_probe_get_cull_mask(RID p_probe);
	static uint32_t reflection_probe_get_reflection_mask(RID p_probe);
	static Vector3 reflection_probe_get_size(RID p_probe);
	static Vector3 reflection_probe_get_origin_offset(RID p_probe);
	static float reflection_probe_get_origin_max_distance(RID p_probe);
	static float reflection_probe_get_mesh_lod_threshold(RID p_probe);
	static float reflection_probe_get_baked_exposure(RID p_probe);
	static bool reflection_probe_renders_shadows(RID p_probe);

	static float reflection_probe_get_intensity(RID p_probe);
	static float reflection_probe_get_blend_distance(RID p_probe);
	static bool reflection_probe_is_interior(RID p_probe);
	static bool reflection_probe_is_box_projection(RID p_probe);
	static RSE::ReflectionProbeAmbientMode reflection_probe_get_ambient_mode(RID p_probe);
	static Color reflection_probe_get_ambient_color(RID p_probe);
	static float reflection_probe_get_ambient_color_energy(RID p_probe);
	static Dependency* reflection_probe_get_dependency(RID p_probe);

	/* Reflection Atlas API */
	static bool owns_reflection_atlas(RID p_rid) { return reflection_atlas_owner.owns(p_rid); }

	static RID reflection_atlas_create();
	static void reflection_atlas_free(RID p_ref_atlas);
	static void reflection_atlas_set_size(
		RID p_ref_atlas, int p_reflection_size, int p_reflection_count);
	static int reflection_atlas_get_size(RID p_ref_atlas);

	_FORCE_INLINE_ static RID reflection_atlas_get_texture(RID p_ref_atlas)
	{
		ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_ref_atlas);
		return atlas ? std::get<5>(*atlas) : RID();
	}

	_FORCE_INLINE_ static int reflection_atlas_get_texture_size(RID p_ref_atlas)
	{
		ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_ref_atlas);
		return atlas ? std::get<2>(*atlas) : 0;
	}

	_FORCE_INLINE_ static float reflection_atlas_get_border_size(RID p_ref_atlas)
	{
		ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_ref_atlas);
		return atlas ? std::get<3>(*atlas) : 0.0f;
	}

	/* Reflection Probe Instance API */
	static ReflectionProbeInstance* get_reflection_probe_instance(RID p_rid)
	{
		return reflection_probe_instance_owner.get_or_null(p_rid);
	}

	static bool owns_reflection_probe_instance(RID p_rid)
	{
		return reflection_probe_instance_owner.owns(p_rid);
	}

	static RID reflection_probe_instance_create(RID p_probe);
	static void reflection_probe_instance_free(RID p_instance);
	static void reflection_probe_instance_set_transform(
		RID p_instance, const Transform3D& p_transform);
	static bool reflection_probe_has_atlas_index(RID p_instance);
	static void reflection_probe_release_atlas_index(RID p_instance);
	static bool reflection_probe_instance_needs_redraw(RID p_instance);
	static bool reflection_probe_instance_has_reflection(RID p_instance);
	static bool reflection_probe_instance_begin_render(RID p_instance, RID p_reflection_atlas);
	static bool reflection_probe_instance_end_render(RID p_instance, RID p_reflection_atlas);
	static Ref<RenderSceneBuffers> reflection_probe_atlas_get_render_buffers(
		RID p_reflection_atlas);
	static bool reflection_probe_instance_postprocess_step(RID p_instance);

	static uint32_t reflection_probe_instance_get_resolution(RID p_instance);
	static RID reflection_probe_instance_get_framebuffer(RID p_instance, int p_index);
	static RID reflection_probe_instance_get_depth_framebuffer(RID p_instance, int p_index);

	_FORCE_INLINE_ static RID reflection_probe_instance_get_probe(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? std::get<0>(*rpi) : RID();
	}

	_FORCE_INLINE_ static ForwardID reflection_probe_instance_get_forward_id(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? std::get<8>(*rpi) : 0;
	}

	_FORCE_INLINE_ static void reflection_probe_instance_set_cull_mask(
		RID p_instance, uint32_t p_render_pass)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		if (rpi) {
			std::get<7>(*rpi) = p_render_pass;
		}
	}

	_FORCE_INLINE_ static void reflection_probe_instance_set_render_pass(
		RID p_instance, uint32_t p_render_pass)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		if (rpi) {
			std::get<6>(*rpi) = p_render_pass;
		}
	}

	_FORCE_INLINE_ static uint32_t reflection_probe_instance_get_render_pass(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? std::get<6>(*rpi) : 0;
	}

	_FORCE_INLINE_ static Transform3D reflection_probe_instance_get_transform(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? std::get<9>(*rpi) : Transform3D();
	}

	_FORCE_INLINE_ static int reflection_probe_instance_get_atlas_index(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? std::get<1>(*rpi) : -1;
	}

	static ClusterBuilderRD* reflection_probe_instance_get_cluster_builder(
		RID p_instance, ClusterBuilderSharedDataRD* p_cluster_builder_shared);

	/* Reflection Data Helpers */
	static void free_reflection_data();
	static void set_max_reflection_probes(const uint32_t p_max_reflection_probes);

	static RID get_reflection_probe_buffer() { return reflection_buffer; }

	static void update_reflection_probe_buffer(RenderDataRD* p_render_data,
		const PagedArray<RID>& p_reflections, const Transform3D& p_camera_inverse_transform,
		RID p_environment);
	static RDC::DataFormat get_reflection_probe_color_format();
	static uint32_t get_reflection_probe_color_usage_bits(bool p_storage);
	static RDC::DataFormat get_reflection_probe_depth_format();
	static uint32_t get_reflection_probe_depth_usage_bits();

	/* Lightmap API */
	static Lightmap* get_lightmap(RID p_rid) { return lightmap_owner.get_or_null(p_rid); }

	static bool owns_lightmap(RID p_rid) { return lightmap_owner.owns(p_rid); }

	static RID lightmap_allocate();
	static void lightmap_initialize(RID p_lightmap);
	static void lightmap_free(RID p_rid);

	static void lightmap_set_textures(RID p_lightmap, RID p_light, bool p_uses_spherical_harmonics);
	static void lightmap_set_probe_bounds(RID p_lightmap, const AABB& p_bounds);
	static void lightmap_set_probe_interior(RID p_lightmap, bool p_interior);
	static void lightmap_set_probe_capture_data(RID p_lightmap, const PackedVector3Array& p_points,
		const PackedColorArray& p_point_sh, const PackedInt32Array& p_tetrahedra,
		const PackedInt32Array& p_bsp_tree);
	static void lightmap_set_baked_exposure_normalization(RID p_lightmap, float p_exposure);
	static PackedVector3Array lightmap_get_probe_capture_points(RID p_lightmap);
	static PackedColorArray lightmap_get_probe_capture_sh(RID p_lightmap);
	static PackedInt32Array lightmap_get_probe_capture_tetrahedra(RID p_lightmap);
	static PackedInt32Array lightmap_get_probe_capture_bsp_tree(RID p_lightmap);
	static AABB lightmap_get_aabb(RID p_lightmap);
	static bool lightmap_is_interior(RID p_lightmap);
	static void lightmap_tap_sh_light(RID p_lightmap, const Vector3& p_point, Color* r_sh);
	static void lightmap_set_probe_capture_update_speed(float p_speed);
	static Dependency* lightmap_get_dependency(RID p_lightmap);

	static void lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow);
	static RSE::ShadowmaskMode lightmap_get_shadowmask_mode(RID p_lightmap);
	static void lightmap_set_shadowmask_mode(RID p_lightmap, RSE::ShadowmaskMode p_mode);

	static float lightmap_get_probe_capture_update_speed()
	{
		return lightmap_probe_capture_update_speed;
	}

	_FORCE_INLINE_ static RID lightmap_get_texture(RID p_lightmap)
	{
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->light_texture : RID();
	}

	_FORCE_INLINE_ static float lightmap_get_baked_exposure_normalization(RID p_lightmap)
	{
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->baked_exposure : 1.0f;
	}

	_FORCE_INLINE_ static int32_t lightmap_get_array_index(RID p_lightmap)
	{
		ERR_FAIL_COND_V(!using_lightmap_array, -1);
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->array_index : -1;
	}

	_FORCE_INLINE_ static bool lightmap_uses_spherical_harmonics(RID p_lightmap)
	{
		ERR_FAIL_COND_V(!using_lightmap_array, false);
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->uses_spherical_harmonics : false;
	}

	_FORCE_INLINE_ static Vector2i lightmap_get_light_texture_size(RID p_lightmap)
	{
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->light_texture_size : Vector2i();
	}

	_FORCE_INLINE_ static uint64_t lightmap_array_get_version()
	{
		ERR_FAIL_COND_V(!using_lightmap_array, 0);
		return lightmap_array_version;
	}

	_FORCE_INLINE_ static int lightmap_array_get_size()
	{
		ERR_FAIL_COND_V(!using_lightmap_array, 0);
		return lightmap_textures.size();
	}

	_FORCE_INLINE_ static const Vector<RID>& lightmap_array_get_textures()
	{
		ERR_FAIL_COND_V(!using_lightmap_array, lightmap_textures);
		return lightmap_textures;
	}

	_FORCE_INLINE_ static RID shadowmask_get_texture(RID p_lightmap)
	{
		const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
		return lm ? lm->shadow_texture : RID();
	}

	/* Lightmap Instance API */
	static LightmapInstance* get_lightmap_instance(RID p_rid)
	{
		return lightmap_instance_owner.get_or_null(p_rid);
	}

	static bool owns_lightmap_instance(RID p_rid) { return lightmap_instance_owner.owns(p_rid); }

	static RID lightmap_instance_create(RID p_lightmap);
	static void lightmap_instance_free(RID p_lightmap);
	static void lightmap_instance_set_transform(RID p_lightmap, const Transform3D& p_transform);

	_FORCE_INLINE_ static bool lightmap_instance_is_valid(RID p_lightmap_instance)
	{
		return lightmap_instance_owner.get_or_null(p_lightmap_instance) != nullptr;
	}

	_FORCE_INLINE_ static RID lightmap_instance_get_lightmap(RID p_lightmap_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_lightmap_instance);
		return li ? li->light : RID();
	}

	_FORCE_INLINE_ static Transform3D lightmap_instance_get_transform(RID p_lightmap_instance)
	{
		LightmapInstance* li = lightmap_instance_owner.get_or_null(p_lightmap_instance);
		return li ? li->second : Transform3D();
	}

	/* Shadow Atlas API */
	static bool owns_shadow_atlas(RID p_rid) { return shadow_atlas_owner.owns(p_rid); }

	static RID shadow_atlas_create();
	static void shadow_atlas_free(RID p_atlas);
	static void shadow_atlas_set_size(RID p_atlas, int p_size, bool p_16_bits = true);
	static void shadow_atlas_set_quadrant_subdivision(
		RID p_atlas, int p_quadrant, int p_subdivision);
	static bool shadow_atlas_update_light(
		RID p_atlas, RID p_light_instance, float p_coverage, uint64_t p_light_version);

	_FORCE_INLINE_ static bool shadow_atlas_owns_light_instance(RID p_atlas, RID p_light_instance)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, false);
		return std::get<9>(*atlas).has(p_light_instance);
	}

	_FORCE_INLINE_ static uint32_t shadow_atlas_get_light_instance_key(
		RID p_atlas, RID p_light_instance)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, -1);
		return std::get<9>(*atlas)[p_light_instance];
	}

	_FORCE_INLINE_ static RID shadow_atlas_get_texture(RID p_atlas)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		return atlas ? std::get<5>(*atlas) : RID();
	}

	_FORCE_INLINE_ static int shadow_atlas_get_size(RID p_atlas)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		return atlas ? std::get<3>(*atlas) : 0;
	}

	_FORCE_INLINE_ static int shadow_atlas_get_quadrant_shadow_size(
		RID p_atlas, uint32_t p_quadrant)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, 0);
		return std::get<1>(std::get<0>(*atlas)[p_quadrant]).size();
	}

	_FORCE_INLINE_ static uint32_t shadow_atlas_get_quadrant_subdivision(
		RID p_atlas, uint32_t p_quadrant)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, 0);
		return std::get<0>(std::get<0>(*atlas)[p_quadrant]);
	}

	_FORCE_INLINE_ static RID shadow_atlas_get_fb(RID p_atlas)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		return atlas ? std::get<6>(*atlas) : RID();
	}

	static void shadow_atlas_update(RID p_atlas);
	static RDC::DataFormat get_shadow_atlas_depth_format(bool p_16_bits);
	static uint32_t get_shadow_atlas_depth_usage_bits();

	/* Directional Shadow */
	static void directional_shadow_atlas_set_size(int p_size, bool p_16_bits = true);
	static int get_directional_light_shadow_size(RID p_light_instance);
	static void set_directional_shadow_count(int p_count);
	static Rect2i get_directional_shadow_rect();
	static void update_directional_shadow_atlas();

	_FORCE_INLINE_ static RID directional_shadow_get_texture() { return directional_shadow_depth; }

	_FORCE_INLINE_ static int directional_shadow_get_size() { return directional_shadow_size; }

	_FORCE_INLINE_ static RID direction_shadow_get_fb() { return directional_shadow_fb; }

	_FORCE_INLINE_ static void directional_shadow_increase_current_light()
	{
		directional_shadow_current_light++;
	}

	/* Shadow Cubemaps */
	static RID get_cubemap(int p_size);
	static RID get_cubemap_fb(int p_size, int p_pass);
	static RDC::DataFormat get_cubemap_depth_format();
	static uint32_t get_cubemap_depth_usage_bits();

	static bool get_shadow_cubemaps_used();
	static bool get_shadow_dual_paraboloid_used();
};

} // namespace RendererRD

// This is a container for data related to rendering a single frame of a viewport where we load this
// data into a UBO that can be used by the main scene shader but also by various effects.

class RenderSceneDataRD
{
public:
	bool calculate_motion_vectors = false;

	Transform3D cam_transform;
	Projection cam_projection;
	Vector2 taa_jitter;
	float taa_frame_count = 0.0f;
	uint32_t camera_visible_layers;
	bool cam_orthogonal = false;
	bool flip_y = false;

	// For billboards to cast correct shadows.
	Transform3D main_cam_transform;

	// For stereo rendering
	uint32_t view_count = 1;
	Vector3 view_eye_offset[RendererSceneRender::MAX_RENDER_VIEWS];
	Projection view_projection[RendererSceneRender::MAX_RENDER_VIEWS];

	Transform3D prev_cam_transform;
	Projection prev_cam_projection;
	Vector2 prev_taa_jitter;
	Projection prev_view_projection[RendererSceneRender::MAX_RENDER_VIEWS];

	float z_near = 0.0;
	float z_far = 0.0;

	float lod_distance_multiplier = 0.0;
	float screen_mesh_lod_threshold = 0.0;

	uint32_t directional_light_count = 0;
	float dual_paraboloid_side = 0.0;
	float opaque_prepass_threshold = 0.0;
	bool material_uv2_mode = false;
	float emissive_exposure_normalization = 0.0;
	bool shadow_pass = false;

	Size2 shadow_atlas_pixel_size;
	Size2 directional_shadow_pixel_size;

	float radiance_pixel_size;
	float radiance_border_size;
	Size2 reflection_atlas_border_size;

	float time;
	float time_step;

	Transform3D get_cam_transform() const;
	Projection get_cam_projection() const;

	uint32_t get_view_count() const;
	Vector3 get_view_eye_offset(uint32_t p_view) const;
	Projection get_view_projection(uint32_t p_view) const;

	RID create_uniform_buffer();
	void update_ubo(RID p_uniform_buffer, RSE::ViewportDebugDraw p_debug_mode, RID p_env,
		RID p_reflection_probe_instance, RID p_camera_attributes, bool p_pancake_shadows,
		const Size2i& p_screen_size, const Size2& p_viewport_size, const Color& p_default_bg_color,
		float p_luminance_multiplier, bool p_opaque_render_buffers, bool p_apply_alpha_multiplier);
	RID get_uniform_buffer() const;

	static uint32_t get_uniform_buffer_size_bytes() { return sizeof(UBODATA); }

private:
	RID uniform_buffer; // loaded into this uniform buffer (supplied externally)

	enum SceneDataFlags
	{
		SCENE_DATA_FLAGS_USE_AMBIENT_LIGHT = 1 << 0,
		SCENE_DATA_FLAGS_USE_AMBIENT_CUBEMAP = 1 << 1,
		SCENE_DATA_FLAGS_USE_REFLECTION_CUBEMAP = 1 << 2,
		SCENE_DATA_FLAGS_USE_ROUGHNESS_LIMITER = 1 << 3,
		SCENE_DATA_FLAGS_USE_FOG = 1 << 4,
		SCENE_DATA_FLAGS_USE_UV2_MATERIAL = 1 << 5,
		SCENE_DATA_FLAGS_USE_PANCAKE_SHADOWS = 1 << 6,
		SCENE_DATA_FLAGS_IN_SHADOW_PASS = 1 << 7, // Only used by Forward+ renderer.
		SCENE_DATA_FLAGS_MAX
	};

	// This struct is loaded into Set 1 - Binding 0, populated at start of rendering a frame, must
	// match with shader code
	struct UBO
	{
		float projection_matrix[16];
		float inv_projection_matrix[16];
		float inv_view_matrix[12];
		float view_matrix[12];

#ifdef REAL_T_IS_DOUBLE
		float inv_view_precision[4];
#endif

		float projection_matrix_view[RendererSceneRender::MAX_RENDER_VIEWS][16];
		float inv_projection_matrix_view[RendererSceneRender::MAX_RENDER_VIEWS][16];
		float eye_offset[RendererSceneRender::MAX_RENDER_VIEWS][4];

		float main_cam_inv_view_matrix[16];

		float viewport_size[2];
		float screen_pixel_size[2];

		float directional_penumbra_shadow_kernel[128]; // 32 vec4s
		float directional_soft_shadow_kernel[128];
		float penumbra_shadow_kernel[128];
		float soft_shadow_kernel[128];

		float shadow_atlas_pixel_size[2];
		float directional_shadow_pixel_size[2];

		float radiance_pixel_size;
		float radiance_border_size;
		float reflection_atlas_border_size[2];

		uint32_t directional_light_count;
		float dual_paraboloid_side;
		float z_far;
		float z_near;

		float roughness_limiter_amount;
		float roughness_limiter_limit;
		float opaque_prepass_threshold;
		uint32_t flags;

		float radiance_inverse_xform[12];

		float ambient_light_color_energy[4];

		float ambient_color_sky_mix;
		float fog_density;
		float fog_height;
		float fog_height_density;

		float fog_depth_curve;
		float fog_depth_begin;
		float fog_depth_end;
		float fog_sun_scatter;

		float fog_light_color[3];
		float fog_aerial_perspective;

		float time;
		float taa_frame_count; // Used to add break up samples over multiple frames. Value is an
							   // integer from 0 to taa_phase_count -1.
		float taa_jitter[2];

		float emissive_exposure_normalization; // Needed to normalize emissive when using physical
											   // units.
		float IBL_exposure_normalization;	   // Adjusts for baked exposure.
		uint32_t camera_visible_layers;
		float pass_alpha_multiplier;
	};

	using UBODATA = Pair<UBO, UBO>;
};

class RenderDataRD
{
public:
	// Access methods to expose data externally
	Ref<RenderSceneBuffers> get_render_scene_buffers() const
	{
		return render_buffers;
	}

	RenderSceneDataRD* get_render_scene_data() const { return scene_data; }

	RID get_environment() const { return environment; }

	RID get_camera_attributes() const { return camera_attributes; }

	// Members are publicly accessible within the render engine.
	Ref<RenderSceneBuffersRD> render_buffers;
	RenderSceneDataRD* scene_data = nullptr;

	const PagedArray<RenderGeometryInstance*>* instances = nullptr;
	const PagedArray<RID>* lights = nullptr;
	const PagedArray<RID>* reflection_probes = nullptr;
	const PagedArray<RID>* voxel_gi_instances = nullptr;
	const PagedArray<RID>* decals = nullptr;
	const PagedArray<RID>* lightmaps = nullptr;
	const PagedArray<RID>* fog_volumes = nullptr;
	RID environment;
	RID camera_attributes;
	RID compositor;
	RID shadow_atlas;
	RID occluder_debug_tex;
	RID reflection_atlas;
	RID reflection_probe;
	int reflection_probe_pass = 0;

	RID cluster_buffer;
	uint32_t cluster_size = 0;
	uint32_t cluster_max_elements = 0;

	uint32_t directional_light_count = 0;
	bool directional_light_soft_shadows = false;

	bool lightmap_bicubic_filter = false;

	float window_output_max_value = 1.0;

	RenderingServerTypes::RenderInfo* render_info = nullptr;

	/* Viewport data */
	bool transparent_bg = false;
	Rect2i render_region;

	/* Shadow data */
	const RendererSceneRender::RenderShadowData* render_shadows = nullptr;
	int render_shadow_count = 0;

	LocalVector<int> cube_shadows;
	LocalVector<int> shadows;
	LocalVector<int> directional_shadows;

	/* GI info */
	const RendererSceneRender::RenderSDFGIData* render_sdfgi_regions = nullptr;
	int render_sdfgi_region_count = 0;
	const RendererSceneRender::RenderSDFGIUpdateData* sdfgi_update_data = nullptr;

	uint32_t voxel_gi_count = 0;
};

#include "main/splash.gen.h"

class ClusterBuilderSharedDataRD final {
	friend class ClusterBuilderRD;

	RID sphere_vertex_buffer;
	RID sphere_vertex_array;
	RID sphere_index_buffer;
	RID sphere_index_array;
	float sphere_overfit = 0.0; // Because an icosphere is not a perfect sphere, we need to enlarge it to cover the sphere area.

	RID cone_vertex_buffer;
	RID cone_vertex_array;
	RID cone_index_buffer;
	RID cone_index_array;
	float cone_overfit = 0.0; // Because an cone mesh is not a perfect cone, we need to enlarge it to cover the actual cone area.

	RID box_vertex_buffer;
	RID box_vertex_array;
	RID box_index_buffer;
	RID box_index_array;

	enum Divisor {
		DIVISOR_1,
		DIVISOR_2,
		DIVISOR_4,
	};

	enum ClusterPipelineVersion {
		CLUSTER_PIPELINE_NORMAL,
		CLUSTER_PIPELINE_MSAA,
		CLUSTER_PIPELINE_MAX
	};

	ShaderRD cluster_render_shader{ClusterRenderShaderRD()};
	RID cluster_render_shader_version;
	RID cluster_render_shader_rid;
	RID cluster_render_shader_pipelines[CLUSTER_PIPELINE_MAX];

	ShaderRD cluster_store_shader{ClusterStoreShaderRD()};
	RID cluster_store_shader_version;
	RID cluster_store_shader_rid;
	RID cluster_store_shader_pipeline;

	ShaderRD cluster_debug_shader{ClusterDebugShaderRD()};
	RID cluster_debug_shader_version;
	RID cluster_debug_shader_rid;
	RID cluster_debug_shader_pipeline;

public:
	ClusterBuilderSharedDataRD();
	~ClusterBuilderSharedDataRD();
};

class ClusterBuilderRD final {
public:
	static constexpr float WIDE_SPOT_ANGLE_THRESHOLD_DEG = 60.0f;

	enum LightType {
		LIGHT_TYPE_OMNI,
		LIGHT_TYPE_SPOT,
		LIGHT_TYPE_AREA,
	};

	enum BoxType {
		BOX_TYPE_REFLECTION_PROBE,
		BOX_TYPE_DECAL,
	};

	enum ElementType {
		ELEMENT_TYPE_OMNI_LIGHT,
		ELEMENT_TYPE_SPOT_LIGHT,
		ELEMENT_TYPE_AREA_LIGHT,
		ELEMENT_TYPE_DECAL,
		ELEMENT_TYPE_REFLECTION_PROBE,
		ELEMENT_TYPE_MAX,
	};

private:
	ClusterBuilderSharedDataRD *shared = nullptr;

	struct RenderElementData {
		uint32_t type; // 0-4
		uint32_t touches_near;
		uint32_t touches_far;
		uint32_t original_index;
		float transform_inv[12]; // Transposed transform for less space.
		float scale[3];
		uint32_t has_wide_spot_angle;
	}; // Keep aligned to 32 bytes.

	uint32_t cluster_count_by_type[ELEMENT_TYPE_MAX] = {};
	uint32_t max_elements_by_type = 0;

	RenderElementData *render_elements = nullptr;
	uint32_t render_element_count = 0;
	uint32_t render_element_max = 0;

	Transform3D view_xform;
	Projection adjusted_projection;
	Projection projection;
	float z_far = 0;
	float z_near = 0;
	bool camera_orthogonal = false;

	enum Divisor {
		DIVISOR_1,
		DIVISOR_2,
		DIVISOR_4,
	};

	uint32_t cluster_size = 32;
	bool use_msaa = true;
	Divisor divisor = DIVISOR_4;

	Size2i screen_size;
	Size2i cluster_screen_size;

	RID framebuffer;
	RID cluster_render_buffer; // Used for creating.
	RID cluster_buffer; // Used for rendering.
	RID element_buffer; // Used for storing, to hint element touches far plane or near plane.
	uint32_t cluster_render_buffer_size = 0;
	uint32_t cluster_buffer_size = 0;

	RID cluster_render_uniform_set;
	RID cluster_store_uniform_set;

	// Persistent data.

	void _clear();


	RID state_uniform;

	RID debug_uniform_set;

public:
	void setup(Size2i p_screen_size, uint32_t p_max_elements, RID p_depth_buffer, RID p_depth_buffer_sampler, RID p_color_buffer);

	void begin(const Transform3D &p_view_transform, const Projection &p_cam_projection, bool p_flip_y);

	_FORCE_INLINE_ void add_light(LightType p_type, const Transform3D &p_transform, float p_radius, float p_spot_aperture, const Vector2 &p_area_size) {
		if (p_type == LIGHT_TYPE_OMNI && cluster_count_by_type[ELEMENT_TYPE_OMNI_LIGHT] == max_elements_by_type) {
			return; // Max number elements reached.
		}
		if (p_type == LIGHT_TYPE_SPOT && cluster_count_by_type[ELEMENT_TYPE_SPOT_LIGHT] == max_elements_by_type) {
			return; // Max number elements reached.
		}
		if (p_type == LIGHT_TYPE_AREA && cluster_count_by_type[ELEMENT_TYPE_AREA_LIGHT] == max_elements_by_type) {
			return; // Max number elements reached.
		}

		RenderElementData &e = render_elements[render_element_count];

		Transform3D xform = view_xform * p_transform;

		float radius = xform.basis.get_uniform_scale();
		if (radius < 0.98 || radius > 1.02) {
			xform.basis.orthonormalize();
		}

		radius *= p_radius;

		// Spotlights with wide angle are trated as Omni lights.
		// If the spot angle is above the threshold, we need a sphere instead of a cone for building the clusters
		// since the cone gets too flat/large (spot angle close to 90 degrees) or
		// can't even cover the affected area of the light (spot angle above 90 degrees).
		if (p_type == LIGHT_TYPE_OMNI || (p_type == LIGHT_TYPE_SPOT && p_spot_aperture > WIDE_SPOT_ANGLE_THRESHOLD_DEG)) {
			radius *= shared->sphere_overfit; // Overfit icosphere.

			float depth = -xform.origin.z;
			if (camera_orthogonal) {
				e.touches_near = (depth - radius) < z_near;
			} else {
				// Contains camera inside light.
				float radius2 = radius * shared->sphere_overfit; // Overfit again for outer size (camera may be outside actual sphere but behind an icosphere vertex)
				e.touches_near = xform.origin.length_squared() < radius2 * radius2;
			}

			e.touches_far = (depth + radius) > z_far;
			e.scale[0] = radius;
			e.scale[1] = radius;
			e.scale[2] = radius;
			if (p_type == LIGHT_TYPE_OMNI) {
				e.type = ELEMENT_TYPE_OMNI_LIGHT;
				e.original_index = cluster_count_by_type[ELEMENT_TYPE_OMNI_LIGHT];
				cluster_count_by_type[ELEMENT_TYPE_OMNI_LIGHT]++;
			} else { // LIGHT_TYPE_SPOT with wide angle.
				e.type = ELEMENT_TYPE_SPOT_LIGHT;
				e.has_wide_spot_angle = true;
				e.original_index = cluster_count_by_type[ELEMENT_TYPE_SPOT_LIGHT];
				cluster_count_by_type[ELEMENT_TYPE_SPOT_LIGHT]++;
			}

			RendererRD::MaterialStorage::store_transform_transposed_3x4(xform, e.transform_inv);

		} else if (p_type == LIGHT_TYPE_SPOT) { /*LIGHT_TYPE_SPOT with no wide angle*/
			radius *= shared->cone_overfit; // Overfit cone.

			real_t len = Math::tan(Math::deg_to_rad(p_spot_aperture)) * radius;
			// Approximate, probably better to use a cone support function.
			float max_d = -1e20;
			float min_d = 1e20;
#define CONE_MINMAX(m_x, m_y) \
	{ \
		float d = -xform.xform(Vector3(len * m_x, len * m_y, -radius)).z; \
		min_d = MIN(d, min_d); \
		max_d = MAX(d, max_d); \
	}

			CONE_MINMAX(1, 1);
			CONE_MINMAX(-1, 1);
			CONE_MINMAX(-1, -1);
			CONE_MINMAX(1, -1);
#undef CONE_MINMAX

			if (camera_orthogonal) {
				e.touches_near = min_d < z_near;
			} else {
				Plane base_plane(-xform.basis.get_column(Vector3::AXIS_Z), xform.origin);
				float dist = base_plane.distance_to(Vector3());
				if (dist >= 0 && dist < radius) {
					// Contains camera inside light, check angle.
					float angle = Math::rad_to_deg(Math::acos((-xform.origin.normalized()).dot(-xform.basis.get_column(Vector3::AXIS_Z))));
					e.touches_near = angle < p_spot_aperture * 1.05; //overfit aperture a little due to cone overfit
				} else {
					e.touches_near = false;
				}
			}

			e.touches_far = max_d > z_far;
			e.scale[0] = len * shared->cone_overfit;
			e.scale[1] = len * shared->cone_overfit;
			e.scale[2] = radius;
			e.has_wide_spot_angle = false;
			e.type = ELEMENT_TYPE_SPOT_LIGHT;
			e.original_index = cluster_count_by_type[ELEMENT_TYPE_SPOT_LIGHT];

			RendererRD::MaterialStorage::store_transform_transposed_3x4(xform, e.transform_inv);

			cluster_count_by_type[ELEMENT_TYPE_SPOT_LIGHT]++;
		} else { /* LIGHT_TYPE_AREA */
			Vector3 scale = Vector3(p_area_size.x / 2.0 + radius, p_area_size.y / 2.0 + radius, radius / 2.0);

			for (uint32_t i = 0; i < 3; i++) {
				float s = xform.basis.rows[i].length();
				//scale[i] *= s; // lights ignore scale
				xform.basis.rows[i] /= s;
			}
			xform.origin -= xform.basis.get_column(Vector3::AXIS_Z) * scale.z; // translate center to center of box

			float depth = -xform.origin.z;
			float box_depth = Math::abs(xform.basis.xform_inv(Vector3(0, 0, -1)).dot(scale));

			if (camera_orthogonal) {
				e.touches_near = (depth - box_depth) < z_near;
			} else {
				// Contains camera inside box.
				Vector3 inside = xform.xform_inv(Vector3(0, 0, 0)).abs();
				e.touches_near = inside.x < scale.x && inside.y < scale.y && inside.z < scale.z;
			}

			e.touches_far = depth + box_depth > z_far;

			e.scale[0] = scale.x;
			e.scale[1] = scale.y;
			e.scale[2] = scale.z;

			e.type = ELEMENT_TYPE_AREA_LIGHT;
			e.original_index = cluster_count_by_type[ELEMENT_TYPE_AREA_LIGHT];

			RendererRD::MaterialStorage::store_transform_transposed_3x4(xform, e.transform_inv);

			cluster_count_by_type[ELEMENT_TYPE_AREA_LIGHT]++;
		}

		render_element_count++;
	}

	_FORCE_INLINE_ void add_box(BoxType p_box_type, const Transform3D &p_transform, const Vector3 &p_half_size) {
		if (p_box_type == BOX_TYPE_DECAL && cluster_count_by_type[ELEMENT_TYPE_DECAL] == max_elements_by_type) {
			return; // Max number elements reached.
		}
		if (p_box_type == BOX_TYPE_REFLECTION_PROBE && cluster_count_by_type[ELEMENT_TYPE_REFLECTION_PROBE] == max_elements_by_type) {
			return; // Max number elements reached.
		}

		RenderElementData &e = render_elements[render_element_count];
		Transform3D xform = view_xform * p_transform;

		// Extract scale and scale the matrix by it, makes things simpler.
		Vector3 scale = p_half_size;
		for (uint32_t i = 0; i < 3; i++) {
			float s = xform.basis.rows[i].length();
			scale[i] *= s;
			xform.basis.rows[i] /= s;
		};

		float box_depth = Math::abs(xform.basis.xform_inv(Vector3(0, 0, -1)).dot(scale));
		float depth = -xform.origin.z;

		if (camera_orthogonal) {
			e.touches_near = depth - box_depth < z_near;
		} else {
			// Contains camera inside box.
			Vector3 inside = xform.xform_inv(Vector3(0, 0, 0)).abs();
			e.touches_near = inside.x < scale.x && inside.y < scale.y && inside.z < scale.z;
		}

		e.touches_far = depth + box_depth > z_far;

		e.scale[0] = scale.x;
		e.scale[1] = scale.y;
		e.scale[2] = scale.z;

		e.type = (p_box_type == BOX_TYPE_DECAL) ? ELEMENT_TYPE_DECAL : ELEMENT_TYPE_REFLECTION_PROBE;
		e.original_index = cluster_count_by_type[e.type];

		RendererRD::MaterialStorage::store_transform_transposed_3x4(xform, e.transform_inv);

		cluster_count_by_type[e.type]++;
		render_element_count++;
	}

	_FORCE_INLINE_ uint32_t get_cluster_count_by_type(ElementType p_element_type) const {
		DEV_ASSERT(p_element_type < ELEMENT_TYPE_MAX);
		return cluster_count_by_type[p_element_type];
	}

	void bake_cluster();
	void debug(ElementType p_element);

	RID get_cluster_buffer() const;
	uint32_t get_cluster_size() const;
	uint32_t get_max_cluster_elements() const;

	void set_shared(ClusterBuilderSharedDataRD *p_shared);

	ClusterBuilderRD();
	~ClusterBuilderRD();
};

class RendererSceneRenderRD final
{
	static inline BinaryMutex _thread_safe_mutex;

	friend class RendererRD::SkyRD;
	friend class RendererRD::GI;

public:
	enum FeatureBits
	{
		FEATURE_ADVANCED_BIT = 1U << 0U,
		FEATURE_MULTIVIEW_BIT = 1U << 1U,
		FEATURE_VRS_BIT = 1U << 2U,
		FEATURE_FP16_BIT = 1U << 3U,
		FEATURE_FP32_BIT = 1U << 4U,
	};
	using CameraData = RendererSceneRender::CameraData;
	using RenderShadowData = RendererSceneRender::RenderShadowData;
	using RenderSDFGIData = RendererSceneRender::RenderSDFGIData;
	using RenderSDFGIUpdateData = RendererSceneRender::RenderSDFGIUpdateData;

	struct Data
	{
		RendererRD::BokehDOF* bokeh_dof = nullptr;
		RendererRD::DebugEffects* debug_effects = nullptr;
		RendererRD::Luminance* luminance = nullptr;
		RendererRD::SMAA* smaa = nullptr;
		RendererRD::ToneMapper* tone_mapper = nullptr;
		RendererRD::SpatialUpscaler* fsr = nullptr;
		RendererRD::VRS* vrs = nullptr;
		RendererRD::Resolve* resolve_effects = nullptr;
#ifdef METAL_ENABLED
		RendererRD::SpatialUpscaler* mfx_spatial = nullptr;
#endif
		double time = 0.0;
		double time_step = 0.0;

		/* ENVIRONMENT */
		bool glow_bicubic_upscale = false;
		bool use_physical_light_units = false;

		// Needed for single argument calls (material and uv2)
		PagedArrayPool<RenderGeometryInstance*> cull_argument_pool;
		PagedArray<RenderGeometryInstance*> cull_argument;

		RendererRD::SkyRD sky;

		RSE::ViewportDebugDraw debug_draw = RSE::VIEWPORT_DEBUG_DRAW_DISABLED;

		/* Shadow atlas */
		RSE::ShadowQuality shadows_quality = RSE::SHADOW_QUALITY_MAX;
		RSE::ShadowQuality directional_shadow_quality = RSE::SHADOW_QUALITY_MAX;
		float shadows_quality_radius = 1.0f;
		float directional_shadow_quality_radius = 1.0f;

		float* directional_penumbra_shadow_kernel = nullptr;
		float* directional_soft_shadow_kernel = nullptr;
		float* penumbra_shadow_kernel = nullptr;
		float* soft_shadow_kernel = nullptr;
		bool lightmap_filter_bicubic = false;
		int directional_penumbra_shadow_samples = 0;
		int directional_soft_shadow_samples = 0;
		int penumbra_shadow_samples = 0;
		int soft_shadow_samples = 0;
		RSE::DecalFilter decals_filter = RSE::DECAL_FILTER_LINEAR_MIPMAPS;
		RSE::LightProjectorFilter light_projectors_filter =
			RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS;
		bool material_use_debanding = false;

		/* GI */
		bool screen_space_roughness_limiter = false;
		float screen_space_roughness_limiter_amount = 0.25f;
		float screen_space_roughness_limiter_limit = 0.18f;

		/* Light data */
		uint64_t scene_pass = 0;
		uint32_t max_cluster_elements = 512;

		/* Fog */
		bool fog_use_legacy_blending = false;

		/* Volumetric Fog */
		uint32_t volumetric_fog_size = 128;
		uint32_t volumetric_fog_depth = 128;
		bool volumetric_fog_filter_active = true;
	};

	static inline Data* data = nullptr;

	static void initialize();
	static void finalize();

	static bool is_initialized() { return data != nullptr; }

public:
	/* CANVAS TEXTURE CALLBACK & INFO */
	typedef void (*CanvasTextureInvalidationCallback)(void* p_userdata);
	static void canvas_texture_set_invalidation_callback(RID p_texture,
		CanvasTextureInvalidationCallback p_callback = nullptr, void* p_userdata = nullptr);

	using CanvasTextureInfo = RendererRD::TextureStorage::CanvasTextureInfo;

	static CanvasTextureInfo canvas_texture_get_info(RID p_texture,
		RSE::CanvasItemTextureFilter p_base_filter, RSE::CanvasItemTextureRepeat p_base_repeat);

	/* DEFAULT TEXTURES */
	static RID texture_rd_get_default(RendererRD::TextureStorage::DefaultRDTexture p_texture);

	/* ATLAS HELPERS */
	static RID decal_atlas_get_texture();
	static Rect2 decal_atlas_get_texture_rect(RID p_texture);
	static RID area_light_atlas_get_texture();

	/* RENDER TARGET HELPERS */
	static RID render_target_get_rd_texture(RID p_render_target);
	static RID render_target_get_rd_texture_msaa(RID p_render_target);
	static RID render_target_get_rd_texture_slice(RID p_render_target, uint32_t p_layer);
	static RID render_target_get_rd_backbuffer(RID p_render_target);
	static RID render_target_get_rd_framebuffer(RID p_render_target);
	static RID render_target_get_sdf_texture(RID p_render_target);
	static bool render_target_is_sdf_enabled(RID p_render_target);

	static void render_target_set_backbuffer_uniform_set(RID p_render_target, RID p_uniform_set);
	static void render_target_set_framebuffer_uniform_set(RID p_render_target, RID p_uniform_set);

	static void render_target_copy_to_back_buffer(
		RID p_render_target, const Rect2i& p_region, bool p_gen_mipmaps = false);
	static void render_target_clear_back_buffer(
		RID p_render_target, const Rect2i& p_region, const Color& p_color);
	static void render_target_gen_back_buffer_mipmaps(RID p_render_target, const Rect2i& p_region);

	static void _tex_blit_shader_free();
	static void setup_render_buffer_data(Ref<RenderSceneBuffersRD> p_render_buffers);

	static void _render_scene(RenderDataRD* p_render_data, const Color& p_default_color);
	static void _render_buffers_debug_draw(const RenderDataRD* p_render_data);

	static void _render_material(const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, bool p_cam_orthogonal,
		const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
		const Rect2i& p_region, float p_exposure_normalization);
	static void _render_uv2(const PagedArray<RenderGeometryInstance*>& p_instances,
		RID p_framebuffer, const Rect2i& p_region);
	static void _render_sdfgi(Ref<RenderSceneBuffersRD> p_render_buffers, const Vector3i& p_from,
		const Vector3i& p_size, const AABB& p_bounds,
		const PagedArray<RenderGeometryInstance*>& p_instances, const RID& p_albedo_texture,
		const RID& p_emission_texture, const RID& p_emission_aniso_texture,
		const RID& p_geom_facing_texture, float p_exposure_normalization);
	static void _render_particle_collider_heightfield(RID p_fb, const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, const PagedArray<RenderGeometryInstance*>& p_instances);

	static RID _render_buffers_get_normal_texture(Ref<RenderSceneBuffersRD> p_render_buffers);
	static RID _render_buffers_get_velocity_texture(Ref<RenderSceneBuffersRD> p_render_buffers);

	static void _post_prepass_render(RenderDataRD* p_render_data, bool p_use_gi);

	static bool _has_compositor_effect(
		RSE::CompositorEffectCallbackType p_callback_type, const RenderDataRD* p_render_data);
	static void _render_buffers_ensure_screen_texture(const RenderDataRD* p_render_data);
	static void _render_buffers_copy_screen_texture(const RenderDataRD* p_render_data);
	static void _render_buffers_ensure_depth_texture(const RenderDataRD* p_render_data);
	static void _render_buffers_copy_depth_texture(
		const RenderDataRD* p_render_data, bool p_use_msaa = false);
	static void _render_buffers_post_process_and_tonemap(
		const RenderDataRD* p_render_data, bool p_use_msaa = false);
	static void _post_process_subpass(
		RID p_source_texture, RID p_framebuffer, const RenderDataRD* p_render_data);
	static void _disable_clear_request(const RenderDataRD* p_render_data);

	static void _update_shader_quality_settings() {}

	static bool _debug_draw_can_use_effects(RSE::ViewportDebugDraw p_debug_draw);

	static void _debug_sdfgi_probes(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_framebuffer,
		uint32_t p_view_count, const Projection* p_camera_with_transforms);
	static void _process_compositor_effects(
		RSE::CompositorEffectCallbackType p_callback_type, const RenderDataRD* p_render_data);
	static bool _needs_post_prepass_render(RenderDataRD* p_render_data, bool p_use_gi);
	static void _update_vrs(Ref<RenderSceneBuffersRD> p_render_buffers);
	static bool _compositor_effects_has_flag(const RenderDataRD* p_render_data,
		RSE::CompositorEffectFlags p_flag,
		RSE::CompositorEffectCallbackType p_callback_type =
			RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_ANY);

	/* LIGHTING */

	static void setup_added_reflection_probe(
		const Transform3D& p_transform, const Vector3& p_half_size)
	{
	}

	static void setup_added_light(const RSE::LightType p_type, const Transform3D& p_transform,
		float p_radius, float p_spot_aperture, const Vector2& p_area_size)
	{
	}

	static void setup_added_decal(const Transform3D& p_transform, const Vector3& p_half_size) {}

	/* SKY */

	static RendererRD::SkyRD* get_sky() { return &data->sky; }

	/* SKY API */

	static RID sky_allocate();
	static void sky_initialize(RID p_rid);

	static void sky_set_radiance_size(RID p_sky, int p_radiance_size);
	static void sky_set_mode(RID p_sky, RSE::SkyMode p_mode);
	static void sky_set_material(RID p_sky, RID p_material);
	static Ref<Image> sky_bake_panorama(
		RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size);

	/* ENVIRONMENT API */

	static void environment_glow_set_use_bicubic_upscale(bool p_enable);

	static void environment_set_volumetric_fog_volume_size(int p_size, int p_depth);
	static void environment_set_volumetric_fog_filter_active(bool p_enable);

	static void environment_set_sdfgi_ray_count(RSE::EnvironmentSDFGIRayCount p_ray_count);
	static void environment_set_sdfgi_frames_to_converge(
		RSE::EnvironmentSDFGIFramesToConverge p_frames);
	static void environment_set_sdfgi_frames_to_update_light(
		RSE::EnvironmentSDFGIFramesToUpdateLight p_update);

	static Ref<Image> environment_bake_panorama(
		RID p_env, bool p_bake_irradiance, const Size2i& p_size);

	static _FORCE_INLINE_ bool is_using_physical_light_units()
	{
		return data->use_physical_light_units;
	}

	/* REFLECTION PROBE */

	static RID reflection_probe_create_framebuffer(RID p_color, RID p_depth);

	/* FOG VOLUMES */

	static uint32_t get_volumetric_fog_size() { return data->volumetric_fog_size; }

	static uint32_t get_volumetric_fog_depth() { return data->volumetric_fog_depth; }

	static bool get_volumetric_fog_filter_active() { return data->volumetric_fog_filter_active; }

	static RID fog_volume_instance_create(RID p_fog_volume);
	static void fog_volume_instance_set_transform(
		RID p_fog_volume_instance, const Transform3D& p_transform);
	static void fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active);
	static RID fog_volume_instance_get_volume(RID p_fog_volume_instance);
	static Vector3 fog_volume_instance_get_position(RID p_fog_volume_instance);

	/* GI LIGHT PROBES */

	static RID voxel_gi_instance_create(RID p_base);
	static void voxel_gi_instance_set_transform_to_data(RID p_probe, const Transform3D& p_xform);
	static bool voxel_gi_needs_update(RID p_probe);
	static void voxel_gi_update(RID p_probe, bool p_update_light_instances,
		const Vector<RID>& p_light_instances,
		const PagedArray<RenderGeometryInstance*>& p_dynamic_objects);

	static void voxel_gi_set_quality(RSE::VoxelGIQuality p_quality)
	{
		RendererRD::GI::voxel_gi_quality = p_quality;
	}

	/* RENDER BUFFERS */
	static RDC::DataFormat _render_buffers_get_preferred_color_format();
	static bool _render_buffers_can_be_storage();
	static Ref<RenderSceneBuffers> render_buffers_create();
	static void gi_set_use_half_resolution(bool p_enable);

	static RID render_buffers_get_default_voxel_gi_buffer();

	static void base_uniforms_changed();

	static void render_scene(const Ref<RenderSceneBuffers>& p_render_buffers,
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

	static void render_material(const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, bool p_cam_orthogonal,
		const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
		const Rect2i& p_region);

	static void render_particle_collider_heightfield(RID p_collider, const Transform3D& p_transform,
		const PagedArray<RenderGeometryInstance*>& p_instances);

	static void set_scene_pass(uint64_t p_pass) { data->scene_pass = p_pass; }

	static _FORCE_INLINE_ uint64_t get_scene_pass() { return data->scene_pass; }

	static void screen_space_roughness_limiter_set_active(
		bool p_enable, float p_amount, float p_limit);
	static bool screen_space_roughness_limiter_is_active();
	static float screen_space_roughness_limiter_get_amount();
	static float screen_space_roughness_limiter_get_limit();

	static void positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality);
	static void directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality);

	static void decals_set_filter(RSE::DecalFilter p_filter);
	static void light_projectors_set_filter(RSE::LightProjectorFilter p_filter);
	static void lightmaps_set_bicubic_filter(bool p_enable);
	static void material_set_use_debanding(bool p_enable);

	_FORCE_INLINE_ static RSE::ShadowQuality shadows_quality_get() { return data->shadows_quality; }

	_FORCE_INLINE_ static RSE::ShadowQuality directional_shadow_quality_get()
	{
		return data->directional_shadow_quality;
	}

	static _FORCE_INLINE_ float shadows_quality_radius_get()
	{
		if (!data->shadows_quality_radius) {
			data->shadows_quality_radius = 1.0f;
		}
		return data->shadows_quality_radius;
	}

	static _FORCE_INLINE_ float directional_shadow_quality_radius_get()
	{
		if (!data->directional_shadow_quality_radius) {
			data->directional_shadow_quality_radius = 1.0f;
		}
		return data->directional_shadow_quality_radius;
	}

	_FORCE_INLINE_ static float* directional_penumbra_shadow_kernel_get()
	{
		return data->directional_penumbra_shadow_kernel;
	}

	_FORCE_INLINE_ static float* directional_soft_shadow_kernel_get()
	{
		return data->directional_soft_shadow_kernel;
	}

	_FORCE_INLINE_ static float* penumbra_shadow_kernel_get()
	{
		return data->penumbra_shadow_kernel;
	}

	_FORCE_INLINE_ static float* soft_shadow_kernel_get() { return data->soft_shadow_kernel; }

	_FORCE_INLINE_ static int directional_penumbra_shadow_samples_get()
	{
		return data->directional_penumbra_shadow_samples;
	}

	_FORCE_INLINE_ static bool lightmap_filter_bicubic_get()
	{
		return data->lightmap_filter_bicubic;
	}

	_FORCE_INLINE_ static int directional_soft_shadow_samples_get()
	{
		return data->directional_soft_shadow_samples;
	}

	_FORCE_INLINE_ static int penumbra_shadow_samples_get()
	{
		return data->penumbra_shadow_samples;
	}

	_FORCE_INLINE_ static int soft_shadow_samples_get() { return data->soft_shadow_samples; }

	_FORCE_INLINE_ static RSE::LightProjectorFilter light_projectors_get_filter()
	{
		return data->light_projectors_filter;
	}

	_FORCE_INLINE_ static RSE::DecalFilter decals_get_filter() { return data->decals_filter; }

	_FORCE_INLINE_ static bool material_use_debanding_get() { return data->material_use_debanding; }

	static _FORCE_INLINE_ bool fog_use_legacy_blending_get()
	{
		return data->fog_use_legacy_blending;
	}

	static int get_roughness_layers();
	static bool is_using_radiance_octmap_array();

	static bool free(RID p_rid);

	static void update();

	static void set_debug_draw_mode(RSE::ViewportDebugDraw p_debug_draw);

	_FORCE_INLINE_ static RSE::ViewportDebugDraw get_debug_draw_mode() { return data->debug_draw; }

	static void set_time(double p_time, double p_step);

	static void sdfgi_set_debug_probe_select(const Vector3& p_position, const Vector3& p_dir);

	static bool is_vrs_supported();
	static bool is_dynamic_gi_supported();
	static bool is_volumetric_supported();
	static uint32_t get_max_elements();

	RendererSceneRenderRD() = delete;
	RendererSceneRenderRD(const RendererSceneRenderRD&) = delete;
	RendererSceneRenderRD& operator=(const RendererSceneRenderRD&) = delete;
	~RendererSceneRenderRD() = delete;
};

enum class MultiUmaBufferType : uint8_t
{
	UNIFORM,
	STORAGE,
	VERTEX,
};

/// Interface for making it easier to work with UMA.
///
/// # What is UMA?
///
/// It stands for Unified Memory Architecture. There are two kinds of UMA:
///	 1. HW UMA. This is the case of iGPUs (specially Android, iOS, Apple ARM-based macOS, PS4 & PS5)
///		The CPU and GPU share the same die and same memory. So regular RAM and VRAM are internally
/// the 		same thing. There may be some differences between them in practice due to cache
/// synchronization 		behaviors or the regular BW RAM may be purposely throttled (as is the
/// case of PS4 & PS5).
///  2. "Pretended UMA". On PC Desktop GPUs with ReBAR enabled can pretend VRAM behaves like normal
///		RAM, while internally the data is moved across the PCIe Bus. This can cause differences
///		in execution time of the routines that write to GPU buffers as the region is often uncached
///		(i.e. write-combined) and PCIe latency and BW is vastly different from regular RAM.
///		Without ReBAR, the amount of UMA memory is limited to 256MB (shared by the entire system).
///
/// Since often this type of memory is uncached, it is not well-suited for downloading GPU -> CPU,
/// but rather for uploading CPU -> GPU.
///
/// # When to use UMA buffers?
///
/// UMA buffers have various caveats and improper usage might lead to visual glitches. Therefore
/// they should be used sparingly, where it makes a difference. Does all of the following check?:
///	  1. Data is uploaded from CPU to GPU every (or almost every) frame.
///   2. Data is always uploaded from scratch. Partial uploads are unsupported.
///	  3. If uploading multiple times per frame (e.g. for multiple passes). The amount of times
///      per frame is relatively stable (occasional spikes are fine if using MAX_EXTRA_BUFFERS).
///
/// # Why the caveats?
///
///	This is due to our inability to detect race conditions. If you write to an UMA buffer, submit
///	GPU commands and then write more data to it, we can't guarantee that you won't be writing to a
/// region the GPU is currently reading from. Tools like the validation layers cannot detect this
/// race condition at all, making it very hard to troubleshoot.
///
/// Therefore the safest approach is to use an interface that forces users to upload everything at
/// once. There is one exception for performance: map_raw_for_upload() will return a pointer, and it
/// is your responsibility to make sure you don't use that pointer again after submitting. USE THIS
/// API CALL SPARINGLY AND WITH CARE.
///
/// Since we forbid uploading more data after we've uploaded to it, this Interface will create
/// more buffers. This means users will need more UniformSets (i.e. uniform_set_create).
///
/// # How to use
///
/// Example code 01:
///		MultiUmaBuffer<1> uma_buffer = MultiUmaBuffer<1>("Debug name displayed if run with
///--verbose"); 		uma_buffer.set_uniform_size(0, max_size_bytes);
///
///		for(uint32_t i = 0u; i < num_passes; ++i) {
///			uma_buffer.prepare_for_upload(); // Creates a new buffer (if none exists already)
///											 // of max_size_bytes. Must be called.
///			uma_buffer.upload(0, src_data, size_bytes);
///
///			if(!uniform_set[i]) {
///				RD::Uniform u;
///				u.binding = 1;
///				u.uniform_type = RD::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC;
///				u.append_id(uma_buffer._get(0u));
///				uniform_set[i] = rd->uniform_set_create( ... );
///			}
///		}
///
///	  // On shutdown (or if you need to call set_size again).
///	  uma_buffer.uninit();
///
/// Example code 02:
///
///		uma_buffer.prepare_for_upload();
///		RID rid = uma_buffer.get_for_upload(0u);
///		rd->buffer_update(rid, 0, sizeof(BakeParameters), &bake_parameters);
///		RD::Uniform u; // Skipping full initialization of u. See Example 01.
///		u.append_id(rid);
///
/// Example code 03:
///
///		void *dst_data = uma_buffer.map_raw_for_upload(0u);
///		memcpy(dst_data, src_data, size_bytes);
///		rd->buffer_flush(uma_buffer._get(0u));
///		RD::Uniform u; // Skipping full initialization of u. See Example 01.
///		u.append_id(rid);
///
/// # Tricks
///
///	Godot's shadow mapping code calls uma_buffer.uniform_buffers._get(-p_pass_offset) (i.e. a
/// negative value)
/// because for various reasons its shadow mapping code was written like this:
///
///		for( uint32_t i = 0u; i < num_passes; ++i ) {
///			uma_buffer.prepare_for_upload();
///			uma_buffer.upload(0, src_data, size_bytes);
///		}
///		for( uint32_t i = 0u; i < num_passes; ++i ) {
///			RD::Uniform u;
///			u.binding = 1;
///			u.uniform_type = RD::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC;
///			u.append_id(uma_buffer._get(-(num_passes - 1u - i)));
///			uniform_set[i] = rd->uniform_set_create( ... );
///		}
///
/// Every time prepare_for_upload() is called, uma_buffer._get(-idx) will return a different RID(*).
/// Thus with a negative value we can address previous ones. This is fine as long as the value idx
/// doesn't exceed the number of times the user called prepare_for_upload() for this frame.
///
/// (*)This RID will be returned again on the next frame after the same amount of
/// prepare_for_upload() calls; unless the number of times it was called exceeded MAX_EXTRA_BUFFERS.
///
/// # Template parameters
///
///	## NUM_BUFFERS
///
/// How many buffers we should track. e.g. instead of doing this:
///		MultiUmaBuffer<1> omni_lights = /*...*/;
///		MultiUmaBuffer<1> spot_lights = /*...*/;
///		MultiUmaBuffer<1> directional_lights = /*...*/;
///
///		omni_lights.set_uniform_size(0u, omni_size);
///		spot_lights.set_uniform_size(0u, spot_size);
///		directional_lights.set_uniform_size(0u, dir_size);
///
///		omni_lights.prepare_for_upload();
///		spot_lights.prepare_for_upload();
///		directional_lights.prepare_for_upload();
///
/// You can do this:
///
///		MultiUmaBuffer<3> lights = /*...*/;
///
///		lights.set_uniform_size(0u, omni_size);
///		lights.set_uniform_size(1u, spot_size);
///		lights.set_uniform_size(2u, dir_size);
///
///		lights.prepare_for_upload();
///
/// This approach works as long as all buffers would call prepare_for_upload() at the same time.
/// It saves some overhead.
///
/// ## MAX_EXTRA_BUFFERS
///
/// Upper limit on the number of buffers per frame.
///
/// There are times where rendering might spike for exceptional reasons, calling
/// prepare_for_upload() too many times, never to do that again. This will cause an increase in
/// memory usage that will never be reclaimed until shutdown.
///
/// MAX_EXTRA_BUFFERS can be used to handle such spikes, by deallocating the extra buffers.
/// Example:
///		MultiUmaBuffer<1, 6> buffer;
///
///		// Normal frame (assuming up to 6 passes is considered normal):
///		for(uint32_t i = 0u; i < 6u; ++i) {
///			buffer.prepare_for_upload();
///			...
///			buffer.upload(...);
///		}
///
///		// Exceptional frame:
///		for(uint32_t i = 0u; i < 24u; ++i) {
///			buffer.prepare_for_upload();
///			...
///			buffer.upload(...);
///		}
///
///	After the frame is done, those extra 18 buffers will be deleted.
/// Launching godot with --verbose will print diagnostic information.
template <uint32_t NUM_BUFFERS, uint32_t MAX_EXTRA_BUFFERS = UINT32_MAX>
class MultiUmaBuffer
{
	using BufferInfo = Pair<uint32_t, MultiUmaBufferType>;

	LocalVector<RID> buffers;
	uint32_t curr_idx = UINT32_MAX;
	uint64_t last_frame_mapped = UINT64_MAX;
	const uint32_t max_extra_buffers = MAX_EXTRA_BUFFERS;
#ifdef DEBUG_ENABLED
	const char* debug_name;
#endif

	BufferInfo buffer_info[NUM_BUFFERS];
#ifdef DEV_ENABLED
	bool can_upload[NUM_BUFFERS] = {};
#endif

	void push()
	{
		for (uint32_t i = 0u; i < NUM_BUFFERS; ++i) {
			const BufferInfo& info = buffer_info[i];
			RID buffer;
			switch (info.second) {
			case MultiUmaBufferType::STORAGE:
				buffer = RD::storage_buffer_create(
					info.first, Vector<uint8_t>(), RD::BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT);
				break;
			case MultiUmaBufferType::VERTEX:
				buffer = RD::vertex_buffer_create(
					info.first, Vector<uint8_t>(), RD::BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT);
				break;
			case MultiUmaBufferType::UNIFORM:
			default:
				buffer = RD::uniform_buffer_create(
					info.first, Vector<uint8_t>(), RD::BUFFER_CREATION_DYNAMIC_PERSISTENT_BIT);
				break;
			}
			buffers.push_back(buffer);
		}
	}

public:
	MultiUmaBuffer(const char* p_debug_name)
		: max_extra_buffers(MAX_EXTRA_BUFFERS)
#ifdef DEBUG_ENABLED
		  ,
		  debug_name(p_debug_name)
#endif
	{
		for (uint32_t i = 0u; i < NUM_BUFFERS; ++i) {
			buffer_info[i] = BufferInfo(0u, MultiUmaBufferType::UNIFORM);
		}
	}

#ifdef DEV_ENABLED
	~MultiUmaBuffer() { DEV_ASSERT(buffers.is_empty() && "Forgot to call uninit()!"); }
#endif

	void uninit()
	{
		if (is_print_verbose_enabled()) {
			// 			print_line("MultiUmaBuffer '"
			// #ifdef DEBUG_ENABLED
			// 					+ String(debug_name) +
			// #else
			// 					   "{DEBUG_ENABLED unavailable}"
			// #endif
			// 					"' used a total of " + itos(buffers.size()) +
			// 					" buffers. A large number may indicate a waste of VRAM and can be brought
			// down by tweaking MAX_EXTRA_BUFFERS for this buffer.");
		}

		for (RID buffer : buffers) {
			if (buffer.is_valid()) {
				RD::free_rid(buffer);
			}
		}

		buffers.clear();
	}

	void shrink_to_max_extra_buffers()
	{
		DEV_ASSERT(curr_idx == 0u && "This function can only be called after reset and before "
									 "being upload_and_advance again!");

		uint32_t elem_count = buffers.size();

		if (elem_count > max_extra_buffers) {
			if (is_print_verbose_enabled()) {
				// 				print_line("MultiUmaBuffer '"
				// #ifdef DEBUG_ENABLED
				// 						+ String(debug_name) +
				// #else
				// 						   "{DEBUG_ENABLED unavailable}"
				// #endif
				// 						"' peaked to " + itos(elem_count) + " elements and shrinking it to "
				// + itos(max_extra_buffers) +
				// 						". If you see this message often, then something is wrong with rendering
				// or MAX_EXTRA_BUFFERS needs to be increased.");
			}
		}

		while (elem_count > max_extra_buffers) {
			--elem_count;
			if (buffers[elem_count].is_valid()) {
				RD::free_rid(buffers[elem_count]);
			}
			buffers.remove_at(elem_count);
		}
	}

	uint32_t get_curr_idx() const { return curr_idx; }

	void set_size(uint32_t p_idx, uint32_t p_size_bytes, MultiUmaBufferType p_type)
	{
		DEV_ASSERT(buffers.is_empty());
		buffer_info[p_idx].first = p_size_bytes;
		buffer_info[p_idx].second = p_type;
		curr_idx = UINT32_MAX;
		last_frame_mapped = UINT64_MAX;
	}

	void set_size(uint32_t p_idx, uint32_t p_size_bytes, bool p_is_storage)
	{
		set_size(p_idx, p_size_bytes,
			p_is_storage ? MultiUmaBufferType::STORAGE : MultiUmaBufferType::UNIFORM);
	}

	void set_uniform_size(uint32_t p_idx, uint32_t p_size_bytes)
	{
		set_size(p_idx, p_size_bytes, MultiUmaBufferType::UNIFORM);
	}

	void set_storage_size(uint32_t p_idx, uint32_t p_size_bytes)
	{
		set_size(p_idx, p_size_bytes, MultiUmaBufferType::STORAGE);
	}

	void set_vertex_size(uint32_t p_idx, uint32_t p_size_bytes)
	{
		set_size(p_idx, p_size_bytes, MultiUmaBufferType::VERTEX);
	}

	uint32_t get_size(uint32_t p_idx) const { return buffer_info[p_idx].first; }

	// Gets the raw buffer. Use with care.
	// If you call this function, make sure to have called prepare_for_upload() first.
	// Do not call _get() then prepare_for_upload().
	RID _get(uint32_t p_idx) { return buffers[curr_idx * NUM_BUFFERS + p_idx]; }

	/**
	 * @param p_append	True if you wish to append more data to existing buffer.
	 * @return			False if it's possible to append. True if the internal buffer changed.
	 */
	bool prepare_for_map(bool p_append)
	{
		const uint64_t frames_drawn = RD::get_frames_drawn();

		if (last_frame_mapped == frames_drawn) {
			if (!p_append) {
				++curr_idx;
			}
		}
		else {
			p_append = false;
			curr_idx = 0u;
			if (max_extra_buffers != UINT32_MAX) {
				shrink_to_max_extra_buffers();
			}
		}
		last_frame_mapped = frames_drawn;
		if (curr_idx * NUM_BUFFERS >= buffers.size()) {
			push();
		}

#ifdef DEV_ENABLED
		if (!p_append) {
			for (size_t i = 0u; i < NUM_BUFFERS; ++i) {
				can_upload[i] = true;
			}
		}
#endif
		return !p_append;
	}

	void prepare_for_upload() { prepare_for_map(false); }

	void* map_raw_for_upload(uint32_t p_idx)
	{
#ifdef DEV_ENABLED
		DEV_ASSERT(can_upload[p_idx] &&
				   "Forgot to prepare_for_upload first! Or called get_for_upload/upload() twice.");
		can_upload[p_idx] = false;
#endif
		return RD::buffer_persistent_map_advance(buffers[curr_idx * NUM_BUFFERS + p_idx]);
	}

	RID get_for_upload(uint32_t p_idx)
	{
#ifdef DEV_ENABLED
		DEV_ASSERT(can_upload[p_idx] &&
				   "Forgot to prepare_for_upload first! Or called get_for_upload/upload() twice.");
		can_upload[p_idx] = false;
#endif
		return buffers[curr_idx * NUM_BUFFERS + p_idx];
	}
};

#include "main/splash.gen.h"

#include "core/io/ip.hh"

#include "main/splash.gen.h"

namespace RendererSceneRenderImplementation
{

using ForwardUbershaderConstants = uint32_t;

using RendererGeometryInstanceLightmapSH = std::array<Color, 9>;

using ForwardLTC = Pair<RID, RID>;

struct ForwardLightmapData
{
	float normal_xform[12];
	float texture_size[2];
	float exposure_normalization;
	uint32_t flags;
};

using ForwardLightmapCaptureData = std::array<float, 9 * 4>;

class SceneShaderForwardClustered final
{
private:
	static inline Mutex shader_mutex;

public:
	enum ShaderGroup
	{
		SHADER_GROUP_BASE, // Always compiled at the beginning.
		SHADER_GROUP_ADVANCED,
		SHADER_GROUP_MULTIVIEW,
		SHADER_GROUP_ADVANCED_MULTIVIEW,
	};

	// Not an enum because these values are constants that are processed as numbers
	// to arrive at a unique version for a particular shader.
	enum ShaderVersion : uint16_t
	{
		SHADER_VERSION_DEPTH_PASS = 0,
		SHADER_VERSION_DEPTH_PASS_DP = 1,
		SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS = 2,
		SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI = 3,
		SHADER_VERSION_DEPTH_PASS_MULTIVIEW = 4,
		SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW = 5,
		SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW = 6,
		SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL = 7,
		SHADER_VERSION_DEPTH_PASS_WITH_SDF = 8,
		SHADER_VERSION_COLOR_PASS = 9,
	};

	enum ShaderColorPassFlags
	{
		SHADER_COLOR_PASS_FLAG_UBERSHADER = 1 << 0,
		SHADER_COLOR_PASS_FLAG_SEPARATE_SPECULAR = 1 << 1,
		SHADER_COLOR_PASS_FLAG_LIGHTMAP = 1 << 2,
		SHADER_COLOR_PASS_FLAG_MULTIVIEW = 1 << 3,
		SHADER_COLOR_PASS_FLAG_MOTION_VECTORS = 1 << 4,
		SHADER_COLOR_PASS_FLAG_COUNT = 1 << 5
	};

	enum PipelineVersion
	{
		PIPELINE_VERSION_DEPTH_PASS,
		PIPELINE_VERSION_DEPTH_PASS_DP,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI,
		PIPELINE_VERSION_DEPTH_PASS_WITH_MATERIAL,
		PIPELINE_VERSION_DEPTH_PASS_WITH_SDF,
		PIPELINE_VERSION_DEPTH_PASS_MULTIVIEW,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW,
		PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW,
		PIPELINE_VERSION_COLOR_PASS,
		PIPELINE_VERSION_MAX
	};

	enum PipelineColorPassFlags
	{
		PIPELINE_COLOR_PASS_FLAG_TRANSPARENT = 1 << 0, // Can't combine with SEPARATE_SPECULAR.
		PIPELINE_COLOR_PASS_FLAG_SEPARATE_SPECULAR = 1 << 1, // Can't combine with TRANSPARENT.
		PIPELINE_COLOR_PASS_FLAG_LIGHTMAP = 1 << 2,
		PIPELINE_COLOR_PASS_FLAG_MULTIVIEW = 1 << 3,
		PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS = 1 << 4,
		PIPELINE_COLOR_PASS_FLAG_OPTIONS = 5,
		PIPELINE_COLOR_PASS_FLAG_COMBINATIONS = 1 << PIPELINE_COLOR_PASS_FLAG_OPTIONS,
	};

	struct ShaderSpecialization
	{
		uint32_t packed_0;
		uint32_t packed_1;
		uint32_t packed_2;

		static _FORCE_INLINE_ void _set_bits(uint32_t& r_w, uint32_t p_shift, uint32_t p_mask, uint32_t p_v)
		{
			r_w = (r_w & ~(p_mask << p_shift)) | ((p_v & p_mask) << p_shift);
		}
		_FORCE_INLINE_ void set_use_forward_gi(uint32_t v) { _set_bits(packed_0, 0, 1u, v); }
		_FORCE_INLINE_ void set_use_light_projector(uint32_t v) { _set_bits(packed_0, 1, 1u, v); }
		_FORCE_INLINE_ void set_use_light_soft_shadows(uint32_t v) { _set_bits(packed_0, 2, 1u, v); }
		_FORCE_INLINE_ void set_use_directional_soft_shadows(uint32_t v) { _set_bits(packed_0, 3, 1u, v); }
		_FORCE_INLINE_ void set_decal_use_mipmaps(uint32_t v) { _set_bits(packed_0, 4, 1u, v); }
		_FORCE_INLINE_ void set_projector_use_mipmaps(uint32_t v) { _set_bits(packed_0, 5, 1u, v); }
		_FORCE_INLINE_ void set_use_depth_fog(uint32_t v) { _set_bits(packed_0, 6, 1u, v); }
		_FORCE_INLINE_ void set_use_lightmap_bicubic_filter(uint32_t v) { _set_bits(packed_0, 7, 1u, v); }
		_FORCE_INLINE_ void set_soft_shadow_samples(uint32_t v) { _set_bits(packed_0, 8, 0x3Fu, v); }
		_FORCE_INLINE_ void set_penumbra_shadow_samples(uint32_t v) { _set_bits(packed_0, 14, 0x3Fu, v); }
		_FORCE_INLINE_ void set_directional_soft_shadow_samples(uint32_t v) { _set_bits(packed_0, 20, 0x3Fu, v); }
		_FORCE_INLINE_ void set_directional_penumbra_shadow_samples(uint32_t v) { _set_bits(packed_0, 26, 0x3Fu, v); }
		_FORCE_INLINE_ void set_multimesh(uint32_t v) { _set_bits(packed_1, 0, 1u, v); }
		_FORCE_INLINE_ void set_multimesh_format_2d(uint32_t v) { _set_bits(packed_1, 1, 1u, v); }
		_FORCE_INLINE_ void set_multimesh_has_color(uint32_t v) { _set_bits(packed_1, 2, 1u, v); }
		_FORCE_INLINE_ void set_multimesh_has_custom_data(uint32_t v) { _set_bits(packed_1, 3, 1u, v); }
		_FORCE_INLINE_ void set_fog_use_legacy_blending(uint32_t v) { _set_bits(packed_1, 4, 1u, v); }
		_FORCE_INLINE_ void set_cluster_has_area_light(uint32_t v) { _set_bits(packed_1, 5, 1u, v); }
	};

	using UbershaderConstants = ForwardUbershaderConstants;

	struct ShaderData : public RendererRD::MaterialStorage::ShaderData
	{
		enum DepthDraw
		{
			DEPTH_DRAW_DISABLED,
			DEPTH_DRAW_OPAQUE,
			DEPTH_DRAW_ALWAYS
		};

		enum DepthTest
		{
			DEPTH_TEST_DISABLED,
			DEPTH_TEST_ENABLED,
			DEPTH_TEST_ENABLED_INVERTED,
		};

		enum CullVariant
		{
			CULL_VARIANT_NORMAL,
			CULL_VARIANT_REVERSED,
			CULL_VARIANT_DOUBLE_SIDED,
			CULL_VARIANT_MAX

		};

		enum AlphaAntiAliasing
		{
			ALPHA_ANTIALIASING_OFF,
			ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE,
			ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE
		};

		enum StencilFlags
		{
			STENCIL_FLAG_READ = 1,
			STENCIL_FLAG_WRITE = 2,
			STENCIL_FLAG_WRITE_DEPTH_FAIL = 4,
		};

		enum StencilCompare
		{
			STENCIL_COMPARE_LESS,
			STENCIL_COMPARE_EQUAL,
			STENCIL_COMPARE_LESS_OR_EQUAL,
			STENCIL_COMPARE_GREATER,
			STENCIL_COMPARE_NOT_EQUAL,
			STENCIL_COMPARE_GREATER_OR_EQUAL,
			STENCIL_COMPARE_ALWAYS,
			STENCIL_COMPARE_MAX // Not an actual operator, just the amount of operators.
		};

		struct PipelineKey
		{
			RD::VertexFormatID vertex_format_id;
			RD::FramebufferFormatID framebuffer_format_id;
			RDC::PolygonCullMode cull_mode = RDC::POLYGON_CULL_MAX;
			RSE::PrimitiveType primitive_type = RSE::PRIMITIVE_MAX;
			PipelineVersion version = PipelineVersion::PIPELINE_VERSION_MAX;
			uint32_t color_pass_flags = 0;
			ShaderSpecialization shader_specialization = {};
			uint32_t wireframe = false;
			uint32_t ubershader = false;

			uint32_t hash() const
			{
				uint32_t h = hash_murmur3_one_64(vertex_format_id);
				h = hash_murmur3_one_32(framebuffer_format_id, h);
				h = hash_murmur3_one_32(cull_mode, h);
				h = hash_murmur3_one_32(primitive_type, h);
				h = hash_murmur3_one_32(version, h);
				h = hash_murmur3_one_32(color_pass_flags, h);
				h = hash_murmur3_one_32(shader_specialization.packed_0, h);
				h = hash_murmur3_one_32(shader_specialization.packed_1, h);
				h = hash_murmur3_one_32(shader_specialization.packed_2, h);
				h = hash_murmur3_one_32(wireframe, h);
				h = hash_murmur3_one_32(ubershader, h);
				return hash_fmix32(h);
			}
		};

		void _create_pipeline(PipelineKey p_pipeline_key);
		PipelineHashMapRD<PipelineKey, ShaderData, void (ShaderData::*)(PipelineKey)>
			pipeline_hash_map;

		RID version;

		static const uint32_t VERTEX_INPUT_MASKS_SIZE =
			ShaderVersion::SHADER_VERSION_COLOR_PASS * 2 + SHADER_COLOR_PASS_FLAG_COUNT;
		std::atomic<uint64_t> vertex_input_masks[VERTEX_INPUT_MASKS_SIZE] = {};

		Vector<ShaderCompiler::GeneratedCodeTexture> texture_uniforms;

		Vector<uint32_t> ubo_offsets;
		uint32_t ubo_size = 0;

		String code;

		DepthDraw depth_draw = DEPTH_DRAW_OPAQUE;
		DepthTest depth_test = DEPTH_TEST_ENABLED;

		int blend_mode = BLEND_MODE_MIX;
		int depth_test_disabledi = 0;
		int depth_test_invertedi = 0;
		int alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;

		bool uses_point_size = false;
		bool uses_alpha = false;
		bool uses_blend_alpha = false;
		bool uses_alpha_clip = false;
		bool uses_alpha_antialiasing = false;
		bool uses_depth_prepass_alpha = false;
		bool uses_discard = false;
		bool uses_roughness = false;
		bool uses_normal = false;
		bool uses_tangent = false;
		bool writes_tangent = false;
		bool uses_particle_trails = false;
		bool uses_normal_map = false;
		bool uses_bent_normal_map = false;
		bool wireframe = false;

		bool unshaded = false;
		bool uses_vertex = false;
		bool uses_position = false;
		bool uses_sss = false;
		bool uses_transmittance = false;
		bool uses_screen_texture = false;
		bool uses_depth_texture = false;
		bool uses_normal_texture = false;
		bool uses_time = false;
		bool uses_vertex_time = false;
		bool uses_fragment_time = false;
		bool writes_modelview_or_projection = false;
		bool uses_world_coordinates = false;
		bool uses_screen_texture_mipmaps = false;
		bool uses_z_clip_scale = false;
		RSE::CullMode cull_mode = RSE::CULL_MODE_DISABLED;

		bool stencil_enabled = false;
		uint32_t stencil_flags = 0;
		StencilCompare stencil_compare = STENCIL_COMPARE_LESS;
		uint32_t stencil_reference = 0;

		uint64_t last_pass = 0;
		uint32_t index = 0;

		_FORCE_INLINE_ bool uses_alpha_pass() const
		{
			bool has_read_screen_alpha =
				uses_screen_texture || uses_depth_texture || uses_normal_texture;
			bool has_base_alpha = (uses_alpha && (!uses_alpha_clip || uses_alpha_antialiasing)) ||
								  has_read_screen_alpha;
			bool has_blend_alpha = uses_blend_alpha;
			bool has_alpha = has_base_alpha || has_blend_alpha;
			bool no_depth_draw = depth_draw == DEPTH_DRAW_DISABLED;
			bool no_depth_test = depth_test != DEPTH_TEST_ENABLED;
			return has_alpha || has_read_screen_alpha || no_depth_draw || no_depth_test;
		}

		_FORCE_INLINE_ bool uses_depth_in_alpha_pass() const
		{
			bool no_depth_draw = depth_draw == DEPTH_DRAW_DISABLED;
			bool no_depth_test = depth_test != DEPTH_TEST_ENABLED;
			return (uses_depth_prepass_alpha || uses_alpha_antialiasing) &&
				   !(no_depth_draw || no_depth_test);
		}

		_FORCE_INLINE_ bool uses_shared_shadow_material() const
		{
			bool backface_culling = cull_mode == RSE::CULL_MODE_BACK;
			return !uses_particle_trails && !writes_modelview_or_projection && !uses_vertex &&
				   !uses_position && !uses_discard && !uses_depth_prepass_alpha &&
				   !uses_alpha_clip && !uses_alpha_antialiasing && backface_culling &&
				   !uses_point_size && !uses_world_coordinates && !wireframe &&
				   !uses_z_clip_scale && !stencil_enabled;
		}

		virtual bool is_animated() const;
		virtual void set_code(const String& p_Code);
		virtual bool casts_shadows() const;
		virtual RenderingServerTypes::ShaderNativeSourceCode get_native_source_code() const;
		virtual Pair<ShaderRD*, RID> get_native_shader_and_version() const;
		uint16_t _get_shader_version(PipelineVersion p_pipeline_version,
			uint32_t p_color_pass_flags, bool p_ubershader) const;
		RID _get_shader_variant(uint16_t p_shader_version) const;
		void _clear_vertex_input_mask_cache();
		RID get_shader_variant(PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags,
			bool p_ubershader) const;
		uint64_t get_vertex_input_mask(
			PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader);
		RDC::PolygonCullMode get_cull_mode_from_cull_variant(CullVariant p_cull_variant);
		bool is_valid() const;

		SelfList<ShaderData> shader_list_element;
		ShaderData();
		virtual ~ShaderData() = default;
	};

	static RendererRD::MaterialStorage::ShaderData* _create_shader_func();

	static RendererRD::MaterialStorage::ShaderData* _create_shader_funcs()
	{
		return _create_shader_func();
	}

	using MaterialData = RendererRD::MaterialStorage::TypedMaterialData<ShaderData, true>;

	static RendererRD::MaterialStorage::MaterialData* _create_material_func(ShaderData* p_shader);

	static RendererRD::MaterialStorage::MaterialData* _create_material_funcs(
		RendererRD::MaterialStorage::ShaderData* p_shader)
	{
		return _create_material_func(static_cast<ShaderData*>(p_shader));
	}

	struct Data
	{
		SelfList<ShaderData>::List shader_list;
		ShaderRD shader{SceneForwardClusteredShaderRD()};
		ShaderCompiler compiler;
		bool emulate_point_size = false;

		RID default_shader;
		RID default_material;
		RID overdraw_material_shader;
		RID overdraw_material;
		RID debug_shadow_splits_material_shader;
		RID debug_shadow_splits_material;
		RID default_shader_rd;
		RID default_multiview_shader_rd; // This is lazily initialized, use "get_default_shader_rd"
										 // instead.
		RID default_shader_sdfgi_rd;

		RID default_vec4_xform_buffer;
		RID default_vec4_xform_uniform_set;

		RID shadow_sampler;

		RID default_material_uniform_set;
		ShaderData* default_material_shader_ptr = nullptr;

		RID overdraw_material_uniform_set;
		ShaderData* overdraw_material_shader_ptr = nullptr;

		RID debug_shadow_splits_material_uniform_set;
		ShaderData* debug_shadow_splits_material_shader_ptr = nullptr;

		ShaderSpecialization default_specialization = {};

		uint32_t pipeline_compilations[RSE::PIPELINE_SOURCE_MAX] = {};
	};

	static inline Data* data = nullptr;

	static void initialize(const String& p_defines = String());
	static void finalize();
	static _FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	static void init(const String p_defines);
	static void set_default_specialization(const ShaderSpecialization& p_specialization);
	static void enable_multiview_shader_group();
	static void enable_advanced_shader_group(bool p_needs_multiview = false);
	static bool is_multiview_shader_group_enabled();
	static bool is_advanced_shader_group_enabled(bool p_multiview);
	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);
	static RID get_default_shader_rd(bool p_is_multiview = false);

	SceneShaderForwardClustered() = delete;
	SceneShaderForwardClustered(const SceneShaderForwardClustered&) = delete;
	SceneShaderForwardClustered& operator=(const SceneShaderForwardClustered&) = delete;
	~SceneShaderForwardClustered() = delete;
};

} // namespace RendererSceneRenderImplementation
#endif // !VOLTAIRE_GAME_MODULE

#endif // SERVERS_RENDERING_RD_STORAGE_H
