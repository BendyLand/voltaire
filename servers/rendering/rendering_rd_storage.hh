/**************************************************************************/
/*  rendering_rd_storage.hh                                               */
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
#ifndef MAIN_SPLASH_GEN_H
#define MAIN_SPLASH_GEN_H
#define _VLTR_TEMP_SKIP_MAIN_SPLASH_ASSETS
#endif
#define DEFINE_RD_SHADERS_GEN
#include "main/splash.gen.h"
#undef DEFINE_RD_SHADERS_GEN
#ifdef _VLTR_TEMP_SKIP_MAIN_SPLASH_ASSETS
#undef MAIN_SPLASH_GEN_H
#undef _VLTR_TEMP_SKIP_MAIN_SPLASH_ASSETS
#endif
#include "core/io/ip.hh"
#include "core/string/ustring.hh"
#include "core/io/ip.hh"
#include "core/string/ustring.hh"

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
using TextureAtlasRD = FlatTuple<HashMap<RID, TextureAtlasTexture>, RID, RID, Vector<TextureAtlasMipMap>, int, Size2i, bool>;
inline TextureAtlasRD make_texture_atlas_rd()
{
	return TextureAtlasRD(HashMap<RID, TextureAtlasTexture>(), RID(), RID(), Vector<TextureAtlasMipMap>(), 1, Size2i(), false);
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

	using CanvasTextureInfo = FlatTuple<RID, RID, RID, RID, Size2i, Color, float, bool, bool>;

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

	using CanvasTextureCache = FixedArray<RID, 3>;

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

	using Decal = FlatTuple<Dependency, Vector3, FixedArray<RID, RSE::DECAL_TEXTURE_MAX>, float, float, Color, uint32_t, bool, float, float, float, float, float>;
	static inline Decal make_decal()
	{
		return Decal(Dependency(), Vector3(2, 2, 2), FixedArray<RID, RSE::DECAL_TEXTURE_MAX>{}, 1.0f, 1.0f, Color(1, 1, 1, 1), 0xFFFFFFFF, false, 40.0f, 10.0f, 0.3f, 0.3f, 0.0f);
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

	using TextureFromRDFormat = FlatTuple<RenderingDeviceCommons::DataFormat, RenderingDeviceCommons::DataFormat, Image::Format, RenderingDeviceCommons::TextureSwizzle, RenderingDeviceCommons::TextureSwizzle, RenderingDeviceCommons::TextureSwizzle, RenderingDeviceCommons::TextureSwizzle>;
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
		if (tuple_get<0>(decal_atlas).has(p_texture)) {
			return tuple_get<0>(decal_atlas)[p_texture].second;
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
		if (tuple_get<0>(area_light_atlas).has(p_texture)) {
			return tuple_get<0>(area_light_atlas)[p_texture].second;
		}
		return Rect2();
	}

	static Size2i area_light_atlas_get_size() { return tuple_get<5>(area_light_atlas); }

	static int area_light_atlas_get_mipmaps() { return tuple_get<4>(area_light_atlas); }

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

	// Render target internal helpers.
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

	using Variable = FlatTuple<HashSet<RID>, RSE::GlobalShaderParameterType, int32_t, int32_t>;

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

	using Version = FlatTuple<RD::VertexFormatID, RD::FramebufferFormatID, uint32_t, bool, uint32_t, RID>;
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
			if (tuple_get<0>(versions[i]) == p_vertex_format_id &&
				tuple_get<1>(versions[i]) == p_framebuffer_format_id &&
				tuple_get<3>(versions[i]) == p_wireframe && tuple_get<2>(versions[i]) == p_render_pass &&
				tuple_get<4>(versions[i]) == p_bool_specializations) {
				result = tuple_get<5>(versions[i]);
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
	struct TypedMaterialData final : public MaterialData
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

	using Shader = FlatTuple<Mutex*, ShaderData*, String, String, ShaderType, HashMap<String, HashMap<int, RID>>, HashSet<Material*>, bool>;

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

    using Data = Pair<PagedAllocator<Cache>, Pair<FixedArray<Cache*, HASH_TABLE_SIZE>, uint32_t>>;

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

	using Data = Pair<PagedAllocator<Cache>, Pair<FixedArray<Cache*, HASH_TABLE_SIZE>, uint32_t>>;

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

	using VolumetricFogSettings = FlatTuple<Vector2i, double, bool, uint32_t, bool, RID, RID, RID, RID, RID, RID, RID, RID, RID, Ref<VolumetricFog>, ClusterBuilderRD*, Ref<GI::SDFGI>, Ref<GI::RenderBuffersGI>, RID, SkyRD*>;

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
	using BokehBuffers = FlatTuple<Size2i, RID, RID, RID, FixedArray<RID, 2>, RID, RID, FixedArray<RID, 2>, RID, FixedArray<RID, 4>>;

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

	using TonemapSettings = FlatTuple<bool, RSE::EnvironmentGlowBlendMode, float, float, FixedArray<float, 7>, Vector2i, bool, RID, RID, RSE::EnvironmentToneMapper, FixedArray<float, 4>, float, float, float, bool, float, RID, float, bool, float, float, float, bool, bool, RID, bool, DebandingMode, Vector2i, Vector2i, uint32_t, bool, bool>;
	static inline TonemapSettings make_tonemap_settings()
	{
		return TonemapSettings(false, RSE::ENV_GLOW_BLEND_MODE_SCREEN, 0.3f, 0.0f, FixedArray<float, 7>{{1.0f, 0.8f, 0.4f, 0.1f, 0.0f, 0.0f, 0.0f}}, Vector2i(), false, RID(), RID(), RSE::ENV_TONE_MAPPER_LINEAR, FixedArray<float, 4>{{0.0f, 0.0f, 0.0f, 0.0f}}, 1.0f, 1.0f, 1.0f, false, 0.5f, RID(), 1.0f, false, 1.0f, 1.0f, 1.0f, false, false, RID(), false, DEBANDING_MODE_DISABLED, Vector2i(), Vector2i(), 1, true, false);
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

#endif // !VOLTAIRE_GAME_MODULE

#include "servers/rendering/rendering_rd_scene.hh"

#endif // SERVERS_RENDERING_RD_STORAGE_H
