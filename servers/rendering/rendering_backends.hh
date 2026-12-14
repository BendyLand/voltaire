/**************************************************************************/
/*  rendering_backends.hh                                                 */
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

#ifndef SERVERS_RENDERING_BACKENDS_H
#define SERVERS_RENDERING_BACKENDS_H


#ifndef VOLTAIRE_GAME_MODULE
#if defined(GLES3_ENABLED)
#ifdef GLES3_ENABLED

#ifdef GLES3_ENABLED

#include "core/io/ip.hh"
#ifdef GLES3_ENABLED

#include "core/string/ustring.hh"
#include "core/io/ip.hh"

namespace GLES3
{


using Light = RendererLight;

struct LightInstance
{
	using ShadowTransform = RendererRD::LightStorage::RendererShadowTransform;

	ShadowTransform shadow_transform[6];
	RSE::LightType light_type = RSE::LIGHT_DIRECTIONAL;

	AABB aabb;
	RID self;
	RID light;
	Transform3D transform;

	uint64_t shadow_pass = 0;
	uint64_t last_scene_pass = 0;
	uint64_t last_scene_shadow_pass = 0;
	uint64_t last_pass = 0;
	uint32_t cull_mask = 0;
	uint32_t light_directional_index = 0;

	Rect2 directional_rect;

	HashSet<RID> shadow_atlases;

	int32_t gl_id = -1;
	int32_t shadow_id = -1;

	LightInstance() {}
};

/* REFLECTION PROBE */

using ReflectionProbe = RendererRD::LightStorage::ReflectionProbe;

/* REFLECTION ATLAS */

using ReflectionAtlasReflection = Pair<Pair<RID, Pair<GLuint, GLuint>>, FixedArray<GLuint, 7>>;
using ReflectionAtlas = FlatTuple<int, int, int, FixedArray<int, 8>, GLuint, Vector<ReflectionAtlasReflection>, Ref<RenderSceneBuffersGLES3>>;
inline ReflectionAtlas make_reflection_atlas()
{
	return ReflectionAtlas(0, 0, 1, FixedArray<int, 8>{}, 0, Vector<ReflectionAtlasReflection>(), Ref<RenderSceneBuffersGLES3>());
}

/* REFLECTION PROBE INSTANCE */

using ReflectionProbeInstance = RendererReflectionProbeInstance;

/* LIGHTMAP */

using Lightmap = RendererLightmap;
using LightmapInstance = RendererLightmapInstance;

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

	using ShadowAtlas = RendererShadowAtlasT<GLuint>;

	/* Static Storage State */
	static inline RID_Owner<Light, true> light_owner;
	static inline RID_Owner<LightInstance> light_instance_owner;
	static inline RID_Owner<ReflectionProbe, true> reflection_probe_owner;
	static inline RID_Owner<ReflectionAtlas> reflection_atlas_owner;
	static inline RID_Owner<ReflectionProbeInstance> reflection_probe_instance_owner;

	static inline float lightmap_probe_capture_update_speed = 4;
	static inline RID_Owner<Lightmap, true> lightmap_owner;
	static inline RID_Owner<LightmapInstance> lightmap_instance_owner;

	static inline uint64_t shadow_atlas_realloc_tolerance_msec = 500;
	static inline RID_Owner<ShadowAtlas> shadow_atlas_owner;
	static inline GLuint directional_shadow_depth = 0;
	static inline GLuint directional_shadow_fbo = 0;
	static inline int directional_shadow_light_count = 0;
	static inline int directional_shadow_size = 0;
	static inline bool directional_shadow_use_16_bits = true;
	static inline int directional_shadow_current_light = 0;

	/* Internal static helpers */
	static void _shadow_atlas_invalidate_shadow(RendererShadowAtlasShadow* p_shadow,
		RID p_atlas, ShadowAtlas* p_shadow_atlas, uint32_t p_quadrant, uint32_t p_shadow_idx);
	static bool _shadow_atlas_find_shadow(ShadowAtlas* shadow_atlas, int* p_in_quadrants,
		int p_quadrant_count, int p_current_subdiv, uint64_t p_tick, bool p_omni, int& r_quadrant,
		int& r_shadow);

public:
	LightStorage() = delete;
	LightStorage(const LightStorage&) = delete;
	LightStorage& operator=(const LightStorage&) = delete;
	~LightStorage() = delete;

	static void initialize();

	/* Light API */
	static Light* get_light(RID p_rid) { return light_owner.get_or_null(p_rid); }

	static bool owns_light(RID p_rid) { return light_owner.owns(p_rid); }

	static void _light_initialize(RID p_rid, RSE::LightType p_type);

	static RID directional_light_allocate();
	static void directional_light_initialize(RID p_rid);
	static RID omni_light_allocate();
	static void omni_light_initialize(RID p_rid);
	static RID spot_light_allocate();
	static void spot_light_initialize(RID p_rid);
	static RID area_light_allocate();
	static void area_light_initialize(RID p_rid);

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

	static void light_set_max_sdfgi_cascade(RID p_light, uint32_t p_cascade) {}

	static void light_omni_set_shadow_mode(RID p_light, RSE::LightOmniShadowMode p_mode);

	static void light_directional_set_shadow_mode(
		RID p_light, RSE::LightDirectionalShadowMode p_mode);
	static void light_directional_set_blend_splits(RID p_light, bool p_enable);
	static bool light_directional_get_blend_splits(RID p_light);
	static void light_directional_set_sky_mode(RID p_light, RSE::LightDirectionalSkyMode p_mode);
	static RSE::LightDirectionalSkyMode light_directional_get_sky_mode(RID p_light);

	static void light_area_set_size(RID p_light, const Vector2& p_size);
	static Vector2 light_area_get_size(RID p_light);

	static void light_area_set_normalize_energy(RID p_light, bool p_enabled);
	static bool light_area_get_normalize_energy(RID p_light);
	static void light_area_set_texture(RID p_light, RID p_texture);
	static RID light_area_get_texture(RID p_light);

	static RSE::LightDirectionalShadowMode light_directional_get_shadow_mode(RID p_light);
	static RSE::LightOmniShadowMode light_omni_get_shadow_mode(RID p_light);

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

	static uint32_t light_get_max_sdfgi_cascade(RID p_light) { return 0; }

	static uint64_t light_get_version(RID p_light);
	static uint32_t light_get_cull_mask(RID p_light);

	/* LIGHT INSTANCE API */

	static LightInstance* get_light_instance(RID p_rid)
	{
		return light_instance_owner.get_or_null(p_rid);
	}

	static bool owns_light_instance(RID p_rid) { return light_instance_owner.owns(p_rid); }

	static RID light_instance_create(RID p_light);
	static void light_instance_free(RID p_light_instance);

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

	_FORCE_INLINE_ static GLuint light_instance_get_shadow_texture(
		RID p_light_instance, RID p_shadow_atlas)
	{
#ifdef DEBUG_ENABLED
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		ERR_FAIL_COND_V(!li->shadow_atlases.has(p_shadow_atlas), 0);
#endif
		ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_shadow_atlas);
		ERR_FAIL_NULL_V(shadow_atlas, 0);
#ifdef DEBUG_ENABLED
		ERR_FAIL_COND_V(!tuple_get<9>(*shadow_atlas).has(p_light_instance), 0);
#endif
		uint32_t key = tuple_get<9>(*shadow_atlas)[p_light_instance];

		uint32_t quadrant = (key >> QUADRANT_SHIFT) & 0x3;
		uint32_t shadow = key & SHADOW_INDEX_MASK;

		ERR_FAIL_COND_V(shadow >= (uint32_t)tuple_get<1>(tuple_get<0>(*shadow_atlas)[quadrant]).size(), 0);

		return shadow_atlas_get_quadrant_shadow_texture(p_shadow_atlas, quadrant, shadow);
	}

	_FORCE_INLINE_ static bool light_instance_has_shadow_atlas(
		RID p_light_instance, RID p_shadow_atlas)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->shadow_atlases.has(p_shadow_atlas) : false;
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_texel_size(
		RID p_light_instance, RID p_shadow_atlas)
	{
#ifdef DEBUG_ENABLED
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		ERR_FAIL_COND_V(!li->shadow_atlases.has(p_shadow_atlas), 0);
#endif
		ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_shadow_atlas);
		ERR_FAIL_NULL_V(shadow_atlas, 0);
#ifdef DEBUG_ENABLED
		ERR_FAIL_COND_V(!tuple_get<9>(*shadow_atlas).has(p_light_instance), 0);
#endif
		uint32_t key = tuple_get<9>(*shadow_atlas)[p_light_instance];

		uint32_t quadrant = (key >> QUADRANT_SHIFT) & 0x3;
		uint32_t quadrant_size = tuple_get<3>(*shadow_atlas) >> 1;
		uint32_t shadow_size = (quadrant_size / tuple_get<0>(tuple_get<0>(*shadow_atlas)[quadrant]));

		return float(1.0) / shadow_size;
	}

	_FORCE_INLINE_ static Projection light_instance_get_shadow_camera(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? tuple_get<0>(li->shadow_transform[p_index]) : Projection();
	}

	_FORCE_INLINE_ static Transform3D light_instance_get_shadow_transform(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? tuple_get<1>(li->shadow_transform[p_index]) : Transform3D();
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_bias_scale(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? tuple_get<4>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_range(RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? tuple_get<2>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static float light_instance_get_shadow_range_begin(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? tuple_get<6>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static Vector2 light_instance_get_shadow_uv_scale(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? tuple_get<8>(li->shadow_transform[p_index]) : Vector2();
	}

	_FORCE_INLINE_ static void light_instance_set_directional_shadow_atlas_rect(
		RID p_light_instance, int p_index, const Rect2 p_atlas_rect)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		if (li) {
			tuple_get<7>(li->shadow_transform[p_index]) = p_atlas_rect;
		}
	}

	_FORCE_INLINE_ static Rect2 light_instance_get_directional_shadow_atlas_rect(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? tuple_get<7>(li->shadow_transform[p_index]) : Rect2();
	}

	_FORCE_INLINE_ static float light_instance_get_directional_shadow_split(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? tuple_get<3>(li->shadow_transform[p_index]) : 0.0f;
	}

	_FORCE_INLINE_ static float light_instance_get_directional_shadow_texel_size(
		RID p_light_instance, int p_index)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? tuple_get<5>(li->shadow_transform[p_index]) : 0.0f;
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

	_FORCE_INLINE_ static RSE::LightType light_instance_get_type(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->light_type : RSE::LIGHT_DIRECTIONAL;
	}

	_FORCE_INLINE_ static int32_t light_instance_get_gl_id(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->gl_id : -1;
	}

	_FORCE_INLINE_ static int32_t light_instance_get_shadow_id(RID p_light_instance)
	{
		LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
		return li ? li->shadow_id : -1;
	}

	/* PROBE API */

	static ReflectionProbe* get_reflection_probe(RID p_rid)
	{
		return reflection_probe_owner.get_or_null(p_rid);
	}

	static bool owns_reflection_probe(RID p_rid) { return reflection_probe_owner.owns(p_rid); }

	static RID reflection_probe_allocate();
	static void reflection_probe_initialize(RID p_rid);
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
	static float reflection_probe_get_mesh_lod_threshold(RID p_probe);

	static AABB reflection_probe_get_aabb(RID p_probe);
	static RSE::ReflectionProbeUpdateMode reflection_probe_get_update_mode(RID p_probe);
	static uint32_t reflection_probe_get_cull_mask(RID p_probe);
	static uint32_t reflection_probe_get_reflection_mask(RID p_probe);
	static Vector3 reflection_probe_get_size(RID p_probe);
	static Vector3 reflection_probe_get_origin_offset(RID p_probe);
	static float reflection_probe_get_origin_max_distance(RID p_probe);
	static bool reflection_probe_renders_shadows(RID p_probe);

	static Dependency* reflection_probe_get_dependency(RID p_probe);

	/* REFLECTION ATLAS */

	static bool owns_reflection_atlas(RID p_rid) { return reflection_atlas_owner.owns(p_rid); }

	static RID reflection_atlas_create();
	static void reflection_atlas_free(RID p_ref_atlas);
	static int reflection_atlas_get_size(RID p_ref_atlas);
	static void reflection_atlas_set_size(
		RID p_ref_atlas, int p_reflection_size, int p_reflection_count);

	/* REFLECTION PROBE INSTANCE */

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

	_FORCE_INLINE_ static RID reflection_probe_instance_get_probe(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? tuple_get<0>(*rpi) : RID();
	}

	_FORCE_INLINE_ static RID reflection_probe_instance_get_atlas(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? tuple_get<2>(*rpi) : RID();
	}

	static Transform3D reflection_probe_instance_get_transform(RID p_instance)
	{
		ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
		return rpi ? tuple_get<9>(*rpi) : Transform3D();
	}

	static GLuint reflection_probe_instance_get_texture(RID p_instance);
	static GLuint reflection_probe_instance_get_framebuffer(RID p_instance, int p_index);

	/* LIGHTMAP CAPTURE */

	static Lightmap* get_lightmap(RID p_rid) { return lightmap_owner.get_or_null(p_rid); }

	static bool owns_lightmap(RID p_rid) { return lightmap_owner.owns(p_rid); }

	static RID lightmap_allocate();
	static void lightmap_initialize(RID p_rid);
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
	static void lightmap_tap_sh_light(RID p_lightmap, const Vector3& p_point, Color* r_sh);
	static bool lightmap_is_interior(RID p_lightmap);
	static void lightmap_set_probe_capture_update_speed(float p_speed);
	static float lightmap_get_probe_capture_update_speed();

	static void lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow);
	static RSE::ShadowmaskMode lightmap_get_shadowmask_mode(RID p_lightmap);
	static void lightmap_set_shadowmask_mode(RID p_lightmap, RSE::ShadowmaskMode p_mode);

	/* LIGHTMAP INSTANCE */

	static LightmapInstance* get_lightmap_instance(RID p_rid)
	{
		return lightmap_instance_owner.get_or_null(p_rid);
	}

	static bool owns_lightmap_instance(RID p_rid) { return lightmap_instance_owner.owns(p_rid); }

	static RID lightmap_instance_create(RID p_lightmap);
	static void lightmap_instance_free(RID p_lightmap);
	static void lightmap_instance_set_transform(RID p_lightmap, const Transform3D& p_transform);

	/* SHADOW ATLAS API */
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
		return tuple_get<9>(*atlas).has(p_light_instance);
	}

	_FORCE_INLINE_ static uint32_t shadow_atlas_get_light_instance_key(
		RID p_atlas, RID p_light_instance)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, -1);
		return tuple_get<9>(*atlas)[p_light_instance];
	}

	_FORCE_INLINE_ static int shadow_atlas_get_size(RID p_atlas)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		return atlas ? tuple_get<3>(*atlas) : 0;
	}

	_FORCE_INLINE_ static GLuint shadow_atlas_get_debug_fb(RID p_atlas)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);

		if (tuple_get<8>(*atlas) != 0) {
			return tuple_get<8>(*atlas);
		}
		glGenFramebuffers(1, &tuple_get<8>(*atlas));
		glBindFramebuffer(GL_FRAMEBUFFER, tuple_get<8>(*atlas));

		if (tuple_get<7>(*atlas) == 0) {
			tuple_get<7>(*atlas) = shadow_atlas_get_debug_texture(p_atlas);
		}

		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, tuple_get<7>(*atlas));

		glFramebufferTexture2D(
			GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tuple_get<7>(*atlas), 0);

		glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);

		return tuple_get<8>(*atlas);
	}

	_FORCE_INLINE_ static GLuint shadow_atlas_get_debug_texture(RID p_atlas)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);

		if (tuple_get<7>(*atlas) != 0) {
			return tuple_get<7>(*atlas);
		}

		glGenTextures(1, &tuple_get<7>(*atlas));
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, tuple_get<7>(*atlas));

		glTexImage2D(
			GL_TEXTURE_2D, 0, GL_R8, tuple_get<3>(*atlas), tuple_get<3>(*atlas), 0, GL_RED, GL_UNSIGNED_INT, nullptr);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GL_RED);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, GL_RED);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_RED);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ONE);

		glBindTexture(GL_TEXTURE_2D, 0);

		return tuple_get<7>(*atlas);
	}

	_FORCE_INLINE_ static int shadow_atlas_get_quadrant_shadows_length(
		RID p_atlas, uint32_t p_quadrant)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, 0);
		return tuple_get<1>(tuple_get<0>(*atlas)[p_quadrant]).size();
	}

	_FORCE_INLINE_ static uint32_t shadow_atlas_get_quadrant_shadows_allocated(
		RID p_atlas, uint32_t p_quadrant)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, 0);
		return tuple_get<2>(tuple_get<0>(*atlas)[p_quadrant]).size();
	}

	_FORCE_INLINE_ static uint32_t shadow_atlas_get_quadrant_subdivision(
		RID p_atlas, uint32_t p_quadrant)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, 0);
		return tuple_get<0>(tuple_get<0>(*atlas)[p_quadrant]);
	}

	_FORCE_INLINE_ static GLuint shadow_atlas_get_quadrant_shadow_texture(
		RID p_atlas, uint32_t p_quadrant, uint32_t p_shadow)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_shadow, tuple_get<2>(tuple_get<0>(*atlas)[p_quadrant]).size(), 0);
		return tuple_get<2>(tuple_get<0>(*atlas)[p_quadrant])[p_shadow];
	}

	_FORCE_INLINE_ static GLuint shadow_atlas_get_quadrant_shadow_fb(
		RID p_atlas, uint32_t p_quadrant, uint32_t p_shadow)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_shadow, tuple_get<3>(tuple_get<0>(*atlas)[p_quadrant]).size(), 0);
		return tuple_get<3>(tuple_get<0>(*atlas)[p_quadrant])[p_shadow];
	}

	_FORCE_INLINE_ static int shadow_atlas_get_quadrant_shadow_size(
		RID p_atlas, uint32_t p_quadrant)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, 0);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, 0);
		return (tuple_get<3>(*atlas) >> 1) / tuple_get<0>(tuple_get<0>(*atlas)[p_quadrant]);
	}

	_FORCE_INLINE_ static bool shadow_atlas_get_quadrant_shadow_is_omni(
		RID p_atlas, uint32_t p_quadrant, uint32_t p_shadow)
	{
		ShadowAtlas* atlas = shadow_atlas_owner.get_or_null(p_atlas);
		ERR_FAIL_NULL_V(atlas, false);
		ERR_FAIL_UNSIGNED_INDEX_V(p_quadrant, 4, false);
		ERR_FAIL_UNSIGNED_INDEX_V(
			p_shadow, (uint32_t)tuple_get<1>(tuple_get<0>(*atlas)[p_quadrant]).size(), false);
		return tuple_get<1>(tuple_get<1>(tuple_get<0>(*atlas)[p_quadrant])[p_shadow]);
	}

	static void shadow_atlas_update(RID p_atlas);

	static void directional_shadow_atlas_set_size(int p_size, bool p_16_bits = true);
	static int get_directional_light_shadow_size(RID p_light_instance);
	static void set_directional_shadow_count(int p_count);

	static Rect2i get_directional_shadow_rect();
	static void update_directional_shadow_atlas();

	_FORCE_INLINE_ static GLuint directional_shadow_get_texture()
	{
		return directional_shadow_depth;
	}

	_FORCE_INLINE_ static int directional_shadow_get_size() { return directional_shadow_size; }

	_FORCE_INLINE_ static GLuint direction_shadow_get_fb() { return directional_shadow_fbo; }

	_FORCE_INLINE_ static void directional_shadow_increase_current_light()
	{
		directional_shadow_current_light++;
	}
};

} // namespace GLES3

#endif // GLES3_ENABLED

namespace GLES3
{

class Fog final
{
public:
	Fog() = delete;
	~Fog() = delete;
	Fog(const Fog&) = delete;
	Fog& operator=(const Fog&) = delete;

	static void initialize();
	static void finalize();
	static bool is_initialized();
	static bool free(RID p_rid);

	/* FOG VOLUMES */

	static bool owns_fog_volume(RID p_rid);
	static RID fog_volume_allocate();
	static void fog_volume_initialize(RID p_rid);
	static void fog_volume_free(RID p_rid);
	static void fog_volume_set_shape(RID p_fog_volume, RSE::FogVolumeShape p_shape);
	static void fog_volume_set_size(RID p_fog_volume, const Vector3& p_size);
	static void fog_volume_set_material(RID p_fog_volume, RID p_material);
	static AABB fog_volume_get_aabb(RID p_fog_volume);
	static RSE::FogVolumeShape fog_volume_get_shape(RID p_fog_volume);
};

class GI final
{
public:
	GI() = delete;
	~GI() = delete;
	GI(const GI&) = delete;
	GI& operator=(const GI&) = delete;

	static void initialize();
	static void finalize();
	static bool is_initialized();
	static bool free(RID p_rid);

	/* VOXEL GI STUBS */
	static bool owns_voxel_gi(RID p_rid);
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

	/* SDFGI STUBS */
	static void sdfgi_reset();
};

} // namespace GLES3

class RenderSceneBuffersGLES3;

enum RenderListType
{
	RENDER_LIST_OPAQUE,	   // used for opaque objects
	RENDER_LIST_ALPHA,	   // used for transparent objects
	RENDER_LIST_SECONDARY, // used for shadows and other objects
	RENDER_LIST_MAX
};

enum PassMode
{
	PASS_MODE_COLOR,
	PASS_MODE_COLOR_TRANSPARENT,
	PASS_MODE_SHADOW,
	PASS_MODE_DEPTH,
	PASS_MODE_MATERIAL,
	PASS_MODE_MOTION_VECTORS,
};

// These should share as much as possible with SkyUniform Location
enum SceneUniformLocation
{
	SCENE_TONEMAP_UNIFORM_LOCATION,
	SCENE_GLOBALS_UNIFORM_LOCATION,
	SCENE_DATA_UNIFORM_LOCATION,
	SCENE_MATERIAL_UNIFORM_LOCATION,
	SCENE_EMPTY1, // Unused, put here to avoid conflicts with
				  // SKY_DIRECTIONAL_LIGHT_UNIFORM_LOCATION.
	SCENE_OMNILIGHT_UNIFORM_LOCATION,
	SCENE_SPOTLIGHT_UNIFORM_LOCATION,
	SCENE_AREALIGHT_UNIFORM_LOCATION,
	SCENE_DIRECTIONAL_LIGHT_UNIFORM_LOCATION,
	SCENE_MULTIVIEW_UNIFORM_LOCATION,
	SCENE_POSITIONAL_SHADOW_UNIFORM_LOCATION,
	SCENE_DIRECTIONAL_SHADOW_UNIFORM_LOCATION,
	SCENE_EMPTY2, // Unused, put here to avoid conflicts with SKY_MULTIVIEW_UNIFORM_LOCATION.
	SCENE_PREV_DATA_UNIFORM_LOCATION,
	SCENE_PREV_MULTIVIEW_UNIFORM_LOCATION,
};

enum SkyUniformLocation
{
	SKY_TONEMAP_UNIFORM_LOCATION,
	SKY_GLOBALS_UNIFORM_LOCATION,
	SKY_EMPTY1, // Unused, put here to avoid conflicts with SCENE_DATA_UNIFORM_LOCATION.
	SKY_MATERIAL_UNIFORM_LOCATION,
	SKY_DIRECTIONAL_LIGHT_UNIFORM_LOCATION,
	SKY_EMPTY2, // Unused, put here to avoid conflicts with SCENE_OMNILIGHT_UNIFORM_LOCATION.
	SKY_EMPTY3, // Unused, put here to avoid conflicts with SCENE_SPOTLIGHT_UNIFORM_LOCATION.
	SKY_EMPTY4, // Unused, put here to avoid conflicts with SCENE_AREALIGHT_UNIFORM_LOCATION.
	SKY_EMPTY5, // Unused, put here to avoid conflicts with
				// SCENE_DIRECTIONAL_LIGHT_UNIFORM_LOCATION.
	SKY_EMPTY6, // Unused, put here to avoid conflicts with SCENE_MULTIVIEW_UNIFORM_LOCATION.
	SKY_EMPTY7, // Unused, put here to avoid conflicts with
				// SCENE_POSITIONAL_SHADOW_UNIFORM_LOCATION.
	SKY_EMPTY8, // Unused, put here to avoid conflicts with
				// SCENE_DIRECTIONAL_SHADOW_UNIFORM_LOCATION.
	SKY_MULTIVIEW_UNIFORM_LOCATION,
	SKY_EMPTY9,	 // Unused, put here to avoid conflicts with SCENE_PREV_DATA_UNIFORM_LOCATION.
	SKY_EMPTY10, // Unused, put here to avoid conflicts with SCENE_PREV_MULTIVIEW_UNIFORM_LOCATION.
};

using RenderDataGLES3 = FlatTuple<Ref<RenderSceneBuffersGLES3>, bool, Rect2i, Transform3D, Transform3D, Projection, bool, uint32_t, Transform3D, uint32_t, FixedArray<Vector3, RendererSceneRender::MAX_RENDER_VIEWS>, FixedArray<Projection, RendererSceneRender::MAX_RENDER_VIEWS>, float, float, const PagedArray<RenderGeometryInstance*>*, const PagedArray<RID>*, const PagedArray<RID>*, RID, RID, RID, RID, int, float, float, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, float, RenderingServerTypes::RenderInfo*, const RendererSceneRender::RenderShadowData*, int>;
inline RenderDataGLES3 make_render_data_gles3()
{
	return RenderDataGLES3(Ref<RenderSceneBuffersGLES3>(), false, Rect2i(), Transform3D(), Transform3D(), Projection(), false, 0xFFFFFFFF, Transform3D(), 1, FixedArray<Vector3, RendererSceneRender::MAX_RENDER_VIEWS>{}, FixedArray<Projection, RendererSceneRender::MAX_RENDER_VIEWS>{}, 0.0f, 0.0f, nullptr, nullptr, nullptr, RID(), RID(), RID(), RID(), 0, 0.0f, 0.0f, 0, 0, 0, 0, 0, 1.0f, nullptr, nullptr, 0);
}

class RasterizerCanvasGLES3;

class RasterizerSceneGLES3 : public RendererSceneRender
{
private:
	RSE::ViewportDebugDraw debug_draw = RSE::VIEWPORT_DEBUG_DRAW_DISABLED;
	static inline uint64_t scene_pass = 0;


	RID scene_globals_shader_default_version;
	RID scene_globals_default_material;
	RID scene_globals_default_shader;
	RID scene_globals_overdraw_material;
	RID scene_globals_overdraw_shader;

	GLES3::MaterialData* default_material_data_ptr = nullptr;
	GLES3::MaterialData* overdraw_material_data_ptr = nullptr;

	RID gles_ltc_lut1_texture;
	RID gles_ltc_lut2_texture;

	/* LIGHT INSTANCE */

	struct LightData
	{
		float position[3];
		float inv_radius;

		float direction[3]; // Only used by SpotLight
		float size;

		float color[3];
		float attenuation;

		float inv_spot_attenuation;
		float cos_spot_angle;
		float specular_amount;
		float shadow_opacity;

		float pad[3];
		uint32_t bake_mode;

		float area_width[4]; // 4th is padding
		float area_height[4];
	};

	static_assert(sizeof(LightData) % 16 == 0, "LightData size must be a multiple of 16 bytes");

	struct DirectionalLightData
	{
		float direction[3];
		float energy;

		float color[3];
		float size;

		uint32_t enabled : 1; // For use by SkyShaders
		uint32_t bake_mode : 2;
		float shadow_opacity;
		float specular;
		uint32_t mask;
	};

	static_assert(sizeof(DirectionalLightData) % 16 == 0,
		"DirectionalLightData size must be a multiple of 16 bytes");

	struct ShadowData
	{
		float shadow_matrix[16];

		float light_position[3];
		float shadow_normal_bias;

		float pad[3];
		float shadow_atlas_pixel_size;
	};

	static_assert(sizeof(ShadowData) % 16 == 0, "ShadowData size must be a multiple of 16 bytes");

	struct DirectionalShadowData
	{
		float direction[3];
		float shadow_atlas_pixel_size;
		float shadow_normal_bias[4];
		float shadow_split_offsets[4];
		float shadow_matrices[4][16];
		float fade_from;
		float fade_to;
		uint32_t blend_splits; // Not exposed to the shader.
		uint32_t pad;
	};

	static_assert(sizeof(DirectionalShadowData) % 16 == 0,
		"DirectionalShadowData size must be a multiple of 16 bytes");

	class GeometryInstanceGLES3;

	// Cached data for drawing surfaces
	struct GeometryInstanceSurface
	{
		enum
		{
			FLAG_PASS_DEPTH = 1,
			FLAG_PASS_OPAQUE = 2,
			FLAG_PASS_ALPHA = 4,
			FLAG_PASS_SHADOW = 8,
			FLAG_USES_SHARED_SHADOW_MATERIAL = 128,
			FLAG_USES_SCREEN_TEXTURE = 2048,
			FLAG_USES_DEPTH_TEXTURE = 4096,
			FLAG_USES_NORMAL_TEXTURE = 8192,
			FLAG_USES_DOUBLE_SIDED_SHADOWS = 16384,
			FLAG_USES_STENCIL = 32768,
		};

		uint64_t sort_keys[2];
		static _FORCE_INLINE_ void _sk_set(uint64_t& r_k, uint32_t p_shift, uint64_t p_mask, uint64_t p_v)
		{
			r_k = (r_k & ~(p_mask << p_shift)) | ((p_v & p_mask) << p_shift);
		}
		_FORCE_INLINE_ uint32_t sort_priority() const { return uint32_t(sort_keys[1] >> 56); }
		_FORCE_INLINE_ void set_sort_surface_index(uint64_t v) { _sk_set(sort_keys[0], 8, 0xFFULL, v); }
		_FORCE_INLINE_ void set_sort_geometry_id(uint64_t v) { _sk_set(sort_keys[0], 16, 0xFFFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_material_id_low(uint64_t v) { _sk_set(sort_keys[0], 48, 0xFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_material_id_hi(uint64_t v) { _sk_set(sort_keys[1], 0, 0xFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_shader_id(uint64_t v) { _sk_set(sort_keys[1], 16, 0xFFFFFFFFULL, v); }
		_FORCE_INLINE_ void set_sort_depth_layer(uint64_t v) { _sk_set(sort_keys[1], 52, 0xFULL, v); }
		_FORCE_INLINE_ void set_sort_priority(uint64_t v) { _sk_set(sort_keys[1], 56, 0xFFULL, v); }

		RSE::PrimitiveType primitive = RSE::PRIMITIVE_MAX;
		uint32_t flags = 0;
		uint32_t surface_index = 0;
		uint32_t lod_index = 0;
		uint32_t index_count = 0;
		int32_t light_pass_index = -1;
		bool finished_base_pass = false;

		void* surface = nullptr;
		GLES3::ShaderData* shader = nullptr;
		GLES3::MaterialData* material = nullptr;

		void* surface_shadow = nullptr;
		GLES3::ShaderData* shader_shadow = nullptr;
		GLES3::MaterialData* material_shadow = nullptr;

		GeometryInstanceSurface* next = nullptr;
		GeometryInstanceGLES3* owner = nullptr;
	};

	using GeometryInstanceLightmapSH = RendererSceneRenderImplementation::RendererGeometryInstanceLightmapSH;

	class GeometryInstanceGLES3 : public RenderGeometryInstance
	{
	public:
		// used during rendering
		bool store_transform_cache = true;

		// Used for generating motion vectors.
		Transform3D prev_transform;
		bool is_prev_transform_stored = false;

		int32_t instance_count = 0;

		bool can_sdfgi = false;
		bool using_projectors = false;
		bool using_softshadows = false;

		using LightPass = Pair<Pair<int32_t, int32_t>, Pair<RID, bool>>;

		LocalVector<LightPass> light_passes;

		uint32_t paired_omni_light_count = 0;
		uint32_t paired_spot_light_count = 0;
		uint32_t paired_area_light_count = 0;
		LocalVector<RID> paired_omni_lights;
		LocalVector<RID> paired_spot_lights;
		LocalVector<RID> paired_area_lights;
		LocalVector<uint32_t> omni_light_gl_cache;
		LocalVector<uint32_t> spot_light_gl_cache;
		LocalVector<uint32_t> area_light_gl_cache;

		LocalVector<RID> paired_reflection_probes;
		LocalVector<RID> reflection_probe_rid_cache;
		LocalVector<Transform3D> reflection_probes_local_transform_cache;

		RID lightmap_instance;
		Rect2 lightmap_uv_scale;
		uint32_t lightmap_slice_index;
		GeometryInstanceLightmapSH* lightmap_sh = nullptr;

		// Used during setup.
		RasterizerSceneGLES3* scene_owner = nullptr;
		GeometryInstanceSurface* surface_caches = nullptr;
		SelfList<GeometryInstanceGLES3> dirty_list_element;

		GeometryInstanceGLES3() : dirty_list_element(this) {}

		virtual void _mark_dirty() override;
		virtual void set_use_lightmap(RID p_lightmap_instance, const Rect2& p_lightmap_uv_scale,
			int p_lightmap_slice_index) override;
		virtual void set_lightmap_capture(const Color* p_sh9) override;

		virtual void clear_light_instances() override;
		virtual void pair_light_instance(
			const RID p_light_instance, RSE::LightType light_type, uint32_t placement_idx) override;
		virtual void pair_reflection_probe_instances(const RID* p_reflection_probe_instances,
			uint32_t p_reflection_probe_instance_count) override;

		virtual void pair_decal_instances(
			const RID* p_decal_instances, uint32_t p_decal_instance_count) override
		{
		}

		virtual void pair_voxel_gi_instances(
			const RID* p_voxel_gi_instances, uint32_t p_voxel_gi_instance_count) override
		{
		}

		virtual void set_softshadow_projector_pairing(bool p_softshadow, bool p_projector) override
		{
		}
	};

	virtual uint32_t get_max_lights_total() override;
	virtual uint32_t get_max_lights_per_mesh() override;

	enum
	{
		INSTANCE_DATA_FLAGS_DYNAMIC = 1 << 3,
		INSTANCE_DATA_FLAGS_NON_UNIFORM_SCALE = 1 << 4,
		INSTANCE_DATA_FLAG_USE_GI_BUFFERS = 1 << 5,
		INSTANCE_DATA_FLAG_USE_LIGHTMAP_CAPTURE = 1 << 7,
		INSTANCE_DATA_FLAG_USE_LIGHTMAP = 1 << 8,
		INSTANCE_DATA_FLAG_USE_SH_LIGHTMAP = 1 << 9,
		INSTANCE_DATA_FLAG_USE_VOXEL_GI = 1 << 10,
		INSTANCE_DATA_FLAG_PARTICLES = 1 << 11,
		INSTANCE_DATA_FLAG_MULTIMESH = 1 << 12,
		INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D = 1 << 13,
		INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR = 1 << 14,
		INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA = 1 << 15,
	};

	static void _geometry_instance_dependency_changed(
		Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker);
	static void _geometry_instance_dependency_deleted(
		const RID& p_dependency, DependencyTracker* p_tracker);

	SelfList<GeometryInstanceGLES3>::List geometry_instance_dirty_list;

	// Use PagedAllocator instead of RID to maximize performance
	PagedAllocator<GeometryInstanceGLES3> geometry_instance_alloc;
	PagedAllocator<GeometryInstanceSurface> geometry_instance_surface_alloc;

	void _geometry_instance_add_surface_with_material(GeometryInstanceGLES3* ginstance,
		uint32_t p_surface, GLES3::MaterialData* p_material, uint32_t p_material_id,
		uint32_t p_shader_id, RID p_mesh);
	void _geometry_instance_add_surface_with_material_chain(GeometryInstanceGLES3* ginstance,
		uint32_t p_surface, GLES3::MaterialData* p_material, RID p_mat_src, RID p_mesh);
	void _geometry_instance_add_surface(
		GeometryInstanceGLES3* ginstance, uint32_t p_surface, RID p_material, RID p_mesh);
	void _geometry_instance_update(RenderGeometryInstance* p_geometry_instance);
	void _update_dirty_geometry_instances();

	struct SceneState
	{
		struct UBO
		{
			float projection_matrix[16];
			float inv_projection_matrix[16];
			float inv_view_matrix[16];
			float view_matrix[16];

			float main_cam_inv_view_matrix[16];

			float viewport_size[2];
			float screen_pixel_size[2];

			float ambient_light_color_energy[4];

			float ambient_color_sky_mix;
			uint32_t directional_shadow_count;
			float emissive_exposure_normalization;
			uint32_t use_ambient_light = 0;

			uint32_t use_ambient_cubemap = 0;
			uint32_t use_reflection_cubemap = 0;
			float fog_aerial_perspective;
			float time;

			float radiance_inverse_xform[12];

			uint32_t directional_light_count;
			float z_far;
			float z_near;
			float IBL_exposure_normalization;

			uint32_t fog_enabled;
			uint32_t fog_mode;
			float fog_density;
			float fog_height;

			float fog_height_density;
			float fog_depth_curve;
			float fog_sun_scatter;
			float fog_depth_begin;

			float fog_light_color[3];
			float fog_depth_end;

			float shadow_bias;
			float luminance_multiplier;
			uint32_t camera_visible_layers;
			bool pancake_shadows;
		};

		static_assert(sizeof(UBO) % 16 == 0, "Scene UBO size must be a multiple of 16 bytes");
		static_assert(sizeof(UBO) < 16384, "Scene UBO size must be 16384 bytes or smaller");

		struct MultiviewUBO
		{
			float projection_matrix_view[RendererSceneRender::MAX_RENDER_VIEWS][16];
			float inv_projection_matrix_view[RendererSceneRender::MAX_RENDER_VIEWS][16];
			float eye_offset[RendererSceneRender::MAX_RENDER_VIEWS][4];
		};

		static_assert(
			sizeof(MultiviewUBO) % 16 == 0, "Multiview UBO size must be a multiple of 16 bytes");
		static_assert(
			sizeof(MultiviewUBO) < 16384, "MultiviewUBO size must be 16384 bytes or smaller");

		struct TonemapUBO
		{
			float exposure = 1.0;
			int32_t tonemapper = 0;
			int32_t pad = 0;
			int32_t pad2 = 0;
			float tonemapper_params[4] = {0.0, 0.0, 0.0, 0.0};
			float brightness = 1.0;
			float contrast = 1.0;
			float saturation = 1.0;
			int32_t pad3 = 0;
		};

		static_assert(
			sizeof(TonemapUBO) % 16 == 0, "Tonemap UBO size must be a multiple of 16 bytes");

		UBO data;
		UBO prev_data;
		GLuint ubo_buffer = 0;
		GLuint prev_ubo_buffer = 0;
		MultiviewUBO multiview_data;
		MultiviewUBO prev_multiview_data;
		GLuint multiview_buffer = 0;
		GLuint prev_multiview_buffer = 0;
		GLuint tonemap_buffer = 0;

		int prev_data_state = 0; // 0 = Motion vectors not used, 1 = use data (first frame only), 2
								 // = use previous data

		bool used_depth_prepass = false;

		GLES3::ShaderData::BlendMode current_blend_mode =
			GLES3::ShaderData::BLEND_MODE_MIX;
		RSE::CullMode cull_mode = RSE::CULL_MODE_BACK;
		GLenum current_depth_function = GL_GEQUAL;

		bool current_blend_enabled = false;
		bool current_depth_draw_enabled = false;
		bool current_depth_test_enabled = false;
		bool current_scissor_test_enabled = false;

		void reset_gl_state()
		{
			glDisable(GL_BLEND);
			current_blend_enabled = false;

			glDisable(GL_SCISSOR_TEST);
			current_scissor_test_enabled = false;

			glCullFace(GL_BACK);
			glEnable(GL_CULL_FACE);
			cull_mode = RSE::CULL_MODE_BACK;

			glDepthMask(GL_FALSE);
			current_depth_draw_enabled = false;
			glDisable(GL_DEPTH_TEST);
			current_depth_test_enabled = false;

			glDepthFunc(GL_GEQUAL);
			current_depth_function = GL_GEQUAL;

			glDisable(GL_STENCIL_TEST);
			current_stencil_test_enabled = false;
			glStencilMask(255);
			current_stencil_write_mask = 255;
			glStencilFunc(GL_ALWAYS, 0, 255);
			current_stencil_compare = GL_ALWAYS;
			current_stencil_reference = 0;
			current_stencil_compare_mask = 255;
		}

		void set_gl_cull_mode(RSE::CullMode p_mode)
		{
			if (cull_mode != p_mode) {
				if (p_mode == RSE::CULL_MODE_DISABLED) {
					glDisable(GL_CULL_FACE);
				}
				else {
					if (cull_mode == RSE::CULL_MODE_DISABLED) {
						// Last time was disabled, so enable and set proper face.
						glEnable(GL_CULL_FACE);
					}
					glCullFace(p_mode == RSE::CULL_MODE_FRONT ? GL_FRONT : GL_BACK);
				}
				cull_mode = p_mode;
			}
		}

		void enable_gl_blend(bool p_enabled)
		{
			if (current_blend_enabled != p_enabled) {
				if (p_enabled) {
					glEnable(GL_BLEND);
				}
				else {
					glDisable(GL_BLEND);
				}
				current_blend_enabled = p_enabled;
			}
		}

		void enable_gl_scissor_test(bool p_enabled)
		{
			if (current_scissor_test_enabled != p_enabled) {
				if (p_enabled) {
					glEnable(GL_SCISSOR_TEST);
				}
				else {
					glDisable(GL_SCISSOR_TEST);
				}
				current_scissor_test_enabled = p_enabled;
			}
		}

		void enable_gl_depth_draw(bool p_enabled)
		{
			if (current_depth_draw_enabled != p_enabled) {
				glDepthMask(p_enabled ? GL_TRUE : GL_FALSE);
				current_depth_draw_enabled = p_enabled;
			}
		}

		void enable_gl_depth_test(bool p_enabled)
		{
			if (current_depth_test_enabled != p_enabled) {
				if (p_enabled) {
					glEnable(GL_DEPTH_TEST);
				}
				else {
					glDisable(GL_DEPTH_TEST);
				}
				current_depth_test_enabled = p_enabled;
			}
		}

		void set_gl_depth_func(GLenum p_depth_func)
		{
			if (current_depth_function != p_depth_func) {
				glDepthFunc(p_depth_func);
				current_depth_function = p_depth_func;
			}
		}

		void enable_gl_stencil_test(bool p_enabled)
		{
			if (current_stencil_test_enabled != p_enabled) {
				if (p_enabled) {
					glEnable(GL_STENCIL_TEST);
				}
				else {
					glDisable(GL_STENCIL_TEST);
				}
				current_stencil_test_enabled = p_enabled;
			}
		}

		void set_gl_stencil_func(GLenum p_compare, GLint p_reference, GLenum p_compare_mask)
		{
			if (current_stencil_compare != p_compare || current_stencil_reference != p_reference ||
				current_stencil_compare_mask != p_compare_mask) {
				glStencilFunc(p_compare, p_reference, p_compare_mask);
				current_stencil_compare = p_compare;
				current_stencil_reference = p_reference;
				current_stencil_compare_mask = p_compare_mask;
			}
		}

		void set_gl_stencil_write_mask(GLuint p_mask)
		{
			if (current_stencil_write_mask != p_mask) {
				glStencilMask(p_mask);
				current_stencil_write_mask = p_mask;
			}
		}

		void set_gl_stencil_op(GLenum p_op_fail, GLenum p_op_dpfail, GLenum p_op_dppass)
		{
			if (current_stencil_op_fail != p_op_fail || current_stencil_op_dpfail != p_op_dpfail ||
				current_stencil_op_dppass != p_op_dppass) {
				glStencilOp(p_op_fail, p_op_dpfail, p_op_dppass);
				current_stencil_op_fail = p_op_fail;
				current_stencil_op_dpfail = p_op_dpfail;
				current_stencil_op_dppass = p_op_dppass;
			}
		}

		GLenum current_stencil_compare = GL_ALWAYS;
		GLuint current_stencil_compare_mask = 255;
		GLuint current_stencil_write_mask = 255;
		GLint current_stencil_reference = 0;
		GLenum current_stencil_op_fail = GL_KEEP;
		GLenum current_stencil_op_dpfail = GL_KEEP;
		GLenum current_stencil_op_dppass = GL_KEEP;
		bool current_stencil_test_enabled = false;

		bool texscreen_copied = false;
		bool used_screen_texture = false;
		bool used_normal_texture = false;
		bool used_depth_texture = false;
		bool used_opaque_stencil = false;

		LightData* omni_lights = nullptr;
		LightData* spot_lights = nullptr;
		LightData* area_lights = nullptr;
		ShadowData* positional_shadows = nullptr;

		InstanceSort<GLES3::LightInstance>* omni_light_sort;
		InstanceSort<GLES3::LightInstance>* spot_light_sort;
		InstanceSort<GLES3::LightInstance>* area_light_sort;
		GLuint omni_light_buffer = 0;
		GLuint spot_light_buffer = 0;
		GLuint area_light_buffer = 0;
		GLuint positional_shadow_buffer = 0;
		uint32_t omni_light_count = 0;
		uint32_t spot_light_count = 0;
		uint32_t area_light_count = 0;
		RSE::ShadowQuality positional_shadow_quality = RSE::ShadowQuality::SHADOW_QUALITY_SOFT_LOW;

		DirectionalLightData* directional_lights = nullptr;
		GLuint directional_light_buffer = 0;
		DirectionalShadowData* directional_shadows = nullptr;
		GLuint directional_shadow_buffer = 0;
		RSE::ShadowQuality directional_shadow_quality = RSE::ShadowQuality::SHADOW_QUALITY_SOFT_LOW;
	} scene_state;

	using RenderListParameters = FlatTuple<GeometryInstanceSurface**, int, bool, uint64_t, bool, Vector2>;
	static inline RenderListParameters make_render_list_params(GeometryInstanceSurface** p_elements, int p_element_count,
		bool p_reverse_cull, uint64_t p_spec_constant_base_flags,
		bool p_force_wireframe = false, Vector2 p_uv_offset = Vector2())
	{
		return RenderListParameters(p_elements, p_element_count, p_reverse_cull, p_spec_constant_base_flags, p_force_wireframe, p_uv_offset);
	}

	using RenderList = SceneRenderList<GeometryInstanceSurface>;

	RenderList render_list[RENDER_LIST_MAX];

	void _update_scene_ubo(GLuint& p_ubo_buffer, GLuint p_index, uint32_t p_size,
		const void* p_source_data, String p_name = "");

	void _setup_lights(const RenderDataGLES3* p_render_data, bool p_using_shadows,
		uint32_t& r_directional_light_count, uint32_t& r_omni_light_count,
		uint32_t& r_spot_light_count, uint32_t& r_area_light_count,
		uint32_t& r_directional_shadow_count);
	void _setup_environment(const RenderDataGLES3* p_render_data, bool p_no_fog,
		const Size2i& p_screen_size, bool p_flip_y, const Color& p_default_bg_color,
		bool p_pancake_shadows, float p_shadow_bias = 0.0);
	void _fill_render_list(RenderListType p_render_list, const RenderDataGLES3* p_render_data,
		PassMode p_pass_mode, bool p_append = false);
	void _render_shadows(
		const RenderDataGLES3* p_render_data, const Size2i& p_viewport_size = Size2i(1, 1));
	void _render_shadow_pass(RID p_light, RID p_shadow_atlas, int p_pass,
		const PagedArray<RenderGeometryInstance*>& p_instances, float p_lod_distance_multiplier = 0,
		float p_screen_mesh_lod_threshold = 0.0,
		RenderingServerTypes::RenderInfo* p_render_info = nullptr,
		const Size2i& p_viewport_size = Size2i(1, 1),
		const Transform3D& p_main_cam_transform = Transform3D());
	void _render_post_processing(const RenderDataGLES3* p_render_data);

	template <PassMode p_pass_mode>
	_FORCE_INLINE_ void _render_list_template(RenderListParameters* p_params,
		const RenderDataGLES3* p_render_data, uint32_t p_from_element, uint32_t p_to_element,
		bool p_alpha_pass = false);

	_FORCE_INLINE_ uint32_t _indices_to_primitives(
		RSE::PrimitiveType p_primitive, uint32_t p_indices) const;

protected:
	double time;
	double time_step = 0;

	bool screen_space_roughness_limiter = false;
	float screen_space_roughness_limiter_amount = 0.25;
	float screen_space_roughness_limiter_limit = 0.18;

	void _render_buffers_debug_draw(
		Ref<RenderSceneBuffersGLES3> p_render_buffers, RID p_shadow_atlas, GLuint p_fbo);

	bool use_physical_light_units = false;

	/* Environment */

	RSE::EnvironmentSSAOQuality ssao_quality = RSE::ENV_SSAO_QUALITY_MEDIUM;
	bool ssao_half_size = false;
	float ssao_adaptive_target = 0.5;
	int ssao_blur_passes = 2;
	float ssao_fadeout_from = 50.0;
	float ssao_fadeout_to = 300.0;

	bool glow_bicubic_upscale = false;

	bool lightmap_bicubic_upscale = false;

	/* Sky */

	float sky_globals_fog_aerial_perspective = 0.0;
	Color sky_globals_fog_light_color;
	float sky_globals_fog_sun_scatter = 0.0;
	bool sky_globals_fog_enabled = false;
	float sky_globals_fog_density = 0.0;
	float sky_globals_z_far = 0.0;
	uint32_t sky_globals_directional_light_count = 0;
	DirectionalLightData* sky_globals_directional_lights = nullptr;
	DirectionalLightData* sky_globals_last_frame_directional_lights = nullptr;
	uint32_t sky_globals_last_frame_directional_light_count = 0;
	GLuint sky_globals_directional_light_buffer = 0;
	RID sky_globals_shader_default_version;
	RID sky_globals_default_material;
	RID sky_globals_default_shader;
	RID sky_globals_fog_material;
	RID sky_globals_fog_shader;
	GLuint sky_globals_screen_triangle = 0;
	GLuint sky_globals_screen_triangle_array = 0;
	uint32_t sky_globals_max_directional_lights = 4;
	uint32_t sky_globals_roughness_layers = 8;

	struct Sky
	{
		// Screen Buffers
		GLuint half_res_pass = 0;
		GLuint half_res_framebuffer = 0;
		GLuint quarter_res_pass = 0;
		GLuint quarter_res_framebuffer = 0;
		Size2i screen_size = Size2i(0, 0);

		// Radiance Cubemap
		GLuint radiance = 0;
		GLuint radiance_framebuffer = 0;
		GLuint raw_radiance = 0;

		RID material;
		GLuint uniform_buffer;

		int radiance_size = 256;
		int mipmap_count = 1;

		RSE::SkyMode mode = RSE::SKY_MODE_AUTOMATIC;
		RSE::SkyMode internal_mode = RSE::SKY_MODE_INCREMENTAL; // When using SKY_MODE_AUTOMATIC,
																// this is the mode used internally.

		// ReflectionData reflection;
		bool reflection_dirty = false;
		bool dirty = false;
		int processing_layer = 0;
		Sky* dirty_list = nullptr;
		float baked_exposure = 1.0;

		// State to track when radiance cubemap needs updating
		GLES3::MaterialData* prev_material = nullptr;
		Vector3 prev_position = Vector3(0.0, 0.0, 0.0);
		float prev_time = 0.0f;
		float prev_fog_aerial_perspective = 0.0;
		Color prev_fog_light_color;
		float prev_fog_sun_scatter = 0.0;
		bool prev_fog_enabled = false;
		float prev_fog_density = 0.0;
		float prev_fog_sky_affect = 0.0;
		float prev_fog_light_energy = 0.0;
	};

	Sky* dirty_sky_list = nullptr;
	mutable RID_Owner<Sky, true> sky_owner;

	GLES3::MaterialData* _get_sky_material_data(RID p_env);
	void _setup_sky(const RenderDataGLES3* p_render_data, const PagedArray<RID>& p_lights,
		const Projection& p_projection, const Transform3D& p_transform, const Size2i p_screen_size);
	void _invalidate_sky(Sky* p_sky);
	void _update_dirty_skys();
	void _update_sky_radiance(RID p_env, const Projection& p_projection,
		const Transform3D& p_transform, float p_sky_energy_multiplier);
	void _draw_sky(RID p_env, const Projection& p_projection, const Transform3D& p_transform,
		float p_sky_energy_multiplier, float p_luminance_multiplier, bool p_use_multiview,
		bool p_flip_y, bool p_apply_color_adjustments_in_post);
	void _free_sky_data(Sky* p_sky);

	// Needed for a single argument calls (material and uv2).
	PagedArrayPool<RenderGeometryInstance*> cull_argument_pool;
	PagedArray<RenderGeometryInstance*> cull_argument;

public:
	RasterizerCanvasGLES3* canvas = nullptr;

	RenderGeometryInstance* geometry_instance_create(RID p_base) override;
	void geometry_instance_free(RenderGeometryInstance* p_geometry_instance) override;

	uint32_t geometry_instance_get_pair_mask() override;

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

	RID sky_allocate() override;
	void sky_initialize(RID p_rid) override;
	void sky_set_radiance_size(RID p_sky, int p_radiance_size) override;
	void sky_set_mode(RID p_sky, RSE::SkyMode p_mode) override;
	void sky_set_material(RID p_sky, RID p_material) override;
	Ref<Image> sky_bake_panorama(
		RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size) override;
	float sky_get_baked_exposure(RID p_sky) const;

	/* ENVIRONMENT API */

	void environment_glow_set_use_bicubic_upscale(bool p_enable) override;

	void environment_set_ssr_half_size(bool p_half_size) override;
	void environment_set_ssr_roughness_quality(
		RSE::EnvironmentSSRRoughnessQuality p_quality) override;

	void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality, bool p_half_size,
		float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to) override;

	void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality, bool p_half_size,
		float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to) override;

	void environment_set_sdfgi_ray_count(RSE::EnvironmentSDFGIRayCount p_ray_count) override;
	void environment_set_sdfgi_frames_to_converge(
		RSE::EnvironmentSDFGIFramesToConverge p_frames) override;
	void environment_set_sdfgi_frames_to_update_light(
		RSE::EnvironmentSDFGIFramesToUpdateLight p_update) override;

	void environment_set_volumetric_fog_volume_size(int p_size, int p_depth) override;
	void environment_set_volumetric_fog_filter_active(bool p_enable) override;

	Ref<Image> environment_bake_panorama(
		RID p_env, bool p_bake_irradiance, const Size2i& p_size) override;

	_FORCE_INLINE_ bool is_using_physical_light_units() { return use_physical_light_units; }

	void positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality) override;
	void directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality) override;

	RID fog_volume_instance_create(RID p_fog_volume) override;
	void fog_volume_instance_set_transform(
		RID p_fog_volume_instance, const Transform3D& p_transform) override;
	void fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active) override;
	RID fog_volume_instance_get_volume(RID p_fog_volume_instance) const override;
	Vector3 fog_volume_instance_get_position(RID p_fog_volume_instance) const override;

	RID voxel_gi_instance_create(RID p_voxel_gi) override;
	void voxel_gi_instance_set_transform_to_data(RID p_probe, const Transform3D& p_xform) override;
	bool voxel_gi_needs_update(RID p_probe) const override;
	void voxel_gi_update(RID p_probe, bool p_update_light_instances,
		const Vector<RID>& p_light_instances,
		const PagedArray<RenderGeometryInstance*>& p_dynamic_objects) override;

	void voxel_gi_set_quality(RSE::VoxelGIQuality) override;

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
		RenderingServerTypes::RenderInfo* r_render_info = nullptr) override;
	void render_material(const Transform3D& p_cam_transform, const Projection& p_cam_projection,
		bool p_cam_orthogonal, const PagedArray<RenderGeometryInstance*>& p_instances,
		RID p_framebuffer, const Rect2i& p_region) override;
	void render_particle_collider_heightfield(RID p_collider, const Transform3D& p_transform,
		const PagedArray<RenderGeometryInstance*>& p_instances) override;

	void set_scene_pass(uint64_t p_pass) override { scene_pass = p_pass; }

	static _FORCE_INLINE_ uint64_t get_scene_pass() { return scene_pass; }

	void set_time(double p_time, double p_step) override;
	void set_debug_draw_mode(RSE::ViewportDebugDraw p_debug_draw) override;

	_FORCE_INLINE_ RSE::ViewportDebugDraw get_debug_draw_mode() const { return debug_draw; }

	Ref<RenderSceneBuffers> render_buffers_create() override;
	void gi_set_use_half_resolution(bool p_enable) override;

	void screen_space_roughness_limiter_set_active(
		bool p_enable, float p_amount, float p_curve) override;
	bool screen_space_roughness_limiter_is_active() const;

	void sub_surface_scattering_set_quality(RSE::SubSurfaceScatteringQuality p_quality) override;
	void sub_surface_scattering_set_scale(float p_scale, float p_depth_scale) override;

	void _render_uv2(const PagedArray<RenderGeometryInstance*>& p_instances, GLuint p_framebuffer,
		const Rect2i& p_region);

	bool free(RID p_rid) override;
	void update() override;
	void sdfgi_set_debug_probe_select(const Vector3& p_position, const Vector3& p_dir) override;

	void decals_set_filter(RSE::DecalFilter p_filter) override;
	void light_projectors_set_filter(RSE::LightProjectorFilter p_filter) override;
	virtual void lightmaps_set_bicubic_filter(bool p_enable) override;
	virtual void material_set_use_debanding(bool p_enable) override;

	RasterizerSceneGLES3(GLES3::TextureStorage* p_texture_storage,
		GLES3::MaterialStorage* p_material_storage, GLES3::LightStorage* p_light_storage);
	~RasterizerSceneGLES3();
};

#endif // GLES3_ENABLED

#ifdef GLES3_ENABLED

#include "core/io/ip.hh"

namespace GLES3 {

enum ParticlesUniformLocation {
	PARTICLES_FRAME_UNIFORM_LOCATION,
	PARTICLES_GLOBALS_UNIFORM_LOCATION,
	PARTICLES_MATERIAL_UNIFORM_LOCATION,
};

class ParticlesStorage final {
private:
	static inline bool _initialized = false;

	/* PARTICLES */

	struct ParticleInstanceData3D {
		float xform[12];
		float color[2]; // Color and custom are packed together into one vec4;
		float custom[2];
	};

	struct ParticleInstanceData2D {
		float xform[8];
		float color[2]; // Color and custom are packed together into one vec4;
		float custom[2];
	};


	struct ParticlesFrameParams {
		enum {
			MAX_ATTRACTORS = 32,
			MAX_COLLIDERS = 32,
			MAX_3D_TEXTURES = 0 // GLES3 renderer doesn't support using 3D textures for flow field or collisions.
		};

		enum AttractorType {
			ATTRACTOR_TYPE_SPHERE,
			ATTRACTOR_TYPE_BOX,
			ATTRACTOR_TYPE_VECTOR_FIELD,
		};

		struct Attractor {
			float transform[16];
			float extents[4]; // Extents or radius. w-channel is padding.

			uint32_t type;
			float strength;
			float attenuation;
			float directionality;
		};

		enum CollisionType {
			COLLISION_TYPE_SPHERE,
			COLLISION_TYPE_BOX,
			COLLISION_TYPE_SDF,
			COLLISION_TYPE_HEIGHT_FIELD,
			COLLISION_TYPE_2D_SDF,
		};

		struct Collider {
			float transform[16];
			float extents[4]; // Extents or radius. w-channel is padding.

			uint32_t type;
			float scale;
			float pad0;
			float pad1;
		};

		uint32_t emitting;
		uint32_t cycle;
		float system_phase;
		float prev_system_phase;

		float explosiveness;
		float randomness;
		float time;
		float delta;

		float particle_size;
		float amount_ratio;
		float pad1;
		float pad2;

		uint32_t random_seed;
		uint32_t attractor_count;
		uint32_t collider_count;
		uint32_t frame;

		float emission_transform[16];
		float emitter_velocity[3];
		float interp_to_end;

		Attractor attractors[MAX_ATTRACTORS];
		Collider colliders[MAX_COLLIDERS];
	};

	static_assert(sizeof(ParticlesFrameParams) % 16 == 0, "ParticlesFrameParams size must be a multiple of 16 bytes");
	static_assert(sizeof(ParticlesFrameParams) < 16384, "ParticlesFrameParams must be 16384 bytes or smaller");

	struct Particles {
		RSE::ParticlesMode mode = RSE::PARTICLES_MODE_3D;
		bool inactive = true;
		double inactive_time = 0.0;
		bool emitting = false;
		bool one_shot = false;
		float amount_ratio = 1.0;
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
		GLuint sdf_collision_texture = 0;

		RID process_material;
		uint32_t frame_counter = 0;

		RSE::ParticlesTransformAlign transform_align = RSE::PARTICLES_TRANSFORM_ALIGN_DISABLED;
		RSE::ParticlesTransformAlignAxis transform_align_axis = RSE::PARTICLES_ALIGN_AXIS_Y;
		RSE::ParticlesTransformAlignCustomSrc transform_align_channel_filter = RSE::PARTICLES_ALIGN_CHANNEL_FILTER_X;
		RSE::ParticlesDrawOrder draw_order = RSE::PARTICLES_DRAW_ORDER_INDEX;

		Vector<RID> draw_passes;

		GLuint frame_params_ubo = 0;

		// We may process particles multiple times each frame (if they have a fixed FPS higher than the game FPS).
		// Unfortunately, this means we can't just use a round-robin system of 3 buffers.
		// To ensure the sort buffer is accurate, we copy the last frame instance buffer just before processing.

		// Transform Feedback buffer and VAO for rendering.
		// Each frame we render to this one.
		GLuint front_vertex_array = 0; // Binds process buffer. Used for processing.
		GLuint front_process_buffer = 0; // Transform + color + custom data + userdata + velocity + flags. Only needed for processing.
		GLuint front_instance_buffer = 0; // Transform + color + custom data. In packed format needed for rendering.

		// VAO for transform feedback, contains last frame's data.
		// Read from this one for particles process and then copy to last frame buffer.
		GLuint back_vertex_array = 0; // Binds process buffer. Used for processing.
		GLuint back_process_buffer = 0; // Transform + color + custom data + userdata + velocity + flags. Only needed for processing.
		GLuint back_instance_buffer = 0; // Transform + color + custom data. In packed format needed for rendering.

		uint64_t last_change = 0;

		uint32_t instance_buffer_size_cache = 0;
		uint32_t instance_buffer_stride_cache = 0;
		uint32_t num_attrib_arrays_cache = 0;
		uint32_t process_buffer_stride_cache = 0;

		// Only ever copied to, holds last frame's instance data, then swaps with sort_buffer.
		GLuint last_frame_buffer = 0;
		bool last_frame_buffer_filled = false;
		float last_frame_phase = 0.0;

		// The frame-before-last's instance buffer.
		// Use this to copy data back for sorting or computing AABB.
		GLuint sort_buffer = 0;
		bool sort_buffer_filled = false;
		float sort_buffer_phase = 0.0;

		uint32_t userdata_count = 0;

		bool dirty = false;
		SelfList<Particles> update_list;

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

		bool clear = true;

		Transform3D emission_transform;
		Vector3 emitter_velocity;
		float interp_to_end = 0.0;

		HashSet<RID> collisions;

		Dependency dependency;

		double trail_length = 1.0;
		bool trails_enabled = false;

		Particles() :
				update_list(this) {
			random_seed = Math::rand();
		}
	};

	static void _particles_process(Particles *p_particles, double p_delta);
	static void _particles_free_data(Particles *particles);
	static void _particles_update_buffers(Particles *particles);
	static void _particles_allocate_history_buffers(Particles *particles);
	static void _particles_update_instance_buffer(Particles *particles, const Vector3 &p_axis, const Vector3 &p_up_axis);

	template <typename T>
	static void _particles_reverse_lifetime_sort(Particles *particles);

	static inline RID particles_shader_default_shader;
	static inline RID particles_shader_default_material;
	static inline RID particles_shader_default_shader_version;
	static inline ParticlesCopyShaderGLES3 particles_shader_copy_shader;
	static inline RID particles_shader_copy_shader_version;

	static inline SelfList<Particles>::List particle_update_list;

	static inline RID_Owner<Particles, true> particles_owner;

	/* Particles Collision */

	using ParticlesCollision = RendererParticlesCollisionT<GLuint>;
	using ParticlesCollisionInstance = RendererParticlesCollisionInstance;

	static inline RID_Owner<ParticlesCollision, true> particles_collision_owner;
	static inline RID_Owner<ParticlesCollisionInstance> particles_collision_instance_owner;

public:
	ParticlesStorage() = delete;
	~ParticlesStorage() = delete;
	ParticlesStorage(const ParticlesStorage &) = delete;
	ParticlesStorage &operator=(const ParticlesStorage &) = delete;

	static void initialize();
	static void finalize();

	static bool is_initialized() { return _initialized; }

	static bool free(RID p_rid);

	/* PARTICLES */

	static bool owns_particles(RID p_rid) { return particles_owner.owns(p_rid); }

	static RID particles_allocate();
	static void particles_initialize(RID p_rid);
	static void particles_free(RID p_rid);

	static void particles_set_mode(RID p_particles, RSE::ParticlesMode p_mode);
	static void particles_emit(RID p_particles, const Transform3D &p_transform, const Vector3 &p_velocity, const Color &p_color, const Color &p_custom, uint32_t p_emit_flags);
	static void particles_set_emitting(RID p_particles, bool p_emitting);
	static void particles_set_amount(RID p_particles, int p_amount);
	static void particles_set_amount_ratio(RID p_particles, float p_amount_ratio);
	static void particles_set_lifetime(RID p_particles, double p_lifetime);
	static void particles_set_one_shot(RID p_particles, bool p_one_shot);
	static void particles_set_pre_process_time(RID p_particles, double p_time);
	static void particles_request_process_time(RID p_particles, real_t p_request_process_time, real_t p_request_process_time_residual);
	static void particles_set_explosiveness_ratio(RID p_particles, real_t p_ratio);
	static void particles_set_randomness_ratio(RID p_particles, real_t p_ratio);
	static void particles_set_custom_aabb(RID p_particles, const AABB &p_aabb);
	static void particles_set_speed_scale(RID p_particles, double p_scale);
	static void particles_set_use_local_coordinates(RID p_particles, bool p_enable);
	static void particles_set_process_material(RID p_particles, RID p_material);
	static RID particles_get_process_material(RID p_particles);
	static void particles_set_fixed_fps(RID p_particles, int p_fps);
	static void particles_set_interpolate(RID p_particles, bool p_enable);
	static void particles_set_fractional_delta(RID p_particles, bool p_enable);
	static void particles_set_subemitter(RID p_particles, RID p_subemitter_particles);
	static void particles_set_view_axis(RID p_particles, const Vector3 &p_axis, const Vector3 &p_up_axis);
	static void particles_set_collision_base_size(RID p_particles, real_t p_size);

	static void particles_set_transform_align(RID p_particles, RSE::ParticlesTransformAlign p_transform_align);
	static void particles_set_transform_align_channel_filter(RID p_particles, RSE::ParticlesTransformAlignCustomSrc p_channel_filter);
	static void particles_set_transform_align_axis(RID p_particles, RSE::ParticlesTransformAlignAxis p_rotation_axis);

	static void particles_set_seed(RID p_particles, uint32_t p_seed);

	static void particles_set_trails(RID p_particles, bool p_enable, double p_length);
	static void particles_set_trail_bind_poses(RID p_particles, const Vector<Transform3D> &p_bind_poses);

	static void particles_restart(RID p_particles);

	static void particles_set_draw_order(RID p_particles, RSE::ParticlesDrawOrder p_order);

	static void particles_set_draw_passes(RID p_particles, int p_count);
	static void particles_set_draw_pass_mesh(RID p_particles, int p_pass, RID p_mesh);

	static void particles_request_process(RID p_particles);
	static AABB particles_get_current_aabb(RID p_particles);
	static AABB particles_get_aabb(RID p_particles);

	static void particles_set_emission_transform(RID p_particles, const Transform3D &p_transform);
	static void particles_set_emitter_velocity(RID p_particles, const Vector3 &p_velocity);
	static void particles_set_interp_to_end(RID p_particles, float p_interp);

	static bool particles_get_emitting(RID p_particles);
	static int particles_get_draw_passes(RID p_particles);
	static RID particles_get_draw_pass_mesh(RID p_particles, int p_pass);

	static void particles_add_collision(RID p_particles, RID p_instance);
	static void particles_remove_collision(RID p_particles, RID p_instance);

	static void particles_set_canvas_sdf_collision(RID p_particles, bool p_enable, const Transform2D &p_xform, const Rect2 &p_to_screen, GLuint p_texture);

	static void update_particles();
	static bool particles_is_inactive(RID p_particles);

	static _FORCE_INLINE_ RSE::ParticlesMode particles_get_mode(RID p_particles) {
		Particles *particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, RSE::PARTICLES_MODE_2D);
		return particles->mode;
	}

	static _FORCE_INLINE_ uint32_t particles_get_amount(RID p_particles) {
		Particles *particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, 0);

		return particles->amount;
	}

	static _FORCE_INLINE_ GLuint particles_get_gl_buffer(RID p_particles) {
		Particles *particles = particles_owner.get_or_null(p_particles);
		if (particles == nullptr) {
			return 0;
		}

		if ((particles->draw_order == RSE::PARTICLES_DRAW_ORDER_VIEW_DEPTH || particles->draw_order == RSE::PARTICLES_DRAW_ORDER_REVERSE_LIFETIME) && particles->sort_buffer_filled) {
			return particles->sort_buffer;
		}
		return particles->back_instance_buffer;
	}

	static _FORCE_INLINE_ GLuint particles_get_prev_gl_buffer(RID p_particles) {
		Particles *particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, 0);

		return particles->front_instance_buffer;
	}

	static _FORCE_INLINE_ uint64_t particles_get_last_change(RID p_particles) {
		Particles *particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, 0);

		return particles->last_change;
	}

	static _FORCE_INLINE_ bool particles_has_collision(RID p_particles) {
		Particles *particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, false);

		return particles->has_collision_cache;
	}

	static _FORCE_INLINE_ uint32_t particles_is_using_local_coords(RID p_particles) {
		Particles *particles = particles_owner.get_or_null(p_particles);
		ERR_FAIL_NULL_V(particles, false);

		return particles->use_local_coords;
	}

	static Dependency *particles_get_dependency(RID p_particles);

	/* PARTICLES COLLISION */
	static bool owns_particles_collision(RID p_rid) { return particles_collision_owner.owns(p_rid); }

	static RID particles_collision_allocate();
	static void particles_collision_initialize(RID p_rid);
	static void particles_collision_free(RID p_rid);

	static void particles_collision_set_collision_type(RID p_particles_collision, RSE::ParticlesCollisionType p_type);
	static void particles_collision_set_cull_mask(RID p_particles_collision, uint32_t p_cull_mask);
	static void particles_collision_set_sphere_radius(RID p_particles_collision, real_t p_radius);
	static void particles_collision_set_box_extents(RID p_particles_collision, const Vector3 &p_extents);
	static void particles_collision_set_attractor_strength(RID p_particles_collision, real_t p_strength);
	static void particles_collision_set_attractor_directionality(RID p_particles_collision, real_t p_directionality);
	static void particles_collision_set_attractor_attenuation(RID p_particles_collision, real_t p_curve);
	static void particles_collision_set_field_texture(RID p_particles_collision, RID p_texture);
	static void particles_collision_height_field_update(RID p_particles_collision);
	static void particles_collision_set_height_field_resolution(RID p_particles_collision, RSE::ParticlesCollisionHeightfieldResolution p_resolution);
	static AABB particles_collision_get_aabb(RID p_particles_collision);
	static Vector3 particles_collision_get_extents(RID p_particles_collision);
	static bool particles_collision_is_heightfield(RID p_particles_collision);
	static GLuint particles_collision_get_heightfield_framebuffer(RID p_particles_collision);
	static uint32_t particles_collision_get_height_field_mask(RID p_particles_collision);
	static void particles_collision_set_height_field_mask(RID p_particles_collision, uint32_t p_heightfield_mask);
	static uint32_t particles_collision_get_cull_mask(RID p_particles_collision);

	static _FORCE_INLINE_ Size2i particles_collision_get_heightfield_size(RID p_particles_collision) {
		ParticlesCollision *particles_collision = particles_collision_owner.get_or_null(p_particles_collision);
		ERR_FAIL_NULL_V(particles_collision, Size2i());
		ERR_FAIL_COND_V(tuple_get<0>(*particles_collision) != RSE::PARTICLES_COLLISION_TYPE_HEIGHTFIELD_COLLIDE, Size2i());

		return tuple_get<10>(*particles_collision);
	}

	static Dependency *particles_collision_get_dependency(RID p_particles);

	/* PARTICLES COLLISION INSTANCE */
	static bool owns_particles_collision_instance(RID p_rid) { return particles_collision_instance_owner.owns(p_rid); }

	static RID particles_collision_instance_create(RID p_collision);
	static void particles_collision_instance_free(RID p_rid);
	static void particles_collision_instance_set_transform(RID p_collision_instance, const Transform3D &p_transform);
	static void particles_collision_instance_set_active(RID p_collision_instance, bool p_active);
};

} // namespace GLES3

#endif // GLES3_ENABLED

class RasterizerGLES3 final
{
private:
	static inline uint64_t frame = 1;
	static inline double delta = 0.0;
	static inline double time_total = 0.0;

#ifdef WINDOWS_ENABLED
	static inline bool screen_flipped_y = false;
#endif

	static inline GLES3::TextureStorage* texture_storage = nullptr;
	static inline GLES3::MaterialStorage* material_storage = nullptr;
	static inline GLES3::ParticlesStorage* particles_storage = nullptr;
	static inline GLES3::LightStorage* light_storage = nullptr;
	static inline RasterizerCanvasGLES3* canvas = nullptr;
	static inline RasterizerSceneGLES3* scene = nullptr;

	static void _blit_render_target_to_screen(DisplayServerEnums::WindowID p_screen,
		const RenderingServerTypes::BlitToScreen& p_blit, bool p_first = true);

public:
	static inline void bind_utilities();
	static inline void bind_mesh_storage();

    static inline void bind_canvas() { RendererCanvasRender::bind<RasterizerCanvasGLES3>(); }
	static void bind_gi() { RendererGI::bind<GLES3::GI>(); }
	static void bind_fog() { RendererFog::bind<GLES3::Fog>(); }

	static _ALWAYS_INLINE_ RendererSceneRender* get_scene() { return scene; }

	static void set_boot_image_with_stretch(const Ref<Image>& p_image, const Color& p_color,
		RSE::SplashStretchMode p_stretch_mode, bool p_use_filter = true);

	static void initialize();
	static void begin_frame(double frame_step);

	static void blit_render_targets_to_screen(DisplayServerEnums::WindowID p_screen,
		const RenderingServerTypes::BlitToScreen* p_render_targets, int p_amount);

	static _ALWAYS_INLINE_ bool is_opengl() { return true; }

	static void gl_end_frame(bool p_swap_buffers);
	static void end_frame(bool p_swap_buffers);

	static void finalize();

	static void make_current(bool p_gles_over_gl);

#ifdef WINDOWS_ENABLED
	static _ALWAYS_INLINE_ void set_screen_flipped_y(bool p_flipped)
	{
		screen_flipped_y = p_flipped;
	}
#endif

	static _ALWAYS_INLINE_ uint64_t get_frame_number() { return frame; }

	static _ALWAYS_INLINE_ double get_frame_delta_time() { return delta; }

	static _ALWAYS_INLINE_ double get_total_time() { return time_total; }

	static _ALWAYS_INLINE_ bool can_create_resources_async() { return false; }

	static void bind_texture_storage() { RendererTextureStorage::bind<GLES3::TextureStorage>(); }

	static void bind_material_storage() { RendererMaterialStorage::bind<GLES3::MaterialStorage>(); }

	static void bind_light_storage() { RendererLightStorage::bind<GLES3::LightStorage>(); }

	static void bind_particles_storage()
	{
		// GLES3 does not implement GPU particles storage; leave empty or stub if unused
	}

	RasterizerGLES3() = delete;
	RasterizerGLES3(const RasterizerGLES3&) = delete;
	~RasterizerGLES3() = delete;
};

using RGLES3 = RasterizerGLES3;

#endif // GLES3_ENABLED
#endif // defined(GLES3_ENABLED)

#if defined(D3D12_ENABLED)
#include "core/io/ip.hh"

#define NIR_ENABLED 1

#ifdef SHADER_BAKER_RUNTIME_ENABLED
#undef NIR_ENABLED
#endif
#ifndef __cplusplus
#include <stddef.h>
#include <stdint.h>
#else
#include <cstddef>
#include <cstdint>

extern "C" {
#endif

// This one leaves room for potentially extremely copious bindings in a set.
static const uint32_t GODOT_NIR_DESCRIPTOR_SET_MULTIPLIER = 100000000;
// This one leaves room for potentially big sized arrays.
static const uint32_t GODOT_NIR_BINDING_MULTIPLIER = 100000;

static const uint64_t GODOT_NIR_SC_SENTINEL_MAGIC = 0x45678900; // This must be as big as to be VBR-ed as a 32 bits number.
static const uint64_t GODOT_NIR_SC_SENTINEL_MAGIC_MASK = 0xffffffffffffff00;
static const uint64_t GODOT_NIR_SC_SENTINEL_ID_MASK = 0x00000000000000ff;

typedef struct GodotNirCallbacks {
	void *data;
	void (*report_resource)(uint32_t p_register, uint32_t p_space, uint32_t p_dxil_type, void *p_data);
	void (*report_sc_bit_offset_fn)(uint32_t p_sc_id, uint64_t p_bit_offset, void *p_data);
	void (*report_bitcode_bit_offset_fn)(uint64_t p_bit_offset, void *p_data);
} GodotNirCallbacks;

extern void *godot_nir_malloc(size_t p_size);
extern void *godot_nir_realloc(void *p_block, size_t p_size);
extern void godot_nir_free(void *p_block);

#ifdef __cplusplus
}
#endif

#define D3D12_BITCODE_OFFSETS_NUM_STAGES 3

#if NIR_ENABLED
struct nir_shader;
struct nir_shader_compiler_options;
#endif

enum RootSignatureLocationType
{
	RS_LOC_TYPE_RESOURCE,
	RS_LOC_TYPE_SAMPLER,
};

enum ResourceClass
{
	RES_CLASS_INVALID,
	RES_CLASS_CBV,
	RES_CLASS_SRV,
	RES_CLASS_UAV,
};

namespace RenderingDXIL
{
	uint32_t patch_specialization_constant(
		RenderingDeviceCommons::PipelineSpecializationConstantType p_type, const void* p_value,
		const uint64_t* p_stages_bit_offsets,
		HashMap<RenderingDeviceCommons::ShaderStage, Vector<uint8_t>>& r_stages_bytecodes,
		bool p_is_first_patch);

	void sign_bytecode(
		RenderingDeviceCommons::ShaderStage p_stage, Vector<uint8_t>& r_dxil_blob);
} // namespace RenderingDXIL

class RenderingShaderContainerD3D12 : public RenderingShaderContainer
{
public:
	static constexpr uint32_t REQUIRED_SHADER_MODEL = 0x62; // D3D_SHADER_MODEL_6_2
	static constexpr uint32_t ROOT_CONSTANT_REGISTER =
		GODOT_NIR_DESCRIPTOR_SET_MULTIPLIER * (RenderingDeviceCommons::MAX_UNIFORM_SETS + 1);
	static constexpr uint32_t RUNTIME_DATA_REGISTER =
		GODOT_NIR_DESCRIPTOR_SET_MULTIPLIER * (RenderingDeviceCommons::MAX_UNIFORM_SETS + 2);
	static constexpr uint32_t FORMAT_VERSION = 1;
	static constexpr uint32_t
		SHADER_STAGES_BIT_OFFSET_INDICES[RenderingDeviceCommons::SHADER_STAGE_MAX] = {
			0,			// SHADER_STAGE_VERTEX
			1,			// SHADER_STAGE_FRAGMENT
			UINT32_MAX, // SHADER_STAGE_TESSELATION_CONTROL
			UINT32_MAX, // SHADER_STAGE_TESSELATION_EVALUATION
			2,			// SHADER_STAGE_COMPUTE
		};

	struct ReflectionBindingSetDataD3D12
	{
		uint32_t resource_root_param_idx = UINT32_MAX;
		uint32_t resource_descriptor_count = 0;
		uint32_t sampler_root_param_idx = UINT32_MAX;
		uint32_t sampler_descriptor_count = 0;
	};

	struct ReflectionBindingDataD3D12
	{
		uint32_t resource_class = 0;
		uint32_t has_sampler = 0;
		uint32_t dxil_stages = 0;
		uint32_t resource_descriptor_offset = UINT32_MAX;
		uint32_t sampler_descriptor_offset = UINT32_MAX;
		uint32_t root_param_idx = UINT32_MAX; // Root descriptor only.
	};

	using ReflectionSpecializationDataD3D12 = FixedArray<uint64_t, D3D12_BITCODE_OFFSETS_NUM_STAGES>;

protected:
	struct ReflectionDataD3D12
	{
		uint32_t spirv_specialization_constants_ids_mask = 0;
		uint32_t dxil_push_constant_stages = 0;
		uint32_t nir_runtime_data_root_param_idx = 0;
	};

	using ContainerFooterD3D12 = Pair<uint32_t, uint32_t>;

	void* lib_d3d12 = nullptr;
	ReflectionDataD3D12 reflection_data_d3d12;
	Vector<ReflectionBindingSetDataD3D12> reflection_binding_set_data_d3d12;
	Vector<ReflectionBindingDataD3D12> reflection_binding_set_uniforms_data_d3d12;
	Vector<ReflectionSpecializationDataD3D12> reflection_specialization_data_d3d12;
	Vector<uint8_t> root_signature_bytes;
	uint32_t root_signature_crc = 0;

#if NIR_ENABLED
	bool _convert_spirv_to_nir(Span<ReflectShaderStage> p_spirv,
		const nir_shader_compiler_options* p_compiler_options,
		HashMap<int, nir_shader*>& r_stages_nir_shaders,
		Vector<RenderingDeviceCommons::ShaderStage>& r_stages, uint32_t& r_stages_processed);
	bool _convert_nir_to_dxil(
		const HashMap<int, nir_shader*>& p_stages_nir_shaders, uint32_t& r_dxil_blobs);
	bool _convert_spirv_to_dxil(Span<ReflectShaderStage> p_spirv,
		HashMap<RenderingDeviceCommons::ShaderStage, Vector<uint8_t>>& r_dxil_blobs,
		Vector<RenderingDeviceCommons::ShaderStage>& r_stages, uint32_t& r_stages_processed);
	bool _generate_root_signature(uint32_t p_stages_processed);

	// GodotNirCallbacks.
	static void _nir_report_resource(
		uint32_t p_register, uint32_t p_space, uint32_t p_dxil_type, void* p_data);
	static void _nir_report_sc_bit_offset(uint32_t p_sc_id, uint64_t p_bit_offset, void* p_data);
	static void _nir_report_bitcode_bit_offset(uint64_t p_bit_offset, void* p_data);
#endif

	// RenderingShaderContainer overrides.
	virtual uint32_t _format() const override;
	virtual uint32_t _format_version() const override;
	virtual uint32_t _from_bytes_reflection_extra_data(const uint8_t* p_bytes) override;
	virtual uint32_t _from_bytes_reflection_binding_uniform_extra_data_start(
		const uint8_t* p_bytes) override;
	virtual uint32_t _from_bytes_reflection_binding_uniform_extra_data(
		const uint8_t* p_bytes, uint32_t p_index) override;
	virtual uint32_t _from_bytes_reflection_specialization_extra_data_start(
		const uint8_t* p_bytes) override;
	virtual uint32_t _from_bytes_reflection_specialization_extra_data(
		const uint8_t* p_bytes, uint32_t p_index) override;
	virtual uint32_t _from_bytes_footer_extra_data(const uint8_t* p_bytes) override;
	virtual uint32_t _to_bytes_reflection_extra_data(uint8_t* p_bytes) const override;
	virtual uint32_t _to_bytes_reflection_binding_uniform_extra_data(
		uint8_t* p_bytes, uint32_t p_index) const override;
	virtual uint32_t _to_bytes_reflection_specialization_extra_data(
		uint8_t* p_bytes, uint32_t p_index) const override;
	virtual uint32_t _to_bytes_footer_extra_data(uint8_t* p_bytes) const override;
	virtual void _set_from_shader_reflection_post(const ReflectShader& p_shader) override;
	virtual bool _set_code_from_spirv(const ReflectShader& p_shader) override;

public:
	using ShaderReflectionD3D12 = FlatTuple<uint32_t, uint32_t, uint32_t, Vector<ReflectionBindingSetDataD3D12>, Vector<Vector<ReflectionBindingDataD3D12>>, Vector<ReflectionSpecializationDataD3D12>, Vector<uint8_t>, uint32_t>;

	RenderingShaderContainerD3D12();
	RenderingShaderContainerD3D12(void* p_lib_d3d12);
	ShaderReflectionD3D12 get_shader_reflection_d3d12() const;
};



#include "core/typedefs.hh"

#if !defined(_MSC_VER) && !defined(__REQUIRED_RPCNDR_H_VERSION__)
// Match current version used by MinGW, MSVC and Direct3D 12 headers use 500.
#define __REQUIRED_RPCNDR_H_VERSION__ 475
#endif // !defined(_MSC_VER) && !defined(__REQUIRED_RPCNDR_H_VERSION__)

VLTR_GCC_WARNING_PUSH_AND_IGNORE("-Wnon-virtual-dtor")
GODOT_CLANG_WARNING_PUSH_AND_IGNORE("-Wnon-virtual-dtor")

#include <thirdparty/directx_headers/include/directx/d3dx12.h> // IWYU pragma: export.

VLTR_GCC_WARNING_POP
GODOT_CLANG_WARNING_POP

#include "core/typedefs.hh"

VLTR_GCC_WARNING_PUSH_AND_IGNORE("-Wnon-virtual-dtor")
GODOT_CLANG_WARNING_PUSH_AND_IGNORE("-Wnon-virtual-dtor")

#include <dxgi1_6.h>

#define D3D12MA_D3D12_HEADERS_ALREADY_INCLUDED
#include <thirdparty/d3d12ma/D3D12MemAlloc.h> // IWYU pragma: export.

VLTR_GCC_WARNING_POP
GODOT_CLANG_WARNING_POP
#include <wrl/client.h>

#ifdef DEV_ENABLED
#define CUSTOM_INFO_QUEUE_ENABLED 0
#endif

class RenderingContextDriverD3D12;

namespace D3D12MA {
class Allocation;
class Allocator;
class VirtualBlock;
}; // namespace D3D12MA

struct IDXGIAdapter;
struct IDXGISwapChain3;

// Design principles:
// - D3D12 structs are zero-initialized and fields not requiring a non-zero value are omitted (except in cases where expresivity reasons apply).
class RenderingDeviceDriverD3D12 : public RenderingDeviceDriver {
	/*****************/
	/**** GENERIC ****/
	/*****************/

	struct D3D12Format {
		DXGI_FORMAT family = DXGI_FORMAT_UNKNOWN;
		DXGI_FORMAT general_format = DXGI_FORMAT_UNKNOWN;
		UINT swizzle = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		DXGI_FORMAT dsv_format = DXGI_FORMAT_UNKNOWN;
	};

	static const D3D12Format RD_TO_D3D12_FORMAT[RDD::DATA_FORMAT_MAX];
	static const DXGI_COLOR_SPACE_TYPE RD_TO_DXGI_COLOR_SPACE_TYPE[RDD::COLOR_SPACE_MAX];


	RenderingContextDriverD3D12 *context_driver = nullptr;
	RenderingContextDriver::Device context_device;
	Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
	Microsoft::WRL::ComPtr<ID3D12Device> device;
	uint64_t device_limits_max_srvs_per_shader_stage = 0;
	uint64_t device_limits_max_cbvs_per_shader_stage = 0;
	uint64_t device_limits_max_samplers_across_all_stages = 0;
	uint64_t device_limits_max_uavs_across_all_stages = 0;
	uint64_t device_limits_timestamp_frequency = 0;
	RDD::Capabilities device_capabilities = {DEVICE_UNKNOWN, {1, 0}};
	uint32_t feature_level = 0; // Major * 10 + minor.
	uint32_t subgroup_size = 0;
	bool subgroup_wave_ops_supported = false;
	uint32_t _subgroup_supported_stages_flags_rd() const;
	uint32_t _subgroup_supported_operations_flags_rd() const;
	RDD::MultiviewCapabilities multiview_capabilities;
	FragmentShadingRateCapabilities fsr_capabilities;
	FragmentDensityMapCapabilities fdm_capabilities;
	D3D_SHADER_MODEL shader_capabilities_shader_model = (D3D_SHADER_MODEL)0;
	bool shader_capabilities_native_16bit_ops = false;
	bool format_capabilities_relaxed_casting_supported = false;
	bool barrier_capabilities_enhanced_barriers_supported = false;
	bool misc_features_support_depth_bounds_supported = false;
	bool sampler_capabilities_aniso_filter_with_point_mip_supported = false;
	RenderingShaderContainerFormat shader_container_format = RenderingShaderContainerFormat(RenderingShaderContainerFormat::BACKEND_D3D12);
	String pipeline_cache_id;
	D3D12_HEAP_TYPE dynamic_persistent_upload_heap = D3D12_HEAP_TYPE_UPLOAD;

	struct DescriptorHeap {
		struct Allocation {
			uint64_t virtual_alloc_handle = {};
			D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle = {};
			D3D12_GPU_DESCRIPTOR_HANDLE gpu_handle = {};
			uint32_t heap_index = UINT_MAX;
			uint32_t key = 0;
			uint32_t use_count = 1;
		};

		Microsoft::WRL::ComPtr<ID3D12DescriptorHeap> heap;
		D3D12_CPU_DESCRIPTOR_HANDLE cpu_handle = {};
		D3D12_GPU_DESCRIPTOR_HANDLE gpu_handle = {};
		uint32_t increment_size = 0;

		Microsoft::WRL::ComPtr<D3D12MA::VirtualBlock> virtual_block;

		Error initialize(ID3D12Device *p_device, D3D12_DESCRIPTOR_HEAP_TYPE p_type, uint32_t p_num_descriptors, bool p_shader_visible);

		Error allocate(uint32_t p_descriptor_count, Allocation &r_allocation);
		void free(const Allocation &p_allocation);
	};

	// Some IHVs do not allow creating descriptor heaps beyond a certain limit, so they must be pooled.
	struct CPUDescriptorHeapPool {
		using Allocation = DescriptorHeap::Allocation;

		BinaryMutex mutex;
		LocalVector<DescriptorHeap> heaps;

		D3D12_DESCRIPTOR_HEAP_TYPE type = {};
		uint32_t increment_size = 0;

		void initialize(ID3D12Device *p_device, D3D12_DESCRIPTOR_HEAP_TYPE p_type);

		Error allocate(uint32_t p_descriptor_count, ID3D12Device *p_device, Allocation &r_allocation);
		void free(const Allocation &p_allocation);
	};

	DescriptorHeap resource_descriptor_heap;
	DescriptorHeap sampler_descriptor_heap;
	CPUDescriptorHeapPool resource_descriptor_heap_pool;
	CPUDescriptorHeapPool rtv_descriptor_heap_pool;
	CPUDescriptorHeapPool dsv_descriptor_heap_pool;

	CPUDescriptorHeapPool::Allocation null_rtv_alloc;

	Microsoft::WRL::ComPtr<ID3D12CommandSignature> indirect_cmd_sig_draw;
	Microsoft::WRL::ComPtr<ID3D12CommandSignature> indirect_cmd_sig_draw_indexed;
	Microsoft::WRL::ComPtr<ID3D12CommandSignature> indirect_cmd_sig_dispatch;

	static void STDMETHODCALLTYPE _debug_message_func(D3D12_MESSAGE_CATEGORY p_category, D3D12_MESSAGE_SEVERITY p_severity, D3D12_MESSAGE_ID p_id, LPCSTR p_description, void *p_context);
	void _set_object_name(ID3D12Object *p_object, String p_object_name);
	Error _initialize_device();
	Error _check_capabilities();
	Error _get_device_limits();
	Error _initialize_allocator();
	Error _initialize_frames(uint32_t p_frame_count);
	Error _initialize_command_signatures();

public:
	Error initialize(uint32_t p_device_index, uint32_t p_frame_count) override final;

private:
	/****************/
	/**** MEMORY ****/
	/****************/

	Microsoft::WRL::ComPtr<D3D12MA::Allocator> allocator;

	/******************/
	/**** RESOURCE ****/
	/******************/

	struct ResourceInfo {
		using States = Pair<TightLocalVector<D3D12_RESOURCE_STATES>, uint32_t>;

		ID3D12Resource *resource = nullptr; // Non-null even if not owned.
		Microsoft::WRL::ComPtr<ID3D12Resource> owner_resource;
		Microsoft::WRL::ComPtr<D3D12MA::Allocation> owner_allocation;
		States owner_states;
		States *states_ptr = nullptr; // Own or from another if it doesn't own the D3D12 resource.
	};

	struct BarrierRequest {
		static const uint32_t MAX_GROUPS = 4;
		// Maybe this is too much data to have it locally. Benchmarking may reveal that
		// cache would be used better by having a maximum of local subresource masks and beyond
		// that have an allocated vector with the rest.
		static const uint32_t MAX_SUBRESOURCES = 4096;
		ID3D12Resource *dx_resource = nullptr;
		uint8_t subres_mask_qwords = 0;
		uint8_t planes = 0;
		D3D12_RESOURCE_STATES group_states[MAX_GROUPS] = {};
		static_assert(MAX_SUBRESOURCES % 64 == 0);
		uint64_t group_subres_mask[MAX_GROUPS][MAX_SUBRESOURCES / 64] = {};
		uint8_t groups_count = 0;
		static const D3D12_RESOURCE_STATES DELETED_GROUP = D3D12_RESOURCE_STATES(0xFFFFFFFFU);
	};

	struct CommandBufferInfo;

	void _resource_transition_batch(CommandBufferInfo *p_command_buffer, ResourceInfo *p_resource, uint32_t p_subresource, uint32_t p_num_planes, D3D12_RESOURCE_STATES p_new_state);
	void _resource_transitions_flush(CommandBufferInfo *p_command_buffer);

	/*****************/
	/**** BUFFERS ****/
	/*****************/

	struct BufferInfo : public ResourceInfo {
		D3D12_GPU_VIRTUAL_ADDRESS gpu_virtual_address = {};
		DataFormat texel_format = DATA_FORMAT_MAX;
		uint64_t size = 0;
		uint32_t frame_idx = UINT32_MAX;
		uint8_t *persistent_ptr = nullptr;
#ifdef DEBUG_ENABLED
		uint64_t last_frame_mapped = 0;
#endif
		bool flag_is_dynamic = false;

		bool is_dynamic() const { return flag_is_dynamic; }
	};

public:
	virtual BufferID buffer_create(uint64_t p_size, uint32_t p_usage, MemoryAllocationType p_allocation_type, uint64_t p_frames_drawn) override final;
	virtual bool buffer_set_texel_format(BufferID p_buffer, DataFormat p_format) override final;
	virtual void buffer_free(BufferID p_buffer) override final;
	virtual uint64_t buffer_get_allocation_size(BufferID p_buffer) override final;
	virtual uint8_t *buffer_map(BufferID p_buffer) override final;
	virtual void buffer_unmap(BufferID p_buffer) override final;
	virtual uint8_t *buffer_persistent_map_advance(BufferID p_buffer, uint64_t p_frames_drawn) override final;
	virtual uint64_t buffer_get_dynamic_offsets(Span<BufferID> p_buffers) override final;
	virtual uint64_t buffer_get_device_address(BufferID p_buffer) override final;

	/*****************/
	/**** TEXTURE ****/
	/*****************/
private:
	struct TextureInfo : public ResourceInfo {
		DataFormat format = DATA_FORMAT_MAX;
		CD3DX12_RESOURCE_DESC desc = {};
		uint32_t base_layer = 0;
		uint32_t layers = 0;
		uint32_t base_mip = 0;
		uint32_t mipmaps = 0;

		D3D12_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
		D3D12_UNORDERED_ACCESS_VIEW_DESC uav_desc = {};

		TextureInfo *main_texture = nullptr;

#ifdef DEBUG_ENABLED
		bool created_from_extension = false;
#endif
	};

	HashMap<DXGI_FORMAT, uint32_t> format_sample_counts_mask_cache;
	Mutex format_sample_counts_mask_cache_mutex;

	uint32_t _find_max_common_supported_sample_count(VectorView<DXGI_FORMAT> p_formats);
	UINT _compute_component_mapping(const TextureView &p_view);
	UINT _compute_plane_slice(DataFormat p_format, uint32_t p_aspect_bits);
	UINT _compute_plane_slice(DataFormat p_format, TextureAspect p_aspect);
	UINT _compute_subresource_from_layers(TextureInfo *p_texture, const TextureSubresourceLayers &p_layers, uint32_t p_layer_offset);

	void _discard_texture_subresources(const TextureInfo *p_tex_info, const CommandBufferInfo *p_cmd_buf_info);

protected:
	virtual bool _unordered_access_supported_by_format(DataFormat p_format);

public:
	virtual TextureID texture_create(const TextureFormat &p_format, const TextureView &p_view) override final;
	virtual TextureID texture_create_from_extension(uint64_t p_native_texture, TextureType p_type, DataFormat p_format, uint32_t p_array_layers, bool p_depth_stencil, uint32_t p_mipmaps) override final;
	virtual TextureID texture_create_shared(TextureID p_original_texture, const TextureView &p_view) override final;
	virtual TextureID texture_create_shared_from_slice(TextureID p_original_texture, const TextureView &p_view, TextureSliceType p_slice_type, uint32_t p_layer, uint32_t p_layers, uint32_t p_mipmap, uint32_t p_mipmaps) override final;
	virtual void texture_free(TextureID p_texture) override final;
	virtual uint64_t texture_get_allocation_size(TextureID p_texture) override final;
	virtual void texture_get_copyable_layout(TextureID p_texture, const TextureSubresource &p_subresource, TextureCopyableLayout *r_layout) override final;
	virtual Vector<uint8_t> texture_get_data(TextureID p_texture, uint32_t p_layer) override final;
	virtual uint32_t texture_get_usages_supported_by_format(DataFormat p_format, bool p_cpu_readable) override final;
	virtual bool texture_can_make_shared_with_format(TextureID p_texture, DataFormat p_format, bool &r_raw_reinterpretation) override final;

private:
	TextureID _texture_create_shared_from_slice(TextureID p_original_texture, const TextureView &p_view, TextureSliceType p_slice_type, uint32_t p_layer, uint32_t p_layers, uint32_t p_mipmap, uint32_t p_mipmaps);

public:
	/*****************/
	/**** SAMPLER ****/
	/*****************/
private:
	LocalVector<D3D12_SAMPLER_DESC> samplers;

	using SamplerDescriptorHeapAllocation = DescriptorHeap::Allocation;

	RBMap<uint32_t, SamplerDescriptorHeapAllocation> sampler_descriptor_heap_allocations;

public:
	virtual SamplerID sampler_create(const SamplerState &p_state) final override;
	virtual void sampler_free(SamplerID p_sampler) final override;
	virtual bool sampler_is_format_supported_for_filter(DataFormat p_format, SamplerFilter p_filter) override final;

	/**********************/
	/**** VERTEX ARRAY ****/
	/**********************/
private:
	using VertexFormatInfo = Pair<TightLocalVector<D3D12_INPUT_ELEMENT_DESC>, TightLocalVector<UINT>>;

public:
	virtual VertexFormatID vertex_format_create(Span<VertexAttribute> p_vertex_attribs, const VertexAttributeBindingsMap &p_vertex_bindings) override final;
	virtual void vertex_format_free(VertexFormatID p_vertex_format) override final;

	/******************/
	/**** BARRIERS ****/
	/******************/

	virtual void command_pipeline_barrier(
			CommandBufferID p_cmd_buffer,
			uint32_t p_src_stages,
			uint32_t p_dst_stages,
			VectorView<RDD::MemoryAccessBarrier> p_memory_barriers,
			VectorView<RDD::BufferBarrier> p_buffer_barriers,
			VectorView<RDD::TextureBarrier> p_texture_barriers) override final;

private:
	/****************/
	/**** FENCES ****/
	/****************/

	using FenceInfo = Pair<Microsoft::WRL::ComPtr<ID3D12Fence>, Pair<HANDLE, UINT64>>;

public:
	virtual FenceID fence_create() override;
	virtual Error fence_wait(FenceID p_fence) override;
	virtual void fence_free(FenceID p_fence) override;

private:
	/********************/
	/**** SEMAPHORES ****/
	/********************/

	using SemaphoreInfo = Pair<Microsoft::WRL::ComPtr<ID3D12Fence>, UINT64>;

	virtual SemaphoreID semaphore_create() override;
	virtual void semaphore_free(SemaphoreID p_semaphore) override;

	/******************/
	/**** COMMANDS ****/
	/******************/

	// ----- QUEUE FAMILY -----

	virtual CommandQueueFamilyID command_queue_family_get(uint32_t p_cmd_queue_family_bits, RenderingContextDriver::SurfaceID p_surface = 0) override;

private:
	// ----- QUEUE -----

	using CommandQueueInfo = Microsoft::WRL::ComPtr<ID3D12CommandQueue>;

public:
	virtual CommandQueueID command_queue_create(CommandQueueFamilyID p_cmd_queue_family, bool p_identify_as_main_queue = false) override;
	virtual Error command_queue_execute_and_present(CommandQueueID p_cmd_queue, VectorView<SemaphoreID> p_wait_semaphores, VectorView<CommandBufferID> p_cmd_buffers, VectorView<SemaphoreID> p_cmd_semaphores, FenceID p_cmd_fence, VectorView<SwapChainID> p_swap_chains) override;
	virtual void command_queue_free(CommandQueueID p_cmd_queue) override;

private:
	// ----- POOL -----
	using CommandPoolInfo = Pair<Pair<CommandQueueFamilyID, CommandBufferType>, SelfList<CommandBufferInfo>::List>;

public:
	virtual CommandPoolID command_pool_create(CommandQueueFamilyID p_cmd_queue_family, CommandBufferType p_cmd_buffer_type) override final;
	virtual bool command_pool_reset(CommandPoolID p_cmd_pool) override final;
	virtual void command_pool_free(CommandPoolID p_cmd_pool) override final;

	// ----- BUFFER -----

private:
	using FramebufferInfo = FlatTuple<bool, Size2i, TightLocalVector<uint32_t>, CPUDescriptorHeapPool::Allocation, CPUDescriptorHeapPool::Allocation, TightLocalVector<TextureID>, TextureID>;
	using RenderPassInfo = Pair<Pair<TightLocalVector<Attachment>, TightLocalVector<Subpass>>, Pair<uint32_t, uint32_t>>;
	using RenderPassAspectLayout = Pair<TextureLayout, TextureLayout>;
	using RenderPassAttachmentLayout = FixedArray<RenderPassAspectLayout, TEXTURE_ASPECT_MAX>;
	using DynParams = Pair<Pair<D3D12_PRIMITIVE_TOPOLOGY, Color>, Pair<Pair<float, float>, uint32_t>>;

	// Leveraging knowledge of actual usage and D3D12 specifics (namely, command lists from the same allocator
	// can't be freely begun and ended), an allocator per list works better.
	struct CommandBufferInfo {
		// Store a self list reference to be used by the command pool.
		SelfList<CommandBufferInfo> command_buffer_info_elem{ this };

		Microsoft::WRL::ComPtr<ID3D12CommandAllocator> cmd_allocator;
		Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> cmd_list;
		Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList1> cmd_list_1;
		Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList5> cmd_list_5;
		Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList7> cmd_list_7;

		ID3D12PipelineState *graphics_pso = nullptr;
		ID3D12PipelineState *compute_pso = nullptr;

		uint32_t nir_graphics_runtime_data_root_param_idx = UINT32_MAX;
		uint32_t nir_compute_runtime_data_root_param_idx = UINT32_MAX;

		DynParams dyn_params = { { {}, Color() }, { { 0.0f, 1.0f }, 0 } };
		bool pending_dyn_params = true;

		uint32_t graphics_root_signature_crc = 0;
		uint32_t compute_root_signature_crc = 0;

		uint32_t rp_current_subpass = UINT32_MAX;
		const FramebufferInfo *rp_fb_info = nullptr;
		const RenderPassInfo *rp_pass_info = nullptr;
		CD3DX12_RECT rp_region_rect = {};
		bool rp_region_is_all = false;
		LocalVector<RenderPassAttachmentLayout> rp_attachment_layouts;
		const VertexFormatInfo *rp_vf_info = nullptr;
		D3D12_VERTEX_BUFFER_VIEW rp_vertex_buffer_views[D3D12_IA_VERTEX_INPUT_RESOURCE_SLOT_COUNT] = {};
		uint32_t rp_vertex_buffer_count = 0;
		bool descriptor_heaps_set = false;

		HashMap<ResourceInfo::States *, BarrierRequest> res_barriers_requests;
		LocalVector<D3D12_RESOURCE_BARRIER> res_barriers;
		uint32_t res_barriers_count = 0;
		uint32_t res_barriers_batch = 0;

		CPUDescriptorHeapPool::Allocation uav_alloc;
		CPUDescriptorHeapPool::Allocation rtv_alloc;
		CPUDescriptorHeapPool::Allocation dsv_alloc;
	};

public:
	virtual CommandBufferID command_buffer_create(CommandPoolID p_cmd_pool) override final;
	virtual bool command_buffer_begin(CommandBufferID p_cmd_buffer) override final;
	virtual bool command_buffer_begin_secondary(CommandBufferID p_cmd_buffer, RenderPassID p_render_pass, uint32_t p_subpass, FramebufferID p_framebuffer) override final;
	virtual void command_buffer_end(CommandBufferID p_cmd_buffer) override final;
	virtual void command_buffer_execute_secondary(CommandBufferID p_cmd_buffer, VectorView<CommandBufferID> p_secondary_cmd_buffers) override final;

private:
	/********************/
	/**** SWAP CHAIN ****/
	/********************/

	struct SwapChain {
		Microsoft::WRL::ComPtr<IDXGISwapChain3> d3d_swap_chain;
		RenderingContextDriver::SurfaceID surface = RenderingContextDriver::SurfaceID();
		UINT present_flags = 0;
		UINT sync_interval = 1;
		UINT creation_flags = 0;
		RenderPassID render_pass;
		TightLocalVector<ID3D12Resource *> render_targets;
		TightLocalVector<TextureInfo> render_targets_info;
		TightLocalVector<FramebufferID> framebuffers;
		RDD::DataFormat data_format = DATA_FORMAT_MAX;
		RDD::ColorSpace color_space = COLOR_SPACE_MAX;
	};

	void _swap_chain_release(SwapChain *p_swap_chain);
	void _swap_chain_release_buffers(SwapChain *p_swap_chain);
	RenderPassID _swap_chain_create_render_pass(RDD::DataFormat p_format);
	void _determine_swap_chain_format(SwapChain *p_swap_chain, DataFormat &r_format, ColorSpace &r_color_space);

public:
	virtual SwapChainID swap_chain_create(RenderingContextDriver::SurfaceID p_surface) override;
	virtual Error swap_chain_resize(CommandQueueID p_cmd_queue, SwapChainID p_swap_chain, uint32_t p_desired_framebuffer_count) override;
	virtual FramebufferID swap_chain_acquire_framebuffer(CommandQueueID p_cmd_queue, SwapChainID p_swap_chain, bool &r_resize_required) override;
	virtual RenderPassID swap_chain_get_render_pass(SwapChainID p_swap_chain) override;
	virtual DataFormat swap_chain_get_format(SwapChainID p_swap_chain) override;
	virtual ColorSpace swap_chain_get_color_space(SwapChainID p_swap_chain) override;
	virtual bool swap_chain_get_hdr_output_supported(SwapChainID p_swap_chain) override;
	virtual void swap_chain_free(SwapChainID p_swap_chain) override;

	/*********************/
	/**** FRAMEBUFFER ****/
	/*********************/
private:


	D3D12_RENDER_TARGET_VIEW_DESC _make_rtv_for_texture(const TextureInfo *p_texture_info, uint32_t p_mipmap_offset, uint32_t p_layer_offset, uint32_t p_layers, bool p_add_bases = true);
	D3D12_UNORDERED_ACCESS_VIEW_DESC _make_ranged_uav_for_texture(const TextureInfo *p_texture_info, uint32_t p_mipmap_offset, uint32_t p_layer_offset, uint32_t p_layers, bool p_add_bases = true);
	D3D12_DEPTH_STENCIL_VIEW_DESC _make_dsv_for_texture(const TextureInfo *p_texture_info, uint32_t p_mipmap_offset, uint32_t p_layer_offset, uint32_t p_layers, bool p_add_bases = true);

	FramebufferID _framebuffer_create(RenderPassID p_render_pass, VectorView<TextureID> p_attachments, uint32_t p_width, uint32_t p_height, bool p_is_screen);

public:
	virtual FramebufferID framebuffer_create(RenderPassID p_render_pass, VectorView<TextureID> p_attachments, uint32_t p_width, uint32_t p_height) override final;
	virtual void framebuffer_free(FramebufferID p_framebuffer) override final;

	/****************/
	/**** SHADER ****/
	/****************/

private:
	static const uint32_t ROOT_SIGNATURE_SIZE = 256;
	static const uint32_t PUSH_CONSTANT_SIZE = 128; // Mimicking Vulkan.

	enum {
		// We can only aim to set a maximum here, since depending on the shader
		// there may be more or less root signature free for descriptor tables.
		// Therefore, we'll have to rely on the final check at runtime, when building
		// the root signature structure for a given shader.
		// To be precise, these may be present or not, and their size vary statically:
		// - Push constant (we'll assume this is always present to avoid reserving much
		//   more space for descriptor sets than needed for almost any imaginable case,
		//   given that most shader templates feature push constants).
		// - NIR-DXIL runtime data.
		MAX_UNIFORM_SETS = (ROOT_SIGNATURE_SIZE - PUSH_CONSTANT_SIZE) / sizeof(uint32_t),
	};

	struct ShaderInfo {
		uint32_t dxil_push_constant_size = 0;
		uint32_t nir_runtime_data_root_param_idx = UINT32_MAX;
		PipelineType pipeline_type = PIPELINE_TYPE_RASTERIZATION;

		using UniformBindingInfo = FlatTuple<uint32_t, ResourceClass, UniformType, uint32_t, bool, uint32_t, uint32_t, uint32_t>;

		struct UniformSet {
			TightLocalVector<UniformBindingInfo> bindings;
			uint32_t resource_root_param_idx = UINT32_MAX;
			uint32_t resource_descriptor_count = 0;
			uint32_t sampler_root_param_idx = UINT32_MAX;
			uint32_t sampler_descriptor_count = 0;
		};

		TightLocalVector<UniformSet> sets;

		using SpecializationConstant = Pair<Pair<uint32_t, uint32_t>, FixedArray<uint64_t, D3D12_BITCODE_OFFSETS_NUM_STAGES>>;

		TightLocalVector<SpecializationConstant> specialization_constants;
		uint32_t spirv_specialization_constants_ids_mask = 0;

		HashMap<ShaderStage, Vector<uint8_t>> stages_bytecode;

		Microsoft::WRL::ComPtr<ID3D12RootSignature> root_signature;
		Microsoft::WRL::ComPtr<ID3D12RootSignatureDeserializer> root_signature_deserializer;
		const D3D12_ROOT_SIGNATURE_DESC *root_signature_desc = nullptr; // Owned by the deserializer.
		uint32_t root_signature_crc = 0;
	};

	bool _shader_apply_specialization_constants(
			const ShaderInfo *p_shader_info,
			VectorView<PipelineSpecializationConstant> p_specialization_constants,
			HashMap<ShaderStage, Vector<uint8_t>> &r_final_stages_bytecode);

public:
	virtual ShaderID shader_create_from_container(const Ref<RenderingShaderContainer> &p_shader_container, const Vector<ImmutableSampler> &p_immutable_samplers) override final;
	virtual uint32_t shader_get_layout_hash(ShaderID p_shader) override final;
	virtual void shader_free(ShaderID p_shader) override final;
	virtual void shader_destroy_modules(ShaderID p_shader) override final;

	/*********************/
	/**** UNIFORM SET ****/
	/*********************/

private:
	using USIDynamicBuffer = Pair<const BufferInfo *, uint32_t>;
	using USIStateRequirement = Pair<Pair<ResourceInfo *, bool>, Pair<D3D12_RESOURCE_STATES, uint64_t>>;
	using UniformSetInfo = Pair<Pair<DescriptorHeap::Allocation, SamplerDescriptorHeapAllocation *>, Pair<TightLocalVector<USIDynamicBuffer>, TightLocalVector<USIStateRequirement>>>;

public:
	virtual UniformSetID uniform_set_create(VectorView<BoundUniform> p_uniforms, ShaderID p_shader, uint32_t p_set_index, int p_linear_pool_index) override final;
	virtual void uniform_set_free(UniformSetID p_uniform_set) override final;
	virtual uint32_t uniform_sets_get_dynamic_offsets(VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count) const override final;

	// ----- COMMANDS -----

	virtual void command_uniform_set_prepare_for_use(CommandBufferID p_cmd_buffer, UniformSetID p_uniform_set, ShaderID p_shader, uint32_t p_set_index) override final;

private:
	void _command_check_descriptor_sets(CommandBufferID p_cmd_buffer);
	DescriptorHeap::Allocation _command_allocate_per_frame_descriptor();

public:
	/******************/
	/**** TRANSFER ****/
	/******************/

	virtual void command_clear_buffer(CommandBufferID p_cmd_buffer, BufferID p_buffer, uint64_t p_offset, uint64_t p_size) override final;
	virtual void command_copy_buffer(CommandBufferID p_cmd_buffer, BufferID p_src_buffer, BufferID p_dst_buffer, VectorView<BufferCopyRegion> p_regions) override final;

	virtual void command_copy_texture(CommandBufferID p_cmd_buffer, TextureID p_src_texture, TextureLayout p_src_texture_layout, TextureID p_dst_texture, TextureLayout p_dst_texture_layout, VectorView<TextureCopyRegion> p_regions) override final;
	virtual void command_resolve_texture(CommandBufferID p_cmd_buffer, TextureID p_src_texture, TextureLayout p_src_texture_layout, uint32_t p_src_layer, uint32_t p_src_mipmap, TextureID p_dst_texture, TextureLayout p_dst_texture_layout, uint32_t p_dst_layer, uint32_t p_dst_mipmap) override final;
	virtual void command_clear_color_texture(CommandBufferID p_cmd_buffer, TextureID p_texture, TextureLayout p_texture_layout, const Color &p_color, const TextureSubresourceRange &p_subresources) override final;
	virtual void command_clear_depth_stencil_texture(CommandBufferID p_cmd_buffer, TextureID p_texture, TextureLayout p_texture_layout, float p_depth, uint8_t p_stencil, const TextureSubresourceRange &p_subresources) override final;

public:
	virtual void command_copy_buffer_to_texture(CommandBufferID p_cmd_buffer, BufferID p_src_buffer, TextureID p_dst_texture, TextureLayout p_dst_texture_layout, VectorView<BufferTextureCopyRegion> p_regions) override final;
	virtual void command_copy_texture_to_buffer(CommandBufferID p_cmd_buffer, TextureID p_src_texture, TextureLayout p_src_texture_layout, BufferID p_dst_buffer, VectorView<BufferTextureCopyRegion> p_regions) override final;

	/******************/
	/**** PIPELINE ****/
	/******************/

	using PipelineInfo = Pair<Pair<Microsoft::WRL::ComPtr<ID3D12PipelineState>, const ShaderInfo *>, Pair<const VertexFormatInfo *, DynParams>>;

	virtual void pipeline_free(PipelineID p_pipeline) override final;

public:
	// ----- BINDING -----

	virtual void command_bind_push_constants(CommandBufferID p_cmd_buffer, ShaderID p_shader, uint32_t p_dst_first_index, VectorView<uint32_t> p_data) override final;

	// ----- CACHE -----

	virtual bool pipeline_cache_create(const Vector<uint8_t> &p_data) override final;
	virtual void pipeline_cache_free() override final;
	virtual size_t pipeline_cache_query_size() override final;
	virtual Vector<uint8_t> pipeline_cache_serialize() override final;

	/*******************/
	/**** RENDERING ****/
	/*******************/

	// ----- SUBPASS -----


public:
	virtual RenderPassID render_pass_create(VectorView<Attachment> p_attachments, VectorView<Subpass> p_subpasses, VectorView<SubpassDependency> p_subpass_dependencies, uint32_t p_view_count, AttachmentReference p_fragment_density_map_attachment) override final;
	virtual void render_pass_free(RenderPassID p_render_pass) override final;

	// ----- COMMANDS -----

	virtual void command_begin_render_pass(CommandBufferID p_cmd_buffer, RenderPassID p_render_pass, FramebufferID p_framebuffer, CommandBufferType p_cmd_buffer_type, const Rect2i &p_rect, VectorView<RenderPassClearValue> p_clear_values) override final;

private:
	void _render_pass_enhanced_barriers_flush(CommandBufferID p_cmd_buffer);
	void _end_render_pass(CommandBufferID p_cmd_buffer);

public:
	virtual void command_end_render_pass(CommandBufferID p_cmd_buffer) override final;
	virtual void command_next_render_subpass(CommandBufferID p_cmd_buffer, CommandBufferType p_cmd_buffer_type) override final;
	virtual void command_render_set_viewport(CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_viewports) override final;
	virtual void command_render_set_scissor(CommandBufferID p_cmd_buffer, VectorView<Rect2i> p_scissors) override final;

	virtual void command_render_clear_attachments(CommandBufferID p_cmd_buffer, VectorView<AttachmentClear> p_attachment_clears, VectorView<Rect2i> p_rects) override final;

	// Binding.
	virtual void command_bind_render_pipeline(CommandBufferID p_cmd_buffer, PipelineID p_pipeline) override final;
	virtual void command_bind_render_uniform_sets(CommandBufferID p_cmd_buffer, VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count, uint32_t p_dynamic_offsets) override final;

	// Drawing.
	virtual void command_render_draw(CommandBufferID p_cmd_buffer, uint32_t p_vertex_count, uint32_t p_instance_count, uint32_t p_base_vertex, uint32_t p_first_instance) override final;
	virtual void command_render_draw_indexed(CommandBufferID p_cmd_buffer, uint32_t p_index_count, uint32_t p_instance_count, uint32_t p_first_index, int32_t p_vertex_offset, uint32_t p_first_instance) override final;
	virtual void command_render_draw_indexed_indirect(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count, uint32_t p_stride) override final;
	virtual void command_render_draw_indexed_indirect_count(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer, uint64_t p_count_buffer_offset, uint32_t p_max_draw_count, uint32_t p_stride) override final;
	virtual void command_render_draw_indirect(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, uint32_t p_draw_count, uint32_t p_stride) override final;
	virtual void command_render_draw_indirect_count(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset, BufferID p_count_buffer, uint64_t p_count_buffer_offset, uint32_t p_max_draw_count, uint32_t p_stride) override final;

	// Buffer binding.
	virtual void command_render_bind_vertex_buffers(CommandBufferID p_cmd_buffer, uint32_t p_binding_count, const BufferID *p_buffers, const uint64_t *p_offsets, uint64_t p_dynamic_offsets) override final;
	virtual void command_render_bind_index_buffer(CommandBufferID p_cmd_buffer, BufferID p_buffer, IndexBufferFormat p_format, uint64_t p_offset) override final;

private:
	void _bind_vertex_buffers(CommandBufferInfo *p_cmd_buf_info);

public:
	// Dynamic state.
	virtual void command_render_set_blend_constants(CommandBufferID p_cmd_buffer, const Color &p_constants) override final;
	virtual void command_render_set_line_width(CommandBufferID p_cmd_buffer, float p_width) override final;

	// ----- PIPELINE -----

public:
	virtual PipelineID render_pipeline_create(
			ShaderID p_shader,
			VertexFormatID p_vertex_format,
			RenderPrimitive p_render_primitive,
			PipelineRasterizationState p_rasterization_state,
			PipelineMultisampleState p_multisample_state,
			PipelineDepthStencilState p_depth_stencil_state,
			PipelineColorBlendState p_blend_state,
			VectorView<int32_t> p_color_attachments,
			uint32_t p_dynamic_state,
			RenderPassID p_render_pass,
			uint32_t p_render_subpass,
			VectorView<PipelineSpecializationConstant> p_specialization_constants) override final;

	/*****************/
	/**** COMPUTE ****/
	/*****************/

	// ----- COMMANDS -----

	// Binding.
	virtual void command_bind_compute_pipeline(CommandBufferID p_cmd_buffer, PipelineID p_pipeline) override final;
	virtual void command_bind_compute_uniform_sets(CommandBufferID p_cmd_buffer, VectorView<UniformSetID> p_uniform_sets, ShaderID p_shader, uint32_t p_first_set_index, uint32_t p_set_count, uint32_t p_dynamic_offsets) override final;

	// Dispatching.
	virtual void command_compute_dispatch(CommandBufferID p_cmd_buffer, uint32_t p_x_groups, uint32_t p_y_groups, uint32_t p_z_groups) override final;
	virtual void command_compute_dispatch_indirect(CommandBufferID p_cmd_buffer, BufferID p_indirect_buffer, uint64_t p_offset) override final;

	// ----- PIPELINE -----

	virtual PipelineID compute_pipeline_create(ShaderID p_shader, VectorView<PipelineSpecializationConstant> p_specialization_constants) override final;

	/*****************/
	/**** QUERIES ****/
	/*****************/

	// ----- TIMESTAMP -----

private:
	using TimestampQueryPoolInfo = Pair<Pair<Microsoft::WRL::ComPtr<ID3D12QueryHeap>, uint32_t>, Microsoft::WRL::ComPtr<D3D12MA::Allocation>>;

public:
	// Basic.
	virtual QueryPoolID timestamp_query_pool_create(uint32_t p_query_count) override final;
	virtual void timestamp_query_pool_free(QueryPoolID p_pool_id) override final;
	virtual void timestamp_query_pool_get_results(QueryPoolID p_pool_id, uint32_t p_query_count, uint64_t *r_results) override final;
	virtual uint64_t timestamp_query_result_to_time(uint64_t p_result) override final;

	// Commands.
	virtual void command_timestamp_query_pool_reset(CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_query_count) override final;
	virtual void command_timestamp_write(CommandBufferID p_cmd_buffer, QueryPoolID p_pool_id, uint32_t p_index) override final;

	/****************/
	/**** LABELS ****/
	/****************/

	virtual void command_begin_label(CommandBufferID p_cmd_buffer, const char *p_label_name, const Color &p_color) override final;
	virtual void command_end_label(CommandBufferID p_cmd_buffer) override final;

	/****************/
	/**** DEBUG *****/
	/****************/
	virtual void command_insert_breadcrumb(CommandBufferID p_cmd_buffer, uint32_t p_data) override final;

	/********************/
	/**** SUBMISSION ****/
	/********************/
private:
	using FrameInfo = Pair<LocalVector<DescriptorHeap::Allocation>, uint32_t>;
	TightLocalVector<FrameInfo> frames;
	uint32_t frame_idx = 0;
	uint32_t frames_drawn = 0;
	bool segment_begun = false;
	HashMap<uint64_t, bool> has_comp_alpha;

public:
	virtual void begin_segment(uint32_t p_frame_index, uint32_t p_frames_drawn) override final;
	virtual void end_segment() override final;

	/**************/
	/**** MISC ****/
	/**************/

	virtual void set_object_name(ObjectType p_type, ID p_driver_id, const String &p_name) override final;
	virtual uint64_t get_resource_native_handle(DriverResource p_type, ID p_driver_id) override final;
	virtual uint64_t get_total_memory_used() override final;
	virtual uint64_t get_lazily_memory_used() override final;
	virtual uint64_t limit_get(Limit p_limit) override final;
	virtual uint64_t api_trait_get(ApiTrait p_trait) override final;
	virtual bool has_feature(Features p_feature) override final;
	virtual const MultiviewCapabilities &get_multiview_capabilities() override final;
	virtual const FragmentShadingRateCapabilities &get_fragment_shading_rate_capabilities() override final;
	virtual const FragmentDensityMapCapabilities &get_fragment_density_map_capabilities() override final;
	virtual String get_api_name() const override final;
	virtual String get_api_version() const override final;
	virtual String get_pipeline_cache_uuid() const override final;
	virtual const Capabilities &get_capabilities() const override final;
	virtual const RenderingShaderContainerFormat &get_shader_container_format() const override final;

	virtual bool is_composite_alpha_supported(CommandQueueID p_queue) const override final;

	static bool is_in_developer_mode();

private:
	/*********************/
	/**** BOOKKEEPING ****/
	/*********************/

	using VersatileResource = VersatileResourceTemplate<
			BufferInfo,
			TextureInfo,
			TextureInfo,
			TextureInfo,
			VertexFormatInfo,
			CommandBufferInfo,
			FramebufferInfo,
			ShaderInfo,
			UniformSetInfo,
			RenderPassInfo,
			TimestampQueryPoolInfo>;
	PagedAllocator<VersatileResource, true> resources_allocator;

	/******************/

public:
	RenderingDeviceDriverD3D12(RenderingContextDriverD3D12 *p_context_driver);
	virtual ~RenderingDeviceDriverD3D12();
};

#ifdef DCOMP_ENABLED
#include <dcomp.h>
#endif

#include <wrl/client.h>

#define ARRAY_SIZE(a) std_size(a)

class RenderingContextDriverD3D12 : public RenderingContextDriver {
	Microsoft::WRL::ComPtr<ID3D12DeviceFactory> device_factory;
	Microsoft::WRL::ComPtr<IDXGIFactory2> dxgi_factory;
	TightLocalVector<Device> driver_devices;
	bool tearing_supported = false;

	Error _init_device_factory();
	Error _initialize_debug_layers();
	Error _create_dxgi_factory();
	Error _initialize_devices();

public:
	virtual Error initialize() override;
	virtual const Device &device_get(uint32_t p_device_index) const override;
	virtual uint32_t device_get_count() const override;
	virtual bool device_supports_present(uint32_t p_device_index, SurfaceID p_surface) const override;
	virtual RenderingDeviceDriver *driver_create() override;
	virtual void driver_free(RenderingDeviceDriver *p_driver) override;
	virtual SurfaceID surface_create(const void *p_platform_data) override;
	virtual void surface_set_size(SurfaceID p_surface, uint32_t p_width, uint32_t p_height) override;
	virtual void surface_set_vsync_mode(SurfaceID p_surface, DisplayServerEnums::VSyncMode p_vsync_mode) override;
	virtual DisplayServerEnums::VSyncMode surface_get_vsync_mode(SurfaceID p_surface) const override;
	virtual void surface_set_hdr_output_enabled(SurfaceID p_surface, bool p_enabled) override;
	virtual bool surface_get_hdr_output_enabled(SurfaceID p_surface) const override;
	virtual void surface_set_hdr_output_reference_luminance(SurfaceID p_surface, float p_reference_luminance) override;
	virtual float surface_get_hdr_output_reference_luminance(SurfaceID p_surface) const override;
	virtual void surface_set_hdr_output_max_luminance(SurfaceID p_surface, float p_max_luminance) override;
	virtual float surface_get_hdr_output_max_luminance(SurfaceID p_surface) const override;
	virtual void surface_set_hdr_output_linear_luminance_scale(SurfaceID p_surface, float p_linear_luminance_scale) override;
	virtual float surface_get_hdr_output_linear_luminance_scale(SurfaceID p_surface) const override;
	virtual float surface_get_hdr_output_max_value(SurfaceID p_surface) const override;
	virtual uint32_t surface_get_width(SurfaceID p_surface) const override;
	virtual uint32_t surface_get_height(SurfaceID p_surface) const override;
	virtual void surface_set_needs_resize(SurfaceID p_surface, bool p_needs_resize) override;
	virtual bool surface_get_needs_resize(SurfaceID p_surface) const override;
	virtual void surface_destroy(SurfaceID p_surface) override;
	virtual bool is_debug_utils_enabled() const override;

	// Platform-specific data for the Windows embedded in this driver.
	using WindowPlatformData = HWND;

	// D3D12-only methods.
	struct Surface {
		HWND hwnd = nullptr;
		uint32_t width = 0;
		uint32_t height = 0;
		DisplayServerEnums::VSyncMode vsync_mode = DisplayServerEnums::VSYNC_ENABLED;
		bool needs_resize = false;

		bool hdr_output = false;
		// BT.2408 recommendation of 203 nits for HDR Reference White, rounded to 200
		// to be a more pleasant player-facing value. This value is used by Steam
		// Deck and other Windows emulation that does not provide an SDRWhiteLevel.
		float hdr_reference_luminance = 200.0f;
		float hdr_max_luminance = 1000.0f;
		float hdr_linear_luminance_scale = 80.0f;

#ifdef DCOMP_ENABLED
		Microsoft::WRL::ComPtr<IDCompositionDevice> composition_device;
		Microsoft::WRL::ComPtr<IDCompositionTarget> composition_target;
		Microsoft::WRL::ComPtr<IDCompositionVisual> composition_visual;
#endif
	};

	HMODULE lib_d3d12 = nullptr;
	HMODULE lib_dxgi = nullptr;
#ifdef DCOMP_ENABLED
	HMODULE lib_dcomp = nullptr;
#endif

	IDXGIAdapter1 *create_adapter(uint32_t p_adapter_index) const;
	ID3D12DeviceFactory *device_factory_get() const;
	IDXGIFactory2 *dxgi_factory_get();
	bool get_tearing_supported() const;
	bool use_validation_layers() const;

	RenderingContextDriverD3D12();
	virtual ~RenderingContextDriverD3D12() override;
};

namespace D3D12Hooks
{
inline bool _is_bound = false;

inline D3D_FEATURE_LEVEL _default_get_feature_level() { return D3D_FEATURE_LEVEL_11_0; }
inline LUID _default_get_adapter_luid() { return {}; }
inline void _default_set_device(ID3D12Device* p_device) { (void)p_device; }
inline void _default_set_command_queue(ID3D12CommandQueue* p_queue) { (void)p_queue; }
inline void _default_cleanup_device() {}

inline bool is_bound() { return _is_bound; }

inline D3D_FEATURE_LEVEL (*get_feature_level)() = &_default_get_feature_level;
inline LUID (*get_adapter_luid)() = &_default_get_adapter_luid;
inline void (*set_device)(ID3D12Device* p_device) = &_default_set_device;
inline void (*set_command_queue)(ID3D12CommandQueue* p_queue) = &_default_set_command_queue;
inline void (*cleanup_device)() = &_default_cleanup_device;

template <typename Impl> inline void bind()
{
	get_feature_level = &Impl::get_feature_level;
	get_adapter_luid = &Impl::get_adapter_luid;
	set_device = &Impl::set_device;
	set_command_queue = &Impl::set_command_queue;
	cleanup_device = &Impl::cleanup_device;
	_is_bound = true;
}

void reset();
} // namespace D3D12Hooks

#include <windows.h>

void compute_dxil_hash(const BYTE *pData, UINT byteCount, BYTE *pOutHash);

#endif // defined(D3D12_ENABLED)

#endif // !VOLTAIRE_GAME_MODULE

#include "servers/rendering/rendering_metal_vk_web.hh"

#endif // SERVERS_RENDERING_BACKENDS_H
