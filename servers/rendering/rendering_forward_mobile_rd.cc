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
	light.param[RSE::LIGHT_PARAM_RANGE] = 5.0;
	light.param[RSE::LIGHT_PARAM_SIZE] = 0.0;
	light.param[RSE::LIGHT_PARAM_ATTENUATION] = 1.0;
	light.param[RSE::LIGHT_PARAM_SPOT_ANGLE] = 45;
	light.param[RSE::LIGHT_PARAM_SPOT_ATTENUATION] = 1.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_MAX_DISTANCE] = 100.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET] = 0.1;
	light.param[RSE::LIGHT_PARAM_SHADOW_SPLIT_2_OFFSET] = 0.2;
	light.param[RSE::LIGHT_PARAM_SHADOW_SPLIT_3_OFFSET] = 0.5;
	light.param[RSE::LIGHT_PARAM_SHADOW_FADE_START] = 0.8;
	light.param[RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS] = 2.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_BIAS] = 0.1;
	light.param[RSE::LIGHT_PARAM_SHADOW_OPACITY] = 1.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_BLUR] = 1.0;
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
					const int split_idx = MIN(limit, j);
					Rect2 atlas_rect = tuple_get<7>(light_instance->shadow_transform[split_idx]);
					Projection correction;
					correction.set_depth_correction(false, true, false);
					Projection matrix =
						correction * tuple_get<0>(light_instance->shadow_transform[split_idx]);
					float split = tuple_get<3>(light_instance->shadow_transform[split_idx]);

					Projection bias;
					bias.set_light_bias();
					Projection rectm;
					rectm.set_light_atlas_rect(atlas_rect);

					Transform3D modelview =
						(inverse_transform * tuple_get<1>(light_instance->shadow_transform[split_idx]))
							.inverse();

					Projection shadow_mtx = rectm * bias * matrix * modelview;
					light_data.shadow_split_offsets[j] = split;
					float bias_scale = tuple_get<4>(light_instance->shadow_transform[split_idx]) *
									   MAX(1.0f, light_data.soft_shadow_scale);
					light_data.shadow_bias[j] =
						light->param[RSE::LIGHT_PARAM_SHADOW_BIAS] / 100.0 * bias_scale;
					light_data.shadow_normal_bias[j] =
						light->param[RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS] *
						tuple_get<5>(light_instance->shadow_transform[split_idx]);
					light_data.shadow_transmittance_bias[j] =
						light->param[RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS] / 100.0 * bias_scale;
					light_data.shadow_z_range[j] =
						tuple_get<2>(light_instance->shadow_transform[split_idx]);
					light_data.shadow_range_begin[j] =
						tuple_get<6>(light_instance->shadow_transform[split_idx]);
					RendererRD::MaterialStorage::store_camera(
						shadow_mtx, light_data.shadow_matrices[j]);

					Vector2 uv_scale = tuple_get<8>(light_instance->shadow_transform[split_idx]);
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
				light_data.shadow_bias *= MAX(1.0f, light_data.soft_shadow_scale);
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

	return MIN(r.size.width, r.size.height);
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

bool RendererRD::LightStorage::has_directional_shadows(unsigned int p_directional_light_count)
{
	if (!directional_lights) {
		return false;
	}
	const unsigned int count = MIN(p_directional_light_count, max_directional_lights);
	for (unsigned int i = 0; i < count; i++) {
		if (directional_lights[i].shadow_opacity > 0.001f) {
			return true;
		}
	}
	return false;
}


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
