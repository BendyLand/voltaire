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

#define RB_SCOPE_FORWARD_CLUSTERED (::RendererSceneRenderImplementation::RenderForwardClustered::ScopeTag{})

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

	class RenderBufferDataForwardClustered;

	struct ScopeTag
	{
		using RBScopeDataType = RenderBufferDataForwardClustered;
		operator String() const { return SNAME("forward_clustered"); }
	};

	class RenderBufferDataForwardClustered final
	{
		VOLTAIRE_REFCOUNT_BODY(RenderBufferDataForwardClustered)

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

#define RB_SCOPE_MOBILE (::RendererSceneRenderImplementation::RenderForwardMobile::ScopeTag{})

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

	public:
	class RenderBufferDataForwardMobile;

	struct ScopeTag
	{
		using RBScopeDataType = RenderBufferDataForwardMobile;
		operator String() const { return SNAME("mobile"); }
	};

	class RenderBufferDataForwardMobile final
	{
		VOLTAIRE_REFCOUNT_BODY(RenderBufferDataForwardMobile)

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

private:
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

#endif // !VOLTAIRE_GAME_MODULE

#include "servers/rendering/rendering_gles3_xr.hh"

#endif // SERVERS_RENDERING_FORWARD_RD_H
