/**************************************************************************/
/*  gles3_rasterizer.cc                                                   */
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

#ifdef GLES3_ENABLED

#ifdef GLES3_ENABLED

#include "main/splash.gen.h"

// ---------------------------------------------------------------------------
// RasterizerSceneGLES3 — Geometry Instances
// ---------------------------------------------------------------------------

RenderGeometryInstance* RasterizerSceneGLES3::geometry_instance_create(RID p_base)
{
	RSE::InstanceType type = RendererUtilities::get_base_type(p_base);
	ERR_FAIL_COND_V(!((1 << type) & RSE::INSTANCE_GEOMETRY_MASK), nullptr);

	GeometryInstanceGLES3* ginstance = geometry_instance_alloc.alloc();
	ginstance->scene_owner = this;
	ginstance->data = memnew(GeometryInstanceGLES3::Data);

	ginstance->data->base = p_base;
	ginstance->data->base_type = type;
	ginstance->data->dependency_tracker.userdata = ginstance;
	ginstance->data->dependency_tracker.changed_callback = _geometry_instance_dependency_changed;
	ginstance->data->dependency_tracker.deleted_callback = _geometry_instance_dependency_deleted;

	ginstance->_mark_dirty();

	return ginstance;
}

uint32_t RasterizerSceneGLES3::geometry_instance_get_pair_mask()
{
	return ((1 << RSE::INSTANCE_LIGHT) | (1 << RSE::INSTANCE_REFLECTION_PROBE));
}

uint32_t RasterizerSceneGLES3::get_max_lights_total()
{
	return (uint32_t)GLES3::Config::max_renderable_lights;
}

uint32_t RasterizerSceneGLES3::get_max_lights_per_mesh()
{
	return (uint32_t)GLES3::Config::max_lights_per_object;
}

void RasterizerSceneGLES3::GeometryInstanceGLES3::clear_light_instances()
{
	paired_omni_light_count = 0;
	paired_spot_light_count = 0;
	paired_area_light_count = 0;
	paired_omni_lights.clear();
	paired_spot_lights.clear();
	paired_area_lights.clear();
}

void RasterizerSceneGLES3::GeometryInstanceGLES3::pair_light_instance(
	const RID p_light_instance, RSE::LightType light_type, uint32_t placement_idx)
{
	if (placement_idx < (uint32_t)GLES3::Config::max_lights_per_object) {
		switch (light_type) {
		case RSE::LIGHT_OMNI: {
			if (placement_idx >= paired_omni_light_count) {
				paired_omni_lights.push_back(p_light_instance);
				++paired_omni_light_count;
			}
			else {
				paired_omni_lights[placement_idx] = p_light_instance;
			}
		} break;
		case RSE::LIGHT_SPOT: {
			if (placement_idx >= paired_spot_light_count) {
				paired_spot_lights.push_back(p_light_instance);
				++paired_spot_light_count;
			}
			else {
				paired_spot_lights[placement_idx] = p_light_instance;
			}
		} break;
		case RSE::LIGHT_AREA: {
			if (placement_idx >= paired_area_light_count) {
				paired_area_lights.push_back(p_light_instance);
				++paired_area_light_count;
			}
			else {
				paired_area_lights[placement_idx] = p_light_instance;
			}
		} break;
		default:
			break;
		}
	}
}

void RasterizerSceneGLES3::GeometryInstanceGLES3::pair_reflection_probe_instances(
	const RID* p_reflection_probe_instances, uint32_t p_reflection_probe_instance_count)
{
	paired_reflection_probes.clear();

	for (uint32_t i = 0; i < p_reflection_probe_instance_count; i++) {
		paired_reflection_probes.push_back(p_reflection_probe_instances[i]);
	}
}

void RasterizerSceneGLES3::geometry_instance_free(RenderGeometryInstance* p_geometry_instance)
{
	GeometryInstanceGLES3* ginstance = static_cast<GeometryInstanceGLES3*>(p_geometry_instance);
	ERR_FAIL_NULL(ginstance);
	GeometryInstanceSurface* surf = ginstance->surface_caches;
	while (surf) {
		GeometryInstanceSurface* next = surf->next;
		geometry_instance_surface_alloc.free(surf);
		surf = next;
	}
	memdelete(ginstance->data);
	geometry_instance_alloc.free(ginstance);
}

void RasterizerSceneGLES3::GeometryInstanceGLES3::_mark_dirty()
{
	if (dirty_list_element.in_list()) {
		return;
	}
	ERR_FAIL_NULL(scene_owner);

	// clear surface caches
	GeometryInstanceSurface* surf = surface_caches;

	while (surf) {
		GeometryInstanceSurface* next = surf->next;
		scene_owner->geometry_instance_surface_alloc.free(surf);
		surf = next;
	}

	surface_caches = nullptr;

	scene_owner->geometry_instance_dirty_list.add(&dirty_list_element);
}

void RasterizerSceneGLES3::GeometryInstanceGLES3::set_use_lightmap(
	RID p_lightmap_instance, const Rect2& p_lightmap_uv_scale, int p_lightmap_slice_index)
{
	lightmap_instance = p_lightmap_instance;
	lightmap_uv_scale = p_lightmap_uv_scale;
	lightmap_slice_index = p_lightmap_slice_index;

	_mark_dirty();
}

void RasterizerSceneGLES3::GeometryInstanceGLES3::set_lightmap_capture(const Color* p_sh9)
{
	if (p_sh9) {
		if (lightmap_sh == nullptr) {
			lightmap_sh = memnew(GeometryInstanceLightmapSH);
		}

		memcpy(lightmap_sh->data(), p_sh9, sizeof(Color) * 9);
	}
	else {
		if (lightmap_sh != nullptr) {
			memdelete(lightmap_sh);
			lightmap_sh = nullptr;
		}
	}
	_mark_dirty();
}

void RasterizerSceneGLES3::_update_dirty_geometry_instances()
{
	while (geometry_instance_dirty_list.first()) {
		_geometry_instance_update(geometry_instance_dirty_list.first()->self());
	}
}

void RasterizerSceneGLES3::_geometry_instance_dependency_changed(
	Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker)
{
	switch (p_notification) {
	case Dependency::DEPENDENCY_CHANGED_MATERIAL:
	case Dependency::DEPENDENCY_CHANGED_MESH:
	case Dependency::DEPENDENCY_CHANGED_PARTICLES:
	case Dependency::DEPENDENCY_CHANGED_MULTIMESH:
	case Dependency::DEPENDENCY_CHANGED_SKELETON_DATA: {
		static_cast<RenderGeometryInstance*>(p_tracker->userdata)->_mark_dirty();
		static_cast<GeometryInstanceGLES3*>(p_tracker->userdata)->data->dirty_dependencies = true;
	} break;
	case Dependency::DEPENDENCY_CHANGED_MULTIMESH_VISIBLE_INSTANCES: {
		GeometryInstanceGLES3* ginstance = static_cast<GeometryInstanceGLES3*>(p_tracker->userdata);
		if (ginstance->data->base_type == RSE::INSTANCE_MULTIMESH) {
			ginstance->instance_count =
				GLES3::MeshStorage::multimesh_get_instances_to_draw(ginstance->data->base);
		}
	} break;
	default: {
		// rest of notifications of no interest
	} break;
	}
}

void RasterizerSceneGLES3::_geometry_instance_dependency_deleted(
	const RID& p_dependency, DependencyTracker* p_tracker)
{
	static_cast<RenderGeometryInstance*>(p_tracker->userdata)->_mark_dirty();
	static_cast<GeometryInstanceGLES3*>(p_tracker->userdata)->data->dirty_dependencies = true;
}

void RasterizerSceneGLES3::_geometry_instance_add_surface_with_material(
	GeometryInstanceGLES3* ginstance, uint32_t p_surface, GLES3::MaterialData* p_material,
	uint32_t p_material_id, uint32_t p_shader_id, RID p_mesh)
{
	bool has_read_screen_alpha = p_material->shader_data->uses_screen_texture ||
								 p_material->shader_data->uses_depth_texture ||
								 p_material->shader_data->uses_normal_texture;
	bool has_base_alpha =
		((p_material->shader_data->uses_alpha && !p_material->shader_data->uses_alpha) ||
			has_read_screen_alpha);
	bool has_blend_alpha = p_material->shader_data->uses_blend_alpha;
	bool has_alpha = has_base_alpha || has_blend_alpha;

	uint32_t flags = 0;

	if (p_material->shader_data->uses_screen_texture) {
		flags |= GeometryInstanceSurface::FLAG_USES_SCREEN_TEXTURE;
	}

	if (p_material->shader_data->uses_depth_texture) {
		flags |= GeometryInstanceSurface::FLAG_USES_DEPTH_TEXTURE;
	}

	if (p_material->shader_data->uses_normal_texture) {
		flags |= GeometryInstanceSurface::FLAG_USES_NORMAL_TEXTURE;
	}

	if (ginstance->data->cast_double_sided_shadows) {
		flags |= GeometryInstanceSurface::FLAG_USES_DOUBLE_SIDED_SHADOWS;
	}

	if (p_material->shader_data->stencil_enabled) {
		flags |= GeometryInstanceSurface::FLAG_USES_STENCIL;
	}

	if (has_alpha || has_read_screen_alpha ||
		p_material->shader_data->depth_draw == GLES3::ShaderData::DEPTH_DRAW_DISABLED ||
		p_material->shader_data->depth_test != GLES3::ShaderData::DEPTH_TEST_ENABLED) {
		// material is only meant for alpha pass
		flags |= GeometryInstanceSurface::FLAG_PASS_ALPHA;
		if (p_material->shader_data->uses_depth_prepass_alpha &&
			!(p_material->shader_data->depth_draw == GLES3::ShaderData::DEPTH_DRAW_DISABLED ||
				p_material->shader_data->depth_test !=
					GLES3::ShaderData::DEPTH_TEST_ENABLED)) {
			flags |= GeometryInstanceSurface::FLAG_PASS_DEPTH;
			flags |= GeometryInstanceSurface::FLAG_PASS_SHADOW;
		}
	}
	else {
		flags |= GeometryInstanceSurface::FLAG_PASS_OPAQUE;
		flags |= GeometryInstanceSurface::FLAG_PASS_DEPTH;
		flags |= GeometryInstanceSurface::FLAG_PASS_SHADOW;
	}

	if (p_material->shader_data->stencil_enabled) {
		if (p_material->shader_data->stencil_flags & GLES3::ShaderData::STENCIL_FLAG_READ) {
			// Stencil materials which read from the stencil buffer must be in the alpha pass.
			// This is critical to preserve compatibility once we'll have the compositor.
			if (!(flags & GeometryInstanceSurface::FLAG_PASS_ALPHA)) {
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

	GLES3::MaterialData* material_shadow = nullptr;
	void* surface_shadow = nullptr;
	if (!p_material->shader_data->uses_particle_trails &&
		!p_material->shader_data->writes_modelview_or_projection &&
		!p_material->shader_data->uses_vertex && !p_material->shader_data->uses_discard &&
		!p_material->shader_data->uses_depth_prepass_alpha &&
		!p_material->shader_data->uses_alpha && !p_material->shader_data->uses_world_coordinates &&
		!p_material->shader_data->wireframe) {
		flags |= GeometryInstanceSurface::FLAG_USES_SHARED_SHADOW_MATERIAL;
		material_shadow = GLES3::MaterialStorage::material_get_data(
			scene_globals_default_material, RSE::SHADER_SPATIAL);

		RID shadow_mesh = GLES3::MeshStorage::mesh_get_shadow_mesh(p_mesh);

		if (shadow_mesh.is_valid()) {
			surface_shadow = GLES3::MeshStorage::mesh_get_surface(shadow_mesh, p_surface);
		}

	}
	else {
		material_shadow = p_material;
	}

	GeometryInstanceSurface* sdcache = geometry_instance_surface_alloc.alloc();

	sdcache->flags = flags;

	sdcache->shader = p_material->shader_data;
	sdcache->material = p_material;
	sdcache->surface = GLES3::MeshStorage::mesh_get_surface(p_mesh, p_surface);
	sdcache->primitive = GLES3::MeshStorage::mesh_surface_get_primitive(sdcache->surface);
	sdcache->surface_index = p_surface;

	if (ginstance->data->dirty_dependencies) {
		RendererUtilities::base_update_dependency(p_mesh, &ginstance->data->dependency_tracker);
	}

	// shadow
	sdcache->shader_shadow = material_shadow->shader_data;
	sdcache->material_shadow = material_shadow;

	sdcache->surface_shadow = surface_shadow ? surface_shadow : sdcache->surface;

	sdcache->owner = ginstance;

	sdcache->next = ginstance->surface_caches;
	ginstance->surface_caches = sdcache;

	// sortkey

	sdcache->sort_keys[0] = 0;
	sdcache->sort_keys[1] = 0;

	sdcache->set_sort_surface_index(p_surface);
	sdcache->set_sort_material_id_low(p_material_id & 0x0000FFFF);
	sdcache->set_sort_material_id_hi(p_material_id >> 16);
	sdcache->set_sort_shader_id(p_shader_id);
	sdcache->set_sort_geometry_id(p_mesh.get_local_index());
	sdcache->set_sort_priority(p_material->priority);

	GLES3::Mesh::Surface* s = reinterpret_cast<GLES3::Mesh::Surface*>(sdcache->surface);
	if (p_material->shader_data->uses_tangent && !p_material->shader_data->writes_tangent &&
		!(s->format & RSE::ARRAY_FORMAT_TANGENT)) {
		String shader_path = p_material->shader_data->path.is_empty()
								 ? ""
								 : "(" + p_material->shader_data->path + ")";
		String mesh_path = GLES3::MeshStorage::mesh_get_path(p_mesh).is_empty()
							   ? ""
							   : "(" + GLES3::MeshStorage::mesh_get_path(p_mesh) + ")";
		WARN_PRINT_ED(vformat(
			"Attempting to use a shader %s that requires tangents with a mesh %s that doesn't "
			"contain tangents. Ensure that meshes are imported with the 'ensure_tangents' option. "
			"If creating your own meshes, add an `ARRAY_TANGENT` array (when using ArrayMesh) or "
			"call `generate_tangents()` (when using SurfaceTool).",
			shader_path, mesh_path));
	}
}

void RasterizerSceneGLES3::_geometry_instance_add_surface_with_material_chain(
	GeometryInstanceGLES3* ginstance, uint32_t p_surface, GLES3::MaterialData* p_material_data,
	RID p_mat_src, RID p_mesh)
{
	GLES3::MaterialData* material_data = p_material_data;

	_geometry_instance_add_surface_with_material(ginstance, p_surface, material_data,
		p_mat_src.get_local_index(), GLES3::MaterialStorage::material_get_shader_id(p_mat_src),
		p_mesh);

	while (material_data->next_pass.is_valid()) {
		RID next_pass = material_data->next_pass;
		material_data =
			GLES3::MaterialStorage::material_get_data(next_pass, RSE::SHADER_SPATIAL);
		if (!material_data || !material_data->shader_data->valid) {
			break;
		}
		if (ginstance->data->dirty_dependencies) {
			GLES3::MaterialStorage::material_update_dependency(
				next_pass, &ginstance->data->dependency_tracker);
		}
		_geometry_instance_add_surface_with_material(ginstance, p_surface, material_data,
			next_pass.get_local_index(), GLES3::MaterialStorage::material_get_shader_id(next_pass),
			p_mesh);
	}
}

void RasterizerSceneGLES3::_geometry_instance_add_surface(
	GeometryInstanceGLES3* ginstance, uint32_t p_surface, RID p_material, RID p_mesh)
{
	RID m_src;

	m_src = ginstance->data->material_override.is_valid() ? ginstance->data->material_override
														  : p_material;

	GLES3::MaterialData* material_data = nullptr;

	if (m_src.is_valid()) {
		material_data =
			GLES3::MaterialStorage::material_get_data(m_src, RSE::SHADER_SPATIAL);
		if (!material_data || !material_data->shader_data->valid) {
			material_data = nullptr;
		}
	}

	if (material_data) {
		if (ginstance->data->dirty_dependencies) {
			GLES3::MaterialStorage::material_update_dependency(
				m_src, &ginstance->data->dependency_tracker);
		}
	}
	else {
		material_data = GLES3::MaterialStorage::material_get_data(
			scene_globals_default_material, RSE::SHADER_SPATIAL);
		m_src = scene_globals_default_material;
	}

	ERR_FAIL_NULL(material_data);

	_geometry_instance_add_surface_with_material_chain(
		ginstance, p_surface, material_data, m_src, p_mesh);

	if (ginstance->data->material_overlay.is_valid()) {
		m_src = ginstance->data->material_overlay;

		material_data =
			GLES3::MaterialStorage::material_get_data(m_src, RSE::SHADER_SPATIAL);
		if (material_data && material_data->shader_data->valid) {
			if (ginstance->data->dirty_dependencies) {
				GLES3::MaterialStorage::material_update_dependency(
					m_src, &ginstance->data->dependency_tracker);
			}

			_geometry_instance_add_surface_with_material_chain(
				ginstance, p_surface, material_data, m_src, p_mesh);
		}
	}
}

void RasterizerSceneGLES3::_geometry_instance_update(RenderGeometryInstance* p_geometry_instance)
{
	GeometryInstanceGLES3* ginstance = static_cast<GeometryInstanceGLES3*>(p_geometry_instance);

	if (ginstance->data->dirty_dependencies) {
		ginstance->data->dependency_tracker.update_begin();
	}

	// add geometry for drawing
	switch (ginstance->data->base_type) {
	case RSE::INSTANCE_MESH: {
		const RID* materials = nullptr;
		uint32_t surface_count;
		RID mesh = ginstance->data->base;

		materials = GLES3::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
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

		ginstance->instance_count = -1;

	} break;

	case RSE::INSTANCE_MULTIMESH: {
		RID mesh = GLES3::MeshStorage::multimesh_get_mesh(ginstance->data->base);
		if (mesh.is_valid()) {
			const RID* materials = nullptr;
			uint32_t surface_count;

			materials =
				GLES3::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
			if (materials) {
				for (uint32_t j = 0; j < surface_count; j++) {
					_geometry_instance_add_surface(ginstance, j, materials[j], mesh);
				}
			}

			ginstance->instance_count =
				GLES3::MeshStorage::multimesh_get_instances_to_draw(ginstance->data->base);
		}

	} break;
	case RSE::INSTANCE_PARTICLES: {
		int draw_passes = GLES3::ParticlesStorage::particles_get_draw_passes(ginstance->data->base);

		for (int j = 0; j < draw_passes; j++) {
			RID mesh = GLES3::ParticlesStorage::particles_get_draw_pass_mesh(ginstance->data->base, j);
			if (!mesh.is_valid()) {
				continue;
			}

			const RID* materials = nullptr;
			uint32_t surface_count;

			materials =
				GLES3::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
			if (materials) {
				for (uint32_t k = 0; k < surface_count; k++) {
					_geometry_instance_add_surface(ginstance, k, materials[k], mesh);
				}
			}
		}

		ginstance->instance_count = GLES3::ParticlesStorage::particles_get_amount(ginstance->data->base);
	} break;

	default: {
	}
	}

	bool store_transform = true;
	ginstance->base_flags = 0;

	if (ginstance->data->base_type == RSE::INSTANCE_MULTIMESH) {
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH;
		if (GLES3::MeshStorage::multimesh_get_transform_format(ginstance->data->base) ==
			RSE::MULTIMESH_TRANSFORM_2D) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D;
		}
		if (GLES3::MeshStorage::multimesh_uses_colors(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR;
		}
		if (GLES3::MeshStorage::multimesh_uses_custom_data(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA;
		}

	}
	else if (ginstance->data->base_type == RSE::INSTANCE_PARTICLES) {
		ginstance->base_flags |= INSTANCE_DATA_FLAG_PARTICLES;
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH;

		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR;
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA;

		if (!GLES3::ParticlesStorage::particles_is_using_local_coords(ginstance->data->base)) {
			store_transform = false;
		}

	}
	else if (ginstance->data->base_type == RSE::INSTANCE_MESH) {
		if (GLES3::MeshStorage::skeleton_is_valid(ginstance->data->skeleton)) {
			if (ginstance->data->dirty_dependencies) {
				GLES3::MeshStorage::skeleton_update_dependency(
					ginstance->data->skeleton, &ginstance->data->dependency_tracker);
			}
		}
	}

	ginstance->store_transform_cache = store_transform;

	if (ginstance->data->dirty_dependencies) {
		ginstance->data->dependency_tracker.update_end();
		ginstance->data->dirty_dependencies = false;
	}

	ginstance->dirty_list_element.remove_from_list();
}

// ---------------------------------------------------------------------------
// RasterizerSceneGLES3 — Sky API
// ---------------------------------------------------------------------------

void RasterizerSceneGLES3::_free_sky_data(Sky* p_sky)
{
	if (p_sky->radiance != 0) {
		GLES3::Utilities::texture_free_data(p_sky->radiance);
		p_sky->radiance = 0;
		GLES3::Utilities::texture_free_data(p_sky->raw_radiance);
		p_sky->raw_radiance = 0;
		glDeleteFramebuffers(1, &p_sky->radiance_framebuffer);
		p_sky->radiance_framebuffer = 0;
	}
}

RID RasterizerSceneGLES3::sky_allocate() { return sky_owner.allocate_rid(); }

void RasterizerSceneGLES3::sky_initialize(RID p_rid) { sky_owner.initialize_rid(p_rid); }

void RasterizerSceneGLES3::sky_set_radiance_size(RID p_sky, int p_radiance_size)
{
	Sky* sky = sky_owner.get_or_null(p_sky);
	ERR_FAIL_NULL(sky);
	ERR_FAIL_COND_MSG(p_radiance_size < 32 || p_radiance_size > 2048,
		"Sky radiance size must be between 32 and 2048");

	if (sky->radiance_size == p_radiance_size) {
		return; // No need to update
	}

	sky->radiance_size = p_radiance_size;

	_free_sky_data(sky);
	_invalidate_sky(sky);
}

void RasterizerSceneGLES3::sky_set_mode(RID p_sky, RSE::SkyMode p_mode)
{
	Sky* sky = sky_owner.get_or_null(p_sky);
	ERR_FAIL_NULL(sky);

	if (sky->mode == p_mode) {
		return;
	}

	sky->mode = p_mode;
	_invalidate_sky(sky);
}

void RasterizerSceneGLES3::sky_set_material(RID p_sky, RID p_material)
{
	Sky* sky = sky_owner.get_or_null(p_sky);
	ERR_FAIL_NULL(sky);

	if (sky->material == p_material) {
		return;
	}

	sky->material = p_material;
	_invalidate_sky(sky);
}

float RasterizerSceneGLES3::sky_get_baked_exposure(RID p_sky) const
{
	Sky* sky = sky_owner.get_or_null(p_sky);
	ERR_FAIL_NULL_V(sky, 1.0);

	return sky->baked_exposure;
}

void RasterizerSceneGLES3::_invalidate_sky(Sky* p_sky)
{
	if (!p_sky->dirty) {
		p_sky->dirty = true;
		p_sky->dirty_list = dirty_sky_list;
		dirty_sky_list = p_sky;
	}
}

GLuint _init_radiance_texture(int p_size, int p_mipmaps, String p_name)
{
	GLuint radiance_id = 0;

	glGenTextures(1, &radiance_id);
	glBindTexture(GL_TEXTURE_CUBE_MAP, radiance_id);
#ifdef GL_API_ENABLED
	if (RasterizerUtilGLES3::is_gles_over_gl()) {
		// TODO, on low-end compare this to allocating each face of each mip individually
		//  see: https://www.khronos.org/registry/OpenGL-Refpages/es3.0/html/glTexStorage2D.xhtml
		for (int i = 0; i < 6; i++) {
			glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB10_A2, p_size, p_size, 0,
				GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, nullptr);
		}

		glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
	}
#endif // GL_API_ENABLED
#ifdef GLES_API_ENABLED
	if (!RasterizerUtilGLES3::is_gles_over_gl()) {
		glTexStorage2D(GL_TEXTURE_CUBE_MAP, p_mipmaps, GL_RGB10_A2, p_size, p_size);
	}
#endif // GLES_API_ENABLED
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAX_LEVEL, p_mipmaps - 1);

	GLES3::Utilities::texture_allocated_data(
		radiance_id, Image::get_image_data_size(p_size, p_size, Image::FORMAT_RGBA8, true), p_name);
	return radiance_id;
}

void RasterizerSceneGLES3::_update_dirty_skys()
{
	Sky* sky = dirty_sky_list;

	while (sky) {
		if (sky->radiance == 0) {
			sky->mipmap_count = Image::get_image_required_mipmaps(
									sky->radiance_size, sky->radiance_size, Image::FORMAT_RGBA8) -
								1;
			// Left uninitialized, will attach a texture at render time
			glGenFramebuffers(1, &sky->radiance_framebuffer);
			sky->radiance = _init_radiance_texture(
				sky->radiance_size, sky->mipmap_count, "Sky radiance texture");
			sky->raw_radiance = _init_radiance_texture(
				sky->radiance_size, sky->mipmap_count, "Sky raw radiance texture");
		}

		sky->reflection_dirty = true;
		sky->processing_layer = 0;

		Sky* next = sky->dirty_list;
		sky->dirty_list = nullptr;
		sky->dirty = false;
		sky = next;
	}

	dirty_sky_list = nullptr;
}

GLES3::MaterialData* RasterizerSceneGLES3::_get_sky_material_data(RID p_env)
{
	ERR_FAIL_COND_V(p_env.is_null(), nullptr);

	Sky* sky = sky_owner.get_or_null(environment_get_sky(p_env));
	RSE::EnvironmentBG background = environment_get_background(p_env);

	GLES3::MaterialData* material_data = nullptr;
	RID sky_material;

	if (background == RSE::ENV_BG_CLEAR_COLOR || background == RSE::ENV_BG_COLOR) {
		sky_material = sky_globals_fog_material;
		material_data =
			GLES3::MaterialStorage::material_get_data(sky_material, RSE::SHADER_SKY);
	}
	else if (sky) {
		sky_material = sky->material;

		if (sky_material.is_valid()) {
			material_data =
				GLES3::MaterialStorage::material_get_data(sky_material, RSE::SHADER_SKY);
			if (!material_data || !material_data->shader_data->valid) {
				material_data = nullptr;
			}
		}
	}

	if (!material_data) {
		sky_material = sky_globals_default_material;
		material_data =
			GLES3::MaterialStorage::material_get_data(sky_material, RSE::SHADER_SKY);
	}

	return material_data;
}

void RasterizerSceneGLES3::_setup_sky(const RenderDataGLES3* p_render_data,
	const PagedArray<RID>& p_lights, const Projection& p_projection, const Transform3D& p_transform,
	const Size2i p_screen_size)
{
	ERR_FAIL_COND(tuple_get<17>(*p_render_data).is_null());

	GLES3::MaterialData* material_data = _get_sky_material_data(tuple_get<17>(*p_render_data));
	ERR_FAIL_NULL(material_data);

	GLES3::ShaderData* shader_data = material_data->shader_data;
	ERR_FAIL_NULL(shader_data);

	Sky* sky = sky_owner.get_or_null(environment_get_sky(tuple_get<17>(*p_render_data)));
	if (sky) {
		RSE::SkyMode sky_mode = sky->mode;

		if (sky_mode == RSE::SKY_MODE_AUTOMATIC) {
			bool sun_scatter_enabled =
				environment_get_fog_enabled(tuple_get<17>(*p_render_data)) &&
				environment_get_fog_sun_scatter(tuple_get<17>(*p_render_data)) > 0.001;

			if (shader_data->uses_time || shader_data->uses_position) {
				sky_mode = RSE::SKY_MODE_REALTIME;
			}
			else if (shader_data->uses_light || sun_scatter_enabled ||
					   shader_data->ubo_size > 0) {
				sky_mode = RSE::SKY_MODE_INCREMENTAL;
			}
			else {
				sky_mode = RSE::SKY_MODE_QUALITY;
			}
		}
		sky->internal_mode = sky_mode;

		if (shader_data->uses_time && time - sky->prev_time > 0.00001) {
			sky->prev_time = time;
			sky->reflection_dirty = true;
			Renderer::redraw_request();
		}

		if (environment_get_fog_aerial_perspective(tuple_get<17>(*p_render_data)) !=
			sky->prev_fog_aerial_perspective) {
			sky->prev_fog_aerial_perspective =
				environment_get_fog_aerial_perspective(tuple_get<17>(*p_render_data));
			sky->reflection_dirty = true;
			Renderer::redraw_request();
		}

		if (environment_get_fog_light_color(tuple_get<17>(*p_render_data)) !=
			sky->prev_fog_light_color) {
			sky->prev_fog_light_color = environment_get_fog_light_color(tuple_get<17>(*p_render_data));
			sky->reflection_dirty = true;
			Renderer::redraw_request();
		}

		if (environment_get_fog_sun_scatter(tuple_get<17>(*p_render_data)) !=
			sky->prev_fog_sun_scatter) {
			sky->prev_fog_sun_scatter = environment_get_fog_sun_scatter(tuple_get<17>(*p_render_data));
			sky->reflection_dirty = true;
			Renderer::redraw_request();
		}

		if (environment_get_fog_enabled(tuple_get<17>(*p_render_data)) != sky->prev_fog_enabled) {
			sky->prev_fog_enabled = environment_get_fog_enabled(tuple_get<17>(*p_render_data));
			sky->reflection_dirty = true;
			Renderer::redraw_request();
		}

		if (environment_get_fog_density(tuple_get<17>(*p_render_data)) != sky->prev_fog_density) {
			sky->prev_fog_density = environment_get_fog_density(tuple_get<17>(*p_render_data));
			sky->reflection_dirty = true;
			Renderer::redraw_request();
		}

		if (environment_get_fog_sky_affect(tuple_get<17>(*p_render_data)) !=
			sky->prev_fog_sky_affect) {
			sky->prev_fog_sky_affect = environment_get_fog_sky_affect(tuple_get<17>(*p_render_data));
			sky->reflection_dirty = true;
			Renderer::redraw_request();
		}

		if (environment_get_fog_light_energy(tuple_get<17>(*p_render_data)) !=
			sky->prev_fog_light_energy) {
			sky->prev_fog_light_energy =
				environment_get_fog_light_energy(tuple_get<17>(*p_render_data));
			sky->reflection_dirty = true;
			Renderer::redraw_request();
		}

		if (material_data != sky->prev_material) {
			sky->prev_material = material_data;
			sky->reflection_dirty = true;
		}

		if (material_data->uniform_set_updated) {
			material_data->uniform_set_updated = false;
			sky->reflection_dirty = true;
		}

		if (!p_transform.origin.is_equal_approx(sky->prev_position) && shader_data->uses_position) {
			sky->prev_position = p_transform.origin;
			sky->reflection_dirty = true;
		}
	}

	bool sun_scatter_enabled = environment_get_fog_enabled(tuple_get<17>(*p_render_data)) &&
							   environment_get_fog_sun_scatter(tuple_get<17>(*p_render_data)) > 0.001;
	glBindBufferBase(GL_UNIFORM_BUFFER, SKY_DIRECTIONAL_LIGHT_UNIFORM_LOCATION,
		sky_globals_directional_light_buffer);
	if (shader_data->uses_light || sun_scatter_enabled) {
		sky_globals_directional_light_count = 0;
		for (int i = 0; i < (int)p_lights.size(); i++) {
			GLES3::LightInstance* li =
				GLES3::LightStorage::get_light_instance(p_lights[i]);
			if (!li) {
				continue;
			}
			RID base = li->light;

			ERR_CONTINUE(base.is_null());

			RSE::LightType type = GLES3::LightStorage::light_get_type(base);
			if (type == RSE::LIGHT_DIRECTIONAL &&
				GLES3::LightStorage::light_directional_get_sky_mode(base) !=
					RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_ONLY) {
				DirectionalLightData& sky_light_data =
					sky_globals_directional_lights[sky_globals_directional_light_count];
				Transform3D light_transform = li->transform;
				Vector3 world_direction =
					light_transform.basis.xform(Vector3(0, 0, 1)).normalized();

				sky_light_data.direction[0] = world_direction.x;
				sky_light_data.direction[1] = world_direction.y;
				sky_light_data.direction[2] = world_direction.z;

				float sign = GLES3::LightStorage::light_is_negative(base) ? -1 : 1;
				sky_light_data.energy =
					sign * GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_ENERGY);

				if (is_using_physical_light_units()) {
					sky_light_data.energy *=
						GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_INTENSITY);
				}

				if (tuple_get<18>(*p_render_data).is_valid()) {
					sky_light_data.energy *=
						RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
							tuple_get<18>(*p_render_data));
				}

				Color srgb_col = GLES3::LightStorage::light_get_color(base);
				sky_light_data.color[0] = srgb_col.r;
				sky_light_data.color[1] = srgb_col.g;
				sky_light_data.color[2] = srgb_col.b;

				sky_light_data.enabled = true;

				float angular_diameter =
					GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SIZE);
				sky_light_data.size = Math::deg_to_rad(angular_diameter);
				sky_globals_directional_light_count++;
				if (sky_globals_directional_light_count >= sky_globals_max_directional_lights) {
					break;
				}
			}
		}
		// Check whether the directional_light_buffer changes
		bool light_data_dirty = false;

		// Light buffer is dirty if we have fewer or more lights
		// If we have fewer lights, make sure that old lights are disabled
		if (sky_globals_directional_light_count != sky_globals_last_frame_directional_light_count) {
			light_data_dirty = true;
			for (uint32_t i = sky_globals_directional_light_count;
				 i < sky_globals_max_directional_lights; i++) {
				sky_globals_directional_lights[i].enabled = false;
				sky_globals_last_frame_directional_lights[i].enabled = false;
			}
		}

		if (!light_data_dirty) {
			for (uint32_t i = 0; i < sky_globals_directional_light_count; i++) {
				if (sky_globals_directional_lights[i].direction[0] !=
						sky_globals_last_frame_directional_lights[i].direction[0] ||
					sky_globals_directional_lights[i].direction[1] !=
						sky_globals_last_frame_directional_lights[i].direction[1] ||
					sky_globals_directional_lights[i].direction[2] !=
						sky_globals_last_frame_directional_lights[i].direction[2] ||
					sky_globals_directional_lights[i].energy !=
						sky_globals_last_frame_directional_lights[i].energy ||
					sky_globals_directional_lights[i].color[0] !=
						sky_globals_last_frame_directional_lights[i].color[0] ||
					sky_globals_directional_lights[i].color[1] !=
						sky_globals_last_frame_directional_lights[i].color[1] ||
					sky_globals_directional_lights[i].color[2] !=
						sky_globals_last_frame_directional_lights[i].color[2] ||
					sky_globals_directional_lights[i].enabled !=
						sky_globals_last_frame_directional_lights[i].enabled ||
					sky_globals_directional_lights[i].size !=
						sky_globals_last_frame_directional_lights[i].size) {
					light_data_dirty = true;
					break;
				}
			}
		}

		if (light_data_dirty) {
			glBufferData(GL_UNIFORM_BUFFER,
				sizeof(DirectionalLightData) * sky_globals_max_directional_lights,
				sky_globals_directional_lights, GL_STREAM_DRAW);
			glBindBuffer(GL_UNIFORM_BUFFER, 0);

			DirectionalLightData* temp = sky_globals_last_frame_directional_lights;
			sky_globals_last_frame_directional_lights = sky_globals_directional_lights;
			sky_globals_directional_lights = temp;
			sky_globals_last_frame_directional_light_count = sky_globals_directional_light_count;
			if (sky) {
				sky->reflection_dirty = true;
			}
		}
	}

	if (tuple_get<9>(*p_render_data) > 1) {
		glBindBufferBase(
			GL_UNIFORM_BUFFER, SKY_MULTIVIEW_UNIFORM_LOCATION, scene_state.multiview_buffer);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
	}

	if (sky && !sky->radiance) {
		_invalidate_sky(sky);
		_update_dirty_skys();
	}
}

void RasterizerSceneGLES3::_draw_sky(RID p_env, const Projection& p_projection,
	const Transform3D& p_transform, float p_sky_energy_multiplier, float p_luminance_multiplier,
	bool p_use_multiview, bool p_flip_y, bool p_apply_environment_effects_in_post)
{
	ERR_FAIL_COND(p_env.is_null());

	GLES3::MaterialData* material_data = _get_sky_material_data(p_env);
	ERR_FAIL_NULL(material_data);
	material_data->bind_uniforms();

	GLES3::ShaderData* shader_data = material_data->shader_data;
	ERR_FAIL_NULL(shader_data);

	uint64_t spec_constants = p_use_multiview ? SkyShaderGLES3::USE_MULTIVIEW : 0;
	if (p_flip_y) {
		spec_constants |= SkyShaderGLES3::USE_INVERTED_Y;
	}
	if (!p_apply_environment_effects_in_post) {
		spec_constants |= SkyShaderGLES3::APPLY_TONEMAPPING;
	}

	// Camera
	Projection camera;

	if (environment_get_sky_custom_fov(p_env)) {
		float near_plane = p_projection.get_z_near();
		float far_plane = p_projection.get_z_far();
		float aspect = p_projection.get_aspect();

		camera.set_perspective(
			environment_get_sky_custom_fov(p_env), aspect, near_plane, far_plane);
	}
	else {
		camera = p_projection;
	}

	Projection correction;
	correction.set_depth_correction(p_flip_y, true, false);
	camera = correction * camera;

	Basis sky_transform = environment_get_sky_orientation(p_env);
	sky_transform.invert();
	sky_transform = sky_transform * p_transform.basis;

	bool success = tuple_get<1>(*GLES3::MaterialStorage::shaders).version_bind_shader(
		shader_data->version, SkyShaderGLES3::MODE_BACKGROUND, spec_constants);
	if (!success) {
		return;
	}

	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::ORIENTATION,
		sky_transform, shader_data->version, SkyShaderGLES3::MODE_BACKGROUND, spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::PROJECTION,
		camera.columns[2][0], camera.columns[0][0], camera.columns[2][1], camera.columns[1][1],
		shader_data->version, SkyShaderGLES3::MODE_BACKGROUND, spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::POSITION,
		p_transform.origin, shader_data->version, SkyShaderGLES3::MODE_BACKGROUND, spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::TIME, time,
		shader_data->version, SkyShaderGLES3::MODE_BACKGROUND, spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
		SkyShaderGLES3::SKY_ENERGY_MULTIPLIER, p_sky_energy_multiplier, shader_data->version,
		SkyShaderGLES3::MODE_BACKGROUND, spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
		SkyShaderGLES3::LUMINANCE_MULTIPLIER, p_luminance_multiplier, shader_data->version,
		SkyShaderGLES3::MODE_BACKGROUND, spec_constants);

	Color fog_color = environment_get_fog_light_color(p_env).srgb_to_linear() *
					  environment_get_fog_light_energy(p_env);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::FOG_ENABLED,
		environment_get_fog_enabled(p_env), shader_data->version, SkyShaderGLES3::MODE_BACKGROUND,
		spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
		SkyShaderGLES3::FOG_AERIAL_PERSPECTIVE, environment_get_fog_aerial_perspective(p_env),
		shader_data->version, SkyShaderGLES3::MODE_BACKGROUND, spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::FOG_LIGHT_COLOR,
		fog_color, shader_data->version, SkyShaderGLES3::MODE_BACKGROUND, spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::FOG_SUN_SCATTER,
		environment_get_fog_sun_scatter(p_env), shader_data->version,
		SkyShaderGLES3::MODE_BACKGROUND, spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::FOG_DENSITY,
		environment_get_fog_density(p_env), shader_data->version, SkyShaderGLES3::MODE_BACKGROUND,
		spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::FOG_SKY_AFFECT,
		environment_get_fog_sky_affect(p_env), shader_data->version,
		SkyShaderGLES3::MODE_BACKGROUND, spec_constants);
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
		SkyShaderGLES3::DIRECTIONAL_LIGHT_COUNT, sky_globals_directional_light_count,
		shader_data->version, SkyShaderGLES3::MODE_BACKGROUND, spec_constants);

	if (p_use_multiview) {
		glBindBufferBase(
			GL_UNIFORM_BUFFER, SKY_MULTIVIEW_UNIFORM_LOCATION, scene_state.multiview_buffer);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);
	}

	glBindVertexArray(sky_globals_screen_triangle_array);
	glDrawArrays(GL_TRIANGLES, 0, 3);
}

void RasterizerSceneGLES3::_update_sky_radiance(RID p_env, const Projection& p_projection,
	const Transform3D& p_transform, float p_sky_energy_multiplier)
{
	ERR_FAIL_COND(p_env.is_null());

	GLES3::MaterialData* material_data = _get_sky_material_data(p_env);
	ERR_FAIL_NULL(material_data);
	material_data->bind_uniforms();

	GLES3::ShaderData* shader_data = material_data->shader_data;
	ERR_FAIL_NULL(shader_data);

	Sky* sky = sky_owner.get_or_null(environment_get_sky(p_env));
	RSE::SkyMode sky_mode = sky->internal_mode;
	bool update_single_frame =
		sky_mode == RSE::SKY_MODE_REALTIME || sky_mode == RSE::SKY_MODE_QUALITY;

	if (sky->processing_layer == 0 && sky_mode == RSE::SKY_MODE_INCREMENTAL) {
		// On the first frame after creating sky, rebuild in single frame
		update_single_frame = true;
		sky_mode = RSE::SKY_MODE_QUALITY;
	}

	int max_processing_layer = sky->mipmap_count;

	// Update radiance cubemap
	if (sky->reflection_dirty &&
		(sky->processing_layer >= max_processing_layer || update_single_frame)) {
		static const Vector3 view_normals[6] = {Vector3(+1, 0, 0), Vector3(-1, 0, 0),
			Vector3(0, +1, 0), Vector3(0, -1, 0), Vector3(0, 0, +1), Vector3(0, 0, -1)};
		static const Vector3 view_up[6] = {Vector3(0, -1, 0), Vector3(0, -1, 0), Vector3(0, 0, +1),
			Vector3(0, 0, -1), Vector3(0, -1, 0), Vector3(0, -1, 0)};

		Projection cm;
		cm.set_perspective(90, 1, 0.01, 10.0);
		Projection correction;
		correction.set_depth_correction(false, true, false);
		cm = correction * cm;

		bool success = tuple_get<1>(*GLES3::MaterialStorage::shaders).version_bind_shader(
			shader_data->version, SkyShaderGLES3::MODE_CUBEMAP);
		if (!success) {
			return;
		}

		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::POSITION,
			p_transform.origin, shader_data->version, SkyShaderGLES3::MODE_CUBEMAP);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
			SkyShaderGLES3::TIME, time, shader_data->version, SkyShaderGLES3::MODE_CUBEMAP);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::PROJECTION,
			cm.columns[2][0], cm.columns[0][0], cm.columns[2][1], cm.columns[1][1],
			shader_data->version, SkyShaderGLES3::MODE_CUBEMAP);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
			SkyShaderGLES3::SKY_ENERGY_MULTIPLIER, p_sky_energy_multiplier, shader_data->version,
			SkyShaderGLES3::MODE_CUBEMAP);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
			SkyShaderGLES3::LUMINANCE_MULTIPLIER, 1.0, shader_data->version,
			SkyShaderGLES3::MODE_CUBEMAP);

		Color fog_color = environment_get_fog_light_color(p_env).srgb_to_linear() *
						  environment_get_fog_light_energy(p_env);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::FOG_ENABLED,
			environment_get_fog_enabled(p_env), shader_data->version, SkyShaderGLES3::MODE_CUBEMAP);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
			SkyShaderGLES3::FOG_AERIAL_PERSPECTIVE, environment_get_fog_aerial_perspective(p_env),
			shader_data->version, SkyShaderGLES3::MODE_CUBEMAP);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
			SkyShaderGLES3::FOG_LIGHT_COLOR, fog_color, shader_data->version,
			SkyShaderGLES3::MODE_CUBEMAP);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
			SkyShaderGLES3::FOG_SUN_SCATTER, environment_get_fog_sun_scatter(p_env),
			shader_data->version, SkyShaderGLES3::MODE_CUBEMAP);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(SkyShaderGLES3::FOG_DENSITY,
			environment_get_fog_density(p_env), shader_data->version, SkyShaderGLES3::MODE_CUBEMAP);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
			SkyShaderGLES3::FOG_SKY_AFFECT, environment_get_fog_sky_affect(p_env),
			shader_data->version, SkyShaderGLES3::MODE_CUBEMAP);
		tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
			SkyShaderGLES3::DIRECTIONAL_LIGHT_COUNT, sky_globals_directional_light_count,
			shader_data->version, SkyShaderGLES3::MODE_CUBEMAP);

		glBindVertexArray(sky_globals_screen_triangle_array);

		glViewport(0, 0, sky->radiance_size, sky->radiance_size);
		glBindFramebuffer(GL_FRAMEBUFFER, sky->radiance_framebuffer);

		scene_state.reset_gl_state();
		scene_state.set_gl_cull_mode(RSE::CULL_MODE_DISABLED);
		scene_state.enable_gl_blend(false);

		for (int i = 0; i < 6; i++) {
			Basis local_view = Basis::looking_at(view_normals[i], view_up[i]);
			tuple_get<1>(*GLES3::MaterialStorage::shaders).version_set_uniform(
				SkyShaderGLES3::ORIENTATION, local_view, shader_data->version,
				SkyShaderGLES3::MODE_CUBEMAP);
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
				GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, sky->raw_radiance, 0);
			glDrawArrays(GL_TRIANGLES, 0, 3);
		}

		if (update_single_frame) {
			for (int i = 0; i < max_processing_layer; i++) {
				GLES3::Effects::filter_radiance(sky->raw_radiance, sky->radiance,
					sky->radiance_framebuffer, sky->radiance_size, sky->mipmap_count, i);
			}
		}
		else {
			GLES3::Effects::filter_radiance(sky->raw_radiance, sky->radiance,
				sky->radiance_framebuffer, sky->radiance_size, sky->mipmap_count,
				0); // Just copy over the first mipmap.
		}
		sky->processing_layer = 1;
		sky->baked_exposure = p_sky_energy_multiplier;
		sky->reflection_dirty = false;
	}
	else {
		if (sky_mode == RSE::SKY_MODE_INCREMENTAL && sky->processing_layer < max_processing_layer) {
			scene_state.reset_gl_state();
			scene_state.set_gl_cull_mode(RSE::CULL_MODE_DISABLED);
			scene_state.enable_gl_blend(false);

			GLES3::Effects::filter_radiance(sky->raw_radiance, sky->radiance,
				sky->radiance_framebuffer, sky->radiance_size, sky->mipmap_count,
				sky->processing_layer);
			sky->processing_layer++;
		}
	}
	glViewport(0, 0, sky->screen_size.x, sky->screen_size.y);
}

Ref<Image> RasterizerSceneGLES3::sky_bake_panorama(
	RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size)
{
	Sky* sky = sky_owner.get_or_null(p_sky);
	ERR_FAIL_NULL_V(sky, Ref<Image>());

	_update_dirty_skys();

	if (sky->radiance == 0) {
		return Ref<Image>();
	}

	GLuint rad_tex = 0;
	glGenTextures(1, &rad_tex);
	glBindTexture(GL_TEXTURE_2D, rad_tex);
	if (GLES3::Config::float_texture_supported) {
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, p_size.width, p_size.height, 0, GL_RGBA,
			GL_FLOAT, nullptr);
		GLES3::Utilities::texture_allocated_data(
			rad_tex, p_size.width * p_size.height * 16, "Temp sky panorama");
	}
	else {
		// Fallback to RGBA8 on devices that don't support rendering to floating point textures.
		// This will look bad, but we have no choice.
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, p_size.width, p_size.height, 0, GL_RGBA,
			GL_UNSIGNED_BYTE, nullptr);
		GLES3::Utilities::texture_allocated_data(
			rad_tex, p_size.width * p_size.height * 4, "Temp sky panorama");
	}

	GLuint rad_fbo = 0;
	glGenFramebuffers(1, &rad_fbo);
	glBindFramebuffer(GL_FRAMEBUFFER, rad_fbo);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rad_tex, 0);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_CUBE_MAP, sky->radiance);
	glViewport(0, 0, p_size.width, p_size.height);

	glClearColor(0.0, 0.0, 0.0, 1.0);
	glClear(GL_COLOR_BUFFER_BIT);

	GLES3::Effects::copy_cube_to_panorama(p_bake_irradiance ? float(sky->mipmap_count) : 0.0);

	glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
	glDeleteFramebuffers(1, &rad_fbo);
	// Create a dummy texture so we can use texture_2d_get.
	RID tex_rid = GLES3::TextureStorage::texture_allocate();
	{
		GLES3::Texture texture;
		texture.width = p_size.width;
		texture.height = p_size.height;
		texture.alloc_width = p_size.width;
		texture.alloc_height = p_size.height;
		texture.format = Image::FORMAT_RGBAF;
		texture.real_format = Image::FORMAT_RGBAF;
		texture.gl_format_cache = GL_RGBA;
		texture.gl_type_cache = GL_FLOAT;
		texture.type = GLES3::Texture::TYPE_2D;
		texture.target = GL_TEXTURE_2D;
		texture.active = true;
		texture.tex_id = rad_tex;
		texture.is_render_target =
			true; // HACK: Prevent TextureStorage from retaining a cached copy of the texture.
		GLES3::TextureStorage::texture_2d_initialize_from_texture(tex_rid, texture);
	}

	Ref<Image> img = GLES3::TextureStorage::texture_2d_get(tex_rid);
	GLES3::Utilities::texture_free_data(rad_tex);

	GLES3::Texture& texture = *GLES3::TextureStorage::get_texture(tex_rid);
	texture.is_render_target = false; // HACK: Avoid an error when freeing the texture.
	texture.tex_id = 0;
	GLES3::TextureStorage::texture_free(tex_rid);

	for (int i = 0; i < p_size.width; i++) {
		for (int j = 0; j < p_size.height; j++) {
			Color c = img->get_pixel(i, j);
			c.r *= p_energy;
			c.g *= p_energy;
			c.b *= p_energy;
			img->set_pixel(i, j, c);
		}
	}
	return img;
}

// ---------------------------------------------------------------------------
// RasterizerSceneGLES3 — Environment & Scene Rendering API
// ---------------------------------------------------------------------------

void RasterizerSceneGLES3::environment_glow_set_use_bicubic_upscale(bool p_enable)
{
	glow_bicubic_upscale = p_enable;
}

void RasterizerSceneGLES3::environment_set_ssr_half_size(bool p_half_size) {}

void RasterizerSceneGLES3::environment_set_ssr_roughness_quality(
	RSE::EnvironmentSSRRoughnessQuality p_quality)
{
}

void RasterizerSceneGLES3::environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality,
	bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
	float p_fadeout_to)
{
	ssao_quality = p_quality;
}

void RasterizerSceneGLES3::environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality,
	bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
	float p_fadeout_to)
{
}

void RasterizerSceneGLES3::environment_set_sdfgi_ray_count(
	RSE::EnvironmentSDFGIRayCount p_ray_count)
{
}

void RasterizerSceneGLES3::environment_set_sdfgi_frames_to_converge(
	RSE::EnvironmentSDFGIFramesToConverge p_frames)
{
}

void RasterizerSceneGLES3::environment_set_sdfgi_frames_to_update_light(
	RSE::EnvironmentSDFGIFramesToUpdateLight p_update)
{
}

void RasterizerSceneGLES3::environment_set_volumetric_fog_volume_size(int p_size, int p_depth) {}

void RasterizerSceneGLES3::environment_set_volumetric_fog_filter_active(bool p_enable) {}

Ref<Image> RasterizerSceneGLES3::environment_bake_panorama(
	RID p_env, bool p_bake_irradiance, const Size2i& p_size)
{
	ERR_FAIL_COND_V(p_env.is_null(), Ref<Image>());

	RSE::EnvironmentBG environment_background = environment_get_background(p_env);

	if (environment_background == RSE::ENV_BG_CAMERA_FEED ||
		environment_background == RSE::ENV_BG_CANVAS ||
		environment_background == RSE::ENV_BG_KEEP) {
		return Ref<Image>(); // Nothing to bake.
	}

	RSE::EnvironmentAmbientSource ambient_source = environment_get_ambient_source(p_env);

	bool use_ambient_light = false;
	bool use_cube_map = false;
	if (ambient_source == RSE::ENV_AMBIENT_SOURCE_BG &&
		(environment_background == RSE::ENV_BG_CLEAR_COLOR ||
			environment_background == RSE::ENV_BG_COLOR)) {
		use_ambient_light = true;
	}
	else {
		use_cube_map = (ambient_source == RSE::ENV_AMBIENT_SOURCE_BG &&
						   environment_background == RSE::ENV_BG_SKY) ||
					   ambient_source == RSE::ENV_AMBIENT_SOURCE_SKY;
		use_ambient_light = use_cube_map || ambient_source == RSE::ENV_AMBIENT_SOURCE_COLOR;
	}

	use_cube_map = use_cube_map || (environment_background == RSE::ENV_BG_SKY &&
									   environment_get_sky(p_env).is_valid());

	Color ambient_color;
	float ambient_color_sky_mix = 0.0;
	if (use_ambient_light) {
		ambient_color_sky_mix = environment_get_ambient_sky_contribution(p_env);
		const float ambient_energy = environment_get_ambient_light_energy(p_env);
		ambient_color = environment_get_ambient_light(p_env);
		ambient_color = ambient_color.srgb_to_linear();
		ambient_color.r *= ambient_energy;
		ambient_color.g *= ambient_energy;
		ambient_color.b *= ambient_energy;
	}

	if (use_cube_map) {
		Ref<Image> panorama = sky_bake_panorama(environment_get_sky(p_env),
			environment_get_bg_energy_multiplier(p_env), p_bake_irradiance, p_size);
		if (use_ambient_light) {
			for (int x = 0; x < p_size.width; x++) {
				for (int y = 0; y < p_size.height; y++) {
					panorama->set_pixel(
						x, y, ambient_color.lerp(panorama->get_pixel(x, y), ambient_color_sky_mix));
				}
			}
		}
		return panorama;
	}
	else {
		const float bg_energy_multiplier = environment_get_bg_energy_multiplier(p_env);
		Color panorama_color = ((environment_background == RSE::ENV_BG_CLEAR_COLOR)
									? GLES3::TextureStorage::get_default_clear_color()
									: environment_get_bg_color(p_env));
		panorama_color = panorama_color.srgb_to_linear();
		panorama_color.r *= bg_energy_multiplier;
		panorama_color.g *= bg_energy_multiplier;
		panorama_color.b *= bg_energy_multiplier;

		if (use_ambient_light) {
			panorama_color = ambient_color.lerp(panorama_color, ambient_color_sky_mix);
		}

		Ref<Image> panorama =
			Image::create_empty(p_size.width, p_size.height, false, Image::FORMAT_RGBAF);
		panorama->fill(panorama_color);
		return panorama;
	}
}

void RasterizerSceneGLES3::positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality)
{
	scene_state.positional_shadow_quality = p_quality;
}

void RasterizerSceneGLES3::directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality)
{
	scene_state.directional_shadow_quality = p_quality;
}

RID RasterizerSceneGLES3::fog_volume_instance_create(RID p_fog_volume) { return RID(); }

void RasterizerSceneGLES3::fog_volume_instance_set_transform(
	RID p_fog_volume_instance, const Transform3D& p_transform)
{
}

void RasterizerSceneGLES3::fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active)
{
}

RID RasterizerSceneGLES3::fog_volume_instance_get_volume(RID p_fog_volume_instance) const
{
	return RID();
}

Vector3 RasterizerSceneGLES3::fog_volume_instance_get_position(RID p_fog_volume_instance) const
{
	return Vector3();
}

RID RasterizerSceneGLES3::voxel_gi_instance_create(RID p_voxel_gi) { return RID(); }

void RasterizerSceneGLES3::voxel_gi_instance_set_transform_to_data(
	RID p_probe, const Transform3D& p_xform)
{
}

bool RasterizerSceneGLES3::voxel_gi_needs_update(RID p_probe) const { return false; }

void RasterizerSceneGLES3::voxel_gi_update(RID p_probe, bool p_update_light_instances,
	const Vector<RID>& p_light_instances,
	const PagedArray<RenderGeometryInstance*>& p_dynamic_objects)
{
}

void RasterizerSceneGLES3::voxel_gi_set_quality(RSE::VoxelGIQuality) {}

uint32_t RasterizerSceneGLES3::_indices_to_primitives(
	RSE::PrimitiveType p_primitive, uint32_t p_indices) const
{
	static const uint32_t divisor[RSE::PRIMITIVE_MAX] = {1, 2, 1, 3, 1};
	static const uint32_t subtractor[RSE::PRIMITIVE_MAX] = {0, 0, 1, 0, 2};
	return (p_indices - subtractor[p_primitive]) / divisor[p_primitive];
}

void RasterizerSceneGLES3::_fill_render_list(RenderListType p_render_list,
	const RenderDataGLES3* p_render_data, PassMode p_pass_mode, bool p_append)
{
	if (p_render_list == RENDER_LIST_OPAQUE) {
		scene_state.used_screen_texture = false;
		scene_state.used_normal_texture = false;
		scene_state.used_depth_texture = false;
		scene_state.used_opaque_stencil = false;
	}

	Plane near_plane;
	if (tuple_get<6>(*p_render_data)) {
		near_plane = Plane(-tuple_get<3>(*p_render_data).basis.get_column(Vector3::AXIS_Z),
			tuple_get<3>(*p_render_data).origin);
		near_plane.d += tuple_get<5>(*p_render_data).get_z_near();
	}
	float z_max =
		tuple_get<5>(*p_render_data).get_z_far() - tuple_get<5>(*p_render_data).get_z_near();

	RenderList* rl = &render_list[p_render_list];

	// Parse any updates on our geometry, updates surface caches and such
	_update_dirty_geometry_instances();

	if (!p_append) {
		rl->clear();
		if (p_render_list == RENDER_LIST_OPAQUE) {
			render_list[RENDER_LIST_ALPHA].clear(); // opaque fills alpha too
		}
	}

	// fill list

	for (int i = 0; i < (int)tuple_get<14>(*p_render_data)->size(); i++) {
		GeometryInstanceGLES3* inst =
			static_cast<GeometryInstanceGLES3*>((*tuple_get<14>(*p_render_data))[i]);

		Vector3 center = inst->transform.origin;
		if (tuple_get<6>(*p_render_data)) {
			if (inst->use_aabb_center) {
				center = inst->transformed_aabb.get_support(-near_plane.normal);
			}
			inst->depth = near_plane.distance_to(center) - inst->sorting_offset;
		}
		else {
			if (inst->use_aabb_center) {
				center = inst->transformed_aabb.position + (inst->transformed_aabb.size * 0.5);
			}
			inst->depth =
				tuple_get<3>(*p_render_data).origin.distance_to(center) - inst->sorting_offset;
		}
		uint32_t depth_layer = CLAMP(int(inst->depth * 16 / z_max), 0, 15);

		uint32_t flags = inst->base_flags; // fill flags if appropriate

		if (inst->non_uniform_scale) {
			flags |= INSTANCE_DATA_FLAGS_NON_UNIFORM_SCALE;
		}

		// Sets the index values for lookup in the shader
		// This has to be done after _setup_lights was called this frame

		if (p_pass_mode == PASS_MODE_COLOR) {
			inst->light_passes.clear();
			inst->spot_light_gl_cache.clear();
			inst->omni_light_gl_cache.clear();
			inst->area_light_gl_cache.clear();
			inst->reflection_probes_local_transform_cache.clear();
			inst->reflection_probe_rid_cache.clear();
			uint64_t current_frame = RendererCompositor::get_frame_number();

			if (inst->paired_omni_light_count) {
				for (uint32_t j = 0; j < inst->paired_omni_light_count; j++) {
					RID light_instance = inst->paired_omni_lights[j];
					if (GLES3::LightStorage::light_instance_get_render_pass(light_instance) !=
						current_frame) {
						continue;
					}
					RID light = GLES3::LightStorage::light_instance_get_base_light(light_instance);
					int32_t shadow_id = GLES3::LightStorage::light_instance_get_shadow_id(light_instance);

					if (GLES3::LightStorage::light_has_shadow(light) && shadow_id >= 0) {
						GeometryInstanceGLES3::LightPass pass = {{GLES3::LightStorage::light_instance_get_gl_id(light_instance), shadow_id}, {light_instance, true}};
						inst->light_passes.push_back(pass);
					}
					else {
						// Lights without shadow can all go in base pass.
						inst->omni_light_gl_cache.push_back(
							(uint32_t)GLES3::LightStorage::light_instance_get_gl_id(light_instance));
					}
				}
			}

			if (inst->paired_spot_light_count) {
				for (uint32_t j = 0; j < inst->paired_spot_light_count; j++) {
					RID light_instance = inst->paired_spot_lights[j];
					if (GLES3::LightStorage::light_instance_get_render_pass(light_instance) !=
						current_frame) {
						continue;
					}
					RID light = GLES3::LightStorage::light_instance_get_base_light(light_instance);
					int32_t shadow_id = GLES3::LightStorage::light_instance_get_shadow_id(light_instance);

					if (GLES3::LightStorage::light_has_shadow(light) && shadow_id >= 0) {
						GeometryInstanceGLES3::LightPass pass = {{GLES3::LightStorage::light_instance_get_gl_id(light_instance), shadow_id}, {light_instance, false}};
						inst->light_passes.push_back(pass);
					}
					else {
						// Lights without shadow can all go in base pass.
						inst->spot_light_gl_cache.push_back(
							(uint32_t)GLES3::LightStorage::light_instance_get_gl_id(light_instance));
					}
				}
			}

			if (inst->paired_area_light_count) {
				for (uint32_t j = 0; j < inst->paired_area_light_count; j++) {
					RID light_instance = inst->paired_area_lights[j];
					if (GLES3::LightStorage::light_instance_get_render_pass(light_instance) !=
						current_frame) {
						continue;
					}
					RID light = GLES3::LightStorage::light_instance_get_base_light(light_instance);

					if (GLES3::LightStorage::light_has_shadow(light)) {
						ERR_FAIL_MSG(
							"AreaLights don't support shadows in the Compatibility renderer.");
					}
					else {
						// Lights without shadow can all go in base pass.
						inst->area_light_gl_cache.push_back(
							(uint32_t)GLES3::LightStorage::light_instance_get_gl_id(light_instance));
					}
				}
			}

			if (tuple_get<20>(*p_render_data).is_null() &&
				inst->paired_reflection_probes.size() > 0) {
				// Do not include if we're rendering reflection probes.
				// We only support two probes for now and we handle them first come, first serve.
				// This should be improved one day, at minimum the list should be sorted by
				// priority.

				for (uint32_t pi = 0; pi < inst->paired_reflection_probes.size(); pi++) {
					RID probe_instance = inst->paired_reflection_probes[pi];
					RID atlas = GLES3::LightStorage::reflection_probe_instance_get_atlas(probe_instance);
					RID probe = GLES3::LightStorage::reflection_probe_instance_get_probe(probe_instance);
					uint32_t reflection_mask =
						GLES3::LightStorage::reflection_probe_get_reflection_mask(probe);
					if (atlas.is_valid() && (inst->layer_mask & reflection_mask)) {
						Transform3D local_matrix =
							tuple_get<4>(*p_render_data) *
							GLES3::LightStorage::reflection_probe_instance_get_transform(probe_instance);
						inst->reflection_probes_local_transform_cache.push_back(
							local_matrix.affine_inverse());
						inst->reflection_probe_rid_cache.push_back(probe_instance);
					}
				}
			}
		}

		inst->flags_cache = flags;

		GeometryInstanceSurface* surf = inst->surface_caches;

		float lod_distance = 0.0;

		if (tuple_get<6>(*p_render_data)) {
			lod_distance = 1.0;
		}
		else {
			Vector3 aabb_min = inst->transformed_aabb.position;
			Vector3 aabb_max = inst->transformed_aabb.position + inst->transformed_aabb.size;
			Vector3 camera_position = tuple_get<8>(*p_render_data).origin;
			Vector3 surface_distance = Vector3(0.0, 0.0, 0.0)
										   .max(aabb_min - camera_position)
										   .max(camera_position - aabb_max);

			lod_distance = surface_distance.length();
		}

		while (surf) {
			// LOD

			if (tuple_get<23>(*p_render_data) > 0.0 &&
				GLES3::MeshStorage::mesh_surface_has_lod(surf->surface)) {
				uint32_t indices = 0;
				surf->lod_index = GLES3::MeshStorage::mesh_surface_get_lod(surf->surface,
					inst->lod_model_scale * inst->lod_bias,
					lod_distance * tuple_get<22>(*p_render_data),
					tuple_get<23>(*p_render_data), indices);
				surf->index_count = indices;

				if (tuple_get<30>(*p_render_data)) {
					indices = _indices_to_primitives(surf->primitive, indices);
					if (p_render_list == RENDER_LIST_OPAQUE) { // opaque
						(*tuple_get<30>(*p_render_data))[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += indices;
					}
					else if (p_render_list == RENDER_LIST_SECONDARY) { // shadow
						(*tuple_get<30>(*p_render_data))[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += indices;
					}
				}

			}
			else {
				surf->lod_index = 0;

				if (tuple_get<30>(*p_render_data)) {
					uint32_t to_draw =
						GLES3::MeshStorage::mesh_surface_get_vertices_drawn_count(surf->surface);
					to_draw = _indices_to_primitives(surf->primitive, to_draw);
					to_draw *= inst->instance_count > 0 ? inst->instance_count : 1;
					if (p_render_list == RENDER_LIST_OPAQUE) { // opaque
						(*tuple_get<30>(*p_render_data))[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += to_draw;
					}
					else if (p_render_list == RENDER_LIST_SECONDARY) { // shadow
						(*tuple_get<30>(*p_render_data))[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += to_draw;
					}
				}
			}

			// ADD Element
			if (p_pass_mode == PASS_MODE_COLOR) {
#ifdef DEBUG_ENABLED
				bool force_alpha =
					unlikely(get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW);
#else
				bool force_alpha = false;
#endif
				if (!force_alpha &&
					(surf->flags & (GeometryInstanceSurface::FLAG_PASS_DEPTH |
									   GeometryInstanceSurface::FLAG_PASS_OPAQUE))) {
					rl->add_element(surf);
				}
				if (force_alpha || (surf->flags & GeometryInstanceSurface::FLAG_PASS_ALPHA)) {
					render_list[RENDER_LIST_ALPHA].add_element(surf);
				}

				if (surf->flags & GeometryInstanceSurface::FLAG_USES_SCREEN_TEXTURE) {
					scene_state.used_screen_texture = true;
				}
				if (surf->flags & GeometryInstanceSurface::FLAG_USES_NORMAL_TEXTURE) {
					scene_state.used_normal_texture = true;
				}
				if (surf->flags & GeometryInstanceSurface::FLAG_USES_DEPTH_TEXTURE) {
					scene_state.used_depth_texture = true;
				}
				if ((surf->flags & GeometryInstanceSurface::FLAG_USES_STENCIL) && !force_alpha &&
					(surf->flags & (GeometryInstanceSurface::FLAG_PASS_DEPTH |
									   GeometryInstanceSurface::FLAG_PASS_OPAQUE))) {
					scene_state.used_opaque_stencil = true;
				}

			}
			else if (p_pass_mode == PASS_MODE_SHADOW) {
				if (surf->flags & GeometryInstanceSurface::FLAG_PASS_SHADOW) {
					rl->add_element(surf);
				}
			}
			else if (p_pass_mode == PASS_MODE_MATERIAL) {
				if (surf->flags & (GeometryInstanceSurface::FLAG_PASS_DEPTH |
									  GeometryInstanceSurface::FLAG_PASS_OPAQUE |
									  GeometryInstanceSurface::FLAG_PASS_ALPHA)) {
					rl->add_element(surf);
				}
			}
			else {
				if (surf->flags & (GeometryInstanceSurface::FLAG_PASS_DEPTH |
									  GeometryInstanceSurface::FLAG_PASS_OPAQUE)) {
					rl->add_element(surf);
				}
			}

			surf->set_sort_depth_layer(depth_layer);
			surf->finished_base_pass = false;
			surf->light_pass_index = 0;

			surf = surf->next;
		}
	}
}

void RasterizerSceneGLES3::_update_scene_ubo(
	GLuint& p_ubo_buffer, GLuint p_index, uint32_t p_size, const void* p_source_data, String p_name)
{
	if (p_ubo_buffer == 0) {
		glGenBuffers(1, &p_ubo_buffer);
		glBindBufferBase(GL_UNIFORM_BUFFER, p_index, p_ubo_buffer);
		GLES3::Utilities::buffer_allocate_data(
			GL_UNIFORM_BUFFER, p_ubo_buffer, p_size, p_source_data, GL_STREAM_DRAW, p_name);
	}
	else {
		glBindBufferBase(GL_UNIFORM_BUFFER, p_index, p_ubo_buffer);
		glBufferData(GL_UNIFORM_BUFFER, p_size, p_source_data, GL_STREAM_DRAW);
	}

	glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

// Needs to be called after _setup_lights so that directional_light_count is accurate.
void RasterizerSceneGLES3::_setup_environment(const RenderDataGLES3* p_render_data, bool p_no_fog,
	const Size2i& p_screen_size, bool p_flip_y, const Color& p_default_bg_color,
	bool p_pancake_shadows, float p_shadow_bias)
{
	Projection correction;
	correction.set_depth_correction(p_flip_y, true, false);
	Projection projection = correction * tuple_get<5>(*p_render_data);
	// store camera into ubo
	GLES3::MaterialStorage::store_camera(projection, scene_state.data.projection_matrix);
	GLES3::MaterialStorage::store_camera(
		projection.inverse(), scene_state.data.inv_projection_matrix);
	GLES3::MaterialStorage::store_transform(
		tuple_get<3>(*p_render_data), scene_state.data.inv_view_matrix);
	GLES3::MaterialStorage::store_transform(
		tuple_get<4>(*p_render_data), scene_state.data.view_matrix);
	GLES3::MaterialStorage::store_transform(
		tuple_get<8>(*p_render_data), scene_state.data.main_cam_inv_view_matrix);
	scene_state.data.camera_visible_layers = tuple_get<7>(*p_render_data);

	if (tuple_get<9>(*p_render_data) > 1) {
		for (uint32_t v = 0; v < tuple_get<9>(*p_render_data); v++) {
			projection = correction * tuple_get<11>(*p_render_data)[v];
			GLES3::MaterialStorage::store_camera(
				projection, scene_state.multiview_data.projection_matrix_view[v]);
			GLES3::MaterialStorage::store_camera(
				projection.inverse(), scene_state.multiview_data.inv_projection_matrix_view[v]);

			scene_state.multiview_data.eye_offset[v][0] = tuple_get<10>(*p_render_data)[v].x;
			scene_state.multiview_data.eye_offset[v][1] = tuple_get<10>(*p_render_data)[v].y;
			scene_state.multiview_data.eye_offset[v][2] = tuple_get<10>(*p_render_data)[v].z;
			scene_state.multiview_data.eye_offset[v][3] = 0.0;
		}
	}

	// Only render the lights without shadows in the base pass.
	scene_state.data.directional_light_count =
		tuple_get<24>(*p_render_data) - tuple_get<25>(*p_render_data);

	// Lights with shadows still need to be applied to fog sun scatter.
	scene_state.data.directional_shadow_count = tuple_get<25>(*p_render_data);

	scene_state.data.z_far = tuple_get<13>(*p_render_data);
	scene_state.data.z_near = tuple_get<12>(*p_render_data);

	scene_state.data.viewport_size[0] = p_screen_size.x;
	scene_state.data.viewport_size[1] = p_screen_size.y;

	Size2 screen_pixel_size = Vector2(1.0, 1.0) / Size2(p_screen_size);
	scene_state.data.screen_pixel_size[0] = screen_pixel_size.x;
	scene_state.data.screen_pixel_size[1] = screen_pixel_size.y;

	scene_state.data.luminance_multiplier = tuple_get<29>(*p_render_data);

	scene_state.data.shadow_bias = p_shadow_bias;
	scene_state.data.pancake_shadows = p_pancake_shadows;

	// time global variables
	scene_state.data.time = time;

	if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_UNSHADED) {
		scene_state.data.use_ambient_light = true;
		scene_state.data.ambient_light_color_energy[0] = 1;
		scene_state.data.ambient_light_color_energy[1] = 1;
		scene_state.data.ambient_light_color_energy[2] = 1;
		scene_state.data.ambient_light_color_energy[3] = 1.0;
		scene_state.data.use_ambient_cubemap = false;
		scene_state.data.use_reflection_cubemap = false;
	}
	else if (is_environment(tuple_get<17>(*p_render_data))) {
		RSE::EnvironmentBG env_bg = environment_get_background(tuple_get<17>(*p_render_data));
		RSE::EnvironmentAmbientSource ambient_src =
			environment_get_ambient_source(tuple_get<17>(*p_render_data));

		float bg_energy_multiplier =
			environment_get_bg_energy_multiplier(tuple_get<17>(*p_render_data));

		scene_state.data.ambient_light_color_energy[3] = bg_energy_multiplier;

		scene_state.data.ambient_color_sky_mix =
			environment_get_ambient_sky_contribution(tuple_get<17>(*p_render_data));

		// ambient
		if (ambient_src == RSE::ENV_AMBIENT_SOURCE_BG &&
			(env_bg == RSE::ENV_BG_CLEAR_COLOR || env_bg == RSE::ENV_BG_COLOR)) {
			Color color = env_bg == RSE::ENV_BG_CLEAR_COLOR
							  ? p_default_bg_color
							  : environment_get_bg_color(tuple_get<17>(*p_render_data));
			color = color.srgb_to_linear();

			scene_state.data.ambient_light_color_energy[0] = color.r * bg_energy_multiplier;
			scene_state.data.ambient_light_color_energy[1] = color.g * bg_energy_multiplier;
			scene_state.data.ambient_light_color_energy[2] = color.b * bg_energy_multiplier;
			scene_state.data.use_ambient_light = true;
			scene_state.data.use_ambient_cubemap = false;
		}
		else {
			float energy = environment_get_ambient_light_energy(tuple_get<17>(*p_render_data));
			Color color = environment_get_ambient_light(tuple_get<17>(*p_render_data));
			color = color.srgb_to_linear();
			scene_state.data.ambient_light_color_energy[0] = color.r * energy;
			scene_state.data.ambient_light_color_energy[1] = color.g * energy;
			scene_state.data.ambient_light_color_energy[2] = color.b * energy;

			Basis sky_transform = environment_get_sky_orientation(tuple_get<17>(*p_render_data));
			sky_transform = sky_transform.inverse() * tuple_get<3>(*p_render_data).basis;
			GLES3::MaterialStorage::store_transform_3x3(
				sky_transform, scene_state.data.radiance_inverse_xform);
			scene_state.data.use_ambient_cubemap =
				(ambient_src == RSE::ENV_AMBIENT_SOURCE_BG && env_bg == RSE::ENV_BG_SKY) ||
				ambient_src == RSE::ENV_AMBIENT_SOURCE_SKY;
			scene_state.data.use_ambient_light = scene_state.data.use_ambient_cubemap ||
												 ambient_src == RSE::ENV_AMBIENT_SOURCE_COLOR;
		}

		// specular
		RSE::EnvironmentReflectionSource ref_src =
			environment_get_reflection_source(tuple_get<17>(*p_render_data));
		if ((ref_src == RSE::ENV_REFLECTION_SOURCE_BG && env_bg == RSE::ENV_BG_SKY) ||
			ref_src == RSE::ENV_REFLECTION_SOURCE_SKY) {
			scene_state.data.use_reflection_cubemap = true;
		}
		else {
			scene_state.data.use_reflection_cubemap = false;
		}

		scene_state.data.fog_enabled = environment_get_fog_enabled(tuple_get<17>(*p_render_data));
		scene_state.data.fog_mode = environment_get_fog_mode(tuple_get<17>(*p_render_data));
		scene_state.data.fog_density = environment_get_fog_density(tuple_get<17>(*p_render_data));
		scene_state.data.fog_height = environment_get_fog_height(tuple_get<17>(*p_render_data));
		scene_state.data.fog_depth_curve =
			environment_get_fog_depth_curve(tuple_get<17>(*p_render_data));
		scene_state.data.fog_depth_end =
			environment_get_fog_depth_end(tuple_get<17>(*p_render_data)) > 0.0
				? environment_get_fog_depth_end(tuple_get<17>(*p_render_data))
				: scene_state.data.z_far;
		scene_state.data.fog_depth_begin =
			MIN(environment_get_fog_depth_begin(tuple_get<17>(*p_render_data)),
				scene_state.data.fog_depth_end - 0.001);
		scene_state.data.fog_height_density =
			environment_get_fog_height_density(tuple_get<17>(*p_render_data));
		scene_state.data.fog_aerial_perspective =
			environment_get_fog_aerial_perspective(tuple_get<17>(*p_render_data));

		Color fog_color =
			environment_get_fog_light_color(tuple_get<17>(*p_render_data)).srgb_to_linear();
		float fog_energy = environment_get_fog_light_energy(tuple_get<17>(*p_render_data));

		scene_state.data.fog_light_color[0] = fog_color.r * fog_energy;
		scene_state.data.fog_light_color[1] = fog_color.g * fog_energy;
		scene_state.data.fog_light_color[2] = fog_color.b * fog_energy;

		scene_state.data.fog_sun_scatter =
			environment_get_fog_sun_scatter(tuple_get<17>(*p_render_data));

	}
	else {
		bool interior_probe = false;
		if (tuple_get<20>(*p_render_data).is_valid()) {
			RID probe_rid =
				GLES3::LightStorage::reflection_probe_instance_get_probe(tuple_get<20>(*p_render_data));
			GLES3::ReflectionProbe* rp = GLES3::LightStorage::get_reflection_probe(probe_rid);
			interior_probe = rp && rp->interior;
		}
		if (!interior_probe) {
			scene_state.data.use_ambient_light = true;
			Color clear_color = p_default_bg_color.srgb_to_linear();
			scene_state.data.ambient_light_color_energy[0] = clear_color.r;
			scene_state.data.ambient_light_color_energy[1] = clear_color.g;
			scene_state.data.ambient_light_color_energy[2] = clear_color.b;
			scene_state.data.ambient_light_color_energy[3] = 1.0f;
		}
		else {
			scene_state.data.use_ambient_light = false;
			scene_state.data.ambient_light_color_energy[0] = 0.0f;
			scene_state.data.ambient_light_color_energy[1] = 0.0f;
			scene_state.data.ambient_light_color_energy[2] = 0.0f;
			scene_state.data.ambient_light_color_energy[3] = 0.0f;
		}
		scene_state.data.use_ambient_cubemap = false;
		scene_state.data.use_reflection_cubemap = false;
		scene_state.data.fog_enabled = false;
	}

	if (tuple_get<18>(*p_render_data).is_valid()) {
		scene_state.data.emissive_exposure_normalization =
			RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
				tuple_get<18>(*p_render_data));
		scene_state.data.IBL_exposure_normalization = 1.0;
		if (is_environment(tuple_get<17>(*p_render_data))) {
			RID sky_rid = environment_get_sky(tuple_get<17>(*p_render_data));
			if (sky_rid.is_valid()) {
				float current_exposure =
					RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
						tuple_get<18>(*p_render_data)) *
					environment_get_bg_intensity(tuple_get<17>(*p_render_data));
				scene_state.data.IBL_exposure_normalization =
					current_exposure / MAX(0.001, sky_get_baked_exposure(sky_rid));
			}
		}
	}
	else if (scene_state.data.emissive_exposure_normalization > 0.0) {
		// This branch is triggered when using render_material().
		// Emissive is set outside the function, so don't set it.
		// IBL isn't used don't set it.
	}
	else {
		scene_state.data.emissive_exposure_normalization = 1.0;
		scene_state.data.IBL_exposure_normalization = 1.0;
	}

	_update_scene_ubo(scene_state.ubo_buffer, SCENE_DATA_UNIFORM_LOCATION, sizeof(SceneState::UBO),
		&scene_state.data, "Scene state UBO");
	if (tuple_get<9>(*p_render_data) > 1) {
		_update_scene_ubo(scene_state.multiview_buffer, SCENE_MULTIVIEW_UNIFORM_LOCATION,
			sizeof(SceneState::MultiviewUBO), &scene_state.multiview_data, "Multiview UBO");
	}

	if (scene_state.prev_data_state != 0) {
		void* source_data =
			scene_state.prev_data_state == 1 ? &scene_state.data : &scene_state.prev_data;
		_update_scene_ubo(scene_state.prev_ubo_buffer, SCENE_PREV_DATA_UNIFORM_LOCATION,
			sizeof(SceneState::UBO), source_data, "Previous scene state UBO");

		if (tuple_get<9>(*p_render_data) > 1) {
			source_data = scene_state.prev_data_state == 1 ? &scene_state.multiview_data
														   : &scene_state.prev_multiview_data;
			_update_scene_ubo(scene_state.prev_multiview_buffer,
				SCENE_PREV_MULTIVIEW_UNIFORM_LOCATION, sizeof(SceneState::MultiviewUBO),
				source_data, "Previous multiview UBO");
		}
	}
}

// Puts lights into Uniform Buffers. Needs to be called before _fill_list as this caches the index
// of each light in the Uniform Buffer
void RasterizerSceneGLES3::_setup_lights(const RenderDataGLES3* p_render_data, bool p_using_shadows,
	uint32_t& r_directional_light_count, uint32_t& r_omni_light_count, uint32_t& r_spot_light_count,
	uint32_t& r_area_light_count, uint32_t& r_directional_shadow_count)
{
	const Transform3D inverse_transform = tuple_get<4>(*p_render_data);

	const PagedArray<RID>& lights = *tuple_get<15>(*p_render_data);

	r_directional_light_count = 0;
	r_omni_light_count = 0;
	r_spot_light_count = 0;
	r_area_light_count = 0;
	r_directional_shadow_count = 0;

	int num_lights = lights.size();

	for (int i = 0; i < num_lights; i++) {
		GLES3::LightInstance* li =
			GLES3::LightStorage::get_light_instance(lights[i]);
		if (!li) {
			continue;
		}
		RID base = li->light;

		ERR_CONTINUE(base.is_null());

		RSE::LightType type = GLES3::LightStorage::light_get_type(base);
		switch (type) {
		case RSE::LIGHT_DIRECTIONAL: {
			if (r_directional_light_count >= RendererSceneRender::MAX_DIRECTIONAL_LIGHTS ||
				GLES3::LightStorage::light_directional_get_sky_mode(base) ==
					RSE::LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY) {
				continue;
			}

			// If a DirectionalLight has shadows, we will add it to the end of the array and work
			// in.
			bool has_shadow = GLES3::LightStorage::light_has_shadow(base);

			int index = r_directional_light_count - r_directional_shadow_count;

			if (has_shadow) {
				// Lights with shadow are incremented from the end of the array.
				index = MAX_DIRECTIONAL_LIGHTS - 1 - r_directional_shadow_count;
			}
			DirectionalLightData& light_data = scene_state.directional_lights[index];

			Transform3D light_transform = li->transform;

			Vector3 direction =
				inverse_transform.basis.xform(light_transform.basis.xform(Vector3(0, 0, 1)))
					.normalized();

			light_data.direction[0] = direction.x;
			light_data.direction[1] = direction.y;
			light_data.direction[2] = direction.z;

			light_data.bake_mode = GLES3::LightStorage::light_get_bake_mode(base);

			float sign = GLES3::LightStorage::light_is_negative(base) ? -1 : 1;

			light_data.energy =
				sign * GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_ENERGY);

			if (is_using_physical_light_units()) {
				light_data.energy *=
					GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_INTENSITY);
			}
			else {
				light_data.energy *= Math::PI;
			}

			if (tuple_get<18>(*p_render_data).is_valid()) {
				light_data.energy *=
					RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
						tuple_get<18>(*p_render_data));
			}

			Color linear_col = GLES3::LightStorage::light_get_color(base).srgb_to_linear();
			light_data.color[0] = linear_col.r;
			light_data.color[1] = linear_col.g;
			light_data.color[2] = linear_col.b;

			float size = GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SIZE);
			light_data.size = 1.0 - Math::cos(Math::deg_to_rad(size)); // angle to cosine offset

			light_data.specular = GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SPECULAR);

			light_data.mask = GLES3::LightStorage::light_get_cull_mask(base);

			light_data.shadow_opacity =
				(p_using_shadows && GLES3::LightStorage::light_has_shadow(base))
					? GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_OPACITY)
					: 0.0;

			if (has_shadow) {
				DirectionalShadowData& shadow_data =
					scene_state.directional_shadows[MAX_DIRECTIONAL_LIGHTS - 1 -
													r_directional_shadow_count];

				RSE::LightDirectionalShadowMode shadow_mode =
					GLES3::LightStorage::light_directional_get_shadow_mode(base);

				int limit =
					shadow_mode == RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL
						? 0
						: (shadow_mode == RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS ? 1 : 3);

				shadow_data.shadow_atlas_pixel_size =
					1.0 / GLES3::LightStorage::directional_shadow_get_size();

				shadow_data.blend_splits =
					uint32_t((shadow_mode != RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL) &&
							 GLES3::LightStorage::light_directional_get_blend_splits(base));
				for (int j = 0; j < 4; j++) {
					Rect2 atlas_rect = tuple_get<7>(li->shadow_transform[j]);
					Projection correction;
					correction.set_depth_correction(false, true, false);
					Projection matrix = correction * tuple_get<0>(li->shadow_transform[j]);
					float split = tuple_get<3>(li->shadow_transform[MIN(limit, j)]);

					Projection bias;
					bias.set_light_bias();
					Projection rectm;
					rectm.set_light_atlas_rect(atlas_rect);

					Transform3D modelview =
						(inverse_transform * tuple_get<1>(li->shadow_transform[j])).inverse();

					shadow_data.direction[0] = light_data.direction[0];
					shadow_data.direction[1] = light_data.direction[1];
					shadow_data.direction[2] = light_data.direction[2];

					Projection shadow_mtx = rectm * bias * matrix * modelview;
					shadow_data.shadow_split_offsets[j] = split;
					shadow_data.shadow_normal_bias[j] =
						GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS) *
						tuple_get<5>(li->shadow_transform[j]);
					GLES3::MaterialStorage::store_camera(
						shadow_mtx, shadow_data.shadow_matrices[j]);
				}
				float fade_start =
					GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_FADE_START);
				shadow_data.fade_from =
					-shadow_data.shadow_split_offsets[3] * MIN(fade_start, 0.999);
				shadow_data.fade_to = -shadow_data.shadow_split_offsets[3];

				r_directional_shadow_count++;
			}

			r_directional_light_count++;
		} break;
		case RSE::LIGHT_OMNI: {
			if (r_omni_light_count >= (uint32_t)GLES3::Config::max_renderable_lights) {
				continue;
			}

			const real_t distance =
				tuple_get<3>(*p_render_data).origin.distance_to(li->transform.origin);

			if (GLES3::LightStorage::light_is_distance_fade_enabled(li->light)) {
				const float fade_begin = GLES3::LightStorage::light_get_distance_fade_begin(li->light);
				const float fade_length = GLES3::LightStorage::light_get_distance_fade_length(li->light);

				if (distance > fade_begin) {
					if (distance > fade_begin + fade_length) {
						// Out of range, don't draw this light to improve performance.
						continue;
					}
				}
			}

			scene_state.omni_light_sort[r_omni_light_count].instance = li;
			scene_state.omni_light_sort[r_omni_light_count].depth = distance;
			r_omni_light_count++;
		} break;
		case RSE::LIGHT_SPOT: {
			if (r_spot_light_count >= (uint32_t)GLES3::Config::max_renderable_lights) {
				continue;
			}

			const real_t distance =
				tuple_get<3>(*p_render_data).origin.distance_to(li->transform.origin);

			if (GLES3::LightStorage::light_is_distance_fade_enabled(li->light)) {
				const float fade_begin = GLES3::LightStorage::light_get_distance_fade_begin(li->light);
				const float fade_length = GLES3::LightStorage::light_get_distance_fade_length(li->light);

				if (distance > fade_begin) {
					if (distance > fade_begin + fade_length) {
						// Out of range, don't draw this light to improve performance.
						continue;
					}
				}
			}

			scene_state.spot_light_sort[r_spot_light_count].instance = li;
			scene_state.spot_light_sort[r_spot_light_count].depth = distance;
			r_spot_light_count++;
		} break;
		case RSE::LIGHT_AREA: {
			if (r_area_light_count >= (uint32_t)GLES3::Config::max_renderable_lights) {
				continue;
			}

			const real_t distance =
				tuple_get<3>(*p_render_data).origin.distance_to(li->transform.origin);

			if (GLES3::LightStorage::light_is_distance_fade_enabled(li->light)) {
				const float fade_begin = GLES3::LightStorage::light_get_distance_fade_begin(li->light);
				const float fade_length = GLES3::LightStorage::light_get_distance_fade_length(li->light);

				if (distance > fade_begin) {
					if (distance > fade_begin + fade_length) {
						// Out of range, don't draw this light to improve performance.
						continue;
					}
				}
			}

			scene_state.area_light_sort[r_area_light_count].instance = li;
			scene_state.area_light_sort[r_area_light_count].depth = distance;
			r_area_light_count++;
		} break;
		}

		li->last_pass = RendererCompositor::get_frame_number();
	}

	if (r_omni_light_count) {
		SortArray<InstanceSort<GLES3::LightInstance>> sorter;
		sorter.sort(scene_state.omni_light_sort, r_omni_light_count);
	}

	if (r_spot_light_count) {
		SortArray<InstanceSort<GLES3::LightInstance>> sorter;
		sorter.sort(scene_state.spot_light_sort, r_spot_light_count);
	}

	if (r_area_light_count) {
		SortArray<InstanceSort<GLES3::LightInstance>> sorter;
		sorter.sort(scene_state.area_light_sort, r_area_light_count);
	}

	int num_positional_shadows = 0;

	for (uint32_t i = 0; i < (r_omni_light_count + r_spot_light_count + r_area_light_count); i++) {
		uint32_t index;
		LightData* light_data_ptr;
		RSE::LightType type;
		GLES3::LightInstance* li;
		real_t distance;

		if (i < r_omni_light_count) {
			index = i;
			light_data_ptr = &scene_state.omni_lights[index];
			type = RSE::LIGHT_OMNI;
			li = scene_state.omni_light_sort[index].instance;
			distance = scene_state.omni_light_sort[index].depth;
		}
		else if (i < r_omni_light_count + r_spot_light_count) {
			index = i - r_omni_light_count;
			light_data_ptr = &scene_state.spot_lights[index];
			type = RSE::LIGHT_SPOT;
			li = scene_state.spot_light_sort[index].instance;
			distance = scene_state.spot_light_sort[index].depth;
		}
		else { // area light
			index = i - r_omni_light_count - r_spot_light_count;
			light_data_ptr = &scene_state.area_lights[index];
			type = RSE::LIGHT_AREA;
			li = scene_state.area_light_sort[index].instance;
			distance = scene_state.area_light_sort[index].depth;
		}
		LightData& light_data = *light_data_ptr;
		GLES3::Light* light = GLES3::LightStorage::get_light(li->light);
		ERR_FAIL_NULL(light);

		RID base = li->light;

		li->gl_id = index;

		Transform3D light_transform = li->transform;
		Vector3 pos = inverse_transform.xform(light_transform.origin);
		Vector2 area_size = light->area_size;

		light_data.position[0] = pos.x;
		light_data.position[1] = pos.y;
		light_data.position[2] = pos.z;

		light_data.bake_mode = GLES3::LightStorage::light_get_bake_mode(base);

		float radius = MAX(0.001, GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE));
		light_data.inv_radius = 1.0 / radius;

		Vector3 direction =
			inverse_transform.basis.xform(light_transform.basis.xform(Vector3(0, 0, -1)))
				.normalized();

		light_data.direction[0] = direction.x;
		light_data.direction[1] = direction.y;
		light_data.direction[2] = direction.z;

		float size = GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SIZE);

		light_data.size = size;

		float sign = GLES3::LightStorage::light_is_negative(base) ? -1 : 1;
		Color linear_col = GLES3::LightStorage::light_get_color(base).srgb_to_linear();

		// Reuse fade begin, fade length and distance for shadow LOD determination later.
		float fade_begin = 0.0;
		float fade_shadow = 0.0;
		float fade_length = 0.0;

		float fade = 1.0;
		float shadow_opacity_fade = 1.0;

		if (GLES3::LightStorage::light_is_distance_fade_enabled(base)) {
			fade_begin = GLES3::LightStorage::light_get_distance_fade_begin(base);
			fade_shadow = GLES3::LightStorage::light_get_distance_fade_shadow(base);
			fade_length = GLES3::LightStorage::light_get_distance_fade_length(base);

			if (distance > fade_begin) {
				// Use `smoothstep()` to make opacity changes more gradual and less noticeable to
				// the player.
				fade =
					Math::smoothstep(0.0f, 1.0f, 1.0f - float(distance - fade_begin) / fade_length);
			}
			if (distance > fade_shadow) {
				shadow_opacity_fade = Math::smoothstep(
					0.0f, 1.0f, 1.0f - float(distance - fade_shadow) / fade_length);
			}
		}

		float energy = sign * GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_ENERGY) * fade;

		if (is_using_physical_light_units()) {
			energy *= GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_INTENSITY);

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

		if (tuple_get<18>(*p_render_data).is_valid()) {
			energy *= RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
				tuple_get<18>(*p_render_data));
		}

		light_data.color[0] = linear_col.r * energy;
		light_data.color[1] = linear_col.g * energy;
		light_data.color[2] = linear_col.b * energy;

		light_data.attenuation = GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_ATTENUATION);

		light_data.inv_spot_attenuation =
			1.0f / GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SPOT_ATTENUATION);

		float spot_angle = GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SPOT_ANGLE);
		light_data.cos_spot_angle = Math::cos(Math::deg_to_rad(spot_angle));

		light_data.specular_amount =
			GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SPECULAR) * 2.0;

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
				1.0f / (radius + area_size.length() / 2.0f); // center range

			if (light->area_normalize_energy) {
				// normalization to make larger lights output same amount of light as smaller lights
				// with same energy
				float surface_area = area_size.x * area_size.y;
				light_data.color[0] /= surface_area;
				light_data.color[1] /= surface_area;
				light_data.color[2] /= surface_area;
			}
		}

		// Setup shadows
		const bool needs_shadow = p_using_shadows &&
								  GLES3::LightStorage::owns_shadow_atlas(tuple_get<19>(*p_render_data)) &&
								  GLES3::LightStorage::shadow_atlas_owns_light_instance(
									  tuple_get<19>(*p_render_data), li->self) &&
								  GLES3::LightStorage::light_has_shadow(base);

		bool in_shadow_range = true;
		if (needs_shadow && GLES3::LightStorage::light_is_distance_fade_enabled(base)) {
			if (distance > fade_shadow + fade_length) {
				// Out of range, don't draw shadows to improve performance.
				in_shadow_range = false;
			}
		}

		// Fill in the shadow information.
		if (needs_shadow && in_shadow_range) {
			if (num_positional_shadows >= GLES3::Config::max_renderable_lights) {
				continue;
			}
			ShadowData& shadow_data = scene_state.positional_shadows[num_positional_shadows];
			li->shadow_id = num_positional_shadows;
			num_positional_shadows++;

			light_data.shadow_opacity =
				GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_OPACITY) *
				shadow_opacity_fade;

			float shadow_texel_size = GLES3::LightStorage::light_instance_get_shadow_texel_size(
				li->self, tuple_get<19>(*p_render_data));
			shadow_data.shadow_atlas_pixel_size = shadow_texel_size;
			shadow_data.shadow_normal_bias =
				GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_NORMAL_BIAS) *
				shadow_texel_size * 10.0;

			shadow_data.light_position[0] = light_data.position[0];
			shadow_data.light_position[1] = light_data.position[1];
			shadow_data.light_position[2] = light_data.position[2];

			if (type == RSE::LIGHT_OMNI) {
				Transform3D proj = (inverse_transform * light_transform).inverse();

				GLES3::MaterialStorage::store_transform(proj, shadow_data.shadow_matrix);

			}
			else if (type == RSE::LIGHT_SPOT) {
				Transform3D modelview = (inverse_transform * light_transform).inverse();
				Projection bias;
				bias.set_light_bias();

				Projection correction;
				correction.set_depth_correction(false, true, false);
				Projection cm = correction * tuple_get<0>(li->shadow_transform[0]);
				Projection shadow_mtx = bias * cm * modelview;
				GLES3::MaterialStorage::store_camera(shadow_mtx, shadow_data.shadow_matrix);
			}
			else if (type == RSE::LIGHT_AREA) {
				Transform3D proj = (inverse_transform * light_transform).inverse();

				GLES3::MaterialStorage::store_transform(proj, shadow_data.shadow_matrix);
			}
		}
	}

	// TODO, to avoid stalls, should rotate between 3 buffers based on frame index.
	// TODO, consider mapping the buffer as in 2D
	glBindBufferBase(
		GL_UNIFORM_BUFFER, SCENE_OMNILIGHT_UNIFORM_LOCATION, scene_state.omni_light_buffer);
	if (r_omni_light_count) {
		glBufferSubData(
			GL_UNIFORM_BUFFER, 0, sizeof(LightData) * r_omni_light_count, scene_state.omni_lights);
	}

	glBindBufferBase(
		GL_UNIFORM_BUFFER, SCENE_SPOTLIGHT_UNIFORM_LOCATION, scene_state.spot_light_buffer);
	if (r_spot_light_count) {
		glBufferSubData(
			GL_UNIFORM_BUFFER, 0, sizeof(LightData) * r_spot_light_count, scene_state.spot_lights);
	}

	glBindBufferBase(
		GL_UNIFORM_BUFFER, SCENE_AREALIGHT_UNIFORM_LOCATION, scene_state.area_light_buffer);
	if (r_area_light_count) {
		glBufferSubData(
			GL_UNIFORM_BUFFER, 0, sizeof(LightData) * r_area_light_count, scene_state.area_lights);
	}

	glBindBufferBase(GL_UNIFORM_BUFFER, SCENE_DIRECTIONAL_LIGHT_UNIFORM_LOCATION,
		scene_state.directional_light_buffer);
	if (r_directional_light_count) {
		glBufferData(GL_UNIFORM_BUFFER, sizeof(DirectionalLightData) * MAX_DIRECTIONAL_LIGHTS,
			scene_state.directional_lights, GL_STREAM_DRAW);
	}

	glBindBufferBase(GL_UNIFORM_BUFFER, SCENE_POSITIONAL_SHADOW_UNIFORM_LOCATION,
		scene_state.positional_shadow_buffer);
	if (num_positional_shadows) {
		glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(ShadowData) * num_positional_shadows,
			scene_state.positional_shadows);
	}

	glBindBufferBase(GL_UNIFORM_BUFFER, SCENE_DIRECTIONAL_SHADOW_UNIFORM_LOCATION,
		scene_state.directional_shadow_buffer);
	if (r_directional_shadow_count) {
		glBufferData(GL_UNIFORM_BUFFER, sizeof(DirectionalShadowData) * MAX_DIRECTIONAL_LIGHTS,
			scene_state.directional_shadows, GL_STREAM_DRAW);
	}
	glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

// Render shadows
void RasterizerSceneGLES3::_render_shadows(
	const RenderDataGLES3* p_render_data, const Size2i& p_viewport_size)
{
	LocalVector<int> cube_shadows;
	LocalVector<int> shadows;
	LocalVector<int> directional_shadows;

	float lod_distance_multiplier = tuple_get<5>(*p_render_data).get_lod_multiplier();

	// Put lights into buckets for omni (cube shadows), directional, spot, and area.
	{
		for (int i = 0; i < tuple_get<32>(*p_render_data); i++) {
			RID li = tuple_get<31>(*p_render_data)[i].first.first;
			RID base = GLES3::LightStorage::light_instance_get_base_light(li);

			if (GLES3::LightStorage::light_get_type(base) == RSE::LIGHT_DIRECTIONAL) {
				directional_shadows.push_back(i);
			}
			else if (GLES3::LightStorage::light_get_type(base) == RSE::LIGHT_OMNI &&
					   GLES3::LightStorage::light_omni_get_shadow_mode(base) ==
						   RSE::LIGHT_OMNI_SHADOW_CUBE) {
				cube_shadows.push_back(i);
			}
			else {
				shadows.push_back(i);
			}
		}
		if (directional_shadows.size()) {
			GLES3::LightStorage::update_directional_shadow_atlas();
		}
	}

	bool render_shadows = directional_shadows.size() || shadows.size() || cube_shadows.size();

	if (render_shadows) {
		RENDER_TIMESTAMP("Render Shadows");

		// Render cubemap shadows.
		for (const int& index : cube_shadows) {
			_render_shadow_pass(tuple_get<31>(*p_render_data)[index].first.first,
				tuple_get<19>(*p_render_data), tuple_get<31>(*p_render_data)[index].first.second,
				tuple_get<31>(*p_render_data)[index].second, lod_distance_multiplier,
				tuple_get<23>(*p_render_data), tuple_get<30>(*p_render_data),
				p_viewport_size, tuple_get<3>(*p_render_data));
		}
		// Render directional shadows.
		for (uint32_t i = 0; i < directional_shadows.size(); i++) {
			_render_shadow_pass(tuple_get<31>(*p_render_data)[directional_shadows[i]].first.first,
				tuple_get<19>(*p_render_data),
				tuple_get<31>(*p_render_data)[directional_shadows[i]].first.second,
				tuple_get<31>(*p_render_data)[directional_shadows[i]].second,
				lod_distance_multiplier, tuple_get<23>(*p_render_data),
				tuple_get<30>(*p_render_data), p_viewport_size, tuple_get<3>(*p_render_data));
		}
		// Render positional shadows (Spotlight, Arealight, and Omnilight with dual-paraboloid).
		for (uint32_t i = 0; i < shadows.size(); i++) {
			_render_shadow_pass(tuple_get<31>(*p_render_data)[shadows[i]].first.first,
				tuple_get<19>(*p_render_data), tuple_get<31>(*p_render_data)[shadows[i]].first.second,
				tuple_get<31>(*p_render_data)[shadows[i]].second, lod_distance_multiplier,
				tuple_get<23>(*p_render_data), tuple_get<30>(*p_render_data),
				p_viewport_size, tuple_get<3>(*p_render_data));
		}
	}
}

void RasterizerSceneGLES3::_render_shadow_pass(RID p_light, RID p_shadow_atlas, int p_pass,
	const PagedArray<RenderGeometryInstance*>& p_instances, float p_lod_distance_multiplier,
	float p_screen_mesh_lod_threshold, RenderingServerTypes::RenderInfo* p_render_info,
	const Size2i& p_viewport_size, const Transform3D& p_main_cam_transform)
{
	ERR_FAIL_COND(!GLES3::LightStorage::owns_light_instance(p_light));

	RID base = GLES3::LightStorage::light_instance_get_base_light(p_light);

	float zfar = 0.0;
	bool use_pancake = false;
	float shadow_bias = 0.0;
	bool reverse_cull = false;
	bool needs_clear = false;

	Projection light_projection;
	Transform3D light_transform;
	GLuint shadow_fb = 0;
	Rect2i atlas_rect;

	if (GLES3::LightStorage::light_get_type(base) == RSE::LIGHT_DIRECTIONAL) {
		// Set pssm stuff.
		uint64_t last_scene_shadow_pass = GLES3::LightStorage::light_instance_get_shadow_pass(p_light);
		if (last_scene_shadow_pass != get_scene_pass()) {
			GLES3::LightStorage::light_instance_set_directional_rect(
				p_light, GLES3::LightStorage::get_directional_shadow_rect());
			GLES3::LightStorage::directional_shadow_increase_current_light();
			GLES3::LightStorage::light_instance_set_shadow_pass(p_light, get_scene_pass());
		}

		atlas_rect = GLES3::LightStorage::light_instance_get_directional_rect(p_light);

		if (GLES3::LightStorage::light_directional_get_shadow_mode(base) ==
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
		else if (GLES3::LightStorage::light_directional_get_shadow_mode(base) ==
				   RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS) {
			atlas_rect.size.height /= 2;

			if (p_pass == 0) {
			}
			else {
				atlas_rect.position.y += atlas_rect.size.height;
			}
		}

		use_pancake =
			GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE) > 0;
		light_projection = GLES3::LightStorage::light_instance_get_shadow_camera(p_light, p_pass);
		light_transform = GLES3::LightStorage::light_instance_get_shadow_transform(p_light, p_pass);

		float directional_shadow_size = GLES3::LightStorage::directional_shadow_get_size();
		Rect2 atlas_rect_norm = atlas_rect;
		atlas_rect_norm.position /= directional_shadow_size;
		atlas_rect_norm.size /= directional_shadow_size;
		GLES3::LightStorage::light_instance_set_directional_shadow_atlas_rect(
			p_light, p_pass, atlas_rect_norm);

		zfar = GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE);
		shadow_fb = GLES3::LightStorage::direction_shadow_get_fb();
		reverse_cull = !GLES3::LightStorage::light_get_reverse_cull_face_mode(base);

		float bias_scale = GLES3::LightStorage::light_instance_get_shadow_bias_scale(p_light, p_pass);
		shadow_bias =
			GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_BIAS) / 100.0 * bias_scale;

	}
	else {
		// Set from shadow atlas.

		ERR_FAIL_COND(!GLES3::LightStorage::owns_shadow_atlas(p_shadow_atlas));
		ERR_FAIL_COND(!GLES3::LightStorage::shadow_atlas_owns_light_instance(p_shadow_atlas, p_light));

		uint32_t key = GLES3::LightStorage::shadow_atlas_get_light_instance_key(p_shadow_atlas, p_light);

		uint32_t quadrant = (key >> GLES3::LightStorage::QUADRANT_SHIFT) & 0x3;
		uint32_t shadow = key & GLES3::LightStorage::SHADOW_INDEX_MASK;

		ERR_FAIL_INDEX((int)shadow,
			GLES3::LightStorage::shadow_atlas_get_quadrant_shadows_length(p_shadow_atlas, quadrant));

		int shadow_size =
			GLES3::LightStorage::shadow_atlas_get_quadrant_shadow_size(p_shadow_atlas, quadrant);

		shadow_fb =
			GLES3::LightStorage::shadow_atlas_get_quadrant_shadow_fb(p_shadow_atlas, quadrant, shadow);

		zfar = GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE);
		reverse_cull = !GLES3::LightStorage::light_get_reverse_cull_face_mode(base);

		if (GLES3::LightStorage::light_get_type(base) == RSE::LIGHT_OMNI) {
			if (GLES3::LightStorage::light_omni_get_shadow_mode(base) == RSE::LIGHT_OMNI_SHADOW_CUBE) {
				GLuint shadow_texture = GLES3::LightStorage::shadow_atlas_get_quadrant_shadow_texture(
					p_shadow_atlas, quadrant, shadow);
				glBindFramebuffer(GL_FRAMEBUFFER, shadow_fb);

				static GLenum cube_map_faces[6] = {GL_TEXTURE_CUBE_MAP_POSITIVE_X,
					GL_TEXTURE_CUBE_MAP_NEGATIVE_X,
					// Flipped order for Y to match what the RD renderer expects
					// (and thus what is given to us by the Rendering Server).
					GL_TEXTURE_CUBE_MAP_NEGATIVE_Y, GL_TEXTURE_CUBE_MAP_POSITIVE_Y,
					GL_TEXTURE_CUBE_MAP_POSITIVE_Z, GL_TEXTURE_CUBE_MAP_NEGATIVE_Z};

				glFramebufferTexture2D(
					GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, cube_map_faces[p_pass], shadow_texture, 0);

				light_projection = GLES3::LightStorage::light_instance_get_shadow_camera(p_light, p_pass);
				light_transform =
					GLES3::LightStorage::light_instance_get_shadow_transform(p_light, p_pass);
				shadow_size = shadow_size / 2;
			}
			else {
				ERR_FAIL_MSG("Dual paraboloid shadow mode not supported in the Compatibility "
							 "renderer. Please use CubeMap shadow mode instead.");
			}

			shadow_bias = GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_BIAS);

		}
		else if (GLES3::LightStorage::light_get_type(base) == RSE::LIGHT_AREA) {
			// TODO: area light shadows also depend on dual paraboloid shadows at the moment, which
			// are not available in the compatibility renderer
		}
		else if (GLES3::LightStorage::light_get_type(base) == RSE::LIGHT_SPOT) {
			light_projection = GLES3::LightStorage::light_instance_get_shadow_camera(p_light, 0);
			light_transform = GLES3::LightStorage::light_instance_get_shadow_transform(p_light, 0);

			shadow_bias = GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_BIAS) / 10.0;
			// Prebake range into bias so we can scale based on distance easily.
			shadow_bias *= GLES3::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE);
		}
		atlas_rect.size.x = shadow_size;
		atlas_rect.size.y = shadow_size;

		needs_clear = true;
	}

	RenderDataGLES3 render_data = make_render_data_gles3();
	tuple_get<5>(render_data) = light_projection;
	tuple_get<3>(render_data) = light_transform;
	tuple_get<4>(render_data) = light_transform.affine_inverse();
	tuple_get<13>(render_data) = zfar; // Only used by OmniLights.
	tuple_get<12>(render_data) = 0.0;
	tuple_get<22>(render_data) = p_lod_distance_multiplier;
	tuple_get<8>(render_data) = p_main_cam_transform;

	tuple_get<14>(render_data) = &p_instances;
	tuple_get<30>(render_data) = p_render_info;

	_setup_environment(
		&render_data, true, p_viewport_size, false, Color(), use_pancake, shadow_bias);

	if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_DISABLE_LOD) {
		tuple_get<23>(render_data) = 0.0;
	}
	else {
		tuple_get<23>(render_data) = p_screen_mesh_lod_threshold;
	}

	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, PASS_MODE_SHADOW);
	render_list[RENDER_LIST_SECONDARY].sort_by_key();

	glBindFramebuffer(GL_FRAMEBUFFER, shadow_fb);
	glViewport(atlas_rect.position.x, atlas_rect.position.y, atlas_rect.size.x, atlas_rect.size.y);

	GLuint global_buffer = GLES3::MaterialStorage::global_shader_parameters_get_uniform_buffer();

	glBindBufferBase(GL_UNIFORM_BUFFER, SCENE_GLOBALS_UNIFORM_LOCATION, global_buffer);
	glBindBuffer(GL_UNIFORM_BUFFER, 0);

	scene_state.reset_gl_state();
	scene_state.enable_gl_depth_test(true);
	scene_state.enable_gl_depth_draw(true);
	scene_state.set_gl_depth_func(GL_GREATER);

	glColorMask(0, 0, 0, 0);
	glDrawBuffers(0, nullptr);
	RasterizerUtilGLES3::clear_depth(0.0);
	if (needs_clear) {
		glClear(GL_DEPTH_BUFFER_BIT);
	}

	uint64_t spec_constant_base_flags =
		SceneShaderGLES3::DISABLE_LIGHTMAP | SceneShaderGLES3::DISABLE_LIGHT_DIRECTIONAL |
		SceneShaderGLES3::DISABLE_LIGHT_OMNI | SceneShaderGLES3::DISABLE_LIGHT_AREA |
		SceneShaderGLES3::DISABLE_LIGHT_SPOT | SceneShaderGLES3::DISABLE_FOG |
		SceneShaderGLES3::RENDER_SHADOWS;

	if (GLES3::LightStorage::light_get_type(base) == RSE::LIGHT_OMNI) {
		spec_constant_base_flags |= SceneShaderGLES3::RENDER_SHADOWS_LINEAR;
	}

	RenderListParameters render_list_params = make_render_list_params(render_list[RENDER_LIST_SECONDARY].elements.ptr(),
		render_list[RENDER_LIST_SECONDARY].elements.size(), reverse_cull, spec_constant_base_flags,
		false);

	_render_list_template<PASS_MODE_SHADOW>(
		&render_list_params, &render_data, 0, render_list[RENDER_LIST_SECONDARY].elements.size());

	glColorMask(1, 1, 1, 1);
	scene_state.enable_gl_depth_test(false);
	scene_state.enable_gl_depth_draw(true);
	glDisable(GL_CULL_FACE);
	scene_state.cull_mode = RSE::CULL_MODE_DISABLED;
	glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
}

void RasterizerSceneGLES3::render_scene(const Ref<RenderSceneBuffers>& p_render_buffers,
	const CameraData* p_camera_data, const CameraData* p_prev_camera_data,
	const PagedArray<RenderGeometryInstance*>& p_instances, const PagedArray<RID>& p_lights,
	const PagedArray<RID>& p_reflection_probes, const PagedArray<RID>& p_voxel_gi_instances,
	const PagedArray<RID>& p_decals, const PagedArray<RID>& p_lightmaps,
	const PagedArray<RID>& p_fog_volumes, RID p_environment, RID p_camera_attributes,
	RID p_compositor, RID p_shadow_atlas, RID p_occluder_debug_tex, RID p_reflection_atlas,
	RID p_reflection_probe, int p_reflection_probe_pass, float p_screen_mesh_lod_threshold,
	const RenderShadowData* p_render_shadows, int p_render_shadow_count,
	const RenderSDFGIData* p_render_sdfgi_regions, int p_render_sdfgi_region_count,
	float p_window_output_max_value, const RenderSDFGIUpdateData* p_sdfgi_update_data,
	RenderingServerTypes::RenderInfo* r_render_info)
{
	RENDER_TIMESTAMP("Setup 3D Scene");

	GLES3::MaterialStorage::_update_queued_materials();

	bool apply_environment_effects_in_post = false;
	bool is_reflection_probe = p_reflection_probe.is_valid();

	Ref<RenderSceneBuffersGLES3> rb = p_render_buffers;
	ERR_FAIL_COND(rb.is_null());

	if (rb->get_scaling_3d_mode() != RSE::VIEWPORT_SCALING_3D_MODE_OFF) {
		// If we're scaling, we apply tonemapping etc. in post, so disable it during rendering
		apply_environment_effects_in_post = true;
	}

	GLES3::RenderTarget* rt = nullptr; // No render target for reflection probe
	if (!is_reflection_probe) {
		rt = GLES3::TextureStorage::get_render_target(rb->render_target);
		ERR_FAIL_NULL(rt);
	}

	bool glow_enabled = false;
	bool ssao_enabled = false;
	bool use_bcs = false;
	if (p_environment.is_valid()) {
		// We apply tonemapping, etc. in post when any of these are true. In this
		// case, set apply_environment_effects_in_post to true to skip tonemapping during rendering.
		glow_enabled = environment_get_glow_enabled(p_environment);
		ssao_enabled = environment_get_ssao_enabled(p_environment);
		use_bcs = environment_get_adjustments_enabled(p_environment);
		bool canvas_tonemapping =
			environment_get_background(p_environment) == RSE::ENV_BG_CANVAS &&
			environment_get_tone_mapper(p_environment) != RSE::ENV_TONE_MAPPER_LINEAR;
		if (glow_enabled || ssao_enabled || use_bcs || canvas_tonemapping) {
			apply_environment_effects_in_post = true;
		}
	}

	// Assign render data
	// Use the format from rendererRD
	RenderDataGLES3 render_data = make_render_data_gles3();
	{
		tuple_get<0>(render_data) = rb;

		if (rt) {
			tuple_get<1>(render_data) = rt->is_transparent;
			tuple_get<2>(render_data) = rt->render_region;
		}

		// Our first camera is used by default
		tuple_get<3>(render_data) = p_camera_data->main_transform;
		tuple_get<4>(render_data) = tuple_get<3>(render_data).affine_inverse();
		tuple_get<5>(render_data) = p_camera_data->main_projection;
		tuple_get<6>(render_data) = p_camera_data->is_orthogonal;
		tuple_get<7>(render_data) = p_camera_data->visible_layers;
		tuple_get<8>(render_data) = p_camera_data->main_transform;

		tuple_get<9>(render_data) = p_camera_data->view_count;
		for (uint32_t v = 0; v < p_camera_data->view_count; v++) {
			tuple_get<10>(render_data)[v] = p_camera_data->view_offset[v].origin;
			tuple_get<11>(render_data)[v] = p_camera_data->view_projection[v];
		}

		tuple_get<12>(render_data) = p_camera_data->main_projection.get_z_near();
		tuple_get<13>(render_data) = p_camera_data->main_projection.get_z_far();

		tuple_get<14>(render_data) = &p_instances;
		tuple_get<15>(render_data) = &p_lights;
		tuple_get<16>(render_data) = &p_reflection_probes;
		tuple_get<17>(render_data) = p_environment;
		tuple_get<18>(render_data) = p_camera_attributes;
		tuple_get<19>(render_data) = p_shadow_atlas;
		tuple_get<20>(render_data) = p_reflection_probe;
		tuple_get<21>(render_data) = p_reflection_probe_pass;

		// this should be the same for all cameras..
		tuple_get<22>(render_data) = p_camera_data->main_projection.get_lod_multiplier();

		if (rt != nullptr && rt->color_type == GL_UNSIGNED_INT_2_10_10_10_REV && glow_enabled) {
			// As our output is in sRGB and we're using 10bit color space, we can fake a little HDR
			// to do glow...
			tuple_get<29>(render_data) = 0.25;
		}
		else {
			tuple_get<29>(render_data) = 1.0;
		}

		if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_DISABLE_LOD) {
			tuple_get<23>(render_data) = 0.0;
		}
		else {
			tuple_get<23>(render_data) = p_screen_mesh_lod_threshold;
		}
		tuple_get<30>(render_data) = r_render_info;
		tuple_get<31>(render_data) = p_render_shadows;
		tuple_get<32>(render_data) = p_render_shadow_count;
	}

	PagedArray<RID> empty;

	if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_UNSHADED) {
		tuple_get<15>(render_data) = &empty;
		tuple_get<16>(render_data) = &empty;
	}

	bool reverse_cull = tuple_get<3>(render_data).basis.determinant() < 0;

	///////////
	// Fill Light lists here
	//////////

	GLuint global_buffer = GLES3::MaterialStorage::global_shader_parameters_get_uniform_buffer();
	glBindBufferBase(GL_UNIFORM_BUFFER, SCENE_GLOBALS_UNIFORM_LOCATION, global_buffer);

	Color clear_color;
	if (!is_reflection_probe && rb->render_target.is_valid()) {
		clear_color =
			GLES3::TextureStorage::render_target_get_clear_request_color(rb->render_target);
	}
	else {
		clear_color = GLES3::TextureStorage::get_default_clear_color();
	}

	bool fb_cleared = false;

	Size2i screen_size = rb->internal_size;

	bool use_wireframe = get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_WIREFRAME;

	SceneState::TonemapUBO tonemap_ubo;
	if (tuple_get<17>(render_data).is_valid()) {
		tonemap_ubo.exposure = environment_get_exposure(tuple_get<17>(render_data));
		tonemap_ubo.tonemapper = int32_t(environment_get_tone_mapper(tuple_get<17>(render_data)));
		RendererEnvironmentStorage::TonemapParameters params =
			environment_get_tonemap_parameters(tuple_get<17>(render_data), false, 1.0f);
		tonemap_ubo.tonemapper_params[0] = params[0];
		tonemap_ubo.tonemapper_params[1] = params[1];
		tonemap_ubo.tonemapper_params[2] = params[2];
		tonemap_ubo.tonemapper_params[3] = params[3];
		tonemap_ubo.brightness = environment_get_adjustments_brightness(tuple_get<17>(render_data));
		tonemap_ubo.contrast = environment_get_adjustments_contrast(tuple_get<17>(render_data));
		tonemap_ubo.saturation = environment_get_adjustments_saturation(tuple_get<17>(render_data));
	}

	if (scene_state.tonemap_buffer == 0) {
		// Only create if using 3D
		glGenBuffers(1, &scene_state.tonemap_buffer);
		glBindBufferBase(
			GL_UNIFORM_BUFFER, SCENE_TONEMAP_UNIFORM_LOCATION, scene_state.tonemap_buffer);
		GLES3::Utilities::buffer_allocate_data(GL_UNIFORM_BUFFER, scene_state.tonemap_buffer,
			sizeof(SceneState::TonemapUBO), &tonemap_ubo, GL_STREAM_DRAW, "Tonemap UBO");
	}
	else {
		glBindBufferBase(
			GL_UNIFORM_BUFFER, SCENE_TONEMAP_UNIFORM_LOCATION, scene_state.tonemap_buffer);
		glBufferData(
			GL_UNIFORM_BUFFER, sizeof(SceneState::TonemapUBO), &tonemap_ubo, GL_STREAM_DRAW);
	}

	glBindBuffer(GL_UNIFORM_BUFFER, 0);

	scene_state.data.emissive_exposure_normalization = -1.0; // Use default exposure normalization.

	bool enough_vertex_attribs_for_motion_vectors = GLES3::Config::max_vertex_attribs >= 22;
	if (rt && rt->overridden_velocity_fbo != 0 && enough_vertex_attribs_for_motion_vectors) {
		// First frame we render motion vectors? Use our current data!
		if (scene_state.prev_data_state == 0) {
			scene_state.prev_data_state = 1;
		}
	}
	else {
		// Not using motion vectors? We don't need to load our data.
		scene_state.prev_data_state = 0;
	}

	bool flip_y = !is_reflection_probe;

	if (rt && rt->overridden_color.is_valid()) {
		// If we've overridden the render target's color texture, then don't render upside down.
		// We're probably rendering directly to an XR device.
		flip_y = false;
	}
	if (!flip_y) {
		// If we're rendering right-side up, then we need to change the winding order.
		glFrontFace(GL_CW);
	}
	_render_shadows(&render_data, screen_size);

	_setup_lights(&render_data, true, tuple_get<24>(render_data),
		tuple_get<27>(render_data), tuple_get<26>(render_data), tuple_get<28>(render_data),
		tuple_get<25>(render_data));
	_setup_environment(&render_data, is_reflection_probe, screen_size, flip_y, clear_color, false);

	_fill_render_list(RENDER_LIST_OPAQUE, &render_data, PASS_MODE_COLOR);
	render_list[RENDER_LIST_OPAQUE].sort_by_key();
	render_list[RENDER_LIST_ALPHA].sort_by_reverse_depth_and_priority();

	bool draw_sky = false;
	bool draw_sky_fog_only = false;
	bool keep_color = false;
	bool draw_canvas = false;
	bool draw_feed = false;
	float sky_energy_multiplier = 1.0;
	int camera_feed_id = -1;
	bool apply_canvas_bg_exposure = false;

	if (unlikely(get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW)) {
		clear_color = Color(0, 0, 0, 1); // in overdraw mode, BG should always be black
	}
	else if (tuple_get<17>(render_data).is_valid()) {
		RSE::EnvironmentBG bg_mode = environment_get_background(tuple_get<17>(render_data));
		float bg_energy_multiplier = environment_get_bg_energy_multiplier(tuple_get<17>(render_data));
		bg_energy_multiplier *= environment_get_bg_intensity(tuple_get<17>(render_data));
		RSE::EnvironmentReflectionSource reflection_source =
			environment_get_reflection_source(tuple_get<17>(render_data));
		RSE::EnvironmentAmbientSource ambient_source =
			environment_get_ambient_source(tuple_get<17>(render_data));

		if (tuple_get<18>(render_data).is_valid()) {
			bg_energy_multiplier *=
				RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
					tuple_get<18>(render_data));
		}

		switch (bg_mode) {
		case RSE::ENV_BG_CLEAR_COLOR:
		case RSE::ENV_BG_COLOR: {
			if (bg_mode == RSE::ENV_BG_COLOR) {
				clear_color = environment_get_bg_color(tuple_get<17>(render_data));
			}

			if (!tuple_get<1>(render_data) &&
				environment_get_fog_enabled(tuple_get<17>(render_data))) {
				draw_sky_fog_only = true;
			}

			clear_color = clear_color.srgb_to_linear();
			clear_color.r *= bg_energy_multiplier;
			clear_color.g *= bg_energy_multiplier;
			clear_color.b *= bg_energy_multiplier;
			clear_color = clear_color.linear_to_srgb();
		} break;
		case RSE::ENV_BG_SKY: {
			draw_sky = !tuple_get<1>(render_data);
		} break;
		case RSE::ENV_BG_CANVAS: {
			draw_canvas = true;
			apply_canvas_bg_exposure = !Math::is_equal_approx(tonemap_ubo.exposure, 1.0f);
		} break;
		case RSE::ENV_BG_KEEP: {
			keep_color = true;
		} break;
		case RSE::ENV_BG_CAMERA_FEED: {
			camera_feed_id = environment_get_camera_feed_id(tuple_get<17>(render_data));
			draw_feed = true;
			keep_color = true;
		} break;
		default: {
		}
		}

		bool sky_reflections = reflection_source == RSE::ENV_REFLECTION_SOURCE_SKY;
		sky_reflections |=
			reflection_source == RSE::ENV_REFLECTION_SOURCE_BG && bg_mode == RSE::ENV_BG_SKY;
		bool sky_ambient = ambient_source == RSE::ENV_AMBIENT_SOURCE_SKY;
		sky_ambient |= ambient_source == RSE::ENV_AMBIENT_SOURCE_BG && bg_mode == RSE::ENV_BG_SKY;

		// setup sky if used for ambient, reflections, or background
		if (draw_sky || draw_sky_fog_only || sky_reflections || sky_ambient) {
			RENDER_TIMESTAMP("Setup Sky");
			Projection projection = tuple_get<5>(render_data);

			sky_energy_multiplier *= bg_energy_multiplier;

			_setup_sky(&render_data, *tuple_get<15>(render_data), projection, tuple_get<3>(render_data),
				screen_size);

			if (environment_get_sky(tuple_get<17>(render_data)).is_valid()) {
				if (sky_reflections || sky_ambient) {
					_update_sky_radiance(tuple_get<17>(render_data), projection,
						tuple_get<3>(render_data), sky_energy_multiplier);
				}
			}
			else {
				// do not try to draw sky if invalid
				draw_sky = false;
			}
		}
	}

	scene_state.reset_gl_state();

	GLuint motion_vectors_fbo = rt ? rt->overridden_velocity_fbo : 0;
	if (motion_vectors_fbo != 0 && enough_vertex_attribs_for_motion_vectors) {
		RENDER_TIMESTAMP("Motion Vectors Pass");
		glBindFramebuffer(GL_FRAMEBUFFER, motion_vectors_fbo);

		Size2i motion_vectors_target_size = rt->velocity_target_size;
		glViewport(0, 0, motion_vectors_target_size.x, motion_vectors_target_size.y);

		scene_state.enable_gl_depth_test(true);
		scene_state.enable_gl_depth_draw(true);
		scene_state.enable_gl_blend(false);
		glDepthFunc(GL_GEQUAL);
		scene_state.enable_gl_scissor_test(false);

		glColorMask(1, 1, 1, 1);
		RasterizerUtilGLES3::clear_depth(0.0);
		glClearColor(0.0, 0.0, 0.0, 0.0);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		GLuint db = GL_COLOR_ATTACHMENT0;
		glDrawBuffers(1, &db);

		uint64_t spec_constant =
			SceneShaderGLES3::DISABLE_FOG | SceneShaderGLES3::DISABLE_LIGHT_DIRECTIONAL |
			SceneShaderGLES3::DISABLE_LIGHTMAP | SceneShaderGLES3::DISABLE_LIGHT_OMNI |
			SceneShaderGLES3::DISABLE_LIGHT_SPOT;

		RenderListParameters render_list_params = make_render_list_params(render_list[RENDER_LIST_OPAQUE].elements.ptr(),
			render_list[RENDER_LIST_OPAQUE].elements.size(), reverse_cull, spec_constant,
			use_wireframe);
		_render_list_template<PASS_MODE_MOTION_VECTORS>(
			&render_list_params, &render_data, 0, render_list[RENDER_LIST_OPAQUE].elements.size());

		// Copy our current scene data to our previous scene data for use in the next frame.
		scene_state.prev_data = scene_state.data;
		scene_state.prev_multiview_data = scene_state.multiview_data;
		scene_state.prev_data_state = 2;
	}

	GLuint fbo = 0;
	if (is_reflection_probe &&
		GLES3::LightStorage::reflection_probe_has_atlas_index(
			tuple_get<20>(render_data))) {
		fbo = GLES3::LightStorage::reflection_probe_instance_get_framebuffer(
			tuple_get<20>(render_data), tuple_get<21>(render_data));
	}
	else {
		rb->set_apply_environment_effects_in_post(apply_environment_effects_in_post);
		rb->set_apply_canvas_bg_exposure(apply_canvas_bg_exposure);
		fbo = rb->get_render_fbo();
	}

	glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	glViewport(0, 0, rb->internal_size.x, rb->internal_size.y);

	// If SSAO is enabled, we definitely need the depth buffer.
	if (ssao_enabled) {
		scene_state.used_depth_texture = true;
	}

	// Do depth prepass if it's explicitly enabled
	bool use_depth_prepass = GLES3::Config::use_depth_prepass;

	// Forcibly enable depth prepass if opaque stencil writes are used.
	use_depth_prepass = use_depth_prepass || scene_state.used_opaque_stencil;

	// Don't do depth prepass we are rendering overdraw
	use_depth_prepass =
		use_depth_prepass && get_debug_draw_mode() != RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW;

	if (use_depth_prepass) {
		RENDER_TIMESTAMP("Depth Prepass");
		// pre z pass

		if (tuple_get<2>(render_data) != Rect2i()) {
			glViewport(tuple_get<2>(render_data).position.x, tuple_get<2>(render_data).position.y,
				tuple_get<2>(render_data).size.width, tuple_get<2>(render_data).size.height);
		}

		scene_state.enable_gl_depth_test(true);
		scene_state.enable_gl_depth_draw(true);
		scene_state.enable_gl_blend(false);
		scene_state.set_gl_depth_func(GL_GEQUAL);
		scene_state.enable_gl_scissor_test(false);
		scene_state.enable_gl_stencil_test(false);

		glColorMask(0, 0, 0, 0);
		RasterizerUtilGLES3::clear_depth(0.0);
		RasterizerUtilGLES3::clear_stencil(0);
		glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
		// Some desktop GL implementations fall apart when using Multiview with GL_NONE.
		GLuint db = p_camera_data->view_count > 1 ? GL_COLOR_ATTACHMENT0 : GL_NONE;
		glDrawBuffers(1, &db);

		uint64_t spec_constant =
			SceneShaderGLES3::DISABLE_FOG | SceneShaderGLES3::DISABLE_LIGHT_DIRECTIONAL |
			SceneShaderGLES3::DISABLE_LIGHTMAP | SceneShaderGLES3::DISABLE_LIGHT_OMNI |
			SceneShaderGLES3::DISABLE_LIGHT_SPOT | SceneShaderGLES3::DISABLE_LIGHT_AREA;

		RenderListParameters render_list_params = make_render_list_params(render_list[RENDER_LIST_OPAQUE].elements.ptr(),
			render_list[RENDER_LIST_OPAQUE].elements.size(), reverse_cull, spec_constant,
			use_wireframe);
		_render_list_template<PASS_MODE_DEPTH>(
			&render_list_params, &render_data, 0, render_list[RENDER_LIST_OPAQUE].elements.size());

		glColorMask(1, 1, 1, 1);

		fb_cleared = true;
		scene_state.used_depth_prepass = true;
	}
	else {
		scene_state.used_depth_prepass = false;
	}

	glBlendEquation(GL_FUNC_ADD);
	if (tuple_get<1>(render_data)) {
		glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
		scene_state.enable_gl_blend(true);
	}
	else {
		glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
		scene_state.enable_gl_blend(false);
	}
	scene_state.current_blend_mode = GLES3::ShaderData::BLEND_MODE_MIX;

	scene_state.enable_gl_scissor_test(false);
	scene_state.enable_gl_depth_test(true);
	scene_state.enable_gl_depth_draw(true);
	scene_state.set_gl_depth_func(GL_GEQUAL);

	{
		GLuint db = GL_COLOR_ATTACHMENT0;
		glDrawBuffers(1, &db);
	}

	scene_state.enable_gl_stencil_test(false);

	if (!fb_cleared) {
		RasterizerUtilGLES3::clear_depth(0.0);
		RasterizerUtilGLES3::clear_stencil(0);
		glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
	}

	// Need to clear framebuffer unless:
	// a) We explicitly request not to (i.e. ENV_BG_KEEP).
	// b) We are rendering to a non-intermediate framebuffer with ENV_BG_CANVAS (shared between 2D
	// and 3D).
	if (!keep_color && (!draw_canvas || (rt && fbo != rt->fbo))) {
		clear_color.a = tuple_get<1>(render_data) ? 0.0f : 1.0f;
		glClearBufferfv(GL_COLOR, 0, clear_color.as_float4_buffer());
	}
	if ((keep_color || draw_canvas) && rt && fbo != rt->fbo) {
		// Need to copy our current contents to our intermediate/MSAA buffer
		scene_state.enable_gl_depth_test(false);
		scene_state.enable_gl_depth_draw(false);

		glActiveTexture(GL_TEXTURE0);
		glBindTexture(rt->view_count > 1 ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D, rt->color);

		if (apply_canvas_bg_exposure) {
			GLES3::Effects::copy_with_exposure(
				tonemap_ubo.exposure, tuple_get<29>(render_data));
		}
		else {
			GLES3::Effects::copy_screen(tuple_get<29>(render_data));
		}

		scene_state.enable_gl_depth_test(true);
		scene_state.enable_gl_depth_draw(true);
	}

	RENDER_TIMESTAMP("Render Opaque Pass");
	uint64_t spec_constant_base_flags = 0;

	if (tuple_get<2>(render_data) != Rect2i()) {
		glViewport(tuple_get<2>(render_data).position.x, tuple_get<2>(render_data).position.y,
			tuple_get<2>(render_data).size.width, tuple_get<2>(render_data).size.height);
	}

	{
		// Specialization Constants that apply for entire rendering pass.
		if (tuple_get<24>(render_data) == 0) {
			spec_constant_base_flags |= SceneShaderGLES3::DISABLE_LIGHT_DIRECTIONAL;
		}

		if (tuple_get<17>(render_data).is_null() ||
			(tuple_get<17>(render_data).is_valid() &&
				!environment_get_fog_enabled(tuple_get<17>(render_data)))) {
			spec_constant_base_flags |= SceneShaderGLES3::DISABLE_FOG;
		}

		if (tuple_get<17>(render_data).is_valid() &&
			environment_get_fog_mode(tuple_get<17>(render_data)) ==
				RSE::EnvironmentFogMode::ENV_FOG_MODE_DEPTH) {
			spec_constant_base_flags |= SceneShaderGLES3::USE_DEPTH_FOG;
		}

		if (!apply_environment_effects_in_post) {
			spec_constant_base_flags |= SceneShaderGLES3::APPLY_TONEMAPPING;
		}
	}

	if (draw_feed && camera_feed_id > -1) {
		RENDER_TIMESTAMP("Render Camera feed");

		scene_state.enable_gl_depth_draw(false);
		scene_state.enable_gl_depth_test(false);
		scene_state.enable_gl_blend(false);
		scene_state.set_gl_cull_mode(RSE::CULL_MODE_BACK);

		Ref<CameraFeed> feed = CameraServer::get_feed_by_id(camera_feed_id);

		if (feed.is_valid()) {
			RID camera_YCBCR = feed->get_texture(CameraServer::FEED_YCBCR_IMAGE);
			GLES3::TextureStorage::texture_bind(camera_YCBCR, 0);

			GLES3::Effects::draw_feed();
		}
		scene_state.enable_gl_depth_draw(true);
		scene_state.enable_gl_depth_test(true);
		scene_state.enable_gl_blend(true);
	}

	// Render Opaque Objects.
	RenderListParameters render_list_params = make_render_list_params(render_list[RENDER_LIST_OPAQUE].elements.ptr(),
		render_list[RENDER_LIST_OPAQUE].elements.size(), reverse_cull, spec_constant_base_flags,
		use_wireframe);

	_render_list_template<PASS_MODE_COLOR>(
		&render_list_params, &render_data, 0, render_list[RENDER_LIST_OPAQUE].elements.size());

	scene_state.enable_gl_depth_draw(false);
	scene_state.enable_gl_stencil_test(false);

	if (draw_sky || draw_sky_fog_only) {
		RENDER_TIMESTAMP("Render Sky");

		scene_state.enable_gl_depth_test(true);
		scene_state.set_gl_depth_func(GL_GEQUAL);
		scene_state.enable_gl_blend(false);
		scene_state.set_gl_cull_mode(RSE::CULL_MODE_BACK);

		Transform3D transform = tuple_get<3>(render_data);
		Projection projection = tuple_get<5>(render_data);

		_draw_sky(tuple_get<17>(render_data), projection, transform, sky_energy_multiplier,
			tuple_get<29>(render_data), p_camera_data->view_count > 1, flip_y,
			apply_environment_effects_in_post);
	}

	if (scene_state.used_screen_texture || scene_state.used_depth_texture) {
		rb->check_backbuffer(scene_state.used_screen_texture, scene_state.used_depth_texture);
		Size2i size = rb->get_internal_size();
		GLuint backbuffer_fbo = rb->get_backbuffer_fbo();
		GLuint backbuffer = rb->get_backbuffer();
		GLuint backbuffer_depth = rb->get_backbuffer_depth();

		if (backbuffer_fbo != 0) {
			glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
			glReadBuffer(GL_COLOR_ATTACHMENT0);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, backbuffer_fbo);
			if (scene_state.used_screen_texture) {
				glBlitFramebuffer(
					0, 0, size.x, size.y, 0, 0, size.x, size.y, GL_COLOR_BUFFER_BIT, GL_NEAREST);
				glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 6);
				glBindTexture(GL_TEXTURE_2D, backbuffer);
			}
			if (scene_state.used_depth_texture) {
				glBlitFramebuffer(0, 0, size.x, size.y, 0, 0, size.x, size.y,
					GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT, GL_NEAREST);
				glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 7);
				glBindTexture(GL_TEXTURE_2D, backbuffer_depth);
			}
		}

		// Bound framebuffer may have changed, so change it back
		glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	}

	RENDER_TIMESTAMP("Render 3D Transparent Pass");
	scene_state.enable_gl_blend(true);

	// Render transparent pass
	RenderListParameters render_list_params_alpha = make_render_list_params(render_list[RENDER_LIST_ALPHA].elements.ptr(),
		render_list[RENDER_LIST_ALPHA].elements.size(), reverse_cull, spec_constant_base_flags,
		use_wireframe);

	_render_list_template<PASS_MODE_COLOR_TRANSPARENT>(&render_list_params_alpha, &render_data, 0,
		render_list[RENDER_LIST_ALPHA].elements.size(), true);

	scene_state.enable_gl_stencil_test(false);

	if (!flip_y) {
		// Restore the default winding order.
		glFrontFace(GL_CCW);
	}

	if (!is_reflection_probe && rb.is_valid()) {
		_render_buffers_debug_draw(rb, p_shadow_atlas, fbo);
	}

	// Reset stuff that may trip up the next process.
	scene_state.reset_gl_state();
	glUseProgram(0);

	if (!is_reflection_probe) {
		_render_post_processing(&render_data);

		GLES3::TextureStorage::render_target_disable_clear_request(rb->render_target);
	}

	glActiveTexture(GL_TEXTURE0);
}

void RasterizerSceneGLES3::_render_post_processing(const RenderDataGLES3* p_render_data)
{
	Ref<RenderSceneBuffersGLES3> rb = tuple_get<0>(*p_render_data);
	ERR_FAIL_COND(rb.is_null());

	RID render_target = rb->get_render_target();
	Size2i internal_size = rb->get_internal_size();
	Size2i target_size = rb->get_target_size();
	uint32_t view_count = rb->get_view_count();

	// bool msaa2d_needs_resolve = GLES3::TextureStorage::render_target_get_msaa(render_target) !=
	// RSE::VIEWPORT_MSAA_DISABLED && !GLES3::Config::rt_msaa_supported;
	bool msaa3d_needs_resolve = rb->get_msaa_needs_resolve();
	GLuint fbo_msaa_3d = rb->get_msaa3d_fbo();
	GLuint fbo_int = rb->get_internal_fbo();
	GLuint fbo_rt = GLES3::TextureStorage::render_target_get_fbo(
		render_target); // TODO if MSAA 2D is enabled and we're not using rt_msaa, get 2D render
						// target here.

	// Check if we have glow enabled and if so, check if our buffers were allocated
	bool glow_enabled = false;
	float glow_intensity = 1.0;
	float glow_bloom = 0.0;
	float glow_hdr_bleed_threshold = 1.0;
	float glow_hdr_bleed_scale = 2.0;
	float glow_hdr_luminance_cap = 12.0;
	float srgb_white = 1.0;
	if (tuple_get<17>(*p_render_data).is_valid()) {
		glow_enabled = environment_get_glow_enabled(tuple_get<17>(*p_render_data));
		glow_intensity = environment_get_glow_intensity(tuple_get<17>(*p_render_data));
		glow_bloom = environment_get_glow_bloom(tuple_get<17>(*p_render_data));
		glow_hdr_bleed_threshold =
			environment_get_glow_hdr_bleed_threshold(tuple_get<17>(*p_render_data));
		glow_hdr_bleed_scale = environment_get_glow_hdr_bleed_scale(tuple_get<17>(*p_render_data));
		glow_hdr_luminance_cap =
			environment_get_glow_hdr_luminance_cap(tuple_get<17>(*p_render_data));
		srgb_white = environment_get_white(tuple_get<17>(*p_render_data), false, 1.0f);
	}

	if (glow_enabled) {
		// Only glow requires srgb_white to be calculated.
		srgb_white = 1.055 * Math::pow(srgb_white, 1.0f / 2.4f) - 0.055;

		rb->check_glow_buffers();
	}

	// Check if we want and can have SSAO.
	bool ssao_enabled = false;
	float ssao_strength = 4.0;
	float ssao_radius = 0.5;
	if (tuple_get<17>(*p_render_data).is_valid()) {
		ssao_enabled = environment_get_ssao_enabled(tuple_get<17>(*p_render_data));
		// This SSAO is not implemented the same way, but uses the intensity and radius
		// in a similar way.  The parameters are scaled so the SSAO defaults look ok.
		ssao_strength = environment_get_ssao_intensity(tuple_get<17>(*p_render_data)) * 2.0;
		ssao_radius = environment_get_ssao_radius(tuple_get<17>(*p_render_data)) * 0.5;
	}

	uint64_t bcs_spec_constants = 0;
	if (tuple_get<17>(*p_render_data).is_valid()) {
		bool use_bcs = environment_get_adjustments_enabled(tuple_get<17>(*p_render_data));
		RID color_correction_texture = environment_get_color_correction(tuple_get<17>(*p_render_data));
		if (use_bcs) {
			bcs_spec_constants |= PostShaderGLES3::USE_BCS;

			if (color_correction_texture.is_valid()) {
				bcs_spec_constants |= PostShaderGLES3::USE_COLOR_CORRECTION;

				bool use_1d_lut =
					environment_get_use_1d_color_correction(tuple_get<17>(*p_render_data));
				GLenum texture_target = GL_TEXTURE_3D;
				if (use_1d_lut) {
					bcs_spec_constants |= PostShaderGLES3::USE_1D_LUT;
					texture_target = GL_TEXTURE_2D;
				}

				glActiveTexture(GL_TEXTURE2);
				glBindTexture(texture_target,
					GLES3::TextureStorage::texture_get_texid(color_correction_texture));
				glTexParameteri(texture_target, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
				glTexParameteri(texture_target, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
				glTexParameteri(texture_target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
				glTexParameteri(texture_target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
				glTexParameteri(texture_target, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
			}
		}
	}

	if (view_count == 1) {
		// Resolve if needed.
		if (fbo_msaa_3d != 0 && msaa3d_needs_resolve) {
			// We can use blit to copy things over
			glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_msaa_3d);

			if (fbo_int != 0) {
				// We can't combine resolve and scaling, so resolve into our internal buffer
				glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_int);
			}
			else {
				glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_rt);
			}
			glBlitFramebuffer(0, 0, internal_size.x, internal_size.y, 0, 0, internal_size.x,
				internal_size.y, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
		}

		// Rendered to intermediate buffer, must copy to our render target
		if (fbo_int != 0) {
			// Apply glow/bloom if requested? then populate our glow buffers
			GLuint color = fbo_int != 0
							   ? rb->get_internal_color()
							   : GLES3::TextureStorage::render_target_get_color(render_target);

			// We need to pass this in for SSAO.
			GLuint depth_buffer =
				fbo_int != 0 ? rb->get_internal_depth()
							 : GLES3::TextureStorage::render_target_get_depth(render_target);

			const GLES3::Effects::GlowLevel* glow_buffers = nullptr;
			if (glow_enabled) {
				glow_buffers = rb->get_glow_buffers();

				GLES3::Effects::set_luminance_multiplier(tuple_get<29>(*p_render_data));

				GLES3::Effects::set_intensity(glow_intensity);
				GLES3::Effects::set_glow_bloom(glow_bloom);
				GLES3::Effects::set_glow_hdr_bleed_threshold(glow_hdr_bleed_threshold);
				GLES3::Effects::set_glow_hdr_bleed_scale(glow_hdr_bleed_scale);
				GLES3::Effects::set_glow_hdr_luminance_cap(glow_hdr_luminance_cap);

				GLES3::Effects::process_glow(color, internal_size, glow_buffers);
			}

			// Copy color buffer
			GLES3::Effects::post_copy(fbo_rt, target_size, color, depth_buffer, ssao_enabled,
				ssao_quality, ssao_strength, ssao_radius, internal_size,
				tuple_get<29>(*p_render_data), glow_buffers, glow_intensity, srgb_white, 0,
				false, bcs_spec_constants,
				tuple_get<0>(*p_render_data)->scaling_3d_mode !=
					RSE::VIEWPORT_SCALING_3D_MODE_NEAREST);

			// Copy depth buffer
			glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_int);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_rt);
			glBlitFramebuffer(0, 0, internal_size.x, internal_size.y, 0, 0, target_size.x,
				target_size.y, GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT, GL_NEAREST);
		}

		glBindFramebuffer(GL_FRAMEBUFFER, fbo_rt);
	}
	else if ((fbo_msaa_3d != 0 && msaa3d_needs_resolve) || (fbo_int != 0)) {
		// TODO investigate if it's smarter to cache these FBOs
		GLuint fbos[3]; // read, write and post
		glGenFramebuffers(3, fbos);

		// Resolve if needed.
		if (fbo_msaa_3d != 0 && msaa3d_needs_resolve) {
			GLuint read_color = rb->get_msaa3d_color();
			GLuint read_depth = rb->get_msaa3d_depth();
			GLuint write_color = 0;
			GLuint write_depth = 0;

			if (fbo_int != 0) {
				write_color = rb->get_internal_color();
				write_depth = rb->get_internal_depth();
			}
			else {
				write_color = GLES3::TextureStorage::render_target_get_color(render_target);
				write_depth = GLES3::TextureStorage::render_target_get_depth(render_target);
			}

			glBindFramebuffer(GL_READ_FRAMEBUFFER, fbos[0]);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbos[1]);

			for (uint32_t v = 0; v < view_count; v++) {
				glFramebufferTextureLayer(
					GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, read_color, 0, v);
				glFramebufferTextureLayer(
					GL_READ_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, read_depth, 0, v);
				glFramebufferTextureLayer(
					GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, write_color, 0, v);
				glFramebufferTextureLayer(
					GL_DRAW_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, write_depth, 0, v);
				glBlitFramebuffer(0, 0, internal_size.x, internal_size.y, 0, 0, internal_size.x,
					internal_size.y,
					GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT, GL_NEAREST);
			}
		}

		// Rendered to intermediate buffer, must copy to our render target
		if (fbo_int != 0) {
			// Apply glow/bloom if requested? then populate our glow buffers
			const GLES3::Effects::GlowLevel* glow_buffers = nullptr;
			GLuint source_color =
				fbo_int != 0 ? rb->get_internal_color()
							 : GLES3::TextureStorage::render_target_get_color(render_target);

			// Moved this up so SSAO could use it too.
			GLuint read_depth = rb->get_internal_depth();

			if (glow_enabled) {
				glow_buffers = rb->get_glow_buffers();

				GLES3::Effects::set_luminance_multiplier(tuple_get<29>(*p_render_data));

				GLES3::Effects::set_intensity(glow_intensity);
				GLES3::Effects::set_glow_bloom(glow_bloom);
				GLES3::Effects::set_glow_hdr_bleed_threshold(glow_hdr_bleed_threshold);
				GLES3::Effects::set_glow_hdr_bleed_scale(glow_hdr_bleed_scale);
				GLES3::Effects::set_glow_hdr_luminance_cap(glow_hdr_luminance_cap);
			}

			GLuint write_color = GLES3::TextureStorage::render_target_get_color(render_target);

			for (uint32_t v = 0; v < view_count; v++) {
				if (glow_enabled) {
					GLES3::Effects::process_glow(source_color, internal_size, glow_buffers, v, true);
				}

				glBindFramebuffer(GL_FRAMEBUFFER, fbos[2]);
				glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, write_color, 0, v);
				GLES3::Effects::post_copy(fbos[2], target_size, source_color, read_depth,
					ssao_enabled, ssao_quality, ssao_strength, ssao_radius, internal_size,
					tuple_get<29>(*p_render_data), glow_buffers, glow_intensity, srgb_white,
					v, true, bcs_spec_constants,
					tuple_get<0>(*p_render_data)->scaling_3d_mode !=
						RSE::VIEWPORT_SCALING_3D_MODE_NEAREST);
			}

			// Copy depth
			GLuint write_depth = GLES3::TextureStorage::render_target_get_depth(render_target);

			glBindFramebuffer(GL_READ_FRAMEBUFFER, fbos[0]);
			glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbos[1]);

			for (uint32_t v = 0; v < view_count; v++) {
				glFramebufferTextureLayer(
					GL_READ_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, read_depth, 0, v);
				glFramebufferTextureLayer(
					GL_DRAW_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, write_depth, 0, v);

				glBlitFramebuffer(0, 0, internal_size.x, internal_size.y, 0, 0, target_size.x,
					target_size.y, GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT, GL_NEAREST);
			}
		}

		glBindFramebuffer(GL_FRAMEBUFFER, fbo_rt);
		glDeleteFramebuffers(3, fbos);
	}

	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, 0);
}

template <PassMode p_pass_mode>
void RasterizerSceneGLES3::_render_list_template(RenderListParameters* p_params,
	const RenderDataGLES3* p_render_data, uint32_t p_from_element, uint32_t p_to_element,
	bool p_alpha_pass)
{
	GLuint prev_vertex_array_gl = 0;
	GLuint prev_index_array_gl = 0;

	GLES3::MaterialData* prev_material_data = nullptr;
	GLES3::ShaderData* prev_shader = nullptr;
	GeometryInstanceGLES3* prev_inst = nullptr;
	SceneShaderGLES3::ShaderVariant prev_variant = SceneShaderGLES3::ShaderVariant::MODE_COLOR;
	SceneShaderGLES3::ShaderVariant shader_variant =
		SceneShaderGLES3::MODE_COLOR; // Assigned to silence wrong -Wmaybe-initialized
	uint64_t prev_spec_constants = 0;

	// Specializations constants used by all instances in the scene.
	uint64_t base_spec_constants = tuple_get<3>(*p_params);

	if constexpr (p_pass_mode == PASS_MODE_COLOR || p_pass_mode == PASS_MODE_COLOR_TRANSPARENT) {
		glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 2);
		GLuint texture_to_bind = GLES3::TextureStorage::get_texture(
			GLES3::TextureStorage::texture_gl_get_default(GLES3::DEFAULT_GL_TEXTURE_CUBEMAP_BLACK))
									 ->tex_id;
		if (tuple_get<17>(*p_render_data).is_valid()) {
			Sky* sky = sky_owner.get_or_null(environment_get_sky(tuple_get<17>(*p_render_data)));
			if (sky && sky->radiance != 0) {
				texture_to_bind = sky->radiance;
				base_spec_constants |= SceneShaderGLES3::USE_RADIANCE_MAP;
			}
			glBindTexture(GL_TEXTURE_CUBE_MAP, texture_to_bind);
		}

		// Area Light Lookup Tables
		{ // Lookup-table for Area Lights - Linearly transformed cosines (LTC)
			if (gles_ltc_lut1_texture.is_null() || gles_ltc_lut2_texture.is_null()) {
				Ref<Image> lut1_image;
				int dimensions = LTC_LUT_DIMENSIONS;
				int lut1_bytes = 4 * dimensions * dimensions;
				size_t lut1_size = lut1_bytes * 4; // float

				Vector<uint8_t> lut1_data;
				lut1_data.resize(lut1_size);

				memcpy(lut1_data.ptrw(), LTC_LUT1, lut1_size);
				lut1_image = Image::create_from_data(
					dimensions, dimensions, false, Image::FORMAT_RGBAF, lut1_data);

				gles_ltc_lut1_texture = Renderer::texture_2d_create(lut1_image);

				int lut2_bytes = 4 * dimensions * dimensions;
				size_t lut2_size = lut2_bytes * 4;

				Ref<Image> lut2_image;
				Vector<uint8_t> lut2_data;
				lut2_data.resize(lut2_size);

				memcpy(lut2_data.ptrw(), LTC_LUT2, lut2_size);
				lut2_image = Image::create_from_data(
					dimensions, dimensions, false, Image::FORMAT_RGBAF, lut2_data);

				gles_ltc_lut2_texture = Renderer::texture_2d_create(lut2_image);
			}
		}

		glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 10);
		GLuint ltc_lut1_texture = GLES3::TextureStorage::texture_get_texid(gles_ltc_lut1_texture);
		glBindTexture(GL_TEXTURE_2D, ltc_lut1_texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 11);
		GLuint ltc_lut2_texture = GLES3::TextureStorage::texture_get_texid(gles_ltc_lut2_texture);
		glBindTexture(GL_TEXTURE_2D, ltc_lut2_texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	}
	else if constexpr (p_pass_mode == PASS_MODE_DEPTH || p_pass_mode == PASS_MODE_SHADOW) {
		shader_variant = SceneShaderGLES3::MODE_DEPTH;
	}
	else if constexpr (p_pass_mode == PASS_MODE_MOTION_VECTORS) {
		base_spec_constants |= SceneShaderGLES3::RENDER_MOTION_VECTORS;
	}

	if (tuple_get<9>(*p_render_data) > 1) {
		base_spec_constants |= SceneShaderGLES3::USE_MULTIVIEW;
	}

	bool should_request_redraw = false;
	if constexpr (p_pass_mode != PASS_MODE_DEPTH && p_pass_mode != PASS_MODE_MOTION_VECTORS) {
		// Don't count elements during depth pre-pass or motion vector pass to match the RD
		// renderers.
		if (tuple_get<30>(*p_render_data)) {
			(*tuple_get<30>(*p_render_data))[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
											[RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME] +=
				p_to_element - p_from_element;
		}
	}

	for (uint32_t i = p_from_element; i < p_to_element; i++) {
		GeometryInstanceSurface* surf = tuple_get<0>(*p_params)[i];
		GeometryInstanceGLES3* inst = surf->owner;

		if (p_pass_mode == PASS_MODE_COLOR &&
			!(surf->flags & GeometryInstanceSurface::FLAG_PASS_OPAQUE)) {
			continue; // Objects with "Depth-prepass" transparency are included in both render
					  // lists, but should only be rendered in the transparent pass
		}

		if (inst->instance_count == 0) {
			continue;
		}

		GLES3::ShaderData* shader;
		GLES3::MaterialData* material_data;
		void* mesh_surface;

		if constexpr (p_pass_mode == PASS_MODE_SHADOW) {
			shader = surf->shader_shadow;
			material_data = surf->material_shadow;
			mesh_surface = surf->surface_shadow;
		}
		else {
			if (unlikely(get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW)) {
				material_data = overdraw_material_data_ptr;
				shader = material_data->shader_data;
			}
			else if (unlikely(get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_LIGHTING)) {
				material_data = default_material_data_ptr;
				shader = material_data->shader_data;
			}
			else {
				shader = surf->shader;
				material_data = surf->material;
			}
			mesh_surface = surf->surface;
		}

		if (!mesh_surface) {
			continue;
		}

		// request a redraw if one of the shaders uses TIME
		if (shader->uses_time) {
			should_request_redraw = true;
		}

		if constexpr (p_pass_mode == PASS_MODE_COLOR_TRANSPARENT) {
			scene_state.enable_gl_depth_test(
				shader->depth_test != GLES3::ShaderData::DEPTH_TEST_DISABLED);
		}

		if (shader->depth_test == GLES3::ShaderData::DEPTH_TEST_ENABLED_INVERTED) {
			scene_state.set_gl_depth_func(GL_LESS);
		}
		else {
			scene_state.set_gl_depth_func(GL_GEQUAL);
		}

		if constexpr (p_pass_mode != PASS_MODE_SHADOW) {
			if (shader->depth_draw == GLES3::ShaderData::DEPTH_DRAW_OPAQUE) {
				scene_state.enable_gl_depth_draw(
					(p_pass_mode == PASS_MODE_COLOR && !GLES3::Config::use_depth_prepass) ||
					p_pass_mode == PASS_MODE_DEPTH || p_pass_mode == PASS_MODE_MOTION_VECTORS);
			}
			else {
				scene_state.enable_gl_depth_draw(
					shader->depth_draw == GLES3::ShaderData::DEPTH_DRAW_ALWAYS);
			}
		}

		bool uses_additive_lighting =
			(inst->light_passes.size() + tuple_get<25>(*p_render_data)) > 0;
		uses_additive_lighting = uses_additive_lighting && !shader->unshaded;

		// TODOS
		/*
		 * Still a bug when atlas space is limited. Somehow need to evict light when it doesn't have
		 * a spot on the atlas, current check isn't enough Disable depth draw
		 */

		for (int32_t pass = 0;
			 pass <
			 MAX(1, int32_t(inst->light_passes.size() + tuple_get<25>(*p_render_data)));
			 pass++) {
			if constexpr (p_pass_mode == PASS_MODE_DEPTH || p_pass_mode == PASS_MODE_SHADOW ||
						  p_pass_mode == PASS_MODE_MOTION_VECTORS) {
				if (pass > 0) {
					// Don't render shadow passes when doing depth, shadow, or motion vector pass.
					break;
				}
			}

			// Stencil.
			if (p_pass_mode != PASS_MODE_DEPTH && shader->stencil_enabled) {
				static const GLenum
					stencil_compare_table[GLES3::ShaderData::STENCIL_COMPARE_MAX] = {
						GL_LESS,
						GL_EQUAL,
						GL_LEQUAL,
						GL_GREATER,
						GL_NOTEQUAL,
						GL_GEQUAL,
						GL_ALWAYS,
					};

				GLenum stencil_compare = stencil_compare_table[shader->stencil_compare];
				GLuint stencil_compare_mask = 0;
				GLuint stencil_write_mask = 0;
				GLenum stencil_op_dpfail = GL_KEEP;
				GLenum stencil_op_dppass = GL_KEEP;

				if (shader->stencil_flags & GLES3::ShaderData::STENCIL_FLAG_READ) {
					stencil_compare_mask = 255;
				}

				if (shader->stencil_flags & GLES3::ShaderData::STENCIL_FLAG_WRITE) {
					stencil_op_dppass = GL_REPLACE;
					stencil_write_mask = 255;
				}

				if (shader->stencil_flags & GLES3::ShaderData::STENCIL_FLAG_WRITE_DEPTH_FAIL) {
					stencil_op_dpfail = GL_REPLACE;
					stencil_write_mask = 255;
				}

				scene_state.enable_gl_stencil_test(true);
				scene_state.set_gl_stencil_func(
					stencil_compare, shader->stencil_reference, stencil_compare_mask);
				scene_state.set_gl_stencil_write_mask(stencil_write_mask);
				scene_state.set_gl_stencil_op(GL_KEEP, stencil_op_dpfail, stencil_op_dppass);
			}
			else {
				scene_state.enable_gl_stencil_test(false);
			}

			if constexpr (p_pass_mode == PASS_MODE_COLOR ||
						  p_pass_mode == PASS_MODE_COLOR_TRANSPARENT) {
				if (!uses_additive_lighting && pass == 1) {
					// Don't render additive passes if not using additive lighting.
					break;
				}
				if (uses_additive_lighting && pass == 1 && !tuple_get<1>(*p_render_data)) {
					// Enable blending if in opaque pass and not already enabled.
					scene_state.enable_gl_blend(true);
				}
				if (pass < int32_t(inst->light_passes.size())) {
					RID light_instance_rid = inst->light_passes[pass].second.first;
					if (!GLES3::LightStorage::light_instance_has_shadow_atlas(
							light_instance_rid, tuple_get<19>(*p_render_data))) {
						// Shadow wasn't able to get a spot on the atlas. So skip it.
						continue;
					}
				}
				else if (pass > 0) {
					uint32_t shadow_id =
						MAX_DIRECTIONAL_LIGHTS - 1 - (pass - int32_t(inst->light_passes.size()));
					if (inst->lightmap_instance.is_valid() &&
						scene_state.directional_lights[shadow_id].bake_mode ==
							RSE::LIGHT_BAKE_STATIC) {
						// Skip shadows for static lights on meshes with a lightmap.
						continue;
					}
				}
			}

			if constexpr (p_pass_mode == PASS_MODE_COLOR ||
						  p_pass_mode == PASS_MODE_COLOR_TRANSPARENT) {
				GLES3::ShaderData::BlendMode desired_blend_mode;
				if (pass > 0) {
					desired_blend_mode = GLES3::ShaderData::BLEND_MODE_ADD;
				}
				else {
					desired_blend_mode = shader->blend_mode;
				}

				if (desired_blend_mode != scene_state.current_blend_mode) {
					switch (desired_blend_mode) {
					case GLES3::ShaderData::BLEND_MODE_MIX: {
						glBlendEquation(GL_FUNC_ADD);
						if (tuple_get<1>(*p_render_data)) {
							glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
								GL_ONE_MINUS_SRC_ALPHA);
						}
						else {
							glBlendFuncSeparate(
								GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
						}

					} break;
					case GLES3::ShaderData::BLEND_MODE_ADD: {
						glBlendEquation(GL_FUNC_ADD);
						glBlendFunc(
							p_pass_mode == PASS_MODE_COLOR_TRANSPARENT ? GL_SRC_ALPHA : GL_ONE,
							GL_ONE);

					} break;
					case GLES3::ShaderData::BLEND_MODE_SUB: {
						glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
						glBlendFunc(GL_SRC_ALPHA, GL_ONE);

					} break;
					case GLES3::ShaderData::BLEND_MODE_MUL: {
						glBlendEquation(GL_FUNC_ADD);
						if (tuple_get<1>(*p_render_data)) {
							glBlendFuncSeparate(GL_DST_COLOR, GL_ZERO, GL_DST_ALPHA, GL_ZERO);
						}
						else {
							glBlendFuncSeparate(GL_DST_COLOR, GL_ZERO, GL_ZERO, GL_ONE);
						}

					} break;
					case GLES3::ShaderData::BLEND_MODE_PREMULT_ALPHA: {
						glBlendEquation(GL_FUNC_ADD);
						glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

					} break;
					case GLES3::ShaderData::BLEND_MODE_ALPHA_TO_COVERAGE:
					default: {
						// Do nothing for now.
					} break;
					}
					scene_state.current_blend_mode = desired_blend_mode;
				}
			}

			// Find cull variant.
			RSE::CullMode cull_mode = shader->cull_mode;

			if (p_pass_mode == PASS_MODE_MATERIAL ||
				(p_pass_mode == PASS_MODE_SHADOW &&
					(surf->flags & GeometryInstanceSurface::FLAG_USES_DOUBLE_SIDED_SHADOWS))) {
				cull_mode = RSE::CULL_MODE_DISABLED;
			}
			else {
				bool mirror = inst->mirror;
				if (tuple_get<2>(*p_params)) {
					mirror = !mirror;
				}
				if (cull_mode == RSE::CULL_MODE_FRONT && mirror) {
					cull_mode = RSE::CULL_MODE_BACK;
				}
				else if (cull_mode == RSE::CULL_MODE_BACK && mirror) {
					cull_mode = RSE::CULL_MODE_FRONT;
				}
			}

			scene_state.set_gl_cull_mode(cull_mode);

			RSE::PrimitiveType primitive = surf->primitive;
			if (shader->uses_point_size) {
				primitive = RSE::PRIMITIVE_POINTS;
			}
			static const GLenum prim[5] = {
				GL_POINTS, GL_LINES, GL_LINE_STRIP, GL_TRIANGLES, GL_TRIANGLE_STRIP};
			GLenum primitive_gl = prim[int(primitive)];

			GLuint vertex_array_gl = 0;
			GLuint index_array_gl = 0;
			uint64_t vertex_input_mask = shader->vertex_input_mask;
			if (inst->lightmap_instance.is_valid() || p_pass_mode == PASS_MODE_MATERIAL) {
				vertex_input_mask |= 1 << RSE::ARRAY_TEX_UV2;
			}

			// Skeleton and blend shapes.
			if (surf->owner->mesh_instance.is_valid()) {
				GLES3::MeshStorage::mesh_instance_surface_get_vertex_arrays_and_format(
					surf->owner->mesh_instance, surf->surface_index, vertex_input_mask,
					p_pass_mode == PASS_MODE_MOTION_VECTORS, vertex_array_gl);
			}
			else {
				GLES3::MeshStorage::mesh_surface_get_vertex_arrays_and_format(mesh_surface,
					vertex_input_mask, p_pass_mode == PASS_MODE_MOTION_VECTORS, vertex_array_gl);
			}

			index_array_gl =
				GLES3::MeshStorage::mesh_surface_get_index_buffer(mesh_surface, surf->lod_index);

			if (prev_vertex_array_gl != vertex_array_gl) {
				if (vertex_array_gl != 0) {
					glBindVertexArray(vertex_array_gl);
				}
				prev_vertex_array_gl = vertex_array_gl;

				// Invalidate the previous index array
				prev_index_array_gl = 0;
			}

			bool use_wireframe = false;
			if (tuple_get<4>(*p_params) || shader->wireframe) {
				GLuint wireframe_index_array_gl =
					GLES3::MeshStorage::mesh_surface_get_index_buffer_wireframe(mesh_surface);
				if (wireframe_index_array_gl) {
					index_array_gl = wireframe_index_array_gl;
					use_wireframe = true;
				}
			}

			bool use_index_buffer = index_array_gl != 0;
			if (prev_index_array_gl != index_array_gl) {
				if (index_array_gl != 0) {
					// Bind index each time so we can use LODs
					glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, index_array_gl);
				}
				prev_index_array_gl = index_array_gl;
			}

			Transform3D world_transform;
			if (inst->store_transform_cache) {
				world_transform = inst->transform;
			}

			if (prev_material_data != material_data) {
				material_data->bind_uniforms();
				prev_material_data = material_data;
			}

			SceneShaderGLES3::ShaderVariant instance_variant = shader_variant;

			if (inst->instance_count > 0) {
				// Will need to use instancing to draw (either MultiMesh or Particles).
				instance_variant = SceneShaderGLES3::ShaderVariant(1 + int(instance_variant));
			}

			uint64_t spec_constants = base_spec_constants;

			// Set up spec constants for lighting.
			if constexpr (p_pass_mode == PASS_MODE_COLOR ||
						  p_pass_mode == PASS_MODE_COLOR_TRANSPARENT) {
				// Only check during color passes as light shader code is compiled out during
				// depth-only pass anyway.

				if (pass == 0) {
					spec_constants |= SceneShaderGLES3::BASE_PASS;

					if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_UNSHADED) {
						spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_OMNI;
						spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_SPOT;
						spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_AREA;
						spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_DIRECTIONAL;
						spec_constants |= SceneShaderGLES3::DISABLE_LIGHTMAP;
					}
					else {
						if (inst->omni_light_gl_cache.is_empty()) {
							spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_OMNI;
						}

						if (inst->spot_light_gl_cache.is_empty()) {
							spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_SPOT;
						}

						if (inst->area_light_gl_cache.is_empty()) {
							spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_AREA;
						}

						if (tuple_get<24>(*p_render_data) ==
							tuple_get<25>(*p_render_data)) {
							spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_DIRECTIONAL;
						}

						if (inst->reflection_probe_rid_cache.is_empty()) {
							// We don't have any probes.
							spec_constants |= SceneShaderGLES3::DISABLE_REFLECTION_PROBE;
						}
						else if (inst->reflection_probe_rid_cache.size() > 1) {
							// We have a second probe.
							spec_constants |= SceneShaderGLES3::SECOND_REFLECTION_PROBE;
						}

						if (inst->lightmap_instance.is_valid()) {
							spec_constants |= SceneShaderGLES3::USE_LIGHTMAP;

							GLES3::LightmapInstance* li =
								GLES3::LightStorage::get_lightmap_instance(
									inst->lightmap_instance);
							GLES3::Lightmap* lm =
								GLES3::LightStorage::get_lightmap(li->first);

							if (lm->uses_spherical_harmonics) {
								spec_constants |= SceneShaderGLES3::USE_SH_LIGHTMAP;
							}

							if (lightmap_bicubic_upscale) {
								spec_constants |= SceneShaderGLES3::LIGHTMAP_BICUBIC_FILTER;
							}
						}
						else if (inst->lightmap_sh) {
							spec_constants |= SceneShaderGLES3::USE_LIGHTMAP_CAPTURE;
						}
						else {
							spec_constants |= SceneShaderGLES3::DISABLE_LIGHTMAP;
						}

						if (tuple_get<24>(*p_render_data) > 0 &&
							is_environment(tuple_get<17>(*p_render_data)) &&
							environment_get_fog_sun_scatter(tuple_get<17>(*p_render_data)) > 0.001) {
							spec_constants |= SceneShaderGLES3::USE_SUN_SCATTER;
						}
					}
				}
				else {
					// Only base pass uses the radiance map.
					spec_constants &= ~SceneShaderGLES3::USE_RADIANCE_MAP;
					spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_OMNI;
					spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_SPOT;
					spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_AREA;
					spec_constants |= SceneShaderGLES3::DISABLE_LIGHT_DIRECTIONAL;
					spec_constants |= SceneShaderGLES3::DISABLE_REFLECTION_PROBE;

					bool disable_lightmaps = true;

					// Additive directional passes may use shadowmasks, so enable lightmaps for
					// them.
					if (pass >= int32_t(inst->light_passes.size()) &&
						inst->lightmap_instance.is_valid()) {
						GLES3::LightmapInstance* li =
							GLES3::LightStorage::get_lightmap_instance(
								inst->lightmap_instance);
						GLES3::Lightmap* lm =
							GLES3::LightStorage::get_lightmap(li->first);

						if (lm->shadowmask_mode != RSE::SHADOWMASK_MODE_NONE) {
							spec_constants |= SceneShaderGLES3::USE_LIGHTMAP;
							disable_lightmaps = false;

							if (lightmap_bicubic_upscale) {
								spec_constants |= SceneShaderGLES3::LIGHTMAP_BICUBIC_FILTER;
							}
						}
					}

					if (disable_lightmaps) {
						spec_constants |= SceneShaderGLES3::DISABLE_LIGHTMAP;
					}
				}

				if (uses_additive_lighting) {
					spec_constants |= SceneShaderGLES3::USE_ADDITIVE_LIGHTING;

					if (pass < int32_t(inst->light_passes.size())) {
						// Rendering positional lights.
						if (inst->light_passes[pass].second.second) {
							spec_constants |= SceneShaderGLES3::ADDITIVE_OMNI;
						}
						else {
							spec_constants |= SceneShaderGLES3::ADDITIVE_SPOT;
						}

						if (scene_state.positional_shadow_quality >=
							RSE::SHADOW_QUALITY_SOFT_HIGH) {
							spec_constants |= SceneShaderGLES3::SHADOW_MODE_PCF_13;
						}
						else if (scene_state.positional_shadow_quality >=
								   RSE::SHADOW_QUALITY_SOFT_LOW) {
							spec_constants |= SceneShaderGLES3::SHADOW_MODE_PCF_5;
						}
					}
					else {
						// Render directional lights.

						uint32_t shadow_id = MAX_DIRECTIONAL_LIGHTS - 1 -
											 (pass - int32_t(inst->light_passes.size()));
						if (!(scene_state.directional_lights[shadow_id].mask & inst->layer_mask)) {
							// Disable additive lighting when masks are not overlapping.
							spec_constants &= ~SceneShaderGLES3::USE_ADDITIVE_LIGHTING;
						}
						if (pass == 0 && inst->lightmap_instance.is_valid() &&
							scene_state.directional_lights[shadow_id].bake_mode ==
								RSE::LIGHT_BAKE_STATIC) {
							// Disable additive lighting with a static light and a lightmap.
							spec_constants &= ~SceneShaderGLES3::USE_ADDITIVE_LIGHTING;
						}
						if (scene_state.directional_shadows[shadow_id].shadow_split_offsets[0] ==
							scene_state.directional_shadows[shadow_id].shadow_split_offsets[1]) {
							// Orthogonal, do nothing.
						}
						else if (scene_state.directional_shadows[shadow_id]
									   .shadow_split_offsets[1] ==
								   scene_state.directional_shadows[shadow_id]
									   .shadow_split_offsets[2]) {
							spec_constants |= SceneShaderGLES3::LIGHT_USE_PSSM2;
						}
						else {
							spec_constants |= SceneShaderGLES3::LIGHT_USE_PSSM4;
						}

						if (scene_state.directional_shadows[shadow_id].blend_splits) {
							spec_constants |= SceneShaderGLES3::LIGHT_USE_PSSM_BLEND;
						}

						if (scene_state.directional_shadow_quality >=
							RSE::SHADOW_QUALITY_SOFT_HIGH) {
							spec_constants |= SceneShaderGLES3::SHADOW_MODE_PCF_13;
						}
						else if (scene_state.directional_shadow_quality >=
								   RSE::SHADOW_QUALITY_SOFT_LOW) {
							spec_constants |= SceneShaderGLES3::SHADOW_MODE_PCF_5;
						}
					}
				}
			}

			if (prev_shader != shader || prev_variant != instance_variant ||
				spec_constants != prev_spec_constants) {
				bool success = tuple_get<2>(*GLES3::MaterialStorage::shaders).version_bind_shader(
					shader->version, instance_variant, spec_constants);
				if (!success) {
					break;
				}

				float opaque_prepass_threshold = 0.0;
				if constexpr (p_pass_mode == PASS_MODE_DEPTH ||
							  p_pass_mode == PASS_MODE_MOTION_VECTORS) {
					opaque_prepass_threshold = 0.99;
				}
				else if constexpr (p_pass_mode == PASS_MODE_SHADOW) {
					opaque_prepass_threshold = 0.1;
				}

				tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
					SceneShaderGLES3::OPAQUE_PREPASS_THRESHOLD, opaque_prepass_threshold,
					shader->version, instance_variant, spec_constants);
			}

			// Pass in lighting uniforms.
			if constexpr (p_pass_mode == PASS_MODE_COLOR ||
						  p_pass_mode == PASS_MODE_COLOR_TRANSPARENT) {
				// Pass light and shadow index and bind shadow texture.
				if (uses_additive_lighting) {
					if (pass < int32_t(inst->light_passes.size())) {
						int32_t shadow_id = inst->light_passes[pass].first.second;
						if (shadow_id >= 0) {
							uint32_t light_id = inst->light_passes[pass].first.first;
							bool is_omni = inst->light_passes[pass].second.second;
							SceneShaderGLES3::Uniforms uniform_name =
								is_omni ? SceneShaderGLES3::OMNI_LIGHT_INDEX
										: SceneShaderGLES3::SPOT_LIGHT_INDEX;
							tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
								uniform_name, uint32_t(light_id), shader->version, instance_variant,
								spec_constants);
							tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
								SceneShaderGLES3::POSITIONAL_SHADOW_INDEX, uint32_t(shadow_id),
								shader->version, instance_variant, spec_constants);

							glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 3);
							RID light_instance_rid = inst->light_passes[pass].second.first;

							GLuint tex = GLES3::LightStorage::light_instance_get_shadow_texture(
												 light_instance_rid, tuple_get<19>(*p_render_data));
							if (is_omni) {
								glBindTexture(GL_TEXTURE_CUBE_MAP, tex);
							}
							else {
								glBindTexture(GL_TEXTURE_2D, tex);
							}
						}
					}
					else {
						uint32_t shadow_id = MAX_DIRECTIONAL_LIGHTS - 1 -
											 (pass - int32_t(inst->light_passes.size()));
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::DIRECTIONAL_SHADOW_INDEX, shadow_id, shader->version,
							instance_variant, spec_constants);

						GLuint tex =
							GLES3::LightStorage::directional_shadow_get_texture();
						glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 3);
						glBindTexture(GL_TEXTURE_2D, tex);

						if (inst->lightmap_instance.is_valid()) {
							// Use shadowmasks for directional light passes.
							GLES3::LightmapInstance* li =
								GLES3::LightStorage::get_lightmap_instance(
									inst->lightmap_instance);
							GLES3::Lightmap* lm =
								GLES3::LightStorage::get_lightmap(li->first);

							tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
								SceneShaderGLES3::LIGHTMAP_SLICE, inst->lightmap_slice_index,
								shader->version, instance_variant, spec_constants);

							Vector4 uv_scale(inst->lightmap_uv_scale.position.x,
								inst->lightmap_uv_scale.position.y, inst->lightmap_uv_scale.size.x,
								inst->lightmap_uv_scale.size.y);
							tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
								SceneShaderGLES3::LIGHTMAP_UV_SCALE, uv_scale, shader->version,
								instance_variant, spec_constants);

							if (lightmap_bicubic_upscale) {
								Vector2 light_texture_size(
									lm->light_texture_size.x, lm->light_texture_size.y);
								tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
									SceneShaderGLES3::LIGHTMAP_TEXTURE_SIZE, light_texture_size,
									shader->version, instance_variant, spec_constants);
							}

							tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
								SceneShaderGLES3::LIGHTMAP_SHADOWMASK_MODE,
								(uint32_t)lm->shadowmask_mode, shader->version, instance_variant,
								spec_constants);

							if (lm->shadow_texture.is_valid()) {
								tex = GLES3::TextureStorage::texture_get_texid(lm->shadow_texture);
							}
							else {
								tex = GLES3::TextureStorage::texture_get_texid(
									GLES3::TextureStorage::texture_gl_get_default(
										GLES3::DEFAULT_GL_TEXTURE_2D_ARRAY_WHITE));
							}

							glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 5);
							glBindTexture(GL_TEXTURE_2D_ARRAY, tex);
						}
					}
				}

				// Pass light count and array of light indices for base pass.
				if ((prev_inst != inst || prev_shader != shader ||
						prev_variant != instance_variant ||
						prev_spec_constants != spec_constants) &&
					pass == 0) {
					// Rebind the light indices.
					tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
						SceneShaderGLES3::OMNI_LIGHT_COUNT, inst->omni_light_gl_cache.size(),
						shader->version, instance_variant, spec_constants);
					tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
						SceneShaderGLES3::SPOT_LIGHT_COUNT, inst->spot_light_gl_cache.size(),
						shader->version, instance_variant, spec_constants);
					tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
						SceneShaderGLES3::AREA_LIGHT_COUNT, inst->area_light_gl_cache.size(),
						shader->version, instance_variant, spec_constants);

					if (inst->omni_light_gl_cache.size()) {
						glUniform1uiv(
							tuple_get<2>(*GLES3::MaterialStorage::shaders).version_get_uniform(
								SceneShaderGLES3::OMNI_LIGHT_INDICES, shader->version,
								instance_variant, spec_constants),
							inst->omni_light_gl_cache.size(), inst->omni_light_gl_cache.ptr());
					}

					if (inst->spot_light_gl_cache.size()) {
						glUniform1uiv(
							tuple_get<2>(*GLES3::MaterialStorage::shaders).version_get_uniform(
								SceneShaderGLES3::SPOT_LIGHT_INDICES, shader->version,
								instance_variant, spec_constants),
							inst->spot_light_gl_cache.size(), inst->spot_light_gl_cache.ptr());
					}

					if (inst->area_light_gl_cache.size()) {
						glUniform1uiv(
							tuple_get<2>(*GLES3::MaterialStorage::shaders).version_get_uniform(
								SceneShaderGLES3::AREA_LIGHT_INDICES, shader->version,
								instance_variant, spec_constants),
							inst->area_light_gl_cache.size(), inst->area_light_gl_cache.ptr());
					}

					if (inst->lightmap_instance.is_valid()) {
						GLES3::LightmapInstance* li =
							GLES3::LightStorage::get_lightmap_instance(
								inst->lightmap_instance);
						GLES3::Lightmap* lm =
							GLES3::LightStorage::get_lightmap(li->first);

						GLuint tex = GLES3::TextureStorage::texture_get_texid(lm->light_texture);
						glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 4);
						glBindTexture(GL_TEXTURE_2D_ARRAY, tex);

						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::LIGHTMAP_SLICE, inst->lightmap_slice_index,
							shader->version, instance_variant, spec_constants);

						Vector4 uv_scale(inst->lightmap_uv_scale.position.x,
							inst->lightmap_uv_scale.position.y, inst->lightmap_uv_scale.size.x,
							inst->lightmap_uv_scale.size.y);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::LIGHTMAP_UV_SCALE, uv_scale, shader->version,
							instance_variant, spec_constants);

						if (lightmap_bicubic_upscale) {
							Vector2 light_texture_size(
								lm->light_texture_size.x, lm->light_texture_size.y);
							tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
								SceneShaderGLES3::LIGHTMAP_TEXTURE_SIZE, light_texture_size,
								shader->version, instance_variant, spec_constants);
						}

						float exposure_normalization = 1.0;
						if (tuple_get<18>(*p_render_data).is_valid()) {
							float enf =
								RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
									tuple_get<18>(*p_render_data));
							exposure_normalization = enf / lm->baked_exposure;
						}
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::LIGHTMAP_EXPOSURE_NORMALIZATION,
							exposure_normalization, shader->version, instance_variant,
							spec_constants);

						if (lm->uses_spherical_harmonics) {
							Basis to_lm =
								li->second.basis.inverse() * tuple_get<3>(*p_render_data).basis;
							to_lm = to_lm.inverse().transposed();
							GLfloat matrix[9] = {
								(GLfloat)to_lm.rows[0][0],
								(GLfloat)to_lm.rows[1][0],
								(GLfloat)to_lm.rows[2][0],
								(GLfloat)to_lm.rows[0][1],
								(GLfloat)to_lm.rows[1][1],
								(GLfloat)to_lm.rows[2][1],
								(GLfloat)to_lm.rows[0][2],
								(GLfloat)to_lm.rows[1][2],
								(GLfloat)to_lm.rows[2][2],
							};
							glUniformMatrix3fv(
								tuple_get<2>(*GLES3::MaterialStorage::shaders).version_get_uniform(
									SceneShaderGLES3::LIGHTMAP_NORMAL_XFORM, shader->version,
									instance_variant, spec_constants),
								1, GL_FALSE, matrix);
						}

					}
					else if (inst->lightmap_sh) {
						glUniform4fv(
							tuple_get<2>(*GLES3::MaterialStorage::shaders).version_get_uniform(
								SceneShaderGLES3::LIGHTMAP_CAPTURES, shader->version,
								instance_variant, spec_constants),
							9, reinterpret_cast<const GLfloat*>(inst->lightmap_sh->data()));
					}
					prev_inst = inst;
				}
			}

			prev_shader = shader;
			prev_variant = instance_variant;
			prev_spec_constants = spec_constants;

			// Pass in reflection probe data
			if constexpr (p_pass_mode == PASS_MODE_COLOR ||
						  p_pass_mode == PASS_MODE_COLOR_TRANSPARENT) {
				if (pass == 0 && inst->reflection_probe_rid_cache.size() > 0) {
					// Setup first probe.
					{
						RID probe_rid = GLES3::LightStorage::reflection_probe_instance_get_probe(
							inst->reflection_probe_rid_cache[0]);
						GLES3::ReflectionProbe* probe =
							GLES3::LightStorage::get_reflection_probe(probe_rid);

						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE1_USE_BOX_PROJECT, probe->box_projection,
							shader->version, instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE1_BOX_EXTENTS, probe->size * 0.5,
							shader->version, instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE1_BOX_OFFSET, probe->origin_offset,
							shader->version, instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE1_EXTERIOR, !probe->interior, shader->version,
							instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE1_INTENSITY, probe->intensity,
							shader->version, instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE1_AMBIENT_MODE, int(probe->ambient_mode),
							shader->version, instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE1_AMBIENT_COLOR,
							probe->ambient_color * probe->ambient_color_energy, shader->version,
							instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE1_LOCAL_MATRIX,
							inst->reflection_probes_local_transform_cache[0], shader->version,
							instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE1_BLEND_DISTANCE, probe->blend_distance,
							shader->version, instance_variant, spec_constants);

						glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 8);
						glBindTexture(GL_TEXTURE_CUBE_MAP,
							GLES3::LightStorage::reflection_probe_instance_get_texture(
								inst->reflection_probe_rid_cache[0]));
					}

					if (inst->reflection_probe_rid_cache.size() > 1) {
						// Setup second probe.
						RID probe_rid = GLES3::LightStorage::reflection_probe_instance_get_probe(
							inst->reflection_probe_rid_cache[1]);
						GLES3::ReflectionProbe* probe =
							GLES3::LightStorage::get_reflection_probe(probe_rid);

						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE2_USE_BOX_PROJECT, probe->box_projection,
							shader->version, instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE2_BOX_EXTENTS, probe->size * 0.5,
							shader->version, instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE2_BOX_OFFSET, probe->origin_offset,
							shader->version, instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE2_EXTERIOR, !probe->interior, shader->version,
							instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE2_INTENSITY, probe->intensity,
							shader->version, instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE2_AMBIENT_MODE, int(probe->ambient_mode),
							shader->version, instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE2_AMBIENT_COLOR,
							probe->ambient_color * probe->ambient_color_energy, shader->version,
							instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE2_LOCAL_MATRIX,
							inst->reflection_probes_local_transform_cache[1], shader->version,
							instance_variant, spec_constants);
						tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
							SceneShaderGLES3::REFPROBE2_BLEND_DISTANCE, probe->blend_distance,
							shader->version, instance_variant, spec_constants);

						glActiveTexture(GL_TEXTURE0 + GLES3::Config::max_texture_image_units - 9);
						glBindTexture(GL_TEXTURE_CUBE_MAP,
							GLES3::LightStorage::reflection_probe_instance_get_texture(
								inst->reflection_probe_rid_cache[1]));

						spec_constants |= SceneShaderGLES3::SECOND_REFLECTION_PROBE;
					}
				}
			}

			if constexpr (p_pass_mode == PASS_MODE_MOTION_VECTORS) {
				if (unlikely(!inst->is_prev_transform_stored)) {
					inst->prev_transform = world_transform;
					inst->is_prev_transform_stored = true;
				}

				tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
					SceneShaderGLES3::PREV_WORLD_TRANSFORM, inst->prev_transform, shader->version,
					instance_variant, spec_constants);
				inst->prev_transform = world_transform;
			}

			tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
				SceneShaderGLES3::WORLD_TRANSFORM, world_transform, shader->version,
				instance_variant, spec_constants);
			{
				GLES3::Mesh::Surface* s = reinterpret_cast<GLES3::Mesh::Surface*>(surf->surface);
				if (s->format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) {
					tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
						SceneShaderGLES3::COMPRESSED_AABB_POSITION, s->aabb.position,
						shader->version, instance_variant, spec_constants);
					tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
						SceneShaderGLES3::COMPRESSED_AABB_SIZE, s->aabb.size, shader->version,
						instance_variant, spec_constants);
					tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
						SceneShaderGLES3::UV_SCALE, s->uv_scale, shader->version, instance_variant,
						spec_constants);
				}
				else {
					tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
						SceneShaderGLES3::COMPRESSED_AABB_POSITION, Vector3(0.0, 0.0, 0.0),
						shader->version, instance_variant, spec_constants);
					tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
						SceneShaderGLES3::COMPRESSED_AABB_SIZE, Vector3(1.0, 1.0, 1.0),
						shader->version, instance_variant, spec_constants);
					tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
						SceneShaderGLES3::UV_SCALE, Vector4(0.0, 0.0, 0.0, 0.0), shader->version,
						instance_variant, spec_constants);
				}
			}

			tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
				SceneShaderGLES3::MODEL_FLAGS, inst->flags_cache, shader->version, instance_variant,
				spec_constants);
			tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
				SceneShaderGLES3::INSTANCE_OFFSET, uint32_t(inst->shader_uniforms_offset),
				shader->version, instance_variant, spec_constants);

			if (p_pass_mode == PASS_MODE_MATERIAL) {
				tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
					SceneShaderGLES3::UV_OFFSET, tuple_get<5>(*p_params), shader->version,
					instance_variant, spec_constants);
			}
			else if (p_pass_mode == PASS_MODE_COLOR ||
					   p_pass_mode == PASS_MODE_COLOR_TRANSPARENT) {
				tuple_get<2>(*GLES3::MaterialStorage::shaders).version_set_uniform(
					SceneShaderGLES3::LAYER_MASK, inst->layer_mask, shader->version,
					instance_variant, spec_constants);
			}

			// Can be index count or vertex count
			uint32_t count = 0;
			if (surf->lod_index > 0) {
				count = surf->index_count;
			}
			else {
				count = GLES3::MeshStorage::mesh_surface_get_vertices_drawn_count(mesh_surface);
			}

			if (use_wireframe) {
				// In this case we are using index count, and we need double the indices for the
				// wireframe mesh.
				count = count * 2;
			}

			if constexpr (p_pass_mode != PASS_MODE_DEPTH &&
						  p_pass_mode != PASS_MODE_MOTION_VECTORS) {
				// Don't count draw calls during depth pre-pass or motion vector pass to match the
				// RD renderers.
				if (tuple_get<30>(*p_render_data)) {
					(*tuple_get<30>(*p_render_data))[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
							  [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME]++;
				}
			}

			if (inst->instance_count > 0) {
				// Using MultiMesh or Particles.
				// Bind instance buffers.

				GLuint instance_buffer = 0;
				uint32_t stride = 0;
				if (inst->flags_cache & INSTANCE_DATA_FLAG_PARTICLES) {
					instance_buffer = GLES3::ParticlesStorage::particles_get_gl_buffer(inst->data->base);
					stride = 16; // 12 bytes for instance transform and 4 bytes for packed color and
								 // custom.
				}
				else {
					instance_buffer = GLES3::MeshStorage::multimesh_get_gl_buffer(inst->data->base);
					stride = GLES3::MeshStorage::multimesh_get_stride(inst->data->base);
				}

				if (instance_buffer == 0) {
					// Instance buffer not initialized yet. Skip rendering for now.
					break;
				}

				bool uses_format_2d = inst->flags_cache & INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D;
				bool has_color_or_custom_data =
					(inst->flags_cache & INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR) ||
					(inst->flags_cache & INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA);
				// Current data multimesh vertex attrib data begins at index 12.
				GLES3::MeshStorage::multimesh_vertex_attrib_setup(
					instance_buffer, stride, uses_format_2d, has_color_or_custom_data, 12);

				if (p_pass_mode == PASS_MODE_MOTION_VECTORS) {
					GLuint prev_instance_buffer = 0;
					if (inst->flags_cache & INSTANCE_DATA_FLAG_PARTICLES) {
						prev_instance_buffer =
							GLES3::ParticlesStorage::particles_get_prev_gl_buffer(inst->data->base);
					}
					else {
						prev_instance_buffer =
							GLES3::MeshStorage::multimesh_get_prev_gl_buffer(inst->data->base);
					}

					if (prev_instance_buffer == 0) {
						break;
					}

					GLuint secondary_instance_buffer = 0;
					if (inst->flags_cache & INSTANCE_DATA_FLAG_PARTICLES) {
						if (GLES3::ParticlesStorage::particles_get_last_change(inst->data->base) ==
							RendererCompositor::get_frame_number()) {
							secondary_instance_buffer = prev_instance_buffer;
						}
						else {
							secondary_instance_buffer = instance_buffer;
						}
					}
					else {
						if (GLES3::MeshStorage::multimesh_get_last_change(inst->data->base) ==
							RendererCompositor::get_frame_number()) {
							secondary_instance_buffer = prev_instance_buffer;
						}
						else {
							secondary_instance_buffer = instance_buffer;
						}
					}

					// Previous data multimesh vertex attrib data begins at index 18.
					GLES3::MeshStorage::multimesh_vertex_attrib_setup(secondary_instance_buffer,
						stride, uses_format_2d, has_color_or_custom_data, 18);
				}

				if (use_wireframe) {
					glDrawElementsInstanced(
						GL_LINES, count, GL_UNSIGNED_INT, nullptr, inst->instance_count);
				}
				else {
					if (use_index_buffer) {
						glDrawElementsInstanced(primitive_gl, count,
							GLES3::MeshStorage::mesh_surface_get_index_type(mesh_surface), nullptr,
							inst->instance_count);
					}
					else {
						glDrawArraysInstanced(primitive_gl, 0, count, inst->instance_count);
					}
				}
			}
			else {
				// Using regular Mesh.
				if (use_wireframe) {
					glDrawElements(GL_LINES, count, GL_UNSIGNED_INT, nullptr);
				}
				else {
					if (use_index_buffer) {
						glDrawElements(primitive_gl, count,
							GLES3::MeshStorage::mesh_surface_get_index_type(mesh_surface), nullptr);
					}
					else {
						glDrawArrays(primitive_gl, 0, count);
					}
				}
			}

			if (inst->instance_count > 0) {
				glDisableVertexAttribArray(12);
				glDisableVertexAttribArray(13);
				glDisableVertexAttribArray(14);
				glDisableVertexAttribArray(15);
			}
		}
		if constexpr (p_pass_mode == PASS_MODE_COLOR) {
			if (uses_additive_lighting && !tuple_get<1>(*p_render_data)) {
				// Disable additive blending if enabled for additive lights.
				scene_state.enable_gl_blend(false);
			}
		}
	}

	// Make the actual redraw request
	if (should_request_redraw) {
		Renderer::redraw_request();
	}
}

void RasterizerSceneGLES3::render_material(const Transform3D& p_cam_transform,
	const Projection& p_cam_projection, bool p_cam_orthogonal,
	const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
	const Rect2i& p_region)
{
}

void RasterizerSceneGLES3::render_particle_collider_heightfield(RID p_collider,
	const Transform3D& p_transform, const PagedArray<RenderGeometryInstance*>& p_instances)
{
	ERR_FAIL_COND(!GLES3::ParticlesStorage::particles_collision_is_heightfield(p_collider));
	Vector3 extents = GLES3::ParticlesStorage::particles_collision_get_extents(p_collider) *
					  p_transform.basis.get_scale();
	Projection cm;
	cm.set_orthogonal(-extents.x, extents.x, -extents.z, extents.z, 0, extents.y * 2.0);

	Vector3 cam_pos = p_transform.origin;
	cam_pos.y += extents.y;

	Transform3D cam_xform;
	cam_xform.set_look_at(cam_pos, cam_pos - p_transform.basis.get_column(Vector3::AXIS_Y),
		-p_transform.basis.get_column(Vector3::AXIS_Z).normalized());

	GLuint fb = GLES3::ParticlesStorage::particles_collision_get_heightfield_framebuffer(p_collider);
	Size2i fb_size = GLES3::ParticlesStorage::particles_collision_get_heightfield_size(p_collider);

	RENDER_TIMESTAMP("Setup GPUParticlesCollisionHeightField3D");

	RenderDataGLES3 render_data = make_render_data_gles3();

	tuple_get<5>(render_data) = cm;
	tuple_get<3>(render_data) = cam_xform;
	tuple_get<11>(render_data)[0] = cm;
	tuple_get<4>(render_data) = tuple_get<3>(render_data).affine_inverse();
	tuple_get<6>(render_data) = true;
	tuple_get<12>(render_data) = 0.0;
	tuple_get<13>(render_data) = cm.get_z_far();
	tuple_get<8>(render_data) = cam_xform;

	tuple_get<14>(render_data) = &p_instances;

	_setup_environment(&render_data, true, Vector2(fb_size), true, Color(), false);

	PassMode pass_mode = PASS_MODE_SHADOW;

	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	render_list[RENDER_LIST_SECONDARY].sort_by_key();

	RENDER_TIMESTAMP("Render Collider Heightfield");

	glBindFramebuffer(GL_FRAMEBUFFER, fb);
	glViewport(0, 0, fb_size.width, fb_size.height);

	GLuint global_buffer = GLES3::MaterialStorage::global_shader_parameters_get_uniform_buffer();

	glBindBufferBase(GL_UNIFORM_BUFFER, SCENE_GLOBALS_UNIFORM_LOCATION, global_buffer);
	glBindBuffer(GL_UNIFORM_BUFFER, 0);

	scene_state.reset_gl_state();
	scene_state.enable_gl_depth_test(true);
	scene_state.enable_gl_depth_draw(true);
	scene_state.set_gl_depth_func(GL_GREATER);

	glDrawBuffers(0, nullptr);

	glColorMask(0, 0, 0, 0);
	RasterizerUtilGLES3::clear_depth(0.0);

	glClear(GL_DEPTH_BUFFER_BIT);

	RenderListParameters render_list_params = make_render_list_params(render_list[RENDER_LIST_SECONDARY].elements.ptr(),
		render_list[RENDER_LIST_SECONDARY].elements.size(), false, 31, false);

	_render_list_template<PASS_MODE_SHADOW>(
		&render_list_params, &render_data, 0, render_list[RENDER_LIST_SECONDARY].elements.size());

	glColorMask(1, 1, 1, 1);
	glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
}

void RasterizerSceneGLES3::_render_uv2(const PagedArray<RenderGeometryInstance*>& p_instances,
	GLuint p_framebuffer, const Rect2i& p_region)
{
	RENDER_TIMESTAMP("Setup Rendering UV2");

	RenderDataGLES3 render_data = make_render_data_gles3();
	tuple_get<14>(render_data) = &p_instances;

	scene_state.data.emissive_exposure_normalization = -1.0; // Use default exposure normalization.

	_setup_environment(&render_data, true, Vector2(1, 1), true, Color(), false);

	PassMode pass_mode = PASS_MODE_MATERIAL;

	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	render_list[RENDER_LIST_SECONDARY].sort_by_key();

	RENDER_TIMESTAMP("Render 3D Material");

	{
		glBindFramebuffer(GL_FRAMEBUFFER, p_framebuffer);
		glViewport(p_region.position.x, p_region.position.y, p_region.size.x, p_region.size.y);

		GLuint global_buffer =
			GLES3::MaterialStorage::global_shader_parameters_get_uniform_buffer();

		glBindBufferBase(GL_UNIFORM_BUFFER, SCENE_GLOBALS_UNIFORM_LOCATION, global_buffer);
		glBindBuffer(GL_UNIFORM_BUFFER, 0);

		scene_state.reset_gl_state();
		scene_state.enable_gl_depth_test(true);
		scene_state.enable_gl_depth_draw(true);
		scene_state.set_gl_depth_func(GL_GREATER);

		constexpr GLenum draw_buffers[]{
			GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3};
		glDrawBuffers(std_size(draw_buffers), draw_buffers);

		glClearColor(0.0, 0.0, 0.0, 0.0);
		RasterizerUtilGLES3::clear_depth(0.0);
		glClear(GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT);

		uint64_t base_spec_constant = 0;
		base_spec_constant |= SceneShaderGLES3::RENDER_MATERIAL;
		base_spec_constant |= SceneShaderGLES3::DISABLE_FOG;
		base_spec_constant |= SceneShaderGLES3::DISABLE_LIGHT_DIRECTIONAL;
		base_spec_constant |= SceneShaderGLES3::DISABLE_LIGHT_OMNI;
		base_spec_constant |= SceneShaderGLES3::DISABLE_LIGHT_SPOT;
		base_spec_constant |= SceneShaderGLES3::DISABLE_LIGHT_AREA;
		base_spec_constant |= SceneShaderGLES3::DISABLE_LIGHTMAP;

		RenderListParameters render_list_params = make_render_list_params(render_list[RENDER_LIST_SECONDARY].elements.ptr(),
			render_list[RENDER_LIST_SECONDARY].elements.size(), false, base_spec_constant, true,
			Vector2(0, 0));

		const int uv_offset_count = 9;
		static const Vector2 uv_offsets[uv_offset_count] = {
			Vector2(-1, 1),
			Vector2(1, 1),
			Vector2(1, -1),
			Vector2(-1, -1),
			Vector2(-1, 0),
			Vector2(1, 0),
			Vector2(0, -1),
			Vector2(0, 1),
			Vector2(0, 0),
		};

		for (int i = 0; i < uv_offset_count; i++) {
			Vector2 ofs = uv_offsets[i];
			ofs.x /= p_region.size.width;
			ofs.y /= p_region.size.height;
			tuple_get<5>(render_list_params) = ofs;
			_render_list_template<PASS_MODE_MATERIAL>(&render_list_params, &render_data, 0,
				render_list[RENDER_LIST_SECONDARY].elements.size());
		}

		tuple_get<5>(render_list_params) = Vector2(0, 0);
		tuple_get<4>(render_list_params) = false;
		_render_list_template<PASS_MODE_MATERIAL>(&render_list_params, &render_data, 0,
			render_list[RENDER_LIST_SECONDARY].elements.size());

		GLuint db = GL_COLOR_ATTACHMENT0;
		glDrawBuffers(1, &db);
		glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
	}
}

void RasterizerSceneGLES3::set_time(double p_time, double p_step)
{
	time = p_time;
	time_step = p_step;
}

void RasterizerSceneGLES3::set_debug_draw_mode(RSE::ViewportDebugDraw p_debug_draw)
{
	debug_draw = p_debug_draw;
}

Ref<RenderSceneBuffers> RasterizerSceneGLES3::render_buffers_create()
{
	Ref<RenderSceneBuffersGLES3> rb;
	rb.instantiate();
	return rb;
}

void RasterizerSceneGLES3::_render_buffers_debug_draw(
	Ref<RenderSceneBuffersGLES3> p_render_buffers, RID p_shadow_atlas, GLuint p_fbo)
{
	ERR_FAIL_COND(p_render_buffers.is_null());

	RID render_target = p_render_buffers->render_target;
	GLES3::RenderTarget* rt = GLES3::TextureStorage::get_render_target(render_target);
	ERR_FAIL_NULL(rt);

	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_SHADOW_ATLAS) {
		if (p_shadow_atlas.is_valid()) {
			// Get or create debug textures to display shadow maps as an atlas.
			GLuint shadow_atlas_texture =
				GLES3::LightStorage::shadow_atlas_get_debug_texture(p_shadow_atlas);
			GLuint shadow_atlas_fb = GLES3::LightStorage::shadow_atlas_get_debug_fb(p_shadow_atlas);

			uint32_t shadow_atlas_size = GLES3::LightStorage::shadow_atlas_get_size(p_shadow_atlas);
			uint32_t quadrant_size = shadow_atlas_size >> 1;

			glBindFramebuffer(GL_FRAMEBUFFER, shadow_atlas_fb);
			glViewport(0, 0, shadow_atlas_size, shadow_atlas_size);
			glActiveTexture(GL_TEXTURE0);
			scene_state.enable_gl_depth_draw(true);
			scene_state.set_gl_depth_func(GL_ALWAYS);
			scene_state.set_gl_cull_mode(RSE::CULL_MODE_DISABLED);

			// Loop through quadrants and copy shadows over.
			for (int quadrant = 0; quadrant < 4; quadrant++) {
				uint32_t subdivision =
					GLES3::LightStorage::shadow_atlas_get_quadrant_subdivision(p_shadow_atlas, quadrant);
				if (subdivision == 0) {
					continue;
				}

				Rect2i atlas_rect;
				Rect2 atlas_uv_rect;

				uint32_t shadow_size = (quadrant_size / subdivision);
				float size = float(shadow_size) / float(shadow_atlas_size);

				uint32_t length = GLES3::LightStorage::shadow_atlas_get_quadrant_shadows_allocated(
					p_shadow_atlas, quadrant);
				for (uint32_t shadow_idx = 0; shadow_idx < length; shadow_idx++) {
					bool is_omni = GLES3::LightStorage::shadow_atlas_get_quadrant_shadow_is_omni(
						p_shadow_atlas, quadrant, shadow_idx);

					// Calculate shadow's position in the debug atlas.
					atlas_rect.position.x = (quadrant & 1) * quadrant_size;
					atlas_rect.position.y = (quadrant >> 1) * quadrant_size;

					atlas_rect.position.x += (shadow_idx % subdivision) * shadow_size;
					atlas_rect.position.y += (shadow_idx / subdivision) * shadow_size;

					atlas_uv_rect.position =
						Vector2(atlas_rect.position) / float(shadow_atlas_size);

					atlas_uv_rect.size = Vector2(size, size);

					GLuint shadow_tex = GLES3::LightStorage::shadow_atlas_get_quadrant_shadow_texture(
						p_shadow_atlas, quadrant, shadow_idx);
					// Copy from shadowmap to debug atlas.
					if (is_omni) {
						glBindTexture(GL_TEXTURE_CUBE_MAP, shadow_tex);
						glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_MODE, GL_NONE);

						GLES3::Effects::copy_cube_to_rect(atlas_uv_rect);

						glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_MODE,
							GL_COMPARE_REF_TO_TEXTURE);
						glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_FUNC, GL_GREATER);
					}
					else {
						glBindTexture(GL_TEXTURE_2D, shadow_tex);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);

						GLES3::Effects::copy_to_rect(atlas_uv_rect);

						glTexParameteri(
							GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_GREATER);
					}
				}
			}

			// Set back to FBO
			glBindFramebuffer(GL_FRAMEBUFFER, p_fbo);
			Size2i size = p_render_buffers->get_internal_size();
			glViewport(0, 0, size.width, size.height);
			glBindTexture(GL_TEXTURE_2D, shadow_atlas_texture);

			GLES3::Effects::copy_to_rect(Rect2(Vector2(), Vector2(0.5, 0.5)));
			glBindTexture(GL_TEXTURE_2D, 0);
			glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
		}
	}
	if (debug_draw == RSE::VIEWPORT_DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS) {
		if (GLES3::LightStorage::directional_shadow_get_texture() != 0) {
			GLuint shadow_atlas_texture = GLES3::LightStorage::directional_shadow_get_texture();
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, shadow_atlas_texture);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GL_RED);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, GL_RED);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_RED);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ONE);

			scene_state.enable_gl_depth_test(false);
			scene_state.enable_gl_depth_draw(false);

			GLES3::Effects::copy_to_rect(Rect2(Vector2(), Vector2(0.5, 0.5)));
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, GL_RED);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, GL_GREEN);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, GL_BLUE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ALPHA);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_GREATER);
			glBindTexture(GL_TEXTURE_2D, 0);
		}
	}
}

void RasterizerSceneGLES3::gi_set_use_half_resolution(bool p_enable) {}

void RasterizerSceneGLES3::screen_space_roughness_limiter_set_active(
	bool p_enable, float p_amount, float p_curve)
{
}

bool RasterizerSceneGLES3::screen_space_roughness_limiter_is_active() const { return false; }

void RasterizerSceneGLES3::sub_surface_scattering_set_quality(
	RSE::SubSurfaceScatteringQuality p_quality)
{
}

void RasterizerSceneGLES3::sub_surface_scattering_set_scale(float p_scale, float p_depth_scale) {}

bool RasterizerSceneGLES3::free(RID p_rid)
{
	if (is_environment(p_rid)) {
		environment_free(p_rid);
	}
	else if (sky_owner.owns(p_rid)) {
		Sky* sky = sky_owner.get_or_null(p_rid);
		ERR_FAIL_NULL_V(sky, false);
		_free_sky_data(sky);
		sky_owner.free(p_rid);
	}
	else if (GLES3::LightStorage::owns_light_instance(p_rid)) {
		GLES3::LightStorage::light_instance_free(p_rid);
	}
	else if (RendererCameraAttributes::owns_camera_attributes(p_rid)) {
		// not much to delete, just free it
		RendererCameraAttributes::camera_attributes_free(p_rid);
	}
	else if (is_compositor(p_rid)) {
		compositor_free(p_rid);
	}
	else if (is_compositor_effect(p_rid)) {
		compositor_effect_free(p_rid);
	}
	else {
		return false;
	}
	return true;
}

void RasterizerSceneGLES3::update() { _update_dirty_skys(); }

void RasterizerSceneGLES3::sdfgi_set_debug_probe_select(
	const Vector3& p_position, const Vector3& p_dir)
{
}

void RasterizerSceneGLES3::decals_set_filter(RSE::DecalFilter p_filter) {}

void RasterizerSceneGLES3::light_projectors_set_filter(RSE::LightProjectorFilter p_filter) {}

void RasterizerSceneGLES3::lightmaps_set_bicubic_filter(bool p_enable)
{
	lightmap_bicubic_upscale = p_enable;
}

void RasterizerSceneGLES3::material_set_use_debanding(bool p_enable)
{
	// Material debanding not yet implemented.
}

RasterizerSceneGLES3::RasterizerSceneGLES3(GLES3::TextureStorage* p_texture_storage,
    GLES3::MaterialStorage* p_material_storage, GLES3::LightStorage* p_light_storage)
{
    scene_pass = 0;

    cull_argument.set_page_pool(&cull_argument_pool);

    {
        // Setup Lights
        int max_ubo_lights = GLES3::Config::max_uniform_buffer_size > 0
            ? (GLES3::Config::max_uniform_buffer_size / (int)sizeof(RasterizerSceneGLES3::LightData))
            : 512;

        if (GLES3::Config::max_renderable_lights <= 0) {
            GLES3::Config::max_renderable_lights = 512;
        }
        GLES3::Config::max_renderable_lights =
            CLAMP(GLES3::Config::max_renderable_lights, 1, max_ubo_lights);

        if (GLES3::Config::max_lights_per_object <= 0) {
            GLES3::Config::max_lights_per_object = 8;
        }
        GLES3::Config::max_lights_per_object =
            CLAMP(GLES3::Config::max_lights_per_object, 1, GLES3::Config::max_renderable_lights);

        uint32_t light_buffer_size = GLES3::Config::max_renderable_lights * sizeof(LightData);
        scene_state.omni_lights = memnew_arr(LightData, GLES3::Config::max_renderable_lights);
        scene_state.omni_light_sort =
            memnew_arr(InstanceSort<GLES3::LightInstance>, GLES3::Config::max_renderable_lights);
        glGenBuffers(1, &scene_state.omni_light_buffer);
        glBindBuffer(GL_UNIFORM_BUFFER, scene_state.omni_light_buffer);
        GLES3::Utilities::buffer_allocate_data(GL_UNIFORM_BUFFER, scene_state.omni_light_buffer,
            light_buffer_size, nullptr, GL_STREAM_DRAW, "OmniLight UBO");

        scene_state.spot_lights = memnew_arr(LightData, GLES3::Config::max_renderable_lights);
        scene_state.spot_light_sort =
            memnew_arr(InstanceSort<GLES3::LightInstance>, GLES3::Config::max_renderable_lights);
        glGenBuffers(1, &scene_state.spot_light_buffer);
        glBindBuffer(GL_UNIFORM_BUFFER, scene_state.spot_light_buffer);
        GLES3::Utilities::buffer_allocate_data(GL_UNIFORM_BUFFER, scene_state.spot_light_buffer,
            light_buffer_size, nullptr, GL_STREAM_DRAW, "SpotLight UBO");

        scene_state.area_lights = memnew_arr(LightData, GLES3::Config::max_renderable_lights);
        scene_state.area_light_sort =
            memnew_arr(InstanceSort<GLES3::LightInstance>, GLES3::Config::max_renderable_lights);
        glGenBuffers(1, &scene_state.area_light_buffer);
        glBindBuffer(GL_UNIFORM_BUFFER, scene_state.area_light_buffer);
        GLES3::Utilities::buffer_allocate_data(GL_UNIFORM_BUFFER, scene_state.area_light_buffer,
            light_buffer_size, nullptr, GL_STREAM_DRAW, "AreaLight UBO");

        uint32_t directional_light_buffer_size =
            MAX_DIRECTIONAL_LIGHTS * sizeof(DirectionalLightData);
        scene_state.directional_lights = memnew_arr(DirectionalLightData, MAX_DIRECTIONAL_LIGHTS);
        glGenBuffers(1, &scene_state.directional_light_buffer);
        glBindBuffer(GL_UNIFORM_BUFFER, scene_state.directional_light_buffer);
        GLES3::Utilities::buffer_allocate_data(GL_UNIFORM_BUFFER,
            scene_state.directional_light_buffer, directional_light_buffer_size, nullptr,
            GL_STREAM_DRAW, "DirectionalLight UBO");

        uint32_t shadow_buffer_size =
            GLES3::Config::max_renderable_lights * sizeof(ShadowData) * 2;
        scene_state.positional_shadows =
            memnew_arr(ShadowData, GLES3::Config::max_renderable_lights * 2);
        glGenBuffers(1, &scene_state.positional_shadow_buffer);
        glBindBuffer(GL_UNIFORM_BUFFER, scene_state.positional_shadow_buffer);
        GLES3::Utilities::buffer_allocate_data(GL_UNIFORM_BUFFER,
            scene_state.positional_shadow_buffer, shadow_buffer_size, nullptr, GL_STREAM_DRAW,
            "Positional Shadow UBO");

        uint32_t directional_shadow_buffer_size =
            MAX_DIRECTIONAL_LIGHTS * sizeof(DirectionalShadowData);
        scene_state.directional_shadows = memnew_arr(DirectionalShadowData, MAX_DIRECTIONAL_LIGHTS);
        glGenBuffers(1, &scene_state.directional_shadow_buffer);
        glBindBuffer(GL_UNIFORM_BUFFER, scene_state.directional_shadow_buffer);
        GLES3::Utilities::buffer_allocate_data(GL_UNIFORM_BUFFER,
            scene_state.directional_shadow_buffer, directional_shadow_buffer_size, nullptr,
            GL_STREAM_DRAW, "Directional Shadow UBO");

        glBindBuffer(GL_UNIFORM_BUFFER, 0);
    }

    {
        sky_globals_max_directional_lights = 4;
        uint32_t directional_light_buffer_size =
            sky_globals_max_directional_lights * sizeof(DirectionalLightData);
        sky_globals_directional_lights =
            memnew_arr(DirectionalLightData, sky_globals_max_directional_lights);
        sky_globals_last_frame_directional_lights =
            memnew_arr(DirectionalLightData, sky_globals_max_directional_lights);
        sky_globals_last_frame_directional_light_count = sky_globals_max_directional_lights + 1;
        glGenBuffers(1, &sky_globals_directional_light_buffer);
        glBindBuffer(GL_UNIFORM_BUFFER, sky_globals_directional_light_buffer);
        GLES3::Utilities::buffer_allocate_data(GL_UNIFORM_BUFFER,
            sky_globals_directional_light_buffer, directional_light_buffer_size, nullptr,
            GL_STREAM_DRAW, "Sky DirectionalLight UBO");

        glBindBuffer(GL_UNIFORM_BUFFER, 0);
    }

    {
        String global_defines;
        global_defines +=
            "#define MAX_GLOBAL_SHADER_UNIFORMS 256\n"; // TODO: this is arbitrary for now
        global_defines += "\n#define MAX_LIGHT_DATA_STRUCTS " +
            itos(MAX(1, GLES3::Config::max_renderable_lights)) + "\n";
        global_defines +=
            "\n#define MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS " + itos(MAX(1, MAX_DIRECTIONAL_LIGHTS)) + "\n";
        global_defines += "\n#define MAX_FORWARD_LIGHTS " +
            itos(MAX(1, GLES3::Config::max_lights_per_object)) + "u\n";
        global_defines +=
            "\n#define MAX_ROUGHNESS_LOD " + itos(sky_globals_roughness_layers - 1) + ".0\n";
        if (GLES3::Config::force_vertex_shading) {
            global_defines += "\n#define USE_VERTEX_LIGHTING\n";
        }
        if (!GLES3::Config::specular_occlusion) {
            global_defines += "\n#define SPECULAR_OCCLUSION_DISABLED\n";
        }
        tuple_get<2>(*GLES3::MaterialStorage::shaders).initialize(global_defines);
        scene_globals_shader_default_version =
            tuple_get<2>(*GLES3::MaterialStorage::shaders).version_create();
        tuple_get<2>(*GLES3::MaterialStorage::shaders).version_bind_shader(
            scene_globals_shader_default_version, SceneShaderGLES3::MODE_COLOR);
    }

    {
        // default material and shader
        scene_globals_default_shader = GLES3::MaterialStorage::shader_allocate();
        GLES3::MaterialStorage::shader_initialize(scene_globals_default_shader);
        GLES3::MaterialStorage::shader_set_code(scene_globals_default_shader, R"(
// Default 3D material shader (Compatibility).

shader_type spatial;

void vertex() {
    ROUGHNESS = 0.8;
}

void fragment() {
    ALBEDO = vec3(0.6);
    ROUGHNESS = 0.8;
    METALLIC = 0.2;
}
)");
        scene_globals_default_material = GLES3::MaterialStorage::material_allocate();
        GLES3::MaterialStorage::material_initialize(scene_globals_default_material);
        GLES3::MaterialStorage::material_set_shader(
            scene_globals_default_material, scene_globals_default_shader);
        default_material_data_ptr = GLES3::MaterialStorage::material_get_data(
            scene_globals_default_material, RSE::SHADER_SPATIAL);
    }

    {
        // Overdraw material and shader.
        scene_globals_overdraw_shader = GLES3::MaterialStorage::shader_allocate();
        GLES3::MaterialStorage::shader_initialize(scene_globals_overdraw_shader);
        GLES3::MaterialStorage::shader_set_code(scene_globals_overdraw_shader, R"(
// 3D editor Overdraw debug draw mode shader (Compatibility).

shader_type spatial;

render_mode blend_add, unshaded, fog_disabled;

void fragment() {
    ALBEDO = vec3(0.4, 0.8, 0.8);
    ALPHA = 0.2;
}
)");
        scene_globals_overdraw_material = GLES3::MaterialStorage::material_allocate();
        GLES3::MaterialStorage::material_initialize(scene_globals_overdraw_material);
        GLES3::MaterialStorage::material_set_shader(
            scene_globals_overdraw_material, scene_globals_overdraw_shader);
        overdraw_material_data_ptr = GLES3::MaterialStorage::material_get_data(
            scene_globals_overdraw_material, RSE::SHADER_SPATIAL);
    }

    {
        String global_defines;
        global_defines +=
            "#define MAX_GLOBAL_SHADER_UNIFORMS 256\n"; // TODO: this is arbitrary for now
        global_defines += "\n#define MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS " +
                          itos(sky_globals_max_directional_lights) + "\n";
        tuple_get<1>(*GLES3::MaterialStorage::shaders).initialize(global_defines);
        sky_globals_shader_default_version =
            tuple_get<1>(*GLES3::MaterialStorage::shaders).version_create();
    }

    {
        sky_globals_default_shader = GLES3::MaterialStorage::shader_allocate();

        GLES3::MaterialStorage::shader_initialize(sky_globals_default_shader);

        GLES3::MaterialStorage::shader_set_code(sky_globals_default_shader, R"(
// Default sky shader.

shader_type sky;

void sky() {
    COLOR = vec3(0.0);
}
)");
        sky_globals_default_material = GLES3::MaterialStorage::material_allocate();
        GLES3::MaterialStorage::material_initialize(sky_globals_default_material);

        GLES3::MaterialStorage::material_set_shader(
            sky_globals_default_material, sky_globals_default_shader);
    }
    {
        sky_globals_fog_shader = GLES3::MaterialStorage::shader_allocate();
        GLES3::MaterialStorage::shader_initialize(sky_globals_fog_shader);

        GLES3::MaterialStorage::shader_set_code(sky_globals_fog_shader, R"(
// Default clear color sky shader.

shader_type sky;

uniform vec4 clear_color;

void sky() {
    COLOR = clear_color.rgb;
}
)");
        sky_globals_fog_material = GLES3::MaterialStorage::material_allocate();
        GLES3::MaterialStorage::material_initialize(sky_globals_fog_material);

        GLES3::MaterialStorage::material_set_shader(
            sky_globals_fog_material, sky_globals_fog_shader);
    }

    {
        glGenVertexArrays(1, &sky_globals_screen_triangle_array);
        glBindVertexArray(sky_globals_screen_triangle_array);
        glGenBuffers(1, &sky_globals_screen_triangle);
        glBindBuffer(GL_ARRAY_BUFFER, sky_globals_screen_triangle);

        const float qv[6] = {
            -1.0f,
            -1.0f,
            3.0f,
            -1.0f,
            -1.0f,
            3.0f,
        };

        GLES3::Utilities::buffer_allocate_data(GL_ARRAY_BUFFER, sky_globals_screen_triangle,
            sizeof(float) * 6, qv, GL_STATIC_DRAW, "Screen triangle vertex buffer");

        glVertexAttribPointer(RSE::ARRAY_VERTEX, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 2, nullptr);
        glEnableVertexAttribArray(RSE::ARRAY_VERTEX);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0); // unbind
    }

#ifdef GL_API_ENABLED
    if (RasterizerUtilGLES3::is_gles_over_gl()) {
        glEnable(_EXT_TEXTURE_CUBE_MAP_SEAMLESS);
    }
#endif // GL_API_ENABLED

    // MultiMesh may read from color when color is disabled, so make sure that the color defaults to
    // white instead of black;
    glVertexAttrib4f(RSE::ARRAY_COLOR, 1.0, 1.0, 1.0, 1.0);
}

RasterizerSceneGLES3::~RasterizerSceneGLES3()
{
    printf("[LIFECYCLE 3] ~RasterizerSceneGLES3 running on %p, vptr=%p\n", (void*)this, *(void**)this);
    fflush(stdout);
    // ... rest of destructor
	if (gles_ltc_lut1_texture.is_valid()) {
		Renderer::free_rid(gles_ltc_lut1_texture);
	}
	if (gles_ltc_lut2_texture.is_valid()) {
		Renderer::free_rid(gles_ltc_lut2_texture);
	}

	GLES3::Utilities::buffer_free_data(scene_state.directional_light_buffer);
	GLES3::Utilities::buffer_free_data(scene_state.omni_light_buffer);
	GLES3::Utilities::buffer_free_data(scene_state.spot_light_buffer);
	GLES3::Utilities::buffer_free_data(scene_state.area_light_buffer);
	GLES3::Utilities::buffer_free_data(scene_state.positional_shadow_buffer);
	GLES3::Utilities::buffer_free_data(scene_state.directional_shadow_buffer);
	memdelete_arr(scene_state.directional_lights);
	memdelete_arr(scene_state.omni_lights);
	memdelete_arr(scene_state.spot_lights);
	memdelete_arr(scene_state.area_lights);
	memdelete_arr(scene_state.omni_light_sort);
	memdelete_arr(scene_state.spot_light_sort);
	memdelete_arr(scene_state.area_light_sort);
	memdelete_arr(scene_state.positional_shadows);
	memdelete_arr(scene_state.directional_shadows);

	// Scene Shader
	tuple_get<2>(*GLES3::MaterialStorage::shaders).version_free(
		scene_globals_shader_default_version);
	GLES3::MaterialStorage::material_free(scene_globals_default_material);
	GLES3::MaterialStorage::shader_free(scene_globals_default_shader);

	// Overdraw Shader
	GLES3::MaterialStorage::material_free(scene_globals_overdraw_material);
	GLES3::MaterialStorage::shader_free(scene_globals_overdraw_shader);

	// Sky Shader
	tuple_get<1>(*GLES3::MaterialStorage::shaders).version_free(sky_globals_shader_default_version);
	GLES3::MaterialStorage::material_free(sky_globals_default_material);
	GLES3::MaterialStorage::shader_free(sky_globals_default_shader);
	GLES3::MaterialStorage::material_free(sky_globals_fog_material);
	GLES3::MaterialStorage::shader_free(sky_globals_fog_shader);
	GLES3::Utilities::buffer_free_data(sky_globals_screen_triangle);
	glDeleteVertexArrays(1, &sky_globals_screen_triangle_array);
	GLES3::Utilities::buffer_free_data(sky_globals_directional_light_buffer);
	memdelete_arr(sky_globals_directional_lights);
	memdelete_arr(sky_globals_last_frame_directional_lights);

	// UBOs
	if (scene_state.ubo_buffer != 0) {
		GLES3::Utilities::buffer_free_data(scene_state.ubo_buffer);
	}

	if (scene_state.prev_ubo_buffer != 0) {
		GLES3::Utilities::buffer_free_data(scene_state.prev_ubo_buffer);
	}

	if (scene_state.multiview_buffer != 0) {
		GLES3::Utilities::buffer_free_data(scene_state.multiview_buffer);
	}

	if (scene_state.prev_multiview_buffer != 0) {
		GLES3::Utilities::buffer_free_data(scene_state.prev_multiview_buffer);
	}

	if (scene_state.tonemap_buffer != 0) {
		GLES3::Utilities::buffer_free_data(scene_state.tonemap_buffer);
	}

	scene_pass = 0;
}

// ---------------------------------------------------------------------------
// GLES3::Fog & GLES3::GI Stubs
// ---------------------------------------------------------------------------

void GLES3::Fog::initialize() {}

void GLES3::Fog::finalize() {}

bool GLES3::Fog::free(RID p_rid) { return false; }

bool GLES3::Fog::owns_fog_volume(RID p_rid) { return false; }

RID GLES3::Fog::fog_volume_allocate() { return RID(); }

void GLES3::Fog::fog_volume_initialize(RID p_rid) {}

void GLES3::Fog::fog_volume_free(RID p_rid) {}

void GLES3::Fog::fog_volume_set_shape(RID p_fog_volume, RSE::FogVolumeShape p_shape) {}

void GLES3::Fog::fog_volume_set_size(RID p_fog_volume, const Vector3& p_size) {}

void GLES3::Fog::fog_volume_set_material(RID p_fog_volume, RID p_material) {}

AABB GLES3::Fog::fog_volume_get_aabb(RID p_fog_volume) { return AABB(); }

RSE::FogVolumeShape GLES3::Fog::fog_volume_get_shape(RID p_fog_volume)
{
	return RSE::FOG_VOLUME_SHAPE_ELLIPSOID;
}

// GLES3::GI

void GLES3::GI::initialize() {}

void GLES3::GI::finalize() {}

bool GLES3::GI::free(RID p_rid) { return false; }

bool GLES3::GI::owns_voxel_gi(RID p_rid) { return false; }

RID GLES3::GI::voxel_gi_allocate() { return RID(); }

void GLES3::GI::voxel_gi_free(RID p_rid) {}

void GLES3::GI::voxel_gi_initialize(RID p_rid) {}

void GLES3::GI::voxel_gi_allocate_data(RID p_voxel_gi, const Transform3D& p_to_cell_xform,
	const AABB& p_aabb, const Vector3i& p_octree_size, const Vector<uint8_t>& p_octree_cells,
	const Vector<uint8_t>& p_data_cells, const Vector<uint8_t>& p_distance_field,
	const Vector<int>& p_level_counts)
{
}

AABB GLES3::GI::voxel_gi_get_bounds(RID p_voxel_gi) { return AABB(); }

Vector3i GLES3::GI::voxel_gi_get_octree_size(RID p_voxel_gi) { return Vector3i(); }

Vector<uint8_t> GLES3::GI::voxel_gi_get_octree_cells(RID p_voxel_gi) { return Vector<uint8_t>(); }

Vector<uint8_t> GLES3::GI::voxel_gi_get_data_cells(RID p_voxel_gi) { return Vector<uint8_t>(); }

Vector<uint8_t> GLES3::GI::voxel_gi_get_distance_field(RID p_voxel_gi) { return Vector<uint8_t>(); }

Vector<int> GLES3::GI::voxel_gi_get_level_counts(RID p_voxel_gi) { return Vector<int>(); }

Transform3D GLES3::GI::voxel_gi_get_to_cell_xform(RID p_voxel_gi) { return Transform3D(); }

void GLES3::GI::voxel_gi_set_dynamic_range(RID p_voxel_gi, float p_range) {}

float GLES3::GI::voxel_gi_get_dynamic_range(RID p_voxel_gi) { return 0.0f; }

void GLES3::GI::voxel_gi_set_propagation(RID p_voxel_gi, float p_range) {}

float GLES3::GI::voxel_gi_get_propagation(RID p_voxel_gi) { return 0.0f; }

void GLES3::GI::voxel_gi_set_energy(RID p_voxel_gi, float p_range) {}

float GLES3::GI::voxel_gi_get_energy(RID p_voxel_gi) { return 0.0f; }

void GLES3::GI::voxel_gi_set_baked_exposure_normalization(RID p_voxel_gi, float p_baked_exposure) {}

float GLES3::GI::voxel_gi_get_baked_exposure_normalization(RID p_voxel_gi) { return 1.0f; }

void GLES3::GI::voxel_gi_set_bias(RID p_voxel_gi, float p_range) {}

float GLES3::GI::voxel_gi_get_bias(RID p_voxel_gi) { return 0.0f; }

void GLES3::GI::voxel_gi_set_normal_bias(RID p_voxel_gi, float p_range) {}

float GLES3::GI::voxel_gi_get_normal_bias(RID p_voxel_gi) { return 0.0f; }

void GLES3::GI::voxel_gi_set_interior(RID p_voxel_gi, bool p_enable) {}

bool GLES3::GI::voxel_gi_is_interior(RID p_voxel_gi) { return false; }

void GLES3::GI::voxel_gi_set_use_two_bounces(RID p_voxel_gi, bool p_enable) {}

bool GLES3::GI::voxel_gi_is_using_two_bounces(RID p_voxel_gi) { return false; }

uint32_t GLES3::GI::voxel_gi_get_version(RID p_voxel_gi) { return 0; }

void GLES3::GI::sdfgi_reset() {}

#endif // GLES3_ENABLED

// ---------------------------------------------------------------------------
// RasterizerUtilGLES3
// ---------------------------------------------------------------------------

#if defined(GLES3_ENABLED)

bool RasterizerUtilGLES3::gles_over_gl = true;

void RasterizerUtilGLES3::clear_depth(float p_depth)
{
#ifdef GL_API_ENABLED
	if (RasterizerUtilGLES3::is_gles_over_gl()) {
		glClearDepth(p_depth);
	}
#endif // GL_API_ENABLED
#ifdef GLES_API_ENABLED
	if (!RasterizerUtilGLES3::is_gles_over_gl()) {
		glClearDepthf(p_depth);
	}
#endif // GLES_API_ENABLED
}

void RasterizerUtilGLES3::clear_stencil(int32_t p_stencil)
{
	glClearStencil(p_stencil);
}

// ---------------------------------------------------------------------------
// GLES3::Config — Capabilities, Extensions & Driver Workarounds
// ---------------------------------------------------------------------------

#ifdef GLES3_ENABLED

#ifdef WEB_ENABLED
#include <emscripten/html5_webgl.h>
#endif

using namespace GLES3;

#define _GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF

void Config::initialize()
{
	if (_initialized) {
		return;
	}
	_initialized = true;

	extensions.clear();
	polyfill_half2float = true;
	disable_particles_workaround = false;
	disable_transform_feedback_shader_cache = false;

#ifdef WEB_ENABLED
	// Starting with Emscripten 3.1.51, glGetStringi(GL_EXTENSIONS, i) will only ever return
	// a fixed list of extensions, regardless of what additional extensions are enabled. This
	// isn't very useful for us in determining which extensions we can rely on here. So, instead
	// we use emscripten_webgl_get_supported_extensions() to get all supported extensions, which
	// is what Emscripten 3.1.50 and earlier do.
	{
		char* extension_array_string = emscripten_webgl_get_supported_extensions();
		PackedStringArray extension_array = String((const char*)extension_array_string).split(" ");
		extensions.reserve(extension_array.size() * 2);
		for (const String& s : extension_array) {
			extensions.insert(s);
			extensions.insert("GL_" + s);
		}
		free(extension_array_string);
	}
#else
	{
		GLint max_extensions = 0;
		glGetIntegerv(GL_NUM_EXTENSIONS, &max_extensions);
		for (int i = 0; i < max_extensions; i++) {
			const GLubyte* s = glGetStringi(GL_EXTENSIONS, i);
			if (!s) {
				break;
			}
			extensions.insert((const char*)s);
		}
	}
#endif

	bptc_supported = extensions.has("GL_ARB_texture_compression_bptc") ||
					 extensions.has("GL_EXT_texture_compression_bptc");
	astc_3d_supported = extensions.has("GL_OES_texture_compression_astc");
	astc_hdr_supported = astc_3d_supported || extensions.has("GL_KHR_texture_compression_astc_hdr");
	astc_layered_supported =
		astc_hdr_supported || extensions.has("GL_KHR_texture_compression_astc_sliced_3d");
	astc_supported = astc_layered_supported ||
					 extensions.has("GL_KHR_texture_compression_astc_ldr") ||
					 extensions.has("WEBGL_compressed_texture_astc");

	if (RasterizerUtilGLES3::is_gles_over_gl()) {
		float_texture_supported = true;
		float_texture_linear_supported = true;
		etc2_supported = false;
		s3tc_supported = true;
		rgtc_supported = true; // RGTC - core since OpenGL version 3.0
		srgb_framebuffer_supported = true;
		unorm16_texture_supported = true;
	}
	else {
		float_texture_supported = extensions.has("GL_EXT_color_buffer_float");
		float_texture_linear_supported = extensions.has("GL_OES_texture_float_linear");
		etc2_supported = true;
#if defined(ANDROID_ENABLED) || defined(IOS_ENABLED)
		s3tc_supported = false;
#else
		s3tc_supported = extensions.has("GL_EXT_texture_compression_dxt1") ||
						 extensions.has("GL_EXT_texture_compression_s3tc") ||
						 extensions.has("WEBGL_compressed_texture_s3tc");
#endif
		rgtc_supported = extensions.has("GL_EXT_texture_compression_rgtc") ||
						 extensions.has("GL_ARB_texture_compression_rgtc");
		srgb_framebuffer_supported = extensions.has("GL_EXT_sRGB_write_control");
		unorm16_texture_supported = extensions.has("GL_EXT_texture_norm16");
	}

	glGetIntegerv(GL_MAX_VERTEX_TEXTURE_IMAGE_UNITS, &max_vertex_texture_image_units);
	glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &max_texture_image_units);
	glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_texture_size);
	glGetIntegerv(GL_MAX_VIEWPORT_DIMS, max_viewport_size);
	glGetIntegerv(GL_MAX_VERTEX_ATTRIBS, &max_vertex_attribs);
	glGetInteger64v(GL_MAX_UNIFORM_BLOCK_SIZE, &max_uniform_buffer_size);
	GLint max_vertex_output;
	glGetIntegerv(GL_MAX_VERTEX_OUTPUT_COMPONENTS, &max_vertex_output);
	GLint max_fragment_input;
	glGetIntegerv(GL_MAX_FRAGMENT_INPUT_COMPONENTS, &max_fragment_input);
	max_shader_varyings = (uint32_t)MIN(max_vertex_output, max_fragment_input) / 4;

	// sanity clamp buffer size to 16K..1MB
	max_uniform_buffer_size = CLAMP(max_uniform_buffer_size, 16384, 1048576);

	support_anisotropic_filter = extensions.has("GL_EXT_texture_filter_anisotropic");
	if (support_anisotropic_filter) {
		glGetFloatv(_GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &anisotropic_level);
	}

	glGetIntegerv(GL_MAX_SAMPLES, &msaa_max_samples);
#ifdef WEB_ENABLED
	msaa_supported = (msaa_max_samples > 0);
#else
	msaa_supported = true;
#endif
#ifndef IOS_ENABLED
#ifdef WEB_ENABLED
	msaa_multiview_supported = extensions.has("OCULUS_multiview");
	rt_msaa_multiview_supported = msaa_multiview_supported;
#else
	msaa_multiview_supported = extensions.has("GL_EXT_multiview_texture_multisample");
#endif

	multiview_supported = extensions.has("OCULUS_multiview") ||
						  extensions.has("GL_OVR_multiview2") || extensions.has("GL_OVR_multiview");
#endif

#ifdef ANDROID_ENABLED
	// These are GLES only
	rt_msaa_supported = extensions.has("GL_EXT_multisampled_render_to_texture");
	rt_msaa_multiview_supported = extensions.has("GL_OVR_multiview_multisampled_render_to_texture");
	external_texture_supported = extensions.has("GL_OES_EGL_image_external_essl3");

	if (multiview_supported) {
		eglFramebufferTextureMultiviewOVR =
			(PFNGLFRAMEBUFFERTEXTUREMULTIVIEWOVRPROC)eglGetProcAddress(
				"glFramebufferTextureMultiviewOVR");
		if (eglFramebufferTextureMultiviewOVR == nullptr) {
			multiview_supported = false;
		}
	}

	if (msaa_multiview_supported) {
		eglTexStorage3DMultisample =
			(PFNGLTEXSTORAGE3DMULTISAMPLEPROC)eglGetProcAddress("glTexStorage3DMultisample");
		if (eglTexStorage3DMultisample == nullptr) {
			msaa_multiview_supported = false;
		}
	}

	if (rt_msaa_supported) {
		eglFramebufferTexture2DMultisampleEXT =
			(PFNGLFRAMEBUFFERTEXTURE2DMULTISAMPLEEXTPROC)eglGetProcAddress(
				"glFramebufferTexture2DMultisampleEXT");
		if (eglFramebufferTexture2DMultisampleEXT == nullptr) {
			rt_msaa_supported = false;
		}
	}

	if (rt_msaa_multiview_supported) {
		eglFramebufferTextureMultisampleMultiviewOVR =
			(PFNGLFRAMEBUFFERTEXTUREMULTISAMPLEMULTIVIEWOVRPROC)eglGetProcAddress(
				"glFramebufferTextureMultisampleMultiviewOVR");
		if (eglFramebufferTextureMultisampleMultiviewOVR == nullptr) {
			rt_msaa_multiview_supported = false;
		}
	}

	if (external_texture_supported) {
		eglEGLImageTargetTexture2DOES =
			(PFNEGLIMAGETARGETTEXTURE2DOESPROC)eglGetProcAddress("glEGLImageTargetTexture2DOES");
		if (eglEGLImageTargetTexture2DOES == nullptr) {
			external_texture_supported = false;
		}
	}
#endif

	// Adreno 3xx Compatibility
	const String rendering_device_name = String::utf8((const char*)glGetString(GL_RENDERER));
	if (rendering_device_name.left(13) == "Adreno (TM) 3") {
		disable_particles_workaround = true;

		// ignore driver version 331+
		const String gl_version = String::utf8((const char*)glGetString(GL_VERSION));
		String driver_version = gl_version.get_slice("V@", 1).get_slicec(' ', 0);
		if (driver_version.is_valid_float() && driver_version.to_float() >= 331.0) {
			// disable_particles_workaround = false;
		}
	}
	else if (rendering_device_name.contains("PowerVR")) {
		disable_transform_feedback_shader_cache = true;
	}

	if (OS::get_current_rendering_driver_name() == "opengl3_angle") {
		polyfill_half2float = false;
	}
#ifdef WEB_ENABLED
	polyfill_half2float = false;
#endif
}

void Config::finalize()
{
	if (!_initialized) {
		return;
	}

	extensions.reset();
	_initialized = false;
}

// ---------------------------------------------------------------------------
// GLES3::Utilities — Resource Tracking, Visibility Notifiers & Timestamps
// ---------------------------------------------------------------------------

void Utilities::initialize()
{
	frame = 0;
	for (int i = 0; i < FRAME_COUNT; i++) {
		tuple_get<8>(frames[i]) = 0;
		glGenQueries(max_timestamp_query_elements, tuple_get<0>(frames[i]).data());

		tuple_get<1>(frames[i]).resize(max_timestamp_query_elements);
		tuple_get<2>(frames[i]).resize(max_timestamp_query_elements);
		tuple_get<3>(frames[i]) = 0;

		tuple_get<4>(frames[i]).resize(max_timestamp_query_elements);
		tuple_get<5>(frames[i]).resize(max_timestamp_query_elements);
		tuple_get<6>(frames[i]).resize(max_timestamp_query_elements);
		tuple_get<7>(frames[i]) = 0;
	}
}

void Utilities::finalize()
{
	for (int i = 0; i < FRAME_COUNT; i++) {
		glDeleteQueries(max_timestamp_query_elements, tuple_get<0>(frames[i]).data());
	}

	if (texture_mem_cache) {
		uint32_t leaked_data_size = 0;
		for (const KeyValue<GLuint, ResourceAllocation>& E : texture_allocs_cache) {
#ifdef DEV_ENABLED
			ERR_PRINT(E.value.second + ": leaked " + itos(E.value.first) + " bytes.");
#else
			ERR_PRINT("Texture with GL ID of " + itos(E.key) + ": leaked " + itos(E.value.first) +
					  " bytes.");
#endif
			leaked_data_size += E.value.first;
		}
		if (leaked_data_size < texture_mem_cache) {
			ERR_PRINT("Texture cache is not empty. There may be an additional texture leak of " +
					  itos(texture_mem_cache - leaked_data_size) + " bytes.");
		}
	}

	if (render_buffer_mem_cache) {
		uint32_t leaked_data_size = 0;
		for (const KeyValue<GLuint, ResourceAllocation>& E : render_buffer_allocs_cache) {
#ifdef DEV_ENABLED
			ERR_PRINT(E.value.second + ": leaked " + itos(E.value.first) + " bytes.");
#else
			ERR_PRINT("Render buffer with GL ID of " + itos(E.key) + ": leaked " +
					  itos(E.value.first) + " bytes.");
#endif
			leaked_data_size += E.value.first;
		}
		if (leaked_data_size < render_buffer_mem_cache) {
			ERR_PRINT("Render buffer cache is not empty. There may be an additional render buffer "
					  "leak of " +
					  itos(render_buffer_mem_cache - leaked_data_size) + " bytes.");
		}
	}

	if (buffer_mem_cache) {
		uint32_t leaked_data_size = 0;

		for (const KeyValue<GLuint, ResourceAllocation>& E : buffer_allocs_cache) {
#ifdef DEV_ENABLED
			ERR_PRINT(E.value.second + ": leaked " + itos(E.value.first) + " bytes.");
#else
			ERR_PRINT("Buffer with GL ID of " + itos(E.key) + ": leaked " + itos(E.value.first) +
					  " bytes.");
#endif
			leaked_data_size += E.value.first;
		}
		if (leaked_data_size < buffer_mem_cache) {
			ERR_PRINT("Buffer cache is not empty. There may be an additional buffer leak of " +
					  itos(buffer_mem_cache - leaked_data_size) + " bytes.");
		}
	}
}

Vector<uint8_t> Utilities::buffer_get_data(GLenum p_target, GLuint p_buffer, uint32_t p_buffer_size)
{
	Vector<uint8_t> ret;

	if (p_buffer_size == 0) {
		return ret;
	}

	ret.resize(p_buffer_size);
	glBindBuffer(p_target, p_buffer);

#if defined(__EMSCRIPTEN__)
	{
		uint8_t* w = ret.ptrw();
		godot_webgl2_glGetBufferSubData(p_target, 0, p_buffer_size, w);
	}
#else
	void* data = glMapBufferRange(p_target, 0, p_buffer_size, GL_MAP_READ_BIT);
	ERR_FAIL_NULL_V(data, Vector<uint8_t>());
	{
		uint8_t* w = ret.ptrw();
		memcpy(w, data, p_buffer_size);
	}
	glUnmapBuffer(p_target);
#endif
	glBindBuffer(p_target, 0);
	return ret;
}

/* INSTANCES */

RSE::InstanceType Utilities::get_base_type(RID p_rid)
{
	if (GLES3::MeshStorage::owns_mesh(p_rid)) {
		return RSE::INSTANCE_MESH;
	}
	else if (GLES3::MeshStorage::owns_multimesh(p_rid)) {
		return RSE::INSTANCE_MULTIMESH;
	}
	else if (GLES3::LightStorage::owns_light(p_rid)) {
		return RSE::INSTANCE_LIGHT;
	}
	else if (GLES3::LightStorage::owns_lightmap(p_rid)) {
		return RSE::INSTANCE_LIGHTMAP;
	}
	else if (GLES3::ParticlesStorage::owns_particles(p_rid)) {
		return RSE::INSTANCE_PARTICLES;
	}
	else if (GLES3::LightStorage::owns_reflection_probe(p_rid)) {
		return RSE::INSTANCE_REFLECTION_PROBE;
	}
	else if (GLES3::ParticlesStorage::owns_particles_collision(p_rid)) {
		return RSE::INSTANCE_PARTICLES_COLLISION;
	}
	else if (owns_visibility_notifier(p_rid)) {
		return RSE::INSTANCE_VISIBLITY_NOTIFIER;
	}
	return RSE::INSTANCE_NONE;
}

bool Utilities::free(RID p_rid)
{
	if (GLES3::TextureStorage::owns_render_target(p_rid)) {
		GLES3::TextureStorage::render_target_free(p_rid);
		return true;
	}
	else if (GLES3::TextureStorage::owns_texture(p_rid)) {
		GLES3::TextureStorage::texture_free(p_rid);
		return true;
	}
	else if (GLES3::TextureStorage::owns_canvas_texture(p_rid)) {
		GLES3::TextureStorage::canvas_texture_free(p_rid);
		return true;
	}
	else if (GLES3::MaterialStorage::owns_shader(p_rid)) {
		GLES3::MaterialStorage::shader_free(p_rid);
		return true;
	}
	else if (GLES3::MaterialStorage::owns_material(p_rid)) {
		GLES3::MaterialStorage::material_free(p_rid);
		return true;
	}
	else if (GLES3::MeshStorage::owns_mesh(p_rid)) {
		GLES3::MeshStorage::mesh_free(p_rid);
		return true;
	}
	else if (GLES3::MeshStorage::owns_multimesh(p_rid)) {
		GLES3::MeshStorage::multimesh_free(p_rid);
		return true;
	}
	else if (GLES3::MeshStorage::owns_mesh_instance(p_rid)) {
		GLES3::MeshStorage::mesh_instance_free(p_rid);
		return true;
	}
	else if (GLES3::LightStorage::owns_light(p_rid)) {
		GLES3::LightStorage::light_free(p_rid);
		return true;
	}
	else if (GLES3::LightStorage::owns_lightmap(p_rid)) {
		GLES3::LightStorage::lightmap_free(p_rid);
		return true;
	}
	else if (GLES3::LightStorage::owns_reflection_probe(p_rid)) {
		GLES3::LightStorage::reflection_probe_free(p_rid);
		return true;
	}
	else if (GLES3::LightStorage::owns_reflection_atlas(p_rid)) {
		GLES3::LightStorage::reflection_atlas_free(p_rid);
		return true;
	}
	else if (GLES3::LightStorage::owns_reflection_probe_instance(p_rid)) {
		GLES3::LightStorage::reflection_probe_instance_free(p_rid);
		return true;
	}
	else if (GLES3::ParticlesStorage::owns_particles(p_rid)) {
		GLES3::ParticlesStorage::particles_free(p_rid);
		return true;
	}
	else if (GLES3::ParticlesStorage::owns_particles_collision(p_rid)) {
		GLES3::ParticlesStorage::particles_collision_free(p_rid);
		return true;
	}
	else if (GLES3::ParticlesStorage::owns_particles_collision_instance(p_rid)) {
		GLES3::ParticlesStorage::particles_collision_instance_free(p_rid);
		return true;
	}
	else if (GLES3::MeshStorage::owns_skeleton(p_rid)) {
		GLES3::MeshStorage::skeleton_free(p_rid);
		return true;
	}
	else if (owns_visibility_notifier(p_rid)) {
		visibility_notifier_free(p_rid);
		return true;
	}
	else {
		return false;
	}
}

/* DEPENDENCIES */

void Utilities::base_update_dependency(RID p_base, DependencyTracker* p_instance)
{
	if (MeshStorage::owns_mesh(p_base)) {
		Mesh* mesh = MeshStorage::get_mesh(p_base);
		p_instance->update_dependency(&mesh->dependency);
	}
	else if (MeshStorage::owns_multimesh(p_base)) {
		MultiMesh* multimesh = MeshStorage::get_multimesh(p_base);
		p_instance->update_dependency(&multimesh->dependency);
		if (multimesh->mesh.is_valid()) {
			base_update_dependency(multimesh->mesh, p_instance);
		}
	}
	else if (LightStorage::owns_reflection_probe(p_base)) {
		Dependency* dependency =
			LightStorage::reflection_probe_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (LightStorage::owns_light(p_base)) {
		Light* l = LightStorage::get_light(p_base);
		p_instance->update_dependency(&l->dependency);
	}
	else if (ParticlesStorage::owns_particles(p_base)) {
		Dependency* dependency =
			ParticlesStorage::particles_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (ParticlesStorage::owns_particles_collision(p_base)) {
		Dependency* dependency =
			ParticlesStorage::particles_collision_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (owns_visibility_notifier(p_base)) {
		VisibilityNotifier* vn = get_visibility_notifier(p_base);
		p_instance->update_dependency(&vn->second);
	}
}

/* VISIBILITY NOTIFIER */

RID Utilities::visibility_notifier_allocate() { return visibility_notifier_owner.allocate_rid(); }

void Utilities::visibility_notifier_initialize(RID p_notifier)
{
	visibility_notifier_owner.initialize_rid(p_notifier, VisibilityNotifier());
}

void Utilities::visibility_notifier_free(RID p_notifier)
{
	VisibilityNotifier* vn = visibility_notifier_owner.get_or_null(p_notifier);
	vn->second.deleted_notify(p_notifier);
	visibility_notifier_owner.free(p_notifier);
}

void Utilities::visibility_notifier_set_aabb(RID p_notifier, const AABB& p_aabb)
{
	VisibilityNotifier* vn = visibility_notifier_owner.get_or_null(p_notifier);
	ERR_FAIL_NULL(vn);
	vn->first = p_aabb;
	vn->second.changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

AABB Utilities::visibility_notifier_get_aabb(RID p_notifier)
{
	const VisibilityNotifier* vn = visibility_notifier_owner.get_or_null(p_notifier);
	ERR_FAIL_NULL_V(vn, AABB());
	return vn->first;
}

void Utilities::visibility_notifier_call(RID p_notifier, bool p_enter, bool p_deferred)
{
	VisibilityNotifier* vn = visibility_notifier_owner.get_or_null(p_notifier);
	ERR_FAIL_NULL(vn);
}

/* TIMING */

void Utilities::capture_timestamps_begin() { capture_timestamp("Frame Begin"); }

void Utilities::capture_timestamp(const String& p_name)
{
	if (tuple_get<3>(frames[frame]) >= max_timestamp_query_elements) {
		return;
	}

#ifdef GL_API_ENABLED
	if (RasterizerUtilGLES3::is_gles_over_gl()) {
		glQueryCounter(tuple_get<0>(frames[frame])[tuple_get<3>(frames[frame])], GL_TIMESTAMP);
	}
#endif // GL_API_ENABLED

	tuple_get<1>(frames[frame])[tuple_get<3>(frames[frame])] = p_name;
	tuple_get<2>(frames[frame])[tuple_get<3>(frames[frame])] = OS::get_ticks_usec();
	tuple_get<3>(frames[frame])++;
}

void Utilities::_capture_timestamps_begin()
{
	// frame is incremented at the end of the frame so this gives us the queries for frame - 2. By
	// then they should be ready.
	if (tuple_get<3>(frames[frame])) {
#ifdef GL_API_ENABLED
		if (RasterizerUtilGLES3::is_gles_over_gl()) {
			for (uint32_t i = 0; i < tuple_get<3>(frames[frame]); i++) {
				uint64_t temp = 0;
				glGetQueryObjectui64v(tuple_get<0>(frames[frame])[i], GL_QUERY_RESULT, &temp);
				tuple_get<6>(frames[frame])[i] = temp;
			}
		}
#endif // GL_API_ENABLED
		SWAP(tuple_get<1>(frames[frame]), tuple_get<4>(frames[frame]));
		SWAP(tuple_get<2>(frames[frame]), tuple_get<5>(frames[frame]));
	}

	tuple_get<7>(frames[frame]) = tuple_get<3>(frames[frame]);
	tuple_get<3>(frames[frame]) = 0;
	tuple_get<8>(frames[frame]) = Engine::get_frames_drawn();
	capture_timestamp("Internal Begin");
}

void Utilities::capture_timestamps_end()
{
	capture_timestamp("Internal End");
	frame = (frame + 1) % FRAME_COUNT;
}

uint32_t Utilities::get_captured_timestamps_count() { return tuple_get<7>(frames[frame]); }

uint64_t Utilities::get_captured_timestamps_frame() { return tuple_get<8>(frames[frame]); }

uint64_t Utilities::get_captured_timestamp_gpu_time(uint32_t p_index)
{
	ERR_FAIL_UNSIGNED_INDEX_V(p_index, tuple_get<7>(frames[frame]), 0);
	return tuple_get<6>(frames[frame])[p_index];
}

uint64_t Utilities::get_captured_timestamp_cpu_time(uint32_t p_index)
{
	ERR_FAIL_UNSIGNED_INDEX_V(p_index, tuple_get<7>(frames[frame]), 0);
	return tuple_get<5>(frames[frame])[p_index];
}

String Utilities::get_captured_timestamp_name(uint32_t p_index)
{
	ERR_FAIL_UNSIGNED_INDEX_V(p_index, tuple_get<7>(frames[frame]), String());
	return tuple_get<4>(frames[frame])[p_index];
}

/* MISC */

void Utilities::update_dirty_resources()
{
	MaterialStorage::_update_global_shader_uniforms();
	MaterialStorage::_update_queued_materials();
	MeshStorage::_update_dirty_skeletons();
	MeshStorage::_update_dirty_multimeshes();
	TextureStorage::update_texture_atlas();
}

void Utilities::set_debug_generate_wireframes(bool p_generate)
{
	Config::generate_wireframes = p_generate;
}

bool Utilities::has_os_feature(const String& p_feature)
{
	if (!Config::is_initialized()) {
		return false;
	}

	if (p_feature == "rgtc") {
		return Config::rgtc_supported;
	}
	if (p_feature == "s3tc") {
		return Config::s3tc_supported;
	}
	if (p_feature == "bptc") {
		return Config::bptc_supported;
	}
	if (p_feature == "astc") {
		return Config::astc_supported;
	}
	if (p_feature == "etc2") {
		return Config::etc2_supported;
	}
	if (p_feature == "astc_hdr") {
		return Config::astc_hdr_supported;
	}

	return false;
}

void Utilities::update_memory_info() {}

uint64_t Utilities::get_rendering_info(RSE::RenderingInfo p_info)
{
	if (p_info == RSE::RENDERING_INFO_TEXTURE_MEM_USED) {
		return texture_mem_cache +
			   render_buffer_mem_cache; // Add render buffer memory to our texture mem.
	}
	else if (p_info == RSE::RENDERING_INFO_BUFFER_MEM_USED) {
		return buffer_mem_cache;
	}
	else if (p_info == RSE::RENDERING_INFO_VIDEO_MEM_USED) {
		return texture_mem_cache + buffer_mem_cache + render_buffer_mem_cache;
	}
	return 0;
}

String Utilities::get_video_adapter_name()
{
	const String rendering_device_name = String::utf8((const char*)glGetString(GL_RENDERER));
	return rendering_device_name.trim_suffix("/PCIe/SSE2");
}

String Utilities::get_video_adapter_vendor()
{
	const String rendering_device_vendor = String::utf8((const char*)glGetString(GL_VENDOR));
	return rendering_device_vendor.trim_suffix(" Corporation");
}

RenderingDeviceEnums::DeviceType Utilities::get_video_adapter_type()
{
	return RenderingDeviceEnums::DeviceType::DEVICE_TYPE_OTHER;
}

String Utilities::get_video_adapter_api_version()
{
	return String::utf8((const char*)glGetString(GL_VERSION));
}

Size2i Utilities::get_maximum_viewport_size()
{
	ERR_FAIL_COND_V(!Config::is_initialized(), Size2i());
	return Size2i(Config::max_viewport_size[0], Config::max_viewport_size[1]);
}

uint32_t Utilities::get_maximum_shader_varyings()
{
	ERR_FAIL_COND_V(!Config::is_initialized(), 31);
	return Config::max_shader_varyings;
}

uint64_t Utilities::get_maximum_uniform_buffer_size()
{
	ERR_FAIL_COND_V(!Config::is_initialized(), 65536);
	return uint64_t(Config::max_uniform_buffer_size);
}

// ---------------------------------------------------------------------------
// RenderSceneBuffersGLES3 — Framebuffer, MSAA & Post-Process Buffers
// ---------------------------------------------------------------------------

#ifndef GL_TEXTURE_2D_MULTISAMPLE_ARRAY
#define GL_TEXTURE_2D_MULTISAMPLE_ARRAY 0x9102
#endif

RenderSceneBuffersGLES3::RenderSceneBuffersGLES3()
{
	for (int i = 0; i < 4; i++) {
		rt_glow_levels[i].second.first = 0;
		rt_glow_levels[i].second.second = 0;
	}
}

RenderSceneBuffersGLES3::~RenderSceneBuffersGLES3() { free_render_buffer_data(); }

void RenderSceneBuffersGLES3::_rt_attach_textures(GLuint p_color, GLuint p_depth, GLsizei p_samples,
	uint32_t p_view_count, bool p_depth_has_stencil)
{
	if (p_view_count > 1) {
		if (p_samples > 1) {
#if defined(ANDROID_ENABLED) || defined(WEB_ENABLED)
			glFramebufferTextureMultisampleMultiviewOVR(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, p_color, 0, p_samples, 0, p_view_count);
			glFramebufferTextureMultisampleMultiviewOVR(GL_FRAMEBUFFER,
				p_depth_has_stencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, p_depth, 0,
				p_samples, 0, p_view_count);
#else
			ERR_PRINT_ONCE("Multiview MSAA isn't supported on this platform.");
#endif
		}
		else {
#ifndef IOS_ENABLED
			glFramebufferTextureMultiviewOVR(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, p_color, 0, 0, p_view_count);
			glFramebufferTextureMultiviewOVR(GL_FRAMEBUFFER,
				p_depth_has_stencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, p_depth, 0,
				0, p_view_count);
#else
			ERR_PRINT_ONCE("Multiview isn't supported on this platform.");
#endif
		}
	}
	else {
		if (p_samples > 1) {
#ifdef ANDROID_ENABLED
			glFramebufferTexture2DMultisampleEXT(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, p_color, 0, p_samples);
			glFramebufferTexture2DMultisampleEXT(GL_FRAMEBUFFER,
				p_depth_has_stencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT,
				GL_TEXTURE_2D, p_depth, 0, p_samples);
#else
			ERR_PRINT_ONCE(
				"MSAA via EXT_multisampled_render_to_texture isn't supported on this platform.");
#endif
		}
		else {
			glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, p_color, 0);
			glFramebufferTexture2D(GL_FRAMEBUFFER,
				p_depth_has_stencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT,
				GL_TEXTURE_2D, p_depth, 0);
		}
	}
}

GLuint RenderSceneBuffersGLES3::_rt_get_cached_fbo(
	GLuint p_color, GLuint p_depth, GLsizei p_samples, uint32_t p_view_count)
{
	FBDEF new_fbo = {};

#if defined(ANDROID_ENABLED) || defined(WEB_ENABLED)
	// There shouldn't be more then 3 entries in this...
	for (const FBDEF& cached_fbo : rt_msaa3d_cached_fbos) {
		if (cached_fbo[0] == p_color && cached_fbo[1] == p_depth) {
			return cached_fbo[2];
		}
	}

	new_fbo[0] = p_color;
	new_fbo[1] = p_depth;

	glGenFramebuffers(1, &new_fbo[2]);
	glBindFramebuffer(GL_FRAMEBUFFER, new_fbo[2]);

	_rt_attach_textures(p_color, p_depth, p_samples, p_view_count, true);

	GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	if (status != GL_FRAMEBUFFER_COMPLETE) {
		WARN_PRINT("Could not create 3D MSAA framebuffer, status: " +
				   GLES3::TextureStorage::get_framebuffer_error(status));

		glDeleteFramebuffers(1, &new_fbo[2]);

		new_fbo[2] = 0;
	}
	else {
		// cache it!
		rt_msaa3d_cached_fbos.push_back(new_fbo);
	}

	glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
#endif

	return new_fbo[2];
}

void RenderSceneBuffersGLES3::configure(const RenderSceneBuffersConfiguration* p_config)
{
	free_render_buffer_data();

	internal_size = p_config->get_internal_size();
	target_size = p_config->get_target_size();
	scaling_3d_mode = p_config->get_scaling_3d_mode();
	render_target = p_config->get_render_target();
	rt_msaa3d_mode = p_config->get_msaa_3d();
	view_count = GLES3::Config::multiview_supported ? p_config->get_view_count() : 1;

	bool use_multiview = view_count > 1;

	// Get color format data from our render target so we match those
	if (render_target.is_valid()) {
		color_internal_format =
			GLES3::TextureStorage::render_target_get_color_internal_format(render_target);
		color_format = GLES3::TextureStorage::render_target_get_color_format(render_target);
		color_type = GLES3::TextureStorage::render_target_get_color_type(render_target);
		color_format_size = GLES3::TextureStorage::render_target_get_color_format_size(render_target);
	}
	else {
		// reflection probe? or error?
		color_internal_format = GL_RGBA8;
		color_format = GL_RGBA;
		color_type = GL_UNSIGNED_BYTE;
		color_format_size = 4;
	}

	// Check our scaling mode
	if (scaling_3d_mode != RSE::VIEWPORT_SCALING_3D_MODE_OFF && internal_size.x == 0 &&
		internal_size.y == 0) {
		// Disable, no size set.
		scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_OFF;
	}
	else if (scaling_3d_mode != RSE::VIEWPORT_SCALING_3D_MODE_OFF &&
			   internal_size == target_size) {
		// If size matches, we won't use scaling.
		scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_OFF;
	}
	else if (scaling_3d_mode != RSE::VIEWPORT_SCALING_3D_MODE_OFF &&
			   !(scaling_3d_mode == RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR ||
				   scaling_3d_mode == RSE::VIEWPORT_SCALING_3D_MODE_NEAREST)) {
		WARN_PRINT_ONCE("The Compatibility rendering method only supports bilinear and "
						"nearest-neighbor scaling. Falling back to bilinear scaling.");
		scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR;
	}

	// Check if we support MSAA.
	if (rt_msaa3d_mode != RSE::VIEWPORT_MSAA_DISABLED && internal_size.x == 0 &&
		internal_size.y == 0) {
		// Disable, no size set.
		rt_msaa3d_mode = RSE::VIEWPORT_MSAA_DISABLED;
	}
	else if (!use_multiview && rt_msaa3d_mode != RSE::VIEWPORT_MSAA_DISABLED &&
			   !GLES3::Config::msaa_supported && !GLES3::Config::rt_msaa_supported) {
		WARN_PRINT_ONCE("MSAA is not supported on this device.");
		rt_msaa3d_mode = RSE::VIEWPORT_MSAA_DISABLED;
	}
	else if (use_multiview && rt_msaa3d_mode != RSE::VIEWPORT_MSAA_DISABLED &&
			   !GLES3::Config::msaa_multiview_supported &&
			   !GLES3::Config::rt_msaa_multiview_supported) {
		WARN_PRINT_ONCE("Multiview MSAA is not supported on this device.");
		rt_msaa3d_mode = RSE::VIEWPORT_MSAA_DISABLED;
	}
}

void RenderSceneBuffersGLES3::_check_render_buffers()
{
	ERR_FAIL_COND(view_count == 0);

	bool use_internal_buffer = scaling_3d_mode != RSE::VIEWPORT_SCALING_3D_MODE_OFF ||
							   apply_environment_effects_in_post || apply_canvas_bg_exposure;
	GLenum depth_format = GL_DEPTH24_STENCIL8;
	uint32_t depth_format_size = 4;
	bool use_multiview = view_count > 1;

	if (!use_internal_buffer && internal3d[0] != 0) {
		_clear_intermediate_buffers();
	}

	if ((!use_internal_buffer || internal3d[0] != 0) &&
		(rt_msaa3d_mode == RSE::VIEWPORT_MSAA_DISABLED || rt_msaa3d_color != 0)) {
		// already setup!
		return;
	}

	if (use_internal_buffer && internal3d[0] == 0) {
		// Setup our internal buffer.
		GLenum texture_target = use_multiview ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D;

		// Create our color buffer.
		glGenTextures(1, &internal3d[0]);
		glBindTexture(texture_target, internal3d[0]);

		if (use_multiview) {
			glTexImage3D(texture_target, 0, color_internal_format, internal_size.x, internal_size.y,
				view_count, 0, color_format, color_type, nullptr);
		}
		else {
			glTexImage2D(texture_target, 0, color_internal_format, internal_size.x, internal_size.y,
				0, color_format, color_type, nullptr);
		}

		glTexParameteri(texture_target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(texture_target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(texture_target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(texture_target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		GLES3::Utilities::texture_allocated_data(internal3d[0],
			internal_size.x * internal_size.y * view_count * color_format_size, "3D color texture");

		// Create our depth buffer.
		glGenTextures(1, &internal3d[1]);
		glBindTexture(texture_target, internal3d[1]);

		if (use_multiview) {
			glTexImage3D(texture_target, 0, depth_format, internal_size.x, internal_size.y,
				view_count, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, nullptr);
		}
		else {
			glTexImage2D(texture_target, 0, depth_format, internal_size.x, internal_size.y, 0,
				GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, nullptr);
		}

		glTexParameteri(texture_target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(texture_target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(texture_target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(texture_target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		GLES3::Utilities::texture_allocated_data(internal3d[1],
			internal_size.x * internal_size.y * view_count * depth_format_size, "3D depth texture");

		// Create our internal 3D FBO.
		glGenFramebuffers(1, &internal3d[2]);
		glBindFramebuffer(GL_FRAMEBUFFER, internal3d[2]);

#ifndef IOS_ENABLED
		if (use_multiview) {
			glFramebufferTextureMultiviewOVR(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, internal3d[0], 0, 0, view_count);
			glFramebufferTextureMultiviewOVR(
				GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, internal3d[1], 0, 0, view_count);
		}
		else {
#else
		{
#endif
			glFramebufferTexture2D(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, texture_target, internal3d[0], 0);
			glFramebufferTexture2D(
				GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, texture_target, internal3d[1], 0);
		}

		GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
		if (status != GL_FRAMEBUFFER_COMPLETE) {
			_clear_intermediate_buffers();
			WARN_PRINT("Could not create 3D internal buffers, status: " +
					   GLES3::TextureStorage::get_framebuffer_error(status));
		}

		glBindTexture(texture_target, 0);
		glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
	}

	if (rt_msaa3d_mode != RSE::VIEWPORT_MSAA_DISABLED && rt_msaa3d_color == 0) {
		// Setup MSAA.
		const GLsizei samples[] = {1, 2, 4, 8};
		rt_msaa3d_samples = samples[rt_msaa3d_mode];

		// Constrain by limits of OpenGL driver.
		if (rt_msaa3d_samples > GLES3::Config::msaa_max_samples) {
			rt_msaa3d_samples = GLES3::Config::msaa_max_samples;
		}

		if (!use_multiview && !GLES3::Config::rt_msaa_supported) {
			rt_msaa3d_needs_resolve = true;
			rt_msaa3d_check_fbo_cache = false;

			// Create our color buffer.
			glGenRenderbuffers(1, &rt_msaa3d_color);
			glBindRenderbuffer(GL_RENDERBUFFER, rt_msaa3d_color);

			glRenderbufferStorageMultisample(GL_RENDERBUFFER, rt_msaa3d_samples, color_internal_format,
				internal_size.x, internal_size.y);
			GLES3::Utilities::render_buffer_allocated_data(rt_msaa3d_color,
				internal_size.x * internal_size.y * view_count * 4 * rt_msaa3d_samples,
				"MSAA 3D color render buffer");

			// Create our depth buffer.
			glGenRenderbuffers(1, &rt_msaa3d_depth);
			glBindRenderbuffer(GL_RENDERBUFFER, rt_msaa3d_depth);

			glRenderbufferStorageMultisample(
				GL_RENDERBUFFER, rt_msaa3d_samples, depth_format, internal_size.x, internal_size.y);
			GLES3::Utilities::render_buffer_allocated_data(rt_msaa3d_depth,
				internal_size.x * internal_size.y * view_count * depth_format_size * rt_msaa3d_samples,
				"MSAA 3D depth render buffer");

			// Create our MSAA 3D FBO.
			glGenFramebuffers(1, &rt_msaa3d_fbo);
			glBindFramebuffer(GL_FRAMEBUFFER, rt_msaa3d_fbo);

			glFramebufferRenderbuffer(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rt_msaa3d_color);
			glFramebufferRenderbuffer(
				GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, rt_msaa3d_depth);

			GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
			if (status != GL_FRAMEBUFFER_COMPLETE) {
				_clear_msaa3d_buffers();
				rt_msaa3d_mode = RSE::VIEWPORT_MSAA_DISABLED;
				WARN_PRINT("Could not create 3D MSAA buffers, status: " +
						   GLES3::TextureStorage::get_framebuffer_error(status));
			}

			glBindRenderbuffer(GL_RENDERBUFFER, 0);
			glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
#if !defined(IOS_ENABLED) && !defined(WEB_ENABLED)
		}
		else if (use_multiview && !GLES3::Config::rt_msaa_multiview_supported) {
			rt_msaa3d_needs_resolve = true;
			rt_msaa3d_check_fbo_cache = false;

			// Create our color buffer.
			glGenTextures(1, &rt_msaa3d_color);
			glBindTexture(GL_TEXTURE_2D_MULTISAMPLE_ARRAY, rt_msaa3d_color);

#ifdef ANDROID_ENABLED
			glTexStorage3DMultisample(GL_TEXTURE_2D_MULTISAMPLE_ARRAY, rt_msaa3d_samples,
				color_internal_format, internal_size.x, internal_size.y, view_count, GL_TRUE);
#else
			glTexImage3DMultisample(GL_TEXTURE_2D_MULTISAMPLE_ARRAY, rt_msaa3d_samples,
				color_internal_format, internal_size.x, internal_size.y, view_count, GL_TRUE);
#endif

			GLES3::Utilities::texture_allocated_data(rt_msaa3d_color,
				internal_size.x * internal_size.y * view_count * color_format_size * rt_msaa3d_samples,
				"MSAA 3D color texture");

			// Create our depth buffer.
			glGenTextures(1, &rt_msaa3d_depth);
			glBindTexture(GL_TEXTURE_2D_MULTISAMPLE_ARRAY, rt_msaa3d_depth);

#ifdef ANDROID_ENABLED
			glTexStorage3DMultisample(GL_TEXTURE_2D_MULTISAMPLE_ARRAY, rt_msaa3d_samples, depth_format,
				internal_size.x, internal_size.y, view_count, GL_TRUE);
#else
			glTexImage3DMultisample(GL_TEXTURE_2D_MULTISAMPLE_ARRAY, rt_msaa3d_samples, depth_format,
				internal_size.x, internal_size.y, view_count, GL_TRUE);
#endif

			GLES3::Utilities::texture_allocated_data(rt_msaa3d_depth,
				internal_size.x * internal_size.y * view_count * depth_format_size * rt_msaa3d_samples,
				"MSAA 3D depth texture");

			// Create our MSAA 3D FBO.
			glGenFramebuffers(1, &rt_msaa3d_fbo);
			glBindFramebuffer(GL_FRAMEBUFFER, rt_msaa3d_fbo);

			glFramebufferTextureMultiviewOVR(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, rt_msaa3d_color, 0, 0, view_count);
			glFramebufferTextureMultiviewOVR(
				GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, rt_msaa3d_depth, 0, 0, view_count);

			GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
			if (status != GL_FRAMEBUFFER_COMPLETE) {
				_clear_msaa3d_buffers();
				rt_msaa3d_mode = RSE::VIEWPORT_MSAA_DISABLED;
				WARN_PRINT("Could not create 3D MSAA buffers, status: " +
						   GLES3::TextureStorage::get_framebuffer_error(status));
			}

			glBindTexture(GL_TEXTURE_2D_MULTISAMPLE_ARRAY, 0);
			glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
#endif
#if defined(ANDROID_ENABLED) || defined(WEB_ENABLED) // Only supported on OpenGLES!
		}
		else if (!use_internal_buffer) {
			rt_msaa3d_needs_resolve = false;
			rt_msaa3d_check_fbo_cache = true;
		}
		else if (use_internal_buffer) {
			rt_msaa3d_needs_resolve = false;
			rt_msaa3d_check_fbo_cache = false;

			glGenFramebuffers(1, &rt_msaa3d_fbo);
			glBindFramebuffer(GL_FRAMEBUFFER, rt_msaa3d_fbo);

			_rt_attach_textures(
				internal3d[0], internal3d[1], rt_msaa3d_samples, view_count, true);

			GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
			if (status != GL_FRAMEBUFFER_COMPLETE) {
				_clear_msaa3d_buffers();
				rt_msaa3d_mode = RSE::VIEWPORT_MSAA_DISABLED;
				WARN_PRINT("Could not create 3D MSAA framebuffer, status: " +
						   GLES3::TextureStorage::get_framebuffer_error(status));
			}

			glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
#endif
		}
		else {
			WARN_PRINT_ONCE("MSAA is not supported on this device.");
			rt_msaa3d_mode = RSE::VIEWPORT_MSAA_DISABLED;
			rt_msaa3d_samples = 1;
			rt_msaa3d_check_fbo_cache = false;
		}
	}
	else {
		rt_msaa3d_samples = 1;
		rt_msaa3d_check_fbo_cache = false;
	}
}

void RenderSceneBuffersGLES3::configure_for_probe(Size2i p_size)
{
	internal_size = p_size;
	target_size = p_size;
	scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_OFF;
	view_count = 1;
}

void RenderSceneBuffersGLES3::_clear_msaa3d_buffers()
{
	for (const FBDEF& cached_fbo : rt_msaa3d_cached_fbos) {
		GLuint fbo = cached_fbo[2];
		glDeleteFramebuffers(1, &fbo);
	}
	rt_msaa3d_cached_fbos.clear();

	if (rt_msaa3d_fbo) {
		glDeleteFramebuffers(1, &rt_msaa3d_fbo);
		rt_msaa3d_fbo = 0;
	}

	if (rt_msaa3d_color != 0) {
		if (view_count == 1) {
			GLES3::Utilities::render_buffer_free_data(rt_msaa3d_color);
		}
		else {
			GLES3::Utilities::texture_free_data(rt_msaa3d_color);
		}
		rt_msaa3d_color = 0;
	}

	if (rt_msaa3d_depth != 0) {
		if (view_count == 1) {
			GLES3::Utilities::render_buffer_free_data(rt_msaa3d_depth);
		}
		else {
			GLES3::Utilities::texture_free_data(rt_msaa3d_depth);
		}
		rt_msaa3d_depth = 0;
	}
}

void RenderSceneBuffersGLES3::_clear_intermediate_buffers()
{
	if (internal3d[2]) {
		glDeleteFramebuffers(1, &internal3d[2]);
		internal3d[2] = 0;
	}

	if (internal3d[0] != 0) {
		GLES3::Utilities::texture_free_data(internal3d[0]);
		internal3d[0] = 0;
	}

	if (internal3d[1] != 0) {
		GLES3::Utilities::texture_free_data(internal3d[1]);
		internal3d[1] = 0;
	}
}

void RenderSceneBuffersGLES3::check_backbuffer(bool p_need_color, bool p_need_depth)
{
	// Setup our back buffer
	if (backbuffer3d[2] == 0) {
		glGenFramebuffers(1, &backbuffer3d[2]);
	}

	glBindFramebuffer(GL_FRAMEBUFFER, backbuffer3d[2]);

	bool use_multiview = view_count > 1 && GLES3::Config::multiview_supported;
	GLenum texture_target = use_multiview ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D;
	GLenum depth_format = GL_DEPTH24_STENCIL8;
	uint32_t depth_format_size = 4;

	if (backbuffer3d[0] == 0 && p_need_color) {
		glGenTextures(1, &backbuffer3d[0]);
		glBindTexture(texture_target, backbuffer3d[0]);

		if (use_multiview) {
			glTexImage3D(texture_target, 0, color_internal_format, internal_size.x, internal_size.y,
				view_count, 0, color_format, color_type, nullptr);
		}
		else {
			glTexImage2D(texture_target, 0, color_internal_format, internal_size.x, internal_size.y,
				0, color_format, color_type, nullptr);
		}

		glTexParameteri(texture_target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(texture_target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(texture_target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(texture_target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		GLES3::Utilities::texture_allocated_data(backbuffer3d[0],
			internal_size.x * internal_size.y * view_count * color_format_size,
			"3D Back buffer color texture");

#ifndef IOS_ENABLED
		if (use_multiview) {
			glFramebufferTextureMultiviewOVR(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, backbuffer3d[0], 0, 0, view_count);
		}
		else {
#else
		{
#endif
			glFramebufferTexture2D(
				GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, texture_target, backbuffer3d[0], 0);
		}
	}

	if (backbuffer3d[1] == 0 && p_need_depth) {
		glGenTextures(1, &backbuffer3d[1]);
		glBindTexture(texture_target, backbuffer3d[1]);

		if (use_multiview) {
			glTexImage3D(texture_target, 0, depth_format, internal_size.x, internal_size.y,
				view_count, 0, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, nullptr);
		}
		else {
			glTexImage2D(texture_target, 0, depth_format, internal_size.x, internal_size.y, 0,
				GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, nullptr);
		}

		glTexParameteri(texture_target, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(texture_target, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(texture_target, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(texture_target, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		GLES3::Utilities::texture_allocated_data(backbuffer3d[1],
			internal_size.x * internal_size.y * view_count * depth_format_size,
			"3D back buffer depth texture");

#ifndef IOS_ENABLED
		if (use_multiview) {
			glFramebufferTextureMultiviewOVR(
				GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, backbuffer3d[1], 0, 0, view_count);
		}
		else {
#else
		{
#endif
			glFramebufferTexture2D(
				GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, texture_target, backbuffer3d[1], 0);
		}
	}

	GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
	if (status != GL_FRAMEBUFFER_COMPLETE) {
		_clear_back_buffers();
		WARN_PRINT("Could not create 3D back buffers, status: " +
				   GLES3::TextureStorage::get_framebuffer_error(status));
	}

	glBindTexture(texture_target, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
}

void RenderSceneBuffersGLES3::_clear_back_buffers()
{
	if (backbuffer3d[2]) {
		glDeleteFramebuffers(1, &backbuffer3d[2]);
		backbuffer3d[2] = 0;
	}

	if (backbuffer3d[0] != 0) {
		GLES3::Utilities::texture_free_data(backbuffer3d[0]);
		backbuffer3d[0] = 0;
	}

	if (backbuffer3d[1] != 0) {
		GLES3::Utilities::texture_free_data(backbuffer3d[1]);
		backbuffer3d[1] = 0;
	}
}

void RenderSceneBuffersGLES3::set_apply_environment_effects_in_post(bool p_apply_in_post)
{
	apply_environment_effects_in_post = p_apply_in_post;
}

void RenderSceneBuffersGLES3::set_apply_canvas_bg_exposure(bool p_apply_canvas_bg_exposure)
{
	apply_canvas_bg_exposure = p_apply_canvas_bg_exposure;
}

void RenderSceneBuffersGLES3::check_glow_buffers()
{
	if (rt_glow_levels[0].second.first != 0) {
		// already have these setup..
		return;
	}

	Size2i level_size = internal_size;
	for (int i = 0; i < 4; i++) {
		level_size = Size2i(level_size.x >> 1, level_size.y >> 1).maxi(4);

		rt_glow_levels[i].first = level_size;

		// Create our texture
		glGenTextures(1, &rt_glow_levels[i].second.first);
		glActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, rt_glow_levels[i].second.first);

		glTexImage2D(GL_TEXTURE_2D, 0, color_internal_format, level_size.x, level_size.y, 0,
			color_format, color_type, nullptr);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);

		GLES3::Utilities::texture_allocated_data(rt_glow_levels[i].second.first,
			level_size.x * level_size.y * color_format_size,
			String("Glow buffer ") + String::num_int64(i));

		// Create our FBO
		glGenFramebuffers(1, &rt_glow_levels[i].second.second);
		glBindFramebuffer(GL_FRAMEBUFFER, rt_glow_levels[i].second.second);

		glFramebufferTexture2D(
			GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt_glow_levels[i].second.first, 0);

		GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
		if (status != GL_FRAMEBUFFER_COMPLETE) {
			WARN_PRINT("Could not create glow buffers, status: " +
					   GLES3::TextureStorage::get_framebuffer_error(status));
			_clear_glow_buffers();
			break;
		}
	}

	glBindTexture(GL_TEXTURE_2D, 0);
	glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
}

void RenderSceneBuffersGLES3::_clear_glow_buffers()
{
	for (int i = 0; i < 4; i++) {
		if (rt_glow_levels[i].second.second != 0) {
			glDeleteFramebuffers(1, &rt_glow_levels[i].second.second);
			rt_glow_levels[i].second.second = 0;
		}

		if (rt_glow_levels[i].second.first != 0) {
			GLES3::Utilities::texture_free_data(rt_glow_levels[i].second.first);
			rt_glow_levels[i].second.first = 0;
		}
	}
}

void RenderSceneBuffersGLES3::free_render_buffer_data()
{
	_clear_msaa3d_buffers();
	_clear_intermediate_buffers();
	_clear_back_buffers();
	_clear_glow_buffers();
}

GLuint RenderSceneBuffersGLES3::get_render_fbo()
{
	GLuint rt_fbo = 0;

	_check_render_buffers();

	if (rt_msaa3d_check_fbo_cache) {
		GLuint color = GLES3::TextureStorage::render_target_get_color(render_target);
		GLuint depth = GLES3::TextureStorage::render_target_get_depth(render_target);

		rt_fbo = _rt_get_cached_fbo(color, depth, rt_msaa3d_samples, view_count);
		if (rt_fbo == 0) {
			// Somehow couldn't obtain this? Just render without MSAA.
			rt_fbo = GLES3::TextureStorage::render_target_get_fbo(render_target);
		}
	}
	else if (rt_msaa3d_fbo != 0) {
		// We have an MSAA fbo, render to our MSAA buffer
		return rt_msaa3d_fbo;
	}
	else if (internal3d[2] != 0) {
		// We have an internal buffer, render to our internal buffer!
		return internal3d[2];
	}
	else {
		rt_fbo = GLES3::TextureStorage::render_target_get_fbo(render_target);
	}

	if (GLES3::TextureStorage::render_target_is_reattach_textures(render_target)) {
		GLuint color = GLES3::TextureStorage::render_target_get_color(render_target);
		GLuint depth = GLES3::TextureStorage::render_target_get_depth(render_target);
		bool depth_has_stencil =
			GLES3::TextureStorage::render_target_get_depth_has_stencil(render_target);

		glBindFramebuffer(GL_FRAMEBUFFER, rt_fbo);
		_rt_attach_textures(color, depth, rt_msaa3d_samples, view_count, depth_has_stencil);
		glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
	}

	return rt_fbo;
}

#endif // GLES3_ENABLED

#endif // defined(GLES3_ENABLED)

// ---------------------------------------------------------------------------
// ShaderGLES3 — GLSL Variant Generation, Compilation & Disk Cache
// ---------------------------------------------------------------------------

#ifdef GLES3_ENABLED

static String _mkid(const String& p_id)
{
	String id = "m_" + p_id.replace("__", "_dus_");
	return id.replace("__", "_dus_"); // doubleunderscore is reserved in glsl
}

void ShaderGLES3::_add_stage(const char* p_code, StageType p_stage_type)
{
	Vector<String> lines = String::utf8(p_code).split("\n");

	String text;

	for (int i = 0; i < lines.size(); i++) {
		const String& l = lines[i];
		bool push_chunk = false;

		ShaderStageChunk chunk;

		if (l.begins_with("#GLOBALS")) {
			switch (p_stage_type) {
			case STAGE_TYPE_VERTEX:
				tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_VERTEX_GLOBALS;
				break;
			case STAGE_TYPE_FRAGMENT:
				tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_FRAGMENT_GLOBALS;
				break;
			default: {
			}
			}

			push_chunk = true;
		}
		else if (l.begins_with("#MATERIAL_UNIFORMS")) {
			tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_MATERIAL_UNIFORMS;
			push_chunk = true;
		}
		else if (l.begins_with("#CODE")) {
			tuple_get<0>(chunk) = SHADER_STAGE_CHUNK_CODE;
			push_chunk = true;
			tuple_get<1>(chunk) =
				l.replace_first("#CODE", String()).remove_char(':').strip_edges().to_upper();
		}
		else {
			text += l + "\n";
		}

		if (push_chunk) {
			if (text != String()) {
				ShaderStageChunk text_chunk;
				tuple_get<0>(text_chunk) = SHADER_STAGE_CHUNK_TEXT;
				tuple_get<2>(text_chunk) = text.utf8();
				stage_templates[p_stage_type].push_back(text_chunk);
				text = String();
			}
			stage_templates[p_stage_type].push_back(chunk);
		}

		if (text != String()) {
			ShaderStageChunk text_chunk;
			tuple_get<0>(text_chunk) = SHADER_STAGE_CHUNK_TEXT;
			tuple_get<2>(text_chunk) = text.utf8();
			stage_templates[p_stage_type].push_back(text_chunk);
			text = String();
		}
	}
}

void ShaderGLES3::_setup(const char* p_vertex_code, const char* p_fragment_code, const char* p_name,
	int p_uniform_count, const char** p_uniform_names, int p_ubo_count, const UBOPair* p_ubos,
	int p_feedback_count, const Feedback* p_feedback, int p_texture_count,
	const TexUnitPair* p_tex_units, int p_specialization_count,
	const Specialization* p_specializations, int p_variant_count, const char** p_variants)
{
	name = p_name;

	for (int i = 0; i < STAGE_TYPE_MAX; i++) {
	    stage_templates[i].clear();
	}

	if (p_vertex_code) {
		_add_stage(p_vertex_code, STAGE_TYPE_VERTEX);
	}
	if (p_fragment_code) {
		_add_stage(p_fragment_code, STAGE_TYPE_FRAGMENT);
	}

	uniform_names = p_uniform_names;
	uniform_count = p_uniform_count;
	ubo_pairs = p_ubos;
	ubo_count = p_ubo_count;
	texunit_pairs = p_tex_units;
	texunit_pair_count = p_texture_count;
	specializations = p_specializations;
	specialization_count = p_specialization_count;
	specialization_default_mask = 0;
	for (int i = 0; i < specialization_count; i++) {
		if (specializations[i].second) {
			specialization_default_mask |= (uint64_t(1) << uint64_t(i));
		}
	}
	variant_defines = p_variants;
	variant_count = p_variant_count;
	feedbacks = p_feedback;
	feedback_count = p_feedback_count;

	StringBuilder tohash;
	tohash.append("[Vertex]");
	tohash.append(p_vertex_code ? String::utf8(p_vertex_code) : "");
	tohash.append("[Fragment]");
	tohash.append(p_fragment_code ? String::utf8(p_fragment_code) : "");

	tohash.append("[gl_implementation]");
	const String& vendor = String::utf8((const char*)glGetString(GL_VENDOR));
	tohash.append(vendor.is_empty() ? "unknown" : vendor);
	const String& renderer = String::utf8((const char*)glGetString(GL_RENDERER));
	tohash.append(renderer.is_empty() ? "unknown" : renderer);
	const String& version = String::utf8((const char*)glGetString(GL_VERSION));
	tohash.append(version.is_empty() ? "unknown" : version);

	base_sha256 = tohash.as_string().sha256_text();
}

RID ShaderGLES3::version_create()
{
	// initialize() was never called
	ERR_FAIL_COND_V(variant_count == 0, RID());

	Version version;
	return version_owner.make_rid(version);
}

void ShaderGLES3::_build_variant_code(StringBuilder& builder, uint32_t p_variant,
	const Version* p_version, StageType p_stage_type, uint64_t p_specialization)
{
	if (RasterizerUtilGLES3::is_gles_over_gl()) {
		builder.append("#version 330\n");
		builder.append("#define USE_GLES_OVER_GL\n");
	}
	else {
		builder.append("#version 300 es\n");
	}

	if (GLES3::Config::polyfill_half2float) {
		builder.append("#define USE_HALF2FLOAT\n");
	}

	for (int i = 0; i < specialization_count; i++) {
		if (p_specialization & (uint64_t(1) << uint64_t(i))) {
			builder.append("#define " + String(specializations[i].first) + "\n");
		}
	}
	if (p_version->uniforms.size()) {
		builder.append("#define MATERIAL_UNIFORMS_USED\n");
	}
	for (const KeyValue<String, CharString>& E : p_version->code_sections) {
		builder.append(String("#define ") + String(E.key) + "_CODE_USED\n");
	}

	builder.append("\n"); // make sure defines begin at newline
	builder.append(general_defines.get_data());
	builder.append(variant_defines[p_variant]);
	builder.append("\n");
	for (int j = 0; j < p_version->custom_defines.size(); j++) {
		builder.append(p_version->custom_defines[j].get_data());
	}
	builder.append("\n"); // make sure defines begin at newline

	// Optional support for external textures.
	if (GLES3::Config::external_texture_supported) {
		builder.append("#extension GL_OES_EGL_image_external : enable\n");
		builder.append("#extension GL_OES_EGL_image_external_essl3 : enable\n");
	}
	else {
		builder.append("#define samplerExternalOES sampler2D\n");
	}

	// Insert multiview extension loading, because it needs to appear before
	// any non-preprocessor code (like the "precision highp..." lines below).
	builder.append("#ifdef USE_MULTIVIEW\n");
	builder.append("#if defined(GL_OVR_multiview2)\n");
	builder.append("#extension GL_OVR_multiview2 : require\n");
	builder.append("#elif defined(GL_OVR_multiview)\n");
	builder.append("#extension GL_OVR_multiview : require\n");
	builder.append("#endif\n");
	if (p_stage_type == StageType::STAGE_TYPE_VERTEX) {
		builder.append("layout(num_views=2) in;\n");
	}
	builder.append("#define ViewIndex gl_ViewID_OVR\n");
	builder.append("#define MAX_VIEWS 2\n");
	builder.append("#else\n");
	builder.append("#define ViewIndex uint(0)\n");
	builder.append("#define MAX_VIEWS 1\n");
	builder.append("#endif\n");

	// Default to highp precision unless specified otherwise.
	builder.append("precision highp float;\n");
	builder.append("precision highp int;\n");
	if (!RasterizerUtilGLES3::is_gles_over_gl()) {
		builder.append("precision highp sampler2D;\n");
		builder.append("precision highp samplerCube;\n");
		builder.append("precision highp sampler2DArray;\n");
		builder.append("precision highp sampler3D;\n");
	}

	const StageTemplate& stage_template = stage_templates[p_stage_type];
	for (uint32_t i = 0; i < stage_template.size(); i++) {
		const ShaderStageChunk& chunk = stage_template[i];
		switch (tuple_get<0>(chunk)) {
		case SHADER_STAGE_CHUNK_MATERIAL_UNIFORMS: {
			builder.append(String::utf8(
				p_version->uniforms.get_data())); // uniforms (same for vertex and fragment)
		} break;
		case SHADER_STAGE_CHUNK_VERTEX_GLOBALS: {
			builder.append(String::utf8(p_version->vertex_globals.get_data())); // vertex globals
		} break;
		case SHADER_STAGE_CHUNK_FRAGMENT_GLOBALS: {
			builder.append(
				String::utf8(p_version->fragment_globals.get_data())); // fragment globals
		} break;
		case SHADER_STAGE_CHUNK_CODE: {
			if (p_version->code_sections.has(tuple_get<1>(chunk))) {
				builder.append(String::utf8(p_version->code_sections[tuple_get<1>(chunk)].get_data()));
			}
		} break;
		case SHADER_STAGE_CHUNK_TEXT: {
			builder.append(String::utf8(tuple_get<2>(chunk).get_data()));
		} break;
		}
	}
}

static void _display_error_with_code(const String& p_error, const String& p_code)
{
	int line = 1;
	Vector<String> lines = p_code.split("\n");

	for (int j = 0; j < lines.size(); j++) {
		__print_line(itos(line) + ": " + lines[j]);
		line++;
	}

	ERR_PRINT(p_error);
}

void ShaderGLES3::_get_uniform_locations(Version::Specialization& spec, Version* p_version)
{
	glUseProgram(spec.id);

	spec.uniform_location.resize(uniform_count);
	for (int i = 0; i < uniform_count; i++) {
		spec.uniform_location[i] = glGetUniformLocation(spec.id, uniform_names[i]);
	}

	for (int i = 0; i < texunit_pair_count; i++) {
		GLint loc = glGetUniformLocation(spec.id, texunit_pairs[i].first);
		if (loc >= 0) {
			if (texunit_pairs[i].second < 0) {
				glUniform1i(loc, max_image_units + texunit_pairs[i].second);
			}
			else {
				glUniform1i(loc, texunit_pairs[i].second);
			}
		}
	}

	for (int i = 0; i < ubo_count; i++) {
		GLint loc = glGetUniformBlockIndex(spec.id, ubo_pairs[i].first);
		if (loc >= 0) {
			glUniformBlockBinding(spec.id, loc, ubo_pairs[i].second);
		}
	}
	// textures
	int texture_index = 0;
	for (uint32_t i = 0; i < p_version->texture_uniforms.size(); i++) {
		String native_uniform_name = _mkid(p_version->texture_uniforms[i].first);
		GLint location = glGetUniformLocation(spec.id, (native_uniform_name).ascii().get_data());
		Vector<int32_t> texture_uniform_bindings;
		int texture_count = p_version->texture_uniforms[i].second;
		for (int j = 0; j < texture_count; j++) {
			texture_uniform_bindings.append(texture_index + base_texture_index);
			texture_index++;
		}
		glUniform1iv(location, texture_uniform_bindings.size(), texture_uniform_bindings.ptr());
	}

	glUseProgram(0);
}

void ShaderGLES3::_compile_specialization(Version::Specialization& spec, uint32_t p_variant,
	Version* p_version, uint64_t p_specialization)
{
	spec.id = glCreateProgram();
	spec.ok = false;
	GLint status;

	// vertex stage
	{
		StringBuilder builder;
		_build_variant_code(builder, p_variant, p_version, STAGE_TYPE_VERTEX, p_specialization);

		spec.vert_id = glCreateShader(GL_VERTEX_SHADER);
		String builder_string = builder.as_string();
		CharString cs = builder_string.utf8();
		const char* cstr = cs.ptr();
		GLint cstr_len = cs.length();
		glShaderSource(spec.vert_id, 1, &cstr, &cstr_len);
		glCompileShader(spec.vert_id);

		glGetShaderiv(spec.vert_id, GL_COMPILE_STATUS, &status);
		if (status == GL_FALSE) {
			GLsizei iloglen;
			glGetShaderiv(spec.vert_id, GL_INFO_LOG_LENGTH, &iloglen);

			if (iloglen < 0) {
				glDeleteShader(spec.vert_id);
				glDeleteProgram(spec.id);
				spec.id = 0;

				ERR_PRINT("No OpenGL vertex shader compiler log.");
			}
			else {
				if (iloglen == 0) {
					iloglen = 4096; // buggy driver (Adreno 220+)
				}

				char* ilogmem = (char*)Memory::alloc_static_zeroed(iloglen + 1);
				glGetShaderInfoLog(spec.vert_id, iloglen, &iloglen, ilogmem);

				String err_string = name + ": Vertex shader compilation failed:\n";

				err_string += ilogmem;

				_display_error_with_code(err_string, builder_string);

				Memory::free_static(ilogmem);
				glDeleteShader(spec.vert_id);
				glDeleteProgram(spec.id);
				spec.id = 0;
			}

			ERR_FAIL();
		}
	}

	// fragment stage
	{
		StringBuilder builder;
		_build_variant_code(builder, p_variant, p_version, STAGE_TYPE_FRAGMENT, p_specialization);

		spec.frag_id = glCreateShader(GL_FRAGMENT_SHADER);
		String builder_string = builder.as_string();
		CharString cs = builder_string.utf8();
		const char* cstr = cs.ptr();
		GLint cstr_len = cs.length();
		glShaderSource(spec.frag_id, 1, &cstr, &cstr_len);
		glCompileShader(spec.frag_id);

		glGetShaderiv(spec.frag_id, GL_COMPILE_STATUS, &status);
		if (status == GL_FALSE) {
			GLsizei iloglen;
			glGetShaderiv(spec.frag_id, GL_INFO_LOG_LENGTH, &iloglen);

			if (iloglen < 0) {
				glDeleteShader(spec.frag_id);
				glDeleteProgram(spec.id);
				spec.id = 0;

				ERR_PRINT("No OpenGL fragment shader compiler log.");
			}
			else {
				if (iloglen == 0) {
					iloglen = 4096; // buggy driver (Adreno 220+)
				}

				char* ilogmem = (char*)Memory::alloc_static_zeroed(iloglen + 1);
				glGetShaderInfoLog(spec.frag_id, iloglen, &iloglen, ilogmem);

				String err_string = name + ": Fragment shader compilation failed:\n";

				err_string += ilogmem;

				_display_error_with_code(err_string, builder_string);

				Memory::free_static(ilogmem);
				glDeleteShader(spec.frag_id);
				glDeleteProgram(spec.id);
				spec.id = 0;
			}

			ERR_FAIL();
		}
	}

	glAttachShader(spec.id, spec.frag_id);
	glAttachShader(spec.id, spec.vert_id);

	// If feedback exists, set it up.

	if (feedback_count) {
		Vector<const char*> feedback;
		for (int i = 0; i < feedback_count; i++) {
			if (feedbacks[i].second == 0 ||
				(feedbacks[i].second & p_specialization)) {
				// Specialization for this feedback is enabled
				feedback.push_back(feedbacks[i].first);
			}
		}

		if (feedback.size()) {
			glTransformFeedbackVaryings(
				spec.id, feedback.size(), feedback.ptr(), GL_INTERLEAVED_ATTRIBS);
		}
	}

	glLinkProgram(spec.id);

	glGetProgramiv(spec.id, GL_LINK_STATUS, &status);
	if (status == GL_FALSE) {
		GLsizei iloglen;
		glGetProgramiv(spec.id, GL_INFO_LOG_LENGTH, &iloglen);

		if (iloglen < 0) {
			glDeleteShader(spec.frag_id);
			glDeleteShader(spec.vert_id);
			glDeleteProgram(spec.id);
			spec.id = 0;

			ERR_PRINT("No OpenGL program link log. Something is wrong.");
			ERR_FAIL();
		}

		if (iloglen == 0) {
			iloglen = 4096; // buggy driver (Adreno 220+)
		}

		char* ilogmem = (char*)Memory::alloc_static(iloglen + 1);
		ilogmem[iloglen] = '\0';
		glGetProgramInfoLog(spec.id, iloglen, &iloglen, ilogmem);

		String err_string = name + ": Program linking failed:\n";

		err_string += ilogmem;

		_display_error_with_code(err_string, String());

		Memory::free_static(ilogmem);
		glDeleteShader(spec.frag_id);
		glDeleteShader(spec.vert_id);
		glDeleteProgram(spec.id);
		spec.id = 0;

		ERR_FAIL();
	}

	_get_uniform_locations(spec, p_version);

	spec.ok = true;
}

RenderingServerTypes::ShaderNativeSourceCode ShaderGLES3::version_get_native_source_code(
	RID p_version)
{
	Version* version = version_owner.get_or_null(p_version);
	RenderingServerTypes::ShaderNativeSourceCode source_code;
	ERR_FAIL_NULL_V(version, source_code);

	source_code.resize(variant_count);

	for (int i = 0; i < source_code.size(); i++) {
		// vertex stage

		{
			StringBuilder builder;
			_build_variant_code(
				builder, i, version, STAGE_TYPE_VERTEX, specialization_default_mask);

			RenderingServerTypes::ShaderNativeSourceStage stage;
			stage.first = "vertex";
			stage.second = builder.as_string();

			source_code.write[i].push_back(stage);
		}

		// fragment stage
		{
			StringBuilder builder;
			_build_variant_code(
				builder, i, version, STAGE_TYPE_FRAGMENT, specialization_default_mask);

			RenderingServerTypes::ShaderNativeSourceStage stage;
			stage.first = "fragment";
			stage.second = builder.as_string();

			source_code.write[i].push_back(stage);
		}
	}

	return source_code;
}

String ShaderGLES3::_version_get_sha1(Version* p_version) const
{
	StringBuilder hash_build;

	hash_build.append("[uniforms]");
	hash_build.append(p_version->uniforms.get_data());
	hash_build.append("[vertex_globals]");
	hash_build.append(p_version->vertex_globals.get_data());
	hash_build.append("[fragment_globals]");
	hash_build.append(p_version->fragment_globals.get_data());

	Vector<String> code_sections;
	for (const KeyValue<String, CharString>& E : p_version->code_sections) {
		code_sections.push_back(E.key);
	}
	code_sections.sort();

	for (int i = 0; i < code_sections.size(); i++) {
		hash_build.append(String("[code:") + String(code_sections[i]) + "]");
		hash_build.append(p_version->code_sections[code_sections[i]].get_data());
	}
	for (int i = 0; i < p_version->custom_defines.size(); i++) {
		hash_build.append("[custom_defines:" + itos(i) + "]");
		hash_build.append(p_version->custom_defines[i].get_data());
	}
	if (RasterizerUtilGLES3::is_gles_over_gl()) {
		hash_build.append("[gl]");
	}
	else {
		hash_build.append("[gles]");
	}

	return hash_build.as_string().sha1_text();
}

#ifndef WEB_ENABLED // not supported in webgl
static const char* shader_file_header = "GLSC";
static const uint32_t cache_file_version = 3;
#endif

bool ShaderGLES3::_load_from_cache(Version* p_version)
{
#ifdef WEB_ENABLED // not supported in webgl
	return false;
#else
#if !defined(ANDROID_ENABLED) && !defined(IOS_ENABLED)
	if (RasterizerUtilGLES3::is_gles_over_gl() &&
		(glProgramBinary == nullptr)) { // ARB_get_program_binary extension not available.
		return false;
	}
#endif
	String sha1 = _version_get_sha1(p_version);
	String path =
		shader_cache_dir.path_join(name).path_join(base_sha256).path_join(sha1) + ".cache";

	Ref<FileAccess> f = FileAccess::open(path, FileAccess::READ);
	if (f.is_null()) {
		return false;
	}

	char header[5] = {};
	f->get_buffer((uint8_t*)header, 4);
	ERR_FAIL_COND_V(header != String(shader_file_header), false);

	uint32_t file_version = f->get_32();
	if (file_version != cache_file_version) {
		return false; // wrong version
	}

	int cache_variant_count = static_cast<int>(f->get_32());
	ERR_FAIL_COND_V_MSG(cache_variant_count != variant_count, false,
		"shader cache variant count mismatch, expected " + itos(variant_count) + " got " +
			itos(cache_variant_count)); // should not happen but check

	LocalVector<AHashMap<uint64_t, Version::Specialization>> variants;
	for (int i = 0; i < cache_variant_count; i++) {
		uint32_t cache_specialization_count = f->get_32();
		AHashMap<uint64_t, Version::Specialization> variant;
		for (uint32_t j = 0; j < cache_specialization_count; j++) {
			uint64_t specialization_key = f->get_64();
			uint32_t variant_size = f->get_32();
			if (variant_size == 0) {
				continue;
			}
			uint32_t variant_format = f->get_32();
			Vector<uint8_t> variant_bytes;
			variant_bytes.resize(variant_size);

			uint32_t br = f->get_buffer(variant_bytes.ptrw(), variant_size);

			ERR_FAIL_COND_V(br != variant_size, false);

			Version::Specialization specialization;

			specialization.id = glCreateProgram();
			if (feedback_count) {
				Vector<const char*> feedback;
				for (int feedback_index = 0; feedback_index < feedback_count; feedback_index++) {
					if (feedbacks[feedback_index].second == 0 ||
						(feedbacks[feedback_index].second & specialization_key)) {
						// Specialization for this feedback is enabled.
						feedback.push_back(feedbacks[feedback_index].first);
					}
				}

				if (!feedback.is_empty()) {
					glTransformFeedbackVaryings(
						specialization.id, feedback.size(), feedback.ptr(), GL_INTERLEAVED_ATTRIBS);
				}
			}
			glProgramBinary(
				specialization.id, variant_format, variant_bytes.ptr(), variant_bytes.size());

			GLint link_status = 0;
			glGetProgramiv(specialization.id, GL_LINK_STATUS, &link_status);
			if (link_status != GL_TRUE) {
				WARN_PRINT_ONCE("Failed to load cached shader, recompiling.");
				return false;
			}

			_get_uniform_locations(specialization, p_version);

			specialization.ok = true;

			variant.insert(specialization_key, specialization);
		}
		variants.push_back(std::move(variant));
	}
	p_version->variants = variants;

	return true;
#endif // WEB_ENABLED
}

void ShaderGLES3::_save_to_cache(Version* p_version)
{
#ifdef WEB_ENABLED // not supported in webgl
	return;
#else
	ERR_FAIL_COND(!shader_cache_dir_valid);
#if !defined(ANDROID_ENABLED) && !defined(IOS_ENABLED)
	if (RasterizerUtilGLES3::is_gles_over_gl() &&
		(glGetProgramBinary == nullptr)) { // ARB_get_program_binary extension not available.
		return;
	}
#endif
	String sha1 = _version_get_sha1(p_version);
	String path =
		shader_cache_dir.path_join(name).path_join(base_sha256).path_join(sha1) + ".cache";

	Error error;
	Ref<FileAccess> f = FileAccess::open(path, FileAccess::WRITE, &error);
	ERR_FAIL_COND(f.is_null());
	f->store_buffer((const uint8_t*)shader_file_header, 4);
	f->store_32(cache_file_version);
	f->store_32(variant_count);

	for (int i = 0; i < variant_count; i++) {
		int cache_specialization_count = p_version->variants[i].size();
		f->store_32(cache_specialization_count);

		for (KeyValue<uint64_t, ShaderGLES3::Version::Specialization>& kv :
			p_version->variants[i]) {
			const uint64_t specialization_key = kv.key;
			f->store_64(specialization_key);

			const Version::Specialization* specialization = &kv.value;
			GLint program_size = 0;
			glGetProgramiv(specialization->id, GL_PROGRAM_BINARY_LENGTH, &program_size);
			if (program_size == 0) {
				f->store_32(0);
				continue;
			}
			PackedByteArray compiled_program;
			compiled_program.resize(program_size);
			GLenum binary_format = 0;
			glGetProgramBinary(
				specialization->id, program_size, nullptr, &binary_format, compiled_program.ptrw());
			if (program_size != compiled_program.size()) {
				f->store_32(0);
				continue;
			}
			f->store_32(program_size);
			f->store_32(binary_format);
			f->store_buffer(compiled_program.ptr(), compiled_program.size());
		}
	}
#endif // WEB_ENABLED
}

void ShaderGLES3::_clear_version(Version* p_version)
{
	// Variants not compiled yet, just return
	if (p_version->variants.is_empty()) {
		return;
	}

	for (int i = 0; i < variant_count; i++) {
		for (KeyValue<uint64_t, Version::Specialization>& kv : p_version->variants[i]) {
			if (kv.value.id != 0) {
				glDeleteShader(kv.value.vert_id);
				glDeleteShader(kv.value.frag_id);
				glDeleteProgram(kv.value.id);
			}
		}
	}

	p_version->variants.clear();
}

void ShaderGLES3::_initialize_version(Version* p_version)
{
	ERR_FAIL_COND(p_version->variants.size() > 0);
	bool use_cache = shader_cache_dir_valid &&
					 !(feedback_count > 0 &&
						 GLES3::Config::disable_transform_feedback_shader_cache);
	if (use_cache && _load_from_cache(p_version)) {
		return;
	}
	p_version->variants.reserve(variant_count);
	for (int i = 0; i < variant_count; i++) {
		p_version->variants.push_back(AHashMap<uint64_t, Version::Specialization>());
		Version::Specialization spec;
		_compile_specialization(spec, i, p_version, specialization_default_mask);
		p_version->variants[i].insert(specialization_default_mask, spec);
	}
	if (use_cache) {
		_save_to_cache(p_version);
	}
}

void ShaderGLES3::version_set_code(RID p_version, const HashMap<String, String>& p_code,
	const String& p_uniforms, const String& p_vertex_globals, const String& p_fragment_globals,
	const Vector<String>& p_custom_defines,
	const LocalVector<ShaderGLES3::TextureUniformData>& p_texture_uniforms, bool p_initialize)
{
	Version* version = version_owner.get_or_null(p_version);
	ERR_FAIL_NULL(version);

	_clear_version(version); // clear if existing

	version->vertex_globals = p_vertex_globals.utf8();
	version->fragment_globals = p_fragment_globals.utf8();
	version->uniforms = p_uniforms.utf8();
	version->code_sections.clear();
	version->texture_uniforms = p_texture_uniforms;
	for (const KeyValue<String, String>& E : p_code) {
		version->code_sections[String(E.key.to_upper())] = E.value.utf8();
	}

	version->custom_defines.clear();
	for (int i = 0; i < p_custom_defines.size(); i++) {
		version->custom_defines.push_back(p_custom_defines[i].utf8());
	}

	if (p_initialize) {
		_initialize_version(version);
	}
}

bool ShaderGLES3::version_is_valid(RID p_version)
{
	Version* version = version_owner.get_or_null(p_version);
	return version != nullptr;
}

bool ShaderGLES3::version_free(RID p_version)
{
	if (version_owner.owns(p_version)) {
		Version* version = version_owner.get_or_null(p_version);
		_clear_version(version);
		version_owner.free(p_version);
	}
	else {
		return false;
	}

	return true;
}

bool ShaderGLES3::shader_cache_cleanup_on_start = false;

ShaderGLES3::ShaderGLES3() {}

void ShaderGLES3::initialize(const String& p_general_defines, int p_base_texture_index)
{
	general_defines = p_general_defines.utf8();
	base_texture_index = p_base_texture_index;

	if (shader_cache_dir != String()) {
		StringBuilder hash_build;

		hash_build.append("[base_hash]");
		hash_build.append(base_sha256);
		hash_build.append("[general_defines]");
		hash_build.append(general_defines.get_data());
		for (int i = 0; i < variant_count; i++) {
			hash_build.append("[variant_defines:" + itos(i) + "]");
			hash_build.append(variant_defines[i]);
		}

		base_sha256 = hash_build.as_string().sha256_text();

		Ref<DirAccess> d = DirAccess::open(shader_cache_dir);
		ERR_FAIL_COND(d.is_null());
		if (d->change_dir(name) != OK) {
			Error err = d->make_dir(name);
			ERR_FAIL_COND(err != OK);
			d->change_dir(name);
		}

		// erase other versions?
		if (shader_cache_cleanup_on_start) {
		}
		//
		if (d->change_dir(base_sha256) != OK) {
			Error err = d->make_dir(base_sha256);
			ERR_FAIL_COND(err != OK);
		}
		shader_cache_dir_valid = true;

		print_verbose("Shader '" + name + "' SHA256: " + base_sha256);
	}

	ERR_FAIL_COND(!GLES3::Config::is_initialized());
	max_image_units = GLES3::Config::max_texture_image_units;
}

void ShaderGLES3::set_shader_cache_dir(const String& p_dir) { shader_cache_dir = p_dir; }

void ShaderGLES3::set_shader_cache_save_compressed(bool p_enable)
{
	shader_cache_save_compressed = p_enable;
}

void ShaderGLES3::set_shader_cache_save_compressed_zstd(bool p_enable)
{
	shader_cache_save_compressed_zstd = p_enable;
}

void ShaderGLES3::set_shader_cache_save_debug(bool p_enable) { shader_cache_save_debug = p_enable; }

String ShaderGLES3::shader_cache_dir;
bool ShaderGLES3::shader_cache_save_compressed = true;
bool ShaderGLES3::shader_cache_save_compressed_zstd = true;
bool ShaderGLES3::shader_cache_save_debug = true;

ShaderGLES3::~ShaderGLES3()
{
	LocalVector<RID> remaining = version_owner.get_owned_list();
	if (remaining.size()) {
		ERR_PRINT(itos(remaining.size()) + " shaders of type " + name + " were never freed");
		for (RID& rid : remaining) {
			version_free(rid);
		}
	}
}
#endif

// ---------------------------------------------------------------------------
// RasterizerGLES3 — Frame Lifecycle, GL Context & Boot Splash
// ---------------------------------------------------------------------------

#ifdef GLES3_ENABLED

#define _EXT_DEBUG_OUTPUT_SYNCHRONOUS_ARB 0x8242
#define _EXT_DEBUG_NEXT_LOGGED_MESSAGE_LENGTH_ARB 0x8243
#define _EXT_DEBUG_CALLBACK_FUNCTION_ARB 0x8244
#define _EXT_DEBUG_CALLBACK_USER_PARAM_ARB 0x8245
#define _EXT_DEBUG_SOURCE_API_ARB 0x8246
#define _EXT_DEBUG_SOURCE_WINDOW_SYSTEM_ARB 0x8247
#define _EXT_DEBUG_SOURCE_SHADER_COMPILER_ARB 0x8248
#define _EXT_DEBUG_SOURCE_THIRD_PARTY_ARB 0x8249
#define _EXT_DEBUG_SOURCE_APPLICATION_ARB 0x824A
#define _EXT_DEBUG_SOURCE_OTHER_ARB 0x824B
#define _EXT_DEBUG_TYPE_ERROR_ARB 0x824C
#define _EXT_DEBUG_TYPE_DEPRECATED_BEHAVIOR_ARB 0x824D
#define _EXT_DEBUG_TYPE_UNDEFINED_BEHAVIOR_ARB 0x824E
#define _EXT_DEBUG_TYPE_PORTABILITY_ARB 0x824F
#define _EXT_DEBUG_TYPE_PERFORMANCE_ARB 0x8250
#define _EXT_DEBUG_TYPE_OTHER_ARB 0x8251
#define _EXT_DEBUG_TYPE_MARKER_ARB 0x8268
#define _EXT_MAX_DEBUG_MESSAGE_LENGTH_ARB 0x9143
#define _EXT_MAX_DEBUG_LOGGED_MESSAGES_ARB 0x9144
#define _EXT_DEBUG_LOGGED_MESSAGES_ARB 0x9145
#define _EXT_DEBUG_SEVERITY_HIGH_ARB 0x9146
#define _EXT_DEBUG_SEVERITY_MEDIUM_ARB 0x9147
#define _EXT_DEBUG_SEVERITY_LOW_ARB 0x9148
#define _EXT_DEBUG_OUTPUT 0x92E0

#ifndef GL_FRAMEBUFFER_SRGB
#define GL_FRAMEBUFFER_SRGB 0x8DB9
#endif

#ifndef GLAPIENTRY
#if defined(WINDOWS_ENABLED)
#define GLAPIENTRY APIENTRY
#else
#define GLAPIENTRY
#endif
#endif

#include "servers/display/display_server.hh"

#if defined(EGL_ENABLED) || defined(ANDROID_ENABLED)
#include "servers/display/display_server.hh"
#endif

#if defined(GLAD_ENABLED) || defined(EGL_ENABLED) || defined(ANDROID_ENABLED)
// We can debug GL if we use GLAD or EGL, so not on iOS or Web.
#define GL_DEBUG_CALLBACK

#ifdef _WIN32
#define strcpy strcpy_s
#endif
#endif // GLAD_ENABLED || EGL_ENABLED || ANDROID_ENABLED

#ifdef WINDOWS_ENABLED
bool RasterizerGLES3::screen_flipped_y = false;
#endif

void RasterizerGLES3::begin_frame(double frame_step)
{
	frame++;
	delta = frame_step;

	time_total += frame_step;

	RasterizerCanvasGLES3::set_time(time_total);
	scene->set_time(time_total, frame_step);

	GLES3::Utilities::_capture_timestamps_begin();
}

void RasterizerGLES3::bind_mesh_storage()
{
	RendererMeshStorage::mesh_allocate = &GLES3::MeshStorage::mesh_allocate;
	RendererMeshStorage::mesh_initialize = &GLES3::MeshStorage::mesh_initialize;
	RendererMeshStorage::mesh_set_blend_shape_count =
		&GLES3::MeshStorage::mesh_set_blend_shape_count;
	RendererMeshStorage::mesh_needs_instance = &GLES3::MeshStorage::mesh_needs_instance;
	RendererMeshStorage::mesh_add_surface = &GLES3::MeshStorage::mesh_add_surface;
	RendererMeshStorage::mesh_get_blend_shape_count =
		&GLES3::MeshStorage::mesh_get_blend_shape_count;
	RendererMeshStorage::mesh_set_blend_shape_mode = &GLES3::MeshStorage::mesh_set_blend_shape_mode;
	RendererMeshStorage::mesh_get_blend_shape_mode = &GLES3::MeshStorage::mesh_get_blend_shape_mode;
	RendererMeshStorage::mesh_surface_update_vertex_region =
		&GLES3::MeshStorage::mesh_surface_update_vertex_region;
	RendererMeshStorage::mesh_surface_update_attribute_region =
		&GLES3::MeshStorage::mesh_surface_update_attribute_region;
	RendererMeshStorage::mesh_surface_update_skin_region =
		&GLES3::MeshStorage::mesh_surface_update_skin_region;
	RendererMeshStorage::mesh_surface_update_index_region =
		&GLES3::MeshStorage::mesh_surface_update_index_region;
	RendererMeshStorage::mesh_surface_set_material = &GLES3::MeshStorage::mesh_surface_set_material;
	RendererMeshStorage::mesh_surface_get_material = &GLES3::MeshStorage::mesh_surface_get_material;
	RendererMeshStorage::mesh_get_surface = [](RID p_mesh, int p_surface) {
		return GLES3::MeshStorage::mesh_get_surface(p_mesh, p_surface);
	};
	RendererMeshStorage::mesh_surface_get_vertex_buffer_rd_rid =
		&GLES3::MeshStorage::mesh_surface_get_vertex_buffer_rd_rid;
	RendererMeshStorage::mesh_surface_get_attribute_buffer_rd_rid =
		&GLES3::MeshStorage::mesh_surface_get_attribute_buffer_rd_rid;
	RendererMeshStorage::mesh_surface_get_skin_buffer_rd_rid =
		&GLES3::MeshStorage::mesh_surface_get_skin_buffer_rd_rid;
	RendererMeshStorage::mesh_surface_get_index_buffer_rd_rid =
		&GLES3::MeshStorage::mesh_surface_get_index_buffer_rd_rid;
	RendererMeshStorage::mesh_get_surface_count = &GLES3::MeshStorage::mesh_get_surface_count;
	RendererMeshStorage::mesh_set_custom_aabb = &GLES3::MeshStorage::mesh_set_custom_aabb;
	RendererMeshStorage::mesh_get_custom_aabb = &GLES3::MeshStorage::mesh_get_custom_aabb;
	RendererMeshStorage::mesh_get_aabb = &GLES3::MeshStorage::mesh_get_aabb;
	RendererMeshStorage::mesh_set_path = &GLES3::MeshStorage::mesh_set_path;
	RendererMeshStorage::mesh_get_path = &GLES3::MeshStorage::mesh_get_path;
	RendererMeshStorage::mesh_set_shadow_mesh = &GLES3::MeshStorage::mesh_set_shadow_mesh;
	RendererMeshStorage::mesh_clear = &GLES3::MeshStorage::mesh_clear;
	RendererMeshStorage::mesh_surface_remove = &GLES3::MeshStorage::mesh_surface_remove;
	RendererMeshStorage::mesh_debug_usage = &GLES3::MeshStorage::mesh_debug_usage;

	RendererMeshStorage::mesh_instance_create = &GLES3::MeshStorage::mesh_instance_create;
	RendererMeshStorage::mesh_instance_free = &GLES3::MeshStorage::mesh_instance_free;
	RendererMeshStorage::mesh_instance_set_skeleton =
		&GLES3::MeshStorage::mesh_instance_set_skeleton;
	RendererMeshStorage::mesh_instance_set_blend_shape_weight =
		&GLES3::MeshStorage::mesh_instance_set_blend_shape_weight;
	RendererMeshStorage::mesh_instance_check_for_update =
		&GLES3::MeshStorage::mesh_instance_check_for_update;
	RendererMeshStorage::mesh_instance_set_canvas_item_transform =
		&GLES3::MeshStorage::mesh_instance_set_canvas_item_transform;
	RendererMeshStorage::update_mesh_instances = &GLES3::MeshStorage::update_mesh_instances;

	RendererMeshStorage::_multimesh_allocate = &GLES3::MeshStorage::_multimesh_allocate;
	RendererMeshStorage::_multimesh_initialize = &GLES3::MeshStorage::_multimesh_initialize;
	RendererMeshStorage::_multimesh_free = &GLES3::MeshStorage::_multimesh_free;
	RendererMeshStorage::_multimesh_allocate_data = &GLES3::MeshStorage::_multimesh_allocate_data;
	RendererMeshStorage::_multimesh_get_instance_count =
		&GLES3::MeshStorage::_multimesh_get_instance_count;
	RendererMeshStorage::_multimesh_set_mesh = &GLES3::MeshStorage::_multimesh_set_mesh;
	RendererMeshStorage::_multimesh_instance_set_transform =
		&GLES3::MeshStorage::_multimesh_instance_set_transform;
	RendererMeshStorage::_multimesh_instance_set_transform_2d =
		&GLES3::MeshStorage::_multimesh_instance_set_transform_2d;
	RendererMeshStorage::_multimesh_instance_set_color =
		&GLES3::MeshStorage::_multimesh_instance_set_color;
	RendererMeshStorage::_multimesh_instance_set_custom_data =
		&GLES3::MeshStorage::_multimesh_instance_set_custom_data;
	RendererMeshStorage::_multimesh_set_custom_aabb =
		&GLES3::MeshStorage::_multimesh_set_custom_aabb;
	RendererMeshStorage::_multimesh_get_custom_aabb =
		&GLES3::MeshStorage::_multimesh_get_custom_aabb;
	RendererMeshStorage::_multimesh_get_mesh = &GLES3::MeshStorage::_multimesh_get_mesh;
	RendererMeshStorage::_multimesh_instance_get_transform =
		&GLES3::MeshStorage::_multimesh_instance_get_transform;
	RendererMeshStorage::_multimesh_instance_get_transform_2d =
		&GLES3::MeshStorage::_multimesh_instance_get_transform_2d;
	RendererMeshStorage::_multimesh_instance_get_color =
		&GLES3::MeshStorage::_multimesh_instance_get_color;
	RendererMeshStorage::_multimesh_instance_get_custom_data =
		&GLES3::MeshStorage::_multimesh_instance_get_custom_data;
	RendererMeshStorage::_multimesh_set_buffer = &GLES3::MeshStorage::_multimesh_set_buffer;
	RendererMeshStorage::_multimesh_get_command_buffer_rd_rid =
		&GLES3::MeshStorage::_multimesh_get_command_buffer_rd_rid;
	RendererMeshStorage::_multimesh_get_buffer_rd_rid =
		&GLES3::MeshStorage::_multimesh_get_buffer_rd_rid;
	RendererMeshStorage::_multimesh_get_buffer = &GLES3::MeshStorage::_multimesh_get_buffer;
	RendererMeshStorage::_multimesh_set_visible_instances =
		&GLES3::MeshStorage::_multimesh_set_visible_instances;
	RendererMeshStorage::_multimesh_get_visible_instances =
		&GLES3::MeshStorage::_multimesh_get_visible_instances;
	RendererMeshStorage::_multimesh_get_aabb = &GLES3::MeshStorage::_multimesh_get_aabb;
	RendererMeshStorage::_multimesh_get_interpolator =
		&GLES3::MeshStorage::_multimesh_get_interpolator;

	RendererMeshStorage::skeleton_allocate = &GLES3::MeshStorage::skeleton_allocate;
	RendererMeshStorage::skeleton_initialize = &GLES3::MeshStorage::skeleton_initialize;
	RendererMeshStorage::skeleton_free = &GLES3::MeshStorage::skeleton_free;
	RendererMeshStorage::skeleton_allocate_data = &GLES3::MeshStorage::skeleton_allocate_data;
	RendererMeshStorage::skeleton_set_base_transform_2d =
		&GLES3::MeshStorage::skeleton_set_base_transform_2d;
	RendererMeshStorage::skeleton_get_bone_count = &GLES3::MeshStorage::skeleton_get_bone_count;
	RendererMeshStorage::skeleton_bone_set_transform =
		&GLES3::MeshStorage::skeleton_bone_set_transform;
	RendererMeshStorage::skeleton_bone_get_transform =
		&GLES3::MeshStorage::skeleton_bone_get_transform;
	RendererMeshStorage::skeleton_bone_set_transform_2d =
		&GLES3::MeshStorage::skeleton_bone_set_transform_2d;
	RendererMeshStorage::skeleton_bone_get_transform_2d =
		&GLES3::MeshStorage::skeleton_bone_get_transform_2d;
	RendererMeshStorage::skeleton_update_dependency =
		&GLES3::MeshStorage::skeleton_update_dependency;
}

void RasterizerGLES3::end_frame(bool p_swap_buffers)
{
	GLES3::Utilities::capture_timestamps_end();
	if (!p_swap_buffers) {
		glFinish();
	}
}

void RasterizerGLES3::gl_end_frame(bool p_swap_buffers)
{
	if (p_swap_buffers) {
		DisplayServer::swap_buffers();
	}
	else {
		glFinish();
	}
}

#ifdef GL_DEBUG_CALLBACK
static void GLAPIENTRY _gl_debug_print(GLenum source, GLenum type, GLuint id, GLenum severity,
	GLsizei length, const GLchar* message, const GLvoid* userParam)
{
	// These are ultimately annoying, so removing for now.
	if (type == _EXT_DEBUG_TYPE_OTHER_ARB || type == _EXT_DEBUG_TYPE_PERFORMANCE_ARB ||
		type == _EXT_DEBUG_TYPE_MARKER_ARB) {
		return;
	}

	char debSource[256], debType[256], debSev[256];

	if (source == _EXT_DEBUG_SOURCE_API_ARB) {
		strcpy(debSource, "OpenGL");
	}
	else if (source == _EXT_DEBUG_SOURCE_WINDOW_SYSTEM_ARB) {
		strcpy(debSource, "Windows");
	}
	else if (source == _EXT_DEBUG_SOURCE_SHADER_COMPILER_ARB) {
		strcpy(debSource, "Shader Compiler");
	}
	else if (source == _EXT_DEBUG_SOURCE_THIRD_PARTY_ARB) {
		strcpy(debSource, "Third Party");
	}
	else if (source == _EXT_DEBUG_SOURCE_APPLICATION_ARB) {
		strcpy(debSource, "Application");
	}
	else if (source == _EXT_DEBUG_SOURCE_OTHER_ARB) {
		strcpy(debSource, "Other");
	}
	else {
		ERR_FAIL_MSG(
			vformat("GL ERROR: Invalid or unhandled source '%d' in debug callback.", source));
	}

	if (type == _EXT_DEBUG_TYPE_ERROR_ARB) {
		strcpy(debType, "Error");
	}
	else if (type == _EXT_DEBUG_TYPE_DEPRECATED_BEHAVIOR_ARB) {
		strcpy(debType, "Deprecated behavior");
	}
	else if (type == _EXT_DEBUG_TYPE_UNDEFINED_BEHAVIOR_ARB) {
		strcpy(debType, "Undefined behavior");
	}
	else if (type == _EXT_DEBUG_TYPE_PORTABILITY_ARB) {
		strcpy(debType, "Portability");
	}
	else {
		ERR_FAIL_MSG(vformat("GL ERROR: Invalid or unhandled type '%d' in debug callback.", type));
	}

	if (severity == _EXT_DEBUG_SEVERITY_HIGH_ARB) {
		strcpy(debSev, "High");
	}
	else if (severity == _EXT_DEBUG_SEVERITY_MEDIUM_ARB) {
		strcpy(debSev, "Medium");
	}
	else if (severity == _EXT_DEBUG_SEVERITY_LOW_ARB) {
		strcpy(debSev, "Low");
	}
	else {
		ERR_FAIL_MSG(
			vformat("GL ERROR: Invalid or unhandled severity '%d' in debug callback.", severity));
	}

	String output = String() + "GL ERROR: Source: " + debSource + "\tType: " + debType +
					"\tID: " + itos(id) + "\tSeverity: " + debSev + "\tMessage: " + message;

	ERR_PRINT(output);
}
#endif // GL_DEBUG_CALLBACK

typedef void(GLAPIENTRY* DEBUGPROCARB)(GLenum source, GLenum type, GLuint id, GLenum severity,
	GLsizei length, const char* message, const void* userParam);

typedef void(GLAPIENTRY* DebugMessageCallbackARB)(DEBUGPROCARB callback, const void* userParam);

#if defined(GLAD_ENABLED) && defined(EGL_ENABLED)
void* _egl_load_function_wrapper(const char* p_name) { return (void*)eglGetProcAddress(p_name); }
#endif

void RasterizerGLES3::initialize()
{
#ifdef GLAD_ENABLED
	bool glad_loaded = false;

#ifdef EGL_ENABLED
#if defined(EGL_STATIC)
	bool has_egl = true;
#else
	bool has_egl = (eglGetProcAddress != nullptr);
#endif

	if (RasterizerUtilGLES3::is_gles_over_gl()) {
		if (has_egl && !glad_loaded && gladLoadGL((GLADloadfunc)&_egl_load_function_wrapper)) {
			glad_loaded = true;
		}
	}
	else {
		if (has_egl && !glad_loaded && gladLoadGLES2((GLADloadfunc)&_egl_load_function_wrapper)) {
			glad_loaded = true;
		}
	}
#endif // EGL_ENABLED

	if (RasterizerUtilGLES3::is_gles_over_gl()) {
		if (!glad_loaded && gladLoaderLoadGL()) {
			glad_loaded = true;
		}
#ifdef GLES_API_ENABLED
	}
	else {
		if (!glad_loaded && gladLoaderLoadGLES2()) {
			glad_loaded = true;
		}
#endif
	}

	ERR_FAIL_COND_MSG(!glad_loaded, "Error initializing GLAD.");
#endif // GLAD_ENABLED

	// Print adapter details only AFTER GLAD has populated glGetString
	Engine::print_header(vformat("OpenGL API %s - Compatibility - Using Device: %s - %s",
		Renderer::get_video_adapter_api_version(), Renderer::get_video_adapter_vendor(),
		Renderer::get_video_adapter_name()));
	if (Engine::get_gpu_index() >= 0) {
		WARN_PRINT(
			"The Compatibility renderer does not support overriding the GPU with the --gpu-index "
			"command line argument. Falling back to the default GPU for OpenGL applications.");
	}

#ifdef GL_DEBUG_CALLBACK
	// Setup OpenGL debug callback, via DebugMessageCallbackARB (GLAD or EGL).

#ifdef GLAD_ENABLED
	if (RasterizerUtilGLES3::is_gles_over_gl()) {
		if (OS::is_stdout_verbose()) {
			if (GLAD_GL_ARB_debug_output) {
				glEnable(_EXT_DEBUG_OUTPUT_SYNCHRONOUS_ARB);
				glDebugMessageCallbackARB((GLDEBUGPROCARB)_gl_debug_print, nullptr);
				glEnable(_EXT_DEBUG_OUTPUT);
			}
			else {
				__print_line("OpenGL debugging not supported!");
			}
		}
	}

#ifdef GL_API_ENABLED
	if (RasterizerUtilGLES3::is_gles_over_gl()) {
		if (OS::is_stdout_verbose() && GLAD_GL_ARB_debug_output) {
			glDebugMessageControlARB(_EXT_DEBUG_SOURCE_API_ARB, _EXT_DEBUG_TYPE_ERROR_ARB,
				_EXT_DEBUG_SEVERITY_HIGH_ARB, 0, nullptr, GL_TRUE);
			glDebugMessageControlARB(_EXT_DEBUG_SOURCE_API_ARB,
				_EXT_DEBUG_TYPE_DEPRECATED_BEHAVIOR_ARB, _EXT_DEBUG_SEVERITY_HIGH_ARB, 0, nullptr,
				GL_TRUE);
			glDebugMessageControlARB(_EXT_DEBUG_SOURCE_API_ARB,
				_EXT_DEBUG_TYPE_UNDEFINED_BEHAVIOR_ARB, _EXT_DEBUG_SEVERITY_HIGH_ARB, 0, nullptr,
				GL_TRUE);
			glDebugMessageControlARB(_EXT_DEBUG_SOURCE_API_ARB, _EXT_DEBUG_TYPE_PORTABILITY_ARB,
				_EXT_DEBUG_SEVERITY_HIGH_ARB, 0, nullptr, GL_TRUE);
			glDebugMessageControlARB(_EXT_DEBUG_SOURCE_API_ARB, _EXT_DEBUG_TYPE_PERFORMANCE_ARB,
				_EXT_DEBUG_SEVERITY_HIGH_ARB, 0, nullptr, GL_TRUE);
			glDebugMessageControlARB(_EXT_DEBUG_SOURCE_API_ARB, _EXT_DEBUG_TYPE_OTHER_ARB,
				_EXT_DEBUG_SEVERITY_HIGH_ARB, 0, nullptr, GL_TRUE);
		}
	}
#endif // GL_API_ENABLED
#endif // GLAD_ENABLED

#if defined(EGL_ENABLED) || defined(ANDROID_ENABLED)
#ifdef GLES_API_ENABLED
	if (!RasterizerUtilGLES3::is_gles_over_gl()) {
		if (OS::is_stdout_verbose()) {
			DebugMessageCallbackARB callback =
				(DebugMessageCallbackARB)eglGetProcAddress("glDebugMessageCallback");
			if (!callback) {
				callback = (DebugMessageCallbackARB)eglGetProcAddress("glDebugMessageCallbackKHR");
			}

			if (callback) {
				__print_line("godot: ENABLING GL DEBUG");
				glEnable(_EXT_DEBUG_OUTPUT_SYNCHRONOUS_ARB);
				callback((DEBUGPROCARB)_gl_debug_print, nullptr);
				glEnable(_EXT_DEBUG_OUTPUT);
			}
		}
	}
#endif // GLES_API_ENABLED
#endif // EGL_ENABLED || ANDROID_ENABLED

#endif // GL_DEBUG_CALLBACK

	{
		// Setup shader cache.

		String shader_cache_dir = Engine::get_shader_cache_path();
		if (shader_cache_dir.is_empty()) {
			shader_cache_dir = "user://";
		}
		Ref<DirAccess> da = DirAccess::open(shader_cache_dir);
		if (da.is_null()) {
			ERR_PRINT("Can't create shader cache folder, no shader caching will happen: " +
					  shader_cache_dir);
		}
		else {
			Error err = da->change_dir("shader_cache");
			if (err != OK) {
				err = da->make_dir("shader_cache");
			}
			if (err != OK) {
				ERR_PRINT("Can't create shader cache folder, no shader caching will happen: " +
						  shader_cache_dir);
			}
			else {
				shader_cache_dir = shader_cache_dir.path_join("shader_cache");
				if (!Engine::is_editor_hint()) {
					shader_cache_dir = String(); // disable only if not editor
				}
				if (!shader_cache_dir.is_empty()) {
					ShaderGLES3::set_shader_cache_dir(shader_cache_dir);
				}
			}
		}
	}

	// OpenGL needs to be initialized before initializing the Rasterizers
	GLES3::Config::initialize();
	GLES3::Utilities::initialize();
	GLES3::TextureStorage::initialize();
	GLES3::MaterialStorage::initialize();
	GLES3::MeshStorage::initialize();
	GLES3::LightStorage::initialize();
	GLES3::ParticlesStorage::initialize();
	GLES3::Effects::initialize();
	GLES3::GI::initialize();
	GLES3::Fog::initialize();

	RasterizerCanvasGLES3::initialize();
	scene = memnew(RasterizerSceneGLES3(texture_storage, material_storage, light_storage));
	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::set_scene_render(scene);
	}
	printf("[LIFECYCLE 1] Scene allocated: scene=%p, vptr=%p\n", (void*)scene, *(void**)scene);
	fflush(stdout);
	RendererTextureStorage::bind<GLES3::TextureStorage>();
	// Has to be a separate call due to TextureStorage & MaterialStorage needing to interact for
	// TexBlit Shaders
	GLES3::TextureStorage::_tex_blit_shader_initialize();

	// Disable OpenGL linear to sRGB conversion, because Godot will always do this conversion
	// itself.
	if (GLES3::Config::srgb_framebuffer_supported) {
		glDisable(GL_FRAMEBUFFER_SRGB);
	}
}

void RasterizerGLES3::finalize()
{
	static bool finalized = false;
	if (finalized) {
		return;
	}
	finalized = true;
	// Has to be a separate call due to TextureStorage & MaterialStorage needing to interact for
	// TexBlit Shaders
	GLES3::TextureStorage::_tex_blit_shader_free();
	printf("[LIFECYCLE 4] About to memdelete(scene): scene=%p, vptr=%p\n", (void*)scene,
		scene ? *(void**)scene : nullptr);
	fflush(stdout);
	if (RendererSceneCull::is_initialized() && RendererSceneCull::get_scene_render() == scene) {
		RendererSceneCull::set_scene_render(nullptr);
	}
	if (scene) {
		memdelete(scene);
		scene = nullptr;
	}
	RasterizerCanvasGLES3::finalize();
	GLES3::GI::finalize();
	GLES3::Fog::finalize();
	GLES3::Effects::finalize();
	GLES3::ParticlesStorage::finalize();
	GLES3::MeshStorage::finalize();
	GLES3::MaterialStorage::finalize();
	GLES3::TextureStorage::finalize();
	GLES3::Utilities::finalize();
	GLES3::Config::finalize();
}

void RasterizerGLES3::make_current(bool p_gles_over_gl)
{
	RasterizerUtilGLES3::set_gles_over_gl(p_gles_over_gl);
	OS::set_gles_over_gl(p_gles_over_gl);

	RendererCompositor::low_end = true;
	RendererCompositor::bind_compositor<RasterizerGLES3>();
}

void RasterizerGLES3::_blit_render_target_to_screen(DisplayServerEnums::WindowID p_screen,
	const RenderingServerTypes::BlitToScreen& p_blit, bool p_first)
{
	GLES3::RenderTarget* rt = GLES3::TextureStorage::get_render_target(tuple_get<0>(p_blit));
	ERR_FAIL_NULL(rt);

	glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);

	if (p_first) {
		if (tuple_get<2>(p_blit).position != Vector2() || tuple_get<2>(p_blit).size != rt->size) {
			Size2i max_vp = GLES3::Utilities::get_maximum_viewport_size();
			glViewport(0, 0, max_vp[0], max_vp[1]);
			glClearColor(0.0, 0.0, 0.0, 1.0);
			glClear(GL_COLOR_BUFFER_BIT);
		}
	}

	Vector2 screen_rect_end = tuple_get<2>(p_blit).get_end();
	Vector2 p1 = Vector2(tuple_get<2>(p_blit).position.x, screen_rect_end.y);
	Vector2 p2 = Vector2(screen_rect_end.x, tuple_get<2>(p_blit).position.y);
	Vector2 size = p2 - p1;

	bool flip_y = !rt->overridden_is_overridden;
	bool linear_to_srgb = false;

	Rect2 screenrect = Rect2(Vector2(0.0, flip_y ? 1.0 : 0.0), Vector2(1.0, flip_y ? -1.0 : 1.0));
	glViewport(int(p1.x), int(DisplayServer::window_get_size(p_screen).y - p1.y),
		int(size.x), int(-size.y));

	GLenum target = (rt->view_count > 1) ? GL_TEXTURE_2D_ARRAY : GL_TEXTURE_2D;
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(target, rt->color);

	glDisable(GL_CULL_FACE);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_SCISSOR_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ZERO);

	if (tuple_get<5>(p_blit) &&
		(tuple_get<7>(p_blit) != 0.0 || tuple_get<8>(p_blit))) {
		GLES3::Effects::copy_with_lens_distortion(screenrect,
			tuple_get<3>(p_blit) ? tuple_get<4>(p_blit) : 0,
			tuple_get<6>(p_blit), tuple_get<7>(p_blit), tuple_get<8>(p_blit),
			tuple_get<9>(p_blit), tuple_get<10>(p_blit), linear_to_srgb);
	}
	else if (rt->view_count > 1) {
		GLES3::Effects::copy_to_rect_3d(screenrect,
			tuple_get<3>(p_blit) ? tuple_get<4>(p_blit) : 0, GLES3::Texture::TYPE_LAYERED,
			0.0, linear_to_srgb);
	}
	else {
		GLES3::Effects::copy_to_rect(screenrect, linear_to_srgb);
	}

	glBindTexture(target, 0);
}

// is this p_screen useless in a multi window environment?
void RasterizerGLES3::blit_render_targets_to_screen(DisplayServerEnums::WindowID p_screen,
	const RenderingServerTypes::BlitToScreen* p_render_targets, int p_amount)
{
	glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
	glDisable(GL_SCISSOR_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	// Querying the actual window size from the DisplayServer would deadlock in separate
	// render thread mode, so set the biggest viewport the implementation supports to
	// ensure the entire window is covered (including across resizes).
	Size2i max_vp = GLES3::Utilities::get_maximum_viewport_size();
	glViewport(0, 0, max_vp[0], max_vp[1]);

	for (int i = 0; i < p_amount; i++) {
		_blit_render_target_to_screen(p_screen, p_render_targets[i], i == 0);
	}
}

void RasterizerGLES3::set_boot_image_with_stretch(const Ref<Image>& p_image, const Color& p_color,
	RSE::SplashStretchMode p_stretch_mode, bool p_use_filter)
{
	if (p_image.is_null() || p_image->is_empty()) {
		return;
	}

	Size2i win_size = DisplayServer::window_get_size();

	glBindFramebuffer(GL_FRAMEBUFFER, GLES3::TextureStorage::system_fbo);
	glViewport(0, 0, win_size.width, win_size.height);
	glEnable(GL_BLEND);
	glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE);
	glDepthMask(GL_FALSE);
	glClearColor(p_color.r, p_color.g, p_color.b, OS::is_layered_allowed() ? p_color.a : 1.0);
	glClear(GL_COLOR_BUFFER_BIT);

	RID texture = GLES3::TextureStorage::texture_allocate();
	GLES3::TextureStorage::texture_2d_initialize(texture, p_image);

	Rect2 screenrect = RenderingServerTypes::get_splash_stretched_screen_rect(
		p_image->get_size(), win_size, p_stretch_mode);

#ifdef WINDOWS_ENABLED
	if (!screen_flipped_y)
#endif
	{
		// Flip Y.
		screenrect.position.y = win_size.y - screenrect.position.y;
		screenrect.size.y = -screenrect.size.y;
	}

	// Normalize texture coordinates to window size.
	screenrect.position /= win_size;
	screenrect.size /= win_size;

	GLES3::Texture* t = GLES3::TextureStorage::get_texture(texture);
	t->gl_set_filter(p_use_filter ? RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR
								  : RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST);
	glActiveTexture(GL_TEXTURE0);
	glBindTexture(GL_TEXTURE_2D, t->tex_id);
	GLES3::Effects::copy_to_rect(screenrect);
	glBindTexture(GL_TEXTURE_2D, 0);

	gl_end_frame(true);

	GLES3::TextureStorage::texture_free(texture);
}

void RasterizerGLES3::bind_utilities()
{
	RendererUtilities::visibility_notifier_allocate =
		&GLES3::Utilities::visibility_notifier_allocate;
	RendererUtilities::visibility_notifier_initialize =
		&GLES3::Utilities::visibility_notifier_initialize;
	RendererUtilities::visibility_notifier_free = &GLES3::Utilities::visibility_notifier_free;
	RendererUtilities::visibility_notifier_set_aabb =
		&GLES3::Utilities::visibility_notifier_set_aabb;
	RendererUtilities::visibility_notifier_get_aabb =
		&GLES3::Utilities::visibility_notifier_get_aabb;
	RendererUtilities::visibility_notifier_call = &GLES3::Utilities::visibility_notifier_call;

	RendererUtilities::free = &GLES3::Utilities::free;
	RendererUtilities::get_base_type = &GLES3::Utilities::get_base_type;
	RendererUtilities::base_update_dependency = &GLES3::Utilities::base_update_dependency;

	RendererUtilities::capture_timestamps_begin = &GLES3::Utilities::capture_timestamps_begin;
	RendererUtilities::capture_timestamp = &GLES3::Utilities::capture_timestamp;
	RendererUtilities::get_captured_timestamps_count =
		&GLES3::Utilities::get_captured_timestamps_count;
	RendererUtilities::get_captured_timestamps_frame =
		&GLES3::Utilities::get_captured_timestamps_frame;
	RendererUtilities::get_captured_timestamp_gpu_time =
		&GLES3::Utilities::get_captured_timestamp_gpu_time;
	RendererUtilities::get_captured_timestamp_cpu_time =
		&GLES3::Utilities::get_captured_timestamp_cpu_time;
	RendererUtilities::get_captured_timestamp_name =
&GLES3::Utilities::get_captured_timestamp_name;

	RendererUtilities::update_dirty_resources = &GLES3::Utilities::update_dirty_resources;
	RendererUtilities::set_debug_generate_wireframes =
		&GLES3::Utilities::set_debug_generate_wireframes;
	RendererUtilities::has_os_feature = &GLES3::Utilities::has_os_feature;
	RendererUtilities::update_memory_info = &GLES3::Utilities::update_memory_info;

	RendererUtilities::get_rendering_info = &GLES3::Utilities::get_rendering_info;
	RendererUtilities::get_video_adapter_name = &GLES3::Utilities::get_video_adapter_name;
	RendererUtilities::get_video_adapter_vendor = &GLES3::Utilities::get_video_adapter_vendor;
	RendererUtilities::get_video_adapter_type = &GLES3::Utilities::get_video_adapter_type;
	RendererUtilities::get_video_adapter_api_version =
		&GLES3::Utilities::get_video_adapter_api_version;

	RendererUtilities::get_maximum_viewport_size = &GLES3::Utilities::get_maximum_viewport_size;
	RendererUtilities::get_maximum_shader_varyings = &GLES3::Utilities::get_maximum_shader_varyings;
	RendererUtilities::get_maximum_uniform_buffer_size =
		&GLES3::Utilities::get_maximum_uniform_buffer_size;
}

#endif // GLES3_ENABLED
#endif // GLES3_ENABLED
