/**************************************************************************/
/*  gles3_storage.cc                                                      */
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
#include "drivers/gles3/gles3_rasterizer.hh"

#ifdef GLES3_ENABLED
#include "main/splash.gen.h"

#ifdef GLES3_ENABLED

using namespace GLES3;

// ---------------------------------------------------------------------------
// LightStorage — Light API
// ---------------------------------------------------------------------------

void GLES3::LightStorage::_light_initialize(RID p_light, RSE::LightType p_type)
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
	light.param[RSE::LIGHT_PARAM_SHADOW_OPACITY] = 1.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_BIAS] = 0.1;
	light.param[RSE::LIGHT_PARAM_SHADOW_BLUR] = 1.0;
	light.param[RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE] = 20.0;
	light.param[RSE::LIGHT_PARAM_TRANSMITTANCE_BIAS] = 0.05;
	light.param[RSE::LIGHT_PARAM_INTENSITY] = p_type == RSE::LIGHT_DIRECTIONAL ? 100000.0 : 1000.0;

	light_owner.initialize_rid(p_light, light);
}

RID GLES3::LightStorage::directional_light_allocate() { return light_owner.allocate_rid(); }

void GLES3::LightStorage::directional_light_initialize(RID p_rid)
{
	_light_initialize(p_rid, RSE::LIGHT_DIRECTIONAL);
}

RID GLES3::LightStorage::omni_light_allocate() { return light_owner.allocate_rid(); }

void GLES3::LightStorage::omni_light_initialize(RID p_rid)
{
	_light_initialize(p_rid, RSE::LIGHT_OMNI);
}

RID GLES3::LightStorage::spot_light_allocate() { return light_owner.allocate_rid(); }

void GLES3::LightStorage::spot_light_initialize(RID p_rid)
{
	_light_initialize(p_rid, RSE::LIGHT_SPOT);
}

RID GLES3::LightStorage::area_light_allocate() { return light_owner.allocate_rid(); }

void GLES3::LightStorage::area_light_initialize(RID p_rid)
{
	_light_initialize(p_rid, RSE::LIGHT_AREA);
}

void GLES3::LightStorage::light_free(RID p_rid)
{
	light_set_projector(p_rid, RID()); // clear projector

	// delete the texture
	Light* light = light_owner.get_or_null(p_rid);
	light->dependency.deleted_notify(p_rid);
	light_owner.free(p_rid);
}

void GLES3::LightStorage::light_set_color(RID p_light, const Color& p_color)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->color = p_color;
}

void GLES3::LightStorage::light_set_param(RID p_light, RSE::LightParam p_param, float p_value)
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

void GLES3::LightStorage::light_set_shadow(RID p_light, bool p_enabled)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);
	if (light->type == RSE::LIGHT_AREA) {
		light->shadow = false;
	}
	else {
		light->shadow = p_enabled;
	}

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void GLES3::LightStorage::light_set_projector(RID p_light, RID p_texture)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	if (light->projector == p_texture) {
		return;
	}

	if (light->type != RSE::LIGHT_DIRECTIONAL && light->projector.is_valid()) {
		GLES3::TextureStorage::texture_remove_from_decal_atlas(
			light->projector, light->type == RSE::LIGHT_OMNI);
	}

	light->projector = p_texture;

	if (light->type != RSE::LIGHT_DIRECTIONAL) {
		if (light->projector.is_valid()) {
			GLES3::TextureStorage::texture_add_to_decal_atlas(
				light->projector, light->type == RSE::LIGHT_OMNI);
		}
		light->dependency.changed_notify(
			Dependency::DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR);
	}
}

void GLES3::LightStorage::light_set_negative(RID p_light, bool p_enable)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->negative = p_enable;
}

void GLES3::LightStorage::light_set_cull_mask(RID p_light, uint32_t p_mask)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->cull_mask = p_mask;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_CULL_MASK);
}

void GLES3::LightStorage::light_set_shadow_caster_mask(RID p_light, uint32_t p_caster_mask)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->shadow_caster_mask = p_caster_mask;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

uint32_t GLES3::LightStorage::light_get_shadow_caster_mask(RID p_light)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->shadow_caster_mask;
}

void GLES3::LightStorage::light_set_distance_fade(
	RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->distance_fade = p_enabled;
	light->distance_fade_begin = p_begin;
	light->distance_fade_shadow = p_shadow;
	light->distance_fade_length = p_length;
}

void GLES3::LightStorage::light_set_reverse_cull_face_mode(RID p_light, bool p_enabled)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->reverse_cull = p_enabled;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void GLES3::LightStorage::light_set_bake_mode(RID p_light, RSE::LightBakeMode p_bake_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->bake_mode = p_bake_mode;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void GLES3::LightStorage::light_omni_set_shadow_mode(RID p_light, RSE::LightOmniShadowMode p_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->omni_shadow_mode = p_mode;

	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

RSE::LightOmniShadowMode GLES3::LightStorage::light_omni_get_shadow_mode(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_OMNI_SHADOW_CUBE);
	(void)light;
	return RSE::LIGHT_OMNI_SHADOW_CUBE;
}

void GLES3::LightStorage::light_directional_set_shadow_mode(
	RID p_light, RSE::LightDirectionalShadowMode p_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->directional_shadow_mode = p_mode;
	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

void GLES3::LightStorage::light_directional_set_blend_splits(RID p_light, bool p_enable)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->directional_blend_splits = p_enable;
	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

bool GLES3::LightStorage::light_directional_get_blend_splits(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, false);

	return light->directional_blend_splits;
}

void GLES3::LightStorage::light_directional_set_sky_mode(
	RID p_light, RSE::LightDirectionalSkyMode p_mode)
{
	Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(light);

	light->directional_sky_mode = p_mode;
}

RSE::LightDirectionalSkyMode GLES3::LightStorage::light_directional_get_sky_mode(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_AND_SKY);

	return light->directional_sky_mode;
}

RSE::LightDirectionalShadowMode GLES3::LightStorage::light_directional_get_shadow_mode(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL);

	return light->directional_shadow_mode;
}

void GLES3::LightStorage::light_area_set_size(RID p_light, const Vector2& p_size)
{
	Light* light = light_owner.get_or_null(p_light);
	light->area_size = p_size.maxf(0.0f);
	// The range in which objects are illuminated change, so the z-range of the shadow map needs to
	// adjust accordingly.
	light->version++;
	light->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_LIGHT);
}

Vector2 GLES3::LightStorage::light_area_get_size(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	return light->area_size;
}

void GLES3::LightStorage::light_area_set_normalize_energy(RID p_light, bool p_enabled)
{
	Light* light = light_owner.get_or_null(p_light);
	light->area_normalize_energy = p_enabled;
}

bool GLES3::LightStorage::light_area_get_normalize_energy(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	return light->area_normalize_energy;
}

void GLES3::LightStorage::light_area_set_texture(RID p_light, RID p_texture)
{
	// not implemented
}

RID GLES3::LightStorage::light_area_get_texture(RID p_light)
{
	return RID(); // not implemented
}

RSE::LightBakeMode GLES3::LightStorage::light_get_bake_mode(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, RSE::LIGHT_BAKE_DISABLED);

	return light->bake_mode;
}

uint64_t GLES3::LightStorage::light_get_version(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->version;
}

uint32_t GLES3::LightStorage::light_get_cull_mask(RID p_light)
{
	const Light* light = light_owner.get_or_null(p_light);
	ERR_FAIL_NULL_V(light, 0);

	return light->cull_mask;
}

AABB GLES3::LightStorage::light_get_aabb(RID p_light)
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

// ---------------------------------------------------------------------------
// LightStorage — Light Instance API
// ---------------------------------------------------------------------------

RID GLES3::LightStorage::light_instance_create(RID p_light)
{
	RID li = light_instance_owner.make_rid(LightInstance());

	LightInstance* light_instance = light_instance_owner.get_or_null(li);

	light_instance->self = li;
	light_instance->light = p_light;
	light_instance->light_type = light_get_type(p_light);

	return li;
}

void GLES3::LightStorage::light_instance_free(RID p_light_instance)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	// Remove from shadow atlases.
	for (const RID& E : light_instance->shadow_atlases) {
		ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(E);
		ERR_CONTINUE(!tuple_get<9>(*shadow_atlas).has(p_light_instance));
		uint32_t key = tuple_get<9>(*shadow_atlas)[p_light_instance];
		uint32_t q = (key >> QUADRANT_SHIFT) & 0x3;
		uint32_t s = key & SHADOW_INDEX_MASK;

		tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[q]).write[s]) = RID();

		tuple_get<9>(*shadow_atlas).erase(p_light_instance);
	}

	light_instance_owner.free(p_light_instance);
}

void GLES3::LightStorage::light_instance_set_transform(
	RID p_light_instance, const Transform3D& p_transform)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	light_instance->transform = p_transform;
}

void GLES3::LightStorage::light_instance_set_aabb(RID p_light_instance, const AABB& p_aabb)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	light_instance->aabb = p_aabb;
}

void GLES3::LightStorage::light_instance_set_shadow_transform(RID p_light_instance,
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

void GLES3::LightStorage::light_instance_mark_visible(RID p_light_instance)
{
	LightInstance* light_instance = light_instance_owner.get_or_null(p_light_instance);
	ERR_FAIL_NULL(light_instance);

	light_instance->last_scene_pass = RasterizerSceneGLES3::get_scene_pass();
}

// ---------------------------------------------------------------------------
// LightStorage — Reflection Probe & Atlas API
// ---------------------------------------------------------------------------

RID GLES3::LightStorage::reflection_probe_allocate()
{
	return reflection_probe_owner.allocate_rid();
}

void GLES3::LightStorage::reflection_probe_initialize(RID p_rid)
{
	ReflectionProbe probe;

	reflection_probe_owner.initialize_rid(p_rid, probe);
}

void GLES3::LightStorage::reflection_probe_free(RID p_rid)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_rid);
	reflection_probe->dependency.deleted_notify(p_rid);

	reflection_probe_owner.free(p_rid);
}

void GLES3::LightStorage::reflection_probe_set_update_mode(
	RID p_probe, RSE::ReflectionProbeUpdateMode p_mode)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->update_mode = p_mode;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void GLES3::LightStorage::reflection_probe_set_intensity(RID p_probe, float p_intensity)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->intensity = p_intensity;
}

void GLES3::LightStorage::reflection_probe_set_blend_distance(RID p_probe, float p_blend_distance)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->blend_distance = p_blend_distance;
}

void GLES3::LightStorage::reflection_probe_set_ambient_mode(
	RID p_probe, RSE::ReflectionProbeAmbientMode p_mode)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->ambient_mode = p_mode;
}

void GLES3::LightStorage::reflection_probe_set_ambient_color(RID p_probe, const Color& p_color)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->ambient_color = p_color;
}

void GLES3::LightStorage::reflection_probe_set_ambient_energy(RID p_probe, float p_energy)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->ambient_color_energy = p_energy;
}

void GLES3::LightStorage::reflection_probe_set_max_distance(RID p_probe, float p_distance)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->max_distance = p_distance;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void GLES3::LightStorage::reflection_probe_set_size(RID p_probe, const Vector3& p_size)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->size = p_size;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void GLES3::LightStorage::reflection_probe_set_origin_offset(RID p_probe, const Vector3& p_offset)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->origin_offset = p_offset;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void GLES3::LightStorage::reflection_probe_set_as_interior(RID p_probe, bool p_enable)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->interior = p_enable;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void GLES3::LightStorage::reflection_probe_set_enable_box_projection(RID p_probe, bool p_enable)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->box_projection = p_enable;
}

void GLES3::LightStorage::reflection_probe_set_enable_shadows(RID p_probe, bool p_enable)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->enable_shadows = p_enable;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void GLES3::LightStorage::reflection_probe_set_cull_mask(RID p_probe, uint32_t p_layers)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->cull_mask = p_layers;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void GLES3::LightStorage::reflection_probe_set_reflection_mask(RID p_probe, uint32_t p_layers)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->reflection_mask = p_layers;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

void GLES3::LightStorage::reflection_probe_set_resolution(RID p_probe, int p_resolution)
{
	WARN_PRINT_ONCE("reflection_probe_set_resolution is not available in Godot 4. ReflectionProbe "
					"size is configured in the project settings with the "
					"rendering/reflections/reflection_atlas/reflection_size setting.");
}

AABB GLES3::LightStorage::reflection_probe_get_aabb(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, AABB());

	AABB aabb;
	aabb.position = -reflection_probe->size / 2;
	aabb.size = reflection_probe->size;

	return aabb;
}

RSE::ReflectionProbeUpdateMode GLES3::LightStorage::reflection_probe_get_update_mode(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, RSE::REFLECTION_PROBE_UPDATE_ONCE);

	return reflection_probe->update_mode;
}

uint32_t GLES3::LightStorage::reflection_probe_get_cull_mask(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->cull_mask;
}

uint32_t GLES3::LightStorage::reflection_probe_get_reflection_mask(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0);

	return reflection_probe->reflection_mask;
}

Vector3 GLES3::LightStorage::reflection_probe_get_size(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, Vector3());

	return reflection_probe->size;
}

Vector3 GLES3::LightStorage::reflection_probe_get_origin_offset(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, Vector3());

	return reflection_probe->origin_offset;
}

float GLES3::LightStorage::reflection_probe_get_origin_max_distance(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0.0);

	return reflection_probe->max_distance;
}

bool GLES3::LightStorage::reflection_probe_renders_shadows(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, false);

	return reflection_probe->enable_shadows;
}

void GLES3::LightStorage::reflection_probe_set_mesh_lod_threshold(RID p_probe, float p_ratio)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(reflection_probe);

	reflection_probe->mesh_lod_threshold = p_ratio;
	reflection_probe->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE);
}

float GLES3::LightStorage::reflection_probe_get_mesh_lod_threshold(RID p_probe)
{
	const ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, 0.0);

	return reflection_probe->mesh_lod_threshold;
}

Dependency* GLES3::LightStorage::reflection_probe_get_dependency(RID p_probe)
{
	ReflectionProbe* reflection_probe = reflection_probe_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(reflection_probe, nullptr);

	return &reflection_probe->dependency;
}

/* REFLECTION ATLAS */

RID GLES3::LightStorage::reflection_atlas_create()
{
	ReflectionAtlas ra = make_reflection_atlas();
	return reflection_atlas_owner.make_rid(ra);
}

void GLES3::LightStorage::reflection_atlas_free(RID p_ref_atlas)
{
	reflection_atlas_set_size(p_ref_atlas, 0, 0);

	reflection_atlas_owner.free(p_ref_atlas);
}

int GLES3::LightStorage::reflection_atlas_get_size(RID p_ref_atlas)
{
	ReflectionAtlas* ra = reflection_atlas_owner.get_or_null(p_ref_atlas);
	ERR_FAIL_NULL_V(ra, 0);

	return tuple_get<1>(*ra);
}

void GLES3::LightStorage::reflection_atlas_set_size(
	RID p_ref_atlas, int p_reflection_size, int p_reflection_count)
{
	ReflectionAtlas* ra = reflection_atlas_owner.get_or_null(p_ref_atlas);
	ERR_FAIL_NULL(ra);

	if (tuple_get<1>(*ra) == p_reflection_size && tuple_get<0>(*ra) == p_reflection_count) {
		return; // no changes
	}

	tuple_get<1>(*ra) = p_reflection_size;
	tuple_get<0>(*ra) = p_reflection_count;

	if (tuple_get<4>(*ra) != 0) {
		// clear and invalidate everything
		for (int i = 0; i < tuple_get<5>(*ra).size(); i++) {
			for (int j = 0; j < 7; j++) {
				if (tuple_get<5>(*ra)[i].second[j] != 0) {
					glDeleteFramebuffers(1, &tuple_get<5>(*ra)[i].second[j]);
					tuple_get<5>(*ra).write[i].second[j] = 0;
				}
			}

			GLES3::Utilities::texture_free_data(tuple_get<5>(*ra)[i].first.second.first);
			tuple_get<5>(*ra).write[i].first.second.first = 0;

			GLES3::Utilities::texture_free_data(tuple_get<5>(*ra)[i].first.second.second);
			tuple_get<5>(*ra).write[i].first.second.second = 0;

			if (tuple_get<5>(*ra)[i].first.first.is_null()) {
				continue;
			}
			reflection_probe_release_atlas_index(tuple_get<5>(*ra)[i].first.first);
			// rp->atlasindex clear
		}

		tuple_get<5>(*ra).clear();

		GLES3::Utilities::texture_free_data(tuple_get<4>(*ra));
		tuple_get<4>(*ra) = 0;
	}

	if (tuple_get<6>(*ra).is_valid()) {
		tuple_get<6>(*ra)->free_render_buffer_data();
	}
}

/* REFLECTION PROBE INSTANCE */

RID GLES3::LightStorage::reflection_probe_instance_create(RID p_probe)
{
	ReflectionProbeInstance rpi = make_reflection_probe_instance();
	tuple_get<0>(rpi) = p_probe;

	return reflection_probe_instance_owner.make_rid(rpi);
}

void GLES3::LightStorage::reflection_probe_instance_free(RID p_instance)
{
	reflection_probe_release_atlas_index(p_instance);
	reflection_probe_instance_owner.free(p_instance);
}

void GLES3::LightStorage::reflection_probe_instance_set_transform(
	RID p_instance, const Transform3D& p_transform)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(rpi);

	tuple_get<9>(*rpi) = p_transform;
	tuple_get<3>(*rpi) = true;
}

bool GLES3::LightStorage::reflection_probe_has_atlas_index(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	if (tuple_get<2>(*rpi).is_null()) {
		return false;
	}

	return tuple_get<1>(*rpi) >= 0;
}

void GLES3::LightStorage::reflection_probe_release_atlas_index(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(rpi);

	if (tuple_get<2>(*rpi).is_null()) {
		return; // nothing to release
	}
	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(tuple_get<2>(*rpi));
	ERR_FAIL_NULL(atlas);

	ERR_FAIL_INDEX(tuple_get<1>(*rpi), tuple_get<5>(*atlas).size());
	tuple_get<5>(*atlas).write[tuple_get<1>(*rpi)].first.first = RID();

	if (tuple_get<4>(*rpi)) {
		// We were cancelled mid rendering, trigger refresh.
		tuple_get<4>(*rpi) = false;
		tuple_get<3>(*rpi) = true;
		tuple_get<5>(*rpi) = 0;
	}

	tuple_get<1>(*rpi) = -1;
	tuple_get<2>(*rpi) = RID();
}

bool GLES3::LightStorage::reflection_probe_instance_needs_redraw(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	if (tuple_get<4>(*rpi)) {
		return false;
	}

	if (tuple_get<3>(*rpi)) {
		return true;
	}

	if (reflection_probe_get_update_mode(tuple_get<0>(*rpi)) == RSE::REFLECTION_PROBE_UPDATE_ALWAYS) {
		return true;
	}

	return tuple_get<1>(*rpi) == -1;
}

bool GLES3::LightStorage::reflection_probe_instance_has_reflection(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	return tuple_get<2>(*rpi).is_valid();
}

bool GLES3::LightStorage::reflection_probe_instance_begin_render(
	RID p_instance, RID p_reflection_atlas)
{
	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_reflection_atlas);

	ERR_FAIL_NULL_V(atlas, false);

	ERR_FAIL_COND_V_MSG(
		tuple_get<1>(*atlas) < 4, false, "Attempted to render to a reflection atlas of invalid resolution.");
	ERR_FAIL_COND_V_MSG(
		tuple_get<0>(*atlas) < 1, false, "Attempted to render to a reflection atlas of size < 1.");

	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);

	if (tuple_get<6>(*atlas).is_null()) {
		tuple_get<6>(*atlas).instantiate();
		tuple_get<6>(*atlas)->configure_for_probe(Size2i(tuple_get<1>(*atlas), tuple_get<1>(*atlas)));
	}

	// First we check if our atlas is initialized.

	// Not making an exception for update_mode = REFLECTION_PROBE_UPDATE_ALWAYS, we are using
	// the same render techniques regardless of realtime or update once (for now).

	if (tuple_get<4>(*atlas) == 0) {
		// We need to create our textures
		tuple_get<2>(*atlas) =
			Image::get_image_required_mipmaps(tuple_get<1>(*atlas), tuple_get<1>(*atlas), Image::FORMAT_RGBAH) - 1;
		tuple_get<2>(*atlas) = MIN(tuple_get<2>(*atlas), 8); // No more than 8 please..

		glActiveTexture(GL_TEXTURE0);

		{
			// We create one set of 6 layers for depth, we can reuse this when rendering.
			glGenTextures(1, &tuple_get<4>(*atlas));
			glBindTexture(GL_TEXTURE_2D_ARRAY, tuple_get<4>(*atlas));

			glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT24, tuple_get<1>(*atlas), tuple_get<1>(*atlas), 6,
				0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);

			GLES3::Utilities::texture_allocated_data(
				tuple_get<4>(*atlas), tuple_get<1>(*atlas) * tuple_get<1>(*atlas) * 6 * 3, "Reflection probe atlas (depth)");
		}

		// Make room for our atlas entries
		tuple_get<5>(*atlas).resize(tuple_get<0>(*atlas));

		for (int i = 0; i < tuple_get<0>(*atlas); i++) {
			// Create a cube map for this atlas entry
			GLuint color = 0;
			glGenTextures(1, &color);
			glBindTexture(GL_TEXTURE_CUBE_MAP, color);
			tuple_get<5>(*atlas).write[i].first.second.first = color;

#ifdef GL_API_ENABLED
			if (RasterizerUtilGLES3::is_gles_over_gl()) {
				for (int s = 0; s < 6; s++) {
					glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + s, 0, GL_RGB10_A2, tuple_get<1>(*atlas),
						tuple_get<1>(*atlas), 0, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, nullptr);
				}
				glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
			}
#endif
#ifdef GLES_API_ENABLED
			if (!RasterizerUtilGLES3::is_gles_over_gl()) {
				glTexStorage2D(GL_TEXTURE_CUBE_MAP, tuple_get<2>(*atlas), GL_RGB10_A2, tuple_get<1>(*atlas),
					tuple_get<1>(*atlas));
			}
#endif // GLES_API_ENABLED

			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_BASE_LEVEL, 0);
			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, tuple_get<2>(*atlas) - 1);

			// Setup sizes and calculate how much memory we're using.
			int mipmap_size = tuple_get<1>(*atlas);
			uint32_t data_size = 0;
			for (int m = 0; m < tuple_get<2>(*atlas); m++) {
				tuple_get<3>(*atlas)[m] = mipmap_size;
				data_size += mipmap_size * mipmap_size * 6 * 4;
				mipmap_size = MAX(mipmap_size >> 1, 1);
			}

			GLES3::Utilities::texture_allocated_data(color, data_size,
				String("Reflection probe atlas (") + String::num_int64(i) + String(", color)"));

			// Create a radiance map for this atlas entry
			GLuint radiance = 0;
			glGenTextures(1, &radiance);
			glBindTexture(GL_TEXTURE_CUBE_MAP, radiance);
			tuple_get<5>(*atlas).write[i].first.second.second = radiance;

#ifdef GL_API_ENABLED
			if (RasterizerUtilGLES3::is_gles_over_gl()) {
				for (int s = 0; s < 6; s++) {
					glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + s, 0, GL_RGB10_A2, tuple_get<1>(*atlas),
						tuple_get<1>(*atlas), 0, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, nullptr);
				}
				glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
			}
#endif
#ifdef GLES_API_ENABLED
			if (!RasterizerUtilGLES3::is_gles_over_gl()) {
				glTexStorage2D(GL_TEXTURE_CUBE_MAP, tuple_get<2>(*atlas), GL_RGB10_A2, tuple_get<1>(*atlas),
					tuple_get<1>(*atlas));
			}
#endif // GLES_API_ENABLED

			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_BASE_LEVEL, 0);
			glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, tuple_get<2>(*atlas) - 1);

			// Same data size as our color buffer
			GLES3::Utilities::texture_allocated_data(radiance, data_size,
				String("Reflection probe atlas (") + String::num_int64(i) + String(", radiance)"));

			// Create our framebuffers so we can draw to all sides
			for (int side = 0; side < 6; side++) {
				GLuint fbo = 0;
				glGenFramebuffers(1, &fbo);
				glBindFramebuffer(GL_FRAMEBUFFER, fbo);

				// We use glFramebufferTexture2D for the color buffer as glFramebufferTextureLayer
				// doesn't always work with cubemaps.
				glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
					GL_TEXTURE_CUBE_MAP_POSITIVE_X + side, color, 0);
				glFramebufferTextureLayer(
					GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, tuple_get<4>(*atlas), 0, side);

				// Validate framebuffer
				GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
				if (status != GL_FRAMEBUFFER_COMPLETE) {
					WARN_PRINT("Could not create reflections framebuffer, status: " +
							   GLES3::TextureStorage::get_framebuffer_error(status));
				}

				tuple_get<5>(*atlas).write[i].second[side] = fbo;
			}

			// Create an extra framebuffer for building our radiance
			{
				GLuint fbo = 0;
				glGenFramebuffers(1, &fbo);
				glBindFramebuffer(GL_FRAMEBUFFER, fbo);

				tuple_get<5>(*atlas).write[i].second[6] = fbo;
			}
		}

		glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
		glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
		glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
	}

	// Then we find a free slot for our reflection probe

	if (tuple_get<1>(*rpi) == -1) {
		for (int i = 0; i < tuple_get<5>(*atlas).size(); i++) {
			if (tuple_get<5>(*atlas)[i].first.first.is_null()) {
				tuple_get<1>(*rpi) = i;
				break;
			}
		}
		// find the one used last
		if (tuple_get<1>(*rpi) == -1) {
			// everything is in use, find the one least used via LRU
			uint64_t pass_min = 0;

			for (int i = 0; i < tuple_get<5>(*atlas).size(); i++) {
				ReflectionProbeInstance* rpi2 =
					reflection_probe_instance_owner.get_or_null(tuple_get<5>(*atlas)[i].first.first);
				if (tuple_get<6>(*rpi2) < pass_min) {
					pass_min = tuple_get<6>(*rpi2);
					tuple_get<1>(*rpi) = i;
				}
			}
		}
	}

	if (tuple_get<1>(*rpi) != -1) { // should we fail if this is still -1 ?
		tuple_get<5>(*atlas).write[tuple_get<1>(*rpi)].first.first = p_instance;
	}

	tuple_get<2>(*rpi) = p_reflection_atlas;
	tuple_get<4>(*rpi) = true;
	tuple_get<3>(*rpi) = false;
	tuple_get<5>(*rpi) = 0;

	return true;
}

bool GLES3::LightStorage::reflection_probe_instance_end_render(
	RID p_instance, RID p_reflection_atlas)
{
	return true;
}

Ref<RenderSceneBuffers> GLES3::LightStorage::reflection_probe_atlas_get_render_buffers(
	RID p_reflection_atlas)
{
	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(p_reflection_atlas);
	ERR_FAIL_NULL_V(atlas, Ref<RenderSceneBuffersGLES3>());

	return tuple_get<6>(*atlas);
}

bool GLES3::LightStorage::reflection_probe_instance_postprocess_step(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, false);
	ERR_FAIL_COND_V(!tuple_get<4>(*rpi), false);
	ERR_FAIL_COND_V(tuple_get<2>(*rpi).is_null(), false);

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(tuple_get<2>(*rpi));
	if (!atlas || tuple_get<1>(*rpi) == -1) {
		// does not belong to an atlas anymore, cancel (was removed from atlas or atlas changed
		// while rendering)
		tuple_get<4>(*rpi) = false;
		tuple_get<5>(*rpi) = 0;
		return false;
	}

	if (GLES3::LightStorage::reflection_probe_get_update_mode(tuple_get<0>(*rpi)) ==
		RSE::REFLECTION_PROBE_UPDATE_ALWAYS) {
		// Using real time reflections, all roughness is done in one step
		for (int m = 0; m < tuple_get<2>(*atlas); m++) {
			const GLES3::ReflectionAtlasReflection& reflection =
				tuple_get<5>(*atlas)[tuple_get<1>(*rpi)];
			GLES3::Effects::filter_radiance(reflection.first.second.first, reflection.first.second.second,
				reflection.second[6], tuple_get<1>(*atlas), tuple_get<2>(*atlas), m);
		}

		tuple_get<4>(*rpi) = false;
		tuple_get<5>(*rpi) = 0;
		return true;
	}
	else {
		const GLES3::ReflectionAtlasReflection& reflection = tuple_get<5>(*atlas)[tuple_get<1>(*rpi)];
		GLES3::Effects::filter_radiance(reflection.first.second.first, reflection.first.second.second,
			reflection.second[6], tuple_get<1>(*atlas), tuple_get<2>(*atlas), tuple_get<5>(*rpi));

		tuple_get<5>(*rpi)++;
		if (tuple_get<5>(*rpi) == tuple_get<2>(*atlas)) {
			tuple_get<4>(*rpi) = false;
			tuple_get<5>(*rpi) = 0;
			return true;
		}
	}

	return false;
}

GLuint GLES3::LightStorage::reflection_probe_instance_get_texture(RID p_instance)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, 0);

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(tuple_get<2>(*rpi));
	ERR_FAIL_NULL_V(atlas, 0);
	ERR_FAIL_COND_V(tuple_get<1>(*rpi) < 0, 0);

	return tuple_get<5>(*atlas)[tuple_get<1>(*rpi)].first.second.second;
}

GLuint GLES3::LightStorage::reflection_probe_instance_get_framebuffer(RID p_instance, int p_index)
{
	ReflectionProbeInstance* rpi = reflection_probe_instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(rpi, 0);
	ERR_FAIL_INDEX_V(p_index, 6, 0);

	ReflectionAtlas* atlas = reflection_atlas_owner.get_or_null(tuple_get<2>(*rpi));
	ERR_FAIL_NULL_V(atlas, 0);
	ERR_FAIL_COND_V(tuple_get<1>(*rpi) < 0, 0);

	return tuple_get<5>(*atlas)[tuple_get<1>(*rpi)].second[p_index];
}

// ---------------------------------------------------------------------------
// LightStorage — Lightmap Capture & Instance API
// ---------------------------------------------------------------------------

RID GLES3::LightStorage::lightmap_allocate() { return lightmap_owner.allocate_rid(); }

void GLES3::LightStorage::lightmap_initialize(RID p_rid)
{
	lightmap_owner.initialize_rid(p_rid, Lightmap());
}

void GLES3::LightStorage::lightmap_free(RID p_rid)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(lightmap);
	lightmap->dependency.deleted_notify(p_rid);
	lightmap_owner.free(p_rid);
}

void GLES3::LightStorage::lightmap_set_textures(
	RID p_lightmap, RID p_light, bool p_uses_spherical_haromics)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lightmap);
	lightmap->light_texture = p_light;
	lightmap->uses_spherical_harmonics = p_uses_spherical_haromics;

	Vector3i light_texture_size = GLES3::TextureStorage::texture_get_size(lightmap->light_texture);
	lightmap->light_texture_size = Vector2i(light_texture_size.x, light_texture_size.y);

	GLuint tex = GLES3::TextureStorage::texture_get_texid(lightmap->light_texture);
	glBindTexture(GL_TEXTURE_2D_ARRAY, tex);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

void GLES3::LightStorage::lightmap_set_probe_bounds(RID p_lightmap, const AABB& p_bounds)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lightmap);
	lightmap->bounds = p_bounds;
}

void GLES3::LightStorage::lightmap_set_probe_interior(RID p_lightmap, bool p_interior)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lightmap);
	lightmap->interior = p_interior;
}

void GLES3::LightStorage::lightmap_set_probe_capture_data(RID p_lightmap,
	const PackedVector3Array& p_points, const PackedColorArray& p_point_sh,
	const PackedInt32Array& p_tetrahedra, const PackedInt32Array& p_bsp_tree)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lightmap);

	if (p_points.size()) {
		ERR_FAIL_COND(p_points.size() * 9 != p_point_sh.size());
		ERR_FAIL_COND((p_tetrahedra.size() % 4) != 0);
		ERR_FAIL_COND((p_bsp_tree.size() % 6) != 0);
	}

	lightmap->points = p_points;
	lightmap->point_sh = p_point_sh;
	lightmap->tetrahedra = p_tetrahedra;
	lightmap->bsp_tree = p_bsp_tree;
}

void GLES3::LightStorage::lightmap_set_baked_exposure_normalization(
	RID p_lightmap, float p_exposure)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lightmap);

	lightmap->baked_exposure = p_exposure;
}

PackedVector3Array GLES3::LightStorage::lightmap_get_probe_capture_points(RID p_lightmap)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lightmap, PackedVector3Array());
	return lightmap->points;
}

PackedColorArray GLES3::LightStorage::lightmap_get_probe_capture_sh(RID p_lightmap)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lightmap, PackedColorArray());
	return lightmap->point_sh;
}

PackedInt32Array GLES3::LightStorage::lightmap_get_probe_capture_tetrahedra(RID p_lightmap)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lightmap, PackedInt32Array());
	return lightmap->tetrahedra;
}

PackedInt32Array GLES3::LightStorage::lightmap_get_probe_capture_bsp_tree(RID p_lightmap)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lightmap, PackedInt32Array());
	return lightmap->bsp_tree;
}

AABB GLES3::LightStorage::lightmap_get_aabb(RID p_lightmap)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lightmap, AABB());
	return lightmap->bounds;
}

void GLES3::LightStorage::lightmap_tap_sh_light(RID p_lightmap, const Vector3& p_point, Color* r_sh)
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
		return; // Nothing could be done.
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

bool GLES3::LightStorage::lightmap_is_interior(RID p_lightmap)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lightmap, false);
	return lightmap->interior;
}

void GLES3::LightStorage::lightmap_set_probe_capture_update_speed(float p_speed)
{
	lightmap_probe_capture_update_speed = p_speed;
}

float GLES3::LightStorage::lightmap_get_probe_capture_update_speed()
{
	return lightmap_probe_capture_update_speed;
}

void GLES3::LightStorage::lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lightmap);
	lightmap->shadow_texture = p_shadow;

	GLuint tex = GLES3::TextureStorage::texture_get_texid(lightmap->shadow_texture);
	glBindTexture(GL_TEXTURE_2D_ARRAY, tex);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

RSE::ShadowmaskMode GLES3::LightStorage::lightmap_get_shadowmask_mode(RID p_lightmap)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL_V(lightmap, RSE::SHADOWMASK_MODE_NONE);

	return lightmap->shadowmask_mode;
}

void GLES3::LightStorage::lightmap_set_shadowmask_mode(RID p_lightmap, RSE::ShadowmaskMode p_mode)
{
	Lightmap* lightmap = lightmap_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(lightmap);
	lightmap->shadowmask_mode = p_mode;
}

/* LIGHTMAP INSTANCE */

RID GLES3::LightStorage::lightmap_instance_create(RID p_lightmap)
{
	return lightmap_instance_owner.make_rid(LightmapInstance(p_lightmap, Transform3D()));
}

void GLES3::LightStorage::lightmap_instance_free(RID p_lightmap)
{
	lightmap_instance_owner.free(p_lightmap);
}

void GLES3::LightStorage::lightmap_instance_set_transform(
	RID p_lightmap, const Transform3D& p_transform)
{
	LightmapInstance* li = lightmap_instance_owner.get_or_null(p_lightmap);
	ERR_FAIL_NULL(li);
	li->second = p_transform;
}

// ---------------------------------------------------------------------------
// LightStorage — Shadow Atlas & Directional Shadow API
// ---------------------------------------------------------------------------

RID GLES3::LightStorage::shadow_atlas_create()
{
	return shadow_atlas_owner.make_rid(ShadowAtlas());
}

void GLES3::LightStorage::shadow_atlas_free(RID p_atlas)
{
	shadow_atlas_set_size(p_atlas, 0);
	shadow_atlas_owner.free(p_atlas);
}

void GLES3::LightStorage::shadow_atlas_set_size(RID p_atlas, int p_size, bool p_16_bits)
{
	ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_atlas);
	ERR_FAIL_NULL(shadow_atlas);
	ERR_FAIL_COND(p_size < 0);
	p_size = Math::next_power_of_2((uint32_t)p_size);

	if (p_size == tuple_get<3>(*shadow_atlas) && p_16_bits == tuple_get<4>(*shadow_atlas)) {
		return;
	}

	for (uint32_t i = 0; i < 4; i++) {
		// Clear all subdivisions and free shadows.
		for (uint32_t j = 0; j < tuple_get<2>(tuple_get<0>(*shadow_atlas)[i]).size(); j++) {
			glDeleteTextures(1, &tuple_get<2>(tuple_get<0>(*shadow_atlas)[i])[j]);
			glDeleteFramebuffers(1, &tuple_get<3>(tuple_get<0>(*shadow_atlas)[i])[j]);
		}
		tuple_get<2>(tuple_get<0>(*shadow_atlas)[i]).clear();
		tuple_get<3>(tuple_get<0>(*shadow_atlas)[i]).clear();

		tuple_get<1>(tuple_get<0>(*shadow_atlas)[i]).clear();
		tuple_get<1>(tuple_get<0>(*shadow_atlas)[i]).resize(
			tuple_get<0>(tuple_get<0>(*shadow_atlas)[i]) * tuple_get<0>(tuple_get<0>(*shadow_atlas)[i]));
	}

	// Erase shadow atlas reference from lights.
	for (const KeyValue<RID, uint32_t>& E : tuple_get<9>(*shadow_atlas)) {
		LightInstance* li = light_instance_owner.get_or_null(E.key);
		ERR_CONTINUE(!li);
		li->shadow_atlases.erase(p_atlas);
	}

	if (tuple_get<7>(*shadow_atlas) != 0) {
		glDeleteTextures(1, &tuple_get<7>(*shadow_atlas));
	}

	if (tuple_get<8>(*shadow_atlas) != 0) {
		glDeleteFramebuffers(1, &tuple_get<8>(*shadow_atlas));
	}

	// Clear owners.
	tuple_get<9>(*shadow_atlas).clear();

	tuple_get<3>(*shadow_atlas) = p_size;
	tuple_get<4>(*shadow_atlas) = p_16_bits;
}

void GLES3::LightStorage::shadow_atlas_set_quadrant_subdivision(
	RID p_atlas, int p_quadrant, int p_subdivision)
{
	ShadowAtlas* shadow_atlas = shadow_atlas_owner.get_or_null(p_atlas);
	ERR_FAIL_NULL(shadow_atlas);
	ERR_FAIL_INDEX(p_quadrant, 4);
	ERR_FAIL_INDEX(p_subdivision, 16384);

	uint32_t subdiv = Math::next_power_of_2((uint32_t)p_subdivision);
	if (subdiv & 0xaaaaaaaa) { // sqrt(subdiv) must be integer.
		subdiv <<= 1;
	}

	subdiv = int(Math::sqrt((float)subdiv));

	if (tuple_get<0>(tuple_get<0>(*shadow_atlas)[p_quadrant]) == subdiv) {
		return;
	}

	// Erase all data from quadrant.
	for (int i = 0; i < tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant]).size(); i++) {
		if (tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant])[i]).is_valid()) {
			tuple_get<9>(*shadow_atlas).erase(tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant])[i]));
			LightInstance* li = light_instance_owner.get_or_null(
				tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant])[i]));
			ERR_CONTINUE(!li);
			li->shadow_atlases.erase(p_atlas);
		}
	}

	for (uint32_t j = 0; j < tuple_get<2>(tuple_get<0>(*shadow_atlas)[p_quadrant]).size(); j++) {
		glDeleteTextures(1, &tuple_get<2>(tuple_get<0>(*shadow_atlas)[p_quadrant])[j]);
		glDeleteFramebuffers(1, &tuple_get<3>(tuple_get<0>(*shadow_atlas)[p_quadrant])[j]);
	}

	tuple_get<2>(tuple_get<0>(*shadow_atlas)[p_quadrant]).clear();
	tuple_get<3>(tuple_get<0>(*shadow_atlas)[p_quadrant]).clear();

	tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant]).clear();
	tuple_get<1>(tuple_get<0>(*shadow_atlas)[p_quadrant]).resize(subdiv * subdiv);
	tuple_get<0>(tuple_get<0>(*shadow_atlas)[p_quadrant]) = subdiv;

	// Cache the smallest subdiv (for faster allocation in light update).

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

	// Re-sort the size orders, simple bubblesort for 4 elements.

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

bool GLES3::LightStorage::shadow_atlas_update_light(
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
	int best_size = -1;	  // Best size found.
	int best_subdiv = -1; // Subdiv for the best size.

	// Find the quadrants this fits into, and the best possible size it can fit into.
	for (int i = 0; i < 4; i++) {
		int q = tuple_get<1>(*shadow_atlas)[i];
		int sd = tuple_get<0>(tuple_get<0>(*shadow_atlas)[q]);
		if (sd == 0) {
			continue; // Unused.
		}

		int max_fit = quad_size / sd;

		if (best_size != -1 && max_fit > best_size) {
			break; // Too large.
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

		// Only re-allocate if a better option is available, and enough time has passed.
		should_realloc =
			tuple_get<0>(tuple_get<0>(*shadow_atlas)[old_quadrant]) != (uint32_t)best_subdiv &&
			(tick - tuple_get<4>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant])[old_shadow]) >
				shadow_atlas_realloc_tolerance_msec);
		should_redraw =
			tuple_get<2>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant])[old_shadow]) != p_light_version;

		if (!should_realloc) {
			tuple_get<2>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow]) =
				p_light_version;
			// Already existing, see if it should redraw or it's just OK.
			return should_redraw;
		}

		old_subdivision = tuple_get<0>(tuple_get<0>(*shadow_atlas)[old_quadrant]);
	}

	bool is_omni = li->light_type == RSE::LIGHT_OMNI;
	bool found_shadow = false;
	int new_quadrant = -1;
	int new_shadow = -1;

	found_shadow = _shadow_atlas_find_shadow(shadow_atlas, valid_quadrants, valid_quadrant_count,
		old_subdivision, tick, is_omni, new_quadrant, new_shadow);

	// For new shadows if we found an atlas.
	// Or for existing shadows that found a better atlas.
	if (found_shadow) {
		if (old_quadrant != SHADOW_INVALID) {
			tuple_get<2>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow]) = 0;
			tuple_get<0>(tuple_get<1>(tuple_get<0>(*shadow_atlas)[old_quadrant]).write[old_shadow]) = RID();
		}

		uint32_t new_key = new_quadrant << QUADRANT_SHIFT;
		new_key |= new_shadow;

		RendererShadowAtlasShadow* sh =
			&tuple_get<1>(tuple_get<0>(*shadow_atlas)[new_quadrant]).write[new_shadow];
		_shadow_atlas_invalidate_shadow(sh, p_atlas, shadow_atlas, new_quadrant, new_shadow);

		tuple_get<0>(*sh) = p_light_instance;
		tuple_get<1>(*sh) = is_omni;
		tuple_get<4>(*sh) = tick;
		tuple_get<2>(*sh) = p_light_version;

		li->shadow_atlases.insert(p_atlas);

		// Update it in map.
		tuple_get<9>(*shadow_atlas)[p_light_instance] = new_key;
		// Make it dirty, as it should redraw anyway.
		return true;
	}

	return should_redraw;
}

bool GLES3::LightStorage::_shadow_atlas_find_shadow(ShadowAtlas* shadow_atlas, int* p_in_quadrants,
	int p_quadrant_count, int p_current_subdiv, uint64_t p_tick, bool is_omni, int& r_quadrant,
	int& r_shadow)
{
	for (int i = p_quadrant_count - 1; i >= 0; i--) {
		int qidx = p_in_quadrants[i];

		if (tuple_get<0>(tuple_get<0>(*shadow_atlas)[qidx]) == (uint32_t)p_current_subdiv) {
			return false;
		}

		// Look for an empty space.
		int sc = tuple_get<1>(tuple_get<0>(*shadow_atlas)[qidx]).size();
		const RendererShadowAtlasShadow* sarr = tuple_get<1>(tuple_get<0>(*shadow_atlas)[qidx]).ptr();

		// We have a free space in this quadrant, allocate a texture and use it.
		if (sc > (int)tuple_get<2>(tuple_get<0>(*shadow_atlas)[qidx]).size()) {
			GLuint fbo_id = 0;
			glGenFramebuffers(1, &fbo_id);
			glBindFramebuffer(GL_FRAMEBUFFER, fbo_id);

			GLuint texture_id = 0;
			glGenTextures(1, &texture_id);
			glActiveTexture(GL_TEXTURE0);

			int size = (tuple_get<3>(*shadow_atlas) >> 1) / tuple_get<0>(tuple_get<0>(*shadow_atlas)[qidx]);

			GLenum format = tuple_get<4>(*shadow_atlas) ? GL_DEPTH_COMPONENT16 : GL_DEPTH_COMPONENT24;
			GLenum type = tuple_get<4>(*shadow_atlas) ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT;

			if (is_omni) {
				glBindTexture(GL_TEXTURE_CUBE_MAP, texture_id);
				for (int id = 0; id < 6; id++) {
					glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + id, 0, format, size / 2, size / 2,
						0, GL_DEPTH_COMPONENT, type, nullptr);
				}

				glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

				glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
				glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
				glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

				glTexParameteri(
					GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
				glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_FUNC, GL_GREATER);

				glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
					GL_TEXTURE_CUBE_MAP_POSITIVE_X, texture_id, 0);

#ifdef DEBUG_ENABLED
				GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
				if (status != GL_FRAMEBUFFER_COMPLETE) {
					ERR_PRINT("Could not create omni light shadow framebuffer, status: " +
							  GLES3::TextureStorage::get_framebuffer_error(status));
				}
#endif
				glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
			}
			else {
				glBindTexture(GL_TEXTURE_2D, texture_id);

				glTexImage2D(
					GL_TEXTURE_2D, 0, format, size, size, 0, GL_DEPTH_COMPONENT, type, nullptr);

				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
				glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_GREATER);

				glFramebufferTexture2D(
					GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, texture_id, 0);

				glBindTexture(GL_TEXTURE_2D, 0);
			}
			glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);

			r_quadrant = qidx;
			r_shadow = tuple_get<2>(tuple_get<0>(*shadow_atlas)[qidx]).size();

			tuple_get<2>(tuple_get<0>(*shadow_atlas)[qidx]).push_back(texture_id);
			tuple_get<3>(tuple_get<0>(*shadow_atlas)[qidx]).push_back(fbo_id);

			return true;
		}

		int found_used_idx = -1; // Found existing one, must steal it.
		uint64_t min_pass =
			0; // Pass of the existing one, try to use the least recently used one (LRU fashion).

		for (int j = 0; j < sc; j++) {
			if (tuple_get<1>(sarr[j]) != is_omni) {
				// Existing light instance type doesn't match new light instance type skip.
				continue;
			}

			LightInstance* sli = light_instance_owner.get_or_null(tuple_get<0>(sarr[j]));
			if (!sli) {
				// Found a released light instance.
				found_used_idx = j;
				break;
			}

			if (sli->last_scene_pass != RasterizerSceneGLES3::get_scene_pass()) {
				// Was just allocated, don't kill it so soon, wait a bit.
				if (p_tick - tuple_get<4>(sarr[j]) < shadow_atlas_realloc_tolerance_msec) {
					continue;
				}

				if (found_used_idx == -1 || sli->last_scene_pass < min_pass) {
					found_used_idx = j;
					min_pass = sli->last_scene_pass;
				}
			}
		}

		if (found_used_idx != -1) {
			r_quadrant = qidx;
			r_shadow = found_used_idx;

			return true;
		}
	}

	return false;
}

void GLES3::LightStorage::_shadow_atlas_invalidate_shadow(RendererShadowAtlasShadow* p_shadow,
	RID p_atlas, ShadowAtlas* p_shadow_atlas, uint32_t p_quadrant, uint32_t p_shadow_idx)
{
	if (tuple_get<0>(*p_shadow).is_valid()) {
		LightInstance* sli = light_instance_owner.get_or_null(tuple_get<0>(*p_shadow));

		tuple_get<9>(*p_shadow_atlas).erase(tuple_get<0>(*p_shadow));
		tuple_get<2>(*p_shadow) = 0;
		tuple_get<0>(*p_shadow) = RID();
		sli->shadow_atlases.erase(p_atlas);
	}
}

void GLES3::LightStorage::shadow_atlas_update(RID p_atlas)
{
	// Do nothing as there is no shadow atlas texture.
}

/* DIRECTIONAL SHADOW */

// Create if necessary and clear.
void GLES3::LightStorage::update_directional_shadow_atlas()
{
	if (directional_shadow_depth == 0 && directional_shadow_size > 0) {
		glGenFramebuffers(1, &directional_shadow_fbo);
		glBindFramebuffer(GL_FRAMEBUFFER, directional_shadow_fbo);

		glGenTextures(1, &directional_shadow_depth);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, directional_shadow_depth);

		GLenum format =
			directional_shadow_use_16_bits ? GL_DEPTH_COMPONENT16 : GL_DEPTH_COMPONENT24;
		GLenum type = directional_shadow_use_16_bits ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT;

		glTexImage2D(GL_TEXTURE_2D, 0, format, directional_shadow_size, directional_shadow_size, 0,
			GL_DEPTH_COMPONENT, type, nullptr);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_GREATER);

		glFramebufferTexture2D(
			GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, directional_shadow_depth, 0);
	}
	glUseProgram(0);
	glDepthMask(GL_TRUE);
	glBindFramebuffer(GL_FRAMEBUFFER, directional_shadow_fbo);
	RasterizerUtilGLES3::clear_depth(0.0);
	glClear(GL_DEPTH_BUFFER_BIT);

	glBindTexture(GL_TEXTURE_2D, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
}

void GLES3::LightStorage::directional_shadow_atlas_set_size(int p_size, bool p_16_bits)
{
	p_size = Math::nearest_power_of_2_templated(p_size);

	if (directional_shadow_size == p_size && directional_shadow_use_16_bits == p_16_bits) {
		return;
	}

	directional_shadow_size = p_size;
	directional_shadow_use_16_bits = p_16_bits;

	if (directional_shadow_depth != 0) {
		glDeleteTextures(1, &directional_shadow_depth);
		directional_shadow_depth = 0;
		glDeleteFramebuffers(1, &directional_shadow_fbo);
		directional_shadow_fbo = 0;
	}
}

void GLES3::LightStorage::set_directional_shadow_count(int p_count)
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

Rect2i GLES3::LightStorage::get_directional_shadow_rect()
{
	return _get_directional_shadow_rect(
		directional_shadow_size, directional_shadow_light_count, directional_shadow_current_light);
}

int GLES3::LightStorage::get_directional_light_shadow_size(RID p_light_instance)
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

void GLES3::LightStorage::initialize()
{
	directional_shadow_size = 2048;
	directional_shadow_use_16_bits = true;
}

#endif // !GLES3_ENABLED

// ---------------------------------------------------------------------------
// MaterialStorage — Global Shader Uniforms, Shaders & Materials
// ---------------------------------------------------------------------------

#ifdef GLES3_ENABLED

using namespace GLES3;

_FORCE_INLINE_ static void _fill_std140_ubo_value(
	ShaderLanguage::DataType type, const Vector<ShaderLanguage::Scalar>& value, uint8_t* data)
{
	switch (type) {
	case ShaderLanguage::TYPE_BOOL: {
		uint32_t* gui = (uint32_t*)data;
		gui[0] = value[0].boolean ? 1 : 0;
	} break;
	case ShaderLanguage::TYPE_BVEC2: {
		uint32_t* gui = (uint32_t*)data;
		gui[0] = value[0].boolean ? 1 : 0;
		gui[1] = value[1].boolean ? 1 : 0;

	} break;
	case ShaderLanguage::TYPE_BVEC3: {
		uint32_t* gui = (uint32_t*)data;
		gui[0] = value[0].boolean ? 1 : 0;
		gui[1] = value[1].boolean ? 1 : 0;
		gui[2] = value[2].boolean ? 1 : 0;

	} break;
	case ShaderLanguage::TYPE_BVEC4: {
		uint32_t* gui = (uint32_t*)data;
		gui[0] = value[0].boolean ? 1 : 0;
		gui[1] = value[1].boolean ? 1 : 0;
		gui[2] = value[2].boolean ? 1 : 0;
		gui[3] = value[3].boolean ? 1 : 0;

	} break;
	case ShaderLanguage::TYPE_INT: {
		int32_t* gui = (int32_t*)data;
		gui[0] = value[0].sint;

	} break;
	case ShaderLanguage::TYPE_IVEC2: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 2; i++) {
			gui[i] = value[i].sint;
		}

	} break;
	case ShaderLanguage::TYPE_IVEC3: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 3; i++) {
			gui[i] = value[i].sint;
		}

	} break;
	case ShaderLanguage::TYPE_IVEC4: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 4; i++) {
			gui[i] = value[i].sint;
		}

	} break;
	case ShaderLanguage::TYPE_UINT: {
		uint32_t* gui = (uint32_t*)data;
		gui[0] = value[0].uint;

	} break;
	case ShaderLanguage::TYPE_UVEC2: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 2; i++) {
			gui[i] = value[i].uint;
		}
	} break;
	case ShaderLanguage::TYPE_UVEC3: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 3; i++) {
			gui[i] = value[i].uint;
		}

	} break;
	case ShaderLanguage::TYPE_UVEC4: {
		int32_t* gui = (int32_t*)data;

		for (int i = 0; i < 4; i++) {
			gui[i] = value[i].uint;
		}
	} break;
	case ShaderLanguage::TYPE_FLOAT: {
		float* gui = (float*)data;
		gui[0] = value[0].real;

	} break;
	case ShaderLanguage::TYPE_VEC2: {
		float* gui = (float*)data;

		for (int i = 0; i < 2; i++) {
			gui[i] = value[i].real;
		}

	} break;
	case ShaderLanguage::TYPE_VEC3: {
		float* gui = (float*)data;

		for (int i = 0; i < 3; i++) {
			gui[i] = value[i].real;
		}

	} break;
	case ShaderLanguage::TYPE_VEC4: {
		float* gui = (float*)data;

		for (int i = 0; i < 4; i++) {
			gui[i] = value[i].real;
		}
	} break;
	case ShaderLanguage::TYPE_MAT2: {
		float* gui = (float*)data;

		// in std140 members of mat2 are treated as vec4s
		gui[0] = value[0].real;
		gui[1] = value[1].real;
		gui[2] = 0;
		gui[3] = 0;
		gui[4] = value[2].real;
		gui[5] = value[3].real;
		gui[6] = 0;
		gui[7] = 0;
	} break;
	case ShaderLanguage::TYPE_MAT3: {
		float* gui = (float*)data;

		gui[0] = value[0].real;
		gui[1] = value[1].real;
		gui[2] = value[2].real;
		gui[3] = 0;
		gui[4] = value[3].real;
		gui[5] = value[4].real;
		gui[6] = value[5].real;
		gui[7] = 0;
		gui[8] = value[6].real;
		gui[9] = value[7].real;
		gui[10] = value[8].real;
		gui[11] = 0;
	} break;
	case ShaderLanguage::TYPE_MAT4: {
		float* gui = (float*)data;

		for (int i = 0; i < 16; i++) {
			gui[i] = value[i].real;
		}
	} break;
	default: {
	}
	}
}

_FORCE_INLINE_ static void _fill_std140_ubo_empty(
	ShaderLanguage::DataType type, int p_array_size, uint8_t* data)
{
	if (p_array_size <= 0) {
		p_array_size = 1;
	}

	switch (type) {
	case ShaderLanguage::TYPE_BOOL:
	case ShaderLanguage::TYPE_INT:
	case ShaderLanguage::TYPE_UINT:
	case ShaderLanguage::TYPE_FLOAT: {
		memset(data, 0, 4 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_BVEC2:
	case ShaderLanguage::TYPE_IVEC2:
	case ShaderLanguage::TYPE_UVEC2:
	case ShaderLanguage::TYPE_VEC2: {
		memset(data, 0, 8 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_BVEC3:
	case ShaderLanguage::TYPE_IVEC3:
	case ShaderLanguage::TYPE_UVEC3:
	case ShaderLanguage::TYPE_VEC3: {
		memset(data, 0, 12 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_BVEC4:
	case ShaderLanguage::TYPE_IVEC4:
	case ShaderLanguage::TYPE_UVEC4:
	case ShaderLanguage::TYPE_VEC4: {
		memset(data, 0, 16 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_MAT2: {
		memset(data, 0, 32 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_MAT3: {
		memset(data, 0, 48 * p_array_size);
	} break;
	case ShaderLanguage::TYPE_MAT4: {
		memset(data, 0, 64 * p_array_size);
	} break;

	default: {
	}
	}
}



void ShaderData::set_path_hint(const String& p_hint) { path = p_hint; }

void ShaderData::set_default_texture_parameter(const String& p_name, RID p_texture, int p_index)
{
	if (!p_texture.is_valid()) {
		if (default_texture_params.has(p_name) && default_texture_params[p_name].has(p_index)) {
			default_texture_params[p_name].erase(p_index);

			if (default_texture_params[p_name].is_empty()) {
				default_texture_params.erase(p_name);
			}
		}
	}
	else {
		if (!default_texture_params.has(p_name)) {
			default_texture_params[p_name] = HashMap<int, RID>();
		}
		default_texture_params[p_name][p_index] = p_texture;
	}
}

bool ShaderData::is_parameter_texture(const String& p_param) const
{
	if (!uniforms.has(p_param)) {
		return false;
	}

	return uniforms[p_param].is_texture();
}

// Look up table to translate ShaderLanguage::DataType to GL_TEXTURE_*
static const GLenum target_from_type[ShaderLanguage::TYPE_MAX] = {
	GL_TEXTURE_2D,			  // TYPE_VOID,
	GL_TEXTURE_2D,			  // TYPE_BOOL,
	GL_TEXTURE_2D,			  // TYPE_BVEC2,
	GL_TEXTURE_2D,			  // TYPE_BVEC3,
	GL_TEXTURE_2D,			  // TYPE_BVEC4,
	GL_TEXTURE_2D,			  // TYPE_INT,
	GL_TEXTURE_2D,			  // TYPE_IVEC2,
	GL_TEXTURE_2D,			  // TYPE_IVEC3,
	GL_TEXTURE_2D,			  // TYPE_IVEC4,
	GL_TEXTURE_2D,			  // TYPE_UINT,
	GL_TEXTURE_2D,			  // TYPE_UVEC2,
	GL_TEXTURE_2D,			  // TYPE_UVEC3,
	GL_TEXTURE_2D,			  // TYPE_UVEC4,
	GL_TEXTURE_2D,			  // TYPE_FLOAT,
	GL_TEXTURE_2D,			  // TYPE_VEC2,
	GL_TEXTURE_2D,			  // TYPE_VEC3,
	GL_TEXTURE_2D,			  // TYPE_VEC4,
	GL_TEXTURE_2D,			  // TYPE_MAT2,
	GL_TEXTURE_2D,			  // TYPE_MAT3,
	GL_TEXTURE_2D,			  // TYPE_MAT4,
	GL_TEXTURE_2D,			  // TYPE_SAMPLER2D,
	GL_TEXTURE_2D,			  // TYPE_ISAMPLER2D,
	GL_TEXTURE_2D,			  // TYPE_USAMPLER2D,
	GL_TEXTURE_2D_ARRAY,	  // TYPE_SAMPLER2DARRAY,
	GL_TEXTURE_2D_ARRAY,	  // TYPE_ISAMPLER2DARRAY,
	GL_TEXTURE_2D_ARRAY,	  // TYPE_USAMPLER2DARRAY,
	GL_TEXTURE_3D,			  // TYPE_SAMPLER3D,
	GL_TEXTURE_3D,			  // TYPE_ISAMPLER3D,
	GL_TEXTURE_3D,			  // TYPE_USAMPLER3D,
	GL_TEXTURE_CUBE_MAP,	  // TYPE_SAMPLERCUBE,
	GL_TEXTURE_CUBE_MAP,	  // TYPE_SAMPLERCUBEARRAY,
	_GL_TEXTURE_EXTERNAL_OES, // TYPE_SAMPLEREXT
	GL_TEXTURE_2D,			  // TYPE_STRUCT
};

static const RSE::CanvasItemTextureRepeat repeat_from_uniform[ShaderLanguage::REPEAT_DEFAULT + 1] =
	{
		RSE::CanvasItemTextureRepeat::
			CANVAS_ITEM_TEXTURE_REPEAT_DISABLED, // ShaderLanguage::TextureRepeat::REPEAT_DISABLE,
		RSE::CanvasItemTextureRepeat::
			CANVAS_ITEM_TEXTURE_REPEAT_ENABLED, // ShaderLanguage::TextureRepeat::REPEAT_ENABLE,
		RSE::CanvasItemTextureRepeat::
			CANVAS_ITEM_TEXTURE_REPEAT_ENABLED, // ShaderLanguage::TextureRepeat::REPEAT_DEFAULT,
};

static const RSE::CanvasItemTextureRepeat
	repeat_from_uniform_canvas[ShaderLanguage::REPEAT_DEFAULT + 1] = {
		RSE::CanvasItemTextureRepeat::
			CANVAS_ITEM_TEXTURE_REPEAT_DISABLED, // ShaderLanguage::TextureRepeat::REPEAT_DISABLE,
		RSE::CanvasItemTextureRepeat::
			CANVAS_ITEM_TEXTURE_REPEAT_ENABLED, // ShaderLanguage::TextureRepeat::REPEAT_ENABLE,
		RSE::CanvasItemTextureRepeat::
			CANVAS_ITEM_TEXTURE_REPEAT_DISABLED, // ShaderLanguage::TextureRepeat::REPEAT_DEFAULT,
};

static const RSE::CanvasItemTextureFilter filter_from_uniform[ShaderLanguage::FILTER_DEFAULT +
															  1] = {
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_NEAREST, // ShaderLanguage::TextureFilter::FILTER_NEAREST,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_LINEAR, // ShaderLanguage::TextureFilter::FILTER_LINEAR,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS, // ShaderLanguage::TextureFilter::FILTER_NEAREST_MIPMAP,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, // ShaderLanguage::TextureFilter::FILTER_LINEAR_MIPMAP,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC, // ShaderLanguage::TextureFilter::FILTER_NEAREST_MIPMAP_ANISOTROPIC,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC, // ShaderLanguage::TextureFilter::FILTER_LINEAR_MIPMAP_ANISOTROPIC,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, // ShaderLanguage::TextureFilter::FILTER_DEFAULT,
};

static const RSE::CanvasItemTextureFilter filter_from_uniform_canvas[ShaderLanguage::
																		 FILTER_DEFAULT +
																	 1] = {
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_NEAREST, // ShaderLanguage::TextureFilter::FILTER_NEAREST,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_LINEAR, // ShaderLanguage::TextureFilter::FILTER_LINEAR,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS, // ShaderLanguage::TextureFilter::FILTER_NEAREST_MIPMAP,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS, // ShaderLanguage::TextureFilter::FILTER_LINEAR_MIPMAP,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC, // ShaderLanguage::TextureFilter::FILTER_NEAREST_MIPMAP_ANISOTROPIC,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC, // ShaderLanguage::TextureFilter::FILTER_LINEAR_MIPMAP_ANISOTROPIC,
	RSE::CanvasItemTextureFilter::
		CANVAS_ITEM_TEXTURE_FILTER_LINEAR, // ShaderLanguage::TextureFilter::FILTER_DEFAULT,
};

MaterialData::~MaterialData()
{
	if (global_buffer_E) {
		// unregister global buffers
		MaterialStorage::global_shader_uniforms.materials_using_buffer.erase(global_buffer_E);
	}

	if (global_texture_E) {
		// unregister global textures

		for (const KeyValue<String, uint64_t>& E : used_global_textures) {
			GlobalShaderUniforms::Variable* v =
				MaterialStorage::global_shader_uniforms.variables.getptr(E.key);
			if (v) {
				tuple_get<0>(*v).erase(self);
			}
		}
		// unregister material from those using global textures
		MaterialStorage::global_shader_uniforms.materials_using_texture.erase(global_texture_E);
	}

	if (uniform_buffer) {
		glDeleteBuffers(1, &uniform_buffer);
		uniform_buffer = 0;
	}
}

RID MaterialData::get_default_texture_id(
	ShaderLanguage::DataType p_type, ShaderLanguage::ShaderNode::Uniform::Hint p_hint)
{
	RID gl_texture;

	switch (p_type) {
	case ShaderLanguage::TYPE_ISAMPLER2D:
	case ShaderLanguage::TYPE_USAMPLER2D:
	case ShaderLanguage::TYPE_SAMPLER2D: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_TRANSPARENT);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_ANISOTROPY: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_ANISO);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_NORMAL: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_NORMAL);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_ROUGHNESS_NORMAL: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_NORMAL);
		} break;
		default: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_WHITE);
		} break;
		}
	} break;

	case ShaderLanguage::TYPE_SAMPLERCUBE: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_CUBEMAP_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			gl_texture =
				GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_CUBEMAP_TRANSPARENT);
		} break;
		default: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_CUBEMAP_WHITE);
		} break;
		}
	} break;
	case ShaderLanguage::TYPE_SAMPLERCUBEARRAY: {
		ERR_PRINT_ONCE("Type: SamplerCubeArray is not supported in the Compatibility renderer, "
					   "please use another type.");
	} break;
	case ShaderLanguage::TYPE_SAMPLEREXT: {
		gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_EXT);
	} break;

	case ShaderLanguage::TYPE_ISAMPLER3D:
	case ShaderLanguage::TYPE_USAMPLER3D:
	case ShaderLanguage::TYPE_SAMPLER3D: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_3D_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_3D_TRANSPARENT);
		} break;
		default: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_3D_WHITE);
		} break;
		}
	} break;

	case ShaderLanguage::TYPE_ISAMPLER2DARRAY:
	case ShaderLanguage::TYPE_USAMPLER2DARRAY:
	case ShaderLanguage::TYPE_SAMPLER2DARRAY: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_2D_ARRAY_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			gl_texture =
				GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_2D_ARRAY_TRANSPARENT);
		} break;
		default: {
			gl_texture = GLES3::TextureStorage::texture_gl_get_default(DEFAULT_GL_TEXTURE_2D_ARRAY_WHITE);
		} break;
		}
	} break;

	default: {
	}
	}

	return gl_texture;
}

int32_t GLES3::MaterialStorage::_global_shader_uniform_allocate(uint32_t p_elements)
{
	int32_t idx = 0;
	while (idx + p_elements <= global_shader_uniforms.buffer_size) {
		if (global_shader_uniforms.buffer_usage[idx] == 0) {
			bool valid = true;
			for (uint32_t i = 1; i < p_elements; i++) {
				if (global_shader_uniforms.buffer_usage[idx + i] > 0) {
					valid = false;
					idx += i + global_shader_uniforms.buffer_usage[idx + i];
					break;
				}
			}

			if (!valid) {
				continue; // if not valid, idx is in new position
			}

			return idx;
		}
		else {
			idx += global_shader_uniforms.buffer_usage[idx];
		}
	}

	return -1;
}

void GLES3::MaterialStorage::_global_shader_uniform_mark_buffer_dirty(int32_t p_index, int32_t p_elements)
{
	int32_t prev_chunk = -1;

	for (int32_t i = 0; i < p_elements; i++) {
		int32_t chunk = (p_index + i) / GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE;
		if (chunk != prev_chunk) {
			if (!global_shader_uniforms.buffer_dirty_regions[chunk]) {
				global_shader_uniforms.buffer_dirty_regions[chunk] = true;
				global_shader_uniforms.buffer_dirty_region_count++;
			}
		}

		prev_chunk = chunk;
	}
}

void GLES3::MaterialStorage::global_shader_parameter_remove(const String& p_name)
{
	if (!global_shader_uniforms.variables.has(p_name)) {
		return;
	}
	GlobalShaderUniforms::Variable& gv = global_shader_uniforms.variables[p_name];

	if (tuple_get<2>(gv) >= 0) {
		global_shader_uniforms.buffer_usage[tuple_get<2>(gv)] = 0;
		global_shader_uniforms.must_update_buffer_materials = true;
	}
	else {
		global_shader_uniforms.must_update_texture_materials = true;
	}

	global_shader_uniforms.variables.erase(p_name);
}

Vector<String> GLES3::MaterialStorage::global_shader_parameter_get_list()
{
	if (!Engine::is_editor_hint() &&
		!Engine::is_project_manager_hint()) {
		ERR_FAIL_V_MSG(Vector<String>(), "This function should never be used outside the "
											 "editor, it can severely damage performance.");
	}

	Vector<String> names;
	for (const KeyValue<String, GlobalShaderUniforms::Variable>& E :
		global_shader_uniforms.variables) {
		names.push_back(E.key);
	}
	names.sort();
	return names;
}

RSE::GlobalShaderParameterType GLES3::MaterialStorage::global_shader_parameter_get_type_internal(
	const String& p_name)
{
	if (!global_shader_uniforms.variables.has(p_name)) {
		return RSE::GLOBAL_VAR_TYPE_MAX;
	}

	return tuple_get<1>(global_shader_uniforms.variables[p_name]);
}

RSE::GlobalShaderParameterType GLES3::MaterialStorage::global_shader_parameter_get_type(
	const String& p_name)
{
	if (!Engine::is_editor_hint()) {
		ERR_FAIL_V_MSG(RSE::GLOBAL_VAR_TYPE_MAX, "This function should never be used outside the "
												 "editor, it can severely damage performance.");
	}

	return global_shader_parameter_get_type_internal(p_name);
}

void GLES3::MaterialStorage::global_shader_parameters_clear() { global_shader_uniforms.variables.clear(); }

GLuint GLES3::MaterialStorage::global_shader_parameters_get_uniform_buffer()
{
	return global_shader_uniforms.buffer;
}

int32_t GLES3::MaterialStorage::global_shader_parameters_instance_allocate(RID p_instance)
{
	ERR_FAIL_COND_V(global_shader_uniforms.instance_buffer_pos.has(p_instance), -1);
	int32_t pos = _global_shader_uniform_allocate(ShaderLanguage::MAX_INSTANCE_UNIFORM_INDICES);
	global_shader_uniforms.instance_buffer_pos[p_instance] = pos; // save anyway
	ERR_FAIL_COND_V_MSG(pos < 0, -1,
		vformat("Too many instances using shader instance variables. Consider increasing "
				"rendering/limits/global_shader_variables/buffer_size in the Project Settings. "
				"Maximum items supported by this hardware is: %d.",
			Config::max_uniform_buffer_size / sizeof(GlobalShaderUniforms::Value)));
	global_shader_uniforms.buffer_usage[pos] =
		ShaderLanguage::MAX_INSTANCE_UNIFORM_INDICES;
	return pos;
}

void GLES3::MaterialStorage::global_shader_parameters_instance_free(RID p_instance)
{
	ERR_FAIL_COND(!global_shader_uniforms.instance_buffer_pos.has(p_instance));
	int32_t pos = global_shader_uniforms.instance_buffer_pos[p_instance];
	if (pos >= 0) {
		global_shader_uniforms.buffer_usage[pos] = 0;
	}
	global_shader_uniforms.instance_buffer_pos.erase(p_instance);
}

void GLES3::MaterialStorage::_update_global_shader_uniforms()
{
	if (global_shader_uniforms.buffer_dirty_region_count > 0) {
		uint32_t total_regions = 1 + (global_shader_uniforms.buffer_size /
										 GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE);
		if (total_regions / global_shader_uniforms.buffer_dirty_region_count <= 4) {
			// 25% of regions dirty, just update all buffer
			glBindBuffer(GL_UNIFORM_BUFFER, global_shader_uniforms.buffer);
			glBufferData(GL_UNIFORM_BUFFER,
				sizeof(GlobalShaderUniforms::Value) * global_shader_uniforms.buffer_size,
				global_shader_uniforms.buffer_values, GL_DYNAMIC_DRAW);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
			memset(global_shader_uniforms.buffer_dirty_regions, 0, sizeof(bool) * total_regions);
		}
		else {
			uint32_t region_byte_size = sizeof(GlobalShaderUniforms::Value) *
										GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE;
			glBindBuffer(GL_UNIFORM_BUFFER, global_shader_uniforms.buffer);
			for (uint32_t i = 0; i < total_regions; i++) {
				if (global_shader_uniforms.buffer_dirty_regions[i]) {
					glBufferSubData(GL_UNIFORM_BUFFER, i * region_byte_size, region_byte_size,
						&global_shader_uniforms
							 .buffer_values[i * GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE]);
					global_shader_uniforms.buffer_dirty_regions[i] = false;
				}
			}
			glBindBuffer(GL_UNIFORM_BUFFER, 0);
		}

		global_shader_uniforms.buffer_dirty_region_count = 0;
	}

	if (global_shader_uniforms.must_update_buffer_materials) {
		// only happens in the case of a buffer variable added or removed,
		// so not often.
		for (const RID& E : global_shader_uniforms.materials_using_buffer) {
			Material* material = MaterialStorage::get_material(E);
			ERR_CONTINUE(!material); // wtf

			MaterialStorage::_material_queue_update(material, true, false);
		}

		global_shader_uniforms.must_update_buffer_materials = false;
	}

	if (global_shader_uniforms.must_update_texture_materials) {
		// only happens in the case of a buffer variable added or removed,
		// so not often.
		for (const RID& E : global_shader_uniforms.materials_using_texture) {
			Material* material = MaterialStorage::get_material(E);
			ERR_CONTINUE(!material); // wtf

			MaterialStorage::_material_queue_update(material, false, true);
		}

		global_shader_uniforms.must_update_texture_materials = false;
	}
}

RID GLES3::MaterialStorage::shader_allocate() { return shader_owner.allocate_rid(); }

void GLES3::MaterialStorage::shader_initialize(RID p_rid, bool p_embedded)
{
	Shader shader{};
	tuple_get<0>(shader) = nullptr;
	tuple_get<3>(shader) = RSE::SHADER_MAX;

	shader_owner.initialize_rid(p_rid, shader);
}

void GLES3::MaterialStorage::shader_free(RID p_rid)
{
	GLES3::Shader* shader = shader_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(shader);

	// make material unreference this
	while (tuple_get<5>(*shader).size()) {
		material_set_shader((*tuple_get<5>(*shader).begin())->self, RID());
	}

	// clear data if exists
	memdelete(tuple_get<0>(*shader));
	shader_owner.free(p_rid);
}

void GLES3::MaterialStorage::shader_set_code(RID p_shader, const String& p_code)
{
	GLES3::Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);

	tuple_get<1>(*shader) = p_code;

	String mode_string = ShaderLanguage::get_shader_type(p_code);

	RSE::ShaderMode new_mode;
	if (mode_string == "canvas_item") {
		new_mode = RSE::SHADER_CANVAS_ITEM;
	}
	else if (mode_string == "particles") {
		new_mode = RSE::SHADER_PARTICLES;
	}
	else if (mode_string == "spatial") {
		new_mode = RSE::SHADER_SPATIAL;
	}
	else if (mode_string == "sky") {
		new_mode = RSE::SHADER_SKY;
	}
	else if (mode_string == "texture_blit") {
		new_mode = RSE::SHADER_TEXTURE_BLIT;
	}
	else {
		new_mode = RSE::SHADER_MAX;
		ERR_PRINT("shader type " + mode_string + " not supported in OpenGL renderer");
	}

	if (new_mode != tuple_get<3>(*shader)) {
		if (tuple_get<0>(*shader)) {
			memdelete(tuple_get<0>(*shader));
			tuple_get<0>(*shader) = nullptr;
		}

		for (Material* E : tuple_get<5>(*shader)) {
			Material* material = E;
			material->shader_mode = new_mode;
			if (material->data) {
				memdelete(material->data);
				material->data = nullptr;
			}
		}

		tuple_get<3>(*shader) = new_mode;

		if (new_mode < RSE::SHADER_MAX) {
			tuple_get<0>(*shader) = memnew(ShaderData(new_mode));
		}
		else {
			tuple_get<3>(*shader) = RSE::SHADER_MAX; // invalid
		}

		for (Material* E : tuple_get<5>(*shader)) {
			Material* material = E;
			if (tuple_get<0>(*shader)) {
				material->data = memnew(MaterialData(tuple_get<0>(*shader)));
				material->data->self = material->self;
				material->data->set_next_pass(material->next_pass);
				material->data->set_render_priority(material->priority);
			}
			material->shader_mode = new_mode;
		}

		if (tuple_get<0>(*shader)) {
			for (const KeyValue<String, HashMap<int, RID>>& E :
				tuple_get<4>(*shader)) {
				for (const KeyValue<int, RID>& E2 : E.value) {
					tuple_get<0>(*shader)->set_default_texture_parameter(E.key, E2.value, E2.key);
				}
			}
		}
	}

	if (tuple_get<0>(*shader)) {
		tuple_get<0>(*shader)->set_path_hint(tuple_get<2>(*shader));
		tuple_get<0>(*shader)->set_code(p_code);
	}

	for (Material* E : tuple_get<5>(*shader)) {
		Material* material = E;
		material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
		_material_queue_update(material, true, true);
	}
}

void GLES3::MaterialStorage::shader_set_path_hint(RID p_shader, const String& p_path)
{
	GLES3::Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);

	tuple_get<2>(*shader) = p_path;
	if (tuple_get<0>(*shader)) {
		tuple_get<0>(*shader)->set_path_hint(p_path);
	}
}

String GLES3::MaterialStorage::shader_get_code(RID p_shader)
{
	const GLES3::Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, String());
	return tuple_get<1>(*shader);
}

void GLES3::MaterialStorage::shader_set_default_texture_parameter(
	RID p_shader, const String& p_name, RID p_texture, int p_index)
{
	GLES3::Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);

	if (p_texture.is_valid() && TextureStorage::owns_texture(p_texture)) {
		if (!tuple_get<4>(*shader).has(p_name)) {
			tuple_get<4>(*shader)[p_name] = HashMap<int, RID>();
		}
		tuple_get<4>(*shader)[p_name][p_index] = p_texture;
	}
	else {
		if (tuple_get<4>(*shader).has(p_name) &&
			tuple_get<4>(*shader)[p_name].has(p_index)) {
			tuple_get<4>(*shader)[p_name].erase(p_index);

			if (tuple_get<4>(*shader)[p_name].is_empty()) {
				tuple_get<4>(*shader).erase(p_name);
			}
		}
	}
	if (tuple_get<0>(*shader)) {
		tuple_get<0>(*shader)->set_default_texture_parameter(p_name, p_texture, p_index);
	}
	for (Material* E : tuple_get<5>(*shader)) {
		Material* material = E;
		_material_queue_update(material, false, true);
	}
}

RID GLES3::MaterialStorage::shader_get_default_texture_parameter(
	RID p_shader, const String& p_name, int p_index)
{
	const GLES3::Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, RID());
	if (tuple_get<4>(*shader).has(p_name) &&
		tuple_get<4>(*shader)[p_name].has(p_index)) {
		return tuple_get<4>(*shader)[p_name][p_index];
	}

	return RID();
}

RenderingServerTypes::ShaderNativeSourceCode GLES3::MaterialStorage::shader_get_native_source_code(
	RID p_shader)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, RenderingServerTypes::ShaderNativeSourceCode());
	if (tuple_get<0>(*shader)) {
		return tuple_get<0>(*shader)->get_native_source_code();
	}
	return RenderingServerTypes::ShaderNativeSourceCode();
}

void GLES3::MaterialStorage::_material_queue_update(
	GLES3::Material* material, bool p_uniform, bool p_texture)
{
	material->uniform_dirty = material->uniform_dirty || p_uniform;
	material->texture_dirty = material->texture_dirty || p_texture;

	if (material->update_element.in_list()) {
		return;
	}

	material_update_list.add(&material->update_element);
}

void GLES3::MaterialStorage::_update_queued_materials()
{
	while (material_update_list.first()) {
		Material* material = material_update_list.first()->self();
		material_update_list.remove(&material->update_element);

		if (material->data && material->data->shader_data) {
			ShaderData* sd = material->data->shader_data;
			if (material->uniform_dirty && sd->ubo_size > 0) {
				uint32_t alloc_size = (sd->ubo_size + 15u) & ~15u;
				material->data->ubo_data.resize_initialized(alloc_size);
				memset(material->data->ubo_data.ptrw(), 0, alloc_size);
				uint8_t* ubo_ptr = material->data->ubo_data.ptrw();
				for (const KeyValue<String, ShaderLanguage::ShaderNode::Uniform>& E : sd->uniforms) {
					const ShaderLanguage::ShaderNode::Uniform& u = E.value;
					if (u.order < 0 || u.scope != ShaderLanguage::ShaderNode::Uniform::SCOPE_LOCAL ||
						u.order >= sd->ubo_offsets.size()) {
						continue;
					}
					uint32_t off = sd->ubo_offsets[u.order];
					if (off >= alloc_size) {
						continue;
					}
					if (u.default_value.size()) {
						_fill_std140_ubo_value(u.type, u.default_value, ubo_ptr + off);
					} else {
						_fill_std140_ubo_empty(u.type, u.array_size, ubo_ptr + off);
					}
				}
				if (material->data->uniform_buffer == 0) {
					glGenBuffers(1, &material->data->uniform_buffer);
				}
				glBindBuffer(GL_UNIFORM_BUFFER, material->data->uniform_buffer);
				glBufferData(
					GL_UNIFORM_BUFFER, alloc_size, material->data->ubo_data.ptr(), GL_DYNAMIC_DRAW);
				glBindBuffer(GL_UNIFORM_BUFFER, 0);
			}

			if (material->texture_dirty) {
				material->data->texture_cache.clear();
				for (int i = 0; i < sd->texture_uniforms.size(); i++) {
					const ShaderCompiler::GeneratedCodeTexture& tu = sd->texture_uniforms[i];
					const String& tex_name = tuple_get<0>(tu);
					ShaderLanguage::DataType tex_type = tuple_get<1>(tu);
					ShaderLanguage::ShaderNode::Uniform::Hint tex_hint = tuple_get<2>(tu);
					int count = MAX(1, tuple_get<7>(tu));
					for (int k = 0; k < count; k++) {
						RID tex_rid;
						if (material->shader && tuple_get<4>(*material->shader).has(tex_name) &&
							tuple_get<4>(*material->shader)[tex_name].has(k)) {
							tex_rid = tuple_get<4>(*material->shader)[tex_name][k];
						} else if (sd->default_texture_params.has(tex_name) &&
								   sd->default_texture_params[tex_name].has(k)) {
							tex_rid = sd->default_texture_params[tex_name][k];
						}
						if (tex_rid.is_null()) {
							tex_rid = material->data->get_default_texture_id(tex_type, tex_hint);
						}
						material->data->texture_cache.push_back(tex_rid);
					}
				}
			}
		}

		material->texture_dirty = false;
		material->uniform_dirty = false;
	}
}

RID GLES3::MaterialStorage::material_allocate() { return material_owner.allocate_rid(); }

void GLES3::MaterialStorage::material_initialize(RID p_rid)
{
	material_owner.initialize_rid(p_rid);
	Material* material = material_owner.get_or_null(p_rid);
	material->self = p_rid;
}

void GLES3::MaterialStorage::material_set_shader(RID p_material, RID p_shader)
{
	GLES3::Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);

	if (material->data) {
		memdelete(material->data);
		material->data = nullptr;
	}

	if (material->shader) {
		tuple_get<5>(*material->shader).erase(material);
		material->shader = nullptr;
		material->shader_mode = RSE::SHADER_MAX;
	}

	if (p_shader.is_null()) {
		material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
		material->shader_id = 0;
		return;
	}

	Shader* shader = get_shader(p_shader);
	ERR_FAIL_NULL(shader);
	material->shader = shader;
	material->shader_mode = tuple_get<3>(*shader);
	material->shader_id = p_shader.get_local_index();
	tuple_get<5>(*shader).insert(material);

	if (tuple_get<3>(*shader) == RSE::SHADER_MAX) {
		return;
	}

	ERR_FAIL_NULL(tuple_get<0>(*shader));

	material->data = memnew(MaterialData(tuple_get<0>(*shader)));
	material->data->self = p_material;
	material->data->set_next_pass(material->next_pass);
	material->data->set_render_priority(material->priority);
	if (tuple_get<0>(*shader)->ubo_size > 0) {
		uint32_t alloc_size = (tuple_get<0>(*shader)->ubo_size + 15u) & ~15u;
		material->data->ubo_data.resize_initialized(alloc_size);
		memset(material->data->ubo_data.ptrw(), 0, alloc_size);
		glGenBuffers(1, &material->data->uniform_buffer);
		glBindBuffer(GL_UNIFORM_BUFFER, material->data->uniform_buffer);
		glBufferData(GL_UNIFORM_BUFFER, alloc_size, material->data->ubo_data.ptr(), GL_DYNAMIC_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
	}
	// updating happens later
	material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
	_material_queue_update(material, true, true);
}

void GLES3::MaterialStorage::material_set_param_ubo(
	RID p_material, const uint8_t* p_data, uint32_t p_size)
{
	GLES3::Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	ERR_FAIL_COND(p_data == nullptr || p_size == 0);
	ERR_FAIL_NULL(material->data);

	uint32_t alloc_size = (p_size + 15u) & ~15u;
	if (material->data->shader_data && material->data->shader_data->ubo_size > alloc_size) {
		alloc_size = (material->data->shader_data->ubo_size + 15u) & ~15u;
	}

	if (material->data->ubo_data.size() != (int)alloc_size || material->data->uniform_buffer == 0) {
		if (material->data->uniform_buffer == 0) {
			glGenBuffers(1, &material->data->uniform_buffer);
		}
		material->data->ubo_data.resize_initialized(alloc_size);
		memset(material->data->ubo_data.ptrw(), 0, alloc_size);
		memcpy(material->data->ubo_data.ptrw(), p_data, p_size);
		glBindBuffer(GL_UNIFORM_BUFFER, material->data->uniform_buffer);
		glBufferData(GL_UNIFORM_BUFFER, alloc_size, material->data->ubo_data.ptr(), GL_DYNAMIC_DRAW);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
	} else if (memcmp(material->data->ubo_data.ptr(), p_data, p_size) != 0) {
		memcpy(material->data->ubo_data.ptrw(), p_data, p_size);
		glBindBuffer(GL_UNIFORM_BUFFER, material->data->uniform_buffer);
		glBufferSubData(GL_UNIFORM_BUFFER, 0, p_size, p_data);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
	}
	material->uniform_dirty = false;
}

void GLES3::MaterialStorage::material_set_next_pass(RID p_material, RID p_next_material)
{
	GLES3::Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);

	if (material->next_pass == p_next_material) {
		return;
	}

	material->next_pass = p_next_material;
	if (material->data) {
		material->data->set_next_pass(p_next_material);
	}

	material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
}

void GLES3::MaterialStorage::material_set_render_priority(RID p_material, int priority)
{
	ERR_FAIL_COND(priority < RSE::MATERIAL_RENDER_PRIORITY_MIN);
	ERR_FAIL_COND(priority > RSE::MATERIAL_RENDER_PRIORITY_MAX);

	GLES3::Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	material->priority = priority;
	if (material->data) {
		material->data->set_render_priority(priority);
	}
	material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
}

bool GLES3::MaterialStorage::material_is_animated(RID p_material)
{
	GLES3::Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL_V(material, false);
	if (material->shader && tuple_get<0>(*material->shader)) {
		if (tuple_get<0>(*material->shader)->is_animated()) {
			return true;
		}
		else if (material->next_pass.is_valid()) {
			return material_is_animated(material->next_pass);
		}
	}
	return false; // by default nothing is animated
}

bool GLES3::MaterialStorage::material_casts_shadows(RID p_material)
{
	GLES3::Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL_V(material, true);
	if (material->shader && tuple_get<0>(*material->shader)) {
		if (tuple_get<0>(*material->shader)->casts_shadows()) {
			return true;
		}
		else if (material->next_pass.is_valid()) {
			return material_casts_shadows(material->next_pass);
		}
	}
	return true; // by default everything casts shadows
}

RSE::CullMode GLES3::MaterialStorage::material_get_cull_mode(RID p_material)
{
	const GLES3::Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL_V(material, RSE::CULL_MODE_DISABLED);
	ERR_FAIL_NULL_V(material->shader, RSE::CULL_MODE_DISABLED);
	if (tuple_get<0>(*material->shader) && tuple_get<0>(*material->shader)->mode == RSE::SHADER_SPATIAL) {
		return tuple_get<0>(*material->shader)->cull_mode;
	}
	return RSE::CULL_MODE_DISABLED;
}



void GLES3::MaterialStorage::material_update_dependency(RID p_material, DependencyTracker* p_instance)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	p_instance->update_dependency(&material->dependency);
	if (material->next_pass.is_valid()) {
		material_update_dependency(material->next_pass, p_instance);
	}
}

LocalVector<ShaderGLES3::TextureUniformData> get_texture_uniform_data(
	const Vector<ShaderCompiler::GeneratedCodeTexture>& texture_uniforms)
{
	LocalVector<ShaderGLES3::TextureUniformData> texture_uniform_data;
	for (int i = 0; i < texture_uniforms.size(); i++) {
		int num_textures = tuple_get<7>(texture_uniforms[i]);
		if (num_textures == 0) {
			num_textures = 1;
		}
		texture_uniform_data.push_back({tuple_get<0>(texture_uniforms[i]), num_textures});
	}
	return texture_uniform_data;
}

void ShaderData::_set_code_canvas(const String& p_code)
{
	// Initialize and compile the shader.

	code = p_code;
	valid = false;
	ubo_size = 0;
	uniforms.clear();

	uses_screen_texture = false;
	uses_screen_texture_mipmaps = false;
	uses_sdf = false;
	uses_time = false;
	uses_custom0 = false;
	uses_custom1 = false;

	if (code.is_empty()) {
		return; // Just invalid, but no error.
	}

	ShaderCompiler::GeneratedCode gen_code;

	// Actual enum set further down after compilation.
	int blend_modei = BLEND_MODE_MIX;

	ShaderCompiler::IdentifierActions actions;
	tuple_get<0>(actions)["vertex"] = ShaderCompiler::STAGE_VERTEX;
	tuple_get<0>(actions)["fragment"] = ShaderCompiler::STAGE_FRAGMENT;
	tuple_get<0>(actions)["light"] = ShaderCompiler::STAGE_FRAGMENT;

	tuple_get<1>(actions)["blend_add"] = Pair<int*, int>(&blend_modei, BLEND_MODE_ADD);
	tuple_get<1>(actions)["blend_mix"] = Pair<int*, int>(&blend_modei, BLEND_MODE_MIX);
	tuple_get<1>(actions)["blend_sub"] = Pair<int*, int>(&blend_modei, BLEND_MODE_SUB);
	tuple_get<1>(actions)["blend_mul"] = Pair<int*, int>(&blend_modei, BLEND_MODE_MUL);
	tuple_get<1>(actions)["blend_premul_alpha"] =
		Pair<int*, int>(&blend_modei, BLEND_MODE_PMALPHA);
	tuple_get<1>(actions)["blend_disabled"] =
		Pair<int*, int>(&blend_modei, BLEND_MODE_DISABLED);

	tuple_get<3>(actions)["texture_sdf"] = &uses_sdf;
	tuple_get<3>(actions)["texture_sdf_normal"] = &uses_sdf;
	tuple_get<3>(actions)["TIME"] = &uses_time;
	tuple_get<3>(actions)["CUSTOM0"] = &uses_custom0;
	tuple_get<3>(actions)["CUSTOM1"] = &uses_custom1;

	tuple_get<7>(actions) = &uniforms;
	Error err = tuple_get<5>(*MaterialStorage::shaders).compile(
		RSE::SHADER_CANVAS_ITEM, code, &actions, path, gen_code);
	ERR_FAIL_COND_MSG(err != OK, "Shader compilation failed.");

	if (version.is_null()) {
		version = tuple_get<0>(*MaterialStorage::shaders).version_create();
	}

	blend_mode = BlendMode(blend_modei);
	uses_screen_texture = tuple_get<11>(gen_code);
	uses_screen_texture_mipmaps = tuple_get<10>(gen_code);

	LocalVector<ShaderGLES3::TextureUniformData> texture_uniform_data =
		get_texture_uniform_data(tuple_get<1>(gen_code));

	tuple_get<0>(*MaterialStorage::shaders).version_set_code(version, tuple_get<6>(gen_code),
		tuple_get<4>(gen_code), tuple_get<5>(gen_code)[ShaderCompiler::STAGE_VERTEX],
		tuple_get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], tuple_get<0>(gen_code),
		texture_uniform_data);
	ERR_FAIL_COND(
		!tuple_get<0>(*MaterialStorage::shaders).version_is_valid(version));

	vertex_input_mask =
		RSE::ARRAY_FORMAT_VERTEX | RSE::ARRAY_FORMAT_COLOR | RSE::ARRAY_FORMAT_TEX_UV;
	vertex_input_mask |= uses_custom0 << RSE::ARRAY_CUSTOM0;
	vertex_input_mask |= uses_custom1 << RSE::ARRAY_CUSTOM1;

	ubo_size = tuple_get<3>(gen_code);
	ubo_offsets = tuple_get<2>(gen_code);
	texture_uniforms = tuple_get<1>(gen_code);

	valid = true;
}

static void bind_uniforms_generic(const Vector<RID>& p_textures,
	const Vector<ShaderCompiler::GeneratedCodeTexture>& p_texture_uniforms,
	int texture_offset = 0,
	const RSE::CanvasItemTextureFilter* filter_mapping = filter_from_uniform,
	const RSE::CanvasItemTextureRepeat* repeat_mapping = repeat_from_uniform)
{
	const RID* textures = p_textures.ptr();
	const ShaderCompiler::GeneratedCodeTexture* texture_uniforms = p_texture_uniforms.ptr();
	int texture_uniform_index = 0;
	int texture_uniform_count = 0;
	for (int ti = 0; ti < p_textures.size(); ti++) {
		ERR_FAIL_COND_MSG(texture_uniform_index >= p_texture_uniforms.size(),
			"texture_uniform_index out of bounds");
		GLES3::Texture* texture = GLES3::TextureStorage::get_texture(textures[ti]);
		const ShaderCompiler::GeneratedCodeTexture& texture_uniform =
			texture_uniforms[texture_uniform_index];
		if (texture) {
			glActiveTexture(GL_TEXTURE0 + texture_offset + ti);
			GLenum target = target_from_type[tuple_get<1>(texture_uniform)];
			if (target == _GL_TEXTURE_EXTERNAL_OES && !GLES3::Config::external_texture_supported) {
				target = GL_TEXTURE_2D;
			}
			glBindTexture(target, texture->tex_id);
			if (texture->render_target) {
				texture->render_target->used_in_frame = true;
			}

			texture->gl_set_filter(filter_mapping[int(tuple_get<4>(texture_uniform))]);
			texture->gl_set_repeat(repeat_mapping[int(tuple_get<5>(texture_uniform))]);
		}
		texture_uniform_count++;
		if (texture_uniform_count >= tuple_get<7>(texture_uniform)) {
			texture_uniform_index++;
			texture_uniform_count = 0;
		}
	}
}

void ShaderData::_set_code_sky(const String& p_code)
{
	// Initialize and compile the shader.

	code = p_code;
	valid = false;
	ubo_size = 0;
	uniforms.clear();

	uses_time = false;
	uses_position = false;
	uses_half_res = false;
	uses_quarter_res = false;
	uses_light = false;

	if (code.is_empty()) {
		return; // Just invalid, but no error.
	}

	ShaderCompiler::GeneratedCode gen_code;

	ShaderCompiler::IdentifierActions actions;
	tuple_get<0>(actions)["sky"
] = ShaderCompiler::STAGE_FRAGMENT;

	tuple_get<2>(actions)["use_half_res_pass"] = &uses_half_res;
	tuple_get<2>(actions)["use_quarter_res_pass"] = &uses_quarter_res;

	tuple_get<3>(actions)["TIME"] = &uses_time;
	tuple_get<3>(actions)["POSITION"] = &uses_position;
	tuple_get<3>(actions)["LIGHT0_ENABLED"] = &uses_light;
	tuple_get<3>(actions)["LIGHT0_ENERGY"] = &uses_light;
	tuple_get<3>(actions)["LIGHT0_DIRECTION"] = &uses_light;
	tuple_get<3>(actions)["LIGHT0_COLOR"] = &uses_light;
	tuple_get<3>(actions)["LIGHT0_SIZE"] = &uses_light;
	tuple_get<3>(actions)["LIGHT1_ENABLED"] = &uses_light;
	tuple_get<3>(actions)["LIGHT1_ENERGY"] = &uses_light;
	tuple_get<3>(actions)["LIGHT1_DIRECTION"] = &uses_light;
	tuple_get<3>(actions)["LIGHT1_COLOR"] = &uses_light;
	tuple_get<3>(actions)["LIGHT1_SIZE"] = &uses_light;
	tuple_get<3>(actions)["LIGHT2_ENABLED"] = &uses_light;
	tuple_get<3>(actions)["LIGHT2_ENERGY"] = &uses_light;
	tuple_get<3>(actions)["LIGHT2_DIRECTION"] = &uses_light;
	tuple_get<3>(actions)["LIGHT2_COLOR"] = &uses_light;
	tuple_get<3>(actions)["LIGHT2_SIZE"] = &uses_light;
	tuple_get<3>(actions)["LIGHT3_ENABLED"] = &uses_light;
	tuple_get<3>(actions)["LIGHT3_ENERGY"] = &uses_light;
	tuple_get<3>(actions)["LIGHT3_DIRECTION"] = &uses_light;
	tuple_get<3>(actions)["LIGHT3_COLOR"] = &uses_light;
	tuple_get<3>(actions)["LIGHT3_SIZE"] = &uses_light;

	tuple_get<7>(actions) = &uniforms;

	Error err = tuple_get<8>(*MaterialStorage::shaders).compile(
		RSE::SHADER_SKY, code, &actions, path, gen_code);
	ERR_FAIL_COND_MSG(err != OK, "Shader compilation failed.");

	if (version.is_null()) {
		version = tuple_get<1>(*MaterialStorage::shaders).version_create();
	}

	LocalVector<ShaderGLES3::TextureUniformData> texture_uniform_data =
		get_texture_uniform_data(tuple_get<1>(gen_code));

	tuple_get<1>(*MaterialStorage::shaders).version_set_code(version, tuple_get<6>(gen_code),
		tuple_get<4>(gen_code), tuple_get<5>(gen_code)[ShaderCompiler::STAGE_VERTEX],
		tuple_get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], tuple_get<0>(gen_code),
		texture_uniform_data);
	ERR_FAIL_COND(!tuple_get<1>(*MaterialStorage::shaders).version_is_valid(version));

	ubo_size = tuple_get<3>(gen_code);
	ubo_offsets = tuple_get<2>(gen_code);
	texture_uniforms = tuple_get<1>(gen_code);

	valid = true;
}

void ShaderData::_set_code_scene(const String& p_code)
{
	// Initialize and compile the shader.

	code = p_code;
	valid = false;
	ubo_size = 0;
	uniforms.clear();

	uses_point_size = false;
	uses_alpha = false;
	uses_alpha = false;
	uses_blend_alpha = false;
	uses_depth_prepass_alpha = false;
	uses_discard = false;
	uses_roughness = false;
	uses_normal = false;
	uses_particle_trails = false;
	wireframe = false;

	unshaded = false;
	uses_vertex = false;
	uses_position = false;
	uses_sss = false;
	uses_transmittance = false;
	uses_screen_texture = false;
	uses_screen_texture_mipmaps = false;
	uses_depth_texture = false;
	uses_normal_texture = false;
	uses_bent_normal_texture = false;
	uses_time = false;
	uses_vertex_time = false;
	uses_fragment_time = false;
	writes_modelview_or_projection = false;
	uses_world_coordinates = false;
	uses_tangent = false;
	writes_tangent = false;
	uses_color = false;
	uses_uv = false;
	uses_uv2 = false;
	uses_custom0 = false;
	uses_custom1 = false;
	uses_custom2 = false;
	uses_custom3 = false;
	uses_bones = false;
	uses_weights = false;

	if (code.is_empty()) {
		return; // Just invalid, but no error.
	}

	ShaderCompiler::GeneratedCode gen_code;

	// Actual enums set further down after compilation.
	int blend_modei = BLEND_MODE_MIX;
	int depth_test_disabledi = 0;
	int depth_test_invertedi = 0;
	int alpha_antialiasing_modei = ALPHA_ANTIALIASING_OFF;
	int cull_modei = RSE::CULL_MODE_BACK;
	int depth_drawi = DEPTH_DRAW_OPAQUE;

	int stencil_readi = 0;
	int stencil_writei = 0;
	int stencil_write_depth_faili = 0;
	int stencil_comparei = STENCIL_COMPARE_ALWAYS;
	int stencil_referencei = -1;

	ShaderCompiler::IdentifierActions actions;
	tuple_get<0>(actions)["vertex"] = ShaderCompiler::STAGE_VERTEX;
	tuple_get<0>(actions)["fragment"] = ShaderCompiler::STAGE_FRAGMENT;
	tuple_get<0>(actions)["light"] = ShaderCompiler::STAGE_FRAGMENT;

	tuple_get<1>(actions)["blend_add"] = Pair<int*, int>(&blend_modei, BLEND_MODE_ADD);
	tuple_get<1>(actions)["blend_mix"] = Pair<int*, int>(&blend_modei, BLEND_MODE_MIX);
	tuple_get<1>(actions)["blend_sub"] = Pair<int*, int>(&blend_modei, BLEND_MODE_SUB);
	tuple_get<1>(actions)["blend_mul"] = Pair<int*, int>(&blend_modei, BLEND_MODE_MUL);
	tuple_get<1>(actions)["blend_premul_alpha"] =
		Pair<int*, int>(&blend_modei, BLEND_MODE_PREMULT_ALPHA);

	tuple_get<1>(actions)["alpha_to_coverage"] =
		Pair<int*, int>(&alpha_antialiasing_modei, ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE);
	tuple_get<1>(actions)["alpha_to_coverage_and_one"] =
		Pair<int*, int>(&alpha_antialiasing_modei, ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE);

	tuple_get<1>(actions)["depth_draw_never"] =
		Pair<int*, int>(&depth_drawi, DEPTH_DRAW_DISABLED);
	tuple_get<1>(actions)["depth_draw_opaque"] =
		Pair<int*, int>(&depth_drawi, DEPTH_DRAW_OPAQUE);
	tuple_get<1>(actions)["depth_draw_always"] =
		Pair<int*, int>(&depth_drawi, DEPTH_DRAW_ALWAYS);

	tuple_get<1>(actions)["depth_test_disabled"] = Pair<int*, int>(&depth_test_disabledi, 1);
	tuple_get<1>(actions)["depth_test_inverted"] = Pair<int*, int>(&depth_test_invertedi, 1);

	tuple_get<1>(actions)["cull_disabled"] =
		Pair<int*, int>(&cull_modei, RSE::CULL_MODE_DISABLED);
	tuple_get<1>(actions)["cull_front"] = Pair<int*, int>(&cull_modei, RSE::CULL_MODE_FRONT);
	tuple_get<1>(actions)["cull_back"] = Pair<int*, int>(&cull_modei, RSE::CULL_MODE_BACK);

	tuple_get<2>(actions)["unshaded"] = &unshaded;
	tuple_get<2>(actions)["wireframe"] = &wireframe;
	tuple_get<2>(actions)["particle_trails"] = &uses_particle_trails;
	tuple_get<2>(actions)["world_vertex_coords"] = &uses_world_coordinates;

	tuple_get<3>(actions)["ALPHA"] = &uses_alpha;
	tuple_get<3>(actions)["ALPHA_SCISSOR_THRESHOLD"] = &uses_alpha;
	// Use alpha clip pipeline for alpha hash/dither.
	// This prevents sorting issues inherent to alpha blending and allows such materials to cast
	// shadows.
	tuple_get<3>(actions)["ALPHA_HASH_SCALE"] = &uses_alpha;
	tuple_get<2>(actions)["depth_prepass_alpha"] = &uses_depth_prepass_alpha;

	tuple_get<3>(actions)["SSS_STRENGTH"] = &uses_sss;
	tuple_get<3>(actions)["SSS_TRANSMITTANCE_DEPTH"] = &uses_transmittance;

	tuple_get<3>(actions)["DISCARD"] = &uses_discard;
	tuple_get<3>(actions)["TIME"] = &uses_time;
	tuple_get<3>(actions)["ROUGHNESS"] = &uses_roughness;
	tuple_get<3>(actions)["NORMAL"] = &uses_normal;
	tuple_get<3>(actions)["NORMAL_MAP"] = &uses_normal;
	tuple_get<3>(actions)["BENT_NORMAL_MAP"] = &uses_bent_normal_texture;

	tuple_get<3>(actions)["POINT_SIZE"] = &uses_point_size;
	tuple_get<3>(actions)["POINT_COORD"] = &uses_point_size;

	tuple_get<4>(actions)["MODELVIEW_MATRIX"] = &writes_modelview_or_projection;
	tuple_get<4>(actions)["PROJECTION_MATRIX"] = &writes_modelview_or_projection;
	tuple_get<4>(actions)["VERTEX"] = &uses_vertex;
	tuple_get<4>(actions)["POSITION"] = &uses_position;
	tuple_get<4>(actions)["TANGENT"] = &writes_tangent;
	tuple_get<4>(actions)["BINORMAL"] = &writes_tangent;

	tuple_get<3>(actions)["TANGENT"] = &uses_tangent;
	tuple_get<3>(actions)["BINORMAL"] = &uses_tangent;
	tuple_get<3>(actions)["ANISOTROPY"] = &uses_tangent;
	tuple_get<3>(actions)["ANISOTROPY_FLOW"] = &uses_tangent;
	tuple_get<3>(actions)["COLOR"] = &uses_color;
	tuple_get<3>(actions)["UV"] = &uses_uv;
	tuple_get<3>(actions)["UV2"] = &uses_uv2;
	tuple_get<3>(actions)["CUSTOM0"] = &uses_custom0;
	tuple_get<3>(actions)["CUSTOM1"] = &uses_custom1;
	tuple_get<3>(actions)["CUSTOM2"] = &uses_custom2;
	tuple_get<3>(actions)["CUSTOM3"] = &uses_custom3;
	tuple_get<3>(actions)["BONE_INDICES"] = &uses_bones;
	tuple_get<3>(actions)["BONE_WEIGHTS"] = &uses_weights;

	tuple_get<5>(actions)["read"] = Pair<int*, int>(&stencil_readi, STENCIL_FLAG_READ);
	tuple_get<5>(actions)["write"] = Pair<int*, int>(&stencil_writei, STENCIL_FLAG_WRITE);
	tuple_get<5>(actions)["write_depth_fail"] =
		Pair<int*, int>(&stencil_write_depth_faili, STENCIL_FLAG_WRITE_DEPTH_FAIL);

	tuple_get<5>(actions)["compare_less"] =
		Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_LESS);
	tuple_get<5>(actions)["compare_equal"] =
		Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_EQUAL);
	tuple_get<5>(actions)["compare_less_or_equal"] =
		Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_LESS_OR_EQUAL);
	tuple_get<5>(actions)["compare_greater"] =
		Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_GREATER);
	tuple_get<5>(actions)["compare_not_equal"] =
		Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_NOT_EQUAL);
	tuple_get<5>(actions)["compare_greater_or_equal"] =
		Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_GREATER_OR_EQUAL);
	tuple_get<5>(actions)["compare_always"] =
		Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_ALWAYS);

	tuple_get<6>(actions) = &stencil_referencei;

	tuple_get<7>(actions) = &uniforms;

	Error err = tuple_get<6>(*MaterialStorage::shaders).compile(
		RSE::SHADER_SPATIAL, code, &actions, path, gen_code);
	ERR_FAIL_COND_MSG(err != OK, "Shader compilation failed.");

	if (version.is_null()) {
		version = tuple_get<2>(*MaterialStorage::shaders).version_create();
	}

	blend_mode = BlendMode(blend_modei);
	alpha_antialiasing_mode = AlphaAntiAliasing(alpha_antialiasing_modei);
	depth_draw = DepthDraw(depth_drawi);
	if (depth_test_disabledi) {
		depth_test = DEPTH_TEST_DISABLED;
	}
	else if (depth_test_invertedi) {
		depth_test = DEPTH_TEST_ENABLED_INVERTED;
	}
	else {
		depth_test = DEPTH_TEST_ENABLED;
	}
	cull_mode = RSE::CullMode(cull_modei);

	vertex_input_mask = RSE::ARRAY_FORMAT_VERTEX |
						RSE::ARRAY_FORMAT_NORMAL; // We can always read vertices and normals.
	vertex_input_mask |= uses_tangent << RSE::ARRAY_TANGENT;
	vertex_input_mask |= uses_color << RSE::ARRAY_COLOR;
	vertex_input_mask |= uses_uv << RSE::ARRAY_TEX_UV;
	vertex_input_mask |= uses_uv2 << RSE::ARRAY_TEX_UV2;
	vertex_input_mask |= uses_custom0 << RSE::ARRAY_CUSTOM0;
	vertex_input_mask |= uses_custom1 << RSE::ARRAY_CUSTOM1;
	vertex_input_mask |= uses_custom2 << RSE::ARRAY_CUSTOM2;
	vertex_input_mask |= uses_custom3 << RSE::ARRAY_CUSTOM3;
	vertex_input_mask |= uses_bones << RSE::ARRAY_BONES;
	vertex_input_mask |= uses_weights << RSE::ARRAY_WEIGHTS;

	uses_screen_texture = tuple_get<11>(gen_code);
	uses_screen_texture_mipmaps = tuple_get<10>(gen_code);
	uses_depth_texture = tuple_get<12>(gen_code);
	uses_normal_texture = tuple_get<13>(gen_code);
	uses_vertex_time = tuple_get<9>(gen_code);
	uses_fragment_time = tuple_get<8>(gen_code);

	stencil_enabled = stencil_referencei != -1;
	stencil_flags = stencil_readi | stencil_writei | stencil_write_depth_faili;
	stencil_compare = StencilCompare(stencil_comparei);
	stencil_reference = stencil_referencei;

#ifdef DEBUG_ENABLED
	if (uses_particle_trails) {
		WARN_PRINT_ONCE_ED(
			"Particle trails are only available when using the Forward+ or Mobile renderer.");
	}

	if (uses_sss) {
		WARN_PRINT_ONCE_ED(
			"Subsurface scattering is only available when using the Forward+ renderer.");
	}

	if (uses_transmittance) {
		WARN_PRINT_ONCE_ED("Transmittance is only available when using the Forward+ renderer.");
	}

	if (uses_normal_texture) {
		WARN_PRINT_ONCE_ED("Reading from the normal-roughness texture is only available when using "
						   "the Forward+ or Mobile renderer.");
	}
#endif

	LocalVector<ShaderGLES3::TextureUniformData> texture_uniform_data =
		get_texture_uniform_data(tuple_get<1>(gen_code));

	tuple_get<2>(*MaterialStorage::shaders).version_set_code(version, tuple_get<6>(gen_code),
		tuple_get<4>(gen_code), tuple_get<5>(gen_code)[ShaderCompiler::STAGE_VERTEX],
		tuple_get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], tuple_get<0>(gen_code),
		texture_uniform_data);
	ERR_FAIL_COND(
		!tuple_get<2>(*MaterialStorage::shaders).version_is_valid(version));

	ubo_size = tuple_get<3>(gen_code);
	ubo_offsets = tuple_get<2>(gen_code);
	texture_uniforms = tuple_get<1>(gen_code);

	// If any form of Alpha Antialiasing is enabled, set the blend mode to alpha to coverage.
	if (alpha_antialiasing_mode != ALPHA_ANTIALIASING_OFF) {
		blend_mode = BLEND_MODE_ALPHA_TO_COVERAGE;
	}

	if (blend_mode == BLEND_MODE_ADD || blend_mode == BLEND_MODE_SUB ||
		blend_mode == BLEND_MODE_MUL) {
		uses_blend_alpha = true; // Force alpha used because of blend.
	}

	valid = true;
}

void ShaderData::_set_code_particles(const String& p_code)
{
	// Initialize and compile the shader.

	code = p_code;
	valid = false;
	ubo_size = 0;
	uniforms.clear();

	uses_collision = false;
	uses_time = false;

	if (code.is_empty()) {
		return; // Just invalid, but no error.
	}

	ShaderCompiler::GeneratedCode gen_code;

	ShaderCompiler::IdentifierActions actions;
	tuple_get<0>(actions)["start"] = ShaderCompiler::STAGE_VERTEX;
	tuple_get<0>(actions)["process"] = ShaderCompiler::STAGE_VERTEX;

	tuple_get<3>(actions)["COLLIDED"] = &uses_collision;

	userdata_count = 0;
	for (uint32_t i = 0; i < PARTICLES_MAX_USERDATAS; i++) {
		userdatas_used[i] = false;
		tuple_get<3>(actions)["USERDATA" + itos(i + 1)] = &userdatas_used[i];
	}

	tuple_get<7>(actions) = &uniforms;

	Error err = tuple_get<7>(*MaterialStorage::shaders).compile(
		RSE::SHADER_PARTICLES, code, &actions, path, gen_code);
	ERR_FAIL_COND_MSG(err != OK, "Shader compilation failed.");

	if (version.is_null()) {
		version =
			tuple_get<3>(*MaterialStorage::shaders).version_create();
	}

	for (uint32_t i = 0; i < PARTICLES_MAX_USERDATAS; i++) {
		if (userdatas_used[i]) {
			userdata_count++;
		}
	}

	LocalVector<ShaderGLES3::TextureUniformData> texture_uniform_data =
		get_texture_uniform_data(tuple_get<1>(gen_code));

	tuple_get<3>(*MaterialStorage::shaders).version_set_code(version,
		tuple_get<6>(gen_code), tuple_get<4>(gen_code), tuple_get<5>(gen_code)[ShaderCompiler::STAGE_VERTEX],
		tuple_get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], tuple_get<0>(gen_code),
		texture_uniform_data);
	ERR_FAIL_COND(
		!tuple_get<3>(*MaterialStorage::shaders).version_is_valid(
			version));

	ubo_size = tuple_get<3>(gen_code);
	ubo_offsets = tuple_get<2>(gen_code);
	texture_uniforms = tuple_get<1>(gen_code);

	valid = true;
}

void ShaderData::_set_code_tex_blit(const String& p_code)
{
	// Initialize and compile the shader.

	code = p_code;
	valid = false;
	ubo_size = 0;
	uniforms.clear();

	if (code.is_empty()) {
		return; // Just invalid, but no error.
	}

	ShaderCompiler::GeneratedCode gen_code;

	// Actual enum set further down after compilation.
	int blend_modei = BLEND_MODE_MIX;

	ShaderCompiler::IdentifierActions actions;
	tuple_get<0>(actions)["blit"] = ShaderCompiler::STAGE_FRAGMENT;

	tuple_get<1>(actions)["blend_add"] = Pair<int*, int>(&blend_modei, BLEND_MODE_ADD);
	tuple_get<1>(actions)["blend_mix"] = Pair<int*, int>(&blend_modei, BLEND_MODE_MIX);
	tuple_get<1>(actions)["blend_sub"] = Pair<int*, int>(&blend_modei, BLEND_MODE_SUB);
	tuple_get<1>(actions)["blend_mul"] = Pair<int*, int>(&blend_modei, BLEND_MODE_MUL);
	tuple_get<1>(actions)["blend_disabled"] =
		Pair<int*, int>(&blend_modei, BLEND_MODE_DISABLED);

	tuple_get<7>(actions) = &uniforms;
	Error err = tuple_get<9>(*MaterialStorage::shaders).compile(
		RSE::SHADER_TEXTURE_BLIT, code, &actions, path, gen_code);
	ERR_FAIL_COND_MSG(err != OK, "Shader compilation failed.");

	if (version.is_null()) {
		version = tuple_get<4>(*MaterialStorage::shaders).version_create();
	}

	blend_mode = BlendMode(blend_modei);

	LocalVector<ShaderGLES3::TextureUniformData> texture_uniform_data =
		get_texture_uniform_data(tuple_get<1>(gen_code));

	tuple_get<4>(*MaterialStorage::shaders).version_set_code(version,
		tuple_get<6>(gen_code), tuple_get<4>(gen_code), tuple_get<5>(gen_code)[ShaderCompiler::STAGE_VERTEX],
		tuple_get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], tuple_get<0>(gen_code),
		texture_uniform_data);
	ERR_FAIL_COND(
		!tuple_get<4>(*MaterialStorage::shaders).version_is_valid(version));

	ubo_size = tuple_get<3>(gen_code);
	ubo_offsets = tuple_get<2>(gen_code);
	texture_uniforms = tuple_get<1>(gen_code);
	valid = true;
}

void ShaderData::set_code(const String& p_code)
{
	switch (mode) {
	case RSE::SHADER_CANVAS_ITEM:
		_set_code_canvas(p_code);
		break;
	case RSE::SHADER_SKY:
		_set_code_sky(p_code);
		break;
	case RSE::SHADER_SPATIAL:
		_set_code_scene(p_code);
		break;
	case RSE::SHADER_PARTICLES:
		_set_code_particles(p_code);
		break;
	case RSE::SHADER_TEXTURE_BLIT:
		_set_code_tex_blit(p_code);
		break;
	default:
		break;
	}
}

bool ShaderData::is_animated() const
{
	if (mode == RSE::SHADER_SPATIAL) {
		return (uses_fragment_time && uses_discard) || (uses_vertex_time && uses_vertex);
	}
	return false;
}

bool ShaderData::casts_shadows() const
{
	if (mode != RSE::SHADER_SPATIAL) {
		return false;
	}
	bool has_read_screen_alpha = uses_screen_texture || uses_depth_texture || uses_normal_texture;
	bool has_base_alpha = (uses_alpha && !uses_alpha) || has_read_screen_alpha;
	bool has_alpha = has_base_alpha || uses_blend_alpha;

	return !has_alpha || (uses_depth_prepass_alpha && !(depth_draw == DEPTH_DRAW_DISABLED ||
														  depth_test != DEPTH_TEST_ENABLED));
}

RenderingServerTypes::ShaderNativeSourceCode ShaderData::get_native_source_code() const
{
	switch (mode) {
	case RSE::SHADER_CANVAS_ITEM:
		return tuple_get<0>(*MaterialStorage::shaders).version_get_native_source_code(version);
	case RSE::SHADER_SKY:
		return tuple_get<1>(*MaterialStorage::shaders).version_get_native_source_code(version);
	case RSE::SHADER_SPATIAL:
		return tuple_get<2>(*MaterialStorage::shaders).version_get_native_source_code(version);
	case RSE::SHADER_PARTICLES:
		return tuple_get<3>(*MaterialStorage::shaders).version_get_native_source_code(version);
	case RSE::SHADER_TEXTURE_BLIT:
		return tuple_get<4>(*MaterialStorage::shaders).version_get_native_source_code(version);
	default:
		return RenderingServerTypes::ShaderNativeSourceCode();
	}
}

ShaderData::~ShaderData()
{
	if (!version.is_valid()) {
		return;
	}
	switch (mode) {
	case RSE::SHADER_CANVAS_ITEM:
		tuple_get<0>(*MaterialStorage::shaders).version_free(version);
		break;
	case RSE::SHADER_SKY:
		tuple_get<1>(*MaterialStorage::shaders).version_free(version);
		break;
	case RSE::SHADER_SPATIAL:
		tuple_get<2>(*MaterialStorage::shaders).version_free(version);
		break;
	case RSE::SHADER_PARTICLES:
		tuple_get<3>(*MaterialStorage::shaders).version_free(version);
		break;
	case RSE::SHADER_TEXTURE_BLIT:
		tuple_get<4>(*MaterialStorage::shaders).version_free(version);
		break;
	default:
		break;
	}
}

void MaterialData::set_render_priority(int p_priority)
{
	if (shader_data && shader_data->mode == RSE::SHADER_SPATIAL) {
		priority = p_priority - RSE::MATERIAL_RENDER_PRIORITY_MIN; // 8 bits
	}
}

void MaterialData::set_next_pass(RID p_pass)
{
	if (shader_data && shader_data->mode == RSE::SHADER_SPATIAL) {
		next_pass = p_pass;
	}
}

void MaterialData::bind_uniforms()
{
	if (!shader_data) {
		return;
	}
	switch (shader_data->mode) {
	case RSE::SHADER_CANVAS_ITEM:
		glBindBufferBase(
			GL_UNIFORM_BUFFER, RasterizerCanvasGLES3::MATERIAL_UNIFORM_LOCATION, uniform_buffer);
		bind_uniforms_generic(texture_cache, shader_data->texture_uniforms, 1,
			filter_from_uniform_canvas, repeat_from_uniform_canvas);
		break;
	case RSE::SHADER_SKY:
		glBindBufferBase(GL_UNIFORM_BUFFER, SKY_MATERIAL_UNIFORM_LOCATION, uniform_buffer);
		bind_uniforms_generic(texture_cache, shader_data->texture_uniforms);
		break;
	case RSE::SHADER_SPATIAL:
		glBindBufferBase(GL_UNIFORM_BUFFER, SCENE_MATERIAL_UNIFORM_LOCATION, uniform_buffer);
		bind_uniforms_generic(texture_cache, shader_data->texture_uniforms);
		break;
	case RSE::SHADER_PARTICLES:
		glBindBufferBase(
			GL_UNIFORM_BUFFER, GLES3::PARTICLES_MATERIAL_UNIFORM_LOCATION, uniform_buffer);
		bind_uniforms_generic(texture_cache, shader_data->texture_uniforms, 1);
		break;
	case RSE::SHADER_TEXTURE_BLIT:
		glBindBufferBase(GL_UNIFORM_BUFFER, 0, uniform_buffer);
		bind_uniforms_generic(texture_cache, shader_data->texture_uniforms, 1);
		break;
	default:
		break;
	}
}

void GLES3::MaterialStorage::global_shader_parameters_load_settings(bool p_load_uniforms) {}

void GLES3::MaterialStorage::material_free(RID p_rid)
{
	GLES3::Material* material = material_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(material);

	material_set_shader(p_rid, RID());
	material_set_next_pass(p_rid, RID());

	if (material->update_element.in_list()) {
		material_update_list.remove(&material->update_element);
	}

	material->dependency.deleted_notify(p_rid);
	material_owner.free(p_rid);
}

void GLES3::MaterialStorage::initialize()
{
	shaders = memnew(Shaders);

	static_assert(sizeof(GlobalShaderUniforms::Value) == 16);

	global_shader_uniforms.buffer_size = 256;
	if (global_shader_uniforms.buffer_size * sizeof(GlobalShaderUniforms::Value) >
		uint32_t(Config::max_uniform_buffer_size)) {
		global_shader_uniforms.buffer_size =
			uint32_t(Config::max_uniform_buffer_size) / sizeof(GlobalShaderUniforms::Value);
	}

	global_shader_uniforms.buffer_values =
		memnew_arr(GlobalShaderUniforms::Value, global_shader_uniforms.buffer_size);
	memset(global_shader_uniforms.buffer_values, 0,
		sizeof(GlobalShaderUniforms::Value) * global_shader_uniforms.buffer_size);
	global_shader_uniforms.buffer_usage =
		memnew_arr(uint32_t, global_shader_uniforms.buffer_size);
	memset(global_shader_uniforms.buffer_usage, 0, sizeof(uint32_t) * global_shader_uniforms.buffer_size);
	global_shader_uniforms.buffer_dirty_regions = memnew_arr(bool,
		1 + (global_shader_uniforms.buffer_size / GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE));
	memset(global_shader_uniforms.buffer_dirty_regions, 0,
		sizeof(bool) * (1 + (global_shader_uniforms.buffer_size /
								GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE)));
	glGenBuffers(1, &global_shader_uniforms.buffer);
	glBindBuffer(GL_UNIFORM_BUFFER, global_shader_uniforms.buffer);
	glBufferData(GL_UNIFORM_BUFFER,
		sizeof(GlobalShaderUniforms::Value) * global_shader_uniforms.buffer_size,
		global_shader_uniforms.buffer_values, GL_DYNAMIC_DRAW);
	glBindBuffer(GL_UNIFORM_BUFFER, 0);

	{
		// Setup CanvasItem compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		tuple_get<0>(actions)["VERTEX"] = "vertex";
		tuple_get<0>(actions)["LIGHT_VERTEX"] = "light_vertex";
		tuple_get<0>(actions)["SHADOW_VERTEX"] = "shadow_vertex";
		tuple_get<0>(actions)["UV"] = "uv";
		tuple_get<0>(actions)["POINT_SIZE"] = "point_size";

		tuple_get<0>(actions)["MODEL_MATRIX"] = "model_matrix";
		tuple_get<0>(actions)["CANVAS_MATRIX"] = "canvas_transform";
		tuple_get<0>(actions)["SCREEN_MATRIX"] = "screen_transform";
		tuple_get<0>(actions)["TIME"] = "time";
		tuple_get<0>(actions)["PI"] = String::num(Math::PI);
		tuple_get<0>(actions)["TAU"] = String::num(Math::TAU);
		tuple_get<0>(actions)["E"] = String::num(Math::E);
		tuple_get<0>(actions)["AT_LIGHT_PASS"] = "false";
		tuple_get<0>(actions)["INSTANCE_CUSTOM"] = "instance_custom";

		tuple_get<0>(actions)["COLOR"] = "color";
		tuple_get<0>(actions)["NORMAL"] = "normal";
		tuple_get<0>(actions)["NORMAL_MAP"] = "normal_map";
		tuple_get<0>(actions)["NORMAL_MAP_DEPTH"] = "normal_map_depth";
		tuple_get<0>(actions)["TEXTURE"] = "color_texture";
		tuple_get<0>(actions)["TEXTURE_PIXEL_SIZE"] = "color_texture_pixel_size";
		tuple_get<0>(actions)["NORMAL_TEXTURE"] = "normal_texture";
		tuple_get<0>(actions)["SPECULAR_SHININESS_TEXTURE"] = "specular_texture";
		tuple_get<0>(actions)["SPECULAR_SHININESS"] = "specular_shininess";
		tuple_get<0>(actions)["SCREEN_UV"] = "screen_uv";
		tuple_get<0>(actions)["REGION_RECT"] = "region_rect";
		tuple_get<0>(actions)["SCREEN_PIXEL_SIZE"] = "screen_pixel_size";
		tuple_get<0>(actions)["FRAGCOORD"] = "gl_FragCoord";
		tuple_get<0>(actions)["POINT_COORD"] = "gl_PointCoord";
		tuple_get<0>(actions)["INSTANCE_ID"] = "gl_InstanceID";
		tuple_get<0>(actions)["VERTEX_ID"] = "gl_VertexID";

		tuple_get<0>(actions)["CUSTOM0"] = "custom0";
		tuple_get<0>(actions)["CUSTOM1"] = "custom1";

		tuple_get<0>(actions)["LIGHT_POSITION"] = "light_position";
		tuple_get<0>(actions)["LIGHT_DIRECTION"] = "light_direction";
		tuple_get<0>(actions)["LIGHT_IS_DIRECTIONAL"] = "is_directional";
		tuple_get<0>(actions)["LIGHT_COLOR"] = "light_color";
		tuple_get<0>(actions)["LIGHT_ENERGY"] = "light_energy";
		tuple_get<0>(actions)["LIGHT"] = "light";
		tuple_get<0>(actions)["SHADOW_MODULATE"] = "shadow_modulate";

		tuple_get<0>(actions)["texture_sdf"] = "texture_sdf";
		tuple_get<0>(actions)["texture_sdf_normal"] = "texture_sdf_normal";
		tuple_get<0>(actions)["sdf_to_screen_uv"] = "sdf_to_screen_uv";
		tuple_get<0>(actions)["screen_uv_to_sdf"] = "screen_uv_to_sdf";

		tuple_get<2>(actions)["COLOR"] = "#define COLOR_USED\n";
		tuple_get<2>(actions)["SCREEN_UV"] = "#define SCREEN_UV_USED\n";
		tuple_get<2>(actions)["SCREEN_PIXEL_SIZE"] = "@SCREEN_UV";
		tuple_get<2>(actions)["NORMAL"] = "#define NORMAL_USED\n";
		tuple_get<2>(actions)["NORMAL_MAP"] = "#define NORMAL_MAP_USED\n";
		tuple_get<2>(actions)["SPECULAR_SHININESS"] = "#define SPECULAR_SHININESS_USED\n";
		tuple_get<2>(actions)["CUSTOM0"] = "#define CUSTOM0_USED\n";
		tuple_get<2>(actions)["CUSTOM1"] = "#define CUSTOM1_USED\n";

		tuple_get<1>(actions)["skip_vertex_transform"] = "#define SKIP_TRANSFORM_USED\n";
		tuple_get<1>(actions)["unshaded"] = "#define MODE_UNSHADED\n";
		tuple_get<1>(actions)["light_only"] = "#define MODE_LIGHT_ONLY\n";
		tuple_get<1>(actions)["world_vertex_coords"] = "#define USE_WORLD_VERTEX_COORDS\n";

		tuple_get<9>(actions) = "global_shader_uniforms";
		tuple_get<10>(actions) = "read_draw_data_instance_offset";

		tuple_get<5>(*shaders).initialize(actions);
	}

	{
		// Setup Scene compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		tuple_get<0>(actions)["MODEL_MATRIX"] = "model_matrix";
		tuple_get<0>(actions)["MODEL_NORMAL_MATRIX"] = "model_normal_matrix";
		tuple_get<0>(actions)["VIEW_MATRIX"] = "scene_data_block.data.view_matrix";
		tuple_get<0>(actions)["INV_VIEW_MATRIX"] = "scene_data_block.data.inv_view_matrix";
		tuple_get<0>(actions)["PROJECTION_MATRIX"] = "projection_matrix";
		tuple_get<0>(actions)["INV_PROJECTION_MATRIX"] = "inv_projection_matrix";
		tuple_get<0>(actions)["MODELVIEW_MATRIX"] = "modelview";
		tuple_get<0>(actions)["MODELVIEW_NORMAL_MATRIX"] = "modelview_normal";
		tuple_get<0>(actions)["MAIN_CAM_INV_VIEW_MATRIX"] =
			"scene_data_block.data.main_cam_inv_view_matrix";

		tuple_get<0>(actions)["VERTEX"] = "vertex";
		tuple_get<0>(actions)["NORMAL"] = "normal";
		tuple_get<0>(actions)["TANGENT"] = "tangent";
		tuple_get<0>(actions)["BINORMAL"] = "binormal";
		tuple_get<0>(actions)["POSITION"] = "position";
		tuple_get<0>(actions)["UV"] = "uv_interp";
		tuple_get<0>(actions)["UV2"] = "uv2_interp";
		tuple_get<0>(actions)["COLOR"] = "color_interp";
		tuple_get<0>(actions)["POINT_SIZE"] = "point_size";
		tuple_get<0>(actions)["INSTANCE_ID"] = "gl_InstanceID";
		tuple_get<0>(actions)["VERTEX_ID"] = "gl_VertexID";
		tuple_get<0>(actions)["Z_CLIP_SCALE"] = "z_clip_scale";

		tuple_get<0>(actions)["ALPHA_SCISSOR_THRESHOLD"] = "alpha_scissor_threshold";
		tuple_get<0>(actions)["ALPHA_HASH_SCALE"] = "alpha_hash_scale";
		tuple_get<0>(actions)["ALPHA_ANTIALIASING_EDGE"] = "alpha_antialiasing_edge";
		tuple_get<0>(actions)["ALPHA_TEXTURE_COORDINATE"] = "alpha_texture_coordinate";

		tuple_get<0>(actions)["TIME"] = "scene_data_block.data.time";
		tuple_get<0>(actions)["EXPOSURE"] =
			"(1.0 / scene_data_block.data.emissive_exposure_normalization)";
		tuple_get<0>(actions)["PI"] = String::num(Math::PI);
		tuple_get<0>(actions)["TAU"] = String::num(Math::TAU);
		tuple_get<0>(actions)["E"] = String::num(Math::E);
		tuple_get<0>(actions)["OUTPUT_IS_SRGB"] = "SHADER_IS_SRGB";
		tuple_get<0>(actions)["CLIP_SPACE_FAR"] = "SHADER_SPACE_FAR";
		tuple_get<0>(actions)["IN_SHADOW_PASS"] = "IN_SHADOW_PASS";
		tuple_get<0>(actions)["VIEWPORT_SIZE"] = "scene_data_block.data.viewport_size";

		tuple_get<0>(actions)["FRAGCOORD"] = "gl_FragCoord";
		tuple_get<0>(actions)["FRONT_FACING"] = "gl_FrontFacing";
		tuple_get<0>(actions)["NORMAL_MAP"] = "normal_map";
		tuple_get<0>(actions)["NORMAL_MAP_DEPTH"] = "normal_map_depth";
		tuple_get<0>(actions)["BENT_NORMAL_MAP"] = "bent_normal_map";
		tuple_get<0>(actions)["ALBEDO"] = "albedo";
		tuple_get<0>(actions)["ALPHA"] = "alpha";
		tuple_get<0>(actions)["PREMUL_ALPHA_FACTOR"] = "premul_alpha";
		tuple_get<0>(actions)["METALLIC"] = "metallic";
		tuple_get<0>(actions)["SPECULAR"] = "specular";
		tuple_get<0>(actions)["ROUGHNESS"] = "roughness";
		tuple_get<0>(actions)["RIM"] = "rim";
		tuple_get<0>(actions)["RIM_TINT"] = "rim_tint";
		tuple_get<0>(actions)["CLEARCOAT"] = "clearcoat";
		tuple_get<0>(actions)["CLEARCOAT_ROUGHNESS"] = "clearcoat_roughness";
		tuple_get<0>(actions)["ANISOTROPY"] = "anisotropy";
		tuple_get<0>(actions)["ANISOTROPY_FLOW"] = "anisotropy_flow";
		tuple_get<0>(actions)["SSS_STRENGTH"] = "sss_strength";
		tuple_get<0>(actions)["SSS_TRANSMITTANCE_COLOR"] = "transmittance_color";
		tuple_get<0>(actions)["SSS_TRANSMITTANCE_DEPTH"] = "transmittance_depth";
		tuple_get<0>(actions)["SSS_TRANSMITTANCE_BOOST"] = "transmittance_boost";
		tuple_get<0>(actions)["BACKLIGHT"] = "backlight";
		tuple_get<0>(actions)["AO"] = "ao";
		tuple_get<0>(actions)["AO_LIGHT_AFFECT"] = "ao_light_affect";
		tuple_get<0>(actions)["EMISSION"] = "emission";
		tuple_get<0>(actions)["POINT_COORD"] = "gl_PointCoord";
		tuple_get<0>(actions)["INSTANCE_CUSTOM"] = "instance_custom";
		tuple_get<0>(actions)["SCREEN_UV"] = "screen_uv";
		tuple_get<0>(actions)["DEPTH"] = "gl_FragDepth";
		tuple_get<0>(actions)["FOG"] = "fog";
		tuple_get<0>(actions)["RADIANCE"] = "custom_radiance";
		tuple_get<0>(actions)["IRRADIANCE"] = "custom_irradiance";
		tuple_get<0>(actions)["BONE_INDICES"] = "bone_attrib";
		tuple_get<0>(actions)["BONE_WEIGHTS"] = "weight_attrib";
		tuple_get<0>(actions)["CUSTOM0"] = "custom0_attrib";
		tuple_get<0>(actions)["CUSTOM1"] = "custom1_attrib";
		tuple_get<0>(actions)["CUSTOM2"] = "custom2_attrib";
		tuple_get<0>(actions)["CUSTOM3"] = "custom3_attrib";
		tuple_get<0>(actions)["LIGHT_VERTEX"] = "light_vertex";

		tuple_get<0>(actions)["NODE_POSITION_WORLD"] = "model_matrix[3].xyz";
		tuple_get<0>(actions)["CAMERA_POSITION_WORLD"] = "scene_data_block.data.inv_view_matrix[3].xyz";
		tuple_get<0>(actions)["CAMERA_DIRECTION_WORLD"] = "scene_data_block.data.inv_view_matrix[2].xyz";
		tuple_get<0>(actions)["CAMERA_VISIBLE_LAYERS"] = "scene_data_block.data.camera_visible_layers";
		tuple_get<0>(actions)["NODE_POSITION_VIEW"] =
			"(scene_data_block.data.view_matrix * model_matrix)[3].xyz";

		tuple_get<0>(actions)["IS_MULTIVIEW"] = "OUTPUT_IS_MULTIVIEW";
		tuple_get<0>(actions)["VIEW_INDEX"] = "ViewIndex";
		tuple_get<0>(actions)["VIEW_MONO_LEFT"] = "uint(0)";
		tuple_get<0>(actions)["VIEW_RIGHT"] = "uint(1)";
		tuple_get<0>(actions)["EYE_OFFSET"] = "eye_offset";

		tuple_get<0>(actions)["VIEW"] = "view";
		tuple_get<0>(actions)["SPECULAR_AMOUNT"] = "specular_amount";
		tuple_get<0>(actions)["LIGHT_COLOR"] = "light_color";
		tuple_get<0>(actions)["LIGHT_IS_DIRECTIONAL"] = "is_directional";
		tuple_get<0>(actions)["LIGHT_IS_AREA"] = "is_area";
		tuple_get<0>(actions)["LIGHT_AREA_DIFFUSE_MULTIPLIER"] = "area_diffuse";
		tuple_get<0>(actions)["LIGHT_AREA_SPECULAR_MULTIPLIER"] = "area_specular";
		tuple_get<0>(actions)["LIGHT"] = "light";
		tuple_get<0>(actions)["ATTENUATION"] = "attenuation";
		tuple_get<0>(actions)["DIFFUSE_LIGHT"] = "diffuse_light";
		tuple_get<0>(actions)["SPECULAR_LIGHT"] = "specular_light";

		tuple_get<2>(actions)["NORMAL"] = "#define NORMAL_USED\n";
		tuple_get<2>(actions)["TANGENT"] = "#define TANGENT_USED\n";
		tuple_get<2>(actions)["BINORMAL"] = "@TANGENT";
		tuple_get<2>(actions)["RIM"] = "#define LIGHT_RIM_USED\n";
		tuple_get<2>(actions)["RIM_TINT"] = "@RIM";
		tuple_get<2>(actions)["CLEARCOAT"] = "#define LIGHT_CLEARCOAT_USED\n";
		tuple_get<2>(actions)["CLEARCOAT_ROUGHNESS"] = "@CLEARCOAT";
		tuple_get<2>(actions)["ANISOTROPY"] = "#define LIGHT_ANISOTROPY_USED\n";
		tuple_get<2>(actions)["ANISOTROPY_FLOW"] = "@ANISOTROPY";
		tuple_get<2>(actions)["AO"] = "#define AO_USED\n";
		tuple_get<2>(actions)["AO_LIGHT_AFFECT"] = "#define AO_USED\n";
		tuple_get<2>(actions)["UV"] = "#define UV_USED\n";
		tuple_get<2>(actions)["UV2"] = "#define UV2_USED\n";
		tuple_get<2>(actions)["BONE_INDICES"] = "#define BONES_USED\n";
		tuple_get<2>(actions)["BONE_WEIGHTS"] = "#define WEIGHTS_USED\n";
		tuple_get<2>(actions)["CUSTOM0"] = "#define CUSTOM0_USED\n";
		tuple_get<2>(actions)["CUSTOM1"] = "#define CUSTOM1_USED\n";
		tuple_get<2>(actions)["CUSTOM2"] = "#define CUSTOM2_USED\n";
		tuple_get<2>(actions)["CUSTOM3"] = "#define CUSTOM3_USED\n";
		tuple_get<2>(actions)["NORMAL_MAP"] = "#define NORMAL_MAP_USED\n";
		tuple_get<2>(actions)["NORMAL_MAP_DEPTH"] = "@NORMAL_MAP";
		tuple_get<2>(actions)["BENT_NORMAL_MAP"] = "#define BENT_NORMAL_MAP_USED\n";
		tuple_get<2>(actions)["COLOR"] = "#define COLOR_USED\n";
		tuple_get<2>(actions)["INSTANCE_CUSTOM"] = "#define ENABLE_INSTANCE_CUSTOM\n";
		tuple_get<2>(actions)["POSITION"] = "#define OVERRIDE_POSITION\n";
		tuple_get<2>(actions)["LIGHT_VERTEX"] = "#define LIGHT_VERTEX_USED\n";
		tuple_get<2>(actions)["Z_CLIP_SCALE"] = "#define Z_CLIP_SCALE_USED\n";
		tuple_get<2>(actions)["LIGHT_AREA_DIFFUSE_MULTIPLIER"] = "#define AREA_LIGHT_CODE_USED\n";
		tuple_get<2>(actions)["LIGHT_AREA_SPECULAR_MULTIPLIER"] = "@LIGHT_AREA_DIFFUSE_MULTIPLIER";
		tuple_get<2>(actions)["LIGHT_IS_AREA"] = "@LIGHT_AREA_DIFFUSE_MULTIPLIER";

		tuple_get<2>(actions)["ALPHA_SCISSOR_THRESHOLD"] = "#define ALPHA_SCISSOR_USED\n";
		tuple_get<2>(actions)["ALPHA_HASH_SCALE"] = "#define ALPHA_HASH_USED\n";
		tuple_get<2>(actions)["ALPHA_ANTIALIASING_EDGE"] = "#define ALPHA_ANTIALIASING_EDGE_USED\n";
		tuple_get<2>(actions)["ALPHA_TEXTURE_COORDINATE"] = "@ALPHA_ANTIALIASING_EDGE";
		tuple_get<2>(actions)["PREMULT_ALPHA_FACTOR"] = "#define PREMULT_ALPHA_USED";

		tuple_get<2>(actions)["SSS_STRENGTH"] = "#define ENABLE_SSS\n";
		tuple_get<2>(actions)["SSS_TRANSMITTANCE_DEPTH"] = "#define ENABLE_TRANSMITTANCE\n";
		tuple_get<2>(actions)["BACKLIGHT"] = "#define LIGHT_BACKLIGHT_USED\n";
		tuple_get<2>(actions)["SCREEN_UV"] = "#define SCREEN_UV_USED\n";

		tuple_get<2>(actions)["FOG"] = "#define CUSTOM_FOG_USED\n";
		tuple_get<2>(actions)["RADIANCE"] = "#define CUSTOM_RADIANCE_USED\n";
		tuple_get<2>(actions)["IRRADIANCE"] = "#define CUSTOM_IRRADIANCE_USED\n";

		tuple_get<1>(actions)["skip_vertex_transform"] = "#define SKIP_TRANSFORM_USED\n";
		tuple_get<1>(actions)["world_vertex_coords"] = "#define VERTEX_WORLD_COORDS_USED\n";
		tuple_get<1>(actions)["ensure_correct_normals"] = "#define ENSURE_CORRECT_NORMALS\n";
		tuple_get<1>(actions)["cull_front"] = "#define DO_SIDE_CHECK\n";
		tuple_get<1>(actions)["cull_disabled"] = "#define DO_SIDE_CHECK\n";
		tuple_get<1>(actions)["particle_trails"] = "#define USE_PARTICLE_TRAILS\n";
		tuple_get<1>(actions)["depth_prepass_alpha"] = "#define USE_OPAQUE_PREPASS\n";

		tuple_get<1>(actions)["diffuse_burley"] = "#define DIFFUSE_BURLEY\n";
		tuple_get<1>(actions)["diffuse_lambert_wrap"] = "#define DIFFUSE_LAMBERT_WRAP\n";
		tuple_get<1>(actions)["diffuse_toon"] = "#define DIFFUSE_TOON\n";

		tuple_get<1>(actions)["sss_mode_skin"] = "#define SSS_MODE_SKIN\n";

		tuple_get<1>(actions)["specular_schlick_ggx"] = "#define SPECULAR_SCHLICK_GGX\n";
		tuple_get<1>(actions)["specular_toon"] = "#define SPECULAR_TOON\n";
		tuple_get<1>(actions)["specular_disabled"] = "#define SPECULAR_DISABLED\n";
		tuple_get<1>(actions)["shadows_disabled"] = "#define SHADOWS_DISABLED\n";
		tuple_get<1>(actions)["ambient_light_disabled"] = "#define AMBIENT_LIGHT_DISABLED\n";
		tuple_get<1>(actions)["shadow_to_opacity"] = "#define USE_SHADOW_TO_OPACITY\n";
		tuple_get<1>(actions)["unshaded"] = "#define MODE_UNSHADED\n";
		if (!GLES3::Config::force_vertex_shading) {
			tuple_get<1>(actions)["vertex_lighting"] = "#define USE_VERTEX_LIGHTING\n";
		}
		tuple_get<1>(actions)["fog_disabled"] = "#define FOG_DISABLED\n";
		tuple_get<1>(actions)["specular_occlusion_disabled"] =
			"#define SPECULAR_OCCLUSION_DISABLED\n";

		tuple_get<4>(actions) = ShaderLanguage::FILTER_LINEAR_MIPMAP;
		tuple_get<5>(actions) = ShaderLanguage::REPEAT_ENABLE;

		tuple_get<12>(actions) = true;
		tuple_get<13>(actions) = RendererCompositor::is_xr_enabled();
		tuple_get<9>(actions) = "global_shader_uniforms";
		tuple_get<10>(actions) = "instance_offset";

		tuple_get<6>(*shaders).initialize(actions);
	}

	{
		// Setup Particles compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		tuple_get<0>(actions)["COLOR"] = "out_color";
		tuple_get<0>(actions)["VELOCITY"] = "out_velocity_flags.xyz";
		tuple_get<0>(actions)["MASS"] = "mass";
		tuple_get<0>(actions)["ACTIVE"] = "particle_active";
		tuple_get<0>(actions)["RESTART"] = "restart";
		tuple_get<0>(actions)["CUSTOM"] = "out_custom";
		for (int i = 0; i < PARTICLES_MAX_USERDATAS; i++) {
			String udname = "USERDATA" + itos(i + 1);
			tuple_get<0>(actions)[udname] = "out_userdata" + itos(i + 1);
			tuple_get<2>(actions)[udname] = "#define USERDATA" + itos(i + 1) + "_USED\n";
		}
		tuple_get<0>(actions)["TRANSFORM"] = "xform";
		tuple_get<0>(actions)["TIME"] = "time";
		tuple_get<0>(actions)["PI"] = String::num(Math::PI);
		tuple_get<0>(actions)["TAU"] = String::num(Math::TAU);
		tuple_get<0>(actions)["E"] = String::num(Math::E);
		tuple_get<0>(actions)["LIFETIME"] = "lifetime";
		tuple_get<0>(actions)["DELTA"] = "local_delta";
		tuple_get<0>(actions)["NUMBER"] = "particle_number";
		tuple_get<0>(actions)["INDEX"] = "index";
		tuple_get<0>(actions)["AMOUNT_RATIO"] = "amount_ratio";
		tuple_get<0>(actions)["EMISSION_TRANSFORM"] = "emission_transform";
		tuple_get<0>(actions)["RANDOM_SEED"] = "random_seed";
		tuple_get<0>(actions)["RESTART_POSITION"] = "restart_position";
		tuple_get<0>(actions)["RESTART_ROT_SCALE"] = "restart_rotation_scale";
		tuple_get<0>(actions)["RESTART_VELOCITY"] = "restart_velocity";
		tuple_get<0>(actions)["RESTART_COLOR"] = "restart_color";
		tuple_get<0>(actions)["RESTART_CUSTOM"] = "restart_custom";
		tuple_get<0>(actions)["COLLIDED"] = "collided";
		tuple_get<0>(actions)["COLLISION_NORMAL"] = "collision_normal";
		tuple_get<0>(actions)["COLLISION_DEPTH"] = "collision_depth";
		tuple_get<0>(actions)["ATTRACTOR_FORCE"] = "attractor_force";
		tuple_get<0>(actions)["EMITTER_VELOCITY"] = "emitter_velocity";
		tuple_get<0>(actions)["INTERPOLATE_TO_END"] = "interp_to_end";

		tuple_get<0>(actions)["FLAG_EMIT_POSITION"] = "uint(1)";
		tuple_get<0>(actions)["FLAG_EMIT_ROT_SCALE"] = "uint(2)";
		tuple_get<0>(actions)["FLAG_EMIT_VELOCITY"] = "uint(4)";
		tuple_get<0>(actions)["FLAG_EMIT_COLOR"] = "uint(8)";
		tuple_get<0>(actions)["FLAG_EMIT_CUSTOM"] = "uint(16)";
		tuple_get<0>(actions)["emit_subparticle"] = "emit_subparticle";
		tuple_get<2>(actions)["emit_subparticle"] =
			"\nbool emit_subparticle(mat4 p_xform, vec3 p_velocity, vec4 p_color, vec4 p_custom, "
			"uint p_flags) {\n\treturn false;\n}\n";

		tuple_get<1>(actions)["disable_force"] = "#define DISABLE_FORCE\n";
		tuple_get<1>(actions)["disable_velocity"] = "#define DISABLE_VELOCITY\n";
		tuple_get<1>(actions)["keep_data"] = "#define ENABLE_KEEP_DATA\n";
		tuple_get<1>(actions)["collision_use_scale"] = "#define USE_COLLISION_SCALE\n";

		tuple_get<4>(actions) = ShaderLanguage::FILTER_LINEAR_MIPMAP;
		tuple_get<5>(actions) = ShaderLanguage::REPEAT_ENABLE;

		tuple_get<9>(actions) = "global_shader_uniforms";

		tuple_get<7>(*shaders).initialize(actions);
	}

	{
		// Setup Sky compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		tuple_get<0>(actions)["COLOR"] = "color";
		tuple_get<0>(actions)["ALPHA"] = "alpha";
		tuple_get<0>(actions)["EYEDIR"] = "cube_normal";
		tuple_get<0>(actions)["POSITION"] = "position";
		tuple_get<0>(actions)["SKY_COORDS"] = "panorama_coords";
		tuple_get<0>(actions)["SCREEN_UV"] = "uv";
		tuple_get<0>(actions)["TIME"] = "time";
		tuple_get<0>(actions)["FRAGCOORD"] = "gl_FragCoord";
		tuple_get<0>(actions)["PI"] = String::num(Math::PI);
		tuple_get<0>(actions)["TAU"] = String::num(Math::TAU);
		tuple_get<0>(actions)["E"] = String::num(Math::E);
		tuple_get<0>(actions)["HALF_RES_COLOR"] = "half_res_color";
		tuple_get<0>(actions)["QUARTER_RES_COLOR"] = "quarter_res_color";
		tuple_get<0>(actions)["RADIANCE"] = "radiance";
		tuple_get<0>(actions)["FOG"] = "custom_fog";
		tuple_get<0>(actions)["LIGHT0_ENABLED"] =
			"bool(directional_lights.data[0].enabled_bake_mode & DIRECTIONAL_LIGHT_ENABLED)";
		tuple_get<0>(actions)["LIGHT0_DIRECTION"] = "directional_lights.data[0].direction_energy.xyz";
		tuple_get<0>(actions)["LIGHT0_ENERGY"] = "directional_lights.data[0].direction_energy.w";
		tuple_get<0>(actions)["LIGHT0_COLOR"] = "directional_lights.data[0].color_size.xyz";
		tuple_get<0>(actions)["LIGHT0_SIZE"] = "directional_lights.data[0].color_size.w";
		tuple_get<0>(actions)["LIGHT1_ENABLED"] =
			"bool(directional_lights.data[1].enabled_bake_mode & DIRECTIONAL_LIGHT_ENABLED)";
		tuple_get<0>(actions)["LIGHT1_DIRECTION"] = "directional_lights.data[1].direction_energy.xyz";
		tuple_get<0>(actions)["LIGHT1_ENERGY"] = "directional_lights.data[1].direction_energy.w";
		tuple_get<0>(actions)["LIGHT1_COLOR"] = "directional_lights.data[1].color_size.xyz";
		tuple_get<0>(actions)["LIGHT1_SIZE"] = "directional_lights.data[1].color_size.w";
		tuple_get<0>(actions)["LIGHT2_ENABLED"] =
			"bool(directional_lights.data[2].enabled_bake_mode & DIRECTIONAL_LIGHT_ENABLED)";
		tuple_get<0>(actions)["LIGHT2_DIRECTION"] = "directional_lights.data[2].direction_energy.xyz";
		tuple_get<0>(actions)["LIGHT2_ENERGY"] = "directional_lights.data[2].direction_energy.w";
		tuple_get<0>(actions)["LIGHT2_COLOR"] = "directional_lights.data[2].color_size.xyz";
		tuple_get<0>(actions)["LIGHT2_SIZE"] = "directional_lights.data[2].color_size.w";
		tuple_get<0>(actions)["LIGHT3_ENABLED"] =
			"bool(directional_lights.data[3].enabled_bake_mode & DIRECTIONAL_LIGHT_ENABLED)";
		tuple_get<0>(actions)["LIGHT3_DIRECTION"] = "directional_lights.data[3].direction_energy.xyz";
		tuple_get<0>(actions)["LIGHT3_ENERGY"] = "directional_lights.data[3].direction_energy.w";
		tuple_get<0>(actions)["LIGHT3_COLOR"] = "directional_lights.data[3].color_size.xyz";
		tuple_get<0>(actions)["LIGHT3_SIZE"] = "directional_lights.data[3].color_size.w";
		tuple_get<0>(actions)["AT_CUBEMAP_PASS"] = "AT_CUBEMAP_PASS";
		tuple_get<0>(actions)["AT_HALF_RES_PASS"] = "AT_HALF_RES_PASS";
		tuple_get<0>(actions)["AT_QUARTER_RES_PASS"] = "AT_QUARTER_RES_PASS";
		tuple_get<2>(actions)["HALF_RES_COLOR"] = "\n#define USES_HALF_RES_COLOR\n";
		tuple_get<2>(actions)["QUARTER_RES_COLOR"] = "\n#define USES_QUARTER_RES_COLOR\n";
		tuple_get<1>(actions)["disable_fog"] = "#define DISABLE_FOG\n";
		tuple_get<1>(actions)["use_debanding"] = "#define USE_DEBANDING\n";

		tuple_get<4>(actions) = ShaderLanguage::FILTER_LINEAR_MIPMAP;
		tuple_get<5>(actions) = ShaderLanguage::REPEAT_ENABLE;

		tuple_get<9>(actions) = "global_shader_uniforms";

		tuple_get<8>(*shaders).initialize(actions);
	}

	{
		// Setup TextureBlit compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		tuple_get<0>(actions)["TIME"] = "time";
		tuple_get<0>(actions)["PI"] = String::num(Math::PI);
		tuple_get<0>(actions)["TAU"] = String::num(Math::TAU);
		tuple_get<0>(actions)["E"] = String::num(Math::E);

		tuple_get<0>(actions)["FRAGCOORD"] = "gl_FragCoord";

		tuple_get<0>(actions)["UV"] = "uv";
		tuple_get<0>(actions)["MODULATE"] = "modulate";

		tuple_get<0>(actions)["COLOR0"] = "color0";
		tuple_get<0>(actions)["COLOR1"] = "color1";
		tuple_get<0>(actions)["COLOR2"] = "color2";
		tuple_get<0>(actions)["COLOR3"] = "color3";

		tuple_get<9>(*shaders).initialize(actions);
	}
}

void GLES3::MaterialStorage::finalize()
{
	LocalVector<RID> owned_materials = material_owner.get_owned_list();
	for (const RID& E : owned_materials) {
		material_free(E);
	}
	LocalVector<RID> owned_shaders = shader_owner.get_owned_list();
	for (const RID& E : owned_shaders) {
		shader_free(E);
	}
	if (global_shader_uniforms.buffer != 0) {
		glDeleteBuffers(1, &global_shader_uniforms.buffer);
		global_shader_uniforms.buffer = 0;
	}
	if (global_shader_uniforms.buffer_values) {
		memdelete_arr(global_shader_uniforms.buffer_values);
		global_shader_uniforms.buffer_values = nullptr;
	}
	if (global_shader_uniforms.buffer_usage) {
		memdelete_arr(global_shader_uniforms.buffer_usage);
		global_shader_uniforms.buffer_usage = nullptr;
	}
	if (global_shader_uniforms.buffer_dirty_regions) {
		memdelete_arr(global_shader_uniforms.buffer_dirty_regions);
		global_shader_uniforms.buffer_dirty_regions = nullptr;
	}
	if (shaders) {
		memdelete(shaders);
		shaders = nullptr;
	}
}

#endif // !GLES3_ENABLED

#endif // GLES3_ENABLED
