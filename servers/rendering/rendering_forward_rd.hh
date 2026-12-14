/**************************************************************************/
/*  rendering_forward_rd.hh                                               */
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

#ifndef SERVERS_RENDERING_FORWARD_RD_H
#define SERVERS_RENDERING_FORWARD_RD_H

#ifndef VOLTAIRE_GAME_MODULE

#define RB_SCOPE_FORWARD_CLUSTERED SNAME("forward_clustered")

#define RB_TEX_SPECULAR SNAME("specular")
#define RB_TEX_SPECULAR_MSAA SNAME("specular_msaa")
#define RB_TEX_NORMAL_ROUGHNESS SNAME("normal_roughness")
#define RB_TEX_NORMAL_ROUGHNESS_MSAA SNAME("normal_roughness_msaa")
#define RB_TEX_VOXEL_GI SNAME("voxel_gi")
#define RB_TEX_VOXEL_GI_MSAA SNAME("voxel_gi_msaa")

namespace RendererSceneRenderImplementation
{

class RenderForwardClustered final
{
	friend SceneShaderForwardClustered;

	enum
	{
		SCENE_UNIFORM_SET = 0,
		RENDER_PASS_UNIFORM_SET = 1,
		TRANSFORMS_UNIFORM_SET = 2,
		MATERIAL_UNIFORM_SET = 3,
	};

	enum
	{
		SDFGI_MAX_CASCADES = 8,
		MAX_VOXEL_GI_INSTANCESS = 8,
		MAX_LIGHTMAPS = 8,
		MAX_VOXEL_GI_INSTANCESS_PER_INSTANCE = 2,
		INSTANCE_DATA_BUFFER_MIN_SIZE = 4096
	};

	enum RenderListType
	{
		RENDER_LIST_OPAQUE,	   // used for opaque objects
		RENDER_LIST_MOTION,	   // used for opaque objects with motion
		RENDER_LIST_ALPHA,	   // used for transparent objects
		RENDER_LIST_SECONDARY, // used for shadows and other objects
		RENDER_LIST_MAX
	};

public:
	/* Framebuffer */

	class RenderBufferDataForwardClustered final : public RefCounted
	{

	private:
		RenderSceneBuffersRD* render_buffers = nullptr;
		RendererRD::FSR2Context* fsr2_context = nullptr;
#ifdef METAL_MFXTEMPORAL_ENABLED
		RendererRD::MFXTemporalContext* mfx_temporal_context = nullptr;
#endif

	public:
		ClusterBuilderRD* cluster_builder = nullptr;

		Projection ss_effects_data_ssil_last_frame_projections[RendererSceneRender::MAX_RENDER_VIEWS];
		Transform3D ss_effects_data_ssil_last_frame_transform;
		Projection ss_effects_data_ssr_last_frame_projections[RendererSceneRender::MAX_RENDER_VIEWS];
		Transform3D ss_effects_data_ssr_last_frame_transform;
		RendererRD::SSEffects::SSRenderBuffers ss_effects_data_ssil;
		RendererRD::SSEffects::SSRenderBuffers ss_effects_data_ssao;
		RendererRD::SSEffects::SSRRenderBuffers ss_effects_data_ssr = {Size2i(), {1, false}};

		enum DepthFrameBufferType
		{
			DEPTH_FB,
			DEPTH_FB_ROUGHNESS,
			DEPTH_FB_ROUGHNESS_VOXELGI
		};

		RID render_sdfgi_uniform_set;

		void ensure_specular();

		bool has_specular() const
		{
			return render_buffers->has_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR);
		}

		RID get_specular() const
		{
			return render_buffers->get_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR);
		}

		RID get_specular(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR, p_layer, 0);
		}

		RID get_specular_msaa(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR_MSAA, p_layer, 0);
		}

		void ensure_normal_roughness_texture();

		bool has_normal_roughness() const
		{
			return render_buffers->has_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS);
		}

		RID get_normal_roughness() const
		{
			return render_buffers->get_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS);
		}

		RID get_normal_roughness(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS, p_layer, 0);
		}

		RID get_normal_roughness_msaa() const
		{
			return render_buffers->get_texture(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS_MSAA);
		}

		RID get_normal_roughness_msaa(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS_MSAA, p_layer, 0);
		}

		void ensure_voxelgi();

		bool has_voxelgi() const
		{
			return render_buffers->has_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI);
		}

		RID get_voxelgi() const
		{
			return render_buffers->get_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI);
		}

		RID get_voxelgi(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI, p_layer, 0);
		}

		RID get_voxelgi_msaa(uint32_t p_layer)
		{
			return render_buffers->get_texture_slice(
				RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI_MSAA, p_layer, 0);
		}

		void ensure_fsr2(RendererRD::FSR2Effect* p_effect);

		RendererRD::FSR2Context* get_fsr2_context() const { return fsr2_context; }

#ifdef METAL_MFXTEMPORAL_ENABLED
		bool ensure_mfx_temporal(RendererRD::MFXTemporalEffect* p_effect);

		RendererRD::MFXTemporalContext* get_mfx_temporal_context() const
		{
			return mfx_temporal_context;
		}
#endif

		RID get_color_only_fb();
		RID get_color_pass_fb(uint32_t p_color_pass_flags);
		RID get_depth_fb(DepthFrameBufferType p_type = DEPTH_FB);
		RID get_specular_only_fb();
		RID get_velocity_only_fb();

		void configure(RenderSceneBuffersRD* p_render_buffers);
		void free_data();

		static RDC::DataFormat get_specular_format();
		static uint32_t get_specular_usage_bits(bool p_resolve, bool p_msaa, bool p_storage);
		static RDC::DataFormat get_normal_roughness_format();
		static uint32_t get_normal_roughness_usage_bits(
			bool p_resolve, bool p_msaa, bool p_storage);
		static RDC::DataFormat get_voxelgi_format();
		static uint32_t get_voxelgi_usage_bits(bool p_resolve, bool p_msaa, bool p_storage);
	};

public:
	static void setup_render_buffer_data(Ref<RenderSceneBuffersRD> p_render_buffers);
private:

	static void _update_render_base_uniform_set();
	static RID _setup_sdfgi_render_pass_uniform_set(RID p_albedo_texture, RID p_emission_texture,
		RID p_emission_aniso_texture, RID p_geom_facing_texture,
		const RendererRD::Samplers& p_samplers, uint32_t p_uniform_buffer_index);
	static RID _setup_render_pass_uniform_set(RenderListType p_render_list,
		const RenderDataRD* p_render_data, bool p_is_multiview, RID p_radiance_texture,
		const RendererRD::Samplers& p_samplers, uint32_t p_uniform_buffer_index,
		bool p_use_directional_shadow_atlas = false);



	using LTC = ForwardLTC;

	enum PassMode
	{
		PASS_MODE_COLOR,
		PASS_MODE_SHADOW,
		PASS_MODE_SHADOW_DP,
		PASS_MODE_DEPTH,
		PASS_MODE_DEPTH_NORMAL_ROUGHNESS,
		PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI,
		PASS_MODE_DEPTH_MATERIAL,
		PASS_MODE_SDF,
		PASS_MODE_MAX
	};

	enum ColorPassFlags
	{
		COLOR_PASS_FLAG_TRANSPARENT = 1 << 0,
		COLOR_PASS_FLAG_SEPARATE_SPECULAR = 1 << 1,
		COLOR_PASS_FLAG_MULTIVIEW = 1 << 2,
		COLOR_PASS_FLAG_MOTION_VECTORS = 1 << 3,
	};

	struct GeometryInstanceSurfaceDataCache;
	using RenderElementInfo = uint64_t;
	static constexpr uint32_t MAX_ELEMENT_REPEATS = (1u << 20) - 1u;

	using RenderListParameters = FlatTuple<GeometryInstanceSurfaceDataCache**, RenderElementInfo*, int, bool, PassMode, uint32_t, bool, uint32_t, RID, bool, Vector2, float, float, RD::FramebufferFormatID, uint32_t, bool, SceneShaderForwardClustered::ShaderSpecialization>;
	static inline RenderListParameters make_render_list_params(GeometryInstanceSurfaceDataCache** p_elements,
		RenderElementInfo* p_element_info, int p_element_count, bool p_reverse_cull,
		PassMode p_pass_mode, uint32_t p_color_pass_flags, bool p_no_gi,
		bool p_use_directional_soft_shadows, RID p_render_pass_uniform_set,
		bool p_force_wireframe = false, const Vector2& p_uv_offset = Vector2(),
		float p_lod_distance_multiplier = 0.0f, float p_screen_mesh_lod_threshold = 0.0f,
		uint32_t p_view_count = 1, uint32_t p_element_offset = 0,
		SceneShaderForwardClustered::ShaderSpecialization p_base_specialization = {})
	{
		return RenderListParameters(p_elements, p_element_info, p_element_count, p_reverse_cull, p_pass_mode, p_color_pass_flags, p_no_gi, p_view_count, p_render_pass_uniform_set, p_force_wireframe, p_uv_offset, p_lod_distance_multiplier, p_screen_mesh_lod_threshold, 0, p_element_offset, p_use_directional_soft_shadows, p_base_specialization);
	}

	using LightmapData = ForwardLightmapData;
	using LightmapCaptureData = ForwardLightmapCaptureData;

	// When changing any of these enums, remember to change the corresponding enums in the shader
	// files as well.
	enum
	{
		INSTANCE_DATA_FLAG_MULTIMESH_INDIRECT = 1 << 2,
		INSTANCE_DATA_FLAGS_DYNAMIC = 1 << 3,
		INSTANCE_DATA_FLAGS_NON_UNIFORM_SCALE = 1 << 4,
		INSTANCE_DATA_FLAG_USE_GI_BUFFERS = 1 << 5,
		INSTANCE_DATA_FLAG_USE_SDFGI = 1 << 6,
		INSTANCE_DATA_FLAG_USE_LIGHTMAP_CAPTURE = 1 << 7,
		INSTANCE_DATA_FLAG_USE_LIGHTMAP = 1 << 8,
		INSTANCE_DATA_FLAG_USE_SH_LIGHTMAP = 1 << 9,
		INSTANCE_DATA_FLAG_USE_VOXEL_GI = 1 << 10,
		INSTANCE_DATA_FLAG_PARTICLES = 1 << 11,
		INSTANCE_DATA_FLAG_MULTIMESH = 1 << 12,
		INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D = 1 << 13,
		INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR = 1 << 14,
		INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA = 1 << 15,
		INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_SHIFT = 16,
		INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_MASK = 0xFF,
		INSTANCE_DATA_FLAGS_FADE_SHIFT = 24,
		INSTANCE_DATA_FLAGS_FADE_MASK = 0xFFUL << INSTANCE_DATA_FLAGS_FADE_SHIFT
	};

	struct SceneState
	{
		// This struct is loaded into Set 1 - Binding 1, populated at start of rendering a frame,
		// must match with shader code
		struct UBO
		{
			uint32_t cluster_shift;
			uint32_t cluster_width;
			uint32_t cluster_type_size;
			uint32_t max_cluster_element_count_div_32;

			uint32_t ss_effects_flags;
			float ssao_light_affect;
			float ssao_ao_affect;
			uint32_t pad1;

			float sdf_to_bounds[16];

			int32_t sdf_offset[3];
			uint32_t pad2;

			int32_t sdf_size[3];
			uint32_t gi_upscale_for_msaa;

			uint32_t volumetric_fog_enabled;
			float volumetric_fog_inv_length;
			float volumetric_fog_detail_spread;
			uint32_t volumetric_fog_pad;
		};

		using PushConstantUbershader = PushConstantUbershaderT<SceneShaderForwardClustered>;

		struct PushConstant
		{
			uint32_t base_index; //
			uint32_t uv_offset;	 // packed
			uint32_t multimesh_motion_vectors_current_offset;
			uint32_t multimesh_motion_vectors_previous_offset;
			PushConstantUbershader ubershader;
		};

		struct InstanceData
		{
			float transform[12];
			float compressed_aabb_position[4];
			float compressed_aabb_size[4];
			float uv_scale[4];
			uint32_t flags;
			uint32_t instance_uniforms_ofs; // base offset in global buffer for instance variables
			uint32_t gi_offset; // GI information when using lightmapping (VCT or lightmap index)
			uint32_t layer_mask;
			float prev_transform[12];
			float lightmap_uv_scale[4];
#ifdef REAL_T_IS_DOUBLE
			float model_precision[4];
			float prev_model_precision[4];
#endif

			// These setters allow us to copy the data over with operation when using floats.
			inline void set_lightmap_uv_scale(const Rect2& p_rect)
			{
#ifdef REAL_T_IS_DOUBLE
				lightmap_uv_scale[0] = p_rect.position.x;
				lightmap_uv_scale[1] = p_rect.position.y;
				lightmap_uv_scale[2] = p_rect.size.x;
				lightmap_uv_scale[3] = p_rect.size.y;
#else
				Rect2* rect = reinterpret_cast<Rect2*>(lightmap_uv_scale);
				*rect = p_rect;
#endif
			}

			inline void set_compressed_aabb(const AABB& p_aabb)
			{
#ifdef REAL_T_IS_DOUBLE
				compressed_aabb_position[0] = p_aabb.position.x;
				compressed_aabb_position[1] = p_aabb.position.y;
				compressed_aabb_position[2] = p_aabb.position.z;

				compressed_aabb_size[0] = p_aabb.size.x;
				compressed_aabb_size[1] = p_aabb.size.y;
				compressed_aabb_size[2] = p_aabb.size.z;
#else
				Vector3* compressed_aabb_position_vec3 =
					reinterpret_cast<Vector3*>(compressed_aabb_position);
				Vector3* compressed_aabb_size_vec3 =
					reinterpret_cast<Vector3*>(compressed_aabb_size);
				*compressed_aabb_position_vec3 = p_aabb.position;
				*compressed_aabb_size_vec3 = p_aabb.size;
#endif
			}

			inline void set_uv_scale(const Vector4& p_uv_scale)
			{
#ifdef REAL_T_IS_DOUBLE
				uv_scale[0] = p_uv_scale.x;
				uv_scale[1] = p_uv_scale.y;
				uv_scale[2] = p_uv_scale.z;
				uv_scale[3] = p_uv_scale.w;
#else
				Vector4* uv_scale_vec4 = reinterpret_cast<Vector4*>(uv_scale);
				*uv_scale_vec4 = p_uv_scale;
#endif
			}
		};

		static_assert(std::is_trivially_destructible_v<InstanceData>);
		static_assert(std::is_trivially_constructible_v<InstanceData>);

		UBO ubo;

		LocalVector<RID> uniform_buffers;
		LocalVector<RID> implementation_uniform_buffers;
		uint32_t used_uniform_buffer_count = 0;

		LightmapData lightmaps[MAX_LIGHTMAPS];
		RID lightmap_ids[MAX_LIGHTMAPS];
		bool lightmap_has_sh[MAX_LIGHTMAPS];
		uint32_t lightmaps_used = 0;
		uint32_t max_lightmaps;
		RID lightmap_buffer;

		MultiUmaBuffer<1u> instance_buffer[RENDER_LIST_MAX] = {
			MultiUmaBuffer<1u>("RENDER_LIST_OPAQUE"), MultiUmaBuffer<1u>("RENDER_LIST_MOTION"),
			MultiUmaBuffer<1u>("RENDER_LIST_ALPHA"), MultiUmaBuffer<1u>("RENDER_LIST_SECONDARY")};
		InstanceData* curr_gpu_ptr[RENDER_LIST_MAX] = {};

		LightmapCaptureData* lightmap_captures = nullptr;
		uint32_t max_lightmap_captures;
		RID lightmap_capture_buffer;

		RID voxelgi_ids[MAX_VOXEL_GI_INSTANCESS];
		uint32_t voxelgis_used = 0;

		bool used_screen_texture = false;
		bool used_normal_texture = false;
		bool used_depth_texture = false;
		bool used_sss = false;
		bool used_lightmap = false;
		bool used_opaque_stencil = false;

		using ShadowPass = SceneShadowPassT<PassMode>;

		LocalVector<ShadowPass> shadow_passes;

		void grow_instance_buffer(
			RenderListType p_render_list, uint32_t p_req_element_count, bool p_append);
	};

	static uint32_t _setup_environment(const RenderDataRD* p_render_data, bool p_no_fog,
		const Size2i& p_screen_size, const Size2& p_viewport_size, const Color& p_default_bg_color,
		bool p_opaque_render_buffers = false, bool p_apply_alpha_multiplier = false,
		bool p_pancake_shadows = false);
	static void _setup_voxelgis(const PagedArray<RID>& p_voxelgis);
	static void _setup_lightmaps(const RenderDataRD* p_render_data, const PagedArray<RID>& p_lightmaps,
		const Transform3D& p_cam_transform);



	static_assert(std::is_trivially_destructible_v<RenderElementInfo>);
	static_assert(std::is_trivially_constructible_v<RenderElementInfo>);

	template <PassMode p_pass_mode, uint32_t p_color_pass_flags = 0>
	static _FORCE_INLINE_ void _render_list_template(RenderingDevice::DrawListID p_draw_list,
		RenderingDevice::FramebufferFormatID p_framebuffer_Format, RenderListParameters* p_params,
		uint32_t p_from_element, uint32_t p_to_element);
	static void _render_list(RenderingDevice::DrawListID p_draw_list,
		RenderingDevice::FramebufferFormatID p_framebuffer_Format, RenderListParameters* p_params,
		uint32_t p_from_element, uint32_t p_to_element);
	static void _render_list_with_draw_list(RenderListParameters* p_params, RID p_framebuffer,
		uint32_t p_draw_flags = RD::DRAW_DEFAULT_ALL,
		const Vector<Color>& p_clear_color_values = Vector<Color>(),
		float p_clear_depth_value = 0.0, uint32_t p_clear_stencil_value = 0,
		const Rect2& p_region = Rect2());

	static void _fill_instance_data(RenderListType p_render_list, int* p_render_info = nullptr,
		uint32_t p_offset = 0, int32_t p_max_elements = -1, bool p_update_buffer = true);
	static void _fill_render_list(RenderListType p_render_list, const RenderDataRD* p_render_data,
		PassMode p_pass_mode, bool p_using_sdfgi = false, bool p_using_opaque_gi = false,
		bool p_using_motion_pass = false, bool p_append = false);

	struct GeometryInstanceData;
	class GeometryInstanceForwardClustered;

	using GeometryInstanceLightmapSH = RendererSceneRenderImplementation::RendererGeometryInstanceLightmapSH;

	// Cached data for drawing surfaces
	struct GeometryInstanceSurfaceDataCache
	{
		enum
		{
			FLAG_PASS_DEPTH = 1,
			FLAG_PASS_OPAQUE = 2,
			FLAG_PASS_ALPHA = 4,
			FLAG_PASS_SHADOW = 8,
			FLAG_USES_SHARED_SHADOW_MATERIAL = 128,
			FLAG_USES_SUBSURFACE_SCATTERING = 2048,
			FLAG_USES_SCREEN_TEXTURE = 4096,
			FLAG_USES_DEPTH_TEXTURE = 8192,
			FLAG_USES_NORMAL_TEXTURE = 16384,
			FLAG_USES_DOUBLE_SIDED_SHADOWS = 32768,
			FLAG_USES_PARTICLE_TRAILS = 65536,
			FLAG_USES_MOTION_VECTOR = 131072,
			FLAG_USES_STENCIL = 262144,
		};

		uint64_t sort_keys[2];
		static _FORCE_INLINE_ void _sk_set(uint64_t& r_k, uint32_t p_shift, uint64_t p_mask, uint64_t p_v)
		{
			r_k = (r_k & ~(p_mask << p_shift)) | ((p_v & p_mask) << p_shift);
		}
		_FORCE_INLINE_ uint32_t sort_priority() const { return uint32_t(sort_keys[1] >> 56); }
		_FORCE_INLINE_ void set_sort_lod_index(uint64_t v) { _sk_set(sort_keys[0], 0, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_uses_softshadow(uint64_t v) { _sk_set(sort_keys[0], 8, 1ULL, v); }
		_FORCE_INLINE_ void set_sort_uses_projector(uint64_t v) { _sk_set(sort_keys[0], 9, 1ULL, v); }
		_FORCE_INLINE_ void set_sort_uses_forward_gi(uint64_t v) { _sk_set(sort_keys[0], 10, 1ULL, v); }
		_FORCE_INLINE_ void set_sort_uses_lightmap(uint64_t v) { _sk_set(sort_keys[0], 11, 1ULL, v); }
		_FORCE_INLINE_ void set_sort_depth_layer(uint64_t v) { _sk_set(sort_keys[0], 12, 0xFULL, v); }
		_FORCE_INLINE_ void set_sort_surface_index(uint64_t v) { _sk_set(sort_keys[0], 16, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_geometry_id(uint64_t v) { _sk_set(sort_keys[0], 24, 0xFFFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_material_id_hi(uint64_t v) { _sk_set(sort_keys[0], 56, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_material_id_lo(uint64_t v) { _sk_set(sort_keys[1], 0, 0xFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_shader_id(uint64_t v) { _sk_set(sort_keys[1], 24, 0xFFFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_priority(uint64_t v) { _sk_set(sort_keys[1], 56, 0xFFULL, v); }

		RSE::PrimitiveType primitive = RSE::PRIMITIVE_MAX;
		uint32_t flags = 0;
		uint32_t surface_index = 0;
		uint32_t color_pass_inclusion_mask = 0;

		void* surface = nullptr;
		RID material_uniform_set;
		SceneShaderForwardClustered::ShaderData* shader = nullptr;
		SceneShaderForwardClustered::MaterialData* material = nullptr;

		void* surface_shadow = nullptr;
		RID material_uniform_set_shadow;
		SceneShaderForwardClustered::ShaderData* shader_shadow = nullptr;

		GeometryInstanceSurfaceDataCache* next = nullptr;
		GeometryInstanceForwardClustered* owner = nullptr;
		SelfList<GeometryInstanceSurfaceDataCache> compilation_dirty_element;
		SelfList<GeometryInstanceSurfaceDataCache> compilation_all_element;

		GeometryInstanceSurfaceDataCache()
			: compilation_dirty_element(this), compilation_all_element(this)
		{
		}
	};

	class GeometryInstanceForwardClustered : public RenderGeometryInstance
	{
	public:
		// lightmap
		RID lightmap_instance;
		Rect2 lightmap_uv_scale;
		uint32_t lightmap_slice_index;
		GeometryInstanceLightmapSH* lightmap_sh = nullptr;

		// used during rendering

		uint32_t gi_offset_cache = 0;
		bool store_transform_cache = true;
		RID transforms_uniform_set;
		uint32_t instance_count = 0;
		uint32_t trail_steps = 1;
		bool can_sdfgi = false;
		bool using_projectors = false;
		bool using_softshadows = false;

		// used during setup
		uint64_t prev_transform_change_frame = 0xFFFFFFFF;

		enum TransformStatus
		{
			NONE,
			MOVED,
			TELEPORTED,
		} transform_status = TransformStatus::MOVED;

		Transform3D prev_transform;
		RID voxel_gi_instances[MAX_VOXEL_GI_INSTANCESS_PER_INSTANCE];
		GeometryInstanceSurfaceDataCache* surface_caches = nullptr;
		SelfList<GeometryInstanceForwardClustered> dirty_list_element;

		GeometryInstanceForwardClustered() : dirty_list_element(this) {}

		virtual void _mark_dirty() override;

		virtual void set_transform(const Transform3D& p_transform, const AABB& p_aabb,
			const AABB& p_transformed_aabb) override;
		virtual void reset_motion_vectors() override;
		virtual void set_use_lightmap(RID p_lightmap_instance, const Rect2& p_lightmap_uv_scale,
			int p_lightmap_slice_index) override;
		virtual void set_lightmap_capture(const Color* p_sh9) override;

		virtual void pair_voxel_gi_instances(
			const RID* p_voxel_gi_instances, uint32_t p_voxel_gi_instance_count) override;

		virtual void set_softshadow_projector_pairing(bool p_softshadow, bool p_projector) override;
	};

	// These are not used in the Forward+ path, it has different light clustering tech.
	static uint32_t get_max_lights_total() { return 0; }

	static uint32_t get_max_lights_per_mesh() { return 0; }

	static void _geometry_instance_dependency_changed(
		Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker);
	static void _geometry_instance_dependency_deleted(
		const RID& p_dependency, DependencyTracker* p_tracker);

	using SurfacePipelineData = SurfacePipelineDataT<SceneShaderForwardClustered::ShaderData>;

	using GlobalPipelineData = uint32_t;
	enum GlobalPipelineBits : uint32_t
	{
		GPD_TEXTURE_SAMPLES_MASK = 0x7u,
		GPD_USE_REFLECTION_PROBES = 1u << 3,
		GPD_USE_SEPARATE_SPECULAR = 1u << 4,
		GPD_USE_MOTION_VECTORS = 1u << 5,
		GPD_USE_NORMAL_AND_ROUGHNESS = 1u << 6,
		GPD_USE_LIGHTMAPS = 1u << 7,
		GPD_USE_VOXELGI = 1u << 8,
		GPD_USE_SDFGI = 1u << 9,
		GPD_USE_MULTIVIEW = 1u << 10,
		GPD_USE_16_BIT_SHADOWS = 1u << 11,
		GPD_USE_32_BIT_SHADOWS = 1u << 12,
		GPD_USE_SHADOW_CUBEMAPS = 1u << 13,
		GPD_USE_SHADOW_DUAL_PARABOLOID = 1u << 14,
	};
	static inline void _gpd_set(GlobalPipelineData& r_gpd, uint32_t p_bit, bool p_val)
	{
		r_gpd = p_val ? (r_gpd | p_bit) : (r_gpd & ~p_bit);
	}

	typedef Pair<SceneShaderForwardClustered::ShaderData*,
		SceneShaderForwardClustered::ShaderData::PipelineKey>
		ShaderPipelinePair;

	static void _update_global_pipeline_data_requirements_from_project();
	static void _update_global_pipeline_data_requirements_from_light_storage();
	static void _geometry_instance_add_surface_with_material(GeometryInstanceForwardClustered* ginstance,
		uint32_t p_surface, SceneShaderForwardClustered::MaterialData* p_material,
		uint32_t p_material_id, uint32_t p_shader_id, RID p_mesh);
	static void _geometry_instance_add_surface_with_material_chain(
		GeometryInstanceForwardClustered* ginstance, uint32_t p_surface,
		SceneShaderForwardClustered::MaterialData* p_material, RID p_mat_src, RID p_mesh);
	static void _geometry_instance_add_surface(GeometryInstanceForwardClustered* ginstance,
		uint32_t p_surface, RID p_material, RID p_mesh);
	static void _geometry_instance_update(RenderGeometryInstance* p_geometry_instance);
	static void _mesh_compile_pipeline_for_surface(SceneShaderForwardClustered::ShaderData* p_shader,
		void* p_mesh_surface, bool p_ubershader, bool p_instanced_surface,
		RSE::PipelineSource p_source,
		SceneShaderForwardClustered::ShaderData::PipelineKey& r_pipeline_key,
		Vector<ShaderPipelinePair>* r_pipeline_pairs = nullptr);
	static void _mesh_compile_pipelines_for_surface(const SurfacePipelineData& p_surface,
		const GlobalPipelineData& p_global, RSE::PipelineSource p_source,
		Vector<ShaderPipelinePair>* r_pipeline_pairs = nullptr);
	static void _mesh_generate_all_pipelines_for_surface_cache(
		GeometryInstanceSurfaceDataCache* p_surface_cache, const GlobalPipelineData& p_global);
	static void _update_dirty_geometry_instances();
	static void _update_dirty_geometry_pipelines();

	// Global data about the scene that can be used to pre-allocate resources without relying on
	// culling.

	using RenderList = SceneRenderList<GeometryInstanceSurfaceDataCache, RenderElementInfo>;

	static void _update_shader_quality_settings();

	/* SDFGI */
	static void _update_sdfgi(RenderDataRD* p_render_data);

	/* Volumetric fog */

	static void _update_volumetric_fog(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_environment,
		const Projection& p_cam_projection, const Transform3D& p_cam_transform,
		const Transform3D& p_prev_cam_inv_transform, RID p_shadow_atlas,
		int p_directional_light_count, bool p_use_directional_shadows, int p_positional_light_count,
		int p_voxel_gi_count, const PagedArray<RID>& p_fog_volumes);

	/* Render shadows */

	static void _render_shadow_pass(RID p_light, RID p_shadow_atlas, int p_pass,
		const PagedArray<RenderGeometryInstance*>& p_instances, float p_lod_distance_multiplier = 0,
		float p_screen_mesh_lod_threshold = 0.0, bool p_open_pass = true, bool p_close_pass = true,
		bool p_clear_region = true, RenderingServerTypes::RenderInfo* p_render_info = nullptr,
		const Size2i& p_viewport_size = Size2i(1, 1),
		const Transform3D& p_main_cam_transform = Transform3D());
	static void _render_shadow_begin();
	static void _render_shadow_append(RID p_framebuffer,
		const PagedArray<RenderGeometryInstance*>& p_instances, const Projection& p_projection,
		const Transform3D& p_transform, float p_zfar, float p_bias, float p_normal_bias,
		bool p_reverse_cull_face, bool p_use_dp, bool p_use_dp_flip, bool p_use_pancake,
		float p_lod_distance_multiplier = 0.0, float p_screen_mesh_lod_threshold = 0.0,
		const Rect2i& p_rect = Rect2i(), bool p_flip_y = false, bool p_clear_region = true,
		bool p_begin = true, bool p_end = true,
		RenderingServerTypes::RenderInfo* p_render_info = nullptr,
		const Size2i& p_viewport_size = Size2i(1, 1),
		const Transform3D& p_main_cam_transform = Transform3D());
	static void _render_shadow_process();
	static void _render_shadow_end();

	/* Render Scene */
	static void _process_ssao(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_environment,
		const RID* p_normal_buffers, const Projection* p_projections);
	static void _process_ssil(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_environment,
		const RID* p_normal_buffers, const Projection* p_projections,
		const Transform3D& p_transform);
	static void _process_ssr(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_environment,
		const RID* p_normal_slices, const Projection* p_projections, const Vector3* p_eye_offsets,
		const Transform3D& p_transform);
	static void _copy_framebuffer_to_ss_effects(
		Ref<RenderSceneBuffersRD> p_render_buffers, bool p_use_ssil, bool p_use_ssr);
	static void _pre_opaque_render(RenderDataRD* p_render_data, bool p_use_ssao, bool p_use_ssil,
		bool p_use_ssr, bool p_use_gi, const RID* p_normal_roughness_slices, RID p_voxel_gi_buffer);
	static void _process_sss(Ref<RenderSceneBuffersRD> p_render_buffers, const Projection& p_camera);

	/* Debug */
	static void _debug_draw_cluster(Ref<RenderSceneBuffersRD> p_render_buffers);

public:
	/* setup */

	static RID _render_buffers_get_normal_texture(Ref<RenderSceneBuffersRD> p_render_buffers);
	static RID _render_buffers_get_velocity_texture(Ref<RenderSceneBuffersRD> p_render_buffers);

	static void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to);
	static void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to);
	static void environment_set_ssr_half_size(bool p_half_size);
	static void environment_set_ssr_roughness_quality(
		RSE::EnvironmentSSRRoughnessQuality p_quality);

	static void sub_surface_scattering_set_quality(
		RSE::SubSurfaceScatteringQuality p_quality);
	static void sub_surface_scattering_set_scale(float p_scale, float p_depth_scale);

	/* Rendering */

	static void _render_scene(RenderDataRD* p_render_data, const Color& p_default_bg_color);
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

public:
	struct Data
	{
		RID render_base_uniform_set;
		uint64_t lightmap_texture_array_version = 0xFFFFFFFF;
		ShaderRD best_fit_normal_shader{BestFitNormalShaderRD()};
		RID best_fit_normal_shader_version;
		RID best_fit_normal_pipeline;
		RID best_fit_normal_texture;
		ShaderRD dfg_lut_shader{IntegrateDfgShaderRD()};
		RID dfg_lut_shader_version;
		RID dfg_lut_pipeline;
		RID dfg_lut_texture;
		LTC ltc;
		SceneState scene_state;
		HashMap<Size2i, RID> sdfgi_framebuffer_size_cache;

		SelfList<GeometryInstanceForwardClustered>::List geometry_instance_dirty_list;
		SelfList<GeometryInstanceSurfaceDataCache>::List geometry_surface_compilation_dirty_list;
		SelfList<GeometryInstanceSurfaceDataCache>::List geometry_surface_compilation_all_list;

		PagedAllocator<GeometryInstanceForwardClustered> geometry_instance_alloc;
		PagedAllocator<GeometryInstanceSurfaceDataCache> geometry_instance_surface_alloc;
		PagedAllocator<GeometryInstanceLightmapSH> geometry_instance_lightmap_sh;

		GlobalPipelineData global_pipeline_data_compiled = {};
		GlobalPipelineData global_pipeline_data_required = {};
		bool global_surface_screen_texture_used = false;
		bool global_surface_normal_texture_used = false;
		bool global_surface_depth_texture_used = false;
		bool global_surface_sss_used = false;

		RenderList render_list[RENDER_LIST_MAX];

		RendererRD::TAA* taa = nullptr;
		RendererRD::FSR2Effect* fsr2_effect = nullptr;
#ifdef METAL_MFXTEMPORAL_ENABLED
		RendererRD::MFXTemporalEffect* mfx_temporal_effect = nullptr;
#endif
		RendererRD::MotionVectorsStore* motion_vectors_store = nullptr;

		ClusterBuilderSharedDataRD cluster_builder_shared;
		ClusterBuilderRD* current_cluster_builder = nullptr;

		RID shadow_sampler;
	};

	static inline Data* data = nullptr;

	static void initialize();
	static void finalize();
	static _FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	static ClusterBuilderSharedDataRD* get_cluster_builder_shared()
	{
		return &data->cluster_builder_shared;
	}

	/* callback from updating our lighting UBOs, used to populate cluster builder */
	static void setup_added_reflection_probe(
		const Transform3D& p_transform, const Vector3& p_half_size);
	static void setup_added_light(const RSE::LightType p_type, const Transform3D& p_transform,
		float p_radius, float p_spot_aperture, const Vector2& p_area_size);
	static void setup_added_decal(const Transform3D& p_transform, const Vector3& p_half_size);

	static void base_uniforms_changed();

	/* SDFGI UPDATE */

	static void sdfgi_update(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_environment,
		const Vector3& p_world_position);
	static int sdfgi_get_pending_region_count(
		const Ref<RenderSceneBuffers>& p_render_buffers);
	static AABB sdfgi_get_pending_region_bounds(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region);
	static uint32_t sdfgi_get_pending_region_cascade(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region);

	static RID sdfgi_get_ubo() { return RendererRD::GI::sdfgi_ubo; }

	/* GEOMETRY INSTANCE */

	static RenderGeometryInstance* geometry_instance_create(RID p_base);
	static void geometry_instance_free(RenderGeometryInstance* p_geometry_instance);

	static uint32_t geometry_instance_get_pair_mask();

	/* PIPELINES */

	static void mesh_generate_pipelines(RID p_mesh, bool p_background_compilation);
	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);

	/* SHADER LIBRARY */

	static void enable_features(uint32_t p_feature_bits);
	static String get_name();

	static bool free(RID p_rid);

	static void update();

	RenderForwardClustered() = delete;
	RenderForwardClustered(const RenderForwardClustered&) = delete;
	RenderForwardClustered& operator=(const RenderForwardClustered&) = delete;
	~RenderForwardClustered() = delete;
};
} // namespace RendererSceneRenderImplementation

#endif // !VOLTAIRE_GAME_MODULE
#ifndef VOLTAIRE_GAME_MODULE

#include "core/io/ip.hh"

namespace RendererSceneRenderImplementation
{

class SceneShaderForwardMobile final
{
private:
	static inline Mutex shader_mutex;

public:
	enum ShaderVersion
	{
		SHADER_VERSION_COLOR_PASS,
		SHADER_VERSION_LIGHTMAP_COLOR_PASS,
		SHADER_VERSION_SHADOW_PASS,
		SHADER_VERSION_SHADOW_PASS_DP,
		SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL,

		SHADER_VERSION_COLOR_PASS_MULTIVIEW,
		SHADER_VERSION_LIGHTMAP_COLOR_PASS_MULTIVIEW,
		SHADER_VERSION_SHADOW_PASS_MULTIVIEW,
		SHADER_VERSION_MOTION_VECTORS_MULTIVIEW,

		SHADER_VERSION_MAX
	};

	enum ShaderCount
	{
		SHADER_COUNT_NONE,
		SHADER_COUNT_SINGLE,
		SHADER_COUNT_MULTIPLE
	};

	_FORCE_INLINE_ static ShaderCount shader_count_for(uint32_t p_count)
	{
		if (p_count == 0) {
			return SHADER_COUNT_NONE;
		}
		else if (p_count == 1) {
			return SHADER_COUNT_SINGLE;
		}
		else {
			return SHADER_COUNT_MULTIPLE;
		}
	}

	enum ShaderGroup
	{
		SHADER_GROUP_FP32,
		SHADER_GROUP_FP32_MULTIVIEW,
		SHADER_GROUP_FP16,
		SHADER_GROUP_FP16_MULTIVIEW,
	};

	struct ShaderSpecialization
	{
		uint32_t packed_0;
		uint32_t packed_1;
		union
		{
			float packed_2;
			float luminance_multiplier;
		};

		static _FORCE_INLINE_ void _set_bits(uint32_t& r_w, uint32_t p_shift, uint32_t p_mask, uint32_t p_v)
		{
			r_w = (r_w & ~(p_mask << p_shift)) | ((p_v & p_mask) << p_shift);
		}
		_FORCE_INLINE_ void set_decal_use_mipmaps(uint32_t v) { _set_bits(packed_0, 3, 1u, v); }
		_FORCE_INLINE_ void set_projector_use_mipmaps(uint32_t v) { _set_bits(packed_0, 4, 1u, v); }
		_FORCE_INLINE_ void set_use_lightmap_bicubic_filter(uint32_t v) { _set_bits(packed_0, 10, 1u, v); }
		_FORCE_INLINE_ void set_use_material_debanding(uint32_t v) { _set_bits(packed_0, 11, 1u, v); }
		_FORCE_INLINE_ void set_soft_shadow_samples(uint32_t v) { _set_bits(packed_0, 20, 0x3Fu, v); }
		_FORCE_INLINE_ void set_penumbra_shadow_samples(uint32_t v) { _set_bits(packed_0, 26, 0x3Fu, v); }
		_FORCE_INLINE_ void set_directional_soft_shadow_samples(uint32_t v) { _set_bits(packed_1, 0, 0x3Fu, v); }
		_FORCE_INLINE_ void set_directional_penumbra_shadow_samples(uint32_t v) { _set_bits(packed_1, 6, 0x3Fu, v); }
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
			ShaderSpecialization shader_specialization = {};
			ShaderVersion version = SHADER_VERSION_MAX;
			uint32_t render_pass = 0;
			uint32_t wireframe = false;
			uint32_t ubershader = false;

			uint32_t hash() const
			{
				uint32_t h = hash_murmur3_one_32(vertex_format_id);
				h = hash_murmur3_one_32(framebuffer_format_id, h);
				h = hash_murmur3_one_32(cull_mode, h);
				h = hash_murmur3_one_32(primitive_type, h);
				h = hash_murmur3_one_32(shader_specialization.packed_0, h);
				h = hash_murmur3_one_32(shader_specialization.packed_1, h);
				h = hash_murmur3_one_float(shader_specialization.packed_2, h);
				h = hash_murmur3_one_32(version, h);
				h = hash_murmur3_one_32(render_pass, h);
				h = hash_murmur3_one_32(wireframe, h);
				h = hash_murmur3_one_32(ubershader, h);
				return hash_fmix32(h);
			}
		};

		void _create_pipeline(PipelineKey p_pipeline_key);
		PipelineHashMapRD<PipelineKey, ShaderData, void (ShaderData::*)(PipelineKey)>
			pipeline_hash_map;

		RID version;

		static const uint32_t VERTEX_INPUT_MASKS_SIZE = SHADER_VERSION_MAX * 2;
		Atomic<uint64_t> vertex_input_masks[VERTEX_INPUT_MASKS_SIZE] = {};

		Vector<ShaderCompiler::GeneratedCodeTexture> texture_uniforms;

		Vector<uint32_t> ubo_offsets;
		uint32_t ubo_size = 0;

		String code;

		DepthDraw depth_draw;
		DepthTest depth_test;

		int blend_mode = BLEND_MODE_MIX;
		int depth_test_disabledi = 0;
		int depth_test_invertedi = 0;
		int alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;
		int cull_mode = RSE::CULL_MODE_BACK;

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
		bool uses_sss = false;
		bool uses_transmittance = false;
		bool uses_screen_texture = false;
		bool uses_depth_texture = false;
		bool uses_normal_texture = false;
		bool uses_screen_texture_mipmaps = false;
		bool uses_time = false;
		bool uses_vertex_time = false;
		bool uses_fragment_time = false;
		bool writes_modelview_or_projection = false;
		bool uses_world_coordinates = false;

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
			bool has_base_alpha = (uses_alpha && (!uses_alpha_clip || uses_alpha_antialiasing));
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
				   !uses_discard && !uses_depth_prepass_alpha && !uses_alpha_clip &&
				   !uses_alpha_antialiasing && !uses_point_size && !uses_world_coordinates &&
				   !wireframe && !stencil_enabled && backface_culling;
		}

		virtual bool is_animated() const;
		virtual void set_code(const String& p_Code);
		virtual bool casts_shadows() const;
		virtual RenderingServerTypes::ShaderNativeSourceCode get_native_source_code() const;
		virtual Pair<ShaderRD*, RID> get_native_shader_and_version() const;
		RDC::PolygonCullMode get_cull_mode_from_cull_variant(CullVariant p_cull_variant);
		void _clear_vertex_input_mask_cache();
		RID get_shader_variant(ShaderVersion p_shader_version, bool p_ubershader) const;
		uint64_t get_vertex_input_mask(ShaderVersion p_shader_version, bool p_ubershader);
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
		ShaderRD shader{SceneForwardMobileShaderRD()};
		ShaderCompiler compiler;
		bool use_fp16 = false;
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
	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);
	static void enable_fp32_shader_group();
	static void enable_fp16_shader_group();
	static void enable_multiview_shader_group();
	static bool is_multiview_shader_group_enabled();
	static RID get_default_shader_rd(bool p_is_multiview = false);

	SceneShaderForwardMobile() = delete;
	SceneShaderForwardMobile(const SceneShaderForwardMobile&) = delete;
	SceneShaderForwardMobile& operator=(const SceneShaderForwardMobile&) = delete;
	~SceneShaderForwardMobile() = delete;
};

} // namespace RendererSceneRenderImplementation

#define RB_SCOPE_MOBILE SNAME("mobile")

namespace RendererSceneRenderImplementation
{

class RenderForwardMobile final
{
	friend SceneShaderForwardMobile;

protected:
	struct GeometryInstanceSurfaceDataCache;

private:

	/* Scene Shader */

	enum
	{
		SCENE_UNIFORM_SET = 0,
		RENDER_PASS_UNIFORM_SET = 1,
		TRANSFORMS_UNIFORM_SET = 2,
		MATERIAL_UNIFORM_SET = 3,
	};

	enum
	{
		MAX_LIGHTMAPS = 8,
		MAX_RDL_CULL = 8, // maximum number of reflection probes, decals or lights we can cull per
						  // geometry instance
		INSTANCE_DATA_BUFFER_MIN_SIZE = 4096
	};

	enum RenderListType
	{
		RENDER_LIST_OPAQUE,	   // used for opaque objects
		RENDER_LIST_ALPHA,	   // used for transparent objects
		RENDER_LIST_SECONDARY, // used for shadows and other objects
		RENDER_LIST_MAX
	};

	/* Render Buffer */

	class RenderBufferDataForwardMobile final : public RefCounted
	{

	public:
		enum FramebufferConfigType
		{
			FB_CONFIG_RENDER_PASS,			// Single pass framebuffer for normal rendering.
			FB_CONFIG_RENDER_AND_POST_PASS, // Two subpasses, one for normal rendering, one for post
											// processing.
			FB_CONFIG_MAX
		};

		RID get_color_fbs(FramebufferConfigType p_config_type, bool p_resolve_depth = false);
		void free_data();
		void configure(RenderSceneBuffersRD* p_render_buffers);

		RID get_motion_vectors_fb();

	private:
		RenderSceneBuffersRD* render_buffers = nullptr;
	};

	static void setup_render_buffer_data(Ref<RenderSceneBuffersRD> p_render_buffers);

	using LTC = ForwardLTC;

	/* Rendering */

	enum PassMode
	{
		PASS_MODE_COLOR,
		// PASS_MODE_COLOR_SPECULAR,
		PASS_MODE_COLOR_TRANSPARENT,
		PASS_MODE_SHADOW,
		PASS_MODE_SHADOW_DP,
		// PASS_MODE_DEPTH,
		// PASS_MODE_DEPTH_NORMAL_ROUGHNESS,
		// PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI,
		PASS_MODE_DEPTH_MATERIAL,
		// PASS_MODE_SDF,
		PASS_MODE_MOTION_VECTORS,
	};

	using RenderElementInfo = uint32_t;

	using RenderListParameters = FlatTuple<GeometryInstanceSurfaceDataCache**, RenderElementInfo*, int, bool, PassMode, uint32_t, RID, bool, Vector2, SceneShaderForwardMobile::ShaderSpecialization, float, float, RD::FramebufferFormatID, uint32_t, uint32_t>;
	static inline RenderListParameters make_render_list_params(GeometryInstanceSurfaceDataCache** p_elements,
		RenderElementInfo* p_element_info, int p_element_count, bool p_reverse_cull,
		PassMode p_pass_mode, RID p_render_pass_uniform_set,
		SceneShaderForwardMobile::ShaderSpecialization p_base_specialization,
		bool p_force_wireframe = false, const Vector2& p_uv_offset = Vector2(),
		float p_lod_distance_multiplier = 0.0f, float p_screen_mesh_lod_threshold = 0.0f,
		uint32_t p_view_count = 1, uint32_t p_element_offset = 0)
	{
		return RenderListParameters(p_elements, p_element_info, p_element_count, p_reverse_cull, p_pass_mode, p_view_count, p_render_pass_uniform_set, p_force_wireframe, p_uv_offset, p_base_specialization, p_lod_distance_multiplier, p_screen_mesh_lod_threshold, 0, p_element_offset, 0);
	}

	/* Render shadows */

	static void _render_shadow_pass(RID p_light, RID p_shadow_atlas, int p_pass,
		const PagedArray<RenderGeometryInstance*>& p_instances, float p_lod_distance_multiplier = 0,
		float p_screen_mesh_lod_threshold = 0.0, bool p_open_pass = true, bool p_close_pass = true,
		bool p_clear_region = true, RenderingServerTypes::RenderInfo* p_render_info = nullptr,
		const Transform3D& p_main_cam_transform = Transform3D());
	static void _render_shadow_begin();
	static void _render_shadow_append(RID p_framebuffer,
		const PagedArray<RenderGeometryInstance*>& p_instances, const Projection& p_projection,
		const Transform3D& p_transform, float p_zfar, float p_bias, float p_normal_bias,
		bool p_use_dp, bool p_use_dp_flip, bool p_use_pancake,
		float p_lod_distance_multiplier = 0.0, float p_screen_mesh_lod_threshold = 0.0,
		const Rect2i& p_rect = Rect2i(), bool p_flip_y = false, bool p_clear_region = true,
		bool p_begin = true, bool p_end = true,
		RenderingServerTypes::RenderInfo* p_render_info = nullptr,
		const Transform3D& p_main_cam_transform = Transform3D());
	static void _render_shadow_process();
	static void _render_shadow_end();

	/* Render Scene */

	static RID _setup_render_pass_uniform_set(RenderListType p_render_list,
		const RenderDataRD* p_render_data, bool p_is_multiview, RID p_radiance_texture,
		const RendererRD::Samplers& p_samplers,
		bool p_use_directional_shadow_atlas = false, uint32_t p_pass_offset = 0u);
	static void _pre_opaque_render(RenderDataRD* p_render_data);

	static void _update_render_base_uniform_set();

	static void _fill_instance_data(RenderListType p_render_list, uint32_t p_offset = 0,
		int32_t p_max_elements = -1, bool p_update_buffer = true);
	static void _fill_render_list(RenderListType p_render_list, const RenderDataRD* p_render_data,
		PassMode p_pass_mode, bool p_append = false);

	static void _setup_environment(const RenderDataRD* p_render_data, bool p_no_fog,
		const Size2i& p_screen_size, const Size2& p_viewport_size, const Color& p_default_bg_color,
		bool p_opaque_render_buffers = false, bool p_pancake_shadows = false);
	static void _setup_lightmaps(const RenderDataRD* p_render_data, const PagedArray<RID>& p_lightmaps,
		const Transform3D& p_cam_transform);

	/* Light map */

	using LightmapData = ForwardLightmapData;
	using LightmapCaptureData = ForwardLightmapCaptureData;

	/* Scene state */

	struct SceneState
	{
		MultiUmaBuffer<1u> uniform_buffers = MultiUmaBuffer<1u>("SceneState::uniform_buffers");

		using PushConstantUbershader = PushConstantUbershaderT<SceneShaderForwardMobile>;

		struct PushConstant
		{
			uint32_t uv_offset;
			uint32_t base_index;
			uint32_t multimesh_motion_vectors_current_offset;
			uint32_t multimesh_motion_vectors_previous_offset;
			PushConstantUbershader ubershader;
		};

		struct InstanceData
		{
			float transform[12];
			float compressed_aabb_position[4];
			float compressed_aabb_size[4];
			float uv_scale[4];
			uint32_t flags;
			uint32_t instance_uniforms_ofs; // Base offset in global buffer for instance variables.
			uint32_t gi_offset; // GI information when using lightmapping (VCT or lightmap index).
			uint32_t layer_mask;
			float prev_transform[12];
			float lightmap_uv_scale[4];	   // Doubles as uv_offset when needed.
			uint32_t reflection_probes[2]; // Packed reflection probes.
			uint32_t omni_lights[2];	   // Packed omni lights.
			uint32_t spot_lights[2];	   // Packed spot lights.
			uint32_t area_lights[2];	   // Packed area lights.
			uint32_t decals[2];			   // Packed spot lights.
			uint32_t padding[2];
#ifdef REAL_T_IS_DOUBLE
			float model_precision[4];
			float prev_model_precision[4];
#endif

			// These setters allow us to copy the data over with operation when using floats.
			inline void set_lightmap_uv_scale(const Rect2& p_rect)
			{
#ifdef REAL_T_IS_DOUBLE
				lightmap_uv_scale[0] = p_rect.position.x;
				lightmap_uv_scale[1] = p_rect.position.y;
				lightmap_uv_scale[2] = p_rect.size.x;
				lightmap_uv_scale[3] = p_rect.size.y;
#else
				Rect2* rect = reinterpret_cast<Rect2*>(lightmap_uv_scale);
				*rect = p_rect;
#endif
			}

			inline void set_compressed_aabb(const AABB& p_aabb)
			{
#ifdef REAL_T_IS_DOUBLE
				compressed_aabb_position[0] = p_aabb.position.x;
				compressed_aabb_position[1] = p_aabb.position.y;
				compressed_aabb_position[2] = p_aabb.position.z;

				compressed_aabb_size[0] = p_aabb.size.x;
				compressed_aabb_size[1] = p_aabb.size.y;
				compressed_aabb_size[2] = p_aabb.size.z;
#else
				Vector3* compressed_aabb_position_vec3 =
					reinterpret_cast<Vector3*>(compressed_aabb_position);
				Vector3* compressed_aabb_size_vec3 =
					reinterpret_cast<Vector3*>(compressed_aabb_size);
				*compressed_aabb_position_vec3 = p_aabb.position;
				*compressed_aabb_size_vec3 = p_aabb.size;
#endif
			}

			inline void set_uv_scale(const Vector4& p_uv_scale)
			{
#ifdef REAL_T_IS_DOUBLE
				uv_scale[0] = p_uv_scale.x;
				uv_scale[1] = p_uv_scale.y;
				uv_scale[2] = p_uv_scale.z;
				uv_scale[3] = p_uv_scale.w;
#else
				Vector4* uv_scale_vec4 = reinterpret_cast<Vector4*>(uv_scale);
				*uv_scale_vec4 = p_uv_scale;
#endif
			}
		};

		static_assert(std::is_trivially_destructible_v<InstanceData>);
		static_assert(std::is_trivially_constructible_v<InstanceData>);

		MultiUmaBuffer<1u> instance_buffer[RENDER_LIST_MAX] = {
			MultiUmaBuffer<1u>("RENDER_LIST_OPAQUE"), MultiUmaBuffer<1u>("RENDER_LIST_ALPHA"),
			MultiUmaBuffer<1u>("RENDER_LIST_SECONDARY")};
		InstanceData* curr_gpu_ptr[RENDER_LIST_MAX] = {};

		// !BAS! We need to change lightmaps, we're not going to do this with a buffer but pushing
		// the used lightmap in
		LightmapData lightmaps[MAX_LIGHTMAPS];
		RID lightmap_ids[MAX_LIGHTMAPS];
		bool lightmap_has_sh[MAX_LIGHTMAPS];
		uint32_t lightmaps_used = 0;
		uint32_t max_lightmaps;
		RID lightmap_buffer;

		LightmapCaptureData* lightmap_captures = nullptr;
		uint32_t max_lightmap_captures;
		RID lightmap_capture_buffer;

		bool used_screen_texture = false;
		bool used_depth_texture = false;
		bool used_lightmap = false;
		bool used_opaque_stencil = false;

		using ShadowPass = SceneShadowPassT<PassMode>;

		LocalVector<ShadowPass> shadow_passes;

		void grow_instance_buffer(
			RenderListType p_render_list, uint32_t p_req_element_count, bool p_append);
	};

	/* Render List */



	static_assert(std::is_trivially_destructible_v<RenderElementInfo>);
	using RenderList = SceneRenderList<GeometryInstanceSurfaceDataCache, RenderElementInfo>;
	static_assert(std::is_trivially_constructible_v<RenderElementInfo>);

	static void _render_list(RenderingDevice::DrawListID p_draw_list,
		RenderingDevice::FramebufferFormatID p_framebuffer_Format, RenderListParameters* p_params,
		uint32_t p_from_element, uint32_t p_to_element);
	static void _render_list_with_draw_list(RenderListParameters* p_params, RID p_framebuffer,
		uint32_t p_clear_colors = RD::DRAW_DEFAULT_ALL,
		const Vector<Color>& p_clear_color_values = Vector<Color>(),
		float p_clear_depth_value = 0.0, uint32_t p_clear_stencil_value = 0,
		const Rect2& p_region = Rect2());

protected:
	/* setup */
	static void _update_shader_quality_settings();

	static RDC::DataFormat _render_buffers_get_preferred_color_format();
	static bool _render_buffers_can_be_storage();

	static RID _render_buffers_get_normal_texture(Ref<RenderSceneBuffersRD> p_render_buffers);
	static RID _render_buffers_get_velocity_texture(Ref<RenderSceneBuffersRD> p_render_buffers);

	static void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to)
	{
	}

	static void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to)
	{
	}

	static void environment_set_ssr_half_size(bool p_half_size) {}

	static void environment_set_ssr_roughness_quality(
		RSE::EnvironmentSSRRoughnessQuality p_quality)
	{
	}

	static void sub_surface_scattering_set_quality(
		RSE::SubSurfaceScatteringQuality p_quality)
	{
	}

	static void sub_surface_scattering_set_scale(float p_scale, float p_depth_scale) {}

	/* Geometry instance */

	class GeometryInstanceForwardMobile;

	// When changing any of these enums, remember to change the corresponding enums in the shader
	// files as well.
	enum
	{
		INSTANCE_DATA_FLAG_MULTIMESH_INDIRECT = 1 << 2,
		INSTANCE_DATA_FLAGS_DYNAMIC = 1 << 3,
		INSTANCE_DATA_FLAGS_NON_UNIFORM_SCALE = 1 << 4,
		INSTANCE_DATA_FLAG_USE_GI_BUFFERS = 1 << 5,
		INSTANCE_DATA_FLAG_USE_SDFGI = 1 << 6,
		INSTANCE_DATA_FLAG_USE_LIGHTMAP_CAPTURE = 1 << 7,
		INSTANCE_DATA_FLAG_USE_LIGHTMAP = 1 << 8,
		INSTANCE_DATA_FLAG_USE_SH_LIGHTMAP = 1 << 9,
		INSTANCE_DATA_FLAG_USE_VOXEL_GI = 1 << 10,
		INSTANCE_DATA_FLAG_PARTICLES = 1 << 11,
		INSTANCE_DATA_FLAG_MULTIMESH = 1 << 12,
		INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D = 1 << 13,
		INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR = 1 << 14,
		INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA = 1 << 15,
		INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_SHIFT = 16,
		INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_MASK = 0xFF,
	};

	using GeometryInstanceLightmapSH = RendererSceneRenderImplementation::RendererGeometryInstanceLightmapSH;

	// Cached data for drawing surfaces
	struct GeometryInstanceSurfaceDataCache
	{
		enum
		{
			FLAG_PASS_DEPTH = 1,
			FLAG_PASS_OPAQUE = 2,
			FLAG_PASS_ALPHA = 4,
			FLAG_PASS_SHADOW = 8,
			FLAG_USES_SHARED_SHADOW_MATERIAL = 128,
			FLAG_USES_SUBSURFACE_SCATTERING = 2048,
			FLAG_USES_SCREEN_TEXTURE = 4096,
			FLAG_USES_DEPTH_TEXTURE = 8192,
			FLAG_USES_NORMAL_TEXTURE = 16384,
			FLAG_USES_DOUBLE_SIDED_SHADOWS = 32768,
			FLAG_USES_PARTICLE_TRAILS = 65536,
			FLAG_USES_STENCIL = 131072,
		};

		uint64_t sort_keys[2];
		static _FORCE_INLINE_ void _sk_set(uint64_t& r_k, uint32_t p_shift, uint64_t p_mask, uint64_t p_v)
		{
			r_k = (r_k & ~(p_mask << p_shift)) | ((p_v & p_mask) << p_shift);
		}
		_FORCE_INLINE_ uint32_t sort_priority() const { return uint32_t(sort_keys[1] >> 56); }
		_FORCE_INLINE_ void set_sort_lod_index(uint64_t v) { _sk_set(sort_keys[0], 0, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_uses_lightmap(uint64_t v) { _sk_set(sort_keys[0], 8, 1ULL, v); }
		_FORCE_INLINE_ void set_sort_depth_layer(uint64_t v) { _sk_set(sort_keys[0], 12, 0xFULL, v); }
		_FORCE_INLINE_ void set_sort_surface_index(uint64_t v) { _sk_set(sort_keys[0], 16, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_geometry_id(uint64_t v) { _sk_set(sort_keys[0], 24, 0xFFFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_material_id_hi(uint64_t v) { _sk_set(sort_keys[0], 56, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_material_id_lo(uint64_t v) { _sk_set(sort_keys[1], 0, 0xFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_shader_id(uint64_t v) { _sk_set(sort_keys[1], 24, 0xFFFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_priority(uint64_t v) { _sk_set(sort_keys[1], 56, 0xFFULL, v); }

		RSE::PrimitiveType primitive = RSE::PRIMITIVE_MAX;
		uint32_t flags = 0;
		uint32_t surface_index = 0;

		void* surface = nullptr;
		RID material_uniform_set;
		SceneShaderForwardMobile::ShaderData* shader = nullptr;
		SceneShaderForwardMobile::MaterialData* material = nullptr;

		void* surface_shadow = nullptr;
		RID material_uniform_set_shadow;
		SceneShaderForwardMobile::ShaderData* shader_shadow = nullptr;

		GeometryInstanceSurfaceDataCache* next = nullptr;
		GeometryInstanceForwardMobile* owner = nullptr;

		SelfList<GeometryInstanceSurfaceDataCache> compilation_dirty_element;
		SelfList<GeometryInstanceSurfaceDataCache> compilation_all_element;

		GeometryInstanceSurfaceDataCache()
			: compilation_dirty_element(this), compilation_all_element(this)
		{
		}
	};

	class GeometryInstanceForwardMobile : public RenderGeometryInstance
	{
	public:
		// used during rendering
		RID transforms_uniform_set;
		bool use_projector = false;
		bool use_soft_shadow = false;
		bool store_transform_cache =
			true; // If true we copy our transform into our per-draw buffer, if false we use our
				  // transforms UBO and clear our per-draw transform.
		uint32_t instance_count = 0;
		uint32_t trail_steps = 1;

		uint64_t prev_transform_change_frame = UINT_MAX;
		bool prev_transform_dirty = true;
		Transform3D prev_transform;

		// lightmap
		uint32_t gi_offset_cache = 0; // !BAS! Should rename this to lightmap_offset_cache, in
									  // forward clustered this was shared between gi and lightmap
		RID lightmap_instance;
		Rect2 lightmap_uv_scale;
		uint32_t lightmap_slice_index;
		GeometryInstanceLightmapSH* lightmap_sh = nullptr;

		// culled light info
		uint32_t reflection_probe_count = 0;
		RendererRD::ForwardID reflection_probes[MAX_RDL_CULL];
		uint32_t omni_light_count = 0;
		RendererRD::ForwardID omni_lights[MAX_RDL_CULL];
		uint32_t spot_light_count = 0;
		RendererRD::ForwardID spot_lights[MAX_RDL_CULL];
		uint32_t area_light_count = 0;
		RendererRD::ForwardID area_lights[MAX_RDL_CULL];
		uint32_t decals_count = 0;
		RendererRD::ForwardID decals[MAX_RDL_CULL];

		GeometryInstanceSurfaceDataCache* surface_caches = nullptr;

		// do we use this?
		SelfList<GeometryInstanceForwardMobile> dirty_list_element;

		GeometryInstanceForwardMobile() : dirty_list_element(this) {}

		virtual void _mark_dirty() override;

		virtual void set_transform(const Transform3D& p_transform, const AABB& p_aabb,
			const AABB& p_transformed_aabb) override;
		virtual void set_use_lightmap(RID p_lightmap_instance, const Rect2& p_lightmap_uv_scale,
			int p_lightmap_slice_index) override;
		virtual void set_lightmap_capture(const Color* p_sh9) override;

		virtual void clear_light_instances() override;
		virtual void pair_light_instance(
			const RID p_light_instance, RSE::LightType light_type, uint32_t placement_idx) override;
		virtual void pair_reflection_probe_instances(const RID* p_reflection_probe_instances,
			uint32_t p_reflection_probe_instance_count) override;
		virtual void pair_decal_instances(
			const RID* p_decal_instances, uint32_t p_decal_instance_count) override;

		virtual void set_softshadow_projector_pairing(bool p_softshadow, bool p_projector) override;
	};

	static uint32_t get_max_lights_total();
	static uint32_t get_max_lights_per_mesh();

	/* Rendering */

	static void _render_scene(RenderDataRD* p_render_data, const Color& p_default_bg_color);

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

	/* Forward ID */



	static void fill_push_constant_instance_indices(
		SceneState::InstanceData* p_instance_data, const GeometryInstanceForwardMobile* p_instance);

public:

	static RID reflection_probe_create_framebuffer(RID p_color, RID p_depth);

	/* SDFGI UPDATE */

	static void sdfgi_update(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_environment,
		const Vector3& p_world_position)
	{
	}

	static int sdfgi_get_pending_region_count(
		const Ref<RenderSceneBuffers>& p_render_buffers)
	{
		return 0;
	}

	static AABB sdfgi_get_pending_region_bounds(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region)
	{
		return AABB();
	}

	static uint32_t sdfgi_get_pending_region_cascade(
		const Ref<RenderSceneBuffers>& p_render_buffers, int p_region)
	{
		return 0;
	}

	/* GEOMETRY INSTANCE */

	static void _geometry_instance_dependency_changed(
		Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker);
	static void _geometry_instance_dependency_deleted(
		const RID& p_dependency, DependencyTracker* p_tracker);

	using SurfacePipelineData = SurfacePipelineDataT<SceneShaderForwardMobile::ShaderData>;

	using GlobalPipelineData = uint32_t;
	enum GlobalPipelineBits : uint32_t
	{
		GPD_TEXTURE_SAMPLES_MASK = 0x7u,
		GPD_TARGET_SAMPLES_SHIFT = 3u,
		GPD_TARGET_SAMPLES_MASK = 0x7u << 3u,
		GPD_USE_REFLECTION_PROBES = 1u << 6,
		GPD_USE_LIGHTMAPS = 1u << 7,
		GPD_USE_MULTIVIEW = 1u << 8,
		GPD_USE_16_BIT_SHADOWS = 1u << 9,
		GPD_USE_32_BIT_SHADOWS = 1u << 10,
		GPD_USE_SHADOW_CUBEMAPS = 1u << 11,
		GPD_USE_SHADOW_DUAL_PARABOLOID = 1u << 12,
		GPD_USE_VRS = 1u << 13,
		GPD_USE_SUBPASS_POST_PASS = 1u << 14,
		GPD_USE_SEPARATE_POST_PASS = 1u << 15,
		GPD_USE_HDR_RENDER_TARGET = 1u << 16,
		GPD_USE_LDR_RENDER_TARGET = 1u << 17,
	};
	static inline void _gpd_set(GlobalPipelineData& r_gpd, uint32_t p_bit, bool p_val)
	{
		r_gpd = p_val ? (r_gpd | p_bit) : (r_gpd & ~p_bit);
	}

	typedef Pair<SceneShaderForwardMobile::ShaderData*,
		SceneShaderForwardMobile::ShaderData::PipelineKey>
		ShaderPipelinePair;

	static void _update_global_pipeline_data_requirements_from_project();
	static void _update_global_pipeline_data_requirements_from_light_storage();
	static void _geometry_instance_add_surface_with_material(GeometryInstanceForwardMobile* ginstance,
		uint32_t p_surface, SceneShaderForwardMobile::MaterialData* p_material,
		uint32_t p_material_id, uint32_t p_shader_id, RID p_mesh);
	static void _geometry_instance_add_surface_with_material_chain(
		GeometryInstanceForwardMobile* ginstance, uint32_t p_surface,
		SceneShaderForwardMobile::MaterialData* p_material, RID p_mat_src, RID p_mesh);
	static void _geometry_instance_add_surface(
		GeometryInstanceForwardMobile* ginstance, uint32_t p_surface, RID p_material, RID p_mesh);
	static void _geometry_instance_update(RenderGeometryInstance* p_geometry_instance);
	static void _mesh_compile_pipeline_for_surface(SceneShaderForwardMobile::ShaderData* p_shader,
		void* p_mesh_surface, bool p_instanced_surface, RSE::PipelineSource p_source,
		SceneShaderForwardMobile::ShaderData::PipelineKey& r_pipeline_key,
		Vector<ShaderPipelinePair>* r_pipeline_pairs = nullptr);
	static void _mesh_compile_pipelines_for_surface(const SurfacePipelineData& p_surface,
		const GlobalPipelineData& p_global, RSE::PipelineSource p_source,
		Vector<ShaderPipelinePair>* r_pipeline_pairs = nullptr);
	static void _mesh_generate_all_pipelines_for_surface_cache(
		GeometryInstanceSurfaceDataCache* p_surface_cache, const GlobalPipelineData& p_global);
	static void _update_dirty_geometry_instances();
	static void _update_dirty_geometry_pipelines();

	// Global data about the scene that can be used to pre-allocate resources without relying on
	// culling.

	struct Data
	{
		bool disable_ubershaders = false;
		LTC ltc;
		uint64_t lightmap_texture_array_version = 0xFFFFFFFF;
		RID render_base_uniform_set;
		SceneState scene_state;
		RenderList render_list[RENDER_LIST_MAX];

		SelfList<GeometryInstanceForwardMobile>::List geometry_instance_dirty_list;
		SelfList<GeometryInstanceSurfaceDataCache>::List geometry_surface_compilation_dirty_list;
		SelfList<GeometryInstanceSurfaceDataCache>::List geometry_surface_compilation_all_list;

		PagedAllocator<GeometryInstanceForwardMobile> geometry_instance_alloc;
		PagedAllocator<GeometryInstanceSurfaceDataCache> geometry_instance_surface_alloc;
		PagedAllocator<GeometryInstanceLightmapSH> geometry_instance_lightmap_sh;

		GlobalPipelineData global_pipeline_data_compiled = {};
		GlobalPipelineData global_pipeline_data_required = {};
		bool global_surface_screen_texture_used = false;
		bool global_surface_normal_texture_used = false;
		bool global_surface_depth_texture_used = false;
		bool global_surface_sss_used = false;
	};

	static inline Data* data = nullptr;

	static void initialize();
	static void finalize();
	static _FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

	static RenderGeometryInstance* geometry_instance_create(RID p_base);
	static void geometry_instance_free(RenderGeometryInstance* p_geometry_instance);

	static uint32_t geometry_instance_get_pair_mask();

	/* PIPELINES */

	static void mesh_generate_pipelines(RID p_mesh, bool p_background_compilation);
	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);

	/* SHADER LIBRARY */

	static void enable_features(uint32_t p_feature_bits);
	static String get_name();

	static bool free(RID p_rid);

	static void update();

	static void base_uniforms_changed();

	static bool is_dynamic_gi_supported();
	static bool is_volumetric_supported();
	static uint32_t get_max_elements();

	RenderForwardMobile() = delete;
	RenderForwardMobile(const RenderForwardMobile&) = delete;
	RenderForwardMobile& operator=(const RenderForwardMobile&) = delete;
	~RenderForwardMobile() = delete;
};
} // namespace RendererSceneRenderImplementation

typedef uint64_t PolygonID;

namespace RendererRD
{

using LightUniform = RendererCanvasLightUniform;

using ShaderSpecialization = uint32_t;

enum ShaderVariant
{
	SHADER_VARIANT_QUAD,
	SHADER_VARIANT_NINEPATCH,
	SHADER_VARIANT_PRIMITIVE,
	SHADER_VARIANT_PRIMITIVE_POINTS,
	SHADER_VARIANT_ATTRIBUTES,
	SHADER_VARIANT_ATTRIBUTES_POINTS,
	SHADER_VARIANT_MAX
};

struct PipelineKey
{
	ShaderVariant variant = SHADER_VARIANT_MAX;
	RD::FramebufferFormatID framebuffer_format_id = RD::INVALID_FORMAT_ID;
	RD::VertexFormatID vertex_format_id = RDC::INVALID_ID;
	RDC::RenderPrimitive render_primitive = RDC::RENDER_PRIMITIVE_MAX;
	ShaderSpecialization shader_specialization = {};
	uint32_t lcd_blend = 0;
	uint32_t ubershader = 0;

	uint32_t hash() const
	{
		uint32_t h = hash_murmur3_one_32(variant);
		h = hash_murmur3_one_32(framebuffer_format_id, h);
		h = hash_murmur3_one_64((uint64_t)vertex_format_id, h);
		h = hash_murmur3_one_32(render_primitive, h);
		h = hash_murmur3_one_32(shader_specialization, h);
		h = hash_murmur3_one_32(lcd_blend, h);
		h = hash_murmur3_one_32(ubershader, h);
		return hash_fmix32(h);
	}
};

struct CanvasShaderData : public RendererRD::MaterialStorage::ShaderData
{
	Vector<ShaderCompiler::GeneratedCodeTexture> texture_uniforms;
	int blend_mode = 0;

	Vector<uint32_t> ubo_offsets;
	uint32_t ubo_size = 0;

	String code;
	RID version;
	PipelineHashMapRD<PipelineKey, CanvasShaderData, void (CanvasShaderData::*)(PipelineKey)>
		pipeline_hash_map;

	static inline const uint32_t VERTEX_INPUT_MASKS_SIZE = SHADER_VARIANT_MAX * 2;
	Atomic<uint64_t> vertex_input_masks[VERTEX_INPUT_MASKS_SIZE] = {};

	bool uses_screen_texture = false;
	bool uses_screen_texture_mipmaps = false;
	bool uses_sdf = false;
	bool uses_time = false;

	void _clear_vertex_input_mask_cache();
	void _create_pipeline(PipelineKey p_pipeline_key);
	virtual bool is_animated() const;
	virtual void set_code(const String& p_Code);
	virtual bool casts_shadows() const;
	virtual RenderingServerTypes::ShaderNativeSourceCode get_native_source_code() const;
	virtual Pair<ShaderRD*, RID> get_native_shader_and_version() const;
	RID get_shader(ShaderVariant p_shader_variant, bool p_ubershader) const;
	uint64_t get_vertex_input_mask(ShaderVariant p_shader_variant, bool p_ubershader);
	bool is_valid() const;

	CanvasShaderData();
	virtual ~CanvasShaderData();
};

using CanvasMaterialData = RendererRD::MaterialStorage::TypedMaterialData<CanvasShaderData>;

struct TextureState
{
	static inline const uint32_t FILTER_SHIFT = 0;
	static inline const uint32_t FILTER_BITS = 3;
	static inline const uint32_t FILTER_MASK = (1 << FILTER_BITS) - 1;
	static inline const uint32_t REPEAT_SHIFT = FILTER_BITS;
	static inline const uint32_t REPEAT_BITS = 2;
	static inline const uint32_t REPEAT_MASK = (1 << REPEAT_BITS) - 1;
	static inline const uint32_t TEXTURE_IS_DATA_SHIFT = REPEAT_SHIFT + REPEAT_BITS;
	static inline const uint32_t TEXTURE_IS_DATA_BITS = 1;
	static inline const uint32_t TEXTURE_IS_DATA_MASK = (1 << TEXTURE_IS_DATA_BITS) - 1;
	static inline const uint32_t LINEAR_COLORS_SHIFT = TEXTURE_IS_DATA_SHIFT + TEXTURE_IS_DATA_BITS;
	static inline const uint32_t LINEAR_COLORS_BITS = 1;
	static inline const uint32_t LINEAR_COLORS_MASK = (1 << LINEAR_COLORS_BITS) - 1;

	RID texture;
	uint32_t other = 0;

	TextureState() {}

	TextureState(RID p_texture, RSE::CanvasItemTextureFilter p_base_filter,
		RSE::CanvasItemTextureRepeat p_base_repeat, bool p_texture_is_data,
		bool p_use_linear_colors)
	{
		texture = p_texture;
		other = (((uint32_t)p_base_filter & FILTER_MASK) << FILTER_SHIFT) |
				(((uint32_t)p_base_repeat & REPEAT_MASK) << REPEAT_SHIFT) |
				(((uint32_t)p_texture_is_data & TEXTURE_IS_DATA_MASK) << TEXTURE_IS_DATA_SHIFT) |
				(((uint32_t)p_use_linear_colors & LINEAR_COLORS_MASK) << LINEAR_COLORS_SHIFT);
	}

	_ALWAYS_INLINE_ RSE::CanvasItemTextureFilter texture_filter() const
	{
		return (RSE::CanvasItemTextureFilter)((other >> FILTER_SHIFT) & FILTER_MASK);
	}

	_ALWAYS_INLINE_ RSE::CanvasItemTextureRepeat texture_repeat() const
	{
		return (RSE::CanvasItemTextureRepeat)((other >> REPEAT_SHIFT) & REPEAT_MASK);
	}

	_ALWAYS_INLINE_ bool linear_colors() const
	{
		return (other >> LINEAR_COLORS_SHIFT) & LINEAR_COLORS_MASK;
	}

	_ALWAYS_INLINE_ bool texture_is_data() const
	{
		return (other >> TEXTURE_IS_DATA_SHIFT) & TEXTURE_IS_DATA_MASK;
	}

	_ALWAYS_INLINE_ bool operator==(const TextureState& p_val) const
	{
		return (texture == p_val.texture) && (other == p_val.other);
	}

	_ALWAYS_INLINE_ bool operator!=(const TextureState& p_val) const
	{
		return (texture != p_val.texture) || (other != p_val.other);
	}

	_ALWAYS_INLINE_ bool is_valid() const { return texture.is_valid(); }

	_ALWAYS_INLINE_ bool is_null() const { return texture.is_null(); }

	uint32_t hash() const
	{
		uint32_t hash = hash_murmur3_one_64(texture.get_id());
		return hash_murmur3_one_32(other, hash);
	}
};

using TextureInfo = FlatTuple<TextureState, RID, RID, RID, RID, Vector2, uint32_t, uint32_t>;

struct InstanceData
{
	float world[6];
	float ninepatch_pixel_size[2];

	union
	{
		// rect
		struct
		{
			float modulation[4];
			float ninepatch_margins[4];
			float dst_rect[4];
			float src_rect[4];
			float pad[2];
		};

		// primitive
		struct
		{
			float points[6];	// vec2 points[3]
			float uvs[6];		// vec2 points[3]
			uint32_t colors[6]; // colors encoded as half
		};
	};

	uint32_t flags;
	uint32_t instance_uniforms_ofs;
	uint32_t lights[4];
};

using PolygonBuffers = FlatTuple<RD::VertexFormatID, RID, RID, RID, RID, uint32_t>;

struct PushConstant
{
	ShaderSpecialization shader_specialization;
	uint32_t specular_shininess;
	uint32_t batch_flags;
	uint32_t pad0;

	float msdf[2];
	float color_texture_pixel_size[2];
};

struct PushConstantAttributes
{
	PushConstant base;

	float world[6];
	uint32_t flags;
	uint32_t instance_uniforms_ofs;
	float modulation[4];
	uint32_t lights[4];

	operator PushConstant&() { return base; }
};

struct Batch
{
	/// First instance index into the instance buffer for this batch.
	uint32_t start = 0;
	/// Number of instances in this batch.
	uint32_t instance_count = 0;
	/// Resource ID of the instance buffer for this batch.
	RID instance_buffer; // UMA
	/// Push-constant payload for non-VAO draws.
	InstanceData push_data = {};

	TextureInfo* tex_info;

	Color modulate = Color(1.0, 1.0, 1.0, 1.0);
	float msdf_pix_range = 0.0;
	float msdf_outline = 0.0;

	RCR::Item* clip = nullptr;

	RID material;
	CanvasMaterialData* material_data = nullptr;

	const RCR::Item::Command* command = nullptr;
	RCR::Item::Command::Type command_type =
		RCR::Item::Command::TYPE_ANIMATION_SLICE; // Can default to any type that doesn't form a
												  // batch.
	ShaderVariant shader_variant = SHADER_VARIANT_QUAD;
	RDC::RenderPrimitive render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
	bool use_lighting = false;
	bool use_msdf = false;
	bool use_lcd = false;
	bool has_blend = false;

	// batch-specific data
	union
	{
		// TYPE_PRIMITIVE
		uint32_t primitive_points = 0;
		// TYPE_PARTICLES
		uint32_t mesh_instance_count;
	};

	uint32_t flags = 0;

	_FORCE_INLINE_ PushConstant push_constant() const
	{
		PushConstant pc;
		pc.specular_shininess = tuple_get<6>(*tex_info);
		pc.batch_flags = tuple_get<7>(*tex_info) | flags;
		pc.pad0 = 0;

		pc.msdf[0] = msdf_pix_range;
		pc.msdf[1] = msdf_outline;
		pc.color_texture_pixel_size[0] = tuple_get<5>(*tex_info).x;
		pc.color_texture_pixel_size[1] = tuple_get<5>(*tex_info).y;
		return pc;
	}

	_FORCE_INLINE_ PushConstantAttributes push_constant_attributes() const
	{
		PushConstantAttributes pc;
		pc.base = push_constant();
		memcpy(pc.world, push_data.world, sizeof(pc.world));
		memcpy(pc.modulation, push_data.modulation, sizeof(pc.modulation));
		memcpy(pc.lights, push_data.lights, sizeof(pc.lights));
		pc.flags = push_data.flags;
		pc.instance_uniforms_ofs = push_data.instance_uniforms_ofs;
		return pc;
	}
};

static inline struct State
{
	// state buffer
	struct Buffer
	{
		float canvas_transform[16];
		float screen_transform[16];
		float canvas_normal_transform[16];
		float canvas_modulate[4];

		float screen_pixel_size[2];
		float time;
		uint32_t use_pixel_snap;

		float sdf_to_tex[4];
		float sdf_to_screen[2];
		float screen_to_sdf[2];

		uint32_t directional_light_count;
		float tex_to_sdf;
		float shadow_pixel_size;
		uint32_t flags;
	};

	LocalVector<Batch> canvas_instance_batches;
	uint32_t current_batch_index = 0;

	static_assert(std::is_trivially_destructible_v<InstanceData>);
	static_assert(std::is_trivially_constructible_v<InstanceData>);

	MultiUmaBuffer<1u> instance_buffers = MultiUmaBuffer<1u>("CANVAS_INSTANCE_DATA");
	/// A pointer to the current instance buffer retrieved from <c>instance_buffers</c>.
	InstanceData* instance_data = nullptr;
	/// The index of the next instance to be added to <c>instance_data</c>.
	uint32_t instance_data_index = 0;
	/// Save the previous instance data to allow us to append .
	InstanceData* prev_instance_data = nullptr;
	uint32_t prev_instance_data_index = 0;

	InstanceData intermediary_instance_data;

	uint32_t max_instances_per_buffer = 16384;
	uint32_t max_instance_buffer_size = 16384 * sizeof(InstanceData);

	Vector<RD::Uniform> batch_texture_uniforms;
	RID current_batch_uniform_set;

	LightUniform* light_uniforms = nullptr;

	RID lights_storage_buffer;
	RID canvas_state_buffer;
	RID shadow_sampler;
	RID shadow_texture;
	RID shadow_depth_texture;
	RID shadow_fb;
	int shadow_texture_size = 2048;

	RID shadow_occluder_buffer;
	uint32_t shadow_occluder_buffer_size;
	RID shadow_ocluder_uniform_set;

	RID default_transforms_uniform_set;

	double time;

} state;

static inline Pair<HashMap<PolygonID, RendererRD::PolygonBuffers>, PolygonID> polygon_buffers;

static inline CanvasShaderData* shader_default_version_data = nullptr;
static inline ShaderRD shader_canvas_shader{CanvasShaderRD()};
static inline RID shader_default_version_rd_shader;
static inline RID shader_quad_index_buffer;
static inline RID shader_quad_index_array;
static inline RD::VertexFormatID shader_quad_vertex_format_id;
static inline RD::VertexFormatID shader_primitive_vertex_format_id;
static inline ShaderCompiler shader_compiler;
static inline uint32_t shader_pipeline_compilations[RSE::PIPELINE_SOURCE_MAX] = {};
static inline Mutex shader_mutex;

};

using RendererCanvasLight = FlatTuple<RID, bool, float, float, Transform2D>;

class RendererCanvasRenderRD : public RendererCanvasRender
{
	enum
	{
		BASE_UNIFORM_SET = 0,
		MATERIAL_UNIFORM_SET = 1,
		TRANSFORMS_UNIFORM_SET = 2,
		BATCH_UNIFORM_SET = 3,
	};

	static inline const int SAMPLERS_BINDING_FIRST_INDEX = 10;
	// The size of the ring buffer to store GPU buffers. Triple-buffering the max expected frames in
	// flight.
	static inline const uint32_t BATCH_DATA_BUFFER_COUNT = 3;

	enum
	{
		INSTANCE_FLAGS_LIGHT_COUNT_SHIFT = 0, // 4 bits for light count.

		INSTANCE_FLAGS_CLIP_RECT_UV = (1 << 4),
		INSTANCE_FLAGS_TRANSPOSE_RECT = (1 << 5),

		INSTANCE_FLAGS_NINEPACH_DRAW_CENTER = (1 << 8),
		INSTANCE_FLAGS_NINEPATCH_H_MODE_SHIFT = 9,
		INSTANCE_FLAGS_NINEPATCH_V_MODE_SHIFT = 11,

		INSTANCE_FLAGS_SHADOW_MASKED_SHIFT = 13, // 16 bits.
	};

	enum
	{
		BATCH_FLAGS_INSTANCING_MASK = 0x7F,
		BATCH_FLAGS_INSTANCING_HAS_COLORS = (1 << 7),
		BATCH_FLAGS_INSTANCING_HAS_CUSTOM_DATA = (1 << 8),

		BATCH_FLAGS_DEFAULT_NORMAL_MAP_USED = (1 << 9),
		BATCH_FLAGS_DEFAULT_SPECULAR_MAP_USED = (1 << 10),
	};

	enum
	{
		CANVAS_FLAGS_CONVERT_ATTRIBUTES_TO_LINEAR = (1 << 0),
	};

	enum
	{
		LIGHT_FLAGS_TEXTURE_MASK = 0xFFFF,
		LIGHT_FLAGS_BLEND_SHIFT = 16,
		LIGHT_FLAGS_BLEND_MASK = (3 << 16),
		LIGHT_FLAGS_BLEND_MODE_ADD = (0 << 16),
		LIGHT_FLAGS_BLEND_MODE_SUB = (1 << 16),
		LIGHT_FLAGS_BLEND_MODE_MIX = (2 << 16),
		LIGHT_FLAGS_BLEND_MODE_MASK = (3 << 16),
		LIGHT_FLAGS_HAS_SHADOW = (1 << 20),
		LIGHT_FLAGS_FILTER_SHIFT = 22

	};

	enum
	{
		MAX_RENDER_ITEMS = 256 * 1024,
		MAX_LIGHT_TEXTURES = 1024,
		MAX_LIGHTS_PER_ITEM = 16,
		MAX_LIGHTS_PER_RENDER = 256,
	};

	/****************/
	/**** SHADER ****/
	/****************/

	static RendererRD::MaterialStorage::ShaderData* _create_shader_func();

	static RendererRD::MaterialStorage::ShaderData* _create_shader_funcs()
	{
		return _create_shader_func();
	}

	static RendererRD::MaterialStorage::MaterialData* _create_material_func(
		RendererRD::CanvasShaderData* p_shader);

	static RendererRD::MaterialStorage::MaterialData* _create_material_funcs(
		RendererRD::MaterialStorage::ShaderData* p_shader)
	{
		return _create_material_func(static_cast<RendererRD::CanvasShaderData*>(p_shader));
	}

	/**************************/
	/**** CANVAS TEXTURES *****/
	/**************************/

	/******************/
	/**** POLYGONS ****/
	/******************/

	static inline RID primitive_arrays_index_array[4];

	using CanvasLight = RendererCanvasLight;

	static inline RID_Owner<CanvasLight> canvas_light_owner;



	using OccluderPolygon = RendererCanvasOccluderPolygonT<RID>;

	static inline RID_Owner<OccluderPolygon> occluder_polygon_owner;

	enum ShadowRenderMode
	{
		SHADOW_RENDER_MODE_DIRECTIONAL_SHADOW,
		SHADOW_RENDER_MODE_POSITIONAL_SHADOW,
		SHADOW_RENDER_MODE_SDF,
	};

	enum
	{
		SHADOW_RENDER_SDF_TRIANGLES,
		SHADOW_RENDER_SDF_LINES,
	};

	static inline ShaderRD shadow_render_shader{CanvasOcclusionShaderRD()};
	static inline RID shadow_render_shader_version;
	static inline RID shadow_render_pipelines[2];
	static inline RID shadow_render_sdf_pipelines[2];
	static inline RD::VertexFormatID shadow_render_vertex_format;
	static inline RD::VertexFormatID shadow_render_sdf_vertex_format;
	static inline RD::FramebufferFormatID shadow_render_framebuffer_format;
	static inline RD::FramebufferFormatID shadow_render_sdf_framebuffer_format;

	// state that does not vary across rendering all items

	static_assert(sizeof(RendererRD::InstanceData) == 128, "2D instance data struct size must be 128 bytes");

	// TextureState is used to determine when a new batch is required due to a change of texture
	// state.

	/// A key used to uniquely identify a distinct BATCH_UNIFORM_SET
	using RIDSetKey = RendererRD::TextureState;

	static void _before_evict(RendererCanvasRenderRD::RIDSetKey& p_key, RID& p_rid);
	static void _uniform_set_invalidation_callback(void* p_userdata);
	static void _canvas_texture_invalidation_callback(bool p_deleted, void* p_userdata);

	typedef LRUCache<RIDSetKey, RID, HashMapHasherDefault, HashMapComparatorDefault<RIDSetKey>,
		_before_evict>
		RIDCache;
	static inline RIDCache rid_set_to_uniform_set;
	/// Maps a CanvasTexture to its associated uniform sets, which must
	/// be invalidated when the CanvasTexture is updated, such as changing the
	/// diffuse texture.
	static inline HashMap<RID, TightLocalVector<RID>> canvas_texture_to_uniform_set;

	static inline constexpr uint32_t PUSH_DATA_INSTANCE_COUNT =
		0x8000'0000; // Use high bit to indicate instance data comes from push_data.
	static inline constexpr uint32_t INSTANCE_COUNT_MASK = 0x7fff'ffff;

	static inline HashMap<RendererRD::TextureState, RendererRD::TextureInfo, HashMapHasherDefault,
		HashMapComparatorDefault<RendererRD::TextureState>,
		PagedAllocator<HashMapElement<RendererRD::TextureState, RendererRD::TextureInfo>>>
		texture_info_map;

	static inline RCR::Item* items[MAX_RENDER_ITEMS];

	static inline RendererRD::TextureInfo default_texture_info;

	static inline bool using_directional_lights = false;
	static inline RID default_canvas_texture;

	static inline RID default_canvas_group_shader;
	static inline RID default_canvas_group_material;
	static inline RID default_clip_children_material;
	static inline RID default_clip_children_shader;

	static inline RSE::CanvasItemTextureFilter default_filter =
		RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
	static inline RSE::CanvasItemTextureRepeat default_repeat =
		RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;

	static RID _create_base_uniform_set(RID p_to_render_target, bool p_backbuffer);

	static inline bool debug_redraw = false;
	static inline Color debug_redraw_color;
	static inline double debug_redraw_time = 1.0;

	// A structure to store cached render target information
	using RenderTarget = Pair<RID, bool>;

	static inline RID _get_pipeline_specialization_or_ubershader(RendererRD::CanvasShaderData* p_shader_data,
		RendererRD::PipelineKey& r_pipeline_key, RendererRD::PushConstant& r_push_constant, RID p_mesh_instance = RID(),
		void* p_surface = nullptr, uint32_t p_surface_index = 0, RID* r_vertex_array = nullptr);
	static void _render_batch_items(RenderTarget p_to_render_target, int p_item_count,
		const Transform2D& p_canvas_transform_inverse, Light* p_lights, bool& r_sdf_used,
		bool p_to_backbuffer = false, RenderingServerTypes::RenderInfo* r_render_info = nullptr);
	static void _record_item_commands(const RCR::Item* p_item, RenderTarget p_render_target,
		const Transform2D& p_base_transform, RCR::Item*& r_current_clip, Light* p_lights,
		bool& r_batch_broken, bool& r_sdf_used, RendererRD::Batch*& r_current_batch);
	static void _render_batch(RD::DrawListID p_draw_list, RendererRD::CanvasShaderData* p_shader_data,
		RenderingDevice::FramebufferFormatID p_framebuffer_format, Light* p_lights,
		const RendererRD::Batch* p_batch, RenderingServerTypes::RenderInfo* r_render_info = nullptr);
	static void _prepare_batch_texture_info(
		RID p_texture, RendererRD::TextureState& p_state, RendererRD::TextureInfo* p_info);

	// non-UMA
	static RendererRD::InstanceData* new_instance_data(RendererRD::Batch& p_current_batch,
		const RendererRD::InstanceData& template_instance, bool p_use_push_data = false);
	[[nodiscard]] static RendererRD::Batch* _new_batch(bool& r_batch_broken);
	static void _add_to_batch(bool& r_batch_broken, RendererRD::Batch*& r_current_batch);
	static void _allocate_instance_buffer();

	static _FORCE_INLINE_ void _update_transform_2d_to_mat2x4(
		const Transform2D& p_transform, float* p_mat2x4);
	static _FORCE_INLINE_ void _update_transform_2d_to_mat2x3(
		const Transform2D& p_transform, float* p_mat2x3);

	static _FORCE_INLINE_ void _update_transform_2d_to_mat4(
		const Transform2D& p_transform, float* p_mat4);
	static _FORCE_INLINE_ void _update_transform_to_mat4(
		const Transform3D& p_transform, float* p_mat4);

	static void _update_shadow_atlas();
	static void _update_occluder_buffer(uint32_t p_size);

public:
	static void initialize();
	static void finalize();

	static PolygonID request_polygon(const Vector<int>& p_indices, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, const Vector<Point2>& p_uvs = Vector<Point2>(),
		const Vector<int>& p_bones = Vector<int>(),
		const Vector<float>& p_weights = Vector<float>(), int p_count = -1);
	static void free_polygon(PolygonID p_polygon);

	static RID light_create();
	static void light_set_texture(RID p_rid, RID p_texture);
	static void light_set_use_shadow(RID p_rid, bool p_enable);
	static void light_update_shadow(RID p_rid, int p_shadow_index, const Transform2D& p_light_xform,
		int p_light_mask, float p_near, float p_far, LightOccluderInstance* p_occluders,
		const Rect2& p_light_rect);
	static void light_update_directional_shadow(RID p_rid, int p_shadow_index,
		const Transform2D& p_light_xform, int p_light_mask, float p_cull_distance,
		const Rect2& p_clip_rect, LightOccluderInstance* p_occluders);

	static void render_sdf(RID p_render_target, LightOccluderInstance* p_occluders);

	static RID occluder_polygon_create();
	static void occluder_polygon_set_shape(
		RID p_occluder, const Vector<Vector2>& p_points, bool p_closed);
	static void occluder_polygon_set_cull_mode(
		RID p_occluder, RSE::CanvasOccluderPolygonCullMode p_mode);

	static void canvas_render_items(RID p_to_render_target, RCR::Item* p_item_list,
		const Color& p_modulate, Light* p_light_list, Light* p_directional_light_list,
		const Transform2D& p_canvas_transform, RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
		bool& r_sdf_used, RenderingServerTypes::RenderInfo* r_render_info = nullptr);

	static void set_shadow_texture_size(int p_size);

	static void set_debug_redraw(bool p_enabled, double p_time, const Color& p_color);

	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);

	static void set_time(double p_time);
	static void update();
	static bool free(RID p_rid);
	RendererCanvasRenderRD();
	~RendererCanvasRenderRD();
};

#include "core/string/ustring.hh"
#include "core/io/ip.hh"

namespace RendererRD
{

class MeshStorage final
{
public:
	enum DefaultRDBuffer
	{
		DEFAULT_RD_BUFFER_VERTEX,
		DEFAULT_RD_BUFFER_NORMAL,
		DEFAULT_RD_BUFFER_TANGENT,
		DEFAULT_RD_BUFFER_COLOR,
		DEFAULT_RD_BUFFER_TEX_UV,
		DEFAULT_RD_BUFFER_TEX_UV2,
		DEFAULT_RD_BUFFER_CUSTOM0,
		DEFAULT_RD_BUFFER_CUSTOM1,
		DEFAULT_RD_BUFFER_CUSTOM2,
		DEFAULT_RD_BUFFER_CUSTOM3,
		DEFAULT_RD_BUFFER_BONES,
		DEFAULT_RD_BUFFER_WEIGHTS,
		DEFAULT_RD_BUFFER_MAX,
	};

	enum IndirectMultiMesh : uint32_t
	{
		INDIRECT_MULTIMESH_COMMAND_STRIDE = 5
	};

private:
	static inline RID default_rd_storage_buffer;

	/* Mesh */

	static inline RID mesh_default_rd_buffers[DEFAULT_RD_BUFFER_MAX];

	struct MeshInstance;

	struct Mesh
	{
		struct Surface
		{
			RSE::PrimitiveType primitive = RSE::PRIMITIVE_POINTS;
			uint64_t format = 0;

			uint32_t vertex_count = 0;
			RID vertex_buffer;
			uint32_t vertex_buffer_size = 0;

			RID attribute_buffer;
			uint32_t attribute_buffer_size = 0;

			RID skin_buffer;
			uint32_t skin_buffer_size = 0;

			struct Version
			{
				uint64_t input_mask = 0;
				uint32_t current_buffer = 0;
				uint32_t previous_buffer = 0;
				bool input_motion_vectors = false;
				bool point_size_emulated = false;
				RD::VertexFormatID vertex_format = 0;
				RID vertex_array;
			};

			SpinLock version_lock;
			Version* versions = nullptr;
			uint32_t version_count = 0;

			RID index_buffer;
			uint32_t index_buffer_size = 0;
			RID index_array;
			uint32_t index_count = 0;

			using LOD = FlatTuple<float, uint32_t, RID, uint32_t, RID>;

			LOD* lods = nullptr;
			uint32_t lod_count = 0;

			AABB aabb;

			Vector<AABB> bone_aabbs;

			Transform3D mesh_to_skeleton_xform;

			Vector4 uv_scale;

			RID blend_shape_buffer;
			uint32_t blend_shape_buffer_size = 0;

			RID material;

			uint32_t render_index = 0;
			uint64_t render_pass = 0;

			uint32_t multimesh_render_index = 0;
			uint64_t multimesh_render_pass = 0;

			uint32_t particles_render_index = 0;
			uint64_t particles_render_pass = 0;

			RID uniform_set;
		};

		uint32_t blend_shape_count = 0;
		RSE::BlendShapeMode blend_shape_mode = RSE::BLEND_SHAPE_MODE_NORMALIZED;

		Surface** surfaces = nullptr;
		uint32_t surface_count = 0;

		bool has_bone_weights = false;

		AABB aabb;
		AABB custom_aabb;
		uint64_t skeleton_aabb_version = 0;
		RID skeleton_aabb_rid;

		Vector<RID> material_cache;

		List<MeshInstance*> instances;

		RID shadow_mesh;
		HashSet<Mesh*> shadow_owners;

		String path;

		Dependency dependency;
	};

	static inline RID_Owner<Mesh, true> mesh_owner;

	/* Mesh Instance API */

	struct MeshInstance
	{
		Mesh* mesh = nullptr;
		RID skeleton;

		struct Surface
		{
			RID vertex_buffer[2];
			RID uniform_set[2];
			uint32_t current_buffer = 0;
			uint32_t previous_buffer = 0;
			uint64_t last_change = 0;

			Mesh::Surface::Version* versions = nullptr;
			uint32_t version_count = 0;
		};

		LocalVector<Surface> surfaces;
		LocalVector<float> blend_weights;

		RID blend_weights_buffer;
		List<MeshInstance*>::Element* I = nullptr;
		uint64_t skeleton_version = 0;
		bool dirty = false;
		bool weights_dirty = false;
		SelfList<MeshInstance> weight_update_list;
		SelfList<MeshInstance> array_update_list;
		Transform2D canvas_item_transform_2d;

		MeshInstance() : weight_update_list(this), array_update_list(this) {}
	};

	static RD::VertexFormatID _mesh_surface_generate_vertex_format(uint64_t p_surface_format,
		uint64_t p_input_mask, bool p_instanced_surface, bool p_input_motion_vectors,
		bool p_point_size_emulated, uint32_t& r_position_stride);
	static void _mesh_surface_generate_version_for_input_mask(Mesh::Surface::Version& v, Mesh::Surface* s,
		uint64_t p_input_mask, bool p_input_motion_vectors, bool p_point_size_emulated,
		MeshInstance::Surface* mis = nullptr, uint32_t p_current_buffer = 0,
		uint32_t p_previous_buffer = 0);
	static void _mesh_surface_clear(Mesh* p_mesh, int p_surface);

	static void _mesh_instance_clear(MeshInstance* mi);
	static void _mesh_instance_add_surface(MeshInstance* mi, Mesh* mesh, uint32_t p_surface);
	static void _mesh_instance_add_surface_buffer(MeshInstance* mi, Mesh* mesh, MeshInstance::Surface* s,
		uint32_t p_surface, uint32_t p_buffer_index);
	static void _mesh_instance_remove_surface(MeshInstance* mi, int p_surface);

	static inline RID_Owner<MeshInstance> mesh_instance_owner;

	static inline SelfList<MeshInstance>::List dirty_mesh_instance_weights;
	static inline SelfList<MeshInstance>::List dirty_mesh_instance_arrays;

	/* MultiMesh */

	struct MultiMesh
	{
		RID mesh;
		int instances = 0;
		RSE::MultimeshTransformFormat xform_format = RSE::MULTIMESH_TRANSFORM_3D;
		bool uses_colors = false;
		bool uses_custom_data = false;
		int visible_instances = -1;
		AABB aabb;
		AABB custom_aabb;
		bool aabb_dirty = false;
		bool buffer_set = false;
		bool indirect = false;
		bool motion_vectors_enabled = false;
		uint32_t motion_vectors_current_offset = 0;
		uint32_t motion_vectors_previous_offset = 0;
		uint64_t motion_vectors_last_change = -1;
		uint32_t stride_cache = 0;
		uint32_t color_offset_cache = 0;
		uint32_t custom_data_offset_cache = 0;

		Vector<float> data_cache;
		bool* data_cache_dirty_regions = nullptr;
		uint32_t data_cache_dirty_region_count = 0;
		bool* previous_data_cache_dirty_regions = nullptr;
		uint32_t previous_data_cache_dirty_region_count = 0;

		RID buffer;
		RID uniform_set_3d;
		RID uniform_set_2d;
		RID command_buffer;

		bool dirty = false;
		MultiMesh* dirty_list = nullptr;

		RendererMeshStorage::MultiMeshInterpolator interpolator = RendererMeshStorage::make_multimesh_interpolator();

		Dependency dependency;
	};

	static inline RID_Owner<MultiMesh, true> multimesh_owner;

	static inline MultiMesh* multimesh_dirty_list = nullptr;

	static _FORCE_INLINE_ void _multimesh_make_local(MultiMesh* multimesh);
	static _FORCE_INLINE_ void _multimesh_update_motion_vectors_data_cache(MultiMesh* multimesh);
	static _FORCE_INLINE_ bool _multimesh_uses_motion_vectors(MultiMesh* multimesh);
	static _FORCE_INLINE_ void _multimesh_mark_dirty(MultiMesh* multimesh, int p_index, bool p_aabb);
	static _FORCE_INLINE_ void _multimesh_mark_all_dirty(MultiMesh* multimesh, bool p_data, bool p_aabb);
	static _FORCE_INLINE_ void _multimesh_re_create_aabb(
		MultiMesh* multimesh, const float* p_data, int p_instances);

	/* Skeleton */

	enum
	{
		SKELETON_UNIFORM_SET_INSTANCE = 0,
		SKELETON_UNIFORM_SET_SURFACE = 1,
		SKELETON_UNIFORM_SET_SKELETON = 2,
		SKELETON_SHADER_MODE_2D = 0,
		SKELETON_SHADER_MODE_3D,
		SKELETON_SHADER_MODE_MAX
	};

	static inline ShaderRD skeleton_shader{SkeletonShaderRD()};
	static inline RID skeleton_shader_version;
	static inline RID skeleton_shader_version_shader[SKELETON_SHADER_MODE_MAX];
	static inline RID skeleton_shader_pipeline[SKELETON_SHADER_MODE_MAX];
	static inline RID skeleton_shader_default_uniform_set;

	using Skeleton = RendererSkeletonT<uint32_t>;

	static inline RID_Owner<Skeleton, true> skeleton_owner;

	static _FORCE_INLINE_ void _skeleton_make_dirty(Skeleton* skeleton);

	static inline Skeleton* skeleton_dirty_list = nullptr;

	enum AttributeLocation
	{
		ATTRIBUTE_LOCATION_PREV_VERTEX = 12,
		ATTRIBUTE_LOCATION_PREV_NORMAL = 13,
		ATTRIBUTE_LOCATION_PREV_TANGENT = 14
	};

public:
	MeshStorage() = delete;
	~MeshStorage() = delete;
	MeshStorage(const MeshStorage&) = delete;
	MeshStorage& operator=(const MeshStorage&) = delete;

	static void initialize();
	static void finalize();
	static bool free(RID p_rid);

	static RID get_default_rd_storage_buffer() { return default_rd_storage_buffer; }

	/* MESH API */

	static bool owns_mesh(RID p_rid) { return mesh_owner.owns(p_rid); }

	static RID mesh_allocate();
	static void mesh_initialize(RID p_mesh);
	static void mesh_free(RID p_rid);

	static void mesh_set_blend_shape_count(RID p_mesh, int p_blend_shape_count);

	static void mesh_add_surface(RID p_mesh, const RenderingServerTypes::SurfaceData& p_surface);

	static int mesh_get_blend_shape_count(RID p_mesh);

	static void mesh_set_blend_shape_mode(RID p_mesh, RSE::BlendShapeMode p_mode);
	static RSE::BlendShapeMode mesh_get_blend_shape_mode(RID p_mesh);

	static void mesh_surface_update_vertex_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_attribute_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_skin_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_index_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);

	static void mesh_surface_set_material(RID p_mesh, int p_surface, RID p_material);
	static RID mesh_surface_get_material(RID p_mesh, int p_surface);

	static RenderingServerTypes::SurfaceData mesh_get_surface(RID p_mesh, int p_surface);

	static RID mesh_surface_get_vertex_buffer_rd_rid(RID p_mesh, int p_surface);
	static RID mesh_surface_get_attribute_buffer_rd_rid(RID p_mesh, int p_surface);
	static RID mesh_surface_get_skin_buffer_rd_rid(RID p_mesh, int p_surface);
	static RID mesh_surface_get_index_buffer_rd_rid(RID p_mesh, int p_surface);

	static int mesh_get_surface_count(RID p_mesh);

	static void mesh_set_custom_aabb(RID p_mesh, const AABB& p_aabb);
	static AABB mesh_get_custom_aabb(RID p_mesh);

	static AABB mesh_get_aabb(RID p_mesh, RID p_skeleton = RID());
	static void mesh_set_shadow_mesh(RID p_mesh, RID p_shadow_mesh);

	static void mesh_set_path(RID p_mesh, const String& p_path);
	static String mesh_get_path(RID p_mesh);

	static void mesh_clear(RID p_mesh);
	static void mesh_surface_remove(RID p_mesh, int p_surface);

	static void mesh_debug_usage(List<RenderingServerTypes::MeshInfo>* r_info);

	static bool mesh_needs_instance(RID p_mesh, bool p_has_skeleton);

	static _FORCE_INLINE_ const RID* mesh_get_surface_count_and_materials(
		RID p_mesh, uint32_t& r_surface_count)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(mesh, nullptr);
		r_surface_count = mesh->surface_count;
		if (r_surface_count == 0) {
			return nullptr;
		}
		if (mesh->material_cache.is_empty()) {
			mesh->material_cache.resize(mesh->surface_count);
			for (uint32_t i = 0; i < r_surface_count; i++) {
				mesh->material_cache.write[i] = mesh->surfaces[i]->material;
			}
		}

		return mesh->material_cache.ptr();
	}

	static _FORCE_INLINE_ void* mesh_get_surface(RID p_mesh, uint32_t p_surface_index)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(mesh, nullptr);
		ERR_FAIL_UNSIGNED_INDEX_V(p_surface_index, mesh->surface_count, nullptr);

		return mesh->surfaces[p_surface_index];
	}

	static _FORCE_INLINE_ RID mesh_get_shadow_mesh(RID p_mesh)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(mesh, RID());

		return mesh->shadow_mesh;
	}

	static _FORCE_INLINE_ RSE::PrimitiveType mesh_surface_get_primitive(void* p_surface)
	{
		Mesh::Surface* surface = reinterpret_cast<Mesh::Surface*>(p_surface);
		return surface->primitive;
	}

	static _FORCE_INLINE_ uint32_t mesh_surface_get_vertex_count(void* p_surface)
	{
		Mesh::Surface* surface = reinterpret_cast<Mesh::Surface*>(p_surface);
		return surface->vertex_count;
	}

	static _FORCE_INLINE_ bool mesh_surface_has_lod(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->lod_count > 0;
	}

	static _FORCE_INLINE_ uint32_t mesh_surface_get_vertices_drawn_count(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->index_count ? s->index_count : s->vertex_count;
	}

	static _FORCE_INLINE_ AABB mesh_surface_get_aabb(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->aabb;
	}

	static _FORCE_INLINE_ uint64_t mesh_surface_get_format(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->format;
	}

	static _FORCE_INLINE_ Vector4 mesh_surface_get_uv_scale(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->uv_scale;
	}

	static _FORCE_INLINE_ uint32_t mesh_surface_get_lod(void* p_surface, float p_model_scale,
		float p_distance_threshold, float p_mesh_lod_threshold, uint32_t& r_index_count)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);

		int32_t current_lod = -1;
		r_index_count = s->index_count;
		for (uint32_t i = 0; i < s->lod_count; i++) {
			float screen_size = tuple_get<0>(s->lods[i]) * p_model_scale / p_distance_threshold;
			if (screen_size > p_mesh_lod_threshold) {
				break;
			}
			current_lod = i;
		}
		if (current_lod == -1) {
			return 0;
		}
		else {
			r_index_count = tuple_get<1>(s->lods[current_lod]);
			return current_lod + 1;
		}
	}

	static _FORCE_INLINE_ RID mesh_surface_get_index_array(void* p_surface, uint32_t p_lod)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);

		if (p_lod == 0) {
			return s->index_array;
		}
		else {
			return tuple_get<4>(s->lods[p_lod - 1]);
		}
	}

	static _FORCE_INLINE_ void mesh_surface_get_vertex_arrays_and_format(void* p_surface,
		uint64_t p_input_mask, bool p_input_motion_vectors, bool p_point_size_emulated,
		RID& r_vertex_array_rd, RD::VertexFormatID& r_vertex_format)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);

		s->version_lock.lock();

		for (uint32_t i = 0; i < s->version_count; i++) {
			if (s->versions[i].input_mask != p_input_mask ||
				s->versions[i].input_motion_vectors != p_input_motion_vectors ||
				s->versions[i].point_size_emulated != p_point_size_emulated) {
				continue;
			}

			r_vertex_format = s->versions[i].vertex_format;
			r_vertex_array_rd = s->versions[i].vertex_array;
			s->version_lock.unlock();
			return;
		}

		uint32_t version = s->version_count;
		s->version_count++;
		s->versions = (Mesh::Surface::Version*)memrealloc(
			s->versions, sizeof(Mesh::Surface::Version) * s->version_count);

		_mesh_surface_generate_version_for_input_mask(
			s->versions[version], s, p_input_mask, p_input_motion_vectors, p_point_size_emulated);

		r_vertex_format = s->versions[version].vertex_format;
		r_vertex_array_rd = s->versions[version].vertex_array;

		s->version_lock.unlock();
	}

	static _FORCE_INLINE_ void mesh_instance_surface_get_vertex_arrays_and_format(RID p_mesh_instance,
		uint64_t p_surface_index, uint64_t p_input_mask, bool p_input_motion_vectors,
		bool p_point_size_emulated, RID& r_vertex_array_rd, RD::VertexFormatID& r_vertex_format)
	{
		MeshInstance* mi = mesh_instance_owner.get_or_null(p_mesh_instance);
		ERR_FAIL_NULL(mi);
		Mesh* mesh = mi->mesh;
		ERR_FAIL_UNSIGNED_INDEX(p_surface_index, mesh->surface_count);

		MeshInstance::Surface* mis = &mi->surfaces[p_surface_index];
		Mesh::Surface* s = mesh->surfaces[p_surface_index];
		uint32_t current_buffer = mis->current_buffer;

		uint32_t previous_buffer =
			p_input_motion_vectors && (RendererCompositor::get_frame_number() == mis->last_change)
				? mis->previous_buffer
				: current_buffer;

		s->version_lock.lock();

		for (uint32_t i = 0; i < mis->version_count; i++) {
			if (mis->versions[i].input_mask != p_input_mask ||
				mis->versions[i].input_motion_vectors != p_input_motion_vectors) {
				continue;
			}

			if (mis->versions[i].current_buffer != current_buffer ||
				mis->versions[i].previous_buffer != previous_buffer) {
				continue;
			}

			r_vertex_format = mis->versions[i].vertex_format;
			r_vertex_array_rd = mis->versions[i].vertex_array;
			s->version_lock.unlock();
			return;
		}

		uint32_t version = mis->version_count;
		mis->version_count++;
		mis->versions = (Mesh::Surface::Version*)memrealloc(
			mis->versions, sizeof(Mesh::Surface::Version) * mis->version_count);

		_mesh_surface_generate_version_for_input_mask(mis->versions[version], s, p_input_mask,
			p_input_motion_vectors, p_point_size_emulated, mis, current_buffer, previous_buffer);

		r_vertex_format = mis->versions[version].vertex_format;
		r_vertex_array_rd = mis->versions[version].vertex_array;

		s->version_lock.unlock();
	}

	static _FORCE_INLINE_ RID mesh_get_default_rd_buffer(DefaultRDBuffer p_buffer)
	{
		ERR_FAIL_INDEX_V(p_buffer, DEFAULT_RD_BUFFER_MAX, RID());
		return mesh_default_rd_buffers[p_buffer];
	}

	_FORCE_INLINE_ uint32_t mesh_surface_get_render_pass_index(
		RID p_mesh, uint32_t p_surface_index, uint64_t p_render_pass, uint32_t* r_index)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		Mesh::Surface* s = mesh->surfaces[p_surface_index];

		if (s->render_pass != p_render_pass) {
			(*r_index)++;
			s->render_pass = p_render_pass;
			s->render_index = *r_index;
		}

		return s->render_index;
	}

	_FORCE_INLINE_ uint32_t mesh_surface_get_multimesh_render_pass_index(
		RID p_mesh, uint32_t p_surface_index, uint64_t p_render_pass, uint32_t* r_index)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		Mesh::Surface* s = mesh->surfaces[p_surface_index];

		if (s->multimesh_render_pass != p_render_pass) {
			(*r_index)++;
			s->multimesh_render_pass = p_render_pass;
			s->multimesh_render_index = *r_index;
		}

		return s->multimesh_render_index;
	}

	_FORCE_INLINE_ uint32_t mesh_surface_get_particles_render_pass_index(
		RID p_mesh, uint32_t p_surface_index, uint64_t p_render_pass, uint32_t* r_index)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		Mesh::Surface* s = mesh->surfaces[p_surface_index];

		if (s->particles_render_pass != p_render_pass) {
			(*r_index)++;
			s->particles_render_pass = p_render_pass;
			s->particles_render_index = *r_index;
		}

		return s->particles_render_index;
	}

	static _FORCE_INLINE_ RD::VertexFormatID mesh_surface_get_vertex_format(void* p_surface,
		uint64_t p_input_mask, bool p_instanced_surface, bool p_input_motion_vectors,
		bool p_point_size_emulated)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		uint32_t position_stride = 0;
		return _mesh_surface_generate_vertex_format(s->format, p_input_mask, p_instanced_surface,
			p_input_motion_vectors, p_point_size_emulated, position_stride);
	}

	static Dependency* mesh_get_dependency(RID p_mesh);

	/* MESH INSTANCE API */

	static bool owns_mesh_instance(RID p_rid) { return mesh_instance_owner.owns(p_rid); }

	static RID mesh_instance_create(RID p_base);
	static void mesh_instance_free(RID p_rid);
	static void mesh_instance_set_skeleton(RID p_mesh_instance, RID p_skeleton);
	static void mesh_instance_set_blend_shape_weight(RID p_mesh_instance, int p_shape, float p_weight);
	static void mesh_instance_check_for_update(RID p_mesh_instance);
	static void mesh_instance_set_canvas_item_transform(
		RID p_mesh_instance, const Transform2D& p_transform);
	static void update_mesh_instances();

	/* MULTIMESH API */

	static bool owns_multimesh(RID p_rid) { return multimesh_owner.owns(p_rid); }

	static RID _multimesh_allocate();
	static void _multimesh_initialize(RID p_multimesh);
	static void _multimesh_free(RID p_rid);

	static void _multimesh_allocate_data(RID p_multimesh, int p_instances,
		RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors = false,
		bool p_use_custom_data = false, bool p_use_indirect = false);
	static int _multimesh_get_instance_count(RID p_multimesh);

	static void _multimesh_set_mesh(RID p_multimesh, RID p_mesh);
	static void _multimesh_instance_set_transform(
		RID p_multimesh, int p_index, const Transform3D& p_transform);
	static void _multimesh_instance_set_transform_2d(
		RID p_multimesh, int p_index, const Transform2D& p_transform);
	static void _multimesh_instance_set_color(RID p_multimesh, int p_index, const Color& p_color);
	static void _multimesh_instance_set_custom_data(RID p_multimesh, int p_index, const Color& p_color);

	static RID _multimesh_get_mesh(RID p_multimesh);

	static Transform3D _multimesh_instance_get_transform(RID p_multimesh, int p_index);
	static Transform2D _multimesh_instance_get_transform_2d(RID p_multimesh, int p_index);
	static Color _multimesh_instance_get_color(RID p_multimesh, int p_index);
	static Color _multimesh_instance_get_custom_data(RID p_multimesh, int p_index);

	static void _multimesh_set_buffer(RID p_multimesh, const Vector<float>& p_buffer);
	static RID _multimesh_get_command_buffer_rd_rid(RID p_multimesh);
	static RID _multimesh_get_buffer_rd_rid(RID p_multimesh);
	static Vector<float> _multimesh_get_buffer(RID p_multimesh);

	static void _multimesh_set_visible_instances(RID p_multimesh, int p_visible);
	static int _multimesh_get_visible_instances(RID p_multimesh);

	static void _multimesh_set_custom_aabb(RID p_multimesh, const AABB& p_aabb);
	static AABB _multimesh_get_custom_aabb(RID p_multimesh);

	static AABB _multimesh_get_aabb(RID p_multimesh);

	static RendererMeshStorage::MultiMeshInterpolator* _multimesh_get_interpolator(RID p_multimesh);

	static void _update_dirty_multimeshes();
	static void _multimesh_get_motion_vectors_offsets(
		RID p_multimesh, uint32_t& r_current_offset, uint32_t& r_prev_offset);
	static bool _multimesh_uses_motion_vectors_offsets(RID p_multimesh);
	static bool _multimesh_uses_motion_vectors(RID p_multimesh);

	static _FORCE_INLINE_ bool multimesh_uses_indirect(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, false);
		return multimesh->indirect;
	}

	static _FORCE_INLINE_ RSE::MultimeshTransformFormat multimesh_get_transform_format(
		RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, RSE::MULTIMESH_TRANSFORM_3D);
		return multimesh->xform_format;
	}

	static _FORCE_INLINE_ bool multimesh_uses_colors(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, false);
		return multimesh->uses_colors;
	}

	static _FORCE_INLINE_ bool multimesh_uses_custom_data(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, false);
		return multimesh->uses_custom_data;
	}

	static _FORCE_INLINE_ uint32_t multimesh_get_instances_to_draw(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, 0);
		if (multimesh->visible_instances >= 0) {
			return multimesh->visible_instances;
		}
		return multimesh->instances;
	}

	static _FORCE_INLINE_ RID multimesh_get_3d_uniform_set(
		RID p_multimesh, RID p_shader, uint32_t p_set)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		if (multimesh == nullptr) {
			return RID();
		}
		if (!multimesh->uniform_set_3d.is_valid()) {
			if (!multimesh->buffer.is_valid()) {
				return RID();
			}
			Vector<RD::Uniform> uniforms;
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 0;
			u.append_id(multimesh->buffer);
			uniforms.push_back(u);
			multimesh->uniform_set_3d = RD::uniform_set_create(uniforms, p_shader, p_set);
		}

		return multimesh->uniform_set_3d;
	}

	static _FORCE_INLINE_ RID multimesh_get_2d_uniform_set(
		RID p_multimesh, RID p_shader, uint32_t p_set)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		if (multimesh == nullptr) {
			return RID();
		}
		if (!multimesh->uniform_set_2d.is_valid()) {
			if (!multimesh->buffer.is_valid()) {
				return RID();
			}
			Vector<RD::Uniform> uniforms;
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 0;
			u.append_id(multimesh->buffer);
			uniforms.push_back(u);
			multimesh->uniform_set_2d = RD::uniform_set_create(uniforms, p_shader, p_set);
		}

		return multimesh->uniform_set_2d;
	}

	static Dependency* multimesh_get_dependency(RID p_multimesh);

	/* SKELETON API */

	static bool owns_skeleton(RID p_rid) { return skeleton_owner.owns(p_rid); }

	static RID skeleton_allocate();
	static void skeleton_initialize(RID p_skeleton);
	static void skeleton_free(RID p_rid);

	static void skeleton_allocate_data(RID p_skeleton, int p_bones, bool p_2d_skeleton = false);
	static void skeleton_set_base_transform_2d(RID p_skeleton, const Transform2D& p_base_transform);
	static int skeleton_get_bone_count(RID p_skeleton);
	static void skeleton_bone_set_transform(RID p_skeleton, int p_bone, const Transform3D& p_transform);
	static Transform3D skeleton_bone_get_transform(RID p_skeleton, int p_bone);
	static void skeleton_bone_set_transform_2d(RID p_skeleton, int p_bone, const Transform2D& p_transform);
	static Transform2D skeleton_bone_get_transform_2d(RID p_skeleton, int p_bone);

	static void skeleton_update_dependency(RID p_skeleton, DependencyTracker* p_instance);

	static void _update_dirty_skeletons();

	static _FORCE_INLINE_ bool skeleton_is_valid(RID p_skeleton)
	{
		return skeleton_owner.get_or_null(p_skeleton) != nullptr;
	}

	static _FORCE_INLINE_ RID skeleton_get_3d_uniform_set(
		RID p_skeleton, RID p_shader, uint32_t p_set)
	{
		Skeleton* skeleton = skeleton_owner.get_or_null(p_skeleton);
		ERR_FAIL_NULL_V(skeleton, RID());
		if (skeleton->size == 0) {
			return RID();
		}
		if (skeleton->use_2d) {
			return RID();
		}
		if (!skeleton->uniform_set_3d.is_valid()) {
			Vector<RD::Uniform> uniforms;
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 0;
			u.append_id(skeleton->buffer);
			uniforms.push_back(u);
			skeleton->uniform_set_3d = RD::uniform_set_create(uniforms, p_shader, p_set);
		}

		return skeleton->uniform_set_3d;
	}
};

} // namespace RendererRD

#include "core/string/ustring.hh"
#include "core/io/ip.hh"

namespace RendererRD
{


class ParticlesStorage final
{
public:
	enum
	{
		BASE_UNIFORM_SET,
		MATERIAL_UNIFORM_SET,
		COLLISION_TEXTURTES_UNIFORM_SET,
	};

	static inline const int SAMPLERS_BINDING_FIRST_INDEX = 3;

private:
	/* EFFECTS */

	/* PARTICLES */

	struct ParticleData
	{
		float xform[16];
		float velocity[3];
		uint32_t active;
		float color[4];
		float custom[4];
	};

	struct ParticlesFrameParams
	{
		enum
		{
			MAX_ATTRACTORS = 32,
			MAX_COLLIDERS = 32,
			MAX_3D_TEXTURES = 7
		};

		enum AttractorType
		{
			ATTRACTOR_TYPE_SPHERE,
			ATTRACTOR_TYPE_BOX,
			ATTRACTOR_TYPE_VECTOR_FIELD,
		};

		struct Attractor
		{
			float transform[16];
			float extents[3]; // extents or radius
			uint32_t type;

			uint32_t texture_index; // texture index for vector field
			float strength;
			float attenuation;
			float directionality;
		};

		enum CollisionType
		{
			COLLISION_TYPE_SPHERE,
			COLLISION_TYPE_BOX,
			COLLISION_TYPE_SDF,
			COLLISION_TYPE_HEIGHT_FIELD,
			COLLISION_TYPE_2D_SDF,
		};

		struct Collider
		{
			float transform[16];
			float extents[3]; // extents or radius
			uint32_t type;

			uint32_t texture_index; // texture index for vector field
			float scale;
			uint32_t pad[2];
		};

		uint32_t emitting;
		float system_phase;
		float prev_system_phase;
		uint32_t cycle;

		float explosiveness;
		float randomness;
		float time;
		float delta;

		uint32_t frame;
		float amount_ratio;
		uint32_t pad1;
		uint32_t pad2;

		uint32_t random_seed;
		uint32_t attractor_count;
		uint32_t collider_count;
		float particle_size;

		float emission_transform[16];

		float emitter_velocity[3];
		float interp_to_end;

		Attractor attractors[MAX_ATTRACTORS];
		Collider colliders[MAX_COLLIDERS];
	};

	struct ParticleEmissionBuffer
	{
		struct Data
		{
			float xform[16];
			float velocity[3];
			uint32_t flags;
			float color[4];
			float custom[4];
		};

		int32_t particle_count;
		int32_t particle_max;
		uint32_t pad1;
		uint32_t pad2;
		Data data[1];
	};

	struct Particles
	{
		RSE::ParticlesMode mode = RSE::PARTICLES_MODE_3D;
		bool inactive = true;
		double inactive_time = 0.0;
		bool emitting = false;
		bool one_shot = false;
		int amount = 0;
		double lifetime = 1.0;
		double pre_process_time = 0.0;
		real_t request_process_time = 0.0;
		real_t request_process_time_residual = 0.0;
		real_t explosiveness = 0.0;
		real_t randomness = 0.0;
		bool restart_request = false;
		AABB custom_aabb = AABB(Vector3(-4, -4, -4), Vector3(8, 8, 8));
		bool use_local_coords = false;
		bool has_collision_cache = false;

		bool has_sdf_collision = false;
		Transform2D sdf_collision_transform;
		Rect2 sdf_collision_to_screen;
		RID sdf_collision_texture;

		RID process_material;
		uint32_t frame_counter = 0;

		RSE::ParticlesTransformAlign transform_align = RSE::PARTICLES_TRANSFORM_ALIGN_DISABLED;
		RSE::ParticlesTransformAlignCustomSrc transform_align_src =
			RSE::PARTICLES_ALIGN_CHANNEL_FILTER_X;
		RSE::ParticlesTransformAlignAxis transform_align_axis =
			RSE::PARTICLES_ALIGN_AXIS_Y;

		RSE::ParticlesDrawOrder draw_order = RSE::PARTICLES_DRAW_ORDER_INDEX;

		Vector<RID> draw_passes;
		Vector<Transform3D> trail_bind_poses;
		bool trail_bind_poses_dirty = false;
		RID trail_bind_pose_buffer;
		RID trail_bind_pose_uniform_set;

		RID particle_buffer;
		RID particle_instance_buffer;
		RID frame_params_buffer;

		uint32_t userdata_count = 0;

		RID particles_material_uniform_set;
		RID particles_copy_uniform_set;
		RID particles_transforms_buffer_uniform_set;
		RID collision_textures_uniform_set;

		RID collision_3d_textures[ParticlesFrameParams::MAX_3D_TEXTURES];
		uint32_t collision_3d_textures_used = 0;
		RID collision_heightmap_texture;

		RID particles_sort_buffer;
		RID particles_sort_uniform_set;

		bool dirty = false;
		SelfList<Particles> update_list;

		RID sub_emitter;

		double phase = 0.0;
		double prev_phase = 0.0;
		uint64_t prev_ticks = 0;
		uint32_t random_seed = 0;

		uint32_t cycle_number = 0;

		double speed_scale = 1.0;

		int fixed_fps = 30;
		bool interpolate = true;
		bool fractional_delta = false;
		double frame_remainder = 0;
		real_t collision_base_size = 0.01;

		uint32_t instance_motion_vectors_current_offset = 0;
		uint32_t instance_motion_vectors_previous_offset = 0;
		uint64_t instance_motion_vectors_last_change = -1;
		bool instance_motion_vectors_enabled = false;

		bool clear = true;

		bool force_sub_emit = false;

		Transform3D emission_transform;
		Vector3 emitter_velocity;
		float interp_to_end = 0.0;
		float amount_ratio = 1.0;

		Vector<uint8_t> emission_buffer_data;

		ParticleEmissionBuffer* emission_buffer = nullptr;
		RID emission_storage_buffer;

		RID unused_emission_storage_buffer;
		RID unused_trail_storage_buffer;

		HashSet<RID> collisions;

		Dependency dependency;

		double trail_lifetime = 0.3;
		bool trails_enabled = false;
		LocalVector<ParticlesFrameParams> frame_history;
		LocalVector<ParticlesFrameParams> trail_params;

		Particles() : update_list(this) { random_seed = Math::rand(); }
	};

	static void _particles_process(Particles* p_particles, double p_delta);
	static void _particles_allocate_emission_buffer(Particles* particles);
	static void _particles_ensure_unused_emission_buffer(Particles* particles);
	static void _particles_ensure_unused_trail_buffer(Particles* particles);
	static void _particles_free_data(Particles* particles);
	static void _particles_update_buffers(Particles* particles);

	struct ParticlesShaderPushConstant
	{
		float lifetime;
		uint32_t clear;
		uint32_t total_particles;
		uint32_t trail_size;

		uint32_t use_fractional_delta;
		uint32_t sub_emitter_mode;
		uint32_t can_emit;
		uint32_t trail_pass;
	};

	enum
	{
		PARTICLES_MAX_USERDATAS = 6,
		PARTICLES_COPY_MODE_FILL_INSTANCES = 0,
		PARTICLES_COPY_MODE_FILL_SORT_BUFFER,
		PARTICLES_COPY_MODE_FILL_INSTANCES_WITH_SORT_BUFFER,
		PARTICLES_COPY_MODE_MAX,
	};

	friend class MaterialStorage;
	static inline ShaderRD particles_shader{ParticlesShaderRD()};
	static inline ShaderCompiler particles_shader_compiler;
	static inline RID particles_shader_default_shader;
	static inline RID particles_shader_default_material;
	static inline RID particles_shader_default_shader_rd;
	static inline RID particles_shader_base_uniform_set;
	static inline ShaderRD particles_shader_copy_shader{ParticlesCopyShaderRD()};
	static inline RID particles_shader_copy_shader_version;
	static inline PipelineDeferredRD particles_shader_copy_pipelines[PARTICLES_MAX_USERDATAS + 1][PARTICLES_COPY_MODE_MAX];
	static inline LocalVector<float> particles_shader_pose_update_buffer;

	static inline SelfList<Particles>::List particle_update_list;

	static inline RID_Owner<Particles, true> particles_owner;

	/* Particle Shader */

	using ParticlesShaderData = MaterialStorage::ShaderData;

	static MaterialStorage::ShaderData* _create_particles_shader_func();

	using ParticleProcessMaterialData = MaterialStorage::TypedMaterialData<ParticlesShaderData>;

	static MaterialStorage::MaterialData* _create_particles_material_func(ParticlesShaderData* p_shader);

	/* Particles Collision */

	using ParticlesCollision = RendererParticlesCollisionT<RID>;
	using ParticlesCollisionInstance = RendererParticlesCollisionInstance;

	static inline RID_Owner<ParticlesCollision, true> particles_collision_owner;
	static inline RID_Owner<ParticlesCollisionInstance> particles_collision_instance_owner;

public:
	ParticlesStorage() = delete;
	~ParticlesStorage() = delete;
	ParticlesStorage(const ParticlesStorage&) = delete;
	ParticlesStorage& operator=(const ParticlesStorage&) = delete;

	static void initialize();
	static bool is_initialized() { return particles_shader_default_shader.is_valid(); }
	static void finalize();

	static bool free(RID p_rid);

	/* PARTICLES */

	static bool owns_particles(RID p_rid) { return particles_owner.owns(p_rid); }

	static RID particles_allocate();
	static void particles_initialize(RID p_rid);
	static void particles_free(RID p_rid);

	static void particles_set_mode(RID p_particles, RSE::ParticlesMode p_mode);
	static void particles_set_emitting(RID p_particles, bool p_emitting);
	static void particles_set_amount(RID p_particles, int p_amount);
	static void particles_set_amount_ratio(RID p_particles, float p_amount_ratio);
	static void particles_set_lifetime(RID p_particles, double p_lifetime);
	static void particles_set_one_shot(RID p_particles, bool p_one_shot);
	static void particles_set_pre_process_time(RID p_particles, double p_time);
	static void particles_request_process_time(
		RID p_particles, real_t p_request_process_time, real_t p_request_process_time_residual);
	static void particles_set_explosiveness_ratio(RID p_particles, real_t p_ratio);
	static void particles_set_randomness_ratio(RID p_particles, real_t p_ratio);
	static void particles_set_custom_aabb(RID p_particles, const AABB& p_aabb);
	static void particles_set_speed_scale(RID p_particles, double p_scale);
	static void particles_set_use_local_coordinates(RID p_particles, bool p_enable);
	static void particles_set_process_material(RID p_particles, RID p_material);
	static RID particles_get_process_material(RID p_particles);

	static void particles_set_fixed_fps(RID p_particles, int p_fps);
	static void particles_set_interpolate(RID p_particles, bool p_enable);
	static void particles_set_fractional_delta(RID p_particles, bool p_enable);
	static void particles_set_collision_base_size(RID p_particles, real_t p_size);

	static void particles_set_transform_align(
		RID p_particles, RSE::ParticlesTransformAlign p_transform_align);
	static void particles_set_transform_align_channel_filter(
		RID p_particles, RSE::ParticlesTransformAlignCustomSrc p_transform_align_channel_filter);
	static void particles_set_transform_align_axis(
		RID p_particles, RSE::ParticlesTransformAlignAxis p_rotation_axis);

	static void particles_set_seed(RID p_particles, uint32_t p_seed);

	static void particles_set_trails(RID p_particles, bool p_enable, double p_length);
	static void particles_set_trail_bind_poses(
		RID p_particles, const Vector<Transform3D>& p_bind_poses);

	static void particles_restart(RID p_particles);
	static void particles_emit(RID p_particles, const Transform3D& p_transform,
		const Vector3& p_velocity, const Color& p_color, const Color& p_custom,
		uint32_t p_emit_flags);

	static void particles_set_subemitter(RID p_particles, RID p_subemitter_particles);

	static void particles_set_draw_order(
		RID p_particles, RSE::ParticlesDrawOrder p_order);

	static void particles_set_draw_passes(RID p_particles, int p_count);
	static void particles_set_draw_pass_mesh(RID p_particles, int p_pass, RID p_mesh);

	static void particles_request_process(RID p_particles);
	static AABB particles_get_current_aabb(RID p_particles);
	static AABB particles_get_aabb(RID p_particles);

	static void particles_set_emission_transform(
		RID p_particles, const Transform3D& p_transform);
	static void particles_set_emitter_velocity(
		RID p_particles, const Vector3& p_velocity);
	static void particles_set_interp_to_end(RID p_particles, float p_interp_to_end);

	static bool particles_get_emitting(RID p_particles);
	static int particles_get_draw_passes(RID p_particles);
	static RID particles_get_draw_pass_mesh(RID p_particles, int p_pass);

	static void particles_set_view_axis(
		RID p_particles, const Vector3& p_axis, const Vector3& p_up_axis);

	static bool particles_is_inactive(RID p_particles);

	static _FORCE_INLINE_ RSE::ParticlesMode particles_get_mode(RID p_particles)
	{
		Particles* particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, RSE::PARTICLES_MODE_2D);
		return particles->mode;
	}

	static _FORCE_INLINE_ uint32_t particles_get_frame_counter(RID p_particles)
	{
		Particles* particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, false);
		return particles->frame_counter;
	}

	static _FORCE_INLINE_ uint32_t particles_get_amount(RID p_particles, uint32_t& r_trail_divisor)
	{
		Particles* particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, 0);

		if (particles->trails_enabled && particles->trail_bind_poses.size() > 1) {
			r_trail_divisor = particles->trail_bind_poses.size();
		}
		else {
			r_trail_divisor = 1;
		}

		return particles->amount * r_trail_divisor;
	}

	static _FORCE_INLINE_ bool particles_has_collision(RID p_particles)
	{
		Particles* particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, false);

		return particles->has_collision_cache;
	}

	static _FORCE_INLINE_ uint32_t particles_is_using_local_coords(RID p_particles)
	{
		Particles* particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, false);

		return particles->use_local_coords;
	}

	static _FORCE_INLINE_ RID particles_get_instance_buffer_uniform_set(
		RID p_particles, RID p_shader, uint32_t p_set)
	{
		Particles* particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, RID());
		if (particles->particles_transforms_buffer_uniform_set.is_null() ||
			!RD::uniform_set_is_valid(
				particles->particles_transforms_buffer_uniform_set)) {
			_particles_update_buffers(particles);
			Vector<RD::Uniform> uniforms;

			{
				RD::Uniform u;
				u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
				u.binding = 0;
				u.append_id(particles->particle_instance_buffer);
				uniforms.push_back(u);
			}

			particles->particles_transforms_buffer_uniform_set =
				RD::uniform_set_create(uniforms, p_shader, p_set);
		}

		return particles->particles_transforms_buffer_uniform_set;
	}

	static void particles_get_instance_buffer_motion_vectors_offsets(
		RID p_particles, uint32_t& r_current_offset, uint32_t& r_prev_offset);

	static void particles_add_collision(
		RID p_particles, RID p_particles_collision_instance);
	static void particles_remove_collision(
		RID p_particles, RID p_particles_collision_instance);
	static void particles_set_canvas_sdf_collision(RID p_particles, bool p_enable,
		const Transform2D& p_xform, const Rect2& p_to_screen, RID p_texture);

	static void update_particles();

	static void particles_update_dependency(RID p_particles, DependencyTracker* p_instance);
	static Dependency* particles_get_dependency(RID p_particles);

	/* Particles Collision */

	static bool owns_particles_collision(RID p_rid) { return particles_collision_owner.owns(p_rid); }

	static RID particles_collision_allocate();
	static void particles_collision_initialize(RID p_particles_collision);
	static void particles_collision_free(RID p_rid);

	static void particles_collision_set_collision_type(
		RID p_particles_collision, RSE::ParticlesCollisionType p_type);
	static void particles_collision_set_cull_mask(
		RID p_particles_collision, uint32_t p_cull_mask);
	static void particles_collision_set_sphere_radius(
		RID p_particles_collision, real_t p_radius);
	static void particles_collision_set_box_extents(
		RID p_particles_collision, const Vector3& p_extents);
	static void particles_collision_set_attractor_strength(
		RID p_particles_collision, real_t p_strength);
	static void particles_collision_set_attractor_directionality(
		RID p_particles_collision, real_t p_directionality);
	static void particles_collision_set_attractor_attenuation(
		RID p_particles_collision, real_t p_curve);
	static void particles_collision_set_field_texture(RID p_particles_collision,
		RID p_texture);
	static void particles_collision_height_field_update(
		RID p_particles_collision);
	static void particles_collision_set_height_field_resolution(
		RID p_particles_collision, RSE::ParticlesCollisionHeightfieldResolution p_resolution);
	static AABB particles_collision_get_aabb(RID p_particles_collision);
	static Vector3 particles_collision_get_extents(RID p_particles_collision);
	static bool particles_collision_is_heightfield(RID p_particles_collision);
	static RID particles_collision_get_heightfield_framebuffer(RID p_particles_collision);
	static uint32_t particles_collision_get_height_field_mask(
		RID p_particles_collision);
	static void particles_collision_set_height_field_mask(
		RID p_particles_collision, uint32_t p_heightfield_mask);
	static uint32_t particles_collision_get_cull_mask(RID p_particles_collision);

	static Dependency* particles_collision_get_dependency(RID p_particles);

	static bool owns_particles_collision_instance(RID p_rid)
	{
		return particles_collision_instance_owner.owns(p_rid);
	}

	static RID particles_collision_instance_create(RID p_collision);
	static void particles_collision_instance_free(RID p_rid);
	static void particles_collision_instance_set_transform(
		RID p_collision_instance, const Transform3D& p_transform);
	static void particles_collision_instance_set_active(
		RID p_collision_instance, bool p_active);
};

} // namespace RendererRD

#include "core/io/ip.hh"

namespace RendererRD
{

/* VISIBILITY NOTIFIER */

using VisibilityNotifier = RendererVisibilityNotifier;

class Utilities final
{
private:
    /* VISIBILITY NOTIFIER */

    static inline RID_Owner<VisibilityNotifier> visibility_notifier_owner;

    /* MISC */

    // keep cached since it can be called from any thread
    static inline uint64_t texture_mem_cache = 0;
    static inline uint64_t buffer_mem_cache = 0;
    static inline uint64_t total_mem_cache = 0;

public:
    Utilities() = delete;
    Utilities(const Utilities&) = delete;
    Utilities& operator=(const Utilities&) = delete;
    ~Utilities() = delete;

    /* INSTANCES */

    static RSE::InstanceType get_base_type(RID p_rid);
    static bool free(RID p_rid);

    /* DEPENDENCIES */

    static void base_update_dependency(RID p_base, DependencyTracker* p_instance);

    /* VISIBILITY NOTIFIER */

    _FORCE_INLINE_ static VisibilityNotifier* get_visibility_notifier(RID p_rid)
    {
        return visibility_notifier_owner.get_or_null(p_rid);
    }

    _FORCE_INLINE_ static bool owns_visibility_notifier(RID p_rid)
    {
        return visibility_notifier_owner.owns(p_rid);
    }

    static RID visibility_notifier_allocate();
    static void visibility_notifier_initialize(RID p_notifier);
    static void visibility_notifier_free(RID p_notifier);

    static void visibility_notifier_set_aabb(RID p_notifier, const AABB& p_aabb);

    static AABB visibility_notifier_get_aabb(RID p_notifier);
    static void visibility_notifier_call(RID p_notifier, bool p_enter, bool p_deferred);

    /* TIMING */

    static void capture_timestamps_begin();
    static void capture_timestamp(const String& p_name);
    static uint32_t get_captured_timestamps_count();
    static uint64_t get_captured_timestamps_frame();
    static uint64_t get_captured_timestamp_gpu_time(uint32_t p_index);
    static uint64_t get_captured_timestamp_cpu_time(uint32_t p_index);
    static String get_captured_timestamp_name(uint32_t p_index);

    /* MISC */

    static void update_dirty_resources();

    _FORCE_INLINE_ static void set_debug_generate_wireframes(bool p_generate) {}

    static bool has_os_feature(const String& p_feature);

    static void update_memory_info();

    static uint64_t get_rendering_info(RSE::RenderingInfo p_info);

    static String get_video_adapter_name();
    static String get_video_adapter_vendor();
    static RenderingDeviceEnums::DeviceType get_video_adapter_type();
    static String get_video_adapter_api_version();

    static Size2i get_maximum_viewport_size();
    static uint32_t get_maximum_shader_varyings();
    static uint64_t get_maximum_uniform_buffer_size();
};

} // namespace RendererRD

namespace RendererCompositorRD
{
	enum BlitMode
	{
		BLIT_MODE_NORMAL,
		BLIT_MODE_USE_LAYER,
		BLIT_MODE_LENS,
		BLIT_MODE_NORMAL_ALPHA,
		BLIT_MODE_MAX
	};

	struct BlitPushConstant
	{
		float src_rect[4];
		float dst_rect[4];

		float rotation_sin;
		float rotation_cos;
		float eye_center[2];

		float k1;
		float k2;
		float upscale;
		float aspect_ratio;

		uint32_t layer;
		uint32_t source_is_srgb;
		uint32_t use_debanding;
		uint32_t target_color_space;

		float reference_multiplier;
		float output_max_value;
		uint32_t pad[2];
	};

	using BlitPipelines = FixedArray<RID, BLIT_MODE_MAX>;

	struct Blit
	{
		BlitPushConstant push_constant;
		ShaderRD shader{BlitShaderRD()};
		RID shader_version;
		HashMap<RenderingDevice::FramebufferFormatID, BlitPipelines> pipelines_by_format;
		RID index_buffer;
		RID array;
		RID sampler;
	};
	inline RendererCanvasRenderRD* canvas = nullptr;
	inline RendererSceneRenderRD* scene = nullptr;

	inline RendererRD::Fog* fog = nullptr;
	inline RendererRD::LightStorage* light_storage = nullptr;
	inline RendererRD::MaterialStorage* material_storage = nullptr;
	inline RendererRD::MeshStorage* mesh_storage = nullptr;
	inline RendererRD::ParticlesStorage* particles_storage = nullptr;
	inline RendererRD::TextureStorage* texture_storage = nullptr;

	inline Blit* blit = nullptr;

	inline HashMap<RID, RID> render_target_descriptors;

	inline double time = 0.0;
	inline double delta = 0.0;
	inline uint64_t frame = 0;

	BlitPipelines _get_blit_pipelines_for_format(
		RenderingDevice::FramebufferFormatID format);
	float _compute_reference_multiplier(RDC::ColorSpace p_color_space,
		const float p_reference_luminance, const float p_linear_luminance_scale);
	void bind_canvas_render();

	void bind_mesh_storage();

	// Inside class RendererCompositorRD public section:
    inline void bind_canvas() { RendererCanvasRender::bind<RendererCanvasRenderRD>(); }

	inline void bind_texture_storage()
	{
		RendererTextureStorage::bind<RendererRD::TextureStorage>();
	}

	inline void bind_material_storage()
	{
		RendererMaterialStorage::bind<RendererRD::MaterialStorage>();
	}

	inline void bind_light_storage() { RendererLightStorage::bind<RendererRD::LightStorage>(); }

	inline void bind_particles_storage()
	{
		RendererParticlesStorage::bind<RendererRD::ParticlesStorage>();
	}

	void bind_utilities();

	inline void bind_gi() { RendererGI::bind<RendererRD::GI>(); }

	inline void bind_fog() { RendererFog::bind<RendererRD::Fog>(); }

	_ALWAYS_INLINE_ RendererCanvasRender* get_canvas() { return canvas; }

	_ALWAYS_INLINE_ RendererSceneRenderRD* get_scene() { return scene; }

	void set_boot_image_with_stretch(const Ref<Image>& p_image, const Color& p_color,
		RSE::SplashStretchMode p_stretch_mode, bool p_use_filter);

	void initialize();
	void begin_frame(double frame_step);
	void blit_render_targets_to_screen(DisplayServerEnums::WindowID p_screen,
		const RenderingServerTypes::BlitToScreen* p_render_targets, int p_amount);

	_ALWAYS_INLINE_ bool is_opengl() { return false; }

	_ALWAYS_INLINE_ void gl_end_frame(bool p_swap_buffers) {}

	void end_frame(bool p_present);
	void finalize();

	_ALWAYS_INLINE_ uint64_t get_frame_number() { return frame; }

	_ALWAYS_INLINE_ double get_frame_delta_time() { return delta; }

	_ALWAYS_INLINE_ double get_total_time() { return time; }

	_ALWAYS_INLINE_ bool can_create_resources_async() { return true; }

	inline bool is_xr_enabled() { return RendererCompositor::is_xr_enabled(); }

	_ALWAYS_INLINE_ Error is_viable() { return OK; }

	inline Error _create_current()
	{
		RendererCompositorRD::initialize();
		return OK;
	}

	inline void make_current()
	{
		RendererCompositor::low_end = false;
		bind_utilities();
		bind_texture_storage();
		bind_material_storage();
		bind_mesh_storage();
		bind_light_storage();
		bind_particles_storage();
		bind_gi();
		bind_fog();
		bind_canvas();
		RendererCompositor::set_boot_image_with_stretch = &set_boot_image_with_stretch;
		RendererCompositor::initialize = &initialize;
		RendererCompositor::begin_frame = &begin_frame;
		RendererCompositor::blit_render_targets_to_screen = &blit_render_targets_to_screen;
		RendererCompositor::is_opengl = &is_opengl;
		RendererCompositor::gl_end_frame = &gl_end_frame;
		RendererCompositor::end_frame = &end_frame;
		RendererCompositor::finalize = &finalize;
		RendererCompositor::get_frame_number = &get_frame_number;
		RendererCompositor::get_frame_delta_time = &get_frame_delta_time;
		RendererCompositor::get_total_time = &get_total_time;
		RendererCompositor::can_create_resources_async = &can_create_resources_async;
	}
} // namespace RendererCompositorRD

namespace RCRD = RendererCompositorRD;

#if defined(MODULE_OPENXR_ENABLED)
#include <openxr/openxr.h>
#include <openxr/openxr_reflection.h>
#include <openxr/openxr.h>
#include "core/io/ip.hh"

class OpenXRActionSet;
class OpenXRActionMap;
class OpenXRInteractionProfile;
class OpenXRIPBinding;

///////////////////////////////////////////////////////////////////////////
// OpenXRAction

class OpenXRAction final : public Resource
{
public:
	enum ActionType
	{
		OPENXR_ACTION_BOOL,
		OPENXR_ACTION_FLOAT,
		OPENXR_ACTION_VECTOR2,
		OPENXR_ACTION_POSE,
		OPENXR_ACTION_HAPTIC,
		OPENXR_ACTION_MAX
	};

private:
	String localized_name;
	ActionType action_type = OPENXR_ACTION_FLOAT;

	PackedStringArray toplevel_paths;

	friend class OpenXRActionSet;
	OpenXRActionSet* action_set = nullptr;

public:
	static Ref<OpenXRAction> new_action(const char* p_name, const char* p_localized_name,
		const ActionType p_action_type, const char* p_toplevel_paths);

	OpenXRActionSet* get_action_set() const { return action_set; }

	String get_name_with_set() const;

	void set_localized_name(const String& p_localized_name);
	String get_localized_name() const;

	void set_action_type(const ActionType p_action_type);
	ActionType get_action_type() const;

	void set_toplevel_paths(const PackedStringArray p_toplevel_paths);
	PackedStringArray get_toplevel_paths() const;

	void add_toplevel_path(const String& p_toplevel_path);
	void rem_toplevel_path(const String& p_toplevel_path);

	void parse_toplevel_paths(const String& p_toplevel_paths);
};

///////////////////////////////////////////////////////////////////////////
// OpenXRActionSet

class OpenXRActionSet final : public Resource
{
private:
	String localized_name;
	int priority = 0;

	void clear_actions();

public:
	static Ref<OpenXRActionSet> new_action_set(
		const char* p_name, const char* p_localized_name, const int p_priority = 0);

	void set_localized_name(const String& p_localized_name);
	String get_localized_name() const;

	void set_priority(const int p_priority);
	int get_priority() const;

	int get_action_count() const;

	Ref<OpenXRAction> get_action(const String& p_name) const;
	void add_action(const Ref<OpenXRAction>& p_action);
	void remove_action(const Ref<OpenXRAction>& p_action);

	Ref<OpenXRAction> add_new_action(const char* p_name, const char* p_localized_name,
		const OpenXRAction::ActionType p_action_type, const char* p_toplevel_paths);

	~OpenXRActionSet();
};

///////////////////////////////////////////////////////////////////////////
// OpenXRHapticBase

class OpenXRHapticBase final : public Resource
{
private:
	XrHapticVibration haptic_vibration;

public:
	void set_duration(int64_t p_duration);
	int64_t get_duration() const;

	void set_frequency(float p_frequency);
	float get_frequency() const;

	void set_amplitude(float p_amplitude);
	float get_amplitude() const;

	const XrHapticBaseHeader* get_xr_structure();

	OpenXRHapticBase();
};

using OpenXRHapticVibration = OpenXRHapticBase;

///////////////////////////////////////////////////////////////////////////
// OpenXRBindingModifier

class OpenXRBindingModifier final : public Resource
{
public:
	enum ModifierType
	{
		MODIFIER_NONE,
		MODIFIER_DPAD,
		MODIFIER_ANALOG_THRESHOLD,
	};

private:
	friend class OpenXRInteractionProfile;
	friend class OpenXRIPBinding;

	ModifierType modifier_type = MODIFIER_NONE;
	OpenXRInteractionProfile* interaction_profile = nullptr;
	OpenXRIPBinding* ip_binding = nullptr;

	PackedByteArray dpad_bindings_data;
	XrInteractionProfileDpadBindingEXT* dpad_bindings = nullptr;
	String input_path;
	Ref<OpenXRActionSet> action_set;
	XrInteractionProfileAnalogThresholdVALVE analog_threshold = {
		XR_TYPE_INTERACTION_PROFILE_ANALOG_THRESHOLD_VALVE, nullptr, XR_NULL_HANDLE, XR_NULL_PATH, 0.6f, 0.4f, nullptr, nullptr
	};
	Ref<OpenXRHapticBase> on_haptic;
	Ref<OpenXRHapticBase> off_haptic;

public:
	explicit OpenXRBindingModifier(ModifierType p_type = MODIFIER_NONE);
	~OpenXRBindingModifier();

	ModifierType get_modifier_type() const { return modifier_type; }
	OpenXRInteractionProfile* get_interaction_profile() const { return interaction_profile; }
	OpenXRIPBinding* get_ip_binding() const { return ip_binding; }

	void set_action_set(const Ref<OpenXRActionSet>& p_action_set);
	Ref<OpenXRActionSet> get_action_set() const { return action_set; }
	void set_input_path(const String& p_input_path);
	String get_input_path() const { return input_path; }
	void set_threshold(float p_threshold);
	float get_threshold() const;
	void set_threshold_released(float p_threshold);
	float get_threshold_released() const;
	void set_center_region(float p_center_region);
	float get_center_region() const;
	void set_wedge_angle(float p_wedge_angle);
	float get_wedge_angle() const;
	void set_wedge_angle_deg(float p_wedge_angle);
	float get_wedge_angle_deg() const;
	void set_is_sticky(bool p_sticky);
	bool get_is_sticky() const;
	void set_on_threshold(float p_threshold);
	float get_on_threshold() const { return analog_threshold.onThreshold; }
	void set_off_threshold(float p_threshold);
	float get_off_threshold() const { return analog_threshold.offThreshold; }
	void set_on_haptic(const Ref<OpenXRHapticBase>& p_haptic);
	Ref<OpenXRHapticBase> get_on_haptic() const { return on_haptic; }
	void set_off_haptic(const Ref<OpenXRHapticBase>& p_haptic);
	Ref<OpenXRHapticBase> get_off_haptic() const { return off_haptic; }

	String get_description() const;
	PackedByteArray get_ip_modification();
};

using OpenXRIPBindingModifier = OpenXRBindingModifier;
using OpenXRActionBindingModifier = OpenXRBindingModifier;

///////////////////////////////////////////////////////////////////////////
// OpenXRIPBinding & OpenXRInteractionProfile

class OpenXRIPBinding final : public Resource
{
private:
	Ref<OpenXRAction> action;
	String binding_path;
	Vector<Ref<OpenXRBindingModifier>> binding_modifiers;

	friend class OpenXRActionMap;
	OpenXRActionMap* action_map = nullptr;

public:
	static Ref<OpenXRIPBinding> new_binding(
		const Ref<OpenXRAction>& p_action, const String& p_binding_path);

	OpenXRActionMap* get_action_map() { return action_map; }

	void set_action(const Ref<OpenXRAction>& p_action);
	Ref<OpenXRAction> get_action() const;

	void set_binding_path(const String& p_path);
	String get_binding_path() const;

	int get_binding_modifier_count() const;
	Ref<OpenXRBindingModifier> get_binding_modifier(int p_index) const;
	void clear_binding_modifiers();

	void add_binding_modifier(const Ref<OpenXRBindingModifier>& p_binding_modifier);
	void remove_binding_modifier(const Ref<OpenXRBindingModifier>& p_binding_modifier);

#ifndef DISABLE_DEPRECATED
	void set_paths(const PackedStringArray& p_paths);
	PackedStringArray get_paths() const;
	int get_path_count() const;
	bool has_path(const String& p_path) const;
	void add_path(const String& p_path);
	void remove_path(const String& p_path);
#endif // DISABLE_DEPRECATED

	~OpenXRIPBinding();
};

class OpenXRInteractionProfile final : public Resource
{
private:
	String interaction_profile_path;
	Vector<Ref<OpenXRBindingModifier>> binding_modifiers;

	friend class OpenXRActionMap;
	OpenXRActionMap* action_map = nullptr;

public:
	static Ref<OpenXRInteractionProfile> new_profile(const char* p_input_profile_path);

	OpenXRActionMap* get_action_map() { return action_map; }

	void set_interaction_profile_path(const String& p_input_profile_path);
	String get_interaction_profile_path() const;

	int get_binding_count() const;
	Ref<OpenXRIPBinding> get_binding(int p_index) const;

	Ref<OpenXRIPBinding> find_binding(
		const Ref<OpenXRAction>& p_action, const String& p_binding_path) const;
	Vector<Ref<OpenXRIPBinding>> get_bindings_for_action(const Ref<OpenXRAction>& p_action) const;
	void add_binding(const Ref<OpenXRIPBinding>& p_binding);
	void remove_binding(const Ref<OpenXRIPBinding>& p_binding);

	void add_new_binding(const Ref<OpenXRAction>& p_action, const String& p_paths);
	void remove_binding_for_action(const Ref<OpenXRAction>& p_action);
	bool has_binding_for_action(const Ref<OpenXRAction>& p_action);

	int get_binding_modifier_count() const;
	Ref<OpenXRBindingModifier> get_binding_modifier(int p_index) const;
	void clear_binding_modifiers();

	void add_binding_modifier(const Ref<OpenXRBindingModifier>& p_binding_modifier);
	void remove_binding_modifier(const Ref<OpenXRBindingModifier>& p_binding_modifier);

	~OpenXRInteractionProfile() = default;
};

///////////////////////////////////////////////////////////////////////////
// OpenXRInteractionProfileMetadata

#define XR_PATH_UNSUPPORTED_NAME "unsupported"

namespace OpenXRInteractionProfileMetadata
{

	using TopLevelPath = FixedArray<String, 3>;

	using IOPath = Pair<FixedArray<String, 4>, OpenXRAction::ActionType>;

	struct InteractionProfile
	{
		String display_name;
		String openxr_path;
		String openxr_extension_names;
		Vector<IOPath> io_paths;

		bool has_io_path(const String& p_io_path) const;
		const IOPath* get_io_path(const String& p_io_path) const;
	};

	void _register_core_metadata();

	void register_profile_rename(const String& p_old_name, const String& p_new_name);
	String check_profile_name(const String& p_name);

	void register_path_rename(const String& p_old_name, const String& p_new_name);
	String check_path_name(const String& p_name);

	void register_top_level_path(const String& p_display_name, const String& p_openxr_path,
		const String& p_openxr_extension_names);
	bool has_top_level_path(const String& p_openxr_path);
	String get_top_level_name(const String& p_openxr_path);
	String get_top_level_extensions(const String& p_openxr_path);

	void register_interaction_profile(const String& p_display_name,
		const String& p_openxr_path, const String& p_openxr_extension_names);
	bool has_interaction_profile(const String& p_openxr_path);
	String get_interaction_profile_extensions(const String& p_openxr_path);
	const InteractionProfile* get_profile(const String& p_openxr_path);
	PackedStringArray get_interaction_profile_paths();

	void register_io_path(const String& p_interaction_profile, const String& p_display_name,
		const String& p_toplevel_path, const String& p_openxr_path,
		const String& p_openxr_extension_names, OpenXRAction::ActionType p_action_type);
	const IOPath* get_io_path(const String& p_interaction_profile, const String& p_io_path);

	using Data = FlatTuple<HashMap<String, String>, HashMap<String, String>, Vector<TopLevelPath>, Vector<InteractionProfile>>;

	inline Data* data = nullptr;

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }

} // namespace OpenXRInteractionProfileMetadata

///////////////////////////////////////////////////////////////////////////
// OpenXRActionMap

class OpenXRActionMap final : public Resource
{
public:
	int get_action_set_count() const;
	Ref<OpenXRActionSet> find_action_set(const String& p_name) const;
	Ref<OpenXRActionSet> get_action_set(int p_idx) const;
	void add_action_set(const Ref<OpenXRActionSet>& p_action_set);
	void remove_action_set(const Ref<OpenXRActionSet>& p_action_set);

	void clear_interaction_profiles();

	int get_interaction_profile_count() const;
	Ref<OpenXRInteractionProfile> find_interaction_profile(const String& p_path) const;
	Ref<OpenXRInteractionProfile> get_interaction_profile(int p_idx) const;
	void add_interaction_profile(const Ref<OpenXRInteractionProfile>& p_interaction_profile);
	void remove_interaction_profile(const Ref<OpenXRInteractionProfile>& p_interaction_profile);

	void create_default_action_sets();
	void create_editor_action_sets();

	Ref<OpenXRAction> get_action(const String& p_path) const;
	void remove_action(const String& p_path, bool p_remove_interaction_profiles = false);
	PackedStringArray get_top_level_paths(const Ref<OpenXRAction>& p_action);

	~OpenXRActionMap() = default;
};

#include "core/typedefs.hh"
#include "core/io/ip.hh"
#include "core/math/vector2.hh"
#include "core/os/os.hh"
#include "core/string/ustring.hh"
#include "core/math/vector2.hh"
#include "core/io/ip.hh"
#include "core/string/ustring.hh"
#include "core/io/ip.hh"

///////////////////////////////////////////////////////////////////////////
// OpenXR Function Pointer & Enum Macros

#define UNPACK(...) __VA_ARGS__

#define INIT_XR_FUNC_V(openxr_api, name) \
	if constexpr (true) { \
		XrResult get_instance_proc_addr_result; \
		get_instance_proc_addr_result = OpenXRAPI::get_instance_proc_addr(#name, (PFN_xrVoidFunction *)&name##_ptr); \
		ERR_FAIL_COND_V(XR_FAILED(get_instance_proc_addr_result), false); \
	} else \
		((void)0)

#define EXT_INIT_XR_FUNC_V(name) INIT_XR_FUNC_V(nullptr, name)
#define OPENXR_API_INIT_XR_FUNC_V(name) INIT_XR_FUNC_V(nullptr, name)

#define INIT_XR_FUNC(openxr_api, name) \
	if constexpr (true) { \
		XrResult get_instance_proc_addr_result; \
		get_instance_proc_addr_result = OpenXRAPI::get_instance_proc_addr(#name, (PFN_xrVoidFunction *)&name##_ptr); \
		ERR_FAIL_COND(XR_FAILED(get_instance_proc_addr_result)); \
	} else \
		((void)0)

#define EXT_INIT_XR_FUNC(name) INIT_XR_FUNC(nullptr, name)
#define OPENXR_API_INIT_XR_FUNC(name) INIT_XR_FUNC(nullptr, name)

#define TRY_INIT_XR_FUNC(openxr_api, name) \
	OpenXRAPI::try_get_instance_proc_addr(#name, (PFN_xrVoidFunction *)&name##_ptr)

#define EXT_TRY_INIT_XR_FUNC(name) TRY_INIT_XR_FUNC(nullptr, name)
#define OPENXR_TRY_API_INIT_XR_FUNC(name) TRY_INIT_XR_FUNC(nullptr, name)
#define GDEXTENSION_INIT_XR_FUNC(name) \
	if constexpr (true) { \
		name##_ptr = reinterpret_cast<PFN_##name>(get_openxr_api()->get_instance_proc_addr(#name)); \
		ERR_FAIL_NULL(name##_ptr); \
	} else \
		((void)0)

#define GDEXTENSION_INIT_XR_FUNC_V(name) \
	if constexpr (true) { \
		name##_ptr = reinterpret_cast<PFN_##name>(get_openxr_api()->get_instance_proc_addr(#name)); \
		ERR_FAIL_NULL_V(name##_ptr, false); \
	} else \
		((void)0)

#define EXT_PROTO_XRRESULT_FUNC1(func_name, arg1_type, arg1) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1); \
	}

#define EXT_PROTO_XRRESULT_FUNC2(func_name, arg1_type, arg1, arg2_type, arg2) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1, UNPACK arg2_type p_##arg2) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1, p_##arg2); \
	}

#define EXT_PROTO_XRRESULT_FUNC3(func_name, arg1_type, arg1, arg2_type, arg2, arg3_type, arg3) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1, UNPACK arg2_type p_##arg2, UNPACK arg3_type p_##arg3) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1, p_##arg2, p_##arg3); \
	}

#define EXT_PROTO_XRRESULT_FUNC4(func_name, arg1_type, arg1, arg2_type, arg2, arg3_type, arg3, arg4_type, arg4) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1, UNPACK arg2_type p_##arg2, UNPACK arg3_type p_##arg3, UNPACK arg4_type p_##arg4) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1, p_##arg2, p_##arg3, p_##arg4); \
	}

#define EXT_PROTO_XRRESULT_FUNC5(func_name, arg1_type, arg1, arg2_type, arg2, arg3_type, arg3, arg4_type, arg4, arg5_type, arg5) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1, UNPACK arg2_type p_##arg2, UNPACK arg3_type p_##arg3, UNPACK arg4_type p_##arg4, UNPACK arg5_type p_##arg5) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1, p_##arg2, p_##arg3, p_##arg4, p_##arg5); \
	}

#define EXT_PROTO_XRRESULT_FUNC6(func_name, arg1_type, arg1, arg2_type, arg2, arg3_type, arg3, arg4_type, arg4, arg5_type, arg5, arg6_type, arg6) \
	static inline PFN_##func_name func_name##_ptr = nullptr; \
	static XRAPI_ATTR XrResult XRAPI_CALL func_name(UNPACK arg1_type p_##arg1, UNPACK arg2_type p_##arg2, UNPACK arg3_type p_##arg3, UNPACK arg4_type p_##arg4, UNPACK arg5_type p_##arg5, UNPACK arg6_type p_##arg6) { \
		if (!func_name##_ptr) { \
			return XR_ERROR_HANDLE_INVALID; \
		} \
		return (*func_name##_ptr)(p_##arg1, p_##arg2, p_##arg3, p_##arg4, p_##arg5, p_##arg6); \
	}

#define XR_ENUM_CASE_STR(name, val) \
	case name: \
		return #name;
#define XR_ENUM_SWITCH(enumType, var) \
	switch (var) { \
		XR_LIST_ENUM_##enumType(XR_ENUM_CASE_STR) default : return "Unknown " #enumType ": " + String::num_int64(int64_t(var)); \
	}

///////////////////////////////////////////////////////////////////////////
// XrUuidEXT HashMap Helpers



///////////////////////////////////////////////////////////////////////////
// OpenXRUtil

namespace OpenXRUtil
{
String get_result_string(XrResult p_result);
String get_view_configuration_name(XrViewConfigurationType p_view_configuration);
String get_reference_space_name(XrReferenceSpaceType p_reference_space);
String get_structure_type_name(XrStructureType p_structure_type);
String get_session_state_name(XrSessionState p_session_state);
String get_action_type_name(XrActionType p_action_type);
String get_environment_blend_mode_name(XrEnvironmentBlendMode p_blend_mode);
String make_xr_version_string(XrVersion p_version);
String get_handle_as_hex_string(void* p_handle);
String string_from_xruuid(const XrUuid& xr_uuid);
XrUuid xruuid_from_string(const String& p_uuid);

void XrMatrix4x4f_CreateProjection(float* result, const float tanAngleLeft,
	const float tanAngleRight, const float tanAngleUp, const float tanAngleDown,
	const float nearZ, const float farZ);
void XrMatrix4x4f_CreateProjectionFov(
	float* result, const XrFovf fov, const float nearZ, const float farZ);
} // namespace OpenXRUtil

///////////////////////////////////////////////////////////////////////////
// OpenXRAPI

#define XR_OPENXR_1_1_NAME "OPENXR_1_1"
#define XR_API_VERSION_1_1_0 XR_MAKE_VERSION(1, 1, 0)

class XRInterface;

using OpenXRSwapchainGraphicsData = Pair<bool, Pair<Vector<RID>, Vector<RID>>>;

class OpenXRAPI final
{
public:
	class OpenXRSwapChainInfo final
	{
	private:
		XrSwapchain swapchain = XR_NULL_HANDLE;
		void* swapchain_graphics_data = nullptr;
		uint32_t image_index = 0;
		bool image_acquired = false;
		bool skip_acquire_swapchain = false;

		static Vector<OpenXRSwapChainInfo> free_queue;

	public:
		_FORCE_INLINE_ XrSwapchain get_swapchain() const { return swapchain; }

		_FORCE_INLINE_ bool is_image_acquired() const { return image_acquired; }

		bool create(XrSwapchainCreateFlags p_create_flags, XrSwapchainUsageFlags p_usage_flags,
			int64_t p_swapchain_format, uint32_t p_width, uint32_t p_height,
			uint32_t p_sample_count, uint32_t p_array_size, bool p_next_extensions = false);
		void queue_free();
		static void free_queued();
		void free();

		bool acquire(bool& p_should_render);
		bool release();
		RID get_image();
		RID get_density_map();
	};

private:
	enum OpenXRSwapChainTypes
	{
		OPENXR_SWAPCHAIN_COLOR,
		OPENXR_SWAPCHAIN_DEPTH,
		OPENXR_SWAPCHAIN_MAX
	};

	// When LOCAL_FLOOR isn't supported, we use an approach based on the example code in the
	// OpenXR spec in order to emulate it.
	// See: https://registry.khronos.org/OpenXR/specs/1.0/html/xrspec.html#XR_EXT_local_floor


	static bool load_layer_properties();
	static bool load_supported_extensions();
	static bool is_extension_supported(const String& p_extension);
	static bool is_any_extension_enabled(const String& p_extensions);


	static XrResult attempt_create_instance(XrVersion p_version);

	static bool openxr_loader_init();
	static bool resolve_instance_openxr_symbols();

	// function pointers
	EXT_PROTO_XRRESULT_FUNC3(xrAcquireSwapchainImage, (XrSwapchain), swapchain,
		(const XrSwapchainImageAcquireInfo*), acquireInfo, (uint32_t*), index)
	EXT_PROTO_XRRESULT_FUNC3(xrApplyHapticFeedback, (XrSession), session,
		(const XrHapticActionInfo*), hapticActionInfo, (const XrHapticBaseHeader*), hapticFeedback)
	EXT_PROTO_XRRESULT_FUNC2(xrAttachSessionActionSets, (XrSession), session,
		(const XrSessionActionSetsAttachInfo*), attachInfo)
	EXT_PROTO_XRRESULT_FUNC2(
		xrBeginFrame, (XrSession), session, (const XrFrameBeginInfo*), frameBeginInfo)
	EXT_PROTO_XRRESULT_FUNC2(
		xrBeginSession, (XrSession), session, (const XrSessionBeginInfo*), beginInfo)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateAction, (XrActionSet), actionSet, (const XrActionCreateInfo*),
		createInfo, (XrAction*), action)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateActionSet, (XrInstance), instance,
		(const XrActionSetCreateInfo*), createInfo, (XrActionSet*), actionSet)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateActionSpace, (XrSession), session,
		(const XrActionSpaceCreateInfo*), createInfo, (XrSpace*), space)
	EXT_PROTO_XRRESULT_FUNC2(
		xrCreateInstance, (const XrInstanceCreateInfo*), createInfo, (XrInstance*), instance)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateReferenceSpace, (XrSession), session,
		(const XrReferenceSpaceCreateInfo*), createInfo, (XrSpace*), space)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateSession, (XrInstance), instance, (const XrSessionCreateInfo*),
		createInfo, (XrSession*), session)
	EXT_PROTO_XRRESULT_FUNC3(xrCreateSwapchain, (XrSession), session,
		(const XrSwapchainCreateInfo*), createInfo, (XrSwapchain*), swapchain)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroyAction, (XrAction), action)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroyActionSet, (XrActionSet), actionSet)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroyInstance, (XrInstance), instance)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroySession, (XrSession), session)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroySpace, (XrSpace), space)
	EXT_PROTO_XRRESULT_FUNC1(xrDestroySwapchain, (XrSwapchain), swapchain)
	EXT_PROTO_XRRESULT_FUNC2(
		xrEndFrame, (XrSession), session, (const XrFrameEndInfo*), frameEndInfo)
	EXT_PROTO_XRRESULT_FUNC1(xrEndSession, (XrSession), session)
	EXT_PROTO_XRRESULT_FUNC3(xrEnumerateApiLayerProperties, (uint32_t), propertyCapacityInput,
		(uint32_t*), propertyCountOutput, (XrApiLayerProperties*), properties)
	EXT_PROTO_XRRESULT_FUNC6(xrEnumerateEnvironmentBlendModes, (XrInstance), instance, (XrSystemId),
		systemId, (XrViewConfigurationType), viewConfigurationType, (uint32_t),
		environmentBlendModeCapacityInput, (uint32_t*), environmentBlendModeCountOutput,
		(XrEnvironmentBlendMode*), environmentBlendModes)
	EXT_PROTO_XRRESULT_FUNC4(xrEnumerateInstanceExtensionProperties, (const char*), layerName,
		(uint32_t), propertyCapacityInput, (uint32_t*), propertyCountOutput,
		(XrExtensionProperties*), properties)
	EXT_PROTO_XRRESULT_FUNC4(xrEnumerateReferenceSpaces, (XrSession), session, (uint32_t),
		spaceCapacityInput, (uint32_t*), spaceCountOutput, (XrReferenceSpaceType*), spaces)
	EXT_PROTO_XRRESULT_FUNC4(xrEnumerateSwapchainFormats, (XrSession), session, (uint32_t),
		formatCapacityInput, (uint32_t*), formatCountOutput, (int64_t*), formats)
	EXT_PROTO_XRRESULT_FUNC5(xrEnumerateViewConfigurations, (XrInstance), instance, (XrSystemId),
		systemId, (uint32_t), viewConfigurationTypeCapacityInput, (uint32_t*),
		viewConfigurationTypeCountOutput, (XrViewConfigurationType*), viewConfigurationTypes)
	EXT_PROTO_XRRESULT_FUNC6(xrEnumerateViewConfigurationViews, (XrInstance), instance,
		(XrSystemId), systemId, (XrViewConfigurationType), viewConfigurationType, (uint32_t),
		viewCapacityInput, (uint32_t*), viewCountOutput, (XrViewConfigurationView*), views)
	EXT_PROTO_XRRESULT_FUNC3(xrGetActionStateBoolean, (XrSession), session,
		(const XrActionStateGetInfo*), getInfo, (XrActionStateBoolean*), state)
	EXT_PROTO_XRRESULT_FUNC3(xrGetActionStateFloat, (XrSession), session,
		(const XrActionStateGetInfo*), getInfo, (XrActionStateFloat*), state)
	EXT_PROTO_XRRESULT_FUNC3(xrGetActionStateVector2f, (XrSession), session,
		(const XrActionStateGetInfo*), getInfo, (XrActionStateVector2f*), state)
	EXT_PROTO_XRRESULT_FUNC3(xrGetCurrentInteractionProfile, (XrSession), session, (XrPath),
		topLevelUserPath, (XrInteractionProfileState*), interactionProfile)
	EXT_PROTO_XRRESULT_FUNC2(xrGetInstanceProperties, (XrInstance), instance,
		(XrInstanceProperties*), instanceProperties)
	EXT_PROTO_XRRESULT_FUNC3(xrGetReferenceSpaceBoundsRect, (XrSession), session,
		(XrReferenceSpaceType), referenceSpaceType, (XrExtent2Df*), bounds)
	EXT_PROTO_XRRESULT_FUNC3(xrGetSystem, (XrInstance), instance, (const XrSystemGetInfo*), getInfo,
		(XrSystemId*), systemId)
	EXT_PROTO_XRRESULT_FUNC3(xrGetSystemProperties, (XrInstance), instance, (XrSystemId), systemId,
		(XrSystemProperties*), properties)
	EXT_PROTO_XRRESULT_FUNC4(xrLocateSpace, (XrSpace), space, (XrSpace), baseSpace, (XrTime), time,
		(XrSpaceLocation*), location)
	EXT_PROTO_XRRESULT_FUNC6(xrLocateViews, (XrSession), session, (const XrViewLocateInfo*),
		viewLocateInfo, (XrViewState*), viewState, (uint32_t), viewCapacityInput, (uint32_t*),
		viewCountOutput, (XrView*), views)
	EXT_PROTO_XRRESULT_FUNC5(xrPathToString, (XrInstance), instance, (XrPath), path, (uint32_t),
		bufferCapacityInput, (uint32_t*), bufferCountOutput, (char*), buffer)
	EXT_PROTO_XRRESULT_FUNC2(xrPollEvent, (XrInstance), instance, (XrEventDataBuffer*), eventData)
	EXT_PROTO_XRRESULT_FUNC2(xrReleaseSwapchainImage, (XrSwapchain), swapchain,
		(const XrSwapchainImageReleaseInfo*), releaseInfo)
	EXT_PROTO_XRRESULT_FUNC3(
		xrResultToString, (XrInstance), instance, (XrResult), value, (char*), buffer)
	EXT_PROTO_XRRESULT_FUNC3(
		xrStringToPath, (XrInstance), instance, (const char*), pathString, (XrPath*), path)
	EXT_PROTO_XRRESULT_FUNC2(xrSuggestInteractionProfileBindings, (XrInstance), instance,
		(const XrInteractionProfileSuggestedBinding*), suggestedBindings)
	EXT_PROTO_XRRESULT_FUNC2(
		xrSyncActions, (XrSession), session, (const XrActionsSyncInfo*), syncInfo)
	EXT_PROTO_XRRESULT_FUNC3(xrWaitFrame, (XrSession), session, (const XrFrameWaitInfo*),
		frameWaitInfo, (XrFrameState*), frameState)
	EXT_PROTO_XRRESULT_FUNC2(
		xrWaitSwapchainImage, (XrSwapchain), swapchain, (const XrSwapchainImageWaitInfo*), waitInfo)

	// instance
	static bool create_instance();
	static bool get_system_info();
	static bool load_supported_view_configuration_types();
	static bool load_supported_environmental_blend_modes();
	static bool is_view_configuration_supported(XrViewConfigurationType p_configuration_type);
	static bool load_supported_view_configuration_views(XrViewConfigurationType p_configuration_type);
	static void destroy_instance();

	// session
	static bool create_session();
	static bool load_supported_reference_spaces();
	static bool is_reference_space_supported(XrReferenceSpaceType p_reference_space);
	static bool setup_play_space();
	static bool setup_view_space();
	static bool load_supported_swapchain_formats();
	static bool is_swapchain_format_supported(int64_t p_swapchain_format);
	static bool obtain_swapchain_formats();
	static bool create_main_swapchains(const Size2i& p_size);
	static void free_main_swapchains();
	static void destroy_session();

	// action map
	using Tracker = Pair<String, Pair<XrPath, RID>>;
	static RID get_tracker_rid(XrPath p_path);

	using ActionSet = Pair<String, Pair<bool, XrActionSet>>;
	using ActionTracker = Pair<RID, Pair<XrSpace, bool>>;
	using Action = Pair<Pair<RID, String>, Pair<XrActionType, Pair<Vector<ActionTracker>, XrAction>>>;
	static RID get_action_rid(XrAction p_action);

	using InteractionProfile = Pair<Pair<String, CharString>, Pair<XrPath, Pair<Vector<XrActionSuggestedBinding>, Vector<PackedByteArray>>>>;
	static RID get_interaction_profile_rid(XrPath p_path);
	static XrPath get_interaction_profile_path(RID p_interaction_profile);

	static CharString get_interaction_profile_internal_name(
		const String& p_interaction_profile_name);
	static const char* check_profile_path(
		const CharString& p_interaction_profile_name, const char* p_path);


	// state changes
	static bool poll_events();
	static bool on_state_idle();
	static bool on_state_ready();
	static bool on_state_synchronized();
	static bool on_state_visible();
	static bool on_state_focused();
	static bool on_state_stopping();
	static bool on_state_loss_pending();
	static bool on_state_exiting();

	// convenience
	static void copy_string_to_char_buffer(const String& p_string, char* p_buffer, int p_buffer_len);


	static void _allocate_view_buffers_rt(uint32_t p_view_count, bool p_submit_depth_buffer);
	static void _set_render_session_running_rt(bool p_is_running);
	static void _set_render_display_info_rt(XrTime p_predicted_display_time, bool p_should_render);
	static void _set_render_play_space_rt(uint64_t p_play_space);
	static void _set_render_environment_blend_mode_rt(int32_t p_environment_blend_mode);
	static void _set_render_state_multiplier_rt(double p_render_target_size_multiplier);
	static void _set_render_state_render_region_rt(const Rect2i& p_render_region);
	static void _update_main_swapchain_size_rt();

	static void allocate_view_buffers(uint32_t p_view_count, bool p_submit_depth_buffer);
	static void set_render_session_running(bool p_is_running);
	static void set_render_display_info(XrTime p_predicted_display_time, bool p_should_render);
	static void set_render_play_space(XrSpace p_play_space);
	static void set_render_environment_blend_mode(XrEnvironmentBlendMode p_mode);
	static void set_render_state_multiplier(double p_render_target_size_multiplier);
	static void set_render_state_render_region(const Rect2i& p_render_region);

public:
	static void update_main_swapchain_size();

	static XrVersion get_openxr_version() { return data->openxr_version; }

	static XrInstance get_instance() { return data->instance; }

	static XrSystemId get_system_id() { return data->system_id; }

	static XrSession get_session() { return data->session; }

	static XrSessionState get_session_state() { return data->session_state; }

	static String get_runtime_name() { return data->runtime_name; }

	static String get_runtime_version() { return data->runtime_version; }

	static String get_system_name() { return data->system_name; }

	static uint32_t get_vendor_id() { return data->vendor_id; }

	// helper method to convert an XrPosef to a Transform3D
	static Transform3D transform_from_pose(const XrPosef& p_pose);
	static XrPosef pose_from_transform(const Transform3D& p_transform);

	// helper method to get a valid Transform3D from an openxr space location
	static XRPose::TrackingConfidence transform_from_location(
		const XrSpaceLocation& p_location, Transform3D& r_transform);
	static XRPose::TrackingConfidence transform_from_location(
		const XrHandJointLocationEXT& p_location, Transform3D& r_transform);
	static void parse_velocities(
		const XrSpaceVelocity& p_velocity, Vector3& r_linear_velocity, Vector3& r_angular_velocity);
	static XrPath get_xr_path(const String& p_path);
	static String get_xr_path_name(const XrPath& p_path);
	static bool is_top_level_path_supported(const String& p_toplevel_path);
	static bool is_interaction_profile_supported(const String& p_ip_path);
	static bool interaction_profile_supports_io_path(const String& p_ip_path, const String& p_io_path);

	static bool openxr_is_enabled(bool p_check_run_in_editor = true);

	static XrResult try_get_instance_proc_addr(const char* p_name, PFN_xrVoidFunction* p_addr);
	static XrResult get_instance_proc_addr(const char* p_name, PFN_xrVoidFunction* p_addr);
	static String get_error_string(XrResult result);
	static String get_swapchain_format_name(int64_t p_swapchain_format);
	static void set_object_name(
		XrObjectType p_object_type, uint64_t p_object_handle, const String& p_object_name);
	static void begin_debug_label_region(const String& p_label_name);
	static void end_debug_label_region();
	static void insert_debug_label(const String& p_label_name);

	static XRInterface* get_xr_interface() { return data->xr_interface; }

	static void set_xr_interface(XRInterface* p_xr_interface);
	static void cleanup_extension_wrappers();
	static PackedStringArray get_all_requested_extensions(XrVersion p_xr_version);

	static void set_form_factor(XrFormFactor p_form_factor);

	static XrFormFactor get_form_factor() { return data->form_factor; }

	static uint32_t get_view_count();
	static void set_view_configuration(XrViewConfigurationType p_view_configuration);

	static XrViewConfigurationType get_view_configuration() { return data->view_configuration; }

	static bool set_requested_reference_space(XrReferenceSpaceType p_requested_reference_space);

	static XrReferenceSpaceType get_requested_reference_space() { return data->requested_reference_space; }

	static XrReferenceSpaceType get_reference_space() { return data->reference_space; }

	static void set_custom_play_space(XrSpace p_custom_space);

	static void set_submit_depth_buffer(bool p_submit_depth_buffer);

	static bool get_submit_depth_buffer() { return data->submit_depth_buffer; }

	static bool is_initialized();
	static bool is_running();
	static bool initialize(const String& p_rendering_driver);
	static bool initialize_session();
	static void finish();

	static _FORCE_INLINE_ XrSpace get_play_space() { return data->play_space; }

	static _FORCE_INLINE_ XrSpace get_view_space() { return data->view_space; }

	static _FORCE_INLINE_ XrTime get_predicted_display_time() { return data->frame_state.predictedDisplayTime; }

	static _FORCE_INLINE_ XrTime get_next_frame_time()
	{
		return data->frame_state.predictedDisplayTime + data->frame_state.predictedDisplayPeriod;
	}

	static _FORCE_INLINE_ bool can_render()
	{
		return data->instance != XR_NULL_HANDLE && data->session != XR_NULL_HANDLE && data->running &&
			   data->frame_state.shouldRender;
	}

	static XrHandTrackerEXT get_hand_tracker(int p_hand_index);

	static Size2 get_recommended_target_size();
	static XRPose::TrackingConfidence get_head_center(
		Transform3D& r_transform, Vector3& r_linear_velocity, Vector3& r_angular_velocity);
	static bool get_view_transform(uint32_t p_view, Transform3D& r_transform);
	static bool get_view_projection(
		uint32_t p_view, double p_z_near, double p_z_far, Projection& p_camera_matrix);
	static Vector2 get_eye_focus(uint32_t p_view, float p_aspect);
	static bool process();

	static void pre_render();
	static bool pre_draw_viewport(RID p_render_target);
	static XrSwapchain get_color_swapchain();
	static RID get_color_texture();
	static RID get_depth_texture();
	static RID get_density_map_texture();
	static void set_velocity_texture(RID p_render_target);
	static RID get_velocity_texture();
	static void set_velocity_depth_texture(RID p_render_target);
	static RID get_velocity_depth_texture();
	static void set_velocity_target_size(const Size2i& p_target_size);
	static Size2i get_velocity_target_size();
	static const XrCompositionLayerProjection* get_projection_layer();
	static void post_draw_viewport(RID p_render_target);
	static void end_frame();

	// Display refresh rate
	static float get_display_refresh_rate();
	static void set_display_refresh_rate(float p_refresh_rate);

	// Render Target size multiplier
	static double get_render_target_size_multiplier();
	static void set_render_target_size_multiplier(double multiplier);

	static Rect2i get_render_region();
	static void set_render_region(const Rect2i& p_render_region);

	// Foveation settings
	static bool is_foveation_supported();

	static int get_foveation_level();
	static void set_foveation_level(int p_foveation_level);

	static bool get_foveation_dynamic();
	static void set_foveation_dynamic(bool p_foveation_dynamic);

	static bool get_foveation_with_subsampled_images();
	static void set_foveation_with_subsampled_images(bool p_enabled);

	// Play space.
	static Size2 get_play_space_bounds();

	// swapchains
	static PackedInt64Array get_supported_swapchain_formats();

	static int64_t get_color_swapchain_format() { return data->color_swapchain_format; }

	static int64_t get_depth_swapchain_format() { return data->depth_swapchain_format; }

	static double get_render_state_z_near() { return data->rs_z_near; }

	static double get_render_state_z_far() { return data->rs_z_far; }

	// action map
	static String get_default_action_map_resource_name();

	static RID tracker_create(const String& p_name);
	static String tracker_get_name(RID p_tracker);
	static void tracker_check_profile(RID p_tracker, XrSession p_session = XR_NULL_HANDLE);
	static void tracker_free(RID p_tracker);

	static RID action_set_create(
		const String& p_name, const String& p_localized_name, const int p_priority);
	static String action_set_get_name(RID p_action_set);
	static XrActionSet action_set_get_handle(RID p_action_set);
	static bool attach_action_sets(const Vector<RID>& p_action_sets);
	static void action_set_free(RID p_action_set);

	static RID action_create(RID p_action_set, const String& p_name, const String& p_localized_name,
		OpenXRAction::ActionType p_action_type, const Vector<RID>& p_trackers);
	static String action_get_name(RID p_action);
	static XrAction action_get_handle(RID p_action);
	static void action_free(RID p_action);

	static RID interaction_profile_create(const String& p_name);
	static String interaction_profile_get_name(RID p_interaction_profile);
	static void interaction_profile_clear_bindings(RID p_interaction_profile);
	static int interaction_profile_add_binding(
		RID p_interaction_profile, RID p_action, const String& p_path);
	static bool interaction_profile_add_modifier(
		RID p_interaction_profile, const PackedByteArray& p_modifier);
	static bool interaction_profile_suggest_bindings(RID p_interaction_profile);
	static void interaction_profile_free(RID p_interaction_profile);

	static RID find_tracker(const String& p_name);
	static RID find_action_set(const String& p_name);
	static RID find_action(const String& p_name, const RID& p_action_set = RID());

	static bool sync_action_sets(const Vector<RID>& p_active_sets);
	static bool get_action_bool(RID p_action, RID p_tracker);
	static float get_action_float(RID p_action, RID p_tracker);
	static Vector2 get_action_vector2(RID p_action, RID p_tracker);
	static XRPose::TrackingConfidence get_action_pose(RID p_action, RID p_tracker,
		Transform3D& r_transform, Vector3& r_linear_velocity, Vector3& r_angular_velocity);
	static bool trigger_haptic_pulse(RID p_action, RID p_tracker, float p_frequency, float p_amplitude,
		XrDuration p_duration_ns);

	static const Vector<XrEnvironmentBlendMode> get_supported_environment_blend_modes();

	static bool is_environment_blend_mode_supported(XrEnvironmentBlendMode p_blend_mode);
	static bool set_environment_blend_mode(XrEnvironmentBlendMode p_blend_mode);

	static XrEnvironmentBlendMode get_environment_blend_mode()
	{
		return data->requested_environment_blend_mode;
	}

	enum OpenXRAlphaBlendModeSupport
	{
		OPENXR_ALPHA_BLEND_MODE_SUPPORT_NONE = 0,
		OPENXR_ALPHA_BLEND_MODE_SUPPORT_REAL = 1,
		OPENXR_ALPHA_BLEND_MODE_SUPPORT_EMULATING = 2,
	};

	static void set_emulate_environment_blend_mode_alpha_blend(bool p_enabled);
	static OpenXRAlphaBlendModeSupport is_environment_blend_mode_alpha_blend_supported();

public:
	struct Data
	{
#ifdef ANDROID_ENABLED
		void* openxr_loader_library_handle = nullptr;
		PFN_xrGetInstanceProcAddr xrGetInstanceProcAddr = nullptr;
#endif
		XRInterface* xr_interface = nullptr;
		LocalVector<XrApiLayerProperties> layer_properties;
		LocalVector<XrExtensionProperties> supported_extensions;
		LocalVector<CharString> enabled_extensions;
		LocalVector<XrViewConfigurationType> supported_view_configuration_types;
		LocalVector<XrReferenceSpaceType> supported_reference_spaces;
		PackedInt64Array supported_swapchain_formats;
		XrVersion openxr_version;
		String runtime_name;
		String runtime_version;
		XrFormFactor form_factor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
		XrViewConfigurationType view_configuration = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
		XrReferenceSpaceType requested_reference_space = XR_REFERENCE_SPACE_TYPE_STAGE;
		XrReferenceSpaceType reference_space = XR_REFERENCE_SPACE_TYPE_LOCAL;
		bool submit_depth_buffer = false;
		XrEnvironmentBlendMode environment_blend_mode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
		XrEnvironmentBlendMode requested_environment_blend_mode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
		Vector<XrEnvironmentBlendMode> supported_environment_blend_modes;
		bool emulate_environment_blend_mode_alpha_blend = false;
		XrInstance instance = XR_NULL_HANDLE;
		XrSystemId system_id = 0;
		String system_name;
		uint32_t vendor_id = 0;
		XrSystemTrackingProperties tracking_properties;
		XrSession session = XR_NULL_HANDLE;
		XrSessionState session_state = XR_SESSION_STATE_UNKNOWN;
		bool running = false;
		XrFrameState frame_state = {XR_TYPE_FRAME_STATE, nullptr, 0, 0, false};
		double render_target_size_multiplier = 1.0;
		Rect2i render_region;
		XrSystemGraphicsProperties graphics_properties;
		LocalVector<XrViewConfigurationView> view_configuration_views;
		int64_t color_swapchain_format = 0;
		int64_t depth_swapchain_format = 0;
		bool play_space_is_dirty = true;
		XrSpace play_space = XR_NULL_HANDLE;
		XrSpace custom_play_space = XR_NULL_HANDLE;
		XrSpace view_space = XR_NULL_HANDLE;
		XRPose::TrackingConfidence head_pose_confidence = XRPose::XR_TRACKING_CONFIDENCE_NONE;
		RID velocity_texture;
		RID velocity_depth_texture;
		Size2i velocity_target_size;
		RID_Owner<Tracker, true> tracker_owner;
		bool interaction_profile_changed = true;
		RID_Owner<ActionSet, true> action_set_owner;
		RID_Owner<Action, true> action_owner;
		RID_Owner<InteractionProfile, true> interaction_profile_owner;
		bool rs_running = false;
		bool rs_should_render = false;
		bool rs_has_xr_viewport = false;
		XrTime rs_predicted_display_time = 0;
		XrSpace rs_play_space = XR_NULL_HANDLE;
		XrEnvironmentBlendMode rs_environment_blend_mode = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
		double rs_render_target_size_multiplier = 1.0;
		uint64_t rs_frame = 0;
		Rect2i rs_render_region;
		LocalVector<XrView> rs_views;
		LocalVector<XrCompositionLayerProjectionView> rs_projection_views;
		LocalVector<XrCompositionLayerDepthInfoKHR> rs_depth_views;
		bool rs_submit_depth_buffer = false;
		bool rs_use_subsampled_images = true;
		bool rs_view_pose_valid = false;
		double rs_z_near = 0.0;
		double rs_z_far = 0.0;
		XrCompositionLayerProjection rs_projection_layer = {
			XR_TYPE_COMPOSITION_LAYER_PROJECTION,
			nullptr,
			0,
			XR_NULL_HANDLE,
			0,
			nullptr
		};
		Size2i rs_main_swapchain_size;
		OpenXRSwapChainInfo rs_main_swapchains[OPENXR_SWAPCHAIN_MAX];
	};

	static inline Data* data = nullptr;

	static void setup();
	static void finalize();
	_FORCE_INLINE_ static bool is_allocated() { return data != nullptr; }

	OpenXRAPI() = delete;
	OpenXRAPI(const OpenXRAPI&) = delete;
	OpenXRAPI& operator=(const OpenXRAPI&) = delete;
	~OpenXRAPI() = delete;
};

#endif // defined(MODULE_OPENXR_ENABLED)

#if defined(GLES3_ENABLED)
#ifdef GLES3_ENABLED
// ---------------------------------------------------------------------------
// Platform OpenGL / GLES3 Headers & ShaderGLES3
// ---------------------------------------------------------------------------
#if defined(ANDROID_ENABLED)
#ifndef GLES_API_ENABLED
#define GLES_API_ENABLED
#endif
#include <GLES3/gl3.h>
#include <GLES3/gl3ext.h>
#elif defined(IOS_ENABLED)
#ifdef GLES3_ENABLED
#ifndef GLES_API_ENABLED
#define GLES_API_ENABLED
#endif
#include <ES3/gl.h>
#endif
#elif defined(LINUXBSD_ENABLED)
#ifndef GL_API_ENABLED
#define GL_API_ENABLED
#endif
#ifndef GLES_API_ENABLED
#define GLES_API_ENABLED
#endif
#ifndef GLAD_GLES2
#define GLAD_GLES2
#endif
#include <thirdparty/glad/glad/gl.h>
#elif defined(MACOS_ENABLED) || defined(WINDOWS_ENABLED)
#ifndef GL_API_ENABLED
#define GL_API_ENABLED
#endif
#ifdef ANGLE_ENABLED
#ifndef GLES_API_ENABLED
#define GLES_API_ENABLED
#endif
#ifndef GLAD_GLES2
#define GLAD_GLES2
#endif
#endif
#include <thirdparty/glad/glad/gl.h>
#elif defined(WEB_ENABLED)
#ifndef GLES_API_ENABLED
#define GLES_API_ENABLED // Allow using GLES.
#endif

// Make using *glGetProcAddress() an error on the web.
#define glGetProcAddress(n) static_assert(false, "Usage of glGetProcessAddress() on the web is a bug.")
#define eglGetProcAddress(n) static_assert(false, "Usage of eglGetProcessAddress() on the web is a bug.")

#include <GLES3/gl3.h>
#include <webgl/webgl2.h>

#define GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_NUM_VIEWS_OVR 0x9630
#define GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_BASE_VIEW_INDEX_OVR 0x9632
#define GL_MAX_VIEWS_OVR 0x9631
#define GL_FRAMEBUFFER_INCOMPLETE_VIEW_TARGETS_OVR 0x9633

#ifdef __cplusplus
extern "C" {
#endif

void godot_webgl2_glFramebufferTextureMultiviewOVR(GLenum target, GLenum attachment, GLuint texture, GLint level, GLint baseViewIndex, GLsizei numViews);
void godot_webgl2_glFramebufferTextureMultisampleMultiviewOVR(GLenum target, GLenum attachment, GLuint texture, GLint level, GLsizei samples, GLint baseViewIndex, GLsizei numViews);
void godot_webgl2_glGetBufferSubData(GLenum target, GLintptr offset, GLsizeiptr size, GLvoid *data);

#define glFramebufferTextureMultiviewOVR godot_webgl2_glFramebufferTextureMultiviewOVR
#define glFramebufferTextureMultisampleMultiviewOVR godot_webgl2_glFramebufferTextureMultisampleMultiviewOVR

#ifdef __cplusplus
}
#endif
#endif
#include "core/io/ip.hh"
#include "core/string/ustring.hh"
#include "core/io/ip.hh"

class StringBuilder;

class ShaderGLES3
{
public:
	using TextureUniformData = Pair<String, int>;
	using TexUnitPair = Pair<const char*, int>;
	using UBOPair = Pair<const char*, int>;

	using Specialization = Pair<const char*, bool>;

	using Feedback = Pair<const char*, uint64_t>;

private:
	// versions
	CharString general_defines;

	// A version is a high-level construct which is a combination of built-in and user-defined
	// shader code, Each user-created Shader makes one version Variants use #ifdefs to toggle
	// behavior on and off to change behavior of the shader All variants are compiled each time a
	// new version is created Specializations use #ifdefs to toggle behavior on and off for
	// performance, on supporting hardware, they will compile a version with everything enabled, and
	// then compile more copies to improve performance Use specializations to enable and disabled
	// advanced features, use variants to toggle behavior when different data may be used (e.g.
	// using a samplerArray vs a sampler, or doing a depth prepass vs a color pass)
	struct Version
	{
		LocalVector<TextureUniformData> texture_uniforms;
		CharString uniforms;
		CharString vertex_globals;
		CharString fragment_globals;
		HashMap<String, CharString> code_sections;
		Vector<CharString> custom_defines;

		struct Specialization
		{
			GLuint id;
			GLuint vert_id;
			GLuint frag_id;
			LocalVector<GLint> uniform_location;
			LocalVector<GLint> texture_uniform_locations;
			bool build_queued = false;
			bool ok = false;

			Specialization()
			{
				id = 0;
				vert_id = 0;
				frag_id = 0;
			}
		};

		LocalVector<AHashMap<uint64_t, Specialization>> variants;
	};

	void _get_uniform_locations(Version::Specialization& spec, Version* p_version);
	void _compile_specialization(Version::Specialization& spec, uint32_t p_variant,
		Version* p_version, uint64_t p_specialization);

	void _clear_version(Version* p_version);
	void _initialize_version(Version* p_version);

	RID_Owner<Version, true> version_owner;

	using StageTemplate = LocalVector<ShaderStageChunk>;

	String name;

	String base_sha256;

	static String shader_cache_dir;
	static bool shader_cache_cleanup_on_start;
	static bool shader_cache_save_compressed;
	static bool shader_cache_save_compressed_zstd;
	static bool shader_cache_save_debug;
	bool shader_cache_dir_valid = false;

	GLint max_image_units = 0;

	enum StageType
	{
		STAGE_TYPE_VERTEX,
		STAGE_TYPE_FRAGMENT,
		STAGE_TYPE_MAX,
	};

	StageTemplate stage_templates[STAGE_TYPE_MAX];

	void _build_variant_code(StringBuilder& p_builder, uint32_t p_variant, const Version* p_version,
		StageType p_stage_type, uint64_t p_specialization);

	void _add_stage(const char* p_code, StageType p_stage_type);

	String _version_get_sha1(Version* p_version) const;
	bool _load_from_cache(Version* p_version);
	void _save_to_cache(Version* p_version);

	const char** uniform_names = nullptr;
	int uniform_count = 0;
	const UBOPair* ubo_pairs = nullptr;
	int ubo_count = 0;
	const Feedback* feedbacks;
	int feedback_count = 0;
	const TexUnitPair* texunit_pairs = nullptr;
	int texunit_pair_count = 0;
	int specialization_count = 0;
	const Specialization* specializations = nullptr;
	uint64_t specialization_default_mask = 0;
	const char** variant_defines = nullptr;
	int variant_count = 0;

	int base_texture_index = 0;
	Version::Specialization* current_shader = nullptr;

public:
	ShaderGLES3();
	void _setup(const char* p_vertex_code, const char* p_fragment_code, const char* p_name,
		int p_uniform_count, const char** p_uniform_names, int p_ubo_count, const UBOPair* p_ubos,
		int p_feedback_count, const Feedback* p_feedback, int p_texture_count,
		const TexUnitPair* p_tex_units, int p_specialization_count,
		const Specialization* p_specializations, int p_variant_count, const char** p_variants);

	_FORCE_INLINE_ bool _version_bind_shader(
		RID p_version, int p_variant, uint64_t p_specialization)
	{
		ERR_FAIL_INDEX_V(p_variant, variant_count, false);

		Version* version = version_owner.get_or_null(p_version);
		ERR_FAIL_NULL_V(version, false);

		if (version->variants.is_empty()) {
			_initialize_version(version); // may lack initialization
		}

		Version::Specialization* spec = version->variants[p_variant].getptr(p_specialization);
		if (!spec) {
			if (false) {
				// Queue load this specialization and use defaults in the meantime (TODO)

				spec = version->variants[p_variant].getptr(specialization_default_mask);
			}
			else {
				// Compile on the spot
				Version::Specialization s;
				_compile_specialization(s, p_variant, version, p_specialization);
				version->variants[p_variant].insert(p_specialization, s);
				spec = version->variants[p_variant].getptr(p_specialization);
				if (shader_cache_dir_valid) {
					_save_to_cache(version);
				}
			}
		}
		else if (spec->build_queued) {
			// Still queued, wait
			spec = version->variants[p_variant].getptr(specialization_default_mask);
		}

		if (!spec || !spec->ok) {
			WARN_PRINT_ONCE("shader failed to compile, unable to bind shader.");
			return false;
		}

		glUseProgram(spec->id);
		current_shader = spec;
		return true;
	}

	_FORCE_INLINE_ int _version_get_uniform(
		int p_which, RID p_version, int p_variant, uint64_t p_specialization)
	{
		ERR_FAIL_INDEX_V(p_which, uniform_count, -1);
		Version* version = version_owner.get_or_null(p_version);
		ERR_FAIL_NULL_V(version, -1);
		ERR_FAIL_INDEX_V(p_variant, int(version->variants.size()), -1);
		Version::Specialization* spec = version->variants[p_variant].getptr(p_specialization);
		ERR_FAIL_NULL_V(spec, -1);
		ERR_FAIL_INDEX_V(p_which, int(spec->uniform_location.size()), -1);
		return spec->uniform_location[p_which];
	}

	RID version_create();

	void version_set_code(RID p_version, const HashMap<String, String>& p_code,
		const String& p_uniforms, const String& p_vertex_globals, const String& p_fragment_globals,
		const Vector<String>& p_custom_defines,
		const LocalVector<ShaderGLES3::TextureUniformData>& p_texture_uniforms,
		bool p_initialize = false);

	bool version_is_valid(RID p_version);

	bool version_free(RID p_version);

	static void set_shader_cache_dir(const String& p_dir);
	static void set_shader_cache_save_compressed(bool p_enable);
	static void set_shader_cache_save_compressed_zstd(bool p_enable);
	static void set_shader_cache_save_debug(bool p_enable);

	RenderingServerTypes::ShaderNativeSourceCode version_get_native_source_code(RID p_version);

	void initialize(const String& p_general_defines = "", int p_base_texture_index = 0);
	~ShaderGLES3();
};

#endif // GLES3_ENABLED

#ifdef GLES3_ENABLED
#ifndef MAIN_SPLASH_GEN_H
#define MAIN_SPLASH_GEN_H
#define _VLTR_TEMP_SKIP_MAIN_SPLASH_ASSETS
#endif
#define DEFINE_GLES3_SHADERS_GEN
#include "main/splash.gen.h"
#undef DEFINE_GLES3_SHADERS_GEN
#ifdef _VLTR_TEMP_SKIP_MAIN_SPLASH_ASSETS
#undef MAIN_SPLASH_GEN_H
#undef _VLTR_TEMP_SKIP_MAIN_SPLASH_ASSETS
#endif
#endif // GLES3_ENABLED

#ifdef EGL_ENABLED

#include "core/string/ustring.hh"

// ---------------------------------------------------------------------------
// Platform EGL Headers & EGLManager
// ---------------------------------------------------------------------------
#if defined(ANDROID_ENABLED)
#include <EGL/egl.h>
#include <EGL/eglext.h>
#elif defined(LINUXBSD_ENABLED)
#include <thirdparty/glad/glad/egl.h>
#elif defined(WINDOWS_ENABLED)
#if defined(ANGLE_ENABLED) && defined(EGL_STATIC)
#define KHRONOS_STATIC 1
#undef KHRONOS_APICALL
#define KHRONOS_APICALL
#include <thirdparty/angle/include/EGL/egl.h>
#include <thirdparty/angle/include/EGL/eglext.h>
#undef KHRONOS_STATIC
#endif
#elif defined(MACOS_ENABLED)
#if defined(ANGLE_ENABLED) && defined(EGL_STATIC)
#define KHRONOS_STATIC 1
#include <thirdparty/angle/include/EGL/egl.h>
#include <thirdparty/angle/include/EGL/eglext.h>
#undef KHRONOS_STATIC
#endif
#endif

class EGLManager {
private:
	// An EGL-side representation of a display with its own rendering
	// context.
	struct GLDisplay {
		void *display = nullptr;

		EGLDisplay egl_display = EGL_NO_DISPLAY;
		EGLContext egl_context = EGL_NO_CONTEXT;
		EGLConfig egl_config = nullptr;

#ifdef WINDOWS_ENABLED
		bool has_EGL_ANGLE_surface_orientation = false;
#endif
	};

	// EGL specific window data.
	struct GLWindow {
		bool initialized = false;
#ifdef WINDOWS_ENABLED
		bool flipped_y = false;
#endif

		// An handle to the GLDisplay associated with this window.
		int gldisplay_id = -1;

		EGLSurface egl_surface = EGL_NO_SURFACE;
	};

	LocalVector<GLDisplay> displays;
	LocalVector<GLWindow> windows;

	GLWindow *current_window = nullptr;

	// On EGL the default swap interval is 1 and thus vsync is on by default.
	bool use_vsync = true;

	const char *platform_extension_name = nullptr;
	EGLenum platform_extension_enum = 0;
	EGLenum platform_api_enum = 0;
	Vector<EGLint> platform_context_attribs;
	Vector<EGLAttrib> platform_display_attributes;

#ifdef EGL_ANDROID_blob_cache
	static String shader_cache_dir;

	static void _set_cache(const void *p_key, EGLsizeiANDROID p_key_size, const void *p_value, EGLsizeiANDROID p_value_size);
	static EGLsizeiANDROID _get_cache(const void *p_key, EGLsizeiANDROID p_key_size, void *p_value, EGLsizeiANDROID p_value_size);
#endif

	int _get_gldisplay_id(void *p_display);
	Error _gldisplay_create_context(GLDisplay &p_gldisplay);

public:
	int display_get_native_visual_id(void *p_display);

	Error open_display(void *p_display);
	Error window_create(DisplayServerEnums::WindowID p_window_id, void *p_display, void *p_native_window, int p_width, int p_height);

	void window_destroy(DisplayServerEnums::WindowID p_window_id);

	void release_current();
	void swap_buffers();

	void window_make_current(DisplayServerEnums::WindowID p_window_id);

	void set_use_vsync(bool p_use);
	bool is_using_vsync() const;

	EGLContext get_context(DisplayServerEnums::WindowID p_window_id);
	EGLDisplay get_display(DisplayServerEnums::WindowID p_window_id);
	EGLConfig get_config(DisplayServerEnums::WindowID p_window_id);

	void window_resize(DisplayServerEnums::WindowID p_window_id, int p_width, int p_height);

	Error initialize(void *p_native_display = nullptr);

	EGLManager(const char *p_ext_name = nullptr, EGLenum p_ext_enum = 0, EGLenum p_api_enum = 0, const Vector<EGLint> &p_attribs = Vector<EGLint>(), const Vector<EGLAttrib> &p_display_attribs = Vector<EGLAttrib>());
	~EGLManager();
};

#endif // EGL_ENABLED

#ifdef GLES3_ENABLED
#include <cstdint>

namespace RasterizerUtilGLES3
{
	extern bool gles_over_gl;
	inline void set_gles_over_gl(bool p_gles_over_gl) { gles_over_gl = p_gles_over_gl; }
	inline bool is_gles_over_gl() { return gles_over_gl; }

	void clear_depth(float p_depth);
	void clear_stencil(int32_t p_stencil);
} // namespace RasterizerUtilGLES3

#ifdef GLES3_ENABLED

#include "core/string/ustring.hh"
#include "core/io/ip.hh"
#ifdef GLES3_ENABLED
namespace GLES3
{

namespace Effects
{

	using GlowLevel = Pair<Size2i, Pair<GLuint, GLuint>>;
	struct Data
	{
		CopyShaderGLES3 copy_shader;
		RID copy_shader_version;

		CubemapFilterShaderGLES3 cubemap_filter_shader;
		RID cubemap_filter_shader_version;
		uint32_t ggx_samples = 128;

		FeedShaderGLES3 feed_shader;
		RID feed_shader_version;

		GlowShaderGLES3 glow_shader;
		RID glow_shader_version;
		float luminance_multiplier = 1.0f;
		float glow_intensity = 1.0f;
		float glow_bloom = 0.0f;
		float glow_hdr_bleed_threshold = 1.0f;
		float glow_hdr_bleed_scale = 2.0f;
		float glow_hdr_luminance_cap = 12.0f;

		PostShaderGLES3 post_shader;
		RID post_shader_version;

		GLuint screen_triangle = 0;
		GLuint screen_triangle_array = 0;
		GLuint quad = 0;
		GLuint quad_array = 0;
	};

	inline Data* data = nullptr;
	void initialize();
	void finalize();
	inline bool is_initialized() { return data != nullptr; }

	void copy_to_rect(const Rect2& p_rect, bool p_linear_to_srgb = false);
	void copy_to_rect_3d(const Rect2& p_rect, float p_layer, int p_type, float p_lod = 0.0f,
		bool p_linear_to_srgb = false);
	void copy_with_lens_distortion(const Rect2& p_rect, float p_layer,
		const Vector2& p_eye_center, float p_k1, float p_k2, float p_upscale,
		float p_aspect_ration, bool p_linear_to_srgb = false);
	void copy_to_and_from_rect(const Rect2& p_rect);
	void copy_screen(float p_multiply = 1.0);
	void copy_with_exposure(float p_exposure, float p_multiply);
	void copy_cube_to_rect(const Rect2& p_rect);
	void copy_cube_to_panorama(float p_mip_level);
	void bilinear_blur(GLuint p_source_texture, int p_mipmap_count, const Rect2i& p_region);
	void gaussian_blur(
		GLuint p_source_texture, int p_mipmap_count, const Rect2i& p_region, const Size2i& p_size);
	void set_color(const Color& p_color, const Rect2i& p_region);
	void draw_screen_triangle();
	void draw_screen_quad();

	void filter_radiance(GLuint p_source_cubemap, GLuint p_dest_cubemap,
		GLuint p_dest_framebuffer, int p_source_size, int p_mipmap_count, int p_layer);

	void draw_feed();

	inline void set_intensity(float p_value)
	{
		if (data) {
			data->glow_intensity = p_value;
		}
	}
	inline void set_luminance_multiplier(float p_luminance_multiplier)
	{
		if (data) {
			data->luminance_multiplier = p_luminance_multiplier;
		}
	}
	inline void set_glow_bloom(float p_bloom)
	{
		if (data) {
			data->glow_bloom = p_bloom;
		}
	}
	inline void set_glow_hdr_bleed_threshold(float p_threshold)
	{
		if (data) {
			data->glow_hdr_bleed_threshold = p_threshold;
		}
	}
	inline void set_glow_hdr_bleed_scale(float p_scale)
	{
		if (data) {
			data->glow_hdr_bleed_scale = p_scale;
		}
	}
	inline void set_glow_hdr_luminance_cap(float p_cap)
	{
		if (data) {
			data->glow_hdr_luminance_cap = p_cap;
		}
	}
	void process_glow(GLuint p_source_color, Size2i p_size, const GlowLevel* p_glow_buffers,
		uint32_t p_view = 0, bool p_use_multiview = false);

	void post_copy(GLuint p_dest_framebuffer, Size2i p_dest_size, GLuint p_source_color,
		GLuint p_source_depth, bool p_ssao_enabled, int p_ssao_quality_level, float p_ssao_strength,
		float p_ssao_radius, Size2i p_source_size, float p_luminance_multiplier,
		const GlowLevel* p_glow_buffers, float p_glow_intensity, float p_srgb_white,
		uint32_t p_view = 0, bool p_use_multiview = false, uint64_t p_spec_constants = 0,
		bool p_bilinear_filtering = true);
} // namespace Effects

} // namespace GLES3
#endif // GLES3_ENABLED

#undef ConnectFlags // Defined by windows.h through egl.h, breaks object.h.

#ifdef ANDROID_ENABLED
typedef void (*PFNGLFRAMEBUFFERTEXTUREMULTIVIEWOVRPROC)(
	GLenum, GLenum, GLuint, GLint, GLint, GLsizei);
typedef void (*PFNGLTEXSTORAGE3DMULTISAMPLEPROC)(
	GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLsizei, GLboolean);
typedef void (*PFNGLFRAMEBUFFERTEXTURE2DMULTISAMPLEEXTPROC)(
	GLenum, GLenum, GLenum, GLuint, GLint, GLsizei);
typedef void (*PFNGLFRAMEBUFFERTEXTUREMULTISAMPLEMULTIVIEWOVRPROC)(
	GLenum, GLenum, GLuint, GLint, GLsizei, GLint, GLsizei);
typedef void (*PFNEGLIMAGETARGETTEXTURE2DOESPROC)(GLenum, void*);
#endif

namespace GLES3
{

namespace Config
{
	inline bool _initialized = false;

	void initialize();
	void finalize();
	inline bool is_initialized() { return _initialized; }

	inline bool use_nearest_mip_filter = false;
	inline bool use_depth_prepass = true;

	inline GLint max_vertex_texture_image_units = 0;
	inline GLint max_texture_image_units = 0;
	inline GLint max_texture_size = 0;
	inline GLint max_viewport_size[2] = {0, 0};
	inline GLint max_vertex_attribs = 0;
	inline GLint64 max_uniform_buffer_size = 0;
	inline uint32_t max_shader_varyings = 0;

	inline int64_t max_renderable_elements = 0;
	inline int64_t max_renderable_lights = 0;
	inline int64_t max_lights_per_object = 0;

	inline bool generate_wireframes = false;

	inline HashSet<String> extensions;

	inline bool float_texture_supported = false;
	inline bool float_texture_linear_supported = false;
	inline bool s3tc_supported = false;
	inline bool rgtc_supported = false;
	inline bool bptc_supported = false;
	inline bool etc2_supported = false;
	inline bool astc_supported = false;
	inline bool astc_hdr_supported = false;
	inline bool astc_layered_supported = false;
	inline bool astc_3d_supported = false;
	inline bool srgb_framebuffer_supported = false;
	inline bool unorm16_texture_supported = false;

	inline bool force_vertex_shading = false;
	inline bool specular_occlusion = false;

	inline bool support_anisotropic_filter = false;
	inline float anisotropic_level = 0.0f;

	inline GLint msaa_max_samples = 0;
	inline bool msaa_supported = false;
	inline bool msaa_multiview_supported = false;
	inline bool rt_msaa_supported = false;
	inline bool rt_msaa_multiview_supported = false;
	inline bool multiview_supported = false;
	inline bool external_texture_supported = false;

	// Adreno 3XX compatibility.
	inline bool disable_particles_workaround = false; // Set to 'true' to disable 'GPUParticles'.

	// PowerVR GE 8320 workaround.
	inline bool disable_transform_feedback_shader_cache = false;

	// ANGLE shader workaround.
	inline bool polyfill_half2float = true;

#ifdef ANDROID_ENABLED
	inline PFNGLFRAMEBUFFERTEXTUREMULTIVIEWOVRPROC eglFramebufferTextureMultiviewOVR =
		nullptr;
	inline PFNGLTEXSTORAGE3DMULTISAMPLEPROC eglTexStorage3DMultisample = nullptr;
	inline PFNGLFRAMEBUFFERTEXTURE2DMULTISAMPLEEXTPROC
		eglFramebufferTexture2DMultisampleEXT = nullptr;
	inline PFNGLFRAMEBUFFERTEXTUREMULTISAMPLEMULTIVIEWOVRPROC
		eglFramebufferTextureMultisampleMultiviewOVR = nullptr;
	inline PFNEGLIMAGETARGETTEXTURE2DOESPROC eglEGLImageTargetTexture2DOES = nullptr;

#define glFramebufferTextureMultiviewOVR GLES3::Config::eglFramebufferTextureMultiviewOVR
#define glTexStorage3DMultisample GLES3::Config::eglTexStorage3DMultisample
#define glFramebufferTexture2DMultisampleEXT GLES3::Config::eglFramebufferTexture2DMultisampleEXT
#define glFramebufferTextureMultisampleMultiviewOVR                                                \
	GLES3::Config::eglFramebufferTextureMultisampleMultiviewOVR
#define glEGLImageTargetTexture2DOES GLES3::Config::eglEGLImageTargetTexture2DOES
#endif // ANDROID_ENABLED
} // namespace Config

} // namespace GLES3

class RenderSceneBuffersGLES3 final : public RenderSceneBuffers
{
public:
	Size2i internal_size; // Size of the buffer we render 3D content to.
	Size2i target_size;	  // Size of our output buffer (render target).
	RSE::ViewportScaling3DMode scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_OFF;
	uint32_t view_count = 1;
	bool apply_environment_effects_in_post = false;
	bool apply_canvas_bg_exposure = false;

	RID render_target;

	// Color format details from our render target
	GLuint color_internal_format = GL_RGBA8;
	GLuint color_format = GL_RGBA;
	GLuint color_type = GL_UNSIGNED_BYTE;
	uint32_t color_format_size = 4;

	using FBDEF = FixedArray<GLuint, 3>;

	RSE::ViewportMSAA rt_msaa3d_mode = RSE::VIEWPORT_MSAA_DISABLED;
	bool rt_msaa3d_needs_resolve = false;
	GLsizei rt_msaa3d_samples = 1;
	GLuint rt_msaa3d_color = 0;
	GLuint rt_msaa3d_depth = 0;
	GLuint rt_msaa3d_fbo = 0;
	bool rt_msaa3d_check_fbo_cache = false;
	Vector<FBDEF> rt_msaa3d_cached_fbos;

	FBDEF internal3d = {}; // buffers used to either render 3D (scaled/post) or to resolve MSAA into

	FBDEF backbuffer3d = {}; // our back buffer

	GLES3::Effects::GlowLevel rt_glow_levels[4];

private:
	void _check_render_buffers();
	void _clear_msaa3d_buffers();
	void _clear_intermediate_buffers();
	void _clear_back_buffers();
	void _clear_glow_buffers();

	void _rt_attach_textures(GLuint p_color, GLuint p_depth, GLsizei p_samples,
		uint32_t p_view_count, bool p_depth_has_stencil);
	GLuint _rt_get_cached_fbo(
		GLuint p_color, GLuint p_depth, GLsizei p_samples, uint32_t p_view_count);

public:
	RenderSceneBuffersGLES3();
	virtual ~RenderSceneBuffersGLES3();
	virtual void configure(const RenderSceneBuffersConfiguration* p_config) override;
	void configure_for_probe(Size2i p_size);

	virtual void set_anisotropic_filtering_level(
		RSE::ViewportAnisotropicFiltering p_anisotropic_filtering_level) override
	{
	}

	virtual void set_fsr_sharpness(float p_fsr_sharpness) override {}

	virtual void set_texture_mipmap_bias(float p_texture_mipmap_bias) override {}

	virtual void set_use_debanding(bool p_use_debanding) override {}

	void set_apply_environment_effects_in_post(bool p_apply_environment_effects_in_post);
	void set_apply_canvas_bg_exposure(bool p_apply_canvas_bg_exposure);

	void free_render_buffer_data();

	void check_backbuffer(
		bool p_need_color, bool p_need_depth); // Check if we need to initialize our backbuffer.
	void check_glow_buffers();				   // Check if we need to initialize our glow buffers.

	GLuint get_render_fbo();

	GLuint get_msaa3d_fbo()
	{
		_check_render_buffers();
		return rt_msaa3d_fbo;
	}

	GLuint get_msaa3d_color()
	{
		_check_render_buffers();
		return rt_msaa3d_color;
	}

	GLuint get_msaa3d_depth()
	{
		_check_render_buffers();
		return rt_msaa3d_depth;
	}

	bool get_msaa_needs_resolve()
	{
		_check_render_buffers();
		return rt_msaa3d_needs_resolve;
	}

	GLuint get_internal_fbo()
	{
		_check_render_buffers();
		return internal3d[2];
	}

	GLuint get_internal_color()
	{
		_check_render_buffers();
		return internal3d[0];
	}

	GLuint get_internal_depth()
	{
		_check_render_buffers();
		return internal3d[1];
	}

	GLuint get_backbuffer_fbo() const { return backbuffer3d[2]; }

	GLuint get_backbuffer() const { return backbuffer3d[0]; }

	GLuint get_backbuffer_depth() const { return backbuffer3d[1]; }

	const GLES3::Effects::GlowLevel* get_glow_buffers() const { return &rt_glow_levels[0]; }

	// Getters

	_FORCE_INLINE_ RID get_render_target() const { return render_target; }

	_FORCE_INLINE_ uint32_t get_view_count() const { return view_count; }

	_FORCE_INLINE_ Size2i get_internal_size() const { return internal_size; }

	_FORCE_INLINE_ Size2i get_target_size() const { return target_size; }

	_FORCE_INLINE_ RSE::ViewportScaling3DMode get_scaling_3d_mode() const
	{
		return scaling_3d_mode;
	}

	_FORCE_INLINE_ RSE::ViewportMSAA get_msaa_3d() const { return rt_msaa3d_mode; }
};

namespace GLES3
{

/* VISIBILITY NOTIFIER */

using VisibilityNotifier = RendererVisibilityNotifier;

#define MAX_QUERIES 256

using Frame = FlatTuple<FixedArray<GLuint, MAX_QUERIES>, TightLocalVector<String>, TightLocalVector<uint64_t>, uint32_t, TightLocalVector<String>, TightLocalVector<uint64_t>, TightLocalVector<uint64_t>, uint32_t, uint64_t>;

class Utilities final
{
private:
	/* VISIBILITY NOTIFIER */

	static inline RID_Owner<VisibilityNotifier> visibility_notifier_owner;

	/* MISC */

	using ResourceAllocation = Pair<uint32_t, String>;

	static inline HashMap<GLuint, ResourceAllocation> buffer_allocs_cache;
	static inline HashMap<GLuint, ResourceAllocation> render_buffer_allocs_cache;
	static inline HashMap<GLuint, ResourceAllocation> texture_allocs_cache;

	static inline uint64_t buffer_mem_cache = 0;
	static inline uint64_t render_buffer_mem_cache = 0;
	static inline uint64_t texture_mem_cache = 0;

public:
	Utilities() = delete;
	Utilities(const Utilities&) = delete;
	Utilities& operator=(const Utilities&) = delete;
	~Utilities() = delete;

	static void initialize();
	static void finalize();

	// Buffer size is specified in bytes
	static Vector<uint8_t> buffer_get_data(
		GLenum p_target, GLuint p_buffer, uint32_t p_buffer_size);

	// Allocate memory with glBufferData. Does not handle resizing.
	_FORCE_INLINE_ static void buffer_allocate_data(GLenum p_target, GLuint p_id, uint32_t p_size,
		const void* p_data, GLenum p_usage, String p_name = "")
	{
		glBufferData(p_target, p_size, p_data, p_usage);
		buffer_mem_cache += p_size;

#ifdef DEV_ENABLED
		ERR_FAIL_COND_MSG(buffer_allocs_cache.has(p_id), "trying to allocate buffer with name " +
															 p_name + " but ID already used by " +
															 buffer_allocs_cache[p_id].second);
#endif

		ResourceAllocation resource_allocation;
		resource_allocation.first = p_size;
#ifdef DEV_ENABLED
		resource_allocation.second = p_name + ": " + itos((uint64_t)p_id);
#endif
		buffer_allocs_cache[p_id] = resource_allocation;
	}

	_FORCE_INLINE_ static void buffer_free_data(GLuint p_id)
	{
		ERR_FAIL_COND(!buffer_allocs_cache.has(p_id));
		glDeleteBuffers(1, &p_id);
		buffer_mem_cache -= buffer_allocs_cache[p_id].first;
		buffer_allocs_cache.erase(p_id);
	}

	_FORCE_INLINE_ static void render_buffer_allocated_data(
		GLuint p_id, uint32_t p_size, String p_name = "")
	{
		render_buffer_mem_cache += p_size;
#ifdef DEV_ENABLED
		ERR_FAIL_COND_MSG(render_buffer_allocs_cache.has(p_id),
			"trying to allocate render buffer with name " + p_name + " but ID already used by " +
				render_buffer_allocs_cache[p_id].second);
#endif
		ResourceAllocation resource_allocation;
		resource_allocation.first = p_size;
#ifdef DEV_ENABLED
		resource_allocation.second = p_name + ": " + itos((uint64_t)p_id);
#endif
		render_buffer_allocs_cache[p_id] = resource_allocation;
	}

	_FORCE_INLINE_ static void render_buffer_free_data(GLuint p_id)
	{
		ERR_FAIL_COND(!render_buffer_allocs_cache.has(p_id));
		glDeleteRenderbuffers(1, &p_id);
		render_buffer_mem_cache -= render_buffer_allocs_cache[p_id].first;
		render_buffer_allocs_cache.erase(p_id);
	}

	// Records that data was allocated for state tracking purposes.
	// Size is measured in bytes.
	_FORCE_INLINE_ static void texture_allocated_data(
		GLuint p_id, uint32_t p_size, String p_name = "")
	{
		texture_mem_cache += p_size;
#ifdef DEV_ENABLED
		ERR_FAIL_COND_MSG(texture_allocs_cache.has(p_id), "trying to allocate texture with name " +
															  p_name + " but ID already used by " +
															  texture_allocs_cache[p_id].second);
#endif
		ResourceAllocation resource_allocation;
		resource_allocation.first = p_size;
#ifdef DEV_ENABLED
		resource_allocation.second = p_name + ": " + itos((uint64_t)p_id);
#endif
		texture_allocs_cache[p_id] = resource_allocation;
	}

	_FORCE_INLINE_ static void texture_free_data(GLuint p_id)
	{
		ERR_FAIL_COND(!texture_allocs_cache.has(p_id));
		glDeleteTextures(1, &p_id);
		texture_mem_cache -= texture_allocs_cache[p_id].first;
		texture_allocs_cache.erase(p_id);
	}

	_FORCE_INLINE_ static void texture_resize_data(GLuint p_id, uint32_t p_size)
	{
		ERR_FAIL_COND(!texture_allocs_cache.has(p_id));
		texture_mem_cache -= texture_allocs_cache[p_id].first;
		texture_mem_cache += p_size;
		texture_allocs_cache[p_id].first = p_size;
	}

	/* INSTANCES */

	static RSE::InstanceType get_base_type(RID p_rid);
	static bool free(RID p_rid);

	/* DEPENDENCIES */

	static void base_update_dependency(RID p_base, DependencyTracker* p_instance);

	/* VISIBILITY NOTIFIER */

	_FORCE_INLINE_ static VisibilityNotifier* get_visibility_notifier(RID p_rid)
	{
		return visibility_notifier_owner.get_or_null(p_rid);
	}

	_FORCE_INLINE_ static bool owns_visibility_notifier(RID p_rid)
	{
		return visibility_notifier_owner.owns(p_rid);
	}

	static RID visibility_notifier_allocate();
	static void visibility_notifier_initialize(RID p_notifier);
	static void visibility_notifier_free(RID p_notifier);

	static void visibility_notifier_set_aabb(RID p_notifier, const AABB& p_aabb);

	static AABB visibility_notifier_get_aabb(RID p_notifier);
	static void visibility_notifier_call(RID p_notifier, bool p_enter, bool p_deferred);

	/* TIMING */

#define FRAME_COUNT 3

	static inline const uint32_t max_timestamp_query_elements = MAX_QUERIES;

	static inline Frame frames[FRAME_COUNT];
	static inline uint32_t frame = 0;

	static void capture_timestamps_begin();
	static void capture_timestamp(const String& p_name);
	static uint32_t get_captured_timestamps_count();
	static uint64_t get_captured_timestamps_frame();
	static uint64_t get_captured_timestamp_gpu_time(uint32_t p_index);
	static uint64_t get_captured_timestamp_cpu_time(uint32_t p_index);
	static String get_captured_timestamp_name(uint32_t p_index);
	static void _capture_timestamps_begin();
	static void capture_timestamps_end();

	/* MISC */

	static void update_dirty_resources();
	static void set_debug_generate_wireframes(bool p_generate);

	static bool has_os_feature(const String& p_feature);

	static void update_memory_info();

	static uint64_t get_rendering_info(RSE::RenderingInfo p_info);
	static String get_video_adapter_name();
	static String get_video_adapter_vendor();
	static RenderingDeviceEnums::DeviceType get_video_adapter_type();
	static String get_video_adapter_api_version();

	static Size2i get_maximum_viewport_size();
	static uint32_t get_maximum_shader_varyings();
	static uint64_t get_maximum_uniform_buffer_size();
};

} // namespace GLES3

#endif // GLES3_ENABLED
#ifdef GLES3_ENABLED

#include "core/io/net_socket.hh"
#include "core/string/ustring.hh"
#include "core/io/ip.hh"

#ifndef _GL_TEXTURE_EXTERNAL_OES
#define _GL_TEXTURE_EXTERNAL_OES 0x8D65
#endif

#ifndef _GL_TEXTURE_MAX_ANISOTROPY_EXT
#define _GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif

#ifndef _EXT_TEXTURE_CUBE_MAP_SEAMLESS
#define _EXT_TEXTURE_CUBE_MAP_SEAMLESS 0x884F
#endif

#ifndef _EXT_R16
#define _EXT_R16 0x822A
#endif

#ifndef _EXT_RG16
#define _EXT_RG16 0x822C
#endif

#ifndef _EXT_RGB16
#define _EXT_RGB16 0x8054
#endif

#ifndef _EXT_RGBA16
#define _EXT_RGBA16 0x805B
#endif

#ifndef _EXT_COMPRESSED_RGB_S3TC_DXT1_EXT
#define _EXT_COMPRESSED_RGB_S3TC_DXT1_EXT 0x83F0
#endif

#ifndef _EXT_COMPRESSED_RGBA_S3TC_DXT1_EXT
#define _EXT_COMPRESSED_RGBA_S3TC_DXT1_EXT 0x83F1
#endif

#ifndef _EXT_COMPRESSED_RGBA_S3TC_DXT3_EXT
#define _EXT_COMPRESSED_RGBA_S3TC_DXT3_EXT 0x83F2
#endif

#ifndef _EXT_COMPRESSED_RGBA_S3TC_DXT5_EXT
#define _EXT_COMPRESSED_RGBA_S3TC_DXT5_EXT 0x83F3
#endif

#ifndef _EXT_COMPRESSED_RED_RGTC1_EXT
#define _EXT_COMPRESSED_RED_RGTC1_EXT 0x8DBB
#endif

#ifndef _EXT_COMPRESSED_SIGNED_RED_RGTC1_EXT
#define _EXT_COMPRESSED_SIGNED_RED_RGTC1_EXT 0x8DBC
#endif

#ifndef _EXT_COMPRESSED_RED_GREEN_RGTC2_EXT
#define _EXT_COMPRESSED_RED_GREEN_RGTC2_EXT 0x8DBD
#endif

#ifndef _EXT_COMPRESSED_SIGNED_RED_GREEN_RGTC2_EXT
#define _EXT_COMPRESSED_SIGNED_RED_GREEN_RGTC2_EXT 0x8DBE
#endif

#ifndef _EXT_COMPRESSED_RGBA_BPTC_UNORM
#define _EXT_COMPRESSED_RGBA_BPTC_UNORM 0x8E8C
#endif

#ifndef _EXT_COMPRESSED_SRGB_ALPHA_BPTC_UNORM
#define _EXT_COMPRESSED_SRGB_ALPHA_BPTC_UNORM 0x8E8D
#endif

#ifndef _EXT_COMPRESSED_RGB_BPTC_SIGNED_FLOAT
#define _EXT_COMPRESSED_RGB_BPTC_SIGNED_FLOAT 0x8E8E
#endif

#ifndef _EXT_COMPRESSED_RGB_BPTC_UNSIGNED_FLOAT
#define _EXT_COMPRESSED_RGB_BPTC_UNSIGNED_FLOAT 0x8E8F
#endif

#ifndef _EXT_COMPRESSED_R11_EAC
#define _EXT_COMPRESSED_R11_EAC 0x9270
#endif

#ifndef _EXT_COMPRESSED_SIGNED_R11_EAC
#define _EXT_COMPRESSED_SIGNED_R11_EAC 0x9271
#endif

#ifndef _EXT_COMPRESSED_RG11_EAC
#define _EXT_COMPRESSED_RG11_EAC 0x9272
#endif

#ifndef _EXT_COMPRESSED_SIGNED_RG11_EAC
#define _EXT_COMPRESSED_SIGNED_RG11_EAC 0x9273
#endif

#ifndef _EXT_COMPRESSED_RGB8_ETC2
#define _EXT_COMPRESSED_RGB8_ETC2 0x9274
#endif

#ifndef _EXT_COMPRESSED_SRGB8_ETC2
#define _EXT_COMPRESSED_SRGB8_ETC2 0x9275
#endif

#ifndef _EXT_COMPRESSED_RGB8_PUNCHTHROUGH_ALPHA1_ETC2
#define _EXT_COMPRESSED_RGB8_PUNCHTHROUGH_ALPHA1_ETC2 0x9276
#endif

#ifndef _EXT_COMPRESSED_SRGB8_PUNCHTHROUGH_ALPHA1_ETC2
#define _EXT_COMPRESSED_SRGB8_PUNCHTHROUGH_ALPHA1_ETC2 0x9277
#endif

#ifndef _EXT_COMPRESSED_RGBA8_ETC2_EAC
#define _EXT_COMPRESSED_RGBA8_ETC2_EAC 0x9278
#endif

#ifndef _EXT_COMPRESSED_SRGB8_ALPHA8_ETC2_EAC
#define _EXT_COMPRESSED_SRGB8_ALPHA8_ETC2_EAC 0x9279
#endif

#ifndef _EXT_COMPRESSED_RGBA_ASTC_4x4_KHR
#define _EXT_COMPRESSED_RGBA_ASTC_4x4_KHR 0x93B0
#endif

#ifndef _EXT_COMPRESSED_RGBA_ASTC_6x6_KHR
#define _EXT_COMPRESSED_RGBA_ASTC_6x6_KHR 0x93B4
#endif

#ifndef _EXT_COMPRESSED_RGBA_ASTC_8x8_KHR
#define _EXT_COMPRESSED_RGBA_ASTC_8x8_KHR 0x93B7
#endif

namespace GLES3
{

enum DefaultGLTexture
{
	DEFAULT_GL_TEXTURE_WHITE,
	DEFAULT_GL_TEXTURE_BLACK,
	DEFAULT_GL_TEXTURE_TRANSPARENT,
	DEFAULT_GL_TEXTURE_NORMAL,
	DEFAULT_GL_TEXTURE_ANISO,
	DEFAULT_GL_TEXTURE_DEPTH,
	DEFAULT_GL_TEXTURE_CUBEMAP_BLACK,
	DEFAULT_GL_TEXTURE_CUBEMAP_WHITE,
	DEFAULT_GL_TEXTURE_CUBEMAP_TRANSPARENT,
	DEFAULT_GL_TEXTURE_3D_WHITE,
	DEFAULT_GL_TEXTURE_3D_BLACK,
	DEFAULT_GL_TEXTURE_3D_TRANSPARENT,
	DEFAULT_GL_TEXTURE_2D_ARRAY_WHITE,
	DEFAULT_GL_TEXTURE_2D_ARRAY_BLACK,
	DEFAULT_GL_TEXTURE_2D_ARRAY_TRANSPARENT,
	DEFAULT_GL_TEXTURE_EXT,
	DEFAULT_GL_TEXTURE_MAX
};

struct RenderTarget;
struct Texture;
struct CanvasTexture;

struct RenderTarget
{
	RID self;
	Size2i size;
	Point2i position;
	GLuint fbo = 0;
	GLuint color = 0;
	GLuint depth = 0;
	GLenum color_internal_format = GL_RGBA8;
	GLenum color_format = GL_RGBA;
	GLenum color_type = GL_UNSIGNED_BYTE;
	uint32_t color_format_size = 4;
	Image::Format image_format = Image::FORMAT_RGBA8;
	bool direct_to_screen = false;
	bool is_transparent = false;
	bool was_used = false;
	bool clear_requested = false;
	Color clear_color;
	RSE::ViewportMSAA msaa = RSE::VIEWPORT_MSAA_DISABLED;
	bool use_hdr = false;
	bool hdr = false;
	bool used_in_frame = false;

	bool reattach_textures = false;
	bool depth_has_stencil = false;

	RID texture;

	Rect2i render_region;

	GLuint backbuffer_fbo = 0;
	GLuint backbuffer = 0;
	GLuint backbuffer_depth = 0;
	int mipmap_count = 1;

	bool sdf_enabled = false;
	RSE::ViewportSDFOversize sdf_oversize = RSE::VIEWPORT_SDF_OVERSIZE_100_PERCENT;
	RSE::ViewportSDFScale sdf_scale = RSE::VIEWPORT_SDF_SCALE_100_PERCENT;
	Size2i process_size;
	GLuint sdf_texture_read = 0;
	GLuint sdf_texture_write = 0;
	GLuint sdf_texture_process[2] = {0, 0};
	GLuint sdf_texture_write_fb = 0;

	using FBOCacheEntry = FlatTuple<GLuint, GLuint, GLuint, bool, Size2i, LocalVector<GLuint>>;

	RID overridden_color;
	RID overridden_depth;
	RID overridden_velocity;
	RID overridden_velocity_depth;
	GLuint overridden_velocity_fbo = 0;
	bool overridden_is_overridden = false;
	bool overridden_depth_has_stencil = false;
	RBMap<uint32_t, FBOCacheEntry> overridden_fbo_cache;
	RBMap<uint32_t, GLuint> overridden_velocity_fbo_cache;

	uint32_t view_count = 1;
	Size2i velocity_target_size;
};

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
};

struct Texture
{
	enum Type
	{
		TYPE_2D,
		TYPE_LAYERED,
		TYPE_3D,
	};

	Type type = TYPE_2D;

	RID self;
	Image::Format format = Image::FORMAT_L8;
	Image::Format real_format = Image::FORMAT_L8;
	GLenum gl_format_cache = 0;
	GLenum gl_internal_format_cache = 0;
	GLenum gl_type_cache = 0;
	GLenum target = GL_TEXTURE_2D;
	int width = 0;
	int height = 0;
	int depth = 0;
	int layers = 0;
	int alloc_width = 0;
	int alloc_height = 0;
	int mipmaps = 1;
	bool compressed = false;
	bool active = false;
	bool resize_to_po2 = false;
	uint32_t stored_cube_sides = 0;
	size_t total_data_size = 0;
	GLuint tex_id = 0;
	Ref<Image> image;
	Ref<Image> image_cache_2d;
	Vector<Ref<Image>> image_cache_3d;
	String path;
	bool is_render_target = false;
	bool is_from_native_handle = false;
	RenderTarget* render_target = nullptr;
	CanvasTexture* canvas_texture = nullptr;
	bool is_proxy = false;
	RID proxy_to;
	Vector<RID> proxies;

	RSE::TextureLayeredType layered_type = RSE::TEXTURE_LAYERED_2D_ARRAY;
	RSE::TextureDrawableFormat drawable_type = RSE::TEXTURE_DRAWABLE_FORMAT_RGBA8;

	RenderingServerTypes::TextureDetectCallback detect_3d_callback = nullptr;
	void* detect_3d_callback_ud = nullptr;
	RenderingServerTypes::TextureDetectCallback detect_normal_callback = nullptr;
	void* detect_normal_callback_ud = nullptr;
	RenderingServerTypes::TextureDetectRoughnessCallback detect_roughness_callback = nullptr;
	void* detect_roughness_callback_ud = nullptr;
	bool redraw_if_visible = false;

	RSE::CanvasItemTextureFilter filter_cache = RSE::CANVAS_ITEM_TEXTURE_FILTER_MAX;
	RSE::CanvasItemTextureRepeat repeat_cache = RSE::CANVAS_ITEM_TEXTURE_REPEAT_MAX;

	void copy_from(const Texture& p_from)
	{
		type = p_from.type;
		format = p_from.format;
		real_format = p_from.real_format;
		gl_format_cache = p_from.gl_format_cache;
		gl_internal_format_cache = p_from.gl_internal_format_cache;
		gl_type_cache = p_from.gl_type_cache;
		target = p_from.target;
		width = p_from.width;
		height = p_from.height;
		depth = p_from.depth;
		layers = p_from.layers;
		alloc_width = p_from.alloc_width;
		alloc_height = p_from.alloc_height;
		mipmaps = p_from.mipmaps;
		compressed = p_from.compressed;
		active = p_from.active;
		resize_to_po2 = p_from.resize_to_po2;
		stored_cube_sides = p_from.stored_cube_sides;
		total_data_size = p_from.total_data_size;
		tex_id = p_from.tex_id;
		image = p_from.image;
		image_cache_2d = p_from.image_cache_2d;
		image_cache_3d = p_from.image_cache_3d;
		path = p_from.path;
		is_render_target = p_from.is_render_target;
		is_from_native_handle = p_from.is_from_native_handle;
		render_target = p_from.render_target;
		canvas_texture = p_from.canvas_texture;
		is_proxy = true;
		proxy_to = p_from.self;
		layered_type = p_from.layered_type;
		drawable_type = p_from.drawable_type;
		filter_cache = p_from.filter_cache;
		repeat_cache = p_from.repeat_cache;
	}

	void gl_set_filter(RSE::CanvasItemTextureFilter p_filter)
	{
		if (p_filter == filter_cache) {
			return;
		}
		filter_cache = p_filter;
		GLenum pmin = GL_NEAREST;
		GLenum pmag = GL_NEAREST;
		GLint max_lod = 0;
		GLfloat anisotropy = 1.0f;
		switch (filter_cache) {
		case RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST: {
			pmin = GL_NEAREST;
			pmag = GL_NEAREST;
			max_lod = 0;
		} break;
		case RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR: {
			pmin = GL_LINEAR;
			pmag = GL_LINEAR;
			max_lod = 0;
		} break;
		case RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC: {
			anisotropy = Config::anisotropic_level;
		};
			[[fallthrough]];
		case RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS: {
			pmag = GL_NEAREST;
			if (mipmaps <= 1) {
				pmin = GL_NEAREST;
				max_lod = 0;
			}
			else if (Config::use_nearest_mip_filter) {
				pmin = GL_NEAREST_MIPMAP_NEAREST;
				max_lod = mipmaps - 1;
			}
			else {
				pmin = GL_NEAREST_MIPMAP_LINEAR;
				max_lod = mipmaps - 1;
			}
		} break;
		case RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC: {
			anisotropy = Config::anisotropic_level;
		};
			[[fallthrough]];
		case RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS: {
			pmag = GL_LINEAR;
			if (mipmaps <= 1) {
				pmin = GL_LINEAR;
				max_lod = 0;
			}
			else if (Config::use_nearest_mip_filter) {
				pmin = GL_LINEAR_MIPMAP_NEAREST;
				max_lod = mipmaps - 1;
			}
			else {
				pmin = GL_LINEAR_MIPMAP_LINEAR;
				max_lod = mipmaps - 1;
			}
		} break;
		default: {
			return;
		} break;
		}
		glTexParameteri(target, GL_TEXTURE_MIN_FILTER, pmin);
		glTexParameteri(target, GL_TEXTURE_MAG_FILTER, pmag);
		glTexParameteri(target, GL_TEXTURE_BASE_LEVEL, 0);
		glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, max_lod);
		if (Config::support_anisotropic_filter) {
			glTexParameterf(target, _GL_TEXTURE_MAX_ANISOTROPY_EXT, anisotropy);
		}
	}

	void gl_set_repeat(RSE::CanvasItemTextureRepeat p_repeat)
	{
		if (p_repeat == repeat_cache) {
			return;
		}
		repeat_cache = p_repeat;
		GLenum prep = GL_CLAMP_TO_EDGE;
		switch (repeat_cache) {
		case RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED: {
			prep = GL_CLAMP_TO_EDGE;
		} break;
		case RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED: {
			prep = GL_REPEAT;
		} break;
		case RSE::CANVAS_ITEM_TEXTURE_REPEAT_MIRROR: {
			prep = GL_MIRRORED_REPEAT;
		} break;
		default: {
			return;
		} break;
		}
		glTexParameteri(target, GL_TEXTURE_WRAP_T, prep);
		glTexParameteri(target, GL_TEXTURE_WRAP_R, prep);
		glTexParameteri(target, GL_TEXTURE_WRAP_S, prep);
	}
};

using TextureAtlasEntry = Pair<int, Rect2>;
using TextureAtlasSortItem = RendererAtlasSortItemT<false>;
using TextureAtlas = Pair<HashMap<RID, TextureAtlasEntry>, Pair<Pair<GLuint, GLuint>, Pair<Size2i, bool>>>;


class TextureStorage final
{
private:
	static inline RID_Owner<RenderTarget, true> render_target_owner;
	static inline RID_Owner<Texture, true> texture_owner;
	static inline RID_Owner<CanvasTexture, true> canvas_texture_owner;

	static inline GLuint current_fbo = 0;

	static inline RID tex_blit_default_shader;
	static inline RID tex_blit_default_material;
	static inline bool tex_blit_initialized = false;
	static inline GLuint tex_blit_fbo = 0;
	static inline GLuint tex_blit_quad = 0;
	static inline GLuint tex_blit_quad_array = 0;

	static inline CanvasSdfShaderGLES3 sdf_shader;
	static inline RID sdf_shader_version;

	static inline TextureAtlas texture_atlas;
	static inline RID default_gl_textures[DEFAULT_GL_TEXTURE_MAX];
	static inline Ref<Image> texture_2d_placeholder;
	static inline Vector<Ref<Image>> texture_2d_array_placeholder;
	static inline Vector<Ref<Image>> cubemap_placeholder;
	static inline Vector<Ref<Image>> texture_3d_placeholder;

	static void _update_render_target_color(RenderTarget* rt);
	static void _update_render_target_velocity(RenderTarget* rt);
	static void _create_render_target_backbuffer(RenderTarget* rt);
	static void _clear_render_target(RenderTarget* rt);
	static void _render_target_allocate_sdf(RenderTarget* rt);
	static void _render_target_clear_sdf(RenderTarget* rt);
	static Rect2i _render_target_get_sdf_rect(const RenderTarget* rt);

	static void _texture_set_data(
		RID p_texture, const Ref<Image>& p_image, int p_layer = 0, bool p_sync = false);
	static void _texture_set_3d_data(
		RID p_texture, const Vector<Ref<Image>>& p_data, bool p_sync = false);
	static void _texture_set_swizzle(Texture* p_texture, Image::Format p_real_format);
	static Vector<Ref<Image>> _texture_3d_read_framebuffer(Texture* p_texture);
	static Ref<Image> _get_gl_image_and_format(const Ref<Image>& p_image, Image::Format p_format,
		Image::Format& r_real_format, GLenum& r_gl_format, GLenum& r_gl_internal_format,
		GLenum& r_gl_type, bool& r_compressed, bool p_force_decompress = false);

public:
	static inline GLuint system_fbo = 0;

	TextureStorage() = delete;
	TextureStorage(const TextureStorage&) = delete;
	TextureStorage& operator=(const TextureStorage&) = delete;
	~TextureStorage() = delete;

	static void initialize();
	static void finalize();

	/* RENDER TARGET API */

	static RID render_target_create();
	static void render_target_free(RID p_rid);

	static void render_target_set_position(RID p_render_target, int p_x, int p_y);
	static Point2i render_target_get_position(RID p_render_target);

	static void tex_blit_shader_initialize();
	static void tex_blit_shader_free();
	static void _tex_blit_shader_initialize();
	static void _tex_blit_shader_free();

	static void render_target_set_size(
		RID p_render_target, int p_width, int p_height, uint32_t p_view_count);
	static Size2i render_target_get_size(RID p_render_target);

	static void render_target_set_transparent(RID p_render_target, bool p_is_transparent);
	static bool render_target_is_transparent(RID p_render_target);
	static bool render_target_get_transparent(RID p_render_target);

	static void render_target_set_direct_to_screen(RID p_render_target, bool p_direct_to_screen);
	static bool render_target_is_direct_to_screen(RID p_render_target);
	static bool render_target_get_direct_to_screen(RID p_render_target);

	static RID render_target_get_texture(RID p_render_target);

	static void render_target_set_msaa(RID p_render_target, RSE::ViewportMSAA p_msaa);
	static RSE::ViewportMSAA render_target_get_msaa(RID p_render_target);

	static void render_target_set_use_hdr(RID p_render_target, bool p_use_hdr);
	static bool render_target_is_using_hdr(RID p_render_target);

	static void render_target_request_clear(RID p_render_target, const Color& p_clear_color);
	static bool render_target_is_clear_requested(RID p_render_target);
	static Color render_target_get_clear_request_color(RID p_render_target);
	static void render_target_do_clear_request(RID p_render_target);
	static void render_target_disable_clear_request(RID p_render_target);

	static GLuint render_target_get_fbo(RID p_render_target);
	static GLuint render_target_get_color(RID p_render_target);
	static GLuint render_target_get_depth(RID p_render_target);

	static bool render_target_is_reattach_textures(RID p_render_target);
	static void render_target_set_reattach_textures(RID p_render_target, bool p_reattach);
	static bool render_target_get_depth_has_stencil(RID p_render_target);

	static GLenum render_target_get_color_internal_format(RID p_render_target);
	static GLenum render_target_get_color_format(RID p_render_target);
	static GLenum render_target_get_color_type(RID p_render_target);
	static uint32_t render_target_get_color_format_size(RID p_render_target);

	static void render_target_copy_to_back_buffer(
		RID p_render_target, const Rect2i& p_region, bool p_gen_mipmaps = false);
	static void render_target_clear_back_buffer(
		RID p_render_target, const Rect2i& p_region, const Color& p_color);
	static void render_target_gen_back_buffer_mipmaps(RID p_render_target, const Rect2i& p_region);

	static void render_target_set_sdf_size_and_scale(
		RID p_render_target, RSE::ViewportSDFOversize p_size, RSE::ViewportSDFScale p_scale);
	static Rect2i render_target_get_sdf_rect(RID p_render_target);
	static void render_target_mark_sdf_used(RID p_render_target);
	static void render_target_mark_sdf_enabled(RID p_render_target, bool p_enabled);
	static GLuint render_target_get_sdf_texture(RID p_render_target);
	static GLuint render_target_get_sdf_framebuffer(RID p_render_target);
	static void render_target_sdf_process(RID p_render_target);
	static bool render_target_is_sdf_enabled(RID p_render_target);
	static void render_target_copy_to_screen(
		RID p_render_target, const Rect2& p_rect, int p_screen);
	static void render_target_clear_sdf(RID p_render_target);
	static RSE::ViewportSDFScale render_target_get_sdf_scale(RID p_render_target);

	static void render_target_set_override(RID p_render_target, RID p_color_texture,
		RID p_depth_texture, RID p_velocity = RID(), RID p_velocity_depth = RID());
	static RID render_target_get_override_color(RID p_render_target);
	static RID render_target_get_override_depth(RID p_render_target);
	static RID render_target_get_override_velocity(RID p_render_target);
	static RID render_target_get_override_velocity_depth(RID p_render_target);

	static void render_target_set_render_region(RID p_render_target, const Rect2i& p_region);
	static Rect2i render_target_get_render_region(RID p_render_target);

	static void render_target_set_velocity_target_size(
		RID p_render_target, const Size2i& p_target_size);
	static Size2i render_target_get_velocity_target_size(RID p_render_target);

	static bool render_target_was_used(RID p_render_target);
	static void render_target_clear_used(RID p_render_target);
	static void render_target_set_as_unused(RID p_render_target);

	static void render_target_set_as_current(RID p_render_target);

	/* TEXTURE API */

	static RID texture_allocate();
	static void texture_initialize(RID p_rid);
	static void texture_free(RID p_rid);

	static RID texture_2d_create(const Ref<Image>& p_image);
	static void texture_2d_initialize(RID p_texture, const Ref<Image>& p_image);
	static void texture_2d_initialize_from_texture(RID p_texture, const Texture& p_from_texture);
	static void texture_2d_update(RID p_texture, const Ref<Image>& p_image, int p_layer);
	static Ref<Image> texture_2d_get(RID p_texture);
	static Ref<Image> texture_2d_layer_get(RID p_texture, int p_layer);
	static void texture_2d_placeholder_initialize(RID p_texture);

	static void texture_external_initialize(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer);
	static void texture_external_update(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer);

	static void texture_2d_layered_initialize(
		RID p_texture, const Vector<Ref<Image>>& p_layers, RSE::TextureLayeredType p_layered_type);
	static void texture_2d_layered_placeholder_initialize(
		RID p_texture, RSE::TextureLayeredType p_layered_type);

	static void texture_3d_initialize(RID p_texture, Image::Format p_format, int p_width,
		int p_height, int p_depth, bool p_mipmaps, const Vector<Ref<Image>>& p_data);
	static void texture_3d_placeholder_initialize(RID p_texture);

	static void texture_proxy_initialize(RID p_texture, RID p_base);
	static void texture_proxy_update(RID p_texture, RID p_proxy_to);
	static void texture_remap_proxies(RID p_from_texture, RID p_to_texture);
	static Size2 texture_size_with_proxy(RID p_texture);

	static void texture_drawable_initialize(RID p_texture, int p_width, int p_height,
		RSE::TextureDrawableFormat p_format, const Color& p_color = Color(),
		bool p_has_mipmaps = false);
	static void texture_drawable_generate_mipmaps(RID p_texture);
	static RID texture_drawable_get_default_material();

	static RID texture_create_from_native_handle(RSE::TextureType p_type, Image::Format p_format,
		uint64_t p_native_handle, int p_width, int p_height, int p_depth, int p_layers = 1,
		RSE::TextureLayeredType p_layered_type = RSE::TEXTURE_LAYERED_2D_ARRAY);

	static RID texture_3d_create(Image::Format p_format, int p_width, int p_height, int p_depth,
		bool p_mipmaps, const Vector<Ref<Image>>& p_data);
	static void texture_3d_update(RID p_texture, const Vector<Ref<Image>>& p_data);
	static Vector<Ref<Image>> texture_3d_get(RID p_texture);

	static RID texture_layered_create(
		const Vector<Ref<Image>>& p_layers, RSE::TextureLayeredType p_layered_type);
	static void texture_layered_update(RID p_texture, const Vector<Ref<Image>>& p_layers);

	static void texture_set_format(RID p_texture, Image::Format p_format);
	static Image::Format texture_get_format(RID p_texture);
	static void texture_set_width(RID p_texture, int p_width);
	static int texture_get_width(RID p_texture);
	static void texture_set_height(RID p_texture, int p_height);
	static int texture_get_height(RID p_texture);
	static void texture_set_depth(RID p_texture, int p_depth);
	static int texture_get_depth(RID p_texture);
	static void texture_set_layers(RID p_texture, int p_layers);
	static int texture_get_layers(RID p_texture);
	static Vector3i texture_get_size(RID p_texture);
	static uint32_t texture_get_texid(RID p_texture);

	static void texture_set_path(RID p_texture, const String& p_path);
	static String texture_get_path(RID p_texture);
	static void texture_set_size_override(RID p_texture, int p_width, int p_height);

	static void texture_replace(RID p_texture, RID p_by_texture);
	static void texture_set_data(RID p_texture, const Ref<Image>& p_image, int p_layer = 0);

	static void texture_set_detect_3d_callback(
		RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata);
	static void texture_set_detect_srgb_callback(
		RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata);
	static void texture_set_detect_normal_callback(
		RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata);
	static void texture_set_detect_roughness_callback(RID p_texture,
		RenderingServerTypes::TextureDetectRoughnessCallback p_callback, void* p_userdata);

	static void texture_debug_usage(List<RenderingServerTypes::TextureInfo>* r_info);
	static void texture_set_force_redraw_if_visible(RID p_texture, bool p_enable);

	static void texture_bind(RID p_texture, uint32_t p_index);
	static RID texture_gl_get_default(DefaultGLTexture p_texture);

	static void texture_rd_initialize(
		RID p_texture, const RID& p_rd_texture, RSE::TextureLayeredType p_layered_type);
	static RID texture_get_rd_texture(RID p_texture, bool p_srgb = false);
	static uint64_t texture_get_native_handle(RID p_texture, bool p_srgb = false);

	/* ATLAS API */

	static Rect2 texture_atlas_get_texture_rect(RID p_texture);
	static GLuint texture_atlas_get_texture();
	static void texture_add_to_texture_atlas(RID p_texture);
	static void texture_remove_from_texture_atlas(RID p_texture);
	static void texture_atlas_remove_texture(RID p_texture);
	static void texture_atlas_mark_dirty_on_texture(RID p_texture);
	static void update_texture_atlas();

	static void texture_add_to_decal_atlas(RID p_texture, bool p_is_normal = false);
	static void texture_remove_from_decal_atlas(RID p_texture, bool p_is_normal = false);
	static void bind_dispatch();

	static void render_target_set_vrs_mode(RID p_render_target, RSE::ViewportVRSMode p_mode) {}

	static void render_target_set_vrs_update_mode(
		RID p_render_target, RSE::ViewportVRSUpdateMode p_mode)
	{
	}

	static void render_target_set_vrs_texture(RID p_render_target, RID p_texture) {}

	static void render_target_set_use_debanding(RID p_render_target, bool p_use_debanding) {}

	static
 bool render_target_get_msaa_needs_resolve(RID p_render_target) { return false; }

	static void render_target_do_msaa_resolve(RID p_render_target) {}

	/* DECAL API */

	static RID decal_allocate();
	static void decal_initialize(RID p_rid);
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

	/* CANVAS TEXTURE API */

	static RID canvas_texture_allocate();
	static void canvas_texture_initialize(RID p_rid);
	static void canvas_texture_free(RID p_rid);

	static void canvas_texture_set_channel(
		RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture);
	static void canvas_texture_set_shading_filter(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter);
	static void canvas_texture_set_shading_parameters(
		RID p_canvas_texture, const Color& p_base_color, float p_shininess);
	static void canvas_texture_set_texture_filter(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter);
	static void canvas_texture_set_texture_repeat(
		RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat);

	/* GL STATE & LOOKUP HELPERS */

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

	static String get_framebuffer_error(GLenum p_status);

	static void bind_texture(RID p_texture, uint32_t p_index);
	static void bind_texture_ext(RID p_texture, uint32_t p_index,
		RSE::CanvasItemTextureFilter p_filter, RSE::CanvasItemTextureRepeat p_repeat);

	/* Decal Stubs for GLES3 */
	static void decal_free(RID p_rid) {}

	static uint32_t decal_get_cull_mask(RID p_decal) { return 0; }

	static RID decal_instance_create(RID p_decal) { return RID(); }

	static void decal_instance_free(RID p_decal_instance) {}

	static void decal_instance_set_transform(RID p_decal_instance, const Transform3D& p_transform)
	{
	}

	static void decal_instance_set_sorting_offset(RID p_decal_instance, float p_sorting_offset) {}

	/* Clear Color */
	static void set_default_clear_color(const Color& p_color) { default_clear_color = p_color; }

	static Color get_default_clear_color() { return default_clear_color; }

	static inline Color default_clear_color = Color(0, 0, 0, 1);
};

} // namespace GLES3

#endif // GLES3_ENABLED
#ifdef GLES3_ENABLED

#ifdef GLES3_ENABLED

#include "core/io/ip.hh"

namespace GLES3
{

enum
{
	PARTICLES_MAX_USERDATAS = 6
};

struct ShaderData
{
	enum BlendMode
	{ // Used internally.
		BLEND_MODE_MIX,
		BLEND_MODE_ADD,
		BLEND_MODE_SUB,
		BLEND_MODE_MUL,
		BLEND_MODE_PREMULT_ALPHA,
		BLEND_MODE_PMALPHA = BLEND_MODE_PREMULT_ALPHA,
		BLEND_MODE_ALPHA_TO_COVERAGE,
		BLEND_MODE_DISABLED,
		BLEND_MODE_LCD,
	};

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

	enum StencilCompare
	{
		STENCIL_COMPARE_LESS,
		STENCIL_COMPARE_EQUAL,
		STENCIL_COMPARE_LESS_OR_EQUAL,
		STENCIL_COMPARE_GREATER,
		STENCIL_COMPARE_NOT_EQUAL,
		STENCIL_COMPARE_GREATER_OR_EQUAL,
		STENCIL_COMPARE_ALWAYS,
		STENCIL_COMPARE_MAX
	};

	enum StencilFlags
	{
		STENCIL_FLAG_READ = 1,
		STENCIL_FLAG_WRITE = 2,
		STENCIL_FLAG_WRITE_DEPTH_FAIL = 4,
	};

	enum AlphaAntiAliasing
	{
		ALPHA_ANTIALIASING_OFF,
		ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE,
		ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE
	};

	RSE::ShaderMode mode = RSE::SHADER_MAX;
	String path;
	HashMap<String, ShaderLanguage::ShaderNode::Uniform> uniforms;
	HashMap<String, HashMap<int, RID>> default_texture_params;

	bool valid = false;
	RID version;

	Vector<ShaderCompiler::GeneratedCodeTexture> texture_uniforms;

	Vector<uint32_t> ubo_offsets;
	uint32_t ubo_size = 0;

	String code;

	BlendMode blend_mode = BLEND_MODE_MIX;
	AlphaAntiAliasing alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;
	DepthDraw depth_draw = DEPTH_DRAW_OPAQUE;
	DepthTest depth_test = DEPTH_TEST_ENABLED;
	RSE::CullMode cull_mode = RSE::CULL_MODE_BACK;

	StencilCompare stencil_compare = STENCIL_COMPARE_ALWAYS;
	uint32_t stencil_flags = 0;
	int32_t stencil_reference = -1;
	bool stencil_enabled = false;

	bool uses_point_size = false;
	bool uses_alpha = false;
	bool compiler_alpha_clip = false;
	bool uses_blend_alpha = false;
	bool uses_depth_prepass_alpha = false;
	bool uses_discard = false;
	bool uses_roughness = false;
	bool uses_normal = false;
	bool uses_particle_trails = false;
	bool wireframe = false;

	bool unshaded = false;
	bool uses_vertex = false;
	bool uses_position = false;
	bool uses_sss = false;
	bool uses_transmittance = false;
	bool uses_screen_texture = false;
	bool uses_screen_texture_mipmaps = false;
	bool uses_depth_texture = false;
	bool uses_normal_texture = false;
	bool uses_bent_normal_texture = false;
	bool uses_sdf = false;
	bool uses_time = false;
	bool uses_vertex_time = false;
	bool uses_fragment_time = false;
	bool uses_half_res = false;
	bool uses_quarter_res = false;
	bool uses_light = false;
	bool uses_collision = false;
	bool writes_modelview_or_projection = false;
	bool uses_world_coordinates = false;
	bool uses_tangent = false;
	bool writes_tangent = false;
	bool uses_color = false;
	bool uses_uv = false;
	bool uses_uv2 = false;
	bool uses_custom0 = false;
	bool uses_custom1 = false;
	bool uses_custom2 = false;
	bool uses_custom3 = false;
	bool uses_bones = false;
	bool uses_weights = false;

	uint64_t vertex_input_mask = 0;

	bool userdatas_used[PARTICLES_MAX_USERDATAS] = {};
	uint32_t userdata_count = 0;

	explicit ShaderData(RSE::ShaderMode p_mode) : mode(p_mode) {}
	~ShaderData();

	void set_path_hint(const String& p_hint);
	void set_default_texture_parameter(const String& p_name, RID p_texture, int p_index);
	bool is_parameter_texture(const String& p_param) const;

	void set_code(const String& p_code);
	bool is_animated() const;
	bool casts_shadows() const;
	RenderingServerTypes::ShaderNativeSourceCode get_native_source_code() const;

private:
	void _set_code_canvas(const String& p_code);
	void _set_code_sky(const String& p_code);
	void _set_code_scene(const String& p_code);
	void _set_code_particles(const String& p_code);
	void _set_code_tex_blit(const String& p_code);
};

struct Material;

using Shader = FlatTuple<ShaderData*, String, String, RSE::ShaderMode, HashMap<String, HashMap<int, RID>>, HashSet<Material*>>;

struct MaterialData
{
	ShaderData* shader_data = nullptr;
	uint64_t last_pass = 0;
	uint32_t index = 0;
	RID next_pass;
	RID uniform_set;
	uint8_t priority = 0;
	bool uniform_set_updated = false;

	explicit MaterialData(ShaderData* p_shader_data = nullptr) : shader_data(p_shader_data) {}
	~MaterialData();

	RID get_default_texture_id(
		ShaderLanguage::DataType p_type, ShaderLanguage::ShaderNode::Uniform::Hint p_hint);

	void set_render_priority(int p_priority);
	void set_next_pass(RID p_pass);
	void bind_uniforms();

	// Used internally by all Materials
protected:
	Vector<uint8_t> ubo_data;
	GLuint uniform_buffer = GLuint(0);
	Vector<RID> texture_cache;

private:
	friend class MaterialStorage;
	RID self;
	List<RID>::Element* global_buffer_E = nullptr;
	List<RID>::Element* global_texture_E = nullptr;
	uint64_t global_textures_pass = 0;
	HashMap<String, uint64_t> used_global_textures;
};

struct Material
{
	RID self;
	MaterialData* data = nullptr;
	Shader* shader = nullptr;
	// shortcut to shader data and type
	RSE::ShaderMode shader_mode = RSE::SHADER_MAX;
	uint32_t shader_id = 0;
	bool uniform_dirty = false;
	bool texture_dirty = false;
	int32_t priority = 0;
	RID next_pass;
	SelfList<Material> update_element;

	Dependency dependency;

	Material() : update_element(this) {}
};

using GlobalShaderUniforms = RendererRD::RendererGlobalShaderUniformsT<GLuint>;

class MaterialStorage final
{
private:
	friend struct MaterialData;

	/* GLOBAL SHADER UNIFORM API */

	static inline GlobalShaderUniforms global_shader_uniforms;

	static int32_t _global_shader_uniform_allocate(uint32_t p_elements);
	static void _global_shader_uniform_mark_buffer_dirty(int32_t p_index, int32_t p_elements);

	/* SHADER API */

	static inline RID_Owner<Shader, true> shader_owner;

	/* MATERIAL API */
	static inline RID_Owner<Material, true> material_owner;

	static inline SelfList<Material>::List material_update_list;
	static inline HashSet<RID> dummy_embedded_set;

public:
	using Shaders = FlatTuple<CanvasShaderGLES3, SkyShaderGLES3, SceneShaderGLES3, ParticlesShaderGLES3, TexBlitShaderGLES3, ShaderCompiler, ShaderCompiler, ShaderCompiler, ShaderCompiler, ShaderCompiler>;

	static inline Shaders* shaders = nullptr;

	MaterialStorage() = delete;
	MaterialStorage(const MaterialStorage&) = delete;
	MaterialStorage& operator=(const MaterialStorage&) = delete;
	~MaterialStorage() = delete;

	static void initialize();
	static void finalize();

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

	static _FORCE_INLINE_ void store_camera(const Projection& p_mtx, float* p_array)
	{
		for (int i = 0; i < 4; i++) {
			for (int j = 0; j < 4; j++) {
				p_array[i * 4 + j] = p_mtx.columns[i][j];
			}
		}
	}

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

	static GLuint global_shader_parameters_get_uniform_buffer();

	/* SHADER API */

	static Shader* get_shader(RID p_rid) { return shader_owner.get_or_null(p_rid); }

	static bool owns_shader(RID p_rid) { return shader_owner.owns(p_rid); }

	static void _shader_make_dirty(Shader* p_shader);

	static RID shader_allocate();
	static void shader_initialize(RID p_rid, bool p_embedded = true);
	static void shader_free(RID p_rid);

	static void shader_set_code(RID p_shader, const String& p_code);
	static void shader_set_path_hint(RID p_shader, const String& p_path);
	static String shader_get_code(RID p_shader);

	static void shader_set_default_texture_parameter(
		RID p_shader, const String& p_name, RID p_texture, int p_index);
	static RID shader_get_default_texture_parameter(
		RID p_shader, const String& p_name, int p_index);

	static RenderingServerTypes::ShaderNativeSourceCode shader_get_native_source_code(
		RID p_shader);

	static void shader_embedded_set_lock() {}

	static const HashSet<RID>& shader_embedded_set_get()
	{
		return dummy_embedded_set;
	}

	static void shader_embedded_set_unlock() {}

	/* MATERIAL API */

	static Material* get_material(RID p_rid) { return material_owner.get_or_null(p_rid); }

	static bool owns_material(RID p_rid) { return material_owner.owns(p_rid); }

	static void _material_queue_update(Material* material, bool p_uniform, bool p_texture);
	static void _update_queued_materials();

	static RID material_allocate();
	static void material_initialize(RID p_rid);
	static void material_free(RID p_rid);

	static void material_set_shader(RID p_material, RID p_shader);

	static void material_set_next_pass(RID p_material, RID p_next_material);
	static void material_set_render_priority(RID p_material, int priority);

	static bool material_is_animated(RID p_material);
	static bool material_casts_shadows(RID p_material);
	static RSE::CullMode material_get_cull_mode(RID p_material);

	static void material_set_param_ubo(RID p_material, const uint8_t* p_data, uint32_t p_size);

	static void material_update_dependency(RID p_material, DependencyTracker* p_instance);

	static _FORCE_INLINE_ uint32_t material_get_shader_id(RID p_material)
	{
		Material* material = material_owner.get_or_null(p_material);
		return material->shader_id;
	}

	static _FORCE_INLINE_ MaterialData* material_get_data(RID p_material, RSE::ShaderMode p_shader_mode)
	{
		Material* material = material_owner.get_or_null(p_material);
		if (!material || material->shader_mode != p_shader_mode) {
			return nullptr;
		}
		else {
			return material->data;
		}
	}
};

} // namespace GLES3

#endif // GLES3_ENABLED
#ifdef GLES3_ENABLED

#include "core/string/ustring.hh"
#include "core/io/ip.hh"

namespace GLES3
{

struct MeshInstance;

struct Mesh
{
	struct Surface
	{
		using Attrib = FlatTuple<bool, bool, GLint, GLenum, GLboolean, GLsizei, uint32_t>;

		RSE::PrimitiveType primitive = RSE::PRIMITIVE_POINTS;
		uint64_t format = 0;

		GLuint vertex_buffer = 0;
		GLuint attribute_buffer = 0;
		GLuint skin_buffer = 0;
		uint32_t vertex_count = 0;
		uint32_t vertex_buffer_size = 0;
		uint32_t attribute_buffer_size = 0;
		uint32_t skin_buffer_size = 0;

		// Cache vertex arrays so they can be created
		struct Version
		{
			uint32_t input_mask = 0;
			bool uses_motion_vectors = false;
			uint32_t current_vertex_buffer = 0;
			uint32_t prev_vertex_buffer = 0;
			GLuint vertex_array = 0;

			Attrib attribs[RSE::ARRAY_MAX];
		};

		SpinLock version_lock;		 // needed to access versions
		Version* versions = nullptr; // allocated on demand
		uint32_t version_count = 0;

		GLuint index_buffer = 0;
		uint32_t index_count = 0;
		uint32_t index_buffer_size = 0;

		using Wireframe = FixedArray<uint32_t, 3>;

		Wireframe* wireframe = nullptr;

		using LOD = Pair<Pair<float, uint32_t>, Pair<uint32_t, GLuint>>;

		LOD* lods = nullptr;
		uint32_t lod_count = 0;

		AABB aabb;

		Vector<AABB> bone_aabbs;

		// Transform used in runtime bone AABBs compute.
		// As bone AABBs are saved in Mesh space, but bones animation is in Skeleton space.
		Transform3D mesh_to_skeleton_xform;

		Vector4 uv_scale;

		using BlendShape = Pair<GLuint, GLuint>;

		BlendShape* blend_shapes = nullptr;
		GLuint skeleton_vertex_array = 0;

		RID material;
	};

	uint32_t blend_shape_count = 0;
	RSE::BlendShapeMode blend_shape_mode = RSE::BLEND_SHAPE_MODE_NORMALIZED;

	Surface** surfaces = nullptr;
	uint32_t surface_count = 0;

	bool has_bone_weights = false;

	AABB aabb;
	AABB custom_aabb;
	uint64_t skeleton_aabb_version = 0;

	Vector<RID> material_cache;

	List<MeshInstance*> instances;

	RID shadow_mesh;
	HashSet<Mesh*> shadow_owners;

	String path;

	Dependency dependency;
};

/* Mesh Instance */

struct MeshInstance
{
	Mesh* mesh = nullptr;
	RID skeleton;

	struct Surface
	{
		GLuint blend_shape_vertex_buffers[2] = {0, 0};
		GLuint vertex_arrays[2] = {0, 0};
		GLuint vertex_buffers[2] = {0, 0};
		int vertex_stride_cache = 0;
		int vertex_size_cache = 0;
		int vertex_normal_offset_cache = 0;
		int vertex_tangent_offset_cache = 0;
		uint64_t format_cache = 0;

		Mesh::Surface::Version* versions = nullptr; // allocated on demand
		uint32_t version_count = 0;

		bool uses_motion_vectors = false;
		int current_vertex_buffer = 0;
		int prev_vertex_buffer = 0;
		uint64_t last_change = 0;
	};

	LocalVector<Surface> surfaces;
	LocalVector<float> blend_weights;

	List<MeshInstance*>::Element* I = nullptr; // used to erase itself
	uint64_t skeleton_version = 0;
	bool dirty = false;
	bool weights_dirty = false;
	SelfList<MeshInstance> weight_update_list;
	SelfList<MeshInstance> array_update_list;
	Transform2D canvas_item_transform_2d;

	MeshInstance() : weight_update_list(this), array_update_list(this) {}
};

/* MultiMesh */

struct MultiMesh
{
	RID mesh;
	int instances = 0;
	RSE::MultimeshTransformFormat xform_format = RSE::MULTIMESH_TRANSFORM_3D;
	bool uses_colors = false;
	bool uses_custom_data = false;
	int visible_instances = -1;
	AABB aabb;
	AABB custom_aabb;
	bool aabb_dirty = false;
	bool buffer_set = false;
	uint32_t stride_cache = 0;
	uint32_t color_offset_cache = 0;
	uint32_t custom_data_offset_cache = 0;

	Vector<float> data_cache; // used if individual setting is used
	bool* data_cache_dirty_regions = nullptr;
	uint32_t data_cache_used_dirty_regions = 0;

	GLuint buffer[2] = {0, 0};
	int current_buffer = 0;
	int prev_buffer = 0;
	uint64_t last_change = 0;

	bool dirty = false;
	MultiMesh* dirty_list = nullptr;

	RendererMeshStorage::MultiMeshInterpolator interpolator = RendererMeshStorage::make_multimesh_interpolator();

	Dependency dependency;
};

using Skeleton = RendererSkeletonT<GLuint>;

class MeshStorage final
{
private:
	static inline SkeletonShaderGLES3 skeleton_shader;
	static inline RID skeleton_shader_version;

	/* Mesh */

	static inline RID_Owner<Mesh, true> mesh_owner;

	static inline void _mesh_surface_generate_version_for_input_mask(Mesh::Surface::Version& v, Mesh::Surface* s,
		uint64_t p_input_mask, bool p_uses_motion_vectors, MeshInstance::Surface* mis = nullptr,
		int p_current_vertex_buffer = 0, int p_prev_vertex_buffer = 0);
	static inline void _mesh_surface_clear(Mesh* mesh, int p_surface);

	/* Mesh Instance API */

	static inline RID_Owner<MeshInstance> mesh_instance_owner;

	static inline void _mesh_instance_clear(MeshInstance* mi);
	static inline void _mesh_instance_add_surface(MeshInstance* mi, Mesh* mesh, uint32_t p_surface);
	static inline void _mesh_instance_remove_surface(MeshInstance* mi, int p_surface);
	static inline void _blend_shape_bind_mesh_instance_buffer(MeshInstance* p_mi, uint32_t p_surface);
	static inline SelfList<MeshInstance>::List dirty_mesh_instance_weights;
	static inline SelfList<MeshInstance>::List dirty_mesh_instance_arrays;

	/* MultiMesh */

	static inline RID_Owner<MultiMesh, true> multimesh_owner;

	static inline MultiMesh* multimesh_dirty_list = nullptr;
	static inline InterpolationData _interpolation_data;

	static _FORCE_INLINE_ void _multimesh_make_local(MultiMesh* multimesh);
	static _FORCE_INLINE_ void _multimesh_mark_dirty(MultiMesh* multimesh, int p_index, bool p_aabb);
	static _FORCE_INLINE_ void _multimesh_mark_all_dirty(MultiMesh* multimesh, bool p_data, bool p_aabb);
	static _FORCE_INLINE_ void _multimesh_re_create_aabb(
		MultiMesh* multimesh, const float* p_data, int p_instances);

	/* Skeleton */

	static inline Skeleton* skeleton_dirty_list = nullptr;
	static inline RID_Owner<Skeleton, true> skeleton_owner;
	static _FORCE_INLINE_ void _skeleton_make_dirty(Skeleton* skeleton);

	static inline void _compute_skeleton(MeshInstance* p_mi, Skeleton* p_sk, uint32_t p_surface);

public:
	MeshStorage() = delete;
	~MeshStorage() = delete;

	/* MESH API */

	static void multimesh_allocate_data(RID p_rid, int i, RSE::MultimeshTransformFormat format);

	static Mesh* get_mesh(RID p_rid) { return mesh_owner.get_or_null(p_rid); }

	static bool owns_mesh(RID p_rid) { return mesh_owner.owns(p_rid); }

	static RID multimesh_get_mesh(RID p_multimesh);
	static RID mesh_allocate();
	static void mesh_initialize(RID p_rid);
	static void mesh_free(RID p_rid);
	static void multimesh_free(RID p_rid);

	static void mesh_set_blend_shape_count(RID p_mesh, int p_blend_shape_count);
	static bool mesh_needs_instance(RID p_mesh, bool p_has_skeleton);

	static void mesh_add_surface(
		RID p_mesh, const RenderingServerTypes::SurfaceData& p_surface);

	static int mesh_get_blend_shape_count(RID p_mesh);

	static void mesh_set_blend_shape_mode(RID p_mesh, RSE::BlendShapeMode p_mode);
	static RSE::BlendShapeMode mesh_get_blend_shape_mode(RID p_mesh);

	static void mesh_surface_update_vertex_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_attribute_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_skin_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_index_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);

	static void mesh_surface_set_material(RID p_mesh, int p_surface, RID p_material);
	static RID mesh_surface_get_material(RID p_mesh, int p_surface);

	static RenderingServerTypes::SurfaceData mesh_get_surface(
		RID p_mesh, int p_surface);

	static RID mesh_surface_get_vertex_buffer_rd_rid(RID p_mesh, int p_surface)
	{
		return RID();
	}

	static RID mesh_surface_get_attribute_buffer_rd_rid(RID p_mesh, int p_surface)
	{
		return RID();
	}

	static RID mesh_surface_get_skin_buffer_rd_rid(RID p_mesh, int p_surface)
	{
		return RID();
	}

	static RID mesh_surface_get_index_buffer_rd_rid(RID p_mesh, int p_surface)
	{
		return RID();
	}

	static AABB mesh_get_aabb(RID p_mesh, RID p_skeleton = RID());
	static void mesh_set_shadow_mesh(RID p_mesh, RID p_shadow_mesh);
	static void mesh_clear(RID p_mesh);

	static int mesh_get_surface_count(RID p_mesh);
	static void mesh_set_custom_aabb(RID p_mesh, const AABB& p_aabb);
	static AABB mesh_get_custom_aabb(RID p_mesh);
	static void mesh_set_path(RID p_mesh, const String& p_path);
	static String mesh_get_path(RID p_mesh);
	static void mesh_surface_remove(RID p_mesh, int p_surface);

	static void mesh_debug_usage(List<RenderingServerTypes::MeshInfo>* r_info) {}

	static _FORCE_INLINE_ const RID* mesh_get_surface_count_and_materials(
		RID p_mesh, uint32_t& r_surface_count)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(mesh, nullptr);
		r_surface_count = mesh->surface_count;
		if (r_surface_count == 0) {
			return nullptr;
		}
		if (mesh->material_cache.is_empty()) {
			mesh->material_cache.resize(mesh->surface_count);
			for (uint32_t i = 0; i < r_surface_count; i++) {
				mesh->material_cache.write[i] = mesh->surfaces[i]->material;
			}
		}

		return mesh->material_cache.ptr();
	}

	static _FORCE_INLINE_ void* mesh_get_surface(RID p_mesh, uint32_t p_surface_index)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(mesh, nullptr);
		ERR_FAIL_UNSIGNED_INDEX_V(p_surface_index, mesh->surface_count, nullptr);

		return mesh->surfaces[p_surface_index];
	}

	static _FORCE_INLINE_ RID mesh_get_shadow_mesh(RID p_mesh)
	{
		Mesh* mesh = mesh_owner.get_or_null(p_mesh);
		ERR_FAIL_NULL_V(mesh, RID());

		return mesh->shadow_mesh;
	}

	static _FORCE_INLINE_ RSE::PrimitiveType mesh_surface_get_primitive(void* p_surface)
	{
		Mesh::Surface* surface = reinterpret_cast<Mesh::Surface*>(p_surface);
		return surface->primitive;
	}

	static _FORCE_INLINE_ bool mesh_surface_has_lod(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->lod_count > 0;
	}

	static _FORCE_INLINE_ uint32_t mesh_surface_get_vertices_drawn_count(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		return s->index_count ? s->index_count : s->vertex_count;
	}

	static _FORCE_INLINE_ uint32_t mesh_surface_get_lod(void* p_surface, float p_model_scale,
		float p_distance_threshold, float p_mesh_lod_threshold, uint32_t& r_index_count)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);
		ERR_FAIL_NULL_V(s, 0);

		int32_t current_lod = -1;
		r_index_count = s->index_count;

		for (uint32_t i = 0; i < s->lod_count; i++) {
			float screen_size = s->lods[i].first.first * p_model_scale / p_distance_threshold;
			if (screen_size > p_mesh_lod_threshold) {
				break;
			}
			current_lod = i;
		}
		if (current_lod == -1) {
			return 0;
		}
		else {
			r_index_count = s->lods[current_lod].first.second;
			return current_lod + 1;
		}
	}

	static _FORCE_INLINE_ GLuint mesh_surface_get_index_buffer(void* p_surface, uint32_t p_lod)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);

		if (p_lod == 0) {
			return s->index_buffer;
		}
		else {
			return s->lods[p_lod - 1].second.second;
		}
	}

	static _FORCE_INLINE_ GLuint mesh_surface_get_index_buffer_wireframe(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);

		if (s->wireframe) {
			return (*s->wireframe)[0];
		}

		return 0;
	}

	static _FORCE_INLINE_ GLenum mesh_surface_get_index_type(void* p_surface)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);

		return (s->vertex_count <= 65536 && s->vertex_count > 0) ? GL_UNSIGNED_SHORT
																 : GL_UNSIGNED_INT;
	}

	// Use this to cache Vertex Array Objects so they are only generated once
	static _FORCE_INLINE_ void mesh_surface_get_vertex_arrays_and_format(void* p_surface,
		uint64_t p_input_mask, bool p_uses_motion_vectors, GLuint& r_vertex_array_gl)
	{
		Mesh::Surface* s = reinterpret_cast<Mesh::Surface*>(p_surface);

		s->version_lock.lock();

		// There will never be more than 3 or 4 versions, so iterating is the fastest way.

		for (uint32_t i = 0; i < s->version_count; i++) {
			if (s->versions[i].input_mask != p_input_mask ||
				s->versions[i].uses_motion_vectors != p_uses_motion_vectors) {
				continue;
			}
			// We have this version, hooray.
			r_vertex_array_gl = s->versions[i].vertex_array;
			s->version_lock.unlock();
			return;
		}

		uint32_t version = s->version_count;
		s->version_count++;
		s->versions = (Mesh::Surface::Version*)memrealloc(
			s->versions, sizeof(Mesh::Surface::Version) * s->version_count);

		_mesh_surface_generate_version_for_input_mask(
			s->versions[version], s, p_input_mask, p_uses_motion_vectors);

		r_vertex_array_gl = s->versions[version].vertex_array;

		s->version_lock.unlock();
	}

	/* MESH INSTANCE API */

	static MeshInstance* get_mesh_instance(RID p_rid) { return mesh_instance_owner.get_or_null(p_rid); }

	static bool owns_mesh_instance(RID p_rid) { return mesh_instance_owner.owns(p_rid); }

	static RID mesh_instance_create(RID p_base);
	static void mesh_instance_free(RID p_rid);
	static void mesh_instance_set_skeleton(RID p_mesh_instance, RID p_skeleton);
	static void mesh_instance_set_blend_shape_weight(
		RID p_mesh_instance, int p_shape, float p_weight);
	static void mesh_instance_check_for_update(RID p_mesh_instance);
	static void mesh_instance_set_canvas_item_transform(
		RID p_mesh_instance, const Transform2D& p_transform);
	static void update_mesh_instances();

	// TODO: considering hashing versions with multimesh buffer RID.
	// Doing so would allow us to avoid specifying multimesh buffer pointers every frame and may
	// improve performance.
	static _FORCE_INLINE_ void mesh_instance_surface_get_vertex_arrays_and_format(RID p_mesh_instance,
		uint32_t p_surface_index, uint64_t p_input_mask, bool p_uses_motion_vectors,
		GLuint& r_vertex_array_gl)
	{
		MeshInstance* mi = mesh_instance_owner.get_or_null(p_mesh_instance);
		ERR_FAIL_NULL(mi);
		Mesh* mesh = mi->mesh;
		ERR_FAIL_UNSIGNED_INDEX(p_surface_index, mesh->surface_count);

		MeshInstance::Surface* mis = &mi->surfaces[p_surface_index];
		Mesh::Surface* s = mesh->surfaces[p_surface_index];

		uint32_t current_buffer = mis->current_vertex_buffer;

		// Using the previous buffer is only allowed if the surface was updated this frame and
		// motion vectors are required.
		uint32_t previous_buffer =
			p_uses_motion_vectors && (RendererCompositor::get_frame_number() == mis->last_change)
				? mis->prev_vertex_buffer
				: current_buffer;

		s->version_lock.lock();

		// there will never be more than, at much, 3 or 4 versions, so iterating is the fastest way

		for (uint32_t i = 0; i < mis->version_count; i++) {
			if (mis->versions[i].input_mask != p_input_mask ||
				mis->versions[i].uses_motion_vectors != p_uses_motion_vectors) {
				continue;
			}

			if (mis->versions[i].current_vertex_buffer != current_buffer ||
				mis->versions[i].prev_vertex_buffer != previous_buffer) {
				continue;
			}

			// we have this version, hooray
			r_vertex_array_gl = mis->versions[i].vertex_array;
			s->version_lock.unlock();
			return;
		}

		uint32_t version = mis->version_count;
		mis->version_count++;
		mis->versions = (Mesh::Surface::Version*)memrealloc(
			mis->versions, sizeof(Mesh::Surface::Version) * mis->version_count);

		_mesh_surface_generate_version_for_input_mask(mis->versions[version], s, p_input_mask,
			p_uses_motion_vectors, mis, current_buffer, previous_buffer);

		r_vertex_array_gl = mis->versions[version].vertex_array;

		s->version_lock.unlock();
	}

	/* MULTIMESH API */

	static MultiMesh* get_multimesh(RID p_rid) { return multimesh_owner.get_or_null(p_rid); }

	static bool owns_multimesh(RID p_rid) { return multimesh_owner.owns(p_rid); }

	static RID _multimesh_allocate();
	static void _multimesh_initialize(RID p_rid);
	static void _multimesh_free(RID p_rid);
	static void _multimesh_allocate_data(RID p_multimesh, int p_instances,
		RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors = false,
		bool p_use_custom_data = false, bool p_use_indirect = false);
	static int _multimesh_get_instance_count(RID p_multimesh);

	static void _multimesh_set_mesh(RID p_multimesh, RID p_mesh);
	static void _multimesh_instance_set_transform(
		RID p_multimesh, int p_index, const Transform3D& p_transform);
	static void _multimesh_instance_set_transform_2d(
		RID p_multimesh, int p_index, const Transform2D& p_transform);
	static void _multimesh_instance_set_color(
		RID p_multimesh, int p_index, const Color& p_color);
	static void _multimesh_instance_set_custom_data(
		RID p_multimesh, int p_index, const Color& p_color);

	static RID _multimesh_get_mesh(RID p_multimesh);
	static void _multimesh_set_custom_aabb(RID p_multimesh, const AABB& p_aabb);
	static AABB _multimesh_get_custom_aabb(RID p_multimesh);
	static AABB _multimesh_get_aabb(RID p_multimesh);

	static Transform3D _multimesh_instance_get_transform(
		RID p_multimesh, int p_index);
	static Transform2D _multimesh_instance_get_transform_2d(
		RID p_multimesh, int p_index);
	static Color _multimesh_instance_get_color(RID p_multimesh, int p_index);
	static Color _multimesh_instance_get_custom_data(RID p_multimesh, int p_index);
	static void _multimesh_set_buffer(RID p_multimesh, const Vector<float>& p_buffer);
	static RID _multimesh_get_command_buffer_rd_rid(RID p_multimesh);
	static RID _multimesh_get_buffer_rd_rid(RID p_multimesh);
	static Vector<float> _multimesh_get_buffer(RID p_multimesh);

	static void _multimesh_set_visible_instances(RID p_multimesh, int p_visible);
	static int _multimesh_get_visible_instances(RID p_multimesh);

	static RendererMeshStorage::MultiMeshInterpolator* _multimesh_get_interpolator(RID p_multimesh);

	static void _update_dirty_multimeshes();
	static void _update_dirty_multimesh(MultiMesh* p_multimesh, bool p_uses_motion_vectors);

	static void multimesh_vertex_attrib_setup(GLuint p_instance_buffer, uint32_t p_stride,
		bool p_uses_format_2d, bool p_has_color_or_custom_data, int p_attrib_base_index);

	static _FORCE_INLINE_ RSE::MultimeshTransformFormat multimesh_get_transform_format(
		RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, RSE::MULTIMESH_TRANSFORM_3D);
		return multimesh->xform_format;
	}

	static _FORCE_INLINE_ bool multimesh_uses_colors(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, false);
		return multimesh->uses_colors;
	}

	static _FORCE_INLINE_ bool multimesh_uses_custom_data(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, false);
		return multimesh->uses_custom_data;
	}

	static _FORCE_INLINE_ uint32_t multimesh_get_instances_to_draw(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, 0);
		if (multimesh->visible_instances >= 0) {
			return multimesh->visible_instances;
		}
		return multimesh->instances;
	}

	static _FORCE_INLINE_ GLuint multimesh_get_gl_buffer(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, 0);
		return multimesh->buffer[multimesh->current_buffer];
	}

	static _FORCE_INLINE_ GLuint multimesh_get_prev_gl_buffer(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		return multimesh->buffer[multimesh->prev_buffer];
	}

	static _FORCE_INLINE_ uint64_t multimesh_get_last_change(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		return multimesh->last_change;
	}

	static _FORCE_INLINE_ uint32_t multimesh_get_stride(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, 0);
		return multimesh->stride_cache;
	}

	static _FORCE_INLINE_ uint32_t multimesh_get_color_offset(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, 0);
		return multimesh->color_offset_cache;
	}

	static _FORCE_INLINE_ uint32_t multimesh_get_custom_data_offset(RID p_multimesh)
	{
		MultiMesh* multimesh = multimesh_owner.get_or_null(p_multimesh);
		ERR_FAIL_NULL_V(multimesh, 0);
		return multimesh->custom_data_offset_cache;
	}

	/* SKELETON API */

	static Skeleton* get_skeleton(RID p_rid) { return skeleton_owner.get_or_null(p_rid); }

	static bool owns_skeleton(RID p_rid) { return skeleton_owner.owns(p_rid); }

	static RID skeleton_allocate();
	static void skeleton_initialize(RID p_rid);
	static void skeleton_free(RID p_rid);

	static void skeleton_allocate_data(
		RID p_skeleton, int p_bones, bool p_2d_skeleton = false);
	static void skeleton_set_base_transform_2d(
		RID p_skeleton, const Transform2D& p_base_transform);
	static int skeleton_get_bone_count(RID p_skeleton);
	static void skeleton_bone_set_transform(
		RID p_skeleton, int p_bone, const Transform3D& p_transform);
	static Transform3D skeleton_bone_get_transform(RID p_skeleton, int p_bone);
	static void skeleton_bone_set_transform_2d(
		RID p_skeleton, int p_bone, const Transform2D& p_transform);
	static Transform2D skeleton_bone_get_transform_2d(RID p_skeleton, int p_bone);

	static void skeleton_update_dependency(RID p_base, DependencyTracker* p_instance);

	static void _update_dirty_skeletons();

	static _FORCE_INLINE_ bool skeleton_is_valid(RID p_skeleton)
	{
		return skeleton_owner.get_or_null(p_skeleton) != nullptr;
	}

	static inline void initialize() {}

	static inline void finalize()
	{
		skeleton_shader_version = RID();
	}
};

} // namespace GLES3

#endif // GLES3_ENABLED

namespace GLES3
{

struct PolygonBuffers
{
	GLuint vertex_buffer = 0;
	GLuint vertex_array = 0;
	GLuint index_buffer = 0;
	int count = 0;
	bool color_disabled = false;
	Color color = Color(1.0, 1.0, 1.0, 1.0);
	HashMap<PolygonID, PolygonBuffers> polygons;
	PolygonID last_id = 0;
};


using LightUniform = RendererCanvasLightUniform;

struct InstanceData
{
	float world[6];
	float color_texture_pixel_size[2];

	union
	{
		// rect
		struct
		{
			float modulation[4];

			union
			{
				float msdf[4];
				float ninepatch_margins[4];
			};

			float dst_rect[4];
			float src_rect[4];
			float pad[2];
		};

		// primitive
		struct
		{
			float points[6];	// vec2 points[3]
			float uvs[6];		// vec2 points[3]
			uint32_t colors[6]; // colors encoded as half
		};
	};

	uint32_t flags;
	uint32_t instance_uniforms_ofs;
	uint32_t lights[4];
};

struct Batch
{
	// Position in the UBO measured in bytes
	uint32_t start = 0;
	uint32_t instance_count = 0;
	uint32_t instance_buffer_index = 0;

	RID tex;
	RSE::CanvasItemTextureFilter filter = RSE::CANVAS_ITEM_TEXTURE_FILTER_MAX;
	RSE::CanvasItemTextureRepeat repeat = RSE::CANVAS_ITEM_TEXTURE_REPEAT_MAX;

	GLES3::ShaderData::BlendMode blend_mode = GLES3::ShaderData::BLEND_MODE_MIX;
	Color blend_color = Color(1.0, 1.0, 1.0, 1.0);

	RCR::Item* clip = nullptr;

	RID material;
	GLES3::MaterialData* material_data = nullptr;
	uint64_t vertex_input_mask =
		RSE::ARRAY_FORMAT_VERTEX | RSE::ARRAY_FORMAT_COLOR | RSE::ARRAY_FORMAT_TEX_UV;
	uint64_t specialization = 0;

	const RCR::Item::Command* command = nullptr;
	RCR::Item::Command::Type command_type =
		RCR::Item::Command::TYPE_ANIMATION_SLICE; // Can default to any type that doesn't form a
											 // batch.
	uint32_t primitive_points = 0;

	uint32_t flags = 0;
	uint32_t specular_shininess = 0.0;

	bool lights_disabled = false;
};

using DataBuffer = Pair<Pair<Vector<GLuint>, Pair<GLuint, GLuint>>, Pair<uint64_t, GLsync>>;

struct State
{
	LocalVector<DataBuffer> canvas_instance_data_buffers;
	LocalVector<Batch> canvas_instance_batches;
	uint32_t current_data_buffer_index = 0;
	uint32_t current_instance_buffer_index = 0;
	uint32_t current_batch_index = 0;
	uint32_t last_item_index = 0;

	InstanceData* instance_data_array = nullptr;

	LightUniform* light_uniforms = nullptr;

	GLuint shadow_texture = 0;
	GLuint shadow_depth_buffer = 0;
	GLuint shadow_fb = 0;
	int shadow_texture_size = 2048;

	bool using_directional_lights = false;

	RID current_tex;
	RSE::CanvasItemTextureFilter current_filter_mode = RSE::CANVAS_ITEM_TEXTURE_FILTER_MAX;
	RSE::CanvasItemTextureRepeat current_repeat_mode = RSE::CANVAS_ITEM_TEXTURE_REPEAT_MAX;

	bool transparent_render_target = false;

	double time = 0.0;

	RSE::CanvasItemTextureFilter default_filter = RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT;
	RSE::CanvasItemTextureRepeat default_repeat = RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT;
};

};

class RasterizerCanvasGLES3 : public RendererCanvasRender
{
	static _FORCE_INLINE_ void _update_transform_2d_to_mat2x4(
		const Transform2D& p_transform, float* p_mat2x4);
	static _FORCE_INLINE_ void _update_transform_2d_to_mat2x3(
		const Transform2D& p_transform, float* p_mat2x3);

	static _FORCE_INLINE_ void _update_transform_2d_to_mat4(const Transform2D& p_transform, float* p_mat4);
	static _FORCE_INLINE_ void _update_transform_to_mat4(const Transform3D& p_transform, float* p_mat4);

	enum
	{
		INSTANCE_FLAGS_LIGHT_COUNT_SHIFT = 0, // 4 bits for light count.

		INSTANCE_FLAGS_CLIP_RECT_UV = (1 << 4),
		INSTANCE_FLAGS_TRANSPOSE_RECT = (1 << 5),
		INSTANCE_FLAGS_USE_MSDF = (1 << 6),
		INSTANCE_FLAGS_USE_LCD = (1 << 7),

		INSTANCE_FLAGS_NINEPACH_DRAW_CENTER = (1 << 8),
		INSTANCE_FLAGS_NINEPATCH_H_MODE_SHIFT = 9,
		INSTANCE_FLAGS_NINEPATCH_V_MODE_SHIFT = 11,

		INSTANCE_FLAGS_SHADOW_MASKED_SHIFT = 13, // 16 bits.
	};

	enum
	{
		BATCH_FLAGS_INSTANCING_MASK = 0x7F,
		BATCH_FLAGS_INSTANCING_HAS_COLORS = (1 << 7),
		BATCH_FLAGS_INSTANCING_HAS_CUSTOM_DATA = (1 << 8),

		BATCH_FLAGS_DEFAULT_NORMAL_MAP_USED = (1 << 9),
		BATCH_FLAGS_DEFAULT_SPECULAR_MAP_USED = (1 << 10),
	};

	enum
	{
		LIGHT_FLAGS_TEXTURE_MASK = 0xFFFF,
		LIGHT_FLAGS_BLEND_SHIFT = 16,
		LIGHT_FLAGS_BLEND_MASK = (3 << 16),
		LIGHT_FLAGS_BLEND_MODE_ADD = (0 << 16),
		LIGHT_FLAGS_BLEND_MODE_SUB = (1 << 16),
		LIGHT_FLAGS_BLEND_MODE_MIX = (2 << 16),
		LIGHT_FLAGS_BLEND_MODE_MASK = (3 << 16),
		LIGHT_FLAGS_HAS_SHADOW = (1 << 20),
		LIGHT_FLAGS_FILTER_SHIFT = 22

	};

	enum
	{
		MAX_RENDER_ITEMS = 256 * 1024,
		MAX_LIGHT_TEXTURES = 1024,
		MAX_LIGHTS_PER_ITEM = 16,
		DEFAULT_MAX_LIGHTS_PER_RENDER = 256,
	};

	/******************/
	/**** LIGHTING ****/
	/******************/

	using CanvasLight = RendererCanvasLight;

	static inline RID_Owner<CanvasLight> canvas_light_owner;

	using OccluderPolygon = RendererCanvasOccluderPolygonT<GLuint>;

	static inline RID_Owner<OccluderPolygon> occluder_polygon_owner;

	static void _update_shadow_atlas();

	static inline CanvasOcclusionShaderGLES3 shadow_render_shader;
	static inline RID shadow_render_shader_version;

	static_assert(
		sizeof(GLES3::LightUniform) % 16 == 0, "2D light UBO size must be a multiple of 16 bytes");

public:
	enum
	{
		BASE_UNIFORM_LOCATION = 0,
		GLOBAL_UNIFORM_LOCATION = 1,
		LIGHT_UNIFORM_LOCATION = 2,
		INSTANCE_UNIFORM_LOCATION = 3,
		MATERIAL_UNIFORM_LOCATION = 4,
	};

	struct StateBuffer
	{
		float canvas_transform[16];
		float screen_transform[16];
		float canvas_normal_transform[16];
		float canvas_modulate[4];

		float screen_pixel_size[2];
		float time;
		uint32_t use_pixel_snap;

		float sdf_to_tex[4];
		float sdf_to_screen[2];
		float screen_to_sdf[2];

		uint32_t directional_light_count;
		float tex_to_sdf;
		uint32_t pad1;
		uint32_t pad2;
	};

	static_assert(
		sizeof(StateBuffer) % 16 == 0, "2D state UBO size must be a multiple of 16 bytes");

	static inline GLES3::PolygonBuffers polygon_buffers;

	static PolygonID request_polygon(const Vector<int>& p_indices,
		const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		const Vector<Point2>& p_uvs = Vector<Point2>(), const Vector<int>& p_bones = Vector<int>(),
		const Vector<float>& p_weights = Vector<float>(), int p_count = -1);
	static void free_polygon(PolygonID p_polygon);

	static_assert(sizeof(GLES3::InstanceData) == 128, "2D instance data struct size must be 128 bytes");

	static inline GLuint canvas_quad_vertices = 0;
	static inline GLuint canvas_quad_array = 0;
	static inline GLuint indexed_quad_buffer = 0;
	static inline GLuint indexed_quad_array = 0;
	static inline GLuint particle_quad_vertices = 0;
	static inline GLuint particle_quad_array = 0;
	static inline GLuint ninepatch_vertices = 0;
	static inline GLuint ninepatch_elements = 0;
	static inline RID canvas_shader_default_version;
	static inline uint32_t max_lights_per_render = 256;
	static inline uint32_t max_lights_per_item = 16;
	static inline uint32_t max_instances_per_buffer = 16384;
	static inline uint32_t max_instance_buffer_size = 16384 * 128;

	// DataBuffer contains our per-frame data. I.e. the resources that are updated each frame.
	// We track them and ensure that they don't get reused until at least 2 frames have passed
	// to avoid the GPU stalling to wait for a resource to become available.

	static inline GLES3::State state;

	static inline RCR::Item* items[MAX_RENDER_ITEMS];

	static inline RID default_canvas_texture;
	static inline RID default_canvas_group_material;
	static inline RID default_canvas_group_shader;
	static inline RID default_clip_children_material;
	static inline RID default_clip_children_shader;

	typedef void Texture;

	static void canvas_begin(RID p_to_render_target, bool p_to_backbuffer, bool p_backbuffer_has_mipmaps);

	// virtual void draw_window_margins(int *black_margin, RID *black_image);
	static void draw_lens_distortion_rect(const Rect2& p_rect, float p_k1, float p_k2,
		const Vector2& p_eye_center, float p_oversample);

	static void reset_canvas();

	static RID light_create();
	static void light_set_texture(RID p_rid, RID p_texture);
	static void light_set_use_shadow(RID p_rid, bool p_enable);
	static void light_update_shadow(RID p_rid, int p_shadow_index, const Transform2D& p_light_xform,
		int p_light_mask, float p_near, float p_far, LightOccluderInstance* p_occluders,
		const Rect2& p_light_rect);
	static void light_update_directional_shadow(RID p_rid, int p_shadow_index,
		const Transform2D& p_light_xform, int p_light_mask, float p_cull_distance,
		const Rect2& p_clip_rect, LightOccluderInstance* p_occluders);

	static void render_sdf(RID p_render_target, LightOccluderInstance* p_occluders);
	static RID occluder_polygon_create();
	static void occluder_polygon_set_shape(
		RID p_occluder, const Vector<Vector2>& p_points, bool p_closed);
	static void occluder_polygon_set_cull_mode(
		RID p_occluder, RSE::CanvasOccluderPolygonCullMode p_mode);
	static void set_shadow_texture_size(int p_size);

	static bool free(RID p_rid);
	static void update();

	static void _bind_canvas_texture(RID p_texture, RSE::CanvasItemTextureFilter p_base_filter,
		RSE::CanvasItemTextureRepeat p_base_repeat);
	static void _prepare_canvas_texture(RID p_texture, RSE::CanvasItemTextureFilter p_base_filter,
		RSE::CanvasItemTextureRepeat p_base_repeat, uint32_t& r_index, Size2& r_texpixel_size);

	static void canvas_render_items(RID p_to_render_target, RCR::Item* p_item_list, const Color& p_modulate,
		Light* p_light_list, Light* p_directional_list, const Transform2D& p_canvas_transform,
		RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
		bool& r_sdf_used, RenderingServerTypes::RenderInfo* r_render_info = nullptr);
	static void _render_items(RID p_to_render_target, int p_item_count,
		const Transform2D& p_canvas_transform_inverse, Light* p_lights, bool& r_sdf_used,
		bool p_to_backbuffer = false, RenderingServerTypes::RenderInfo* r_render_info = nullptr,
		bool p_backbuffer_has_mipmaps = false);
	static void _record_item_commands(const RCR::Item* p_item, RID p_render_target,
		const Transform2D& p_canvas_transform_inverse, RCR::Item*& current_clip,
		GLES3::ShaderData::BlendMode p_blend_mode, Light* p_lights, uint32_t& r_index,
		bool& r_break_batch, bool& r_sdf_used, const Point2& p_repeat_offset);
	static void _render_batch(Light* p_lights, uint32_t p_index,
		RenderingServerTypes::RenderInfo* r_render_info = nullptr);
	static bool _bind_material(GLES3::MaterialData* p_material_data,
		CanvasShaderGLES3::ShaderVariant p_variant, uint64_t p_specialization);
	static void _new_batch(bool& r_batch_broken);
	static void _add_to_batch(uint32_t& r_index, bool& r_batch_broken);
	static void _allocate_instance_data_buffer();
	static void _allocate_instance_buffer();
	static void _enable_attributes(uint32_t p_start, bool p_primitive, uint32_t p_rate = 1);

	static void set_time(double p_time);

	static void finalize();
	static void initialize();

	static void set_debug_redraw(bool p_enabled, double p_time, const Color& p_color)
	{
		if (p_enabled) {
			WARN_PRINT_ONCE("Debug CanvasItem Redraw is not available yet when using the "
							"Compatibility renderer.");
		}
	}

	static uint32_t get_pipeline_compilations(RSE::PipelineSource p_source) { return 0; }

	RasterizerCanvasGLES3(GLES3::TextureStorage *p_texture_storage, GLES3::MaterialStorage *p_material_storage) = delete;
    RasterizerCanvasGLES3() = delete;
    RasterizerCanvasGLES3(const RasterizerCanvasGLES3 &) = delete;
    ~RasterizerCanvasGLES3() = delete;
};

#endif // GLES3_ENABLED
#endif // GLES3_ENABLED
#endif // defined(GLES3_ENABLED)
#endif // !VOLTAIRE_GAME_MODULE

#endif // SERVERS_RENDERING_FORWARD_RD_H
