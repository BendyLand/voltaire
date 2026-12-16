/**************************************************************************/
/*  rendering_forward_clustered_pass.cc                                   */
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
// RenderForwardClustered (Shadow, GI & Pipeline Passes)
// ---------------------------------------------------------------------------

using namespace RendererRD;
using namespace RendererSceneRenderImplementation;

#define PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION 1
#define FADE_ALPHA_PASS_THRESHOLD 0.999

void RenderForwardClustered::_render_shadow_pass(RID p_light, RID p_shadow_atlas, int p_pass,
	const PagedArray<RenderGeometryInstance*>& p_instances, float p_lod_distance_multiplier,
	float p_screen_mesh_lod_threshold, bool p_open_pass, bool p_close_pass, bool p_clear_region,
	RenderingServerTypes::RenderInfo* p_render_info, const Size2i& p_viewport_size,
	const Transform3D& p_main_cam_transform)
{
	ERR_FAIL_COND(!RendererRD::LightStorage::owns_light_instance(p_light));

	RID base = RendererRD::LightStorage::light_instance_get_base_light(p_light);

	Rect2i atlas_rect;
	uint32_t atlas_size = 1;
	RID atlas_fb;

	bool reverse_cull_face = RendererRD::LightStorage::light_get_reverse_cull_face_mode(base);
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
			RendererRD::LightStorage::light_instance_set_shadow_pass(p_light, RendererSceneRenderRD::get_scene_pass());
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
			reverse_cull_face, false, false, use_pancake, p_lod_distance_multiplier,
			p_screen_mesh_lod_threshold, Rect2(), false, true, true, true, p_render_info,
			p_viewport_size, p_main_cam_transform);
		if (finalize_cubemap) {
			_render_shadow_process();
			_render_shadow_end();
			// reblit
			Rect2 atlas_rect_norm = atlas_rect;
			atlas_rect_norm.position /= float(atlas_size);
			atlas_rect_norm.size /= float(atlas_size);
			RendererRD::CopyEffects::copy_cubemap_to_dp(render_texture, atlas_fb, atlas_rect_norm,
				atlas_rect.size, light_projection.get_z_near(), zfar, false);
			atlas_rect_norm.position += Vector2(dual_paraboloid_offset) * atlas_rect_norm.size;
			RendererRD::CopyEffects::copy_cubemap_to_dp(render_texture, atlas_fb, atlas_rect_norm,
				atlas_rect.size, light_projection.get_z_near(), zfar, true);

			// restore transform so it can be properly used
			RendererRD::LightStorage::light_instance_set_shadow_transform(p_light, Projection(),
				RendererRD::LightStorage::light_instance_get_base_transform(p_light), zfar, 0, 0, 0);
		}

	}
	else {
		// render shadow
		_render_shadow_append(render_fb, p_instances, light_projection, light_transform, zfar, 0, 0,
			reverse_cull_face, using_dual_paraboloid, using_dual_paraboloid_flip, use_pancake,
			p_lod_distance_multiplier, p_screen_mesh_lod_threshold, atlas_rect, flip_y,
			p_clear_region, p_open_pass, p_close_pass, p_render_info, p_viewport_size,
			p_main_cam_transform);
	}
}

void RenderForwardClustered::_render_shadow_begin()
{
	data->scene_state.shadow_passes.clear();
	RD::draw_command_begin_label("Shadow Setup");
	_update_render_base_uniform_set();

	data->render_list[RENDER_LIST_SECONDARY].clear();
	// No need to reset scene_state.curr_gpu_ptr or
	// scene_state.instance_buffer[RENDER_LIST_SECONDARY] because _fill_instance_data will do that
	// if it detects p_offset == 0u.
}

void RenderForwardClustered::_render_shadow_append(RID p_framebuffer,
	const PagedArray<RenderGeometryInstance*>& p_instances, const Projection& p_projection,
	const Transform3D& p_transform, float p_zfar, float p_bias, float p_normal_bias,
	bool p_reverse_cull_face, bool p_use_dp, bool p_use_dp_flip, bool p_use_pancake,
	float p_lod_distance_multiplier, float p_screen_mesh_lod_threshold, const Rect2i& p_rect,
	bool p_flip_y, bool p_clear_region, bool p_begin, bool p_end,
	RenderingServerTypes::RenderInfo* p_render_info, const Size2i& p_viewport_size,
	const Transform3D& p_main_cam_transform)
{
	SceneState::ShadowPass shadow_pass;

	RenderSceneDataRD scene_data;
	scene_data.flip_y = !p_flip_y; // Q: Why is this inverted? Do we assume flip in shadow logic?
	scene_data.cam_projection = p_projection;
	scene_data.cam_transform = p_transform;
	scene_data.view_projection[0] = p_projection;
	scene_data.z_far = p_zfar;
	scene_data.z_near = 0.0;
	scene_data.lod_distance_multiplier = p_lod_distance_multiplier;
	scene_data.dual_paraboloid_side = p_use_dp_flip ? -1 : 1;
	scene_data.opaque_prepass_threshold = 0.1f;
	scene_data.time = RendererSceneRenderRD::data->time;
	scene_data.time_step = RendererSceneRenderRD::data->time_step;
	scene_data.main_cam_transform = p_main_cam_transform;
	scene_data.shadow_pass = true;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.cluster_size = 1;
	render_data.cluster_max_elements = 32;
	render_data.instances = &p_instances;
	render_data.render_info = p_render_info;

	Size2i screen_size = RD::framebuffer_get_size(p_framebuffer);
	Size2i viewport_size = p_rect.size;
	if (viewport_size == Size2()) {
		viewport_size = screen_size;
	}
	uint32_t uniform_buffer_index = _setup_environment(
		&render_data, true, screen_size, viewport_size, Color(), false, false, p_use_pancake);

	if (RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_DISABLE_LOD) {
		scene_data.screen_mesh_lod_threshold = 0.0;
	}
	else {
		scene_data.screen_mesh_lod_threshold = p_screen_mesh_lod_threshold;
	}

	PassMode pass_mode = p_use_dp ? PASS_MODE_SHADOW_DP : PASS_MODE_SHADOW;

	uint32_t render_list_from = data->render_list[RENDER_LIST_SECONDARY].elements.size();
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode, false, false, false, true);
	uint32_t render_list_size =
		data->render_list[RENDER_LIST_SECONDARY].elements.size() - render_list_from;
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key_range(render_list_from, render_list_size);
	_fill_instance_data(RENDER_LIST_SECONDARY,
		p_render_info ? (*p_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW] : (int*)nullptr,
		render_list_from, render_list_size, false);

	{
		// regular forward for now
		bool flip_cull = p_use_dp_flip;
		if (p_flip_y) {
			flip_cull = !flip_cull;
		}

		if (p_reverse_cull_face) {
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

		tuple_get<10>(shadow_pass) = uniform_buffer_index;

		data->scene_state.shadow_passes.push_back(shadow_pass);
	}
}

void RenderForwardClustered::_render_shadow_process()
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
			tuple_get<10>(shadow_pass), false);
	}

	RD::draw_command_end_label();
}

void RenderForwardClustered::_render_shadow_end()
{
	RD::draw_command_begin_label("Shadow Render");

	for (SceneState::ShadowPass& shadow_pass : data->scene_state.shadow_passes) {
		RenderListParameters render_list_parameters = make_render_list_params(
			data->render_list[RENDER_LIST_SECONDARY].elements.ptr() + tuple_get<0>(shadow_pass),
			data->render_list[RENDER_LIST_SECONDARY].element_info.ptr() + tuple_get<0>(shadow_pass),
			tuple_get<1>(shadow_pass), tuple_get<9>(shadow_pass), tuple_get<2>(shadow_pass), 0, true, false,
			tuple_get<3>(shadow_pass), false, Vector2(), tuple_get<4>(shadow_pass),
			tuple_get<5>(shadow_pass), 1, tuple_get<0>(shadow_pass));
		_render_list_with_draw_list(&render_list_parameters, tuple_get<6>(shadow_pass),
			tuple_get<8>(shadow_pass) ? RD::DRAW_CLEAR_DEPTH : RD::DRAW_DEFAULT_ALL, Vector<Color>(),
			0.0f, 0, tuple_get<7>(shadow_pass));
	}

	RD::draw_command_end_label();
}

void RenderForwardClustered::_render_particle_collider_heightfield(RID p_fb,
	const Transform3D& p_cam_transform, const Projection& p_cam_projection,
	const PagedArray<RenderGeometryInstance*>& p_instances)
{
	RENDER_TIMESTAMP("Setup GPUParticlesCollisionHeightField3D");

	RD::draw_command_begin_label("Render Collider Heightfield");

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
	scene_data.shadow_pass = true; // Not a shadow pass, but should be treated like one.

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.cluster_size = 1;
	render_data.cluster_max_elements = 32;
	render_data.instances = &p_instances;

	_update_render_base_uniform_set();

	Size2i screen_size = RD::framebuffer_get_size(p_fb);
	uint32_t uniform_buffer_index = _setup_environment(
		&render_data, true, screen_size, screen_size, Color(), false, false, false);

	PassMode pass_mode = PASS_MODE_SHADOW;

	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr, false,
		RID(), RendererRD::MaterialStorage::samplers_rd_get_default(),
		uniform_buffer_index);

	RENDER_TIMESTAMP("Render Collider Heightfield");

	{
		// regular forward for now
		RenderListParameters render_list_params = make_render_list_params(data->render_list[RENDER_LIST_SECONDARY].elements.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].element_info.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].elements.size(), false, pass_mode, 0, true, false,
			rp_uniform_set);
		_render_list_with_draw_list(&render_list_params, p_fb, RD::DRAW_CLEAR_ALL);
	}
	RD::draw_command_end_label();
}

void RenderForwardClustered::_render_material(const Transform3D& p_cam_transform,
	const Projection& p_cam_projection, bool p_cam_orthogonal,
	const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
	const Rect2i& p_region, float p_exposure_normalization)
{
	RENDER_TIMESTAMP("Setup Rendering 3D Material");

	RD::draw_command_begin_label("Render 3D Material");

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
	render_data.cluster_size = 1;
	render_data.cluster_max_elements = 32;
	render_data.instances = &p_instances;

	SceneShaderForwardClustered::enable_advanced_shader_group();

	_update_render_base_uniform_set();

	Size2i screen_size = RD::framebuffer_get_size(p_framebuffer);
	Size2i viewport_size = p_region.size;
	if (viewport_size == Size2()) {
		viewport_size = screen_size;
	}
	uint32_t uniform_buffer_index =
		_setup_environment(&render_data, true, screen_size, viewport_size, Color());

	PassMode pass_mode = PASS_MODE_DEPTH_MATERIAL;
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr, false,
		RID(), RendererRD::MaterialStorage::samplers_rd_get_default(),
		uniform_buffer_index);

	RENDER_TIMESTAMP("Render 3D Material");

	RD::draw_command_end_label();
}

void RenderForwardClustered::_render_uv2(const PagedArray<RenderGeometryInstance*>& p_instances,
	RID p_framebuffer, const Rect2i& p_region)
{
	RENDER_TIMESTAMP("Setup Rendering UV2");

	RD::draw_command_begin_label("Render UV2");

	RenderSceneDataRD scene_data;
	scene_data.dual_paraboloid_side = 0;
	scene_data.material_uv2_mode = true;
	scene_data.opaque_prepass_threshold = 0.0;
	scene_data.emissive_exposure_normalization = -1.0;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.cluster_size = 1;
	render_data.cluster_max_elements = 32;
	render_data.instances = &p_instances;

	SceneShaderForwardClustered::enable_advanced_shader_group();

	_update_render_base_uniform_set();

	Size2i screen_size = RD::framebuffer_get_size(p_framebuffer);
	Size2i viewport_size = p_region.size;
	if (viewport_size == Size2()) {
		viewport_size = screen_size;
	}
	uint32_t uniform_buffer_index =
		_setup_environment(&render_data, true, screen_size, viewport_size, Color());

	PassMode pass_mode = PASS_MODE_DEPTH_MATERIAL;
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr, false,
		RID(), RendererRD::MaterialStorage::samplers_rd_get_default(),
		uniform_buffer_index);

	RENDER_TIMESTAMP("Render 3D Material");

	RD::draw_command_end_label();
}

void RenderForwardClustered::_render_sdfgi(Ref<RenderSceneBuffersRD> p_render_buffers,
	const Vector3i& p_from, const Vector3i& p_size, const AABB& p_bounds,
	const PagedArray<RenderGeometryInstance*>& p_instances, const RID& p_albedo_texture,
	const RID& p_emission_texture, const RID& p_emission_aniso_texture,
	const RID& p_geom_facing_texture, float p_exposure_normalization)
{
	RENDER_TIMESTAMP("Render SDFGI");

	RD::draw_command_begin_label("Render SDFGI Voxel");

	RenderSceneDataRD scene_data;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.cluster_size = 1;
	render_data.cluster_max_elements = 32;
	render_data.instances = &p_instances;

	_update_render_base_uniform_set();

	// Indicate pipelines for SDFGI are required.
	data->global_pipeline_data_required |= GPD_USE_SDFGI;

	PassMode pass_mode = PASS_MODE_SDF;
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	Vector3 half_size = p_bounds.size * 0.5;
	Vector3 center = p_bounds.position + half_size;

	for (int i = 0; i < 3; i++) {
		data->scene_state.ubo.sdf_offset[i] = p_from[i];
		data->scene_state.ubo.sdf_size[i] = p_size[i];
	}

	for (int i = 0; i < 3; i++) {
		Vector3 axis;
		axis[i] = 1.0;
		Vector3 up, right;
		int right_axis = (i + 1) % 3;
		int up_axis = (i + 2) % 3;
		up[up_axis] = 1.0;
		right[right_axis] = 1.0;

		Size2i fb_size;
		fb_size.x = p_size[right_axis];
		fb_size.y = p_size[up_axis];

		scene_data.cam_transform.origin = center + axis * half_size;
		scene_data.cam_transform.basis.set_column(0, right);
		scene_data.cam_transform.basis.set_column(1, up);
		scene_data.cam_transform.basis.set_column(2, axis);

		float h_size = half_size[right_axis];
		float v_size = half_size[up_axis];
		float d_size = half_size[i] * 2.0;
		scene_data.cam_projection.set_orthogonal(-h_size, h_size, -v_size, v_size, 0, d_size);

		Transform3D to_bounds;
		to_bounds.origin = p_bounds.position;
		to_bounds.basis.scale(p_bounds.size);

		RendererRD::MaterialStorage::store_transform(
			to_bounds.affine_inverse() * scene_data.cam_transform, data->scene_state.ubo.sdf_to_bounds);

		scene_data.emissive_exposure_normalization = p_exposure_normalization;
		uint32_t uniform_buffer_index =
			_setup_environment(&render_data, true, fb_size, fb_size, Color());

		RID rp_uniform_set = _setup_sdfgi_render_pass_uniform_set(p_albedo_texture,
			p_emission_texture, p_emission_aniso_texture, p_geom_facing_texture,
			RendererRD::MaterialStorage::samplers_rd_get_default(),
			uniform_buffer_index);

		HashMap<Size2i, RID>::Iterator E = data->sdfgi_framebuffer_size_cache.find(fb_size);
		if (!E) {
			RID fb = RD::framebuffer_create_empty(fb_size);
			E = data->sdfgi_framebuffer_size_cache.insert(fb_size, fb);
		}

		RenderListParameters render_list_params = make_render_list_params(data->render_list[RENDER_LIST_SECONDARY].elements.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].element_info.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].elements.size(), true, pass_mode, 0, true, false,
			rp_uniform_set, false);
		_render_list_with_draw_list(&render_list_params, E->value);
	}

	RD::draw_command_end_label();
}

void RenderForwardClustered::base_uniforms_changed()
{
	if (!data->render_base_uniform_set.is_null() && RD::uniform_set_is_valid(data->render_base_uniform_set)) {
		RD::free_rid(data->render_base_uniform_set);
	}
	data->render_base_uniform_set = RID();
}

void RenderForwardClustered::_update_render_base_uniform_set()
{
	if (data->render_base_uniform_set.is_null() || !RD::uniform_set_is_valid(data->render_base_uniform_set) ||
		(data->lightmap_texture_array_version != RendererRD::LightStorage::lightmap_array_get_version())) {
		if (data->render_base_uniform_set.is_valid() &&
			RD::uniform_set_is_valid(data->render_base_uniform_set)) {
			RD::free_rid(data->render_base_uniform_set);
		}

		data->lightmap_texture_array_version = RendererRD::LightStorage::lightmap_array_get_version();

		Vector<RD::Uniform> uniforms;

		{
			RD::Uniform u;
			u.binding = 2;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
			u.append_id(SceneShaderForwardClustered::data->shadow_sampler);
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
			u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
			u.binding = 14;
			u.append_id(sdfgi_get_ubo());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 15;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CanvasItemTextureFilter::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CanvasItemTextureRepeat::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 16;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			u.append_id(data->best_fit_normal_texture);
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 17;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			u.append_id(data->dfg_lut_texture);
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
			u.binding = 18;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			u.append_id(RendererRD::TextureStorage::texture_get_rd_texture(
				data->ltc.first));
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 19;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			u.append_id(RendererRD::TextureStorage::texture_get_rd_texture(
				data->ltc.second));
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 20;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			RID area_light_atlas =
				RendererRD::TextureStorage::area_light_atlas_get_texture();
			u.append_id(area_light_atlas);
			uniforms.push_back(u);
		}

		data->render_base_uniform_set =
			RD::uniform_set_create(uniforms, SceneShaderForwardClustered::data->default_shader_rd, SCENE_UNIFORM_SET);
	}
}

RID RenderForwardClustered::_setup_render_pass_uniform_set(RenderListType p_render_list,
	const RenderDataRD* p_render_data, bool p_is_multiview, RID p_radiance_texture,
	const RendererRD::Samplers& p_samplers, uint32_t p_uniform_buffer_index,
	bool p_use_directional_shadow_atlas)
{
	bool is_multiview = p_is_multiview;

	Ref<RenderSceneBuffersRD>
		rb; // handy for not having to fully type out p_render_data->render_buffers all the time...
	Ref<RenderBufferDataForwardClustered> rb_data;
	if (p_render_data && p_render_data->render_buffers.is_valid()) {
		rb = p_render_data->render_buffers;
		if (rb->has_custom_data(RB_SCOPE_FORWARD_CLUSTERED)) {
			// Our forward clustered custom data buffer will only be available when we're rendering
			// our normal view. This will not be available when rendering reflection probes.
			rb_data = rb->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);
		}
	}

	// default render buffer and scene state uniform set

	thread_local LocalVector<RD::Uniform> uniforms;
	uniforms.clear();

	{
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		u.append_id(data->scene_state.uniform_buffers[p_uniform_buffer_index]);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 1;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		u.append_id(data->scene_state.implementation_uniform_buffers[p_uniform_buffer_index]);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 2;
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
		u.binding = 3;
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
		u.binding = 4;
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
		u.binding = 5;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture;
		if (p_render_data && p_render_data->shadow_atlas.is_valid()) {
			texture = RendererRD::LightStorage::shadow_atlas_get_texture(
				p_render_data->shadow_atlas);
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
		u.binding = 6;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		if (p_use_directional_shadow_atlas && RendererRD::LightStorage::directional_shadow_get_texture()
												  .is_valid()) {
			u.append_id(
				RendererRD::LightStorage::directional_shadow_get_texture());
		}
		else {
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH));
		}
		uniforms.push_back(u);
	}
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
		RD::Uniform u(RDC::UNIFORM_TYPE_TEXTURE, 7, textures);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 8;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID default_tex = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		for (int i = 0; i < MAX_VOXEL_GI_INSTANCESS; i++) {
			if (p_render_data && i < (int)p_render_data->voxel_gi_instances->size()) {
				RID tex = RendererRD::GI::voxel_gi_instance_get_texture((*p_render_data->voxel_gi_instances)[i]);
				if (!tex.is_valid()) {
					tex = default_tex;
				}
				u.append_id(tex);
			}
			else {
				u.append_id(default_tex);
			}
		}

		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 9;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		RID cb = (p_render_data && p_render_data->cluster_buffer.is_valid())
					 ? p_render_data->cluster_buffer
					 : SceneShaderForwardClustered::data->default_vec4_xform_buffer;
		u.append_id(cb);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 10;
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
		u.binding = 11;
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

	p_samplers.append_uniforms(uniforms, 12);

	{
		RD::Uniform u;
		u.binding = 24;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture;
		if (rb.is_valid() && rb->has_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH)) {
			texture = rb->get_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH);
		}
		else {
			texture = RendererRD::TextureStorage::texture_rd_get_default(
				is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_DEPTH
							 : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		}
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 25;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID bbt = rb_data.is_valid() ? rb->get_back_buffer_texture() : RID();
		RID texture =
			bbt.is_valid()
				? bbt
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 26;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture =
			rb_data.is_valid() && rb_data->has_normal_roughness()
				? rb_data->get_normal_roughness()
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_NORMAL
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_NORMAL);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 27;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID aot = rb.is_valid() && rb->has_texture(RB_SCOPE_SSAO, RB_FINAL)
					  ? rb->get_texture(RB_SCOPE_SSAO, RB_FINAL)
					  : RID();
		RID texture =
			aot.is_valid()
				? aot
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 28;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture =
			rb_data.is_valid() && rb->has_texture(RB_SCOPE_GI, RB_TEX_AMBIENT)
				? rb->get_texture(RB_SCOPE_GI, RB_TEX_AMBIENT)
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 29;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture =
			rb_data.is_valid() && rb->has_texture(RB_SCOPE_GI, RB_TEX_REFLECTION)
				? rb->get_texture(RB_SCOPE_GI, RB_TEX_REFLECTION)
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 30;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID t;
		if (rb.is_valid() && rb->has_custom_data(RB_SCOPE_SDFGI)) {
			Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
			t = sdfgi->lightprobe_texture;
		}
		if (t.is_null()) {
			t = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
		}
		u.append_id(t);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 31;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID t;
		if (rb.is_valid() && rb->has_custom_data(RB_SCOPE_SDFGI)) {
			Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
			t = sdfgi->occlusion_texture;
		}
		if (t.is_null()) {
			t = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		}
		u.append_id(t);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 32;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		RID voxel_gi;
		if (rb.is_valid() && rb->has_custom_data(RB_SCOPE_GI)) {
			Ref<RendererRD::GI::RenderBuffersGI> rbgi = rb->get_custom_data(RB_SCOPE_GI);
			voxel_gi = rbgi->get_voxel_gi_buffer();
		}
		u.append_id(voxel_gi.is_valid() ? voxel_gi : RendererSceneRenderRD::render_buffers_get_default_voxel_gi_buffer());
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 33;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID vfog;
		if (rb_data.is_valid() && rb->has_custom_data(RB_SCOPE_FOG)) {
			Ref<RendererRD::Fog::VolumetricFog> fog = rb->get_custom_data(RB_SCOPE_FOG);
			vfog = fog->fog_map;
			if (vfog.is_null()) {
				vfog = RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
			}
		}
		else {
			vfog = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		}
		u.append_id(vfog);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 34;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID ssil = rb.is_valid() && rb->has_texture(RB_SCOPE_SSIL, RB_FINAL)
					   ? rb->get_texture(RB_SCOPE_SSIL, RB_FINAL)
					   : RID();
		RID texture =
			ssil.is_valid()
				? ssil
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 35;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;

		RID ssr;
		if (rb_data.is_valid()) {
			if (rb_data->ss_effects_data_ssr.second.second) {
				if (rb->has_texture(RB_SCOPE_SSR, RB_FINAL)) {
					ssr = rb->get_texture(RB_SCOPE_SSR, RB_FINAL);
				}
			}
			else {
				if (rb->has_texture(RB_SCOPE_SSR, RB_SSR)) {
					ssr = rb->get_texture(RB_SCOPE_SSR, RB_SSR);
				}
			}
		}

		RID texture =
			ssr.is_valid()
				? ssr
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 36;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;

		RID ssr_mip_level = (rb_data.is_valid() && !rb_data->ss_effects_data_ssr.second.second &&
								rb->has_texture(RB_SCOPE_SSR, RB_MIP_LEVEL))
								? rb->get_texture(RB_SCOPE_SSR, RB_MIP_LEVEL)
								: RID();
		RID texture =
			ssr_mip_level.is_valid()
				? ssr_mip_level
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	return UniformSetCacheRD::get_cache_vec(
		SceneShaderForwardClustered::get_default_shader_rd(is_multiview), RENDER_PASS_UNIFORM_SET, uniforms);
}

RID RenderForwardClustered::_setup_sdfgi_render_pass_uniform_set(RID p_albedo_texture,
	RID p_emission_texture, RID p_emission_aniso_texture, RID p_geom_facing_texture,
	const RendererRD::Samplers& p_samplers, uint32_t p_uniform_buffer_index)
{
	thread_local LocalVector<RD::Uniform> uniforms;
	uniforms.clear();

	{
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		u.append_id(data->scene_state.uniform_buffers[p_uniform_buffer_index]);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 1;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		u.append_id(data->scene_state.implementation_uniform_buffers[p_uniform_buffer_index]);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 2;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC;
		if (data->scene_state.instance_buffer[RENDER_LIST_SECONDARY].get_size(0u) == 0u) {
			// Any buffer will do since it's not used, so just create one.
			// We can't use scene_shader.default_vec4_xform_buffer because it's not dynamic.
			data->scene_state.instance_buffer[RENDER_LIST_SECONDARY].set_storage_size(
				0u, INSTANCE_DATA_BUFFER_MIN_SIZE * sizeof(SceneState::InstanceData));
			data->scene_state.instance_buffer[RENDER_LIST_SECONDARY].prepare_for_upload();
		}
		RID instance_buffer = data->scene_state.instance_buffer[RENDER_LIST_SECONDARY]._get(0u);
		u.append_id(instance_buffer);
		uniforms.push_back(u);
	}
	{
		// No radiance texture.
		RID radiance_texture = RendererRD::TextureStorage::texture_rd_get_default(
			RendererSceneRenderRD::is_using_radiance_octmap_array()
				? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
				: RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		RD::Uniform u;
		u.binding = 3;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.append_id(radiance_texture);
		uniforms.push_back(u);
	}

	{
		// No reflection atlas.
		RID ref_texture = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK);
		RD::Uniform u;
		u.binding = 4;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.append_id(ref_texture);
		uniforms.push_back(u);
	}

	{
		// No shadow atlas.
		RD::Uniform u;
		u.binding = 5;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		// No directional shadow atlas.
		RD::Uniform u;
		u.binding = 6;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		// No Lightmaps
		RD::Uniform u;
		u.binding = 7;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;

		RID default_tex = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
		for (uint32_t i = 0; i < data->scene_state.max_lightmaps * 2; i++) {
			u.append_id(default_tex);
		}

		uniforms.push_back(u);
	}

	{
		// No VoxelGIs
		RD::Uniform u;
		u.binding = 8;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;

		RID default_tex = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		for (int i = 0; i < MAX_VOXEL_GI_INSTANCESS; i++) {
			u.append_id(default_tex);
		}

		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 9;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		RID cb = SceneShaderForwardClustered::data->default_vec4_xform_buffer;
		u.append_id(cb);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 10;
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
		u.binding = 11;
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

	p_samplers.append_uniforms(uniforms, 12);

	// actual sdfgi stuff

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 24;
		u.append_id(p_albedo_texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 25;
		u.append_id(p_emission_texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 26;
		u.append_id(p_emission_aniso_texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 27;
		u.append_id(p_geom_facing_texture);
		uniforms.push_back(u);
	}

	if (SceneShaderForwardClustered::data->default_shader_sdfgi_rd.is_null()) {
		// The variant for SDF from the default material should only be retrieved when SDFGI is
		// required.
		ERR_FAIL_NULL_V(SceneShaderForwardClustered::data->default_material_shader_ptr, RID());
		SceneShaderForwardClustered::enable_advanced_shader_group();
		SceneShaderForwardClustered::data->default_shader_sdfgi_rd =
			SceneShaderForwardClustered::data->default_material_shader_ptr->get_shader_variant(
				SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_WITH_SDF, 0, true);
		ERR_FAIL_COND_V(SceneShaderForwardClustered::data->default_shader_sdfgi_rd.is_null(), RID());
	}

	return UniformSetCacheRD::get_cache_vec(
		SceneShaderForwardClustered::data->default_shader_sdfgi_rd, RENDER_PASS_UNIFORM_SET, uniforms);
}

RID RenderForwardClustered::_render_buffers_get_normal_texture(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	Ref<RenderBufferDataForwardClustered> rb_data =
		p_render_buffers->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);

	return rb_data->get_normal_roughness();
}

RID RenderForwardClustered::_render_buffers_get_velocity_texture(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	return p_render_buffers->get_velocity_buffer(false);
}

void RenderForwardClustered::environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality,
	bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
	float p_fadeout_to)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	ERR_FAIL_COND(p_quality < RSE::EnvironmentSSAOQuality::ENV_SSAO_QUALITY_VERY_LOW ||
				  p_quality > RSE::EnvironmentSSAOQuality::ENV_SSAO_QUALITY_ULTRA);
	RendererRD::SSEffects::ssao_set_quality(
		p_quality, p_half_size, p_adaptive_target, p_blur_passes, p_fadeout_from, p_fadeout_to);
}

void RenderForwardClustered::environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality,
	bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
	float p_fadeout_to)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	ERR_FAIL_COND(p_quality < RSE::EnvironmentSSILQuality::ENV_SSIL_QUALITY_VERY_LOW ||
				  p_quality > RSE::EnvironmentSSILQuality::ENV_SSIL_QUALITY_ULTRA);
	RendererRD::SSEffects::ssil_set_quality(
		p_quality, p_half_size, p_adaptive_target, p_blur_passes, p_fadeout_from, p_fadeout_to);
}

void RenderForwardClustered::environment_set_ssr_half_size(bool p_half_size)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	RendererRD::SSEffects::ssr_set_half_size(p_half_size);
}

void RenderForwardClustered::environment_set_ssr_roughness_quality(
	RSE::EnvironmentSSRRoughnessQuality p_quality)
{
	WARN_PRINT_ONCE(
		"environment_set_ssr_roughness_quality has been deprecated and no longer does anything.");
}

void RenderForwardClustered::sub_surface_scattering_set_quality(
	RSE::SubSurfaceScatteringQuality p_quality)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	ERR_FAIL_COND(
		p_quality < RSE::SubSurfaceScatteringQuality::SUB_SURFACE_SCATTERING_QUALITY_DISABLED ||
		p_quality > RSE::SubSurfaceScatteringQuality::SUB_SURFACE_SCATTERING_QUALITY_HIGH);
	RendererRD::SSEffects::sss_set_quality(p_quality);
}

void RenderForwardClustered::sub_surface_scattering_set_scale(float p_scale, float p_depth_scale)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	RendererRD::SSEffects::sss_set_scale(p_scale, p_depth_scale);
}

void RenderForwardClustered::sdfgi_update(const Ref<RenderSceneBuffers>& p_render_buffers,
	RID p_environment, const Vector3& p_world_position)
{
	Ref<RenderSceneBuffersRD> rb = p_render_buffers;
	ERR_FAIL_COND(rb.is_null());
	Ref<RendererRD::GI::SDFGI> sdfgi;
	if (rb->has_custom_data(RB_SCOPE_SDFGI)) {
		sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
	}

	bool needs_sdfgi = p_environment.is_valid() && RendererSceneRender::environment_get_sdfgi_enabled(p_environment);
	bool needs_reset = sdfgi.is_valid() ? sdfgi->version != RendererRD::GI::sdfgi_current_version : false;

	if (!needs_sdfgi || needs_reset) {
		if (sdfgi.is_valid()) {
			// delete it
			sdfgi.unref();
			rb->set_custom_data(RB_SCOPE_SDFGI, sdfgi);
		}

		if (!needs_sdfgi) {
			return;
		}
	}

	// Ensure advanced shaders are available if SDFGI is used.
	// Call here as this is the first entry point for SDFGI.
	SceneShaderForwardClustered::enable_advanced_shader_group();

	static const uint32_t history_frames_to_converge[RSE::ENV_SDFGI_CONVERGE_MAX] = {
		5, 10, 15, 20, 25, 30};
	uint32_t requested_history_size = history_frames_to_converge[RendererRD::GI::sdfgi_frames_to_converge];

	if (sdfgi.is_valid() &&
		(sdfgi->num_cascades != RendererSceneRender::environment_get_sdfgi_cascades(p_environment) ||
			sdfgi->min_cell_size != RendererSceneRender::environment_get_sdfgi_min_cell_size(p_environment) ||
			requested_history_size != sdfgi->history_size ||
			sdfgi->uses_occlusion != RendererSceneRender::environment_get_sdfgi_use_occlusion(p_environment) ||
			sdfgi->y_scale_mode != RendererSceneRender::environment_get_sdfgi_y_scale(p_environment))) {
		// configuration changed, erase
		sdfgi.unref();
		rb->set_custom_data(RB_SCOPE_SDFGI, sdfgi);
	}

	if (sdfgi.is_null()) {
		// re-create
		sdfgi = RendererRD::GI::create_sdfgi(p_environment, p_world_position, requested_history_size);
		rb->set_custom_data(RB_SCOPE_SDFGI, sdfgi);
	}
	else {
		// check for updates
		sdfgi->update(p_environment, p_world_position);
	}
}

int RenderForwardClustered::sdfgi_get_pending_region_count(
	const Ref<RenderSceneBuffers>& p_render_buffers)
{
	Ref<RenderSceneBuffersRD> rb = p_render_buffers;
	ERR_FAIL_COND_V(rb.is_null(), 0);

	if (!rb->has_custom_data(RB_SCOPE_SDFGI)) {
		return 0;
	}
	Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);

	int dirty_count = 0;
	for (const RendererRD::GI::SDFGI::Cascade& c : sdfgi->cascades) {
		if (c.dirty_regions == RendererRD::GI::SDFGI::Cascade::DIRTY_ALL) {
			dirty_count++;
		}
		else {
			for (int j = 0; j < 3; j++) {
				if (c.dirty_regions[j] != 0) {
					dirty_count++;
				}
			}
		}
	}

	return dirty_count;
}

AABB RenderForwardClustered::sdfgi_get_pending_region_bounds(
	const Ref<RenderSceneBuffers>& p_render_buffers, int p_region)
{
	AABB bounds;
	Vector3i from;
	Vector3i size;

	Ref<RenderSceneBuffersRD> rb = p_render_buffers;
	ERR_FAIL_COND_V(rb.is_null(), AABB());
	Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
	ERR_FAIL_COND_V(sdfgi.is_null(), AABB());

	int c = sdfgi->get_pending_region_data(p_region, from, size, bounds);
	ERR_FAIL_COND_V(c == -1, AABB());
	return bounds;
}

uint32_t RenderForwardClustered::sdfgi_get_pending_region_cascade(
	const Ref<RenderSceneBuffers>& p_render_buffers, int p_region)
{
	AABB bounds;
	Vector3i from;
	Vector3i size;

	Ref<RenderSceneBuffersRD> rb = p_render_buffers;
	ERR_FAIL_COND_V(rb.is_null(), -1);
	Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
	ERR_FAIL_COND_V(sdfgi.is_null(), -1);

	return sdfgi->get_pending_region_data(p_region, from, size, bounds);
}

void RenderForwardClustered::_update_global_pipeline_data_requirements_from_project()
{
	const int msaa_3d_mode = GLOBAL_GET_CACHED(int, "rendering/anti_aliasing/quality/msaa_3d");
	const bool directional_shadow_16_bits =
		GLOBAL_GET_CACHED(bool, "rendering/lights_and_shadows/directional_shadow/16_bits");
	const bool positional_shadow_16_bits =
		GLOBAL_GET_CACHED(bool, "rendering/lights_and_shadows/positional_shadow/atlas_16_bits");
	_gpd_set(data->global_pipeline_data_required, GPD_USE_16_BIT_SHADOWS, directional_shadow_16_bits || positional_shadow_16_bits);
	_gpd_set(data->global_pipeline_data_required, GPD_USE_32_BIT_SHADOWS, !directional_shadow_16_bits || !positional_shadow_16_bits);
	data->global_pipeline_data_required = (data->global_pipeline_data_required & ~GPD_TEXTURE_SAMPLES_MASK) | (uint32_t(RenderSceneBuffersRD::msaa_to_samples(RSE::ViewportMSAA(msaa_3d_mode))) & GPD_TEXTURE_SAMPLES_MASK);
}

void RenderForwardClustered::_update_global_pipeline_data_requirements_from_light_storage()
{
	_gpd_set(data->global_pipeline_data_required, GPD_USE_SHADOW_CUBEMAPS, RendererRD::LightStorage::get_shadow_cubemaps_used());
	_gpd_set(data->global_pipeline_data_required, GPD_USE_SHADOW_DUAL_PARABOLOID, RendererRD::LightStorage::get_shadow_dual_paraboloid_used());
}

void RenderForwardClustered::_geometry_instance_add_surface_with_material(
	GeometryInstanceForwardClustered* ginstance, uint32_t p_surface,
	SceneShaderForwardClustered::MaterialData* p_material, uint32_t p_material_id,
	uint32_t p_shader_id, RID p_mesh)
{
	uint32_t flags = 0;

	if (p_material->shader_data->uses_sss) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SUBSURFACE_SCATTERING;
		data->global_surface_sss_used = true;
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
		data->global_surface_normal_texture_used = true;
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

	if (p_material->shader_data->is_animated()) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_MOTION_VECTOR;
	}

	if (p_material->shader_data->stencil_enabled) {
		if (p_material->shader_data->stencil_flags &
			SceneShaderForwardClustered::ShaderData::STENCIL_FLAG_READ) {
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

	SceneShaderForwardClustered::MaterialData* material_shadow = nullptr;
	void* surface_shadow = nullptr;
	if (p_material->shader_data->uses_shared_shadow_material()) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SHARED_SHADOW_MATERIAL;
		material_shadow = static_cast<SceneShaderForwardClustered::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				SceneShaderForwardClustered::data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));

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
	sdcache->set_sort_uses_forward_gi(ginstance->can_sdfgi);
	sdcache->set_sort_priority(p_material->priority);
	sdcache->set_sort_uses_projector(ginstance->using_projectors);
	sdcache->set_sort_uses_softshadow(ginstance->using_softshadows);

	uint64_t format =
		RendererRD::MeshStorage::mesh_surface_get_format(sdcache->surface);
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

void RenderForwardClustered::_geometry_instance_add_surface_with_material_chain(
	GeometryInstanceForwardClustered* ginstance, uint32_t p_surface,
	SceneShaderForwardClustered::MaterialData* p_material, RID p_mat_src, RID p_mesh)
{
	SceneShaderForwardClustered::MaterialData* material = p_material;
	_geometry_instance_add_surface_with_material(ginstance, p_surface, material,
		p_mat_src.get_local_index(), RendererRD::MaterialStorage::material_get_shader_id(p_mat_src), p_mesh);

	while (material->next_pass.is_valid()) {
		RID next_pass = material->next_pass;
		material = static_cast<SceneShaderForwardClustered::MaterialData*>(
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

void RenderForwardClustered::_geometry_instance_add_surface(
	GeometryInstanceForwardClustered* ginstance, uint32_t p_surface, RID p_material, RID p_mesh)
{
	RID m_src;

	m_src = ginstance->data->material_override.is_valid() ? ginstance->data->material_override
														  : p_material;

	SceneShaderForwardClustered::MaterialData* material = nullptr;

	if (m_src.is_valid()) {
		material = static_cast<SceneShaderForwardClustered::MaterialData*>(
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
		material = static_cast<SceneShaderForwardClustered::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				SceneShaderForwardClustered::data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		m_src = SceneShaderForwardClustered::data->default_material;
	}

	ERR_FAIL_NULL(material);

	_geometry_instance_add_surface_with_material_chain(
		ginstance, p_surface, material, m_src, p_mesh);

	if (ginstance->data->material_overlay.is_valid()) {
		m_src = ginstance->data->material_overlay;

		material = static_cast<SceneShaderForwardClustered::MaterialData*>(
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

void RenderForwardClustered::_geometry_instance_update(RenderGeometryInstance* p_geometry_instance)
{
	GeometryInstanceForwardClustered* ginstance =
		static_cast<GeometryInstanceForwardClustered*>(p_geometry_instance);

	if (ginstance->data->dirty_dependencies) {
		ginstance->data->dependency_tracker.update_begin();
	}

	// add geometry for drawing
	switch (ginstance->data->base_type) {
	case RSE::INSTANCE_MESH: {
		const RID* materials = nullptr;
		uint32_t surface_count;
		RID mesh = ginstance->data->base;

		materials = RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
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

			materials = RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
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

			materials = RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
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

	ginstance->base_flags = 0;

	bool store_transform = true;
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
			ginstance->data->base, SceneShaderForwardClustered::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);

		if (ginstance->data->dirty_dependencies) {
			RendererUtilities::base_update_dependency(
				ginstance->data->base, &ginstance->data->dependency_tracker);
		}
	}
	else if (ginstance->data->base_type == RSE::INSTANCE_PARTICLES) {
		ginstance->base_flags |= INSTANCE_DATA_FLAG_PARTICLES;
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH;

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
				ginstance->data->base, SceneShaderForwardClustered::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);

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
			ginstance->transforms_uniform_set = RendererRD::MeshStorage::skeleton_get_3d_uniform_set(
				ginstance->data->skeleton, SceneShaderForwardClustered::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);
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
	ginstance->can_sdfgi = false;

	if (!RendererRD::LightStorage::lightmap_instance_is_valid(
			ginstance->lightmap_instance)) {
		if (ginstance->voxel_gi_instances[0].is_null() &&
			(ginstance->data->use_baked_light || ginstance->data->use_dynamic_gi)) {
			ginstance->can_sdfgi = true;
		}
	}

	if (ginstance->data->dirty_dependencies) {
		ginstance->data->dependency_tracker.update_end();
		ginstance->data->dirty_dependencies = false;
	}

	ginstance->dirty_list_element.remove_from_list();
}

static RD::FramebufferFormatID _get_color_framebuffer_format_for_pipeline(
	RDC::DataFormat p_color_format, bool p_can_be_storage, RDC::TextureSamples p_samples,
	bool p_specular, bool p_velocity, uint32_t p_view_count)
{
	const bool multisampling = p_samples > RDC::TEXTURE_SAMPLES_1;
	RD::AttachmentFormat attachment;
	attachment.samples = p_samples;

	RD::AttachmentFormat unused_attachment;
	unused_attachment.usage_flags = RD::AttachmentFormat::UNUSED_ATTACHMENT;

	thread_local Vector<RD::AttachmentFormat> attachments;
	attachments.clear();

	// Color attachment.
	attachment.format = p_color_format;
	attachment.usage_flags =
		RenderSceneBuffersRD::get_color_usage_bits(false, multisampling, p_can_be_storage);
	attachments.push_back(attachment);

	if (p_specular) {
		attachment.format =
			RenderForwardClustered::RenderBufferDataForwardClustered::get_specular_format();
		attachment.usage_flags =
			RenderForwardClustered::RenderBufferDataForwardClustered::get_specular_usage_bits(
				false, multisampling, p_can_be_storage);
		attachments.push_back(attachment);
	}
	else {
		attachments.push_back(unused_attachment);
	}

	if (p_velocity) {
		attachment.format = RenderSceneBuffersRD::get_velocity_format();
		attachment.usage_flags =
			RenderSceneBuffersRD::get_velocity_usage_bits(false, multisampling, p_can_be_storage);
		attachments.push_back(attachment);
	}
	else {
		attachments.push_back(unused_attachment);
	}

	// Depth attachment.
	attachment.format =
		RenderSceneBuffersRD::get_depth_format(false, multisampling, p_can_be_storage);
	attachment.usage_flags =
		RenderSceneBuffersRD::get_depth_usage_bits(false, multisampling, p_can_be_storage);
	attachments.push_back(attachment);

	thread_local Vector<RD::FramebufferPass> passes;
	passes.resize(1);
	passes.ptrw()[0].color_attachments.resize(attachments.size() - 1);

	int* color_attachments = passes.ptrw()[0].color_attachments.ptrw();
	for (int64_t i = 0; i < attachments.size() - 1; i++) {
		color_attachments[i] =
			(attachments[i].usage_flags == RD::AttachmentFormat::UNUSED_ATTACHMENT)
				? RDC::ATTACHMENT_UNUSED
				: i;
	}

	passes.ptrw()[0].depth_attachment = attachments.size() - 1;

	return RD::framebuffer_format_create_multipass(attachments, passes, p_view_count);
}

static RD::FramebufferFormatID _get_reflection_probe_color_framebuffer_format_for_pipeline(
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

static RD::FramebufferFormatID _get_depth_framebuffer_format_for_pipeline(
	bool p_can_be_storage, RDC::TextureSamples p_samples, bool p_normal_roughness, bool p_voxelgi)
{
	const bool multisampling = p_samples > RDC::TEXTURE_SAMPLES_1;
	RD::AttachmentFormat attachment;
	attachment.samples = p_samples;

	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	attachment.format =
		RenderSceneBuffersRD::get_depth_format(false, multisampling, p_can_be_storage);
	attachment.usage_flags =
		RenderSceneBuffersRD::get_depth_usage_bits(false, multisampling, p_can_be_storage);
	attachments.push_back(attachment);

	if (p_normal_roughness) {
		attachment.format =
			RenderForwardClustered::RenderBufferDataForwardClustered::get_normal_roughness_format();
		attachment.usage_flags = RenderForwardClustered::RenderBufferDataForwardClustered::
			get_normal_roughness_usage_bits(false, multisampling, p_can_be_storage);
		attachments.push_back(attachment);
	}

	if (p_voxelgi) {
		attachment.format =
			RenderForwardClustered::RenderBufferDataForwardClustered::get_voxelgi_format();
		attachment.usage_flags =
			RenderForwardClustered::RenderBufferDataForwardClustered::get_voxelgi_usage_bits(
				false, multisampling, p_can_be_storage);
		attachments.push_back(attachment);
	}

	thread_local Vector<RD::FramebufferPass> passes;
	passes.resize(1);
	passes.ptrw()[0].color_attachments.resize(attachments.size() - 1);

	int* color_attachments = passes.ptrw()[0].color_attachments.ptrw();
	for (int64_t i = 1; i < attachments.size(); i++) {
		color_attachments[i - 1] =
			(attachments[i].usage_flags == RD::AttachmentFormat::UNUSED_ATTACHMENT)
				? RDC::ATTACHMENT_UNUSED
				: i;
	}

	passes.ptrw()[0].depth_attachment = 0;

	return RD::framebuffer_format_create_multipass(
		Vector<RD::AttachmentFormat>(attachments), passes);
}

static RD::FramebufferFormatID _get_shadow_cubemap_framebuffer_format_for_pipeline()
{
	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	RD::AttachmentFormat attachment;
	attachment.format = RendererRD::LightStorage::get_cubemap_depth_format();
	attachment.usage_flags = RendererRD::LightStorage::get_cubemap_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(Vector<RD::AttachmentFormat>(attachments));
}

static RD::FramebufferFormatID _get_shadow_atlas_framebuffer_format_for_pipeline(bool p_use_16_bits)
{
	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	RD::AttachmentFormat attachment;
	attachment.format = RendererRD::LightStorage::get_shadow_atlas_depth_format(p_use_16_bits);
	attachment.usage_flags = RendererRD::LightStorage::get_shadow_atlas_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(Vector<RD::AttachmentFormat>(attachments));
}

static RD::FramebufferFormatID _get_reflection_probe_depth_framebuffer_format_for_pipeline()
{
	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	RD::AttachmentFormat attachment;
	attachment.format = RendererRD::LightStorage::get_reflection_probe_depth_format();
	attachment.usage_flags = RendererRD::LightStorage::get_reflection_probe_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(Vector<RD::AttachmentFormat>(attachments));
}

void RenderForwardClustered::_mesh_compile_pipeline_for_surface(
	SceneShaderForwardClustered::ShaderData* p_shader, void* p_mesh_surface, bool p_ubershader,
	bool p_instanced_surface, RSE::PipelineSource p_source,
	SceneShaderForwardClustered::ShaderData::PipelineKey& r_pipeline_key,
	Vector<ShaderPipelinePair>* r_pipeline_pairs)
{
	uint64_t input_mask = p_shader->get_vertex_input_mask(
		r_pipeline_key.version, r_pipeline_key.color_pass_flags, p_ubershader);
	bool pipeline_motion_vectors =
		r_pipeline_key.color_pass_flags &
		SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS;
	bool emulate_point_size = p_shader->uses_point_size && SceneShaderForwardClustered::data->emulate_point_size;
	r_pipeline_key.vertex_format_id = RendererRD::MeshStorage::mesh_surface_get_vertex_format(p_mesh_surface,
		input_mask, p_instanced_surface, pipeline_motion_vectors, emulate_point_size);
	r_pipeline_key.ubershader = p_ubershader;

	p_shader->pipeline_hash_map.compile_pipeline(
		r_pipeline_key, r_pipeline_key.hash(), p_source, p_ubershader);

	if (r_pipeline_pairs != nullptr) {
		r_pipeline_pairs->push_back({p_shader, r_pipeline_key});
	}
}

void RenderForwardClustered::_mesh_compile_pipelines_for_surface(
	const SurfacePipelineData& p_surface, const GlobalPipelineData& p_global,
	RSE::PipelineSource p_source, Vector<ShaderPipelinePair>* r_pipeline_pairs)
{
	bool octmap_use_storage = !((RendererRD::CopyEffects::get_raster_effects() &
									RendererRD::CopyEffects::RASTER_EFFECT_OCTMAP) != 0);

	// Retrieve from the scene shader which groups are currently enabled.
	const bool multiview_enabled =
		bool(p_global & GPD_USE_MULTIVIEW) && SceneShaderForwardClustered::is_multiview_shader_group_enabled();
	const RDC::DataFormat buffers_color_format = RendererSceneRenderRD::_render_buffers_get_preferred_color_format();
	const bool buffers_can_be_storage = RendererSceneRenderRD::_render_buffers_can_be_storage();

	// Set the attributes common to all pipelines.
	SceneShaderForwardClustered::ShaderData::PipelineKey pipeline_key;
	pipeline_key.cull_mode = RDC::POLYGON_CULL_DISABLED;
	pipeline_key.primitive_type = RendererRD::MeshStorage::mesh_surface_get_primitive(tuple_get<0>(p_surface));
	pipeline_key.wireframe = false;

	// Grab the shader and surface used for most passes.
	const uint32_t multiview_iterations = multiview_enabled ? 2 : 1;
	const uint32_t lightmap_iterations =
		bool(p_global & GPD_USE_LIGHTMAPS) && tuple_get<8>(p_surface) ? 2 : 1;
	const uint32_t alpha_iterations = tuple_get<6>(p_surface) ? 2 : 1;
	for (uint32_t multiview = 0; multiview < multiview_iterations; multiview++) {
		for (uint32_t lightmap = 0; lightmap < lightmap_iterations; lightmap++) {
			for (uint32_t alpha = tuple_get<5>(p_surface) ? 0 : 1; alpha < alpha_iterations;
				 alpha++) {
				// Generate all the possible variants used during the color pass.
				pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_COLOR_PASS;
				pipeline_key.color_pass_flags = 0;

				if (lightmap) {
					pipeline_key.color_pass_flags |=
						SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_LIGHTMAP;
				}

				if (alpha) {
					pipeline_key.color_pass_flags |=
						SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_TRANSPARENT;
				}

				if (multiview) {
					pipeline_key.color_pass_flags |=
						SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_MULTIVIEW;
				}
				else if (bool(p_global & GPD_USE_REFLECTION_PROBES)) {
					// Reflection probe can't be rendered in multiview.
					pipeline_key.framebuffer_format_id =
						_get_reflection_probe_color_framebuffer_format_for_pipeline(
							octmap_use_storage);
					_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface),
						true, tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
				}

				// View count is assumed to be 2 as the configuration is dependent on the viewport.
				// It's likely a safe assumption for stereo rendering.
				uint32_t view_count = multiview ? 2 : 1;
				pipeline_key.framebuffer_format_id = _get_color_framebuffer_format_for_pipeline(
					buffers_color_format, buffers_can_be_storage,
					RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), false, false, view_count);
				_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface), true,
					tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

				// Generate all the possible variants used during the advanced color passes.
				const uint32_t separate_specular_iterations =
					bool(p_global & GPD_USE_SEPARATE_SPECULAR) ? 2 : 1;
				const uint32_t motion_vectors_iterations = bool(p_global & GPD_USE_MOTION_VECTORS) ? 2 : 1;
				uint32_t base_color_pass_flags = pipeline_key.color_pass_flags;
				for (uint32_t separate_specular = 0;
					 separate_specular < separate_specular_iterations; separate_specular++) {
					for (uint32_t motion_vectors = 0; motion_vectors < motion_vectors_iterations;
						 motion_vectors++) {
						if (!separate_specular && !motion_vectors) {
							// This case was already generated.
							continue;
						}

						pipeline_key.color_pass_flags = base_color_pass_flags;

						if (separate_specular) {
							pipeline_key.color_pass_flags |= SceneShaderForwardClustered::
								PIPELINE_COLOR_PASS_FLAG_SEPARATE_SPECULAR;
						}

						if (motion_vectors) {
							pipeline_key.color_pass_flags |= SceneShaderForwardClustered::
								PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS;
						}

						pipeline_key.framebuffer_format_id =
							_get_color_framebuffer_format_for_pipeline(buffers_color_format,
								buffers_can_be_storage,
								RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), separate_specular,
								motion_vectors, view_count);
						_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface),
							true, tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
					}
				}
			}
		}
	}

	if (!tuple_get<7>(p_surface)) {
		return;
	}

	// Generate the depth pipelines if the material supports depth or it must be part of the shadow
	// pass.
	pipeline_key.color_pass_flags = 0;

	if (bool(p_global & GPD_USE_NORMAL_AND_ROUGHNESS)) {
		// A lot of different effects rely on normal and roughness being written to during the depth
		// pass.
		pipeline_key.version =
			SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS;
		pipeline_key.framebuffer_format_id = _get_depth_framebuffer_format_for_pipeline(
			buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), true, false);
		_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface), true,
			tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	if (bool(p_global & GPD_USE_VOXELGI)) {
		// Depth pass with VoxelGI support.
		pipeline_key.version = SceneShaderForwardClustered::
			PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI;
		pipeline_key.framebuffer_format_id = _get_depth_framebuffer_format_for_pipeline(
			buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), true, true);
		_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface), true,
			tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	if (bool(p_global & GPD_USE_SDFGI)) {
		// Depth pass with SDFGI support.
		pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_WITH_SDF;
		pipeline_key.framebuffer_format_id = _get_depth_framebuffer_format_for_pipeline(
			buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), false, false);
		_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface), true,
			tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

		// Depth pass with SDFGI support for an empty framebuffer.
		pipeline_key.framebuffer_format_id = RD::framebuffer_format_create_empty();
		_mesh_compile_pipeline_for_surface(tuple_get<2>(p_surface), tuple_get<0>(p_surface), true,
			tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	// The dedicated depth passes use a different version of the surface and the shader.
	pipeline_key.primitive_type =
		RendererRD::MeshStorage::mesh_surface_get_primitive(tuple_get<1>(p_surface));
	pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS;
	pipeline_key.framebuffer_format_id = _get_depth_framebuffer_format_for_pipeline(
		buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), false, false);
	_mesh_compile_pipeline_for_surface(tuple_get<3>(p_surface), tuple_get<1>(p_surface), true,
		tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

	if (bool(p_global & GPD_USE_SHADOW_DUAL_PARABOLOID)) {
		pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_DP;
		_mesh_compile_pipeline_for_surface(tuple_get<3>(p_surface), tuple_get<1>(p_surface),
			true, tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	if (bool(p_global & GPD_USE_SHADOW_CUBEMAPS)) {
		pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS;
		pipeline_key.framebuffer_format_id = _get_shadow_cubemap_framebuffer_format_for_pipeline();
		_mesh_compile_pipeline_for_surface(tuple_get<3>(p_surface), tuple_get<1>(p_surface),
			true, tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	// Atlas shadowmaps (omni lights) can be in both 16-bit and 32-bit versions.
	const uint32_t use_16_bits_start = bool(p_global & GPD_USE_32_BIT_SHADOWS) ? 0 : 1;
	const uint32_t use_16_bits_iterations = bool(p_global & GPD_USE_16_BIT_SHADOWS) ? 2 : 1;
	for (uint32_t use_16_bits = use_16_bits_start; use_16_bits < use_16_bits_iterations;
		 use_16_bits++) {
		pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS;
		pipeline_key.framebuffer_format_id =
			_get_shadow_atlas_framebuffer_format_for_pipeline(use_16_bits);
		_mesh_compile_pipeline_for_surface(tuple_get<3>(p_surface), tuple_get<1>(p_surface),
			true, tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

		if (bool(p_global & GPD_USE_SHADOW_DUAL_PARABOLOID)) {
			pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_DP;
			_mesh_compile_pipeline_for_surface(tuple_get<3>(p_surface),
				tuple_get<1>(p_surface), true, tuple_get<4>(p_surface), p_source, pipeline_key,
				r_pipeline_pairs);
		}
	}

	if (bool(p_global & GPD_USE_REFLECTION_PROBES)) {
		// Depth pass for reflection probes. Normally this will be redundant as the format is the
		// exact same as the shadow cubemap.
		pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS;
		pipeline_key.framebuffer_format_id =
			_get_reflection_probe_depth_framebuffer_format_for_pipeline();
		_mesh_compile_pipeline_for_surface(tuple_get<3>(p_surface), tuple_get<1>(p_surface),
			true, tuple_get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}
}

void RenderForwardClustered::_mesh_generate_all_pipelines_for_surface_cache(
	GeometryInstanceSurfaceDataCache* p_surface_cache, const GlobalPipelineData& p_global)
{
	bool uses_alpha_pass =
		(p_surface_cache->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA) != 0;
	float multiplied_fade_alpha =
		p_surface_cache->owner->force_alpha * p_surface_cache->owner->parent_fade_alpha;
	bool uses_fade = (multiplied_fade_alpha < FADE_ALPHA_PASS_THRESHOLD) ||
					 p_surface_cache->owner->fade_near || p_surface_cache->owner->fade_far;
	SurfacePipelineData surface;
	tuple_get<0>(surface) = p_surface_cache->surface;
	tuple_get<1>(surface) = p_surface_cache->surface_shadow;
	tuple_get<2>(surface) = p_surface_cache->shader;
	tuple_get<3>(surface) = p_surface_cache->shader_shadow;
	tuple_get<4>(surface) = p_surface_cache->owner->mesh_instance.is_valid();
	tuple_get<5>(surface) = !uses_alpha_pass;
	tuple_get<6>(surface) = uses_alpha_pass || uses_fade;
	tuple_get<7>(surface) =
		(p_surface_cache->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW)) != 0;
	tuple_get<8>(surface) =
		p_surface_cache->owner->lightmap_instance.is_valid() || p_surface_cache->owner->lightmap_sh;
	_mesh_compile_pipelines_for_surface(surface, p_global, RSE::PIPELINE_SOURCE_SURFACE);
}

void RenderForwardClustered::_update_dirty_geometry_instances()
{
	while (data->geometry_instance_dirty_list.first()) {
		_geometry_instance_update(data->geometry_instance_dirty_list.first()->self());
	}

	_update_dirty_geometry_pipelines();
}

void RenderForwardClustered::_update_dirty_geometry_pipelines()
{
	// Pipelines are compiled synchronously on demand for drawn passes in _render_list_template;
	// drain the dirty queue without speculative pre-warming of unused passes on the main thread.
	while (data->geometry_surface_compilation_dirty_list.first() != nullptr) {
		data->geometry_surface_compilation_dirty_list.first()->self()
			->compilation_dirty_element.remove_from_list();
	}
	data->global_pipeline_data_compiled = data->global_pipeline_data_required;
}

void RenderForwardClustered::_geometry_instance_dependency_changed(
	Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker)
{
	switch (p_notification) {
	case Dependency::DEPENDENCY_CHANGED_MATERIAL:
	case Dependency::DEPENDENCY_CHANGED_MESH:
	case Dependency::DEPENDENCY_CHANGED_PARTICLES:
	case Dependency::DEPENDENCY_CHANGED_PARTICLES_INSTANCES:
	case Dependency::DEPENDENCY_CHANGED_MULTIMESH:
	case Dependency::DEPENDENCY_CHANGED_SKELETON_DATA: {
		static_cast<RenderGeometryInstance*>(p_tracker->userdata)->_mark_dirty();
		static_cast<GeometryInstanceForwardClustered*>(p_tracker->userdata)
			->data->dirty_dependencies = true;
	} break;
	case Dependency::DEPENDENCY_CHANGED_MULTIMESH_VISIBLE_INSTANCES: {
		GeometryInstanceForwardClustered* ginstance =
			static_cast<GeometryInstanceForwardClustered*>(p_tracker->userdata);
		if (ginstance->data->base_type == RSE::INSTANCE_MULTIMESH) {
			ginstance->instance_count =
				RendererRD::MeshStorage::multimesh_get_instances_to_draw(
					ginstance->data->base);
		}
	} break;
	default: {
		// rest of notifications of no interest
	} break;
	}
}

void RenderForwardClustered::_geometry_instance_dependency_deleted(
	const RID& p_dependency, DependencyTracker* p_tracker)
{
	static_cast<RenderGeometryInstance*>(p_tracker->userdata)->_mark_dirty();
	static_cast<GeometryInstanceForwardClustered*>(p_tracker->userdata)->data->dirty_dependencies =
		true;
}

RenderGeometryInstance* RenderForwardClustered::geometry_instance_create(RID p_base)
{
	RSE::InstanceType type = RendererUtilities::get_base_type(p_base);
	ERR_FAIL_COND_V(!((1 << type) & RSE::INSTANCE_GEOMETRY_MASK), nullptr);

	GeometryInstanceForwardClustered* ginstance = data->geometry_instance_alloc.alloc();
	ginstance->data = memnew(GeometryInstanceForwardClustered::Data);

	ginstance->data->base = p_base;
	ginstance->data->base_type = type;
	ginstance->data->dependency_tracker.userdata = ginstance;
	ginstance->data->dependency_tracker.changed_callback = _geometry_instance_dependency_changed;
	ginstance->data->dependency_tracker.deleted_callback = _geometry_instance_dependency_deleted;

	ginstance->_mark_dirty();

	return ginstance;
}

void RenderForwardClustered::geometry_instance_free(RenderGeometryInstance* p_geometry_instance)
{
	GeometryInstanceForwardClustered* ginstance =
		static_cast<GeometryInstanceForwardClustered*>(p_geometry_instance);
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

uint32_t RenderForwardClustered::geometry_instance_get_pair_mask()
{
	return (1 << RSE::INSTANCE_VOXEL_GI);
}

void RenderForwardClustered::mesh_generate_pipelines(RID p_mesh, bool p_background_compilation)
{
	RID shadow_mesh = RendererRD::MeshStorage::mesh_get_shadow_mesh(p_mesh);
	uint32_t surface_count = 0;
	const RID* materials =
		RendererRD::MeshStorage::mesh_get_surface_count_and_materials(p_mesh, surface_count);
	Vector<ShaderPipelinePair> pipeline_pairs;
	for (uint32_t i = 0; i < surface_count; i++) {
		if (materials[i].is_null()) {
			continue;
		}

		void* mesh_surface = RendererRD::MeshStorage::mesh_get_surface(p_mesh, i);
		void* mesh_surface_shadow = mesh_surface;
		SceneShaderForwardClustered::MaterialData* material =
			static_cast<SceneShaderForwardClustered::MaterialData*>(
				RendererRD::MaterialStorage::material_get_data(
					materials[i], RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (material == nullptr || !material->shader_data->is_valid()) {
			continue;
		}

		SceneShaderForwardClustered::ShaderData* shader = material->shader_data;
		SceneShaderForwardClustered::ShaderData* shader_shadow = shader;
		if (material->shader_data->uses_shared_shadow_material()) {
			SceneShaderForwardClustered::MaterialData* material_shadow =
				static_cast<SceneShaderForwardClustered::MaterialData*>(
					RendererRD::MaterialStorage::material_get_data(SceneShaderForwardClustered::data->default_material,
						RendererRD::MaterialStorage::SHADER_TYPE_3D));
			if (material_shadow != nullptr) {
				shader_shadow = material_shadow->shader_data;
				if (shadow_mesh.is_valid()) {
					mesh_surface_shadow = RendererRD::MeshStorage::mesh_get_surface(shadow_mesh, i);
				}
			}
		}

		if (!shader->is_valid()) {
			continue;
		}

		SurfacePipelineData surface;
		tuple_get<0>(surface) = mesh_surface;
		tuple_get<1>(surface) = mesh_surface_shadow;
		tuple_get<2>(surface) = shader;
		tuple_get<3>(surface) = shader_shadow;
		tuple_get<4>(surface) = RendererRD::MeshStorage::mesh_needs_instance(p_mesh, true);
		tuple_get<5>(surface) = !material->shader_data->uses_alpha_pass();
		tuple_get<6>(surface) = material->shader_data->uses_alpha_pass();
		tuple_get<7>(surface) =
			tuple_get<5>(surface) ||
			(tuple_get<6>(surface) && material->shader_data->uses_depth_in_alpha_pass());
		tuple_get<8>(surface) =
			RendererRD::MeshStorage::mesh_surface_get_format(mesh_surface) & RSE::ARRAY_FORMAT_TEX_UV2;
		_mesh_compile_pipelines_for_surface(
			surface, data->global_pipeline_data_required, RSE::PIPELINE_SOURCE_MESH, &pipeline_pairs);
	}
}

uint32_t RenderForwardClustered::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	return SceneShaderForwardClustered::get_pipeline_compilations(p_source);
}

void RenderForwardClustered::enable_features(uint32_t p_feature_bits)
{
	if ((p_feature_bits & RendererSceneRenderRD::FEATURE_MULTIVIEW_BIT) != 0) {
		SceneShaderForwardClustered::enable_multiview_shader_group();
	}

	if ((p_feature_bits & RendererSceneRenderRD::FEATURE_ADVANCED_BIT) != 0) {
		SceneShaderForwardClustered::enable_advanced_shader_group((p_feature_bits & RendererSceneRenderRD::FEATURE_MULTIVIEW_BIT) != 0);
	}

	if ((p_feature_bits & RendererSceneRenderRD::FEATURE_VRS_BIT) != 0) {
		RendererRD::GI::enable_vrs_shader_group();
	}
}

String RenderForwardClustered::get_name() { return "forward_clustered"; }

void RenderForwardClustered::_update_shader_quality_settings()
{
	SceneShaderForwardClustered::ShaderSpecialization specialization = {};
	specialization.set_decal_use_mipmaps(
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_NEAREST_MIPMAPS ||
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_LINEAR_MIPMAPS ||
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_NEAREST_MIPMAPS_ANISOTROPIC ||
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_LINEAR_MIPMAPS_ANISOTROPIC);
	specialization.set_projector_use_mipmaps(
		RendererSceneRenderRD::light_projectors_get_filter() == RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS ||
		RendererSceneRenderRD::light_projectors_get_filter() == RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS ||
		RendererSceneRenderRD::light_projectors_get_filter() == RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC ||
		RendererSceneRenderRD::light_projectors_get_filter() == RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC);

	specialization.set_soft_shadow_samples(RendererSceneRenderRD::soft_shadow_samples_get());
	specialization.set_penumbra_shadow_samples(RendererSceneRenderRD::penumbra_shadow_samples_get());
	specialization.set_directional_soft_shadow_samples(RendererSceneRenderRD::directional_soft_shadow_samples_get());
	specialization.set_directional_penumbra_shadow_samples(RendererSceneRenderRD::directional_penumbra_shadow_samples_get());
	specialization.set_use_lightmap_bicubic_filter(RendererSceneRenderRD::lightmap_filter_bicubic_get());
	specialization.set_fog_use_legacy_blending(RendererSceneRenderRD::fog_use_legacy_blending_get());
	SceneShaderForwardClustered::set_default_specialization(specialization);

	base_uniforms_changed(); // also need this
}

void RenderForwardClustered::initialize()
{
	if (data) {
		return;
	}
	data = memnew(Data);

	{
		String defines;
		defines += "\n#define SHADER_IS_SRGB false\n";
		defines += "\n#define SHADER_SPACE_FAR 0.0\n";
		defines += "\n#define MAX_ROUGHNESS_LOD " + itos(RendererSceneRenderRD::get_roughness_layers() - 1) + ".0\n";
		if (RendererSceneRenderRD::is_using_radiance_octmap_array()) {
			defines += "\n#define USE_RADIANCE_OCTMAP_ARRAY \n";
		}
		defines += "\n#define SDFGI_OCT_SIZE " + itos(RendererRD::GI::sdfgi_get_lightprobe_octahedron_size()) + "\n";
		defines += "\n#define MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS " + itos(RendererSceneRender::MAX_DIRECTIONAL_LIGHTS) + "\n";

		data->scene_state.max_lightmaps = MAX_LIGHTMAPS;
		defines += "\n#define MAX_LIGHTMAP_TEXTURES " + itos(data->scene_state.max_lightmaps) + "\n";
		defines += "\n#define MAX_LIGHTMAPS " + itos(data->scene_state.max_lightmaps) + "\n";
		data->scene_state.lightmap_buffer =
			RD::storage_buffer_create(sizeof(LightmapData) * data->scene_state.max_lightmaps);

		data->scene_state.max_lightmap_captures = 2048;
		data->scene_state.lightmap_captures =
			memnew_arr(LightmapCaptureData, data->scene_state.max_lightmap_captures);
		data->scene_state.lightmap_capture_buffer =
			RD::storage_buffer_create(sizeof(LightmapCaptureData) * data->scene_state.max_lightmap_captures);

		defines += "\n#define MATERIAL_UNIFORM_SET " + itos(MATERIAL_UNIFORM_SET) + "\n";
#ifdef REAL_T_IS_DOUBLE
		defines += "\n#define USE_DOUBLE_PRECISION \n";
#endif
		SceneShaderForwardClustered::initialize(defines);
	}

	{
		RDC::SamplerState sampler;
		sampler.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
		sampler.min_filter = RDC::SAMPLER_FILTER_NEAREST;
		sampler.enable_compare = true;
		sampler.compare_op = RDC::COMPARE_OP_GREATER;
		data->shadow_sampler = RD::sampler_create(sampler);
	}

	{
		Vector<String> modes;
		modes.push_back("\n");
		data->best_fit_normal_shader.initialize(modes);
		data->best_fit_normal_shader_version = data->best_fit_normal_shader.version_create();
		RID shader = data->best_fit_normal_shader.version_get_shader(data->best_fit_normal_shader_version, 0);
		ERR_FAIL_COND(shader.is_null());
		data->best_fit_normal_pipeline = RD::compute_pipeline_create(shader);

		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8_UNORM;
		tformat.width = 1024;
		tformat.height = 1024;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D;
		data->best_fit_normal_texture = RD::texture_create(tformat, RD::TextureView());

		Vector<RD::Uniform> uniforms;
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.append_id(data->best_fit_normal_texture);
		uniforms.push_back(u);
		RID uniform_set = RD::uniform_set_create(uniforms, shader, 0);

		RD::ComputeListID compute_list = RD::compute_list_begin();
		RD::compute_list_bind_compute_pipeline(compute_list, data->best_fit_normal_pipeline);
		RD::compute_list_bind_uniform_set(compute_list, uniform_set, 0);
		RD::compute_list_dispatch_threads(compute_list, tformat.width, tformat.height, 1);
		RD::compute_list_end();
	}

	{
		Vector<String> modes;
		modes.push_back("\n");
		data->dfg_lut_shader.initialize(modes);
		data->dfg_lut_shader_version = data->dfg_lut_shader.version_create();
		RID shader = data->dfg_lut_shader.version_get_shader(data->dfg_lut_shader_version, 0);
		ERR_FAIL_COND(shader.is_null());
		data->dfg_lut_pipeline = RD::compute_pipeline_create(shader);

		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R16G16_SFLOAT;
		tformat.width = 128;
		tformat.height = 128;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D;
		data->dfg_lut_texture = RD::texture_create(tformat, RD::TextureView());

		Vector<RD::Uniform> uniforms;
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.append_id(data->dfg_lut_texture);
		uniforms.push_back(u);
		RID uniform_set = RD::uniform_set_create(uniforms, shader, 0);

		RD::ComputeListID compute_list = RD::compute_list_begin();
		RD::compute_list_bind_compute_pipeline(compute_list, data->dfg_lut_pipeline);
		RD::compute_list_bind_uniform_set(compute_list, uniform_set, 0);
		RD::compute_list_dispatch_threads(compute_list, tformat.width, tformat.height, 1);
		RD::compute_list_end();
	}

	_update_shader_quality_settings();
	_update_global_pipeline_data_requirements_from_project();

	data->taa = memnew(RendererRD::TAA);
	data->fsr2_effect = memnew(RendererRD::FSR2Effect);
#ifdef METAL_MFXTEMPORAL_ENABLED
	data->motion_vectors_store = memnew(RendererRD::MotionVectorsStore);
	data->mfx_temporal_effect = memnew(RendererRD::MFXTemporalEffect);
#endif
}

void RenderForwardClustered::finalize()
{
	if (!data) {
		return;
	}
	if (data->taa != nullptr) {
		memdelete(data->taa);
		data->taa = nullptr;
	}

	if (data->fsr2_effect) {
		memdelete(data->fsr2_effect);
		data->fsr2_effect = nullptr;
	}

#ifdef METAL_MFXTEMPORAL_ENABLED
	if (data->mfx_temporal_effect) {
		memdelete(data->mfx_temporal_effect);
		data->mfx_temporal_effect = nullptr;
	}

	if (data->motion_vectors_store) {
		memdelete(data->motion_vectors_store);
		data->motion_vectors_store = nullptr;
	}
#endif

	RD::free_rid(data->shadow_sampler);
	RendererLightStorage::directional_shadow_atlas_set_size(0);

	RD::free_rid(data->best_fit_normal_pipeline);
	RD::free_rid(data->best_fit_normal_texture);
	data->best_fit_normal_shader.version_free(data->best_fit_normal_shader_version);

	RD::free_rid(data->dfg_lut_pipeline);
	RD::free_rid(data->dfg_lut_texture);
	data->dfg_lut_shader.version_free(data->dfg_lut_shader_version);

	if (data->ltc.first.is_valid()) {
		Renderer::free_rid(data->ltc.first);
	}
	if (data->ltc.second.is_valid()) {
		Renderer::free_rid(data->ltc.second);
	}

	{
		for (const RID& rid : data->scene_state.uniform_buffers) {
			RD::free_rid(rid);
		}
		for (const RID& rid : data->scene_state.implementation_uniform_buffers) {
			RD::free_rid(rid);
		}
		RD::free_rid(data->scene_state.lightmap_buffer);
		RD::free_rid(data->scene_state.lightmap_capture_buffer);
		for (uint32_t i = 0; i < RENDER_LIST_MAX; i++) {
			data->scene_state.instance_buffer[i].uninit();
		}
		memdelete_arr(data->scene_state.lightmap_captures);
	}

	while (data->sdfgi_framebuffer_size_cache.begin()) {
		RD::free_rid(data->sdfgi_framebuffer_size_cache.begin()->value);
		data->sdfgi_framebuffer_size_cache.remove(data->sdfgi_framebuffer_size_cache.begin());
	}

	SceneShaderForwardClustered::finalize();
	memdelete(data);
	data = nullptr;
}

uint32_t RendererSceneRenderImplementation::RenderForwardClustered::_setup_environment(
	const RenderDataRD* p_render_data, bool p_no_fog, const Size2i& p_screen_size,
	const Size2& p_viewport_size, const Color& p_default_bg_color, bool p_opaque_render_buffers,
	bool p_apply_alpha_multiplier, bool p_pancake_shadows)
{
	Ref<RenderSceneBuffersRD> rd = p_render_data->render_buffers;
	RID env = RendererSceneRender::is_environment(p_render_data->environment)
				  ? p_render_data->environment
				  : RID();
	RID reflection_probe_instance =
		p_render_data->reflection_probe.is_valid()
			? RendererRD::LightStorage::reflection_probe_instance_get_probe(p_render_data->reflection_probe)
			: RID();

	uint32_t uniform_buffer_index = data->scene_state.used_uniform_buffer_count;
	++data->scene_state.used_uniform_buffer_count;

	if (uniform_buffer_index >= data->scene_state.uniform_buffers.size()) {
		uint32_t from = data->scene_state.uniform_buffers.size();
		data->scene_state.uniform_buffers.resize(uniform_buffer_index + 1);
		for (uint32_t i = from; i < data->scene_state.uniform_buffers.size(); i++) {
			data->scene_state.uniform_buffers[i] = p_render_data->scene_data->create_uniform_buffer();
		}
	}

	float luminance_multiplier = rd.is_valid() ? rd->get_luminance_multiplier() : 1.0f;

	p_render_data->scene_data->update_ubo(
		data->scene_state.uniform_buffers[uniform_buffer_index],
		RendererSceneRenderRD::get_debug_draw_mode(), env, reflection_probe_instance,
		p_render_data->camera_attributes, p_pancake_shadows, p_screen_size, p_viewport_size,
		p_default_bg_color, luminance_multiplier, p_opaque_render_buffers, p_apply_alpha_multiplier);

	uint32_t cluster_size = p_render_data->cluster_size > 0 ? p_render_data->cluster_size : 32;
	uint32_t cluster_max_elem = p_render_data->cluster_max_elements > 0 ? p_render_data->cluster_max_elements : 512;
	data->scene_state.ubo.cluster_shift = Math::get_shift_from_power_of_2(cluster_size);
	data->scene_state.ubo.max_cluster_element_count_div_32 = cluster_max_elem / 32;
	{
		uint32_t cluster_screen_width = Math::division_round_up((uint32_t)MAX(1, p_screen_size.width), cluster_size);
		uint32_t cluster_screen_height = Math::division_round_up((uint32_t)MAX(1, p_screen_size.height), cluster_size);
		data->scene_state.ubo.cluster_type_size =
			cluster_screen_width * cluster_screen_height * (data->scene_state.ubo.max_cluster_element_count_div_32 + 32);
		data->scene_state.ubo.cluster_width = cluster_screen_width;
	}

	data->scene_state.ubo.gi_upscale_for_msaa = false;
	data->scene_state.ubo.volumetric_fog_enabled = false;
	data->scene_state.ubo.ss_effects_flags = 0;

	if (rd.is_valid()) {
		if (rd->get_msaa_3d() != RSE::VIEWPORT_MSAA_DISABLED) {
			data->scene_state.ubo.gi_upscale_for_msaa = true;
		}
		if (!p_no_fog && rd->has_custom_data(RB_SCOPE_FOG)) {
			Ref<RendererRD::Fog::VolumetricFog> fog = rd->get_custom_data(RB_SCOPE_FOG);
			data->scene_state.ubo.volumetric_fog_enabled = true;
			data->scene_state.ubo.volumetric_fog_inv_length = (fog->length > 0.0f) ? (1.0f / fog->length) : 1.0f;
			data->scene_state.ubo.volumetric_fog_detail_spread = (fog->spread > 0.0f) ? (1.0f / fog->spread) : 1.0f;
		}
	}

	if (RendererSceneRenderRD::get_debug_draw_mode() != RSE::VIEWPORT_DEBUG_DRAW_UNSHADED &&
		p_render_data->reflection_probe.is_null() && env.is_valid()) {
		data->scene_state.ubo.ssao_ao_affect = RendererSceneRender::environment_get_ssao_ao_channel_affect(env);
		data->scene_state.ubo.ssao_light_affect = RendererSceneRender::environment_get_ssao_direct_light_affect(env);
		uint32_t ss_flags = 0;
		if (p_opaque_render_buffers) {
			ss_flags |= RendererSceneRender::environment_get_ssao_enabled(env) ? (1 << 0) : 0;
			ss_flags |= RendererSceneRender::environment_get_ssil_enabled(env) ? (1 << 1) : 0;
			ss_flags |= RendererSceneRender::environment_get_ssr_enabled(env) ? (1 << 2) : 0;
		}
		data->scene_state.ubo.ss_effects_flags = ss_flags;
	}

	if (uniform_buffer_index >= data->scene_state.implementation_uniform_buffers.size()) {
		uint32_t from = data->scene_state.implementation_uniform_buffers.size();
		data->scene_state.implementation_uniform_buffers.resize(uniform_buffer_index + 1);
		for (uint32_t i = from; i < data->scene_state.implementation_uniform_buffers.size(); i++) {
			data->scene_state.implementation_uniform_buffers[i] = RD::uniform_buffer_create(sizeof(SceneState::UBO));
		}
	}

	RD::buffer_update(
		data->scene_state.implementation_uniform_buffers[uniform_buffer_index],
		0, sizeof(SceneState::UBO), &data->scene_state.ubo);

	return uniform_buffer_index;
}

void RendererSceneRenderImplementation::RenderForwardClustered::_render_list_with_draw_list(
	RenderListParameters* p_params, RID p_framebuffer, uint32_t p_draw_flags,
	const Vector<Color>& p_clear_color_values, float p_clear_depth_value,
	uint32_t p_clear_stencil_value, const Rect2& p_region)
{
	RD::FramebufferFormatID fb_format = RD::framebuffer_get_format(p_framebuffer);
	tuple_get<13>(*p_params) = fb_format;

	RD::DrawListID draw_list = RD::draw_list_begin(p_framebuffer, RD::DrawFlags(p_draw_flags),
		p_clear_color_values, p_clear_depth_value, p_clear_stencil_value, p_region);
	_render_list(draw_list, fb_format, p_params, 0, tuple_get<2>(*p_params));
	RD::draw_list_end();
}

void RendererRD::GI::SDFGI::store_probes() {}

void RendererRD::GI::SDFGI::debug_probes(
	RID p_framebuffer, unsigned int p_flags, const Projection* p_projection)
{
}

void RendererRD::GI::SDFGI::update_probes(RID p_env, RendererRD::SkyRD::Sky* p_sky) {}

void RendererRD::GI::SDFGI::update_light() {}

void RendererRD::GI::SDFGI::render_static_lights(RenderDataRD* p_render_data,
	Ref<RenderSceneBuffersRD> p_render_buffers, unsigned int p_light_count,
	const unsigned int* p_lights, const PagedArray<RID>* p_shadow_atlases)
{
}

void RendererRD::GI::SDFGI::render_region(Ref<RenderSceneBuffersRD> p_render_buffers, int p_region,
	const PagedArray<RenderGeometryInstance*>& p_geometry_instances, float p_exposure)
{
}

void RendererRD::GI::SDFGI::debug_draw(unsigned int p_mode, const Projection* p_projection,
	const Transform3D& p_transform, int p_width, int p_height, RID p_dest_framebuffer, RID p_color,
	const Vector<RID>& p_lights)
{
}

void RendererRD::GI::SDFGI::create(RID p_env, const Vector3& p_world_position,
	unsigned int p_requested_history_size)
{
}
#undef VALID_FLAG_COMBINATION
#undef FADE_ALPHA_PASS_THRESHOLD
#undef PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION

// ---------------------------------------------------------------------------
// SceneShaderForwardClustered
// ---------------------------------------------------------------------------

using namespace RendererSceneRenderImplementation;

bool SceneShaderForwardClustered::ShaderData::is_animated() const
{
	return (uses_fragment_time && uses_discard) || (uses_vertex_time && uses_vertex);
}

bool SceneShaderForwardClustered::ShaderData::casts_shadows() const
{
	bool has_read_screen_alpha = uses_screen_texture || uses_depth_texture || uses_normal_texture;
	bool has_base_alpha =
		(uses_alpha && (!uses_alpha_clip || uses_alpha_antialiasing)) || has_read_screen_alpha;
	bool has_alpha = has_base_alpha || uses_blend_alpha;

	return !has_alpha || (uses_depth_prepass_alpha && !(depth_draw == DEPTH_DRAW_DISABLED ||
														  depth_test != DEPTH_TEST_ENABLED));
}

RenderingServerTypes::ShaderNativeSourceCode
SceneShaderForwardClustered::ShaderData::get_native_source_code() const
{
	if (version.is_valid()) {
		return SceneShaderForwardClustered::data->shader.version_get_native_source_code(
			version);
	}
	else {
		return RenderingServerTypes::ShaderNativeSourceCode();
	}
}

Pair<ShaderRD*, RID> SceneShaderForwardClustered::ShaderData::get_native_shader_and_version() const
{
	if (version.is_valid()) {
		return {&SceneShaderForwardClustered::data->shader, version};
	}
	else {
		return {};
	}
}

uint16_t SceneShaderForwardClustered::ShaderData::_get_shader_version(
	PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader) const
{
	uint32_t ubershader_base = p_ubershader ? ShaderVersion::SHADER_VERSION_COLOR_PASS : 0;
	switch (p_pipeline_version) {
	case PIPELINE_VERSION_DEPTH_PASS:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS + ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_DP:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_DP + ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS + ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI +
			   ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_MULTIVIEW:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_MULTIVIEW + ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW +
			   ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW:
		return ShaderVersion::
				   SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW +
			   ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_MATERIAL:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL + ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_SDF:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_WITH_SDF + ubershader_base;
	case PIPELINE_VERSION_COLOR_PASS: {
		int shader_flags = 0;

		if (p_ubershader) {
			shader_flags |= SHADER_COLOR_PASS_FLAG_UBERSHADER;
		}

		if (p_color_pass_flags & PIPELINE_COLOR_PASS_FLAG_SEPARATE_SPECULAR) {
			shader_flags |= SHADER_COLOR_PASS_FLAG_SEPARATE_SPECULAR;
		}

		if (p_color_pass_flags & PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS) {
			shader_flags |= SHADER_COLOR_PASS_FLAG_MOTION_VECTORS;
		}

		if (p_color_pass_flags & PIPELINE_COLOR_PASS_FLAG_LIGHTMAP) {
			shader_flags |= SHADER_COLOR_PASS_FLAG_LIGHTMAP;
		}

		if (p_color_pass_flags & PIPELINE_COLOR_PASS_FLAG_MULTIVIEW) {
			shader_flags |= SHADER_COLOR_PASS_FLAG_MULTIVIEW;
		}

		return ShaderVersion::SHADER_VERSION_COLOR_PASS * 2 + shader_flags;
	} break;
	default: {
		DEV_ASSERT(false && "Unknown pipeline version.");
		return 0;
	} break;
	}
}

void SceneShaderForwardClustered::ShaderData::_create_pipeline(PipelineKey p_pipeline_key)
{
#if PRINT_PIPELINE_COMPILATION_KEYS
	print_line("HASH:", p_pipeline_key.hash(), "VERSION:", version,
		"VERTEX:", p_pipeline_key.vertex_format_id,
		"FRAMEBUFFER:", p_pipeline_key.framebuffer_format_id, "CULL:", p_pipeline_key.cull_mode,
		"PRIMITIVE:", p_pipeline_key.primitive_type, "VERSION:", p_pipeline_key.version,
		"PASS FLAGS:", p_pipeline_key.color_pass_flags,
		"SPEC PACKED #0:", p_pipeline_key.shader_specialization.packed_0,
		"WIREFRAME:", p_pipeline_key.wireframe);
#endif

	// Color pass -> attachment 0: Color/Diffuse, attachment 1: Separate Specular, attachment 2:
	// Motion Vectors
	RDC::PipelineColorBlendState::Attachment blend_attachment =
		blend_mode_to_blend_attachment(BlendMode(blend_mode));
	RDC::PipelineColorBlendState blend_state_color_blend;
	blend_state_color_blend.attachments = {blend_attachment,
		RDC::PipelineColorBlendState::Attachment(), RDC::PipelineColorBlendState::Attachment()};
	RDC::PipelineColorBlendState blend_state_color_opaque =
		RDC::PipelineColorBlendState::create_disabled(3);
	RDC::PipelineColorBlendState blend_state_depth_normal_roughness =
		RDC::PipelineColorBlendState::create_disabled(1);
	RDC::PipelineColorBlendState blend_state_depth_normal_roughness_giprobe =
		RDC::PipelineColorBlendState::create_disabled(2);

	RDC::PipelineDepthStencilState depth_stencil_state;

	if (depth_test != DEPTH_TEST_DISABLED) {
		depth_stencil_state.enable_depth_test = true;
		depth_stencil_state.enable_depth_write = depth_draw != DEPTH_DRAW_DISABLED ? true : false;
		depth_stencil_state.depth_compare_operator = RDC::COMPARE_OP_GREATER_OR_EQUAL;

		if (depth_test == DEPTH_TEST_ENABLED_INVERTED) {
			depth_stencil_state.depth_compare_operator = RDC::COMPARE_OP_LESS;
		}
	}

	bool use_stencil = stencil_enabled && p_pipeline_key.version == PIPELINE_VERSION_COLOR_PASS;
	depth_stencil_state.enable_stencil = use_stencil;
	if (use_stencil) {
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

	bool depth_pre_pass_enabled =
		bool(GLOBAL_GET_CACHED(bool, "rendering/driver/depth_prepass/enable"));

	RDC::RenderPrimitive primitive_rd_table[RSE::PRIMITIVE_MAX] = {
		RDC::RENDER_PRIMITIVE_POINTS,
		RDC::RENDER_PRIMITIVE_LINES,
		RDC::RENDER_PRIMITIVE_LINESTRIPS,
		RDC::RENDER_PRIMITIVE_TRIANGLES,
		RDC::RENDER_PRIMITIVE_TRIANGLE_STRIPS,
	};

	bool emulate_point_size_flag =
		uses_point_size && SceneShaderForwardClustered::data->emulate_point_size;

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
	tuple_get<0>(multisample_state) = RD::framebuffer_format_get_texture_samples(
		p_pipeline_key.framebuffer_format_id, 0);

	RDC::PipelineColorBlendState blend_state;
	if (p_pipeline_key.version == PIPELINE_VERSION_COLOR_PASS) {
		if (p_pipeline_key.color_pass_flags & PIPELINE_COLOR_PASS_FLAG_TRANSPARENT) {
			if (alpha_antialiasing_mode == ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE) {
				tuple_get<4>(multisample_state) = true;
			}
			else if (alpha_antialiasing_mode == ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE) {
				tuple_get<4>(multisample_state) = true;
				tuple_get<5>(multisample_state) = true;
			}

			blend_state = blend_state_color_blend;

			if (depth_draw == DEPTH_DRAW_OPAQUE) {
				depth_stencil_state.enable_depth_write = false; // alpha does not draw depth
			}
		}
		else {
			blend_state = blend_state_color_opaque;

			if (depth_pre_pass_enabled) {
				// We already have a depth from the depth pre-pass, there is no need to write it
				// again. In addition we can use COMPARE_OP_EQUAL instead of
				// COMPARE_OP_LESS_OR_EQUAL. This way we can use the early depth test to discard
				// transparent fragments before the fragment shader even starts.
				depth_stencil_state.depth_compare_operator = RDC::COMPARE_OP_EQUAL;
				depth_stencil_state.enable_depth_write = false;
			}
		}
	}
	else {
		switch (p_pipeline_key.version) {
		case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS:
		case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW:
			blend_state = blend_state_depth_normal_roughness;
			break;
		case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI:
		case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW:
			blend_state = blend_state_depth_normal_roughness_giprobe;
			break;
		case PIPELINE_VERSION_DEPTH_PASS_WITH_MATERIAL:
			// Writes to normal and roughness in opaque way.
			blend_state = RDC::PipelineColorBlendState::create_disabled(5);
			break;
		case PIPELINE_VERSION_DEPTH_PASS:
		case PIPELINE_VERSION_DEPTH_PASS_DP:
		case PIPELINE_VERSION_DEPTH_PASS_MULTIVIEW:
		case PIPELINE_VERSION_DEPTH_PASS_WITH_SDF:
		default:
			break;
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

	sc = {}; // Sanitize value bits. "bool_value" only assigns 8 bits and keeps the remaining bits
			 // intact.
	sc.constant_id = 2;
	sc.bool_value = emulate_point_size_flag;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_BOOL;
	specialization_constants.push_back(sc);

	RID shader_rid = get_shader_variant(
		p_pipeline_key.version, p_pipeline_key.color_pass_flags, p_pipeline_key.ubershader);
	ERR_FAIL_COND(shader_rid.is_null());

	RID pipeline = RD::render_pipeline_create(shader_rid,
		p_pipeline_key.framebuffer_format_id, p_pipeline_key.vertex_format_id, primitive_rd,
		raster_state, multisample_state, depth_stencil_state, blend_state, 0, 0,
		specialization_constants);
	ERR_FAIL_COND(pipeline.is_null());

	pipeline_hash_map.add_compiled_pipeline(p_pipeline_key.hash(), pipeline);
}

RDC::PolygonCullMode SceneShaderForwardClustered::ShaderData::get_cull_mode_from_cull_variant(
	CullVariant p_cull_variant)
{
	const RDC::PolygonCullMode cull_mode_rd_table[CULL_VARIANT_MAX][3] = {
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_FRONT, RDC::POLYGON_CULL_BACK},
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_BACK, RDC::POLYGON_CULL_FRONT},
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_DISABLED}};

	return cull_mode_rd_table[p_cull_variant][cull_mode];
}

void SceneShaderForwardClustered::ShaderData::_clear_vertex_input_mask_cache()
{
	for (uint32_t i = 0; i < VERTEX_INPUT_MASKS_SIZE; i++) {
		vertex_input_masks[i].store(0);
	}
}

RID SceneShaderForwardClustered::ShaderData::get_shader_variant(
	PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader) const
{
	return _get_shader_variant(
		_get_shader_version(p_pipeline_version, p_color_pass_flags, p_ubershader));
}

uint64_t SceneShaderForwardClustered::ShaderData::get_vertex_input_mask(
	PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader)
{
	// Vertex input masks require knowledge of the shader. Since querying the shader can be
	// expensive due to high contention and the necessary mutex, we cache the result instead.
	uint16_t shader_version =
		_get_shader_version(p_pipeline_version, p_color_pass_flags, p_ubershader);
	uint64_t input_mask = vertex_input_masks[shader_version].load(ATOMIC_MEM_RELAXED);
	if (input_mask == 0) {
		RID shader_rid = _get_shader_variant(shader_version);
		ERR_FAIL_COND_V(shader_rid.is_null(), 0);

		input_mask = RD::shader_get_vertex_input_attribute_mask(shader_rid);
		vertex_input_masks[shader_version].store(input_mask, ATOMIC_MEM_RELAXED);
	}

	return input_mask;
}

bool SceneShaderForwardClustered::ShaderData::is_valid() const
{
	if (version.is_valid()) {
		ERR_FAIL_NULL_V(SceneShaderForwardClustered::data, false);
		return SceneShaderForwardClustered::data->shader.version_is_valid(version);
	}
	else {
		return false;
	}
}

SceneShaderForwardClustered::ShaderData::ShaderData() : shader_list_element(this)
{
	backend_3d_kind = BACKEND_3D_FORWARD_CLUSTERED;
	pipeline_hash_map.set_creation_object_and_function(this, &ShaderData::_create_pipeline);
	pipeline_hash_map.set_compilations(
		SceneShaderForwardClustered::data->pipeline_compilations,
		&SceneShaderForwardClustered::shader_mutex);
}

RID RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData::_get_shader_variant(
	uint16_t p_shader_version) const
{
	if (version.is_valid() && SceneShaderForwardClustered::data) {
		ERR_FAIL_NULL_V(SceneShaderForwardClustered::data, RID());
		return SceneShaderForwardClustered::data->shader.version_get_shader(version, p_shader_version);
	}
	return RID();
}

void RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData::set_code(
	const String& p_code)
{
	code = p_code;
	valid = false;
	ubo_size = 0;
	uniforms.clear();
	_clear_vertex_input_mask_cache();

	if (code.is_empty()) {
		pipeline_hash_map.clear_pipelines();
		return;
	}

	ShaderCompiler::GeneratedCode gen_code;

	int depth_drawi = DEPTH_DRAW_OPAQUE;
	int cull_modei = RSE::CULL_MODE_BACK;

	blend_mode = BLEND_MODE_MIX;
	depth_test_disabledi = 0;
	depth_test_invertedi = 0;
	alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;

	uses_point_size = false;
	uses_alpha = false;
	uses_blend_alpha = false;
	uses_alpha_clip = false;
	uses_alpha_antialiasing = false;
	uses_depth_prepass_alpha = false;
	uses_discard = false;
	uses_roughness = false;
	uses_normal = false;
	uses_tangent = false;
	writes_tangent = false;
	uses_particle_trails = false;
	uses_normal_map = false;
	uses_bent_normal_map = false;
	wireframe = false;

	unshaded = false;
	uses_vertex = false;
	uses_position = false;
	uses_sss = false;
	uses_transmittance = false;
	uses_screen_texture = false;
	uses_depth_texture = false;
	uses_normal_texture = false;
	uses_time = false;
	uses_vertex_time = false;
	uses_fragment_time = false;
	writes_modelview_or_projection = false;
	uses_world_coordinates = false;
	uses_screen_texture_mipmaps = false;
	uses_z_clip_scale = false;

	stencil_enabled = false;
	stencil_flags = 0;
	stencil_compare = STENCIL_COMPARE_LESS;
	stencil_reference = 0;

	int stencil_flagsi = 0;
	int stencil_comparei = STENCIL_COMPARE_LESS;
	int stencil_referencei = -1;

	ShaderCompiler::IdentifierActions actions;
	tuple_get<6>(actions) = &stencil_referencei;

	tuple_get<0>(actions)["vertex"] = ShaderCompiler::STAGE_VERTEX;
	tuple_get<0>(actions)["fragment"] = ShaderCompiler::STAGE_FRAGMENT;
	tuple_get<0>(actions)["light"] = ShaderCompiler::STAGE_FRAGMENT;

	tuple_get<1>(actions)["blend_add"] = Pair<int*, int>(&blend_mode, BLEND_MODE_ADD);
	tuple_get<1>(actions)["blend_mix"] = Pair<int*, int>(&blend_mode, BLEND_MODE_MIX);
	tuple_get<1>(actions)["blend_sub"] = Pair<int*, int>(&blend_mode, BLEND_MODE_SUB);
	tuple_get<1>(actions)["blend_mul"] = Pair<int*, int>(&blend_mode, BLEND_MODE_MUL);
	tuple_get<1>(actions)["blend_premul_alpha"] = Pair<int*, int>(&blend_mode, BLEND_MODE_PREMULTIPLIED_ALPHA);

	tuple_get<1>(actions)["alpha_to_coverage"] = Pair<int*, int>(&alpha_antialiasing_mode, ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE);
	tuple_get<1>(actions)["alpha_to_coverage_and_one"] = Pair<int*, int>(&alpha_antialiasing_mode, ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE);

	tuple_get<1>(actions)["depth_draw_never"] = Pair<int*, int>(&depth_drawi, DEPTH_DRAW_DISABLED);
	tuple_get<1>(actions)["depth_draw_opaque"] = Pair<int*, int>(&depth_drawi, DEPTH_DRAW_OPAQUE);
	tuple_get<1>(actions)["depth_draw_always"] = Pair<int*, int>(&depth_drawi, DEPTH_DRAW_ALWAYS);

	tuple_get<1>(actions)["depth_test_disabled"] = Pair<int*, int>(&depth_test_disabledi, 1);
	tuple_get<1>(actions)["depth_test_inverted"] = Pair<int*, int>(&depth_test_invertedi, 1);

	tuple_get<1>(actions)["cull_disabled"] = Pair<int*, int>(&cull_modei, RSE::CULL_MODE_DISABLED);
	tuple_get<1>(actions)["cull_front"] = Pair<int*, int>(&cull_modei, RSE::CULL_MODE_FRONT);
	tuple_get<1>(actions)["cull_back"] = Pair<int*, int>(&cull_modei, RSE::CULL_MODE_BACK);

	tuple_get<2>(actions)["unshaded"] = &unshaded;
	tuple_get<2>(actions)["wireframe"] = &wireframe;
	tuple_get<2>(actions)["particle_trails"] = &uses_particle_trails;
	tuple_get<2>(actions)["world_vertex_coords"] = &uses_world_coordinates;
	tuple_get<2>(actions)["depth_prepass_alpha"] = &uses_depth_prepass_alpha;

	tuple_get<3>(actions)["ALPHA"] = &uses_alpha;
	tuple_get<3>(actions)["ALPHA_SCISSOR_THRESHOLD"] = &uses_alpha_clip;
	tuple_get<3>(actions)["ALPHA_HASH_SCALE"] = &uses_alpha_clip;
	tuple_get<3>(actions)["ALPHA_ANTIALIASING_EDGE"] = &uses_alpha_antialiasing;
	tuple_get<3>(actions)["ALPHA_TEXTURE_COORDINATE"] = &uses_alpha_antialiasing;
	tuple_get<3>(actions)["ROUGHNESS"] = &uses_roughness;
	tuple_get<3>(actions)["SSS_STRENGTH"] = &uses_sss;
	tuple_get<3>(actions)["SSS_TRANSMITTANCE_DEPTH"] = &uses_transmittance;
	tuple_get<3>(actions)["POINT_SIZE"] = &uses_point_size;
	tuple_get<3>(actions)["TIME"] = &uses_time;
	tuple_get<3>(actions)["NORMAL"] = &uses_normal;
	tuple_get<3>(actions)["NORMAL_MAP"] = &uses_normal_map;
	tuple_get<3>(actions)["BENT_NORMAL_MAP"] = &uses_bent_normal_map;
	tuple_get<3>(actions)["TANGENT"] = &uses_tangent;
	tuple_get<3>(actions)["BINORMAL"] = &uses_tangent;
	tuple_get<3>(actions)["ANISOTROPY"] = &uses_tangent;
	tuple_get<3>(actions)["ANISOTROPY_FLOW"] = &uses_tangent;

	tuple_get<4>(actions)["MODELVIEW_MATRIX"] = &writes_modelview_or_projection;
	tuple_get<4>(actions)["PROJECTION_MATRIX"] = &writes_modelview_or_projection;
	tuple_get<4>(actions)["VERTEX"] = &uses_vertex;
	tuple_get<4>(actions)["POSITION"] = &uses_position;
	tuple_get<4>(actions)["TANGENT"] = &writes_tangent;
	tuple_get<4>(actions)["BINORMAL"] = &writes_tangent;
	tuple_get<4>(actions)["Z_CLIP_SCALE"] = &uses_z_clip_scale;

	tuple_get<5>(actions)["read"] = Pair<int*, int>(&stencil_flagsi, STENCIL_FLAG_READ);
	tuple_get<5>(actions)["write"] = Pair<int*, int>(&stencil_flagsi, STENCIL_FLAG_WRITE);
	tuple_get<5>(actions)["write_depth_fail"] = Pair<int*, int>(&stencil_flagsi, STENCIL_FLAG_WRITE | STENCIL_FLAG_WRITE_DEPTH_FAIL);
	tuple_get<5>(actions)["compare_less"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_LESS);
	tuple_get<5>(actions)["compare_equal"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_EQUAL);
	tuple_get<5>(actions)["compare_less_or_equal"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_LESS_OR_EQUAL);
	tuple_get<5>(actions)["compare_greater"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_GREATER);
	tuple_get<5>(actions)["compare_not_equal"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_NOT_EQUAL);
	tuple_get<5>(actions)["compare_greater_or_equal"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_GREATER_OR_EQUAL);
	tuple_get<5>(actions)["compare_always"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_ALWAYS);

	tuple_get<7>(actions) = &uniforms;

	ERR_FAIL_NULL(SceneShaderForwardClustered::data);
	MutexLock lock(SceneShaderForwardClustered::shader_mutex);

	Error err = SceneShaderForwardClustered::data->compiler.compile(
		RSE::SHADER_SPATIAL, code, &actions, path, gen_code);
	if (err != OK) {
		if (version.is_valid()) {
			SceneShaderForwardClustered::data->shader.version_free(version);
			version = RID();
		}
		ERR_FAIL_MSG("Spatial shader compilation failed.");
	}

	if (version.is_null()) {
		version = SceneShaderForwardClustered::data->shader.version_create(false);
	}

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
	uses_vertex_time = tuple_get<9>(gen_code);
	uses_fragment_time = tuple_get<8>(gen_code);
	uses_screen_texture_mipmaps = tuple_get<10>(gen_code);
	uses_screen_texture = tuple_get<11>(gen_code);
	uses_depth_texture = tuple_get<12>(gen_code);
	uses_normal_texture = tuple_get<13>(gen_code);
	uses_discard = tuple_get<7>(gen_code);
	uses_blend_alpha = (blend_mode != BLEND_MODE_MIX && blend_mode != BLEND_MODE_DISABLED);
	uses_normal |= uses_normal_map;
	uses_normal |= uses_bent_normal_map;
	uses_tangent |= uses_normal_map;
	uses_tangent |= uses_bent_normal_map;

	if (stencil_referencei != -1) {
		stencil_enabled = true;
		stencil_flags = stencil_flagsi;
		stencil_compare = StencilCompare(stencil_comparei);
		stencil_reference = stencil_referencei;
	}

	pipeline_hash_map.clear_pipelines();

	SceneShaderForwardClustered::data->shader.version_set_code(
		version, tuple_get<6>(gen_code), tuple_get<4>(gen_code),
		tuple_get<5>(gen_code)[ShaderCompiler::STAGE_VERTEX],
		tuple_get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], tuple_get<0>(gen_code));

	ubo_size = tuple_get<3>(gen_code);
	ubo_offsets = tuple_get<2>(gen_code);
	texture_uniforms = tuple_get<1>(gen_code);
	valid = true;
}

RendererRD::MaterialStorage::ShaderData* SceneShaderForwardClustered::_create_shader_func()
{
	MutexLock lock(SceneShaderForwardClustered::shader_mutex);
	ShaderData* shader_data = memnew(ShaderData);
	data->shader_list.add(&shader_data->shader_list_element);
	return shader_data;
}

RendererRD::MaterialStorage::MaterialData* SceneShaderForwardClustered::_create_material_func(
	ShaderData* p_shader)
{
	MaterialData* material_data = memnew(MaterialData);
	material_data->shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

void SceneShaderForwardClustered::initialize(const String& p_defines)
{
	if (!data) {
		data = memnew(Data);
	}
	if (!p_defines.is_empty()) {
		init(p_defines);
	}
}

void SceneShaderForwardClustered::finalize()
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

void SceneShaderForwardClustered::init(const String p_defines)
{
	if (!data) {
		data = memnew(Data);
	}
	data->emulate_point_size = !RD::has_feature(RDC::SUPPORTS_POINT_SIZE);

	{
		Vector<ShaderRD::VariantDefine> shader_versions;
		for (uint32_t ubershader = 0; ubershader < 2; ubershader++) {
			const String base_define = ubershader ? "\n#define UBERSHADER\n" : "";
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_BASE,
				base_define + "\n#define MODE_RENDER_DEPTH\n", true)); // SHADER_VERSION_DEPTH_PASS
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_BASE,
				base_define + "\n#define MODE_RENDER_DEPTH\n#define MODE_DUAL_PARABOLOID\n",
				true)); // SHADER_VERSION_DEPTH_PASS_DP
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_BASE,
				base_define + "\n#define MODE_RENDER_DEPTH\n#define MODE_RENDER_NORMAL_ROUGHNESS\n",
				true)); // SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_ADVANCED,
				base_define + "\n#define MODE_RENDER_DEPTH\n#define "
							  "MODE_RENDER_NORMAL_ROUGHNESS\n#define MODE_RENDER_VOXEL_GI\n",
				false)); // SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_MULTIVIEW,
				base_define + "\n#define USE_MULTIVIEW\n#define MODE_RENDER_DEPTH\n",
				false)); // SHADER_VERSION_DEPTH_PASS_MULTIVIEW
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_MULTIVIEW,
				base_define + "\n#define USE_MULTIVIEW\n#define MODE_RENDER_DEPTH\n#define "
							  "MODE_RENDER_NORMAL_ROUGHNESS\n",
				false)); // SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_ADVANCED_MULTIVIEW,
				base_define + "\n#define USE_MULTIVIEW\n#define MODE_RENDER_DEPTH\n#define "
							  "MODE_RENDER_NORMAL_ROUGHNESS\n#define MODE_RENDER_VOXEL_GI\n",
				false)); // SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_ADVANCED,
				base_define + "\n#define MODE_RENDER_DEPTH\n#define MODE_RENDER_MATERIAL\n",
				false)); // SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_ADVANCED,
				base_define + "\n#define MODE_RENDER_DEPTH\n#define MODE_RENDER_SDF\n",
				false)); // SHADER_VERSION_DEPTH_PASS_WITH_SDF
		}

		Vector<String> color_pass_flags = {
			"\n#define UBERSHADER\n",			  // SHADER_COLOR_PASS_FLAG_UBERSHADER
			"\n#define MODE_SEPARATE_SPECULAR\n", // SHADER_COLOR_PASS_FLAG_SEPARATE_SPECULAR
			"\n#define USE_LIGHTMAP\n",			  // SHADER_COLOR_PASS_FLAG_LIGHTMAP
			"\n#define USE_MULTIVIEW\n",		  // SHADER_COLOR_PASS_FLAG_MULTIVIEW
			"\n#define MOTION_VECTORS\n",		  // SHADER_COLOR_PASS_FLAG_MOTION_VECTORS
		};

		for (int i = 0; i < SHADER_COLOR_PASS_FLAG_COUNT; i++) {
			String version = "";
			for (int j = 0; (1 << j) < SHADER_COLOR_PASS_FLAG_COUNT; j += 1) {
				if ((1 << j) & i) {
					version += color_pass_flags[j];
				}
			}

			// Assign a group based on what features this pass contains.
			ShaderGroup group = SHADER_GROUP_BASE;
			bool advanced_group = (i & SHADER_COLOR_PASS_FLAG_SEPARATE_SPECULAR) ||
								  (i & SHADER_COLOR_PASS_FLAG_LIGHTMAP) ||
								  (i & SHADER_COLOR_PASS_FLAG_MOTION_VECTORS);
			bool multiview_group = i & SHADER_COLOR_PASS_FLAG_MULTIVIEW;
			if (advanced_group && multiview_group) {
				group = SHADER_GROUP_ADVANCED_MULTIVIEW;
			}
			else if (advanced_group) {
				group = SHADER_GROUP_ADVANCED;
			}
			else if (multiview_group) {
				group = SHADER_GROUP_MULTIVIEW;
			}

			shader_versions.push_back(ShaderRD::make_variant_define(group, version, false));
		}

		Vector<uint64_t> dynamic_buffers;
		dynamic_buffers.push_back(
			ShaderRD::encode_dynamic_buffer(RenderForwardClustered::RENDER_PASS_UNIFORM_SET, 2));
		data->shader.initialize(
			shader_versions, p_defines, Vector<RD::PipelineImmutableSampler>(), dynamic_buffers);

		if (RendererCompositorRD::is_xr_enabled()) {
			data->shader.enable_group(SHADER_GROUP_MULTIVIEW);
		}
	}

	RendererRD::MaterialStorage::shader_set_data_request_function(
		RendererRD::MaterialStorage::SHADER_TYPE_3D, _create_shader_funcs);
	RendererRD::MaterialStorage::material_set_data_request_function(
		RendererRD::MaterialStorage::SHADER_TYPE_3D, _create_material_funcs);

	{
		// shader compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		tuple_get<0>(actions)["MODEL_MATRIX"] = "read_model_matrix";
		tuple_get<0>(actions)["MODEL_NORMAL_MATRIX"] = "model_normal_matrix";
		tuple_get<0>(actions)["VIEW_MATRIX"] = "read_view_matrix";
		tuple_get<0>(actions)["INV_VIEW_MATRIX"] = "inv_view_matrix";
		tuple_get<0>(actions)["PROJECTION_MATRIX"] = "projection_matrix";
		tuple_get<0>(actions)["INV_PROJECTION_MATRIX"] = "inv_projection_matrix";
		tuple_get<0>(actions)["MODELVIEW_MATRIX"] = "modelview";
		tuple_get<0>(actions)["MODELVIEW_NORMAL_MATRIX"] = "modelview_normal";
		tuple_get<0>(actions)["MAIN_CAM_INV_VIEW_MATRIX"] = "scene_data.main_cam_inv_view_matrix";

		tuple_get<0>(actions)["VERTEX"] = "vertex";
		tuple_get<0>(actions)["NORMAL"] = "normal_highp";
		tuple_get<0>(actions)["TANGENT"] = "tangent";
		tuple_get<0>(actions)["BINORMAL"] = "binormal";
		tuple_get<0>(actions)["POSITION"] = "position";
		tuple_get<0>(actions)["UV"] = "uv_interp";
		tuple_get<0>(actions)["UV2"] = "uv2_interp";
		tuple_get<0>(actions)["COLOR"] = "color_interp";
		tuple_get<0>(actions)["POINT_SIZE"] = "point_size";
		tuple_get<0>(actions)["INSTANCE_ID"] = "INSTANCE_INDEX";
		tuple_get<0>(actions)["VERTEX_ID"] = "VERTEX_INDEX";
		tuple_get<0>(actions)["Z_CLIP_SCALE"] = "z_clip_scale";

		tuple_get<0>(actions)["ALPHA_SCISSOR_THRESHOLD"] = "alpha_scissor_threshold";
		tuple_get<0>(actions)["ALPHA_HASH_SCALE"] = "alpha_hash_scale";
		tuple_get<0>(actions)["ALPHA_ANTIALIASING_EDGE"] = "alpha_antialiasing_edge";
		tuple_get<0>(actions)["ALPHA_TEXTURE_COORDINATE"] = "alpha_texture_coordinate";

		// builtins

		tuple_get<0>(actions)["TIME"] = "global_time";
		tuple_get<0>(actions)["EXPOSURE"] =
			"(1.0 / scene_data_block.data.emissive_exposure_normalization)";
		tuple_get<0>(actions)["PI"] = String::num(Math::PI);
		tuple_get<0>(actions)["TAU"] = String::num(Math::TAU);
		tuple_get<0>(actions)["E"] = String::num(Math::E);
		tuple_get<0>(actions)["OUTPUT_IS_SRGB"] = "SHADER_IS_SRGB";
		tuple_get<0>(actions)["CLIP_SPACE_FAR"] = "SHADER_SPACE_FAR";
		tuple_get<0>(actions)["IN_SHADOW_PASS"] =
			"bool(scene_data_block.data.flags & SCENE_DATA_FLAGS_IN_SHADOW_PASS)";
		tuple_get<0>(actions)["VIEWPORT_SIZE"] = "read_viewport_size";

		tuple_get<0>(actions)["FRAGCOORD"] = "gl_FragCoord";
		tuple_get<0>(actions)["FRONT_FACING"] = "gl_FrontFacing";
		tuple_get<0>(actions)["NORMAL_MAP"] = "normal_map";
		tuple_get<0>(actions)["NORMAL_MAP_DEPTH"] = "normal_map_depth";
		tuple_get<0>(actions)["BENT_NORMAL_MAP"] = "bent_normal_map";
		tuple_get<0>(actions)["ALBEDO"] = "albedo_highp";
		tuple_get<0>(actions)["ALPHA"] = "alpha_highp";
		tuple_get<0>(actions)["PREMUL_ALPHA_FACTOR"] = "premul_alpha";
		tuple_get<0>(actions)["METALLIC"] = "metallic_highp";
		tuple_get<0>(actions)["SPECULAR"] = "specular";
		tuple_get<0>(actions)["ROUGHNESS"] = "roughness_highp";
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
		tuple_get<0>(actions)["POINT_COORD"] = "point_coord";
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

		tuple_get<0>(actions)["NODE_POSITION_WORLD"] = "read_model_matrix[3].xyz";
		tuple_get<0>(actions)["CAMERA_POSITION_WORLD"] = "inv_view_matrix[3].xyz";
		tuple_get<0>(actions)["CAMERA_DIRECTION_WORLD"] = "inv_view_matrix[2].xyz";
		tuple_get<0>(actions)["CAMERA_VISIBLE_LAYERS"] = "scene_data.camera_visible_layers";
		tuple_get<0>(actions)["NODE_POSITION_VIEW"] = "(read_view_matrix * read_model_matrix)[3].xyz";

		tuple_get<0>(actions)["IS_MULTIVIEW"] = "OUTPUT_IS_MULTIVIEW";
		tuple_get<0>(actions)["VIEW_INDEX"] = "ViewIndex";
		tuple_get<0>(actions)["VIEW_MONO_LEFT"] = "0";
		tuple_get<0>(actions)["VIEW_RIGHT"] = "1";
		tuple_get<0>(actions)["EYE_OFFSET"] = "eye_offset";

		// for light
		tuple_get<0>(actions)["VIEW"] = "view_highp";
		tuple_get<0>(actions)["SPECULAR_AMOUNT"] = "specular_amount_highp";
		tuple_get<0>(actions)["LIGHT_COLOR"] = "light_color_highp";
		tuple_get<0>(actions)["LIGHT_IS_DIRECTIONAL"] = "is_directional";
		tuple_get<0>(actions)["LIGHT_IS_AREA"] = "is_area";
		tuple_get<0>(actions)["LIGHT_AREA_DIFFUSE_MULTIPLIER"] = "area_diffuse";
		tuple_get<0>(actions)["LIGHT_AREA_SPECULAR_MULTIPLIER"] = "area_specular";
		tuple_get<0>(actions)["LIGHT"] = "light_highp";
		tuple_get<0>(actions)["ATTENUATION"] = "attenuation_highp";
		tuple_get<0>(actions)["DIFFUSE_LIGHT"] = "diffuse_light_highp";
		tuple_get<0>(actions)["SPECULAR_LIGHT"] = "specular_light_highp";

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
		tuple_get<2>(actions)["PREMUL_ALPHA_FACTOR"] = "#define PREMUL_ALPHA_USED\n";

		tuple_get<2>(actions)["SSS_STRENGTH"] = "#define ENABLE_SSS\n";
		tuple_get<2>(actions)["SSS_TRANSMITTANCE_DEPTH"] = "#define ENABLE_TRANSMITTANCE\n";
		tuple_get<2>(actions)["BACKLIGHT"] = "#define LIGHT_BACKLIGHT_USED\n";
		tuple_get<2>(actions)["SCREEN_UV"] = "#define SCREEN_UV_USED\n";

		tuple_get<2>(actions)["FOG"] = "#define CUSTOM_FOG_USED\n";
		tuple_get<2>(actions)["RADIANCE"] = "#define CUSTOM_RADIANCE_USED\n";
		tuple_get<2>(actions)["IRRADIANCE"] = "#define CUSTOM_IRRADIANCE_USED\n";

		tuple_get<2>(actions)["MODEL_MATRIX"] = "#define MODEL_MATRIX_USED\n";

		tuple_get<2>(actions)["POINT_SIZE"] = "#define POINT_SIZE_USED\n";
		tuple_get<2>(actions)["POINT_COORD"] = "#define POINT_COORD_USED\n";

		tuple_get<1>(actions)["skip_vertex_transform"] = "#define SKIP_TRANSFORM_USED\n";
		tuple_get<1>(actions)["world_vertex_coords"] = "#define VERTEX_WORLD_COORDS_USED\n";
		tuple_get<1>(actions)["ensure_correct_normals"] = "#define ENSURE_CORRECT_NORMALS\n";
		tuple_get<1>(actions)["cull_front"] = "#define DO_SIDE_CHECK\n";
		tuple_get<1>(actions)["cull_disabled"] = "#define DO_SIDE_CHECK\n";
		tuple_get<1>(actions)["particle_trails"] = "#define USE_PARTICLE_TRAILS\n";
		tuple_get<1>(actions)["depth_prepass_alpha"] = "#define USE_OPAQUE_PREPASS\n";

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

		tuple_get<1>(actions)["debug_shadow_splits"] = "#define DEBUG_DRAW_PSSM_SPLITS\n";
		tuple_get<1>(actions)["fog_disabled"] = "#define FOG_DISABLED\n";

		tuple_get<1>(actions)["specular_occlusion_disabled"] =
			"#define SPECULAR_OCCLUSION_DISABLED\n";

		tuple_get<6>(actions) = 1;
		tuple_get<7>(actions) = RenderForwardClustered::MATERIAL_UNIFORM_SET;
		tuple_get<8>(actions) = "material.";
		tuple_get<11>(actions) = 15;

		tuple_get<4>(actions) = ShaderLanguage::FILTER_LINEAR_MIPMAP;
		tuple_get<5>(actions) = ShaderLanguage::REPEAT_ENABLE;
		tuple_get<9>(actions) = "global_shader_uniforms.data";
		tuple_get<10>(actions) =
			"instances.data[instance_index_interp].instance_uniforms_ofs";

		tuple_get<13>(actions) = true;

		data->compiler.initialize(actions);
	}

	{
		// default material and shader
		data->default_shader = RendererRD::MaterialStorage::shader_allocate();
		RendererRD::MaterialStorage::shader_initialize(data->default_shader);
		RendererRD::MaterialStorage::shader_set_code(data->default_shader, R"(
// Default 3D material shader (Forward+).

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
		data->default_material = RendererRD::MaterialStorage::material_allocate();
		RendererRD::MaterialStorage::material_initialize(data->default_material);
		RendererRD::MaterialStorage::material_set_shader(data->default_material, data->default_shader);

		MaterialData* md = static_cast<MaterialData*>(RendererRD::MaterialStorage::material_get_data(
			data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		data->default_shader_rd =
			md->shader_data->get_shader_variant(PIPELINE_VERSION_COLOR_PASS, 0, false);

		data->default_material_shader_ptr = md->shader_data;
		data->default_material_uniform_set = md->uniform_set;
	}

	{
		data->overdraw_material_shader = RendererRD::MaterialStorage::shader_allocate();
		RendererRD::MaterialStorage::shader_initialize(data->overdraw_material_shader);
		// Use relatively low opacity so that more "layers" of overlapping objects can be
		// distinguished.
		RendererRD::MaterialStorage::shader_set_code(data->overdraw_material_shader, R"(
// 3D editor Overdraw debug draw mode shader (Forward+).

shader_type spatial;

render_mode blend_add, unshaded, fog_disabled;

void fragment() {
	ALBEDO = vec3(0.4, 0.8, 0.8);
	ALPHA = 0.1;
}
)");
		data->overdraw_material = RendererRD::MaterialStorage::material_allocate();
		RendererRD::MaterialStorage::material_initialize(data->overdraw_material);
		RendererRD::MaterialStorage::material_set_shader(data->overdraw_material, data->overdraw_material_shader);

		MaterialData* md = static_cast<MaterialData*>(RendererRD::MaterialStorage::material_get_data(
			data->overdraw_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		data->overdraw_material_shader_ptr = md->shader_data;
		data->overdraw_material_uniform_set = md->uniform_set;
	}

	{
		data->debug_shadow_splits_material_shader = RendererRD::MaterialStorage::shader_allocate();
		RendererRD::MaterialStorage::shader_initialize(data->debug_shadow_splits_material_shader);
		RendererRD::MaterialStorage::shader_set_code(data->debug_shadow_splits_material_shader, R"(
// 3D debug shadow splits mode shader (Forward+).

shader_type spatial;

render_mode debug_shadow_splits, fog_disabled;

void fragment() {
	ALBEDO = vec3(1.0, 1.0, 1.0);
}
)");
		data->debug_shadow_splits_material = RendererRD::MaterialStorage::material_allocate();
		RendererRD::MaterialStorage::material_initialize(data->debug_shadow_splits_material);
		RendererRD::MaterialStorage::material_set_shader(
			data->debug_shadow_splits_material, data->debug_shadow_splits_material_shader);

		MaterialData* md = static_cast<MaterialData*>(RendererRD::MaterialStorage::material_get_data(
			data->debug_shadow_splits_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		data->debug_shadow_splits_material_shader_ptr = md->shader_data;
		data->debug_shadow_splits_material_uniform_set = md->uniform_set;
	}

	{
		data->default_vec4_xform_buffer = RD::storage_buffer_create(256);
		Vector<RD::Uniform> uniforms;
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		u.append_id(data->default_vec4_xform_buffer);
		u.binding = 0;
		uniforms.push_back(u);

		data->default_vec4_xform_uniform_set = RD::uniform_set_create(
			uniforms, data->default_shader_rd, RenderForwardClustered::TRANSFORMS_UNIFORM_SET);
	}

	{
		RDC::SamplerState sampler;
		sampler.mag_filter = RDC::SAMPLER_FILTER_LINEAR;
		sampler.min_filter = RDC::SAMPLER_FILTER_LINEAR;
		sampler.enable_compare = true;
		sampler.compare_op = RDC::COMPARE_OP_GREATER;
		data->shadow_sampler = RD::sampler_create(sampler);
	}
}

void SceneShaderForwardClustered::enable_multiview_shader_group()
{
	data->shader.enable_group(SHADER_GROUP_MULTIVIEW);
}

void SceneShaderForwardClustered::enable_advanced_shader_group(bool p_needs_multiview)
{
	if (p_needs_multiview || RendererCompositorRD::is_xr_enabled()) {
		data->shader.enable_group(SHADER_GROUP_ADVANCED_MULTIVIEW);
	}
	data->shader.enable_group(SHADER_GROUP_ADVANCED);
}

bool SceneShaderForwardClustered::is_multiview_shader_group_enabled()
{
	return data->shader.is_group_enabled(SHADER_GROUP_MULTIVIEW);
}

bool SceneShaderForwardClustered::is_advanced_shader_group_enabled(bool p_multiview)
{
	if (p_multiview) {
		return data->shader.is_group_enabled(SHADER_GROUP_ADVANCED_MULTIVIEW);
	}
	else {
		return data->shader.is_group_enabled(SHADER_GROUP_ADVANCED);
	}
}

uint32_t SceneShaderForwardClustered::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	MutexLock lock(SceneShaderForwardClustered::shader_mutex);
	return data->pipeline_compilations[p_source];
}

RID SceneShaderForwardClustered::get_default_shader_rd(bool p_is_multiview)
{
	RID& shader_rd = p_is_multiview ? data->default_multiview_shader_rd : data->default_shader_rd;

	if (shader_rd.is_null()) {
		ERR_FAIL_COND_V(!data->default_material.is_valid(), RID());

		uint32_t flags = 0;
		if (p_is_multiview) {
			flags |= SHADER_COLOR_PASS_FLAG_MULTIVIEW;
		}

		MaterialData* md = static_cast<MaterialData*>(RendererRD::MaterialStorage::material_get_data(
			data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		shader_rd = md->shader_data->get_shader_variant(PIPELINE_VERSION_COLOR_PASS, flags, false);
	}

	return shader_rd;
}

void RendererSceneRenderImplementation::SceneShaderForwardClustered::set_default_specialization(
	const RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderSpecialization&
		p_specialization)
{
	if (!data) {
		return;
	}
	data->default_specialization = p_specialization;
	for (SelfList<ShaderData>* E = data->shader_list.first(); E; E = E->next()) {
		E->self()->pipeline_hash_map.clear_pipelines();
	}
}
#ifdef PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION
#undef PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION
#endif

