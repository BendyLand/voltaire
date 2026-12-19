/**************************************************************************/
/*  rendering_scene_cull.cc                                               */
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
// RendererSceneCull
// ---------------------------------------------------------------------------

#ifndef _3D_DISABLED
static float get_halton_value(int p_index, int p_base)
{
	float f = 1;
	float r = 0;
	while (p_index > 0) {
		f = f / static_cast<float>(p_base);
		r = r + f * (p_index % p_base);
		p_index = p_index / p_base;
	}
	return r * 2.0f - 1.0f;
}
#endif // _3D_DISABLED

/* EVENT QUEUING */

void RendererSceneCull::tick()
{
	if (data->interpolation_enabled) {
		update_interpolation_tick(true);
	}
}

void RendererSceneCull::pre_draw(bool p_will_draw)
{
	if (data->interpolation_enabled) {
		update_interpolation_frame(p_will_draw);
	}
}

/* CAMERA API */

RID RendererSceneCull::camera_allocate() { return data->camera_owner.allocate_rid(); }

void RendererSceneCull::camera_initialize(RID p_rid) { data->camera_owner.initialize_rid(p_rid, make_camera()); }

void RendererSceneCull::camera_set_perspective(
	RID p_camera, float p_fovy_degrees, float p_z_near, float p_z_far)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	tuple_get<0>(*camera) = CAMERA_PERSPECTIVE;
	tuple_get<1>(*camera) = p_fovy_degrees;
	tuple_get<2>(*camera) = p_z_near;
	tuple_get<3>(*camera) = p_z_far;
}

void RendererSceneCull::camera_set_orthogonal(
	RID p_camera, float p_size, float p_z_near, float p_z_far)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	tuple_get<0>(*camera) = CAMERA_ORTHOGONAL;
	tuple_get<4>(*camera) = p_size;
	tuple_get<2>(*camera) = p_z_near;
	tuple_get<3>(*camera) = p_z_far;
}

void RendererSceneCull::camera_set_frustum(
	RID p_camera, float p_size, Vector2 p_offset, float p_z_near, float p_z_far)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	tuple_get<0>(*camera) = CAMERA_FRUSTUM;
	tuple_get<4>(*camera) = p_size;
	tuple_get<5>(*camera) = p_offset;
	tuple_get<2>(*camera) = p_z_near;
	tuple_get<3>(*camera) = p_z_far;
}

void RendererSceneCull::camera_set_transform(RID p_camera, const Transform3D& p_transform)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);

	tuple_get<11>(*camera) = p_transform.orthonormalized();
}

void RendererSceneCull::camera_set_cull_mask(RID p_camera, uint32_t p_layers)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);

	tuple_get<6>(*camera) = p_layers;
}

void RendererSceneCull::camera_set_environment(RID p_camera, RID p_env)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	tuple_get<8>(*camera) = p_env;
}

void RendererSceneCull::camera_set_camera_attributes(RID p_camera, RID p_attributes)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	tuple_get<9>(*camera) = p_attributes;
}

void RendererSceneCull::camera_set_compositor(RID p_camera, RID p_compositor)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	tuple_get<10>(*camera) = p_compositor;
}

void RendererSceneCull::camera_set_use_vertical_aspect(RID p_camera, bool p_enable)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	tuple_get<7>(*camera) = p_enable;
}

bool RendererSceneCull::is_camera(RID p_camera) { return data->camera_owner.owns(p_camera); }

/* OCCLUDER API */

RID RendererSceneCull::occluder_allocate()
{
	return RendererSceneOcclusionCull::occluder_allocate();
}

void RendererSceneCull::occluder_initialize(RID p_rid)
{
	RendererSceneOcclusionCull::occluder_initialize(p_rid);
}

void RendererSceneCull::occluder_set_mesh(
	RID p_occluder, const PackedVector3Array& p_vertices, const PackedInt32Array& p_indices)
{
	RendererSceneOcclusionCull::occluder_set_mesh(p_occluder, p_vertices, p_indices);
}

/* SCENARIO API */

void RendererSceneCull::_instance_pair(Instance* p_A, Instance* p_B)
{
	Instance* A = p_A;
	Instance* B = p_B;

	// instance indices are designed so greater always contains lesser
	if (A->base_type > B->base_type) {
		SWAP(A, B); // lesser always first
	}

	if (B->base_type == RSE::INSTANCE_LIGHT &&
		((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceBaseData* light = B->base_data;
		InstanceBaseData* geom = A->base_data;

		if (!(light->cull_mask & A->layer_mask)) {
			// Early return if the object's layer mask doesn't match the light's cull mask.
			return;
		}

		geom->lights.insert(B);
		light->geometries.insert(A);

		if (geom->can_cast_shadows) {
			light->make_shadow_dirty();
		}

		if (A->scenario && A->array_index >= 0) {
			InstanceData& idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_LIGHTING_DIRTY;
		}

		if (light->uses_projector) {
			geom->projector_count++;
			if (geom->projector_count == 1) {
				InstanceData& idata = A->scenario->instance_data[A->array_index];
				idata.flags |= InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY;
			}
		}

		if (light->uses_softshadow) {
			geom->softshadow_count++;
			if (geom->softshadow_count == 1) {
				InstanceData& idata = A->scenario->instance_data[A->array_index];
				idata.flags |= InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY;
			}
		}

	}
	else if (data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_REFLECTION_PROBE) &&
			   B->base_type == RSE::INSTANCE_REFLECTION_PROBE &&
			   ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		if (!(A->layer_mask & RendererLightStorage::reflection_probe_get_reflection_mask(B->base))) {
			// Early return if the object's layer mask doesn't match the reflection mask.
			return;
		}

		InstanceBaseData* reflection_probe = B->base_data;
		InstanceBaseData* geom = A->base_data;

		geom->reflection_probes.insert(B);
		reflection_probe->geometries.insert(A);

		if (A->scenario && A->array_index >= 0) {
			InstanceData& idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_REFLECTION_DIRTY;
		}

	}
	else if (data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_DECAL) &&
			   B->base_type == RSE::INSTANCE_DECAL &&
			   ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceBaseData* decal = B->base_data;
		InstanceBaseData* geom = A->base_data;

		if (!(decal->cull_mask & A->layer_mask)) {
			// Early return if the object's layer mask doesn't match the decal's cull mask.
			return;
		}

		geom->decals.insert(B);
		decal->geometries.insert(A);

		if (A->scenario && A->array_index >= 0) {
			InstanceData& idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_DECAL_DIRTY;
		}

	}
	else if (B->base_type == RSE::INSTANCE_LIGHTMAP &&
			   ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceBaseData* lightmap_data = B->base_data;
		InstanceBaseData* geom = A->base_data;

		if (A->dynamic_gi) {
			geom->lightmap_captures.insert(B);
			lightmap_data->geometries.insert(A);

			if (A->scenario && A->array_index >= 0) {
				InstanceData& idata = A->scenario->instance_data[A->array_index];
				idata.flags |= InstanceData::FLAG_LIGHTMAP_CAPTURE;
			}
			_instance_queue_update(A, false, false); // need to update capture
		}

	}
	else if (data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_VOXEL_GI) &&
			   B->base_type == RSE::INSTANCE_VOXEL_GI &&
			   ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceBaseData* voxel_gi = B->base_data;
		InstanceBaseData* geom = A->base_data;

		geom->voxel_gi_instances.insert(B);

		if (A->dynamic_gi) {
			voxel_gi->dynamic_geometries.insert(A);
		}
		else {
			voxel_gi->geometries.insert(A);
		}

		if (A->scenario && A->array_index >= 0) {
			InstanceData& idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY;
		}

	}
	else if (B->base_type == RSE::INSTANCE_VOXEL_GI && A->base_type == RSE::INSTANCE_LIGHT) {
		InstanceBaseData* voxel_gi = B->base_data;
		voxel_gi->lights.insert(A);
	}
	else if (B->base_type == RSE::INSTANCE_PARTICLES_COLLISION &&
			   A->base_type == RSE::INSTANCE_PARTICLES) {
		InstanceBaseData* collision = B->base_data;

		if ((collision->cull_mask & A->layer_mask)) {
			RendererParticlesStorage::particles_add_collision(A->base, collision->instance);
		}
	}
}

void RendererSceneCull::_instance_unpair(Instance* p_A, Instance* p_B)
{
	Instance* A = p_A;
	Instance* B = p_B;

	// instance indices are designed so greater always contains lesser
	if (A->base_type > B->base_type) {
		SWAP(A, B); // lesser always first
	}

	if (B->base_type == RSE::INSTANCE_LIGHT &&
		((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceBaseData* light = B->base_data;
		InstanceBaseData* geom = A->base_data;

		if (!(light->cull_mask & A->layer_mask)) {
			// Early return if the object's layer mask doesn't match the light's cull mask.
			return;
		}

		geom->lights.erase(B);
		light->geometries.erase(A);

		if (geom->can_cast_shadows) {
			light->make_shadow_dirty();
		}

		if (A->scenario && A->array_index >= 0) {
			InstanceData& idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_LIGHTING_DIRTY;
		}

		if (light->uses_projector) {
#ifdef DEBUG_ENABLED
			if (geom->projector_count == 0) {
				ERR_PRINT("geom->projector_count==0 - BUG!");
			}
#endif
			geom->projector_count--;
			if (geom->projector_count == 0) {
				InstanceData& idata = A->scenario->instance_data[A->array_index];
				idata.flags |= InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY;
			}
		}

		if (light->uses_softshadow) {
#ifdef DEBUG_ENABLED
			if (geom->softshadow_count == 0) {
				ERR_PRINT("geom->softshadow_count==0 - BUG!");
			}
#endif
			geom->softshadow_count--;
			if (geom->softshadow_count == 0) {
				InstanceData& idata = A->scenario->instance_data[A->array_index];
				idata.flags |= InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY;
			}
		}

	}
	else if (data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_REFLECTION_PROBE) &&
			   B->base_type == RSE::INSTANCE_REFLECTION_PROBE &&
			   ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceBaseData* reflection_probe = B->base_data;
		InstanceBaseData* geom = A->base_data;

		geom->reflection_probes.erase(B);
		reflection_probe->geometries.erase(A);

		if (A->scenario && A->array_index >= 0) {
			InstanceData& idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_REFLECTION_DIRTY;
		}

	}
	else if (data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_DECAL) &&
			   B->base_type == RSE::INSTANCE_DECAL &&
			   ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceBaseData* decal = B->base_data;
		InstanceBaseData* geom = A->base_data;

		if (!(decal->cull_mask & A->layer_mask)) {
			// Early return if the object's layer mask doesn't match the decal's cull mask.
			return;
		}

		geom->decals.erase(B);
		decal->geometries.erase(A);

		if (A->scenario && A->array_index >= 0) {
			InstanceData& idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_DECAL_DIRTY;
		}

	}
	else if (B->base_type == RSE::INSTANCE_LIGHTMAP &&
			   ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceBaseData* lightmap_data = B->base_data;
		InstanceBaseData* geom = A->base_data;
		if (A->dynamic_gi) {
			geom->lightmap_captures.erase(B);

			if (geom->lightmap_captures.is_empty() && A->scenario && A->array_index >= 0) {
				InstanceData& idata = A->scenario->instance_data[A->array_index];
				idata.flags &= ~InstanceData::FLAG_LIGHTMAP_CAPTURE;
			}

			lightmap_data->geometries.erase(A);
			_instance_queue_update(A, false, false); // need to update capture
		}

	}
	else if (data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_VOXEL_GI) &&
			   B->base_type == RSE::INSTANCE_VOXEL_GI &&
			   ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceBaseData* voxel_gi = B->base_data;
		InstanceBaseData* geom = A->base_data;

		geom->voxel_gi_instances.erase(B);
		if (A->dynamic_gi) {
			voxel_gi->dynamic_geometries.erase(A);
		}
		else {
			voxel_gi->geometries.erase(A);
		}

		if (A->scenario && A->array_index >= 0) {
			InstanceData& idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY;
		}

	}
	else if (B->base_type == RSE::INSTANCE_VOXEL_GI && A->base_type == RSE::INSTANCE_LIGHT) {
		InstanceBaseData* voxel_gi = B->base_data;
		voxel_gi->lights.erase(A);
	}
	else if (B->base_type == RSE::INSTANCE_PARTICLES_COLLISION &&
			   A->base_type == RSE::INSTANCE_PARTICLES) {
		InstanceBaseData* collision = B->base_data;

		if ((collision->cull_mask & A->layer_mask)) {
			RendererParticlesStorage::particles_remove_collision(A->base, collision->instance);
		}
	}
}

RID RendererSceneCull::scenario_allocate() { return data->scenario_owner.allocate_rid(); }

void RendererSceneCull::scenario_initialize(RID p_rid)
{
	data->scenario_owner.initialize_rid(p_rid);

	Scenario* scenario = data->scenario_owner.get_or_null(p_rid);
	scenario->self = p_rid;

	scenario->reflection_probe_shadow_atlas = RendererLightStorage::shadow_atlas_create();
	RendererLightStorage::shadow_atlas_set_size(scenario->reflection_probe_shadow_atlas,
		1024); // make enough shadows for close distance, don't bother with rest
	RendererLightStorage::shadow_atlas_set_quadrant_subdivision(
		scenario->reflection_probe_shadow_atlas, 0, 4);
	RendererLightStorage::shadow_atlas_set_quadrant_subdivision(
		scenario->reflection_probe_shadow_atlas, 1, 4);
	RendererLightStorage::shadow_atlas_set_quadrant_subdivision(
		scenario->reflection_probe_shadow_atlas, 2, 4);
	RendererLightStorage::shadow_atlas_set_quadrant_subdivision(
		scenario->reflection_probe_shadow_atlas, 3, 8);

	scenario->reflection_atlas = RendererLightStorage::reflection_atlas_create();

	scenario->instance_aabbs.set_page_pool(&data->instance_aabb_page_pool);
	scenario->instance_data.set_page_pool(&data->instance_data_page_pool);
	scenario->instance_visibility.set_page_pool(&data->instance_visibility_data_page_pool);

	RendererSceneOcclusionCull::add_scenario(p_rid);
}

void RendererSceneCull::scenario_set_environment(RID p_scenario, RID p_environment)
{
	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	scenario->environment = p_environment;
}

void RendererSceneCull::scenario_set_camera_attributes(RID p_scenario, RID p_camera_attributes)
{
	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	scenario->camera_attributes = p_camera_attributes;
}

void RendererSceneCull::scenario_set_compositor(RID p_scenario, RID p_compositor)
{
	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	scenario->compositor = p_compositor;
}

void RendererSceneCull::scenario_set_fallback_environment(RID p_scenario, RID p_environment)
{
	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	scenario->fallback_environment = p_environment;
}

void RendererSceneCull::scenario_set_reflection_atlas_size(
	RID p_scenario, int p_reflection_size, int p_reflection_count)
{
	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	RendererLightStorage::reflection_atlas_set_size(
		scenario->reflection_atlas, p_reflection_size, p_reflection_count);
}

bool RendererSceneCull::is_scenario(RID p_scenario)
{
	return data->scenario_owner.owns(p_scenario);
}

RID RendererSceneCull::scenario_get_environment(RID p_scenario)
{
	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL_V(scenario, RID());
	return scenario->environment;
}

void RendererSceneCull::scenario_remove_viewport_visibility_mask(RID p_scenario, RID p_viewport)
{
	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	if (!scenario->viewport_visibility_masks.has(p_viewport)) {
		return;
	}

	uint64_t mask = scenario->viewport_visibility_masks[p_viewport];
	scenario->used_viewport_visibility_bits &= ~mask;
	scenario->viewport_visibility_masks.erase(p_viewport);
}

void RendererSceneCull::scenario_add_viewport_visibility_mask(RID p_scenario, RID p_viewport)
{
	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	ERR_FAIL_COND(scenario->viewport_visibility_masks.has(p_viewport));

	uint64_t new_mask = 1;
	while (new_mask & scenario->used_viewport_visibility_bits) {
		new_mask <<= 1;
	}

	if (new_mask == 0) {
		ERR_PRINT("Only 64 viewports per scenario allowed when using visibility ranges.");
		new_mask = ((uint64_t)1) << 63;
	}

	scenario->viewport_visibility_masks[p_viewport] = new_mask;
	scenario->used_viewport_visibility_bits |= new_mask;
}

/* INSTANCING API */

void RendererSceneCull::_instance_queue_update(
	Instance* p_instance, bool p_update_aabb, bool p_update_dependencies)
{
	if (p_update_aabb) {
		p_instance->update_aabb = true;
	}
	if (p_update_dependencies) {
		p_instance->update_dependencies = true;
	}

	if (p_instance->update_item.in_list()) {
		return;
	}

	data->_instance_update_list.add(&p_instance->update_item);
}

RID RendererSceneCull::instance_allocate() { return data->instance_owner.allocate_rid(); }

void RendererSceneCull::instance_initialize(RID p_rid)
{
	data->instance_owner.initialize_rid(p_rid);
	Instance* instance = data->instance_owner.get_or_null(p_rid);
	instance->self = p_rid;
}

void RendererSceneCull::_instance_update_mesh_instance(Instance* p_instance)
{
	bool needs_instance =
		RendererMeshStorage::mesh_needs_instance(p_instance->base, p_instance->skeleton.is_valid());
	if (needs_instance != p_instance->mesh_instance.is_valid()) {
		if (needs_instance) {
			p_instance->mesh_instance = RendererMeshStorage::mesh_instance_create(p_instance->base);

		}
		else {
			RendererMeshStorage::mesh_instance_free(p_instance->mesh_instance);
			p_instance->mesh_instance = RID();
		}

		InstanceBaseData* geom = p_instance->base_data;
		geom->geometry_instance->set_mesh_instance(p_instance->mesh_instance);

		if (p_instance->scenario && p_instance->array_index >= 0) {
			InstanceData& idata = p_instance->scenario->instance_data[p_instance->array_index];
			if (p_instance->mesh_instance.is_valid()) {
				idata.flags |= InstanceData::FLAG_USES_MESH_INSTANCE;
			}
			else {
				idata.flags &= ~InstanceData::FLAG_USES_MESH_INSTANCE;
			}
		}
	}

	if (p_instance->mesh_instance.is_valid()) {
		RendererMeshStorage::mesh_instance_set_skeleton(
			p_instance->mesh_instance, p_instance->skeleton);
	}
}

void RendererSceneCull::instance_set_base(RID p_instance, RID p_base)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	Scenario* scenario = instance->scenario;

	if (instance->base_type != RSE::INSTANCE_NONE) {
		// free anything related to that base

		if (scenario && (instance->indexer_id != nullptr)) {
			_unpair_instance(instance);
		}

		if (instance->mesh_instance.is_valid()) {
			RendererMeshStorage::mesh_instance_free(instance->mesh_instance);
			instance->mesh_instance = RID();
			// no need to set instance data flag here, as it was freed above
		}

		switch (instance->base_type) {
		case RSE::INSTANCE_MESH:
		case RSE::INSTANCE_MULTIMESH:
		case RSE::INSTANCE_PARTICLES: {
			InstanceBaseData* geom = instance->base_data;
			data->scene_render->geometry_instance_free(geom->geometry_instance);
		} break;
		case RSE::INSTANCE_LIGHT: {
			InstanceBaseData* light = instance->base_data;

			if (scenario && instance->visible &&
				RendererLightStorage::light_get_type(instance->base) != RSE::LIGHT_DIRECTIONAL &&
				light->bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
				scenario->dynamic_lights.erase(light->instance);
			}

#ifdef DEBUG_ENABLED
			if (light->geometries.size()) {
				ERR_PRINT("BUG, indexing did not unpair geometries from light.");
			}
#endif
			if (scenario && light->D) {
				scenario->directional_lights.erase(light->D);
				light->D = nullptr;
			}
			RendererLightStorage::light_instance_free(light->instance);
		} break;
		case RSE::INSTANCE_PARTICLES_COLLISION: {
			InstanceBaseData* collision = instance->base_data;
			RendererUtilities::free(collision->instance);
		} break;
		case RSE::INSTANCE_FOG_VOLUME: {
			InstanceBaseData* volume = instance->base_data;
			data->scene_render->free(volume->instance);
		} break;
		case RSE::INSTANCE_VISIBLITY_NOTIFIER: {
			// none
		} break;
		case RSE::INSTANCE_REFLECTION_PROBE: {
			InstanceBaseData* reflection_probe = instance->base_data;
			RendererLightStorage::reflection_probe_instance_free(reflection_probe->instance);
			if (reflection_probe->update_list.in_list()) {
				data->reflection_probe_render_list.remove(&reflection_probe->update_list);
			}
		} break;
		case RSE::INSTANCE_DECAL: {
			InstanceBaseData* decal = instance->base_data;
			RendererTextureStorage::decal_instance_free(decal->instance);

		} break;
		case RSE::INSTANCE_LIGHTMAP: {
			InstanceBaseData* lightmap_data = instance->base_data;
			// erase dependencies, since no longer a lightmap
			while (lightmap_data->users.begin()) {
				instance_geometry_set_lightmap(
					(*lightmap_data->users.begin())->self, RID(), Rect2(), 0);
			}
			RendererLightStorage::lightmap_instance_free(lightmap_data->instance);
		} break;
		case RSE::INSTANCE_VOXEL_GI: {
			InstanceBaseData* voxel_gi = instance->base_data;
#ifdef DEBUG_ENABLED
			if (voxel_gi->geometries.size()) {
				ERR_PRINT("BUG, indexing did not unpair geometries from VoxelGI.");
			}
#endif
#ifdef DEBUG_ENABLED
			if (voxel_gi->lights.size()) {
				ERR_PRINT("BUG, indexing did not unpair lights from VoxelGI.");
			}
#endif
			if (voxel_gi->update_element.in_list()) {
				data->voxel_gi_update_list.remove(&voxel_gi->update_element);
			}

			data->scene_render->free(voxel_gi->probe_instance);

		} break;
		case RSE::INSTANCE_OCCLUDER: {
			if (scenario && instance->visible) {
				RendererSceneOcclusionCull::scenario_remove_instance(
					instance->scenario->self, p_instance);
			}
		} break;
		default: {
		}
		}

		if (instance->base_data) {
			memdelete(instance->base_data);
			instance->base_data = nullptr;
		}

		instance->materials.clear();
	}

	instance->base_type = RSE::INSTANCE_NONE;
	instance->base = RID();

	if (p_base.is_valid()) {
		instance->base_type = RendererUtilities::get_base_type(p_base);

		// fix up a specific malfunctioning case before the switch, so it can be handled
		if (instance->base_type == RSE::INSTANCE_NONE &&
			RendererSceneOcclusionCull::is_occluder(p_base)) {
			instance->base_type = RSE::INSTANCE_OCCLUDER;
		}

		switch (instance->base_type) {
		case RSE::INSTANCE_NONE: {
			ERR_PRINT_ONCE("unimplemented base type encountered in renderer scene cull");
			return;
		}
		case RSE::INSTANCE_LIGHT: {
			InstanceBaseData* light = memnew(InstanceBaseData);

			if (scenario && RendererLightStorage::light_get_type(p_base) == RSE::LIGHT_DIRECTIONAL) {
				light->D = scenario->directional_lights.push_back(instance);
			}

			light->instance = RendererLightStorage::light_instance_create(p_base);

			instance->base_data = light;
		} break;
		case RSE::INSTANCE_MESH:
		case RSE::INSTANCE_MULTIMESH:
		case RSE::INSTANCE_PARTICLES: {
			InstanceBaseData* geom = memnew(InstanceBaseData);
			instance->base_data = geom;
			geom->geometry_instance = data->scene_render->geometry_instance_create(p_base);

			ERR_FAIL_NULL(geom->geometry_instance);

			geom->geometry_instance->set_skeleton(instance->skeleton);
			geom->geometry_instance->set_material_override(instance->material_override);
			geom->geometry_instance->set_material_overlay(instance->material_overlay);
			geom->geometry_instance->set_surface_materials(instance->materials);
			geom->geometry_instance->set_transform(
				instance->transform, instance->aabb, instance->transformed_aabb);
			geom->geometry_instance->set_layer_mask(instance->layer_mask);
			geom->geometry_instance->set_pivot_data(
				instance->sorting_offset, instance->use_aabb_center);
			geom->geometry_instance->set_lod_bias(instance->lod_bias);
			geom->geometry_instance->set_transparency(instance->transparency);
			geom->geometry_instance->set_use_baked_light(instance->baked_light);
			geom->geometry_instance->set_use_dynamic_gi(instance->dynamic_gi);
			geom->geometry_instance->set_use_lightmap(
				RID(), instance->lightmap_uv_scale, instance->lightmap_slice_index);
			geom->geometry_instance->set_instance_shader_uniforms_offset(
				instance->instance_uniforms.location());
			geom->geometry_instance->set_cast_double_sided_shadows(
				instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_DOUBLE_SIDED);
			if (instance->lightmap_sh.size() == 9) {
				geom->geometry_instance->set_lightmap_capture(instance->lightmap_sh.ptr());
			}

			for (Instance* E : instance->visibility_dependencies) {
				Instance* dep_instance = E;
				ERR_CONTINUE(dep_instance->array_index == -1);
				ERR_CONTINUE(dep_instance->scenario->instance_data[dep_instance->array_index]
								 .parent_array_index != -1);
				dep_instance->scenario->instance_data[dep_instance->array_index]
					.parent_array_index = instance->array_index;
			}
		} break;
		case RSE::INSTANCE_PARTICLES_COLLISION: {
			InstanceBaseData* collision = memnew(InstanceBaseData);
			collision->instance =
				RendererParticlesStorage::particles_collision_instance_create(p_base);
			RendererParticlesStorage::particles_collision_instance_set_active(
				collision->instance, instance->visible);
			instance->base_data = collision;
		} break;
		case RSE::INSTANCE_FOG_VOLUME: {
			InstanceBaseData* volume = memnew(InstanceBaseData);
			volume->instance = data->scene_render->fog_volume_instance_create(p_base);
			data->scene_render->fog_volume_instance_set_active(volume->instance, instance->visible);
			instance->base_data = volume;
		} break;
		case RSE::INSTANCE_VISIBLITY_NOTIFIER: {
			InstanceBaseData* vnd = memnew(InstanceBaseData);
			vnd->base = p_base;
			instance->base_data = vnd;
		} break;
		case RSE::INSTANCE_REFLECTION_PROBE: {
			InstanceBaseData* reflection_probe = memnew(InstanceBaseData);
			reflection_probe->owner = instance;
			instance->base_data = reflection_probe;

			reflection_probe->instance =
				RendererLightStorage::reflection_probe_instance_create(p_base);
		} break;
		case RSE::INSTANCE_DECAL: {
			InstanceBaseData* decal = memnew(InstanceBaseData);
			decal->owner = instance;
			instance->base_data = decal;

			decal->instance = RendererTextureStorage::decal_instance_create(p_base);
			RendererTextureStorage::decal_instance_set_sorting_offset(
				decal->instance, instance->sorting_offset);
		} break;
		case RSE::INSTANCE_LIGHTMAP: {
			InstanceBaseData* lightmap_data = memnew(InstanceBaseData);
			instance->base_data = lightmap_data;
			lightmap_data->instance = RendererLightStorage::lightmap_instance_create(p_base);
		} break;
		case RSE::INSTANCE_VOXEL_GI: {
			InstanceBaseData* voxel_gi = memnew(InstanceBaseData);
			instance->base_data = voxel_gi;
			voxel_gi->owner = instance;

			if (scenario && !voxel_gi->update_element.in_list()) {
				data->voxel_gi_update_list.add(&voxel_gi->update_element);
			}

			voxel_gi->probe_instance = data->scene_render->voxel_gi_instance_create(p_base);

		} break;
		case RSE::INSTANCE_OCCLUDER: {
			if (scenario) {
				RendererSceneOcclusionCull::scenario_set_instance(
					scenario->self, p_instance, p_base, instance->transform, instance->visible);
			}
		} break;
		default: {
		}
		}

		instance->base = p_base;

		if (instance->base_type == RSE::INSTANCE_MESH) {
			_instance_update_mesh_instance(instance);
		}

		// forcefully update the dependency now, so if for some reason it gets removed, we can
		// immediately clear it
		RendererUtilities::base_update_dependency(p_base, &instance->dependency_tracker);
	}

	_instance_queue_update(instance, true, true);
}

void RendererSceneCull::instance_set_scenario(RID p_instance, RID p_scenario)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->scenario) {
		instance->scenario->instances.remove(&instance->scenario_item);

		if ((instance->indexer_id != nullptr)) {
			_unpair_instance(instance);
		}

		switch (instance->base_type) {
		case RSE::INSTANCE_LIGHT: {
			InstanceBaseData* light = instance->base_data;
			if (instance->visible &&
				RendererLightStorage::light_get_type(instance->base) != RSE::LIGHT_DIRECTIONAL &&
				light->bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
				instance->scenario->dynamic_lights.erase(light->instance);
			}

#ifdef DEBUG_ENABLED
			if (light->geometries.size()) {
				ERR_PRINT("BUG, indexing did not unpair geometries from light.");
			}
#endif
			if (light->D) {
				instance->scenario->directional_lights.erase(light->D);
				light->D = nullptr;
			}
		} break;
		case RSE::INSTANCE_REFLECTION_PROBE: {
			InstanceBaseData* reflection_probe = instance->base_data;
			RendererLightStorage::reflection_probe_release_atlas_index(reflection_probe->instance);

		} break;
		case RSE::INSTANCE_PARTICLES_COLLISION: {
			data->heightfield_particle_colliders_update_list.erase(instance);
		} break;
		case RSE::INSTANCE_VOXEL_GI: {
			InstanceBaseData* voxel_gi = instance->base_data;

#ifdef DEBUG_ENABLED
			if (voxel_gi->geometries.size()) {
				ERR_PRINT("BUG, indexing did not unpair geometries from VoxelGI.");
			}
#endif
#ifdef DEBUG_ENABLED
			if (voxel_gi->lights.size()) {
				ERR_PRINT("BUG, indexing did not unpair lights from VoxelGI.");
			}
#endif

			if (voxel_gi->update_element.in_list()) {
				data->voxel_gi_update_list.remove(&voxel_gi->update_element);
			}
		} break;
		case RSE::INSTANCE_OCCLUDER: {
			if (instance->visible) {
				RendererSceneOcclusionCull::scenario_remove_instance(
					instance->scenario->self, p_instance);
			}
		} break;
		default: {
		}
		}

		instance->scenario = nullptr;
	}

	if (p_scenario.is_valid()) {
		Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
		ERR_FAIL_NULL(scenario);

		instance->scenario = scenario;

		scenario->instances.add(&instance->scenario_item);

		switch (instance->base_type) {
		case RSE::INSTANCE_LIGHT: {
			InstanceBaseData* light = instance->base_data;

			if (RendererLightStorage::light_get_type(instance->base) == RSE::LIGHT_DIRECTIONAL) {
				light->D = scenario->directional_lights.push_back(instance);
			}
		} break;
		case RSE::INSTANCE_VOXEL_GI: {
			InstanceBaseData* voxel_gi = instance->base_data;
			if (!voxel_gi->update_element.in_list()) {
				data->voxel_gi_update_list.add(&voxel_gi->update_element);
			}
		} break;
		case RSE::INSTANCE_OCCLUDER: {
			RendererSceneOcclusionCull::scenario_set_instance(
				scenario->self, p_instance, instance->base, instance->transform, instance->visible);
		} break;
		default: {
		}
		}

		_instance_queue_update(instance, true, true);
	}
}

void RendererSceneCull::instance_set_layer_mask(RID p_instance, uint32_t p_mask)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->layer_mask == p_mask) {
		return;
	}

	// Particles always need to be unpaired. Geometry may need to be unpaired, but only if lights or
	// decals use pairing. Needs to happen before layer mask changes so we can avoid attempting to
	// unpair something that was never paired.
	if (instance->base_type == RSE::INSTANCE_PARTICLES ||
		(((data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_LIGHT)) ||
			 (data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_DECAL))) &&
			((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK))) {
		_unpair_instance(instance);
		_instance_queue_update(instance, false, false);
	}

	instance->layer_mask = p_mask;
	if (instance->scenario && instance->array_index >= 0) {
		instance->scenario->instance_data[instance->array_index].layer_mask = p_mask;
	}

	if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
		InstanceBaseData* geom = instance->base_data;
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_layer_mask(p_mask);

		if (geom->can_cast_shadows) {
			for (HashSet<RendererSceneCull::Instance*>::Iterator I = geom->lights.begin();
				 I != geom->lights.end(); ++I) {
				InstanceBaseData* light = (*I)->base_data;
				light->make_shadow_dirty();
			}
		}
	}
}

void RendererSceneCull::instance_set_pivot_data(
	RID p_instance, float p_sorting_offset, bool p_use_aabb_center)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->sorting_offset = p_sorting_offset;
	instance->use_aabb_center = p_use_aabb_center;

	if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
		InstanceBaseData* geom = instance->base_data;
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_pivot_data(p_sorting_offset, p_use_aabb_center);
	}
	else if (instance->base_type == RSE::INSTANCE_DECAL && instance->base_data) {
		InstanceBaseData* decal = instance->base_data;
		RendererTextureStorage::decal_instance_set_sorting_offset(
			decal->instance, instance->sorting_offset);
	}
}

void RendererSceneCull::instance_geometry_set_transparency(RID p_instance, float p_transparency)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->transparency = p_transparency;

	if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
		InstanceBaseData* geom = instance->base_data;
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_transparency(p_transparency);
	}
}

void RendererSceneCull::instance_set_transform(RID p_instance, const Transform3D& p_transform)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->transform == p_transform) {
		return; // Must be checked to avoid worst evil.
	}

#ifdef DEBUG_ENABLED

	for (int i = 0; i < 4; i++) {
		const Vector3& v = i < 3 ? p_transform.basis.rows[i] : p_transform.origin;
		ERR_FAIL_COND(!v.is_finite());
	}

#endif
	instance->transform = p_transform;
	_instance_queue_update(instance, true);
}

void RendererSceneCull::instance_set_blend_shape_weight(RID p_instance, int p_shape, float p_weight)
{
}

void RendererSceneCull::instance_set_surface_override_material(
	RID p_instance, int p_surface, RID p_material)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->base_type == RSE::INSTANCE_MESH) {
		// may not have been updated yet, may also have not been set yet. When updated will be
		// correcte, worst case
		instance->materials.resize(
			MAX(p_surface + 1, RendererMeshStorage::mesh_get_surface_count(instance->base)));
	}

	ERR_FAIL_INDEX(p_surface, instance->materials.size());

	instance->materials.write[p_surface] = p_material;

	_instance_queue_update(instance, false, true);
}

void RendererSceneCull::instance_set_visible(RID p_instance, bool p_visible)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->visible == p_visible) {
		return;
	}

	instance->visible = p_visible;

	if (p_visible) {
		if (instance->scenario != nullptr) {
			_instance_queue_update(instance, true, false);
		}
	}
	else if ((instance->indexer_id != nullptr)) {
		_unpair_instance(instance);
	}

	if (instance->base_type == RSE::INSTANCE_LIGHT) {
		InstanceBaseData* light = instance->base_data;
		if (instance->scenario &&
			RendererLightStorage::light_get_type(instance->base) != RSE::LIGHT_DIRECTIONAL &&
			light->bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
			if (p_visible) {
				instance->scenario->dynamic_lights.push_back(light->instance);
			}
			else {
				instance->scenario->dynamic_lights.erase(light->instance);
			}
		}
	}

	if (instance->base_type == RSE::INSTANCE_PARTICLES_COLLISION) {
		InstanceBaseData* collision = instance->base_data;
		RendererParticlesStorage::particles_collision_instance_set_active(
			collision->instance, p_visible);
	}

	if (instance->base_type == RSE::INSTANCE_FOG_VOLUME) {
		InstanceBaseData* volume = instance->base_data;
		data->scene_render->fog_volume_instance_set_active(volume->instance, p_visible);
	}

	if (instance->base_type == RSE::INSTANCE_OCCLUDER) {
		if (instance->scenario) {
			RendererSceneOcclusionCull::scenario_set_instance(instance->scenario->self, p_instance,
				instance->base, instance->transform, p_visible);
		}
	}
}

void RendererSceneCull::instance_teleport(RID p_instance)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);
	instance->teleported = true;
}

void RendererSceneCull::instance_set_custom_aabb(RID p_instance, AABB p_aabb)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (p_aabb != AABB()) {
		// Set custom AABB
		if (instance->custom_aabb == nullptr) {
			instance->custom_aabb = memnew(AABB);
		}
		*instance->custom_aabb = p_aabb;

	}
	else {
		// Clear custom AABB
		if (instance->custom_aabb != nullptr) {
			memdelete(instance->custom_aabb);
			instance->custom_aabb = nullptr;
		}
	}

	if (instance->scenario) {
		_instance_queue_update(instance, true, false);
	}
}

void RendererSceneCull::instance_attach_skeleton(RID p_instance, RID p_skeleton)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->skeleton == p_skeleton) {
		return;
	}

	instance->skeleton = p_skeleton;

	if (p_skeleton.is_valid()) {
		// update the dependency now, so if cleared, we remove it
		RendererMeshStorage::skeleton_update_dependency(p_skeleton, &instance->dependency_tracker);
	}

	_instance_queue_update(instance, true, true);

	if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
		_instance_update_mesh_instance(instance);

		InstanceBaseData* geom = instance->base_data;
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_skeleton(p_skeleton);
	}
}

void RendererSceneCull::instance_set_extra_visibility_margin(RID p_instance, real_t p_margin)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->extra_margin = p_margin;
	_instance_queue_update(instance, true, false);
}

void RendererSceneCull::instance_set_ignore_culling(RID p_instance, bool p_enabled)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);
	instance->ignore_all_culling = p_enabled;

	if (instance->scenario && instance->array_index >= 0) {
		InstanceData& idata = instance->scenario->instance_data[instance->array_index];
		if (instance->ignore_all_culling) {
			idata.flags |= InstanceData::FLAG_IGNORE_ALL_CULLING;
		}
		else {
			idata.flags &= ~InstanceData::FLAG_IGNORE_ALL_CULLING;
		}
	}
}

void RendererSceneCull::instance_geometry_set_flag(
	RID p_instance, RSE::InstanceFlags p_flags, bool p_enabled)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	// ERR_FAIL_COND(((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK));

	switch (p_flags) {
	case RSE::INSTANCE_FLAG_USE_BAKED_LIGHT: {
		instance->baked_light = p_enabled;

		if (instance->scenario && instance->array_index >= 0) {
			InstanceData& idata = instance->scenario->instance_data[instance->array_index];
			if (instance->baked_light) {
				idata.flags |= InstanceData::FLAG_USES_BAKED_LIGHT;
			}
			else {
				idata.flags &= ~InstanceData::FLAG_USES_BAKED_LIGHT;
			}
		}

		if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
			InstanceBaseData* geom = instance->base_data;
			ERR_FAIL_NULL(geom->geometry_instance);
			geom->geometry_instance->set_use_baked_light(p_enabled);
		}

	} break;
	case RSE::INSTANCE_FLAG_USE_DYNAMIC_GI: {
		if (p_enabled == instance->dynamic_gi) {
			// bye, redundant
			return;
		}

		if ((instance->indexer_id != nullptr)) {
			_unpair_instance(instance);
			_instance_queue_update(instance, true, true);
		}

		// once out of octree, can be changed
		instance->dynamic_gi = p_enabled;

		if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
			InstanceBaseData* geom = instance->base_data;
			ERR_FAIL_NULL(geom->geometry_instance);
			geom->geometry_instance->set_use_dynamic_gi(p_enabled);
		}

	} break;
	case RSE::INSTANCE_FLAG_DRAW_NEXT_FRAME_IF_VISIBLE: {
		instance->redraw_if_visible = p_enabled;

		if (instance->scenario && instance->array_index >= 0) {
			InstanceData& idata = instance->scenario->instance_data[instance->array_index];
			if (instance->redraw_if_visible) {
				idata.flags |= InstanceData::FLAG_REDRAW_IF_VISIBLE;
			}
			else {
				idata.flags &= ~InstanceData::FLAG_REDRAW_IF_VISIBLE;
			}
		}

	} break;
	case RSE::INSTANCE_FLAG_IGNORE_OCCLUSION_CULLING: {
		instance->ignore_occlusion_culling = p_enabled;

		if (instance->scenario && instance->array_index >= 0) {
			InstanceData& idata = instance->scenario->instance_data[instance->array_index];
			if (instance->ignore_occlusion_culling) {
				idata.flags |= InstanceData::FLAG_IGNORE_OCCLUSION_CULLING;
			}
			else {
				idata.flags &= ~InstanceData::FLAG_IGNORE_OCCLUSION_CULLING;
			}
		}
	} break;
	default: {
	}
	}
}

void RendererSceneCull::instance_geometry_set_cast_shadows_setting(
	RID p_instance, RSE::ShadowCastingSetting p_shadow_casting_setting)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->cast_shadows = p_shadow_casting_setting;

	if (instance->scenario && instance->array_index >= 0) {
		InstanceData& idata = instance->scenario->instance_data[instance->array_index];

		if (instance->cast_shadows != RSE::SHADOW_CASTING_SETTING_OFF) {
			idata.flags |= InstanceData::FLAG_CAST_SHADOWS;
		}
		else {
			idata.flags &= ~InstanceData::FLAG_CAST_SHADOWS;
		}

		if (instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_SHADOWS_ONLY) {
			idata.flags |= InstanceData::FLAG_CAST_SHADOWS_ONLY;
		}
		else {
			idata.flags &= ~InstanceData::FLAG_CAST_SHADOWS_ONLY;
		}
	}

	if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
		InstanceBaseData* geom = instance->base_data;
		ERR_FAIL_NULL(geom->geometry_instance);

		geom->geometry_instance->set_cast_double_sided_shadows(
			instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_DOUBLE_SIDED);
	}

	_instance_queue_update(instance, false, true);
}

void RendererSceneCull::instance_geometry_set_material_override(RID p_instance, RID p_material)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->material_override = p_material;
	_instance_queue_update(instance, false, true);

	if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
		InstanceBaseData* geom = instance->base_data;
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_material_override(p_material);
	}
}

void RendererSceneCull::instance_geometry_set_material_overlay(RID p_instance, RID p_material)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->material_overlay = p_material;
	_instance_queue_update(instance, false, true);

	if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
		InstanceBaseData* geom = instance->base_data;
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_material_overlay(p_material);
	}
}

void RendererSceneCull::instance_geometry_set_visibility_range(RID p_instance, float p_min,
	float p_max, float p_min_margin, float p_max_margin, RSE::VisibilityRangeFadeMode p_fade_mode)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->visibility_range_begin = p_min;
	instance->visibility_range_end = p_max;
	instance->visibility_range_begin_margin = p_min_margin;
	instance->visibility_range_end_margin = p_max_margin;
	instance->visibility_range_fade_mode = p_fade_mode;

	_update_instance_visibility_dependencies(instance);

	if (instance->scenario && instance->visibility_index != -1) {
		InstanceVisibilityData& vd =
			instance->scenario->instance_visibility[instance->visibility_index];
		tuple_get<5>(vd) = instance->visibility_range_begin;
		tuple_get<6>(vd) = instance->visibility_range_end;
		tuple_get<7>(vd) = instance->visibility_range_begin_margin;
		tuple_get<8>(vd) = instance->visibility_range_end_margin;
		tuple_get<2>(vd) = p_fade_mode;
	}
}

void RendererSceneCull::instance_set_visibility_parent(RID p_instance, RID p_parent_instance)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	Instance* old_parent = instance->visibility_parent;
	if (old_parent) {
		old_parent->visibility_dependencies.erase(instance);
		instance->visibility_parent = nullptr;
		_update_instance_visibility_depth(old_parent);
	}

	Instance* parent = data->instance_owner.get_or_null(p_parent_instance);
	ERR_FAIL_COND(p_parent_instance.is_valid() && !parent);

	if (parent) {
		parent->visibility_dependencies.insert(instance);
		instance->visibility_parent = parent;

		bool cycle_detected = _update_instance_visibility_depth(parent);
		if (cycle_detected) {
			ERR_PRINT("Cycle detected in the visibility dependencies tree. The latest change to "
					  "visibility_parent will have no effect.");
			parent->visibility_dependencies.erase(instance);
			instance->visibility_parent = nullptr;
		}
	}

	_update_instance_visibility_dependencies(instance);
}

bool RendererSceneCull::_update_instance_visibility_depth(Instance* p_instance)
{
	bool cycle_detected = false;
	HashSet<Instance*> traversed_nodes;

	{
		Instance* instance = p_instance;
		while (instance) {
			if (!instance->visibility_dependencies.is_empty()) {
				uint32_t depth = 0;
				for (const Instance* E : instance->visibility_dependencies) {
					depth = MAX(depth, E->visibility_dependencies_depth);
				}
				instance->visibility_dependencies_depth = depth + 1;
			}
			else {
				instance->visibility_dependencies_depth = 0;
			}

			if (instance->scenario && instance->visibility_index != -1) {
				instance->scenario->instance_visibility.move(
					instance->visibility_index, instance->visibility_dependencies_depth);
			}

			traversed_nodes.insert(instance);

			instance = instance->visibility_parent;
			if (traversed_nodes.has(instance)) {
				cycle_detected = true;
				break;
			}
		}
	}

	return cycle_detected;
}

void RendererSceneCull::_update_instance_visibility_dependencies(Instance* p_instance)
{
	bool is_geometry_instance =
		((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && p_instance->base_data;
	bool has_visibility_range =
		p_instance->visibility_range_begin > 0.0 || p_instance->visibility_range_end > 0.0;
	bool needs_visibility_cull =
		has_visibility_range && is_geometry_instance && p_instance->array_index != -1;

	if (!needs_visibility_cull && p_instance->visibility_index != -1) {
		p_instance->scenario->instance_visibility.remove_at(p_instance->visibility_index);
		p_instance->visibility_index = -1;
	}
	else if (needs_visibility_cull && p_instance->visibility_index == -1) {
		InstanceVisibilityData vd = make_instance_visibility_data();
		tuple_get<4>(vd) = p_instance;
		tuple_get<5>(vd) = p_instance->visibility_range_begin;
		tuple_get<6>(vd) = p_instance->visibility_range_end;
		tuple_get<7>(vd) = p_instance->visibility_range_begin_margin;
		tuple_get<8>(vd) = p_instance->visibility_range_end_margin;
		tuple_get<3>(vd) = p_instance->transformed_aabb.get_center();
		tuple_get<1>(vd) = p_instance->array_index;
		tuple_get<2>(vd) = p_instance->visibility_range_fade_mode;

		p_instance->scenario->instance_visibility.insert(
			vd, p_instance->visibility_dependencies_depth);
	}

	if (p_instance->scenario && p_instance->array_index != -1) {
		InstanceData& idata = p_instance->scenario->instance_data[p_instance->array_index];
		idata.visibility_index = p_instance->visibility_index;

		if (is_geometry_instance) {
			if (has_visibility_range &&
				p_instance->visibility_range_fade_mode == RSE::VISIBILITY_RANGE_FADE_SELF) {
				bool begin_enabled = p_instance->visibility_range_begin > 0.0f;
				float begin_min =
					p_instance->visibility_range_begin - p_instance->visibility_range_begin_margin;
				float begin_max =
					p_instance->visibility_range_begin + p_instance->visibility_range_begin_margin;
				bool end_enabled = p_instance->visibility_range_end > 0.0f;
				float end_min =
					p_instance->visibility_range_end - p_instance->visibility_range_end_margin;
				float end_max =
					p_instance->visibility_range_end + p_instance->visibility_range_end_margin;
				idata.instance_geometry->set_fade_range(
					begin_enabled, begin_min, begin_max, end_enabled, end_min, end_max);
			}
			else {
				idata.instance_geometry->set_fade_range(false, 0.0f, 0.0f, false, 0.0f, 0.0f);
			}
		}

		if ((has_visibility_range || p_instance->visibility_parent) &&
			(p_instance->visibility_index == -1 ||
				p_instance->visibility_dependencies_depth == 0)) {
			idata.flags |= InstanceData::FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK;
		}
		else {
			idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK;
		}

		if (p_instance->visibility_parent) {
			idata.parent_array_index = p_instance->visibility_parent->array_index;
		}
		else {
			idata.parent_array_index = -1;
			if (is_geometry_instance) {
				idata.instance_geometry->set_parent_fade_alpha(1.0f);
			}
		}
	}
}

void RendererSceneCull::instance_geometry_set_lightmap(
	RID p_instance, RID p_lightmap, const Rect2& p_lightmap_uv_scale, int p_slice_index)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->lightmap) {
		InstanceBaseData* lightmap_data = instance->lightmap->base_data;
		lightmap_data->users.erase(instance);
		instance->lightmap = nullptr;
	}

	Instance* lightmap_instance = data->instance_owner.get_or_null(p_lightmap);

	instance->lightmap = lightmap_instance;
	instance->lightmap_uv_scale = p_lightmap_uv_scale;
	instance->lightmap_slice_index = p_slice_index;

	RID lightmap_instance_rid;

	if (lightmap_instance) {
		InstanceBaseData* lightmap_data = lightmap_instance->base_data;
		lightmap_data->users.insert(instance);
		lightmap_instance_rid = lightmap_data->instance;
	}

	if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
		InstanceBaseData* geom = instance->base_data;
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_use_lightmap(
			lightmap_instance_rid, p_lightmap_uv_scale, p_slice_index);
	}
}

void RendererSceneCull::instance_geometry_set_lod_bias(RID p_instance, float p_lod_bias)
{
	Instance* instance = data->instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->lod_bias = p_lod_bias;

	if ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK && instance->base_data) {
		InstanceBaseData* geom = instance->base_data;
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_lod_bias(p_lod_bias);
	}
}

void RendererSceneCull::mesh_generate_pipelines(RID p_mesh, bool p_background_compilation)
{
	if (data->scene_render) {
		data->scene_render->mesh_generate_pipelines(p_mesh, p_background_compilation);
	}
}

uint32_t RendererSceneCull::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	return data->scene_render ? data->scene_render->get_pipeline_compilations(p_source) : 0;
}

void RendererSceneCull::_update_instance(Instance* p_instance)
{
	p_instance->version++;

	// When not using interpolation the transform is used straight.
	const Transform3D* instance_xform = &p_instance->transform;

	// Can possibly use the most up to date current transform here when using physics interpolation
	// ... uncomment the next line for this..
	// if (_interpolation_data.interpolation_enabled && p_instance->interpolated) {
	//    instance_xform = &p_instance->transform_curr;
	//}
	// However it does seem that using the interpolated transform (transform) works for keeping
	// AABBs up to date to avoid culling errors.

	if (p_instance->base_type == RSE::INSTANCE_LIGHT) {
		InstanceBaseData* light = p_instance->base_data;

		RendererLightStorage::light_instance_set_transform(light->instance, *instance_xform);
		RendererLightStorage::light_instance_set_aabb(
			light->instance, instance_xform->xform(p_instance->aabb));
		light->make_shadow_dirty();

		RSE::LightBakeMode bake_mode = RendererLightStorage::light_get_bake_mode(p_instance->base);
		if (RendererLightStorage::light_get_type(p_instance->base) != RSE::LIGHT_DIRECTIONAL &&
			bake_mode != light->bake_mode) {
			if (p_instance->visible && p_instance->scenario &&
				light->bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
				p_instance->scenario->dynamic_lights.erase(light->instance);
			}

			light->bake_mode = bake_mode;

			if (p_instance->visible && p_instance->scenario &&
				light->bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
				p_instance->scenario->dynamic_lights.push_back(light->instance);
			}
		}

		uint32_t max_sdfgi_cascade =
			RendererLightStorage::light_get_max_sdfgi_cascade(p_instance->base);
		if (light->max_sdfgi_cascade != max_sdfgi_cascade) {
			light->max_sdfgi_cascade =
				max_sdfgi_cascade; // should most likely make sdfgi dirty in scenario
		}
		light->cull_mask = RendererLightStorage::light_get_cull_mask(p_instance->base);
	}
	else if (p_instance->base_type == RSE::INSTANCE_REFLECTION_PROBE) {
		InstanceBaseData* reflection_probe = p_instance->base_data;

		RendererLightStorage::reflection_probe_instance_set_transform(
			reflection_probe->instance, *instance_xform);

		if (p_instance->scenario && p_instance->array_index >= 0) {
			InstanceData& idata = p_instance->scenario->instance_data[p_instance->array_index];
			idata.flags |= InstanceData::FLAG_REFLECTION_PROBE_DIRTY;
		}
	}
	else if (p_instance->base_type == RSE::INSTANCE_DECAL) {
		InstanceBaseData* decal = p_instance->base_data;

		RendererTextureStorage::decal_instance_set_transform(decal->instance, *instance_xform);
		decal->cull_mask = RendererTextureStorage::decal_get_cull_mask(p_instance->base);
	}
	else if (p_instance->base_type == RSE::INSTANCE_LIGHTMAP) {
		InstanceBaseData* lightmap = p_instance->base_data;

		RendererLightStorage::lightmap_instance_set_transform(lightmap->instance, *instance_xform);
	}
	else if (p_instance->base_type == RSE::INSTANCE_VOXEL_GI) {
		InstanceBaseData* voxel_gi = p_instance->base_data;

		data->scene_render->voxel_gi_instance_set_transform_to_data(
			voxel_gi->probe_instance, *instance_xform);
	}
	else if (p_instance->base_type == RSE::INSTANCE_PARTICLES) {
		RendererParticlesStorage::particles_set_emission_transform(p_instance->base, *instance_xform);
	}
	else if (p_instance->base_type == RSE::INSTANCE_PARTICLES_COLLISION) {
		InstanceBaseData* collision = p_instance->base_data;

		// remove materials no longer used and un-own them
		if (RendererParticlesStorage::particles_collision_is_heightfield(p_instance->base)) {
			data->heightfield_particle_colliders_update_list.insert(p_instance);
		}
		RendererParticlesStorage::particles_collision_instance_set_transform(
			collision->instance, *instance_xform);
		collision->cull_mask =
			RendererParticlesStorage::particles_collision_get_cull_mask(p_instance->base);
	}
	else if (p_instance->base_type == RSE::INSTANCE_FOG_VOLUME) {
		InstanceBaseData* volume = p_instance->base_data;
		data->scene_render->fog_volume_instance_set_transform(volume->instance, *instance_xform);
	}
	else if (p_instance->base_type == RSE::INSTANCE_OCCLUDER) {
		if (p_instance->scenario) {
			RendererSceneOcclusionCull::scenario_set_instance(p_instance->scenario->self,
				p_instance->self, p_instance->base, *instance_xform, p_instance->visible);
		}
	}
	else if (p_instance->base_type == RSE::INSTANCE_NONE) {
		return;
	}

	if (!p_instance->aabb.has_surface()) {
		return;
	}

	if (p_instance->base_type == RSE::INSTANCE_LIGHTMAP) {
		// if this moved, update the captured objects
		InstanceBaseData* lightmap_data = p_instance->base_data;
		// erase dependencies, since no longer a lightmap

		for (Instance* E : lightmap_data->geometries) {
			Instance* geom = E;
			_instance_queue_update(geom, true, false);
		}
	}

	AABB new_aabb;
	new_aabb = instance_xform->xform(p_instance->aabb);
	p_instance->transformed_aabb = new_aabb;

	if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
		InstanceBaseData* geom = p_instance->base_data;
		// make sure lights are updated if it casts shadow

		if (geom->can_cast_shadows) {
			for (const Instance* E : geom->lights) {
				InstanceBaseData* light = E->base_data;
				light->make_shadow_dirty();
			}
		}

		if (!p_instance->lightmap && geom->lightmap_captures.size()) {
			// affected by lightmap captures, must update capture info!
			_update_instance_lightmap_captures(p_instance);
		}
		else {
			if (!p_instance->lightmap_sh.is_empty()) {
				p_instance->lightmap_sh.clear();		// don't need SH
				p_instance->lightmap_target_sh.clear(); // don't need SH
				ERR_FAIL_NULL(geom->geometry_instance);
				geom->geometry_instance->set_lightmap_capture(nullptr);
			}
		}

		ERR_FAIL_NULL(geom->geometry_instance);

		geom->geometry_instance->set_transform(
			*instance_xform, p_instance->aabb, p_instance->transformed_aabb);
		if (p_instance->teleported) {
			geom->geometry_instance->reset_motion_vectors();
		}
	}

	// note: we had to remove is equal approx check here, it meant that det == 0.000004 won't work,
	// which is the case for some of our scenes.
	if (p_instance->scenario == nullptr || !p_instance->visible ||
		instance_xform->basis.determinant() == 0) {
		p_instance->prev_transformed_aabb = p_instance->transformed_aabb;
		return;
	}

	// quantize to improve moving object performance
	AABB bvh_aabb = p_instance->transformed_aabb;

	if ((p_instance->indexer_id != nullptr) && bvh_aabb != p_instance->prev_transformed_aabb) {
		// assume motion, see if bounds need to be quantized
		AABB motion_aabb = bvh_aabb.merge(p_instance->prev_transformed_aabb);
		float motion_longest_axis = motion_aabb.get_longest_axis_size();
		float longest_axis = p_instance->transformed_aabb.get_longest_axis_size();

		if (motion_longest_axis < longest_axis * 2) {
			// moved but not a lot, use motion aabb quantizing
			float quantize_size =
				Math::pow(2.0, Math::ceil(Math::log(motion_longest_axis) / Math::log(2.0))) *
				0.5; // one fifth
			bvh_aabb.quantize(quantize_size);
		}
	}

	if (!(p_instance->indexer_id != nullptr)) {
		if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
			p_instance->indexer_id =
				p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY].insert(
					bvh_aabb, p_instance);
		}
		else {
			p_instance->indexer_id =
				p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES].insert(
					bvh_aabb, p_instance);
		}

		p_instance->array_index = p_instance->scenario->instance_data.size();
		InstanceData idata;
		idata.instance = p_instance;
		idata.layer_mask = p_instance->layer_mask;
		idata.flags = p_instance->base_type; // changing it means de-indexing, so this never needs
											 // to be changed later
		idata.base_rid = p_instance->base;
		idata.parent_array_index =
			p_instance->visibility_parent ? p_instance->visibility_parent->array_index : -1;
		idata.visibility_index = p_instance->visibility_index;
		idata.occlusion_timeout = 0;

		for (Instance* E : p_instance->visibility_dependencies) {
			Instance* dep_instance = E;
			if (dep_instance->array_index != -1) {
				dep_instance->scenario->instance_data[dep_instance->array_index]
					.parent_array_index = p_instance->array_index;
			}
		}

		switch (p_instance->base_type) {
		case RSE::INSTANCE_MESH:
		case RSE::INSTANCE_MULTIMESH:
		case RSE::INSTANCE_PARTICLES: {
			InstanceBaseData* geom = p_instance->base_data;
			idata.instance_geometry = geom->geometry_instance;
		} break;
		case RSE::INSTANCE_LIGHT: {
			InstanceBaseData* light_data = p_instance->base_data;
			idata.instance_data_rid = light_data->instance.get_id();
			light_data->uses_projector = RendererLightStorage::light_has_projector(p_instance->base);
			light_data->uses_softshadow =
				RendererLightStorage::light_get_type(p_instance->base) == RSE::LIGHT_AREA ||
				RendererLightStorage::light_get_param(p_instance->base, RSE::LIGHT_PARAM_SIZE) >
					CMP_EPSILON;
		} break;
		case RSE::INSTANCE_REFLECTION_PROBE: {
			idata.instance_data_rid = p_instance->base_data->instance.get_id();
		} break;
		case RSE::INSTANCE_DECAL: {
			idata.instance_data_rid = p_instance->base_data->instance.get_id();
		} break;
		case RSE::INSTANCE_LIGHTMAP: {
			idata.instance_data_rid = p_instance->base_data->instance.get_id();
		} break;
		case RSE::INSTANCE_VOXEL_GI: {
			idata.instance_data_rid = p_instance->base_data->probe_instance.get_id();
		} break;
		case RSE::INSTANCE_FOG_VOLUME: {
			idata.instance_data_rid = p_instance->base_data->instance.get_id();
		} break;
		case RSE::INSTANCE_VISIBLITY_NOTIFIER: {
			idata.visibility_notifier = p_instance->base_data;
		} break;
		default: {
		}
		}

		if (p_instance->base_type == RSE::INSTANCE_REFLECTION_PROBE) {
			// always dirty when added
			idata.flags |= InstanceData::FLAG_REFLECTION_PROBE_DIRTY;
		}
		if (p_instance->cast_shadows != RSE::SHADOW_CASTING_SETTING_OFF) {
			idata.flags |= InstanceData::FLAG_CAST_SHADOWS;
		}
		if (p_instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_SHADOWS_ONLY) {
			idata.flags |= InstanceData::FLAG_CAST_SHADOWS_ONLY;
		}
		if (p_instance->redraw_if_visible) {
			idata.flags |= InstanceData::FLAG_REDRAW_IF_VISIBLE;
		}
		// dirty flags should not be set here, since no pairing has happened
		if (p_instance->baked_light) {
			idata.flags |= InstanceData::FLAG_USES_BAKED_LIGHT;
		}
		if (p_instance->mesh_instance.is_valid()) {
			idata.flags |= InstanceData::FLAG_USES_MESH_INSTANCE;
		}
		if (p_instance->ignore_occlusion_culling) {
			idata.flags |= InstanceData::FLAG_IGNORE_OCCLUSION_CULLING;
		}
		if (p_instance->ignore_all_culling) {
			idata.flags |= InstanceData::FLAG_IGNORE_ALL_CULLING;
		}

		p_instance->scenario->instance_data.push_back(idata);
		p_instance->scenario->instance_aabbs.push_back(
			InstanceBounds(p_instance->transformed_aabb));
		_update_instance_visibility_dependencies(p_instance);
	}
	else {
		if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
			p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY].update(
				p_instance->indexer_id, bvh_aabb);
		}
		else {
			p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES].update(
				p_instance->indexer_id, bvh_aabb);
		}
		p_instance->scenario->instance_aabbs[p_instance->array_index] =
			InstanceBounds(p_instance->transformed_aabb);
	}

	if (p_instance->visibility_index != -1) {
		tuple_get<3>(p_instance->scenario->instance_visibility[p_instance->visibility_index]) =
			p_instance->transformed_aabb.get_center();
	}

	// move instance and repair
	data->pair_pass++;

	PagedAllocator<InstancePair>* pair_allocator = &data->pair_allocator;
	SelfList<InstancePair>::List pairs_found;
	DynamicBVH* pair_bvh = nullptr;
	DynamicBVH* pair_bvh2 = nullptr;
	uint64_t pair_pass = data->pair_pass;
	uint32_t pair_mask = 0;

	if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
		pair_mask |= (1 << RSE::INSTANCE_LIGHT) | (1 << RSE::INSTANCE_VOXEL_GI) | (1 << RSE::INSTANCE_LIGHTMAP);
		if (p_instance->base_type == RSE::INSTANCE_PARTICLES) {
			pair_mask |= 1 << RSE::INSTANCE_PARTICLES_COLLISION;
		}
		pair_mask |= data->geometry_instance_pair_mask;
		pair_bvh2 = &p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES];
	}
	else if (p_instance->base_type == RSE::INSTANCE_LIGHT) {
		pair_mask |= RSE::INSTANCE_GEOMETRY_MASK;
		pair_bvh = &p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY];
		RSE::LightBakeMode bake_mode = RendererLightStorage::light_get_bake_mode(p_instance->base);
		if (bake_mode == RSE::LIGHT_BAKE_STATIC || bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
			pair_mask |= (1 << RSE::INSTANCE_VOXEL_GI);
			pair_bvh2 = &p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES];
		}
	}
	else if (p_instance->base_type == RSE::INSTANCE_LIGHTMAP ||
			 ((data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_REFLECTION_PROBE)) && p_instance->base_type == RSE::INSTANCE_REFLECTION_PROBE) ||
			 ((data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_DECAL)) && p_instance->base_type == RSE::INSTANCE_DECAL)) {
		pair_mask = RSE::INSTANCE_GEOMETRY_MASK;
		pair_bvh = &p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY];
	}
	else if (p_instance->base_type == RSE::INSTANCE_PARTICLES_COLLISION) {
		pair_mask = (1 << RSE::INSTANCE_PARTICLES);
		pair_bvh = &p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY];
	}
	else if (p_instance->base_type == RSE::INSTANCE_VOXEL_GI) {
		pair_mask = RSE::INSTANCE_GEOMETRY_MASK | (1 << RSE::INSTANCE_LIGHT);
		pair_bvh = &p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY];
		pair_bvh2 = &p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES];
	}

	auto pair_cb = [&](void* p_data) -> bool {
		Instance* other = (Instance*)p_data;
		if (p_instance != other && p_instance->transformed_aabb.intersects(other->transformed_aabb) && (pair_mask & (1 << other->base_type))) {
			other->pair_check = pair_pass;
			InstancePair* ip = pair_allocator->alloc();
			ip->a = p_instance;
			ip->b = other;
			pairs_found.add(&ip->list_a);
		}
		return false;
	};
	if (pair_bvh) {
		pair_bvh->aabb_query(p_instance->transformed_aabb, pair_cb);
	}
	if (pair_bvh2) {
		pair_bvh2->aabb_query(p_instance->transformed_aabb, pair_cb);
	}
	while (p_instance->pairs.first()) {
		InstancePair* ip = p_instance->pairs.first()->self();
		Instance* other_instance = p_instance == ip->a ? ip->b : ip->a;
		if (other_instance->pair_check != pair_pass) {
			_instance_unpair(p_instance, other_instance);
		}
		else {
			other_instance->pair_check = 0;
		}
		pair_allocator->free(ip);
	}
	while (pairs_found.first()) {
		InstancePair* ip = pairs_found.first()->self();
		pairs_found.remove(pairs_found.first());
		if (ip->b->pair_check == pair_pass) {
			_instance_pair(p_instance, ip->b);
		}
		ip->a->pairs.add(&ip->list_a);
		ip->b->pairs.add(&ip->list_b);
	}

	p_instance->prev_transformed_aabb = p_instance->transformed_aabb;
}

void RendererSceneCull::_unpair_instance(Instance* p_instance)
{
	if (!(p_instance->indexer_id != nullptr)) {
		return; // nothing to do
	}

	while (p_instance->pairs.first()) {
		InstancePair* pair = p_instance->pairs.first()->self();
		Instance* other_instance = p_instance == pair->a ? pair->b : pair->a;
		_instance_unpair(p_instance, other_instance);
		data->pair_allocator.free(pair);
	}

	if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
		p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY].remove(p_instance->indexer_id);
	}
	else {
		p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES].remove(p_instance->indexer_id);
	}

	p_instance->indexer_id = nullptr;

	// replace this by last
	int32_t swap_with_index = p_instance->scenario->instance_data.size() - 1;
	if (swap_with_index != p_instance->array_index) {
		Instance* swapped_instance = p_instance->scenario->instance_data[swap_with_index].instance;
		swapped_instance->array_index = p_instance->array_index; // swap
		p_instance->scenario->instance_data[p_instance->array_index] =
			p_instance->scenario->instance_data[swap_with_index];
		p_instance->scenario->instance_aabbs[p_instance->array_index] =
			p_instance->scenario->instance_aabbs[swap_with_index];

		if (swapped_instance->visibility_index != -1) {
			tuple_get<1>(swapped_instance->scenario->instance_visibility[swapped_instance->visibility_index]) =
				swapped_instance->array_index;
		}

		for (Instance* E : swapped_instance->visibility_dependencies) {
			Instance* dep_instance = E;
			if (dep_instance != p_instance && dep_instance->array_index != -1) {
				dep_instance->scenario->instance_data[dep_instance->array_index]
					.parent_array_index = swapped_instance->array_index;
			}
		}
	}

	// pop last
	p_instance->scenario->instance_data.pop_back();
	p_instance->scenario->instance_aabbs.pop_back();

	// uninitialize
	p_instance->array_index = -1;
	if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
		// Clear these now because the InstanceData containing the dirty flags is gone
		InstanceBaseData* geom = p_instance->base_data;
		ERR_FAIL_NULL(geom->geometry_instance);

		geom->geometry_instance->clear_light_instances();
		geom->geometry_instance->pair_reflection_probe_instances(nullptr, 0);
		geom->geometry_instance->pair_decal_instances(nullptr, 0);
		geom->geometry_instance->pair_voxel_gi_instances(nullptr, 0);
	}

	for (Instance* E : p_instance->visibility_dependencies) {
		Instance* dep_instance = E;
		if (dep_instance->array_index != -1) {
			dep_instance->scenario->instance_data[dep_instance->array_index].parent_array_index =
				-1;
			if ((1 << dep_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
				dep_instance->scenario->instance_data[dep_instance->array_index]
					.instance_geometry->set_parent_fade_alpha(1.0f);
			}
		}
	}

	_update_instance_visibility_dependencies(p_instance);
}

void RendererSceneCull::_update_instance_aabb(Instance* p_instance)
{
	AABB new_aabb;

	ERR_FAIL_COND(p_instance->base_type != RSE::INSTANCE_NONE && !p_instance->base.is_valid());

	switch (p_instance->base_type) {
	case RSE::INSTANCE_NONE: {
		// do nothing
	} break;
	case RSE::INSTANCE_MESH: {
		if (p_instance->custom_aabb) {
			new_aabb = *p_instance->custom_aabb;
		}
		else {
			new_aabb = RendererMeshStorage::mesh_get_aabb(p_instance->base, p_instance->skeleton);
		}

	} break;

	case RSE::INSTANCE_MULTIMESH: {
		if (p_instance->custom_aabb) {
			new_aabb = *p_instance->custom_aabb;
		}
		else {
			new_aabb = RendererMeshStorage::multimesh_get_aabb(p_instance->base);
		}

	} break;
	case RSE::INSTANCE_PARTICLES: {
		if (p_instance->custom_aabb) {
			new_aabb = *p_instance->custom_aabb;
		}
		else {
			new_aabb = RendererParticlesStorage::particles_get_aabb(p_instance->base);
		}

	} break;
	case RSE::INSTANCE_PARTICLES_COLLISION: {
		new_aabb = RendererParticlesStorage::particles_collision_get_aabb(p_instance->base);

	} break;
	case RSE::INSTANCE_FOG_VOLUME: {
		new_aabb = RendererFog::fog_volume_get_aabb(p_instance->base);
	} break;
	case RSE::INSTANCE_VISIBLITY_NOTIFIER: {
		new_aabb = RendererUtilities::visibility_notifier_get_aabb(p_instance->base);
	} break;
	case RSE::INSTANCE_LIGHT: {
		new_aabb = RendererLightStorage::light_get_aabb(p_instance->base);

	} break;
	case RSE::INSTANCE_REFLECTION_PROBE: {
		new_aabb = RendererLightStorage::reflection_probe_get_aabb(p_instance->base);

	} break;
	case RSE::INSTANCE_DECAL: {
		new_aabb = RendererTextureStorage::decal_get_aabb(p_instance->base);

	} break;
	case RSE::INSTANCE_VOXEL_GI: {
		new_aabb = RendererGI::voxel_gi_get_bounds(p_instance->base);

	} break;
	case RSE::INSTANCE_LIGHTMAP: {
		new_aabb = RendererLightStorage::lightmap_get_aabb(p_instance->base);

	} break;
	default: {
	}
	}

	if (p_instance->extra_margin) {
		new_aabb.grow_by(p_instance->extra_margin);
	}

	p_instance->aabb = new_aabb;
}

void RendererSceneCull::_update_instance_lightmap_captures(Instance* p_instance)
{
	bool first_set = p_instance->lightmap_sh.is_empty();
	p_instance->lightmap_sh.resize(9);		  // using SH
	p_instance->lightmap_target_sh.resize(9); // using SH
	Color* instance_sh = p_instance->lightmap_target_sh.ptrw();
	bool inside = false;
	Color accum_sh[9];
	float accum_blend = 0.0;

	InstanceBaseData* geom = p_instance->base_data;
	// Don't blend if only one lightmap affects the dynamic object.
	// This prevents ambient light from being pure black until the object has fully entered the
	// LightmapGI's AABB.
	const bool use_blending = geom->lightmap_captures.size() >= 2;

	for (Instance* E : geom->lightmap_captures) {
		Instance* lightmap = E;

		bool interior = RendererLightStorage::lightmap_is_interior(lightmap->base);

		if (inside && !interior) {
			continue; // we are inside, ignore exteriors
		}

		Transform3D to_bounds = lightmap->transform.affine_inverse();
		Vector3 center =
			p_instance->transform.xform(p_instance->aabb.get_center()); // use aabb center

		Vector3 lm_pos = to_bounds.xform(center);

		AABB bounds = RendererLightStorage::lightmap_get_aabb(lightmap->base);

		Color sh[9];
		RendererLightStorage::lightmap_tap_sh_light(lightmap->base, lm_pos, sh);

		// rotate it
		Basis rot = lightmap->transform.basis.orthonormalized();
		for (int i = 0; i < 3; i++) {
			real_t csh[9];
			for (int j = 0; j < 9; j++) {
				csh[j] = sh[j][i];
			}
			rot.rotate_sh(csh);
			for (int j = 0; j < 9; j++) {
				sh[j][i] = csh[j];
			}
		}

		Vector3 inner_pos =
			((lm_pos - bounds.position) / bounds.size) * 2.0 - Vector3(1.0, 1.0, 1.0);

		real_t blend = 1.0;
		if (use_blending) {
			blend =
				MAX(Math::abs(inner_pos.x), MAX(Math::abs(inner_pos.y), Math::abs(inner_pos.z)));
			// Make blend more rounded.
			blend = Math::lerp(inner_pos.length(), blend, blend);
			blend *= blend;
			blend = MAX(0.0, 1.0 - blend);
		}

		if (interior && !inside) {
			// do not blend, just replace
			for (int j = 0; j < 9; j++) {
				accum_sh[j] = sh[j] * blend;
			}
			accum_blend = blend;
			inside = true;
		}
		else {
			for (int j = 0; j < 9; j++) {
				accum_sh[j] += sh[j] * blend;
			}
			accum_blend += blend;
		}
	}

	if (accum_blend > 0.0) {
		for (int j = 0; j < 9; j++) {
			instance_sh[j] = accum_sh[j] / accum_blend;
			if (first_set) {
				p_instance->lightmap_sh.write[j] = instance_sh[j];
			}
		}
	}

	ERR_FAIL_NULL(geom->geometry_instance);
	geom->geometry_instance->set_lightmap_capture(p_instance->lightmap_sh.ptr());
}

void RendererSceneCull::_light_instance_setup_directional_shadow(int p_shadow_index,
	Instance* p_instance, const Transform3D p_cam_transform, const Projection& p_cam_projection,
	bool p_cam_orthogonal, bool p_cam_vaspect)
{
	// For later tight culling, the light culler needs to know the details of the directional light.
	data->light_culler->prepare_directional_light(p_instance, p_shadow_index);

	InstanceBaseData* light = p_instance->base_data;

	Transform3D light_transform = p_instance->transform;
	light_transform.orthonormalize(); // scale does not count on lights

	real_t max_distance = p_cam_projection.get_z_far();
	real_t shadow_max =
		RendererLightStorage::light_get_param(p_instance->base, RSE::LIGHT_PARAM_SHADOW_MAX_DISTANCE);
	if (shadow_max > 0 && !p_cam_orthogonal) { // its impractical (and leads to unwanted behaviors)
											   // to set max distance in orthogonal camera
		max_distance = MIN(shadow_max, max_distance);
	}
	max_distance = MAX(max_distance, p_cam_projection.get_z_near() + 0.001);
	real_t min_distance = MIN(p_cam_projection.get_z_near(), max_distance);

	real_t pancake_size =
		RendererLightStorage::light_get_param(p_instance->base, RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE);

	real_t range = max_distance - min_distance;

	int splits = 0;
	switch (RendererLightStorage::light_directional_get_shadow_mode(p_instance->base)) {
	case RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL:
		splits = 1;
		break;
	case RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS:
		splits = 2;
		break;
	case RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS:
		splits = 4;
		break;
	}

	real_t distances[5];

	distances[0] = min_distance;
	for (int i = 0; i < splits; i++) {
		distances[i + 1] =
			min_distance + RendererLightStorage::light_get_param(p_instance->base,
							   RSE::LightParam(RSE::LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET + i)) *
							   range;
	};

	distances[splits] = max_distance;

	real_t texture_size = RendererLightStorage::get_directional_light_shadow_size(light->instance);

	bool overlap = RendererLightStorage::light_directional_get_blend_splits(p_instance->base);

	data->cull_shadow_count = p_shadow_index + 1;
	tuple_get<3>(data->cull_shadows[p_shadow_index]) = splits;
	tuple_get<0>(data->cull_shadows[p_shadow_index]) = light->instance;
	tuple_get<1>(data->cull_shadows[p_shadow_index]) =
		RendererLightStorage::light_get_shadow_caster_mask(p_instance->base);

	for (int i = 0; i < splits; i++) {
		RENDER_TIMESTAMP("Cull DirectionalLight3D, Split " + itos(i));

		// setup a camera matrix for that range!
		Projection camera_matrix;

		real_t aspect = p_cam_projection.get_aspect();

		if (p_cam_orthogonal) {
			Vector2 vp_he = p_cam_projection.get_viewport_half_extents();

			camera_matrix.set_orthogonal(vp_he.y * 2.0, aspect,
				distances[(i == 0 || !overlap) ? i : i - 1], distances[i + 1], false);
		}
		else {
			real_t fov =
				p_cam_projection
					.get_fov(); // this is actually yfov, because set aspect tries to keep it
			camera_matrix.set_perspective(
				fov, aspect, distances[(i == 0 || !overlap) ? i : i - 1], distances[i + 1], true);
		}

		// obtain the frustum endpoints

		Vector3 endpoints[8]; // frustum plane endpoints
		bool res = camera_matrix.get_endpoints(p_cam_transform, endpoints);
		ERR_CONTINUE(!res);

		// obtain the light frustum ranges (given endpoints)

		Transform3D transform = light_transform; // discard scale and stabilize light

		Vector3 x_vec = transform.basis.get_column(Vector3::AXIS_X).normalized();
		Vector3 y_vec = transform.basis.get_column(Vector3::AXIS_Y).normalized();
		Vector3 z_vec = transform.basis.get_column(Vector3::AXIS_Z).normalized();
		// z_vec points against the camera, like in default opengl

		real_t x_min = 0.f, x_max = 0.f;
		real_t y_min = 0.f, y_max = 0.f;
		real_t z_min = 0.f, z_max = 0.f;

		// FIXME: z_max_cam is defined, computed, but not used below when setting up
		// ortho_camera. Commented out for now to fix warnings but should be investigated.
		real_t x_min_cam = 0.f, x_max_cam = 0.f;
		real_t y_min_cam = 0.f, y_max_cam = 0.f;
		real_t z_min_cam = 0.f;
		// real_t z_max_cam = 0.f;

		// real_t bias_scale = 1.0;
		// real_t aspect_bias_scale = 1.0;

		// used for culling

		for (int j = 0; j < 8; j++) {
			real_t d_x = x_vec.dot(endpoints[j]);
			real_t d_y = y_vec.dot(endpoints[j]);
			real_t d_z = z_vec.dot(endpoints[j]);

			if (j == 0 || d_x < x_min) {
				x_min = d_x;
			}
			if (j == 0 || d_x > x_max) {
				x_max = d_x;
			}

			if (j == 0 || d_y < y_min) {
				y_min = d_y;
			}
			if (j == 0 || d_y > y_max) {
				y_max = d_y;
			}

			if (j == 0 || d_z < z_min) {
				z_min = d_z;
			}
			if (j == 0 || d_z > z_max) {
				z_max = d_z;
			}
		}

		real_t radius = 0;
		real_t soft_shadow_expand = 0;
		Vector3 center;

		{
			// camera viewport stuff

			for (int j = 0; j < 8; j++) {
				center += endpoints[j];
			}
			center /= 8.0;

			// center=x_vec*(x_max-x_min)*0.5 + y_vec*(y_max-y_min)*0.5 + z_vec*(z_max-z_min)*0.5;

			for (int j = 0; j < 8; j++) {
				real_t d = center.distance_to(endpoints[j]);
				if (d > radius) {
					radius = d;
				}
			}

			radius *= texture_size / (texture_size - 2.0); // add a texel by each side

			z_min_cam = z_vec.dot(center) - radius;

			{
				float soft_shadow_angle =
					RendererLightStorage::light_get_param(p_instance->base, RSE::LIGHT_PARAM_SIZE);

				if (soft_shadow_angle > 0.0) {
					float z_range = (z_vec.dot(center) + radius + pancake_size) - z_min_cam;
					soft_shadow_expand = Math::tan(Math::deg_to_rad(soft_shadow_angle)) * z_range;

					x_max += soft_shadow_expand;
					y_max += soft_shadow_expand;

					x_min -= soft_shadow_expand;
					y_min -= soft_shadow_expand;
				}
			}

			// This trick here is what stabilizes the shadow (make potential jaggies to not move)
			// at the cost of some wasted resolution. Still, the quality increase is very well worth
			// it.
			const real_t unit = (radius + soft_shadow_expand) * 4.0 / texture_size;
			x_max_cam = Math::snapped(x_vec.dot(center) + radius + soft_shadow_expand, unit);
			x_min_cam = Math::snapped(x_vec.dot(center) - radius - soft_shadow_expand, unit);
			y_max_cam = Math::snapped(y_vec.dot(center) + radius + soft_shadow_expand, unit);
			y_min_cam = Math::snapped(y_vec.dot(center) - radius - soft_shadow_expand, unit);
		}

		// now that we know all ranges, we can proceed to make the light frustum planes, for culling
		// octree

		Vector<Plane> light_frustum_planes;
		light_frustum_planes.resize(6);

		// right/left
		light_frustum_planes.write[0] = Plane(x_vec, x_max);
		light_frustum_planes.write[1] = Plane(-x_vec, -x_min);
		// top/bottom
		light_frustum_planes.write[2] = Plane(y_vec, y_max);
		light_frustum_planes.write[3] = Plane(-y_vec, -y_min);
		// near/far
		light_frustum_planes.write[4] = Plane(z_vec, z_max + 1e6);
		light_frustum_planes.write[5] = Plane(-z_vec,
			-z_min); // z_min is ok, since casters further than far-light plane are not needed

		// a pre pass will need to be needed to determine the actual z-near to be used

		z_max = z_vec.dot(center) + radius + pancake_size;

		{
			Projection ortho_camera;
			real_t half_x = (x_max_cam - x_min_cam) * 0.5;
			real_t half_y = (y_max_cam - y_min_cam) * 0.5;

			ortho_camera.set_orthogonal(-half_x, half_x, -half_y, half_y, 0, (z_max - z_min_cam));

			Vector2 uv_scale(1.0 / (x_max_cam - x_min_cam), 1.0 / (y_max_cam - y_min_cam));

			Transform3D ortho_transform;
			ortho_transform.basis = transform.basis;
			ortho_transform.origin =
				x_vec * (x_min_cam + half_x) + y_vec * (y_min_cam + half_y) + z_vec * z_max;

			tuple_get<0>(tuple_get<2>(data->cull_shadows[p_shadow_index])[i]) = Frustum(light_frustum_planes);
			tuple_get<1>(tuple_get<2>(data->cull_shadows[p_shadow_index])[i]) = ortho_camera;
			tuple_get<2>(tuple_get<2>(data->cull_shadows[p_shadow_index])[i]) = ortho_transform;
			tuple_get<3>(tuple_get<2>(data->cull_shadows[p_shadow_index])[i]) = z_max - z_min_cam;
			tuple_get<4>(tuple_get<2>(data->cull_shadows[p_shadow_index])[i]) = distances[i + 1];
			tuple_get<5>(tuple_get<2>(data->cull_shadows[p_shadow_index])[i]) =
				radius * 2.0 / texture_size;
			tuple_get<6>(tuple_get<2>(data->cull_shadows[p_shadow_index])[i]) = (z_max - z_min_cam);
			tuple_get<7>(tuple_get<2>(data->cull_shadows[p_shadow_index])[i]) =
				z_max - z_vec.dot(p_cam_transform.origin);
			tuple_get<8>(tuple_get<2>(data->cull_shadows[p_shadow_index])[i]) = uv_scale;
		}
	}
}

bool RendererSceneCull::_light_instance_update_shadow(Instance* p_instance,
	const Transform3D p_cam_transform, const Projection& p_cam_projection, bool p_cam_orthogonal,
	bool p_cam_vaspect, RID p_shadow_atlas, Scenario* p_scenario, float p_screen_mesh_lod_threshold,
	uint32_t p_visible_layers)
{
	InstanceBaseData* light = p_instance->base_data;

	Transform3D light_transform = p_instance->transform;
	light_transform.orthonormalize(); // scale does not count on lights

	bool animated_material_found = false;

	switch (RendererLightStorage::light_get_type(p_instance->base)) {
	case RSE::LIGHT_DIRECTIONAL: {
	} break;
	case RSE::LIGHT_OMNI: {
		RSE::LightOmniShadowMode shadow_mode =
			RendererLightStorage::light_omni_get_shadow_mode(p_instance->base);

		if (shadow_mode == RSE::LIGHT_OMNI_SHADOW_DUAL_PARABOLOID ||
			!RendererLightStorage::light_instances_can_render_shadow_cube()) {
			if (data->max_shadows_used + 2 > MAX_UPDATE_SHADOWS) {
				return true;
			}
			for (int i = 0; i < 2; i++) {
				// using this one ensures that raster deferred will have it
				RENDER_TIMESTAMP("Cull OmniLight3D Shadow Paraboloid, Half " + itos(i));

				real_t radius =
					RendererLightStorage::light_get_param(p_instance->base, RSE::LIGHT_PARAM_RANGE);

				real_t z = i == 0 ? -1 : 1;
				Vector<Plane> planes;
				planes.resize(6);
				planes.write[0] = light_transform.xform(Plane(Vector3(0, 0, z), radius));
				planes.write[1] =
					light_transform.xform(Plane(Vector3(1, 0, z).normalized(), radius));
				planes.write[2] =
					light_transform.xform(Plane(Vector3(-1, 0, z).normalized(), radius));
				planes.write[3] =
					light_transform.xform(Plane(Vector3(0, 1, z).normalized(), radius));
				planes.write[4] =
					light_transform.xform(Plane(Vector3(0, -1, z).normalized(), radius));
				planes.write[5] = light_transform.xform(Plane(Vector3(0, 0, -z), 0));

				data->instance_shadow_cull_result.clear();

				Vector<Vector3> points =
					Geometry3D::compute_convex_mesh_points(&planes[0], planes.size());

				auto cull_convex = [](void* p_data) { data->instance_shadow_cull_result.push_back(static_cast<Instance*>(p_data)); return false; };

				p_scenario->indexers[Scenario::INDEXER_GEOMETRY].convex_query(
					planes.ptr(), planes.size(), points.ptr(), points.size(), cull_convex);

				RendererSceneRender::RenderShadowData& shadow_data =
					data->render_shadow_data[data->max_shadows_used++];

				if (!light->is_shadow_update_full()) {
					data->light_culler->cull_regular_light(data->instance_shadow_cull_result);
				}

				for (int j = 0; j < (int)data->instance_shadow_cull_result.size(); j++) {
					Instance* instance = data->instance_shadow_cull_result[j];
					const bool is_inactive_particle =
						(instance->base_type == RSE::INSTANCE_PARTICLES) &&
						RendererParticlesStorage::particles_is_inactive(instance->base);
					if (!instance->visible ||
						!((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) ||
						!instance->base_data->can_cast_shadows ||
						!(p_visible_layers & instance->layer_mask &
							RendererLightStorage::light_get_shadow_caster_mask(p_instance->base)) ||
						is_inactive_particle) {
						continue;
					}
					else {
						if (instance->base_data->material_is_animated) {
							animated_material_found = true;
						}

						if (instance->mesh_instance.is_valid()) {
							RendererMeshStorage::mesh_instance_check_for_update(
								instance->mesh_instance);
						}
					}

					shadow_data.second.push_back(instance->base_data->geometry_instance);
				}

				RendererMeshStorage::update_mesh_instances();

				RendererLightStorage::light_instance_set_shadow_transform(
					light->instance, Projection(), light_transform, radius, 0, i, 0);
				shadow_data.first.first = light->instance;
				shadow_data.first.second = i;
			}
		}
		else { // shadow cube

			if (data->max_shadows_used + 6 > MAX_UPDATE_SHADOWS) {
				return true;
			}

			real_t radius =
				RendererLightStorage::light_get_param(p_instance->base, RSE::LIGHT_PARAM_RANGE);
			real_t z_near = MIN(0.025f, radius);
			Projection cm;
			cm.set_perspective(90, 1, z_near, radius);

			for (int i = 0; i < 6; i++) {
				RENDER_TIMESTAMP("Cull OmniLight3D Shadow Cube, Side " + itos(i));
				// using this one ensures that raster deferred will have it

				static const Vector3 view_normals[6] = {Vector3(+1, 0, 0), Vector3(-1, 0, 0),
					Vector3(0, -1, 0), Vector3(0, +1, 0), Vector3(0, 0, +1), Vector3(0, 0, -1)};
				static const Vector3 view_up[6] = {Vector3(0, -1, 0), Vector3(0, -1, 0),
					Vector3(0, 0, -1), Vector3(0, 0, +1), Vector3(0, -1, 0), Vector3(0, -1, 0)};

				Transform3D xform =
					light_transform * Transform3D().looking_at(view_normals[i], view_up[i]);

				Vector<Plane> planes = cm.get_projection_planes(xform);

				data->instance_shadow_cull_result.clear();

				Vector<Vector3> points =
					Geometry3D::compute_convex_mesh_points(&planes[0], planes.size());

				auto cull_convex = [](void* p_data) { data->instance_shadow_cull_result.push_back(static_cast<Instance*>(p_data)); return false; };

				p_scenario->indexers[Scenario::INDEXER_GEOMETRY].convex_query(
					planes.ptr(), planes.size(), points.ptr(), points.size(), cull_convex);

				RendererSceneRender::RenderShadowData& shadow_data =
					data->render_shadow_data[data->max_shadows_used++];

				if (!light->is_shadow_update_full()) {
					data->light_culler->cull_regular_light(data->instance_shadow_cull_result);
				}

				for (int j = 0; j < (int)data->instance_shadow_cull_result.size(); j++) {
					Instance* instance = data->instance_shadow_cull_result[j];
					const bool is_inactive_particle =
						(instance->base_type == RSE::INSTANCE_PARTICLES) &&
						RendererParticlesStorage::particles_is_inactive(instance->base);
					if (!instance->visible ||
						!((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) ||
						!instance->base_data->can_cast_shadows ||
						!(p_visible_layers & instance->layer_mask &
							RendererLightStorage::light_get_shadow_caster_mask(p_instance->base)) ||
						is_inactive_particle) {
						continue;
					}
					else {
						if (instance->base_data->material_is_animated) {
							animated_material_found = true;
						}
						if (instance->mesh_instance.is_valid()) {
							RendererMeshStorage::mesh_instance_check_for_update(
								instance->mesh_instance);
						}
					}

					shadow_data.second.push_back(instance->base_data->geometry_instance);
				}

				RendererMeshStorage::update_mesh_instances();
				RendererLightStorage::light_instance_set_shadow_transform(
					light->instance, cm, xform, radius, 0, i, 0);

				shadow_data.first.first = light->instance;
				shadow_data.first.second = i;
			}

			// restore the regular DP matrix
			// RendererLightStorage::light_instance_set_shadow_transform(light->instance,
			// Projection(), light_transform, radius, 0, 0, 0);
		}

	} break;
	case RSE::LIGHT_SPOT: {
		RENDER_TIMESTAMP("Cull SpotLight3D Shadow");

		if (data->max_shadows_used + 1 > MAX_UPDATE_SHADOWS) {
			return true;
		}

		real_t radius =
			RendererLightStorage::light_get_param(p_instance->base, RSE::LIGHT_PARAM_RANGE);
		real_t angle =
			RendererLightStorage::light_get_param(p_instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE);
		real_t z_near = MIN(0.025f, radius);

		Projection cm;
		cm.set_perspective(angle * 2.0, 1.0, z_near, radius);

		Vector<Plane> planes = cm.get_projection_planes(light_transform);

		data->instance_shadow_cull_result.clear();

		Vector<Vector3> points = Geometry3D::compute_convex_mesh_points(&planes[0], planes.size());

		auto cull_convex = [](void* p_data) { data->instance_shadow_cull_result.push_back(static_cast<Instance*>(p_data)); return false; };

		p_scenario->indexers[Scenario::INDEXER_GEOMETRY].convex_query(
			planes.ptr(), planes.size(), points.ptr(), points.size(), cull_convex);

		RendererSceneRender::RenderShadowData& shadow_data = data->render_shadow_data[data->max_shadows_used++];

		if (!light->is_shadow_update_full()) {
			data->light_culler->cull_regular_light(data->instance_shadow_cull_result);
		}

		for (int j = 0; j < (int)data->instance_shadow_cull_result.size(); j++) {
			Instance* instance = data->instance_shadow_cull_result[j];
			const bool is_inactive_particle =
				(instance->base_type == RSE::INSTANCE_PARTICLES) &&
				RendererParticlesStorage::particles_is_inactive(instance->base);
			if (!instance->visible || !((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) ||
				!instance->base_data->can_cast_shadows ||
				!(p_visible_layers & instance->layer_mask &
					RendererLightStorage::light_get_shadow_caster_mask(p_instance->base)) ||
				is_inactive_particle) {
				continue;
			}
			else {
				if (instance->base_data->material_is_animated) {
					animated_material_found = true;
				}

				if (instance->mesh_instance.is_valid()) {
					RendererMeshStorage::mesh_instance_check_for_update(instance->mesh_instance);
				}
			}
			shadow_data.second.push_back(instance->base_data->geometry_instance);
		}

		RendererMeshStorage::update_mesh_instances();

		RendererLightStorage::light_instance_set_shadow_transform(
			light->instance, cm, light_transform, radius, 0, 0, 0);
		shadow_data.first.first = light->instance;
		shadow_data.first.second = 0;

	} break;
	case RSE::LIGHT_AREA: {
		if (data->max_shadows_used + 1 > MAX_UPDATE_SHADOWS) {
			return true;
		}
		RENDER_TIMESTAMP("Cull AreaLight3D Shadow Paraboloid");

		real_t radius =
			RendererLightStorage::light_get_param(p_instance->base, RSE::LIGHT_PARAM_RANGE);
		Vector2 half_size = RendererLightStorage::light_area_get_size(p_instance->base) / 2.0;

		real_t z = -1;
		Vector<Plane> planes;
		planes.resize(6);
		planes.write[0] = light_transform.xform(Plane(Vector3(0, 0, z), radius));
		planes.write[1] =
			light_transform.xform(Plane(Vector3(1, 0, 0).normalized(), radius + half_size.x));
		planes.write[2] =
			light_transform.xform(Plane(Vector3(-1, 0, 0).normalized(), radius + half_size.x));
		planes.write[3] =
			light_transform.xform(Plane(Vector3(0, 1, 0).normalized(), radius + half_size.y));
		planes.write[4] =
			light_transform.xform(Plane(Vector3(0, -1, 0).normalized(), radius + half_size.y));
		planes.write[5] = light_transform.xform(Plane(Vector3(0, 0, -z), 0));

		data->instance_shadow_cull_result.clear();

		Vector<Vector3> points = Geometry3D::compute_convex_mesh_points(&planes[0], planes.size());

		auto cull_convex = [](void* p_data) { data->instance_shadow_cull_result.push_back(static_cast<Instance*>(p_data)); return false; };

		p_scenario->indexers[Scenario::INDEXER_GEOMETRY].convex_query(
			planes.ptr(), planes.size(), points.ptr(), points.size(), cull_convex);

		RendererSceneRender::RenderShadowData& shadow_data = data->render_shadow_data[data->max_shadows_used++];

		if (!light->is_shadow_update_full()) {
			data->light_culler->cull_regular_light(data->instance_shadow_cull_result);
		}

		for (int j = 0; j < (int)data->instance_shadow_cull_result.size(); j++) {
			Instance* instance = data->instance_shadow_cull_result[j];
			const bool is_inactive_particle =
				(instance->base_type == RSE::INSTANCE_PARTICLES) &&
				RendererParticlesStorage::particles_is_inactive(instance->base);
			if (!instance->visible || !((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) ||
				!instance->base_data->can_cast_shadows ||
				!(p_visible_layers & instance->layer_mask &
					RendererLightStorage::light_get_shadow_caster_mask(p_instance->base)) ||
				is_inactive_particle) {
				continue;
			}
			else {
				if (instance->base_data->material_is_animated) {
					animated_material_found = true;
				}

				if (instance->mesh_instance.is_valid()) {
					RendererMeshStorage::mesh_instance_check_for_update(instance->mesh_instance);
				}
			}

			shadow_data.second.push_back(instance->base_data->geometry_instance);
		}

		RendererMeshStorage::update_mesh_instances();

		RendererLightStorage::light_instance_set_shadow_transform(
			light->instance, Projection(), light_transform, radius, 0, 0, 0);
		shadow_data.first.first = light->instance;
		shadow_data.first.second = 0;
	}
	}

	return animated_material_found;
}

template <bool p_fade_check>
int RendererSceneCull::_visibility_range_check(
	InstanceVisibilityData& r_vis_data, const Vector3& p_camera_pos, uint64_t p_viewport_mask)
{
	float dist = p_camera_pos.distance_to(tuple_get<3>(r_vis_data));
	const RSE::VisibilityRangeFadeMode& fade_mode = tuple_get<2>(r_vis_data);

	float begin_offset = -tuple_get<7>(r_vis_data);
	float end_offset = tuple_get<8>(r_vis_data);

	if (fade_mode == RSE::VISIBILITY_RANGE_FADE_DISABLED &&
		!(p_viewport_mask & tuple_get<0>(r_vis_data))) {
		begin_offset = -begin_offset;
		end_offset = -end_offset;
	}

	if (tuple_get<6>(r_vis_data) > 0.0f && dist > tuple_get<6>(r_vis_data) + end_offset) {
		tuple_get<0>(r_vis_data) &= ~p_viewport_mask;
		return -1;
	}
	else if (tuple_get<5>(r_vis_data) > 0.0f && dist < tuple_get<5>(r_vis_data) + begin_offset) {
		tuple_get<0>(r_vis_data) &= ~p_viewport_mask;
		return 1;
	}
	else {
		tuple_get<0>(r_vis_data) |= p_viewport_mask;
		if (p_fade_check) {
			if (fade_mode != RSE::VISIBILITY_RANGE_FADE_DISABLED) {
				tuple_get<9>(r_vis_data) = 1.0f;
				if (tuple_get<6>(r_vis_data) > 0.0f && dist > tuple_get<6>(r_vis_data) - end_offset) {
					if (fade_mode == RSE::VISIBILITY_RANGE_FADE_DEPENDENCIES) {
						tuple_get<9>(r_vis_data) =
							MIN(1.0f, (dist - (tuple_get<6>(r_vis_data) - end_offset)) /
										  (2.0f * tuple_get<8>(r_vis_data)));
					}
					return 2;
				}
				else if (tuple_get<5>(r_vis_data) > 0.0f &&
						   dist < tuple_get<5>(r_vis_data) - begin_offset) {
					if (fade_mode == RSE::VISIBILITY_RANGE_FADE_DEPENDENCIES) {
						tuple_get<9>(r_vis_data) =
							MIN(1.0f, 1.0 - (dist - (tuple_get<5>(r_vis_data) + begin_offset)) /
												(2.0f * tuple_get<7>(r_vis_data)));
					}
					return 2;
				}
			}
		}
		return 0;
	}
}

void RendererSceneCull::_scene_particles_set_view_axis(
	RID p_particles, const Vector3& p_axis, const Vector3& p_up_axis)
{
	RendererParticlesStorage::particles_set_view_axis(p_particles, p_axis, p_up_axis);
}

RID RendererSceneCull::_render_get_environment(RID p_camera, RID p_scenario)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	if (camera && data->scene_render->is_environment(tuple_get<8>(*camera))) {
		return tuple_get<8>(*camera);
	}

	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	if (!scenario) {
		return RID();
	}
	if (data->scene_render->is_environment(scenario->environment)) {
		return scenario->environment;
	}

	if (data->scene_render->is_environment(scenario->fallback_environment)) {
		return scenario->fallback_environment;
	}

	return RID();
}

RID RendererSceneCull::_render_get_compositor(RID p_camera, RID p_scenario)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	if (camera && data->scene_render->is_compositor(tuple_get<10>(*camera))) {
		return tuple_get<10>(*camera);
	}

	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	if (scenario && data->scene_render->is_compositor(scenario->compositor)) {
		return scenario->compositor;
	}

	return RID();
}

void RendererSceneCull::render_empty_scene(const Ref<RenderSceneBuffers>& p_render_buffers,
	RID p_scenario, RID p_shadow_atlas, float p_window_output_max_value)
{
#ifndef _3D_DISABLED
	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);

	RID environment;
	if (scenario->environment.is_valid()) {
		environment = scenario->environment;
	}
	else {
		environment = scenario->fallback_environment;
	}
	RID compositor = scenario->compositor;
	RENDER_TIMESTAMP("Render Empty 3D Scene");

	RendererSceneRender::CameraData camera_data;
	camera_data.set_camera(Transform3D(), Projection(), true, false);

	data->scene_render->render_scene(p_render_buffers, &camera_data, &camera_data,
		PagedArray<RenderGeometryInstance*>(), PagedArray<RID>(), PagedArray<RID>(),
		PagedArray<RID>(), PagedArray<RID>(), PagedArray<RID>(), PagedArray<RID>(), environment,
		RID(), compositor, p_shadow_atlas, RID(), scenario->reflection_atlas, RID(), 0, 0, nullptr,
		0, nullptr, 0, p_window_output_max_value, nullptr);
#endif
}

void RendererSceneCull::render_probes()
{
	/* REFLECTION PROBES */

	SelfList<InstanceBaseData>* ref_probe = data->reflection_probe_render_list.first();
	Vector<SelfList<InstanceBaseData>*> done_list;

	bool busy = false;

	if (ref_probe) {
		RENDER_TIMESTAMP("Render ReflectionProbes");

		while (ref_probe) {
			SelfList<InstanceBaseData>* next = ref_probe->next();
			RID base = ref_probe->self()->owner->base;

			switch (RendererLightStorage::reflection_probe_get_update_mode(base)) {
			case RSE::REFLECTION_PROBE_UPDATE_ONCE: {
				if (busy) { // Already rendering something.
					break;
				}

				bool done = _render_reflection_probe_step(
					ref_probe->self()->owner, ref_probe->self()->render_step);
				if (done) {
					done_list.push_back(ref_probe);
				}
				else {
					ref_probe->self()->render_step++;
				}

				busy = true; // Do not render another one of this kind.
			} break;
			case RSE::REFLECTION_PROBE_UPDATE_ALWAYS: {
				int step = 0;
				bool done = false;
				while (!done) {
					done = _render_reflection_probe_step(ref_probe->self()->owner, step);
					step++;
				}

				done_list.push_back(ref_probe);
			} break;
			}

			ref_probe = next;
		}

		// Now remove from our list
		for (SelfList<InstanceBaseData>* rp : done_list) {
			data->reflection_probe_render_list.remove(rp);
		}
	}

	/* VOXEL GIS */

	SelfList<InstanceBaseData>* voxel_gi = data->voxel_gi_update_list.first();

	if (voxel_gi) {
		RENDER_TIMESTAMP("Render VoxelGI");
	}

	while (voxel_gi) {
		SelfList<InstanceBaseData>* next = voxel_gi->next();

		InstanceBaseData* probe = voxel_gi->self();
		// Instance *instance_probe = probe->owner;

		// check if probe must be setup, but don't do if on the lighting thread

		bool cache_dirty = false;
		int cache_count = 0;
		{
			int light_cache_size = probe->light_cache.size();
			const InstanceBaseData::LightCache* caches = probe->light_cache.ptr();
			const RID* instance_caches = probe->light_instances.ptr();

			int idx = 0; // must count visible lights
			for (Instance* E : probe->lights) {
				Instance* instance = E;
				InstanceBaseData* instance_light = instance->base_data;
				if (!instance->visible) {
					continue;
				}
				if (cache_dirty) {
					// do nothing, since idx must count all visible lights anyway
				}
				else if (idx >= light_cache_size) {
					cache_dirty = true;
				}
				else {
					const InstanceBaseData::LightCache* cache = &caches[idx];

					if (instance_caches[idx] != instance_light->instance ||
						tuple_get<10>(*cache) != RendererLightStorage::light_has_shadow(instance->base) ||
						tuple_get<0>(*cache) != RendererLightStorage::light_get_type(instance->base) ||
						tuple_get<1>(*cache) != instance->transform ||
						tuple_get<2>(*cache) != RendererLightStorage::light_get_color(instance->base) ||
						tuple_get<3>(*cache) != RendererLightStorage::light_get_param(
											 instance->base, RSE::LIGHT_PARAM_ENERGY) ||
						tuple_get<4>(*cache) != RendererLightStorage::light_get_param(
												instance->base, RSE::LIGHT_PARAM_INTENSITY) ||
						tuple_get<5>(*cache) != RendererLightStorage::light_get_param(instance->base,
												  RSE::LIGHT_PARAM_INDIRECT_ENERGY) ||
						tuple_get<6>(*cache) != RendererLightStorage::light_get_param(
											 instance->base, RSE::LIGHT_PARAM_RANGE) ||
						tuple_get<7>(*cache) != RendererLightStorage::light_get_param(
												  instance->base, RSE::LIGHT_PARAM_ATTENUATION) ||
						tuple_get<8>(*cache) != RendererLightStorage::light_get_param(
												 instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE) ||
						tuple_get<9>(*cache) !=
							RendererLightStorage::light_get_param(
								instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION) ||
						tuple_get<12>(*cache) !=
							RendererLightStorage::light_area_get_size(instance->base) ||
						tuple_get<13>(*cache) !=
							RendererLightStorage::light_area_get_normalize_energy(instance->base) ||
						tuple_get<14>(*cache) !=
							RendererLightStorage::light_area_get_texture(instance->base)) {
						cache_dirty = true;
					}
				}

				idx++;
			}

			for (const Instance* instance : probe->owner->scenario->directional_lights) {
				InstanceBaseData* instance_light = instance->base_data;
				if (!instance->visible) {
					continue;
				}
				if (cache_dirty) {
					// do nothing, since idx must count all visible lights anyway
				}
				else if (idx >= light_cache_size) {
					cache_dirty = true;
				}
				else {
					const InstanceBaseData::LightCache* cache = &caches[idx];

					if (instance_caches[idx] != instance_light->instance ||
						tuple_get<10>(*cache) != RendererLightStorage::light_has_shadow(instance->base) ||
						tuple_get<0>(*cache) != RendererLightStorage::light_get_type(instance->base) ||
						tuple_get<1>(*cache) != instance->transform ||
						tuple_get<2>(*cache) != RendererLightStorage::light_get_color(instance->base) ||
						tuple_get<3>(*cache) != RendererLightStorage::light_get_param(
											 instance->base, RSE::LIGHT_PARAM_ENERGY) ||
						tuple_get<4>(*cache) != RendererLightStorage::light_get_param(
												instance->base, RSE::LIGHT_PARAM_INTENSITY) ||
						tuple_get<5>(*cache) != RendererLightStorage::light_get_param(instance->base,
												  RSE::LIGHT_PARAM_INDIRECT_ENERGY) ||
						tuple_get<6>(*cache) != RendererLightStorage::light_get_param(
											 instance->base, RSE::LIGHT_PARAM_RANGE) ||
						tuple_get<7>(*cache) != RendererLightStorage::light_get_param(
												  instance->base, RSE::LIGHT_PARAM_ATTENUATION) ||
						tuple_get<8>(*cache) != RendererLightStorage::light_get_param(
												 instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE) ||
						tuple_get<9>(*cache) !=
							RendererLightStorage::light_get_param(
								instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION) ||
						tuple_get<11>(*cache) !=
							RendererLightStorage::light_directional_get_sky_mode(instance->base)) {
						cache_dirty = true;
					}
				}

				idx++;
			}

			if (idx != light_cache_size) {
				cache_dirty = true;
			}

			cache_count = idx;
		}

		bool update_lights = data->scene_render->voxel_gi_needs_update(probe->probe_instance);

		if (cache_dirty) {
			probe->light_cache.resize(cache_count);
			probe->light_instances.resize(cache_count);

			if (cache_count) {
				InstanceBaseData::LightCache* caches = probe->light_cache.ptrw();
				RID* instance_caches = probe->light_instances.ptrw();

				int idx = 0; // must count visible lights
				for (Instance* E : probe->lights) {
					Instance* instance = E;
					InstanceBaseData* instance_light = instance->base_data;
					if (!instance->visible) {
						continue;
					}

					InstanceBaseData::LightCache* cache = &caches[idx];

					instance_caches[idx] = instance_light->instance;
					tuple_get<10>(*cache) = RendererLightStorage::light_has_shadow(instance->base);
					tuple_get<0>(*cache) = RendererLightStorage::light_get_type(instance->base);
					tuple_get<1>(*cache) = instance->transform;
					tuple_get<2>(*cache) = RendererLightStorage::light_get_color(instance->base);
					tuple_get<3>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_ENERGY);
					tuple_get<4>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_INTENSITY);
					tuple_get<5>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_INDIRECT_ENERGY);
					tuple_get<6>(*cache) =
						RendererLightStorage::light_get_param(instance->base, RSE::LIGHT_PARAM_RANGE);
					tuple_get<7>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_ATTENUATION);
					tuple_get<8>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE);
					tuple_get<9>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION);
					tuple_get<12>(*cache) = RendererLightStorage::light_area_get_size(instance->base);
					tuple_get<13>(*cache) =
						RendererLightStorage::light_area_get_normalize_energy(instance->base);
					tuple_get<14>(*cache) =
						RendererLightStorage::light_area_get_texture(instance->base);
					idx++;
				}
				for (const Instance* instance : probe->owner->scenario->directional_lights) {
					InstanceBaseData* instance_light = instance->base_data;
					if (!instance->visible) {
						continue;
					}

					InstanceBaseData::LightCache* cache = &caches[idx];

					instance_caches[idx] = instance_light->instance;
					tuple_get<10>(*cache) = RendererLightStorage::light_has_shadow(instance->base);
					tuple_get<0>(*cache) = RendererLightStorage::light_get_type(instance->base);
					tuple_get<1>(*cache) = instance->transform;
					tuple_get<2>(*cache) = RendererLightStorage::light_get_color(instance->base);
					tuple_get<3>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_ENERGY);
					tuple_get<4>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_INTENSITY);
					tuple_get<5>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_INDIRECT_ENERGY);
					tuple_get<6>(*cache) =
						RendererLightStorage::light_get_param(instance->base, RSE::LIGHT_PARAM_RANGE);
					tuple_get<7>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_ATTENUATION);
					tuple_get<8>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE);
					tuple_get<9>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION);
					tuple_get<11>(*cache) =
						RendererLightStorage::light_directional_get_sky_mode(instance->base);

					idx++;
				}
			}

			update_lights = true;
		}

		data->scene_cull_result.geometry_instances.clear();

		RID instance_pair_buffer[MAX_INSTANCE_PAIRS];

		for (Instance* E : probe->dynamic_geometries) {
			Instance* ins = E;
			if (!ins->visible) {
				continue;
			}
			InstanceBaseData* geom = ins->base_data;

			if (ins->scenario && ins->array_index >= 0 &&
				(ins->scenario->instance_data[ins->array_index].flags &
					InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY)) {
				uint32_t idx = 0;
				for (const Instance* F : geom->voxel_gi_instances) {
					InstanceBaseData* voxel_gi2 = F->base_data;

					instance_pair_buffer[idx++] = voxel_gi2->probe_instance;
					if (idx == MAX_INSTANCE_PAIRS) {
						break;
					}
				}

				ERR_FAIL_NULL(geom->geometry_instance);
				geom->geometry_instance->pair_voxel_gi_instances(instance_pair_buffer, idx);

				ins->scenario->instance_data[ins->array_index].flags &=
					~InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY;
			}

			ERR_FAIL_NULL(geom->geometry_instance);
			data->scene_cull_result.geometry_instances.push_back(geom->geometry_instance);
		}

		data->scene_render->voxel_gi_update(probe->probe_instance, update_lights, probe->light_instances,
			data->scene_cull_result.geometry_instances);

		data->voxel_gi_update_list.remove(voxel_gi);

		voxel_gi = next;
	}
}

void RendererSceneCull::render_particle_colliders()
{
	while (data->heightfield_particle_colliders_update_list.begin()) {
		Instance* hfpc = *data->heightfield_particle_colliders_update_list.begin();

		if (hfpc->scenario && hfpc->base_type == RSE::INSTANCE_PARTICLES_COLLISION &&
			RendererParticlesStorage::particles_collision_is_heightfield(hfpc->base)) {
			// update heightfield
			data->instance_cull_result.clear();
			data->scene_cull_result.geometry_instances.clear();

			const uint32_t hf_mask = RendererParticlesStorage::particles_collision_get_height_field_mask(hfpc->base);
			auto cull_aabb = [hf_mask](void* p_data) {
				Instance* inst = static_cast<Instance*>(p_data);
				if (!hf_mask || (inst->layer_mask & hf_mask)) {
					data->instance_cull_result.push_back(inst);
				}
				return false;
			};
			hfpc->scenario->indexers[Scenario::INDEXER_GEOMETRY].aabb_query(
				hfpc->transformed_aabb, cull_aabb);
			hfpc->scenario->indexers[Scenario::INDEXER_VOLUMES].aabb_query(
				hfpc->transformed_aabb, cull_aabb);

			for (int i = 0; i < (int)data->instance_cull_result.size(); i++) {
				Instance* instance = data->instance_cull_result[i];
				if (!instance ||
					!((1 << instance->base_type) &
						(RSE::INSTANCE_GEOMETRY_MASK &
							(~(1 << RSE::INSTANCE_PARTICLES))))) { // all but particles to avoid
																   // self collision
					continue;
				}
				InstanceBaseData* geom = instance->base_data;
				ERR_FAIL_NULL(geom->geometry_instance);
				data->scene_cull_result.geometry_instances.push_back(geom->geometry_instance)
;
			}

			data->scene_render->render_particle_collider_heightfield(
				hfpc->base, hfpc->transform, data->scene_cull_result.geometry_instances);
		}
		data->heightfield_particle_colliders_update_list.remove(
			data->heightfield_particle_colliders_update_list.begin());
	}
}

void RendererSceneCull::update_visibility_notifiers()
{
	SelfList<InstanceBaseData>* E = data->visible_notifier_list.first();
	while (E) {
		SelfList<InstanceBaseData>* N = E->next();

		InstanceBaseData* visibility_notifier = E->self();
		if (visibility_notifier->just_visible) {
			visibility_notifier->just_visible = false;

			RendererUtilities::visibility_notifier_call(
				visibility_notifier->base, true, Renderer::threaded);
		}
		else {
			if (visibility_notifier->visible_in_frame != RendererCompositor::get_frame_number()) {
				data->visible_notifier_list.remove(E);

				RendererUtilities::visibility_notifier_call(
					visibility_notifier->base, false, Renderer::threaded);
			}
		}
		E = N;
	}
}

void RendererSceneCull::set_scene_render(RendererSceneRender* p_scene_render)
{
	data->scene_render = p_scene_render;
	data->geometry_instance_pair_mask =
		p_scene_render ? p_scene_render->geometry_instance_get_pair_mask() : 0;
}

/* INTERPOLATION API */

void RendererSceneCull::update_interpolation_tick(bool p_process)
{
	// MultiMesh: Update interpolation in storage.
	RendererMeshStorage::update_interpolation_tick(p_process);
}

void RendererSceneCull::update_interpolation_frame(bool p_process)
{
	// MultiMesh: Update interpolation in storage.
	RendererMeshStorage::update_interpolation_frame(p_process);
}

void RendererSceneCull::set_physics_interpolation_enabled(bool p_enabled)
{
	data->interpolation_enabled = p_enabled;
}

void RendererSceneCull::initialize()
{
	if (data) {
		return;
	}
	data = memnew(Data);
	data->instance_cull_result.set_page_pool(&data->instance_cull_page_pool);
	data->instance_shadow_cull_result.set_page_pool(&data->instance_cull_page_pool);
	data->scene_cull_result.init(&data->rid_cull_page_pool,
		&data->geometry_instance_cull_page_pool, &data->instance_cull_page_pool);
	for (uint32_t i = 0; i < MAX_UPDATE_SHADOWS; i++) {
		data->render_shadow_data[i].second.set_page_pool(
			&data->geometry_instance_cull_page_pool);
	}
	for (uint32_t i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
		data->render_sdfgi_data[i].second.set_page_pool(
			&data->geometry_instance_cull_page_pool);
	}
	data->light_culler = memnew(RenderingLightCuller);
}

void RendererSceneCull::finalize()
{
	if (!data) {
		return;
	}
	data->instance_cull_result.reset();
	data->instance_shadow_cull_result.reset();

	for (uint32_t i = 0; i < MAX_UPDATE_SHADOWS; i++) {
		data->render_shadow_data[i].second.reset();
	}
	for (uint32_t i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
		data->render_sdfgi_data[i].second.reset();
	}

	data->scene_cull_result.reset();
	for (InstanceCullResult& thread : data->scene_cull_result_threads) {
		thread.reset();
	}
	data->scene_cull_result_threads.clear();

	if (data->light_culler) {
		memdelete(data->light_culler);
		data->light_culler = nullptr;
	}

	memdelete(data);
	data = nullptr;
}

bool RendererSceneCull::_render_reflection_probe_step(RendererSceneCull::Instance*, int)
{
	return true;
}

static void _scene_cull_update_dirty_instance(RendererSceneCull::Instance* p_instance)
{
	using namespace RendererSceneCull;

	if (p_instance->update_aabb) {
		RendererSceneCull::_update_instance_aabb(p_instance);
	}

	if (p_instance->update_dependencies) {
		p_instance->dependency_tracker.update_begin();

		if (p_instance->base.is_valid()) {
			RendererUtilities::base_update_dependency(p_instance->base, &p_instance->dependency_tracker);
		}

		if (p_instance->material_override.is_valid()) {
			RendererMaterialStorage::material_update_dependency(
				p_instance->material_override, &p_instance->dependency_tracker);
		}

		if (p_instance->material_overlay.is_valid()) {
			RendererMaterialStorage::material_update_dependency(
				p_instance->material_overlay, &p_instance->dependency_tracker);
		}

		if (p_instance->base_type == RSE::INSTANCE_MESH) {
			int new_mat_count = RendererMeshStorage::mesh_get_surface_count(p_instance->base);
			p_instance->materials.resize(new_mat_count);
			RendererSceneCull::_instance_update_mesh_instance(p_instance);
		}

		if (p_instance->base_type == RSE::INSTANCE_PARTICLES) {
			RID particle_material =
				RendererParticlesStorage::particles_get_process_material(p_instance->base);
			if (particle_material.is_valid()) {
				RendererMaterialStorage::material_update_dependency(
					particle_material, &p_instance->dependency_tracker);
			}
		}

		if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
			InstanceBaseData* geom = p_instance->base_data;

			bool can_cast_shadows = true;
			bool is_animated = false;

			p_instance->instance_uniforms.materials_start();

			if (p_instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_OFF) {
				can_cast_shadows = false;
			}

			if (p_instance->material_override.is_valid()) {
				if (!RendererMaterialStorage::material_casts_shadows(p_instance->material_override)) {
					can_cast_shadows = false;
				}
				is_animated = RendererMaterialStorage::material_is_animated(p_instance->material_override);
			}
			else if (p_instance->base_type == RSE::INSTANCE_MESH) {
				RID mesh = p_instance->base;
				if (mesh.is_valid()) {
					bool cast_shadows = false;
					for (int i = 0; i < p_instance->materials.size(); i++) {
						RID mat = p_instance->materials[i].is_valid()
									  ? p_instance->materials[i]
									  : RendererMeshStorage::mesh_surface_get_material(mesh, i);
						if (!mat.is_valid()) {
							cast_shadows = true;
						}
						else {
							if (RendererMaterialStorage::material_casts_shadows(mat)) {
								cast_shadows = true;
							}
							if (RendererMaterialStorage::material_is_animated(mat)) {
								is_animated = true;
							}
							RendererMaterialStorage::material_update_dependency(
								mat, &p_instance->dependency_tracker);
						}
					}
					if (!cast_shadows) {
						can_cast_shadows = false;
					}
				}
			}
			else if (p_instance->base_type == RSE::INSTANCE_MULTIMESH) {
				RID mesh = RendererMeshStorage::multimesh_get_mesh(p_instance->base);
				if (mesh.is_valid()) {
					bool cast_shadows = false;
					int sc = RendererMeshStorage::mesh_get_surface_count(mesh);
					for (int i = 0; i < sc; i++) {
						RID mat = RendererMeshStorage::mesh_surface_get_material(mesh, i);
						if (!mat.is_valid()) {
							cast_shadows = true;
						}
						else {
							if (RendererMaterialStorage::material_casts_shadows(mat)) {
								cast_shadows = true;
							}
							if (RendererMaterialStorage::material_is_animated(mat)) {
								is_animated = true;
							}
							RendererMaterialStorage::material_update_dependency(
								mat, &p_instance->dependency_tracker);
						}
					}
					if (!cast_shadows) {
						can_cast_shadows = false;
					}
					RendererUtilities::base_update_dependency(mesh, &p_instance->dependency_tracker);
				}
			}
			else if (p_instance->base_type == RSE::INSTANCE_PARTICLES) {
				bool cast_shadows = false;
				int dp = RendererParticlesStorage::particles_get_draw_passes(p_instance->base);
				for (int i = 0; i < dp; i++) {
					RID mesh = RendererParticlesStorage::particles_get_draw_pass_mesh(p_instance->base, i);
					if (!mesh.is_valid()) {
						continue;
					}
					int sc = RendererMeshStorage::mesh_get_surface_count(mesh);
					for (int j = 0; j < sc; j++) {
						RID mat = RendererMeshStorage::mesh_surface_get_material(mesh, j);
						if (!mat.is_valid()) {
							cast_shadows = true;
						}
						else {
							if (RendererMaterialStorage::material_casts_shadows(mat)) {
								cast_shadows = true;
							}
							if (RendererMaterialStorage::material_is_animated(mat)) {
								is_animated = true;
							}
							RendererMaterialStorage::material_update_dependency(
								mat, &p_instance->dependency_tracker);
						}
					}
				}
				if (!cast_shadows) {
					can_cast_shadows = false;
				}
			}

			if (p_instance->material_overlay.is_valid()) {
				can_cast_shadows =
					can_cast_shadows &&
					RendererMaterialStorage::material_casts_shadows(p_instance->material_overlay);
				is_animated =
					is_animated ||
					RendererMaterialStorage::material_is_animated(p_instance->material_overlay);
			}

			if (geom) {
				if (can_cast_shadows != geom->can_cast_shadows) {
					for (const Instance* E : geom->lights) {
						if (E->base_data) {
							E->base_data->make_shadow_dirty();
						}
					}
					geom->can_cast_shadows = can_cast_shadows;
				}
				geom->material_is_animated = is_animated;
			}
		}

		if (p_instance->skeleton.is_valid()) {
			RendererMeshStorage::skeleton_update_dependency(
				p_instance->skeleton, &p_instance->dependency_tracker);
		}

		p_instance->dependency_tracker.update_end();

		if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
			InstanceBaseData* geom = p_instance->base_data;
			ERR_FAIL_NULL(geom);
			ERR_FAIL_NULL(geom->geometry_instance);
			geom->geometry_instance->set_surface_materials(p_instance->materials);
		}
	}

	data->_instance_update_list.remove(&p_instance->update_item);

	RendererSceneCull::_update_instance(p_instance);

	p_instance->teleported = false;
	p_instance->update_aabb = false;
	p_instance->update_dependencies = false;
}

static void _scene_cull_update_dirty_instances()
{
	while (RendererSceneCull::data->_instance_update_list.first()) {
		_scene_cull_update_dirty_instance(
			RendererSceneCull::data->_instance_update_list.first()->self());
	}

	if (RendererUtilities::update_dirty_resources) {
		RendererUtilities::update_dirty_resources();
	}
}

void RendererSceneCull::update()
{
	if (!data) {
		return;
	}

	uint32_t rid_count = data->scenario_owner.get_rid_count();
	if (rid_count > 0) {
		RID* rids = (RID*)alloca(sizeof(RID) * rid_count);
		data->scenario_owner.fill_owned_buffer(rids);
		for (uint32_t i = 0; i < rid_count; i++) {
			Scenario* s = data->scenario_owner.get_or_null(rids[i]);
			if (s) {
				s->indexers[Scenario::INDEXER_GEOMETRY].optimize_incremental(
					data->indexer_update_iterations);
				s->indexers[Scenario::INDEXER_VOLUMES].optimize_incremental(
					data->indexer_update_iterations);
			}
		}
	}

	if (data->scene_render) {
		data->scene_render->update();
	}
	_scene_cull_update_dirty_instances();
	render_particle_colliders();
}

void RendererSceneCull::render_camera(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_camera,
	RID p_scenario, RID p_viewport, Vector2 p_viewport_size, unsigned int p_jitter_phase_count,
	float p_screen_lod_threshold, RID p_shadow_atlas, Ref<XRInterface>& p_xr_interface,
	float p_window_output_max_value, RenderingServerTypes::RenderInfo* p_render_info)
{
#ifndef _3D_DISABLED
	ERR_FAIL_COND(!data || !data->scene_render);

	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);

	Scenario* scenario = data->scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);

	_scene_cull_update_dirty_instances();

	Vector2 jitter;
	float taa_frame_count = 0.0f;
	if (p_jitter_phase_count > 0 && p_viewport_size.width > 0 && p_viewport_size.height > 0) {
		uint32_t current_jitter_count = data->camera_jitter_array.size();
		if (p_jitter_phase_count != current_jitter_count) {
			data->camera_jitter_array.resize(p_jitter_phase_count);
			for (uint32_t i = current_jitter_count; i < p_jitter_phase_count; i++) {
				data->camera_jitter_array[i].x = get_halton_value(i, 2);
				data->camera_jitter_array[i].y = get_halton_value(i, 3);
			}
		}
		uint64_t frame_num = RendererCompositor::get_frame_number();
		jitter = data->camera_jitter_array[frame_num % p_jitter_phase_count] / p_viewport_size;
		taa_frame_count = float(frame_num % p_jitter_phase_count);
	}

	RendererSceneRender::CameraData camera_data;
	float aspect = p_viewport_size.height > 0.0f
					   ? (p_viewport_size.width / float(p_viewport_size.height))
					   : 1.0f;

	if (p_xr_interface.is_null()) {
		Transform3D transform = tuple_get<11>(*camera);
		Projection projection;
		bool vaspect = tuple_get<7>(*camera);
		bool is_orthogonal = false;

		switch (tuple_get<0>(*camera)) {
		case CAMERA_ORTHOGONAL: {
			projection.set_orthogonal(
				tuple_get<4>(*camera), aspect, tuple_get<2>(*camera), tuple_get<3>(*camera), vaspect);
			is_orthogonal = true;
		} break;
		case CAMERA_PERSPECTIVE: {
			projection.set_perspective(
				tuple_get<1>(*camera), aspect, tuple_get<2>(*camera), tuple_get<3>(*camera), vaspect);
		} break;
		case CAMERA_FRUSTUM: {
			projection.set_frustum(tuple_get<4>(*camera), aspect, tuple_get<5>(*camera),
				tuple_get<2>(*camera), tuple_get<3>(*camera), vaspect);
		} break;
		}

		camera_data.set_camera(transform, projection, is_orthogonal, vaspect, jitter,
			taa_frame_count, tuple_get<6>(*camera));
	}
	else {
#ifndef XR_DISABLED
		Transform3D transforms[RendererSceneRender::MAX_RENDER_VIEWS];
		Projection projections[RendererSceneRender::MAX_RENDER_VIEWS];

		uint32_t view_count = p_xr_interface->get_view_count();
		ERR_FAIL_COND_MSG(view_count == 0 || view_count > RendererSceneRender::MAX_RENDER_VIEWS,
			"Requested view count is not supported");

		Transform3D world_origin = XRServer::get_world_origin();
		for (uint32_t v = 0; v < view_count; v++) {
			transforms[v] = p_xr_interface->get_transform_for_view(v, world_origin);
			projections[v] = p_xr_interface->get_projection_for_view(
				v, aspect, tuple_get<2>(*camera), tuple_get<3>(*camera));
		}

		if (unlikely(XRServer::is_camera_locked_to_origin())) {
			Transform3D camera_reset = p_xr_interface->get_camera_transform().affine_inverse() *
									   XRServer::get_reference_frame().affine_inverse();
			for (uint32_t v = 0; v < view_count; v++) {
				transforms[v] *= camera_reset;
			}
		}

		if (view_count == 1) {
			camera_data.set_camera(transforms[0], projections[0], false, tuple_get<7>(*camera),
				jitter, p_jitter_phase_count, tuple_get<6>(*camera));
		}
		else if (view_count == 2) {
			camera_data.set_multiview_camera(view_count, transforms, projections, false,
				tuple_get<7>(*camera), tuple_get<6>(*camera));
		}
#endif
	}

	uint32_t visible_layers = tuple_get<6>(*camera);
	RID environment = _render_get_environment(p_camera, p_scenario);
	RID compositor = _render_get_compositor(p_camera, p_scenario);

	RendererSceneOcclusionCull::buffer_update(
		p_viewport, camera_data.main_transform, camera_data.main_projection, camera_data.is_orthogonal);

	data->render_pass++;
	data->scene_render->set_scene_pass(data->render_pass);

	if (data->light_culler) {
		data->light_culler->prepare_camera(camera_data.main_transform, camera_data.main_projection);
	}

	uint64_t visibility_viewport_mask =
		scenario->viewport_visibility_masks.has(p_viewport)
			? scenario->viewport_visibility_masks[p_viewport]
			: 0;

	// Step 1: Visibility range dependency checks
	{
		uint32_t bin_count = scenario->instance_visibility.get_bin_count();
		for (uint32_t b = 0; b < bin_count; b++) {
			uint64_t from = scenario->instance_visibility.get_bin_start(b);
			uint64_t to = from + scenario->instance_visibility.get_bin_size(b);
			for (uint64_t i = from; i < to; i++) {
				InstanceVisibilityData& vd = scenario->instance_visibility[i];
				InstanceData& idata = scenario->instance_data[tuple_get<1>(vd)];

				if (idata.parent_array_index >= 0) {
					uint32_t parent_flags = scenario->instance_data[idata.parent_array_index].flags;
					if ((parent_flags & InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN) ||
						!(parent_flags &
							(InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE |
								InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN))) {
						idata.flags |= InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN;
						idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE;
						idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
						continue;
					}
				}

				int range_check = _visibility_range_check<true>(
					vd, camera_data.main_transform.origin, visibility_viewport_mask);
				if (range_check == -1) {
					idata.flags |= InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN;
					idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE;
					idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
				}
				else if (range_check == 1) {
					idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN;
					idata.flags |= InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE;
					idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
				}
				else {
					idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN;
					idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE;
					if (range_check == 2) {
						idata.flags |= InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
					}
					else {
						idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
					}
				}
			}
		}
	}

	// Step 2: Camera frustum + directional lights
	Vector<Plane> planes =
		camera_data.main_projection.get_projection_planes(camera_data.main_transform);
	data->cull_frustum = Frustum(planes);

	Vector<RID> directional_lights;
	data->cull_shadow_count = 0;
	{
		Vector<Instance*> lights_with_shadow;
		for (Instance* E : scenario->directional_lights) {
			if (!E->visible || !(E->layer_mask & visible_layers)) {
				continue;
			}
			if (directional_lights.size() >= RendererSceneRender::MAX_DIRECTIONAL_LIGHTS) {
				break;
			}
			InstanceBaseData* light = E->base_data;
			if (light) {
				if (p_shadow_atlas.is_valid() && RendererLightStorage::light_has_shadow(E->base) &&
					!(RendererLightStorage::light_get_type(E->base) == RSE::LIGHT_DIRECTIONAL &&
						RendererLightStorage::light_directional_get_sky_mode(E->base) ==
							RSE::LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY)) {
					lights_with_shadow.push_back(E);
				}
				directional_lights.push_back(light->instance);
			}
		}

		RendererLightStorage::set_directional_shadow_count(lights_with_shadow.size());
		for (int i = 0; i < lights_with_shadow.size(); i++) {
			_light_instance_setup_directional_shadow(i, lights_with_shadow[i],
				camera_data.main_transform, camera_data.main_projection, camera_data.is_orthogonal,
				camera_data.vaspect);
		}
	}

	// Step 3: Scene frustum culling over scenario instances
	data->scene_cull_result.clear();
	data->max_shadows_used = 0;

	uint32_t directional_shadow_map_base[RendererSceneRender::MAX_DIRECTIONAL_LIGHTS] = {};
	for (uint32_t j = 0; j < data->cull_shadow_count; j++) {
		directional_shadow_map_base[j] = data->max_shadows_used;
		uint32_t cascade_count = tuple_get<3>(data->cull_shadows[j]);
		for (uint32_t k = 0; k < cascade_count; k++) {
			if (data->max_shadows_used < MAX_UPDATE_SHADOWS) {
				const ShadowCascade& c = tuple_get<2>(data->cull_shadows[j])[k];
				RendererLightStorage::light_instance_set_shadow_transform(
					tuple_get<0>(data->cull_shadows[j]), tuple_get<1>(c), tuple_get<2>(c),
					tuple_get<3>(c), tuple_get<4>(c), k, tuple_get<5>(c), tuple_get<6>(c),
					tuple_get<7>(c), tuple_get<8>(c));
				data->render_shadow_data[data->max_shadows_used].first.first =
					tuple_get<0>(data->cull_shadows[j]);
				data->render_shadow_data[data->max_shadows_used].first.second = k;
				data->render_shadow_data[data->max_shadows_used].second.clear();
				data->max_shadows_used++;
			}
		}
	}

	{
		uint64_t frame_number = RendererCompositor::get_frame_number();
		float lightmap_probe_update_speed =
			RendererLightStorage::lightmap_get_probe_capture_update_speed() *
			RendererCompositor::get_frame_delta_time();

		RID instance_pair_buffer[MAX_INSTANCE_PAIRS];
		RendererSceneOcclusionCull::HZBuffer* occlusion_buffer =
			RendererSceneOcclusionCull::buffer_get_ptr(p_viewport);
		Transform3D inv_cam_transform = camera_data.main_transform.inverse();
		float z_near = camera_data.main_projection.get_z_near();
		bool is_orthogonal = camera_data.is_orthogonal;

		uint64_t cull_to = scenario->instance_data.size();
		for (uint64_t i = 0; i < cull_to; i++) {
			bool mesh_visible = false;
			InstanceData& idata = scenario->instance_data[i];
			uint32_t visibility_flags =
				idata.flags & (InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE |
								  InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN |
								  InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN);

			bool hidden_by_vis =
				(visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE ||
					visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN);
			if (hidden_by_vis) {
				continue;
			}

			bool vis_ok = true;
			if (visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK) {
				bool range_ok =
					(idata.visibility_index == -1) ||
					(_visibility_range_check<false>(
						 scenario->instance_visibility[idata.visibility_index],
						 camera_data.main_transform.origin, visibility_viewport_mask) == 0);
				bool parent_ok = true;
				int32_t p_idx = idata.parent_array_index;
				while (p_idx != -1) {
					const InstanceData& pdata = scenario->instance_data[p_idx];
					uint32_t pflags =
						pdata.flags & (InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE |
										  InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN);
					if (pflags != 0 && pflags != InstanceData::FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK) {
						parent_ok = false;
						break;
					}
					p_idx = pdata.parent_array_index;
				}
				vis_ok = range_ok && parent_ok;
			}

			bool layer_ok = (visible_layers & idata.layer_mask) != 0;
			bool in_frustum = scenario->instance_aabbs[i].in_frustum(data->cull_frustum);
			bool occluded =
				(occlusion_buffer != nullptr &&
					(idata.flags & InstanceData::FLAG_IGNORE_OCCLUSION_CULLING) == 0 &&
					occlusion_buffer->is_occluded(scenario->instance_aabbs[i].bounds,
						camera_data.main_transform.origin, inv_cam_transform,
						camera_data.main_projection, z_near, is_orthogonal,
						idata.occlusion_timeout));

			if ((layer_ok && in_frustum && vis_ok && !occluded) ||
				(idata.flags & InstanceData::FLAG_IGNORE_ALL_CULLING)) {
				uint32_t base_type = idata.flags & InstanceData::FLAG_BASE_TYPE_MASK;
				if (base_type == RSE::INSTANCE_LIGHT) {
					RID light_inst_rid = RID::from_uint64(idata.instance_data_rid);
					data->scene_cull_result.lights.push_back(idata.instance);
					data->scene_cull_result.light_instances.push_back(light_inst_rid);
					RendererLightStorage::light_instance_mark_visible(light_inst_rid);
				}
				else if (base_type == RSE::INSTANCE_REFLECTION_PROBE) {
					if ((idata.flags & InstanceData::FLAG_REFLECTION_PROBE_DIRTY) ||
						RendererLightStorage::reflection_probe_instance_needs_redraw(
							RID::from_uint64(idata.instance_data_rid))) {
						InstanceBaseData* reflection_probe = idata.instance->base_data;
						if (reflection_probe && !reflection_probe->update_list.in_list()) {
							reflection_probe->render_step = 0;
							data->reflection_probe_render_list.add_last(
								&reflection_probe->update_list);
						}
						idata.flags &= ~InstanceData::FLAG_REFLECTION_PROBE_DIRTY;
					}
					if (RendererLightStorage::reflection_probe_instance_has_reflection(
							RID::from_uint64(idata.instance_data_rid))) {
						data->scene_cull_result.reflections.push_back(
							RID::from_uint64(idata.instance_data_rid));
					}
				}
				else if (base_type == RSE::INSTANCE_DECAL) {
					data->scene_cull_result.decals.push_back(
						RID::from_uint64(idata.instance_data_rid));
				}
				else if (base_type == RSE::INSTANCE_VOXEL_GI) {
					InstanceBaseData* voxel_gi = idata.instance->base_data;
					if (voxel_gi && !voxel_gi->update_element.in_list()) {
						data->voxel_gi_update_list.add(&voxel_gi->update_element);
					}
					data->scene_cull_result.voxel_gi_instances.push_back(
						RID::from_uint64(idata.instance_data_rid));
				}
				else if (base_type == RSE::INSTANCE_LIGHTMAP) {
					data->scene_cull_result.lightmaps.push_back(
						RID::from_uint64(idata.instance_data_rid));
				}
				else if (base_type == RSE::INSTANCE_FOG_VOLUME) {
					data->scene_cull_result.fog_volumes.push_back(
						RID::from_uint64(idata.instance_data_rid));
				}
				else if (base_type == RSE::INSTANCE_VISIBLITY_NOTIFIER) {
					InstanceBaseData* vnd = idata.visibility_notifier;
					if (vnd) {
						if (!vnd->list_element.in_list()) {
							data->visible_notifier_list_lock.lock();
							data->visible_notifier_list.add(&vnd->list_element);
							data->visible_notifier_list_lock.unlock();
							vnd->just_visible = true;
						}
						vnd->visible_in_frame = frame_number;
					}
				}
				else if (((1 << base_type) & RSE::INSTANCE_GEOMETRY_MASK) &&
						 !(idata.flags & InstanceData::FLAG_CAST_SHADOWS_ONLY)) {
					bool keep = true;
					if (base_type == RSE::INSTANCE_MESH) {
						mesh_visible = true;
					}
					else if (base_type == RSE::INSTANCE_PARTICLES) {
						if (RendererParticlesStorage::particles_is_inactive(idata.base_rid)) {
							keep = false;
						}
						else {
							RendererParticlesStorage::particles_request_process(idata.base_rid);
							_scene_particles_set_view_axis(idata.base_rid,
								-camera_data.main_transform.basis.get_column(2).normalized(),
								camera_data.main_transform.basis.get_column(1).normalized());
						}
					}

					if (idata.parent_array_index != -1 && idata.instance_geometry) {
						float fade = 1.0f;
						const uint32_t& parent_flags =
							scenario->instance_data[idata.parent_array_index].flags;
						if (parent_flags & InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN) {
							const int32_t& parent_idx =
								scenario->instance_data[idata.parent_array_index].visibility_index;
							fade = tuple_get<9>(scenario->instance_visibility[parent_idx]);
						}
						idata.instance_geometry->set_parent_fade_alpha(fade);
					}

					if (idata.flags & InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY) {
						InstanceBaseData* geom = idata.instance->base_data;
						if (geom && geom->geometry_instance) {
							geom->geometry_instance->set_softshadow_projector_pairing(
								geom->softshadow_count > 0, geom->projector_count > 0);
						}
						idata.flags &= ~InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY;
					}

					if ((data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_LIGHT)) &&
						(idata.flags & InstanceData::FLAG_GEOM_LIGHTING_DIRTY)) {
						InstanceBaseData* geom = idata.instance->base_data;
						if (geom && geom->geometry_instance) {
							geom->geometry_instance->clear_light_instances();
							uint32_t omni_idx = 0;
							uint32_t spot_idx = 0;
							uint32_t area_idx = 0;
							for (const Instance* E : geom->lights) {
								if (!E->base_data) {
									continue;
								}
								RSE::LightType ltype = RendererLightStorage::light_get_type(E->base);
								switch (ltype) {
								case RSE::LIGHT_OMNI:
									if (omni_idx < MAX_INSTANCE_PAIRS) {
										geom->geometry_instance->pair_light_instance(
											E->base_data->instance, ltype, omni_idx++);
									}
									break;
								case RSE::LIGHT_SPOT:
									if (spot_idx < MAX_INSTANCE_PAIRS) {
										geom->geometry_instance->pair_light_instance(
											E->base_data->instance, ltype, spot_idx++);
									}
									break;
								case RSE::LIGHT_AREA:
									if (area_idx < MAX_INSTANCE_PAIRS) {
										geom->geometry_instance->pair_light_instance(
											E->base_data->instance, ltype, area_idx++);
									}
									break;
								default:
									break;
								}
							}
						}
						idata.flags &= ~InstanceData::FLAG_GEOM_LIGHTING_DIRTY;
					}

					if ((data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_REFLECTION_PROBE)) &&
						(idata.flags & InstanceData::FLAG_GEOM_REFLECTION_DIRTY)) {
						InstanceBaseData* geom = idata.instance->base_data;
						if (geom && geom->geometry_instance) {
							uint32_t idx = 0;
							for (const Instance* E : geom->reflection_probes) {
								if (E->base_data) {
									instance_pair_buffer[idx++] = E->base_data->instance;
									if (idx == MAX_INSTANCE_PAIRS) {
										break;
									}
								}
							}
							geom->geometry_instance->pair_reflection_probe_instances(
								instance_pair_buffer, idx);
						}
						idata.flags &= ~InstanceData::FLAG_GEOM_REFLECTION_DIRTY;
					}

					if ((data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_DECAL)) &&
						(idata.flags & InstanceData::FLAG_GEOM_DECAL_DIRTY)) {
						InstanceBaseData* geom = idata.instance->base_data;
						if (geom && geom->geometry_instance) {
							uint32_t idx = 0;
							for (const Instance* E : geom->decals) {
								if (E->base_data) {
									instance_pair_buffer[idx++] = E->base_data->instance;
									if (idx == MAX_INSTANCE_PAIRS) {
										break;
									}
								}
							}
							geom->geometry_instance->pair_decal_instances(
								instance_pair_buffer, idx);
						}
						idata.flags &= ~InstanceData::FLAG_GEOM_DECAL_DIRTY;
					}

					if ((data->geometry_instance_pair_mask & (1 << RSE::INSTANCE_VOXEL_GI)) &&
						(idata.flags & InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY)) {
						InstanceBaseData* geom = idata.instance->base_data;
						if (geom && geom->geometry_instance) {
							uint32_t idx = 0;
							for (const Instance* E : geom->voxel_gi_instances) {
								if (E->base_data) {
									instance_pair_buffer[idx++] = E->base_data->probe_instance;
									if (idx == MAX_INSTANCE_PAIRS) {
										break;
									}
								}
							}
							geom->geometry_instance->pair_voxel_gi_instances(
								instance_pair_buffer, idx);
						}
						idata.flags &= ~InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY;
					}

					if ((idata.flags & InstanceData::FLAG_LIGHTMAP_CAPTURE) &&
						idata.instance->last_frame_pass != frame_number &&
						!idata.instance->lightmap_target_sh.is_empty() &&
						!idata.instance->lightmap_sh.is_empty()) {
						InstanceBaseData* geom = idata.instance->base_data;
						Color* sh = idata.instance->lightmap_sh.ptrw();
						const Color* target_sh = idata.instance->lightmap_target_sh.ptr();
						for (uint32_t j = 0; j < 9; j++) {
							sh[j] = sh[j].lerp(target_sh[j], MIN(1.0f, lightmap_probe_update_speed));
						}
						if (geom && geom->geometry_instance) {
							geom->geometry_instance->set_lightmap_capture(sh);
						}
						idata.instance->last_frame_pass = frame_number;
					}

					if (keep && idata.instance_geometry) {
						data->scene_cull_result.geometry_instances.push_back(idata.instance_geometry);
					}
				}
			}

			// Directional shadow cascades culling
			for (uint32_t j = 0; j < data->cull_shadow_count; j++) {
				uint32_t cascade_count = tuple_get<3>(data->cull_shadows[j]);
				uint32_t caster_mask = tuple_get<1>(data->cull_shadows[j]);
				for (uint32_t k = 0; k < cascade_count; k++) {
					if (data->light_culler &&
						!data->light_culler->cull_directional_light(
							scenario->instance_aabbs[i], j, k)) {
						continue;
					}
					const Frustum& shadow_frustum =
						tuple_get<0>(tuple_get<2>(data->cull_shadows[j])[k]);
					if (scenario->instance_aabbs[i].in_frustum(shadow_frustum) && vis_ok) {
						uint32_t base_type = idata.flags & InstanceData::FLAG_BASE_TYPE_MASK;
						const bool is_inactive_particle =
							(base_type == RSE::INSTANCE_PARTICLES) &&
							RendererParticlesStorage::particles_is_inactive(idata.base_rid);
						if (((1 << base_type) & RSE::INSTANCE_GEOMETRY_MASK) &&
							(idata.flags & InstanceData::FLAG_CAST_SHADOWS) &&
							(visible_layers & idata.layer_mask & caster_mask) &&
							!is_inactive_particle && idata.instance_geometry) {
							uint32_t shadow_idx = directional_shadow_map_base[j] + k;
							if (shadow_idx < data->max_shadows_used) {
								data->render_shadow_data[shadow_idx].second.push_back(
									idata.instance_geometry);
								mesh_visible = true;
							}
						}
					}
				}
			}

			if (mesh_visible && (idata.flags & InstanceData::FLAG_USES_MESH_INSTANCE)) {
				data->scene_cull_result.mesh_instances.push_back(idata.instance->mesh_instance);
			}
		}

		if (data->scene_cull_result.mesh_instances.size()) {
			for (uint64_t i = 0; i < data->scene_cull_result.mesh_instances.size(); i++) {
				RendererMeshStorage::mesh_instance_check_for_update(
					data->scene_cull_result.mesh_instances[i]);
			}
			RendererMeshStorage::update_mesh_instances();
		}
	}

	// Positional shadows
	if (p_shadow_atlas.is_valid()) {
		Vector3 camera_position = camera_data.main_transform.origin;
		for (uint32_t i = 0; i < (uint32_t)data->scene_cull_result.lights.size(); i++) {
			Instance* ins = data->scene_cull_result.lights[i];
			InstanceBaseData* light = ins ? ins->base_data : nullptr;
			if (!light ||
				!RendererLightStorage::light_instance_is_shadow_visible_at_position(
					light->instance, camera_position)) {
				continue;
			}

			float coverage = 0.0f;
			{
				Transform3D cam_xf = camera_data.main_transform;
				float zn = camera_data.main_projection.get_z_near();
				Plane p(-cam_xf.basis.get_column(2),
					cam_xf.origin + cam_xf.basis.get_column(2) * -zn);
				Vector2 vp_half_extents = camera_data.main_projection.get_viewport_half_extents();

				float radius =
					RendererLightStorage::light_get_param(ins->base, RSE::LIGHT_PARAM_RANGE);
				Vector3 points[2] = {ins->transform.origin,
					ins->transform.origin + cam_xf.basis.get_column(0) * radius};
				if (!camera_data.is_orthogonal) {
					for (int j = 0; j < 2; j++) {
						if (p.distance_to(points[j]) < 0) {
							points[j].z = -zn;
						}
						p.intersects_segment(cam_xf.origin, points[j], &points[j]);
					}
				}
				float screen_diameter = points[0].distance_to(points[1]) * 2.0f;
				coverage = screen_diameter / MAX(0.001f, vp_half_extents.x + vp_half_extents.y);
			}

			if (light->is_shadow_dirty()) {
				bool allow_redraw =
					data->light_culler ? data->light_culler->prepare_regular_light(*ins) : true;
				if (allow_redraw) {
					light->last_version++;
					light->decrement_shadow_dirty();
				}
			}

			bool redraw = RendererLightStorage::shadow_atlas_update_light(
				p_shadow_atlas, light->instance, coverage, light->last_version);
			if (redraw && data->max_shadows_used < MAX_UPDATE_SHADOWS) {
				if (_light_instance_update_shadow(ins, camera_data.main_transform,
						camera_data.main_projection, camera_data.is_orthogonal,
						camera_data.vaspect, p_shadow_atlas, scenario, p_screen_lod_threshold,
						visible_layers)) {
					light->make_shadow_dirty();
				}
			}
			else if (redraw) {
				light->make_shadow_dirty();
			}
		}
	}

	// SDFGI update metadata
	tuple_get<0>(data->sdfgi_update_data) = false;
	tuple_get<4>(data->sdfgi_update_data) = &directional_lights;
	tuple_get<5>(data->sdfgi_update_data) = scenario->dynamic_lights.ptr();
	tuple_get<6>(data->sdfgi_update_data) = scenario->dynamic_lights.size();

	for (int i = 0; i < directional_lights.size(); i++) {
		data->scene_cull_result.light_instances.push_back(directional_lights[i]);
	}

	RID camera_attributes =
		tuple_get<9>(*camera).is_valid() ? tuple_get<9>(*camera) : scenario->camera_attributes;

	RID occluders_tex;
	const RendererSceneRender::CameraData* prev_camera_data = &camera_data;
	if (p_viewport.is_valid() && Renderer::viewport) {
		occluders_tex = Renderer::viewport->viewport_get_occluder_debug_texture(p_viewport);
		const RendererSceneRender::CameraData* vp_prev =
			Renderer::viewport->viewport_get_prev_camera_data(p_viewport);
		if (vp_prev) {
			prev_camera_data = vp_prev;
		}
	}

	data->scene_render->render_scene(p_render_buffers, &camera_data, prev_camera_data,
		data->scene_cull_result.geometry_instances, data->scene_cull_result.light_instances,
		data->scene_cull_result.reflections, data->scene_cull_result.voxel_gi_instances,
		data->scene_cull_result.decals, data->scene_cull_result.lightmaps,
		data->scene_cull_result.fog_volumes, environment, camera_attributes, compositor,
		p_shadow_atlas, occluders_tex, scenario->reflection_atlas, RID(), 0,
		p_screen_lod_threshold, data->render_shadow_data, data->max_shadows_used,
		data->render_sdfgi_data, 0, p_window_output_max_value, &data->sdfgi_update_data,
		p_render_info);

	if (p_viewport.is_valid() && Renderer::viewport) {
		Renderer::viewport->viewport_set_prev_camera_data(p_viewport, &camera_data);
	}

	for (uint32_t i = 0; i < data->max_shadows_used; i++) {
		data->render_shadow_data[i].second.clear();
	}
	data->max_shadows_used = 0;
#endif
}

bool RendererSceneCull::free(RID p_rid)
{
	if (p_rid.is_null()) {
		return true;
	}
	if (!data) {
		return false;
	}

	if (data->scene_render && data->scene_render->free(p_rid)) {
		return true;
	}

	if (data->camera_owner.owns(p_rid)) {
		data->camera_owner.free(p_rid);
	}
	else if (data->scenario_owner.owns(p_rid)) {
		Scenario* scenario = data->scenario_owner.get_or_null(p_rid);

		while (scenario->instances.first()) {
			instance_set_scenario(scenario->instances.first()->self()->self, RID());
		}
		scenario->instance_aabbs.reset();
		scenario->instance_data.reset();
		scenario->instance_visibility.reset();

		if (scenario->reflection_probe_shadow_atlas.is_valid()) {
			RendererLightStorage::shadow_atlas_free(scenario->reflection_probe_shadow_atlas);
		}
		if (scenario->reflection_atlas.is_valid()) {
			RendererLightStorage::reflection_atlas_free(scenario->reflection_atlas);
		}
		data->scenario_owner.free(p_rid);
		RendererSceneOcclusionCull::remove_scenario(p_rid);
	}
	else if (RendererSceneOcclusionCull::is_occluder(p_rid)) {
		RendererSceneOcclusionCull::free_occluder(p_rid);
	}
	else if (data->instance_owner.owns(p_rid)) {
		_scene_cull_update_dirty_instances();

		Instance* instance = data->instance_owner.get_or_null(p_rid);

		instance_geometry_set_lightmap(p_rid, RID(), Rect2(), 0);
		instance_set_scenario(p_rid, RID());
		instance_set_base(p_rid, RID());
		instance_geometry_set_material_override(p_rid, RID());
		instance_geometry_set_material_overlay(p_rid, RID());
		instance_attach_skeleton(p_rid, RID());

		instance->instance_uniforms.free(instance->self);
		_scene_cull_update_dirty_instances();

		data->instance_owner.free(p_rid);
	}
	else {
		return false;
	}

	return true;
}

// ---------------------------------------------------------------------------
// InstanceUniforms & RenderingLightCuller
// ---------------------------------------------------------------------------

void InstanceUniforms::free(RID p_self)
{
	ERR_FAIL_COND(p_self.is_null());

	if (is_allocated()) {
		RendererMaterialStorage::global_shader_parameters_instance_free(p_self);
		_location = -1;
	}

	_invalidate_items();
}

void InstanceUniforms::materials_start() { _invalidate_items(); }

void InstanceUniforms::_invalidate_items()
{
	for (KeyValue<String, Item>& kv : _parameters) {
		kv.value.first = -1;
	}
}

#ifdef RENDERING_LIGHT_CULLER_DEBUG_STRINGS
const char *RenderingLightCuller::string_planes[] = {
	"NEAR",
	"FAR",
	"LEFT",
	"TOP",
	"RIGHT",
	"BOTTOM",
};
const char *RenderingLightCuller::string_points[] = {
	"FAR_LEFT_TOP",
	"FAR_LEFT_BOTTOM",
	"FAR_RIGHT_TOP",
	"FAR_RIGHT_BOTTOM",
	"NEAR_LEFT_TOP",
	"NEAR_LEFT_BOTTOM",
	"NEAR_RIGHT_TOP",
	"NEAR_RIGHT_BOTTOM",
};

String RenderingLightCuller::plane_bitfield_to_string(unsigned int BF) {
	String sz;

	for (int n = 0; n < 6; n++) {
		unsigned int bit = 1 << n;
		if (BF & bit) {
			sz += String(string_planes[n]) + ", ";
		}
	}

	return sz;
}
#endif

void RenderingLightCuller::prepare_directional_light(const RendererSceneCull::Instance *p_instance, int32_t p_directional_light_id) {
	//directional_light = p_instance;
	// Something is probably going wrong, we shouldn't have this many directional lights...
	ERR_FAIL_COND(p_directional_light_id > 512);
	DEV_ASSERT(p_directional_light_id >= 0);

	// First make sure we have enough directional lights to hold this one.
	if (p_directional_light_id >= (int32_t)directional_cull_planes.size()) {
		directional_cull_planes.resize(p_directional_light_id + 1);
	}

	_prepare_light(*p_instance, p_directional_light_id);
}

bool RenderingLightCuller::_prepare_light(const RendererSceneCull::Instance &p_instance, int32_t p_directional_light_id) {
	if (!is_active()) {
		return true;
	}

	LightSource lsource;
	switch (RendererLightStorage::light_get_type(p_instance.base)) {
		case RSE::LIGHT_SPOT:
			lsource.type = LightSource::ST_SPOTLIGHT;
			lsource.angle = RendererLightStorage::light_get_param(p_instance.base, RSE::LIGHT_PARAM_SPOT_ANGLE);
			lsource.range = RendererLightStorage::light_get_param(p_instance.base, RSE::LIGHT_PARAM_RANGE);
			break;
		case RSE::LIGHT_OMNI:
			lsource.type = LightSource::ST_OMNI;
			lsource.range = RendererLightStorage::light_get_param(p_instance.base, RSE::LIGHT_PARAM_RANGE);
			break;
		case RSE::LIGHT_AREA: {
			lsource.type = LightSource::ST_AREA;
			lsource.area_size = RendererLightStorage::light_area_get_size(p_instance.base);
			float half_diagonal = lsource.area_size.length() / 2.0;
			lsource.range = RendererLightStorage::light_get_param(p_instance.base, RSE::LIGHT_PARAM_RANGE) + half_diagonal;
		} break;
		case RSE::LIGHT_DIRECTIONAL:
			lsource.type = LightSource::ST_DIRECTIONAL;

			lsource.range = RendererLightStorage::light_get_param(p_instance.base, RSE::LIGHT_PARAM_SHADOW_MAX_DISTANCE);
			switch (RendererLightStorage::light_directional_get_shadow_mode(p_instance.base)) {
				case RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL:
					lsource.cascade_count = 1;
					break;
				case RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS:
					lsource.cascade_count = 2;
					break;
				case RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS:
					lsource.cascade_count = 4;
					break;
				default:
					ERR_FAIL_V_MSG(false, "Only directional lights with 1, 2, or 4 shadow cascades are supported.");
					break;
			}
			lsource.cascade_splits[0] = RendererLightStorage::light_get_param(p_instance.base, RSE::LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET);
			lsource.cascade_splits[1] = RendererLightStorage::light_get_param(p_instance.base, RSE::LIGHT_PARAM_SHADOW_SPLIT_2_OFFSET);
			lsource.cascade_splits[2] = RendererLightStorage::light_get_param(p_instance.base, RSE::LIGHT_PARAM_SHADOW_SPLIT_3_OFFSET);
			lsource.blend_splits = RendererLightStorage::light_directional_get_blend_splits(p_instance.base);
			break;
	}

	lsource.pos = p_instance.transform.origin;
	lsource.dir = -p_instance.transform.basis.get_column(2);
	lsource.dir.normalize();

	// In reality there's always going to be at least one cascade, but the compiler can't know that.
	// If SOMEHOW there's actually 0 cascades though, I suppose there isn't going to be anything visible after all.
	bool visible = false;
	if (p_directional_light_id == -1) {
		visible = _add_light_camera_planes(regular_cull_planes, lsource, { &frustum_planes[0], frustum_points });
	} else {
		int used_planes = 1 + lsource.cascade_count; // 2 for ortho (near+far), 3 for pssm2 (near+mid+far), 5 for pssm4 (near+3mids+far).
		Plane boundary_planes[5];
		{
			constexpr const int MAX_PLANES = 5;
			// Orthogonal cameras have fixed max shadow distance, determined by the camera far plane.
			// That must be accounted for, or else GH-120457 happens.
			// For perspective cameras, shadow far must also never be further than the camera far plane (otherwise things break).
			float camera_far = camera_projection.get_z_far();
			float shadow_far = (camera_projection.is_orthogonal() || lsource.range <= 0.0f)
								   ? camera_far
								   : MIN(lsource.range, camera_far);
			real_t plane_distances[MAX_PLANES] = {
				camera_projection.get_z_near(),
				lsource.cascade_splits[0] * shadow_far,
				lsource.cascade_splits[1] * shadow_far,
				lsource.cascade_splits[2] * shadow_far,
				shadow_far,
			};
			// If not 4 cascades, replace last used cascade plane distance with max shadow range (shadow far plane distance).
			plane_distances[used_planes - 1] = shadow_far;
#ifdef LIGHT_CULLER_DEBUG_LOGGING
			if (is_logging()) {
				print_line("cascade split planes (first " + itos(used_planes) + " used): " +
						String(Variant(plane_distances[0])) + "m, " +
						String(Variant(plane_distances[1])) + "m, " +
						String(Variant(plane_distances[2])) + "m, " +
						String(Variant(plane_distances[3])) + "m, " +
						String(Variant(plane_distances[4])) + "m");
			}
#endif
			Vector3 camera_normal = camera_transform.basis.xform(Vector3(0, 0, 1)).normalized();
			for (int i = 0; i < used_planes; i++) {
				real_t plane_distance = plane_distances[i];

				//Plane compute
				boundary_planes[i] = Plane(
						camera_normal,
						camera_transform.origin + camera_normal * -plane_distance);
			}
		}

		for (int i = 0; i < lsource.cascade_count; i++) {
			/*
			enum PlaneOrder {
				PLANE_NEAR,
				PLANE_FAR,
				PLANE_LEFT,
				PLANE_TOP,
				PLANE_RIGHT,
				PLANE_BOTTOM,
				PLANE_TOTAL,
			};
			*/
			Plane cull_planes[6] = {
				boundary_planes[MAX(i - (lsource.blend_splits ? 1 : 0), 0)],
				Plane(-boundary_planes[i + 1].normal, -boundary_planes[i + 1].d), // Normal flip to ensure far is outward-facing.
				frustum_planes[2],
				frustum_planes[3],
				frustum_planes[4],
				frustum_planes[5],
			};

#ifdef LIGHT_CULLER_DEBUG_LOGGING
			if (is_logging()) {
				for (int p = 0; p < 6; p++) {
					print_line("cascade " + itos(i) + " plane " + itos(p) + " : " + String(cull_planes[p]));
				}
			}
#endif

			// Frustum point calculation
			Vector3 frustum_points[8];
			bool success = create_frustum_points(cull_planes, frustum_points);
			ERR_FAIL_COND_V(!success, false);

			// Replace frustum arguments with cascade's.
			LightCullPlanes &destination = directional_cull_planes[p_directional_light_id][i];
			visible = _add_light_camera_planes(destination, lsource, { cull_planes, frustum_points });
		}
	}

	if (light_culling_active) {
		return visible;
	}
	return true;
}

bool RenderingLightCuller::cull_directional_light(const RendererSceneCull::InstanceBounds &p_bound, int32_t p_directional_light_id, int32_t p_cascade) {
	if (!is_active() || !is_caster_culling_active()) {
		return true;
	}

	ERR_FAIL_INDEX_V(p_directional_light_id, (int32_t)directional_cull_planes.size(), true);

	LightCullPlanes &cull_planes = directional_cull_planes[p_directional_light_id][p_cascade];

	Vector3 mins = Vector3(p_bound.bounds[0], p_bound.bounds[1], p_bound.bounds[2]);
	Vector3 maxs = Vector3(p_bound.bounds[3], p_bound.bounds[4], p_bound.bounds[5]);
	AABB bb(mins, maxs - mins);

	real_t r_min, r_max;
	for (int p = 0; p < cull_planes.num_cull_planes; p++) {
		bb.project_range_in_plane(cull_planes.cull_planes[p], r_min, r_max);
		if (r_min > 0.0f) {
#ifdef LIGHT_CULLER_DEBUG_DIRECTIONAL_LIGHT
			cull_planes.rejected_count++;
#endif

			return false;
		}
	}

	return true;
}

void RenderingLightCuller::cull_regular_light(PagedArray<RendererSceneCull::Instance *> &r_instance_shadow_cull_result) {
	if (!is_active() || !is_caster_culling_active()) {
		return;
	}

	// If the light is out of range, no need to check anything, just return 0 casters.
	// Ideally an out of range light should not even be drawn AT ALL (no shadow map, no PCF etc).
	if (out_of_range) {
		return;
	}

	// Shorter local alias.
	PagedArray<RendererSceneCull::Instance *> &list = r_instance_shadow_cull_result;

#ifdef LIGHT_CULLER_DEBUG_LOGGING
	uint32_t count_before = r_instance_shadow_cull_result.size();
#endif

	// Go through all the casters in the list (the list will hopefully shrink as we go).
	for (int n = 0; n < (int)list.size(); n++) {
		// World space aabb.
		const AABB &bb = list[n]->transformed_aabb;

#ifdef LIGHT_CULLER_DEBUG_LOGGING
		if (is_logging()) {
			print_line("bb : " + String(bb));
		}
#endif

		real_t r_min, r_max;
		bool show = true;

		for (int p = 0; p < regular_cull_planes.num_cull_planes; p++) {
			// As we only need r_min, could this be optimized?
			bb.project_range_in_plane(regular_cull_planes.cull_planes[p], r_min, r_max);

#ifdef LIGHT_CULLER_DEBUG_LOGGING
			if (is_logging()) {
				print_line("\tplane " + itos(p) + " : " + String(regular_cull_planes.cull_planes[p]) + " r_min " + String(Variant(r_min)) + " r_max " + String(Variant(r_max)));
			}
#endif

			if (r_min > 0.0f) {
				show = false;
				break;
			}
		}

		// Remove.
		if (!show) {
			list.remove_at_unordered(n);

			// Repeat this element next iteration of the loop as it has been removed and replaced by the last.
			n--;

#ifdef LIGHT_CULLER_DEBUG_REGULAR_LIGHT
			regular_rejected_count++;
#endif
		}
	}

#ifdef LIGHT_CULLER_DEBUG_LOGGING
	uint32_t removed = r_instance_shadow_cull_result.size() - count_before;
	if (removed) {
		if (((debug_count) % 60) == 0) {
			print_line("[" + itos(debug_count) + "] linear cull before " + itos(count_before) + " after " + itos(r_instance_shadow_cull_result.size()));
		}
	}
#endif
}

void RenderingLightCuller::LightCullPlanes::add_cull_plane(const Plane &p) {
	ERR_FAIL_COND(num_cull_planes >= MAX_CULL_PLANES);
	cull_planes[num_cull_planes++] = p;
}

// Directional lights are different to points, as the origin is infinitely in the distance, so the plane third
// points are derived differently.
bool RenderingLightCuller::add_light_camera_planes_directional(LightCullPlanes &r_cull_planes, const LightSource &p_light_source, const CullFrustumData &p_cull_frustum) {
	uint32_t lookup = 0;
	r_cull_planes.num_cull_planes = 0;

	const Plane *const cull_frustum_planes = p_cull_frustum.first;

	// Directional light, we will use dot against the light direction to determine back facing planes.
	for (int n = 0; n < 6; n++) {
		float dot = cull_frustum_planes[n].normal.dot(p_light_source.dir);
		if (dot > 0.0f) {
			lookup |= 1 << n;

			// Add backfacing camera frustum planes.
			r_cull_planes.add_cull_plane(cull_frustum_planes[n]);
		}
	}

	ERR_FAIL_COND_V(lookup >= LUT_SIZE, true);

	// Deal with special case... if the light is INSIDE the view frustum (i.e. all planes face away)
	// then we will add the camera frustum planes to clip the light volume .. there is no need to
	// render shadow casters outside the frustum as shadows can never re-enter the frustum.

	// Should never happen with directional light?? This may be able to be removed.
	if (lookup == 63) {
		r_cull_planes.num_cull_planes = 0;
		for (int n = 0; n < 6; n++) {
			r_cull_planes.add_cull_plane(cull_frustum_planes[n]);
		}

		return true;
	}

// Each edge forms a plane.
#ifdef RENDERING_LIGHT_CULLER_CALCULATE_LUT
	const LocalVector<uint8_t> &entry = _calculated_LUT[lookup];

	// each edge forms a plane
	int n_edges = entry.size() - 1;
#else
	uint8_t *entry = &LUT_entries[lookup][0];
	int n_edges = LUT_entry_sizes[lookup] - 1;
#endif

	const Vector3 *const frustum_points = p_cull_frustum.second;

	for (int e = 0; e < n_edges; e++) {
		int i0 = entry[e];
		int i1 = entry[e + 1];

		const Vector3 &pt0 = frustum_points[i0];
		const Vector3 &pt1 = frustum_points[i1];

		// Create a third point from the light direction.
		Vector3 pt2 = pt0 - p_light_source.dir;

		if (!_is_colinear_tri(pt0, pt1, pt2)) {
			// Create plane from 3 points.
			Plane p(pt0, pt1, pt2);
			r_cull_planes.add_cull_plane(p);
		}
	}

	// Last to 0 edge.
	if (n_edges) {
		int i0 = entry[n_edges]; // Last.
		int i1 = entry[0]; // First.

		const Vector3 &pt0 = frustum_points[i0];
		const Vector3 &pt1 = frustum_points[i1];

		// Create a third point from the light direction.
		Vector3 pt2 = pt0 - p_light_source.dir;

		if (!_is_colinear_tri(pt0, pt1, pt2)) {
			// Create plane from 3 points.
			Plane p(pt0, pt1, pt2);
			r_cull_planes.add_cull_plane(p);
		}
	}

#ifdef LIGHT_CULLER_DEBUG_LOGGING
	if (is_logging()) {
		print_line("lcam.pos is " + String(p_light_source.pos));
	}
#endif

	return true;
}

bool RenderingLightCuller::_add_light_camera_planes(LightCullPlanes &r_cull_planes, const LightSource &p_light_source, const CullFrustumData &p_cull_frustum) {
	if (!is_active()) {
		return true;
	}

	const Plane *const cull_frustum_planes = p_cull_frustum.first;

	switch (p_light_source.type) {
		case LightSource::ST_SPOTLIGHT:
		case LightSource::ST_OMNI:
		case LightSource::ST_AREA:
			break;
		case LightSource::ST_DIRECTIONAL:
			return add_light_camera_planes_directional(r_cull_planes, p_light_source, p_cull_frustum);
			break;
		default:
			return false; // not yet supported
			break;
	}

	// Start with 0 cull planes.
	r_cull_planes.num_cull_planes = 0;
	out_of_range = false;
	uint32_t lookup = 0;

	// Find which of the camera planes are facing away from the light.
	// We can also test for the situation where the light max range means it cannot
	// affect the camera frustum. This is absolutely worth doing because it is relatively
	// cheap, and if the entire light can be culled this can vastly improve performance
	// (much more than just culling casters).

	// POINT LIGHT (spotlight, omni)
	// Instead of using dot product to compare light direction to plane, we can simply
	// find out which side of the plane the camera is on. By definition this marks the point at which the plane
	// becomes invisible.

	// OMNIS
	if (p_light_source.type == LightSource::ST_OMNI) {
		for (int n = 0; n < 6; n++) {
			float dist = cull_frustum_planes[n].distance_to(p_light_source.pos);
			if (dist < 0.0f) {
				lookup |= 1 << n;

				// Add backfacing camera frustum planes.
				r_cull_planes.add_cull_plane(cull_frustum_planes[n]);
			} else {
				// Is the light out of range?
				// This is one of the tests. If the point source is more than range distance from a frustum plane, it can't
				// be seen.
				if (dist >= p_light_source.range) {
					// If the light is out of range, no need to do anything else, everything will be culled.
					out_of_range = true;
					return false;
				}
			}
		}
	} else if (p_light_source.type == LightSource::ST_AREA) {
		for (int n = 0; n < 6; n++) {
			float dist = frustum_planes[n].distance_to(p_light_source.pos);
			float half_diagonal = p_light_source.area_size.length() / 2.0;
			if (dist < 0.0f) {
				lookup |= 1 << n;

				// Add backfacing camera frustum planes.
				r_cull_planes.add_cull_plane(frustum_planes[n]);
			} else {
				// Is the light out of range?
				if (dist >= p_light_source.range + half_diagonal) {
					// If the light is out of range, no need to do anything else, everything will be culled.
					out_of_range = true;
					return false;
				}
			}
		}
	} else {
		// SPOTLIGHTs, more complex to cull.
		Vector3 pos_end = p_light_source.pos + (p_light_source.dir * p_light_source.range);

		// This is the radius of the cone at distance 1.
		float radius_at_dist_one = Math::tan(Math::deg_to_rad(p_light_source.angle));

		// The worst case radius of the cone at the end point can be calculated
		// (the radius will scale linearly with length along the cone).
		float end_cone_radius = radius_at_dist_one * p_light_source.range;

		for (int n = 0; n < 6; n++) {
			float dist = cull_frustum_planes[n].distance_to(p_light_source.pos);
			if (dist < 0.0f) {
				// Either the plane is backfacing or we are inside the frustum.
				lookup |= 1 << n;

				// Add backfacing camera frustum planes.
				r_cull_planes.add_cull_plane(cull_frustum_planes[n]);
			} else {
				// The light is in front of the plane.

				// Is the light out of range?
				if (dist >= p_light_source.range) {
					out_of_range = true;
					return false;
				}

				// For a spotlight, we can use an extra test
				// at this point the cone start is in front of the plane...
				// If the cone end point is further than the maximum possible distance to the plane
				// we can guarantee that the cone does not cross the plane, and hence the cone
				// is outside the frustum.
				float dist_end = cull_frustum_planes[n].distance_to(pos_end);

				if (dist_end >= end_cone_radius) {
					out_of_range = true;
					return false;
				}
			}
		}
	}

	// The lookup should be within the LUT, logic should prevent this.
	ERR_FAIL_COND_V(lookup >= LUT_SIZE, true);

	// Deal with special case... if the light is INSIDE the view frustum (i.e. all planes face away)
	// then we will add the camera frustum planes to clip the light volume .. there is no need to
	// render shadow casters outside the frustum as shadows can never re-enter the frustum.
	if (lookup == 63) {
		r_cull_planes.num_cull_planes = 0;
		for (int n = 0; n < 6; n++) {
			r_cull_planes.add_cull_plane(cull_frustum_planes[n]);
		}

		return true;
	}

	// Each edge forms a plane.
	uint8_t *entry = &LUT_entries[lookup][0];
	int n_edges = LUT_entry_sizes[lookup] - 1;

	const Vector3 *const frustum_points = p_cull_frustum.second;

	const Vector3 &pt2 = p_light_source.pos;

	for (int e = 0; e < n_edges; e++) {
		int i0 = entry[e];
		int i1 = entry[e + 1];
		const Vector3 &pt0 = frustum_points[i0];
		const Vector3 &pt1 = frustum_points[i1];

		if (!_is_colinear_tri(pt0, pt1, pt2)) {
			// Create plane from 3 points.
			Plane p(pt0, pt1, pt2);
			r_cull_planes.add_cull_plane(p);
		}
	}

	// Last to 0 edge.
	if (n_edges) {
		int i0 = entry[n_edges]; // Last.
		int i1 = entry[0]; // First.

		const Vector3 &pt0 = frustum_points[i0];
		const Vector3 &pt1 = frustum_points[i1];

		if (!_is_colinear_tri(pt0, pt1, pt2)) {
			// Create plane from 3 points.
			Plane p(pt0, pt1, pt2);
			r_cull_planes.add_cull_plane(p);
		}
	}

#ifdef LIGHT_CULLER_DEBUG_LOGGING
	if (is_logging()) {
		print_line("lsource.pos is " + String(p_light_source.pos));
	}
#endif

	return true;
}

bool RenderingLightCuller::prepare_camera(const Transform3D &p_cam_transform, const Projection &p_cam_matrix) {
	debug_count++;
	if (debug_count >= 120) {
		debug_count = 0;
	}

	// For debug flash off and on.
#ifdef LIGHT_CULLER_DEBUG_FLASH
	if (!Engine::is_editor_hint()) {
		int dc = Engine::get_process_frames() / LIGHT_CULLER_DEBUG_FLASH_FREQUENCY;
		bool bnew_active;
		bnew_active = (dc % 2) == 0;

		if (bnew_active != light_culling_active) {
			light_culling_active = bnew_active;
			print_line("switching light culler " + String(Variant(light_culling_active)));
		}
	}
#endif

	if (!is_active()) {
		return false;
	}
	// These are needed later to build per-cascade cull frustums for directional lights.
	camera_transform = p_cam_transform;
	camera_projection = p_cam_matrix;

	// Get the camera frustum planes in world space.
	frustum_planes = p_cam_matrix.get_projection_planes(p_cam_transform);
	DEV_CHECK_ONCE(frustum_planes.size() == 6);

	regular_cull_planes.num_cull_planes = 0;

#ifdef LIGHT_CULLER_DEBUG_DIRECTIONAL_LIGHT
	if (is_logging()) {
		for (uint32_t n = 0; n < directional_cull_planes.size(); n++) {
			print_line("LightCuller directional light " + itos(n) + " rejected " + itos((directional_cull_planes[n][0].rejected_count + directional_cull_planes[n][1].rejected_count + directional_cull_planes[n][2].rejected_count + directional_cull_planes[n][3].rejected_count)) + " instances.");
		}
	}
#endif
#ifdef LIGHT_CULLER_DEBUG_REGULAR_LIGHT
	if (regular_rejected_count) {
		print_line("LightCuller regular lights rejected " + itos(regular_rejected_count) + " instances.");
	}
	regular_rejected_count = 0;
#endif

	directional_cull_planes.resize(0);

#ifdef LIGHT_CULLER_DEBUG_LOGGING
	if (is_logging()) {
		for (int p = 0; p < 6; p++) {
			print_line("plane " + itos(p) + " : " + String(frustum_planes[p]));
		}
	}
#endif

	return create_frustum_points(&frustum_planes[0], frustum_points);
}

bool RenderingLightCuller::create_frustum_points(const Plane *p_frustum_planes, Vector3 *r_result) const {
	// We want to calculate the frustum corners in a specific order.
	const Projection::Planes intersections[8][3] = {
		{ Projection::PLANE_FAR, Projection::PLANE_LEFT, Projection::PLANE_TOP },
		{ Projection::PLANE_FAR, Projection::PLANE_LEFT, Projection::PLANE_BOTTOM },
		{ Projection::PLANE_FAR, Projection::PLANE_RIGHT, Projection::PLANE_TOP },
		{ Projection::PLANE_FAR, Projection::PLANE_RIGHT, Projection::PLANE_BOTTOM },
		{ Projection::PLANE_NEAR, Projection::PLANE_LEFT, Projection::PLANE_TOP },
		{ Projection::PLANE_NEAR, Projection::PLANE_LEFT, Projection::PLANE_BOTTOM },
		{ Projection::PLANE_NEAR, Projection::PLANE_RIGHT, Projection::PLANE_TOP },
		{ Projection::PLANE_NEAR, Projection::PLANE_RIGHT, Projection::PLANE_BOTTOM },
	};

	for (int i = 0; i < 8; i++) {
		// 3 plane intersection, gives us a point.
		bool res = p_frustum_planes[intersections[i][0]].intersect_3(p_frustum_planes[intersections[i][1]], p_frustum_planes[intersections[i][2]], &r_result[i]);

		// What happens with a zero frustum? NYI - deal with this.
		ERR_FAIL_COND_V(!res, false);

#ifdef LIGHT_CULLER_DEBUG_LOGGING
		if (is_logging()) {
			print_line("point " + itos(i) + " -> " + String(result[i]));
		}
#endif
	}
	return true;
}

RenderingLightCuller::RenderingLightCuller() {
	// Used to determine which frame to give debug output.
	debug_count = -1;

	// Uncomment below to switch off light culler in the editor.
	// caster_culling_active = Engine::is_editor_hint() == false;

#ifdef RENDERING_LIGHT_CULLER_CALCULATE_LUT
	create_LUT();
#endif
}

/* clang-format off */
uint8_t RenderingLightCuller::LUT_entry_sizes[LUT_SIZE] = {0, 4, 4, 0, 4, 6, 6, 8, 4, 6, 6, 8, 6, 6, 6, 6, 4, 6, 6, 8, 0, 8, 8, 0, 6, 6, 6, 6, 8, 6, 6, 4, 4, 6, 6, 8, 6, 6, 6, 6, 0, 8, 8, 0, 8, 6, 6, 4, 6, 6, 6, 6, 8, 6, 6, 4, 8, 6, 6, 4, 0, 4, 4, 0, };

// The lookup table used to determine which edges form the silhouette of the camera frustum,
// depending on the viewing angle (defined by which camera planes are backward facing).
uint8_t RenderingLightCuller::LUT_entries[LUT_SIZE][8] = {
{0, 0, 0, 0, 0, 0, 0, 0, },
{7, 6, 4, 5, 0, 0, 0, 0, },
{1, 0, 2, 3, 0, 0, 0, 0, },
{0, 0, 0, 0, 0, 0, 0, 0, },
{1, 5, 4, 0, 0, 0, 0, 0, },
{1, 5, 7, 6, 4, 0, 0, 0, },
{4, 0, 2, 3, 1, 5, 0, 0, },
{5, 7, 6, 4, 0, 2, 3, 1, },
{0, 4, 6, 2, 0, 0, 0, 0, },
{0, 4, 5, 7, 6, 2, 0, 0, },
{6, 2, 3, 1, 0, 4, 0, 0, },
{2, 3, 1, 0, 4, 5, 7, 6, },
{0, 1, 5, 4, 6, 2, 0, 0, },
{0, 1, 5, 7, 6, 2, 0, 0, },
{6, 2, 3, 1, 5, 4, 0, 0, },
{2, 3, 1, 5, 7, 6, 0, 0, },
{2, 6, 7, 3, 0, 0, 0, 0, },
{2, 6, 4, 5, 7, 3, 0, 0, },
{7, 3, 1, 0, 2, 6, 0, 0, },
{3, 1, 0, 2, 6, 4, 5, 7, },
{0, 0, 0, 0, 0, 0, 0, 0, },
{2, 6, 4, 0, 1, 5, 7, 3, },
{7, 3, 1, 5, 4, 0, 2, 6, },
{0, 0, 0, 0, 0, 0, 0, 0, },
{2, 0, 4, 6, 7, 3, 0, 0, },
{2, 0, 4, 5, 7, 3, 0, 0, },
{7, 3, 1, 0, 4, 6, 0, 0, },
{3, 1, 0, 4, 5, 7, 0, 0, },
{2, 0, 1, 5, 4, 6, 7, 3, },
{2, 0, 1, 5, 7, 3, 0, 0, },
{7, 3, 1, 5, 4, 6, 0, 0, },
{3, 1, 5, 7, 0, 0, 0, 0, },
{3, 7, 5, 1, 0, 0, 0, 0, },
{3, 7, 6, 4, 5, 1, 0, 0, },
{5, 1, 0, 2, 3, 7, 0, 0, },
{7, 6, 4, 5, 1, 0, 2, 3, },
{3, 7, 5, 4, 0, 1, 0, 0, },
{3, 7, 6, 4, 0, 1, 0, 0, },
{5, 4, 0, 2, 3, 7, 0, 0, },
{7, 6, 4, 0, 2, 3, 0, 0, },
{0, 0, 0, 0, 0, 0, 0, 0, },
{3, 7, 6, 2, 0, 4, 5, 1, },
{5, 1, 0, 4, 6, 2, 3, 7, },
{0, 0, 0, 0, 0, 0, 0, 0, },
{3, 7, 5, 4, 6, 2, 0, 1, },
{3, 7, 6, 2, 0, 1, 0, 0, },
{5, 4, 6, 2, 3, 7, 0, 0, },
{7, 6, 2, 3, 0, 0, 0, 0, },
{3, 2, 6, 7, 5, 1, 0, 0, },
{3, 2, 6, 4, 5, 1, 0, 0, },
{5, 1, 0, 2, 6, 7, 0, 0, },
{1, 0, 2, 6, 4, 5, 0, 0, },
{3, 2, 6, 7, 5, 4, 0, 1, },
{3, 2, 6, 4, 0, 1, 0, 0, },
{5, 4, 0, 2, 6, 7, 0, 0, },
{6, 4, 0, 2, 0, 0, 0, 0, },
{3, 2, 0, 4, 6, 7, 5, 1, },
{3, 2, 0, 4, 5, 1, 0, 0, },
{5, 1, 0, 4, 6, 7, 0, 0, },
{1, 0, 4, 5, 0, 0, 0, 0, },
{0, 0, 0, 0, 0, 0, 0, 0, },
{3, 2, 0, 1, 0, 0, 0, 0, },
{5, 4, 6, 7, 0, 0, 0, 0, },
{0, 0, 0, 0, 0, 0, 0, 0, },
};

/* clang-format on */

#ifdef RENDERING_LIGHT_CULLER_CALCULATE_LUT

// See e.g. http://lspiroengine.com/?p=153 for reference.
// Principles are the same, but differences to the article:
// * Order of planes / points is different in Godot.
// * We use a lookup table at runtime.
void RenderingLightCuller::create_LUT() {
	// Each pair of planes that are opposite can have an edge.
	for (int plane_0 = 0; plane_0 < PLANE_TOTAL; plane_0++) {
		// For each neighbor of the plane.
		PlaneOrder neighs[4];
		get_neighbouring_planes((PlaneOrder)plane_0, neighs);

		for (int n = 0; n < 4; n++) {
			int plane_1 = neighs[n];

			// If these are opposite we need to add the 2 points they share.
			PointOrder pts[2];
			get_corners_of_planes((PlaneOrder)plane_0, (PlaneOrder)plane_1, pts);

			add_LUT(plane_0, plane_1, pts);
		}
	}

	for (uint32_t n = 0; n < LUT_SIZE; n++) {
		compact_LUT_entry(n);
	}

	debug_print_LUT();
	debug_print_LUT_as_table();
}

// we can pre-create the entire LUT and store it hard coded as a static inside the executable!
// it is only small in size, 64 entries with max 8 bytes per entry
void RenderingLightCuller::debug_print_LUT_as_table() {
	print_line("\nLIGHT VOLUME TABLE BEGIN\n");

	print_line("Copy this to LUT_entry_sizes:\n");
	String sz = "{";
	for (int n = 0; n < LUT_SIZE; n++) {
		const LocalVector<uint8_t> &entry = _calculated_LUT[n];

		sz += itos(entry.size()) + ", ";
	}
	sz += "}";
	print_line(sz);
	print_line("\nCopy this to LUT_entries:\n");

	for (int n = 0; n < LUT_SIZE; n++) {
		const LocalVector<uint8_t> &entry = _calculated_LUT[n];

		String sz = "{";

		// First is the number of points in the entry.
		int s = entry.size();

		for (int p = 0; p < 8; p++) {
			if (p < s) {
				sz += itos(entry[p]);
			} else {
				sz += "0"; // just a spacer
			}

			sz += ", ";
		}

		sz += "},";
		print_line(sz);
	}

	print_line("\nLIGHT VOLUME TABLE END\n");
}

void RenderingLightCuller::debug_print_LUT() {
	for (int n = 0; n < LUT_SIZE; n++) {
		String sz;
		sz = "LUT" + itos(n) + ":\t";

		sz += plane_bitfield_to_string(n);
		print_line(sz);

		const LocalVector<uint8_t> &entry = _calculated_LUT[n];

		sz = "\t" + string_LUT_entry(entry);

		print_line(sz);
	}
}

String RenderingLightCuller::string_LUT_entry(const LocalVector<uint8_t> &p_entry) {
	String string;

	for (uint32_t n = 0; n < p_entry.size(); n++) {
		uint8_t val = p_entry[n];
		DEV_ASSERT(val < 8);
		const char *sz_point = string_points[val];
		string += sz_point;
		string += ", ";
	}

	return string;
}

String RenderingLightCuller::debug_string_LUT_entry(const LocalVector<uint8_t> &p_entry, bool p_pair) {
	String string;

	for (uint32_t i = 0; i < p_entry.size(); i++) {
		int pt_order = p_entry[i];
		if (p_pair && ((i % 2) == 0)) {
			string += itos(pt_order) + "-";
		} else {
			string += itos(pt_order) + ", ";
		}
	}

	return string;
}

void RenderingLightCuller::add_LUT(int p_plane_0, int p_plane_1, PointOrder p_pts[2]) {
	// Note that some entries to the LUT will be "impossible" situations,
	// because it contains all combinations of plane flips.
	uint32_t bit0 = 1 << p_plane_0;
	uint32_t bit1 = 1 << p_plane_1;

	// All entries of the LUT that have plane 0 set and plane 1 not set.
	for (uint32_t n = 0; n < 64; n++) {
		// If bit0 not set...
		if (!(n & bit0)) {
			continue;
		}

		// If bit1 set...
		if (n & bit1) {
			continue;
		}

		// Meets criteria.
		add_LUT_entry(n, p_pts);
	}
}

void RenderingLightCuller::add_LUT_entry(uint32_t p_entry_id, PointOrder p_pts[2]) {
	DEV_ASSERT(p_entry_id < LUT_SIZE);
	LocalVector<uint8_t> &entry = _calculated_LUT[p_entry_id];

	entry.push_back(p_pts[0]);
	entry.push_back(p_pts[1]);
}

void RenderingLightCuller::compact_LUT_entry(uint32_t p_entry_id) {
	DEV_ASSERT(p_entry_id < LUT_SIZE);
	LocalVector<uint8_t> &entry = _calculated_LUT[p_entry_id];

	int num_pairs = entry.size() / 2;

	if (num_pairs == 0) {
		return;
	}

	LocalVector<uint8_t> temp;

	String string;
	string = "Compact LUT" + itos(p_entry_id) + ":\t";
	string += debug_string_LUT_entry(entry, true);
	print_line(string);

	// Add first pair.
	temp.push_back(entry[0]);
	temp.push_back(entry[1]);
	unsigned int BFpairs = 1;

	string = debug_string_LUT_entry(temp) + " -> ";
	print_line(string);

	// Attempt to add a pair each time.
	for (int done = 1; done < num_pairs; done++) {
		string = "done " + itos(done) + ": ";
		// Find a free pair.
		for (int p = 1; p < num_pairs; p++) {
			unsigned int bit = 1 << p;
			// Is it done already?
			if (BFpairs & bit) {
				continue;
			}

			// There must be at least 1 free pair.
			// Attempt to add.
			int a = entry[p * 2];
			int b = entry[(p * 2) + 1];

			string += "[" + itos(a) + "-" + itos(b) + "], ";

			int found_a = temp.find(a);
			int found_b = temp.find(b);

			// Special case, if they are both already in the list, no need to add
			// as this is a link from the tail to the head of the list.
			if ((found_a != -1) && (found_b != -1)) {
				string += "foundAB link " + itos(found_a) + ", " + itos(found_b) + " ";
				BFpairs |= bit;
				goto found;
			}

			// Find a.
			if (found_a != -1) {
				string += "foundA " + itos(found_a) + " ";
				temp.insert(found_a + 1, b);
				BFpairs |= bit;
				goto found;
			}

			// Find b.
			if (found_b != -1) {
				string += "foundB " + itos(found_b) + " ";
				temp.insert(found_b, a);
				BFpairs |= bit;
				goto found;
			}

		} // Check each pair for adding.

		// If we got here before finding a link, the whole set of planes is INVALID
		// e.g. far and near plane only, does not create continuous sillouhette of edges.
		print_line("\tINVALID");
		entry.clear();
		return;

	found:;
		print_line(string);
		string = "\ttemp now : " + debug_string_LUT_entry(temp);
		print_line(string);
	}

	// temp should now be the sorted entry .. delete the old one and replace by temp.
	entry.clear();
	entry = temp;
}

void RenderingLightCuller::get_neighbouring_planes(PlaneOrder p_plane, PlaneOrder r_neigh_planes[4]) const {
	// Table of neighboring planes to each.
	static const PlaneOrder neigh_table[PLANE_TOTAL][4] = {
		{ // LSM_FP_NEAR
				PLANE_LEFT,
				PLANE_RIGHT,
				PLANE_TOP,
				PLANE_BOTTOM },
		{ // LSM_FP_FAR
				PLANE_LEFT,
				PLANE_RIGHT,
				PLANE_TOP,
				PLANE_BOTTOM },
		{ // LSM_FP_LEFT
				PLANE_TOP,
				PLANE_BOTTOM,
				PLANE_NEAR,
				PLANE_FAR },
		{ // LSM_FP_TOP
				PLANE_LEFT,
				PLANE_RIGHT,
				PLANE_NEAR,
				PLANE_FAR },
		{ // LSM_FP_RIGHT
				PLANE_TOP,
				PLANE_BOTTOM,
				PLANE_NEAR,
				PLANE_FAR },
		{ // LSM_FP_BOTTOM
				PLANE_LEFT,
				PLANE_RIGHT,
				PLANE_NEAR,
				PLANE_FAR },
	};

	for (int n = 0; n < 4; n++) {
		r_neigh_planes[n] = neigh_table[p_plane][n];
	}
}

// Given two planes, returns the two points shared by those planes.  The points are always
// returned in counter-clockwise order, assuming the first input plane is facing towards
// the viewer.

// param p_plane_a The plane facing towards the viewer.
// param p_plane_b A plane neighboring p_plane_a.
// param r_points An array of exactly two elements to be filled with the indices of the points
// on return.

void RenderingLightCuller::get_corners_of_planes(PlaneOrder p_plane_a, PlaneOrder p_plane_b, PointOrder r_points[2]) const {
	static const PointOrder fp_table[PLANE_TOTAL][PLANE_TOTAL][2] = {
		{
				// LSM_FP_NEAR
				{
						// LSM_FP_NEAR
						PT_NEAR_LEFT_TOP, PT_NEAR_RIGHT_TOP // Invalid combination.
				},
				{
						// LSM_FP_FAR
						PT_FAR_RIGHT_TOP, PT_FAR_LEFT_TOP // Invalid combination.
				},
				{
						// LSM_FP_LEFT
						PT_NEAR_LEFT_TOP,
						PT_NEAR_LEFT_BOTTOM,
				},
				{
						// LSM_FP_TOP
						PT_NEAR_RIGHT_TOP,
						PT_NEAR_LEFT_TOP,
				},
				{
						// LSM_FP_RIGHT
						PT_NEAR_RIGHT_BOTTOM,
						PT_NEAR_RIGHT_TOP,
				},
				{
						// LSM_FP_BOTTOM
						PT_NEAR_LEFT_BOTTOM,
						PT_NEAR_RIGHT_BOTTOM,
				},
		},

		{
				// LSM_FP_FAR
				{
						// LSM_FP_NEAR
						PT_FAR_LEFT_TOP, PT_FAR_RIGHT_TOP // Invalid combination.
				},
				{
						// LSM_FP_FAR
						PT_FAR_RIGHT_TOP, PT_FAR_LEFT_TOP // Invalid combination.
				},
				{
						// LSM_FP_LEFT
						PT_FAR_LEFT_BOTTOM,
						PT_FAR_LEFT_TOP,
				},
				{
						// LSM_FP_TOP
						PT_FAR_LEFT_TOP,
						PT_FAR_RIGHT_TOP,
				},
				{
						// LSM_FP_RIGHT
						PT_FAR_RIGHT_TOP,
						PT_FAR_RIGHT_BOTTOM,
				},
				{
						// LSM_FP_BOTTOM
						PT_FAR_RIGHT_BOTTOM,
						PT_FAR_LEFT_BOTTOM,
				},
		},

		{
				// LSM_FP_LEFT
				{
						// LSM_FP_NEAR
						PT_NEAR_LEFT_BOTTOM,
						PT_NEAR_LEFT_TOP,
				},
				{
						// LSM_FP_FAR
						PT_FAR_LEFT_TOP,
						PT_FAR_LEFT_BOTTOM,
				},
				{
						// LSM_FP_LEFT
						PT_FAR_LEFT_BOTTOM, PT_FAR_LEFT_BOTTOM // Invalid combination.
				},
				{
						// LSM_FP_TOP
						PT_NEAR_LEFT_TOP,
						PT_FAR_LEFT_TOP,
				},
				{
						// LSM_FP_RIGHT
						PT_FAR_LEFT_BOTTOM, PT_FAR_LEFT_BOTTOM // Invalid combination.
				},
				{
						// LSM_FP_BOTTOM
						PT_FAR_LEFT_BOTTOM,
						PT_NEAR_LEFT_BOTTOM,
				},
		},

		{
				// LSM_FP_TOP
				{
						// LSM_FP_NEAR
						PT_NEAR_LEFT_TOP,
						PT_NEAR_RIGHT_TOP,
				},
				{
						// LSM_FP_FAR
						PT_FAR_RIGHT_TOP,
						PT_FAR_LEFT_TOP,
				},
				{
						// LSM_FP_LEFT
						PT_FAR_LEFT_TOP,
						PT_NEAR_LEFT_TOP,
				},
				{
						// LSM_FP_TOP
						PT_NEAR_LEFT_TOP, PT_FAR_LEFT_TOP // Invalid combination.
				},
				{
						// LSM_FP_RIGHT
						PT_NEAR_RIGHT_TOP,
						PT_FAR_RIGHT_TOP,
				},
				{
						// LSM_FP_BOTTOM
						PT_FAR_LEFT_BOTTOM, PT_NEAR_LEFT_BOTTOM // Invalid combination.
				},
		},

		{
				// LSM_FP_RIGHT
				{
						// LSM_FP_NEAR
						PT_NEAR_RIGHT_TOP,
						PT_NEAR_RIGHT_BOTTOM,
				},
				{
						// LSM_FP_FAR
						PT_FAR_RIGHT_BOTTOM,
						PT_FAR_RIGHT_TOP,
				},
				{
						// LSM_FP_LEFT
						PT_FAR_RIGHT_BOTTOM, PT_FAR_RIGHT_BOTTOM // Invalid combination.
				},
				{
						// LSM_FP_TOP
						PT_FAR_RIGHT_TOP,
						PT_NEAR_RIGHT_TOP,
				},
				{
						// LSM_FP_RIGHT
						PT_FAR_RIGHT_BOTTOM, PT_FAR_RIGHT_BOTTOM // Invalid combination.
				},
				{
						// LSM_FP_BOTTOM
						PT_NEAR_RIGHT_BOTTOM,
						PT_FAR_RIGHT_BOTTOM,
				},
		},

		// ==

		//	P_NEAR,
		//	P_FAR,
		//	P_LEFT,
		//	P_TOP,
		//	P_RIGHT,
		//	P_BOTTOM,

		{
				// LSM_FP_BOTTOM
				{
						// LSM_FP_NEAR
						PT_NEAR_RIGHT_BOTTOM,
						PT_NEAR_LEFT_BOTTOM,
				},
				{
						// LSM_FP_FAR
						PT_FAR_LEFT_BOTTOM,
						PT_FAR_RIGHT_BOTTOM,
				},
				{
						// LSM_FP_LEFT
						PT_NEAR_LEFT_BOTTOM,
						PT_FAR_LEFT_BOTTOM,
				},
				{
						// LSM_FP_TOP
						PT_NEAR_LEFT_BOTTOM, PT_FAR_LEFT_BOTTOM // Invalid combination.
				},
				{
						// LSM_FP_RIGHT
						PT_FAR_RIGHT_BOTTOM,
						PT_NEAR_RIGHT_BOTTOM,
				},
				{
						// LSM_FP_BOTTOM
						PT_FAR_LEFT_BOTTOM, PT_NEAR_LEFT_BOTTOM // Invalid combination.
				},
		},

		// ==

	};
	r_points[0] = fp_table[p_plane_a][p_plane_b][0];
	r_points[1] = fp_table[p_plane_a][p_plane_b][1];
}

#endif

bool RendererSceneOcclusionCull::HZBuffer::occlusion_jitter_enabled = false;

void RendererSceneOcclusionCull::HZBuffer::_clear_mips()
{
	if (sizes.is_empty()) {
		return; // Already cleared
	}

	data.clear();
	sizes.clear();
	mips.clear();

	debug_data.clear();
	if (debug_image.is_valid()) {
		debug_image.unref();
	}

	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(debug_texture);
}

void RendererSceneOcclusionCull::HZBuffer::_resize_mips(const Size2i& p_size)
{
	occlusion_buffer_size = p_size;

	if (p_size == Size2i()) {
		_clear_mips();
		return;
	}

	if (!sizes.is_empty() && p_size == sizes[0]) {
		return; // Size didn't change
	}

	int mip_count = 0;
	int data_size = 0;
	int w = p_size.x;
	int h = p_size.y;

	while (true) {
		data_size += h * w;

		w = MAX(1, w >> 1);
		h = MAX(1, h >> 1);

		mip_count++;

		if (w == 1U && h == 1U) {
			data_size += 1U;
			mip_count++;
			break;
		}
	}

	data.resize(data_size);
	mips.resize(mip_count);
	sizes.resize(mip_count);

	w = p_size.x;
	h = p_size.y;
	float* ptr = data.ptr();

	for (int i = 0; i < mip_count; i++) {
		sizes[i] = Size2i(w, h);
		mips[i] = ptr;

		ptr = &ptr[w * h];
		w = MAX(1, w >> 1);
		h = MAX(1, h >> 1);
	}

	for (int i = 0; i < data_size; i++) {
		data[i] = FLT_MAX;
	}

	debug_data.resize(sizes[0].x * sizes[0].y);
	if (debug_texture.is_valid()) {
		Renderer::free_rid(debug_texture);
		debug_texture = RID();
	}
}

void RendererSceneOcclusionCull::HZBuffer::update_mips()
{
	// Keep this up to date as a local to be used for occlusion timers.
	occlusion_frame = Engine::get_frames_drawn();

	if (sizes.is_empty()) {
		return;
	}

	for (uint32_t mip = 1; mip < mips.size(); mip++) {
		for (int y = 0; y < sizes[mip].y; y++) {
			for (int x = 0; x < sizes[mip].x; x++) {
				int prev_x = x * 2;
				int prev_y = y * 2;

				int prev_w = sizes[mip - 1].width;
				int prev_h = sizes[mip - 1].height;

				bool odd_w = (prev_w % 2) != 0;
				bool odd_h = (prev_h % 2) != 0;

#define CHECK_OFFSET(xx, yy)                                                                       \
	max_depth =                                                                                    \
		MAX(max_depth, mips[mip - 1][MIN(prev_h - 1, prev_y + (yy)) * prev_w +                     \
									 MIN(prev_w - 1, prev_x + (xx))])

				float max_depth = mips[mip - 1][prev_y * sizes[mip - 1].x + prev_x];
				CHECK_OFFSET(0, 1);
				CHECK_OFFSET(1, 0);
				CHECK_OFFSET(1, 1);

				if (odd_w) {
					CHECK_OFFSET(2, 0);
					CHECK_OFFSET(2, 1);
				}

				if (odd_h) {
					CHECK_OFFSET(0, 2);
					CHECK_OFFSET(1, 2);
				}

				if (odd_w && odd_h) {
					CHECK_OFFSET(2, 2);
				}

				mips[mip][y * sizes[mip].x + x] = max_depth;
#undef CHECK_OFFSET
			}
		}
	}
}

RID RendererSceneOcclusionCull::HZBuffer::get_debug_texture()
{
	if (sizes.is_empty() || sizes[0] == Size2i()) {
		return RID();
	}

	if (debug_image.is_null()) {
		debug_image.instantiate();
	}

	unsigned char* ptrw = debug_data.ptrw();
	for (int i = 0; i < debug_data.size(); i++) {
		ptrw[i] = MIN(Math::log(1.0 + mips[0][i]) / Math::log(1.0 + debug_tex_range), 1.0) * 255;
	}

	debug_image->set_data(sizes[0].x, sizes[0].y, false, Image::FORMAT_L8, debug_data);

	if (debug_texture.is_null()) {
		debug_texture = Renderer::texture_2d_create(debug_image);
	}
	else {
		Renderer::texture_2d_update(debug_texture, debug_image);
	}

	return debug_texture;
}

#ifndef MODULE_RAYCAST_ENABLED

void RendererSceneOcclusionCull::HZBuffer::clear() { _clear_mips(); }

void RendererSceneOcclusionCull::HZBuffer::resize(const Size2i& p_size) { _resize_mips(p_size); }

void RendererSceneOcclusionCull::HZBuffer::sort_rays(const Vector3&, bool) {}

void RendererSceneOcclusionCull::HZBuffer::update_camera_rays(
	const Transform3D&, const Vector3&, const Vector2&, real_t, bool)
{
}

RendererSceneOcclusionCull::HZBuffer::~HZBuffer() {}

#endif // MODULE_RAYCAST_ENABLED

// ---------------------------------------------------------------------------
// RendererCanvasCull
// ---------------------------------------------------------------------------

// Use the same antialiasing feather size as flat StyleBox's default
// (but doubled, as it's specified for both sides here).
// This value is empirically determined to provide good antialiasing quality
// while not making lines appear too soft.
const static float FEATHER_SIZE = 1.25f;

static RendererCanvasCull* _canvas_cull_singleton = nullptr;

void RendererCanvasCull::_dependency_changed(
	Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker)
{
	Item* item = (Item*)p_tracker->userdata;

	switch (p_notification) {
	case Dependency::DEPENDENCY_CHANGED_MATERIAL: {
		_canvas_cull_singleton->_item_queue_update(item, true);
	} break;
	default: {
	} break;
	}
}

void RendererCanvasCull::_dependency_deleted(const RID& p_dependency, DependencyTracker* p_tracker)
{
	Item* item = (Item*)p_tracker->userdata;

	if (p_dependency == item->material) {
		_canvas_cull_singleton->canvas_item_set_material(item->self, RID());
	}
	_canvas_cull_singleton->_item_queue_update(item, true);
}

void RendererCanvasCull::_render_canvas_item_tree(RID p_to_render_target,
	Item** p_child_items, int p_child_item_count, const Transform2D& p_transform,
	const Rect2& p_clip_rect, const Color& p_modulate, RendererCanvasRender::Light* p_lights,
	RendererCanvasRender::Light* p_directional_lights,
	RSE::CanvasItemTextureFilter p_default_filter, RSE::CanvasItemTextureRepeat p_default_repeat,
	bool p_snap_2d_vertices_to_pixel, uint32_t p_canvas_cull_mask,
	RenderingServerTypes::RenderInfo* r_render_info)
{
	RENDER_TIMESTAMP("Cull CanvasItem Tree");

	// This is used to avoid passing the camera transform down the rendering
	// function calls, as it won't be used in 99% of cases, because the camera
	// transform is normally concatenated with the item global transform.
	_current_camera_transform = p_transform;

	memset(z_list, 0, z_range * sizeof(RCR::Item*));
	memset(z_last_list, 0, z_range * sizeof(RCR::Item*));

	for (int i = 0; i < p_child_item_count; i++) {
		_cull_canvas_item(p_child_items[i], p_transform, p_clip_rect, Color(1, 1, 1, 1), 0,
			z_list, z_last_list, nullptr, nullptr, false, p_canvas_cull_mask, Point2(), 1, nullptr);
	}

	RCR::Item* list = nullptr;
	RCR::Item* list_end = nullptr;

	for (int i = 0; i < z_range; i++) {
		if (!z_list[i]) {
			continue;
		}
		if (!list) {
			list = z_list[i];
			list_end = z_last_list[i];
		}
		else {
			list_end->next = z_list[i];
			list_end = z_last_list[i];
		}
	}

	RENDER_TIMESTAMP("Render CanvasItems");

	bool sdf_flag;
	Renderer::canvas_render->canvas_render_items(p_to_render_target, list, p_modulate, p_lights,
		p_directional_lights, p_transform, p_default_filter, p_default_repeat,
		p_snap_2d_vertices_to_pixel, sdf_flag, r_render_info);
	if (sdf_flag) {
		sdf_used = true;
	}
}

void RendererCanvasCull::_collect_ysort_children(RendererCanvasCull::Item* p_canvas_item,
	RendererCanvasCull::Item* p_material_owner, const Color& p_modulate,
	RendererCanvasCull::Item** r_items, int& r_index, int& r_ysort_children_count, int p_z,
	uint32_t p_canvas_cull_mask)
{
	int child_item_count = p_canvas_item->child_items.size();
	RendererCanvasCull::Item** child_items = p_canvas_item->child_items.ptrw();
	for (int i = 0; i < child_item_count; i++) {
		if (child_items[i]->visible) {
			if (child_items[i]->visibility_layer & p_canvas_cull_mask) {
				// To y-sort according to the item's final position, physics interpolation
				// and transform snapping need to be applied before y-sorting.
				Transform2D child_xform;
				if (!interpolation_enabled || !child_items[i]->interpolated ||
					!child_items[i]->on_interpolate_transform_list) {
					child_xform = child_items[i]->xform_curr;
				}
				else {
					real_t f = Engine::get_physics_interpolation_fraction();
					TransformInterpolator::interpolate_transform_2d(
						child_items[i]->xform_prev, child_items[i]->xform_curr, child_xform, f);
				}

				if (snapping_2d_transforms_to_pixel) {
					child_xform.columns[2] = (child_xform.columns[2] + Point2(0.5, 0.5)).floor();
				}

				r_items[r_index] = child_items[i];
				child_items[i]->ysort_xform = p_canvas_item->ysort_xform * child_xform;
				child_items[i]->material_owner =
					child_items[i]->use_parent_material ? p_material_owner : nullptr;
				child_items[i]->ysort_modulate = p_modulate;
				child_items[i]->ysort_index = r_index;
				child_items[i]->ysort_parent_abs_z_index = p_z;

				if (!child_items[i]->repeat_source) {
					child_items[i]->repeat_size = p_canvas_item->repeat_size;
					child_items[i]->repeat_times = p_canvas_item->repeat_times;
					child_items[i]->repeat_source_item = p_canvas_item->repeat_source_item;
				}

				// Y sorted canvas items are flattened into r_items. Calculate their absolute z
				// index to use when rendering r_items.
				int abs_z = 0;
				if (child_items[i]->z_relative) {
					abs_z = CLAMP(p_z + child_items[i]->z_index, RSE::CANVAS_ITEM_Z_MIN,
						RSE::CANVAS_ITEM_Z_MAX);
				}
				else {
					abs_z = child_items[i]->z_index;
				}

				r_index++;

				if (child_items[i]->sort_y) {
					_collect_ysort_children(child_items[i],
						child_items[i]->use_parent_material ? p_material_owner : child_items[i],
						p_modulate * child_items[i]->modulate, r_items, r_index,
						r_ysort_children_count, abs_z, p_canvas_cull_mask);
				}
			}
			else {
				r_ysort_children_count--;
				if (child_items[i]->sort_y) {
					r_ysort_children_count -= child_items[i]->ysort_children_count;
				}
			}
		}
	}
}

int RendererCanvasCull::_count_ysort_children(RendererCanvasCull::Item* p_canvas_item)
{
	int ysort_children_count = 0;
	int child_item_count = p_canvas_item->child_items.size();
	RendererCanvasCull::Item* const* child_items = p_canvas_item->child_items.ptr();
	for (int i = 0; i < child_item_count; i++) {
		if (child_items[i]->visible) {
			ysort_children_count++;
			if (child_items[i]->sort_y) {
				if (child_items[i]->ysort_children_count == -1) {
					child_items[i]->ysort_children_count = _count_ysort_children(child_items[i]);
				}
				ysort_children_count += child_items[i]->ysort_children_count;
			}
		}
	}
	return ysort_children_count;
}

void RendererCanvasCull::_mark_ysort_dirty(RendererCanvasCull::Item* ysort_owner)
{
	do {
		ysort_owner->ysort_children_count = -1;
		ysort_owner = canvas_item_owner.owns(ysort_owner->parent)
						  ? canvas_item_owner.get_or_null(ysort_owner->parent)
						  : nullptr;
	} while (ysort_owner && ysort_owner->sort_y);
}

void RendererCanvasCull::_attach_canvas_item_for_draw(RendererCanvasCull::Item* ci,
	RendererCanvasCull::Item* p_canvas_clip, RCR::Item** r_z_list,
	RCR::Item** r_z_last_list, const Transform2D& p_transform,
	const Rect2& p_clip_rect, Rect2 p_global_rect, const Color& p_modulate, int p_z,
	RendererCanvasCull::Item* p_material_owner, bool p_use_canvas_group,
	RCR::Item* r_canvas_group_from)
{

	if (p_use_canvas_group) {
		int zidx = p_z - RSE::CANVAS_ITEM_Z_MIN;
		if (r_canvas_group_from == nullptr) {
			// no list before processing this item, means must put stuff in group from the beginning
			// of list.
			r_canvas_group_from = r_z_list[zidx];
		}
		else {
			// there was a list before processing, so begin group from this one.
			r_canvas_group_from = r_canvas_group_from->next;
		}

		if (r_canvas_group_from) {
			// Has a place to begin the group from!

			// compute a global rect (in global coords) for children in the same z layer
			Rect2 rect_accum;
			RCR::Item* c = r_canvas_group_from;
			while (c) {
				if (c == r_canvas_group_from) {
					rect_accum = c->global_rect_cache;
				}
				else {
					rect_accum = rect_accum.merge(c->global_rect_cache);
				}

				c = c->next;
			}

			// We have two choices now, if user has drawn something, we must assume users wants to
			// draw the "mask", so compute the size based on this. If nothing has been drawn, we
			// just take it over and draw it ourselves.
			if (ci->canvas_group->first.second &&
				(ci->commands == nullptr ||
					(ci->commands->next == nullptr &&
						ci->commands->type == RendererCanvasCull::Item::Command::TYPE_RECT &&
						(reinterpret_cast<RendererCanvasCull::Item::CommandRect*>(ci->commands)->flags &
							RendererCanvasRender::CANVAS_RECT_IS_GROUP)))) {
				// No commands, or sole command is the one used to draw, so we (re)create the draw
				// command.
				ci->clear();

				if (rect_accum == Rect2()) {
					rect_accum.size = Size2(1, 1);
				}

				rect_accum = rect_accum.grow(ci->canvas_group->second.first);

				// draw it?
				RCR::Item::CommandRect* crect =
					ci->alloc_command(RCR::Item::Command::TYPE_RECT);

				crect->flags =
					RendererCanvasRender::CANVAS_RECT_IS_GROUP; // so we can recognize it later
				crect->rect = p_transform.affine_inverse().xform(rect_accum);
				crect->modulate = Color(1, 1, 1, 1);

				// the global rect is used to do the copying, so update it
				p_global_rect =
					rect_accum.grow(ci->canvas_group->second.second.second); // grow again by clear margin
				p_global_rect.position += p_clip_rect.position;
			}
			else {
				p_global_rect.position -= p_clip_rect.position;

				p_global_rect = p_global_rect.merge(rect_accum); // must use both rects for this
				p_global_rect =
					p_global_rect.grow(ci->canvas_group->second.second.second); // grow by clear margin

				p_global_rect.position += p_clip_rect.position;
			}

			// Very important that this is cleared after used in RendererCanvasRender to avoid
			// potential crashes.
			r_canvas_group_from->canvas_group_owner = ci;
		}
	}

	if (((ci->commands != nullptr || ci->visibility_notifier) &&
			p_clip_rect.intersects(p_global_rect, true)) ||
		ci->has_copy_back_buffer) {
		// Something to draw?

		if (ci->update_when_visible) {
			Renderer::redraw_request();
		}

		if (ci->commands != nullptr || ci->has_copy_back_buffer) {
			ci->final_transform =
				!ci->use_identity_transform ? p_transform : _current_camera_transform;
			ci->final_modulate = p_modulate * ci->self_modulate;
			ci->global_rect_cache = p_global_rect;
			ci->global_rect_cache.position -= p_clip_rect.position;
			ci->light_masked = false;

			int zidx = p_z - RSE::CANVAS_ITEM_Z_MIN;

			if (r_z_last_list[zidx]) {
				r_z_last_list[zidx]->next = ci;
				r_z_last_list[zidx] = ci;

			}
			else {
				r_z_list[zidx] = ci;
				r_z_last_list[zidx] = ci;
			}

			ci->z_final = p_z;

			ci->next = nullptr;
		}

		if (ci->visibility_notifier) {
			if (!ci->visibility_notifier->visible_element.in_list()) {
				visibility_notifier_list.add(&ci->visibility_notifier->visible_element);
				ci->visibility_notifier->just_visible = true;
			}

			ci->visibility_notifier->visible_in_frame = RendererCompositor::get_frame_number();
		}
	}
	else if (ci->repeat_source) {
		// If repeat source does not draw itself it still needs transform updated as its child
		// items' repeat offsets are relative to it.
		ci->final_transform = p_transform;
	}
}

void RendererCanvasCull::_cull_canvas_item(Item* p_canvas_item, const Transform2D& p_parent_xform,
	const Rect2& p_clip_rect, const Color& p_modulate, int p_z,
	RCR::Item** r_z_list, RCR::Item** r_z_last_list,
	Item* p_canvas_clip, Item* p_material_owner, bool p_is_already_y_sorted,
	uint32_t p_canvas_cull_mask, const Point2& p_repeat_size, int p_repeat_times,
	RCR::Item* p_repeat_source_item)
{
	Item* ci = p_canvas_item;

	if (!ci->visible) {
		return;
	}

	if (!(ci->visibility_layer & p_canvas_cull_mask)) {
		return;
	}

	if (ci->children_order_dirty) {
		auto idx_cmp = [](const Item* p_left, const Item* p_right) { return p_left->index < p_right->index; };
		ci->child_items.sort_custom<decltype(idx_cmp)>(idx_cmp);
		ci->children_order_dirty = false;
	}

	if (ci->use_parent_material && p_material_owner) {
		ci->material_owner = p_material_owner;
	}
	else {
		p_material_owner = ci;
		ci->material_owner = nullptr;
	}

	Color modulate = ci->modulate * p_modulate;

	if (modulate.a < 0.007) {
		return;
	}

	Rect2 rect = ci->get_rect();

	if (ci->visibility_notifier) {
		if (ci->visibility_notifier->area.size != Vector2()) {
			rect = rect.merge(ci->visibility_notifier->area);
		}
	}

	// Always calculate final transform as if not using identity xform.
	// This is so the expected transform is passed to children.
	// However, if use_identity_xform is set,
	// we can override the transform for rendering purposes for this item only.
	Transform2D self_xform;
	Transform2D final_xform;
	if (p_is_already_y_sorted) {
		// Y-sorted item's final transform is calculated before y-sorting,
		// and is passed as `p_parent_xform` afterwards. No need to recalculate.
		final_xform = p_parent_xform;
	}
	else {
		if (!interpolation_enabled || !ci->interpolated ||
			!ci->on_interpolate_transform_list) {
			self_xform = ci->xform_curr;
		}
		else {
			real_t f = Engine::get_physics_interpolation_fraction();
			TransformInterpolator::interpolate_transform_2d(
				ci->xform_prev, ci->xform_curr, self_xform, f);
		}

		Transform2D parent_xform = p_parent_xform;

		if (snapping_2d_transforms_to_pixel) {
			self_xform.columns[2] = (self_xform.columns[2] + Point2(0.5, 0.5)).floor();
			parent_xform.columns[2] = (parent_xform.columns[2] + Point2(0.5, 0.5)).floor();
		}

		final_xform = parent_xform * self_xform;
	}

	Point2 repeat_size = p_repeat_size;
	int repeat_times = p_repeat_times;
	RCR::Item* repeat_source_item = p_repeat_source_item;

	if (ci->repeat_source) {
		repeat_size = ci->repeat_size;
		repeat_times = ci->repeat_times;
		repeat_source_item = ci;
	}
	else {
		ci->repeat_size = repeat_size;
		ci->repeat_times = repeat_times;
		ci->repeat_source_item = repeat_source_item;
	}

	Rect2 global_rect;
	if (!p_canvas_item->use_identity_transform) {
		global_rect = final_xform.xform(rect);
	}
	else {
		global_rect = _current_camera_transform.xform(rect);
	}
	if (repeat_source_item && (repeat_size.x || repeat_size.y)) {
		// Top-left repeated rect.
		Rect2 corner_rect = global_rect;
		corner_rect.position -=
			repeat_source_item->final_transform.basis_xform((repeat_times / 2) * repeat_size);
		global_rect = corner_rect;

		// Plus top-right repeated rect.
		Size2 size_x_offset =
			repeat_source_item->final_transform.basis_xform(repeat_times * Size2(repeat_size.x, 0));
		corner_rect.position += size_x_offset;
		global_rect = global_rect.merge(corner_rect);

		// Plus bottom-right repeated rect.
		corner_rect.position +=
			repeat_source_item->final_transform.basis_xform(repeat_times * Size2(0, repeat_size.y));
		global_rect = global_rect.merge(corner_rect);

		// Plus bottom-left repeated rect.
		corner_rect.position -= size_x_offset;
		global_rect = global_rect.merge(corner_rect);
	}
	global_rect.position += p_clip_rect.position;

	int child_item_count = ci->child_items.size();
	Item** child_items = ci->child_items.ptrw();

	if (ci->clip) {
		if (p_canvas_clip != nullptr) {
			ci->final_clip_rect = p_canvas_clip->final_clip_rect.intersection(global_rect);
		}
		else {
			ci->final_clip_rect = p_clip_rect.intersection(global_rect);
		}
		if (ci->final_clip_rect.size.width < 0.5 || ci->final_clip_rect.size.height < 0.5) {
			// The clip rect area is 0, so don't draw the item.
			return;
		}
		ci->final_clip_rect.position = ci->final_clip_rect.position.round();
		ci->final_clip_rect.size = ci->final_clip_rect.size.round();
		ci->final_clip_owner = ci;

	}
	else {
		ci->final_clip_owner = p_canvas_clip;
	}

	int parent_z = p_z;
	if (ci->z_relative) {
		p_z = CLAMP(p_z + ci->z_index, RSE::CANVAS_ITEM_Z_MIN, RSE::CANVAS_ITEM_Z_MAX);
	}
	else {
		p_z = ci->z_index;
	}

	if (ci->sort_y) {
		if (!p_is_already_y_sorted) {
			if (ci->ysort_children_count == -1) {
				ci->ysort_children_count = _count_ysort_children(ci);
			}

			child_item_count = ci->ysort_children_count + 1;
			child_items = (Item**)alloca(child_item_count * sizeof(Item*));

			ci->ysort_xform = Transform2D();
			ci->ysort_modulate = Color(ci->modulate[0] ? 1 / ci->modulate[0] : 0,
				ci->modulate[1] ? 1 / ci->modulate[1] : 0,
				ci->modulate[2] ? 1 / ci->modulate[2] : 0,
				ci->modulate[3] ? 1 / ci->modulate[3] : 0);
			ci->ysort_index = 0;
			ci->ysort_parent_abs_z_index = parent_z;
			child_items[0] = ci;
			int i = 1;
			_collect_ysort_children(ci, p_material_owner, Color(1, 1, 1, 1), child_items, i,
				child_item_count, p_z, p_canvas_cull_mask);

			auto y_cmp = [](const Item* p_left, const Item* p_right) {
				const real_t left_y = p_left->ysort_xform.columns[2].y;
				const real_t right_y = p_right->ysort_xform.columns[2].y;
				return Math::is_equal_approx(left_y, right_y) ? (p_left->ysort_index < p_right->ysort_index) : (left_y < right_y);
			};
			SortArray<Item*, decltype(y_cmp)> sorter{ y_cmp };
			sorter.sort(child_items, child_item_count);

			for (i = 0; i < child_item_count; i++) {
				_cull_canvas_item(child_items[i], final_xform * child_items[i]->ysort_xform,
					p_clip_rect, modulate * child_items[i]->ysort_modulate,
					child_items[i]->ysort_parent_abs_z_index, r_z_list, r_z_last_list,
					(Item*)ci->final_clip_owner, (Item*)child_items[i]->material_owner, true,
					p_canvas_cull_mask, child_items[i]->repeat_size, child_items[i]->repeat_times,
					child_items[i]->repeat_source_item);
			}
		}
		else {
			RCR::Item* canvas_group_from = nullptr;
			bool use_canvas_group = ci->canvas_group != nullptr &&
									(ci->canvas_group->first.second || ci->commands != nullptr);
			if (use_canvas_group) {
				int zidx = p_z - RSE::CANVAS_ITEM_Z_MIN;
				canvas_group_from = r_z_last_list[zidx];
			}

			_attach_canvas_item_for_draw(ci, p_canvas_clip, r_z_list, r_z_last_list, final_xform,
				p_clip_rect, global_rect, modulate, p_z, p_material_owner, use_canvas_group,
				canvas_group_from);
		}
	}
	else {
		RCR::Item* canvas_group_from = nullptr;
		bool use_canvas_group =
			ci->canvas_group != nullptr && (ci->canvas_group->first.second || ci->commands != nullptr);
		if (use_canvas_group) {
			int zidx = p_z - RSE::CANVAS_ITEM_Z_MIN;
			canvas_group_from = r_z_last_list[zidx];
		}

		for (int i = 0; i < child_item_count; i++) {
			if (!child_items[i]->behind && !use_canvas_group) {
				continue;
			}
			_cull_canvas_item(child_items[i], final_xform, p_clip_rect, modulate, p_z, r_z_list,
				r_z_last_list, (Item*)ci->final_clip_owner, p_material_owner, false,
				p_canvas_cull_mask, repeat_size, repeat_times, repeat_source_item);
		}
		_attach_canvas_item_for_draw(ci, p_canvas_clip, r_z_list, r_z_last_list, final_xform,
			p_clip_rect, global_rect, modulate, p_z, p_material_owner, use_canvas_group,
			canvas_group_from);
		for (int i = 0; i < child_item_count; i++) {
			if (child_items[i]->behind || use_canvas_group) {
				continue;
			}
			_cull_canvas_item(child_items[i], final_xform, p_clip_rect, modulate, p_z, r_z_list,
				r_z_last_list, (Item*)ci->final_clip_owner, p_material_owner, false,
				p_canvas_cull_mask, repeat_size, repeat_times, repeat_source_item);
		}
	}
}

void RendererCanvasCull::render_canvas(RID p_render_target, Canvas* p_canvas,
	const Transform2D& p_transform, RendererCanvasRender::Light* p_lights,
	RendererCanvasRender::Light* p_directional_lights, const Rect2& p_clip_rect,
	RSE::CanvasItemTextureFilter p_default_filter, RSE::CanvasItemTextureRepeat p_default_repeat,
	bool p_snap_2d_transforms_to_pixel, bool p_snap_2d_vertices_to_pixel, uint32_t canvas_cull_mask,
	RenderingServerTypes::RenderInfo* r_render_info)
{
	sdf_used = false;
	snapping_2d_transforms_to_pixel = p_snap_2d_transforms_to_pixel;

	if (p_canvas->children_order_dirty) {
		auto cmp = [](const Item* a, const Item* b) { return a->index < b->index; };
		p_canvas->child_items.sort_custom<decltype(cmp)>(cmp);
		p_canvas->children_order_dirty = false;
	}

	int l = p_canvas->child_items.size();
	Item** ci = p_canvas->child_items.ptrw();

	_render_canvas_item_tree(p_render_target, ci, l, p_transform, p_clip_rect, p_canvas->modulate,
		p_lights, p_directional_lights, p_default_filter, p_default_repeat,
		p_snap_2d_vertices_to_pixel, canvas_cull_mask, r_render_info);
}

bool RendererCanvasCull::was_sdf_used() { return sdf_used; }

RID RendererCanvasCull::canvas_allocate() { return canvas_owner.allocate_rid(); }

void RendererCanvasCull::canvas_initialize(RID p_rid) { canvas_owner.initialize_rid(p_rid); }

void RendererCanvasCull::canvas_set_item_mirroring(
	RID p_canvas, RID p_item, const Point2& p_mirroring)
{
	Canvas* canvas = canvas_owner.get_or_null(p_canvas);
	ERR_FAIL_NULL(canvas);
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	int idx = canvas->find_item(canvas_item);
	ERR_FAIL_COND(idx == -1);

	bool is_repeat_source = (p_mirroring.x || p_mirroring.y);
	canvas_item->repeat_source = is_repeat_source;
	canvas_item->repeat_source_item = is_repeat_source ? canvas_item : nullptr;
	canvas_item->repeat_size = p_mirroring;
	canvas_item->repeat_times = 1;
}

void RendererCanvasCull::canvas_set_item_repeat(
	RID p_item, const Point2& p_repeat_size, int p_repeat_times)
{
	ERR_FAIL_COND(p_repeat_times < 0);
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	bool is_repeat_source = (p_repeat_size.x || p_repeat_size.y) && p_repeat_times;
	canvas_item->repeat_source = is_repeat_source;
	canvas_item->repeat_source_item = is_repeat_source ? canvas_item : nullptr;
	canvas_item->repeat_size = p_repeat_size;
	canvas_item->repeat_times = p_repeat_times;
}

void RendererCanvasCull::canvas_set_modulate(RID p_canvas, const Color& p_color)
{
	Canvas* canvas = canvas_owner.get_or_null(p_canvas);
	ERR_FAIL_NULL(canvas);
	canvas->modulate = p_color;
}

void RendererCanvasCull::canvas_set_disable_scale(bool p_disable) { disable_scale = p_disable; }

void RendererCanvasCull::canvas_set_parent(RID p_canvas, RID p_parent, float p_scale)
{
	Canvas* canvas = canvas_owner.get_or_null(p_canvas);
	ERR_FAIL_NULL(canvas);

	canvas->parent = p_parent;
	canvas->parent_scale = p_scale;
}

RID RendererCanvasCull::canvas_item_allocate() { return canvas_item_owner.allocate_rid(); }

void RendererCanvasCull::canvas_item_initialize(RID p_rid)
{
	canvas_item_owner.initialize_rid(p_rid);
	Item* instance = canvas_item_owner.get_or_null(p_rid);
	instance->self = p_rid;
}

void RendererCanvasCull::canvas_item_set_parent(RID p_item, RID p_parent)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	if (canvas_item->parent.is_valid()) {
		if (canvas_owner.owns(canvas_item->parent)) {
			Canvas* canvas = canvas_owner.get_or_null(canvas_item->parent);
			canvas->erase_item(canvas_item);
		}
		else if (canvas_item_owner.owns(canvas_item->parent)) {
			Item* item_owner = canvas_item_owner.get_or_null(canvas_item->parent);
			item_owner->child_items.erase(canvas_item);

			if (item_owner->sort_y) {
				_mark_ysort_dirty(item_owner);
			}
		}

		canvas_item->parent = RID();
	}

	if (p_parent.is_valid()) {
		if (canvas_owner.owns(p_parent)) {
			Canvas* canvas = canvas_owner.get_or_null(p_parent);
			canvas->child_items.push_back(canvas_item);
			canvas->children_order_dirty = true;
		}
		else if (canvas_item_owner.owns(p_parent)) {
			Item* item_owner = canvas_item_owner.get_or_null(p_parent);
			item_owner->child_items.push_back(canvas_item);
			item_owner->children_order_dirty = true;

			if (item_owner->sort_y) {
				_mark_ysort_dirty(item_owner);
			}

		}
		else {
			ERR_FAIL_MSG("Invalid parent.");
		}
	}

	canvas_item->parent = p_parent;
}

void RendererCanvasCull::canvas_item_set_visible(RID p_item, bool p_visible)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->visible = p_visible;

	_mark_ysort_dirty(canvas_item);
}

void RendererCanvasCull::canvas_item_set_light_mask(RID p_item, int p_mask)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->light_mask = p_mask;
}

void RendererCanvasCull::canvas_item_set_transform(RID p_item, const Transform2D& p_transform)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	if (interpolation_enabled && canvas_item->interpolated) {
		if (!canvas_item->on_interpolate_transform_list) {
			canvas_item_transform_update_list_curr->push_back(p_item);
			canvas_item->on_interpolate_transform_list = true;
		}
		else {
			DEV_ASSERT(canvas_item_transform_update_list_curr->size() > 0);
		}
	}

	canvas_item->xform_curr = p_transform;
}

void RendererCanvasCull::canvas_item_set_visibility_layer(RID p_item, uint32_t p_visibility_layer)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->visibility_layer = p_visibility_layer;
}

uint32_t RendererCanvasCull::canvas_item_get_visibility_layer(RID p_item)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	if (!canvas_item) {
		return 0;
	}
	return canvas_item->visibility_layer;
}

void RendererCanvasCull::canvas_item_set_clip(RID p_item, bool p_clip)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->clip = p_clip;
}

void RendererCanvasCull::canvas_item_set_distance_field_mode(RID p_item, bool p_enable)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->distance_field = p_enable;
}

void RendererCanvasCull::canvas_item_set_custom_rect(
	RID p_item, bool p_custom_rect, const Rect2& p_rect)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->custom_rect = p_custom_rect;
	canvas_item->rect = p_rect;
}

void RendererCanvasCull::canvas_item_set_modulate(RID p_item, const Color& p_color)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->modulate = p_color;
}

void RendererCanvasCull::canvas_item_set_self_modulate(RID p_item, const Color& p_color)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->self_modulate = p_color;
}

void RendererCanvasCull::canvas_item_set_draw_behind_parent(RID p_item, bool p_enable)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->behind = p_enable;
}

void RendererCanvasCull::canvas_item_set_use_identity_transform(RID p_item, bool p_enable)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->use_identity_transform = p_enable;
}

void RendererCanvasCull::canvas_item_set_update_when_visible(RID p_item, bool p_update)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->update_when_visible = p_update;
}

// Compensate the width added by the antialiasing feather by reducing the base line width.
// For line widths lower than or equal to 1.0, this is done with a multiplier,
// while line widths greater than 1.0 use a constant offset clamped to a width of 1.0.
// While the offset is not equal to `FEATHER_SIZE`, this is empirically determined
// to give a good result on various foreground/background colors.
// This method assumes the check for whether the line is antialiased
// has already been done.
float RendererCanvasCull::canvas_item_get_compensated_antialiasing_width(float p_width) const
{
	if (p_width > 0.0f) {
		if (p_width <= (FEATHER_SIZE * 2.0f + CMP_EPSILON)) {
			return p_width * 0.5f;
		}
		else if (p_width <= (FEATHER_SIZE * 4.0f + CMP_EPSILON)) {
			// Progressively lerp between the two methods (multiplier and offset).
			return Math::remap(p_width, FEATHER_SIZE * 2.0f, FEATHER_SIZE * 4.0f, p_width * 0.5f,
				p_width - FEATHER_SIZE * 0.5f);
		}
		else {
			// Use a constant offset.
			return p_width - FEATHER_SIZE * 0.5f;
		}
	}

	return p_width;
}

void RendererCanvasCull::canvas_item_add_line(RID p_item, const Point2& p_from, const Point2& p_to,
	const Color& p_color, float p_width, bool p_antialiased)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandPrimitive* line = canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
	ERR_FAIL_NULL(line);

	Vector2 diff = (p_from - p_to);
	Vector2 dir = diff.orthogonal().normalized();

	if (p_antialiased) {
		p_width = canvas_item_get_compensated_antialiasing_width(p_width);
	}

	Vector2 t = dir * p_width * 0.5;

	Vector2 begin_left;
	Vector2 begin_right;
	Vector2 end_left;
	Vector2 end_right;

	if (p_width >= 0.0) {
		begin_left = p_from + t;
		begin_right = p_from - t;
		end_left = p_to + t;
		end_right = p_to - t;

		line->points[0] = begin_left;
		line->points[1] = begin_right;
		line->points[2] = end_right;
		line->points[3] = end_left;
		line->point_count = 4;
	}
	else {
		begin_left = p_from;
		begin_right = p_from;
		end_left = p_to;
		end_right = p_to;

		line->points[0] = p_from;
		line->points[1] = p_to;
		line->point_count = 2;
	}
	for (uint32_t i = 0; i < line->point_count; i++) {
		line->colors[i] = p_color;
	}

	if (p_antialiased) {
		float border_size = FEATHER_SIZE;

		if (0.0f <= p_width && p_width < 1.0f) {
			border_size *= p_width;
		}
		Vector2 dir2 = diff.normalized();

		Vector2 border = dir * border_size;
		Vector2 border2 = dir2 * border_size;

		Color transparent = Color(p_color, 0.0);

		{
			Item::CommandPrimitive* left_border =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(left_border);

			left_border->points[0] = begin_left;
			left_border->points[1] = begin_left + border;
			left_border->points[2] = end_left + border;
			left_border->points[3] = end_left;

			left_border->colors[0] = p_color;
			left_border->colors[1] = transparent;
			left_border->colors[2] = transparent;
			left_border->colors[3] = p_color;

			left_border->point_count = 4;
		}
		{
			Item::CommandPrimitive* right_border =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(right_border);

			right_border->points[0] = begin_right;
			right_border->points[1] = begin_right - border;
			right_border->points[2] = end_right - border;
			right_border->points[3] = end_right;

			right_border->colors[0] = p_color;
			right_border->colors[1] = transparent;
			right_border->colors[2] = transparent;
			right_border->colors[3] = p_color;

			right_border->point_count = 4;
		}
		{
			Item::CommandPrimitive* top_border =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(top_border);

			top_border->points[0] = begin_left;
			top_border->points[1] = begin_left + border2;
			top_border->points[2] = begin_right + border2;
			top_border->points[3] = begin_right;

			top_border->colors[0] = p_color;
			top_border->colors[1] = transparent;
			top_border->colors[2] = transparent;
			top_border->colors[3] = p_color;

			top_border->point_count = 4;
		}
		{
			Item::CommandPrimitive* bottom_border =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(bottom_border);

			bottom_border->points[0] = end_left;
			bottom_border->points[1] = end_left - border2;
			bottom_border->points[2] = end_right - border2;
			bottom_border->points[3] = end_right;

			bottom_border->colors[0] = p_color;
			bottom_border->colors[1] = transparent;
			bottom_border->colors[2] = transparent;
			bottom_border->colors[3] = p_color;

			bottom_border->point_count = 4;
		}
		{
			Item::CommandPrimitive* top_left_corner =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(top_left_corner);

			top_left_corner->points[0] = begin_left;
			top_left_corner->points[1] = begin_left + border2;
			top_left_corner->points[2] = begin_left + border + border2;
			top_left_corner->points[3] = begin_left + border;

			top_left_corner->colors[0] = p_color;
			top_left_corner->colors[1] = transparent;
			top_left_corner->colors[2] = transparent;
			top_left_corner->colors[3] = transparent;

			top_left_corner->point_count = 4;
		}
		{
			Item::CommandPrimitive* top_right_corner =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(top_right_corner);

			top_right_corner->points[0] = begin_right;
			top_right_corner->points[1] = begin_right + border2;
			top_right_corner->points[2] = begin_right - border + border2;
			top_right_corner->points[3] = begin_right - border;

			top_right_corner->colors[0] = p_color;
			top_right_corner->colors[1] = transparent;
			top_right_corner->colors[2] = transparent;
			top_right_corner->colors[3] = transparent;

			top_right_corner->point_count = 4;
		}
		{
			Item::CommandPrimitive* bottom_left_corner =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(bottom_left_corner);

			bottom_left_corner->points[0] = end_left;
			bottom_left_corner->points[1] = end_left - border2;
			bottom_left_corner->points[2] = end_left + border - border2;
			bottom_left_corner->points[3] = end_left + border;

			bottom_left_corner->colors[0] = p_color;
			bottom_left_corner->colors[1] = transparent;
			bottom_left_corner->colors[2] = transparent;
			bottom_left_corner->colors[3] = transparent;

			bottom_left_corner->point_count = 4;
		}
		{
			Item::CommandPrimitive* bottom_right_corner =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(bottom_right_corner);

			bottom_right_corner->points[0] = end_right;
			bottom_right_corner->points[1] = end_right - border2;
			bottom_right_corner->points[2] = end_right - border - border2;
			bottom_right_corner->points[3] = end_right - border;

			bottom_right_corner->colors[0] = p_color;
			bottom_right_corner->colors[1] = transparent;
			bottom_right_corner->colors[2] = transparent;
			bottom_right_corner->colors[3] = transparent;

			bottom_right_corner->point_count = 4;
		}
	}
}

static Vector2 compute_polyline_segment_dir(
	const Vector<Point2>& p_points, int p_index, const Vector2& p_prev_segment_dir)
{
	int point_count = p_points.size();

	bool is_last_point = (p_index == point_count - 1);

	Vector2 segment_dir;

	if (is_last_point) {
		segment_dir = p_prev_segment_dir;
	}
	else {
		segment_dir = (p_points[p_index + 1] - p_points[p_index]).normalized();

		if (segment_dir.is_zero_approx()) {
			segment_dir = p_prev_segment_dir;
		}
	}

	return segment_dir;
}

static Vector2 compute_polyline_edge_offset_clamped(
	const Vector2& p_segment_dir, const Vector2& p_prev_segment_dir)
{
	Vector2 bisector;
	float length = 1.0f;

	bisector =
		(p_prev_segment_dir * p_segment_dir.length() - p_segment_dir * p_prev_segment_dir.length())
			.normalized();

	float angle = std::atan2(bisector.cross(p_prev_segment_dir), bisector.dot(p_prev_segment_dir));
	float sin_angle = std::sin(angle);

	if (!Math::is_zero_approx(sin_angle) && !p_segment_dir.is_equal_approx(p_prev_segment_dir)) {
		length = 1.0f / sin_angle;
		length = CLAMP(length, -3.0f, 3.0f);
	}
	else {
		bisector = p_segment_dir.orthogonal();
	}

	if (bisector.is_zero_approx()) {
		bisector = p_segment_dir.orthogonal();
	}

	return bisector * length;
}

void RendererCanvasCull::canvas_item_add_polyline(RID p_item, const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, float p_width, bool p_antialiased)
{
	ERR_FAIL_COND(p_points.size() < 2);
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Color color = Color(1, 1, 1, 1);

	Vector<int> indices;
	int point_count = p_points.size();

	Item::CommandPolygon* pline = canvas_item->alloc_command(Item::Command::TYPE_POLYGON);
	ERR_FAIL_NULL(pline);

	if (p_antialiased) {
		p_width = canvas_item_get_compensated_antialiasing_width(p_width);
	}

	if (p_width < 0) {
		if (p_antialiased) {
			WARN_PRINT("Antialiasing is not supported for thin polylines drawn using line strips "
					   "(`p_width < 0`).");
		}

		pline->primitive = RSE::PRIMITIVE_LINE_STRIP;

		if (p_colors.size() == 1 || p_colors.size() == point_count) {
			pline->create_polygon(indices, p_points, p_colors);
		}
		else {
			Vector<Color> colors;
			if (p_colors.is_empty()) {
				colors.push_back(color);
			}
			else {
				colors.resize(point_count);
				Color* colors_ptr = colors.ptrw();
				for (int i = 0; i < point_count; i++) {
					if (i < p_colors.size()) {
						color = p_colors[i];
					}
					colors_ptr[i] = color;
				}
			}
			pline->create_polygon(indices, p_points, colors);
		}
		return;
	}

	int polyline_point_count = point_count * 2;

	bool loop = p_points[0].is_equal_approx(p_points[point_count - 1]);
	Vector2 first_segment_dir;
	Vector2 last_segment_dir;

	// Search for first non-zero vector between two segments.
	for (int i = 1; i < point_count; i++) {
		first_segment_dir = (p_points[i] - p_points[i - 1]).normalized();

		if (!first_segment_dir.is_zero_approx()) {
			break;
		}
	}

	// Search for last non-zero vector between two segments.
	for (int i = point_count - 1; i >= 1; i--) {
		last_segment_dir = (p_points[i] - p_points[i - 1]).normalized();

		if (!last_segment_dir.is_zero_approx()) {
			break;
		}
	}

	PackedColorArray colors;
	PackedVector2Array points;

	// Additional 2+2 vertices to antialias begin+end of the middle triangle strip.
	colors.resize(polyline_point_count + ((p_antialiased && !loop) ? 4 : 0));
	points.resize(polyline_point_count + ((p_antialiased && !loop) ? 4 : 0));

	Vector2* points_ptr = points.ptrw();
	Color* colors_ptr = colors.ptrw();

	if (p_antialiased) {
		float border_size = FEATHER_SIZE;
		if (p_width < 1.0f) {
			border_size *= p_width;
		}
		Color color2 = Color(1, 1, 1, 0);

		Item::CommandPolygon* pline_left = canvas_item->alloc_command(Item::Command::TYPE_POLYGON);
		ERR_FAIL_NULL(pline_left);

		Item::CommandPolygon* pline_right = canvas_item->alloc_command(Item::Command::TYPE_POLYGON);
		ERR_FAIL_NULL(pline_right);

		PackedColorArray colors_left;
		PackedVector2Array points_left;

		PackedColorArray colors_right;
		PackedVector2Array points_right;

		// 2+2 additional vertices for begin+end corners.
		// 1 additional vertex to swap the orientation of the triangles within the end corner's
		// quad.
		colors_left.resize(polyline_point_count + (loop ? 0 : 5));
		points_left.resize(polyline_point_count + (loop ? 0 : 5));

		colors_right.resize(polyline_point_count + (loop ? 0 : 5));
		points_right.resize(polyline_point_count + (loop ? 0 : 5));

		Color* colors_left_ptr = colors_left.ptrw();
		Vector2* points_left_ptr = points_left.ptrw();

		Vector2* points_right_ptr = points_right.ptrw();
		Color* colors_right_ptr = colors_right.ptrw();

		Vector2 prev_segment_dir;
		for (int i = 0; i < point_count; i++) {
			bool is_first_point = (i == 0);
			bool is_last_point = (i == point_count - 1);

			Vector2 segment_dir = compute_polyline_segment_dir(p_points, i, prev_segment_dir);
			if (is_first_point && loop) {
				prev_segment_dir = last_segment_dir;
			}
			else if (is_last_point && loop) {
				prev_segment_dir = first_segment_dir;
			}

			Vector2 base_edge_offset;
			if (is_first_point && !loop) {
				base_edge_offset = first_segment_dir.orthogonal();
			}
			else if (is_last_point && !loop) {
				base_edge_offset = last_segment_dir.orthogonal();
			}
			else {
				base_edge_offset =
					compute_polyline_edge_offset_clamped(segment_dir, prev_segment_dir);
			}

			Vector2 edge_offset = base_edge_offset * (p_width * 0.5f);
			Vector2 border = base_edge_offset * border_size;
			Vector2 pos = p_points[i];

			int j = i * 2 + (loop ? 0 : 2);

			points_ptr[j + 0] = pos + edge_offset;
			points_ptr[j + 1] = pos - edge_offset;

			points_left_ptr[j + 0] = pos + edge_offset;
			points_left_ptr[j + 1] = pos + edge_offset + border;

			points_right_ptr[j + 0] = pos - edge_offset;
			points_right_ptr[j + 1] = pos - edge_offset - border;

			if (i < p_colors.size()) {
				color = p_colors[i];
				color2 = Color(color.r, color.g, color.b, 0);
			}

			colors_ptr[j + 0] = color;
			colors_ptr[j + 1] = color;

			colors_left_ptr[j + 0] = color;
			colors_left_ptr[j + 1] = color2;

			colors_right_ptr[j + 0] = color;
			colors_right_ptr[j + 1] = color2;

			if (is_first_point && !loop) {
				Vector2 begin_border = -segment_dir * border_size;

				points_ptr[0] = pos + edge_offset + begin_border;
				points_ptr[1] = pos - edge_offset + begin_border;

				colors_ptr[0] = color2;
				colors_ptr[1] = color2;

				points_left_ptr[0] = pos + edge_offset + begin_border;
				points_left_ptr[1] = pos + edge_offset + begin_border + border;

				colors_left_ptr[0] = color2;
				colors_left_ptr[1] = color2;

				points_right_ptr[0] = pos - edge_offset + begin_border;
				points_right_ptr[1] = pos - edge_offset + begin_border - border;

				colors_right_ptr[0] = color2;
				colors_right_ptr[1] = color2;
			}

			if (is_last_point && !loop) {
				Vector2 end_border = prev_segment_dir * border_size;
				int end_index = polyline_point_count + 2;

				points_ptr[end_index + 0] = pos + edge_offset + end_border;
				points_ptr[end_index + 1] = pos - edge_offset + end_border;

				colors_ptr[end_index + 0] = color2;
				colors_ptr[end_index + 1] = color2;

				// Swap orientation of the triangles within both end corner quads so the visual
				// seams between triangles goes from the edge corner. Done by going back to the edge
				// corner (1 additional vertex / zero-area triangle per left/right corner).
				points_left_ptr[end_index + 0] = pos + edge_offset;
				points_left_ptr[end_index + 1] = pos + edge_offset + end_border + border;
				points_left_ptr[end_index + 2] = pos + edge_offset + end_border;

				colors_left_ptr[end_index + 0] = color;
				colors_left_ptr[end_index + 1] = color2;
				colors_left_ptr[end_index + 2] = color2;

				points_right_ptr[end_index + 0] = pos - edge_offset;
				points_right_ptr[end_index + 1] = pos - edge_offset + end_border - border;
				points_right_ptr[end_index + 2] = pos - edge_offset + end_border;

				colors_right_ptr[end_index + 0] = color;
				colors_right_ptr[end_index + 1] = color2;
				colors_right_ptr[end_index + 2] = color2;
			}

			prev_segment_dir = segment_dir;
		}

		pline_left->primitive = RSE::PRIMITIVE_TRIANGLE_STRIP;
		pline_left->create_polygon(indices, points_left, colors_left);

		pline_right->primitive = RSE::PRIMITIVE_TRIANGLE_STRIP;
		pline_right->create_polygon(indices, points_right, colors_right);
	}
	else {
		// Makes a single triangle strip for drawing the line.

		Vector2 prev_segment_dir;
		for (int i = 0; i < point_count; i++) {
			bool is_first_point = (i == 0);
			bool is_last_point = (i == point_count - 1);

			Vector2 segment_dir = compute_polyline_segment_dir(p_points, i, prev_segment_dir);
			if (is_first_point && loop) {
				prev_segment_dir = last_segment_dir;
			}
			else if (is_last_point && loop) {
				prev_segment_dir = first_segment_dir;
			}

			Vector2 base_edge_offset;
			if (is_first_point && !loop) {
				base_edge_offset = first_segment_dir.orthogonal();
			}
			else if (is_last_point && !loop) {
				base_edge_offset = last_segment_dir.orthogonal();
			}
			else {
				base_edge_offset =
					compute_polyline_edge_offset_clamped(segment_dir, prev_segment_dir);
			}

			Vector2 edge_offset = base_edge_offset * (p_width * 0.5f);
			Vector2 pos = p_points[i];

			points_ptr[i * 2 + 0] = pos + edge_offset;
			points_ptr[i * 2 + 1] = pos - edge_offset;

			if (i < p_colors.size()) {
				color = p_colors[i];
			}

			colors_ptr[i * 2 + 0] = color;
			colors_ptr[i * 2 + 1] = color;

			prev_segment_dir = segment_dir;
		}
	}

	pline->primitive = RSE::PRIMITIVE_TRIANGLE_STRIP;
	pline->create_polygon(indices, points, colors);
}

void RendererCanvasCull::canvas_item_add_multiline(RID p_item, const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, float p_width, bool p_antialiased)
{
	ERR_FAIL_COND(p_points.is_empty() || p_points.size() % 2 != 0);
	ERR_FAIL_COND(p_colors.size() != 1 && p_colors.size() * 2 != p_points.size());

	// We don't need to compensate width for antialiasing here,
	// since the width is already compensated in `canvas_item_add_line()`.

	// TODO: `canvas_item_add_line`(`multiline`, `polyline`) share logic, should factor out.
	if (p_width < 0) {
		if (p_antialiased) {
			WARN_PRINT("Antialiasing is not supported for thin multilines drawn using line strips "
					   "(`p_width < 0`).");
		}
		Item* canvas_item = canvas_item_owner.get_or_null(p_item);
		ERR_FAIL_NULL(canvas_item);

		Vector<Color> colors;
		if (p_colors.size() == 1) {
			colors = p_colors;
		}
		else { //} else if (p_colors.size() << 1 == p_points.size()) {
			colors.resize(p_points.size());
			Color* colors_ptr = colors.ptrw();
			for (int i = 0; i < p_colors.size(); i++) {
				Color color = p_colors[i];
				colors_ptr[i * 2 + 0] = color;
				colors_ptr[i * 2 + 1] = color;
			}
		}

		Item::CommandPolygon* pline = canvas_item->alloc_command(Item::Command::TYPE_POLYGON);
		ERR_FAIL_NULL(pline);
		pline->primitive = RSE::PRIMITIVE_LINES;
		pline->create_polygon(Vector<int>(), p_points, colors);
	}
	else {
		if (p_colors.size() == 1) {
			Color color = p_colors[0];
			for (int i = 0; i < p_points.size() >> 1; i++) {
				Vector2 from = p_points[i * 2 + 0];
				Vector2 to = p_points[i * 2 + 1];

				canvas_item_add_line(p_item, from, to, color, p_width, p_antialiased);
			}
		}
		else { //} else if (p_colors.size() << 1 == p_points.size()) {
			for (int i = 0; i < p_colors.size(); i++) {
				Color color = p_colors[i];
				Vector2 from = p_points[i * 2 + 0];
				Vector2 to = p_points[i * 2 + 1];

				canvas_item_add_line(p_item, from, to, color, p_width, p_antialiased);
			}
		}
	}
}

void RendererCanvasCull::canvas_item_add_rect(
	RID p_item, const Rect2& p_rect, const Color& p_color, bool p_antialiased)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	// Adjust the rectangle size to account for the antialiasing width.
	const Rect2& rect_adjusted = p_antialiased ? p_rect.grow(-FEATHER_SIZE * 0.25f) : p_rect;

	Item::CommandRect* rect = canvas_item->alloc_command(Item::Command::TYPE_RECT);
	ERR_FAIL_NULL(rect);
	rect->modulate = p_color;
	rect->rect = rect_adjusted;

	// Add feathers.
	if (p_antialiased) {
		float border_size = FEATHER_SIZE;

		const real_t size = MIN(rect_adjusted.size.width, rect_adjusted.size.height);
		if (0.0f <= size && size < 1.0f) {
			border_size *= size;
		}

		const Vector2 vec_down = Vector2(0.0f, rect_adjusted.size.height);
		const Vector2 vec_right = Vector2(rect_adjusted.size.width, 0.0f);

		const Vector2 begin_left = rect_adjusted.position;
		const Vector2 begin_right = rect_adjusted.position + vec_down;
		const Vector2 end_left = rect_adjusted.position + vec_right;
		const Vector2 end_right = rect_adjusted.position + rect_adjusted.size;

		const Vector2 dir = Vector2(0.0f, -1.0f);
		const Vector2 dir2 = Vector2(-1.0f, 0.0f);
		const Vector2 border = dir * border_size;
		const Vector2 border2 = dir2 * border_size;

		Color transparent = Color(p_color, 0.0);

		{
			Item::CommandPrimitive* left_border =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(left_border);

			left_border->points[0] = begin_left;
			left_border->points[1] = begin_left + border;
			left_border->points[2] = end_left + border;
			left_border->points[3] = end_left;

			left_border->colors[0] = p_color;
			left_border->colors[1] = transparent;
			left_border->colors[2] = transparent;
			left_border->colors[3] = p_color;

			left_border->point_count = 4;
		}
		{
			Item::CommandPrimitive* right_border =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(right_border);

			right_border->points[0] = begin_right;
			right_border->points[1] = begin_right - border;
			right_border->points[2] = end_right - border;
			right_border->points[3] = end_right;

			right_border->colors[0] = p_color;
			right_border->colors[1] = transparent;
			right_border->colors[2] = transparent;
			right_border->colors[3] = p_color;

			right_border->point_count = 4;
		}
		{
			Item::CommandPrimitive* top_border =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(top_border);

			top_border->points[0] = begin_left;
			top_border->points[1] = begin_left + border2;
			top_border->points[2] = begin_right + border2;
			top_border->points[3] = begin_right;

			top_border->colors[0] = p_color;
			top_border->colors[1] = transparent;
			top_border->colors[2] = transparent;
			top_border->colors[3] = p_color;

			top_border->point_count = 4;
		}
		{
			Item::CommandPrimitive* bottom_border =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(bottom_border);

			bottom_border->points[0] = end_left;
			bottom_border->points[1] = end_left - border2;
			bottom_border->points[2] = end_right - border2;
			bottom_border->points[3] = end_right;

			bottom_border->colors[0] = p_color;
			bottom_border->colors[1] = transparent;
			bottom_border->colors[2] = transparent;
			bottom_border->colors[3] = p_color;

			bottom_border->point_count = 4;
		}
		{
			Item::CommandPrimitive* top_left_corner =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(top_left_corner);

			top_left_corner->points[0] = begin_left;
			top_left_corner->points[1] = begin_left + border2;
			top_left_corner->points[2] = begin_left + border + border2;
			top_left_corner->points[3] = begin_left + border;

			top_left_corner->colors[0] = p_color;
			top_left_corner->colors[1] = transparent;
			top_left_corner->colors[2] = transparent;
			top_left_corner->colors[3] = transparent;

			top_left_corner->point_count = 4;
		}
		{
			Item::CommandPrimitive* top_right_corner =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(top_right_corner);

			top_right_corner->points[0] = begin_right;
			top_right_corner->points[1] = begin_right + border2;
			top_right_corner->points[2] = begin_right - border + border2;
			top_right_corner->points[3] = begin_right - border;

			top_right_corner->colors[0] = p_color;
			top_right_corner->colors[1] = transparent;
			top_right_corner->colors[2] = transparent;
			top_right_corner->colors[3] = transparent;

			top_right_corner->point_count = 4;
		}
		{
			Item::CommandPrimitive* bottom_left_corner =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(bottom_left_corner);

			bottom_left_corner->points[0] = end_left;
			bottom_left_corner->points[1] = end_left - border2;
			bottom_left_corner->points[2] = end_left + border - border2;
			bottom_left_corner->points[3] = end_left + border;

			bottom_left_corner->colors[0] = p_color;
			bottom_left_corner->colors[1] = transparent;
			bottom_left_corner->colors[2] = transparent;
			bottom_left_corner->colors[3] = transparent;

			bottom_left_corner->point_count = 4;
		}
		{
			Item::CommandPrimitive* bottom_right_corner =
				canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
			ERR_FAIL_NULL(bottom_right_corner);

			bottom_right_corner->points[0] = end_right;
			bottom_right_corner->points[1] = end_right - border2;
			bottom_right_corner->points[2] = end_right - border - border2;
			bottom_right_corner->points[3] = end_right - border;

			bottom_right_corner->colors[0] = p_color;
			bottom_right_corner->colors[1] = transparent;
			bottom_right_corner->colors[2] = transparent;
			bottom_right_corner->colors[3] = transparent;

			bottom_right_corner->point_count = 4;
		}
	}
}

void RendererCanvasCull::canvas_item_add_ellipse(RID p_item, const Point2& p_pos, float p_major,
	float p_minor, const Color& p_color, bool p_antialiased)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	static const int ellipse_segments = 64;

	float major = p_major;
	float minor = p_minor;
	if (p_antialiased) {
		// Adjust the diameter to account for the antialiasing width.
		major = MAX(0.0f, major - FEATHER_SIZE * 0.25f);
		minor = MAX(0.0f, minor - FEATHER_SIZE * 0.25f);
	}

	{
		Item::CommandPolygon* ellipse = canvas_item->alloc_command(Item::Command::TYPE_POLYGON);
		ERR_FAIL_NULL(ellipse);

		ellipse->primitive = RSE::PRIMITIVE_TRIANGLES;

		Vector<int> indices;
		Vector<Vector2> points;

		points.resize(ellipse_segments + 2);
		Vector2* points_ptr = points.ptrw();

		// Store ellipse center in the last point.
		points_ptr[ellipse_segments + 1] = p_pos;

		const real_t ellipse_point_step = Math::TAU / ellipse_segments;

		for (int i = 0; i < ellipse_segments + 1; i++) {
			float angle = i * ellipse_point_step;
			points_ptr[i].x = Math::cos(angle) * major;
			points_ptr[i].y = Math::sin(angle) * minor;
			points_ptr[i] += p_pos;
		}

		indices.resize(ellipse_segments * 3);
		int* indices_ptr = indices.ptrw();

		for (int i = 0; i < ellipse_segments; i++) {
			indices_ptr[i * 3 + 0] = ellipse_segments + 1;
			indices_ptr[i * 3 + 1] = i;
			indices_ptr[i * 3 + 2] = i + 1;
		}

		Vector<Color> color;
		color.push_back(p_color);
		ellipse->create_polygon(indices, points, color);
	}

	if (p_antialiased) {
		float border_size = FEATHER_SIZE;

		const float max_axis = fmax(major, minor) * 2.0f;
		if (0.0f <= max_axis && max_axis < 1.0f) {
			border_size *= max_axis * 0.5f;
		}

		Item::CommandPolygon* feather = canvas_item->alloc_command(Item::Command::TYPE_POLYGON);
		ERR_FAIL_NULL(feather);
		feather->primitive = RSE::PRIMITIVE_TRIANGLE_STRIP;

		Color transparent = Color(p_color, 0.0);

		Vector<int> indices;
		Vector<Color> colors;
		Vector<Vector2> points;

		points.resize(2 * ellipse_segments + 2);
		colors.resize(2 * ellipse_segments + 2);

		const real_t ellipse_point_step = Math::TAU / ellipse_segments;

		Vector2* points_ptr = points.ptrw();
		Color* colors_ptr = colors.ptrw();

		for (int i = 0; i < ellipse_segments + 1; i++) {
			const float angle = i * ellipse_point_step;
			const float c = Math::cos(angle);
			const float s = Math::sin(angle);

			points_ptr[i * 2].x = c * major;
			points_ptr[i * 2].y = s * minor;
			points_ptr[i * 2] += p_pos;

			points_ptr[i * 2 + 1].x = c * (major + border_size);
			points_ptr[i * 2 + 1].y = s * (minor + border_size);
			points_ptr[i * 2 + 1] += p_pos;

			colors_ptr[i * 2] = p_color;
			colors_ptr[i * 2 + 1] = transparent;
		}

		feather->create_polygon(indices, points, colors);
	}
}

void RendererCanvasCull::canvas_item_add_circle(
	RID p_item, const Point2& p_pos, float p_radius, const Color& p_color, bool p_antialiased)
{
	canvas_item_add_ellipse(p_item, p_pos, p_radius, p_radius, p_color, p_antialiased);
}

void RendererCanvasCull::canvas_item_add_texture_rect(RID p_item, const Rect2& p_rect,
	RID p_texture, bool p_tile, const Color& p_modulate, bool p_transpose)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandRect* rect = canvas_item->alloc_command(Item::Command::TYPE_RECT);
	ERR_FAIL_NULL(rect);
	rect->modulate = p_modulate;
	rect->rect = p_rect;
	rect->flags = 0;
	if (p_tile) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_TILE;
		rect->flags |= RendererCanvasRender::CANVAS_RECT_REGION;
		rect->source = Rect2(0, 0, Math::abs(p_rect.size.width), Math::abs(p_rect.size.height));
	}

	if (p_rect.size.x < 0) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_FLIP_H;
		rect->rect.size.x = -rect->rect.size.x;
	}
	if (p_rect.size.y < 0) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_FLIP_V;
		rect->rect.size.y = -rect->rect.size.y;
	}
	if (p_transpose) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_TRANSPOSE;
		SWAP(rect->rect.size.x, rect->rect.size.y);
	}

	rect->texture = p_texture;
}

void RendererCanvasCull::canvas_item_add_msdf_texture_rect_region(RID p_item, const Rect2& p_rect,
	RID p_texture, const Rect2& p_src_rect, const Color& p_modulate, int p_outline_size,
	float p_px_range, float p_scale)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandRect* rect = canvas_item->alloc_command(Item::Command::TYPE_RECT);
	ERR_FAIL_NULL(rect);
	rect->modulate = p_modulate;
	rect->rect = p_rect;

	rect->texture = p_texture;

	rect->source = p_src_rect;
	rect->flags = RendererCanvasRender::CANVAS_RECT_REGION | RendererCanvasRender::CANVAS_RECT_MSDF;

	if (p_rect.size.x < 0) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_FLIP_H;
		rect->rect.size.x = -rect->rect.size.x;
	}
	if (p_src_rect.size.x < 0) {
		rect->flags ^= RendererCanvasRender::CANVAS_RECT_FLIP_H;
		rect->source.size.x = -rect->source.size.x;
	}
	if (p_rect.size.y < 0) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_FLIP_V;
		rect->rect.size.y = -rect->rect.size.y;
	}
	if (p_src_rect.size.y < 0) {
		rect->flags ^= RendererCanvasRender::CANVAS_RECT_FLIP_V;
		rect->source.size.y = -rect->source.size.y;
	}
	rect->outline = (float)p_outline_size / p_scale / 4.0;
	rect->px_range = p_px_range;
}

void RendererCanvasCull::canvas_item_add_lcd_texture_rect_region(RID p_item, const Rect2& p_rect,
	RID p_texture, const Rect2& p_src_rect, const Color& p_modulate)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandRect* rect = canvas_item->alloc_command(Item::Command::TYPE_RECT);
	ERR_FAIL_NULL(rect);
	rect->modulate = p_modulate;
	rect->rect = p_rect;

	rect->texture = p_texture;

	rect->source = p_src_rect;
	rect->flags = RendererCanvasRender::CANVAS_RECT_REGION | RendererCanvasRender::CANVAS_RECT_LCD;

	if (p_rect.size.x < 0) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_FLIP_H;
		rect->rect.size.x = -rect->rect.size.x;
	}
	if (p_src_rect.size.x < 0) {
		rect->flags ^= RendererCanvasRender::CANVAS_RECT_FLIP_H;
		rect->source.size.x = -rect->source.size.x;
	}
	if (p_rect.size.y < 0) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_FLIP_V;
		rect->rect.size.y = -rect->rect.size.y;
	}
	if (p_src_rect.size.y < 0) {
		rect->flags ^= RendererCanvasRender::CANVAS_RECT_FLIP_V;
		rect->source.size.y = -rect->source.size.y;
	}
}

void RendererCanvasCull::canvas_item_add_texture_rect_region(RID p_item, const Rect2& p_rect,
	RID p_texture, const Rect2& p_src_rect, const Color& p_modulate, bool p_transpose,
	bool p_clip_uv)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandRect* rect = canvas_item->alloc_command(Item::Command::TYPE_RECT);
	ERR_FAIL_NULL(rect);
	rect->modulate = p_modulate;
	rect->rect = p_rect;

	rect->texture = p_texture;

	rect->source = p_src_rect;
	rect->flags = RendererCanvasRender::CANVAS_RECT_REGION;

	if (p_rect.size.x < 0) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_FLIP_H;
		rect->rect.size.x = -rect->rect.size.x;
	}
	if (p_src_rect.size.x < 0) {
		rect->flags ^= RendererCanvasRender::CANVAS_RECT_FLIP_H;
		rect->source.size.x = -rect->source.size.x;
	}
	if (p_rect.size.y < 0) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_FLIP_V;
		rect->rect.size.y = -rect->rect.size.y;
	}
	if (p_src_rect.size.y < 0) {
		rect->flags ^= RendererCanvasRender::CANVAS_RECT_FLIP_V;
		rect->source.size.y = -rect->source.size.y;
	}

	if (p_transpose) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_TRANSPOSE;
		SWAP(rect->rect.size.x, rect->rect.size.y);
	}

	if (p_clip_uv) {
		rect->flags |= RendererCanvasRender::CANVAS_RECT_CLIP_UV;
	}
}

void RendererCanvasCull::canvas_item_add_nine_patch(RID p_item, const Rect2& p_rect,
	const Rect2& p_source, RID p_texture, const Vector2& p_topleft, const Vector2& p_bottomright,
	RSE::NinePatchAxisMode p_x_axis_mode, RSE::NinePatchAxisMode p_y_axis_mode, bool p_draw_center,
	const Color& p_modulate)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandNinePatch* style = canvas_item->alloc_command(Item::Command::TYPE_NINEPATCH);
	ERR_FAIL_NULL(style);

	style->texture = p_texture;

	style->rect = p_rect;
	style->source = p_source;
	style->draw_center = p_draw_center;
	style->color = p_modulate;
	style->margin[SIDE_LEFT] = p_topleft.x;
	style->margin[SIDE_TOP] = p_topleft.y;
	style->margin[SIDE_RIGHT] = p_bottomright.x;
	style->margin[SIDE_BOTTOM] = p_bottomright.y;
	style->axis_x = p_x_axis_mode;
	style->axis_y = p_y_axis_mode;
}

void RendererCanvasCull::canvas_item_add_primitive(RID p_item, const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, const Vector<Point2>& p_uvs, RID p_texture)
{
	uint32_t pc = p_points.size();
	ERR_FAIL_COND(pc == 0 || pc > 4);

	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandPrimitive* prim = canvas_item->alloc_command(Item::Command::TYPE_PRIMITIVE);
	ERR_FAIL_NULL(prim);

	for (int i = 0; i < p_points.size(); i++) {
		prim->points[i] = p_points[i];
		if (i < p_uvs.size()) {
			prim->uvs[i] = p_uvs[i];
		}
		if (i < p_colors.size()) {
			prim->colors[i] = p_colors[i];
		}
		else if (p_colors.size()) {
			prim->colors[i] = p_colors[0];
		}
		else {
			prim->colors[i] = Color(1, 1, 1, 1);
		}
	}

	prim->point_count = p_points.size();

	prim->texture = p_texture;
}

void RendererCanvasCull::canvas_item_add_polygon(RID p_item, const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, const Vector<Point2>& p_uvs, RID p_texture)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);
#ifdef DEBUG_ENABLED
	int pointcount = p_points.size();
	ERR_FAIL_COND(pointcount < 3);
	int color_size = p_colors.size();
	int uv_size = p_uvs.size();
	ERR_FAIL_COND(color_size != 0 && color_size != 1 && color_size != pointcount);
	ERR_FAIL_COND(uv_size != 0 && (uv_size != pointcount));
#endif
	Vector<int> indices = Geometry2D::triangulate_polygon(p_points);
	ERR_FAIL_COND_MSG(indices.is_empty(), "Invalid polygon data, triangulation failed.");

	Item::CommandPolygon* polygon = canvas_item->alloc_command(Item::Command::TYPE_POLYGON);
	ERR_FAIL_NULL(polygon);
	polygon->primitive = RSE::PRIMITIVE_TRIANGLES;
	polygon->texture = p_texture;
	polygon->create_polygon(indices, p_points, p_colors, p_uvs);
}

void RendererCanvasCull::canvas_item_add_triangle_array(RID p_item, const Vector<int>& p_indices,
	const Vector<Point2>& p_points, const Vector<Color>& p_colors, const Vector<Point2>& p_uvs,
	const Vector<int>& p_bones, const Vector<float>& p_weights, RID p_texture, int p_count)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	int vertex_count = p_points.size();
	ERR_FAIL_COND(vertex_count == 0);
	ERR_FAIL_COND(!p_colors.is_empty() && p_colors.size() != vertex_count && p_colors.size() != 1);
	ERR_FAIL_COND(!p_uvs.is_empty() && p_uvs.size() != vertex_count);
	ERR_FAIL_COND(!p_bones.is_empty() && p_bones.size() != vertex_count * 4);
	ERR_FAIL_COND(!p_weights.is_empty() && p_weights.size() != vertex_count * 4);

	Item::CommandPolygon* polygon = canvas_item->alloc_command(Item::Command::TYPE_POLYGON);
	ERR_FAIL_NULL(polygon);

	polygon->texture = p_texture;

	polygon->create_polygon(p_indices, p_points, p_colors, p_uvs, p_bones, p_weights, p_count);

	polygon->primitive = RSE::PRIMITIVE_TRIANGLES;
}

void RendererCanvasCull::canvas_item_add_set_transform(RID p_item, const Transform2D& p_transform)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandTransform* tr = canvas_item->alloc_command(Item::Command::TYPE_TRANSFORM);
	ERR_FAIL_NULL(tr);
	tr->xform = p_transform;
}

void RendererCanvasCull::canvas_item_add_mesh(RID p_item, const RID& p_mesh,
	const Transform2D& p_transform, const Color& p_modulate, RID p_texture)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);
	ERR_FAIL_COND(!p_mesh.is_valid());

	Item::CommandMesh* m = canvas_item->alloc_command(Item::Command::TYPE_MESH);
	ERR_FAIL_NULL(m);
	m->mesh = p_mesh;
	if (canvas_item->skeleton.is_valid()) {
		m->mesh_instance = RendererMeshStorage::mesh_instance_create(p_mesh);
		RendererMeshStorage::mesh_instance_set_skeleton(m->mesh_instance, canvas_item->skeleton);
	}

	m->texture = p_texture;

	m->transform = p_transform;
	m->modulate = p_modulate;
}

void RendererCanvasCull::canvas_item_add_particles(RID p_item, RID p_particles, RID p_texture)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandParticles* part = canvas_item->alloc_command(Item::Command::TYPE_PARTICLES);
	ERR_FAIL_NULL(part);
	part->particles = p_particles;

	part->texture = p_texture;

	// take the chance and request processing for them, at least once until they become visible
	// again
	RendererParticlesStorage::particles_request_process(p_particles);
}

void RendererCanvasCull::canvas_item_add_multimesh(RID p_item, RID p_mesh, RID p_texture)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandMultiMesh* mm = canvas_item->alloc_command(Item::Command::TYPE_MULTIMESH);
	ERR_FAIL_NULL(mm);
	mm->multimesh = p_mesh;

	mm->texture = p_texture;
}

void RendererCanvasCull::canvas_item_add_clip_ignore(RID p_item, bool p_ignore)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandClipIgnore* ci = canvas_item->alloc_command(Item::Command::TYPE_CLIP_IGNORE);
	ERR_FAIL_NULL(ci);
	ci->ignore = p_ignore;
}

void RendererCanvasCull::canvas_item_add_animation_slice(RID p_item, double p_animation_length,
	double p_slice_begin, double p_slice_end, double p_offset)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	Item::CommandAnimationSlice* as = canvas_item->alloc_command(Item::Command::TYPE_ANIMATION_SLICE);
	ERR_FAIL_NULL(as);
	as->animation_length = p_animation_length;
	as->slice_begin = p_slice_begin;
	as->slice_end = p_slice_end;
	as->offset = p_offset;
}

void RendererCanvasCull::canvas_item_set_sort_children_by_y(RID p_item, bool p_enable)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->sort_y = p_enable;

	_mark_ysort_dirty(canvas_item);
}

void RendererCanvasCull::canvas_item_set_z_index(RID p_item, int p_z)
{
	ERR_FAIL_COND(p_z < RSE::CANVAS_ITEM_Z_MIN || p_z > RSE::CANVAS_ITEM_Z_MAX);

	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->z_index = p_z;
}

void RendererCanvasCull::canvas_item_set_z_as_relative_to_parent(RID p_item, bool p_enable)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->z_relative = p_enable;
}

void RendererCanvasCull::canvas_item_attach_skeleton(RID p_item, RID p_skeleton)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);
	if (canvas_item->skeleton == p_skeleton) {
		return;
	}
	canvas_item->skeleton = p_skeleton;

	Item::Command* c = canvas_item->commands;

	while (c) {
		if (c->type == Item::Command::TYPE_MESH) {
			Item::CommandMesh* cm = reinterpret_cast<Item::CommandMesh*>(c);
			if (canvas_item->skeleton.is_valid()) {
				if (cm->mesh_instance.is_null()) {
					cm->mesh_instance = RendererMeshStorage::mesh_instance_create(cm->mesh);
				}
				RendererMeshStorage::mesh_instance_set_skeleton(
					cm->mesh_instance, canvas_item->skeleton);
			}
			else {
				if (cm->mesh_instance.is_valid()) {
					RendererMeshStorage::mesh_instance_free(cm->mesh_instance);
					cm->mesh_instance = RID();
				}
			}
		}
		c = c->next;
	}
}

void RendererCanvasCull::canvas_item_set_copy_to_backbuffer(
	RID p_item, bool p_enable, const Rect2& p_rect)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);
	canvas_item->has_copy_back_buffer = p_enable;
	if (p_enable) {
		canvas_item->copy_back_buffer_rect = p_rect;
		canvas_item->copy_back_buffer_full = p_rect == Rect2();
	}
}

void RendererCanvasCull::canvas_item_clear(RID p_item)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->clear();

#ifdef DEBUG_ENABLED
	if (debug_redraw) {
		canvas_item->debug_redraw_time = debug_redraw_time;
	}
#endif
}

void RendererCanvasCull::canvas_item_set_draw_index(RID p_item, int p_index)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->index = p_index;

	if (canvas_item_owner.owns(canvas_item->parent)) {
		Item* canvas_item_parent = canvas_item_owner.get_or_null(canvas_item->parent);
		canvas_item_parent->children_order_dirty = true;
		return;
	}

	Canvas* canvas = canvas_owner.get_or_null(canvas_item->parent);
	if (canvas) {
		canvas->children_order_dirty = true;
		return;
	}
}

void RendererCanvasCull::canvas_item_set_material(RID p_item, RID p_material)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->material = p_material;
	_item_queue_update(canvas_item, true);
}

void RendererCanvasCull::canvas_item_set_use_parent_material(RID p_item, bool p_enable)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	canvas_item->use_parent_material = p_enable;
	_item_queue_update(canvas_item, true);
}

void RendererCanvasCull::canvas_item_set_debug_redraw(bool p_enabled)
{
	debug_redraw = p_enabled;
	Renderer::canvas_render->set_debug_redraw(p_enabled, debug_redraw_time, debug_redraw_color);
}

bool RendererCanvasCull::canvas_item_get_debug_redraw() const { return debug_redraw; }

void RendererCanvasCull::canvas_item_set_interpolated(RID p_item, bool p_interpolated)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);
	canvas_item->interpolated = p_interpolated;
}

void RendererCanvasCull::canvas_item_reset_physics_interpolation(RID p_item)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);
	canvas_item->xform_prev = canvas_item->xform_curr;
}

// Useful especially for origin shifting.
void RendererCanvasCull::canvas_item_transform_physics_interpolation(
	RID p_item, const Transform2D& p_transform)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);
	canvas_item->xform_prev = p_transform * canvas_item->xform_prev;
	canvas_item->xform_curr = p_transform * canvas_item->xform_curr;
}

void RendererCanvasCull::canvas_item_set_canvas_group_mode(RID p_item, RSE::CanvasGroupMode p_mode,
	float p_clear_margin, bool p_fit_empty, float p_fit_margin, bool p_blur_mipmaps)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(canvas_item);

	if (p_mode == RSE::CANVAS_GROUP_MODE_DISABLED) {
		if (canvas_item->canvas_group != nullptr) {
			memdelete(canvas_item->canvas_group);
			canvas_item->canvas_group = nullptr;
		}
	}
	else {
		if (canvas_item->canvas_group == nullptr) {
			canvas_item->canvas_group = memnew(RCR::Item::CanvasGroup);
		}
		canvas_item->canvas_group->first.first = p_mode;
		canvas_item->canvas_group->first.second = p_fit_empty;
		canvas_item->canvas_group->second.first = p_fit_margin;
		canvas_item->canvas_group->second.second.first = p_blur_mipmaps;
		canvas_item->canvas_group->second.second.second = p_clear_margin;
	}
}

RID RendererCanvasCull::canvas_light_allocate() { return canvas_light_owner.allocate_rid(); }

void RendererCanvasCull::canvas_light_initialize(RID p_rid)
{
	canvas_light_owner.initialize_rid(p_rid);
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_rid);
	clight->light_internal = Renderer::canvas_render->light_create();
}

void RendererCanvasCull::update()
{
	while (SelfList<Item>* E = _item_update_list.first()) {
		_item_update_list.remove(E);
	}
}

void RendererCanvasCull::canvas_light_set_mode(RID p_light, RSE::CanvasLightMode p_mode)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	if (clight->mode == p_mode) {
		return;
	}

	RID canvas = clight->canvas;

	if (canvas.is_valid()) {
		canvas_light_attach_to_canvas(p_light, RID());
	}

	clight->mode = p_mode;

	if (canvas.is_valid()) {
		canvas_light_attach_to_canvas(p_light, canvas);
	}
}

void RendererCanvasCull::canvas_light_attach_to_canvas(RID p_light, RID p_canvas)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	if (clight->canvas.is_valid()) {
		Canvas* canvas = canvas_owner.get_or_null(clight->canvas);
		if (clight->mode == RSE::CANVAS_LIGHT_MODE_POINT) {
			canvas->lights.erase(clight);
		}
		else {
			canvas->directional_lights.erase(clight);
		}
	}

	if (!canvas_owner.owns(p_canvas)) {
		p_canvas = RID();
	}

	clight->canvas = p_canvas;

	if (clight->canvas.is_valid()) {
		Canvas* canvas = canvas_owner.get_or_null(clight->canvas);
		if (clight->mode == RSE::CANVAS_LIGHT_MODE_POINT) {
			canvas->lights.insert(clight);
		}
		else {
			canvas->directional_lights.insert(clight);
		}
	}
}

void RendererCanvasCull::canvas_light_set_enabled(RID p_light, bool p_enabled)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->enabled = p_enabled;
}

void RendererCanvasCull::canvas_light_set_texture_scale(RID p_light, float p_scale)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->scale = p_scale;
}

void RendererCanvasCull::canvas_light_set_transform(RID p_light, const Transform2D& p_transform)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	if (interpolation_enabled && clight->interpolated) {
		if (!clight->on_interpolate_transform_list) {
			canvas_light_transform_update_list_curr->push_back(p_light);
			clight->on_interpolate_transform_list = true;
		}
		else {
			DEV_ASSERT(canvas_light_transform_update_list_curr->size() > 0);
		}
	}

	clight->xform_curr = p_transform;
}

void RendererCanvasCull::canvas_light_set_texture(RID p_light, RID p_texture)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	if (clight->texture == p_texture) {
		return;
	}
	clight->texture = p_texture;
	clight->version++;
	Renderer::canvas_render->light_set_texture(clight->light_internal, p_texture);
}

void RendererCanvasCull::canvas_light_set_texture_offset(RID p_light, const Vector2& p_offset)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->texture_offset = p_offset;
}

void RendererCanvasCull::canvas_light_set_color(RID p_light, const Color& p_color)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->color = p_color;
}

void RendererCanvasCull::canvas_light_set_height(RID p_light, float p_height)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->height = p_height;
}

void RendererCanvasCull::canvas_light_set_energy(RID p_light, float p_energy)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->energy = p_energy;
}

void RendererCanvasCull::canvas_light_set_z_range(RID p_light, int p_min_z, int p_max_z)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->z_min = p_min_z;
	clight->z_max = p_max_z;
}

void RendererCanvasCull::canvas_light_set_layer_range(RID p_light, int p_min_layer, int p_max_layer)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->layer_max = p_max_layer;
	clight->layer_min = p_min_layer;
}

void RendererCanvasCull::canvas_light_set_item_cull_mask(RID p_light, int p_mask)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->item_mask = p_mask;
}

void RendererCanvasCull::canvas_light_set_item_shadow_cull_mask(RID p_light, int p_mask)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->item_shadow_mask = p_mask;
}

void RendererCanvasCull::canvas_light_set_directional_distance(RID p_light, float p_distance)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->directional_distance = p_distance;
}

void RendererCanvasCull::canvas_light_set_blend_mode(RID p_light, RSE::CanvasLightBlendMode p_mode)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->blend_mode = p_mode;
}

void RendererCanvasCull::canvas_light_set_shadow_enabled(RID p_light, bool p_enabled)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	if (clight->use_shadow == p_enabled) {
		return;
	}
	clight->use_shadow = p_enabled;
	clight->version++;
	Renderer::canvas_render->light_set_use_shadow(clight->light_internal, clight->use_shadow);
}

void RendererCanvasCull::canvas_light_set_shadow_filter(
	RID p_light, RSE::CanvasLightShadowFilter p_filter)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->shadow_filter = p_filter;
}

void RendererCanvasCull::canvas_light_set_shadow_color(RID p_light, const Color& p_color)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);

	clight->shadow_color = p_color;
}

void RendererCanvasCull::canvas_light_set_shadow_smooth(RID p_light, float p_smooth)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);
	clight->shadow_smooth = p_smooth;
}

void RendererCanvasCull::canvas_light_set_interpolated(RID p_light, bool p_interpolated)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);
	clight->interpolated = p_interpolated;
}

void RendererCanvasCull::canvas_light_reset_physics_interpolation(RID p_light)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);
	clight->xform_prev = clight->xform_curr;
}

void RendererCanvasCull::canvas_light_transform_physics_interpolation(
	RID p_light, const Transform2D& p_transform)
{
	RendererCanvasRender::Light* clight = canvas_light_owner.get_or_null(p_light);
	ERR_FAIL_NULL(clight);
	clight->xform_prev = p_transform * clight->xform_prev;
	clight->xform_curr = p_transform * clight->xform_curr;
}

RID RendererCanvasCull::canvas_light_occluder_allocate()
{
	return canvas_light_occluder_owner.allocate_rid();
}

void RendererCanvasCull::canvas_light_occluder_initialize(RID p_rid)
{
	return canvas_light_occluder_owner.initialize_rid(p_rid);
}

void RendererCanvasCull::canvas_light_occluder_attach_to_canvas(RID p_occluder, RID p_canvas)
{
	RendererCanvasRender::LightOccluderInstance* occluder =
		canvas_light_occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);

	if (occluder->canvas.is_valid()) {
		Canvas* canvas = canvas_owner.get_or_null(occluder->canvas);
		canvas->occluders.erase(occluder);
	}

	if (!canvas_owner.owns(p_canvas)) {
		p_canvas = RID();
	}

	occluder->canvas = p_canvas;

	if (occluder->canvas.is_valid()) {
		Canvas* canvas = canvas_owner.get_or_null(occluder->canvas);
		canvas->occluders.insert(occluder);
	}
}

void RendererCanvasCull::canvas_light_occluder_set_enabled(RID p_occluder, bool p_enabled)
{
	RendererCanvasRender::LightOccluderInstance* occluder =
		canvas_light_occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);

	occluder->enabled = p_enabled;
}

void RendererCanvasCull::canvas_light_occluder_set_polygon(RID p_occluder, RID p_polygon)
{
	RendererCanvasRender::LightOccluderInstance* occluder =
		canvas_light_occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);

	if (occluder->polygon.is_valid()) {
		LightOccluderPolygon* occluder_poly =
			canvas_light_occluder_polygon_owner.get_or_null(occluder->polygon);
		if (occluder_poly) {
			tuple_get<4>(*occluder_poly).erase(occluder);
		}
	}

	occluder->polygon = p_polygon;
	occluder->occluder = RID();

	if (occluder->polygon.is_valid()) {
		LightOccluderPolygon* occluder_poly =
			canvas_light_occluder_polygon_owner.get_or_null(p_polygon);
		if (!occluder_poly) {
			occluder->polygon = RID();
			ERR_FAIL_NULL(occluder_poly);
		}
		else {
			tuple_get<4>(*occluder_poly).insert(occluder);
			occluder->occluder = tuple_get<3>(*occluder_poly);
			occluder->aabb_cache = tuple_get<1>(*occluder_poly);
			occluder->cull_cache = tuple_get<2>(*occluder_poly);
		}
	}
}

void RendererCanvasCull::canvas_light_occluder_set_as_sdf_collision(RID p_occluder, bool p_enable)
{
	RendererCanvasRender::LightOccluderInstance* occluder =
		canvas_light_occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);

	occluder->sdf_collision = p_enable;
}

void RendererCanvasCull::canvas_light_occluder_set_transform(
	RID p_occluder, const Transform2D& p_xform)
{
	RendererCanvasRender::LightOccluderInstance* occluder =
		canvas_light_occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);

	if (interpolation_enabled && occluder->interpolated) {
		if (!occluder->on_interpolate_transform_list) {
			canvas_light_occluder_transform_update_list_curr->push_back(
				p_occluder);
			occluder->on_interpolate_transform_list = true;
		}
		else {
			DEV_ASSERT(
				canvas_light_occluder_transform_update_list_curr->size() > 0);
		}
	}

	occluder->xform_curr = p_xform;
}

void RendererCanvasCull::canvas_light_occluder_set_light_mask(RID p_occluder, int p_mask)
{
	RendererCanvasRender::LightOccluderInstance* occluder =
		canvas_light_occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);

	occluder->light_mask = p_mask;
}

void RendererCanvasCull::canvas_light_occluder_set_interpolated(RID p_occluder, bool p_interpolated)
{
	RendererCanvasRender::LightOccluderInstance* occluder =
		canvas_light_occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);
	occluder->interpolated = p_interpolated;
}

void RendererCanvasCull::canvas_light_occluder_reset_physics_interpolation(RID p_occluder)
{
	RendererCanvasRender::LightOccluderInstance* occluder =
		canvas_light_occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);
	occluder->xform_prev = occluder->xform_curr;
}

void RendererCanvasCull::canvas_light_occluder_transform_physics_interpolation(
	RID p_occluder, const Transform2D& p_transform)
{
	RendererCanvasRender::LightOccluderInstance* occluder =
		canvas_light_occluder_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(occluder);
	occluder->xform_prev = p_transform * occluder->xform_prev;
	occluder->xform_curr = p_transform * occluder->xform_curr;
}

RID RendererCanvasCull::canvas_occluder_polygon_allocate()
{
	return canvas_light_occluder_polygon_owner.allocate_rid();
}

void RendererCanvasCull::canvas_occluder_polygon_initialize(RID p_rid)
{
	canvas_light_occluder_polygon_owner.initialize_rid(p_rid);
	LightOccluderPolygon* occluder_poly = canvas_light_occluder_polygon_owner.get_or_null(p_rid);
	tuple_get<3>(*occluder_poly) = Renderer::canvas_render->occluder_polygon_create();
}

void RendererCanvasCull::canvas_occluder_polygon_set_shape(
	RID p_occluder_polygon, const Vector<Vector2>& p_shape, bool p_closed)
{
	LightOccluderPolygon* occluder_poly =
		canvas_light_occluder_polygon_owner.get_or_null(p_occluder_polygon);
	ERR_FAIL_NULL(occluder_poly);

	uint32_t pc = p_shape.size();
	ERR_FAIL_COND(pc < 2);

	tuple_get<1>(*occluder_poly) = Rect2();
	const Vector2* r = p_shape.ptr();
	for (uint32_t i = 0; i < pc; i++) {
		if (i == 0) {
			tuple_get<1>(*occluder_poly).position = r[i];
		}
		else {
			tuple_get<1>(*occluder_poly).expand_to(r[i]);
		}
	}

	Renderer::canvas_render->occluder_polygon_set_shape(tuple_get<3>(*occluder_poly), p_shape, p_closed);

	for (RendererCanvasRender::LightOccluderInstance* E : tuple_get<4>(*occluder_poly)) {
		E->aabb_cache = tuple_get<1>(*occluder_poly);
	}
}

void RendererCanvasCull::canvas_occluder_polygon_set_cull_mode(
	RID p_occluder_polygon, RSE::CanvasOccluderPolygonCullMode p_mode)
{
	LightOccluderPolygon* occluder_poly =
		canvas_light_occluder_polygon_owner.get_or_null(p_occluder_polygon);
	ERR_FAIL_NULL(occluder_poly);
	tuple_get<2>(*occluder_poly) = p_mode;
	Renderer::canvas_render->occluder_polygon_set_cull_mode(tuple_get<3>(*occluder_poly), p_mode);
	for (RendererCanvasRender::LightOccluderInstance* E : tuple_get<4>(*occluder_poly)) {
		E->cull_cache = p_mode;
	}
}

void RendererCanvasCull::canvas_set_shadow_texture_size(int p_size)
{
	Renderer::canvas_render->set_shadow_texture_size(p_size);
}

RID RendererCanvasCull::canvas_texture_allocate()
{
	return RendererTextureStorage::canvas_texture_allocate();
}

void RendererCanvasCull::canvas_texture_initialize(RID p_rid)
{
	RendererTextureStorage::canvas_texture_initialize(p_rid);
}

void RendererCanvasCull::canvas_texture_set_channel(
	RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture)
{
	RendererTextureStorage::canvas_texture_set_channel(p_canvas_texture, p_channel, p_texture);
}

void RendererCanvasCull::canvas_texture_set_shading_parameters(
	RID p_canvas_texture, const Color& p_base_color, float p_shininess)
{
	RendererTextureStorage::canvas_texture_set_shading_parameters(
		p_canvas_texture, p_base_color, p_shininess);
}

void RendererCanvasCull::canvas_texture_set_texture_filter(
	RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter)
{
	RendererTextureStorage::canvas_texture_set_texture_filter(p_canvas_texture, p_filter);
}

void RendererCanvasCull::canvas_texture_set_texture_repeat(
	RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat)
{
	RendererTextureStorage::canvas_texture_set_texture_repeat(p_canvas_texture, p_repeat);
}

void RendererCanvasCull::canvas_item_set_default_texture_filter(
	RID p_item, RSE::CanvasItemTextureFilter p_filter)
{
	Item* ci = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(ci);
	ci->texture_filter = p_filter;
}

void RendererCanvasCull::canvas_item_set_default_texture_repeat(
	RID p_item, RSE::CanvasItemTextureRepeat p_repeat)
{
	Item* ci = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL(ci);
	ci->texture_repeat = p_repeat;
}

Rect2 RendererCanvasCull::_debug_canvas_item_get_rect(RID p_item)
{
	Item* canvas_item = canvas_item_owner.get_or_null(p_item);
	ERR_FAIL_NULL_V(canvas_item, Rect2());
	return canvas_item->get_rect();
}

void RendererCanvasCull::_item_queue_update(Item* p_item, bool p_update_dependencies)
{
	if (p_update_dependencies) {
		p_item->update_dependencies = true;
	}

	if (!p_item->update_item.in_list()) {
		_item_update_list.add(&p_item->update_item);
	}
}

void RendererCanvasCull::tick()
{
	if (interpolation_enabled) {
		update_interpolation_tick(true);
	}
}

void RendererCanvasCull::update_interpolation_tick(bool p_process)
{
#define GODOT_UPDATE_INTERPOLATION_TICK(m_list_prev, m_list_curr, m_type, m_owner_list)            \
	/* Detect any that were on the previous transform list that are no longer active. */           \
	for (unsigned int n = 0; n < m_list_prev->size(); n++) {                   \
		const RID& rid = (*m_list_prev)[n];                                    \
		m_type* item = m_owner_list.get_or_null(rid);                                              \
		/* no longer active? (either the instance deleted or no longer being transformed) */       \
		if (item && !item->on_interpolate_transform_list) {                                        \
			item->xform_prev = item->xform_curr;                                                   \
		}                                                                                          \
	}                                                                                              \
	/* and now                                                                                     \
for any in the transform list (being actively interpolated), */                                    \
	/* keep the previous transform value up to date and ready for next tick */                     \
	if (p_process) {                                                                               \
		for (unsigned int n = 0; n < m_list_curr->size(); n++) {               \
			const RID& rid = (*m_list_curr)[n];                                \
			m_type* item = m_owner_list.get_or_null(rid);                                          \
			if (item) {                                                                            \
				item->xform_prev = item->xform_curr;                                               \
				item->on_interpolate_transform_list = false;                                       \
			}                                                                                      \
		}                                                                                          \
	}                                                                                              \
	SWAP(m_list_curr, m_list_prev);                        \
	m_list_curr->clear();

	GODOT_UPDATE_INTERPOLATION_TICK(canvas_item_transform_update_list_prev,
		canvas_item_transform_update_list_curr, Item, canvas_item_owner);
	GODOT_UPDATE_INTERPOLATION_TICK(canvas_light_transform_update_list_prev,
		canvas_light_transform_update_list_curr, RendererCanvasRender::Light, canvas_light_owner);
	GODOT_UPDATE_INTERPOLATION_TICK(canvas_light_occluder_transform_update_list_prev,
		canvas_light_occluder_transform_update_list_curr,
		RendererCanvasRender::LightOccluderInstance, canvas_light_occluder_owner);

#undef GODOT_UPDATE_INTERPOLATION_TICK
}

void RendererCanvasCull::notify_free_canvas_item(
	RID p_rid, RendererCanvasCull::Item& r_canvas_item)
{
	r_canvas_item.on_interpolate_transform_list = false;

	if (!interpolation_enabled) {
		return;
	}

	// If the instance was on any of the lists, remove.
	canvas_item_transform_update_list_curr->erase_multiple_unordered(p_rid);
	canvas_item_transform_update_list_prev->erase_multiple_unordered(p_rid);
}

void RendererCanvasCull::notify_free_canvas_light(
	RID p_rid, RendererCanvasRender::Light& r_canvas_light)
{
	r_canvas_light.on_interpolate_transform_list = false;

	if (!interpolation_enabled) {
		return;
	}

	// If the instance was on any of the lists, remove.
	canvas_light_transform_update_list_curr->erase_multiple_unordered(p_rid);
	canvas_light_transform_update_list_prev->erase_multiple_unordered(p_rid);
}

void RendererCanvasCull::notify_free_canvas_light_occluder(
	RID p_rid, RendererCanvasRender::LightOccluderInstance& r_canvas_light_occluder)
{
	r_canvas_light_occluder.on_interpolate_transform_list = false;

	if (!interpolation_enabled) {
		return;
	}

	// If the instance was on any of the lists, remove.
	canvas_light_occluder_transform_update_list_curr->erase_multiple_unordered(p_rid);
	canvas_light_occluder_transform_update_list_prev->erase_multiple_unordered(p_rid);
}

RendererCanvasCull::RendererCanvasCull()
{
	z_list = (RCR::Item**)memalloc(z_range * sizeof(RCR::Item*));
	z_last_list =
		(RCR::Item**)memalloc(z_range * sizeof(RCR::Item*));
	_canvas_cull_singleton = this;
}

RendererCanvasCull::~RendererCanvasCull()
{
	if (z_list) {
		memfree(z_list);
		z_list = nullptr;
	}
	if (z_last_list) {
		memfree(z_last_list);

z_last_list = nullptr;
	}
	_canvas_cull_singleton = nullptr;
}

void RendererCanvasCull::finalize() {}

