/**************************************************************************/
/*  rendering_forward_mobile_rd.cc                                        */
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
#define VOLTAIRE_BACKEND_DRIVERS 1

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
#include "main/splash.gen.h"


// ---------------------------------------------------------------------------
// RendererRD::LightStorage
// ---------------------------------------------------------------------------

using namespace RendererRD;

bool RendererRD::LightStorage::free(RID p_rid)
{
	if (owns_reflection_probe(p_rid)) {
		reflection_probe_free(p_rid);
		return true;
	}
	else if (owns_reflection_atlas(p_rid)) {
		reflection_atlas_free(p_rid);
		return true;
	}
	else if (owns_reflection_probe_instance(p_rid)) {
		reflection_probe_instance_free(p_rid);
		return true;
	}
	else if (owns_light(p_rid)) {
		light_free(p_rid);
		return true;
	}
	else if (owns_light_instance(p_rid)) {
		light_instance_free(p_rid);
		return true;
	}
	else if (owns_lightmap(p_rid)) {
		lightmap_free(p_rid);
		return true;
	}
	else if (owns_lightmap_instance(p_rid)) {
		lightmap_instance_free(p_rid);
		return true;
	}
	else if (owns_shadow_atlas(p_rid)) {
		shadow_atlas_free(p_rid);
		return true;
	}

	return false;
}

ForwardIDType RendererRD::LightStorage::_light_type_to_forward_id_type(RSE::LightType p_type)
{
	switch (p_type) {
	case RSE::LIGHT_OMNI: {
		return FORWARD_ID_TYPE_OMNI_LIGHT;
	} break;
	case RSE::LIGHT_SPOT: {
		return FORWARD_ID_TYPE_SPOT_LIGHT;
	} break;
	case RSE::LIGHT_AREA: {
		return FORWARD_ID_TYPE_AREA_LIGHT;
	} break;
	default: {
		CRASH_NOW_MSG("Supplied LightType has no equivalent forward type.");
	} break;
	}
	return FORWARD_ID_TYPE_OMNI_LIGHT; // unreachable
}

void RendererRD::LightStorage::_light_initialize(RID p_light, RSE::LightType p_type)
{
	Light light;
	light.type = p_type;

	light.param[RSE::LIGHT_PARAM_ENERGY] = 1.0;
	light.param[RSE::LIGHT_PARAM_INDIRECT_ENERGY] = 1.0;
	light.param[RSE::LIGHT_PARAM_VOLUMETRIC_FOG_ENERGY] = 1.0;
	light.param[RSE::LIGHT_PARAM_SPECULAR] = 0.5;
	light.param[RSE::LIGHT_PARAM_RANGE] = 1.0;
	light.param[RSE::LIGHT_PARAM_SIZE] = 0.0;
	light.param[RSE::LIGHT_PARAM_ATTENUATION] = 1.0;
	light.param[RSE::LIGHT_PARAM_SPOT_ANGLE] = 45;
	light.param[RSE::LIGHT_PARAM_SPOT_ATTENUATION] = 1.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_MAX_DISTANCE] = 0;
	light.param[RSE::LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET] = 0.1;
	light.param[RSE::LIGHT_PARAM_SHADOW_SPLIT_2_OFFSET] = 0.3;
	light.param[RSE::LIGHT_PARAM_SHADOW_SPLIT_3_OFFSET] = 0.6;
	light.param[RSE::LIGHT_PARAM_SHADOW_FADE_START] = 0.8;
	light.param[RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS] = 1.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_BIAS] = 0.02;
	light.param[RSE::LIGHT_PARAM_SHADOW_OPACITY] = 1.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_BLUR] = 0;
	light.param[RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE] = 20.0;
	light.param[RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS] = 0.05;
	light.param[RSE::LIGHT_PARAM_INTENSITY] = p_type == RSE::LIGHT_DIRECTIONAL ? 100000.0 : 1000.0;

	light_owner.initialize_rid(p_light, light);
}

RID RendererRD::LightStorage::directional_light_allocate() { return light_owner.allocate_rid(); }

void RendererRD::LightStorage::directional_light_initialize(RID p_light)
{
	_light_initialize(p_light, RSE::LIGHT_DIRECTIONAL);
}

RID RendererRD::LightStorage::omni_light_allocate() { return light_owner.allocate_rid(); }

void RendererRD::LightStorage::omni_light_initialize(RID p_light)
{
	_light_initialize(p_light, RSE::LIGHT_OMNI);
}

RID RendererRD::LightStorage::spot_light_allocate() { return light_owner.allocate_rid(); }

void RendererRD::LightStorage::spot_light_initialize(RID p_light)
{
	_light_initialize(p_light, RSE::LIGHT_SPOT);
}

RID RendererRD::LightStorage::area_light_allocate() { return light_owner.allocate_rid(); }

void RendererRD::LightStorage::area_light_initialize(RID p_rid)
{
	_light_initialize(p_rid, RSE::LIGHT_AREA);
}

void RendererRD::LightStorage::light_free(RID p_rid)
{
	light_set_projector(p_rid, RID());	  // clear projector
	light_area_set_texture(p_rid, RID()); // clear area texture

	// delete the texture
	Light* light = light_owner.get_or_null(p_rid);
	light->dependency.deleted_notify(p_rid);
	light_owner.free(p_rid);
}

void RendererRD::LightStorage::light_set_color(RID p_light, const Color& p_color)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->color = p_color;
}

void RendererRD::LightStorage::light_set_param(RID p_light, RSE::LightParam p_param, float p_value)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);
	ERR_FAIL_INDEX(p_param, RSE::LIGHT_PARAM_MAX);

	if (light->param[p_param] == p_value) {
		return;
	}

	switch (p_param) {
	case RSE::LIGHT_PARAM_RANGE:
	case RSE::LIGHT_PARAM_SPOT_ANGLE:
	case RSE::LIGHT_PARAM_SHADOW_MAX_DISTANCE:
	case RSE::LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET:
	case RSE::LIGHT_PARAM_SHADOW_SPLIT_2_OFFSET:
	case RSE::LIGHT_PARAM_SHADOW_SPLIT_3_OFFSET:
	case RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS:
	case RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE:
	case RSE::LIGHT_PARAM_SHADOW_BIAS: {
		light->version++;
		light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
	} break;
	case RSE::LIGHT_PARAM_SIZE: {
		if ((light->param[p_param] > CMP_EPSILON) != (p_value > CMP_EPSILON)) {
			// changing from no size to size and the opposite
			light->dependency.changed_notify(
				Dependency::DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR);
		}
	} break;
	default: {
	}
	}

	light->param[p_param] = p_value;
}

void RendererRD::LightStorage::light_set_shadow(RID p_light, bool p_enabled)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);
	light->shadow = p_enabled;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void RendererRD::LightStorage::light_set_projector(RID p_light, RID p_texture)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	if (light->projector == p_texture) {
		return;
	}

	ERR_FAIL_COND(p_texture.is_valid() && !RendererRD::TextureStorage::owns_texture(p_texture));

	if (light->type != RSE::LIGHT_DIRECTIONAL && light->projector.is_valid()) {
		RendererRD::TextureStorage::texture_remove_from_decal_atlas(
			light->projector, light->type == RSE::LIGHT_OMNI);
	}

	light->projector = p_texture;

	if (light->type != RSE::LIGHT_DIRECTIONAL) {
		if (light->projector.is_valid()) {
			RendererRD::TextureStorage::texture_add_to_decal_atlas(
				light->projector, light->type == RSE::LIGHT_OMNI);
		}
		light->dependency.changed_notify(
			Dependency::DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR);
	}
}

void RendererRD::LightStorage::light_set_negative(RID p_light, bool p_enable)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->negative = p_enable;
}

void RendererRD::LightStorage::light_set_cull_mask(RID p_light, uint32_t p_mask)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->cull_mask = p_mask;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_CULL_MASK);
}

void RendererRD::LightStorage::light_set_distance_fade(
	RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->distance_fade = p_enabled;
	light->distance_fade_begin = p_begin;
	light->distance_fade_shadow = p_shadow;
	light->distance_fade_length = p_length;
}

void RendererRD::LightStorage::light_set_reverse_cull_face_mode(RID p_light, bool p_enabled)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->reverse_cull = p_enabled;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void RendererRD::LightStorage::light_set_shadow_caster_mask(RID p_light, uint32_t p_caster_mask)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->shadow_caster_mask = p_caster_mask;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

uint32_t RendererRD::LightStorage::light_get_shadow_caster_mask(RID p_light)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->shadow_caster_mask;
}

void RendererRD::LightStorage::light_set_bake_mode(RID p_light, RSE::LightBakeMode p_bake_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->bake_mode = p_bake_mode;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void RendererRD::LightStorage::light_set_max_sdfgi_cascade(RID p_light, uint32_t p_cascade)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->max_sdfgi_cascade = p_cascade;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void RendererRD::LightStorage::light_omni_set_shadow_mode(
	RID p_light, RSE::LightOmniShadowMode p_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->omni_shadow_mode = p_mode;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);

	if (p_mode == RSE::LIGHT_OMNI_SHADOW_DUAL_PARABOLOID) {
		shadow_dual_paraboloid_used = true;
	}
	else if (p_mode == RSE::LIGHT_OMNI_SHADOW_CUBE) {
		shadow_cubemaps_used = true;
	}
}

RSE::LightOmniShadowMode RendererRD::LightStorage::light_omni_get_shadow_mode(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_OMNI_SHADOW_CUBE);

	return light->omni_shadow_mode;
}

void RendererRD::LightStorage::light_directional_set_shadow_mode(
	RID p_light, RSE::LightDirectionalShadowMode p_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->directional_shadow_mode = p_mode;
	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void RendererRD::LightStorage::light_directional_set_blend_splits(RID p_light, bool p_enable)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->directional_blend_splits = p_enable;
	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

bool RendererRD::LightStorage::light_directional_get_blend_splits(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, false);

	return light->directional_blend_splits;
}

void RendererRD::LightStorage::light_directional_set_sky_mode(
	RID p_light, RSE::LightDirectionalSkyMode p_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->directional_sky_mode = p_mode;
}

RSE::LightDirectionalSkyMode RendererRD::LightStorage::light_directional_get_sky_mode(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_AND_SKY);

	return light->directional_sky_mode;
}

RSE::LightDirectionalShadowMode RendererRD::LightStorage::light_directional_get_shadow_mode(
	RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL);

	return light->directional_shadow_mode;
}

void RendererRD::LightStorage::light_area_set_size(RID p_light, const Vector2& p_size)
{
	Light* light = light_owner.get_or_null(p_light);
	light->area_size = p_size.maxf(0.0f);
	// The range in which objects are illuminated change, so the z-range of the shadow map needs to
	// adjust accordingly.
	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

Vector2 RendererRD::LightStorage::light_area_get_size(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	return light->area_size;
}

void RendererRD::LightStorage::light_area_set_normalize_energy(RID p_light, bool p_enabled)
{
	Light* light = light_owner.get_or_null(p_light);
	light->area_normalize_energy = p_enabled;
}

bool RendererRD::LightStorage::light_area_get_normalize_energy(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	return light->area_normalize_energy;
}

void RendererRD::LightStorage::light_area_set_texture(RID p_light, RID p_texture)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	if (light->area_texture == p_texture) {
		return;
	}

	ERR_FAIL_COND(p_texture.is_valid() && !RendererRD::TextureStorage::owns_texture(p_texture));

	if (light->area_texture.is_valid()) {
		RendererRD::TextureStorage::texture_remove_from_area_light_atlas(light->area_texture);
	}

	light->area_texture = p_texture;

	if (light->area_texture.is_valid()) {
		RendererRD::TextureStorage::texture_add_to_area_light_atlas(light->area_texture);
	}
	light->dependency.changed_notify(
		Dependency::DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR);
}

RID RendererRD::LightStorage::light_area_get_texture(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	return light->area_texture;
}

uint32_t RendererRD::LightStorage::light_get_max_sdfgi_cascade(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->max_sdfgi_cascade;
}

RSE::LightBakeMode RendererRD::LightStorage::light_get_bake_mode(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_BAKE_DISABLED);

	return light->bake_mode;
}

uint64_t RendererRD::LightStorage::light_get_version(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->version;
}

uint32_t RendererRD::LightStorage::light_get_cull_mask(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->cull_mask;
}

AABB RendererRD::LightStorage::light_get_aabb(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, AABB());

	switch (light->type) {
	case RSE::LIGHT_SPOT: {
		float len = light->param[RSE::LIGHT_PARAM_RANGE];
		float angle = Math::deg_to_rad(light->param[RSE::LIGHT_PARAM_SPOT_ANGLE]);

		if (angle > Math::PI * 0.5) {
			// Light casts backwards as well.
			return AABB(Vector3(-1, -1, -1) * len, Vector3(2, 2, 2) * len);
		}

		float size = Math::sin(angle) * len;
		return AABB(Vector3(-size, -size, -len), Vector3(size * 2, size * 2, len));
	};
	case RSE::LIGHT_OMNI: {
		float r = light->param[RSE::LIGHT_PARAM_RANGE];
		return AABB(-Vector3(r, r, r), Vector3(r, r, r) * 2);
	};
	case RSE::LIGHT_AREA: {
		float len = light->param[RSE::LIGHT_PARAM_RANGE];
		float width = light->area_size.x / 2.0 + len;
		float height = light->area_size.y / 2.0 + len;
		return AABB(-Vector3(width, height, 0), Vector3(width * 2, height * 2, -len));
	};
	case RSE::LIGHT_DIRECTIONAL: {
		return AABB();
	};
	}

	ERR_FAIL_V(AABB());
}

Dependency* RendererRD::LightStorage::light_get_dependency(RID p_light)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, nullptr);

	return &light->dependency;
}

RID RendererRD::LightStorage::light_instance_create(RID p_light)
{
	RID li = light_instance_owner.make_rid(LightInstance());

	LightInstance* light_instance = light_instance_owner.get_or_null(li);

	light_instance->self = li;
	light_instance->light = p_light;
	light_instance->light_type = light_get_type(p_light);
	if (light_instance->light_type != RSE::LIGHT_DIRECTIONAL) {
		ForwardIDType forward_id_type = _light_type_to_forward_id_type(light_instance->light_type);
		light_instance->forward_id = ForwardIDStorage::allocate_forward_id(forward_id_type);
	}

	return li;
}

void RendererRD::LightStorage::light_instance_free(RID p_light)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light);

	// remove from shadow atlases..
	for (const RID& E : light_instance->shadow_atlases) {
		ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(E);
		ERR_CONTINUE(!tuple_get<9>(*shadow_atlas).has(p_light));
		uint32_t key = tuple_get<9>(*shadow_atlas)[p_light];
		uint32_t q = (key >> QUADRANT_SHIFT) & 0x3;
		uint32_t s = key & SHADOW_INDEX_MASK;

		tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[q]).write[s]) = RID();

		if (key & OMNI_LIGHT_FLAG) {
			// Omni lights use two atlas spots, make sure to clear the other as well
			tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[q]).write[s + 1]) = RID();
		}

		tuple_get<9>(*shadow_atlas).erase(p_light);
	}

	if (light_instance->light_type != RSE::LIGHT_DIRECTIONAL) {
		ForwardIDType forward_id_type = _light_type_to_forward_id_type(light_instance->light_type);
		ForwardIDStorage::free_forward_id(forward_id_type, light_instance->forward_id);
	}
	light_instance_owner.free(p_light);
}

void RendererRD::LightStorage::light_instance_set_transform(
	RID p_light_instance, const Transform3D& p_transform)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	light_instance->transform = p_transform;
}

void RendererRD::LightStorage::light_instance_set_aabb(RID p_light_instance, const AABB& p_aabb)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	light_instance->aabb = p_aabb;
}

void RendererRD::LightStorage::light_instance_set_shadow_transform(RID p_light_instance,
	const Projection& p_projection, const Transform3D& p_transform, float p_far, float p_split,
	int p_pass, float p_shadow_texel_size, float p_bias_scale, float p_range_begin,
	const Vector2& p_uv_scale)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	ERR_FAIL_INDEX(p_pass, 6);

	tuple_get<0>(light_instance->shadow_transform[p_pass]) = p_projection;
	tuple_get<1>(light_instance->shadow_transform[p_pass]) = p_transform;
	tuple_get<2>(light_instance->shadow_transform[p_pass]) = p_far;
	tuple_get<3>(light_instance->shadow_transform[p_pass]) = p_split;
	tuple_get<4>(light_instance->shadow_transform[p_pass]) = p_bias_scale;
	tuple_get<6>(light_instance->shadow_transform[p_pass]) = p_range_begin;
	tuple_get<5>(light_instance->shadow_transform[p_pass]) = p_shadow_texel_size;
	tuple_get<8>(light_instance->shadow_transform[p_pass]) = p_uv_scale;
}

void RendererRD::LightStorage::light_instance_mark_visible(RID p_light_instance)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	light_instance->last_scene_pass = RendererSceneRenderRD::get_scene_pass();
}

void RendererRD::LightStorage::free_light_data()
{
	if (directional_light_buffer.is_valid()) {
		RD::free_rid(directional_light_buffer);
		directional_light_buffer = RID();
	}

	if (omni_light_buffer.is_valid()) {
		RD::free_rid(omni_light_buffer);
		omni_light_buffer = RID();
	}

	if (spot_light_buffer.is_valid()) {
		RD::free_rid(spot_light_buffer);
		spot_light_buffer = RID();
	}

	if (area_light_buffer.is_valid()) {
		RD::free_rid(area_light_buffer);
		area_light_buffer = RID();
	}

	if (directional_lights != nullptr) {
		memdelete_arr(directional_lights);
		directional_lights = nullptr;
	}

	if (omni_lights != nullptr) {
		memdelete_arr(omni_lights);
		omni_lights = nullptr;
	}

	if (spot_lights != nullptr) {
		memdelete_arr(spot_lights);
		spot_lights = nullptr;
	}

	if (area_lights != nullptr) {
		memdelete_arr(area_lights);
		area_lights = nullptr;
	}

	if (omni_light_sort != nullptr) {
		memdelete_arr(omni_light_sort);
		omni_light_sort = nullptr;
	}

	if (spot_light_sort != nullptr) {
		memdelete_arr(spot_light_sort);
		spot_light_sort = nullptr;
	}

	if (area_light_sort != nullptr) {
		memdelete_arr(area_light_sort);
		area_light_sort = nullptr;
	}
}

void RendererRD::LightStorage::initialize()
{
	directional_shadow_size = 4096;
	directional_shadow_use_16_bits = true;
	using_lightmap_array = true;

	uint64_t textures_per_stage = RD::limit_get(RDC::LIMIT_MAX_TEXTURES_PER_SHADER_STAGE);
	int lm_count = (textures_per_stage <= 256) ? 32 : 1024;
	lightmap_textures.resize(lm_count);
	shadowmask_textures.resize(lm_count);

	RID default_white_array = TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
	for (int i = 0; i < lm_count; i++) {
		lightmap_textures.write[i] = default_white_array;
		shadowmask_textures.write[i] = default_white_array;
	}
}

void RendererRD::LightStorage::set_max_lights(const uint32_t p_max_lights)
{
	free_light_data();
	max_lights = p_max_lights;

	uint32_t light_buffer_size = max_lights * sizeof(LightData);
	omni_lights = memnew_arr(LightData, max_lights);
	omni_light_buffer = RD::storage_buffer_create(light_buffer_size);
	omni_light_sort = memnew_arr_template<InstanceSort<LightInstance, Light>>(max_lights);

	spot_lights = memnew_arr(LightData, max_lights);
	spot_light_buffer = RD::storage_buffer_create(light_buffer_size);
	spot_light_sort = memnew_arr_template<InstanceSort<LightInstance, Light>>(max_lights);

	area_lights = memnew_arr(LightData, max_lights);
	area_light_buffer = RD::storage_buffer_create(light_buffer_size);
	area_light_sort = memnew_arr_template<InstanceSort<LightInstance, Light>>(max_lights);

	max_directional_lights = RendererSceneRender::MAX_DIRECTIONAL_LIGHTS;
	uint32_t directional_light_buffer_size = max_directional_lights * sizeof(DirectionalLightData);
	directional_lights = memnew_arr(DirectionalLightData, max_directional_lights);
	directional_light_buffer = RD::uniform_buffer_create(directional_light_buffer_size);
}

void RendererRD::LightStorage::update_light_buffers(RenderDataRD* p_render_data,
	const PagedArray<RID>& p_lights, const Transform3D& p_camera_transform, RID p_shadow_atlas,
	bool p_using_shadows, uint32_t& r_directional_light_count, uint32_t& r_positional_light_count,
	bool& r_directional_light_soft_shadows)
{
	Transform3D inverse_transform = p_camera_transform.affine_inverse();

	r_directional_light_count = 0;
	r_positional_light_count = 0;

	omni_light_count = 0;
	spot_light_count = 0;
	area_light_count = 0;

	r_directional_light_soft_shadows = false;

	for (int i = 0; i < (int)p_lights.size(); i++) {
		LightInstance* light_instance = light_instance_owner.get_or_null(p_lights[i]);
		if (!light_instance) {
			continue;
		}
		Light* light = light_owner.get_or_null(light_instance->light);

		ERR_CONTINUE(light == nullptr);

		switch (light->type) {
		case RSE::LIGHT_DIRECTIONAL: {
			if (r_directional_light_count >= max_directional_lights ||
				light->directional_sky_mode == RSE::LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY) {
				continue;
			}

			DirectionalLightData& light_data = directional_lights[r_directional_light_count];

			Transform3D light_transform = light_instance->transform;

			Vector3 direction =
				inverse_transform.basis.xform(light_transform.basis.xform(Vector3(0, 0, 1)))
					.normalized();

			light_data.direction[0] = direction.x;
			light_data.direction[1] = direction.y;
			light_data.direction[2] = direction.z;

			float sign = light->negative ? -1 : 1;

			light_data.energy = sign * light->param[RSE::LIGHT_PARAM_ENERGY];

			if (RendererSceneRenderRD::is_using_physical_light_units()) {
				light_data.energy *= light->param[RSE::LIGHT_PARAM_INTENSITY];
			}
			else {
				light_data.energy *= Math::PI;
			}

			if (p_render_data->camera_attributes.is_valid()) {
				light_data.energy *=
					RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
						p_render_data->camera_attributes);
			}

			Color linear_col = light->color.srgb_to_linear();
			light_data.color[0] = linear_col.r;
			light_data.color[1] = linear_col.g;
			light_data.color[2] = linear_col.b;

			light_data.specular = light->param[RSE::LIGHT_PARAM_SPECULAR];
			light_data.volumetric_fog_energy = light->param[RSE::LIGHT_PARAM_VOLUMETRIC_FOG_ENERGY];
			light_data.mask = light->cull_mask;

			float size = light->param[RSE::LIGHT_PARAM_SIZE];

			light_data.size = 1.0 - Math::cos(Math::deg_to_rad(size)); // angle to cosine offset

			light_data.shadow_opacity = (p_using_shadows && light->shadow)
											? light->param[RSE::LIGHT_PARAM_SHADOW_OPACITY]
											: 0.0;

			float angular_diameter = light->param[RSE::LIGHT_PARAM_SIZE];
			if (angular_diameter > 0.0) {
				// I know tan(0) is 0, but let's not risk it with numerical precision.
				// technically this will keep expanding until reaching the sun, but all we care
				// is expand until we reach the radius of the near plane (there can't be more
				// occluders than that)
				angular_diameter = Math::tan(Math::deg_to_rad(angular_diameter));
				if (light->shadow && light->param[RSE::LIGHT_PARAM_SHADOW_BLUR] > 0.0) {
					// Only enable PCSS-like soft shadows if blurring is enabled.
					// Otherwise, performance would decrease with no visual difference.
					r_directional_light_soft_shadows = true;
				}
			}
			else {
				angular_diameter = 0.0;
			}

			light_data.bake_mode = light->bake_mode;

			if (light_data.shadow_opacity > 0.001) {
				RSE::LightDirectionalShadowMode smode = light->directional_shadow_mode;

				light_data.soft_shadow_scale = light->param[RSE::LIGHT_PARAM_SHADOW_BLUR];
				light_data.softshadow_angle = angular_diameter;

				if (angular_diameter <= 0.0) {
					light_data.soft_shadow_scale *= RendererSceneRenderRD::
						directional_shadow_quality_radius_get(); // Only use quality radius
																 // for PCF
				}

				int limit =
					smode == RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL
						? 0
						: (smode == RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS ? 1 : 3);
				light_data.blend_splits = (smode != RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL) &&
										  light->directional_blend_splits;
				for (int j = 0; j < 4; j++) {
					Rect2 atlas_rect = tuple_get<7>(light_instance->shadow_transform[j]);
					Projection correction;
					correction.set_depth_correction(false, true, false);
					Projection matrix = correction * tuple_get<0>(light_instance->shadow_transform[j]);
					float split = tuple_get<3>(light_instance->shadow_transform[MIN(limit, j)]);

					Projection bias;
					bias.set_light_bias();
					Projection rectm;
					rectm.set_light_atlas_rect(atlas_rect);

					Transform3D modelview =
						(inverse_transform * tuple_get<1>(light_instance->shadow_transform[j]))
							.inverse();

					Projection shadow_mtx = rectm * bias * matrix * modelview;
					light_data.shadow_split_offsets[j] = split;
					float bias_scale = tuple_get<4>(light_instance->shadow_transform[j]) *
									   light_data.soft_shadow_scale;
					light_data.shadow_bias[j] =
						light->param[RSE::LIGHT_PARAM_SHADOW_BIAS] / 100.0 * bias_scale;
					light_data.shadow_normal_bias[j] =
						light->param[RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS] *
						tuple_get<5>(light_instance->shadow_transform[j]);
					light_data.shadow_transmittance_bias[j] =
						light->param[RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS] / 100.0 * bias_scale;
					light_data.shadow_z_range[j] = tuple_get<2>(light_instance->shadow_transform[j]);
					light_data.shadow_range_begin[j] =
						tuple_get<6>(light_instance->shadow_transform[j]);
					RendererRD::MaterialStorage::store_camera(
						shadow_mtx, light_data.shadow_matrices[j]);

					Vector2 uv_scale = tuple_get<8>(light_instance->shadow_transform[j]);
					uv_scale *= atlas_rect.size; // adapt to atlas size
					switch (j) {
					case 0: {
						light_data.uv_scale1[0] = uv_scale.x;
						light_data.uv_scale1[1] = uv_scale.y;
					} break;
					case 1: {
						light_data.uv_scale2[0] = uv_scale.x;
						light_data.uv_scale2[1] = uv_scale.y;
					} break;
					case 2: {
						light_data.uv_scale3[0] = uv_scale.x;
						light_data.uv_scale3[1] = uv_scale.y;
					} break;
					case 3: {
						light_data.uv_scale4[0] = uv_scale.x;
						light_data.uv_scale4[1] = uv_scale.y;
					} break;
					}
				}

				float fade_start = light->param[RSE::LIGHT_PARAM_SHADOW_FADE_START];
				light_data.fade_from = -light_data.shadow_split_offsets[3] *
									   MIN(fade_start, 0.999); // using 1.0 would break smoothstep
				light_data.fade_to = -light_data.shadow_split_offsets[3];
			}

			r_directional_light_count++;
		} break;
		case RSE::LIGHT_OMNI: {
			if (omni_light_count >= max_lights) {
				continue;
			}

			Transform3D light_transform = light_instance->transform;
			const real_t distance = p_camera_transform.origin.distance_to(light_transform.origin);

			if (light->distance_fade) {
				const float fade_begin = light->distance_fade_begin;
				const float fade_length = light->distance_fade_length;

				if (distance > fade_begin) {
					if (distance > fade_begin + fade_length) {
						// Out of range, don't draw this light to improve performance.
						continue;
					}
				}
			}

			omni_light_sort[omni_light_count].instance = light_instance;
			omni_light_sort[omni_light_count].base = light;
			omni_light_sort[omni_light_count].depth = distance;
			omni_light_count++;
		} break;
		case RSE::LIGHT_SPOT: {
			if (spot_light_count >= max_lights) {
				continue;
			}

			Transform3D light_transform = light_instance->transform;
			const real_t distance = p_camera_transform.origin.distance_to(light_transform.origin);

			if (light->distance_fade) {
				const float fade_begin = light->distance_fade_begin;
				const float fade_length = light->distance_fade_length;

				if (distance > fade_begin) {
					if (distance > fade_begin + fade_length) {
						// Out of range, don't draw this light to improve performance.
						continue;
					}
				}
			}

			spot_light_sort[spot_light_count].instance = light_instance;
			spot_light_sort[spot_light_count].base = light;
			spot_light_sort[spot_light_count].depth = distance;
			spot_light_count++;
		} break;
		case RSE::LIGHT_AREA: {
			if (area_light_count >= max_lights) {
				continue;
			}

			Transform3D light_transform = light_instance->transform;
			const real_t distance = p_camera_transform.origin.distance_to(light_transform.origin);

			if (light->distance_fade) {
				const float fade_begin = light->distance_fade_begin;
				const float fade_length = light->distance_fade_length;

				if (distance > fade_begin) {
					if (distance > fade_begin + fade_length) {
						// Out of range, don't draw this light, to improve performance.
						continue;
					}
				}
			}

			area_light_sort[area_light_count].instance = light_instance;
			area_light_sort[area_light_count].base = light;
			area_light_sort[area_light_count].depth = distance;
			area_light_count++;
		}
		}

		light_instance->last_pass = RendererCompositor::get_frame_number();
	}

	if (omni_light_count) {
		SortArray<InstanceSort<LightInstance, Light>> sorter;
		sorter.sort(omni_light_sort, omni_light_count);
	}

	if (spot_light_count) {
		SortArray<InstanceSort<LightInstance, Light>> sorter;
		sorter.sort(spot_light_sort, spot_light_count);
	}

	if (area_light_count) {
		SortArray<InstanceSort<LightInstance, Light>> sorter;
		sorter.sort(area_light_sort, area_light_count);
	}

	bool using_forward_ids = ForwardIDStorage::uses_forward_ids();

	for (uint32_t i = 0; i < (omni_light_count + spot_light_count + area_light_count); i++) {
		uint32_t index;
		LightData* light_data_ptr;
		RSE::LightType type;
		LightInstance* light_instance;
		Light* light;
		real_t distance;

		if (i >= omni_light_count + spot_light_count) {
			index = i - (omni_light_count + spot_light_count);
			light_data_ptr = &area_lights[index];
			type = RSE::LIGHT_AREA;
			light_instance = area_light_sort[index].instance;
			light = area_light_sort[index].base;
			distance = area_light_sort[index].depth;
		}
		else if (i >= omni_light_count) {
			index = i - (omni_light_count);
			light_data_ptr = &spot_lights[index];
			type = RSE::LIGHT_SPOT;
			light_instance = spot_light_sort[index].instance;
			light = spot_light_sort[index].base;
			distance = spot_light_sort[index].depth;
		}
		else {
			index = i;
			light_data_ptr = &omni_lights[index];
			type = RSE::LIGHT_OMNI;
			light_instance = omni_light_sort[index].instance;
			light = omni_light_sort[index].base;
			distance = omni_light_sort[index].depth;
		}

		if (using_forward_ids) {
			ForwardIDType forward_id_type =
				_light_type_to_forward_id_type(light_instance->light_type);
			ForwardIDStorage::map_forward_id(
				forward_id_type, light_instance->forward_id, index, light_instance->last_pass);
		}

		LightData& light_data = *light_data_ptr;
		Transform3D light_transform = light_instance->transform;

		float sign = light->negative ? -1 : 1;
		Color linear_col = light->color.srgb_to_linear();

		light_data.attenuation = light->param[RSE::LIGHT_PARAM_ATTENUATION];

		// Reuse fade begin, fade length and distance for shadow LOD determination later.
		float fade_begin = 0.0;
		float fade_shadow = 0.0;
		float fade_length = 0.0;

		float fade = 1.0;
		float shadow_opacity_fade = 1.0;
		if (light->distance_fade) {
			fade_begin = light->distance_fade_begin;
			fade_shadow = light->distance_fade_shadow;
			fade_length = light->distance_fade_length;

			// Use `smoothstep()` to make opacity changes more gradual and less noticeable to the
			// player.
			if (distance > fade_begin) {
				fade =
					Math::smoothstep(0.0f, 1.0f, 1.0f - float(distance - fade_begin) / fade_length);
			}

			if (distance > fade_shadow) {
				shadow_opacity_fade = Math::smoothstep(
					0.0f, 1.0f, 1.0f - float(distance - fade_shadow) / fade_length);
			}
		}

		float energy = sign * light->param[RSE::LIGHT_PARAM_ENERGY] * fade;

		if (RendererSceneRenderRD::is_using_physical_light_units()) {
			energy *= light->param[RSE::LIGHT_PARAM_INTENSITY];

			// Convert from Luminous Power to Luminous Intensity
			if (type == RSE::LIGHT_OMNI) {
				energy *= 1.0 / (Math::PI * 4.0);
			}
			else if (type == RSE::LIGHT_AREA) {
				energy *= 1.0 / (Math::PI * 2.0);
			}
			else {
				// Spot Lights are not physically accurate, Luminous Intensity should change in
				// relation to the cone angle. We make this assumption to keep them easy to control.
				energy *= 1.0 / Math::PI;
			}
		}
		else {
			energy *= Math::PI;
		}

		if (p_render_data->camera_attributes.is_valid()) {
			energy *= RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
				p_render_data->camera_attributes);
		}

		light_data.color[0] = linear_col.r * energy;
		light_data.color[1] = linear_col.g * energy;
		light_data.color[2] = linear_col.b * energy;
		light_data.specular_amount = light->param[RSE::LIGHT_PARAM_SPECULAR] * 2.0;
		light_data.volumetric_fog_energy = light->param[RSE::LIGHT_PARAM_VOLUMETRIC_FOG_ENERGY];
		light_data.bake_mode = light->bake_mode;

		float radius = MAX(0.001, light->param[RSE::LIGHT_PARAM_RANGE]);
		light_data.inv_radius = 1.0 / radius;
		Vector2 area_size = light->area_size;
		Vector3 pos = inverse_transform.xform(light_transform.origin);
		light_data.position[0] = pos.x;
		light_data.position[1] = pos.y;
		light_data.position[2] = pos.z;

		Vector3 direction =
			inverse_transform.basis.xform(light_transform.basis.xform(Vector3(0, 0, -1)))
				.normalized();

		light_data.direction[0] = direction.x;
		light_data.direction[1] = direction.y;
		light_data.direction[2] = direction.z;

		float size = light->param[RSE::LIGHT_PARAM_SIZE];

		light_data.size = size;

		light_data.inv_spot_attenuation = 1.0f / light->param[RSE::LIGHT_PARAM_SPOT_ATTENUATION];
		float spot_angle = light->param[RSE::LIGHT_PARAM_SPOT_ANGLE];
		light_data.cos_spot_angle = Math::cos(Math::deg_to_rad(spot_angle));
		if (type == RSE::LIGHT_AREA) {
			Vector3 area_vec_a =
				inverse_transform.basis.xform(light_transform.basis.xform(Vector3(1, 0, 0)))
					.normalized() *
				area_size.x;
			Vector3 area_vec_b =
				inverse_transform.basis.xform(light_transform.basis.xform(Vector3(0, 1, 0)))
					.normalized() *
				area_size.y;

			light_data.area_width[0] = area_vec_a.x;
			light_data.area_width[1] = area_vec_a.y;
			light_data.area_width[2] = area_vec_a.z;

			light_data.area_height[0] = area_vec_b.x;
			light_data.area_height[1] = area_vec_b.y;
			light_data.area_height[2] = area_vec_b.z;
			light_data.inv_spot_attenuation =
				1.0 / (radius + area_size.length() / 2.0); // center range

			if (light->area_normalize_energy) {
				// normalization to make larger lights output same amount of light as smaller lights
				// with same energy
				float surface_area = area_size.x * area_size.y;
				light_data.color[0] /= surface_area;
				light_data.color[1] /= surface_area;
				light_data.color[2] /= surface_area;
			}
		}
		light_data.mask = light->cull_mask;

		light_data.atlas_rect[0] = 0;
		light_data.atlas_rect[1] = 0;
		light_data.atlas_rect[2] = 0;
		light_data.atlas_rect[3] = 0;

		RID projector = light->projector;

		if (projector.is_valid() && type != RSE::LIGHT_AREA) {
			Rect2 rect = RendererRD::TextureStorage::decal_atlas_get_texture_rect(projector);

			if (type == RSE::LIGHT_SPOT) {
				light_data.projector_rect[0] = rect.position.x;
				light_data.projector_rect[1] =
					rect.position.y + rect.size.height; // flip because shadow is flipped
				light_data.projector_rect[2] = rect.size.width;
				light_data.projector_rect[3] = -rect.size.height;
			}
			else {
				light_data.projector_rect[0] = rect.position.x;
				light_data.projector_rect[1] = rect.position.y;
				light_data.projector_rect[2] = rect.size.width;
				light_data.projector_rect[3] =
					rect.size.height * 0.5; // used by dp, so needs to be half
			}
		}
		else {
			light_data.projector_rect[0] = 0;
			light_data.projector_rect[1] = 0;
			light_data.projector_rect[2] = 0;
			light_data.projector_rect[3] = 0;
		}

		RID area_texture = light->area_texture;
		if (area_texture.is_valid() && type == RSE::LIGHT_AREA) {
			Rect2 rect =
				RendererRD::TextureStorage::area_light_atlas_get_texture_rect(area_texture);
			light_data.projector_rect[0] = rect.position.x;
			light_data.projector_rect[1] = rect.position.y;
			light_data.projector_rect[2] = rect.size.width;
			light_data.projector_rect[3] = rect.size.height;
			Size2i texture_size =
				(rect.size * RendererRD::TextureStorage::area_light_atlas_get_size()).ceil();
			light_data.cos_spot_angle =
				MIN(Math::floor(Math::log2(MAX(MIN(texture_size.x, texture_size.y), 1.0f))),
					RendererRD::TextureStorage::area_light_atlas_get_mipmaps()) -
				1.0f; // max mipmaps
		}

		const bool needs_shadow =
			p_using_shadows && owns_shadow_atlas(p_shadow_atlas) &&
			shadow_atlas_owns_light_instance(p_shadow_atlas, light_instance->self) && light->shadow;

		bool in_shadow_range = true;
		if (needs_shadow && light->distance_fade) {
			if (distance > light->distance_fade_shadow + light->distance_fade_length) {
				// Out of range, don't draw shadows to improve performance.
				in_shadow_range = false;
			}
		}

		if (needs_shadow && in_shadow_range) {
			// fill in the shadow information

			light_data.shadow_opacity =
				light->param[RSE::LIGHT_PARAM_SHADOW_OPACITY] * shadow_opacity_fade;

			float shadow_texel_size =
				light_instance_get_shadow_texel_size(light_instance->self, p_shadow_atlas);
			light_data.shadow_normal_bias =
				light->param[RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS] * shadow_texel_size * 10.0;

			if (type == RSE::LIGHT_SPOT) {
				light_data.shadow_bias = light->param[RSE::LIGHT_PARAM_SHADOW_BIAS] / 100.0;
			}
			else { // omni or area
				light_data.shadow_bias = light->param[RSE::LIGHT_PARAM_SHADOW_BIAS];
			}

			light_data.transmittance_bias = light->param[RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS];

			Vector2i omni_offset;
			Rect2 rect = light_instance_get_shadow_atlas_rect(
				light_instance->self, p_shadow_atlas, omni_offset);

			light_data.atlas_rect[0] = rect.position.x;
			light_data.atlas_rect[1] = rect.position.y;
			light_data.atlas_rect[2] = rect.size.width;
			light_data.atlas_rect[3] = rect.size.height;

			light_data.soft_shadow_scale = light->param[RSE::LIGHT_PARAM_SHADOW_BLUR];

			if (type == RSE::LIGHT_OMNI) {
				Transform3D proj = (inverse_transform * light_transform).inverse();

				RendererRD::MaterialStorage::store_transform(proj, light_data.shadow_matrix);

				if (size > 0.0 && light_data.soft_shadow_scale > 0.0) {
					// Only enable PCSS-like soft shadows if blurring is enabled.
					// Otherwise, performance would decrease with no visual difference.
					light_data.soft_shadow_size = size;
				}
				else {
					light_data.soft_shadow_size = 0.0;
					light_data.soft_shadow_scale *=
						RendererSceneRenderRD::shadows_quality_radius_get(); // Only use quality
																			 // radius for PCF
				}

				light_data.direction[0] = omni_offset.x * float(rect.size.width);
				light_data.direction[1] = omni_offset.y * float(rect.size.height);
			}
			else if (type == RSE::LIGHT_AREA) {
				Transform3D proj = (inverse_transform * light_transform).inverse();

				RendererRD::MaterialStorage::store_transform(proj, light_data.shadow_matrix);

				if (light_data.size > 0.0 && light_data.soft_shadow_scale > 0.0) {
					// Only enable PCSS-like soft shadows if blurring is enabled.
					// Otherwise, performance would decrease with no visual difference.
					light_data.soft_shadow_size = light_data.size;
				}
				else {
					light_data.soft_shadow_size = 0.0;
					light_data.soft_shadow_scale *=
						RendererSceneRenderRD::shadows_quality_radius_get(); // Only use quality
																			 // radius for PCF
				}
			}
			else if (type == RSE::LIGHT_SPOT) {
				Transform3D modelview = (inverse_transform * light_transform).inverse();
				Projection bias;
				bias.set_light_bias();

				Projection correction;
				correction.set_depth_correction(false, true, false);
				Projection cm = correction * tuple_get<0>(light_instance->shadow_transform[0]);
				Projection shadow_mtx = bias * cm * modelview;
				RendererRD::MaterialStorage::store_camera(shadow_mtx, light_data.shadow_matrix);

				if (size > 0.0 && light_data.soft_shadow_scale > 0.0) {
					// Only enable PCSS-like soft shadows if blurring is enabled.
					// Otherwise, performance would decrease with no visual difference.
					float half_np = cm.get_z_near() * Math::tan(Math::deg_to_rad(spot_angle));
					light_data.soft_shadow_size =
						(size * 0.5 / radius) / (half_np / cm.get_z_near()) * rect.size.width;
				}
				else {
					light_data.soft_shadow_size = 0.0;
					light_data.soft_shadow_scale *=
						RendererSceneRenderRD::shadows_quality_radius_get(); // Only use quality
																			 // radius for PCF
				}
				light_data.shadow_bias *= light_data.soft_shadow_scale;
			}
		}
		else {
			light_data.shadow_opacity = 0.0;
		}

		light_instance->cull_mask = light->cull_mask;

		// hook for subclass to do further processing.
		if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
			RendererSceneRenderImplementation::RenderForwardClustered::setup_added_light(
				type, light_transform, radius, spot_angle, area_size);
		}

		r_positional_light_count++;
	}

	if (omni_light_count && omni_light_buffer.is_valid()) {
		RD::buffer_update(omni_light_buffer, 0, sizeof(LightData) * omni_light_count, omni_lights);
	}
	if (spot_light_count && spot_light_buffer.is_valid()) {
		RD::buffer_update(spot_light_buffer, 0, sizeof(LightData) * spot_light_count, spot_lights);
	}
	if (area_light_count && area_light_buffer.is_valid()) {
		RD::buffer_update(area_light_buffer, 0, sizeof(LightData) * area_light_count, area_lights);
	}
	if (r_directional_light_count && directional_light_buffer.is_valid()) {
		RD::buffer_update(directional_light_buffer, 0, sizeof(DirectionalLightData) * r_directional_light_count, directional_lights);
	}
}

RID RendererRD::LightStorage::reflection_probe_allocate()
{
	return reflection_probe_owner.allocate_rid();
}

void RendererRD::LightStorage::reflection_probe_initialize(RID p_reflection_probe)
{
	reflection_probe_owner.initialize_rid(p_reflection_probe, ReflectionProbe());
}

void RendererRD::LightStorage::reflection_probe_free(RID p_rid)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_rid);
	reflection_probe->dependency.deleted_notify(p_rid);
	reflection_probe_owner.free(p_rid);
}

void RendererRD::LightStorage::reflection_probe_set_update_mode(
	RID p_probe, RSE::ReflectionProbeUpdateMode p_mode)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->update_mode = p_mode;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_intensity(RID p_probe, float p_intensity)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->intensity = p_intensity;
}

void RendererRD::LightStorage::reflection_probe_set_blend_distance(
	RID p_probe, float p_blend_distance)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->blend_distance = p_blend_distance;
}

void RendererRD::LightStorage::reflection_probe_set_ambient_mode(
	RID p_probe, RSE::ReflectionProbeAmbientMode p_mode)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->ambient_mode = p_mode;
}

void RendererRD::LightStorage::reflection_probe_set_ambient_color(RID p_probe, const Color& p_color)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->ambient_color = p_color;
}

void RendererRD::LightStorage::reflection_probe_set_ambient_energy(RID p_probe, float p_energy)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->ambient_color_energy = p_energy;
}

void RendererRD::LightStorage::reflection_probe_set_max_distance(RID p_probe, float p_distance)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->max_distance = p_distance;

	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_size(RID p_probe, const Vector3& p_size)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	if (reflection_probe->size == p_size) {
		return;
	}
	reflection_probe->size = p_size;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_origin_offset(
	RID p_probe, const Vector3& p_offset)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->origin_offset = p_offset;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_as_interior(RID p_probe, bool p_enable)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->interior = p_enable;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_enable_box_projection(
	RID p_probe, bool p_enable)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->box_projection = p_enable;
}

void RendererRD::LightStorage::reflection_probe_set_enable_shadows(RID p_probe, bool p_enable)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->enable_shadows = p_enable;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_cull_mask(RID p_probe, uint32_t p_layers)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->cull_mask = p_layers;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_reflection_mask(RID p_probe, uint32_t p_layers)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->reflection_mask = p_layers;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_resolution(RID p_probe, int p_resolution)
{
	WARN_PRINT_ONCE("reflection_probe_set_resolution is not available in Godot 4. ReflectionProbe "
					"size is configured in the project settings with the "
					"rendering/reflections/reflection_atlas/reflection_size setting.");
}

void RendererRD::LightStorage::reflection_probe_set_mesh_lod_threshold(RID p_probe, float p_ratio)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->mesh_lod_threshold = p_ratio;

	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void RendererRD::LightStorage::reflection_probe_set_baked_exposure(RID p_probe, float p_exposure)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->baked_exposure = p_exposure;
}

AABB RendererRD::LightStorage::reflection_probe_get_aabb(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, AABB());

	AABB aabb;
	aabb.position = -reflection_probe->size / 2;
	aabb.size = reflection_probe->size;

	return aabb;
}

RSE::ReflectionProbeUpdateMode RendererRD::LightStorage::reflection_probe_get_update_mode(
	RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, RSE::REFLECTION_PROBE_UPDATE_ALWAYS);

	return reflection_probe->update_mode;
}

uint32_t RendererRD::LightStorage::reflection_probe_get_cull_mask(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->cull_mask;
}

uint32_t RendererRD::LightStorage::reflection_probe_get_reflection_mask(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->reflection_mask;
}

Vector3 RendererRD::LightStorage::reflection_probe_get_size(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, Vector3());

	return reflection_probe->size;
}

Vector3 RendererRD::LightStorage::reflection_probe_get_origin_offset(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, Vector3());

	return reflection_probe->origin_offset;
}

bool RendererRD::LightStorage::reflection_probe_renders_shadows(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, false);

	return reflection_probe->enable_shadows;
}

float RendererRD::LightStorage::reflection_probe_get_origin_max_distance(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->max_distance;
}

float RendererRD::LightStorage::reflection_probe_get_mesh_lod_threshold(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->mesh_lod_threshold;
}

float RendererRD::LightStorage::reflection_probe_get_baked_exposure(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 1.0);

	return reflection_probe->baked_exposure;
}

float RendererRD::LightStorage::reflection_probe_get_intensity(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->intensity;
}

float RendererRD::LightStorage::reflection_probe_get_blend_distance(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->blend_distance;
}

bool RendererRD::LightStorage::reflection_probe_is_interior(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, false);

	return reflection_probe->interior;
}

bool RendererRD::LightStorage::reflection_probe_is_box_projection(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, false);

	return reflection_probe->box_projection;
}

RSE::ReflectionProbeAmbientMode RendererRD::LightStorage::reflection_probe_get_ambient_mode(
	RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, RSE::REFLECTION_PROBE_AMBIENT_DISABLED);
	return reflection_probe->ambient_mode;
}

Color RendererRD::LightStorage::reflection_probe_get_ambient_color(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, Color());

	return reflection_probe->ambient_color;
}

float RendererRD::LightStorage::reflection_probe_get_ambient_color_energy(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->ambient_color_energy;
}

Dependency* RendererRD::LightStorage::reflection_probe_get_dependency(RID p_probe)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, nullptr);

	return &reflection_probe->dependency;
}

void RendererRD::LightStorage::reflection_atlas_free(RID p_ref_atlas)
{
	if (p_ref_atlas.is_null() || !reflection_atlas_owner.owns(p_ref_atlas)) {
		return;
	}
	reflection_atlas_set_size(p_ref_atlas, 0, 0);
	ReflectionAtlas* ra = reflection_atlas_owner.get_or_null(p_ref_atlas);
	if (ra && tuple_get<13>(*ra)) {
		memdelete(tuple_get<13>(*ra));
	}
	reflection_atlas_owner.free(p_ref_atlas);
}

void RendererRD::LightStorage::_reflection_atlas_clear(ReflectionAtlas* p_reflection_atlas)
{
	RD::free_rid(tuple_get<5>(*p_reflection_atlas));
	tuple_get<5>(*p_reflection_atlas) = RID();

	RD::free_rid(tuple_get<10>(*p_reflection_atlas));
	tuple_get<10>(*p_reflection_atlas) = RID();

	RD::free_rid(tuple_get<9>(*p_reflection_atlas));
	tuple_get<9>(*p_reflection_atlas) = RID();

	for (int i = 0; i < tuple_get<11>(*p_reflection_atlas).size(); i++) {
		tuple_get<11>(*p_reflection_atlas).write[i].second.clear_reflection_data();
		if (tuple_get<11>(*p_reflection_atlas)[i].first.is_null()) {
			continue;
		}

		reflection_probe_release_atlas_index(tuple_get<11>(*p_reflection_atlas)[i].first);
	}

	tuple_get<11>(*p_reflection_atlas).clear();
}

void RendererRD::LightStorage::reflection_atlas_set_size(
	RID p_ref_atlas, int p_reflection_size, int p_reflection_count)
{
	ReflectionAtlas* ra = reflection_atlas_owner.get_or_null(p_ref_atlas);
	ERR_FAIL_NULL(ra);

	if (tuple_get<1>(*ra) == p_reflection_size && tuple_get<0>(*ra) == p_reflection_count) {
		return; // no changes
	}

	if (tuple_get<13>(*ra)) {
		// only if we're using our cluster
		tuple_get<13>(*ra)->setup(
			Size2i(tuple_get<1>(*ra), tuple_get<1>(*ra)), max_cluster_elements, RID(), RID(), RID());
	}

	tuple_get<1>(*ra) = p_reflection_size;
	tuple_get<0>(*ra) = p_reflection_count;

	if (tuple_get<5>(*ra).is_valid()) {
		_reflection_atlas_clear(ra);
	}

	if (tuple_get<12>(*ra).is_valid()) {
		tuple_get<12>(*ra)->cleanup();
	}
}

int RendererRD::LightStorage::reflection_atlas_get_size(RID p_ref_atlas)
{
	ReflectionAtlas* ra = reflection_atlas_owner.get_or_null(p_ref_atlas);
	ERR_FAIL_NULL_V(ra, 0);

	return tuple_get<1>(*ra);
}

RID RendererRD::LightStorage::reflection_probe_instance_create(RID p_probe)
{
	ReflectionProbeInstance rpi = make_reflection_probe_instance();
	tuple_get<0>(rpi) = p_probe;
	tuple_get<5>(rpi) = 1;
	tuple_get<8>(rpi) = ForwardIDStorage::allocate_forward_id(FORWARD_ID_TYPE_REFLECTION_PROBE);

	return reflection_probe_instance_owner.make_rid(rpi);
}

void RendererRD::LightStorage::reflection_probe_instance_free(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ForwardIDStorage::free_forward_id(FORWARD_ID_TYPE_REFLECTION_PROBE, tuple_get<8>(*rpi));
	reflection_probe_release_atlas_index(p_instance);
	reflection_probe_instance_owner.free(p_instance);
}

void RendererRD::LightStorage::reflection_probe_instance_set_transform(
	RID p_instance, const Transform3D& p_transform)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(rpi);

	tuple_get<9>(*rpi) = p_transform;
	tuple_get<3>(*rpi) = true;
}

bool RendererRD::LightStorage::reflection_probe_has_atlas_index(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	if (tuple_get<2>(*rpi).is_null()) {
		return false;
	}

	return tuple_get<1>(*rpi) >= 0;
}

void RendererRD::LightStorage::reflection_probe_release_atlas_index(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(rpi);

	if (tuple_get<2>(*rpi).is_null()) {
		return; // nothing to release
	}
	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(tuple_get<2>(*rpi));
	ERR_FAIL_NULL(atlas);
	ERR_FAIL_INDEX(tuple_get<1>(*rpi), tuple_get<11>(*atlas).size());
	tuple_get<11>(*atlas).write[tuple_get<1>(*rpi)].first = RID();

	// TODO investigate if this is enough? shouldn't we be freeing our textures and framebuffers?

	if (tuple_get<4>(*rpi)) {
		// We were cancelled mid rendering, trigger refresh.
		tuple_get<4>(*rpi) = false;
		tuple_get<3>(*rpi) = true;
		tuple_get<5>(*rpi) = 1;
	}

	tuple_get<1>(*rpi) = -1;
	tuple_get<2>(*rpi) = RID();
}

bool RendererRD::LightStorage::reflection_probe_instance_needs_redraw(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	if (tuple_get<4>(*rpi)) {
		return false;
	}

	if (tuple_get<3>(*rpi)) {
		return true;
	}

	if (RendererRD::LightStorage::reflection_probe_get_update_mode(tuple_get<0>(*rpi)) ==
		RSE::REFLECTION_PROBE_UPDATE_ALWAYS) {
		return true;
	}

	return tuple_get<1>(*rpi) == -1;
}

bool RendererRD::LightStorage::reflection_probe_instance_has_reflection(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	return tuple_get<2>(*rpi).is_valid();
}

bool RendererRD::LightStorage::reflection_probe_instance_begin_render(
	RID p_instance, RID p_reflection_atlas)
{
	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_reflection_atlas);

	ERR_FAIL_NULL_V(atlas, false);

	ERR_FAIL_COND_V_MSG(
		tuple_get<1>(*atlas) < 2, false, "Attempted to render to a reflection atlas of invalid resolution.");
	ERR_FAIL_COND_V_MSG(
		tuple_get<0>(*atlas) < 1, false, "Attempted to render to a reflection atlas of size < 1.");

	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	if (tuple_get<12>(*atlas).is_null()) {
		tuple_get<12>(*atlas).instantiate();
	}

	RD::draw_command_begin_label("Reflection Probe Render");

	const bool update_always = RendererRD::LightStorage::reflection_probe_get_update_mode(
								   tuple_get<0>(*rpi)) == RSE::REFLECTION_PROBE_UPDATE_ALWAYS;
	if (update_always && tuple_get<5>(*atlas).is_valid() && tuple_get<1>(*atlas) != 256) {
		WARN_PRINT("ReflectionProbes set to UPDATE_ALWAYS must have an atlas size of 256. Please "
				   "update the atlas size in the ProjectSettings.");
		reflection_atlas_set_size(p_reflection_atlas, 256, tuple_get<0>(*atlas));
	}

	// Reflection atlas only allows recreating the texture at a lower resolution when going from not
	// real time to real time, but not the other way around. This can lead to situations where the
	// reflection atlas will be stuck on a lower resolution even if no real-time probes are present.
	// This is intentional behavior until a future solution can accommodate for both quality levels
	// being used simultaneously.
	const int required_real_time_mipmaps = 7;
	const bool switched_to_real_time =
		!tuple_get<4>(*atlas) && update_always && tuple_get<5>(*atlas).is_valid();
	const bool real_time_mipmaps_different =
		update_always && tuple_get<5>(*atlas).is_valid() &&
		tuple_get<11>(*atlas)[0].second.layers[0].size() != required_real_time_mipmaps;
	if (switched_to_real_time || real_time_mipmaps_different) {
		_reflection_atlas_clear(atlas);
	}

	if (tuple_get<5>(*atlas).is_null()) {
		ERR_FAIL_COND_V_MSG(
			!RendererRD::CopyEffects::is_initialized(), false, "Effects haven't been initialized");

		int mipmaps = MIN(RendererSceneRenderRD::get_sky()->roughness_layers,
			Image::get_image_required_mipmaps(tuple_get<1>(*atlas), tuple_get<1>(*atlas), Image::FORMAT_RGBAH) + 1);
		mipmaps = update_always ? required_real_time_mipmaps : mipmaps;

		// Double size to approximate texel density of cubemaps + add border for proper
		// filtering/mipmapping.
		uint32_t padding_pixels = (1 << (mipmaps - 1));
		tuple_get<2>(*atlas) = tuple_get<1>(*atlas) * 2 + padding_pixels * 2;
		tuple_get<3>(*atlas) = float(padding_pixels) / float(tuple_get<2>(*atlas));

		bool use_storage =
			!((CopyEffects::get_raster_effects() & CopyEffects::RASTER_EFFECT_OCTMAP) != 0);
		{
			RDC::TextureFormat tf;
			tf.array_layers = tuple_get<0>(*atlas);
			tf.format = get_reflection_probe_color_format();
			tf.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;
			tf.mipmaps = mipmaps;
			tf.width = tuple_get<2>(*atlas);
			tf.height = tuple_get<2>(*atlas);
			tf.usage_bits = get_reflection_probe_color_usage_bits(use_storage);
			tuple_get<5>(*atlas) = RD::texture_create(tf, RDD::TextureView());
		}
		{
			RDC::TextureFormat tf;
			tf.array_layers = 6;
			tf.format = get_reflection_probe_color_format();
			tf.texture_type = RDC::TEXTURE_TYPE_CUBE;
			tf.width = tuple_get<1>(*atlas);
			tf.height = tuple_get<1>(*atlas);
			tf.usage_bits = get_reflection_probe_color_usage_bits(use_storage);
			tuple_get<6>(*atlas) = RD::texture_create(tf, RDD::TextureView());
		}
		{
			RDC::TextureFormat tf;
			tf.format = get_reflection_probe_depth_format();
			tf.width = tuple_get<1>(*atlas);
			tf.height = tuple_get<1>(*atlas);
			tf.usage_bits = get_reflection_probe_depth_usage_bits();
			tuple_get<9>(*atlas) = RD::texture_create(tf, RDD::TextureView());
		}
		tuple_get<11>(*atlas).resize(tuple_get<0>(*atlas));
		for (int i = 0; i < tuple_get<0>(*atlas); i++) {
			tuple_get<11>(*atlas).write[i].second.update_reflection_data(tuple_get<2>(*atlas),
				mipmaps, false, tuple_get<5>(*atlas), i, update_always,
				RendererSceneRenderRD::get_sky()->roughness_layers,
				RendererSceneRenderRD::_render_buffers_get_preferred_color_format(),
				tuple_get<3>(*atlas));
		}

		for (int i = 0; i < 6; i++) {
			tuple_get<7>(*atlas)[i] =
				RD::texture_create_shared_from_slice(RD::TextureView(), tuple_get<6>(*atlas), i, 0);
			tuple_get<8>(*atlas)[i] = RendererSceneRenderRD::reflection_probe_create_framebuffer(
				tuple_get<7>(*atlas)[i], tuple_get<9>(*atlas));
		}

		Vector<RID> fbs;
		fbs.push_back(tuple_get<9>(*atlas));
		tuple_get<10>(*atlas) = RD::framebuffer_create(fbs);

		tuple_get<12>(*atlas)->configure_for_reflections(Size2i(tuple_get<1>(*atlas), tuple_get<1>(*atlas)));
		tuple_get<4>(*atlas) = update_always;
	}

	if (tuple_get<1>(*rpi) == -1) {
		for (int i = 0; i < tuple_get<11>(*atlas).size(); i++) {
			if (tuple_get<11>(*atlas)[i].first.is_null()) {
				tuple_get<1>(*rpi) = i;
				break;
			}
		}
		// find the one used last
		if (tuple_get<1>(*rpi) == -1) {
			// everything is in use, find the one least used via LRU
			uint64_t pass_min = 0;

			for (int i = 0; i < tuple_get<11>(*atlas).size(); i++) {
				ReflectionProbeInstance* rpi2 =

					reflection_probe_instance_owner.get_or_null(tuple_get<11>(*atlas)[i].first);
				if (tuple_get<6>(*rpi2) < pass_min) {
					pass_min = tuple_get<6>(*rpi2);
					tuple_get<1>(*rpi) = i;
				}
			}
		}
	}

	if (tuple_get<1>(*rpi) != -1) { // should we fail if this is still -1 ?
		tuple_get<11>(*atlas).write[tuple_get<1>(*rpi)].first = p_instance;
	}

	tuple_get<2>(*rpi) = p_reflection_atlas;
	tuple_get<4>(*rpi) = true;
	tuple_get<3>(*rpi) = false;
	tuple_get<5>(*rpi) = 1;

	RD::draw_command_end_label();

	return true;
}

bool RendererRD::LightStorage::reflection_probe_instance_end_render(
	RID p_instance, RID p_reflection_atlas)
{
	ERR_FAIL_COND_V_MSG(
		!RendererRD::CopyEffects::is_initialized(), false, "Effects haven't been initialized");

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_reflection_atlas);
	ERR_FAIL_NULL_V(atlas, false);

	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	RD::draw_command_begin_label("Convert reflection probe to octahedral");
	CopyEffects::copy_cubemap_to_octmap(tuple_get<6>(*atlas),
		tuple_get<11>(*atlas).write[tuple_get<1>(*rpi)].second.layers[0][0].first,
		tuple_get<3>(*atlas));
	RD::draw_command_end_label();

	return true;
}

Ref<RenderSceneBuffers> RendererRD::LightStorage::reflection_probe_atlas_get_render_buffers(
	RID p_reflection_atlas)
{
	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_reflection_atlas);
	ERR_FAIL_NULL_V(atlas, Ref<RenderSceneBuffersRD>());

	return tuple_get<12>(*atlas);
}

bool RendererRD::LightStorage::reflection_probe_instance_postprocess_step(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);
	ERR_FAIL_COND_V(!tuple_get<4>(*rpi), false);

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(tuple_get<2>(*rpi));
	if (!atlas || tuple_get<1>(*rpi) == -1) {
		// Does not belong to an atlas anymore, cancel (was removed from atlas or atlas changed
		// while rendering).
		tuple_get<4>(*rpi) = false;
		return false;
	}

	if (RendererRD::LightStorage::reflection_probe_get_update_mode(tuple_get<0>(*rpi)) ==
		RSE::REFLECTION_PROBE_UPDATE_ALWAYS) {
		// Using real time reflections, all roughness is done in one step
		tuple_get<11>(*atlas).write[tuple_get<1>(*rpi)].second.create_reflection_fast_filter(false);
		tuple_get<4>(*rpi) = false;
		tuple_get<5>(*rpi) = 1;
		return true;
	}

	tuple_get<11>(*atlas).write[tuple_get<1>(*rpi)].second.create_reflection_importance_sample(
		false, tuple_get<5>(*rpi), RendererSceneRenderRD::get_sky()->sky_ggx_samples_quality);

	tuple_get<5>(*rpi)++;
	if (tuple_get<5>(*rpi) ==
		(int)tuple_get<11>(*atlas)[tuple_get<1>(*rpi)].second.layers[0].size()) {
		tuple_get<4>(*rpi) = false;
		tuple_get<5>(*rpi) = 1;
		return true;
	}

	return false;
}

uint32_t RendererRD::LightStorage::reflection_probe_instance_get_resolution(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, 0);

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(tuple_get<2>(*rpi));
	ERR_FAIL_NULL_V(atlas, 0);
	return tuple_get<1>(*atlas);
}

RID RendererRD::LightStorage::reflection_probe_instance_get_framebuffer(RID p_instance, int p_index)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, RID());
	ERR_FAIL_INDEX_V(p_index, 6, RID());

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(tuple_get<2>(*rpi));
	ERR_FAIL_NULL_V(atlas, RID());
	ERR_FAIL_COND_V_MSG(tuple_get<1>(*rpi) < 0, RID(),
		"Reflection probe atlas index invalid. Maximum amount of reflection probes in use (" +
			itos(tuple_get<0>(*atlas)) +
			") may have been exceeded, reflections will not display properly. Consider increasing "
			"Rendering > Reflections > Reflection Atlas > Reflection Count in the Project "
			"Settings.");

	return tuple_get<8>(*atlas)[p_index];
}

RID RendererRD::LightStorage::reflection_probe_instance_get_depth_framebuffer(
	RID p_instance, int p_index)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, RID());
	ERR_FAIL_INDEX_V(p_index, 6, RID());

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(tuple_get<2>(*rpi));
	ERR_FAIL_NULL_V(atlas, RID());
	return tuple_get<10>(*atlas);
}

ClusterBuilderRD* RendererRD::LightStorage::reflection_probe_instance_get_cluster_builder(
	RID p_instance, ClusterBuilderSharedDataRD* p_cluster_builder_shared)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ReflectionAtlas* ra = reflection_atlas_owner.get_or_null(tuple_get<2>(*rpi));
	if (!ra) {
		ERR_PRINT("reflection probe has no reflection atlas! Bug?");
		return nullptr;
	}
	else {
		if (tuple_get<13>(*ra) == nullptr) {
			tuple_get<13>(*ra) = memnew(ClusterBuilderRD);
			tuple_get<13>(*ra)->set_shared(p_cluster_builder_shared);
			tuple_get<13>(*ra)->setup(
				Size2i(tuple_get<1>(*ra), tuple_get<1>(*ra)), get_max_cluster_elements(), RID(), RID(), RID());
		}
		return tuple_get<13>(*ra);
	}
}

void RendererRD::LightStorage::free_reflection_data()
{
	if (reflection_buffer.is_valid()) {
		RD::free_rid(reflection_buffer);
		reflection_buffer = RID();
	}

	if (reflections != nullptr) {
		memdelete_arr(reflections);
		reflections = nullptr;
	}

	if (reflection_sort != nullptr) {
		memdelete_arr(reflection_sort);
		reflection_sort = nullptr;
	}
}

void RendererRD::LightStorage::set_max_reflection_probes(const uint32_t p_max_reflection_probes)
{
	max_reflections = p_max_reflection_probes;
	reflections = memnew_arr(ReflectionData, max_reflections);
	reflection_sort = memnew_arr(InstanceSort<ReflectionProbeInstance>, max_reflections);
	reflection_buffer = RD::storage_buffer_create(sizeof(ReflectionData) * max_reflections);
}

void RendererRD::LightStorage::update_reflection_probe_buffer(RenderDataRD* p_render_data,
	const PagedArray<RID>& p_reflections, const Transform3D& p_camera_inverse_transform,
	RID p_environment)
{
	reflection_count = 0;

	for (uint32_t i = 0; i < (uint32_t)p_reflections.size(); i++) {
		if (reflection_count == max_reflections) {
			break;
		}

		ReflectionProbeInstance* rpi =
			reflection_probe_instance_owner.get_or_null(p_reflections[i]);
		if (!rpi) {
			continue;
		}
		ReflectionProbe* probe = reflection_probe_owner.get_or_null(tuple_get<0>(*rpi));
		Vector3 extents = probe->size / 2;
		float probe_size = extents.length();

		reflection_sort[reflection_count].instance = rpi;
		reflection_sort[reflection_count].depth = -probe_size;
		reflection_count++;
	}

	if (reflection_count > 0) {
		SortArray<InstanceSort<ReflectionProbeInstance>> sort_array;
		sort_array.sort(reflection_sort, reflection_count);
	}

	bool using_forward_ids = ForwardIDStorage::uses_forward_ids();
	for (uint32_t i = 0; i < reflection_count; i++) {
		ReflectionProbeInstance* rpi = reflection_sort[i].instance;

		tuple_get<6>(*rpi) = RendererCompositor::get_frame_number();

		if (using_forward_ids) {
			ForwardIDStorage::map_forward_id(
				FORWARD_ID_TYPE_REFLECTION_PROBE, tuple_get<8>(*rpi), i, tuple_get<6>(*rpi));
		}

		ReflectionProbe* probe = reflection_probe_owner.get_or_null(tuple_get<0>(*rpi));

		ReflectionData& reflection_ubo = reflections[i];

		Vector3 extents = probe->size / 2;

		tuple_get<7>(*rpi) = probe->reflection_mask;

		reflection_ubo.box_extents[0] = extents.x;
		reflection_ubo.box_extents[1] = extents.y;
		reflection_ubo.box_extents[2] = extents.z;
		reflection_ubo.index = tuple_get<1>(*rpi);

		Vector3 origin_offset = probe->origin_offset;

		reflection_ubo.box_offset[0] = origin_offset.x;
		reflection_ubo.box_offset[1] = origin_offset.y;
		reflection_ubo.box_offset[2] = origin_offset.z;
		reflection_ubo.mask = probe->reflection_mask;

		reflection_ubo.intensity = probe->intensity;
		reflection_ubo.blend_distance = probe->blend_distance;
		reflection_ubo.ambient_mode = probe->ambient_mode;

		reflection_ubo.exterior = !probe->interior;
		reflection_ubo.box_project = probe->box_projection;
		reflection_ubo.exposure_normalization = 1.0;

		if (p_render_data->camera_attributes.is_valid()) {
			float exposure =
				RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
					p_render_data->camera_attributes);
			reflection_ubo.exposure_normalization = exposure / probe->baked_exposure;
		}

		Color ambient_linear = probe->ambient_color.srgb_to_linear();
		float interior_ambient_energy = probe->ambient_color_energy;
		reflection_ubo.ambient[0] = ambient_linear.r * interior_ambient_energy;
		reflection_ubo.ambient[1] = ambient_linear.g * interior_ambient_energy;
		reflection_ubo.ambient[2] = ambient_linear.b * interior_ambient_energy;

		Transform3D transform = tuple_get<9>(*rpi);
		Transform3D proj = (p_camera_inverse_transform * transform).inverse();
		MaterialStorage::store_transform(proj, reflection_ubo.local_matrix);

		// hook for subclass to do further processing.
		if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
			RendererSceneRenderImplementation::RenderForwardClustered::setup_added_reflection_probe(transform, extents);
		}
	}

	if (reflection_count > 0 && reflection_buffer.is_valid()) {
		RD::buffer_update(reflection_buffer, 0, reflection_count * sizeof(ReflectionData), reflections);
	}
}

RDC::DataFormat RendererRD::LightStorage::get_reflection_probe_color_format()
{
	return RendererSceneRenderRD::_render_buffers_get_preferred_color_format();
}

uint32_t RendererRD::LightStorage::get_reflection_probe_color_usage_bits(bool p_storage)
{
	return RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT |
		   (p_storage ? RDC::TEXTURE_USAGE_STORAGE_BIT : 0);
}

RDC::DataFormat RendererRD::LightStorage::get_reflection_probe_depth_format()
{
	return RD::texture_is_format_supported_for_usage(
			   RDC::DATA_FORMAT_D32_SFLOAT, RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)
			   ? RDC::DATA_FORMAT_D32_SFLOAT
			   : RDC::DATA_FORMAT_X8_D24_UNORM_PACK32;
}

uint32_t RendererRD::LightStorage::get_reflection_probe_depth_usage_bits()
{
	return RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT;
}

RID RendererRD::LightStorage::lightmap_allocate() { return lightmap_owner.allocate_rid(); }

void RendererRD::LightStorage::lightmap_initialize(RID p_lightmap)
{
	lightmap_owner.initialize_rid(p_lightmap, Lightmap());
}

void RendererRD::LightStorage::lightmap_free(RID p_rid)
{
	lightmap_set_textures(p_rid, RID(), false);
	Lightmap* lightmap = lightmap_owner.get_or_null(p_rid);
	lightmap->dependency.deleted_notify(p_rid);
	lightmap_owner.free(p_rid);
}

void RendererRD::LightStorage::lightmap_set_textures(
	RID p_lightmap, RID p_light, bool p_uses_spherical_haromics)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	lightmap_array_version++;

	// erase lightmap users
	if (lm->light_texture.is_valid()) {
		TextureStorage::Texture* t = RendererRD::TextureStorage::get_texture(lm->light_texture);
		if (t) {
			t->lightmap_users.erase(p_lightmap);
		}
	}

	TextureStorage::Texture* t = RendererRD::TextureStorage::get_texture(p_light);
	lm->light_texture = p_light;
	lm->uses_spherical_harmonics = p_uses_spherical_haromics;

	RID default_2d_array = RendererRD::TextureStorage::texture_rd_get_default(
		TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
	if (!t) {
		if (using_lightmap_array) {
			if (lm->array_index >= 0) {
				lightmap_textures.write[lm->array_index] = default_2d_array;
				lm->array_index = -1;
			}
		}

		return;
	}

	t->lightmap_users.insert(p_lightmap);
	lm->light_texture_size = Vector2i(t->width, t->height);

	if (using_lightmap_array) {
		if (lm->array_index < 0) {
			// not in array, try to put in array
			for (int i = 0; i < lightmap_textures.size(); i++) {
				if (lightmap_textures[i] == default_2d_array) {
					lm->array_index = i;
					break;
				}
			}
		}
		ERR_FAIL_COND_MSG(lm->array_index < 0,
			"Maximum amount of lightmaps in use (" + itos(lightmap_textures.size()) +
				") has been exceeded, lightmap will not display properly.");

		lightmap_textures.write[lm->array_index] = t->rd_texture;
	}
}

void RendererRD::LightStorage::lightmap_set_probe_bounds(RID p_lightmap, const AABB& p_bounds)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);
	lm->bounds = p_bounds;
}

void RendererRD::LightStorage::lightmap_set_probe_interior(RID p_lightmap, bool p_interior)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);
	lm->interior = p_interior;
}

void RendererRD::LightStorage::lightmap_set_probe_capture_data(RID p_lightmap,
	const PackedVector3Array& p_points, const PackedColorArray& p_point_sh,
	const PackedInt32Array& p_tetrahedra, const PackedInt32Array& p_bsp_tree)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	if (p_points.size()) {
		ERR_FAIL_COND(p_points.size() * 9 != p_point_sh.size());
		ERR_FAIL_COND((p_tetrahedra.size() % 4) != 0);
		ERR_FAIL_COND((p_bsp_tree.size() % 6) != 0);
	}

	lm->points = p_points;
	lm->bsp_tree = p_bsp_tree;
	lm->point_sh = p_point_sh;
	lm->tetrahedra = p_tetrahedra;
}

void RendererRD::LightStorage::lightmap_set_baked_exposure_normalization(
	RID p_lightmap, float p_exposure)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	lm->baked_exposure = p_exposure;
}

PackedVector3Array RendererRD::LightStorage::lightmap_get_probe_capture_points(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, PackedVector3Array());

	return lm->points;
}

PackedColorArray RendererRD::LightStorage::lightmap_get_probe_capture_sh(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, PackedColorArray());
	return lm->point_sh;
}

PackedInt32Array RendererRD::LightStorage::lightmap_get_probe_capture_tetrahedra(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, PackedInt32Array());
	return lm->tetrahedra;
}

PackedInt32Array RendererRD::LightStorage::lightmap_get_probe_capture_bsp_tree(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, PackedInt32Array());
	return lm->bsp_tree;
}

void RendererRD::LightStorage::lightmap_set_probe_capture_update_speed(float p_speed)
{
	lightmap_probe_capture_update_speed = p_speed;
}

Dependency* RendererRD::LightStorage::lightmap_get_dependency(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, nullptr);

	return &lm->dependency;
}

void RendererRD::LightStorage::lightmap_tap_sh_light(
	RID p_lightmap, const Vector3& p_point, Color* r_sh)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	for (int i = 0; i < 9; i++) {
		r_sh[i] = Color(0, 0, 0, 0);
	}

	if (!lm->points.size() || !lm->bsp_tree.size() || !lm->tetrahedra.size()) {
		return;
	}

	static_assert(sizeof(Lightmap::BSP) == 24);

	const Lightmap::BSP* bsp = (const Lightmap::BSP*)lm->bsp_tree.ptr();
	int32_t node = 0;
	while (node >= 0) {
		if (Plane(bsp[node].plane[0], bsp[node].plane[1], bsp[node].plane[2], bsp[node].plane[3])
				.is_point_over(p_point)) {
#ifdef DEBUG_ENABLED
			ERR_FAIL_COND(bsp[node].over >= 0 && bsp[node].over < node);
#endif

			node = bsp[node].over;
		}
		else {
#ifdef DEBUG_ENABLED
			ERR_FAIL_COND(bsp[node].under >= 0 && bsp[node].under < node);
#endif
			node = bsp[node].under;
		}
	}

	if (node == Lightmap::BSP::EMPTY_LEAF) {
		return; // nothing could be done
	}

	node = Math::abs(node) - 1;

	uint32_t* tetrahedron = (uint32_t*)&lm->tetrahedra[node * 4];
	Vector3 points[4] = {lm->points[tetrahedron[0]], lm->points[tetrahedron[1]],
		lm->points[tetrahedron[2]], lm->points[tetrahedron[3]]};
	const Color* sh_colors[4]{&lm->point_sh[tetrahedron[0] * 9], &lm->point_sh[tetrahedron[1] * 9],
		&lm->point_sh[tetrahedron[2] * 9], &lm->point_sh[tetrahedron[3] * 9]};
	Color barycentric = Geometry3D::tetrahedron_get_barycentric_coords(
		points[0], points[1], points[2], points[3], p_point);

	for (int i = 0; i < 4; i++) {
		float c = CLAMP(barycentric[i], 0.0, 1.0);
		for (int j = 0; j < 9; j++) {
			r_sh[j] += sh_colors[i][j] * c;
		}
	}
}

bool RendererRD::LightStorage::lightmap_is_interior(RID p_lightmap)
{
	const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, false);
	return lm->interior;
}

AABB RendererRD::LightStorage::lightmap_get_aabb(RID p_lightmap)
{
	const Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, AABB());
	return lm->bounds;
}

void RendererRD::LightStorage::lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	// Erase lightmap users from shadow texture.
	if (lm->shadow_texture.is_valid()) {
		TextureStorage::Texture* t = RendererRD::TextureStorage::get_texture(lm->shadow_texture);
		if (t) {
			t->lightmap_users.erase(p_lightmap);
		}
	}

	TextureStorage::Texture* t = RendererRD::TextureStorage::get_texture(p_shadow);
	lm->shadow_texture = p_shadow;

	RID default_2d_array = RendererRD::TextureStorage::texture_rd_get_default(
		TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
	if (!t) {
		if (lm->array_index >= 0) {
			shadowmask_textures.write[lm->array_index] = default_2d_array;
			lm->array_index = -1;
		}

		return;
	}

	t->lightmap_users.insert(p_lightmap);

	if (lm->array_index < 0) {
		// Not in array, try to put in array.
		for (int i = 0; i < shadowmask_textures.size(); i++) {
			if (shadowmask_textures[i] == default_2d_array) {
				lm->array_index = i;
				break;
			}
		}
	}

	ERR_FAIL_COND_MSG(
		lm->array_index < 0, vformat("Maximum amount of shadowmasks in use (%d) has been exceeded, "
									 "shadowmask will not display properly.",
								 shadowmask_textures.size()));

	shadowmask_textures.write[lm->array_index] = t->rd_texture;
}

RSE::ShadowmaskMode RendererRD::LightStorage::lightmap_get_shadowmask_mode(RID p_lightmap)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lm, RSE::SHADOWMASK_MODE_NONE);

	return lm->shadowmask_mode;
}

void RendererRD::LightStorage::lightmap_set_shadowmask_mode(
	RID p_lightmap, RSE::ShadowmaskMode p_mode)
{
	Lightmap* lm = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lm);

	lm->shadowmask_mode = p_mode;
}

RID RendererRD::LightStorage::lightmap_instance_create(RID p_lightmap)
{
	return lightmap_instance_owner.make_rid(LightmapInstance(p_lightmap, Transform3D()));
}

void RendererRD::LightStorage::lightmap_instance_free(RID p_lightmap)
{
	lightmap_instance_owner.free(p_lightmap);
}

void RendererRD::LightStorage::lightmap_instance_set_transform(
	RID p_lightmap, const Transform3D& p_transform)
{
	LightmapInstance* li = lightmap_instance_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(li);
	li->second = p_transform;
}

RID RendererRD::LightStorage::shadow_atlas_create()
{
	return shadow_atlas_owner.make_rid(ShadowAtlas());
}

void RendererRD::LightStorage::shadow_atlas_free(RID p_atlas)
{
	if (p_atlas.is_null() || !shadow_atlas_owner.owns(p_atlas)) {
		return;
	}
	shadow_atlas_set_size(p_atlas, 0);
	shadow_atlas_owner.free(p_atlas);
}

void RendererRD::LightStorage::_update_shadow_atlas(ShadowAtlas* shadow_atlas)
{
	if (tuple_get<3>(*shadow_atlas) > 0 && tuple_get<5>(*shadow_atlas).is_null()) {
		RDC::TextureFormat tf;
		tf.format = get_shadow_atlas_depth_format(tuple_get<4>(*shadow_atlas));
		tf.width = tuple_get<3>(*shadow_atlas);
		tf.height = tuple_get<3>(*shadow_atlas);
		tf.usage_bits = get_shadow_atlas_depth_usage_bits();

		tuple_get<5>(*shadow_atlas) = RD::texture_create(tf, RDD::TextureView());
		Vector<RID> fb_tex;
		fb_tex.push_back(tuple_get<5>(*shadow_atlas));
		tuple_get<6>(*shadow_atlas) = RD::framebuffer_create(fb_tex);
	}
}

void RendererRD::LightStorage::shadow_atlas_set_size(RID p_atlas, int p_size, bool p_16_bits)
{
	ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_atlas);
	ERR_FAIL_NULL(shadow_atlas);
	ERR_FAIL_COND(p_size < 0);
	p_size = Math::next_power_of_2((uint32_t)p_size);

	if (p_size == tuple_get<3>(*shadow_atlas) && p_16_bits == tuple_get<4>(*shadow_atlas)) {
		return;
	}

	// erasing atlas
	if (tuple_get<5>(*shadow_atlas).is_valid()) {
		RD::free_rid(tuple_get<5>(*shadow_atlas));
		tuple_get<5>(*shadow_atlas) = RID();
	}
	for (int i = 0; i < 4; i++) {
		// clear subdivisions
		tuple_get<1>(tuple_get<0>(*shadow_atlas)[i]).clear();
		tuple_get<1>(tuple_get<0>(*shadow_atlas)[i]).resize(int64_t(
			tuple_get<0>(tuple_get<0>(*shadow_atlas)[i]) * tuple_get<0>(tuple_get<0>(*shadow_atlas)[i])));
	}

	// erase shadow atlas reference from lights
	for (const KeyValue<RID, uint32_t>& E : tuple_get<9>(*shadow_atlas)) {
		LightInstance* li = light_instance_owner.get_or_null(E.key);
		ERR_CONTINUE(!li);
		li->shadow_atlases.erase(p_atlas);
	}

	// clear owners
	tuple_get<9>(*shadow_atlas).clear();

	tuple_get<3>(*shadow_atlas) = p_size;
	tuple_get<4>(*shadow_atlas) = p_16_bits;
}

void RendererRD::LightStorage::shadow_atlas_set_quadrant_subdivision(
	RID p_atlas, int p_quadrant, int p_subdivision)
{
	ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_atlas);
	ERR_FAIL_NULL(shadow_atlas);
	ERR_FAIL_INDEX(p_quadrant, 4);
	ERR_FAIL_INDEX(p_subdivision, 16384);

	uint32_t subdiv = Math::next_power_of_2((uint32_t)p_subdivision);
	if (subdiv & 0xaaaaaaaa) { // sqrt(subdiv) must be integer
		subdiv <<= 1;
	}

	subdiv = int(Math::sqrt((float)subdiv));

	// obtain the number that will be x*x

	if (tuple_get<0>(tuple_get<0>(*shadow_atlas)[p_quadrant]) == subdiv) {
		return;
	}

	// erase all data from quadrant
	for (int i = 0; i < tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant]).size(); i++) {
		if (tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant])[i]).is_valid()) {
			tuple_get<9>(*shadow_atlas).erase(tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant])[i]));
			LightInstance* li = light_instance_owner.get_or_null(
				tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant])[i]));
			ERR_CONTINUE(!li);
			li->shadow_atlases.erase(p_atlas);
		}
	}

	tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant]).clear();
	tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant]).resize(subdiv * subdiv);
	tuple_get<0>(tuple_get<0>(*shadow_atlas)[p_quadrant]) = subdiv;

	// cache the smallest subdiv (for faster allocation in light update)

	tuple_get<2>(*shadow_atlas) = 1 << 30;

	for (int i = 0; i < 4; i++) {
		if (tuple_get<0>(tuple_get<0>(*shadow_atlas)[i])) {
			tuple_get<2>(*shadow_atlas) =
				MIN(tuple_get<2>(*shadow_atlas), tuple_get<0>(tuple_get<0>(*shadow_atlas)[i]));
		}
	}

	if (tuple_get<2>(*shadow_atlas) == 1 << 30) {
		tuple_get<2>(*shadow_atlas) = 0;
	}

	// resort the size orders, simple bublesort for 4 elements..

	int swaps = 0;
	do {
		swaps = 0;

		for (int i = 0; i < 3; i++) {
			if (tuple_get<0>(tuple_get<0>(*shadow_atlas)[tuple_get<1>(*shadow_atlas)[i]]) <
				tuple_get<0>(tuple_get<0>(*shadow_atlas)[tuple_get<1>(*shadow_atlas)[i + 1]])) {
				SWAP(tuple_get<1>(*shadow_atlas)[i], tuple_get<1>(*shadow_atlas)[i + 1]);
				swaps++;
			}
		}
	} while (swaps > 0);
}

bool RendererRD::LightStorage::_shadow_atlas_find_shadow(ShadowAtlas* shadow_atlas,
	int* p_in_quadrants, int p_quadrant_count, int p_current_subdiv, uint64_t p_tick,
	int& r_quadrant, int& r_shadow)
{
	for (int i = p_quadrant_count - 1; i >= 0; i--) {
		int qidx = p_in_quadrants[i];

		if (tuple_get<0>(tuple_get<0>(*shadow_atlas)[qidx]) == (uint32_t)p_current_subdiv) {
			return false;
		}

		// look for an empty space
		int sc = tuple_get<1>(tuple_get<0>(*shadow_atlas)[qidx]).size();
		const RendererShadowAtlasShadow* sarr = tuple_get<1>(tuple_get<0>(*shadow_atlas)[qidx]).ptr();

		int found_free_idx = -1; // found a free one
		int found_used_idx = -1; // found existing one, must steal it
		uint64_t min_pass =
			0; // pass of the existing one, try to use the least recently used one (LRU fashion)

		for (int j = 0; j < sc; j++) {
			if (!tuple_get<0>(sarr[j]).is_valid()) {
				found_free_idx = j;
				break;
			}

			LightInstance* sli = light_instance_owner.get_or_null(tuple_get<0>(sarr[j]));
			ERR_CONTINUE(!sli);

			if (sli->last_scene_pass != RendererSceneRenderRD::get_scene_pass()) {
				// was just allocated, don't kill it so soon, wait a bit..
				if (p_tick - tuple_get<4>(sarr[j]) < shadow_atlas_realloc_tolerance_msec) {
					continue;
				}

				if (found_used_idx == -1 || sli->last_scene_pass < min_pass) {
					found_used_idx = j;
					min_pass = sli->last_scene_pass;
				}
			}
		}

		if (found_free_idx == -1 && found_used_idx == -1) {
			continue; // nothing found
		}

		if (found_free_idx == -1 && found_used_idx != -1) {
			found_free_idx = found_used_idx;
		}

		r_quadrant = qidx;
		r_shadow = found_free_idx;

		return true;
	}

	return false;
}

bool RendererRD::LightStorage::_shadow_atlas_find_omni_shadows(ShadowAtlas* shadow_atlas,
	int* p_in_quadrants, int p_quadrant_count, int p_current_subdiv, uint64_t p_tick,
	int& r_quadrant, int& r_shadow)
{
	for (int i = p_quadrant_count - 1; i >= 0; i--) {
		int qidx = p_in_quadrants[i];

		if (tuple_get<0>(tuple_get<0>(*shadow_atlas)[qidx]) == (uint32_t)p_current_subdiv) {
			return false;
		}

		// look for an empty space
		int sc = tuple_get<1>(tuple_get<0>(*shadow_atlas)[qidx]).size();
		const RendererShadowAtlasShadow* sarr = tuple_get<1>(tuple_get<0>(*shadow_atlas)[qidx]).ptr();

		int found_idx = -1;
		uint64_t min_pass =
			0; // sum of currently selected spots, try to get the least recently used pair

		for (int j = 0; j < sc - 1; j++) {
			uint64_t pass = 0;

			if (tuple_get<0>(sarr[j]).is_valid()) {
				LightInstance* sli = light_instance_owner.get_or_null(tuple_get<0>(sarr[j]));
				ERR_CONTINUE(!sli);

				if (sli->last_scene_pass == RendererSceneRenderRD::get_scene_pass()) {
					continue;
				}

				// was just allocated, don't kill it so soon, wait a bit..
				if (p_tick - tuple_get<4>(sarr[j]) < shadow_atlas_realloc_tolerance_msec) {
					continue;
				}
				pass += sli->last_scene_pass;
			}

			if (tuple_get<0>(sarr[j + 1]).is_valid()) {
				LightInstance* sli = light_instance_owner.get_or_null(tuple_get<0>(sarr[j + 1]));
				ERR_CONTINUE(!sli);

				if (sli->last_scene_pass == RendererSceneRenderRD::get_scene_pass()) {
					continue;
				}

				// was just allocated, don't kill it so soon, wait a bit..
				if (p_tick - tuple_get<4>(sarr[j + 1]) < shadow_atlas_realloc_tolerance_msec) {
					continue;
				}
				pass += sli->last_scene_pass;
			}

			if (found_idx == -1 || pass < min_pass) {
				found_idx = j;
				min_pass = pass;

				// we found two empty spots, no need to check the rest
				if (pass == 0) {
					break;
				}
			}
		}

		if (found_idx == -1) {
			continue; // nothing found
		}

		r_quadrant = qidx;
		r_shadow = found_idx;

		return true;
	}

	return false;
}

bool RendererRD::LightStorage::shadow_atlas_update_light(
	RID p_atlas, RID p_light_instance, float p_coverage, uint64_t p_light_version)
{
	ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_atlas);
	ERR_FAIL_NULL_V(shadow_atlas, false);

	LightInstance* li = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL_V(li, false);

	if (tuple_get<3>(*shadow_atlas) == 0 || tuple_get<2>(*shadow_atlas) == 0) {
		return false;
	}

	uint32_t quad_size = tuple_get<3>(*shadow_atlas) >> 1;
	int desired_fit = MIN(quad_size / tuple_get<2>(*shadow_atlas),
		Math::next_power_of_2(uint32_t(quad_size * p_coverage)));

	int valid_quadrants[4];
	int valid_quadrant_count = 0;
	int best_size = -1;	  // best size found
	int best_subdiv = -1; // subdiv for the best size

	// find the quadrants this fits into, and the best possible size it can fit into
	for (int i = 0; i < 4; i++) {
		int q = tuple_get<1>(*shadow_atlas)[i];
		int sd = tuple_get<0>(tuple_get<0>(*shadow_atlas)[q]);
		if (sd == 0) {
			continue; // unused
		}

		int max_fit = quad_size / sd;

		if (best_size != -1 && max_fit > best_size) {
			break; // too large
		}

		valid_quadrants[valid_quadrant_count++] = q;
		best_subdiv = sd;

		if (max_fit >= desired_fit) {
			best_size = max_fit;
		}
	}

	ERR_FAIL_COND_V(valid_quadrant_count == 0, false);

	uint64_t tick = OS::get_ticks_msec();

	uint32_t old_key = SHADOW_INVALID;
	uint32_t old_quadrant = SHADOW_INVALID;
	uint32_t old_shadow = SHADOW_INVALID;
	int old_subdivision = -1;

	bool should_realloc = false;
	bool should_redraw = false;

	if (tuple_get<9>(*shadow_atlas).has(p_light_instance)) {
		old_key = tuple_get<9>(*shadow_atlas)[p_light_instance];
		old_quadrant = (old_key >> QUADRANT_SHIFT) & 0x3;
		old_shadow = old_key & SHADOW_INDEX_MASK;

		should_realloc =
			tuple_get<0>(tuple_get<0>(*shadow_atlas)[old_quadrant]) != (uint32_t)best_subdiv &&
			(tick - tuple_get<4>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant])[old_shadow]) >
				shadow_atlas_realloc_tolerance_msec);
		should_redraw =
			tuple_get<2>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant])[old_shadow]) != p_light_version;

		if (!should_realloc) {
			tuple_get<2>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow]) =
				p_light_version;
			// already existing, see if it should redraw or it's just OK
			return should_redraw;
		}

		old_subdivision = tuple_get<0>(tuple_get<0>(*shadow_atlas)[old_quadrant]);
	}

	bool is_omni = li->light_type == RSE::LIGHT_OMNI;
	bool found_shadow = false;
	int new_quadrant = -1;
	int new_shadow = -1;

	if (is_omni) {
		found_shadow = _shadow_atlas_find_omni_shadows(shadow_atlas, valid_quadrants,
			valid_quadrant_count, old_subdivision, tick, new_quadrant, new_shadow);
	}
	else {
		found_shadow = _shadow_atlas_find_shadow(shadow_atlas, valid_quadrants,
			valid_quadrant_count, old_subdivision, tick, new_quadrant, new_shadow);
	}

	if (found_shadow) {
		if (old_quadrant != SHADOW_INVALID) {
			tuple_get<2>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow]) = 0;
			tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow]) = RID();

			if (old_key & OMNI_LIGHT_FLAG) {
				tuple_get<2>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow + 1]) = 0;
				tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow + 1]) = RID();
			}
		}

		uint32_t new_key = new_quadrant << QUADRANT_SHIFT;
		new_key |= new_shadow;

		RendererShadowAtlasShadow* sh =
			&tuple_get<1>(tuple_get<0>(*shadow_atlas)[new_quadrant]).write[new_shadow];
		_shadow_atlas_invalidate_shadow(sh, p_atlas, shadow_atlas, new_quadrant, new_shadow);

		tuple_get<0>(*sh) = p_light_instance;
		tuple_get<4>(*sh) = tick;
		tuple_get<2>(*sh) = p_light_version;

		if (is_omni) {
			new_key |= OMNI_LIGHT_FLAG;

			int new_omni_shadow = new_shadow + 1;
			RendererShadowAtlasShadow* extra_sh =
				&tuple_get<1>(tuple_get<0>(*shadow_atlas)[new_quadrant]).write[new_omni_shadow];
			_shadow_atlas_invalidate_shadow(
				extra_sh, p_atlas, shadow_atlas, new_quadrant, new_omni_shadow);

			tuple_get<0>(*extra_sh) = p_light_instance;
			tuple_get<4>(*extra_sh) = tick;
			tuple_get<2>(*extra_sh) = p_light_version;
		}

		li->shadow_atlases.insert(p_atlas);

		// update it in map
		tuple_get<9>(*shadow_atlas)[p_light_instance] = new_key;
		// make it dirty, as it should redraw anyway
		return true;
	}

	return should_redraw;
}

void RendererRD::LightStorage::_shadow_atlas_invalidate_shadow(
	RendererShadowAtlasShadow* p_shadow, RID p_atlas, ShadowAtlas* p_shadow_atlas,
	uint32_t p_quadrant, uint32_t p_shadow_idx)
{
	if (tuple_get<0>(*p_shadow).is_valid()) {
		LightInstance* sli = light_instance_owner.get_or_null(tuple_get<0>(*p_shadow));
		uint32_t old_key = tuple_get<9>(*p_shadow_atlas)[tuple_get<0>(*p_shadow)];

		if (old_key & OMNI_LIGHT_FLAG) {
			uint32_t s = old_key & SHADOW_INDEX_MASK;
			uint32_t omni_shadow_idx = p_shadow_idx + (s == (uint32_t)p_shadow_idx ? 1 : -1);
			RendererShadowAtlasShadow* omni_shadow =
				&tuple_get<1>(tuple_get<0>(*p_shadow_atlas)[p_quadrant]).write[omni_shadow_idx];
			tuple_get<2>(*omni_shadow) = 0;
			tuple_get<0>(*omni_shadow) = RID();
		}

		tuple_get<9>(*p_shadow_atlas).erase(tuple_get<0>(*p_shadow));
		tuple_get<2>(*p_shadow) = 0;
		tuple_get<0>(*p_shadow) = RID();
		sli->shadow_atlases.erase(p_atlas);
	}
}

void RendererRD::LightStorage::shadow_atlas_update(RID p_atlas)
{
	ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_atlas);
	ERR_FAIL_NULL(shadow_atlas);

	_update_shadow_atlas(shadow_atlas);
}

RDC::DataFormat RendererRD::LightStorage::get_shadow_atlas_depth_format(bool p_16_bits)
{
	return p_16_bits ? RDC::DATA_FORMAT_D16_UNORM : RDC::DATA_FORMAT_D32_SFLOAT;
}

uint32_t RendererRD::LightStorage::get_shadow_atlas_depth_usage_bits()
{
	return RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
}

void RendererRD::LightStorage::update_directional_shadow_atlas()
{
	if (directional_shadow_depth.is_null() && directional_shadow_size > 0) {
		RDC::TextureFormat tf;
		tf.format = get_shadow_atlas_depth_format(directional_shadow_use_16_bits);
		tf.width = directional_shadow_size;
		tf.height = directional_shadow_size;
		tf.usage_bits = get_shadow_atlas_depth_usage_bits();

		directional_shadow_depth = RD::texture_create(tf, RDD::TextureView());
		Vector<RID> fb_tex;
		fb_tex.push_back(directional_shadow_depth);
		directional_shadow_fb = RD::framebuffer_create(fb_tex);
	}
}

void RendererRD::LightStorage::directional_shadow_atlas_set_size(int p_size, bool p_16_bits)
{
	p_size = Math::nearest_power_of_2_templated(p_size);

	if (directional_shadow_size == p_size && directional_shadow_use_16_bits == p_16_bits) {
		return;
	}

	directional_shadow_size = p_size;
	directional_shadow_use_16_bits = p_16_bits;

	if (directional_shadow_depth.is_valid()) {
		RD::free_rid(directional_shadow_depth);
		directional_shadow_depth = RID();
		RendererSceneRenderRD::base_uniforms_changed();
	}
}

void RendererRD::LightStorage::set_directional_shadow_count(int p_count)
{
	directional_shadow_light_count = p_count;
	directional_shadow_current_light = 0;
}

static Rect2i _get_directional_shadow_rect(int p_size, int p_shadow_count, int p_shadow_index)
{
	int split_h = 1;
	int split_v = 1;

	while (split_h * split_v < p_shadow_count) {
		if (split_h == split_v) {
			split_h <<= 1;
		}
		else {
			split_v <<= 1;
		}
	}

	Rect2i rect(0, 0, p_size, p_size);
	rect.size.width /= split_h;
	rect.size.height /= split_v;

	rect.position.x = rect.size.width * (p_shadow_index % split_h);
	rect.position.y = rect.size.height * (p_shadow_index / split_h);

	return rect;
}

Rect2i RendererRD::LightStorage::get_directional_shadow_rect()
{
	return _get_directional_shadow_rect(
		directional_shadow_size, directional_shadow_light_count, directional_shadow_current_light);
}

int RendererRD::LightStorage::get_directional_light_shadow_size(RID p_light_instance)
{
	ERR_FAIL_COND_V(directional_shadow_light_count == 0, 0);

	Rect2i r =
		_get_directional_shadow_rect(directional_shadow_size, directional_shadow_light_count, 0);

	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL_V(light_instance, 0);

	switch (light_directional_get_shadow_mode(light_instance->light)) {
	case RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL:
		break; // none
	case RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS:
		r.size.height /= 2;
		break;
	case RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS:
		r.size /= 2;
		break;
	}

	return MAX(r.size.width, r.size.height);
}

RendererRD::LightStorage::ShadowCubemap* RendererRD::LightStorage::_get_shadow_cubemap(int p_size)
{
	if (!shadow_cubemaps.has(p_size)) {
		ShadowCubemap sc;
		{
			RDC::TextureFormat tf;
			tf.format = get_cubemap_depth_format();
			tf.width = p_size;

			tf.height = p_size;
			tf.texture_type = RDC::TEXTURE_TYPE_CUBE;
			tf.array_layers = 6;
			tf.usage_bits = get_cubemap_depth_usage_bits();
			sc.first = RD::texture_create(tf, RDD::TextureView());
		}

		for (int i = 0; i < 6; i++) {
			RID side_texture =
				RD::texture_create_shared_from_slice(RD::TextureView(), sc.first, i, 0);
			Vector<RID> fbtex;
			fbtex.push_back(side_texture);
			sc.second[i] = RD::framebuffer_create(fbtex);
		}

		shadow_cubemaps[p_size] = sc;
	}

	return &shadow_cubemaps[p_size];
}

RID RendererRD::LightStorage::get_cubemap(int p_size)
{
	ShadowCubemap* cubemap = _get_shadow_cubemap(p_size);

	return cubemap->first;
}

RID RendererRD::LightStorage::get_cubemap_fb(int p_size, int p_pass)
{
	ShadowCubemap* cubemap = _get_shadow_cubemap(p_size);

	return cubemap->second[p_pass];
}

RDC::DataFormat RendererRD::LightStorage::get_cubemap_depth_format()
{
	return RD::texture_is_format_supported_for_usage(
			   RDC::DATA_FORMAT_D32_SFLOAT, RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)
			   ? RDC::DATA_FORMAT_D32_SFLOAT
			   : RDC::DATA_FORMAT_X8_D24_UNORM_PACK32;
}

uint32_t RendererRD::LightStorage::get_cubemap_depth_usage_bits()
{
	return RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT;
}

bool RendererRD::LightStorage::get_shadow_cubemaps_used() { return shadow_cubemaps_used; }

bool RendererRD::LightStorage::get_shadow_dual_paraboloid_used()
{
	return shadow_dual_paraboloid_used;
}

RID RendererRD::LightStorage::reflection_atlas_create() { return RID(); }

void RendererRD::LightStorage::finalize()
{
	free_light_data();
	free_reflection_data();

	if (directional_shadow_depth.is_valid()) {
		RendererRD::LightStorage::free(directional_shadow_depth);
		directional_shadow_depth = RID();
	}

	for (KeyValue<int, ShadowCubemap>& E : shadow_cubemaps) {
		if (E.value.first.is_valid()) {
			RendererRD::LightStorage::free(E.value.first);
		}
	}
	shadow_cubemaps.clear();
}

bool RendererRD::LightStorage::has_directional_shadows(unsigned int p_index) { return false; }


// ---------------------------------------------------------------------------
// RendererRD::ParticlesStorage
// ---------------------------------------------------------------------------

using namespace RendererRD;

void ParticlesStorage::finalize()
{
	for (int i = 0; i <= PARTICLES_MAX_USERDATAS; i++) {
		for (int j = 0; j < PARTICLES_COPY_MODE_MAX; j++) {
			particles_shader_copy_pipelines[i][j].free();
		}
	}

	if (particles_shader_copy_shader_version.is_valid()) {
		particles_shader_copy_shader.version_free(particles_shader_copy_shader_version);
		particles_shader_copy_shader_version = RID();
	}

	if (particles_shader_default_material.is_valid()) {
		MaterialStorage::material_free(particles_shader_default_material);
		particles_shader_default_material = RID();
	}
	if (particles_shader_default_shader.is_valid()) {
		MaterialStorage::shader_free(particles_shader_default_shader);
		particles_shader_default_shader = RID();
	}

}

bool ParticlesStorage::free(RID p_rid)
{
	if (owns_particles(p_rid)) {
		particles_free(p_rid);
		return true;
	}
	else if (owns_particles_collision(p_rid)) {
		particles_collision_free(p_rid);
		return true;
	}
	else if (owns_particles_collision_instance(p_rid)) {
		particles_collision_instance_free(p_rid);
		return true;
	}

	return false;
}

/* PARTICLES */

RID ParticlesStorage::particles_allocate() { return particles_owner.allocate_rid(); }

void ParticlesStorage::particles_initialize(RID p_rid) { particles_owner.initialize_rid(p_rid); }

void ParticlesStorage::particles_free(RID p_rid)
{
	Particles* particles = particles_owner.get_or_null(p_rid);

	particles->dependency.deleted_notify(p_rid);
	particles->update_list.remove_from_list();

	_particles_free_data(particles);
	particles_owner.free(p_rid);
}

void ParticlesStorage::particles_set_mode(RID p_particles, RSE::ParticlesMode p_mode)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	if (particles->mode == p_mode) {
		return;
	}

	_particles_free_data(particles);

	particles->mode = p_mode;
}

void ParticlesStorage::particles_set_emitting(RID p_particles, bool p_emitting)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->emitting = p_emitting;
}

bool ParticlesStorage::particles_get_emitting(RID p_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, false);

	return particles->emitting;
}

void ParticlesStorage::_particles_free_data(Particles* particles)
{
	if (particles->particle_buffer.is_valid()) {
		RD::free_rid(particles->particle_buffer);
		particles->particle_buffer = RID();
		RD::free_rid(particles->particle_instance_buffer);
		particles->particle_instance_buffer = RID();
	}

	particles->userdata_count = 0;

	if (particles->frame_params_buffer.is_valid()) {
		RD::free_rid(particles->frame_params_buffer);
		particles->frame_params_buffer = RID();
	}
	particles->particles_transforms_buffer_uniform_set = RID();

	if (RD::uniform_set_is_valid(particles->trail_bind_pose_uniform_set)) {
		RD::free_rid(particles->trail_bind_pose_uniform_set);
	}
	particles->trail_bind_pose_uniform_set = RID();

	if (particles->trail_bind_pose_buffer.is_valid()) {
		RD::free_rid(particles->trail_bind_pose_buffer);
		particles->trail_bind_pose_buffer = RID();
	}
	if (RD::uniform_set_is_valid(particles->collision_textures_uniform_set)) {
		RD::free_rid(particles->collision_textures_uniform_set);
	}
	particles->collision_textures_uniform_set = RID();

	if (particles->particles_sort_buffer.is_valid()) {
		RD::free_rid(particles->particles_sort_buffer);
		particles->particles_sort_buffer = RID();
		particles->particles_sort_uniform_set = RID();
	}

	if (particles->emission_buffer != nullptr) {
		particles->emission_buffer = nullptr;
		particles->emission_buffer_data.clear();
		RD::free_rid(particles->emission_storage_buffer);
		particles->emission_storage_buffer = RID();
	}

	if (particles->unused_emission_storage_buffer.is_valid()) {
		RD::free_rid(particles->unused_emission_storage_buffer);
		particles->unused_emission_storage_buffer = RID();
	}

	if (particles->unused_trail_storage_buffer.is_valid()) {
		RD::free_rid(particles->unused_trail_storage_buffer);
		particles->unused_trail_storage_buffer = RID();
	}

	if (RD::uniform_set_is_valid(particles->particles_material_uniform_set)) {
		// will need to be re-created
		RD::free_rid(particles->particles_material_uniform_set);
	}
	particles->particles_material_uniform_set = RID();
}

void ParticlesStorage::particles_set_amount(RID p_particles, int p_amount)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	if (particles->amount == p_amount) {
		return;
	}

	_particles_free_data(particles);

	particles->amount = p_amount;

	particles->prev_ticks = 0;
	particles->phase = 0;
	particles->prev_phase = 0;
	particles->clear = true;

	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_PARTICLES);
}

void ParticlesStorage::particles_set_amount_ratio(RID p_particles, float p_amount_ratio)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->amount_ratio = p_amount_ratio;
}

void ParticlesStorage::particles_set_lifetime(RID p_particles, double p_lifetime)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->lifetime = p_lifetime;
}

void ParticlesStorage::particles_set_one_shot(RID p_particles, bool p_one_shot)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->one_shot = p_one_shot;
}

void ParticlesStorage::particles_set_pre_process_time(RID p_particles, double p_time)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->pre_process_time = p_time;
}

void ParticlesStorage::particles_request_process_time(
	RID p_particles, real_t p_request_process_time, real_t p_request_process_time_residual)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->request_process_time = p_request_process_time;
	particles->request_process_time_residual = p_request_process_time_residual;
}

void ParticlesStorage::particles_set_explosiveness_ratio(RID p_particles, real_t p_ratio)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->explosiveness = p_ratio;
}

void ParticlesStorage::particles_set_randomness_ratio(RID p_particles, real_t p_ratio)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->randomness = p_ratio;
}

void ParticlesStorage::particles_set_custom_aabb(RID p_particles, const AABB& p_aabb)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->custom_aabb = p_aabb;
	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void ParticlesStorage::particles_set_speed_scale(RID p_particles, double p_scale)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->speed_scale = p_scale;
}

void ParticlesStorage::particles_set_use_local_coordinates(RID p_particles, bool p_enable)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->use_local_coords = p_enable;
	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_PARTICLES);
}

void ParticlesStorage::particles_set_fixed_fps(RID p_particles, int p_fps)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->fixed_fps = p_fps;

	_particles_free_data(particles);

	particles->prev_ticks = 0;
	particles->phase = 0;
	particles->prev_phase = 0;
	particles->clear = true;

	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_PARTICLES);
}

void ParticlesStorage::particles_set_interpolate(RID p_particles, bool p_enable)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->interpolate = p_enable;
}

void ParticlesStorage::particles_set_fractional_delta(RID p_particles, bool p_enable)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->fractional_delta = p_enable;
}

void ParticlesStorage::particles_set_trails(RID p_particles, bool p_enable, double p_length)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	ERR_FAIL_COND(p_length < 0.01 - CMP_EPSILON);
	p_length = MIN(10.0, p_length);

	particles->trails_enabled = p_enable;
	particles->trail_lifetime = p_length;

	_particles_free_data(particles);

	particles->prev_ticks = 0;
	particles->phase = 0;
	particles->prev_phase = 0;
	particles->clear = true;

	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_PARTICLES);
}

void ParticlesStorage::particles_set_trail_bind_poses(
	RID p_particles, const Vector<Transform3D>& p_bind_poses)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	if (particles->trail_bind_pose_buffer.is_valid() &&
		particles->trail_bind_poses.size() != p_bind_poses.size()) {
		_particles_free_data(particles);

		particles->prev_ticks = 0;
		particles->phase = 0;
		particles->prev_phase = 0;
		particles->clear = true;
	}
	particles->trail_bind_poses = p_bind_poses;
	particles->trail_bind_poses_dirty = true;

	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_PARTICLES);
}

void ParticlesStorage::particles_set_collision_base_size(RID p_particles, real_t p_size)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->collision_base_size = p_size;
}

void ParticlesStorage::particles_set_transform_align(
	RID p_particles, RSE::ParticlesTransformAlign p_transform_align)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->transform_align = p_transform_align;
}

void ParticlesStorage::particles_set_transform_align_channel_filter(
	RID p_particles, RSE::ParticlesTransformAlignCustomSrc p_transform_align_channel_filter)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->transform_align_src = p_transform_align_channel_filter;
}

void ParticlesStorage::particles_set_transform_align_axis(
	RID p_particles, RSE::ParticlesTransformAlignAxis p_rotation_axis)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->transform_align_axis = p_rotation_axis;
}

void ParticlesStorage::particles_set_process_material(RID p_particles, RID p_material)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->process_material = p_material;
	particles->dependency.changed_notify(
		Dependency::DEPENDENCY_CHANGED_PARTICLES); // the instance buffer may have changed
}

RID ParticlesStorage::particles_get_process_material(RID p_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, RID());

	return particles->process_material;
}

void ParticlesStorage::particles_set_draw_order(RID p_particles, RSE::ParticlesDrawOrder p_order)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->draw_order = p_order;
}

void ParticlesStorage::particles_set_draw_passes(RID p_particles, int p_passes)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->draw_passes.resize(p_passes);
}

void ParticlesStorage::particles_set_draw_pass_mesh(RID p_particles, int p_pass, RID p_mesh)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	ERR_FAIL_INDEX(p_pass, particles->draw_passes.size());
	particles->draw_passes.write[p_pass] = p_mesh;
}

void ParticlesStorage::particles_restart(RID p_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->restart_request = true;
}

void ParticlesStorage::particles_set_seed(RID p_particles, uint32_t p_seed)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->random_seed = p_seed;
}

void ParticlesStorage::_particles_allocate_emission_buffer(Particles* particles)
{
	ERR_FAIL_COND(particles->emission_buffer != nullptr);

	particles->emission_buffer_data.resize(
		sizeof(ParticleEmissionBuffer::Data) * particles->amount + sizeof(uint32_t) * 4);
	memset(particles->emission_buffer_data.ptrw(), 0, particles->emission_buffer_data.size());
	particles->emission_buffer =
		reinterpret_cast<ParticleEmissionBuffer*>(particles->emission_buffer_data.ptrw());
	particles->emission_buffer->particle_max = particles->amount;

	particles->emission_storage_buffer = RD::storage_buffer_create(
		particles->emission_buffer_data.size(), particles->emission_buffer_data);

	if (RD::uniform_set_is_valid(particles->particles_material_uniform_set)) {
		// will need to be re-created
		RD::free_rid(particles->particles_material_uniform_set);
		particles->particles_material_uniform_set = RID();
	}
}

void ParticlesStorage::_particles_ensure_unused_emission_buffer(Particles* particles)
{
	if (particles->unused_emission_storage_buffer.is_null()) {
		// For rendering devices that do not support empty arrays (like C++),
		// we need to size the buffer with at least 1 element.
		particles->unused_emission_storage_buffer =
			RD::storage_buffer_create(sizeof(ParticleEmissionBuffer));
	}
}

void ParticlesStorage::_particles_ensure_unused_trail_buffer(Particles* particles)
{
	if (particles->unused_trail_storage_buffer.is_null()) {
		particles->unused_trail_storage_buffer =
			RD::storage_buffer_create(16 * sizeof(float)); // Size of mat4.
	}
}

void ParticlesStorage::particles_set_subemitter(RID p_particles, RID p_subemitter_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	ERR_FAIL_COND(p_particles == p_subemitter_particles);

	particles->sub_emitter = p_subemitter_particles;

	if (RD::uniform_set_is_valid(particles->particles_material_uniform_set)) {
		RD::free_rid(particles->particles_material_uniform_set);
		particles->particles_material_uniform_set =
			RID(); // clear and force to re create sub emitting
	}
}

void ParticlesStorage::particles_emit(RID p_particles, const Transform3D& p_transform,
	const Vector3& p_velocity, const Color& p_color, const Color& p_custom, uint32_t p_emit_flags)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	ERR_FAIL_COND(particles->amount == 0);

	if (particles->emitting) {
		particles->clear = true;
		particles->emitting = false;
	}

	if (particles->emission_buffer == nullptr) {
		_particles_allocate_emission_buffer(particles);
	}

	particles->inactive = false;
	particles->inactive_time = 0;

	int32_t idx = particles->emission_buffer->particle_count;
	if (idx < particles->emission_buffer->particle_max) {
		RendererRD::MaterialStorage::store_transform(
			p_transform, particles->emission_buffer->data[idx].xform);

		particles->emission_buffer->data[idx].velocity[0] = p_velocity.x;
		particles->emission_buffer->data[idx].velocity[1] = p_velocity.y;
		particles->emission_buffer->data[idx].velocity[2] = p_velocity.z;

		particles->emission_buffer->data[idx].custom[0] = p_custom.r;
		particles->emission_buffer->data[idx].custom[1] = p_custom.g;
		particles->emission_buffer->data[idx].custom[2] = p_custom.b;
		particles->emission_buffer->data[idx].custom[3] = p_custom.a;

		particles->emission_buffer->data[idx].color[0] = p_color.r;
		particles->emission_buffer->data[idx].color[1] = p_color.g;
		particles->emission_buffer->data[idx].color[2] = p_color.b;
		particles->emission_buffer->data[idx].color[3] = p_color.a;

		particles->emission_buffer->data[idx].flags = p_emit_flags;
		particles->emission_buffer->particle_count++;
	}
}

void ParticlesStorage::particles_request_process(RID p_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	if (!particles->dirty) {
		particles->dirty = true;

		if (!particles->update_list.in_list()) {
			particle_update_list.add(&particles->update_list);
		}
	}
}

AABB ParticlesStorage::particles_get_current_aabb(RID p_particles)
{
	const Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, AABB());

	int total_amount = particles->amount;
	if (particles->trails_enabled && particles->trail_bind_poses.size() > 1) {
		total_amount *= particles->trail_bind_poses.size();
	}

	uint32_t particle_data_size =
		sizeof(ParticleData) + sizeof(float) * 4 * particles->userdata_count;
	Vector<uint8_t> buffer = RD::buffer_get_data(particles->particle_buffer);
	ERR_FAIL_COND_V(buffer.size() != (int)(total_amount * particle_data_size), AABB());

	Transform3D inv = particles->emission_transform.affine_inverse();

	AABB aabb;
	if (buffer.size()) {
		bool first = true;

		const uint8_t* data_ptr = (const uint8_t*)buffer.ptr();

		for (int i = 0; i < total_amount; i++) {
			const ParticleData& particle_data =
				*(const ParticleData*)&data_ptr[particle_data_size * i];
			if (particle_data.active) {
				Vector3 pos = Vector3(
					particle_data.xform[12], particle_data.xform[13], particle_data.xform[14]);
				if (!particles->use_local_coords) {
					pos = inv.xform(pos);
				}
				if (first) {
					aabb.position = pos;
					first = false;
				}
				else {
					aabb.expand_to(pos);
				}
			}
		}
	}

	float longest_axis_size = 0;
	for (int i = 0; i < particles->draw_passes.size(); i++) {
		if (particles->draw_passes[i].is_valid()) {
			AABB maabb =
				MeshStorage::mesh_get_aabb(particles->draw_passes[i], RID());
			longest_axis_size = MAX(maabb.get_longest_axis_size(), longest_axis_size);
		}
	}

	aabb.grow_by(longest_axis_size);

	return aabb;
}

AABB ParticlesStorage::particles_get_aabb(RID p_particles)
{
	const Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, AABB());

	return particles->custom_aabb;
}

void ParticlesStorage::particles_set_emission_transform(
	RID p_particles, const Transform3D& p_transform)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->emission_transform = p_transform;
}

void ParticlesStorage::particles_set_emitter_velocity(RID p_particles, const Vector3& p_velocity)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->emitter_velocity = p_velocity;
}

void ParticlesStorage::particles_set_interp_to_end(RID p_particles, float p_interp)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->interp_to_end = p_interp;
}

int ParticlesStorage::particles_get_draw_passes(RID p_particles)
{
	const Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, 0);

	return particles->draw_passes.size();
}

RID ParticlesStorage::particles_get_draw_pass_mesh(RID p_particles, int p_pass)
{
	const Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, RID());
	ERR_FAIL_INDEX_V(p_pass, particles->draw_passes.size(), RID());

	return particles->draw_passes[p_pass];
}

void ParticlesStorage::particles_update_dependency(RID p_particles, DependencyTracker* p_instance)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	p_instance->update_dependency(&particles->dependency);
}

void ParticlesStorage::particles_get_instance_buffer_motion_vectors_offsets(
	RID p_particles, uint32_t& r_current_offset, uint32_t& r_prev_offset)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	r_current_offset = particles->instance_motion_vectors_current_offset;
	r_prev_offset = particles->instance_motion_vectors_previous_offset;
}

void ParticlesStorage::particles_add_collision(RID p_particles, RID p_particles_collision_instance)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->collisions.insert(p_particles_collision_instance);
}

void ParticlesStorage::particles_remove_collision(
	RID p_particles, RID p_particles_collision_instance)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->collisions.erase(p_particles_collision_instance);
}

void ParticlesStorage::particles_set_canvas_sdf_collision(RID p_particles, bool p_enable,
	const Transform2D& p_xform, const Rect2& p_to_screen, RID p_texture)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->has_sdf_collision = p_enable;
	particles->sdf_collision_transform = p_xform;
	particles->sdf_collision_to_screen = p_to_screen;
	particles->sdf_collision_texture = p_texture;
}

void ParticlesStorage::_particles_process(Particles* p_particles, double p_delta)
{
	if (p_particles->particles_material_uniform_set.is_null() ||
		!RD::uniform_set_is_valid(p_particles->particles_material_uniform_set)) {
		thread_local LocalVector<RD::Uniform> uniforms;
		uniforms.clear();

		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 0;
			u.append_id(p_particles->frame_params_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 1;
			u.append_id(p_particles->particle_buffer);
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 2;
			if (p_particles->emission_storage_buffer.is_valid()) {
				u.append_id(p_particles->emission_storage_buffer);
			}
			else {
				_particles_ensure_unused_emission_buffer(p_particles);
				u.append_id(p_particles->unused_emission_storage_buffer);
			}
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 3;
			Particles* sub_emitter = particles_owner.get_or_null(p_particles->sub_emitter);
			if (sub_emitter) {
				if (sub_emitter->emission_buffer ==
					nullptr) { // no emission buffer, allocate emission buffer
					_particles_allocate_emission_buffer(sub_emitter);
				}
				u.append_id(sub_emitter->emission_storage_buffer);
			}
			else {
				_particles_ensure_unused_emission_buffer(p_particles);
				u.append_id(p_particles->unused_emission_storage_buffer);
			}
			uniforms.push_back(u);
		}

		p_particles->particles_material_uniform_set =
			RD::uniform_set_create(uniforms, particles_shader_default_shader_rd, 1);
	}

	double new_phase =
		Math::fmod((double)(p_particles->phase + (p_delta / p_particles->lifetime)), 1.0);

	// move back history (if there is any)
	for (uint32_t i = p_particles->frame_history.size() - 1; i > 0; i--) {
		p_particles->frame_history[i] = p_particles->frame_history[i - 1];
	}
	// update current frame
	ParticlesFrameParams& frame_params = p_particles->frame_history[0];

	if (p_particles->clear) {
		p_particles->cycle_number = 0;
	}
	else if (new_phase < p_particles->phase) {
		if (p_particles->one_shot) {
			p_particles->emitting = false;
		}
		p_particles->cycle_number++;
	}

	frame_params.emitting = p_particles->emitting;
	frame_params.system_phase = new_phase;
	frame_params.prev_system_phase = p_particles->phase;

	p_particles->phase = new_phase;

	frame_params.time = RendererCompositorRD::get_total_time();
	frame_params.delta = p_delta;
	frame_params.random_seed = p_particles->random_seed;
	frame_params.explosiveness = p_particles->explosiveness;
	frame_params.randomness = p_particles->randomness;

	if (p_particles->use_local_coords) {
		RendererRD::MaterialStorage::store_transform(
			Transform3D(), frame_params.emission_transform);
	}
	else {
		RendererRD::MaterialStorage::store_transform(
			p_particles->emission_transform, frame_params.emission_transform);
	}

	frame_params.cycle = p_particles->cycle_number;
	frame_params.frame = p_particles->frame_counter++;
	frame_params.amount_ratio = p_particles->amount_ratio;
	frame_params.pad1 = 0;
	frame_params.pad2 = 0;
	frame_params.emitter_velocity[0] = p_particles->emitter_velocity.x;
	frame_params.emitter_velocity[1] = p_particles->emitter_velocity.y;
	frame_params.emitter_velocity[2] = p_particles->emitter_velocity.z;
	frame_params.interp_to_end = p_particles->interp_to_end;

	{ // collision and attractors

		frame_params.collider_count = 0;
		frame_params.attractor_count = 0;
		frame_params.particle_size = p_particles->collision_base_size;

		RID collision_3d_textures[ParticlesFrameParams::MAX_3D_TEXTURES];
		RID collision_heightmap_texture;

		Transform3D to_particles;
		if (p_particles->use_local_coords) {
			to_particles = p_particles->emission_transform.affine_inverse();
		}

		if (p_particles->has_sdf_collision &&
			RD::texture_is_valid(p_particles->sdf_collision_texture)) {
			// 2D collision

			Transform2D xform =
				p_particles
					->sdf_collision_transform; // will use dotproduct manually so invert beforehand

			if (!p_particles->use_local_coords) {
				Transform2D emission;
				emission.columns[0] = Vector2(p_particles->emission_transform.basis.get_column(0).x,
					p_particles->emission_transform.basis.get_column(0).y);
				emission.columns[1] = Vector2(p_particles->emission_transform.basis.get_column(1).x,
					p_particles->emission_transform.basis.get_column(1).y);
				emission.set_origin(Vector2(p_particles->emission_transform.origin.x,
					p_particles->emission_transform.origin.y));
				xform = xform * emission.affine_inverse();
			}

			Transform2D revert = xform.affine_inverse();
			frame_params.collider_count = 1;
			frame_params.colliders[0].transform[0] = xform.columns[0][0];
			frame_params.colliders[0].transform[1] = xform.columns[0][1];
			frame_params.colliders[0].transform[2] = 0;
			frame_params.colliders[0].transform[3] = xform.columns[2][0];

			frame_params.colliders[0].transform[4] = xform.columns[1][0];
			frame_params.colliders[0].transform[5] = xform.columns[1][1];
			frame_params.colliders[0].transform[6] = 0;
			frame_params.colliders[0].transform[7] = xform.columns[2][1];

			frame_params.colliders[0].transform[8] = revert.columns[0][0];
			frame_params.colliders[0].transform[9] = revert.columns[0][1];
			frame_params.colliders[0].transform[10] = 0;
			frame_params.colliders[0].transform[11] = revert.columns[2][0];

			frame_params.colliders[0].transform[12] = revert.columns[1][0];
			frame_params.colliders[0].transform[13] = revert.columns[1][1];
			frame_params.colliders[0].transform[14] = 0;
			frame_params.colliders[0].transform[15] = revert.columns[2][1];

			frame_params.colliders[0].extents[0] = p_particles->sdf_collision_to_screen.size.x;
			frame_params.colliders[0].extents[1] = p_particles->sdf_collision_to_screen.size.y;
			frame_params.colliders[0].extents[2] = p_particles->sdf_collision_to_screen.position.x;
			frame_params.colliders[0].scale = p_particles->sdf_collision_to_screen.position.y;
			frame_params.colliders[0].texture_index = 0;
			frame_params.colliders[0].type = ParticlesFrameParams::COLLISION_TYPE_2D_SDF;

			collision_heightmap_texture = p_particles->sdf_collision_texture;

			// replace in all other history frames where used because parameters are no longer valid
			// if screen moves
			for (ParticlesFrameParams& params : p_particles->frame_history) {
				if (params.collider_count > 0 &&
					params.colliders[0].type == ParticlesFrameParams::COLLISION_TYPE_2D_SDF) {
					params.colliders[0] = frame_params.colliders[0];
				}
			}
		}

		uint32_t collision_3d_textures_used = 0;
		for (const RID& E : p_particles->collisions) {
			ParticlesCollisionInstance* pci = particles_collision_instance_owner.get_or_null(E);
			if (!pci || !pci->second) {
				continue;
			}
			ParticlesCollision* pc = particles_collision_owner.get_or_null(pci->first.first);
			ERR_CONTINUE(!pc);

			Transform3D to_collider = pci->first.second;
			if (p_particles->use_local_coords) {
				to_collider = to_particles * to_collider;
			}
			Vector3 scale = to_collider.basis.get_scale();
			to_collider.basis.orthonormalize();

			if (tuple_get<0>(*pc) <= RSE::PARTICLES_COLLISION_TYPE_VECTOR_FIELD_ATTRACT) {
				// attractor
				if (frame_params.attractor_count >= ParticlesFrameParams::MAX_ATTRACTORS) {
					continue;
				}

				ParticlesFrameParams::Attractor& attr =
					frame_params.attractors[frame_params.attractor_count];

				RendererRD::MaterialStorage::store_transform(to_collider, attr.transform);
				attr.strength = tuple_get<4>(*pc);
				attr.attenuation = tuple_get<5>(*pc);
				attr.directionality = tuple_get<6>(*pc);

				switch (tuple_get<0>(*pc)) {
				case RSE::PARTICLES_COLLISION_TYPE_SPHERE_ATTRACT: {
					attr.type = ParticlesFrameParams::ATTRACTOR_TYPE_SPHERE;
					float radius = tuple_get<2>(*pc);
					radius *= (scale.x + scale.y + scale.z) / 3.0;
					attr.extents[0] = radius;
					attr.extents[1] = radius;
					attr.extents[2] = radius;
				} break;
				case RSE::PARTICLES_COLLISION_TYPE_BOX_ATTRACT: {
					attr.type = ParticlesFrameParams::ATTRACTOR_TYPE_BOX;
					Vector3 extents = tuple_get<3>(*pc) * scale;
					attr.extents[0] = extents.x;
					attr.extents[1] = extents.y;
					attr.extents[2] = extents.z;
				} break;
				case RSE::PARTICLES_COLLISION_TYPE_VECTOR_FIELD_ATTRACT: {
					if (collision_3d_textures_used >= ParticlesFrameParams::MAX_3D_TEXTURES) {
						continue;
					}
					attr.type = ParticlesFrameParams::ATTRACTOR_TYPE_VECTOR_FIELD;
					Vector3 extents = tuple_get<3>(*pc) * scale;
					attr.extents[0] = extents.x;
					attr.extents[1] = extents.y;
					attr.extents[2] = extents.z;
					attr.texture_index = collision_3d_textures_used;

					collision_3d_textures[collision_3d_textures_used] = tuple_get<7>(*pc);
					collision_3d_textures_used++;
				} break;
				default: {
				}
				}

				frame_params.attractor_count++;
			}
			else {
				// collider
				if (frame_params.collider_count >= ParticlesFrameParams::MAX_COLLIDERS) {
					continue;
				}

				ParticlesFrameParams::Collider& col =
					frame_params.colliders[frame_params.collider_count];

				RendererRD::MaterialStorage::store_transform(to_collider, col.transform);
				switch (tuple_get<0>(*pc)) {
				case RSE::PARTICLES_COLLISION_TYPE_SPHERE_COLLIDE: {
					col.type = ParticlesFrameParams::COLLISION_TYPE_SPHERE;
					float radius = tuple_get<2>(*pc);
					radius *= (scale.x + scale.y + scale.z) / 3.0;
					col.extents[0] = radius;
					col.extents[1] = radius;
					col.extents[2] = radius;
				} break;
				case RSE::PARTICLES_COLLISION_TYPE_BOX_COLLIDE: {
					col.type = ParticlesFrameParams::COLLISION_TYPE_BOX;
					Vector3 extents = tuple_get<3>(*pc) * scale;
					col.extents[0] = extents.x;
					col.extents[1] = extents.y;
					col.extents[2] = extents.z;
				} break;
				case RSE::PARTICLES_COLLISION_TYPE_SDF_COLLIDE: {
					if (collision_3d_textures_used >= ParticlesFrameParams::MAX_3D_TEXTURES) {
						continue;
					}
					col.type = ParticlesFrameParams::COLLISION_TYPE_SDF;
					Vector3 extents = tuple_get<3>(*pc) * scale;
					col.extents[0] = extents.x;
					col.extents[1] = extents.y;
					col.extents[2] = extents.z;
					col.texture_index = collision_3d_textures_used;
					col.scale = (scale.x + scale.y + scale.z) *
								0.333333333333; // non uniform scale non supported

					collision_3d_textures[collision_3d_textures_used] = tuple_get<7>(*pc);
					collision_3d_textures_used++;
				} break;
				case RSE::PARTICLES_COLLISION_TYPE_HEIGHTFIELD_COLLIDE: {
					if (collision_heightmap_texture != RID()) { // already taken
						continue;
					}

					col.type = ParticlesFrameParams::COLLISION_TYPE_HEIGHT_FIELD;
					Vector3 extents = tuple_get<3>(*pc) * scale;
					col.extents[0] = extents.x;
					col.extents[1] = extents.y;
					col.extents[2] = extents.z;
					collision_heightmap_texture = tuple_get<8>(*pc);
				} break;
				default: {
				}
				}

				frame_params.collider_count++;
			}
		}

		bool different = false;
		if (collision_3d_textures_used == p_particles->collision_3d_textures_used) {
			for (int i = 0; i < ParticlesFrameParams::MAX_3D_TEXTURES; i++) {
				if (p_particles->collision_3d_textures[i] != collision_3d_textures[i]) {
					different = true;
					break;
				}
			}
		}

		if (collision_heightmap_texture != p_particles->collision_heightmap_texture) {
			different = true;
		}

		bool uniform_set_valid =
			RD::uniform_set_is_valid(p_particles->collision_textures_uniform_set);

		if (different || !uniform_set_valid) {
			if (uniform_set_valid) {
				RD::free_rid(p_particles->collision_textures_uniform_set);
			}

			thread_local LocalVector<RD::Uniform> uniforms;
			uniforms.clear();

			{
				RD::Uniform u;
				u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
				u.binding = 0;
				for (uint32_t i = 0; i < ParticlesFrameParams::MAX_3D_TEXTURES; i++) {
					RID rd_tex;
					if (i < collision_3d_textures_used) {
						if (TextureStorage::texture_get_type(
								collision_3d_textures[i]) == TextureStorage::TYPE_3D) {
							rd_tex = TextureStorage::texture_get_rd_texture(
								collision_3d_textures[i]);
						}
					}

					if (rd_tex == RID()) {
						rd_tex = RendererRD::TextureStorage::texture_rd_get_default(
							TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
					}
					u.append_id(rd_tex);
				}
				uniforms.push_back(u);
			}
			{
				RD::Uniform u;
				u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
				u.binding = 1;
				if (collision_heightmap_texture.is_valid()) {
					u.append_id(collision_heightmap_texture);
				}
				else {
					u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
						TextureStorage::DEFAULT_RD_TEXTURE_BLACK));
				}
				uniforms.push_back(u);
			}
			p_particles->collision_textures_uniform_set =
				RD::uniform_set_create(uniforms, particles_shader_default_shader_rd, 2);
			p_particles->collision_heightmap_texture = collision_heightmap_texture;
		}
	}

	ParticlesShaderPushConstant push_constant;

	int process_amount = p_particles->amount;

	if (p_particles->trails_enabled && p_particles->trail_bind_poses.size() > 1) {
		process_amount *= p_particles->trail_bind_poses.size();
	}
	push_constant.clear = p_particles->clear;
	push_constant.total_particles = p_particles->amount;
	push_constant.lifetime = p_particles->lifetime;
	push_constant.trail_size = p_particles->trail_params.size();
	push_constant.use_fractional_delta = p_particles->fractional_delta;
	push_constant.sub_emitter_mode =
		!p_particles->emitting && p_particles->emission_buffer &&
		(p_particles->emission_buffer->particle_count > 0 || p_particles->force_sub_emit);
	push_constant.trail_pass = false;

	p_particles->force_sub_emit = false; // reset

	Particles* sub_emitter = particles_owner.get_or_null(p_particles->sub_emitter);

	if (sub_emitter && sub_emitter->emission_storage_buffer.is_valid()) {
		int32_t zero[4] = {0, sub_emitter->amount, 0, 0};
		push_constant.can_emit = true;

		if (sub_emitter->emitting) {
			sub_emitter->emitting = false;
			sub_emitter->clear = true; // will need to clear if it was emitting, sorry
		}
		// make sure the sub emitter processes particles too
		sub_emitter->inactive = false;
		sub_emitter->inactive_time = 0;

		sub_emitter->force_sub_emit = true;

	}
	else {
		push_constant.can_emit = false;
	}

	if (p_particles->emission_buffer && p_particles->emission_buffer->particle_count) {
		p_particles->emission_buffer->particle_count = 0;
	}

	p_particles->clear = false;

	if (p_particles->trail_params.size() > 1) {
		// fill the trail params
		for (uint32_t i = 0; i < p_particles->trail_params.size(); i++) {
			uint32_t src_idx =
				i * p_particles->frame_history.size() / p_particles->trail_params.size();
			if (p_particles->speed_scale <= 0.0) {
				// Stop trails.
				src_idx = 0;
			}
			p_particles->trail_params[i] = p_particles->frame_history[src_idx];
		}
	}
	else {
		p_particles->trail_params[0] = p_particles->frame_history[0];
	}

	ParticleProcessMaterialData* m =
		static_cast<ParticleProcessMaterialData*>(MaterialStorage::material_get_data(
			p_particles->process_material, MaterialStorage::SHADER_TYPE_PARTICLES));
	if (!m) {
		m = static_cast<ParticleProcessMaterialData*>(MaterialStorage::material_get_data(
			particles_shader_default_material, MaterialStorage::SHADER_TYPE_PARTICLES));
	}

	ERR_FAIL_NULL(m);

	p_particles->has_collision_cache = m->shader_data->uses_collision;

	// todo should maybe compute all particle systems together?
	RD::ComputeListID compute_list = RD::compute_list_begin();
	RD::compute_list_bind_uniform_set(
		compute_list, particles_shader_base_uniform_set, BASE_UNIFORM_SET);
	RD::compute_list_bind_uniform_set(
		compute_list, p_particles->particles_material_uniform_set, MATERIAL_UNIFORM_SET);
	RD::compute_list_bind_uniform_set(
		compute_list, p_particles->collision_textures_uniform_set, COLLISION_TEXTURTES_UNIFORM_SET);

	if (m->uniform_set.is_valid() && RD::uniform_set_is_valid(m->uniform_set)) {
		RD::compute_list_bind_uniform_set(compute_list, m->uniform_set, 3);
		m->set_as_used();
	}

	RD::compute_list_set_push_constant(
		compute_list, &push_constant, sizeof(ParticlesShaderPushConstant));

	if (p_particles->trails_enabled && p_particles->trail_bind_poses.size() > 1) {
		// trails requires two passes in order to catch particle starts
		RD::compute_list_dispatch_threads(
			compute_list, process_amount / p_particles->trail_bind_poses.size(), 1, 1);

		RD::compute_list_add_barrier(compute_list);

		push_constant.trail_pass = true;
		RD::compute_list_set_push_constant(
			compute_list, &push_constant, sizeof(ParticlesShaderPushConstant));
		RD::compute_list_dispatch_threads(compute_list, process_amount - p_particles->amount, 1, 1);
	}
	else {
		RD::compute_list_dispatch_threads(compute_list, process_amount, 1, 1);
	}

	RD::compute_list_end();
}

Dependency* ParticlesStorage::particles_get_dependency(RID p_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, nullptr);

	return &particles->dependency;
}

bool ParticlesStorage::particles_is_inactive(RID p_particles)
{
	const Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, false);
	return !particles->emitting && particles->inactive;
}

/* Particles SHADER */

RendererRD::MaterialStorage::ShaderData* ParticlesStorage::_create_particles_shader_func()
{
	return memnew(MaterialStorage::ShaderData(MaterialStorage::SHADER_TYPE_PARTICLES));
}

RendererRD::MaterialStorage::MaterialData* ParticlesStorage::_create_particles_material_func(
	ParticlesShaderData* p_shader)
{
	ParticleProcessMaterialData* material_data = memnew(ParticleProcessMaterialData);
	material_data->shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

/* PARTICLES COLLISION API */

RID ParticlesStorage::particles_collision_allocate()
{
	return particles_collision_owner.allocate_rid();
}

void ParticlesStorage::particles_collision_initialize(RID p_rid)
{
	particles_collision_owner.initialize_rid(p_rid, make_renderer_particles_collision<RID>());
}

void ParticlesStorage::particles_collision_free(RID p_rid)
{
	ParticlesCollision* particles_collision = particles_collision_owner.get_or_null(p_rid);

	if (tuple_get<8>(*particles_collision).is_valid()) {
		RD::free_rid(tuple_get<8>(*particles_collision));
	}
	tuple_get<13>(*particles_collision).deleted_notify(p_rid);
	particles_collision_owner.free(p_rid);
}

RID ParticlesStorage::particles_collision_get_heightfield_framebuffer(
	RID p_particles_collision)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, RID());
	ERR_FAIL_COND_V(
		tuple_get<0>(*particles_collision) != RSE::PARTICLES_COLLISION_TYPE_HEIGHTFIELD_COLLIDE, RID());

	if (tuple_get<8>(*particles_collision) == RID()) {
		// create
		const int resolutions[RSE::PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_MAX] = {
			256, 512, 1024, 2048, 4096, 8192};
		Size2i size;
		if (tuple_get<3>(*particles_collision).x > tuple_get<3>(*particles_collision).z) {
			size.x = resolutions[tuple_get<12>(*particles_collision)];
			size.y =
				int32_t(tuple_get<3>(*particles_collision).z / tuple_get<3>(*particles_collision).x * size.x);
		}
		else {
			size.y = resolutions[tuple_get<12>(*particles_collision)];
			size.x =
				int32_t(tuple_get<3>(*particles_collision).x / tuple_get<3>(*particles_collision).z * size.y);
		}

		RDC::TextureFormat tf;
		tf.format = RDC::DATA_FORMAT_D32_SFLOAT;
		tf.width = size.x;
		tf.height = size.y;
		tf.texture_type = RDC::TEXTURE_TYPE_2D;
		tf.usage_bits =
			RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;

		tuple_get<8>(*particles_collision) = RD::texture_create(tf, RDD::TextureView());

		Vector<RID> fb_tex;
		fb_tex.push_back(tuple_get<8>(*particles_collision));
		tuple_get<9>(*particles_collision) = RD::framebuffer_create(fb_tex);
		tuple_get<10>(*particles_collision) = size;
	}

	return tuple_get<9>(*particles_collision);
}

void ParticlesStorage::particles_collision_set_collision_type(
	RID p_particles_collision, RSE::ParticlesCollisionType p_type)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	if (p_type == tuple_get<0>(*particles_collision)) {
		return;
	}

	if (tuple_get<8>(*particles_collision).is_valid()) {
		RD::free_rid(tuple_get<8>(*particles_collision));
		tuple_get<8>(*particles_collision) = RID();
	}
	tuple_get<0>(*particles_collision) = p_type;
	tuple_get<13>(*particles_collision).changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void ParticlesStorage::particles_collision_set_cull_mask(
	RID p_particles_collision, uint32_t p_cull_mask)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);
	tuple_get<1>(*particles_collision) = p_cull_mask;
	tuple_get<13>(*particles_collision).changed_notify(Dependency::DEPENDENCY_CHANGED_CULL_MASK);
}

uint32_t ParticlesStorage::particles_collision_get_cull_mask(RID p_particles_collision)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, 0);
	return tuple_get<1>(*particles_collision);
}

uint32_t ParticlesStorage::particles_collision_get_height_field_mask(
	RID p_particles_collision)
{
	const ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, false);
	return tuple_get<11>(*particles_collision);
}

void ParticlesStorage::particles_collision_set_height_field_mask(
	RID p_particles_collision, uint32_t p_heightfield_mask)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);
	tuple_get<11>(*particles_collision) = p_heightfield_mask;
}

void ParticlesStorage::particles_collision_set_sphere_radius(
	RID p_particles_collision, real_t p_radius)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	tuple_get<2>(*particles_collision) = p_radius;
	tuple_get<13>(*particles_collision).changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void ParticlesStorage::particles_collision_set_box_extents(
	RID p_particles_collision, const Vector3& p_extents)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	tuple_get<3>(*particles_collision) = p_extents;
	tuple_get<13>(*particles_collision).changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void ParticlesStorage::particles_collision_set_attractor_strength(
	RID p_particles_collision, real_t p_strength)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	tuple_get<4>(*particles_collision) = p_strength;
}

void ParticlesStorage::particles_collision_set_attractor_directionality(
	RID p_particles_collision, real_t p_directionality)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	tuple_get<6>(*particles_collision) = p_directionality;
}

void ParticlesStorage::particles_collision_set_attractor_attenuation(
	RID p_particles_collision, real_t p_curve)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	tuple_get<5>(*particles_collision) = p_curve;
}

void ParticlesStorage::particles_collision_set_field_texture(
	RID p_particles_collision, RID p_texture)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	tuple_get<7>(*particles_collision) = p_texture;
}

void ParticlesStorage::particles_collision_height_field_update(RID p_particles_collision)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);
	tuple_get<13>(*particles_collision).changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void ParticlesStorage::particles_collision_set_height_field_resolution(
	RID p_particles_collision, RSE::ParticlesCollisionHeightfieldResolution p_resolution)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);
	ERR_FAIL_INDEX(p_resolution, RSE::PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_MAX);

	if (tuple_get<12>(*particles_collision) == p_resolution) {
		return;
	}

	tuple_get<12>(*particles_collision) = p_resolution;

	if (tuple_get<8>(*particles_collision).is_valid()) {
		RD::free_rid(tuple_get<8>(*particles_collision));
		tuple_get<8>(*particles_collision) = RID();
	}
}

AABB ParticlesStorage::particles_collision_get_aabb(RID p_particles_collision)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, AABB());

	switch (tuple_get<0>(*particles_collision)) {
	case RSE::PARTICLES_COLLISION_TYPE_SPHERE_ATTRACT:
	case RSE::PARTICLES_COLLISION_TYPE_SPHERE_COLLIDE: {
		AABB aabb;
		aabb.position = -Vector3(1, 1, 1) * tuple_get<2>(*particles_collision);
		aabb.size = Vector3(2, 2, 2) * tuple_get<2>(*particles_collision);
		return aabb;
	}
	default: {
		AABB aabb;
		aabb.position = -tuple_get<3>(*particles_collision);
		aabb.size = tuple_get<3>(*particles_collision) * 2;
		return aabb;
	}
	}
}

Vector3 ParticlesStorage::particles_collision_get_extents(RID p_particles_collision)
{
	const ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, Vector3());
	return tuple_get<3>(*particles_collision);
}

bool ParticlesStorage::particles_collision_is_heightfield(RID p_particles_collision)
{
	const ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, false);
	return tuple_get<0>(*particles_collision) == RSE::PARTICLES_COLLISION_TYPE_HEIGHTFIELD_COLLIDE;
}

Dependency* ParticlesStorage::particles_collision_get_dependency(RID p_particles_collision)
{
	ParticlesCollision* pc = particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(pc, nullptr);

	return &tuple_get<13>(*pc);
}

/* Particles collision instance */

RID ParticlesStorage::particles_collision_instance_create(RID p_collision)
{
	ParticlesCollisionInstance pci;
	pci.first.first = p_collision;
	return particles_collision_instance_owner.make_rid(pci);
}

void ParticlesStorage::particles_collision_instance_free(RID p_rid)
{
	particles_collision_instance_owner.free(p_rid);
}

void ParticlesStorage::particles_collision_instance_set_transform(
	RID p_collision_instance, const Transform3D& p_transform)
{
	ParticlesCollisionInstance* pci =
		particles_collision_instance_owner.get_or_null(p_collision_instance);
	ERR_FAIL_NULL(pci);
	pci->first.second = p_transform;
}

void ParticlesStorage::particles_collision_instance_set_active(
	RID p_collision_instance, bool p_active)
{
	ParticlesCollisionInstance* pci =
		particles_collision_instance_owner.get_or_null(p_collision_instance);
	ERR_FAIL_NULL(pci);
	pci->second = p_active;
}

void RendererRD::ParticlesStorage::_particles_update_buffers(
	RendererRD::ParticlesStorage::Particles* p_particles)
{
}

void RendererRD::ParticlesStorage::particles_set_view_axis(
	RID p_particles, const Vector3& p_axis, const Vector3& p_up_axis)
{
}

void RendererRD::ParticlesStorage::update_particles() {}


// ---------------------------------------------------------------------------
// RenderForwardMobile
// ---------------------------------------------------------------------------

#define PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION 1

using namespace RendererSceneRenderImplementation;

namespace RendererRD::ForwardIDStorage
{
void initialize()
{
	if (!allocators) {
		allocators = memnew_arr(ForwardIDAllocator, FORWARD_ID_MAX);
	}
}

void reset()
{
	if (allocators) {
		memdelete_arr(allocators);
		allocators = nullptr;
	}
}

ForwardID allocate_forward_id(ForwardIDType p_type)
{
	if (!allocators) {
		return -1;
	}
	int32_t index = -1;
	for (uint32_t i = 0; i < allocators[p_type].first.size(); i++) {
		if (allocators[p_type].first[i] == false) {
			index = i;
			break;
		}
	}
	if (index == -1) {
		index = allocators[p_type].first.size();
		allocators[p_type].first.push_back(true);
		allocators[p_type].second.first.push_back(0xFF);
		allocators[p_type].second.second.push_back(0);
	}
	else {
		allocators[p_type].first[index] = true;
	}
	return index;
}

void free_forward_id(ForwardIDType p_type, ForwardID p_id)
{
	if (!allocators) {
		return;
	}
	ERR_FAIL_INDEX(p_id, (ForwardID)allocators[p_type].first.size());
	allocators[p_type].first[p_id] = false;
}

void map_forward_id(ForwardIDType p_type, ForwardID p_id, uint32_t p_index, uint64_t p_last_pass)
{
	if (!allocators) {
		return;
	}
	allocators[p_type].second.first[p_id] = p_index;
	allocators[p_type].second.second[p_id] = p_last_pass;
}
} // namespace RendererRD::ForwardIDStorage

void RenderForwardMobile::RenderBufferDataForwardMobile::free_data()
{
	// this should already be done but JIC..
	if (render_buffers) {
		render_buffers->clear_context(RB_SCOPE_MOBILE);
	}
}

void RenderForwardMobile::RenderBufferDataForwardMobile::configure(
	RenderSceneBuffersRD* p_render_buffers)
{
	if (render_buffers) {
		// JIC
		free_data();
	}

	render_buffers = p_render_buffers;
	ERR_FAIL_NULL(render_buffers); // Huh? really?
}

RID RendererSceneRenderImplementation::RenderForwardMobile::RenderBufferDataForwardMobile::
	get_motion_vectors_fb()
{
	ERR_FAIL_NULL_V(render_buffers, RID());

	RID velocity = render_buffers->get_velocity_buffer(false);
	RID velocity_depth = render_buffers->get_velocity_depth_buffer();

	if (velocity.is_valid() && velocity_depth.is_valid()) {
		Vector<RID> textures;
		textures.push_back(velocity);
		textures.push_back(velocity_depth);

		Vector<RD::FramebufferPass> passes;
		RD::FramebufferPass pass;
		pass.color_attachments.push_back(0);
		pass.depth_attachment = 1;
		passes.push_back(pass);

		uint32_t view_count = render_buffers->get_view_count();

		return FramebufferCacheRD::get_cache_multipass(textures, passes, view_count);
	}

	return RID();
}

RID RenderForwardMobile::RenderBufferDataForwardMobile::get_color_fbs(
	FramebufferConfigType p_config_type, bool p_resolve_depth)
{
	ERR_FAIL_NULL_V(render_buffers, RID());

	// We use our framebuffer cache here instead of building these in
	// RenderBufferDataForwardMobile::configure This approach ensures we only build the framebuffers
	// we actually need for this viewport. In the (near) future this means that if we cycle through
	// a texture chain for our render target, we'll also support this.

	RSE::ViewportMSAA msaa_3d = render_buffers->get_msaa_3d();
	bool use_msaa = msaa_3d != RSE::VIEWPORT_MSAA_DISABLED;

	uint32_t view_count = render_buffers->get_view_count();

	RID vrs_texture;
#ifndef XR_DISABLED
	if (render_buffers->get_vrs_mode() == RSE::VIEWPORT_VRS_XR) {
		Ref<XRInterface> interface = XRServer::get_primary_interface();
		if (interface.is_valid() && RD::vrs_get_method() == RD::VRS_METHOD_FRAGMENT_DENSITY_MAP &&
			interface->get_vrs_texture_format() ==
				XRInterface::XR_VRS_TEXTURE_FORMAT_FRAGMENT_DENSITY_MAP) {
			vrs_texture = interface->get_vrs_texture();
		}
	}
#endif // XR_DISABLED
	if (vrs_texture.is_null() && render_buffers->has_texture(RB_SCOPE_VRS, RB_TEXTURE)) {
		vrs_texture = render_buffers->get_texture(RB_SCOPE_VRS, RB_TEXTURE);
	}

	Vector<RID> textures;
	int color_buffer_id = 0;
	int depth_buffer_id = 1;
	if (p_config_type == FB_CONFIG_RENDER_AND_POST_PASS && vrs_texture.is_valid() &&
		RendererRD::TextureStorage::render_target_is_subsampled_enabled(render_buffers->get_render_target())) {
		textures.push_back(use_msaa ? render_buffers->get_color_msaa_subsampled()
									: render_buffers->get_color_subsampled()); // 0 - color buffer.
		textures.push_back(use_msaa ? render_buffers->get_depth_msaa_subsampled()
									: render_buffers->get_depth_subsampled()); // 1 - depth buffer.
	}
	else {
		textures.push_back(use_msaa ? render_buffers->get_color_msaa()
									: render_buffers->get_internal_texture()); // 0 - color buffer.
		textures.push_back(use_msaa ? render_buffers->get_depth_msaa()
									: render_buffers->get_depth_texture()); // 1 - depth buffer.
	}
	if (vrs_texture.is_valid()) {
		textures.push_back(vrs_texture); // 2 - vrs texture.
	}
	if (use_msaa) {
		color_buffer_id = textures.size();
		textures.push_back(render_buffers->get_internal_texture()); // Color buffer for resolve.
	}
	if (use_msaa && p_resolve_depth) {
		depth_buffer_id = textures.size();
		textures.push_back(render_buffers->get_depth_texture()); // Depth buffer for resolve.
	}

	// Now define our subpasses.
	Vector<RD::FramebufferPass> passes;

	switch (p_config_type) {
	case FB_CONFIG_RENDER_PASS: {
		RD::FramebufferPass pass;
		pass.color_attachments.push_back(0);
		pass.depth_attachment = 1;

		if (use_msaa) {
			// Add color resolve.
			pass.resolve_attachments.push_back(color_buffer_id);

			if (p_resolve_depth) {
				// Add depth resolve.
				pass.depth_resolve_attachment = depth_buffer_id;
			}
		}
		passes.push_back(pass);

		return FramebufferCacheRD::get_cache_multipass(textures, passes, view_count);
	} break;

	case FB_CONFIG_RENDER_AND_POST_PASS: {
		Size2i target_size = render_buffers->get_target_size();
		Size2i internal_size = render_buffers->get_internal_size();

		// Can't do our blit pass if resolutions don't match, this should already have been checked.
		ERR_FAIL_COND_V(target_size != internal_size, RID());

		RD::FramebufferPass pass;
		pass.color_attachments.push_back(0);
		pass.depth_attachment = 1;

		if (use_msaa) {
			// Add color resolve.
			pass.resolve_attachments.push_back(color_buffer_id);

			if (p_resolve_depth) {
				// Add depth resolve.
				pass.depth_resolve_attachment = depth_buffer_id;
			}
		}

		passes.push_back(pass);

		// Add blit to 2D pass.
		RID render_target = render_buffers->get_render_target();
		ERR_FAIL_COND_V(render_target.is_null(), RID());
		RID target_buffer;
		if (view_count > 1 ||
			RendererRD::TextureStorage::render_target_get_msaa(render_target) == RSE::VIEWPORT_MSAA_DISABLED) {
			target_buffer = RendererRD::TextureStorage::render_target_get_rd_texture(render_target);
		}
		else {
			target_buffer = RendererRD::TextureStorage::render_target_get_rd_texture_msaa(render_target);
			RendererRD::TextureStorage::render_target_set_msaa_needs_resolve(
				render_target, true); // Make sure this gets resolved.
		}
		ERR_FAIL_COND_V(target_buffer.is_null(), RID());

		int target_buffer_id = textures.size();
		textures.push_back(target_buffer); // Target buffer.

		RD::FramebufferPass blit_pass;
		blit_pass.input_attachments.push_back(
			color_buffer_id); // Read from our (resolved) color buffer.
		blit_pass.color_attachments.push_back(target_buffer_id); // Write into our target buffer.
		// This doesn't need VRS or depth.
		passes.push_back(blit_pass);

		return FramebufferCacheRD::get_cache_multipass(textures, passes, view_count);
	} break;
	default:
		break;
	};

	return RID();
}

void RenderForwardMobile::SceneState::grow_instance_buffer(
	RenderListType p_render_list, uint32_t p_req_element_count, bool p_append)
{
	if (p_req_element_count > 0) {
		if (instance_buffer[p_render_list].get_size(0u) <
			p_req_element_count * sizeof(SceneState::InstanceData)) {
			instance_buffer[p_render_list].uninit();
			uint32_t new_size = Math::nearest_power_of_2_templated(
				MAX(uint64_t(INSTANCE_DATA_BUFFER_MIN_SIZE), p_req_element_count));
			instance_buffer[p_render_list].set_storage_size(
				0u, new_size * sizeof(SceneState::InstanceData));
			curr_gpu_ptr[p_render_list] = nullptr;
		}

		const bool must_remap = instance_buffer[p_render_list].prepare_for_map(p_append);
		if (must_remap) {
			curr_gpu_ptr[p_render_list] = nullptr;
		}
	}
}

void RenderForwardMobile::GeometryInstanceForwardMobile::set_use_lightmap(
	RID p_lightmap_instance, const Rect2& p_lightmap_uv_scale, int p_lightmap_slice_index)
{
	lightmap_instance = p_lightmap_instance;
	lightmap_uv_scale = p_lightmap_uv_scale;
	lightmap_slice_index = p_lightmap_slice_index;

	_mark_dirty();
}

void RenderForwardMobile::GeometryInstanceForwardMobile::set_lightmap_capture(const Color* p_sh9)
{
	if (p_sh9) {
		if (lightmap_sh == nullptr) {
			lightmap_sh =
				RenderForwardMobile::data->geometry_instance_lightmap_sh.alloc();
		}

		memcpy(lightmap_sh->data(), p_sh9, sizeof(Color) * 9);
	}
	else {
		if (lightmap_sh != nullptr) {
			RenderForwardMobile::data->geometry_instance_lightmap_sh.free(lightmap_sh);
			lightmap_sh = nullptr;
		}
	}
	_mark_dirty();
}

void RenderForwardMobile::GeometryInstanceForwardMobile::clear_light_instances()
{
	omni_light_count = 0;
	spot_light_count = 0;
	area_light_count = 0;
}

void RenderForwardMobile::GeometryInstanceForwardMobile::pair_light_instance(
	const RID p_light_instance, RSE::LightType light_type, uint32_t placement_idx)
{
	if (placement_idx < (uint32_t)MAX_RDL_CULL) {
		RendererRD::ForwardID light_id =
			RendererRD::LightStorage::light_instance_get_forward_id(
				p_light_instance);
		switch (light_type) {
		case RSE::LIGHT_OMNI: {
			omni_lights[placement_idx] = light_id;
			if (placement_idx >= omni_light_count) {
				omni_light_count = placement_idx + 1;
			}
		} break;
		case RSE::LIGHT_SPOT: {
			spot_lights[placement_idx] = light_id;
			if (placement_idx >= spot_light_count) {
				spot_light_count = placement_idx + 1;
			}
		} break;
		case RSE::LIGHT_AREA: {
			area_lights[placement_idx] = light_id;
			if (placement_idx >= area_light_count) {
				area_light_count = placement_idx + 1;
			}
		} break;
		default:
			break;
		}
	}
}

void RenderForwardMobile::GeometryInstanceForwardMobile::pair_reflection_probe_instances(
	const RID* p_reflection_probe_instances, uint32_t p_reflection_probe_instance_count)
{
	reflection_probe_count = p_reflection_probe_instance_count < (uint32_t)MAX_RDL_CULL
								 ? p_reflection_probe_instance_count
								 : (uint32_t)MAX_RDL_CULL;
	for (uint32_t i = 0; i < reflection_probe_count; i++) {
		reflection_probes[i] =
			RendererRD::LightStorage::reflection_probe_instance_get_forward_id(
				p_reflection_probe_instances[i]);
	}
}

void RenderForwardMobile::GeometryInstanceForwardMobile::pair_decal_instances(
	const RID* p_decal_instances, uint32_t p_decal_instance_count)
{
	decals_count = p_decal_instance_count < (uint32_t)MAX_RDL_CULL ? p_decal_instance_count
																   : (uint32_t)MAX_RDL_CULL;
	for (uint32_t i = 0; i < decals_count; i++) {
		decals[i] = RendererRD::TextureStorage::decal_instance_get_forward_id(
			p_decal_instances[i]);
	}
}

void RenderForwardMobile::GeometryInstanceForwardMobile::set_softshadow_projector_pairing(
	bool p_softshadow, bool p_projector)
{
	use_projector = p_projector;
	use_soft_shadow = p_softshadow;
}

void RenderForwardMobile::GeometryInstanceForwardMobile::_mark_dirty()
{
	if (dirty_list_element.in_list()) {
		return;
	}

	// clear surface caches
	GeometryInstanceSurfaceDataCache* surf = surface_caches;

	while (surf) {
		GeometryInstanceSurfaceDataCache* next = surf->next;
		RenderForwardMobile::data->geometry_instance_surface_alloc.free(surf);
		surf = next;
	}

	surface_caches = nullptr;

	RenderForwardMobile::data->geometry_instance_dirty_list.add(&dirty_list_element);
}

void RenderForwardMobile::fill_push_constant_instance_indices(
	SceneState::InstanceData* p_instance_data, const GeometryInstanceForwardMobile* p_instance)
{
	RendererRD::ForwardIDStorage::ForwardIDAllocator* allocators =
		RendererRD::ForwardIDStorage::allocators;
	ERR_FAIL_NULL(allocators);

	uint64_t current_frame = RendererCompositor::get_frame_number();

	p_instance_data->omni_lights[0] = 0xFFFFFFFF;
	p_instance_data->omni_lights[1] = 0xFFFFFFFF;

	uint32_t idx = 0;
	for (uint32_t i = 0; i < p_instance->omni_light_count; i++) {
		uint32_t ofs = idx < 4 ? 0 : 1;
		uint32_t shift = (idx & 0x3) << 3;
		uint32_t mask = ~(0xFF << shift);

		if (allocators[RendererRD::FORWARD_ID_TYPE_OMNI_LIGHT].second.second[p_instance->omni_lights[i]] == current_frame) {
			p_instance_data->omni_lights[ofs] &= mask;
			p_instance_data->omni_lights[ofs] |=
				uint32_t(allocators[RendererRD::FORWARD_ID_TYPE_OMNI_LIGHT].second.first[p_instance->omni_lights[i]])
				<< shift;
			idx++;
		}
	}

	p_instance_data->spot_lights[0] = 0xFFFFFFFF;
	p_instance_data->spot_lights[1] = 0xFFFFFFFF;

	idx = 0;
	for (uint32_t i = 0; i < p_instance->spot_light_count; i++) {
		uint32_t ofs = idx < 4 ? 0 : 1;
		uint32_t shift = (idx & 0x3) << 3;
		uint32_t mask = ~(0xFF << shift);
		if (allocators[RendererRD::FORWARD_ID_TYPE_SPOT_LIGHT].second.second[p_instance->spot_lights[i]] == current_frame) {
			p_instance_data->spot_lights[ofs] &= mask;
			p_instance_data->spot_lights[ofs] |=
				uint32_t(allocators[RendererRD::FORWARD_ID_TYPE_SPOT_LIGHT].second.first[p_instance->spot_lights[i]])
				<< shift;
			idx++;
		}
	}

	p_instance_data->area_lights[0] = 0xFFFFFFFF;
	p_instance_data->area_lights[1] = 0xFFFFFFFF;

	idx = 0;
	for (uint32_t i = 0; i < p_instance->area_light_count; i++) {
		uint32_t ofs = idx < 4 ? 0 : 1;
		uint32_t shift = (idx & 0x3) << 3;
		uint32_t mask = ~(0xFF << shift);
		if (allocators[RendererRD::FORWARD_ID_TYPE_AREA_LIGHT].second.second[p_instance->area_lights[i]] == current_frame) {
			p_instance_data->area_lights[ofs] &= mask;
			p_instance_data->area_lights[ofs] |=
				uint32_t(allocators[RendererRD::FORWARD_ID_TYPE_AREA_LIGHT].second.first[p_instance->area_lights[i]])
				<< shift;
			idx++;
		}
	}

	p_instance_data->decals[0] = 0xFFFFFFFF;
	p_instance_data->decals[1] = 0xFFFFFFFF;

	idx = 0;
	for (uint32_t i = 0; i < p_instance->decals_count; i++) {
		uint32_t ofs = idx < 4 ? 0 : 1;
		uint32_t shift = (idx & 0x3) << 3;
		uint32_t mask = ~(0xFF << shift);
		if (allocators[RendererRD::FORWARD_ID_TYPE_DECAL].second.second[p_instance->decals[i]] ==
			current_frame) {
			p_instance_data->decals[ofs] &= mask;
			p_instance_data->decals[ofs] |=
				uint32_t(allocators[RendererRD::FORWARD_ID_TYPE_DECAL].second.first[p_instance->decals[i]])
				<< shift;
			idx++;
		}
	}

	p_instance_data->reflection_probes[0] = 0xFFFFFFFF;
	p_instance_data->reflection_probes[1] = 0xFFFFFFFF;

	using ForwardIDByMap = Pair<uint8_t, RendererRD::ForwardID>;
	ForwardIDByMap sorted_reflection_probes[MAX_RDL_CULL];
	for (uint32_t i = 0; i < p_instance->reflection_probe_count; i++) {
		sorted_reflection_probes[i].second = p_instance->reflection_probes[i];
		sorted_reflection_probes[i].first = allocators[RendererRD::FORWARD_ID_TYPE_REFLECTION_PROBE].second.first[p_instance->reflection_probes[i]];
	}

	auto map_desc = [](const ForwardIDByMap& a, const ForwardIDByMap& b) { return a.first > b.first; };
	SortArray<ForwardIDByMap, decltype(map_desc)> sort_array{ map_desc };
	sort_array.sort(sorted_reflection_probes, p_instance->reflection_probe_count);

	idx = 0;
	for (uint32_t i = 0; i < p_instance->reflection_probe_count; i++) {
		uint32_t ofs = idx < 4 ? 0 : 1;
		uint32_t shift = (idx & 0x3) << 3;
		uint32_t mask = ~(0xFF << shift);
		if (allocators[RendererRD::FORWARD_ID_TYPE_REFLECTION_PROBE].second.second[sorted_reflection_probes[i].second] == current_frame) {
			p_instance_data->reflection_probes[ofs] &= mask;
			p_instance_data->reflection_probes[ofs] |=
				uint32_t(allocators[RendererRD::FORWARD_ID_TYPE_REFLECTION_PROBE].second.first[sorted_reflection_probes[i].second])
				<< shift;
			idx++;
		}
	}
}

RID RenderForwardMobile::reflection_probe_create_framebuffer(RID p_color, RID p_depth)
{
	// Our attachments
	Vector<RID> attachments;
	attachments.push_back(p_color); // 0
	attachments.push_back(p_depth); // 1

	return RD::framebuffer_create(attachments);
}

void RenderForwardMobile::setup_render_buffer_data(Ref<RenderSceneBuffersRD> p_render_buffers)
{
	Ref<RenderBufferDataForwardMobile> rb_data;
	rb_data.instantiate();

	p_render_buffers->set_custom_data(RB_SCOPE_MOBILE, rb_data);
}

uint32_t RenderForwardMobile::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	return SceneShaderForwardMobile::get_pipeline_compilations(p_source);
}

String RenderForwardMobile::get_name() { return "forward_mobile"; }

bool RenderForwardMobile::free(RID p_rid)
{
	if (RendererSceneRenderRD::free(p_rid)) {
		return true;
	}
	return false;
}

void RenderForwardMobile::update()
{
	RendererSceneRenderRD::update();
	_update_global_pipeline_data_requirements_from_project();
	_update_global_pipeline_data_requirements_from_light_storage();
}

RDC::DataFormat RenderForwardMobile::_render_buffers_get_preferred_color_format()
{
	// Using 32bit buffers enables AFBC on mobile devices which should have a definite performance
	// improvement (MALI G710 and newer support this on 64bit RTs)
	return RDC::DATA_FORMAT_A2B10G10R10_UNORM_PACK32;
}

bool RenderForwardMobile::_render_buffers_can_be_storage()
{
	// Doesn't support storage
	return false;
}

RID RenderForwardMobile::_setup_render_pass_uniform_set(RenderListType p_render_list,
	const RenderDataRD* p_render_data, bool p_is_multiview, RID p_radiance_texture,
	const RendererRD::Samplers& p_samplers, bool p_use_directional_shadow_atlas,
	uint32_t p_pass_offset)
{
	bool is_multiview = p_is_multiview;

	Ref<RenderBufferDataForwardMobile> rb_data;
	Ref<RenderSceneBuffersRD> rb;
	if (p_render_data && p_render_data->render_buffers.is_valid()) {
		rb = p_render_data->render_buffers;
		if (rb->has_custom_data(RB_SCOPE_MOBILE)) {
			// Our forward mobile custom data buffer will only be available when we're rendering our
			// normal view. This will not be available when rendering reflection probes.
			rb_data = rb->get_custom_data(RB_SCOPE_MOBILE);
		}
	}

	// default render buffer and scene state uniform set
	// loaded into set 1

	thread_local LocalVector<RD::Uniform> uniforms;
	uniforms.clear();

	{
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC;
		// Negative on purpose. We've created multiple uniform_buffers by calling
		// prepare_for_upload() many times in a row, now we must reference those. We use 0u -
		// p_pass_offset instead of -p_pass_offset to make MSVC warnings shut up. See the "Tricks"
		// section of MultiUmaBuffer documentation.
		u.append_id(data->scene_state.uniform_buffers._get(uint32_t(0u - p_pass_offset)));
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 1;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC;
		if (data->scene_state.instance_buffer[p_render_list].get_size(0u) == 0u) {
			// Any buffer will do since it's not used, so just create one.
			// We can't use scene_shader.default_vec4_xform_buffer because it's not dynamic.
			data->scene_state.instance_buffer[p_render_list].set_storage_size(
				0u, INSTANCE_DATA_BUFFER_MIN_SIZE * sizeof(SceneState::InstanceData));
			data->scene_state.instance_buffer[p_render_list].prepare_for_upload();
		}
		RID instance_buffer = data->scene_state.instance_buffer[p_render_list]._get(0u);
		u.append_id(instance_buffer);
		uniforms.push_back(u);
	}

	{
		RID radiance_texture;
		if (p_radiance_texture.is_valid()) {
			radiance_texture = p_radiance_texture;
		}
		else {
			radiance_texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererSceneRenderRD::is_using_radiance_octmap_array()
					? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
					: RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		}
		RD::Uniform u;
		u.binding = 2;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.append_id(radiance_texture);
		uniforms.push_back(u);
	}

	{
		RID ref_texture =
			(p_render_data && p_render_data->reflection_atlas.is_valid())
				? RendererRD::LightStorage::reflection_atlas_get_texture(p_render_data->reflection_atlas)
				: RID();
		RD::Uniform u;
		u.binding = 3;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		if (ref_texture.is_valid()) {
			u.append_id(ref_texture);
		}
		else {
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK));
		}
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 4;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture;
		if (p_render_data && p_render_data->shadow_atlas.is_valid()) {
			texture = RendererRD::LightStorage::shadow_atlas_get_texture(p_render_data->shadow_atlas);
		}
		if (!texture.is_valid()) {
			texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		}
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 5;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		if (p_use_directional_shadow_atlas &&
			RendererRD::LightStorage::directional_shadow_get_texture().is_valid()) {
			u.append_id(RendererRD::LightStorage::directional_shadow_get_texture());
		}
		else {
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH));
		}
		uniforms.push_back(u);
	}

	/* we have limited ability to keep textures like this so we're moving this to a set we change
	 * before drawing geometry and just pushing the needed texture in */
	{
		Vector<RID> textures;
		textures.resize(data->scene_state.max_lightmaps * 2);

		RID default_tex = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
		for (uint32_t i = 0; i < data->scene_state.max_lightmaps * 2; i++) {
			uint32_t current_lightmap_index =
				i < data->scene_state.max_lightmaps ? i : i - data->scene_state.max_lightmaps;

			if (p_render_data && current_lightmap_index < p_render_data->lightmaps->size()) {
				RID base = RendererRD::LightStorage::lightmap_instance_get_lightmap(
					(*p_render_data->lightmaps)[current_lightmap_index]);
				RID texture;

				if (i < data->scene_state.max_lightmaps) {
					// Lightmap
					texture = RendererRD::LightStorage::lightmap_get_texture(base);
				}
				else {
					// Shadowmask
					texture = RendererRD::LightStorage::shadowmask_get_texture(base);
				}

				if (texture.is_valid()) {
					RID rd_texture = RendererRD::TextureStorage::texture_get_rd_texture(texture);
					textures.write[i] = rd_texture;
					continue;
				}
			}

			textures.write[i] = default_tex;
		}
		RD::Uniform u(RDC::UNIFORM_TYPE_TEXTURE, 6, textures);
		uniforms.push_back(u);
	}

	/*
	{
		RD::Uniform u;
		u.binding = 7;
		u.uniform_type = RD::UNIFORM_TYPE_TEXTURE;
		u.ids.resize(MAX_VOXEL_GI_INSTANCESS);
		RID default_tex =
	texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		for (int i = 0; i < MAX_VOXEL_GI_INSTANCESS; i++) {
			if (i < (int)p_voxel_gi_instances.size()) {
				RID tex = gi.voxel_gi_instance_get_texture(p_voxel_gi_instances[i]);
				if (!tex.is_valid()) {
					tex = default_tex;
				}
				u.ids.write[i] = tex;
			}
			else {
				u.ids.write[i] = default_tex;
			}
		}

		uniforms.push_back(u);
	}
	*/

	{
		RD::Uniform u;
		u.binding = 9;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture;
		if (rb.is_valid() && rb->has_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH)) {
			texture = rb->get_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH);
		}
		else if (is_multiview) {
			texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_DEPTH);
		}
		else {
			texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		}
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 10;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture = rb_data.is_valid() ? rb->get_back_buffer_texture() : RID();
		if (texture.is_null()) {
			if (is_multiview) {
				texture = RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_DEPTH);
			}
			else {
				texture = RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
			}
		}
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 11;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		RID sampler;
		switch (RendererSceneRenderRD::decals_get_filter()) {
		case RSE::DECAL_FILTER_NEAREST: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_NEAREST_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_NEAREST_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		}

		u.append_id(sampler);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 12;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		RID sampler;
		switch (RendererSceneRenderRD::light_projectors_get_filter()) {
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		}

		u.append_id(sampler);
		uniforms.push_back(u);
	}

	p_samplers.append_uniforms(uniforms, 13);

	return UniformSetCacheRD::get_cache_vec(
		SceneShaderForwardMobile::get_default_shader_rd(is_multiview), RENDER_PASS_UNIFORM_SET, uniforms);
}

void RenderForwardMobile::_setup_lightmaps(const RenderDataRD* p_render_data,
	const PagedArray<RID>& p_lightmaps, const Transform3D& p_cam_transform)
{
	// This probably needs to change...
	data->scene_state.lightmaps_used = 0;
	for (int i = 0; i < (int)p_lightmaps.size(); i++) {
		if (i >= (int)data->scene_state.max_lightmaps) {
			break;
		}

		RID lightmap = RendererRD::LightStorage::lightmap_instance_get_lightmap(p_lightmaps[i]);

		// Transform (for directional lightmaps).
		Basis to_lm =
			RendererRD::LightStorage::lightmap_instance_get_transform(p_lightmaps[i]).basis.inverse() *
			p_cam_transform.basis;
		to_lm = to_lm.inverse().transposed(); // will transform normals
		RendererRD::MaterialStorage::store_transform_3x3(
			to_lm, data->scene_state.lightmaps[i].normal_xform);

		// Light texture size.
		Vector2i lightmap_size = RendererRD::LightStorage::lightmap_get_light_texture_size(lightmap);
		data->scene_state.lightmaps[i].texture_size[0] = lightmap_size[0];
		data->scene_state.lightmaps[i].texture_size[1] = lightmap_size[1];

		// Exposure.
		data->scene_state.lightmaps[i].exposure_normalization = 1.0;
		data->scene_state.lightmaps[i].flags = RendererRD::LightStorage::lightmap_get_shadowmask_mode(lightmap);
		if (p_render_data->camera_attributes.is_valid()) {
			float baked_exposure =
				RendererRD::LightStorage::lightmap_get_baked_exposure_normalization(lightmap);
			float enf = RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
				p_render_data->camera_attributes);
			data->scene_state.lightmaps[i].exposure_normalization = enf / baked_exposure;
		}

		data->scene_state.lightmap_ids[i] = p_lightmaps[i];
		data->scene_state.lightmap_has_sh[i] = RendererRD::LightStorage::lightmap_uses_spherical_harmonics(lightmap);

		data->scene_state.lightmaps_used++;
	}
	if (data->scene_state.lightmaps_used > 0 && data->scene_state.lightmap_buffer.is_valid()) {
		RD::buffer_update(data->scene_state.lightmap_buffer, 0,
			sizeof(LightmapData) * data->scene_state.lightmaps_used, data->scene_state.lightmaps);
	}
}

void RenderForwardMobile::_pre_opaque_render(RenderDataRD* p_render_data)
{
	p_render_data->shadows.clear();
	p_render_data->directional_shadows.clear();

	float lod_distance_multiplier = p_render_data->scene_data->cam_projection.get_lod_multiplier();
	{
		for (int i = 0; i < p_render_data->render_shadow_count; i++) {
			RID li = p_render_data->render_shadows[i].first.first;
			RID base = RendererRD::LightStorage::light_instance_get_base_light(li);

			if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_DIRECTIONAL) {
				p_render_data->directional_shadows.push_back(i);
			}
			else if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_OMNI &&
					   RendererRD::LightStorage::light_omni_get_shadow_mode(base) ==
						   RSE::LIGHT_OMNI_SHADOW_CUBE) {
				p_render_data->cube_shadows.push_back(i);
			}
			else {
				p_render_data->shadows.push_back(i);
			}
		}

		// cube shadows are rendered in their own way
		for (const int& index : p_render_data->cube_shadows) {
			_render_shadow_pass(p_render_data->render_shadows[index].first.first,
				p_render_data->shadow_atlas, p_render_data->render_shadows[index].first.second,
				p_render_data->render_shadows[index].second, lod_distance_multiplier,
				p_render_data->scene_data->screen_mesh_lod_threshold, true, true, true,
				p_render_data->render_info, p_render_data->scene_data->cam_transform);
		}

		if (p_render_data->directional_shadows.size()) {
			RendererRD::LightStorage::update_directional_shadow_atlas();
		}
	}

	bool render_shadows =
		p_render_data->directional_shadows.size() || p_render_data->shadows.size();

	// prepare shadow rendering
	if (render_shadows) {
		RENDER_TIMESTAMP("Render Shadows");

		_render_shadow_begin();

		// render directional shadows
		for (uint32_t i = 0; i < p_render_data->directional_shadows.size(); i++) {
			_render_shadow_pass(
				p_render_data->render_shadows[p_render_data->directional_shadows[i]].first.first,
				p_render_data->shadow_atlas,
				p_render_data->render_shadows[p_render_data->directional_shadows[i]].first.second,
				p_render_data->render_shadows[p_render_data->directional_shadows[i]].second,
				lod_distance_multiplier, p_render_data->scene_data->screen_mesh_lod_threshold,
				i == 0, i == p_render_data->directional_shadows.size() - 1, true,
				p_render_data->render_info, p_render_data->scene_data->cam_transform);
		}
		// render positional shadows
		for (uint32_t i = 0; i < p_render_data->shadows.size(); i++) {
			_render_shadow_pass(p_render_data->render_shadows[p_render_data->shadows[i]].first.first,
				p_render_data->shadow_atlas,
				p_render_data->render_shadows[p_render_data->shadows[i]].first.second,
				p_render_data->render_shadows[p_render_data->shadows[i]].second,
				lod_distance_multiplier, p_render_data->scene_data->screen_mesh_lod_threshold,
				i == 0, i == p_render_data->shadows.size() - 1, true, p_render_data->render_info,
				p_render_data->scene_data->cam_transform);
		}

		_render_shadow_process();

		_render_shadow_end();
	}
}

void RenderForwardMobile::_render_shadow_pass(RID p_light, RID p_shadow_atlas, int p_pass,
	const PagedArray<RenderGeometryInstance*>& p_instances, float p_lod_distance_multiplier,
	float p_screen_mesh_lod_threshold, bool p_open_pass, bool p_close_pass, bool p_clear_region,
	RenderingServerTypes::RenderInfo* p_render_info, const Transform3D& p_main_cam_transform)
{
	ERR_FAIL_COND(!RendererRD::LightStorage::owns_light_instance(p_light));

	RID base = RendererRD::LightStorage::light_instance_get_base_light(p_light);

	Rect2i atlas_rect;
	uint32_t atlas_size = 1;
	RID atlas_fb;

	bool using_dual_paraboloid = false;
	bool using_dual_paraboloid_flip = false;
	Vector2i dual_paraboloid_offset;
	RID render_fb;
	RID render_texture;
	float zfar;

	bool use_pancake = false;
	bool render_cubemap = false;
	bool finalize_cubemap = false;

	bool flip_y = false;

	Projection light_projection;
	Transform3D light_transform;

	if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_DIRECTIONAL) {
		// set pssm stuff
		uint64_t last_scene_shadow_pass = RendererRD::LightStorage::light_instance_get_shadow_pass(p_light);
		if (last_scene_shadow_pass != RendererSceneRenderRD::get_scene_pass()) {
			RendererRD::LightStorage::light_instance_set_directional_rect(
				p_light, RendererRD::LightStorage::get_directional_shadow_rect());
			RendererRD::LightStorage::directional_shadow_increase_current_light();
			RendererRD::LightStorage::light_instance_set_shadow_pass(
				p_light, RendererSceneRenderRD::get_scene_pass());
		}

		use_pancake =
			RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE) > 0;
		light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, p_pass);
		light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, p_pass);

		atlas_rect = RendererRD::LightStorage::light_instance_get_directional_rect(p_light);

		if (RendererRD::LightStorage::light_directional_get_shadow_mode(base) ==
			RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS) {
			atlas_rect.size.width /= 2;
			atlas_rect.size.height /= 2;

			if (p_pass == 1) {
				atlas_rect.position.x += atlas_rect.size.width;
			}
			else if (p_pass == 2) {
				atlas_rect.position.y += atlas_rect.size.height;
			}
			else if (p_pass == 3) {
				atlas_rect.position += atlas_rect.size;
			}
		}
		else if (RendererRD::LightStorage::light_directional_get_shadow_mode(base) ==
				   RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS) {
			atlas_rect.size.height /= 2;

			if (p_pass == 0) {
			}
			else {
				atlas_rect.position.y += atlas_rect.size.height;
			}
		}

		float directional_shadow_size = RendererRD::LightStorage::directional_shadow_get_size();
		Rect2 atlas_rect_norm = atlas_rect;
		atlas_rect_norm.position /= directional_shadow_size;
		atlas_rect_norm.size /= directional_shadow_size;
		RendererRD::LightStorage::light_instance_set_directional_shadow_atlas_rect(
			p_light, p_pass, atlas_rect_norm);

		zfar = RendererLightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE);

		render_fb = RendererRD::LightStorage::direction_shadow_get_fb();
		render_texture = RID();
		flip_y = true;

	}
	else {
		// set from shadow atlas

		ERR_FAIL_COND(!RendererRD::LightStorage::owns_shadow_atlas(p_shadow_atlas));
		ERR_FAIL_COND(!RendererRD::LightStorage::shadow_atlas_owns_light_instance(p_shadow_atlas, p_light));

		RendererLightStorage::shadow_atlas_update(p_shadow_atlas);

		uint32_t key = RendererRD::LightStorage::shadow_atlas_get_light_instance_key(p_shadow_atlas, p_light);

		uint32_t quadrant = (key >> RendererRD::LightStorage::QUADRANT_SHIFT) & 0x3;
		uint32_t shadow = key & RendererRD::LightStorage::SHADOW_INDEX_MASK;
		uint32_t subdivision =
			RendererRD::LightStorage::shadow_atlas_get_quadrant_subdivision(p_shadow_atlas, quadrant);

		ERR_FAIL_INDEX((int)shadow,
			RendererRD::LightStorage::shadow_atlas_get_quadrant_shadow_size(p_shadow_atlas, quadrant));

		uint32_t shadow_atlas_size = RendererRD::LightStorage::shadow_atlas_get_size(p_shadow_atlas);
		uint32_t quadrant_size = shadow_atlas_size >> 1;

		atlas_rect.position.x = (quadrant & 1) * quadrant_size;
		atlas_rect.position.y = (quadrant >> 1) * quadrant_size;

		uint32_t shadow_size = (quadrant_size / subdivision);
		atlas_rect.position.x += (shadow % subdivision) * shadow_size;
		atlas_rect.position.y += (shadow / subdivision) * shadow_size;

		atlas_rect.size.width = shadow_size;
		atlas_rect.size.height = shadow_size;

		zfar = RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE);

		if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_OMNI) {
			bool wrap = (shadow + 1) % subdivision == 0;
			dual_paraboloid_offset = wrap ? Vector2i(1 - subdivision, 1) : Vector2i(1, 0);

			if (RendererRD::LightStorage::light_omni_get_shadow_mode(base) == RSE::LIGHT_OMNI_SHADOW_CUBE) {
				render_texture = RendererRD::LightStorage::get_cubemap(shadow_size / 2);
				render_fb = RendererRD::LightStorage::get_cubemap_fb(shadow_size / 2, p_pass);

				light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, p_pass);
				light_transform =
					RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, p_pass);
				render_cubemap = true;
				finalize_cubemap = p_pass == 5;
				atlas_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);

				atlas_size = shadow_atlas_size;

				if (p_pass == 0) {
					_render_shadow_begin();
				}

			}
			else {
				atlas_rect.position.x += 1;
				atlas_rect.position.y += 1;
				atlas_rect.size.x -= 2;
				atlas_rect.size.y -= 2;

				atlas_rect.position += p_pass * atlas_rect.size * dual_paraboloid_offset;

				light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, 0);
				light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, 0);

				using_dual_paraboloid = true;
				using_dual_paraboloid_flip = p_pass == 1;
				render_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);
				flip_y = true;
			}

		}
		else if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_SPOT) {
			light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, 0);
			light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, 0);

			render_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);

			flip_y = true;
		}
		else if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_AREA) {
			Vector2 area_size = RendererRD::LightStorage::light_area_get_size(base);
			zfar = RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE) +
				   area_size.length() / 2.0;

			light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, 0);
			light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, 0);

			render_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);
			flip_y = true;
			using_dual_paraboloid = true;
		}
	}

	if (render_cubemap) {
		// rendering to cubemap
		_render_shadow_append(render_fb, p_instances, light_projection, light_transform, zfar, 0, 0,
			false, false, use_pancake, p_lod_distance_multiplier, p_screen_mesh_lod_threshold,
			Rect2(), false, true, true, true, p_render_info, p_main_cam_transform);
		if (finalize_cubemap) {
			_render_shadow_process();
			_render_shadow_end();

			// reblit
			Rect2 atlas_rect_norm = atlas_rect;
			atlas_rect_norm.position /= float(atlas_size);
			atlas_rect_norm.size /= float(atlas_size);
			RendererRD::CopyEffects::copy_cubemap_to_dp(render_texture, atlas_fb,
				atlas_rect_norm, atlas_rect.size, light_projection.get_z_near(), zfar, false);
			atlas_rect_norm.position += Vector2(dual_paraboloid_offset) * atlas_rect_norm.size;
			RendererRD::CopyEffects::copy_cubemap_to_dp(render_texture, atlas_fb,
				atlas_rect_norm, atlas_rect.size, light_projection.get_z_near(), zfar, true);

			// restore transform so it can be properly used
			RendererRD::LightStorage::light_instance_set_shadow_transform(p_light, Projection(),
				RendererRD::LightStorage::light_instance_get_base_transform(p_light), zfar, 0, 0, 0);
		}

	}
	else {
		// render shadow
		_render_shadow_append(render_fb, p_instances, light_projection, light_transform, zfar, 0, 0,
			using_dual_paraboloid, using_dual_paraboloid_flip, use_pancake,
			p_lod_distance_multiplier, p_screen_mesh_lod_threshold, atlas_rect, flip_y,
			p_clear_region, p_open_pass, p_close_pass, p_render_info, p_main_cam_transform);
	}
}

void RenderForwardMobile::_render_shadow_begin()
{
	data->scene_state.shadow_passes.clear();
	RD::draw_command_begin_label("Shadow Setup");
	_update_render_base_uniform_set();

	data->render_list[RENDER_LIST_SECONDARY].clear();
}

void RenderForwardMobile::_render_shadow_append(RID p_framebuffer,
	const PagedArray<RenderGeometryInstance*>& p_instances, const Projection& p_projection,
	const Transform3D& p_transform, float p_zfar, float p_bias, float p_normal_bias, bool p_use_dp,
	bool p_use_dp_flip, bool p_use_pancake, float p_lod_distance_multiplier,
	float p_screen_mesh_lod_threshold, const Rect2i& p_rect, bool p_flip_y, bool p_clear_region,
	bool p_begin, bool p_end, RenderingServerTypes::RenderInfo* p_render_info,
	const Transform3D& p_main_cam_transform)
{
	SceneState::ShadowPass shadow_pass;

	if (p_render_info) {
		(*p_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
						   [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME] = p_instances.size();
		(*p_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
						   [RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME] = p_instances.size();
	}

	RenderSceneDataRD scene_data;
	scene_data.flip_y = !p_flip_y; // Q: Why is this inverted? Do we assume flip in shadow logic?
	scene_data.cam_projection = p_projection;
	scene_data.cam_transform = p_transform;
	scene_data.view_projection[0] = p_projection;
	scene_data.z_near = 0.0;
	scene_data.z_far = p_zfar;
	scene_data.lod_distance_multiplier = p_lod_distance_multiplier;
	scene_data.dual_paraboloid_side = p_use_dp_flip ? -1 : 1;
	scene_data.opaque_prepass_threshold = 0.1;
	scene_data.time = RendererSceneRenderRD::data->time;
	scene_data.time_step = RendererSceneRenderRD::data->time_step;
	scene_data.main_cam_transform = p_main_cam_transform;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.instances = &p_instances;
	render_data.render_info = p_render_info;

	Size2i screen_size = RD::framebuffer_get_size(p_framebuffer);
	Size2i viewport_size = p_rect.size;
	if (viewport_size == Size2()) {
		viewport_size = screen_size;
	}
	_setup_environment(
		&render_data, true, screen_size, viewport_size, Color(), false, p_use_pancake);

	if (RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_DISABLE_LOD) {
		scene_data.screen_mesh_lod_threshold = 0.0;
	}
	else {
		scene_data.screen_mesh_lod_threshold = p_screen_mesh_lod_threshold;
	}

	PassMode pass_mode = p_use_dp ? PASS_MODE_SHADOW_DP : PASS_MODE_SHADOW;

	uint32_t render_list_from = data->render_list[RENDER_LIST_SECONDARY].elements.size();
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode, true);
	uint32_t render_list_size =
		data->render_list[RENDER_LIST_SECONDARY].elements.size() - render_list_from;
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key_range(render_list_from, render_list_size);
	_fill_instance_data(RENDER_LIST_SECONDARY, render_list_from, render_list_size, false);

	{
		// regular forward for now
		bool flip_cull = p_use_dp_flip;
		if (p_flip_y) {
			flip_cull = !flip_cull;
		}

		tuple_get<0>(shadow_pass) = render_list_from;
		tuple_get<1>(shadow_pass) = render_list_size;
		tuple_get<9>(shadow_pass) = flip_cull;
		tuple_get<2>(shadow_pass) = pass_mode;

		tuple_get<3>(shadow_pass) = RID(); // will be filled later when instance buffer is complete
		tuple_get<5>(shadow_pass) = scene_data.screen_mesh_lod_threshold;
		tuple_get<4>(shadow_pass) = scene_data.lod_distance_multiplier;

		tuple_get<6>(shadow_pass) = p_framebuffer;
		tuple_get<8>(shadow_pass) = p_begin || p_clear_region;
		tuple_get<7>(shadow_pass) = p_rect;

		data->scene_state.shadow_passes.push_back(shadow_pass);
	}
}

void RenderForwardMobile::_render_shadow_process()
{
	if (data->scene_state.instance_buffer[RENDER_LIST_SECONDARY].get_size(0u) > 0u) {
		RD::buffer_flush(data->scene_state.instance_buffer[RENDER_LIST_SECONDARY]._get(0u));
	}

	// render shadows one after the other, so this can be done un-barriered and the driver can
	// optimize (as well as allow us to run compute at the same time)

	for (uint32_t i = 0; i < data->scene_state.shadow_passes.size(); i++) {
		// render passes need to be configured after instance buffer is done, since they need the
		// latest version
		SceneState::ShadowPass& shadow_pass = data->scene_state.shadow_passes[i];
		tuple_get<3>(shadow_pass) = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr,
			false, RID(), RendererRD::MaterialStorage::samplers_rd_get_default(),
			false, data->scene_state.shadow_passes.size() - 1u - i);
	}

	RD::draw_command_end_label();
}

void RenderForwardMobile::_render_shadow_end()
{
	RD::draw_command_begin_label("Shadow Render");

	for (SceneState::ShadowPass& shadow_pass : data->scene_state.shadow_passes) {
		RenderListParameters render_list_parameters = make_render_list_params(
			data->render_list[RENDER_LIST_SECONDARY].elements.ptr() + tuple_get<0>(shadow_pass),
			data->render_list[RENDER_LIST_SECONDARY].element_info.ptr() + tuple_get<0>(shadow_pass),
			tuple_get<1>(shadow_pass), tuple_get<9>(shadow_pass), tuple_get<2>(shadow_pass),
			tuple_get<3>(shadow_pass), SceneShaderForwardMobile::data->default_specialization, false, Vector2(),
			tuple_get<4>(shadow_pass), tuple_get<5>(shadow_pass), 1,
			tuple_get<0>(shadow_pass));
		_render_list_with_draw_list(&render_list_parameters, tuple_get<6>(shadow_pass),
			tuple_get<8>(shadow_pass) ? RD::DRAW_CLEAR_DEPTH : RD::DRAW_DEFAULT_ALL, Vector<Color>(),
			0.0f, 0, tuple_get<7>(shadow_pass));
	}

	RD::draw_command_end_label();
}

void RenderForwardMobile::_render_material(const Transform3D& p_cam_transform,
	const Projection& p_cam_projection, bool p_cam_orthogonal,
	const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
	const Rect2i& p_region, float p_exposure_normalization)
{
	RENDER_TIMESTAMP("Setup Rendering 3D Material");

	RD::draw_command_begin_label("Render 3D Material");

	_update_render_base_uniform_set();

	RenderSceneDataRD scene_data;
	scene_data.cam_projection = p_cam_projection;
	scene_data.cam_transform = p_cam_transform;
	scene_data.view_projection[0] = p_cam_projection;
	scene_data.dual_paraboloid_side = 0;
	scene_data.material_uv2_mode = false;
	scene_data.opaque_prepass_threshold = 0.0f;
	scene_data.emissive_exposure_normalization = p_exposure_normalization;
	scene_data.time = RendererSceneRenderRD::data->time;
	scene_data.time_step = RendererSceneRenderRD::data->time_step;
	scene_data.main_cam_transform = p_cam_transform;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.instances = &p_instances;

	Size2i screen_size = RD::framebuffer_get_size(p_framebuffer);
	Size2i viewport_size = p_region.size;
	if (viewport_size == Size2()) {
		viewport_size = screen_size;
	}
	_setup_environment(&render_data, true, screen_size, viewport_size, Color());

	PassMode pass_mode = PASS_MODE_DEPTH_MATERIAL;
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr, false,
		RID(), RendererRD::MaterialStorage::samplers_rd_get_default());

	RENDER_TIMESTAMP("Render 3D Material");

	RD::draw_command_end_label();
}

void RenderForwardMobile::_render_sdfgi(Ref<RenderSceneBuffersRD> p_render_buffers,
	const Vector3i& p_from, const Vector3i& p_size, const AABB& p_bounds,
	const PagedArray<RenderGeometryInstance*>& p_instances, const RID& p_albedo_texture,
	const RID& p_emission_texture, const RID& p_emission_aniso_texture,
	const RID& p_geom_facing_texture, float p_exposure_normalization)
{
	// we don't do SDFGI in low end..
}

void RenderForwardMobile::_render_particle_collider_heightfield(RID p_fb,
	const Transform3D& p_cam_transform, const Projection& p_cam_projection,
	const PagedArray<RenderGeometryInstance*>& p_instances)
{
	RENDER_TIMESTAMP("Setup GPUParticlesCollisionHeightField3D");

	RD::draw_command_begin_label("Render Collider Heightfield");

	_update_render_base_uniform_set();

	RenderSceneDataRD scene_data;
	scene_data.flip_y = true;
	scene_data.cam_projection = p_cam_projection;
	scene_data.cam_transform = p_cam_transform;
	scene_data.view_projection[0] = p_cam_projection;
	scene_data.z_near = 0.0;
	scene_data.z_far = p_cam_projection.get_z_far();
	scene_data.dual_paraboloid_side = 0;
	scene_data.opaque_prepass_threshold = 0.0;
	scene_data.time = RendererSceneRenderRD::data->time;
	scene_data.time_step = RendererSceneRenderRD::data->time_step;
	scene_data.main_cam_transform = p_cam_transform;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.instances = &p_instances;

	Size2i screen_size = RD::framebuffer_get_size(p_fb);
	_setup_environment(&render_data, true, screen_size, screen_size, Color(), false, false);

	PassMode pass_mode = PASS_MODE_SHADOW;

	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr, false,
		RID(), RendererRD::MaterialStorage::samplers_rd_get_default());

	RENDER_TIMESTAMP("Render Collider Heightfield");

	{
		// regular forward for now
		RenderListParameters render_list_params = make_render_list_params(data->render_list[RENDER_LIST_SECONDARY].elements.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].element_info.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].elements.size(), false, pass_mode, rp_uniform_set,
			SceneShaderForwardMobile::data->default_specialization);
		_render_list_with_draw_list(&render_list_params, p_fb);
	}
	RD::draw_command_end_label();
}

void RenderForwardMobile::base_uniforms_changed()
{
	if (!data->render_base_uniform_set.is_null() && RD::uniform_set_is_valid(data->render_base_uniform_set)) {
		RD::free_rid(data->render_base_uniform_set);
	}
	data->render_base_uniform_set = RID();
}

void RenderForwardMobile::_update_render_base_uniform_set()
{
	if (data->render_base_uniform_set.is_null() || !RD::uniform_set_is_valid(data->render_base_uniform_set) ||
		(data->lightmap_texture_array_version != RendererRD::LightStorage::lightmap_array_get_version())) {
		if (data->render_base_uniform_set.is_valid() &&
			RD::uniform_set_is_valid(data->render_base_uniform_set)) {
			RD::free_rid(data->render_base_uniform_set);
		}

		data->lightmap_texture_array_version = RendererRD::LightStorage::lightmap_array_get_version();

		thread_local LocalVector<RD::Uniform> uniforms;
		uniforms.clear();

		{
			RD::Uniform u;
			u.binding = 2;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
			u.append_id(SceneShaderForwardMobile::data->shadow_sampler);
			u.immutable_sampler = true;
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 3;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_omni_light_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 4;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_spot_light_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 5;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_area_light_buffer());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 6;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_reflection_probe_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 7;
			u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
			u.append_id(RendererRD::LightStorage::get_directional_light_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 8;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(data->scene_state.lightmap_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 9;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(data->scene_state.lightmap_capture_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 10;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			RID decal_atlas =
				RendererRD::TextureStorage::decal_atlas_get_texture();
			u.append_id(decal_atlas);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 11;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			RID decal_atlas =
				RendererRD::TextureStorage::decal_atlas_get_texture_srgb();
			u.append_id(decal_atlas);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 12;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::TextureStorage::get_decal_buffer());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 13;
			u.append_id(RendererRD::MaterialStorage::global_shader_uniforms_get_storage_buffer());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 14;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CanvasItemTextureFilter::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CanvasItemTextureRepeat::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			uniforms.push_back(u);
		}

		{ // Lookup-table for Area Lights - Linearly transformed cosines (LTC)
			if (data->ltc.first.is_null() || data->ltc.second.is_null()) {
				Ref<Image> lut1_image;
				int dimensions = LTC_LUT_DIMENSIONS;
				int lut1_bytes = 4 * dimensions * dimensions;
				size_t lut1_size = lut1_bytes * 4; // float

				Vector<uint8_t> lut1_data;
				lut1_data.resize(lut1_size);

				memcpy(lut1_data.ptrw(), LTC_LUT1, lut1_size);
				lut1_image = Image::create_from_data(
					dimensions, dimensions, false, Image::FORMAT_RGBAF, lut1_data);

				data->ltc.first = Renderer::texture_2d_create(lut1_image);

				int lut2_bytes = 4 * dimensions * dimensions;
				size_t lut2_size = lut2_bytes * 4;

				Ref<Image> lut2_image;
				Vector<uint8_t> lut2_data;
				lut2_data.resize(lut2_size);

				memcpy(lut2_data.ptrw(), LTC_LUT2, lut2_size);
				lut2_image = Image::create_from_data(
					dimensions, dimensions, false, Image::FORMAT_RGBAF, lut2_data);

				data->ltc.second = Renderer::texture_2d_create(lut2_image);
			}
		}

		{
			RD::Uniform u;
			u.binding = 15;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			u.append_id(RendererRD::TextureStorage::texture_get_rd_texture(
				data->ltc.first));
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 16;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			u.append_id(RendererRD::TextureStorage::texture_get_rd_texture(
				data->ltc.second));
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 17;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			RID decal_atlas =
				RendererRD::TextureStorage::area_light_atlas_get_texture();
			u.append_id(decal_atlas);
			uniforms.push_back(u);
		}

		data->render_base_uniform_set = UniformSetCacheRD::get_cache_vec(
			SceneShaderForwardMobile::data->default_shader_rd, SCENE_UNIFORM_SET, uniforms);
	}
}

RID RenderForwardMobile::_render_buffers_get_normal_texture(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	return RID();
}

RID RenderForwardMobile::_render_buffers_get_velocity_texture(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	return RID();
}

void RenderForwardMobile::_fill_instance_data(
	RenderListType p_render_list, uint32_t p_offset, int32_t p_max_elements, bool p_update_buffer)
{
	RenderList* rl = &data->render_list[p_render_list];
	uint32_t element_total = p_max_elements >= 0 ? uint32_t(p_max_elements) : rl->elements.size();

	rl->element_info.resize(p_offset + element_total);

	uint64_t frame = RendererCompositor::get_frame_number();

	data->scene_state.grow_instance_buffer(p_render_list, p_offset + element_total, p_offset != 0u);
	if (!data->scene_state.curr_gpu_ptr[p_render_list] && element_total > 0u) {
		// The old buffer was replaced for another larger one. We must start copying from scratch.
		element_total += p_offset;
		p_offset = 0u;
		data->scene_state.curr_gpu_ptr[p_render_list] = reinterpret_cast<SceneState::InstanceData*>(
			data->scene_state.instance_buffer[p_render_list].map_raw_for_upload(0u));
	}
	for (uint32_t i = 0; i < element_total; i++) {
		GeometryInstanceSurfaceDataCache* surface = rl->elements[i + p_offset];
		GeometryInstanceForwardMobile* inst = surface->owner;

		SceneState::InstanceData instance_data;

		if (inst->prev_transform_dirty && frame > inst->prev_transform_change_frame &&
			inst->prev_transform_change_frame) {
			inst->prev_transform = inst->transform;
			inst->prev_transform_dirty = false;
		}

		if (inst->store_transform_cache) {
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				inst->transform, instance_data.transform);
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				inst->prev_transform, instance_data.prev_transform);

#ifdef REAL_T_IS_DOUBLE
			// Split the origin into two components, the float approximation and the missing
			// precision. In the shader we will combine these back together to restore the lost
			// precision.
			RendererRD::MaterialStorage::split_double(inst->transform.origin.x,
				&instance_data.transform[3], &instance_data.model_precision[0]);
			RendererRD::MaterialStorage::split_double(inst->transform.origin.y,
				&instance_data.transform[7], &instance_data.model_precision[1]);
			RendererRD::MaterialStorage::split_double(inst->transform.origin.z,
				&instance_data.transform[11], &instance_data.model_precision[2]);
			RendererRD::MaterialStorage::split_double(inst->prev_transform.origin.x,
				&instance_data.prev_transform[3], &instance_data.prev_model_precision[0]);
			RendererRD::MaterialStorage::split_double(inst->prev_transform.origin.y,
				&instance_data.prev_transform[7], &instance_data.prev_model_precision[1]);
			RendererRD::MaterialStorage::split_double(inst->prev_transform.origin.z,
				&instance_data.prev_transform[11], &instance_data.prev_model_precision[2]);
#endif
		}
		else {
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				Transform3D(), instance_data.transform);
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				Transform3D(), instance_data.prev_transform);
#ifdef REAL_T_IS_DOUBLE
			memset(instance_data.model_precision, 0, sizeof(instance_data.model_precision));
			memset(
				instance_data.prev_model_precision, 0, sizeof(instance_data.prev_model_precision));
#endif
		}

		instance_data.flags = inst->flags_cache;
		instance_data.gi_offset = inst->gi_offset_cache;
		instance_data.layer_mask = inst->layer_mask;
		instance_data.instance_uniforms_ofs = uint32_t(inst->shader_uniforms_offset);
		instance_data.set_lightmap_uv_scale(inst->lightmap_uv_scale);

		AABB surface_aabb = AABB(Vector3(0.0, 0.0, 0.0), Vector3(1.0, 1.0, 1.0));
		uint64_t format = RendererRD::MeshStorage::mesh_surface_get_format(surface->surface);
		Vector4 uv_scale = Vector4(0.0, 0.0, 0.0, 0.0);

		if (format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) {
			surface_aabb = RendererRD::MeshStorage::mesh_surface_get_aabb(surface->surface);
			uv_scale = RendererRD::MeshStorage::mesh_surface_get_uv_scale(surface->surface);
		}

		fill_push_constant_instance_indices(&instance_data, inst);

		instance_data.set_compressed_aabb(surface_aabb);
		instance_data.set_uv_scale(uv_scale);

		data->scene_state.curr_gpu_ptr[p_render_list][i + p_offset] = instance_data;

		RenderElementInfo& element_info = rl->element_info[p_offset + i];

		// Sets lod_index and uses_lightmap at once.
		element_info = uint32_t(surface->sort_keys[0] & 0x1FF);
	}

	if (p_update_buffer && element_total > 0u) {
		RenderingDevice::buffer_flush(data->scene_state.instance_buffer[p_render_list]._get(0u));
	}
}

_FORCE_INLINE_ static uint32_t _indices_to_primitives_srv(
	RSE::PrimitiveType p_primitive, uint32_t p_indices)
{
	static const uint32_t divisor[RSE::PRIMITIVE_MAX] = {1, 2, 1, 3, 1};
	static const uint32_t subtractor[RSE::PRIMITIVE_MAX] = {0, 0, 1, 0, 2};
	return (p_indices - subtractor[p_primitive]) / divisor[p_primitive];
}

void RenderForwardMobile::_fill_render_list(RenderListType p_render_list,
	const RenderDataRD* p_render_data, PassMode p_pass_mode, bool p_append)
{
	if (p_render_list == RENDER_LIST_OPAQUE) {
		data->scene_state.used_screen_texture = false;
		data->scene_state.used_depth_texture = false;
		data->scene_state.used_lightmap = false;
	}
	uint32_t lightmap_captures_used = 0;

	Plane near_plane(-p_render_data->scene_data->cam_transform.basis.get_column(Vector3::AXIS_Z),
		p_render_data->scene_data->cam_transform.origin);
	near_plane.d += p_render_data->scene_data->cam_projection.get_z_near();
	float z_max = p_render_data->scene_data->cam_projection.get_z_far() -
				  p_render_data->scene_data->cam_projection.get_z_near();

	RenderList* rl = &data->render_list[p_render_list];

	// Parse any updates on our geometry, updates surface caches and such
	_update_dirty_geometry_instances();

	if (!p_append) {
		rl->clear();
		if (p_render_list == RENDER_LIST_OPAQUE) {
			data->render_list[RENDER_LIST_ALPHA].clear(); // opaque fills alpha too
		}
	}

	// fill list

	for (int i = 0; i < (int)p_render_data->instances->size(); i++) {
		GeometryInstanceForwardMobile* inst =
			static_cast<GeometryInstanceForwardMobile*>((*p_render_data->instances)[i]);

		Vector3 center = inst->transform.origin;
		if (p_render_data->scene_data->cam_orthogonal) {
			if (inst->use_aabb_center) {
				center = inst->transformed_aabb.get_support(-near_plane.normal);
			}
			inst->depth = near_plane.distance_to(center) - inst->sorting_offset;
		}
		else {
			if (inst->use_aabb_center) {
				center = inst->transformed_aabb.position + (inst->transformed_aabb.size * 0.5);
			}
			inst->depth = p_render_data->scene_data->cam_transform.origin.distance_to(center) -
						  inst->sorting_offset;
		}
		uint32_t depth_layer = CLAMP(int(inst->depth * 16 / z_max), 0, 15);

		uint32_t flags = inst->base_flags; // fill flags if appropriate

		if (inst->non_uniform_scale) {
			flags |= INSTANCE_DATA_FLAGS_NON_UNIFORM_SCALE;
		}

		bool uses_lightmap = false;
		// bool uses_gi = false;

		if (p_render_list == RENDER_LIST_OPAQUE) {
			if (inst->lightmap_instance.is_valid()) {
				int32_t lightmap_cull_index = -1;
				for (uint32_t j = 0; j < data->scene_state.lightmaps_used; j++) {
					if (data->scene_state.lightmap_ids[j] == inst->lightmap_instance) {
						lightmap_cull_index = j;
						break;
					}
				}
				if (lightmap_cull_index >= 0) {
					inst->gi_offset_cache = inst->lightmap_slice_index << 16;
					inst->gi_offset_cache |= lightmap_cull_index;
					flags |= INSTANCE_DATA_FLAG_USE_LIGHTMAP;
					if (data->scene_state.lightmap_has_sh[lightmap_cull_index]) {
						flags |= INSTANCE_DATA_FLAG_USE_SH_LIGHTMAP;
					}
					uses_lightmap = true;
				}
				else {
					inst->gi_offset_cache = 0xFFFFFFFF;
				}

			}
			else if (inst->lightmap_sh) {
				if (lightmap_captures_used < data->scene_state.max_lightmap_captures) {
					const Color* src_capture = inst->lightmap_sh->data();
					LightmapCaptureData& lcd =
						data->scene_state.lightmap_captures[lightmap_captures_used];
					for (int j = 0; j < 9; j++) {
						lcd[j * 4 + 0] = src_capture[j].r;
						lcd[j * 4 + 1] = src_capture[j].g;
						lcd[j * 4 + 2] = src_capture[j].b;
						lcd[j * 4 + 3] = src_capture[j].a;
					}
					flags |= INSTANCE_DATA_FLAG_USE_LIGHTMAP_CAPTURE;
					inst->gi_offset_cache = lightmap_captures_used;
					lightmap_captures_used++;
					uses_lightmap = true;
				}
			}
		}
		inst->flags_cache = flags;

		GeometryInstanceSurfaceDataCache* surf = inst->surface_caches;

		float lod_distance = 0.0;

		if (p_render_data->scene_data->cam_orthogonal) {
			lod_distance = 1.0;
		}
		else {
			Vector3 aabb_min = inst->transformed_aabb.position;
			Vector3 aabb_max = inst->transformed_aabb.position + inst->transformed_aabb.size;
			Vector3 camera_position = p_render_data->scene_data->main_cam_transform.origin;
			Vector3 surface_distance = Vector3(0.0, 0.0, 0.0)
										   .max(aabb_min - camera_position)
										   .max(camera_position - aabb_max);

			lod_distance = surface_distance.length();
		}

		while (surf) {
			surf->set_sort_uses_lightmap(0);

			// LOD

			if (p_render_data->scene_data->screen_mesh_lod_threshold > 0.0 &&
				RendererRD::MeshStorage::mesh_surface_has_lod(surf->surface)) {
				uint32_t indices = 0;
				surf->set_sort_lod_index(RendererRD::MeshStorage::mesh_surface_get_lod(surf->surface,
					inst->lod_model_scale * inst->lod_bias,
					lod_distance * p_render_data->scene_data->lod_distance_multiplier,
					p_render_data->scene_data->screen_mesh_lod_threshold, indices));
				if (p_render_data->render_info) {
					indices = _indices_to_primitives_srv(surf->primitive, indices);
					if (p_render_list == RENDER_LIST_OPAQUE) { // opaque
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += indices;
					}
					else if (p_render_list == RENDER_LIST_SECONDARY) { // shadow
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += indices;
					}
				}
			}
			else {
				surf->set_sort_lod_index(0);
				if (p_render_data->render_info) {
					uint32_t to_draw =
						RendererRD::MeshStorage::mesh_surface_get_vertices_drawn_count(
							surf->surface);
					to_draw = _indices_to_primitives_srv(surf->primitive, to_draw);
					to_draw *= inst->instance_count;
					if (p_render_list == RENDER_LIST_OPAQUE) { // opaque
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += to_draw;
					}
					else if (p_render_list == RENDER_LIST_SECONDARY) { // shadow
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += to_draw;
					}
				}
			}

			// ADD Element
			if (p_pass_mode == PASS_MODE_COLOR || p_pass_mode == PASS_MODE_COLOR_TRANSPARENT ||
				p_pass_mode == PASS_MODE_MOTION_VECTORS) {
#ifdef DEBUG_ENABLED
				bool force_alpha = unlikely(RendererSceneRenderRD::get_debug_draw_mode() ==
											RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW);
#else
				bool force_alpha = false;
#endif
				if (!force_alpha &&
					(surf->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE)) {
					rl->add_element(surf);
				}
				if (force_alpha ||
					(surf->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA)) {
					data->render_list[RENDER_LIST_ALPHA].add_element(surf);
				}

				if (uses_lightmap) {
					surf->set_sort_uses_lightmap(1); // This needs to become our lightmap index but
												  // we'll do that in a separate PR.
					data->scene_state.used_lightmap = true;
				}

				if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_SCREEN_TEXTURE) {
					data->scene_state.used_screen_texture = true;
				}
				if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_DEPTH_TEXTURE) {
					data->scene_state.used_depth_texture = true;
				}
				if ((surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_STENCIL) &&
					!force_alpha &&
					(surf->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									   GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE))) {
					data->scene_state.used_opaque_stencil = true;
				}

			}
			else if (p_pass_mode == PASS_MODE_SHADOW || p_pass_mode == PASS_MODE_SHADOW_DP) {
				if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW) {
					rl->add_element(surf);
				}
			}
			else if (p_pass_mode == PASS_MODE_DEPTH_MATERIAL) {
				if (surf->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA)) {
					rl->add_element(surf);
				}
			}
			else {
				if (surf->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE)) {
					rl->add_element(surf);
				}
			}

			surf->set_sort_depth_layer(depth_layer);

			surf = surf->next;
		}
	}
}

void RenderForwardMobile::_setup_environment(const RenderDataRD* p_render_data, bool p_no_fog,
	const Size2i& p_screen_size, const Size2& p_viewport_size, const Color& p_default_bg_color,
	bool p_opaque_render_buffers, bool p_pancake_shadows)
{
	RID env = RendererSceneRender::is_environment(p_render_data->environment)
				  ? p_render_data->environment
				  : RID();
	RID reflection_probe_instance =
		p_render_data->reflection_probe.is_valid()
			? RendererRD::LightStorage::reflection_probe_instance_get_probe(
				  p_render_data->reflection_probe)
			: RID();

	// May do this earlier in RenderSceneRenderRD::render_scene
	if (data->scene_state.uniform_buffers.get_size(0u) == 0u) {
		data->scene_state.uniform_buffers.set_uniform_size(
			0u, p_render_data->scene_data->get_uniform_buffer_size_bytes());
	}

	float luminance_multiplier = p_render_data->render_buffers.is_valid()
									 ? p_render_data->render_buffers->get_luminance_multiplier()
									 : 1.0;

	// Start a new setup.
	data->scene_state.uniform_buffers.prepare_for_upload();
	p_render_data->scene_data->update_ubo(data->scene_state.uniform_buffers.get_for_upload(0u),
		RendererSceneRenderRD::get_debug_draw_mode(), env, reflection_probe_instance,
		p_render_data->camera_attributes, p_pancake_shadows, p_screen_size, p_viewport_size,
		p_default_bg_color, luminance_multiplier, p_opaque_render_buffers, false);
}

RenderGeometryInstance* RenderForwardMobile::geometry_instance_create(RID p_base)
{
	RSE::InstanceType type = RendererUtilities::get_base_type(p_base);
	ERR_FAIL_COND_V(!((1 << type) & RSE::INSTANCE_GEOMETRY_MASK), nullptr);

	GeometryInstanceForwardMobile* ginstance = data->geometry_instance_alloc.alloc();
	ginstance->data = memnew(GeometryInstanceForwardMobile::Data);

	ginstance->data->base = p_base;
	ginstance->data->base_type = type;
	ginstance->data->dependency_tracker.userdata = ginstance;
	ginstance->data->dependency_tracker.changed_callback = _geometry_instance_dependency_changed;
	ginstance->data->dependency_tracker.deleted_callback = _geometry_instance_dependency_deleted;

	ginstance->_mark_dirty();

	return ginstance;
}

void RendererSceneRenderImplementation::RenderForwardMobile::GeometryInstanceForwardMobile::
	set_transform(
		const Transform3D& p_transform, const AABB& p_aabb, const AABB& p_transformed_aabb)
{
	uint64_t frame = RendererCompositor::get_frame_number();
	if (frame != prev_transform_change_frame) {
		prev_transform = transform;
		prev_transform_change_frame = frame;
		prev_transform_dirty = true;
	}

	RenderGeometryInstance::set_transform(p_transform, p_aabb, p_transformed_aabb);
}

void RenderForwardMobile::geometry_instance_free(RenderGeometryInstance* p_geometry_instance)
{
	GeometryInstanceForwardMobile* ginstance =
		static_cast<GeometryInstanceForwardMobile*>(p_geometry_instance);
	ERR_FAIL_NULL(ginstance);
	if (ginstance->lightmap_sh != nullptr) {
		data->geometry_instance_lightmap_sh.free(ginstance->lightmap_sh);
	}
	GeometryInstanceSurfaceDataCache* surf = ginstance->surface_caches;
	while (surf) {
		GeometryInstanceSurfaceDataCache* next = surf->next;
		data->geometry_instance_surface_alloc.free(surf);
		surf = next;
	}
	memdelete(ginstance->data);
	data->geometry_instance_alloc.free(ginstance);
}

uint32_t RenderForwardMobile::geometry_instance_get_pair_mask()
{
	return ((1 << RSE::INSTANCE_LIGHT) + (1 << RSE::INSTANCE_REFLECTION_PROBE) +
			(1 << RSE::INSTANCE_DECAL));
}

uint32_t RenderForwardMobile::get_max_lights_total()
{
	return (uint32_t)RenderForwardMobile::get_max_elements();
}

uint32_t RenderForwardMobile::get_max_lights_per_mesh() { return (uint32_t)MAX_RDL_CULL; }

void RenderForwardMobile::_update_global_pipeline_data_requirements_from_light_storage()
{
	_gpd_set(data->global_pipeline_data_required, GPD_USE_SHADOW_CUBEMAPS, RendererRD::LightStorage::get_shadow_cubemaps_used());
	_gpd_set(data->global_pipeline_data_required, GPD_USE_SHADOW_DUAL_PARABOLOID, RendererRD::LightStorage::get_shadow_dual_paraboloid_used());
}

void RenderForwardMobile::_geometry_instance_add_surface_with_material(
	GeometryInstanceForwardMobile* ginstance, uint32_t p_surface,
	SceneShaderForwardMobile::MaterialData* p_material, uint32_t p_material_id,
	uint32_t p_shader_id, RID p_mesh)
{
	uint32_t flags = 0;

	if (p_material->shader_data->uses_sss) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SUBSURFACE_SCATTERING;
	}

	if (p_material->shader_data->uses_screen_texture) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SCREEN_TEXTURE;
		data->global_surface_screen_texture_used = true;
	}

	if (p_material->shader_data->uses_depth_texture) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_DEPTH_TEXTURE;
		data->global_surface_depth_texture_used = true;
	}

	if (p_material->shader_data->uses_normal_texture) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_NORMAL_TEXTURE;
	}

	if (ginstance->data->cast_double_sided_shadows) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_DOUBLE_SIDED_SHADOWS;
	}

	if (p_material->shader_data->stencil_enabled) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_STENCIL;
	}

	if (p_material->shader_data->uses_alpha_pass()) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA;
		if (p_material->shader_data->uses_depth_in_alpha_pass()) {
			flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH;
			flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW;
		}
	}
	else {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE;
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH;
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW;
	}

	if (p_material->shader_data->uses_particle_trails) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_PARTICLE_TRAILS;
	}

	if (p_material->shader_data->stencil_enabled) {
		if (p_material->shader_data->stencil_flags &
			SceneShaderForwardMobile::ShaderData::STENCIL_FLAG_READ) {
			// Stencil materials which read from the stencil buffer must be in the alpha pass.
			// This is critical to preserve compatibility once we'll have the compositor.
			if (!(flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA)) {
				String shader_path = p_material->shader_data->path.is_empty()
										 ? ""
										 : "(" + p_material->shader_data->path + ")";
				ERR_PRINT_ED(vformat("Attempting to use a shader %s that reads stencil but is not "
									 "in the alpha queue. Ensure the material uses alpha blending "
									 "or has depth_draw disabled or depth_test disabled.",
					shader_path));
			}
		}
	}

	SceneShaderForwardMobile::MaterialData* material_shadow = nullptr;
	void* surface_shadow = nullptr;
	if (p_material->shader_data->uses_shared_shadow_material()) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SHARED_SHADOW_MATERIAL;
		material_shadow = static_cast<SceneShaderForwardMobile::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				SceneShaderForwardMobile::data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));

		RID shadow_mesh = RendererRD::MeshStorage::mesh_get_shadow_mesh(p_mesh);

		if (shadow_mesh.is_valid()) {
			surface_shadow = RendererRD::MeshStorage::mesh_get_surface(shadow_mesh, p_surface);
		}

	}
	else {
		material_shadow = p_material;
	}

	GeometryInstanceSurfaceDataCache* sdcache = data->geometry_instance_surface_alloc.alloc();

	sdcache->flags = flags;

	sdcache->shader = p_material->shader_data;
	sdcache->material = p_material;
	sdcache->material_uniform_set = p_material->uniform_set;
	sdcache->surface = RendererRD::MeshStorage::mesh_get_surface(p_mesh, p_surface);
	sdcache->primitive = RendererRD::MeshStorage::mesh_surface_get_primitive(sdcache->surface);
	sdcache->surface_index = p_surface;

	if (ginstance->data->dirty_dependencies) {
		RendererUtilities::base_update_dependency(p_mesh, &ginstance->data->dependency_tracker);
	}

	// shadow
	sdcache->shader_shadow = material_shadow->shader_data;
	sdcache->material_uniform_set_shadow = material_shadow->uniform_set;

	sdcache->surface_shadow = surface_shadow ? surface_shadow : sdcache->surface;

	sdcache->owner = ginstance;

	sdcache->next = ginstance->surface_caches;
	ginstance->surface_caches = sdcache;

	// sortkey

	sdcache->sort_keys[0] = 0;
	sdcache->sort_keys[1] = 0;

	sdcache->set_sort_surface_index(p_surface);
	sdcache->set_sort_material_id_hi((p_material_id & 0xFF000000) >> 24);
	sdcache->set_sort_material_id_lo(p_material_id & 0x00FFFFFF);
	sdcache->set_sort_shader_id(p_shader_id);
	sdcache->set_sort_geometry_id(p_mesh.get_local_index());
	sdcache->set_sort_priority(p_material->priority);

	uint64_t format = RendererRD::MeshStorage::mesh_surface_get_format(sdcache->surface);
	if (p_material->shader_data->uses_tangent && !p_material->shader_data->writes_tangent &&
		!(format & RSE::ARRAY_FORMAT_TANGENT)) {
		String shader_path = p_material->shader_data->path.is_empty()
								 ? ""
								 : "(" + p_material->shader_data->path + ")";
		String mesh_path = RendererRD::MeshStorage::mesh_get_path(p_mesh).is_empty()
							   ? ""
							   : "(" + RendererRD::MeshStorage::mesh_get_path(p_mesh) + ")";
		WARN_PRINT_ED(vformat(
			"Attempting to use a shader %s that requires tangents with a mesh %s that doesn't "
			"contain tangents. Ensure that meshes are imported with the 'ensure_tangents' option. "
			"If creating your own meshes, add an `ARRAY_TANGENT` array (when using ArrayMesh) or "
			"call `generate_tangents()` (when using SurfaceTool).",
			shader_path, mesh_path));
	}

#if PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION
	if (!sdcache->compilation_dirty_element.in_list()) {
		data->geometry_surface_compilation_dirty_list.add(&sdcache->compilation_dirty_element);
	}

	if (!sdcache->compilation_all_element.in_list()) {
		data->geometry_surface_compilation_all_list.add(&sdcache->compilation_all_element);
	}
#endif
}

void RenderForwardMobile::_geometry_instance_add_surface_with_material_chain(
	GeometryInstanceForwardMobile* ginstance, uint32_t p_surface,
	SceneShaderForwardMobile::MaterialData* p_material, RID p_mat_src, RID p_mesh)
{
	SceneShaderForwardMobile::MaterialData* material = p_material;

	_geometry_instance_add_surface_with_material(ginstance, p_surface, material,
		p_mat_src.get_local_index(), RendererRD::MaterialStorage::material_get_shader_id(p_mat_src), p_mesh);

	while (material->next_pass.is_valid()) {
		RID next_pass = material->next_pass;
		material = static_cast<SceneShaderForwardMobile::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				next_pass, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (!material || !material->shader_data->is_valid()) {
			break;
		}
		if (ginstance->data->dirty_dependencies) {
			RendererRD::MaterialStorage::material_update_dependency(
				next_pass, &ginstance->data->dependency_tracker);
		}
		_geometry_instance_add_surface_with_material(ginstance, p_surface, material,
			next_pass.get_local_index(), RendererRD::MaterialStorage::material_get_shader_id(next_pass),
			p_mesh);
	}
}

void RenderForwardMobile::_geometry_instance_add_surface(
	GeometryInstanceForwardMobile* ginstance, uint32_t p_surface, RID p_material, RID p_mesh)
{
	RID m_src;

	m_src = ginstance->data->material_override.is_valid() ? ginstance->data->material_override
														  : p_material;

	SceneShaderForwardMobile::MaterialData* material = nullptr;

	if (m_src.is_valid()) {
		material = static_cast<SceneShaderForwardMobile::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				m_src, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (!material || !material->shader_data->is_valid()) {
			material = nullptr;
		}
	}

	if (material) {
		if (ginstance->data->dirty_dependencies) {
			RendererRD::MaterialStorage::material_update_dependency(
				m_src, &ginstance->data->dependency_tracker);
		}
	}
	else {
		material = static_cast<SceneShaderForwardMobile::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				SceneShaderForwardMobile::data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		m_src = SceneShaderForwardMobile::data->default_material;
	}

	ERR_FAIL_NULL(material);

	_geometry_instance_add_surface_with_material_chain(
		ginstance, p_surface, material, m_src, p_mesh);

	if (ginstance->data->material_overlay.is_valid()) {
		m_src = ginstance->data->material_overlay;

		material = static_cast<SceneShaderForwardMobile::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				m_src, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (material && material->shader_data->is_valid()) {
			if (ginstance->data->dirty_dependencies) {
				RendererRD::MaterialStorage::material_update_dependency(
					m_src, &ginstance->data->dependency_tracker);
			}

			_geometry_instance_add_surface_with_material_chain(
				ginstance, p_surface, material, m_src, p_mesh);
		}
	}
}

void RenderForwardMobile::_geometry_instance_update(RenderGeometryInstance* p_geometry_instance)
{
	GeometryInstanceForwardMobile* ginstance =
		static_cast<GeometryInstanceForwardMobile*>(p_geometry_instance);

	if (ginstance->data->dirty_dependencies) {
		ginstance->data->dependency_tracker.update_begin();
	}

	// add geometry for drawing
	switch (ginstance->data->base_type) {
	case RSE::INSTANCE_MESH: {
		const RID* materials = nullptr;
		uint32_t surface_count;
		RID mesh = ginstance->data->base;

		materials =
			RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
		if (materials) {
			// if no materials, no surfaces.
			const RID* inst_materials = ginstance->data->surface_materials.ptr();
			uint32_t surf_mat_count = ginstance->data->surface_materials.size();

			for (uint32_t j = 0; j < surface_count; j++) {
				RID material = (j < surf_mat_count && inst_materials[j].is_valid())
								   ? inst_materials[j]
								   : materials[j];
				_geometry_instance_add_surface(ginstance, j, material, mesh);
			}
		}

		ginstance->instance_count = 1;

	} break;

	case RSE::INSTANCE_MULTIMESH: {
		RID mesh = RendererRD::MeshStorage::_multimesh_get_mesh(ginstance->data->base);
		if (mesh.is_valid()) {
			const RID* materials = nullptr;
			uint32_t surface_count;

			materials =
				RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
			if (materials) {
				for (uint32_t j = 0; j < surface_count; j++) {
					_geometry_instance_add_surface(ginstance, j, materials[j], mesh);
				}
			}

			ginstance->instance_count =
				RendererRD::MeshStorage::multimesh_get_instances_to_draw(ginstance->data->base);
		}

	} break;
	case RSE::INSTANCE_PARTICLES: {
		int draw_passes = RendererRD::ParticlesStorage::particles_get_draw_passes(ginstance->data->base);

		for (int j = 0; j < draw_passes; j++) {
			RID mesh = RendererRD::ParticlesStorage::particles_get_draw_pass_mesh(ginstance->data->base, j);
			if (!mesh.is_valid()) {
				continue;
			}

			const RID* materials = nullptr;
			uint32_t surface_count;

			materials =
				RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
			if (materials) {
				for (uint32_t k = 0; k < surface_count; k++) {
					_geometry_instance_add_surface(ginstance, k, materials[k], mesh);
				}
			}
		}

		ginstance->instance_count =
			RendererRD::ParticlesStorage::particles_get_amount(ginstance->data->base, ginstance->trail_steps);

	} break;

	default: {
	}
	}

	// Fill push constant

	bool store_transform = true;
	ginstance->base_flags = 0;

	if (ginstance->data->base_type == RSE::INSTANCE_MULTIMESH) {
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH;

		if (RendererRD::MeshStorage::multimesh_get_transform_format(ginstance->data->base) ==
			RSE::MULTIMESH_TRANSFORM_2D) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D;
		}
		if (RendererRD::MeshStorage::multimesh_uses_colors(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR;
		}
		if (RendererRD::MeshStorage::multimesh_uses_custom_data(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA;
		}
		if (RendererRD::MeshStorage::multimesh_uses_indirect(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_INDIRECT;
		}

		ginstance->transforms_uniform_set = RendererRD::MeshStorage::multimesh_get_3d_uniform_set(
			ginstance->data->base, SceneShaderForwardMobile::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);

	}
	else if (ginstance->data->base_type == RSE::INSTANCE_PARTICLES) {
		ginstance->base_flags |= INSTANCE_DATA_FLAG_PARTICLES;
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH;
		if (false) { // 2D particles
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D;
		}

		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR;
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA;

		// for particles, stride is the trail size
		ginstance->base_flags |=
			(ginstance->trail_steps << INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_SHIFT);

		if (!RendererRD::ParticlesStorage::particles_is_using_local_coords(ginstance->data->base)) {
			store_transform = false;
		}
		ginstance->transforms_uniform_set =
			RendererRD::ParticlesStorage::particles_get_instance_buffer_uniform_set(
				ginstance->data->base, SceneShaderForwardMobile::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);

		if (RendererRD::ParticlesStorage::particles_get_frame_counter(ginstance->data->base) == 0) {
			// Particles haven't been cleared or updated, update once now to ensure they are ready
			// to render.
			RendererRD::ParticlesStorage::update_particles();
		}

		if (ginstance->data->dirty_dependencies) {
			RendererRD::ParticlesStorage::particles_update_dependency(
				ginstance->data->base, &ginstance->data->dependency_tracker);
		}
	}
	else if (ginstance->data->base_type == RSE::INSTANCE_MESH) {
		if (RendererRD::MeshStorage::skeleton_is_valid(ginstance->data->skeleton)) {
			ginstance->transforms_uniform_set =
				RendererRD::MeshStorage::skeleton_get_3d_uniform_set(ginstance->data->skeleton,
					SceneShaderForwardMobile::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);
			if (ginstance->data->dirty_dependencies) {
				RendererRD::MeshStorage::skeleton_update_dependency(
					ginstance->data->skeleton, &ginstance->data->dependency_tracker);
			}
		}
		else {
			ginstance->transforms_uniform_set = RID();
		}
	}

	ginstance->store_transform_cache = store_transform;

	if (ginstance->data->dirty_dependencies) {
		ginstance->data->dependency_tracker.update_end();
		ginstance->data->dirty_dependencies = false;
	}

	ginstance->dirty_list_element.remove_from_list();
}

static RD::FramebufferFormatID _get_color_framebuffer_format_for_pipeline_mobile(
	RDC::DataFormat p_color_format, bool p_can_be_storage, RDC::TextureSamples p_samples,
	RDC::TextureSamples p_target_samples, bool p_vrs, bool p_post_pass, bool p_hdr,
	uint32_t p_view_count)
{
	const bool multisampling = p_samples > RDC::TEXTURE_SAMPLES_1;
	RD::AttachmentFormat attachment;

	RD::AttachmentFormat unused_attachment;
	unused_attachment.usage_flags = RD::AttachmentFormat::UNUSED_ATTACHMENT;

	thread_local Vector<RD::AttachmentFormat> attachments;
	attachments.clear();

	// Color attachment.
	attachment.samples = p_samples;
	attachment.format = p_color_format;
	attachment.usage_flags =
		RenderSceneBuffersRD::get_color_usage_bits(false, multisampling, p_can_be_storage);
	attachments.push_back(attachment);

	// Depth attachment.
	attachment.samples = p_samples;
	attachment.format =
		RenderSceneBuffersRD::get_depth_format(false, multisampling, p_can_be_storage);
	attachment.usage_flags =
		RenderSceneBuffersRD::get_depth_usage_bits(false, multisampling, p_can_be_storage);
	attachments.push_back(attachment);

	if (p_vrs) {
		// VRS attachment.
		attachment.samples = RDC::TEXTURE_SAMPLES_1;
		attachment.format = RenderSceneBuffersRD::get_vrs_format();
		attachment.usage_flags = RenderSceneBuffersRD::get_vrs_usage_bits();
		attachments.push_back(attachment);
	}

	if (multisampling) {
		// Resolve attachment.
		attachment.samples = RDC::TEXTURE_SAMPLES_1;
		attachment.format = p_color_format;
		attachment.usage_flags =
			RenderSceneBuffersRD::get_color_usage_bits(true, false, p_can_be_storage);
		attachments.push_back(attachment);
	}

	RD::FramebufferPass pass;
	thread_local Vector<RD::FramebufferPass> passes;
	passes.clear();
	pass.color_attachments.clear();
	pass.color_attachments.push_back(0);
	pass.depth_attachment = 1;

	if (multisampling) {
		pass.resolve_attachments.push_back(attachments.size() - 1);
	}

	passes.push_back(pass);

	if (p_post_pass) {
		attachment.format =
			RendererRD::TextureStorage::render_target_get_color_format(p_hdr, false);

		if (p_view_count > 1 || p_target_samples == RDC::TEXTURE_SAMPLES_1) {
			attachment.samples = RDC::TEXTURE_SAMPLES_1;
			attachment.usage_flags =
				RendererRD::TextureStorage::render_target_get_color_usage_bits(false);
		}
		else {
			attachment.samples = p_target_samples;
			attachment.usage_flags =
				RendererRD::TextureStorage::render_target_get_color_usage_bits(true);
		}

		attachments.push_back(attachment);

		RD::FramebufferPass blit_pass;
		blit_pass.input_attachments.push_back(multisampling ? (attachments.size() - 2) : 0);
		blit_pass.color_attachments.push_back(attachments.size() - 1);
		passes.push_back(blit_pass);
	}

	int32_t vrs_attachment = p_vrs ? 2 : -1;
	return RD::framebuffer_format_create_multipass(
		attachments, passes, p_view_count, vrs_attachment);
}

static RD::FramebufferFormatID _get_reflection_probe_color_framebuffer_format_for_pipeline_mobile(
	bool p_storage)
{
	RD::AttachmentFormat attachment;
	thread_local Vector<RD::AttachmentFormat> attachments;
	attachments.clear();

	attachment.format = RendererRD::LightStorage::get_reflection_probe_color_format();
	attachment.usage_flags =
		RendererRD::LightStorage::get_reflection_probe_color_usage_bits(p_storage);
	attachments.push_back(attachment);

	attachment.format = RendererRD::LightStorage::get_reflection_probe_depth_format();
	attachment.usage_flags = RendererRD::LightStorage::get_reflection_probe_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(attachments);
}

static RD::FramebufferFormatID _get_shadow_cubemap_framebuffer_format_for_pipeline_mobile()
{
	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	RD::AttachmentFormat attachment;
	attachment.format = RendererRD::LightStorage::get_cubemap_depth_format();
	attachment.usage_flags = RendererRD::LightStorage::get_cubemap_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(Vector<RD::AttachmentFormat>(attachments));
}

static RD::FramebufferFormatID _get_shadow_atlas_framebuffer_format_for_pipeline_mobile(bool p_use_16_bits)
{
	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	RD::AttachmentFormat attachment;
	attachment.format = RendererRD::LightStorage::get_shadow_atlas_depth_format(p_use_16_bits);
	attachment.usage_flags = RendererRD::LightStorage::get_shadow_atlas_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(Vector<RD::AttachmentFormat>(attachments));
}

void RenderForwardMobile::_mesh_compile_pipeline_for_surface(
	SceneShaderForwardMobile::ShaderData* p_shader, void* p_mesh_surface, bool p_instanced_surface,
	RSE::PipelineSource p_source, SceneShaderForwardMobile::ShaderData::PipelineKey& r_pipeline_key,
	Vector<ShaderPipelinePair>* r_pipeline_pairs)
{
	if (data->disable_ubershaders) {
		return;
	}

	uint64_t input_mask = p_shader->get_vertex_input_mask(r_pipeline_key.version, true);
	bool emulate_point_size = p_shader->uses_point_size && SceneShaderForwardMobile::data->emulate_point_size;
	r_pipeline_key.vertex_format_id = RendererRD::MeshStorage::mesh_surface_get_vertex_format(
		p_mesh_surface, input_mask, p_instanced_surface, false, emulate_point_size);
	r_pipeline_key.ubershader = true;
	p_shader->pipeline_hash_map.compile_pipeline(
		r_pipeline_key, r_pipeline_key.hash(), p_source, r_pipeline_key.ubershader);

	if (r_pipeline_pairs != nullptr) {
		r_pipeline_pairs->push_back({p_shader, r_pipeline_key});
	}
}

void RenderForwardMobile::_mesh_compile_pipelines_for_surface(const SurfacePipelineData& p_surface,
	const GlobalPipelineData& p_global, RSE::PipelineSource p_source,
	Vector<ShaderPipelinePair>* r_pipeline_pairs)
{
	bool octmap_use_storage = !((RendererRD::CopyEffects::get_raster_effects() &
									RendererRD::CopyEffects::RASTER_EFFECT_OCTMAP) != 0);

	// Set the attributes common to all pipelines.
	SceneShaderForwardMobile::ShaderData::PipelineKey pipeline_key;
	pipeline_key.cull_mode = RDC::POLYGON_CULL_DISABLED;
	pipeline_key.primitive_type =
		RendererRD::MeshStorage::mesh_surface_get_primitive(tuple_get<0>(p_surface));
	pipeline_key.wireframe = false;

	const bool multiview_enabled =
		bool(p_global & GPD_USE_MULTIVIEW) && SceneShaderForwardMobile::is_multiview_shader_group_enabled();
	const bool buffers_can_be_storage = _render_buffers_can_be_storage();
	const uint32_t vrs_iterations = bool(p_global & GPD_USE_VRS) ? 2 : 1;

	const uint32_t post_pass_start = bool(p_global & GPD_USE_SEPARATE_POST_PASS) ? 0 : 1;
	const uint32_t post_pass_iterations =
		bool(p_global & GPD_USE_SUBPASS_POST_PASS) ? 2 : (post_pass_start + 1);

	const uint32_t hdr_start = bool(p_global & GPD_USE_LDR_RENDER_TARGET) ? 0 : 1;
	const uint32_t hdr_target_iterations = bool(p_global & GPD_USE_HDR_RENDER_TARGET) ? 2 : 1;

	for (uint32_t use_vrs = 0; use_vrs < vrs_iterations; use_vrs++) {
		for (uint32_t use_post_pass = post_pass_start; use_post_pass < post_pass_iterations;
			 use_post_pass++) {
			const uint32_t hdr_iterations = use_post_pass ? hdr_target_iterations : (hdr_start + 1);
			for (uint32_t use_hdr = hdr_start; use_hdr < hdr_iterations; use_hdr++) {
				const RDC::DataFormat buffers_color_format =
					use_hdr ? RDC::DATA_FORMAT_R16G16B16A16_SFLOAT
							: _render_buffers_get_preferred_color_format();
				pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_COLOR_PASS;
				pipeline_key.framebuffer_format_id =
					_get_color_framebuffer_format_for_pipeline_mobile(buffers_color_format,
						buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)),
						RDC::TextureSamples(((p_global & GPD_TARGET_SAMPLES_MASK) >> GPD_TARGET_SAMPLES_SHIFT)), use_vrs, use_post_pass,
						use_hdr, 1);
				_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface),
					tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

				if (bool(p_global & GPD_USE_LIGHTMAPS) && tuple_get<8>(p_surface)) {
					pipeline_key.version =
						SceneShaderForwardMobile::SHADER_VERSION_LIGHTMAP_COLOR_PASS;
					_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface),
						tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
				}

				if (multiview_enabled) {
					// View count is assumed to be 2 as the configuration is dependent on the
					// viewport. It's likely a safe assumption for stereo rendering.
					const uint32_t view_count = 2;
					pipeline_key.version =
						SceneShaderForwardMobile::SHADER_VERSION_COLOR_PASS_MULTIVIEW;
					pipeline_key.framebuffer_format_id =
						_get_color_framebuffer_format_for_pipeline_mobile(buffers_color_format,
							buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)),
							RDC::TextureSamples(((p_global & GPD_TARGET_SAMPLES_MASK) >> GPD_TARGET_SAMPLES_SHIFT)), use_vrs, use_post_pass,
							use_hdr, view_count);
					_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface),
						tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

					if (bool(p_global & GPD_USE_LIGHTMAPS) && tuple_get<8>(p_surface)) {
						pipeline_key.version =
							SceneShaderForwardMobile::SHADER_VERSION_LIGHTMAP_COLOR_PASS_MULTIVIEW;
						_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface),
							tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
					}
				}
			}
		}
	}

	if (bool(p_global & GPD_USE_REFLECTION_PROBES)) {
		pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_COLOR_PASS;
		pipeline_key.framebuffer_format_id =
			_get_reflection_probe_color_framebuffer_format_for_pipeline_mobile(octmap_use_storage);
		_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface),
			tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	if (!tuple_get<7>(p_surface)) {
		return;
	}

	if (bool(p_global & GPD_USE_SHADOW_CUBEMAPS)) {
		pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_SHADOW_PASS;
		pipeline_key.framebuffer_format_id = _get_shadow_cubemap_framebuffer_format_for_pipeline_mobile();
		_mesh_compile_pipeline_for_surface(tuple_get<3>(p_surface), tuple_get<1>(p_surface),
			tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	const uint32_t use_16_bits_start = bool(p_global & GPD_USE_32_BIT_SHADOWS) ? 0 : 1;
	const uint32_t use_16_bits_iterations = bool(p_global & GPD_USE_16_BIT_SHADOWS) ? 2 : 1;
	for (uint32_t use_16_bits = use_16_bits_start; use_16_bits < use_16_bits_iterations;
		 use_16_bits++) {
		pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_SHADOW_PASS;
		pipeline_key.framebuffer_format_id =
			_get_shadow_atlas_framebuffer_format_for_pipeline_mobile(use_16_bits);
		_mesh_compile_pipeline_for_surface(tuple_get<3>(p_surface), tuple_get<1>(p_surface),
			tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

		if (bool(p_global & GPD_USE_SHADOW_DUAL_PARABOLOID)) {
			pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_SHADOW_PASS_DP;
			_mesh_compile_pipeline_for_surface(tuple_get<3>(p_surface),
				tuple_get<1>(p_surface), tuple_get<4>(p_surface), p_source, pipeline_key,
				r_pipeline_pairs);
		}

		if (multiview_enabled) {
			pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_SHADOW_PASS_MULTIVIEW;
			_mesh_compile_pipeline_for_surface(tuple_get<3>(p_surface),
				tuple_get<1>(p_surface), tuple_get<4>(p_surface), p_source, pipeline_key,
				r_pipeline_pairs);
		}
	}
}

void RenderForwardMobile::_mesh_generate_all_pipelines_for_surface_cache(
	GeometryInstanceSurfaceDataCache* p_surface_cache, const GlobalPipelineData& p_global)
{
	bool uses_alpha_pass =
		(p_surface_cache->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA) != 0;
	SurfacePipelineData surface;
	tuple_get<0>(surface) = p_surface_cache->surface;
	tuple_get<1>(surface) = p_surface_cache->surface_shadow;
	tuple_get<2>(surface) = p_surface_cache->shader;
	tuple_get<3>(surface) = p_surface_cache->shader_shadow;
	tuple_get<4>(surface) = p_surface_cache->owner->mesh_instance.is_valid();
	tuple_get<5>(surface) = !uses_alpha_pass;
	tuple_get<6>(surface) = uses_alpha_pass;
	tuple_get<7>(surface) =
		(p_surface_cache->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW)) != 0;
	tuple_get<8>(surface) =
		p_surface_cache->owner->lightmap_instance.is_valid() || p_surface_cache->owner->lightmap_sh;
	_mesh_compile_pipelines_for_surface(surface, p_global, RSE::PIPELINE_SOURCE_SURFACE);
}

void RenderForwardMobile::_update_dirty_geometry_instances()
{
	while (data->geometry_instance_dirty_list.first()) {
		_geometry_instance_update(data->geometry_instance_dirty_list.first()->self());
	}

	_update_dirty_geometry_pipelines();
}

void RenderForwardMobile::_update_dirty_geometry_pipelines()
{
	if (data->global_pipeline_data_required != data->global_pipeline_data_compiled) {
		// Go through the entire list of surfaces and compile pipelines for everything again.
		SelfList<GeometryInstanceSurfaceDataCache>* list =
			data->geometry_surface_compilation_all_list.first();
		while (list != nullptr) {
			GeometryInstanceSurfaceDataCache* surface_cache = list->self();
			_mesh_generate_all_pipelines_for_surface_cache(
				surface_cache, data->global_pipeline_data_required);

			if (surface_cache->compilation_dirty_element.in_list()) {
				// Remove any elements from the dirty list as they don't need to be processed again.
				data->geometry_surface_compilation_dirty_list.remove(
					&surface_cache->compilation_dirty_element);
			}

			list = list->next();
		}

		data->global_pipeline_data_compiled = data->global_pipeline_data_required;
	}
	else {
		// Compile pipelines only for the dirty list.
		if (!data->geometry_surface_compilation_dirty_list.first()) {
			return;
		}

		while (data->geometry_surface_compilation_dirty_list.first() != nullptr) {
			GeometryInstanceSurfaceDataCache* surface_cache =
				data->geometry_surface_compilation_dirty_list.first()->self();
			_mesh_generate_all_pipelines_for_surface_cache(
				surface_cache, data->global_pipeline_data_compiled);
			surface_cache->compilation_dirty_element.remove_from_list();
		}
	}
}

void RenderForwardMobile::_geometry_instance_dependency_changed(
	Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker)
{
	switch (p_notification) {
	case Dependency::DEPENDENCY_CHANGED_MATERIAL:
	case Dependency::DEPENDENCY_CHANGED_MESH:
	case Dependency::DEPENDENCY_CHANGED_PARTICLES:
	case Dependency::DEPENDENCY_CHANGED_MULTIMESH:
	case Dependency::DEPENDENCY_CHANGED_SKELETON_DATA: {
		static_cast<RenderGeometryInstance*>(p_tracker->userdata)->_mark_dirty();
		static_cast<GeometryInstanceForwardMobile*>(p_tracker->userdata)->data->dirty_dependencies =
			true;
	} break;
	case Dependency::DEPENDENCY_CHANGED_MULTIMESH_VISIBLE_INSTANCES: {
		GeometryInstanceForwardMobile* ginstance =
			static_cast<GeometryInstanceForwardMobile*>(p_tracker->userdata);
		if (ginstance->data->base_type == RSE::INSTANCE_MULTIMESH) {
			ginstance->instance_count =
				RendererRD::MeshStorage::multimesh_get_instances_to_draw(ginstance->data->base);
		}
	} break;
	default: {
		// rest of notifications of no interest
	} break;
	}
}

void RenderForwardMobile::_geometry_instance_dependency_deleted(
	const RID& p_dependency, DependencyTracker* p_tracker)
{
	static_cast<RenderGeometryInstance*>(p_tracker->userdata)->_mark_dirty();
	static_cast<GeometryInstanceForwardMobile*>(p_tracker->userdata)->data->dirty_dependencies =
		true;
}

bool RenderForwardMobile::is_dynamic_gi_supported() { return false; }

bool RenderForwardMobile::is_volumetric_supported() { return false; }

uint32_t RenderForwardMobile::get_max_elements() { return 256; }

void RenderForwardMobile::_update_shader_quality_settings()
{
	SceneShaderForwardMobile::ShaderSpecialization specialization = {};
	specialization.set_soft_shadow_samples(RendererSceneRenderRD::soft_shadow_samples_get());
	specialization.set_penumbra_shadow_samples(RendererSceneRenderRD::penumbra_shadow_samples_get());
	specialization.set_directional_soft_shadow_samples(
		RendererSceneRenderRD::directional_soft_shadow_samples_get());
	specialization.set_directional_penumbra_shadow_samples(
		RendererSceneRenderRD::directional_penumbra_shadow_samples_get());
	specialization.set_decal_use_mipmaps(
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_NEAREST_MIPMAPS ||
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_LINEAR_MIPMAPS ||
		RendererSceneRenderRD::decals_get_filter() ==
			RSE::DECAL_FILTER_NEAREST_MIPMAPS_ANISOTROPIC ||
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_LINEAR_MIPMAPS_ANISOTROPIC);

	specialization.set_projector_use_mipmaps(
		RendererSceneRenderRD::light_projectors_get_filter() ==
			RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS ||
		RendererSceneRenderRD::light_projectors_get_filter() ==
			RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS ||
		RendererSceneRenderRD::light_projectors_get_filter() ==
			RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC ||
		RendererSceneRenderRD::light_projectors_get_filter() ==
			RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC);

	specialization.set_use_lightmap_bicubic_filter(
		RendererSceneRenderRD::lightmap_filter_bicubic_get());
	specialization.set_use_material_debanding(RendererSceneRenderRD::material_use_debanding_get());
	specialization.luminance_multiplier = 2.0f;
	SceneShaderForwardMobile::set_default_specialization(specialization);

	base_uniforms_changed(); // also need this
}

void RenderForwardMobile::initialize()
{
	if (data) {
		return;
	}
	data = memnew(Data);
	RendererRD::ForwardIDStorage::initialize();
	SceneShaderForwardMobile::initialize();
}

void RenderForwardMobile::finalize()
{
	if (!data) {
		return;
	}
	RendererRD::ForwardIDStorage::reset();
	RendererLightStorage::directional_shadow_atlas_set_size(0);

	if (data->ltc.first.is_valid()) {
		Renderer::free_rid(data->ltc.first);
	}
	if (data->ltc.second.is_valid()) {
		Renderer::free_rid(data->ltc.second);
	}

	{
		data->scene_state.uniform_buffers.uninit();
		for (uint32_t i = 0; i < RENDER_LIST_MAX; i++) {
			data->scene_state.instance_buffer[i].uninit();
		}
		RD::free_rid(data->scene_state.lightmap_buffer);
		RD::free_rid(data->scene_state.lightmap_capture_buffer);
		memdelete_arr(data->scene_state.lightmap_captures);
	}

	SceneShaderForwardMobile::finalize();
	memdelete(data);
	data = nullptr;
}

void RendererSceneRenderImplementation::RenderForwardMobile::_render_list_with_draw_list(
	RendererSceneRenderImplementation::RenderForwardMobile::RenderListParameters* p_params,
	RID p_draw_list, unsigned int p_flags, const Vector<Color>& p_clear_colors, float p_clear_depth,
	unsigned int p_clear_stencil, const Rect2& p_region)
{
}

void RendererSceneRenderImplementation::RenderForwardMobile::
	_update_global_pipeline_data_requirements_from_project()
{
}

void RendererSceneRenderImplementation::RenderForwardMobile::mesh_generate_pipelines(
	RID p_mesh, bool p_background_compilation)
{
}

void RendererSceneRenderImplementation::RenderForwardMobile::_render_scene(
	RenderDataRD* p_render_data, const Color& p_default_bg_color)
{
}

void RendererSceneRenderImplementation::RenderForwardMobile::_render_uv2(
	const PagedArray<RenderGeometryInstance*>& p_instances, RID p_albedo_array,
	const Rect2i& p_rect)
{
}

void RendererSceneRenderImplementation::RenderForwardMobile::enable_features(
	unsigned int p_features)
{
}
#undef PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION

// ---------------------------------------------------------------------------
// SceneShaderForwardMobile
// ---------------------------------------------------------------------------

using namespace RendererSceneRenderImplementation;

bool SceneShaderForwardMobile::ShaderData::is_animated() const
{
	return (uses_fragment_time && uses_discard) || (uses_vertex_time && uses_vertex);
}

bool SceneShaderForwardMobile::ShaderData::casts_shadows() const
{
	bool has_read_screen_alpha = uses_screen_texture || uses_depth_texture || uses_normal_texture;
	bool has_base_alpha =
		(uses_alpha && (!uses_alpha_clip || uses_alpha_antialiasing)) || has_read_screen_alpha;
	bool has_alpha = has_base_alpha || uses_blend_alpha;

	return !has_alpha || (uses_depth_prepass_alpha && !(depth_draw == DEPTH_DRAW_DISABLED ||
														  depth_test != DEPTH_TEST_ENABLED));
}

RenderingServerTypes::ShaderNativeSourceCode
SceneShaderForwardMobile::ShaderData::get_native_source_code() const
{
	if (version.is_valid()) {
		MutexLock lock(SceneShaderForwardMobile::shader_mutex);
		return SceneShaderForwardMobile::data->shader.version_get_native_source_code(version);
	}
	else {
		return RenderingServerTypes::ShaderNativeSourceCode();
	}
}

Pair<ShaderRD*, RID> SceneShaderForwardMobile::ShaderData::get_native_shader_and_version() const
{
	if (version.is_valid()) {
		MutexLock lock(SceneShaderForwardMobile::shader_mutex);
		return {&SceneShaderForwardMobile::data->shader, version};
	}
	else {
		return {};
	}
}

void SceneShaderForwardMobile::ShaderData::_create_pipeline(PipelineKey p_pipeline_key)
{
#if PRINT_PIPELINE_COMPILATION_KEYS
	print_line("HASH:", p_pipeline_key.hash(), "VERSION:", version,
		"VERTEX:", p_pipeline_key.vertex_format_id,
		"FRAMEBUFFER:", p_pipeline_key.framebuffer_format_id, "CULL:", p_pipeline_key.cull_mode,
		"PRIMITIVE:", p_pipeline_key.primitive_type, "VERSION:", p_pipeline_key.version,
		"SPEC PACKED #0:", p_pipeline_key.shader_specialization.packed_0,
		"SPEC PACKED #1:", p_pipeline_key.shader_specialization.packed_1,
		"SPEC PACKED #2:", p_pipeline_key.shader_specialization.packed_2,
		"RENDER PASS:", p_pipeline_key.render_pass, "WIREFRAME:", p_pipeline_key.wireframe);
#endif

	RDC::PipelineColorBlendState::Attachment blend_attachment =
		blend_mode_to_blend_attachment(BlendMode(blend_mode));
	RDC::PipelineColorBlendState blend_state_blend;
	blend_state_blend.attachments.push_back(blend_attachment);
	RDC::PipelineColorBlendState blend_state_opaque =
		RDC::PipelineColorBlendState::create_disabled(1);
	RDC::PipelineColorBlendState blend_state_opaque_specular =
		RDC::PipelineColorBlendState::create_disabled(2);
	RDC::PipelineColorBlendState blend_state_depth_normal_roughness =
		RDC::PipelineColorBlendState::create_disabled(1);
	RDC::PipelineColorBlendState blend_state_depth_normal_roughness_giprobe =
		RDC::PipelineColorBlendState::create_disabled(2);

	// update pipelines

	RDC::PipelineDepthStencilState depth_stencil_state;

	if (depth_test != DEPTH_TEST_DISABLED) {
		depth_stencil_state.enable_depth_test = true;
		depth_stencil_state.enable_depth_write = depth_draw != DEPTH_DRAW_DISABLED ? true : false;
		depth_stencil_state.depth_compare_operator = RDC::COMPARE_OP_GREATER_OR_EQUAL;

		if (depth_test == DEPTH_TEST_ENABLED_INVERTED) {
			depth_stencil_state.depth_compare_operator = RDC::COMPARE_OP_LESS;
		}
	}

	RDC::RenderPrimitive primitive_rd_table[RSE::PRIMITIVE_MAX] = {
		RDC::RENDER_PRIMITIVE_POINTS,
		RDC::RENDER_PRIMITIVE_LINES,
		RDC::RENDER_PRIMITIVE_LINESTRIPS,
		RDC::RENDER_PRIMITIVE_TRIANGLES,
		RDC::RENDER_PRIMITIVE_TRIANGLE_STRIPS,
	};

	depth_stencil_state.enable_stencil = stencil_enabled;
	if (stencil_enabled) {
		static const RDC::CompareOperator stencil_compare_rd_table[STENCIL_COMPARE_MAX] = {
			RDC::COMPARE_OP_LESS,
			RDC::COMPARE_OP_EQUAL,
			RDC::COMPARE_OP_LESS_OR_EQUAL,
			RDC::COMPARE_OP_GREATER,
			RDC::COMPARE_OP_NOT_EQUAL,
			RDC::COMPARE_OP_GREATER_OR_EQUAL,
			RDC::COMPARE_OP_ALWAYS,
		};

		uint32_t stencil_mask = 255;

		RDC::PipelineDepthStencilState::StencilOperationState op = RDC::PipelineDepthStencilState::make_stencil_op_state();
		tuple_get<0>(op) = RDC::STENCIL_OP_KEEP;
		tuple_get<1>(op) = RDC::STENCIL_OP_KEEP;
		tuple_get<2>(op) = RDC::STENCIL_OP_KEEP;
		tuple_get<3>(op) = stencil_compare_rd_table[stencil_compare];
		tuple_get<4>(op) = 0;
		tuple_get<5>(op) = 0;
		tuple_get<6>(op) = stencil_reference;

		if (stencil_flags & STENCIL_FLAG_READ) {
			tuple_get<4>(op) = stencil_mask;
		}

		if (stencil_flags & STENCIL_FLAG_WRITE) {
			tuple_get<1>(op) = RDC::STENCIL_OP_REPLACE;
			tuple_get<5>(op) = stencil_mask;
		}

		if (stencil_flags & STENCIL_FLAG_WRITE_DEPTH_FAIL) {
			tuple_get<2>(op) = RDC::STENCIL_OP_REPLACE;
			tuple_get<5>(op) = stencil_mask;
		}

		depth_stencil_state.front_op = op;
		depth_stencil_state.back_op = op;
	}

	bool emulate_point_size_flag =
		uses_point_size && SceneShaderForwardMobile::data->emulate_point_size;

	RDC::RenderPrimitive primitive_rd;
	if (uses_point_size) {
		primitive_rd =
			emulate_point_size_flag ? RDC::RENDER_PRIMITIVE_TRIANGLES : RDC::RENDER_PRIMITIVE_POINTS;
	}
	else {
		primitive_rd = primitive_rd_table[p_pipeline_key.primitive_type];
	}

	RDC::PipelineRasterizationState raster_state;
	raster_state.cull_mode = p_pipeline_key.cull_mode;
	raster_state.wireframe = wireframe || p_pipeline_key.wireframe;

	RDC::PipelineMultisampleState multisample_state;
	tuple_get<0>(multisample_state) =
		RD::framebuffer_format_get_texture_samples(p_pipeline_key.framebuffer_format_id, 0);

	RDC::PipelineColorBlendState blend_state;
	if (uses_alpha || uses_blend_alpha) {
		// These flags should only go through if we have some form of MSAA.
		if (alpha_antialiasing_mode == ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE) {
			tuple_get<4>(multisample_state) = true;
		}
		else if (alpha_antialiasing_mode == ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE) {
			tuple_get<4>(multisample_state) = true;
			tuple_get<5>(multisample_state) = true;
		}

		if (p_pipeline_key.version == SHADER_VERSION_COLOR_PASS ||
			p_pipeline_key.version == SHADER_VERSION_COLOR_PASS_MULTIVIEW ||
			p_pipeline_key.version == SHADER_VERSION_LIGHTMAP_COLOR_PASS ||
			p_pipeline_key.version == SHADER_VERSION_LIGHTMAP_COLOR_PASS_MULTIVIEW ||
			p_pipeline_key.version == SHADER_VERSION_MOTION_VECTORS_MULTIVIEW) {
			blend_state = blend_state_blend;
			if (depth_draw == DEPTH_DRAW_OPAQUE && !uses_alpha_clip) {
				// Alpha does not write to depth.
				depth_stencil_state.enable_depth_write = false;
			}
		}
		else if (p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS ||
				   p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS_MULTIVIEW ||
				   p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS_DP) {
			// Contains nothing.
		}
		else if (p_pipeline_key.version == SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL) {
			// Writes to normal and roughness in opaque way.
			blend_state = RDC::PipelineColorBlendState::create_disabled(5);
		}
		else {
			// Do not use this version (error case).
		}
	}
	else {
		if (p_pipeline_key.version == SHADER_VERSION_COLOR_PASS ||
			p_pipeline_key.version == SHADER_VERSION_COLOR_PASS_MULTIVIEW ||
			p_pipeline_key.version == SHADER_VERSION_LIGHTMAP_COLOR_PASS ||
			p_pipeline_key.version == SHADER_VERSION_LIGHTMAP_COLOR_PASS_MULTIVIEW ||
			p_pipeline_key.version == SHADER_VERSION_MOTION_VECTORS_MULTIVIEW) {
			blend_state = blend_state_opaque;
		}
		else if (p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS ||
				   p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS_MULTIVIEW ||
				   p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS_DP) {
			// Contains nothing.
		}
		else if (p_pipeline_key.version == SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL) {
			// Writes to normal and roughness in opaque way.
			blend_state = RDC::PipelineColorBlendState::create_disabled(5);
		}
		else {
			// Unknown pipeline version.
		}
	}

	// Convert the specialization from the key to pipeline specialization constants.
	Vector<RDC::PipelineSpecializationConstant> specialization_constants;
	RDC::PipelineSpecializationConstant sc;
	sc.constant_id = 0;
	sc.int_value = p_pipeline_key.shader_specialization.packed_0;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT;
	specialization_constants.push_back(sc);

	sc.constant_id = 1;
	sc.int_value = p_pipeline_key.shader_specialization.packed_1;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT;
	specialization_constants.push_back(sc);

	sc.constant_id = 2;
	sc.float_value = p_pipeline_key.shader_specialization.packed_2;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_FLOAT;
	specialization_constants.push_back(sc);

	sc = {}; // Sanitize value bits. "bool_value" only assigns 8 bits and keeps the remaining bits
			 // intact.
	sc.constant_id = 3;
	sc.bool_value = emulate_point_size_flag;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_BOOL;
	specialization_constants.push_back(sc);

	RID shader_rid = get_shader_variant(p_pipeline_key.version, p_pipeline_key.ubershader);
	ERR_FAIL_COND(shader_rid.is_null());

	RID pipeline = RD::render_pipeline_create(shader_rid, p_pipeline_key.framebuffer_format_id,
		p_pipeline_key.vertex_format_id, primitive_rd, raster_state, multisample_state,
		depth_stencil_state, blend_state, 0, p_pipeline_key.render_pass, specialization_constants);

	// Don't print error when it's expected.
	if (unlikely(pipeline.is_null() &&
				 RD::get_driver_workarounds()[1])) {
		return;
	}

	ERR_FAIL_COND(pipeline.is_null());

	pipeline_hash_map.add_compiled_pipeline(p_pipeline_key.hash(), pipeline);
}

RDC::PolygonCullMode SceneShaderForwardMobile::ShaderData::get_cull_mode_from_cull_variant(
	CullVariant p_cull_variant)
{
	const RDC::PolygonCullMode cull_mode_rd_table[CULL_VARIANT_MAX][3] = {
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_FRONT, RDC::POLYGON_CULL_BACK},
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_BACK, RDC::POLYGON_CULL_FRONT},
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_DISABLED}};

	return cull_mode_rd_table[p_cull_variant][cull_mode];
}

void SceneShaderForwardMobile::ShaderData::_clear_vertex_input_mask_cache()
{
	for (uint32_t i = 0; i < VERTEX_INPUT_MASKS_SIZE; i++) {
		vertex_input_masks[i].store(0);
	}
}

uint64_t SceneShaderForwardMobile::ShaderData::get_vertex_input_mask(
	ShaderVersion p_shader_version, bool p_ubershader)
{
	// Vertex input masks require knowledge of the shader. Since querying the shader can be
	// expensive due to high contention and the necessary mutex, we cache the result instead. It is
	// intentional for the range of the input masks to be different than the versions available in
	// the shaders as it'll only ever use the regular variants or the FP16 ones.
	uint32_t input_mask_index = p_shader_version + (p_ubershader ? SHADER_VERSION_MAX : 0);
	uint64_t input_mask = vertex_input_masks[input_mask_index].load(ATOMIC_MEM_RELAXED);
	if (input_mask == 0) {
		RID shader_rid = get_shader_variant(p_shader_version, p_ubershader);
		ERR_FAIL_COND_V(shader_rid.is_null(), 0);

		input_mask = RD::shader_get_vertex_input_attribute_mask(shader_rid);
		vertex_input_masks[input_mask_index].store(input_mask, ATOMIC_MEM_RELAXED);
	}

	return input_mask;
}

bool SceneShaderForwardMobile::ShaderData::is_valid() const
{
	if (version.is_valid()) {
		MutexLock lock(SceneShaderForwardMobile::shader_mutex);
		ERR_FAIL_NULL_V(SceneShaderForwardMobile::data, false);
		return SceneShaderForwardMobile::data->shader.version_is_valid(version);
	}
	else {
		return false;
	}
}

SceneShaderForwardMobile::ShaderData::ShaderData() : shader_list_element(this)
{
	backend_3d_kind = BACKEND_3D_FORWARD_MOBILE;
	pipeline_hash_map.set_creation_object_and_function(this, &ShaderData::_create_pipeline);
	pipeline_hash_map.set_compilations(SceneShaderForwardMobile::data->pipeline_compilations,
		&SceneShaderForwardMobile::shader_mutex);
}

RID RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData::get_shader_variant(
	RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderVersion p_version,
	bool p_is_wireframe) const
{
	return RID();
}

void RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData::set_code(
	const String& p_code)
{
}

RendererRD::MaterialStorage::ShaderData* SceneShaderForwardMobile::_create_shader_func()
{
	MutexLock lock(SceneShaderForwardMobile::shader_mutex);
	ShaderData* shader_data = memnew(ShaderData);
	data->shader_list.add(&shader_data->shader_list_element);
	return shader_data;
}

RendererRD::MaterialStorage::MaterialData* SceneShaderForwardMobile::_create_material_func(
	ShaderData* p_shader)
{
	MaterialData* material_data = memnew(MaterialData);
	material_data->shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

/* Scene Shader */

void SceneShaderForwardMobile::initialize(const String& p_defines)
{
	if (!data) {
		data = memnew(Data);
	}
	if (!p_defines.is_empty()) {
		init(p_defines);
	}
}

uint32_t SceneShaderForwardMobile::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	MutexLock lock(SceneShaderForwardMobile::shader_mutex);
	return data->pipeline_compilations[p_source];
}

void SceneShaderForwardMobile::enable_fp32_shader_group()
{
	data->shader.enable_group(SHADER_GROUP_FP32);

	if (is_multiview_shader_group_enabled()) {
		enable_multiview_shader_group();
	}
}

void SceneShaderForwardMobile::enable_fp16_shader_group()
{
	data->shader.enable_group(SHADER_GROUP_FP16);

	if (is_multiview_shader_group_enabled()) {
		enable_multiview_shader_group();
	}
}

void SceneShaderForwardMobile::enable_multiview_shader_group()
{
	if (data->shader.is_group_enabled(SHADER_GROUP_FP32)) {
		data->shader.enable_group(SHADER_GROUP_FP32_MULTIVIEW);
	}

	if (data->shader.is_group_enabled(SHADER_GROUP_FP16)) {
		data->shader.enable_group(SHADER_GROUP_FP16_MULTIVIEW);
	}
}

bool SceneShaderForwardMobile::is_multiview_shader_group_enabled()
{
	return data->shader.is_group_enabled(SHADER_GROUP_FP32_MULTIVIEW) ||
		   data->shader.is_group_enabled(SHADER_GROUP_FP16_MULTIVIEW);
}

void SceneShaderForwardMobile::finalize()
{
	if (!data) {
		return;
	}
	RD::free_rid(data->default_vec4_xform_buffer);
	RD::free_rid(data->shadow_sampler);

	RendererRD::MaterialStorage::shader_free(data->overdraw_material_shader);
	RendererRD::MaterialStorage::shader_free(data->default_shader);
	RendererRD::MaterialStorage::shader_free(data->debug_shadow_splits_material_shader);

	RendererRD::MaterialStorage::material_free(data->overdraw_material);
	RendererRD::MaterialStorage::material_free(data->default_material);
	RendererRD::MaterialStorage::material_free(data->debug_shadow_splits_material);

	memdelete(data);
	data = nullptr;
}

void RendererSceneRenderImplementation::SceneShaderForwardMobile::set_default_specialization(
	const RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderSpecialization&
		p_specialization)
{
}

RID RendererSceneRenderImplementation::SceneShaderForwardMobile::get_default_shader_rd(
	bool p_wireframe)
{
	return RID();
}

void RendererSceneRenderImplementation::SceneShaderForwardMobile::init(const String p_defines)
{
}
