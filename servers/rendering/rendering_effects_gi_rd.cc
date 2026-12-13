/**************************************************************************/
/*  rendering_effects_gi_rd.cpp                                           */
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

void FramebufferCacheRD::_invalidate(Cache* p_cache)
{
	if (!data) {
		return;
	}

	if (p_cache->prev) {
		p_cache->prev->next = p_cache->next;
	}
	else {
		// At beginning of table
		uint32_t table_idx = p_cache->hash % HASH_TABLE_SIZE;
		data->second.first[table_idx] = p_cache->next;
	}

	if (p_cache->next) {
		p_cache->next->prev = p_cache->prev;
	}

	data->first.free(p_cache);
	data->second.second--;
}

void FramebufferCacheRD::_framebuffer_invalidation_callback(void* p_userdata)
{
	_invalidate(reinterpret_cast<Cache*>(p_userdata));
}

void FramebufferCacheRD::initialize()
{
	ERR_FAIL_COND(data != nullptr);
	data = memnew(Data);
}

void FramebufferCacheRD::finalize()
{
	if (!data) {
		return;
	}
	if (data->second.second > 0) {
		ERR_PRINT("At exit: " + itos(data->second.second) +
				  " framebuffer cache instance(s) still in use.");
	}
	memdelete(data);
	data = nullptr;
}

RID PipelineCacheRD::_generate_version(RD::VertexFormatID p_vertex_format_id,
	RD::FramebufferFormatID p_framebuffer_format_id, bool p_wireframe, uint32_t p_render_pass,
	uint32_t p_bool_specializations)
{
	RDC::PipelineMultisampleState multisample_state_version = multisample_state;
	std::get<0>(multisample_state_version) =
		RD::framebuffer_format_get_texture_samples(p_framebuffer_format_id, p_render_pass);

	bool wireframe = p_wireframe;

	RDC::PipelineRasterizationState raster_state_version = rasterization_state;
	raster_state_version.wireframe = wireframe;

	Vector<RDC::PipelineSpecializationConstant> specialization_constants =
		base_specialization_constants;

	uint32_t bool_index = 0;
	uint32_t bool_specializations = p_bool_specializations;
	while (bool_specializations) {
		RDC::PipelineSpecializationConstant sc;
		sc.bool_value = bool(bool_specializations & (1 << bool_index));
		sc.constant_id = bool_index;
		sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_BOOL;
		specialization_constants.push_back(sc);
		bool_specializations &= ~(1 << bool_index);
		bool_index++;
	}

	RID pipeline = RD::render_pipeline_create(shader, p_framebuffer_format_id, p_vertex_format_id,
		render_primitive, raster_state_version, multisample_state_version, depth_stencil_state,
		blend_state, dynamic_state_flags, p_render_pass, specialization_constants);
	ERR_FAIL_COND_V(pipeline.is_null(), RID());
	versions.push_back(Version(p_vertex_format_id, p_framebuffer_format_id, p_render_pass, wireframe, p_bool_specializations, pipeline));
	return pipeline;
}

void PipelineCacheRD::_clear()
{
	for (uint32_t i = 0; i < versions.size(); i++) {
		if (RD::render_pipeline_is_valid(std::get<5>(versions[i]))) {
			RD::free_rid(std::get<5>(versions[i]));
		}
	}
	versions.clear();
}

void PipelineCacheRD::setup(RID p_shader, RDC::RenderPrimitive p_primitive,
	const RDC::PipelineRasterizationState& p_rasterization_state,
	RDC::PipelineMultisampleState p_multisample,
	const RDC::PipelineDepthStencilState& p_depth_stencil_state,
	const RDC::PipelineColorBlendState& p_blend_state, int p_dynamic_state_flags,
	const Vector<RDC::PipelineSpecializationConstant>& p_base_specialization_constants)
{
	ERR_FAIL_COND(p_shader.is_null());
	_clear();
	shader = p_shader;
	render_primitive = p_primitive;
	rasterization_state = p_rasterization_state;
	multisample_state = p_multisample;
	depth_stencil_state = p_depth_stencil_state;
	blend_state = p_blend_state;
	dynamic_state_flags = p_dynamic_state_flags;
	base_specialization_constants = p_base_specialization_constants;
}

void PipelineCacheRD::update_specialization_constants(
	const Vector<RDC::PipelineSpecializationConstant>& p_base_specialization_constants)
{
	base_specialization_constants = p_base_specialization_constants;
	_clear();
}

void PipelineCacheRD::update_shader(RID p_shader)
{
	ERR_FAIL_COND(p_shader.is_null());
	_clear();
	setup(p_shader, render_primitive, rasterization_state, multisample_state, depth_stencil_state,
		blend_state, dynamic_state_flags);
}

void PipelineCacheRD::clear()
{
	_clear();
	shader = RID(); // clear shader
}

PipelineCacheRD::PipelineCacheRD() = default;

PipelineCacheRD::~PipelineCacheRD() { _clear(); }

void UniformSetCacheRD::_invalidate(Cache* p_cache)
{
	if (!data) {
		return;
	}

	if (p_cache->prev) {
		p_cache->prev->next = p_cache->next;
	}
	else {
		// At beginning of table
		uint32_t table_idx = p_cache->hash % HASH_TABLE_SIZE;
		data->second.first[table_idx] = p_cache->next;
	}

	if (p_cache->next) {
		p_cache->next->prev = p_cache->prev;
	}

	data->first.free(p_cache);
	data->second.second--;
}

void UniformSetCacheRD::_uniform_set_invalidation_callback(void* p_userdata)
{
	_invalidate(reinterpret_cast<Cache*>(p_userdata));
}

void UniformSetCacheRD::initialize()
{
	ERR_FAIL_COND(data != nullptr);
	data = memnew(Data);
}

void UniformSetCacheRD::finalize()
{
	if (!data) {
		return;
	}
	if (data->second.second > 0) {
		ERR_PRINT("At exit: " + itos(data->second.second) +
				  " uniform set cache instance(s) still in use.");
	}
	memdelete(data);
	data = nullptr;
}

using namespace RendererRD;

#define RB_SCOPE_SKY SNAME("sky_buffers")
#define RB_HALF_TEXTURE SNAME("half_texture")
#define RB_QUARTER_TEXTURE SNAME("quarter_texture")



static _FORCE_INLINE_ void store_transform_3x3(const Basis& p_basis, float* p_array)
{
	p_array[0] = p_basis.rows[0][0];
	p_array[1] = p_basis.rows[1][0];
	p_array[2] = p_basis.rows[2][0];
	p_array[3] = 0;
	p_array[4] = p_basis.rows[0][1];
	p_array[5] = p_basis.rows[1][1];
	p_array[6] = p_basis.rows[2][1];
	p_array[7] = 0;
	p_array[8] = p_basis.rows[0][2];
	p_array[9] = p_basis.rows[1][2];
	p_array[10] = p_basis.rows[2][2];
	p_array[11] = 0;
}

void SkyRD::_render_sky(RD::DrawListID p_list, float p_time, RID p_fb, PipelineCacheRD* p_pipeline,
	RID p_uniform_set, RID p_texture_set, const Projection& p_projection,
	const Basis& p_orientation, const Vector3& p_position, float p_luminance_multiplier,
	float p_brightness_multiplier, float p_border_size)
{
	SkyPushConstant sky_push_constant;

	memset(&sky_push_constant, 0, sizeof(SkyPushConstant));

	// We only need key components of our projection matrix
	sky_push_constant.projection[0] = p_projection.columns[2][0];
	sky_push_constant.projection[1] = p_projection.columns[0][0];
	sky_push_constant.projection[2] = p_projection.columns[2][1];
	sky_push_constant.projection[3] = p_projection.columns[1][1];

	sky_push_constant.position[0] = p_position.x;
	sky_push_constant.position[1] = p_position.y;
	sky_push_constant.position[2] = p_position.z;
	sky_push_constant.time = p_time;
	sky_push_constant.border_size[0] = p_border_size;
	sky_push_constant.border_size[1] = 1.0f - p_border_size * 2.0;
	sky_push_constant.luminance_multiplier = p_luminance_multiplier;
	sky_push_constant.brightness_multiplier = p_brightness_multiplier;
	store_transform_3x3(p_orientation, sky_push_constant.orientation);

	RenderingDevice::FramebufferFormatID fb_format = RD::framebuffer_get_format(p_fb);

	RD::DrawListID draw_list = p_list;

	RD::draw_list_bind_render_pipeline(
		draw_list, p_pipeline->get_render_pipeline(
					   RDC::INVALID_ID, fb_format, false, RD::draw_list_get_current_pass()));

	// Update uniform sets.
	{
		RD::draw_list_bind_uniform_set(draw_list, sky_scene_state_uniform_set, SKY_SET_UNIFORMS);
		if (p_uniform_set.is_valid() &&
			RD::uniform_set_is_valid(p_uniform_set)) { // Material may not have a uniform set.
			RD::draw_list_bind_uniform_set(draw_list, p_uniform_set, SKY_SET_MATERIAL);
		}
		RD::draw_list_bind_uniform_set(draw_list, p_texture_set, SKY_SET_TEXTURES);
		// Fog uniform set can be invalidated before drawing, so validate at draw time
		if (sky_scene_state_fog_uniform_set.is_valid() &&
			RD::uniform_set_is_valid(sky_scene_state_fog_uniform_set)) {
			RD::draw_list_bind_uniform_set(draw_list, sky_scene_state_fog_uniform_set, SKY_SET_FOG);
		}
		else {
			RD::draw_list_bind_uniform_set(
				draw_list, sky_scene_state_default_fog_uniform_set, SKY_SET_FOG);
		}
	}

	RD::draw_list_set_push_constant(draw_list, &sky_push_constant, sizeof(SkyPushConstant));

	RD::draw_list_draw(draw_list, false, 1u, 3u);
}

void SkyRD::ReflectionData::clear_reflection_data()
{
	layers.clear();
	radiance_base_octmap = RID();
	if (downsampled_radiance_octmap.is_valid()) {
		RD::free_rid(downsampled_radiance_octmap);
	}
	downsampled_radiance_octmap = RID();
	coefficient_buffer = RID();
}

void SkyRD::Sky::free_radiance()
{
	if (radiance.is_valid()) {
		RD::free_rid(radiance);
		radiance = RID();
	}
	if (radiance_first_layer_slice.is_valid()) {
		if (RD::texture_is_valid(radiance_first_layer_slice)) {
			RD::free_rid(radiance_first_layer_slice);
		}
		radiance_first_layer_slice = RID();
	}
}

void SkyRD::Sky::free()
{
	free_radiance();
	reflection.clear_reflection_data();

	if (uniform_buffer.is_valid()) {
		RD::free_rid(uniform_buffer);
		uniform_buffer = RID();
	}

	if (material.is_valid()) {
		material = RID();
	}
}

RID SkyRD::Sky::get_textures(SkyTextureSetVersion p_version, RID p_default_shader_rd,
	bool p_is_multiview, Ref<RenderSceneBuffersRD> p_render_buffers)
{
	thread_local LocalVector<RD::Uniform> uniforms;
	uniforms.clear();

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 0;
		if (radiance.is_valid() && p_version <= SKY_TEXTURE_SET_QUARTER_RES) {
			u.append_id(
				radiance_first_layer_slice.is_valid() ? radiance_first_layer_slice : radiance);
		}
		else {
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK));
		}
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 1; // half res
		if (p_version >= SKY_TEXTURE_SET_OCTMAP) {
			if (reflection.layers.size() && reflection.layers[0].size() >= 2 &&
				reflection.layers[0][1].second.is_valid() &&
				p_version != SKY_TEXTURE_SET_OCTMAP_HALF_RES) {
				u.append_id(reflection.layers[0][1].second);
			}
			else {
				u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK));
			}
		}
		else {
			RID half_texture = p_render_buffers->has_texture(RB_SCOPE_SKY, RB_HALF_TEXTURE)
								   ? p_render_buffers->get_texture(RB_SCOPE_SKY, RB_HALF_TEXTURE)
								   : RID();
			if (half_texture.is_valid() && p_version != SKY_TEXTURE_SET_HALF_RES) {
				u.append_id(half_texture);
			}
			else {
				u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
					p_is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE));
			}
		}
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 2; // quarter res
		if (p_version >= SKY_TEXTURE_SET_OCTMAP) {
			if (reflection.layers.size() && reflection.layers[0].size() >= 3 &&
				reflection.layers[0][2].second.is_valid() &&
				p_version != SKY_TEXTURE_SET_OCTMAP_QUARTER_RES) {
				u.append_id(reflection.layers[0][2].second);
			}
			else {
				u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK));
			}
		}
		else {
			RID quarter_texture =
				p_render_buffers->has_texture(RB_SCOPE_SKY, RB_QUARTER_TEXTURE)
					? p_render_buffers->get_texture(RB_SCOPE_SKY, RB_QUARTER_TEXTURE)
					: RID();
			if (quarter_texture.is_valid() && p_version != SKY_TEXTURE_SET_QUARTER_RES) {
				u.append_id(quarter_texture);
			}
			else {
				u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
					p_is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE));
			}
		}
		uniforms.push_back(u);
	}

	return UniformSetCacheRD::get_cache_vec(p_default_shader_rd, SKY_SET_TEXTURES, uniforms);
}

bool SkyRD::Sky::set_radiance_size(int p_radiance_size)
{
	ERR_FAIL_COND_V(p_radiance_size < 32 || p_radiance_size > 2048, false);
	if (radiance_size == p_radiance_size) {
		return false;
	}
	radiance_size = p_radiance_size;

	if (mode == RSE::SKY_MODE_REALTIME && radiance_size != REAL_TIME_SIZE) {
		WARN_PRINT(vformat("Realtime Skies can only use a radiance size of %d. Radiance size will "
						   "be set to %d internally.",
			REAL_TIME_SIZE, REAL_TIME_SIZE));
		radiance_size = REAL_TIME_SIZE;
	}

	free_radiance();
	reflection.clear_reflection_data();

	return true;
}

int SkyRD::Sky::get_radiance_size() const { return radiance_size; }

bool SkyRD::Sky::set_mode(RSE::SkyMode p_mode)
{
	if (mode == p_mode) {
		return false;
	}

	mode = p_mode;

	if (mode == RSE::SKY_MODE_REALTIME && radiance_size != REAL_TIME_SIZE) {
		WARN_PRINT(vformat("Realtime Skies can only use a radiance size of %d. Radiance size will "
						   "be set to %d internally.",
			REAL_TIME_SIZE, REAL_TIME_SIZE));
		set_radiance_size(REAL_TIME_SIZE);
	}

	free_radiance();
	reflection.clear_reflection_data();

	return true;
}

bool SkyRD::Sky::set_material(RID p_material)
{
	if (material == p_material) {
		return false;
	}

	material = p_material;
	return true;
}

Ref<Image> SkyRD::Sky::bake_panorama(float p_energy, int p_roughness_layers, const Size2i& p_size)
{
	if (radiance.is_valid()) {
		ERR_FAIL_COND_V(!RendererRD::CopyEffects::is_initialized(), Ref<Image>());

		RDC::TextureFormat tf;
		tf.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT; // Could be RGBA16
		tf.width = p_size.width;
		tf.height = p_size.height;
		tf.usage_bits = RDC::TEXTURE_USAGE_STORAGE_BIT | RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT;

		RID rad_tex = RD::texture_create(tf, RDD::TextureView());
		RendererRD::CopyEffects::copy_octmap_to_panorama(radiance, rad_tex, p_size,
			p_roughness_layers, reflection.layers.size() > 1,
			Size2(uv_border_size, 1.0f - uv_border_size * 2.0));
		Vector<uint8_t> data = RD::texture_get_data(rad_tex, 0);
		RD::free_rid(rad_tex);

		Ref<Image> img =
			Image::create_from_data(p_size.width, p_size.height, false, Image::FORMAT_RGBAF, data);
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

	return Ref<Image>();
}

RendererRD::MaterialStorage::ShaderData* SkyRD::_create_sky_shader_func()
{
	MaterialStorage::ShaderData* shader_data = memnew(MaterialStorage::ShaderData(MaterialStorage::SHADER_TYPE_SKY));
	return shader_data;
}

RendererRD::MaterialStorage::ShaderData* SkyRD::_create_sky_shader_funcs()
{
	return RendererSceneRenderRD::data->sky._create_sky_shader_func();
}

RendererRD::MaterialStorage::MaterialData* SkyRD::_create_sky_material_func(SkyShaderData* p_shader)
{
	SkyMaterialData* material_data = memnew(SkyMaterialData);
	material_data->shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

RendererRD::MaterialStorage::MaterialData* SkyRD::_create_sky_material_funcs(
	RendererRD::MaterialStorage::ShaderData* p_shader)
{
	return RendererSceneRenderRD::data->sky._create_sky_material_func(
		static_cast<SkyShaderData*>(p_shader));
}

RID SkyRD::sky_scene_state_get_fog_only_texture_uniform_set(
	RID p_default_shader_rd, bool p_is_multiview)
{
	RID& uniform_set_rid =
		p_is_multiview ? sky_scene_state_fog_only_texture_multiview_uniform_set : sky_scene_state_fog_only_texture_uniform_set;

	if (uniform_set_rid.is_null()) {
		Vector<RD::Uniform> uniforms;
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			u.binding = 0;
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK));
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			u.binding = 1;
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				p_is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE
							   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE));
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			u.binding = 2;
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				p_is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE
							   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE));
			uniforms.push_back(u);
		}

		uniform_set_rid = RD::uniform_set_create(uniforms, p_default_shader_rd, SKY_SET_TEXTURES);
	}

	return uniform_set_rid;
}

void SkyRD::set_texture_format(RDC::DataFormat p_texture_format)
{
	texture_format = p_texture_format;
}

SkyRD::~SkyRD()
{
	// cleanup anything created in init...
	if (sky_shader_default_material.is_valid()) {
		SkyMaterialData* md = static_cast<SkyMaterialData*>(MaterialStorage::material_get_data(
			sky_shader_default_material, RendererRD::MaterialStorage::SHADER_TYPE_SKY));
		if (md && md->shader_data && md->shader_data->version.is_valid()) {
			for (int i = 0; i < SKY_VERSION_MAX; i++) {
				md->shader_data->pipelines[i].clear();
			}
			sky_shader.version_free(md->shader_data->version);
			md->shader_data->version = RID();
		}
		MaterialStorage::material_free(sky_shader_default_material);
		sky_shader_default_material = RID();
	}
	if (sky_shader_default_shader.is_valid()) {
		MaterialStorage::shader_free(sky_shader_default_shader);
		sky_shader_default_shader = RID();
	}
	if (sky_scene_state_directional_light_buffer.is_valid()) {
		RD::free_rid(sky_scene_state_directional_light_buffer);
	}
	if (sky_scene_state_uniform_buffer.is_valid()) {
		RD::free_rid(sky_scene_state_uniform_buffer);
	}
	if (sky_scene_state_directional_lights) {
		memdelete_arr(sky_scene_state_directional_lights);
	}
	if (sky_scene_state_last_frame_directional_lights) {
		memdelete_arr(sky_scene_state_last_frame_directional_lights);
	}
	if (sky_scene_state_fog_material.is_valid()) {
		MaterialStorage::material_free(sky_scene_state_fog_material);
	}
	if (sky_scene_state_fog_shader.is_valid()) {
		MaterialStorage::shader_free(sky_scene_state_fog_shader);
	}

	if (RD::uniform_set_is_valid(sky_scene_state_uniform_set)) {
		RD::free_rid(sky_scene_state_uniform_set);
	}

	if (RD::uniform_set_is_valid(sky_scene_state_default_fog_uniform_set)) {
		RD::free_rid(sky_scene_state_default_fog_uniform_set);
	}

	if (sky_scene_state_fog_only_texture_uniform_set.is_valid() &&
		RD::uniform_set_is_valid(sky_scene_state_fog_only_texture_uniform_set)) {
		RD::free_rid(sky_scene_state_fog_only_texture_uniform_set);
	}

	if (sky_scene_state_fog_only_texture_multiview_uniform_set.is_valid() &&
		RD::uniform_set_is_valid(sky_scene_state_fog_only_texture_multiview_uniform_set)) {
		RD::free_rid(sky_scene_state_fog_only_texture_multiview_uniform_set);
	}
}

void SkyRD::setup_sky(const RenderDataRD* p_render_data, const Size2i p_screen_size)
{
	ERR_FAIL_COND(p_render_data->environment.is_null());

	ERR_FAIL_COND(p_render_data->render_buffers.is_null());

	// make sure we support our view count
	ERR_FAIL_COND(p_render_data->scene_data->view_count == 0);
	ERR_FAIL_COND(p_render_data->scene_data->view_count > RendererSceneRender::MAX_RENDER_VIEWS);

	SkyMaterialData* material_data = _get_sky_material_data(p_render_data->environment);
	ERR_FAIL_NULL(material_data);

	SkyShaderData* shader_data = material_data->shader_data;
	ERR_FAIL_NULL(shader_data);

	material_data->set_as_used();

	Sky* sky = get_sky(RendererSceneRender::environment_get_sky(p_render_data->environment));
	if (sky) {
		// Save our screen size; our buffers will already have been cleared.
		sky->screen_size.x = p_screen_size.x < 4 ? 4 : p_screen_size.x;
		sky->screen_size.y = p_screen_size.y < 4 ? 4 : p_screen_size.y;

		RSE::SkyMode sky_mode = sky->mode;

		if (sky_mode == RSE::SKY_MODE_AUTOMATIC) {
			bool sun_scatter_enabled =
				RendererSceneRender::environment_get_fog_enabled(p_render_data->environment) &&
				RendererSceneRender::environment_get_fog_sun_scatter(p_render_data->environment) >
					0.001;

			if ((shader_data->uses_time || shader_data->uses_position) &&
				sky->radiance_size == Sky::REAL_TIME_SIZE) {
				sky_mode = RSE::SKY_MODE_REALTIME;
			}
			else if (shader_data->uses_light || sun_scatter_enabled ||
					   shader_data->ubo_size > 0) {
				sky_mode = RSE::SKY_MODE_INCREMENTAL;
			}
			else {
				sky_mode = RSE::SKY_MODE_QUALITY;
			}

			if (sky_mode != sky->internal_mode) {
				sky->internal_mode = sky_mode;

				sky->free_radiance();
				sky->reflection.clear_reflection_data();
			}
		}
		else {
			sky->internal_mode = sky_mode;
		}

		// Trigger updating radiance buffers.
		if (sky->radiance.is_null()) {
			invalidate_sky(sky);
			update_dirty_skys();
		}

		if (shader_data->uses_time && p_render_data->scene_data->time - sky->prev_time > 0.00001) {
			sky->prev_time = p_render_data->scene_data->time;
			sky->reflection.dirty = true;
			Renderer::redraw_request();
		}

		if (RendererSceneRender::environment_get_fog_aerial_perspective(
				p_render_data->environment) != sky->prev_fog_aerial_perspective) {
			sky->prev_fog_aerial_perspective =
				RendererSceneRender::environment_get_fog_aerial_perspective(
					p_render_data->environment);
			sky->reflection.dirty = true;
			Renderer::redraw_request();
		}

		if (RendererSceneRender::environment_get_fog_light_color(p_render_data->environment) !=
			sky->prev_fog_light_color) {
			sky->prev_fog_light_color =
				RendererSceneRender::environment_get_fog_light_color(p_render_data->environment);
			sky->reflection.dirty = true;
			Renderer::redraw_request();
		}

		if (RendererSceneRender::environment_get_fog_sun_scatter(p_render_data->environment) !=
			sky->prev_fog_sun_scatter) {
			sky->prev_fog_sun_scatter =
				RendererSceneRender::environment_get_fog_sun_scatter(p_render_data->environment);
			sky->reflection.dirty = true;
			Renderer::redraw_request();
		}

		if (RendererSceneRender::environment_get_fog_enabled(p_render_data->environment) !=
			sky->prev_fog_enabled) {
			sky->prev_fog_enabled =
				RendererSceneRender::environment_get_fog_enabled(p_render_data->environment);
			sky->reflection.dirty = true;
			Renderer::redraw_request();
		}

		if (RendererSceneRender::environment_get_fog_density(p_render_data->environment) !=
			sky->prev_fog_density) {
			sky->prev_fog_density =
				RendererSceneRender::environment_get_fog_density(p_render_data->environment);
			sky->reflection.dirty = true;
			Renderer::redraw_request();
		}

		if (RendererSceneRender::environment_get_fog_sky_affect(p_render_data->environment) !=
			sky->prev_fog_sky_affect) {
			sky->prev_fog_sky_affect =
				RendererSceneRender::environment_get_fog_sky_affect(p_render_data->environment);
			sky->reflection.dirty = true;
			Renderer::redraw_request();
		}

		if (RendererSceneRender::environment_get_fog_light_energy(p_render_data->environment) !=
			sky->prev_fog_light_energy) {
			sky->prev_fog_light_energy =
				RendererSceneRender::environment_get_fog_light_energy(p_render_data->environment);
			sky->reflection.dirty = true;
			Renderer::redraw_request();
		}

		if (material_data != sky->prev_material_data) {
			sky->prev_material_data = material_data;
			sky->reflection.dirty = true;
		}

		if (material_data->uniform_set_updated) {
			material_data->uniform_set_updated = false;
			sky->reflection.dirty = true;
		}

		if (!p_render_data->scene_data->cam_transform.origin.is_equal_approx(sky->prev_position) &&
			shader_data->uses_position) {
			sky->prev_position = p_render_data->scene_data->cam_transform.origin;
			sky->reflection.dirty = true;
		}
	}

	bool sun_scatter_enabled =
		RendererSceneRender::environment_get_fog_enabled(p_render_data->environment) &&
		RendererSceneRender::environment_get_fog_sun_scatter(p_render_data->environment) > 0.001;
	sky_scene_state_ubo.directional_light_count = 0;
	if (shader_data->uses_light || sun_scatter_enabled) {
		const PagedArray<RID>& lights = *p_render_data->lights;
		// Run through the list of lights in the scene and pick out the Directional Lights.
		// This can't be done in RenderSceneRenderRD::_setup lights because that needs to be called
		// after the depth prepass, but this runs before the depth prepass.
		for (int i = 0; i < (int)lights.size(); i++) {
			if (!RendererRD::LightStorage::owns_light_instance(lights[i])) {
				continue;
			}
			RID base = RendererRD::LightStorage::light_instance_get_base_light(lights[i]);

			ERR_CONTINUE(base.is_null());

			RSE::LightType type = RendererRD::LightStorage::light_get_type(base);
			if (type == RSE::LIGHT_DIRECTIONAL &&
				RendererRD::LightStorage::light_directional_get_sky_mode(base) !=
					RSE::LIGHT_DIRECTIONAL_SKY_MODE_LIGHT_ONLY) {
				SkyDirectionalLightData& sky_light_data =
					sky_scene_state_directional_lights[sky_scene_state_ubo.directional_light_count];
				Transform3D light_transform =
					RendererRD::LightStorage::light_instance_get_base_transform(lights[i]);
				Vector3 world_direction =
					light_transform.basis.xform(Vector3(0, 0, 1)).normalized();

				sky_light_data.direction[0] = world_direction.x;
				sky_light_data.direction[1] = world_direction.y;
				sky_light_data.direction[2] = world_direction.z;

				float sign = RendererRD::LightStorage::light_is_negative(base) ? -1 : 1;
				sky_light_data.energy =
					sign * RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_ENERGY);

				if (RendererSceneRenderRD::is_using_physical_light_units()) {
					sky_light_data.energy *=
						RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_INTENSITY);
				}

				if (p_render_data->camera_attributes.is_valid()) {
					sky_light_data.energy *=
						RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
							p_render_data->camera_attributes);
				}

				Color linear_col = RendererRD::LightStorage::light_get_color(base).srgb_to_linear();
				sky_light_data.color[0] = linear_col.r;
				sky_light_data.color[1] = linear_col.g;
				sky_light_data.color[2] = linear_col.b;

				sky_light_data.enabled = true;

				float angular_diameter =
					RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SIZE);
				sky_light_data.size = Math::deg_to_rad(angular_diameter);
				sky_scene_state_ubo.directional_light_count++;
				if (sky_scene_state_ubo.directional_light_count >=
					sky_scene_state_max_directional_lights) {
					break;
				}
			}
		}
		// Check whether the directional_light_buffer changes.
		bool light_data_dirty = false;

		// Light buffer is dirty if we have fewer or more lights.
		// If we have fewer lights, make sure that old lights are disabled.
		if (sky_scene_state_ubo.directional_light_count !=
			sky_scene_state_last_frame_directional_light_count) {
			light_data_dirty = true;
			for (uint32_t i = sky_scene_state_ubo.directional_light_count;
				 i < sky_scene_state_max_directional_lights; i++) {
				sky_scene_state_directional_lights[i] = {};
				sky_scene_state_directional_lights[i].enabled = false;
				sky_scene_state_last_frame_directional_lights[i] = {};
				sky_scene_state_last_frame_directional_lights[i].enabled = false;
			}
		}

		if (!light_data_dirty) {
			for (uint32_t i = 0; i < sky_scene_state_ubo.directional_light_count; i++) {
				if (sky_scene_state_directional_lights[i].direction[0] !=
						sky_scene_state_last_frame_directional_lights[i].direction[0] ||
					sky_scene_state_directional_lights[i].direction[1] !=
						sky_scene_state_last_frame_directional_lights[i].direction[1] ||
					sky_scene_state_directional_lights[i].direction[2] !=
						sky_scene_state_last_frame_directional_lights[i].direction[2] ||
					sky_scene_state_directional_lights[i].energy !=
						sky_scene_state_last_frame_directional_lights[i].energy ||
					sky_scene_state_directional_lights[i].color[0] !=
						sky_scene_state_last_frame_directional_lights[i].color[0] ||
					sky_scene_state_directional_lights[i].color[1] !=
						sky_scene_state_last_frame_directional_lights[i].color[1] ||
					sky_scene_state_directional_lights[i].color[2] !=
						sky_scene_state_last_frame_directional_lights[i].color[2] ||
					sky_scene_state_directional_lights[i].enabled !=
						sky_scene_state_last_frame_directional_lights[i].enabled ||
					sky_scene_state_directional_lights[i].size !=
						sky_scene_state_last_frame_directional_lights[i].size) {
					light_data_dirty = true;
					break;
				}
			}
		}

		if (light_data_dirty) {
			SkyDirectionalLightData* temp = sky_scene_state_last_frame_directional_lights;
			sky_scene_state_last_frame_directional_lights = sky_scene_state_directional_lights;
			sky_scene_state_directional_lights = temp;
			sky_scene_state_last_frame_directional_light_count =
				sky_scene_state_ubo.directional_light_count;
			if (sky) {
				sky->reflection.dirty = true;
			}
		}
	}

	// Setup fog variables.
	sky_scene_state_ubo.volumetric_fog_enabled = false;
	if (p_render_data->render_buffers->has_custom_data(RB_SCOPE_FOG)) {
		Ref<RendererRD::Fog::VolumetricFog> fog =
			p_render_data->render_buffers->get_custom_data(RB_SCOPE_FOG);
		sky_scene_state_ubo.volumetric_fog_enabled = true;

		float fog_end = fog->length;
		if (fog_end > 0.0) {
			sky_scene_state_ubo.volumetric_fog_inv_length = 1.0 / fog_end;
		}
		else {
			sky_scene_state_ubo.volumetric_fog_inv_length = 1.0;
		}

		float fog_detail_spread = fog->spread; // Reverse lookup.
		if (fog_detail_spread > 0.0) {
			sky_scene_state_ubo.volumetric_fog_detail_spread = 1.0 / fog_detail_spread;
		}
		else {
			sky_scene_state_ubo.volumetric_fog_detail_spread = 1.0;
		}

		sky_scene_state_fog_uniform_set = fog->sky_uniform_set;
	}

	sky_scene_state_view_count = p_render_data->scene_data->view_count;
	sky_scene_state_cam_transform = p_render_data->scene_data->cam_transform;

	Projection correction;
	correction.set_depth_correction(p_render_data->scene_data->flip_y, true);
	correction.add_jitter_offset(p_render_data->scene_data->taa_jitter);

	Projection projection = p_render_data->scene_data->cam_projection;

	float custom_fov =
		RendererSceneRender::environment_get_sky_custom_fov(p_render_data->environment);

	if (custom_fov && sky_scene_state_view_count == 1) {
		// With custom fov we don't support stereo...
		float near_plane = projection.get_z_near();
		float far_plane = projection.get_z_far();
		float aspect = projection.get_aspect();

		projection.set_perspective(custom_fov, aspect, near_plane, far_plane);
	}

	sky_scene_state_cam_projection = correction * projection;

	// Our info in our UBO is only used if we're rendering stereo.
	for (uint32_t i = 0; i < p_render_data->scene_data->view_count; i++) {
		Projection view_inv_projection =
			(correction * p_render_data->scene_data->view_projection[i]).inverse();
		if (p_render_data->scene_data->view_count > 1) {
			// Reprojection is used when we need to have things in combined space.
			RendererRD::MaterialStorage::store_camera(
				sky_scene_state_cam_projection * view_inv_projection,
				sky_scene_state_ubo.combined_reprojection[i]);
		}
		else {
			// This is unused so just reset to identity.
			Projection ident;
			RendererRD::MaterialStorage::store_camera(
				ident, sky_scene_state_ubo.combined_reprojection[i]);
		}

		RendererRD::MaterialStorage::store_camera(
			view_inv_projection, sky_scene_state_ubo.view_inv_projections[i]);
		sky_scene_state_ubo.view_eye_offsets[i][0] =
			p_render_data->scene_data->view_eye_offset[i].x;
		sky_scene_state_ubo.view_eye_offsets[i][1] =
			p_render_data->scene_data->view_eye_offset[i].y;
		sky_scene_state_ubo.view_eye_offsets[i][2] =
			p_render_data->scene_data->view_eye_offset[i].z;
		sky_scene_state_ubo.view_eye_offsets[i][3] = 0.0;
	}

	sky_scene_state_ubo.z_far = p_render_data->scene_data->view_projection[0]
									.get_z_far(); // Should be the same for all projection.
	sky_scene_state_ubo.fog_enabled =
		RendererSceneRender::environment_get_fog_enabled(p_render_data->environment);
	sky_scene_state_ubo.fog_density =
		RendererSceneRender::environment_get_fog_density(p_render_data->environment);
	sky_scene_state_ubo.fog_aerial_perspective =
		RendererSceneRender::environment_get_fog_aerial_perspective(p_render_data->environment);
	Color fog_color =
		RendererSceneRender::environment_get_fog_light_color(p_render_data->environment)
			.srgb_to_linear();
	float fog_energy =
		RendererSceneRender::environment_get_fog_light_energy(p_render_data->environment);
	sky_scene_state_ubo.fog_light_color[0] = fog_color.r * fog_energy;
	sky_scene_state_ubo.fog_light_color[1] = fog_color.g * fog_energy;
	sky_scene_state_ubo.fog_light_color[2] = fog_color.b * fog_energy;
	sky_scene_state_ubo.fog_sun_scatter =
		RendererSceneRender::environment_get_fog_sun_scatter(p_render_data->environment);

	sky_scene_state_ubo.fog_sky_affect =
		RendererSceneRender::environment_get_fog_sky_affect(p_render_data->environment);
	sky_scene_state_ubo.volumetric_fog_sky_affect =
		RendererSceneRender::environment_get_volumetric_fog_sky_affect(p_render_data->environment);
	sky_scene_state_ubo.fog_use_legacy_blending =
		RendererSceneRenderRD::fog_use_legacy_blending_get();
}

void SkyRD::draw_sky(RD::DrawListID p_draw_list, Ref<RenderSceneBuffersRD> p_render_buffers,
	RID p_env, RID p_fb, double p_time, float p_luminance_multiplier, float p_brightness_multiplier)
{
	ERR_FAIL_COND(p_render_buffers.is_null());
	ERR_FAIL_COND(p_env.is_null());

	Sky* sky = get_sky(RendererSceneRender::environment_get_sky(p_env));

	SkyMaterialData* material_data = _get_sky_material_data(p_env);
	ERR_FAIL_NULL(material_data);

	SkyShaderData* shader_data = material_data->shader_data;
	ERR_FAIL_NULL(shader_data);

	material_data->set_as_used();

	Basis sky_transform = RendererSceneRender::environment_get_sky_orientation(p_env);
	sky_transform.invert();

	// Camera
	Projection projection = sky_scene_state_cam_projection;

	sky_transform = sky_transform * sky_scene_state_cam_transform.basis;

	bool is_multiview = sky_scene_state_view_count > 1;

	PipelineCacheRD* pipeline =
		&shader_data
			 ->pipelines[is_multiview ? SKY_VERSION_BACKGROUND_MULTIVIEW : SKY_VERSION_BACKGROUND];

	RID default_shader_rd = sky_shader_get_default_shader_rd(is_multiview);

	RID texture_uniform_set;
	float border_size = 0.0;
	if (sky) {
		texture_uniform_set = sky->get_textures(
			SKY_TEXTURE_SET_BACKGROUND, default_shader_rd, is_multiview, p_render_buffers);
		border_size = sky->uv_border_size;
	}
	else {
		texture_uniform_set =
			sky_scene_state_get_fog_only_texture_uniform_set(default_shader_rd, is_multiview);
	}

	_render_sky(p_draw_list, p_time, p_fb, pipeline, material_data->uniform_set,
		texture_uniform_set, projection, sky_transform, sky_scene_state_cam_transform.origin,
		p_luminance_multiplier, p_brightness_multiplier, border_size);
}

void SkyRD::invalidate_sky(Sky* p_sky)
{
	if (!p_sky->dirty) {
		p_sky->dirty = true;
		p_sky->dirty_list = dirty_sky_list;
		dirty_sky_list = p_sky;
	}
}

void SkyRD::update_dirty_skys()
{
	bool use_raster_effect = (RendererRD::CopyEffects::get_raster_effects() &
								 RendererRD::CopyEffects::RASTER_EFFECT_OCTMAP) != 0;
	Sky* sky = dirty_sky_list;

	while (sky) {
		// update sky configuration if texture is missing

		// TODO See if we can move this into `update_radiance_buffers` and remove our dirty_sky
		// logic. As this is basically a duplicate of the logic in reflection probes we could move
		// this logic into RenderSceneBuffersRD and use that from both places.
		if (sky->radiance.is_null()) {
			int mipmaps = Image::get_image_required_mipmaps(
							  sky->radiance_size, sky->radiance_size, Image::FORMAT_RGBAH) +
						  1;

			int layers = roughness_layers;
			bool use_realtime =
				sky->mode == RSE::SKY_MODE_REALTIME || sky->internal_mode == RSE::SKY_MODE_REALTIME;
			if (use_realtime) {
				layers = Sky::REAL_TIME_ROUGHNESS_LAYERS;
			}

			if (sky_use_octmap_array) {
				mipmaps -= 2; //  reduce the number of mipmaps to keep the border size reasonable.
				// Double size to approximate texel density of cubemaps + add border for proper
				// filtering/mipmapping.
				uint32_t padding_pixels = (1 << (mipmaps - 1));
				uint32_t w = sky->radiance_size * 2 + padding_pixels * 2;
				uint32_t h = w;
				sky->uv_border_size = float(padding_pixels) / float(w);

				// Array (higher quality, more memory).
				RDC::TextureFormat tf;
				tf.array_layers = layers;
				tf.format = texture_format;
				tf.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;
				tf.mipmaps = mipmaps;
				tf.width = w;
				tf.height = h;
				tf.usage_bits =
					RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT;
				if (!use_raster_effect) {
					tf.usage_bits |= RDC::TEXTURE_USAGE_STORAGE_BIT;
				}

				sky->radiance = RD::texture_create(tf, RDD::TextureView());

				// Create view into the first layer slice for user shaders.
				sky->radiance_first_layer_slice = RD::texture_create_shared_from_slice(
					RD::TextureView(), sky->radiance, 0, 0, mipmaps, RDC::TEXTURE_SLICE_2D, 1);

				sky->reflection.update_reflection_data(w, mipmaps, true, sky->radiance, 0,
					use_realtime, roughness_layers, texture_format, sky->uv_border_size);
			}
			else {
				// Double size to approximate texel density of cubemaps + add border for proper
				// filtering/mipmapping.
				uint32_t padding_pixels = (1 << (MIN(mipmaps, layers) - 1));
				uint32_t w = sky->radiance_size * 2 + padding_pixels * 2;
				uint32_t h = w;
				sky->uv_border_size = float(padding_pixels) / float(w);

				// Single texture (lower quality, less memory).
				RDC::TextureFormat tf;
				tf.format = texture_format;
				tf.mipmaps = MIN(mipmaps, layers);
				tf.width = w;
				tf.height = h;
				tf.usage_bits =
					RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT;
				if (!use_raster_effect) {
					tf.usage_bits |= RDC::TEXTURE_USAGE_STORAGE_BIT;
				}

				sky->radiance = RD::texture_create(tf, RDD::TextureView());

				DEV_ASSERT(sky->radiance_first_layer_slice.is_null());

				sky->reflection.update_reflection_data(w, MIN(mipmaps, layers), false,
					sky->radiance, 0, use_realtime, roughness_layers, texture_format,
					sky->uv_border_size);
			}
		}

		sky->reflection.dirty = true;
		sky->processing_layer = 0;

		Sky* next = sky->dirty_list;
		sky->dirty_list = nullptr;
		sky->dirty = false;
		sky = next;
	}

	dirty_sky_list = nullptr;
}

SkyRD::SkyMaterialData* SkyRD::_get_sky_material_data(RID p_env)
{
	ERR_FAIL_COND_V(p_env.is_null(), nullptr);

	Sky* sky = get_sky(RendererSceneRender::environment_get_sky(p_env));
	RSE::EnvironmentBG background = RendererSceneRender::environment_get_background(p_env);

	SkyMaterialData* material_data = nullptr;
	RID sky_material;

	if (background == RSE::ENV_BG_CLEAR_COLOR || background == RSE::ENV_BG_COLOR) {
		sky_material = sky_scene_state_fog_material;
		material_data = static_cast<SkyMaterialData*>(MaterialStorage::material_get_data(
			sky_material, RendererRD::MaterialStorage::SHADER_TYPE_SKY));
	}
	else if (sky) {
		sky_material = sky_get_material(RendererSceneRender::environment_get_sky(p_env));

		if (sky_material.is_valid()) {
			material_data = static_cast<SkyMaterialData*>(MaterialStorage::material_get_data(
				sky_material, RendererRD::MaterialStorage::SHADER_TYPE_SKY));
			if (!material_data || !material_data->shader_data->valid) {
				material_data = nullptr;
			}
		}
	}

	if (!material_data) {
		sky_material = sky_shader_default_material;
		material_data = static_cast<SkyMaterialData*>(MaterialStorage::material_get_data(
			sky_material, RendererRD::MaterialStorage::SHADER_TYPE_SKY));
	}

	return material_data;
}

RID SkyRD::sky_get_material(RID p_sky) const
{
	Sky* sky = get_sky(p_sky);
	ERR_FAIL_NULL_V(sky, RID());

	return sky->material;
}

float SkyRD::sky_get_baked_exposure(RID p_sky) const
{
	Sky* sky = get_sky(p_sky);
	ERR_FAIL_NULL_V(sky, 1.0);

	return sky->baked_exposure;
}

RID SkyRD::allocate_sky_rid() { return sky_owner.allocate_rid(); }

void SkyRD::initialize_sky_rid(RID p_rid) { sky_owner.initialize_rid(p_rid, Sky()); }

SkyRD::Sky* SkyRD::get_sky(RID p_sky) const { return sky_owner.get_or_null(p_sky); }

void SkyRD::free_sky(RID p_sky)
{
	Sky* sky = get_sky(p_sky);
	ERR_FAIL_NULL(sky);

	sky->free();
	sky_owner.free(p_sky);
}

void SkyRD::sky_set_radiance_size(RID p_sky, int p_radiance_size)
{
	Sky* sky = get_sky(p_sky);
	ERR_FAIL_NULL(sky);

	if (sky->set_radiance_size(p_radiance_size)) {
		invalidate_sky(sky);
	}
}

int SkyRD::sky_get_radiance_size(RID p_sky) const
{
	Sky* sky = get_sky(p_sky);
	ERR_FAIL_NULL_V(sky, 0);

	return sky->get_radiance_size();
}

void SkyRD::sky_set_mode(RID p_sky, RSE::SkyMode p_mode)
{
	Sky* sky = get_sky(p_sky);
	ERR_FAIL_NULL(sky);

	if (sky->set_mode(p_mode)) {
		invalidate_sky(sky);
	}
}

void SkyRD::sky_set_material(RID p_sky, RID p_material)
{
	Sky* sky = get_sky(p_sky);
	ERR_FAIL_NULL(sky);

	if (sky->set_material(p_material)) {
		invalidate_sky(sky);
	}
}

Ref<Image> SkyRD::sky_bake_panorama(
	RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size)
{
	Sky* sky = get_sky(p_sky);
	ERR_FAIL_NULL_V(sky, Ref<Image>());

	update_dirty_skys();

	return sky->bake_panorama(p_energy, p_bake_irradiance ? roughness_layers : 0, p_size);
}

RID SkyRD::sky_get_radiance_texture_rd(RID p_sky) const
{
	Sky* sky = get_sky(p_sky);
	ERR_FAIL_NULL_V(sky, RID());

	return sky->radiance;
}

float SkyRD::sky_get_uv_border_size(RID p_sky)
{
	Sky* sky = get_sky(p_sky);
	ERR_FAIL_NULL_V(sky, 1.0);

	return sky->uv_border_size;
}

void RendererRD::SkyRD::ReflectionData::update_reflection_data(int p_size, int p_mipmaps,
	bool p_use_float, RID p_radiance_texture, int p_roughness_layers, bool p_use_fast_filter,
	int p_sample_count, RenderingDeviceCommons::DataFormat p_format, float p_intensity)
{
}

void RendererRD::SkyRD::ReflectionData::create_reflection_importance_sample(
	bool p_use_float, int p_sample_count, unsigned int p_layers)
{
}

void RendererRD::SkyRD::ReflectionData::create_reflection_fast_filter(bool p_use_float) {}

void RendererRD::SkyRD::update_res_buffers(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_sky,
	double p_time, float p_step, float p_luminance_multiplier)
{
}

void RendererRD::SkyRD::update_radiance_buffers(Ref<RenderSceneBuffersRD> p_render_buffers,
	RID p_sky, const Vector3& p_cam_pos, double p_time, float p_step, float p_luminance_multiplier)
{
}

RID RendererRD::SkyRD::sky_shader_get_default_shader_rd(bool p_is_multiview)
{
	return p_is_multiview ? sky_shader_default_multiview_shader_rd : sky_shader_default_shader_rd;
}

RendererRD::SkyRD::SkyRD() {}


void SkyRD::init()
{
	{
		Vector<String> sky_modes;
		sky_modes.push_back(""); // SKY_VERSION_BACKGROUND
		sky_modes.push_back("\n#define USE_HALF_RES_PASS\n"); // SKY_VERSION_HALF_RES
		sky_modes.push_back("\n#define USE_QUARTER_RES_PASS\n"); // SKY_VERSION_QUARTER_RES
		sky_modes.push_back("\n#define USE_CUBEMAP_PASS\n"); // SKY_VERSION_OCTMAP
		sky_modes.push_back("\n#define USE_CUBEMAP_PASS\n#define USE_HALF_RES_PASS\n"); // SKY_VERSION_OCTMAP_HALF_RES
		sky_modes.push_back("\n#define USE_CUBEMAP_PASS\n#define USE_QUARTER_RES_PASS\n"); // SKY_VERSION_OCTMAP_QUARTER_RES
		sky_modes.push_back("\n#define USE_MULTIVIEW\n"); // SKY_VERSION_BACKGROUND_MULTIVIEW
		sky_modes.push_back("\n#define USE_HALF_RES_PASS\n#define USE_MULTIVIEW\n"); // SKY_VERSION_HALF_RES_MULTIVIEW
		sky_modes.push_back("\n#define USE_QUARTER_RES_PASS\n#define USE_MULTIVIEW\n"); // SKY_VERSION_QUARTER_RES_MULTIVIEW

		String global_defines;
		global_defines += "\n#define SAMPLERS_BINDING_FIRST_INDEX " + itos(SAMPLERS_BINDING_FIRST_INDEX) + "\n";
		global_defines += "#define MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS " + itos(4) + "\n";
		sky_shader.initialize(sky_modes, global_defines);
		if (!RendererCompositorRD::is_xr_enabled()) {
			sky_shader.set_variant_enabled(SKY_VERSION_BACKGROUND_MULTIVIEW, false);
			sky_shader.set_variant_enabled(SKY_VERSION_HALF_RES_MULTIVIEW, false);
			sky_shader.set_variant_enabled(SKY_VERSION_QUARTER_RES_MULTIVIEW, false);
		}
	}

	ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

	std::get<0>(actions)["COLOR"] = "color";
	std::get<0>(actions)["ALPHA"] = "alpha";
	std::get<0>(actions)["EYEDIR"] = "eye_dir";
	std::get<0>(actions)["POSITION"] = "position";
	std::get<0>(actions)["TIME"] = "time";
	std::get<0>(actions)["PI"] = "3.14159265358979323846";
	std::get<0>(actions)["TAU"] = "6.28318530717958647692";
	std::get<0>(actions)["E"] = "2.71828182845904523536";
	std::get<0>(actions)["HALF_RES_COLOR"] = "half_res_color";
	std::get<0>(actions)["QUARTER_RES_COLOR"] = "quarter_res_color";
	std::get<0>(actions)["RADIANCE"] = "radiance";
	std::get<0>(actions)["FOG"] = "custom_fog";
	std::get<0>(actions)["SKY_COORDS"] = "sky_coords";
	std::get<0>(actions)["SCREEN_UV"] = "screen_uv";

	std::get<0>(actions)["LIGHT0_DIRECTION"] = "light_directional_data[0].direction";
	std::get<0>(actions)["LIGHT0_COLOR"] = "light_directional_data[0].color";
	std::get<0>(actions)["LIGHT0_ENERGY"] = "light_directional_data[0].energy";
	std::get<0>(actions)["LIGHT0_SIZE"] = "light_directional_data[0].size";
	std::get<0>(actions)["LIGHT0_ENABLED"] = "light_directional_data[0].enabled";

	std::get<0>(actions)["LIGHT1_DIRECTION"] = "light_directional_data[1].direction";
	std::get<0>(actions)["LIGHT1_COLOR"] = "light_directional_data[1].color";
	std::get<0>(actions)["LIGHT1_ENERGY"] = "light_directional_data[1].energy";
	std::get<0>(actions)["LIGHT1_SIZE"] = "light_directional_data[1].size";
	std::get<0>(actions)["LIGHT1_ENABLED"] = "light_directional_data[1].enabled";

	std::get<0>(actions)["LIGHT2_DIRECTION"] = "light_directional_data[2].direction";
	std::get<0>(actions)["LIGHT2_COLOR"] = "light_directional_data[2].color";
	std::get<0>(actions)["LIGHT2_ENERGY"] = "light_directional_data[2].energy";
	std::get<0>(actions)["LIGHT2_SIZE"] = "light_directional_data[2].size";
	std::get<0>(actions)["LIGHT2_ENABLED"] = "light_directional_data[2].enabled";

	std::get<0>(actions)["LIGHT3_DIRECTION"] = "light_directional_data[3].direction";
	std::get<0>(actions)["LIGHT3_COLOR"] = "light_directional_data[3].color";
	std::get<0>(actions)["LIGHT3_ENERGY"] = "light_directional_data[3].energy";
	std::get<0>(actions)["LIGHT3_SIZE"] = "light_directional_data[3].size";
	std::get<0>(actions)["LIGHT3_ENABLED"] = "light_directional_data[3].enabled";

	std::get<1>(actions)["use_half_res"] = "#define USE_HALF_RES\n";
	std::get<1>(actions)["use_quarter_res"] = "#define USE_QUARTER_RES\n";
	std::get<1>(actions)["disable_fog"] = "#define DISABLE_FOG\n";
	std::get<1>(actions)["use_debanding"] = "#define USE_DEBANDING\n";

	sky_shader_compiler.initialize(actions);

	MaterialStorage::shader_set_data_request_function(
		MaterialStorage::SHADER_TYPE_SKY, _create_sky_shader_funcs);
	MaterialStorage::material_set_data_request_function(
		MaterialStorage::SHADER_TYPE_SKY, _create_sky_material_funcs);

	sky_shader_default_shader = MaterialStorage::shader_allocate();
	MaterialStorage::shader_initialize(sky_shader_default_shader);
	MaterialStorage::shader_set_code(sky_shader_default_shader,
		R"(
shader_type sky;

void sky() {
	COLOR = vec3(0.0);
}
)");

	sky_shader_default_material = MaterialStorage::material_allocate();
	MaterialStorage::material_initialize(sky_shader_default_material);
	MaterialStorage::material_set_shader(
		sky_shader_default_material, sky_shader_default_shader);
	{
		SkyMaterialData* md = static_cast<SkyMaterialData*>(MaterialStorage::material_get_data(
			sky_shader_default_material, MaterialStorage::SHADER_TYPE_SKY));
		if (md && md->shader_data) {
			sky_shader_default_shader_rd =
				sky_shader.version_get_shader(md->shader_data->version, SKY_VERSION_BACKGROUND);
			if (sky_shader.is_variant_enabled(SKY_VERSION_BACKGROUND_MULTIVIEW)) {
				sky_shader_default_multiview_shader_rd = sky_shader.version_get_shader(
					md->shader_data->version, SKY_VERSION_BACKGROUND_MULTIVIEW);
			}
		}
	}
}
#undef RB_SCOPE_SKY
#undef RB_HALF_TEXTURE
#undef RB_QUARTER_TEXTURE

using namespace RendererRD;

const Vector3i GI::SDFGI::Cascade::DIRTY_ALL = Vector3i(0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF);

RID GI::voxel_gi_allocate() { return voxel_gi_owner.allocate_rid(); }

void GI::voxel_gi_free(RID p_voxel_gi)
{
	voxel_gi_allocate_data(p_voxel_gi, Transform3D(), AABB(), Vector3i(), Vector<uint8_t>(),
		Vector<uint8_t>(), Vector<uint8_t>(), Vector<int>()); // deallocate
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	voxel_gi->dependency.deleted_notify(p_voxel_gi);
	voxel_gi_owner.free(p_voxel_gi);
}

void GI::voxel_gi_initialize(RID p_voxel_gi)
{
	voxel_gi_owner.initialize_rid(p_voxel_gi, VoxelGI());
}

void GI::voxel_gi_allocate_data(RID p_voxel_gi, const Transform3D& p_to_cell_xform,
	const AABB& p_aabb, const Vector3i& p_octree_size, const Vector<uint8_t>& p_octree_cells,
	const Vector<uint8_t>& p_data_cells, const Vector<uint8_t>& p_distance_field,
	const Vector<int>& p_level_counts)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL(voxel_gi);

	if (voxel_gi->octree_buffer.is_valid()) {
		RD::free_rid(voxel_gi->octree_buffer);
		RD::free_rid(voxel_gi->data_buffer);
		if (voxel_gi->sdf_texture.is_valid()) {
			RD::free_rid(voxel_gi->sdf_texture);
		}

		voxel_gi->sdf_texture = RID();
		voxel_gi->octree_buffer = RID();
		voxel_gi->data_buffer = RID();
		voxel_gi->octree_buffer_size = 0;
		voxel_gi->data_buffer_size = 0;
		voxel_gi->cell_count = 0;
	}

	voxel_gi->to_cell_xform = p_to_cell_xform;
	voxel_gi->bounds = p_aabb;
	voxel_gi->octree_size = p_octree_size;
	voxel_gi->level_counts = p_level_counts;

	if (p_octree_cells.size()) {
		ERR_FAIL_COND(p_octree_cells.size() % 32 != 0); // cells size must be a multiple of 32

		uint32_t cell_count = p_octree_cells.size() / 32;

		ERR_FAIL_COND(p_data_cells.size() != (int)cell_count * 16); // see that data size matches

		voxel_gi->cell_count = cell_count;
		voxel_gi->octree_buffer = RD::storage_buffer_create(p_octree_cells.size(), p_octree_cells);
		voxel_gi->octree_buffer_size = p_octree_cells.size();
		voxel_gi->data_buffer = RD::storage_buffer_create(p_data_cells.size(), p_data_cells);
		voxel_gi->data_buffer_size = p_data_cells.size();

		if (p_distance_field.size()) {
			RDC::TextureFormat tf;
			tf.format = RDC::DATA_FORMAT_R8_UNORM;
			tf.width = voxel_gi->octree_size.x;
			tf.height = voxel_gi->octree_size.y;
			tf.depth = voxel_gi->octree_size.z;
			tf.texture_type = RDC::TEXTURE_TYPE_3D;
			tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT |
							RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT;
			Vector<Vector<uint8_t>> s;
			s.push_back(p_distance_field);
			voxel_gi->sdf_texture = RD::texture_create(tf, RDD::TextureView(), s);
			RD::set_resource_name(voxel_gi->sdf_texture, "VoxelGI SDF Texture");
		}
#if 0
			{
				RD::TextureFormat tf;
				tf.format = RD::DATA_FORMAT_R8_UNORM;
				tf.width = voxel_gi->octree_size.x;
				tf.height = voxel_gi->octree_size.y;
				tf.depth = voxel_gi->octree_size.z;
				tf.type = RD::TEXTURE_TYPE_3D;
				tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
				tf.shareable_formats.push_back(RD::DATA_FORMAT_R8_UNORM);
				tf.shareable_formats.push_back(RD::DATA_FORMAT_R8_UINT);
				voxel_gi->sdf_texture = RD::texture_create(tf, RD::TextureView());
				RD::set_resource_name(voxel_gi->sdf_texture, "VoxelGI SDF Texture");
			}
			RID shared_tex;
			{
				RD::TextureView tv;
				tv.format_override = RD::DATA_FORMAT_R8_UINT;
				shared_tex = RD::texture_create_shared(tv, voxel_gi->sdf_texture);
			}
			//update SDF texture
			Vector<RD::Uniform> uniforms;
			{
				RD::Uniform u;
				u.uniform_type = RD::UNIFORM_TYPE_STORAGE_BUFFER;
				u.binding = 1;
				u.append_id(voxel_gi->octree_buffer);
				uniforms.push_back(u);
			}
			{
				RD::Uniform u;
				u.uniform_type = RD::UNIFORM_TYPE_STORAGE_BUFFER;
				u.binding = 2;
				u.append_id(voxel_gi->data_buffer);
				uniforms.push_back(u);
			}
			{
				RD::Uniform u;
				u.uniform_type = RD::UNIFORM_TYPE_IMAGE;
				u.binding = 3;
				u.append_id(shared_tex);
				uniforms.push_back(u);
			}

			RID uniform_set = RD::uniform_set_create(uniforms, voxel_gi_sdf_shader_version_shader, 0);

			{
				uint32_t push_constant[4] = { 0, 0, 0, 0 };

				for (int i = 0; i < voxel_gi->level_counts.size() - 1; i++) {
					push_constant[0] += voxel_gi->level_counts[i];
				}
				push_constant[1] = push_constant[0] + voxel_gi->level_counts[voxel_gi->level_counts.size() - 1];

				print_line("offset: " + itos(push_constant[0]));
				print_line("size: " + itos(push_constant[1]));
				//create SDF
				RD::ComputeListID compute_list = RD::compute_list_begin();
				RD::compute_list_bind_compute_pipeline(compute_list, voxel_gi_sdf_shader_pipeline);
				RD::compute_list_bind_uniform_set(compute_list, uniform_set, 0);
				RD::compute_list_set_push_constant(compute_list, push_constant, sizeof(uint32_t) * 4);
				RD::compute_list_dispatch(compute_list, voxel_gi->octree_size.x / 4, voxel_gi->octree_size.y / 4, voxel_gi->octree_size.z / 4);
				RD::compute_list_end();
			}

			RD::free(uniform_set);
			RD::free(shared_tex);
		}
#endif
	}

	voxel_gi->version++;
	voxel_gi->data_version++;

	voxel_gi->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

AABB GI::voxel_gi_get_bounds(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, AABB());

	return voxel_gi->bounds;
}

Vector3i GI::voxel_gi_get_octree_size(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, Vector3i());
	return voxel_gi->octree_size;
}

Vector<uint8_t> GI::voxel_gi_get_octree_cells(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, Vector<uint8_t>());

	if (voxel_gi->octree_buffer.is_valid()) {
		return RD::buffer_get_data(voxel_gi->octree_buffer);
	}
	return Vector<uint8_t>();
}

Vector<uint8_t> GI::voxel_gi_get_data_cells(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, Vector<uint8_t>());

	if (voxel_gi->data_buffer.is_valid()) {
		return RD::buffer_get_data(voxel_gi->data_buffer);
	}
	return Vector<uint8_t>();
}

Vector<uint8_t> GI::voxel_gi_get_distance_field(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, Vector<uint8_t>());

	if (voxel_gi->data_buffer.is_valid()) {
		return RD::texture_get_data(voxel_gi->sdf_texture, 0);
	}
	return Vector<uint8_t>();
}

Vector<int> GI::voxel_gi_get_level_counts(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, Vector<int>());

	return voxel_gi->level_counts;
}

Transform3D GI::voxel_gi_get_to_cell_xform(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, Transform3D());

	return voxel_gi->to_cell_xform;
}

void GI::voxel_gi_set_dynamic_range(RID p_voxel_gi, float p_range)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->dynamic_range = p_range;
	voxel_gi->version++;
}

float GI::voxel_gi_get_dynamic_range(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, 0);

	return voxel_gi->dynamic_range;
}

void GI::voxel_gi_set_propagation(RID p_voxel_gi, float p_range)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->propagation = p_range;
	voxel_gi->version++;
}

float GI::voxel_gi_get_propagation(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, 0);
	return voxel_gi->propagation;
}

void GI::voxel_gi_set_energy(RID p_voxel_gi, float p_energy)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->energy = p_energy;
}

float GI::voxel_gi_get_energy(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, 0);
	return voxel_gi->energy;
}

void GI::voxel_gi_set_baked_exposure_normalization(RID p_voxel_gi, float p_baked_exposure)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->baked_exposure = p_baked_exposure;
}

float GI::voxel_gi_get_baked_exposure_normalization(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, 0);
	return voxel_gi->baked_exposure;
}

void GI::voxel_gi_set_bias(RID p_voxel_gi, float p_bias)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->bias = p_bias;
}

float GI::voxel_gi_get_bias(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, 0);
	return voxel_gi->bias;
}

void GI::voxel_gi_set_normal_bias(RID p_voxel_gi, float p_normal_bias)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->normal_bias = p_normal_bias;
}

float GI::voxel_gi_get_normal_bias(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, 0);
	return voxel_gi->normal_bias;
}

void GI::voxel_gi_set_interior(RID p_voxel_gi, bool p_enable)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->interior = p_enable;
}

void GI::voxel_gi_set_use_two_bounces(RID p_voxel_gi, bool p_enable)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->use_two_bounces = p_enable;
	voxel_gi->version++;
}

bool GI::voxel_gi_is_using_two_bounces(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, false);
	return voxel_gi->use_two_bounces;
}

bool GI::voxel_gi_is_interior(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, false);
	return voxel_gi->interior;
}

uint32_t GI::voxel_gi_get_version(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, 0);
	return voxel_gi->version;
}

uint32_t GI::voxel_gi_get_data_version(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, 0);
	return voxel_gi->data_version;
}

RID GI::voxel_gi_get_octree_buffer(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, RID());
	return voxel_gi->octree_buffer;
}

RID GI::voxel_gi_get_data_buffer(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, RID());
	return voxel_gi->data_buffer;
}

RID GI::voxel_gi_get_sdf_texture(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, RID());

	return voxel_gi->sdf_texture;
}

Dependency* GI::voxel_gi_get_dependency(RID p_voxel_gi)
{
	VoxelGI* voxel_gi = voxel_gi_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL_V(voxel_gi, nullptr);

	return &voxel_gi->dependency;
}

void GI::sdfgi_reset() { sdfgi_current_version++; }

static RID create_clear_texture(const RDC::TextureFormat& p_format, const String& p_name)
{
	RID texture = RD::texture_create(p_format, RDD::TextureView());
	ERR_FAIL_COND_V_MSG(texture.is_null(), RID(), String("Cannot create texture: ") + p_name);

	RD::set_resource_name(texture, p_name);
	RD::texture_clear(texture, Color(0, 0, 0, 0), 0, p_format.mipmaps, 0, p_format.array_layers);

	return texture;
}

void GI::SDFGI::free_data()
{
	// we don't free things here, we handle SDFGI differently at the moment destructing the object
	// when it needs to change.
}

GI::SDFGI::~SDFGI()
{
	for (const SDFGI::Cascade& c : cascades) {
		RD::free_rid(c.light_data);
		RD::free_rid(c.light_aniso_0_tex);
		RD::free_rid(c.light_aniso_1_tex);
		RD::free_rid(c.sdf_tex);
		RD::free_rid(c.solid_cell_dispatch_buffer_storage);
		RD::free_rid(c.solid_cell_dispatch_buffer_call);
		RD::free_rid(c.solid_cell_buffer);
		RD::free_rid(c.lightprobe_history_tex);
		RD::free_rid(c.lightprobe_average_tex);
		RD::free_rid(c.lights_buffer);
	}

	RD::free_rid(render_albedo);
	RD::free_rid(render_emission);
	RD::free_rid(render_emission_aniso);

	RD::free_rid(render_sdf[0]);
	RD::free_rid(render_sdf[1]);

	RD::free_rid(render_sdf_half[0]);
	RD::free_rid(render_sdf_half[1]);

	for (int i = 0; i < 8; i++) {
		RD::free_rid(render_occlusion[i]);
	}

	RD::free_rid(render_geom_facing);

	RD::free_rid(lightprobe_data);
	RD::free_rid(lightprobe_history_scroll);
	RD::free_rid(lightprobe_average_scroll);
	RD::free_rid(occlusion_data);
	RD::free_rid(ambient_texture);

	RD::free_rid(cascades_ubo);

	for (uint32_t v = 0; v < RendererSceneRender::MAX_RENDER_VIEWS; v++) {
		if (RD::uniform_set_is_valid(debug_uniform_set[v])) {
			RD::free_rid(debug_uniform_set[v]);
		}
		debug_uniform_set[v] = RID();
	}

	if (RD::uniform_set_is_valid(debug_probes_uniform_set)) {
		RD::free_rid(debug_probes_uniform_set);
	}
	debug_probes_uniform_set = RID();

	if (debug_probes_scene_data_ubo.is_valid()) {
		RD::free_rid(debug_probes_scene_data_ubo);
		debug_probes_scene_data_ubo = RID();
	}
}

void GI::SDFGI::update(RID p_env, const Vector3& p_world_position)
{
	bounce_feedback = RendererSceneRender::environment_get_sdfgi_bounce_feedback(p_env);
	energy = RendererSceneRender::environment_get_sdfgi_energy(p_env);
	normal_bias = RendererSceneRender::environment_get_sdfgi_normal_bias(p_env);
	probe_bias = RendererSceneRender::environment_get_sdfgi_probe_bias(p_env);
	reads_sky = RendererSceneRender::environment_get_sdfgi_read_sky_light(p_env);

	int32_t drag_margin = (cascade_size / SDFGI::PROBE_DIVISOR) / 2;

	for (SDFGI::Cascade& cascade : cascades) {
		cascade.dirty_regions = Vector3i();

		Vector3 probe_half_size =
			Vector3(1, 1, 1) * cascade.cell_size * float(cascade_size / SDFGI::PROBE_DIVISOR) * 0.5;
		probe_half_size = Vector3(0, 0, 0);

		Vector3 world_position = p_world_position;
		world_position.y *= y_mult;
		Vector3i pos_in_cascade = Vector3i((world_position + probe_half_size) / cascade.cell_size);

		for (int j = 0; j < 3; j++) {
			if (pos_in_cascade[j] < cascade.position[j]) {
				while (pos_in_cascade[j] < (cascade.position[j] - drag_margin)) {
					cascade.position[j] -= drag_margin * 2;
					cascade.dirty_regions[j] += drag_margin * 2;
				}
			}
			else if (pos_in_cascade[j] > cascade.position[j]) {
				while (pos_in_cascade[j] > (cascade.position[j] + drag_margin)) {
					cascade.position[j] += drag_margin * 2;
					cascade.dirty_regions[j] -= drag_margin * 2;
				}
			}

			if (cascade.dirty_regions[j] == 0) {
				continue; // not dirty
			}
			else if (uint32_t(Math::abs(cascade.dirty_regions[j])) >= cascade_size) {
				// moved too much, just redraw everything (make all dirty)
				cascade.dirty_regions = SDFGI::Cascade::DIRTY_ALL;
				break;
			}
		}

		if (cascade.dirty_regions != Vector3i() &&
			cascade.dirty_regions != SDFGI::Cascade::DIRTY_ALL) {
			// see how much the total dirty volume represents from the total volume
			uint32_t total_volume = cascade_size * cascade_size * cascade_size;
			uint32_t safe_volume = 1;
			for (int j = 0; j < 3; j++) {
				safe_volume *= cascade_size - Math::abs(cascade.dirty_regions[j]);
			}
			uint32_t dirty_volume = total_volume - safe_volume;
			if (dirty_volume > (safe_volume / 2)) {
				// more than half the volume is dirty, make all dirty so its only rendered once
				cascade.dirty_regions = SDFGI::Cascade::DIRTY_ALL;
			}
		}
	}
}

int GI::SDFGI::get_pending_region_data(
	int p_region, Vector3i& r_local_offset, Vector3i& r_local_size, AABB& r_bounds) const
{
	int dirty_count = 0;
	for (uint32_t i = 0; i < cascades.size(); i++) {
		const SDFGI::Cascade& c = cascades[i];

		if (c.dirty_regions == SDFGI::Cascade::DIRTY_ALL) {
			if (dirty_count == p_region) {
				r_local_offset = Vector3i();
				r_local_size = Vector3i(1, 1, 1) * cascade_size;

				r_bounds.position =
					Vector3((Vector3i(1, 1, 1) * -int32_t(cascade_size >> 1) + c.position)) *
					c.cell_size * Vector3(1, 1.0 / y_mult, 1);
				r_bounds.size = Vector3(r_local_size) * c.cell_size * Vector3(1, 1.0 / y_mult, 1);
				return i;
			}
			dirty_count++;
		}
		else {
			for (int j = 0; j < 3; j++) {
				if (c.dirty_regions[j] != 0) {
					if (dirty_count == p_region) {
						Vector3i from = Vector3i(0, 0, 0);
						Vector3i to = Vector3i(1, 1, 1) * cascade_size;

						if (c.dirty_regions[j] > 0) {
							// fill from the beginning
							to[j] = c.dirty_regions[j];
						}
						else {
							// fill from the end
							from[j] = to[j] + c.dirty_regions[j];
						}

						for (int k = 0; k < j; k++) {
							// "chip" away previous regions to avoid re-voxelizing the same thing
							if (c.dirty_regions[k] > 0) {
								from[k] += c.dirty_regions[k];
							}
							else if (c.dirty_regions[k] < 0) {
								to[k] += c.dirty_regions[k];
							}
						}

						r_local_offset = from;
						r_local_size = to - from;

						r_bounds.position =
							Vector3(from + Vector3i(1, 1, 1) * -int32_t(cascade_size >> 1) +
									c.position) *
							c.cell_size * Vector3(1, 1.0 / y_mult, 1);
						r_bounds.size =
							Vector3(r_local_size) * c.cell_size * Vector3(1, 1.0 / y_mult, 1);

						return i;
					}

					dirty_count++;
				}
			}
		}
	}
	return -1;
}

void GI::SDFGI::update_cascades()
{
	// update cascades
	SDFGI::Cascade::UBO cascade_data[SDFGI::MAX_CASCADES];
	int32_t probe_divisor = cascade_size / SDFGI::PROBE_DIVISOR;

	for (uint32_t i = 0; i < cascades.size(); i++) {
		Vector3 pos =
			Vector3((Vector3i(1, 1, 1) * -int32_t(cascade_size >> 1) + cascades[i].position)) *
			cascades[i].cell_size;

		cascade_data[i].offset[0] = pos.x;
		cascade_data[i].offset[1] = pos.y;
		cascade_data[i].offset[2] = pos.z;
		cascade_data[i].to_cell = 1.0 / cascades[i].cell_size;
		cascade_data[i].probe_offset[0] = cascades[i].position.x / probe_divisor;
		cascade_data[i].probe_offset[1] = cascades[i].position.y / probe_divisor;
		cascade_data[i].probe_offset[2] = cascades[i].position.z / probe_divisor;
		cascade_data[i].pad = 0;
	}
}

void GI::SDFGI::pre_process_gi(const Transform3D& p_transform, RenderDataRD* p_render_data)
{
	if (p_render_data->sdfgi_update_data == nullptr) {
		return;
	}

	/* Update general SDFGI Buffer */

	SDFGIData sdfgi_data;

	sdfgi_data.grid_size[0] = cascade_size;
	sdfgi_data.grid_size[1] = cascade_size;
	sdfgi_data.grid_size[2] = cascade_size;

	sdfgi_data.max_cascades = cascades.size();
	sdfgi_data.probe_axis_size = probe_axis_count;
	sdfgi_data.cascade_probe_size[0] =
		sdfgi_data.probe_axis_size - 1; // float version for performance
	sdfgi_data.cascade_probe_size[1] = sdfgi_data.probe_axis_size - 1;
	sdfgi_data.cascade_probe_size[2] = sdfgi_data.probe_axis_size - 1;

	float csize = cascade_size;
	sdfgi_data.probe_to_uvw = 1.0 / float(sdfgi_data.cascade_probe_size[0]);
	sdfgi_data.use_occlusion = uses_occlusion;
	// sdfgi_data.energy = energy;

	sdfgi_data.y_mult = y_mult;

	float cascade_voxel_size = (csize / sdfgi_data.cascade_probe_size[0]);
	float occlusion_clamp = (cascade_voxel_size - 0.5) / cascade_voxel_size;
	sdfgi_data.occlusion_clamp[0] = occlusion_clamp;
	sdfgi_data.occlusion_clamp[1] = occlusion_clamp;
	sdfgi_data.occlusion_clamp[2] = occlusion_clamp;
	sdfgi_data.normal_bias = (normal_bias / csize) * sdfgi_data.cascade_probe_size[0];

	// vec2 tex_pixel_size = 1.0 / vec2(ivec2( (OCT_SIZE+2) * params.probe_axis_size *
	// params.probe_axis_size, (OCT_SIZE+2) * params.probe_axis_size ) ); vec3 probe_uv_offset =
	// (ivec3(OCT_SIZE+2,OCT_SIZE+2,(OCT_SIZE+2) * params.probe_axis_size)) * tex_pixel_size.xyx;

	uint32_t oct_size = SDFGI::LIGHTPROBE_OCT_SIZE;

	sdfgi_data.lightprobe_tex_pixel_size[0] =
		1.0 / ((oct_size + 2) * sdfgi_data.probe_axis_size * sdfgi_data.probe_axis_size);
	sdfgi_data.lightprobe_tex_pixel_size[1] = 1.0 / ((oct_size + 2) * sdfgi_data.probe_axis_size);
	sdfgi_data.lightprobe_tex_pixel_size[2] = 1.0;

	sdfgi_data.energy = energy;

	sdfgi_data.lightprobe_uv_offset[0] =
		float(oct_size + 2) * sdfgi_data.lightprobe_tex_pixel_size[0];
	sdfgi_data.lightprobe_uv_offset[1] =
		float(oct_size + 2) * sdfgi_data.lightprobe_tex_pixel_size[1];
	sdfgi_data.lightprobe_uv_offset[2] = float((oct_size + 2) * sdfgi_data.probe_axis_size) *
										 sdfgi_data.lightprobe_tex_pixel_size[0];

	sdfgi_data.occlusion_renormalize[0] = 0.5;
	sdfgi_data.occlusion_renormalize[1] = 1.0;
	sdfgi_data.occlusion_renormalize[2] = 1.0 / float(sdfgi_data.max_cascades);

	int32_t probe_divisor = cascade_size / SDFGI::PROBE_DIVISOR;

	for (uint32_t i = 0; i < sdfgi_data.max_cascades; i++) {
		SDFGIData::ProbeCascadeData& c = sdfgi_data.cascades[i];
		Vector3 pos =
			Vector3((Vector3i(1, 1, 1) * -int32_t(cascade_size >> 1) + cascades[i].position)) *
			cascades[i].cell_size;
		Vector3 cam_origin = p_transform.origin;
		cam_origin.y *= y_mult;
		pos -= cam_origin; // make pos local to camera, to reduce numerical error
		c.position[0] = pos.x;
		c.position[1] = pos.y;
		c.position[2] = pos.z;
		c.to_probe =
			1.0 / (float(cascade_size) * cascades[i].cell_size / float(probe_axis_count - 1));

		Vector3i probe_ofs = cascades[i].position / probe_divisor;
		c.probe_world_offset[0] = probe_ofs.x;
		c.probe_world_offset[1] = probe_ofs.y;
		c.probe_world_offset[2] = probe_ofs.z;

		c.to_cell = 1.0 / cascades[i].cell_size;
		c.exposure_normalization = 1.0;
		if (p_render_data->camera_attributes.is_valid()) {
			float exposure_normalization =
				RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
					p_render_data->camera_attributes);
			c.exposure_normalization =
				exposure_normalization / cascades[i].baked_exposure_normalization;
		}
	}

	/* Update dynamic lights in SDFGI cascades */

	for (uint32_t i = 0; i < cascades.size(); i++) {
		SDFGI::Cascade& cascade = cascades[i];

		uint32_t idx = 0;
		for (uint32_t j = 0;
			 j < (uint32_t)std::get<4>(*(p_render_data->sdfgi_update_data))->size(); j++) {
			if (idx == SDFGI::MAX_DYNAMIC_LIGHTS) {
				break;
			}
			RID light_instance = std::get<4>(*(p_render_data->sdfgi_update_data))->get(j);
			ERR_CONTINUE(!RendererRD::LightStorage::owns_light_instance(light_instance));
			RID light = RendererRD::LightStorage::light_instance_get_base_light(light_instance);
			if (RendererLightStorage::light_directional_get_sky_mode(light) ==
				RSE::LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY) {
				continue;
			}
			idx++;
		}

		AABB cascade_aabb;
		cascade_aabb.position =
			Vector3((Vector3i(1, 1, 1) * -int32_t(cascade_size >> 1) + cascade.position)) *
			cascade.cell_size;
		cascade_aabb.size = Vector3(1, 1, 1) * cascade_size * cascade.cell_size;

		for (uint32_t j = 0; j < std::get<6>(*(p_render_data->sdfgi_update_data)); j++) {
			if (idx == SDFGI::MAX_DYNAMIC_LIGHTS) {
				break;
			}
			RID light_instance = std::get<5>(*(p_render_data->sdfgi_update_data))[j];
			ERR_CONTINUE(!RendererRD::LightStorage::owns_light_instance(light_instance));
			RID light = RendererRD::LightStorage::light_instance_get_base_light(light_instance);
			AABB light_aabb =
				RendererRD::LightStorage::light_instance_get_base_aabb(light_instance);
			uint32_t max_sdfgi_cascade = RendererLightStorage::light_get_max_sdfgi_cascade(light);
			if (i > max_sdfgi_cascade) {
				continue;
			}
			if (!cascade_aabb.intersects(light_aabb)) {
				continue;
			}
			idx++;
		}

		cascade_dynamic_light_count[i] = idx;
	}
}

void GI::VoxelGIInstance::free_resources()
{
	if (texture.is_valid()) {
		RD::free_rid(texture);
		RD::free_rid(write_buffer);

		texture = RID();
		write_buffer = RID();
		mipmaps.clear();
	}


}

void GI::VoxelGIInstance::debug(RD::DrawListID p_draw_list, RID p_framebuffer,
	const Projection& p_camera_with_transform, bool p_lighting, bool p_emission, float p_alpha)
{
	if (mipmaps.is_empty()) {
		return;
	}

	Projection cam_transform = (p_camera_with_transform * Projection(transform)) *
							   Projection(GI::voxel_gi_get_to_cell_xform(probe).affine_inverse());

	int level = 0;
	Vector3i octree_size = GI::voxel_gi_get_octree_size(probe);

	VoxelGIDebugPushConstant push_constant;
	push_constant.alpha = p_alpha;
	push_constant.dynamic_range = GI::voxel_gi_get_dynamic_range(probe);
	push_constant.cell_offset = mipmaps[level].first;
	push_constant.level = level;

	push_constant.bounds[0] = octree_size.x >> level;
	push_constant.bounds[1] = octree_size.y >> level;
	push_constant.bounds[2] = octree_size.z >> level;
	push_constant.pad = 0;

	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			push_constant.projection[i * 4 + j] = cam_transform.columns[i][j];
		}
	}

	if (GI::voxel_gi_debug_uniform_set.is_valid()) {
		RD::free_rid(GI::voxel_gi_debug_uniform_set);
	}
	Vector<RD::Uniform> uniforms;
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		u.binding = 1;
		u.append_id(GI::voxel_gi_get_data_buffer(probe));
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 2;
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		u.binding = 3;
		u.append_id(MaterialStorage::sampler_rd_get_default(
			RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
		uniforms.push_back(u);
	}

	int cell_count;
	if (!p_emission && p_lighting && has_dynamic_object_data) {
		cell_count = push_constant.bounds[0] * push_constant.bounds[1] * push_constant.bounds[2];
	}
	else {
		cell_count = mipmaps[level].second;
	}

	voxel_gi_debug_uniform_set =
		RD::uniform_set_create(uniforms, GI::voxel_gi_debug_shader_version_shaders[0], 0);

	int voxel_gi_debug_pipeline = VOXEL_GI_DEBUG_COLOR;
	if (p_emission) {
		voxel_gi_debug_pipeline = VOXEL_GI_DEBUG_EMISSION;
	}
	else if (p_lighting) {
		voxel_gi_debug_pipeline =
			has_dynamic_object_data ? VOXEL_GI_DEBUG_LIGHT_FULL : VOXEL_GI_DEBUG_LIGHT;
	}
	RD::draw_list_bind_render_pipeline(p_draw_list,
		GI::voxel_gi_debug_shader_version_pipelines[voxel_gi_debug_pipeline].get_render_pipeline(
			RDC::INVALID_ID, RD::framebuffer_get_format(p_framebuffer)));
	RD::draw_list_bind_uniform_set(p_draw_list, GI::voxel_gi_debug_uniform_set, 0);
	RD::draw_list_set_push_constant(p_draw_list, &push_constant, sizeof(VoxelGIDebugPushConstant));
	RD::draw_list_draw(p_draw_list, false, cell_count, 36);
}

void GI::finalize()
{
	if (!_initialized) {
		return;
	}
	_initialized = false;

	for (int v = 0; v < SHADER_SPECIALIZATION_VARIATIONS; v++) {
		for (int i = 0; i < MODE_MAX; i++) {
			pipelines[v][i].free();
		}
	}

	sdfgi_shader_debug_pipeline.free();

	for (int i = 0; i < DIRECT_LIGHT_MODE_MAX; i++) {
		sdfgi_shader_direct_light_pipeline[i].free();
	}

	for (int i = 0; i < INTEGRATE_MODE_MAX; i++) {
		sdfgi_shader_integrate_pipeline[i].free();
	}

	for (int i = 0; i < PRE_PROCESS_MAX; i++) {
		sdfgi_shader_preprocess_pipeline[i].free();
	}

	for (int i = 0; i < VOXEL_GI_SHADER_VERSION_MAX; i++) {
		voxel_gi_lighting_shader_version_pipelines[i].free();
	}

	if (shader_version.is_valid()) {
		shader.version_free(shader_version);
		shader_version = RID();
	}
	if (voxel_gi_lighting_shader_version.is_valid()) {
		voxel_gi_shader.version_free(voxel_gi_lighting_shader_version);
		voxel_gi_lighting_shader_version = RID();
	}
	if (voxel_gi_debug_shader_version.is_valid()) {
		voxel_gi_debug_shader.version_free(voxel_gi_debug_shader_version);
		voxel_gi_debug_shader_version = RID();
	}
	if (sdfgi_shader_preprocess_shader.is_valid()) {
		sdfgi_shader_preprocess.version_free(sdfgi_shader_preprocess_shader);
		sdfgi_shader_preprocess_shader = RID();
	}
	if (sdfgi_shader_direct_light_shader.is_valid()) {
		sdfgi_shader_direct_light.version_free(sdfgi_shader_direct_light_shader);
		sdfgi_shader_direct_light_shader = RID();
	}
	if (sdfgi_shader_integrate_shader.is_valid()) {
		sdfgi_shader_integrate.version_free(sdfgi_shader_integrate_shader);
		sdfgi_shader_integrate_shader = RID();
	}
	if (sdfgi_shader_debug_shader_version.is_valid()) {
		sdfgi_shader_debug.version_free(sdfgi_shader_debug_shader_version);
		sdfgi_shader_debug_shader_version = RID();
	}
	if (sdfgi_shader_debug_probes_shader_version.is_valid()) {
		sdfgi_shader_debug_probes.version_free(sdfgi_shader_debug_probes_shader_version);
		sdfgi_shader_debug_probes_shader_version = RID();
	}
}

void GI::free()
{
	if (default_voxel_gi_buffer.is_valid()) {
		RD::free_rid(default_voxel_gi_buffer);
		default_voxel_gi_buffer = RID();
	}
	if (voxel_gi_lights_uniform.is_valid()) {
		RD::free_rid(voxel_gi_lights_uniform);
		voxel_gi_lights_uniform = RID();
	}
	if (sdfgi_ubo.is_valid()) {
		RD::free_rid(sdfgi_ubo);
		sdfgi_ubo = RID();
	}
}

Ref<GI::SDFGI> GI::create_sdfgi(
	RID p_env, const Vector3& p_world_position, uint32_t p_requested_history_size)
{
	Ref<SDFGI> sdfgi;
	sdfgi.instantiate();

	sdfgi->create(p_env, p_world_position, p_requested_history_size);

	return sdfgi;
}

void GI::setup_voxel_gi_instances(RenderDataRD* p_render_data,
	Ref<RenderSceneBuffersRD> p_render_buffers, const Transform3D& p_transform,
	const PagedArray<RID>& p_voxel_gi_instances, uint32_t& r_voxel_gi_instances_used)
{
	ERR_FAIL_COND(p_render_buffers.is_null());

	r_voxel_gi_instances_used = 0;

	Ref<RenderBuffersGI> rbgi = p_render_buffers->get_custom_data(RB_SCOPE_GI);
	ERR_FAIL_COND(rbgi.is_null());

	RID voxel_gi_buffer = rbgi->get_voxel_gi_buffer();
	VoxelGIData voxel_gi_data[MAX_VOXEL_GI_INSTANCES];

	bool voxel_gi_instances_changed = false;

	Transform3D to_camera;
	to_camera.origin = p_transform.origin; // only translation, make local

	for (int i = 0; i < MAX_VOXEL_GI_INSTANCES; i++) {
		RID texture;
		if (i < (int)p_voxel_gi_instances.size()) {
			VoxelGIInstance* gipi = voxel_gi_instance_owner.get_or_null(p_voxel_gi_instances[i]);

			if (gipi) {
				texture = gipi->texture;
				VoxelGIData& gipd = voxel_gi_data[i];

				RID base_probe = gipi->probe;

				Transform3D to_cell = voxel_gi_get_to_cell_xform(gipi->probe) *
									  gipi->transform.affine_inverse() * to_camera;

				gipd.xform[0] = to_cell.basis.rows[0][0];
				gipd.xform[1] = to_cell.basis.rows[1][0];
				gipd.xform[2] = to_cell.basis.rows[2][0];
				gipd.xform[3] = 0;
				gipd.xform[4] = to_cell.basis.rows[0][1];
				gipd.xform[5] = to_cell.basis.rows[1][1];
				gipd.xform[6] = to_cell.basis.rows[2][1];
				gipd.xform[7] = 0;
				gipd.xform[8] = to_cell.basis.rows[0][2];
				gipd.xform[9] = to_cell.basis.rows[1][2];
				gipd.xform[10] = to_cell.basis.rows[2][2];
				gipd.xform[11] = 0;
				gipd.xform[12] = to_cell.origin.x;
				gipd.xform[13] = to_cell.origin.y;
				gipd.xform[14] = to_cell.origin.z;
				gipd.xform[15] = 1;

				Vector3 bounds = voxel_gi_get_octree_size(base_probe);

				gipd.bounds[0] = bounds.x;
				gipd.bounds[1] = bounds.y;
				gipd.bounds[2] = bounds.z;

				gipd.dynamic_range =
					voxel_gi_get_dynamic_range(base_probe) * voxel_gi_get_energy(base_probe);
				gipd.bias = voxel_gi_get_bias(base_probe);
				gipd.normal_bias = voxel_gi_get_normal_bias(base_probe);
				gipd.blend_ambient = !voxel_gi_is_interior(base_probe);
				gipd.mipmaps = gipi->mipmaps.size();
				gipd.exposure_normalization = 1.0;
				if (p_render_data->camera_attributes.is_valid()) {
					float exposure_normalization =
						RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
							p_render_data->camera_attributes);
					gipd.exposure_normalization =
						exposure_normalization /
						voxel_gi_get_baked_exposure_normalization(base_probe);
				}
			}

			r_voxel_gi_instances_used++;
		}

		if (texture == RID()) {
			texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		}

		if (texture != rbgi->voxel_gi_textures[i]) {
			voxel_gi_instances_changed = true;
			rbgi->voxel_gi_textures[i] = texture;
		}
	}

	if (voxel_gi_instances_changed) {
		for (uint32_t v = 0; v < RendererSceneRender::MAX_RENDER_VIEWS; v++) {
			if (RD::uniform_set_is_valid(rbgi->uniform_set[v])) {
				RD::free_rid(rbgi->uniform_set[v]);
			}
			rbgi->uniform_set[v] = RID();
		}

		if (p_render_buffers->has_custom_data(RB_SCOPE_FOG)) {
			// VoxelGI instances have changed, so we need to update volumetric fog.
			Ref<RendererRD::Fog::VolumetricFog> fog =
				p_render_buffers->get_custom_data(RB_SCOPE_FOG);
			fog->sync_gi_dependent_sets_validity(true);
		}
	}

	if (p_voxel_gi_instances.size() > 0) {
		RD::draw_command_begin_label("VoxelGIs Setup");
		RD::draw_command_end_label();
	}
}

void GI::RenderBuffersGI::free_data()
{
	for (uint32_t v = 0; v < RendererSceneRender::MAX_RENDER_VIEWS; v++) {
		if (RD::uniform_set_is_valid(uniform_set[v])) {
			RD::free_rid(uniform_set[v]);
		}
		uniform_set[v] = RID();
	}

	if (scene_data_ubo.is_valid()) {
		RD::free_rid(scene_data_ubo);
		scene_data_ubo = RID();
	}

	if (voxel_gi_buffer.is_valid()) {
		RD::free_rid(voxel_gi_buffer);
		voxel_gi_buffer = RID();
	}
}

RID GI::voxel_gi_instance_create(RID p_base)
{
	VoxelGIInstance voxel_gi;
	voxel_gi.probe = p_base;
	RID rid = voxel_gi_instance_owner.make_rid(voxel_gi);
	return rid;
}

void GI::voxel_gi_instance_free(RID p_rid)
{
	GI::VoxelGIInstance* voxel_gi = voxel_gi_instance_owner.get_or_null(p_rid);
	voxel_gi->free_resources();
	voxel_gi_instance_owner.free(p_rid);
}

void GI::voxel_gi_instance_set_transform_to_data(RID p_probe, const Transform3D& p_xform)
{
	VoxelGIInstance* voxel_gi = voxel_gi_instance_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->transform = p_xform;
}

bool GI::voxel_gi_needs_update(RID p_probe)
{
	VoxelGIInstance* voxel_gi = voxel_gi_instance_owner.get_or_null(p_probe);
	ERR_FAIL_NULL_V(voxel_gi, false);

	return voxel_gi->last_probe_version != voxel_gi_get_version(voxel_gi->probe);
}

void GI::voxel_gi_update(RID p_probe, bool p_update_light_instances,
	const Vector<RID>& p_light_instances,
	const PagedArray<RenderGeometryInstance*>& p_dynamic_objects)
{
	VoxelGIInstance* voxel_gi = voxel_gi_instance_owner.get_or_null(p_probe);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->update(p_update_light_instances, p_light_instances, p_dynamic_objects);
}

void GI::debug_voxel_gi(RID p_voxel_gi, RD::DrawListID p_draw_list, RID p_framebuffer,
	const Projection& p_camera_with_transform, bool p_lighting, bool p_emission, float p_alpha)
{
	VoxelGIInstance* voxel_gi = voxel_gi_instance_owner.get_or_null(p_voxel_gi);
	ERR_FAIL_NULL(voxel_gi);

	voxel_gi->debug(
		p_draw_list, p_framebuffer, p_camera_with_transform, p_lighting, p_emission, p_alpha);
}

void GI::enable_vrs_shader_group() { shader.enable_group(GROUP_VRS); }

RID RendererRD::GI::RenderBuffersGI::get_voxel_gi_buffer() { return RID(); }

void RendererRD::GI::VoxelGIInstance::update(bool p_update_light_instances,
	const Vector<RID>& p_light_instances,
	const PagedArray<RenderGeometryInstance*>& p_dynamic_objects)
{
}

void RendererRD::GI::process_gi(Ref<RenderSceneBuffersRD> p_render_buffers,
	const RID* p_color_buffers, RID p_dest_buffer, RID p_environment, unsigned int p_view_count,
	const Projection* p_projections, const Vector3* p_eye_offsets,
	const Transform3D& p_cam_transform, const PagedArray<RID>& p_position_buffers)
{
}

void RendererRD::GI::initialize(RendererRD::SkyRD* p_sky)
{
	if (_initialized) {
		return;
	}

	// 1. Main GI gather shader
	{
		Vector<String> modes;
		modes.push_back("\n#define MODE_VOXEL_GI\n");
		modes.push_back("\n#define MODE_VOXEL_GI\n#define MODE_VOXEL_GI_WITHOUT_SAMPLER\n");
		modes.push_back("\n#define MODE_SDFGI\n");
		modes.push_back("\n#define MODE_VOXEL_GI\n#define MODE_SDFGI\n");
		modes.push_back(
			"\n#define MODE_VOXEL_GI\n#define MODE_VOXEL_GI_WITHOUT_SAMPLER\n#define MODE_SDFGI\n");

		shader.initialize(modes);
		shader_version = shader.version_create();
	}

	// 2. Voxel GI lighting & debug shaders
	{
		Vector<String> modes;
		modes.push_back("\n#define MODE_COMPUTE_LIGHT\n");
		modes.push_back("\n#define MODE_COMPUTE_SECOND_BOUNCE\n");
		modes.push_back("\n#define MODE_COMPUTE_MIPMAP\n");
		modes.push_back("\n#define MODE_WRITE_TEXTURE\n");
		modes.push_back("\n#define MODE_DYNAMIC_OBJECT_LIGHTING\n");
		modes.push_back("\n#define MODE_DYNAMIC_SHRINK_WRITE\n");
		modes.push_back("\n#define MODE_DYNAMIC_SHRINK_PLOT\n");
		modes.push_back("\n#define MODE_DYNAMIC_SHRINK_WRITE_PLOT\n");

		voxel_gi_shader.initialize(modes);
		voxel_gi_lighting_shader_version = voxel_gi_shader.version_create();

		Vector<String> debug_modes;
		debug_modes.push_back("\n#define MODE_DEBUG_COLOR\n");
		debug_modes.push_back("\n#define MODE_DEBUG_LIGHT\n");
		debug_modes.push_back("\n#define MODE_DEBUG_EMISSION\n");
		debug_modes.push_back("\n#define MODE_DEBUG_LIGHT_FULL\n");

		voxel_gi_debug_shader.initialize(debug_modes);
		voxel_gi_debug_shader_version = voxel_gi_debug_shader.version_create();
	}

	// 3. SDFGI compute pipeline stages
	{
		Vector<String> preprocess_modes;
		preprocess_modes.push_back("\n#define MODE_SCROLL\n");
		preprocess_modes.push_back("\n#define MODE_SCROLL_OCCLUSION\n");
		preprocess_modes.push_back("\n#define MODE_JUMP_FLOOD_INITIALIZE\n");
		preprocess_modes.push_back("\n#define MODE_JUMP_FLOOD_INITIALIZE_HALF\n");
		preprocess_modes.push_back("\n#define MODE_JUMP_FLOOD\n");
		preprocess_modes.push_back("\n#define MODE_JUMP_FLOOD_OPTIMIZED\n");
		preprocess_modes.push_back("\n#define MODE_JUMP_FLOOD_UPSCALE\n");
		preprocess_modes.push_back("\n#define MODE_OCCLUSION\n");
		preprocess_modes.push_back("\n#define MODE_STORE\n");

		sdfgi_shader_preprocess.initialize(preprocess_modes);
		sdfgi_shader_preprocess_shader = sdfgi_shader_preprocess.version_create();

		Vector<String> direct_light_modes;
		direct_light_modes.push_back("\n#define MODE_STATIC\n");
		direct_light_modes.push_back("\n#define MODE_DYNAMIC\n");

		sdfgi_shader_direct_light.initialize(direct_light_modes);
		sdfgi_shader_direct_light_shader = sdfgi_shader_direct_light.version_create();

		Vector<String> integrate_modes;
		integrate_modes.push_back("\n#define MODE_PROCESS\n");
		integrate_modes.push_back("\n#define MODE_STORE\n");
		integrate_modes.push_back("\n#define MODE_SCROLL\n");
		integrate_modes.push_back("\n#define MODE_SCROLL_STORE\n");

		sdfgi_shader_integrate.initialize(integrate_modes);
		sdfgi_shader_integrate_shader = sdfgi_shader_integrate.version_create();

		Vector<String> debug_modes;
		debug_modes.push_back("\n");

		sdfgi_shader_debug.initialize(debug_modes);
		sdfgi_shader_debug_shader_version = sdfgi_shader_debug.version_create();

		Vector<String> debug_probes_modes;
		debug_probes_modes.push_back("\n#define MODE_PROBES\n");
		debug_probes_modes.push_back("\n#define MODE_PROBES\n#define MODE_MULTIVIEW\n");
		debug_probes_modes.push_back("\n#define MODE_VISIBILITY\n");
		debug_probes_modes.push_back("\n#define MODE_VISIBILITY\n#define MODE_MULTIVIEW\n");

		sdfgi_shader_debug_probes.initialize(debug_probes_modes);
		sdfgi_shader_debug_probes_shader_version = sdfgi_shader_debug_probes.version_create();
	}

	sdfgi_ubo = RD::uniform_buffer_create(sizeof(SDFGIData));
	default_voxel_gi_buffer =
		RD::uniform_buffer_create(sizeof(VoxelGIData) * MAX_VOXEL_GI_INSTANCES);

	_initialized = true;
}

using namespace RendererRD;

void Fog::initialize() {}

void Fog::finalize() {}

int Fog::_get_fog_shader_group()
{
	bool use_32_bit_atomics = RD::has_feature(RDC::SUPPORTS_IMAGE_ATOMIC_32_BIT);
	bool use_vulkan_memory_model = RD::has_feature(RDC::SUPPORTS_VULKAN_MEMORY_MODEL);
	if (use_vulkan_memory_model) {
		return use_32_bit_atomics
				   ? SHADER_GROUP_VULKAN_MEMORY_MODEL
				   : SHADER_GROUP_VULKAN_MEMORY_MODEL_NO_ATOMICS;
	}
	else {
		return use_32_bit_atomics ? SHADER_GROUP_BASE
								  : SHADER_GROUP_NO_ATOMICS;
	}
}

int Fog::_get_fog_variant()
{
	bool use_32_bit_atomics = RD::has_feature(RDC::SUPPORTS_IMAGE_ATOMIC_32_BIT);
	bool use_vulkan_memory_model = RD::has_feature(RDC::SUPPORTS_VULKAN_MEMORY_MODEL);
	return (use_vulkan_memory_model ? 2 : 0) + (use_32_bit_atomics ? 0 : 1);
}

int Fog::_get_fog_process_variant(int p_idx)
{
	bool use_32_bit_atomics = RD::has_feature(RDC::SUPPORTS_IMAGE_ATOMIC_32_BIT);
	bool use_vulkan_memory_model = RD::has_feature(RDC::SUPPORTS_VULKAN_MEMORY_MODEL);
	return (use_vulkan_memory_model ? (VOLUMETRIC_FOG_PROCESS_SHADER_MAX * 2)
									: 0) +
		   (use_32_bit_atomics ? 0 : VOLUMETRIC_FOG_PROCESS_SHADER_MAX) +
		   p_idx;
}

/* FOG VOLUMES */

RID Fog::fog_volume_allocate() { return fog_volume_owner.allocate_rid(); }

void Fog::fog_volume_initialize(RID p_rid) { fog_volume_owner.initialize_rid(p_rid, FogVolume({RID(), Vector3(2, 2, 2)}, {RSE::FOG_VOLUME_SHAPE_BOX, Dependency()})); }

void Fog::fog_volume_free(RID p_rid)
{
	FogVolume* fog_volume = fog_volume_owner.get_or_null(p_rid);
	fog_volume->second.second.deleted_notify(p_rid);
	fog_volume_owner.free(p_rid);
}

Dependency* Fog::fog_volume_get_dependency(RID p_fog_volume)
{
	FogVolume* fog_volume = fog_volume_owner.get_or_null(p_fog_volume);
	ERR_FAIL_NULL_V(fog_volume, nullptr);

	return &fog_volume->second.second;
}

void Fog::fog_volume_set_shape(RID p_fog_volume, RSE::FogVolumeShape p_shape)
{
	FogVolume* fog_volume = fog_volume_owner.get_or_null(p_fog_volume);
	ERR_FAIL_NULL(fog_volume);

	if (p_shape == fog_volume->second.first) {
		return;
	}

	fog_volume->second.first = p_shape;
	fog_volume->second.second.changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void Fog::fog_volume_set_size(RID p_fog_volume, const Vector3& p_size)
{
	FogVolume* fog_volume = fog_volume_owner.get_or_null(p_fog_volume);
	ERR_FAIL_NULL(fog_volume);

	fog_volume->first.second = p_size;
	fog_volume->second.second.changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void Fog::fog_volume_set_material(RID p_fog_volume, RID p_material)
{
	FogVolume* fog_volume = fog_volume_owner.get_or_null(p_fog_volume);
	ERR_FAIL_NULL(fog_volume);
	fog_volume->first.first = p_material;
}

RID Fog::fog_volume_get_material(RID p_fog_volume)
{
	FogVolume* fog_volume = fog_volume_owner.get_or_null(p_fog_volume);
	ERR_FAIL_NULL_V(fog_volume, RID());

	return fog_volume->first.first;
}

RSE::FogVolumeShape Fog::fog_volume_get_shape(RID p_fog_volume)
{
	FogVolume* fog_volume = fog_volume_owner.get_or_null(p_fog_volume);
	ERR_FAIL_NULL_V(fog_volume, RSE::FOG_VOLUME_SHAPE_BOX);

	return fog_volume->second.first;
}

AABB Fog::fog_volume_get_aabb(RID p_fog_volume)
{
	FogVolume* fog_volume = fog_volume_owner.get_or_null(p_fog_volume);
	ERR_FAIL_NULL_V(fog_volume, AABB());

	switch (fog_volume->second.first) {
	case RSE::FOG_VOLUME_SHAPE_ELLIPSOID:
	case RSE::FOG_VOLUME_SHAPE_CONE:
	case RSE::FOG_VOLUME_SHAPE_CYLINDER:
	case RSE::FOG_VOLUME_SHAPE_BOX: {
		AABB aabb;
		aabb.position = -fog_volume->first.second / 2;
		aabb.size = fog_volume->first.second;
		return aabb;
	}
	default: {
		// Need some size otherwise will get culled
		return AABB(Vector3(-1, -1, -1), Vector3(2, 2, 2));
	}
	}
}

Vector3 Fog::fog_volume_get_size(RID p_fog_volume)
{
	const FogVolume* fog_volume = fog_volume_owner.get_or_null(p_fog_volume);
	ERR_FAIL_NULL_V(fog_volume, Vector3());
	return fog_volume->first.second;
}

RendererRD::MaterialStorage::ShaderData* Fog::_create_fog_shader_func()
{
	MaterialStorage::ShaderData* shader_data = memnew(MaterialStorage::ShaderData(MaterialStorage::SHADER_TYPE_FOG));
	return shader_data;
}

RendererRD::MaterialStorage::ShaderData* Fog::_create_fog_shader_funcs()
{
	return Fog::_create_fog_shader_func();
}

RendererRD::MaterialStorage::MaterialData* Fog::_create_fog_material_func(FogShaderData* p_shader)
{
	FogMaterialData* material_data = memnew(FogMaterialData);
	material_data->shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

RendererRD::MaterialStorage::MaterialData* Fog::_create_fog_material_funcs(
	RendererRD::MaterialStorage::ShaderData* p_shader)
{
	return Fog::_create_fog_material_func(static_cast<FogShaderData*>(p_shader));
}

RID Fog::fog_volume_instance_create(RID p_fog_volume)
{
	FogVolumeInstance fvi;
	fvi.first.first = p_fog_volume;
	return fog_volume_instance_owner.make_rid(fvi);
}

void Fog::fog_instance_free(RID p_rid) { fog_volume_instance_owner.free(p_rid); }

void Fog::free_fog_shader()
{
	for (int i = 0; i < VOLUMETRIC_FOG_PROCESS_SHADER_MAX; i++) {
		volumetric_fog_process_pipelines[i].free();
	}
	if (volumetric_fog_process_shader_version.is_valid()) {
		volumetric_fog_process_shader.version_free(volumetric_fog_process_shader_version);
	}
	if (volumetric_fog_volume_ubo.is_valid()) {
		RD::free_rid(volumetric_fog_volume_ubo);
	}
	if (volumetric_fog_params_ubo.is_valid()) {
		RD::free_rid(volumetric_fog_params_ubo);
	}
	if (volumetric_fog_default_shader.is_valid()) {
		MaterialStorage::shader_free(volumetric_fog_default_shader);
	}
	if (volumetric_fog_default_material.is_valid()) {
		MaterialStorage::material_free(volumetric_fog_default_material);
	}
}



bool Fog::VolumetricFog::sync_gi_dependent_sets_validity(bool p_ensure_freed)
{
	bool null = gi_dependent_sets_process_uniform_set_density.is_null();
	bool valid = !null && RD::uniform_set_is_valid(
							  gi_dependent_sets_process_uniform_set_density);

#ifdef DEV_ENABLED
	// It's all-or-nothing, or something else has changed that requires dev attention.
	DEV_ASSERT(null == gi_dependent_sets_process_uniform_set.is_null());
	DEV_ASSERT(null == gi_dependent_sets_process_uniform_set2.is_null());
	DEV_ASSERT(
		valid == RD::uniform_set_is_valid(gi_dependent_sets_process_uniform_set));
	DEV_ASSERT(
		valid == RD::uniform_set_is_valid(gi_dependent_sets_process_uniform_set2));
#endif

	if (valid) {
		if (p_ensure_freed) {
			RD::free_rid(gi_dependent_sets_process_uniform_set_density);
			RD::free_rid(gi_dependent_sets_process_uniform_set);
			RD::free_rid(gi_dependent_sets_process_uniform_set2);
			valid = false;
		}
	}

	if (!valid && !null) {
		gi_dependent_sets_process_uniform_set_density = RID();
		gi_dependent_sets_process_uniform_set = RID();
		gi_dependent_sets_process_uniform_set2 = RID();
	}

	return valid;
}

void Fog::VolumetricFog::init(const Vector3i& fog_size, RID p_sky_shader)
{
	width = fog_size.x;
	height = fog_size.y;
	depth = fog_size.z;
	atomic_type = RD::has_feature(RDC::SUPPORTS_IMAGE_ATOMIC_32_BIT)
					  ? RDC::UNIFORM_TYPE_IMAGE
					  : RDC::UNIFORM_TYPE_STORAGE_BUFFER;

	RDC::TextureFormat tf;
	tf.format = RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
	tf.width = fog_size.x;
	tf.height = fog_size.y;
	tf.depth = fog_size.z;
	tf.texture_type = RDC::TEXTURE_TYPE_3D;
	tf.usage_bits = RDC::TEXTURE_USAGE_STORAGE_BIT | RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT;

	light_density_map = RD::texture_create(tf, RDD::TextureView());
	RD::set_resource_name(light_density_map, "Fog light-density map");

	tf.usage_bits = RDC::TEXTURE_USAGE_STORAGE_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT |
					RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT;

	prev_light_density_map = RD::texture_create(tf, RDD::TextureView());
	RD::set_resource_name(
		prev_light_density_map, "Fog previous light-density map");
	RD::texture_clear(prev_light_density_map, Color(0, 0, 0, 0), 0, 1, 0, 1);

	tf.usage_bits = RDC::TEXTURE_USAGE_STORAGE_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT;

	fog_map = RD::texture_create(tf, RDD::TextureView());
	RD::set_resource_name(fog_map, "Fog map");

	if (atomic_type == RDC::UNIFORM_TYPE_STORAGE_BUFFER) {
		Vector<uint8_t> dm;
		dm.resize_initialized(fog_size.x * fog_size.y * fog_size.z * 4);

		density_map = RD::storage_buffer_create(dm.size(), dm);
		RD::set_resource_name(density_map, "Fog density map");
		light_map = RD::storage_buffer_create(dm.size(), dm);
		RD::set_resource_name(light_map, "Fog light map");
		emissive_map = RD::storage_buffer_create(dm.size(), dm);
		RD::set_resource_name(emissive_map, "Fog emissive map");
	}
	else {
		tf.format = RDC::DATA_FORMAT_R32_UINT;
		tf.usage_bits = RDC::TEXTURE_USAGE_STORAGE_BIT | RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT |
						RDC::TEXTURE_USAGE_STORAGE_ATOMIC_BIT;
		density_map = RD::texture_create(tf, RDD::TextureView());
		RD::set_resource_name(density_map, "Fog density map");
		RD::texture_clear(density_map, Color(0, 0, 0, 0), 0, 1, 0, 1);
		light_map = RD::texture_create(tf, RDD::TextureView());
		RD::set_resource_name(light_map, "Fog light map");
		RD::texture_clear(light_map, Color(0, 0, 0, 0), 0, 1, 0, 1);
		emissive_map = RD::texture_create(tf, RDD::TextureView());
		RD::set_resource_name(emissive_map, "Fog emissive map");
		RD::texture_clear(emissive_map, Color(0, 0, 0, 0), 0, 1, 0, 1);
	}

	Vector<RD::Uniform> uniforms;
	{
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.append_id(fog_map);
		uniforms.push_back(u);
	}

	sky_uniform_set = RD::uniform_set_create(
		uniforms, p_sky_shader, RendererRD::SkyRD::SKY_SET_FOG);
}

Fog::VolumetricFog::~VolumetricFog()
{
	RD::free_rid(prev_light_density_map);
	RD::free_rid(light_density_map);
	RD::free_rid(fog_map);
	RD::free_rid(density_map);
	RD::free_rid(light_map);
	RD::free_rid(emissive_map);

	if (fog_uniform_set.is_valid() && RD::uniform_set_is_valid(fog_uniform_set)) {
		RD::free_rid(fog_uniform_set);
	}
	if (copy_uniform_set.is_valid() &&
		RD::uniform_set_is_valid(copy_uniform_set)) {
		RD::free_rid(copy_uniform_set);
	}

	sync_gi_dependent_sets_validity(true);

	if (sdfgi_uniform_set.is_valid() &&
		RD::uniform_set_is_valid(sdfgi_uniform_set)) {
		RD::free_rid(sdfgi_uniform_set);
	}
	if (sky_uniform_set.is_valid() && RD::uniform_set_is_valid(sky_uniform_set)) {
		RD::free_rid(sky_uniform_set);
	}
}

Vector3i Fog::_point_get_position_in_froxel_volume(const Vector3& p_point, float fog_end,
	const Vector2& fog_near_size, const Vector2& fog_far_size, float volumetric_fog_detail_spread,
	const Vector3& fog_size, const Transform3D& p_cam_transform)
{
	Vector3 view_position = p_cam_transform.affine_inverse().xform(p_point);
	view_position.z = MIN(view_position.z, -0.01); // Clamp to the front of camera
	Vector3 fog_position = Vector3(0, 0, 0);

	view_position.y = -view_position.y;
	fog_position.z = -view_position.z / fog_end;
	fog_position.x =
		(view_position.x /
			(2 * (fog_near_size.x * (1.0 - fog_position.z) + fog_far_size.x * fog_position.z))) +
		0.5;
	fog_position.y =
		(view_position.y /
			(2 * (fog_near_size.y * (1.0 - fog_position.z) + fog_far_size.y * fog_position.z))) +
		0.5;
	fog_position.z = Math::pow(float(fog_position.z), float(1.0 / volumetric_fog_detail_spread));
	fog_position = fog_position * fog_size - Vector3(0.5, 0.5, 0.5);

	fog_position = fog_position.clamp(Vector3(), fog_size);

	return Vector3i(fog_position);
}

#include <thirdparty/misc/cubemap_coeffs.h>
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

using namespace RendererRD;

/* CopyEffects */

void CopyEffects::initialize(uint32_t p_raster_effects)
{
	if (data) {
		return;
	}
	data = memnew(Data);
	data->raster_effects = p_raster_effects;
}

void CopyEffects::finalize()
{
	if (!data) {
		return;
	}

	for (int i = 0; i < BLUR_MODE_MAX; i++) {
		data->blur_raster_pipelines[i].clear();
	}
	if (data->blur_raster_shader_version.is_valid()) {
		data->blur_raster_shader.version_free(data->blur_raster_shader_version);
	}
	if (data->blur_raster_glow_sampler.is_valid()) {
		RD::free_rid(data->blur_raster_glow_sampler);
	}

	for (int i = 0; i < COPY_MODE_MAX; i++) {
		data->copy_pipelines[i].free();
	}
	if (data->copy_shader_version.is_valid()) {
		data->copy_shader.version_free(data->copy_shader_version);
	}

	for (int i = 0; i < COPY_TO_FB_MAX; i++) {
		data->copy_to_fb_pipelines[i].clear();
	}
	if (data->copy_to_fb_shader_version.is_valid()) {
		data->copy_to_fb_shader.version_free(data->copy_to_fb_shader_version);
	}

	data->cube_to_dp_pipeline.clear();
	if (data->cube_to_dp_shader_version.is_valid()) {
		data->cube_to_dp_shader.version_free(data->cube_to_dp_shader_version);
	}

	data->cube_to_octmap_pipeline.clear();
	if (data->cube_to_octmap_shader_version.is_valid()) {
		data->cube_to_octmap_shader.version_free(data->cube_to_octmap_shader_version);
	}

	if (data->octmap_downsampler_shader_version.is_valid()) {
		if (data->raster_effects & RASTER_EFFECT_OCTMAP) {
			data->octmap_downsampler_raster_pipeline.clear();
			data->octmap_downsampler_raster_shader.version_free(
				data->octmap_downsampler_shader_version);
		}
		else {
			for (int i = 0; i < DOWNSAMPLER_MODE_COMPUTE_MAX; i++) {
				data->octmap_downsampler_compute_pipelines[i].free();
			}
			data->octmap_downsampler_compute_shader.version_free(
				data->octmap_downsampler_shader_version);
		}
	}

	if (data->filter_shader_version.is_valid()) {
		if (data->raster_effects & RASTER_EFFECT_OCTMAP) {
			for (int i = 0; i < FILTER_MODE_RASTER_MAX; i++) {
				data->filter_raster_pipelines[i].clear();
			}
			data->filter_raster_shader.version_free(data->filter_shader_version);
		}
		else {
			for (int i = 0; i < FILTER_MODE_COMPUTE_MAX; i++) {
				data->filter_compute_pipelines[i].free();
			}
			data->filter_compute_shader.version_free(data->filter_shader_version);
		}
	}
	if (data->filter_coefficient_buffer.is_valid()) {
		RD::free_rid(data->filter_coefficient_buffer);
	}

	if (data->roughness_shader_version.is_valid()) {
		if (data->raster_effects & RASTER_EFFECT_OCTMAP) {
			data->roughness_raster_pipeline.clear();
			data->roughness_raster_shader.version_free(data->roughness_shader_version);
		}
		else {
			for (int i = 0; i < ROUGHNESS_MODE_MAX; i++) {
				data->roughness_compute_pipelines[i].free();
			}
			data->roughness_compute_shader.version_free(data->roughness_shader_version);
		}
	}

	for (int i = 0; i < SPECULAR_MERGE_MAX; i++) {
		data->specular_merge_pipelines[i].clear();
	}
	if (data->specular_merge_shader_version.is_valid()) {
		data->specular_merge_shader.version_free(data->specular_merge_shader_version);
	}

	memdelete(data);
	data = nullptr;
}

void CopyEffects::copy_to_rect(RID p_source_rd_texture, RID p_dest_texture, const Rect2i& p_rect,
	bool p_flip_y, bool p_force_luminance, bool p_all_source, bool p_8_bit_dst, bool p_alpha_to_one,
	bool p_sanitize_inf_nan)
{
}

void CopyEffects::copy_octmap_to_panorama(RID p_source_octmap, RID p_dest_panorama,
	const Size2i& p_panorama_size, float p_lod, bool p_is_array,
	const Size2& p_source_octmap_border_size)
{
}

void CopyEffects::copy_depth_to_rect(RID p_source_rd_texture, RID p_dest_framebuffer,
	const Rect2i& p_rect, bool p_flip_y)
{
}

void CopyEffects::copy_depth_to_rect_and_linearize(RID p_source_rd_texture, RID p_dest_texture,
	const Rect2i& p_rect, bool p_flip_y, float p_z_near, float p_z_far)
{
}

void CopyEffects::copy_to_fb_rect(RID p_source_rd_texture, RID p_dest_framebuffer,
	const Rect2i& p_rect, bool p_flip_y, bool p_force_luminance, bool p_alpha_to_zero, bool p_srgb,
	RID p_secondary, bool p_multiview, bool alpha_to_one, bool p_linear, bool p_normal,
	const Rect2& p_src_rect, float p_linear_luminance_multiplier, bool p_bilinear_filtering)
{
}

void CopyEffects::copy_to_atlas_fb(RID p_source_rd_texture, RID p_dest_framebuffer,
	const Rect2& p_uv_rect, RD::DrawListID p_draw_list, bool p_flip_y, bool p_panorama)
{
}

void CopyEffects::copy_to_drawlist(RD::DrawListID p_draw_list, RD::FramebufferFormatID p_fb_format,
	RID p_source_rd_texture, bool p_linear, float p_linear_luminance_multiplier)
{
}

void CopyEffects::copy_raster(RID p_source_texture, RID p_dest_framebuffer) {}

static constexpr int _compute_dispatch_size(bool p_use_array)
{
	constexpr int SIZE = 320;
	constexpr int GROUP = 64;
	constexpr int LEVELS = 6; // One less than Sky::REAL_TIME_ROUGHNESS_LAYERS.
	int size = 0;
	if (p_use_array) {
		size = SIZE * SIZE * LEVELS;
	}
	else {
		int dim = SIZE;
		for (int i = 0; i < LEVELS && dim >= 2; i++) {
			size += dim * dim;
			dim >>= 1;
		}
	}

	return (size + GROUP - 1) / GROUP;
}

void CopyEffects::gaussian_blur(RID p_source_rd_texture, RID p_texture, const Rect2i& p_region,
	const Size2i& p_size, bool p_8bit_dst)
{
}

void CopyEffects::gaussian_blur_raster(
	RID p_source_rd_texture, RID p_dest_texture, const Rect2i& p_region, const Size2i& p_size)
{
}

void CopyEffects::gaussian_glow(RID p_source_rd_texture, RID p_back_texture, const Size2i& p_size,
	float p_strength, bool p_first_pass, float p_luminance_cap, float p_exposure, float p_bloom,
	float p_hdr_bleed_threshold, float p_hdr_bleed_scale, RID p_auto_exposure,
	float p_auto_exposure_scale)
{
}

void CopyEffects::gaussian_glow_downsample_raster(RID p_source_rd_texture, RID p_dest_texture,
	float p_luminance_multiplier, const Size2i& p_size, float p_strength, bool p_first_pass,
	float p_luminance_cap, float p_exposure, float p_bloom, float p_hdr_bleed_threshold,
	float p_hdr_bleed_scale)
{
}

void CopyEffects::gaussian_glow_upsample_raster(RID p_source_rd_texture, RID p_dest_texture,
	RID p_blend_texture, float p_luminance_multiplier, const Size2i& p_source_size,
	const Size2i& p_dest_size, float p_level, float p_base_strength, bool p_use_debanding)
{
}

void CopyEffects::make_mipmap(RID p_source_rd_texture, RID p_dest_texture, const Size2i& p_size) {}

void CopyEffects::make_mipmap_raster(
	RID p_source_rd_texture, RID p_dest_texture, const Size2i& p_size)
{
}

void CopyEffects::set_color(
	RID p_dest_texture, const Color& p_color, const Rect2i& p_region, bool p_8bit_dst)
{
}

void CopyEffects::set_color_raster(RID p_dest_texture, const Color& p_color, const Rect2i& p_region)
{
}

void CopyEffects::copy_cubemap_to_dp(RID p_source_rd_texture, RID p_dst_framebuffer,
	const Rect2& p_rect, const Vector2& p_dst_size, float p_z_near, float p_z_far, bool p_dp_flip)
{
}

void CopyEffects::copy_cubemap_to_octmap(
	RID p_source_rd_texture, RID p_dst_framebuffer, float p_border_size)
{
}

void CopyEffects::octmap_downsample(
	RID p_source_octmap, RID p_dest_octmap, const Size2i& p_size, float p_border_size)
{
}

void CopyEffects::octmap_downsample_raster(
	RID p_source_octmap, RID p_dest_framebuffer, const Size2i& p_size, float p_border_size)
{
}

void CopyEffects::octmap_filter(
	RID p_source_octmap, const Vector<RID>& p_dest_octmap, bool p_use_array, float p_border_size)
{
}

void CopyEffects::octmap_filter_raster(
	RID p_source_octmap, RID p_dest_framebuffer, uint32_t p_mip_level, float p_border_size)
{
}

void CopyEffects::octmap_roughness(RID p_source_rd_texture, RID p_dest_texture,
	uint32_t p_sample_count, float p_roughness, uint32_t p_source_size, uint32_t p_dest_size,
	float p_border_size)
{
}

void CopyEffects::octmap_roughness_raster(RID p_source_rd_texture, RID p_dest_framebuffer,
	uint32_t p_sample_count, float p_roughness, uint32_t p_source_size, uint32_t p_dest_size,
	float p_border_size)
{
}

void CopyEffects::merge_specular(RID p_dest_framebuffer, RID p_specular, RID p_base,
	RID p_reflection, uint32_t p_view_count)
{
}

/* Resolve */

Resolve::~Resolve()
{
	if (prefer_raster_effects) {
		resolve_raster_shader.version_free(resolve_raster_shader_version);
	}
	else {
		resolve_shader.version_free(resolve_shader_version);
	}
}

void Resolve::resolve_depth(
	RID p_source_depth, RID p_dest_depth, Vector2i p_screen_size, int p_samples)
{
}

void RendererRD::Resolve::resolve_gi(RID p_source_color, RID p_source_depth, RID p_dest_color,
	RID p_dest_depth, RID p_velocity, RID p_normal, Vector2i p_size, int p_samples)
{
}

Resolve::Resolve(bool p_prefer_raster_effects)
{
	prefer_raster_effects = p_prefer_raster_effects;

	if (prefer_raster_effects) {
		Vector<String> modes;
		modes.push_back("\n");

		resolve_raster_shader.initialize(modes);
		resolve_raster_shader_version = resolve_raster_shader.version_create();
	}
	else {
		Vector<String> modes;
		modes.push_back("\n#define MODE_GI\n");
		modes.push_back("\n#define MODE_GI\n#define MODE_VOXEL_GI\n");
		modes.push_back("\n#define MODE_DEPTH\n");

		resolve_shader.initialize(modes);
		resolve_shader_version = resolve_shader.version_create();
	}
}

/* MotionVectorsStore */

MotionVectorsStore::MotionVectorsStore()
{
	Vector<String> modes;
	modes.push_back("");

	motion_shader.initialize(modes);
	shader_version = motion_shader.version_create();
}

MotionVectorsStore::~MotionVectorsStore() { motion_shader.version_free(shader_version); }

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "main/splash.gen.h"
#include "servers/display/display_server.hh"

#ifndef XR_DISABLED
#include "servers/display/display_server.hh"
#endif // XR_DISABLED

using namespace RendererRD;

/* BokehDOF */

BokehDOF::~BokehDOF()
{
	for (int i = 0; i < BOKEH_MAX; i++) {
		compute_pipelines[i].free();
	}

	if (prefer_raster_effects) {
		raster_shader.version_free(shader_version);
	}
	else {
		compute_shader.version_free(shader_version);
	}
}

void RendererRD::BokehDOF::bokeh_dof_compute(const RendererRD::BokehDOF::BokehBuffers& p_buffers,
	RID p_dest_framebuffer, float p_bokeh_size, float p_blur_size, bool p_use_jitter)
{
}

BokehDOF::BokehDOF(bool p_prefer_raster_effects)
{
	prefer_raster_effects = p_prefer_raster_effects;

	Vector<String> modes;
	modes.push_back("\n#define MODE_GEN_BLUR_SIZE\n");
	modes.push_back("\n#define MODE_BOKEH_BOX\n");
	modes.push_back("\n#define MODE_BOKEH_BOX\n#define MODE_NO_WEIGHTS\n");
	modes.push_back("\n#define MODE_BOKEH_HEXAGONAL\n");
	modes.push_back("\n#define MODE_BOKEH_HEXAGONAL\n#define MODE_NO_WEIGHTS\n");
	modes.push_back("\n#define MODE_BOKEH_CIRCULAR\n");
	modes.push_back("\n#define MODE_COMPOSITE\n");

	if (prefer_raster_effects) {
		raster_shader.initialize(modes);
		shader_version = raster_shader.version_create();
	}
	else {
		compute_shader.initialize(modes);
		shader_version = compute_shader.version_create();
	}
}

/* ToneMapper */

ToneMapper::~ToneMapper()
{
	if (using_mobile_version) {
		for (int i = 0; i < TONEMAP_MOBILE_MODE_MAX; i++) {
			tonemap_mobile_pipelines[i].clear();
		}
		tonemap_mobile_shader.version_free(tonemap_mobile_shader_version);
	}
	else {
		for (int i = 0; i < TONEMAP_MODE_MAX; i++) {
			tonemap_pipelines[i].clear();
		}
		tonemap_shader.version_free(tonemap_shader_version);
	}
}

void RendererRD::ToneMapper::tonemapper(
	RID p_source_color, RID p_dst_framebuffer, const TonemapSettings& p_settings)
{
	ERR_FAIL_COND_MSG(using_mobile_version,
		"Can't use the non mobile version of the tonemapper with the Mobile renderer.");

	union {
		uint32_t u32[28];
		float f32[28];
	} pc;
	memset(&pc, 0, sizeof(pc));

	uint32_t flags = 0;
	if (std::get<18>(p_settings)) {
		flags |= TONEMAP_FLAG_USE_BCS;
	}
	pc.f32[0] = std::get<19>(p_settings);
	pc.f32[1] = std::get<20>(p_settings);
	pc.f32[2] = std::get<21>(p_settings);

	if (std::get<0>(p_settings)) {
		flags |= TONEMAP_FLAG_USE_GLOW;
	}
	pc.f32[10] = std::get<2>(p_settings);
	pc.f32[11] = std::get<3>(p_settings);
	for (int i = 0; i < 7; i++) {
		pc.f32[13 + i] = std::get<4>(p_settings)[i];
	}
	pc.u32[8] = uint32_t(std::get<5>(p_settings).x);
	pc.u32[9] = uint32_t(std::get<5>(p_settings).y);
	pc.u32[12] = uint32_t(std::get<1>(p_settings));

	int mode =
		std::get<6>(p_settings) ? TONEMAP_MODE_BICUBIC_GLOW_FILTER : TONEMAP_MODE_NORMAL;
	if (std::get<23>(p_settings)) {
		mode += 2;
	}

	pc.u32[6] = uint32_t(std::get<9>(p_settings));
	pc.f32[24] = std::get<10>(p_settings)[0];
	pc.f32[25] = std::get<10>(p_settings)[1];
	pc.f32[26] = std::get<10>(p_settings)[2];
	pc.f32[27] = std::get<10>(p_settings)[3];

	if (std::get<14>(p_settings)) {
		flags |= TONEMAP_FLAG_USE_AUTO_EXPOSURE;
	}
	pc.f32[20] = std::get<11>(p_settings);
	pc.f32[21] = std::get<12>(p_settings);
	pc.f32[22] = std::get<15>(p_settings);
	pc.f32[23] = std::get<17>(p_settings);
	pc.f32[7] = MAX(std::get<13>(p_settings), 1.0f);

	if (std::get<22>(p_settings)) {
		flags |= TONEMAP_FLAG_USE_COLOR_CORRECTION;
	}
	if (std::get<25>(p_settings)) {
		flags |= TONEMAP_FLAG_USE_FXAA;
	}
	if (std::get<26>(p_settings) == DEBANDING_MODE_8_BIT) {
		flags |= TONEMAP_FLAG_USE_8_BIT_DEBANDING;
	}
	pc.f32[4] = 1.0f / float(MAX(1, std::get<27>(p_settings).x));
	pc.f32[5] = 1.0f / float(MAX(1, std::get<27>(p_settings).y));

	if (std::get<31>(p_settings)) {
		flags |= TONEMAP_FLAG_CONVERT_TO_SRGB;
	}
	pc.u32[3] = flags;

	if (std::get<29>(p_settings) > 1) {
		mode += 4;
	}

	RID default_sampler = RendererRD::MaterialStorage::sampler_rd_get_default(
		RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	RID default_mipmap_sampler = RendererRD::MaterialStorage::sampler_rd_get_default(
		RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
		RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	RID nearest_sampler = RendererRD::MaterialStorage::sampler_rd_get_default(
		RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	RID white_tex = RendererRD::TextureStorage::texture_rd_get_default(
		RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
	RID black_tex = RendererRD::TextureStorage::texture_rd_get_default(
		std::get<29>(p_settings) > 1
			? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
			: RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
	RID white_3d_tex = RendererRD::TextureStorage::texture_rd_get_default(
		RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);

	RD::Uniform u_source_color(RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0,
		Vector<RID>({std::get<30>(p_settings) ? default_sampler : nearest_sampler,
			p_source_color}));

	RD::Uniform u_exposure_texture;
	u_exposure_texture.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_exposure_texture.binding = 0;
	u_exposure_texture.append_id(default_sampler);
	u_exposure_texture.append_id(
		std::get<16>(p_settings).is_valid() ? std::get<16>(p_settings) : white_tex);

	RD::Uniform u_glow_texture;
	u_glow_texture.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_glow_texture.binding = 0;
	u_glow_texture.append_id(default_mipmap_sampler);
	u_glow_texture.append_id(
		std::get<7>(p_settings).is_valid() ? std::get<7>(p_settings) : black_tex);

	RD::Uniform u_glow_map;
	u_glow_map.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_glow_map.binding = 1;
	u_glow_map.append_id(default_mipmap_sampler);
	u_glow_map.append_id(
		std::get<8>(p_settings).is_valid() ? std::get<8>(p_settings) : white_tex);

	RD::Uniform u_color_correction_texture;
	u_color_correction_texture.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
	u_color_correction_texture.binding = 0;
	u_color_correction_texture.append_id(default_sampler);
	u_color_correction_texture.append_id(
		std::get<24>(p_settings).is_valid()
			? std::get<24>(p_settings)
			: (std::get<23>(p_settings) ? white_tex : white_3d_tex));

	RID shader = tonemap_shader.version_get_shader(tonemap_shader_version, mode);
	ERR_FAIL_COND(shader.is_null());

	RD::DrawListID draw_list = RD::draw_list_begin(p_dst_framebuffer);
	RD::draw_list_bind_render_pipeline(draw_list,
		tonemap_pipelines[mode].get_render_pipeline(RDC::INVALID_ID,
			RD::framebuffer_get_format(p_dst_framebuffer), false,
			RD::draw_list_get_current_pass()));
	RD::draw_list_bind_uniform_set(
		draw_list, UniformSetCacheRD::get_cache(shader, 0, u_source_color), 0);
	RD::draw_list_bind_uniform_set(
		draw_list, UniformSetCacheRD::get_cache(shader, 1, u_exposure_texture), 1);
	RD::draw_list_bind_uniform_set(
		draw_list, UniformSetCacheRD::get_cache(shader, 2, u_glow_texture, u_glow_map), 2);
	RD::draw_list_bind_uniform_set(
		draw_list, UniformSetCacheRD::get_cache(shader, 3, u_color_correction_texture), 3);

	RD::draw_list_set_push_constant(draw_list, &pc, sizeof(pc));
	RD::draw_list_draw(draw_list, false, 1u, 3u);
	RD::draw_list_end();
}

void RendererRD::ToneMapper::tonemapper_subpass(long p_subpass, RID p_framebuffer,
	long p_render_pass, const RendererRD::ToneMapper::TonemapSettings& p_settings)
{
}

ToneMapper::ToneMapper(bool p_use_mobile_version)
{
	using_mobile_version = p_use_mobile_version;

	if (using_mobile_version) {
		Vector<String> modes;
		modes.push_back("\n");
		modes.push_back("\n#define USE_1D_LUT\n");
		modes.push_back("\n#define SUBPASS\n");
		modes.push_back("\n#define SUBPASS\n#define USE_1D_LUT\n");
		modes.push_back("\n#define USE_MULTIVIEW\n");
		modes.push_back("\n#define USE_MULTIVIEW\n#define USE_1D_LUT\n");
		modes.push_back("\n#define USE_MULTIVIEW\n#define SUBPASS\n");
		modes.push_back("\n#define USE_MULTIVIEW\n#define SUBPASS\n#define USE_1D_LUT\n");

		tonemap_mobile_shader.initialize(modes);
		if (!RendererCompositorRD::is_xr_enabled()) {
			tonemap_mobile_shader.set_variant_enabled(TONEMAP_MOBILE_MODE_NORMAL_MULTIVIEW, false);
			tonemap_mobile_shader.set_variant_enabled(TONEMAP_MOBILE_MODE_1D_LUT_MULTIVIEW, false);
			tonemap_mobile_shader.set_variant_enabled(TONEMAP_MOBILE_MODE_SUBPASS_MULTIVIEW, false);
			tonemap_mobile_shader.set_variant_enabled(
				TONEMAP_MOBILE_MODE_SUBPASS_1D_LUT_MULTIVIEW, false);
		}
		tonemap_mobile_shader_version = tonemap_mobile_shader.version_create();

		for (int i = 0; i < TONEMAP_MOBILE_MODE_MAX; i++) {
			if (tonemap_mobile_shader.is_variant_enabled(i)) {
				tonemap_mobile_pipelines[i].setup(
					tonemap_mobile_shader.version_get_shader(tonemap_mobile_shader_version, i),
					RDC::RENDER_PRIMITIVE_TRIANGLES, RDC::PipelineRasterizationState(),
					RDC::PipelineMultisampleState(), RDC::PipelineDepthStencilState(),
					RDC::PipelineColorBlendState::create_disabled(), 0);
			}
			else {
				tonemap_mobile_pipelines[i].clear();
			}
		}
	}
	else {
		Vector<String> modes;
		modes.push_back("\n");
		modes.push_back("\n#define USE_GLOW_FILTER_BICUBIC\n");
		modes.push_back("\n#define USE_1D_LUT\n");
		modes.push_back("\n#define USE_GLOW_FILTER_BICUBIC\n#define USE_1D_LUT\n");
		modes.push_back("\n#define USE_MULTIVIEW\n");
		modes.push_back("\n#define USE_MULTIVIEW\n#define USE_GLOW_FILTER_BICUBIC\n");
		modes.push_back("\n#define USE_MULTIVIEW\n#define USE_1D_LUT\n");
		modes.push_back(
			"\n#define USE_MULTIVIEW\n#define USE_GLOW_FILTER_BICUBIC\n#define USE_1D_LUT\n");

		tonemap_shader.initialize(modes);
		if (!RendererCompositorRD::is_xr_enabled()) {
			tonemap_shader.set_variant_enabled(TONEMAP_MODE_NORMAL_MULTIVIEW, false);
			tonemap_shader.set_variant_enabled(TONEMAP_MODE_BICUBIC_GLOW_FILTER_MULTIVIEW, false);
			tonemap_shader.set_variant_enabled(TONEMAP_MODE_1D_LUT_MULTIVIEW, false);
			tonemap_shader.set_variant_enabled(
				TONEMAP_MODE_BICUBIC_GLOW_FILTER_1D_LUT_MULTIVIEW, false);
		}
		tonemap_shader_version = tonemap_shader.version_create();

		for (int i = 0; i < TONEMAP_MODE_MAX; i++) {
			if (tonemap_shader.is_variant_enabled(i)) {
				tonemap_pipelines[i].setup(
					tonemap_shader.version_get_shader(tonemap_shader_version, i),
					RDC::RENDER_PRIMITIVE_TRIANGLES, RDC::PipelineRasterizationState(),
					RDC::PipelineMultisampleState(), RDC::PipelineDepthStencilState(),
					RDC::PipelineColorBlendState::create_disabled(), 0);
			}
			else {
				tonemap_pipelines[i].clear();
			}
		}
	}
}

/* Luminance */

Luminance::~Luminance()
{
	if (prefer_raster_effects) {
		luminance_reduce_raster_shader.version_free(luminance_reduce_raster_shader_version);
	}
	else {
		luminance_reduce_shader.version_free(luminance_reduce_shader_version);
	}
}

void Luminance::LuminanceBuffers::set_prefer_raster_effects(bool p_prefer_raster_effects)
{
	prefer_raster_effects = p_prefer_raster_effects;
}

void Luminance::LuminanceBuffers::configure(RenderSceneBuffersRD* p_render_buffers)
{
	Size2i internal_size = p_render_buffers->get_internal_size();
	int w = internal_size.x;
	int h = internal_size.y;

	while (true) {
		w = MAX(w / 8, 1);
		h = MAX(h / 8, 1);

		RDC::TextureFormat tf;
		tf.format = RDC::DATA_FORMAT_R32_SFLOAT;
		tf.width = w;
		tf.height = h;

		bool final = w == 1 && h == 1;

		if (prefer_raster_effects) {
			tf.usage_bits =
				RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT;
		}
		else {
			tf.usage_bits = RDC::TEXTURE_USAGE_STORAGE_BIT;
		}

		if (final) {
			tf.usage_bits |= RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT;
		}

		RID texture = RD::texture_create(tf, RDD::TextureView());
		reduce.push_back(texture);

		if (final) {
			current = RD::texture_create(tf, RDD::TextureView());
			RD::texture_clear(current, Color(0.0, 0.0, 0.0), 0u, 1u, 0u, 1u);
			break;
		}
	}
}

void Luminance::LuminanceBuffers::free_data()
{
	for (int i = 0; i < reduce.size(); i++) {
		RD::free_rid(reduce[i]);
	}
	reduce.clear();

	if (current.is_valid()) {
		RD::free_rid(current);
		current = RID();
	}
}

Ref<Luminance::LuminanceBuffers> Luminance::get_luminance_buffers(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	if (p_render_buffers->has_custom_data(RB_LUMINANCE_BUFFERS)) {
		return p_render_buffers->get_custom_data(RB_LUMINANCE_BUFFERS);
	}

	Ref<LuminanceBuffers> buffers;
	buffers.instantiate();
	buffers->set_prefer_raster_effects(prefer_raster_effects);
	buffers->configure(p_render_buffers.ptr());

	p_render_buffers->set_custom_data(RB_LUMINANCE_BUFFERS, buffers);

	return buffers;
}

RID Luminance::get_current_luminance_buffer(Ref<RenderSceneBuffersRD> p_render_buffers)
{
	if (p_render_buffers->has_custom_data(RB_LUMINANCE_BUFFERS)) {
		Ref<LuminanceBuffers> buffers = p_render_buffers->get_custom_data(RB_LUMINANCE_BUFFERS);
		return buffers->current;
	}

	return RID();
}

void RendererRD::Luminance::luminance_reduction(RID p_source_texture, Vector2i p_size,
	Ref<RendererRD::Luminance::LuminanceBuffers> p_buffers, float p_min_luminance,
	float p_max_luminance, float p_frame_time, bool p_immediate)
{
}

Luminance::Luminance(bool p_prefer_raster_effects)
{
	prefer_raster_effects = p_prefer_raster_effects;
	if (prefer_raster_effects) {
		Vector<String> modes;
		modes.push_back("\n#define READ_FIRST\n");
		modes.push_back("\n");
		modes.push_back("\n#define WRITE_FINAL\n");

		luminance_reduce_raster_shader.initialize(modes);
		luminance_reduce_raster_shader_version = luminance_reduce_raster_shader.version_create();
	}
	else {
		Vector<String> modes;
		modes.push_back("\n#define READ_FIRST\n");
		modes.push_back("\n");
		modes.push_back("\n#define WRITE_FINAL\n");

		luminance_reduce_shader.initialize(modes);
		luminance_reduce_shader_version = luminance_reduce_shader.version_create();

		for (int i = 0; i < LUMINANCE_REDUCE_MAX; i++) {
			luminance_reduce_pipelines[i] = RD::compute_pipeline_create(
				luminance_reduce_shader.version_get_shader(luminance_reduce_shader_version, i));
		}
	}
}

/* SMAA */

SMAA::~SMAA()
{
	RD::free_rid(search_tex);
	RD::free_rid(area_tex);

	edge_shader.version_free(edge_shader_version);
	weight_shader.version_free(weight_shader_version);
	blend_shader.version_free(blend_shader_version);
}

void SMAA::allocate_render_targets(Ref<RenderSceneBuffersRD> p_render_buffers)
{
	RSE::ViewportScaling3DType scaling_type =
		RSE::scaling_3d_mode_type(p_render_buffers->get_scaling_3d_mode());
	bool use_upscaled_texture = p_render_buffers->has_upscaled_texture() &&
								scaling_type == RSE::VIEWPORT_SCALING_3D_TYPE_TEMPORAL;
	Size2i full_size = use_upscaled_texture ? p_render_buffers->get_target_size()
											: p_render_buffers->get_internal_size();

	// As we're not clearing these, and render buffers will return the cached texture if it already
	// exists, we don't first check has_texture here.

	p_render_buffers->create_texture(RB_SCOPE_SMAA, RB_EDGES, RDC::DATA_FORMAT_R8G8_UNORM,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT,
		RDC::TEXTURE_SAMPLES_1, full_size, 1, 1, true, true);
	p_render_buffers->create_texture(RB_SCOPE_SMAA, RB_BLEND, RDC::DATA_FORMAT_R8G8B8A8_UNORM,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT,
		RDC::TEXTURE_SAMPLES_1, full_size, 1, 1, true, true);
	p_render_buffers->create_texture(RB_SCOPE_SMAA, RB_STENCIL, stencil_format,
		RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, RDC::TEXTURE_SAMPLES_1, full_size, 1, 1,
		true, true);
}

void RendererRD::SMAA::process(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_dest_framebuffer,
	RID p_source_color, bool p_use_srgb)
{
}

SMAA::SMAA()
{
	edge_detection_threshold = 0.1f;

	// 1. Shaders initialization
	Vector<String> edge_modes;
	edge_modes.push_back("\n#define COLOR_EDGE_DETECTION\n");
	edge_modes.push_back("\n#define LUMA_EDGE_DETECTION\n");

	edge_shader.initialize(edge_modes);
	edge_shader_version = edge_shader.version_create();

	Vector<String> empty_modes;
	empty_modes.push_back("\n");

	weight_shader.initialize(empty_modes);
	weight_shader_version = weight_shader.version_create();

	Vector<String> blend_modes;
	blend_modes.push_back("\n");
	blend_modes.push_back("\n#define USE_8_BIT_DEBANDING\n");
	blend_modes.push_back("\n#define USE_10_BIT_DEBANDING\n");

	blend_shader.initialize(blend_modes);
	blend_shader_version = blend_shader.version_create();

	// 2. Load precomputed search texture from embedded PNG
	{
		Vector<uint8_t> png_data;
		png_data.resize(sizeof(search_tex_png));
		memcpy(png_data.ptrw(), search_tex_png, sizeof(search_tex_png));

		Ref<Image> img = memnew(Image);
		img->load_png_from_buffer(png_data);

		RDC::TextureFormat tf;
		tf.format = RDC::DATA_FORMAT_R8_UNORM;
		tf.width = img->get_width();
		tf.height = img->get_height();
		tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;

		Vector<Vector<uint8_t>> data_slices;
		data_slices.push_back(img->get_data());

		search_tex = RD::texture_create(tf, RDD::TextureView(), data_slices);
	}

	// 3. Load precomputed area texture from embedded PNG
	{
		Vector<uint8_t> png_data;
		png_data.resize(sizeof(area_tex_png));
		memcpy(png_data.ptrw(), area_tex_png, sizeof(area_tex_png));

		Ref<Image> img = memnew(Image);
		img->load_png_from_buffer(png_data);

		RDC::TextureFormat tf;
		tf.format = RDC::DATA_FORMAT_R8G8_UNORM;
		tf.width = img->get_width();
		tf.height = img->get_height();
		tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;

		Vector<Vector<uint8_t>> data_slices;
		data_slices.push_back(img->get_data());

		area_tex = RD::texture_create(tf, RDD::TextureView(), data_slices);
	}
}

/* DebugEffects */

void DebugEffects::_create_frustum_arrays()
{
	if (frustum_vertex_buffer.is_null()) {
		// Create vertex buffer, but don't put data in it yet
		frustum_vertex_buffer = RD::vertex_buffer_create(8 * sizeof(float) * 3, Vector<uint8_t>());

		Vector<RDC::VertexAttribute> attributes;
		Vector<RID> buffers;
		RDC::VertexAttribute vd;

		vd.location = 0;
		vd.stride = sizeof(float) * 3;
		vd.format = RDC::DATA_FORMAT_R32G32B32_SFLOAT;

		attributes.push_back(vd);
		buffers.push_back(frustum_vertex_buffer);

		frustum_vertex_format = RD::vertex_format_create(attributes);
		frustum_vertex_array = RD::vertex_array_create(8, frustum_vertex_format, buffers);
	}

	if (frustum_index_buffer.is_null()) {
		uint16_t indices[6 * 2 * 3] = {
			// Far
			0, 1, 2, // FLT, FLB, FRT
			1, 3, 2, // FLB, FRB, FRT
			// Near
			4, 6, 5, // NLT, NRT, NLB
			6, 7, 5, // NRT, NRB, NLB
			// Left
			0, 4, 1, // FLT, NLT, FLB
			4, 5, 1, // NLT, NLB, FLB
			// Right
			6, 2, 7, // NRT, FRT, NRB
			2, 3, 7, // FRT, FRB, NRB
			// Top
			0, 2, 4, // FLT, FRT, NLT
			2, 6, 4, // FRT, NRT, NLT
			// Bottom
			5, 7, 1, // NLB, NRB, FLB,
			7, 3, 1	 // NRB, FRB, FLB
		};

		// Create our index_array
		PackedByteArray data;
		data.resize(6 * 2 * 3 * 2);
		{
			uint8_t* w = data.ptrw();
			uint16_t* p16 = (uint16_t*)w;
			for (int i = 0; i < 6 * 2 * 3; i++) {
				*p16 = indices[i];
				p16++;
			}
		}
		frustum_index_buffer =
			RD::index_buffer_create(6 * 2 * 3, RDC::INDEX_BUFFER_FORMAT_UINT16, data);
		frustum_index_array = RD::index_array_create(frustum_index_buffer, 0, 6 * 2 * 3);
	}

	if (frustum_lines_buffer.is_null()) {
		uint16_t indices[12 * 2] = {
			0, 1, // FLT - FLB
			1, 3, // FLB - FRB
			3, 2, // FRB - FRT
			2, 0, // FRT - FLT

			4, 6, // NLT - NRT
			6, 7, // NRT - NRB
			7, 5, // NRB - NLB
			5, 4, // NLB - NLT

			0, 4, // FLT - NLT
			1, 5, // FLB - NLB
			2, 6, // FRT - NRT
			3, 7  // FRB - NRB
		};

		// Create our lines_array
		PackedByteArray data;
		data.resize(12 * 2 * 2);
		{
			uint8_t* w = data.ptrw();
			uint16_t* p16 = (uint16_t*)w;
			for (int i = 0; i < 12 * 2; i++) {
				*p16 = indices[i];
				p16++;
			}
		}
		frustum_lines_buffer =
			RD::index_buffer_create(12 * 2, RDC::INDEX_BUFFER_FORMAT_UINT16, data);
		frustum_lines_array = RD::index_array_create(frustum_lines_buffer, 0, 12 * 2);
	}
}

DebugEffects::DebugEffects()
{
	// 1. Initialize frustum geometry buffers
	_create_frustum_arrays();

	// 2. Shadow frustum shader & version
	Vector<String> shadow_frustum_modes;
	shadow_frustum_modes.push_back("\n#define MODE_TRANSPARENT\n");
	shadow_frustum_modes.push_back("\n#define MODE_WIREFRAME\n");

	shadow_frustum_shader.initialize(shadow_frustum_modes);
	shadow_frustum_shader_version = shadow_frustum_shader.version_create();

	// 3. Motion vectors shader & version
	Vector<String> motion_vectors_modes;
	motion_vectors_modes.push_back("\n");

	motion_vectors_shader.initialize(motion_vectors_modes);
	motion_vectors_shader_version = motion_vectors_shader.version_create();
}

DebugEffects::~DebugEffects()
{
	shadow_frustum_shader.version_free(shadow_frustum_shader_version);

	// Destroy vertex buffer and array.
	if (frustum_vertex_buffer.is_valid()) {
		RD::free_rid(frustum_vertex_buffer); // Array gets freed as dependency.
	}

	// Destroy index buffer and array,
	if (frustum_index_buffer.is_valid()) {
		RD::free_rid(frustum_index_buffer); // Array gets freed as dependency.
	}

	// Destroy lines buffer and array.
	if (frustum_lines_buffer.is_valid()) {
		RD::free_rid(frustum_lines_buffer); // Array gets freed as dependency.
	}

	motion_vectors_shader.version_free(motion_vectors_shader_version);
}

void RendererRD::DebugEffects::draw_shadow_frustum(RID p_dest_framebuffer,
	const Projection& p_projection, const Transform3D& p_transform, RID p_depth, Rect2 p_rect)
{
}

void RendererRD::DebugEffects::draw_motion_vectors(RID p_velocity, RID p_depth, RID p_dest_fb,
	const Projection& p_current_projection, const Transform3D& p_current_transform,
	const Projection& p_previous_projection, const Transform3D& p_previous_transform,
	Size2i p_resolution)
{
}

/* VRS */

VRS::~VRS() { shader.version_free(shader_version); }

Size2i VRS::get_vrs_texture_size(const Size2i p_base_size) const
{
	Size2i vrs_texel_size = RD::vrs_get_texel_size();
	return Size2i((p_base_size.x + vrs_texel_size.x - 1) / vrs_texel_size.x,
		(p_base_size.y + vrs_texel_size.y - 1) / vrs_texel_size.y);
}

void VRS::update_vrs_texture(RID p_vrs_fb, RID p_render_target)
{
	RSE::ViewportVRSMode vrs_mode =
		RendererRD::TextureStorage::render_target_get_vrs_mode(p_render_target);
	RSE::ViewportVRSUpdateMode vrs_update_mode =
		RendererRD::TextureStorage::render_target_get_vrs_update_mode(p_render_target);

	if (vrs_mode != RSE::VIEWPORT_VRS_DISABLED &&
		vrs_update_mode != RSE::VIEWPORT_VRS_UPDATE_DISABLED) {
		RD::draw_command_begin_label("VRS Setup");

		if (vrs_mode == RSE::VIEWPORT_VRS_TEXTURE) {
			RID vrs_texture =
				RendererRD::TextureStorage::render_target_get_vrs_texture(p_render_target);
			if (vrs_texture.is_valid()) {
				RID rd_texture = RendererRD::TextureStorage::texture_get_rd_texture(vrs_texture);
				int layers = RendererRD::TextureStorage::texture_get_layers(vrs_texture);
				if (rd_texture.is_valid()) {
					// Copy into our density buffer
					copy_vrs(rd_texture, p_vrs_fb, layers > 1);
				}
			}
#ifndef XR_DISABLED
		}
		else if (vrs_mode == RSE::VIEWPORT_VRS_XR) {
			Ref<XRInterface> interface = XRServer::get_primary_interface();
			if (interface.is_valid() &&
				interface->get_vrs_texture_format() == XRInterface::XR_VRS_TEXTURE_FORMAT_UNIFIED) {
				RID vrs_texture = interface->get_vrs_texture();
				if (vrs_texture.is_valid()) {
					RID rd_texture =
						RendererRD::TextureStorage::texture_get_rd_texture(vrs_texture);
					int layers = RendererRD::TextureStorage::texture_get_layers(vrs_texture);

					if (rd_texture.is_valid()) {
						// Copy into our density buffer
						copy_vrs(rd_texture, p_vrs_fb, layers > 1);
					}
				}
			}
#endif // XR_DISABLED
		}

		if (vrs_update_mode == RSE::VIEWPORT_VRS_UPDATE_ONCE) {
			RendererRD::TextureStorage::render_target_set_vrs_update_mode(
				p_render_target, RSE::VIEWPORT_VRS_UPDATE_DISABLED);
		}

		RD::draw_command_end_label();
	}
}

void RendererRD::VRS::copy_vrs(RID p_source, RID p_dest, bool p_is_mobile) {}

VRS::VRS()
{
	Vector<String> modes;
	modes.push_back("\n");
	shader.initialize(modes);
	shader_version = shader.version_create();
}

#include "servers/display/display_server.hh"

using namespace RendererRD;

static _FORCE_INLINE_ void store_camera(const Projection& p_mtx, float* p_array)
{
	for (int i = 0; i < 4; i++) {
		for (int j = 0; j < 4; j++) {
			p_array[i * 4 + j] = p_mtx.columns[i][j];
		}
	}
}

void SSEffects::initialize()
{
	if (data) {
		return;
	}
	data = memnew(Data);
}

void SSEffects::finalize()
{
	if (!data) {
		return;
	}

	{
		// Cleanup SS Reflections
		for (int i = 0; i < SCREEN_SPACE_REFLECTION_DOWNSAMPLE_MAX; i++) {
			data->ssr_downsample_pipelines[i].free();
		}
		for (int i = 0; i < SCREEN_SPACE_REFLECTION_HIZ_MAX; i++) {
			data->ssr_hiz_pipelines[i].free();
		}
		data->ssr_ssr_pipeline.free();
		data->ssr_filter_pipeline.free();
		data->ssr_resolve_pipeline.free();

		if (data->ssr_downsample_shader_version.is_valid()) {
			data->ssr_downsample_shader.version_free(data->ssr_downsample_shader_version);
		}
		if (data->ssr_hiz_shader_version.is_valid()) {
			data->ssr_hiz_shader.version_free(data->ssr_hiz_shader_version);
		}
		if (data->ssr_ssr_shader_version.is_valid()) {
			data->ssr_ssr_shader.version_free(data->ssr_ssr_shader_version);
		}
		if (data->ssr_filter_shader_version.is_valid()) {
			data->ssr_filter_shader.version_free(data->ssr_filter_shader_version);
		}
		if (data->ssr_resolve_shader_version.is_valid()) {
			data->ssr_resolve_shader.version_free(data->ssr_resolve_shader_version);
		}

		if (data->ssr_ubo.is_valid()) {
			RD::free_rid(data->ssr_ubo);
		}
	}

	{
		// Cleanup SS downsampler
		for (int i = 0; i < SS_EFFECTS_MAX; i++) {
			data->ss_effects_pipelines[i].free();
		}

		if (data->ss_effects_downsample_shader_version.is_valid()) {
			data->ss_effects_downsample_shader.version_free(
				data->ss_effects_downsample_shader_version);
		}

		if (data->ss_effects_mirror_sampler.is_valid()) {
			RD::free_rid(data->ss_effects_mirror_sampler);
		}
		if (data->ss_effects_gather_constants_buffer.is_valid()) {
			RD::free_rid(data->ss_effects_gather_constants_buffer);
		}
	}

	{
		// Cleanup SSIL
		for (int i = 0; i < SSIL_MAX; i++) {
			data->ssil_pipelines[i].free();
		}

		if (data->ssil_blur_shader_version.is_valid()) {
			data->ssil_blur_shader.version_free(data->ssil_blur_shader_version);
		}
		if (data->ssil_gather_shader_version.is_valid()) {
			data->ssil_gather_shader.version_free(data->ssil_gather_shader_version);
		}
		if (data->ssil_interleave_shader_version.is_valid()) {
			data->ssil_interleave_shader.version_free(data->ssil_interleave_shader_version);
		}
		if (data->ssil_importance_map_shader_version.is_valid()) {
			data->ssil_importance_map_shader.version_free(data->ssil_importance_map_shader_version);
		}

		if (data->ssil_importance_map_load_counter.is_valid()) {
			RD::free_rid(data->ssil_importance_map_load_counter);
		}
		if (data->ssil_projection_uniform_buffer.is_valid()) {
			RD::free_rid(data->ssil_projection_uniform_buffer);
		}
	}

	{
		// Cleanup SSAO
		for (int i = 0; i < SSAO_MAX; i++) {
			data->ssao_pipelines[i].free();
		}

		if (data->ssao_blur_shader_version.is_valid()) {
			data->ssao_blur_shader.version_free(data->ssao_blur_shader_version);
		}
		if (data->ssao_gather_shader_version.is_valid()) {
			data->ssao_gather_shader.version_free(data->ssao_gather_shader_version);
		}
		if (data->ssao_interleave_shader_version.is_valid()) {
			data->ssao_interleave_shader.version_free(data->ssao_interleave_shader_version);
		}
		if (data->ssao_importance_map_shader_version.is_valid()) {
			data->ssao_importance_map_shader.version_free(data->ssao_importance_map_shader_version);
		}

		if (data->ssao_importance_map_load_counter.is_valid()) {
			RD::free_rid(data->ssao_importance_map_load_counter);
		}
	}

	{
		// Cleanup Subsurface scattering
		for (int i = 0; i < SUBSURFACE_SCATTERING_MODE_MAX; i++) {
			data->sss_pipelines[i].free();
		}

		if (data->sss_shader_version.is_valid()) {
			data->sss_shader.version_free(data->sss_shader_version);
		}
	}

	memdelete(data);
	data = nullptr;
}

void SSEffects::allocate_last_frame_buffer(
	Ref<RenderSceneBuffersRD> p_render_buffers, bool p_use_ssil, bool p_use_ssr)
{
	ERR_FAIL_NULL(data);

	Size2i last_frame_size = p_render_buffers->get_internal_size();
	uint32_t mipmaps = 1;
	uint32_t view_count = p_render_buffers->get_view_count();

	if (!p_use_ssil && p_use_ssr && data->ssr_half_size) {
		last_frame_size /= 2;
	}

	if (p_use_ssil) {
		mipmaps = 6;
	}

	bool should_create = true;
	bool has_texture = p_render_buffers->has_texture(RB_SCOPE_SSLF, RB_LAST_FRAME);

	if (has_texture) {
		RID last_frame_texture = p_render_buffers->get_texture(RB_SCOPE_SSLF, RB_LAST_FRAME);
		RDC::TextureFormat texture_format = RD::texture_get_format(last_frame_texture);
		should_create = texture_format.width != (uint32_t)last_frame_size.width ||
						texture_format.height != (uint32_t)last_frame_size.height ||
						texture_format.mipmaps != mipmaps ||
						texture_format.array_layers != view_count;
	}

	if (should_create) {
		if (has_texture) {
			p_render_buffers->clear_context(RB_SCOPE_SSLF);
		}

		RID last_frame_texture = p_render_buffers->create_texture(RB_SCOPE_SSLF, RB_LAST_FRAME,
			RDC::DATA_FORMAT_R16G16B16A16_SFLOAT,
			RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT |
				RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT,
			RDC::TEXTURE_SAMPLES_1, last_frame_size, view_count, mipmaps);
		RD::texture_clear(last_frame_texture, Color(0, 0, 0, 0), 0, mipmaps, 0, view_count);
	}
}

void SSEffects::copy_internal_texture_to_last_frame(Ref<RenderSceneBuffersRD> p_render_buffers)
{
	ERR_FAIL_NULL(data);

	uint32_t mipmaps = p_render_buffers->get_texture_format(RB_SCOPE_SSLF, RB_LAST_FRAME).mipmaps;
	for (uint32_t v = 0; v < p_render_buffers->get_view_count(); v++) {
		for (uint32_t m = 0; m < mipmaps; m++) {
			RID source;
			if (m == 0) {
				source = p_render_buffers->get_internal_texture(v);
			}
			else {
				source =
					p_render_buffers->get_texture_slice(RB_SCOPE_SSLF, RB_LAST_FRAME, v, m - 1);
			}

			RID dest = p_render_buffers->get_texture_slice(RB_SCOPE_SSLF, RB_LAST_FRAME, v, m);

			Size2i source_size = RD::texture_size(source);
			Size2i dest_size = RD::texture_size(dest);

			if (m == 0 && source_size == dest_size) {
				CopyEffects::copy_to_rect(source, dest, Rect2i(Vector2i(), source_size), false,
					false, false, false, false, true);
			}
			else {
				CopyEffects::make_mipmap(source, dest, dest_size);
			}
		}
	}
}

/* SSIL */

void SSEffects::ssil_set_quality(RSE::EnvironmentSSILQuality p_quality, bool p_half_size,
	float p_adaptive_target, int p_blur_passes, float p_fadeout_from, float p_fadeout_to)
{
	ERR_FAIL_NULL(data);

	data->ssil_quality = p_quality;
	data->ssil_half_size = p_half_size;
	data->ssil_adaptive_target = p_adaptive_target;
	data->ssil_blur_passes = p_blur_passes;
	data->ssil_fadeout_from = p_fadeout_from;
	data->ssil_fadeout_to = p_fadeout_to;
}

void SSEffects::ssil_allocate_buffers(Ref<RenderSceneBuffersRD> p_render_buffers,
	SSRenderBuffers& p_ssil_buffers, const Size2i& p_full_screen_size)
{
	ERR_FAIL_NULL(data);

	if (p_ssil_buffers.first != data->ssil_half_size) {
		p_render_buffers->clear_context(RB_SCOPE_SSIL);
	}

	p_ssil_buffers.first = data->ssil_half_size;
	if (p_ssil_buffers.first) {
		p_ssil_buffers.second.first = Size2i((p_full_screen_size.x + 3) / 4, (p_full_screen_size.y + 3) / 4);
		p_ssil_buffers.second.second = Size2i((p_full_screen_size.x + 7) / 8, (p_full_screen_size.y + 7) / 8);
	}
	else {
		p_ssil_buffers.second.first = Size2i((p_full_screen_size.x + 1) / 2, (p_full_screen_size.y + 1) / 2);
		p_ssil_buffers.second.second = Size2i((p_full_screen_size.x + 3) / 4, (p_full_screen_size.y + 3) / 4);
	}

	uint32_t view_count = p_render_buffers->get_view_count();
	Size2i full_size = p_ssil_buffers.second.first;
	Size2i half_size = p_ssil_buffers.second.second;

	// We create our intermediate and final results as render buffers.
	// These are automatically cached and cleaned up when our viewport resizes
	// or when our viewport gets destroyed.

	if (!p_render_buffers->has_texture(
			RB_SCOPE_SSIL, RB_FINAL)) { // We don't strictly have to check if it exists but we only
										// want to clear it when we create it...
		RID final = p_render_buffers->create_texture(RB_SCOPE_SSIL, RB_FINAL,
			RDC::DATA_FORMAT_R16G16B16A16_SFLOAT,
			RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT |
				RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT);
		RD::texture_clear(final, Color(0, 0, 0, 0), 0, 1, 0, view_count);
	}

	// As we're not clearing these, and render buffers will return the cached texture if it already
	// exists, we don't first check has_texture here

	p_render_buffers->create_texture(RB_SCOPE_SSIL, RB_DEINTERLEAVED,
		RDC::DATA_FORMAT_R16G16B16A16_SFLOAT,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		full_size, 4 * view_count);
	p_render_buffers->create_texture(RB_SCOPE_SSIL, RB_DEINTERLEAVED_PONG,
		RDC::DATA_FORMAT_R16G16B16A16_SFLOAT,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		full_size, 4 * view_count);
	p_render_buffers->create_texture(RB_SCOPE_SSIL, RB_EDGES, RDC::DATA_FORMAT_R8_UNORM,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		full_size, 4 * view_count);
	p_render_buffers->create_texture(RB_SCOPE_SSIL, RB_IMPORTANCE_MAP, RDC::DATA_FORMAT_R8_UNORM,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		half_size);
	p_render_buffers->create_texture(RB_SCOPE_SSIL, RB_IMPORTANCE_PONG, RDC::DATA_FORMAT_R8_UNORM,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		half_size);
}

void SSEffects::ssao_set_quality(RSE::EnvironmentSSAOQuality p_quality, bool p_half_size,
	float p_adaptive_target, int p_blur_passes, float p_fadeout_from, float p_fadeout_to)
{
	ERR_FAIL_NULL(data);

	data->ssao_quality = p_quality;
	data->ssao_half_size = p_half_size;
	data->ssao_adaptive_target = p_adaptive_target;
	data->ssao_blur_passes = p_blur_passes;
	data->ssao_fadeout_from = p_fadeout_from;
	data->ssao_fadeout_to = p_fadeout_to;
}

void SSEffects::ssao_allocate_buffers(Ref<RenderSceneBuffersRD> p_render_buffers,
	SSRenderBuffers& p_ssao_buffers, const Size2i& p_full_screen_size)
{
	ERR_FAIL_NULL(data);

	if (p_ssao_buffers.first != data->ssao_half_size) {
		p_render_buffers->clear_context(RB_SCOPE_SSAO);
	}

	p_ssao_buffers.first = data->ssao_half_size;
	if (data->ssao_half_size) {
		p_ssao_buffers.second.first = Size2i((p_full_screen_size.x + 3) / 4, (p_full_screen_size.y + 3) / 4);
		p_ssao_buffers.second.second = Size2i((p_full_screen_size.x + 7) / 8, (p_full_screen_size.y + 7) / 8);
	}
	else {
		p_ssao_buffers.second.first = Size2i((p_full_screen_size.x + 1) / 2, (p_full_screen_size.y + 1) / 2);
		p_ssao_buffers.second.second = Size2i((p_full_screen_size.x + 3) / 4, (p_full_screen_size.y + 3) / 4);
	}

	uint32_t view_count = p_render_buffers->get_view_count();
	Size2i full_size = p_ssao_buffers.second.first;
	Size2i half_size = p_ssao_buffers.second.second;

	// As we're not clearing these, and render buffers will return the cached texture if it already
	// exists, we don't first check has_texture here

	p_render_buffers->create_texture(RB_SCOPE_SSAO, RB_DEINTERLEAVED, RDC::DATA_FORMAT_R8G8_UNORM,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		full_size, 4 * view_count);
	p_render_buffers->create_texture(RB_SCOPE_SSAO, RB_DEINTERLEAVED_PONG,
		RDC::DATA_FORMAT_R8G8_UNORM, RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT,
		RDC::TEXTURE_SAMPLES_1, full_size, 4 * view_count);
	p_render_buffers->create_texture(RB_SCOPE_SSAO, RB_IMPORTANCE_MAP, RDC::DATA_FORMAT_R8_UNORM,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		half_size);
	p_render_buffers->create_texture(RB_SCOPE_SSAO, RB_IMPORTANCE_PONG, RDC::DATA_FORMAT_R8_UNORM,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		half_size);
	p_render_buffers->create_texture(RB_SCOPE_SSAO, RB_FINAL, RDC::DATA_FORMAT_R8_UNORM,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1);
}

void SSEffects::ssr_set_half_size(bool p_half_size)
{
	ERR_FAIL_NULL(data);
	data->ssr_half_size = p_half_size;
}

void SSEffects::ssr_allocate_buffers(Ref<RenderSceneBuffersRD> p_render_buffers,
	SSRRenderBuffers& p_ssr_buffers, const RDC::DataFormat p_color_format)
{
	ERR_FAIL_NULL(data);

	if (p_ssr_buffers.second.second != data->ssr_half_size) {
		p_render_buffers->clear_context(RB_SCOPE_SSR);
	}

	Vector2i internal_size = p_render_buffers->get_internal_size();
	p_ssr_buffers.first = data->ssr_half_size ? (internal_size / 2) : internal_size;

	uint32_t cur_width = p_ssr_buffers.first.width;
	uint32_t cur_height = p_ssr_buffers.first.height;
	p_ssr_buffers.second.first = 1;

	while (cur_width > 1 && cur_height > 1) {
		if (cur_width > 1) {
			cur_width /= 2;
		}
		if (cur_height > 1) {
			cur_height /= 2;
		}
		++p_ssr_buffers.second.first;
	}

	p_ssr_buffers.second.second = data->ssr_half_size;

	uint32_t view_count = p_render_buffers->get_view_count();

	if (data->ssr_half_size) {
		p_render_buffers->create_texture(RB_SCOPE_SSR, RB_NORMAL_ROUGHNESS,
			RDC::DATA_FORMAT_R8G8B8A8_UNORM,
			RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
			p_ssr_buffers.first, view_count);
	}

	p_render_buffers->create_texture(RB_SCOPE_SSR, RB_HIZ, RDC::DATA_FORMAT_R32_SFLOAT,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		p_ssr_buffers.first, view_count, p_ssr_buffers.second.first);
	p_render_buffers->create_texture(RB_SCOPE_SSR, RB_SSR, p_color_format,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		p_ssr_buffers.first, view_count, p_ssr_buffers.second.first);
	p_render_buffers->create_texture(RB_SCOPE_SSR, RB_MIP_LEVEL, RDC::DATA_FORMAT_R8_UNORM,
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
		p_ssr_buffers.first, view_count);

	if (data->ssr_half_size) {
		p_render_buffers->create_texture(RB_SCOPE_SSR, RB_FINAL, p_color_format,
			RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT, RDC::TEXTURE_SAMPLES_1,
			internal_size, view_count);
	}
}

void SSEffects::sss_set_quality(RSE::SubSurfaceScatteringQuality p_quality)
{
	ERR_FAIL_NULL(data);
	data->sss_quality = p_quality;
}

RSE::SubSurfaceScatteringQuality SSEffects::sss_get_quality()
{
	ERR_FAIL_NULL_V(data, RSE::SUB_SURFACE_SCATTERING_QUALITY_DISABLED);
	return data->sss_quality;
}

void SSEffects::sss_set_scale(float p_scale, float p_depth_scale)
{
	ERR_FAIL_NULL(data);
	data->sss_scale = p_scale;
	data->sss_depth_scale = p_depth_scale;
}

void SSEffects::sub_surface_scattering(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_diffuse,
	RID p_depth, const Projection& p_camera, const Size2i& p_screen_size)
{
}

void SSEffects::screen_space_reflection(Ref<RenderSceneBuffersRD> p_render_buffers,
	SSRRenderBuffers& p_ssr_buffers, const RID* p_normal_roughness_slices, int p_max_steps,
	float p_fade_in, float p_fade_out, float p_tolerance, const Projection* p_projections,
	const Projection* p_reprojections, const Vector3* p_eye_offsets)
{
}

void SSEffects::screen_space_indirect_lighting(Ref<RenderSceneBuffersRD> p_render_buffers,
	SSRenderBuffers& p_ssil_buffers, uint32_t p_view, RID p_normal_buffer,
	const Projection& p_projection, const Projection& p_last_projection)
{
}

void SSEffects::generate_ssao(Ref<RenderSceneBuffersRD> p_render_buffers,
	SSRenderBuffers& p_ssao_buffers, uint32_t p_view, RID p_normal_buffer,
	const Projection& p_projection)
{
}

void SSEffects::downsample_depth(
	Ref<RenderSceneBuffersRD> p_render_buffers, uint32_t p_view, const Projection& p_projection)
{
}

#include "servers/display/display_server.hh"

#ifdef METAL_ENABLED
#include "servers/display/display_server.hh"

#include <MetalFX/MetalFX.hpp>
#endif

#ifndef _MSC_VER
#include <cwchar>
#define wcscpy_s wcscpy
#endif

using namespace RendererRD;

/* SpatialUpscaler (FSR 1.0 & MetalFX Spatial) */

const Span<char> SpatialUpscaler::get_label() const
{
	if (kind == KIND_METALFX) {
		return "MetalFX Spatial Upscale";
	}
	return "FSR 1.0 Upscale";
}

void SpatialUpscaler::ensure_context(Ref<RenderSceneBuffersRD> p_render_buffers)
{
#ifdef METAL_ENABLED
	if (kind == KIND_METALFX) {
		p_render_buffers->ensure_mfx(this);
	}
#endif
}

void SpatialUpscaler::process(
	Ref<RenderSceneBuffersRD> p_buffers, RID p_color_image, RID p_dst_image)
{
#ifdef METAL_ENABLED
	if (kind == KIND_METALFX) {
		ERR_FAIL_NULL(metalfx_data);
		MFXSpatialContext* ctx = p_buffers->get_mfx_spatial_context();
		DEV_ASSERT(ctx); // this should have been done by the caller via ensure_context

		MetalFXCallbackArgs* userdata = metalfx_data->args_allocator.alloc();
		userdata->upscaler = this;
		userdata->scaler = ctx;
		userdata->src_texture =
			RDD::TextureID(RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, p_color_image));
		userdata->dst_texture =
			RDD::TextureID(RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, p_dst_image));
		RD::CallbackResource res[2] = {
			RD::CallbackResource(p_color_image,
				Pair<RD::CallbackResourceType, RD::CallbackResourceUsage>(
					RD::CALLBACK_RESOURCE_TYPE_TEXTURE,
					RD::CALLBACK_RESOURCE_USAGE_TEXTURE_SAMPLE)),
			RD::CallbackResource(p_dst_image,
				Pair<RD::CallbackResourceType, RD::CallbackResourceUsage>(
					RD::CALLBACK_RESOURCE_TYPE_TEXTURE,
					RD::CALLBACK_RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE))};
		RD::driver_callback_add((RDD::DriverCallback)SpatialUpscaler::_metalfx_callback, userdata,
			VectorView<RD::CallbackResource>(res, 2));
		return;
	}
#endif
}

SpatialUpscaler::SpatialUpscaler(Kind p_kind) : kind(p_kind)
{
	if (kind == KIND_FSR) {
		fsr_data = memnew(FSRData);
		Vector<String> modes;
		modes.push_back("\n");
		modes.push_back("\n#define SAMPLE_SLOW_FALLBACK\n");

		fsr_data->fsr_shader.initialize(modes);
		fsr_data->shader_version = fsr_data->fsr_shader.version_create();
	}
#ifdef METAL_ENABLED
	else if (kind == KIND_METALFX) {
		metalfx_data = memnew(MetalFXData);
	}
#endif
}

SpatialUpscaler::~SpatialUpscaler()
{
	if (fsr_data) {
		fsr_data->pipeline.free();
		fsr_data->fsr_shader.version_free(fsr_data->shader_version);
		memdelete(fsr_data);
	}
#ifdef METAL_ENABLED
	if (metalfx_data) {
		memdelete(metalfx_data);
	}
#endif
}

/* FSR2 */

static RDC::TextureType ffx_resource_type_to_rd_texture_type(FfxResourceType p_type)
{
	switch (p_type) {
	case FFX_RESOURCE_TYPE_TEXTURE1D:
		return RDC::TEXTURE_TYPE_1D;
	case FFX_RESOURCE_TYPE_TEXTURE2D:
		return RDC::TEXTURE_TYPE_2D;
	case FFX_RESOURCE_TYPE_TEXTURE3D:
		return RDC::TEXTURE_TYPE_3D;
	default:
		return RDC::TEXTURE_TYPE_MAX;
	}
}

static FfxResourceType rd_texture_type_to_ffx_resource_type(RDC::TextureType p_type)
{
	switch (p_type) {
	case RDC::TEXTURE_TYPE_1D:
		return FFX_RESOURCE_TYPE_TEXTURE1D;
	case RDC::TEXTURE_TYPE_2D:
		return FFX_RESOURCE_TYPE_TEXTURE2D;
	case RDC::TEXTURE_TYPE_3D:
		return FFX_RESOURCE_TYPE_TEXTURE3D;
	default:
		return FFX_RESOURCE_TYPE_BUFFER;
	}
}

static RDC::DataFormat ffx_surface_format_to_rd_format(FfxSurfaceFormat p_format)
{
	switch (p_format) {
	case FFX_SURFACE_FORMAT_R32G32B32A32_TYPELESS:
		return RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
	case FFX_SURFACE_FORMAT_R32G32B32A32_FLOAT:
		return RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
	case FFX_SURFACE_FORMAT_R16G16B16A16_FLOAT:
		return RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
	case FFX_SURFACE_FORMAT_R16G16B16A16_UNORM:
		return RDC::DATA_FORMAT_R16G16B16A16_UNORM;
	case FFX_SURFACE_FORMAT_R32G32_FLOAT:
		return RDC::DATA_FORMAT_R32G32_SFLOAT;
	case FFX_SURFACE_FORMAT_R32_UINT:
		return RDC::DATA_FORMAT_R32_UINT;
	case FFX_SURFACE_FORMAT_R8G8B8A8_TYPELESS:
		return RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	case FFX_SURFACE_FORMAT_R8G8B8A8_UNORM:
		return RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	case FFX_SURFACE_FORMAT_R11G11B10_FLOAT:
		return RDC::DATA_FORMAT_B10G11R11_UFLOAT_PACK32;
	case FFX_SURFACE_FORMAT_R16G16_FLOAT:
		return RDC::DATA_FORMAT_R16G16_SFLOAT;
	case FFX_SURFACE_FORMAT_R16G16_UINT:
		return RDC::DATA_FORMAT_R16G16_UINT;
	case FFX_SURFACE_FORMAT_R16_FLOAT:
		return RDC::DATA_FORMAT_R16_SFLOAT;
	case FFX_SURFACE_FORMAT_R16_UINT:
		return RDC::DATA_FORMAT_R16_UINT;
	case FFX_SURFACE_FORMAT_R16_UNORM:
		return RDC::DATA_FORMAT_R16_UNORM;
	case FFX_SURFACE_FORMAT_R16_SNORM:
		return RDC::DATA_FORMAT_R16_SNORM;
	case FFX_SURFACE_FORMAT_R8_UNORM:
		return RDC::DATA_FORMAT_R8_UNORM;
	case FFX_SURFACE_FORMAT_R8_UINT:
		return RDC::DATA_FORMAT_R8_UINT;
	case FFX_SURFACE_FORMAT_R8G8_UNORM:
		return RDC::DATA_FORMAT_R8G8_UNORM;
	case FFX_SURFACE_FORMAT_R32_FLOAT:
		return RDC::DATA_FORMAT_R32_SFLOAT;
	default:
		return RDC::DATA_FORMAT_MAX;
	}
}

static FfxSurfaceFormat rd_format_to_ffx_surface_format(RDC::DataFormat p_format)
{
	switch (p_format) {
	case RDC::DATA_FORMAT_R32G32B32A32_SFLOAT:
		return FFX_SURFACE_FORMAT_R32G32B32A32_FLOAT;
	case RDC::DATA_FORMAT_R16G16B16A16_SFLOAT:
		return FFX_SURFACE_FORMAT_R16G16B16A16_FLOAT;
	case RDC::DATA_FORMAT_R16G16B16A16_UNORM:
		return FFX_SURFACE_FORMAT_R16G16B16A16_UNORM;
	case RDC::DATA_FORMAT_R32G32_SFLOAT:
		return FFX_SURFACE_FORMAT_R32G32_FLOAT;
	case RDC::DATA_FORMAT_R32_UINT:
		return FFX_SURFACE_FORMAT_R32_UINT;
	case RDC::DATA_FORMAT_R8G8B8A8_UNORM:
		return FFX_SURFACE_FORMAT_R8G8B8A8_UNORM;
	case RDC::DATA_FORMAT_B10G11R11_UFLOAT_PACK32:
		return FFX_SURFACE_FORMAT_R11G11B10_FLOAT;
	case RDC::DATA_FORMAT_R16G16_SFLOAT:
		return FFX_SURFACE_FORMAT_R16G16_FLOAT;
	case RDC::DATA_FORMAT_R16G16_UINT:
		return FFX_SURFACE_FORMAT_R16G16_UINT;
	case RDC::DATA_FORMAT_R16_SFLOAT:
		return FFX_SURFACE_FORMAT_R16_FLOAT;
	case RDC::DATA_FORMAT_R16_UINT:
		return FFX_SURFACE_FORMAT_R16_UINT;
	case RDC::DATA_FORMAT_R16_UNORM:
		return FFX_SURFACE_FORMAT_R16_UNORM;
	case RDC::DATA_FORMAT_R16_SNORM:
		return FFX_SURFACE_FORMAT_R16_SNORM;
	case RDC::DATA_FORMAT_R8_UNORM:
		return FFX_SURFACE_FORMAT_R8_UNORM;
	case RDC::DATA_FORMAT_R8_UINT:
		return FFX_SURFACE_FORMAT_R8_UINT;
	case RDC::DATA_FORMAT_R8G8_UNORM:
		return FFX_SURFACE_FORMAT_R8G8_UNORM;
	case RDC::DATA_FORMAT_R32_SFLOAT:
		return FFX_SURFACE_FORMAT_R32_FLOAT;
	default:
		return FFX_SURFACE_FORMAT_UNKNOWN;
	}
}

static uint32_t ffx_usage_to_rd_usage_flags(uint32_t p_flags)
{
	uint32_t ret = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_UPDATE_BIT;

	if (p_flags & FFX_RESOURCE_USAGE_RENDERTARGET) {
		ret |= RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
	}

	if (p_flags & FFX_RESOURCE_USAGE_UAV) {
		ret |= RDC::TEXTURE_USAGE_STORAGE_BIT;
		ret |= RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT;
		ret |= RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT;
	}

	return ret;
}

static FfxErrorCode get_device_capabilities_rd(FfxFsr2Interface* p_backend_interface,
	FfxDeviceCapabilities* p_out_device_capabilities, FfxDevice p_device)
{
	FSR2Effect& effect_device = *reinterpret_cast<FSR2Effect*>(p_device);

	*p_out_device_capabilities = effect_device.capabilities;

	return FFX_OK;
}

static FfxErrorCode destroy_backend_context_rd(FfxFsr2Interface* p_backend_interface)
{
	FSR2Context::Scratch& scratch =
		*reinterpret_cast<FSR2Context::Scratch*>(p_backend_interface->scratchBuffer);

	for (uint32_t i = 0; i < FSR2_UBO_RING_BUFFER_SIZE; i++) {
		RD::free_rid(scratch.ubo_ring_buffer[i]);
	}

	return FFX_OK;
}

static FfxErrorCode create_resource_rd(FfxFsr2Interface* p_backend_interface,
	const FfxCreateResourceDescription* p_create_resource_description,
	FfxResourceInternal* p_out_resource)
{
	// FSR2's base implementation won't issue a call to create a heap type that isn't just default
	// on its own, so we can safely ignore it as RD does not expose this concept.
	ERR_FAIL_COND_V(p_create_resource_description->heapType != FFX_HEAP_TYPE_DEFAULT,
		FFX_ERROR_INVALID_ARGUMENT);

	FSR2Context::Scratch& scratch =
		*reinterpret_cast<FSR2Context::Scratch*>(p_backend_interface->scratchBuffer);
	FfxResourceDescription res_desc = p_create_resource_description->resourceDescription;

	// FSR2's base implementation never requests buffer creation.
	ERR_FAIL_COND_V(res_desc.type != FFX_RESOURCE_TYPE_TEXTURE1D &&
						res_desc.type != FFX_RESOURCE_TYPE_TEXTURE2D &&
						res_desc.type != FFX_RESOURCE_TYPE_TEXTURE3D,
		FFX_ERROR_INVALID_ARGUMENT);

	if (res_desc.mipCount == 0) {
		// Mipmap count must be derived from the resource's dimensions.
		res_desc.mipCount = uint32_t(
			1 + std::floor(std::log2(MAX(MAX(res_desc.width, res_desc.height), res_desc.depth))));
	}

	Vector<PackedByteArray> initial_data;
	if (p_create_resource_description->initDataSize) {
		PackedByteArray byte_array;
		byte_array.resize(p_create_resource_description->initDataSize);
		memcpy(byte_array.ptrw(), p_create_resource_description->initData,
			p_create_resource_description->initDataSize);
		initial_data.push_back(byte_array);
	}

	RDC::TextureFormat texture_format;
	texture_format.texture_type = ffx_resource_type_to_rd_texture_type(res_desc.type);
	texture_format.format = ffx_surface_format_to_rd_format(res_desc.format);
	texture_format.usage_bits = ffx_usage_to_rd_usage_flags(p_create_resource_description->usage);
	texture_format.width = res_desc.width;
	texture_format.height = res_desc.height;
	texture_format.depth = res_desc.depth;
	texture_format.mipmaps = res_desc.mipCount;
	texture_format.is_discardable = true;

	RID texture = RD::texture_create(texture_format, RDD::TextureView(), initial_data);
	ERR_FAIL_COND_V(texture.is_null(), FFX_ERROR_BACKEND_API_ERROR);

	RD::set_resource_name(texture, String(p_create_resource_description->name));

	// Add the resource to the storage and use the internal index to reference it.
	p_out_resource->internalIndex =
		scratch.add_resource(texture, false, p_create_resource_description->id, res_desc);

	return FFX_OK;
}

static FfxErrorCode register_resource_rd(FfxFsr2Interface* p_backend_interface,
	const FfxResource* p_in_resource, FfxResourceInternal* p_out_resource)
{
	if (p_in_resource->resource == nullptr) {
		// Null resource case.
		p_out_resource->internalIndex = -1;
		return FFX_OK;
	}

	FSR2Context::Scratch& scratch =
		*reinterpret_cast<FSR2Context::Scratch*>(p_backend_interface->scratchBuffer);
	const RID& rid = *reinterpret_cast<const RID*>(p_in_resource->resource);
	ERR_FAIL_COND_V(rid.is_null(), FFX_ERROR_INVALID_ARGUMENT);

	// Add the resource to the storage and use the internal index to reference it.
	p_out_resource->internalIndex = scratch.add_resource(
		rid, true, FSR2Context::RESOURCE_ID_DYNAMIC, p_in_resource->description);

	return FFX_OK;
}

static FfxErrorCode unregister_resources_rd(FfxFsr2Interface* p_backend_interface)
{
	FSR2Context::Scratch& scratch =
		*reinterpret_cast<FSR2Context::Scratch*>(p_backend_interface->scratchBuffer);
	LocalVector<uint32_t> dynamic_list_copy(scratch.dynamic_list);
	for (uint32_t i : dynamic_list_copy) {
		scratch.remove_resource(i);
	}

	return FFX_OK;
}

static FfxResourceDescription get_resource_description_rd(
	FfxFsr2Interface* p_backend_interface, FfxResourceInternal p_resource)
{
	if (p_resource.internalIndex != -1) {
		FSR2Context::Scratch& scratch =
			*reinterpret_cast<FSR2Context::Scratch*>(p_backend_interface->scratchBuffer);
		return scratch.descriptions[p_resource.internalIndex];
	}
	else {
		return {};
	}
}

static FfxErrorCode destroy_resource_rd(
	FfxFsr2Interface* p_backend_interface, FfxResourceInternal p_resource)
{
	if (p_resource.internalIndex != -1) {
		FSR2Context::Scratch& scratch =
			*reinterpret_cast<FSR2Context::Scratch*>(p_backend_interface->scratchBuffer);
		if (scratch.rids[p_resource.internalIndex].is_valid()) {
			RD::free_rid(scratch.rids[p_resource.internalIndex]);
			scratch.remove_resource(p_resource.internalIndex);
		}
	}

	return FFX_OK;
}

static FfxErrorCode destroy_pipeline_rd(
	FfxFsr2Interface* p_backend_interface, FfxPipelineState* p_pipeline)
{
	// We don't want to destroy pipelines when the FSR2 API deems it necessary as it'll do so
	// whenever the context is destroyed.

	return FFX_OK;
}

static FfxErrorCode schedule_gpu_job_rd(
	FfxFsr2Interface* p_backend_interface, const FfxGpuJobDescription* p_job)
{
	ERR_FAIL_NULL_V(p_backend_interface, FFX_ERROR_INVALID_ARGUMENT);
	ERR_FAIL_NULL_V(p_job, FFX_ERROR_INVALID_ARGUMENT);

	FSR2Context::Scratch& scratch =
		*reinterpret_cast<FSR2Context::Scratch*>(p_backend_interface->scratchBuffer);
	scratch.gpu_jobs.push_back(*p_job);

	return FFX_OK;
}

static FfxErrorCode execute_gpu_job_clear_float_rd(
	FSR2Context::Scratch& p_scratch, const FfxClearFloatJobDescription& p_job)
{
	RID resource = p_scratch.rids[p_job.target.internalIndex];
	FfxResourceDescription& desc = p_scratch.descriptions[p_job.target.internalIndex];

	ERR_FAIL_COND_V(desc.type == FFX_RESOURCE_TYPE_BUFFER, FFX_ERROR_INVALID_ARGUMENT);

	Color color(p_job.color[0], p_job.color[1], p_job.color[2], p_job.color[3]);
	RD::texture_clear(resource, color, 0, desc.mipCount, 0, 1);

	return FFX_OK;
}

static FfxErrorCode execute_gpu_job_copy_rd(
	FSR2Context::Scratch& p_scratch, const FfxCopyJobDescription& p_job)
{
	RID src = p_scratch.rids[p_job.src.internalIndex];
	RID dst = p_scratch.rids[p_job.dst.internalIndex];
	FfxResourceDescription& src_desc = p_scratch.descriptions[p_job.src.internalIndex];
	FfxResourceDescription& dst_desc = p_scratch.descriptions[p_job.dst.internalIndex];

	ERR_FAIL_COND_V(src_desc.type == FFX_RESOURCE_TYPE_BUFFER, FFX_ERROR_INVALID_ARGUMENT);
	ERR_FAIL_COND_V(dst_desc.type == FFX_RESOURCE_TYPE_BUFFER, FFX_ERROR_INVALID_ARGUMENT);

	for (uint32_t mip_level = 0; mip_level < src_desc.mipCount; mip_level++) {
		RD::texture_copy(src, dst, Vector3(0, 0, 0), Vector3(0, 0, 0),
			Vector3(src_desc.width, src_desc.height, src_desc.depth), mip_level, mip_level, 0, 0);
	}

	return FFX_OK;
}

static FfxErrorCode execute_gpu_jobs_rd(
	FfxFsr2Interface* p_backend_interface, FfxCommandList p_command_list)
{
	ERR_FAIL_NULL_V(p_backend_interface, FFX_ERROR_INVALID_ARGUMENT);

	FSR2Context::Scratch& scratch =
		*reinterpret_cast<FSR2Context::Scratch*>(p_backend_interface->scratchBuffer);
	FfxErrorCode error_code = FFX_OK;
	for (const FfxGpuJobDescription& job : scratch.gpu_jobs) {
		switch (job.jobType) {
		case FFX_GPU_JOB_CLEAR_FLOAT: {
			error_code = execute_gpu_job_clear_float_rd(scratch, job.clearJobDescriptor);
		} break;
		case FFX_GPU_JOB_COPY: {
			error_code = execute_gpu_job_copy_rd(scratch, job.copyJobDescriptor);
		} break;
		default: {
			error_code = FFX_ERROR_INVALID_ARGUMENT;
		} break;
		}
		if (error_code != FFX_OK) {
			scratch.gpu_jobs.clear();
			return error_code;
		}
	}
	scratch.gpu_jobs.clear();
	return FFX_OK;
}

static FfxResource get_resource_rd(RID* p_rid, const wchar_t* p_name)
{
	FfxResource res = {};
	if (p_rid->is_null()) {
		return res;
	}

	wcscpy_s(res.name, p_name);

	RDC::TextureFormat texture_format = RD::texture_get_format(*p_rid);
	res.description.type = rd_texture_type_to_ffx_resource_type(texture_format.texture_type);
	res.description.format = rd_format_to_ffx_surface_format(texture_format.format);
	res.description.width = texture_format.width;
	res.description.height = texture_format.height;
	res.description.depth = texture_format.depth;
	res.description.mipCount = texture_format.mipmaps;
	res.description.flags = FFX_RESOURCE_FLAGS_NONE;
	res.resource = reinterpret_cast<void*>(p_rid);
	res.isDepth = texture_format.usage_bits & RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;

	return res;
}

FSR2Context::~FSR2Context() { ffxFsr2ContextDestroy(&fsr_context); }

FSR2Effect::FSR2Effect()
{
	capabilities.minimumSupportedShaderModel = FFX_SHADER_MODEL_5_1;
	capabilities.waveLaneCountMin = 32;
	capabilities.waveLaneCountMax = 32;
	capabilities.fp16Supported = RD::has_feature(RDC::Features::SUPPORTS_HALF_FLOAT);
	capabilities.raytracingSupported = false;

	String general_defines = "\n#define FFX_GPU\n"
							 "\n#define FFX_GLSL 1\n"
							 "\n#define FFX_FSR2_OPTION_LOW_RESOLUTION_MOTION_VECTORS 1\n"
							 "\n#define FFX_FSR2_OPTION_HDR_COLOR_INPUT 1\n"
							 "\n#define FFX_FSR2_OPTION_INVERTED_DEPTH 1\n"
							 "\n#define FFX_FSR2_OPTION_GODOT_REACTIVE_MASK_CLAMP 1\n"
							 "\n#define FFX_FSR2_OPTION_GODOT_DERIVE_INVALID_MOTION_VECTORS 1\n";

	Vector<String> modes_single;
	modes_single.push_back("");

	Vector<String> modes_with_fp16;
	modes_with_fp16.push_back("");
	modes_with_fp16.push_back("\n#define FFX_HALF 1\n");

	{
		Pass& pass = passes[FFX_FSR2_PASS_DEPTH_CLIP];
		std::get<0>(pass) = &shader_depth_clip;
		std::get<0>(pass)->initialize(modes_with_fp16, general_defines);
		std::get<1>(pass) = std::get<0>(pass)->version_create();
		std::get<2>(pass) = capabilities.fp16Supported ? 1 : 0;

		std::get<3>(pass) = {
			FfxResourceBinding{0, 0, L"r_reconstructed_previous_nearest_depth"},
			FfxResourceBinding{1, 0, L"r_dilated_motion_vectors"},
			FfxResourceBinding{2, 0, L"r_dilatedDepth"},
			FfxResourceBinding{3, 0, L"r_reactive_mask"},
			FfxResourceBinding{4, 0, L"r_transparency_and_composition_mask"},
			FfxResourceBinding{6, 0, L"r_previous_dilated_motion_vectors"},
			FfxResourceBinding{7, 0, L"r_input_motion_vectors"},
			FfxResourceBinding{8, 0, L"r_input_color_jittered"},
			FfxResourceBinding{9, 0, L"r_input_depth"},
			FfxResourceBinding{10, 0, L"r_input_exposure"}};

		std::get<4>(pass) = {// FSR2_BIND_UAV_DEPTH_CLIP (11) does not point to anything.
			FfxResourceBinding{12, 0, L"rw_dilated_reactive_masks"},
			FfxResourceBinding{13, 0, L"rw_prepared_input_color"}};

		std::get<5>(pass) = {FfxResourceBinding{14, 0, L"cbFSR2"}};
	}

	{
		Pass& pass = passes[FFX_FSR2_PASS_RECONSTRUCT_PREVIOUS_DEPTH];
		std::get<0>(pass) = &shader_reconstruct_previous_depth;
		std::get<0>(pass)->initialize(modes_with_fp16, general_defines);
		std::get<1>(pass) = std::get<0>(pass)->version_create();
		std::get<2>(pass) = capabilities.fp16Supported ? 1 : 0;

		std::get<3>(pass) = {FfxResourceBinding{0, 0, L"r_input_motion_vectors"},
			FfxResourceBinding{1, 0, L"r_input_depth"},
			FfxResourceBinding{2, 0, L"r_input_color_jittered"},
			FfxResourceBinding{3, 0, L"r_input_exposure"},
			FfxResourceBinding{4, 0, L"r_luma_history"}};

		std::get<4>(pass) = {
			FfxResourceBinding{5, 0, L"rw_reconstructed_previous_nearest_depth"},
			FfxResourceBinding{6, 0, L"rw_dilated_motion_vectors"},
			FfxResourceBinding{7, 0, L"rw_dilatedDepth"},
			FfxResourceBinding{8, 0, L"rw_prepared_input_color"},
			FfxResourceBinding{9, 0, L"rw_luma_history"},
			// FSR2_BIND_UAV_LUMA_INSTABILITY (10) does not point to anything.
			FfxResourceBinding{11, 0, L"rw_lock_input_luma"}};

		std::get<5>(pass) = {FfxResourceBinding{12, 0, L"cbFSR2"}};
	}

	{
		Pass& pass = passes[FFX_FSR2_PASS_LOCK];
		std::get<0>(pass) = &shader_lock;
		std::get<0>(pass)->initialize(modes_with_fp16, general_defines);
		std::get<1>(pass) = std::get<0>(pass)->version_create();
		std::get<2>(pass) = capabilities.fp16Supported ? 1 : 0;

		std::get<3>(pass) = {FfxResourceBinding{0, 0, L"r_lock_input_luma"}};

		std::get<4>(pass) = {FfxResourceBinding{1, 0, L"rw_new_locks"},
			FfxResourceBinding{2, 0, L"rw_reconstructed_previous_nearest_depth"}};

		std::get<5>(pass) = {FfxResourceBinding{3, 0, L"cbFSR2"}};
	}

	{
		Vector<String> accumulate_modes_with_fp16;
		accumulate_modes_with_fp16.push_back("\n");
		accumulate_modes_with_fp16.push_back("\n#define FFX_FSR2_OPTION_APPLY_SHARPENING 1\n");
		accumulate_modes_with_fp16.push_back("\n#define FFX_HALF 1\n");
		accumulate_modes_with_fp16.push_back(
			"\n#define FFX_HALF 1\n#define FFX_FSR2_OPTION_APPLY_SHARPENING 1\n");

		// Workaround: Disable FP16 path for the accumulate pass on NVIDIA due to reduced occupancy
		// and high VRAM throughput.
		const bool fp16_path_supported = RD::get_device_vendor_name() != "NVIDIA";
		Pass& pass = passes[FFX_FSR2_PASS_ACCUMULATE];
		std::get<0>(pass) = &shader_accumulate;
		std::get<0>(pass)->initialize(accumulate_modes_with_fp16, general_defines);
		std::get<1>(pass) = std::get<0>(pass)->version_create();
		std::get<2>(pass) = capabilities.fp16Supported && fp16_path_supported ? 2 : 0;

		std::get<3>(pass) = {FfxResourceBinding{0, 0, L"r_input_exposure"},
			FfxResourceBinding{1, 0, L"r_dilated_reactive_masks"},
			FfxResourceBinding{2, 0, L"r_input_motion_vectors"},
			FfxResourceBinding{3, 0, L"r_internal_upscaled_color"},
			FfxResourceBinding{4, 0, L"r_lock_status"}, FfxResourceBinding{5, 0, L"r_input_depth"},
			FfxResourceBinding{6, 0, L"r_prepared_input_color"},
			// FSR2_BIND_SRV_LUMA_INSTABILITY(7) does not point to anything.
			FfxResourceBinding{8, 0, L"r_lanczos_lut"},
			FfxResourceBinding{9, 0, L"r_upsample_maximum_bias_lut"},
			FfxResourceBinding{10, 0, L"r_imgMips"}, FfxResourceBinding{11, 0, L"r_auto_exposure"},
			FfxResourceBinding{12, 0, L"r_luma_history"}};

		std::get<4>(pass) = {FfxResourceBinding{13, 0, L"rw_internal_upscaled_color"},
			FfxResourceBinding{14, 0, L"rw_lock_status"},
			FfxResourceBinding{15, 0, L"rw_upscaled_output"},
			FfxResourceBinding{16, 0, L"rw_new_locks"},
			FfxResourceBinding{17, 0, L"rw_luma_history"}};

		std::get<5>(pass) = {FfxResourceBinding{18, 0, L"cbFSR2"}};

		// Sharpen pass is a clone of the accumulate pass with the sharpening variant.
		Pass& sharpen_pass = passes[FFX_FSR2_PASS_ACCUMULATE_SHARPEN];
		sharpen_pass = pass;
		std::get<2>(sharpen_pass) = std::get<2>(pass) + 1;
	}

	{
		Pass& pass = passes[FFX_FSR2_PASS_RCAS];
		std::get<0>(pass) = &shader_rcas;
		std::get<0>(pass)->initialize(modes_single, general_defines);
		std::get<1>(pass) = std::get<0>(pass)->version_create();

		std::get<3>(pass) = {FfxResourceBinding{0, 0, L"r_input_exposure"},
			FfxResourceBinding{1, 0, L"r_rcas_input"}};

		std::get<4>(pass) = {FfxResourceBinding{2, 0, L"rw_upscaled_output"}};

		std::get<5>(pass) = {
			FfxResourceBinding{3, 0, L"cbFSR2"}, FfxResourceBinding{4, 0, L"cbRCAS"}};
	}

	{
		Pass& pass = passes[FFX_FSR2_PASS_COMPUTE_LUMINANCE_PYRAMID];
		std::get<0>(pass) = &shader_compute_luminance_pyramid;
		std::get<0>(pass)->initialize(modes_single, general_defines);
		std::get<1>(pass) = std::get<0>(pass)->version_create();

		std::get<3>(pass) = {FfxResourceBinding{0, 0, L"r_input_color_jittered"}};

		std::get<4>(pass) = {FfxResourceBinding{1, 0, L"rw_spd_global_atomic"},
			FfxResourceBinding{2, 0, L"rw_img_mip_shading_change"},
			FfxResourceBinding{3, 0, L"rw_img_mip_5"},
			FfxResourceBinding{4, 0, L"rw_auto_exposure"}};

		std::get<5>(pass) = {
			FfxResourceBinding{5, 0, L"cbFSR2"}, FfxResourceBinding{6, 0, L"cbSPD"}};
	}

	{
		Pass& pass = passes[FFX_FSR2_PASS_GENERATE_REACTIVE];
		std::get<0>(pass) = &shader_autogen_reactive;
		std::get<0>(pass)->initialize(modes_with_fp16, general_defines);
		std::get<1>(pass) = std::get<0>(pass)->version_create();
		std::get<2>(pass) = capabilities.fp16Supported ? 1 : 0;

		std::get<3>(pass) = {FfxResourceBinding{0, 0, L"r_input_opaque_only"},
			FfxResourceBinding{1, 0, L"r_input_color_jittered"}};

		std::get<4>(pass) = {FfxResourceBinding{2, 0, L"rw_output_autoreactive"}};

		std::get<5>(pass) = {
			FfxResourceBinding{3, 0, L"cbGenerateReactive"}, FfxResourceBinding{4, 0, L"cbFSR2"}};
	}

	{
		Pass& pass = passes[FFX_FSR2_PASS_TCR_AUTOGENERATE];
		std::get<0>(pass) = &shader_tcr_autogen;
		std::get<0>(pass)->initialize(modes_with_fp16, general_defines);
		std::get<1>(pass) = std::get<0>(pass)->version_create();
		std::get<2>(pass) = capabilities.fp16Supported ? 1 : 0;

		std::get<3>(pass) = {FfxResourceBinding{0, 0, L"r_input_opaque_only"},
			FfxResourceBinding{1, 0, L"r_input_color_jittered"},
			FfxResourceBinding{2, 0, L"r_input_motion_vectors"},
			FfxResourceBinding{3, 0, L"r_input_prev_color_pre_alpha"},
			FfxResourceBinding{4, 0, L"r_input_prev_color_post_alpha"},
			FfxResourceBinding{5, 0, L"r_reactive_mask"},
			FfxResourceBinding{6, 0, L"r_transparency_and_composition_mask"},
			FfxResourceBinding{13, 0, L"r_input_depth"}};

		std::get<4>(pass) = {FfxResourceBinding{7, 0, L"rw_output_autoreactive"},
			FfxResourceBinding{8, 0, L"rw_output_autocomposition"},
			FfxResourceBinding{9, 0, L"rw_output_prev_color_pre_alpha"},
			FfxResourceBinding{10, 0, L"rw_output_prev_color_post_alpha"}};

		std::get<5>(pass) = {
			FfxResourceBinding{11, 0, L"cbFSR2"}, FfxResourceBinding{12, 0, L"cbGenerateReactive"}};
	}

	RDC::SamplerState state;
	state.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
	state.min_filter = RDC::SAMPLER_FILTER_NEAREST;
	state.repeat_u = RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
	state.repeat_v = RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
	state.repeat_w = RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
	state.min_lod = -1000.0f;
	state.max_lod = 1000.0f;
	state.anisotropy_max = 1.0;
	point_clamp_sampler = RD::sampler_create(state);
	ERR_FAIL_COND(point_clamp_sampler.is_null());

	state.mag_filter = RDC::SAMPLER_FILTER_LINEAR;
	state.min_filter = RDC::SAMPLER_FILTER_LINEAR;
	linear_clamp_sampler = RD::sampler_create(state);
	ERR_FAIL_COND(linear_clamp_sampler.is_null());
}

FSR2Effect::~FSR2Effect()
{
	RD::free_rid(point_clamp_sampler);
	RD::free_rid(linear_clamp_sampler);

	for (uint32_t i = 0; i < FFX_FSR2_PASS_COUNT; i++) {
		std::get<0>(passes[i])->version_free(std::get<1>(passes[i]));
	}
}

FSR2Context* FSR2Effect::create_context(Size2i p_internal_size, Size2i p_target_size)
{
	FSR2Context* context = memnew(RendererRD::FSR2Context);
	context->fsr_desc.flags = FFX_FSR2_ENABLE_HIGH_DYNAMIC_RANGE | FFX_FSR2_ENABLE_DEPTH_INVERTED;
	context->fsr_desc.maxRenderSize.width = p_internal_size.x;
	context->fsr_desc.maxRenderSize.height = p_internal_size.y;
	context->fsr_desc.displaySize.width = p_target_size.x;
	context->fsr_desc.displaySize.height = p_target_size.y;
	context->fsr_desc.device = this;

	FfxFsr2Interface& functions = context->fsr_desc.callbacks;
	functions.fpGetDeviceCapabilities = get_device_capabilities_rd;
	functions.fpDestroyBackendContext = destroy_backend_context_rd;
	functions.fpCreateResource = create_resource_rd;
	functions.fpRegisterResource = register_resource_rd;
	functions.fpUnregisterResources = unregister_resources_rd;
	functions.fpGetResourceDescription = get_resource_description_rd;
	functions.fpDestroyResource = destroy_resource_rd;
	functions.fpDestroyPipeline = destroy_pipeline_rd;
	functions.fpScheduleGpuJob = schedule_gpu_job_rd;
	functions.fpExecuteGpuJobs = execute_gpu_jobs_rd;
	functions.scratchBuffer = &context->scratch;
	functions.scratchBufferSize = sizeof(context->scratch);

	FfxErrorCode result = ffxFsr2ContextCreate(&context->fsr_context, &context->fsr_desc);
	if (result == FFX_OK) {
		return context;
	}
	else {
		memdelete(context);
		return nullptr;
	}
}

void FSR2Effect::upscale(const Parameters& p_params)
{
	// TODO: Transparency & Composition mask is not implemented.
	FfxFsr2DispatchDescription dispatch_desc = {};
	RID color = std::get<2>(p_params);
	RID depth = std::get<3>(p_params);
	RID velocity = std::get<4>(p_params);
	RID reactive = std::get<5>(p_params);
	RID exposure = std::get<6>(p_params);
	RID output = std::get<7>(p_params);
	dispatch_desc.commandList = nullptr;
	dispatch_desc.color = get_resource_rd(&color, L"color");
	dispatch_desc.depth = get_resource_rd(&depth, L"depth");
	dispatch_desc.motionVectors = get_resource_rd(&velocity, L"velocity");
	dispatch_desc.reactive = get_resource_rd(&reactive, L"reactive");
	dispatch_desc.exposure = get_resource_rd(&exposure, L"exposure");
	dispatch_desc.transparencyAndComposition = {};
	dispatch_desc.output = get_resource_rd(&output, L"output");
	dispatch_desc.colorOpaqueOnly = {};
	dispatch_desc.jitterOffset.x = std::get<11>(p_params).x;
	dispatch_desc.jitterOffset.y = std::get<11>(p_params).y;
	dispatch_desc.motionVectorScale.x = float(std::get<1>(p_params).width);
	dispatch_desc.motionVectorScale.y = float(std::get<1>(p_params).height);
	dispatch_desc.reset = std::get<14>(p_params);
	dispatch_desc.renderSize.width = std::get<1>(p_params).width;
	dispatch_desc.renderSize.height = std::get<1>(p_params).height;
	dispatch_desc.enableSharpening = (std::get<13>(p_params) > 1e-6f);
	dispatch_desc.sharpness = std::get<13>(p_params);
	dispatch_desc.frameTimeDelta = std::get<12>(p_params);
	dispatch_desc.preExposure = 1.0f;
	dispatch_desc.cameraNear = std::get<8>(p_params);
	dispatch_desc.cameraFar = std::get<9>(p_params);
	dispatch_desc.cameraFovAngleVertical = std::get<10>(p_params);
	dispatch_desc.viewSpaceToMetersFactor = 1.0f;
	dispatch_desc.enableAutoReactive = false;
	dispatch_desc.autoTcThreshold = 1.0f;
	dispatch_desc.autoTcScale = 1.0f;
	dispatch_desc.autoReactiveScale = 1.0f;
	dispatch_desc.autoReactiveMax = 1.0f;

	RendererRD::MaterialStorage::store_camera(
		std::get<15>(p_params), dispatch_desc.reprojectionMatrix);

	FfxErrorCode result = ffxFsr2ContextDispatch(&std::get<0>(p_params)->fsr_context, &dispatch_desc);
	ERR_FAIL_COND(result != FFX_OK);
}

/* TAA */

TAA::TAA()
{
	Vector<String> taa_modes;
	taa_modes.push_back("\n#define MODE_TAA_RESOLVE");
	taa_shader.initialize(taa_modes);
	shader_version = taa_shader.version_create();
	pipeline = RD::compute_pipeline_create(taa_shader.version_get_shader(shader_version, 0));
}

TAA::~TAA()
{
	if (shader_version.is_valid()) {
		taa_shader.version_free(shader_version);
	}
}

void TAA::process(Ref<RenderSceneBuffersRD> p_render_buffers, RDC::DataFormat p_format,
	float p_z_near, float p_z_far)
{
	ERR_FAIL_COND(!CopyEffects::is_initialized());

	uint32_t view_count = p_render_buffers->get_view_count();
	Size2i internal_size = p_render_buffers->get_internal_size();
	Size2i target_size = p_render_buffers->get_target_size();

	bool just_allocated = false;
	if (!p_render_buffers->has_texture(SNAME("taa"), SNAME("history"))) {
		uint32_t usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;

		p_render_buffers->create_texture(SNAME("taa"), SNAME("history"), p_format, usage_bits);
		p_render_buffers->create_texture(SNAME("taa"), SNAME("temp"), p_format, usage_bits);

		p_render_buffers->create_texture(
			SNAME("taa"), SNAME("prev_velocity"), RDC::DATA_FORMAT_R16G16_SFLOAT, usage_bits);

		just_allocated = true;
	}

	RD::draw_command_begin_label("TAA");

	for (uint32_t v = 0; v < view_count; v++) {
		// Get our (cached) slices
		RID internal_texture = p_render_buffers->get_internal_texture(v);
		RID velocity_buffer = p_render_buffers->get_velocity_buffer(false, v);
		RID taa_history = p_render_buffers->get_texture_slice(SNAME("taa"), SNAME("history"), v, 0);
		RID taa_prev_velocity =
			p_render_buffers->get_texture_slice(SNAME("taa"), SNAME("prev_velocity"), v, 0);

		if (!just_allocated) {
			RID depth_texture = p_render_buffers->get_depth_texture(v);
			RID taa_temp = p_render_buffers->get_texture_slice(SNAME("taa"), SNAME("temp"), v, 0);
			resolve(internal_texture, taa_temp, depth_texture, velocity_buffer, taa_prev_velocity,
				taa_history, Size2(internal_size.x, internal_size.y), p_z_near, p_z_far);
			CopyEffects::copy_to_rect(
				taa_temp, internal_texture, Rect2(0, 0, internal_size.x, internal_size.y));
		}

		CopyEffects::copy_to_rect(
			internal_texture, taa_history, Rect2(0, 0, internal_size.x, internal_size.y));
		CopyEffects::copy_to_rect(
			velocity_buffer, taa_prev_velocity, Rect2(0, 0, target_size.x, target_size.y));
	}

	RD::draw_command_end_label();
}

void RendererRD::TAA::resolve(RID p_dest_framebuffer, RID p_current_color, RID p_previous_color,
	RID p_velocity, RID p_depth, RID p_feedback, Vector2 p_jitter, float p_feedback_weight,
	float p_scale)
{
}

#ifdef METAL_ENABLED

/* MetalFX Spatial Scaler */

void SpatialUpscaler::_metalfx_callback(
	RDD* p_driver, RDD::CommandBufferID p_command_buffer, MetalFXCallbackArgs* p_userdata)
{
	MDCommandBufferBase* obj = (MDCommandBufferBase*)(p_command_buffer.id);
	obj->end();

	MTL::Texture* src_texture = reinterpret_cast<MTL::Texture*>(p_userdata->src_texture.id);
	MTL::Texture* dst_texture = reinterpret_cast<MTL::Texture*>(p_userdata->dst_texture.id);

	MTLFX::SpatialScalerBase* scaler = p_userdata->scaler;
	scaler->setColorTexture(src_texture);
	scaler->setOutputTexture(dst_texture);
	MTLFX::SpatialScaler* s = static_cast<MTLFX::SpatialScaler*>(scaler);
	MTL3::MDCommandBuffer* cmd = (MTL3::MDCommandBuffer*)(p_command_buffer.id);
	s->encodeToCommandBuffer(cmd->get_command_buffer());
	obj->retain_resource(scaler);

	_free_metalfx_callback_args(&p_userdata);
}

MFXSpatialContext* SpatialUpscaler::create_context(CreateParams p_params) const
{
	DEV_ASSERT(RD::has_feature(RD::SUPPORTS_METALFX_SPATIAL));

	RenderingDeviceDriverMetal* rdd = (RenderingDeviceDriverMetal*)RD::get_device_driver();
	PixelFormats& pf = rdd->get_pixel_formats();
	MTL::Device* dev = rdd->get_device();

	NS::SharedPtr<MTLFX::SpatialScalerDescriptor> desc =
		NS::TransferPtr(MTLFX::SpatialScalerDescriptor::alloc()->init());
	desc->setInputWidth((NS::UInteger)p_params.first.first.width);
	desc->setInputHeight((NS::UInteger)p_params.first.first.height);

	desc->setOutputWidth((NS::UInteger)p_params.first.second.width);
	desc->setOutputHeight((NS::UInteger)p_params.first.second.height);

	desc->setColorTextureFormat((MTL::PixelFormat)pf.getMTLPixelFormat(p_params.second.first));
	desc->setOutputTextureFormat((MTL::PixelFormat)pf.getMTLPixelFormat(p_params.second.second));
	desc->setColorProcessingMode(MTLFX::SpatialScalerColorProcessingModeLinear);

	return desc->newSpatialScaler(dev);
}

#ifdef METAL_MFXTEMPORAL_ENABLED

/* MetalFX Temporal Scaler */



MFXTemporalEffect::MFXTemporalEffect() {}
MFXTemporalEffect::~MFXTemporalEffect() {}

MFXTemporalContext* MFXTemporalEffect::create_context(CreateParams p_params) const
{
	DEV_ASSERT(RD::has_feature(RD::SUPPORTS_METALFX_TEMPORAL));

	RenderingDeviceDriverMetal* rdd = (RenderingDeviceDriverMetal*)RD::get_device_driver();
	PixelFormats& pf = rdd->get_pixel_formats();
	MTL::Device* dev = rdd->get_device();

	NS::SharedPtr<MTLFX::TemporalScalerDescriptor> desc =
		NS::TransferPtr(MTLFX::TemporalScalerDescriptor::alloc()->init());
	desc->setInputWidth((NS::UInteger)p_params.first.first.first.width);
	desc->setInputHeight((NS::UInteger)p_params.first.first.first.height);

	desc->setOutputWidth((NS::UInteger)p_params.first.first.second.width);
	desc->setOutputHeight((NS::UInteger)p_params.first.first.second.height);

	desc->setColorTextureFormat((MTL::PixelFormat)pf.getMTLPixelFormat(p_params.second[0]));
	desc->setDepthTextureFormat((MTL::PixelFormat)pf.getMTLPixelFormat(p_params.second[1]));
	desc->setMotionTextureFormat((MTL::PixelFormat)pf.getMTLPixelFormat(p_params.second[2]));
	desc->setAutoExposureEnabled(false);

	desc->setOutputTextureFormat((MTL::PixelFormat)pf.getMTLPixelFormat(p_params.second[4]));

	MFXTemporalContext* scaler = desc->newTemporalScaler(dev);
	scaler->setMotionVectorScaleX(p_params.first.second.x);
	scaler->setMotionVectorScaleY(p_params.first.second.y);
	scaler->setDepthReversed(true);

	return scaler;
}

void MFXTemporalEffect::process(
	RendererRD::MFXTemporalContext* p_ctx, RendererRD::MFXTemporalEffect::Params p_params)
{
	CallbackArgs* userdata = args_allocator.alloc(this, p_ctx,
		RDD::TextureID(RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, std::get<0>(p_params))),
		RDD::TextureID(RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, std::get<1>(p_params))),
		RDD::TextureID(RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, std::get<2>(p_params))),
		std::get<3>(p_params).is_valid()
			? RDD::TextureID(
				  RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, std::get<3>(p_params)))
			: RDD::TextureID(),
		std::get<5>(p_params),
		RDD::TextureID(RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, std::get<4>(p_params))),
		std::get<6>(p_params));
	RD::CallbackResource res[3] = {
		RD::CallbackResource(std::get<0>(p_params), Pair<RD::CallbackResourceType, RD::CallbackResourceUsage>(RD::CALLBACK_RESOURCE_TYPE_TEXTURE, RD::CALLBACK_RESOURCE_USAGE_TEXTURE_SAMPLE)),
		RD::CallbackResource(std::get<1>(p_params), Pair<RD::CallbackResourceType, RD::CallbackResourceUsage>(RD::CALLBACK_RESOURCE_TYPE_TEXTURE, RD::CALLBACK_RESOURCE_USAGE_TEXTURE_SAMPLE)),
		RD::CallbackResource(std::get<4>(p_params), Pair<RD::CallbackResourceType, RD::CallbackResourceUsage>(RD::CALLBACK_RESOURCE_TYPE_TEXTURE, RD::CALLBACK_RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE)),
	};
	RD::driver_callback_add((RDD::DriverCallback)MFXTemporalEffect::callback, userdata,
		VectorView<RD::CallbackResource>(res, 3));
}

void MFXTemporalEffect::callback(
	RDD* p_driver, RDD::CommandBufferID p_command_buffer, CallbackArgs* p_userdata)
{
	MDCommandBufferBase* obj = (MDCommandBufferBase*)(p_command_buffer.id);
	obj->end();

	MTL::Texture* src_texture = reinterpret_cast<MTL::Texture*>(std::get<2>(*p_userdata).id);
	MTL::Texture* depth = reinterpret_cast<MTL::Texture*>(std::get<3>(*p_userdata).id);
	MTL::Texture* motion = reinterpret_cast<MTL::Texture*>(std::get<4>(*p_userdata).id);
	MTL::Texture* exposure = reinterpret_cast<MTL::Texture*>(std::get<5>(*p_userdata).id);

	MTL::Texture* dst_texture = reinterpret_cast<MTL::Texture*>(std::get<7>(*p_userdata).id);

	MTLFX::TemporalScalerBase* scaler = std::get<1>(*p_userdata);
	scaler->setReset(std::get<8>(*p_userdata));
	scaler->setColorTexture(src_texture);
	scaler->setDepthTexture(depth);
	scaler->setMotionTexture(motion);
	scaler->setExposureTexture(exposure);
	scaler->setJitterOffsetX(std::get<6>(*p_userdata).x);
	scaler->setJitterOffsetY(std::get<6>(*p_userdata).y);
	scaler->setOutputTexture(dst_texture);
	MTLFX::TemporalScaler* s = static_cast<MTLFX::TemporalScaler*>(scaler);
	MTL3::MDCommandBuffer* cmd = (MTL3::MDCommandBuffer*)(p_command_buffer.id);
	s->encodeToCommandBuffer(cmd->get_command_buffer());
	obj->retain_resource(scaler);

	free_callback_args(&p_userdata);
}

#endif // METAL_MFXTEMPORAL_ENABLED

#endif // METAL_ENABLED

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh" // IWYU pragma: keep. RENDER_TIMESTAMP macro uses RSG.

void get_vogel_disk(float* r_kernel, int p_sample_count)
{
	const float golden_angle = 2.4;

	for (int i = 0; i < p_sample_count; i++) {
		float r = Math::sqrt(float(i) + 0.5) / Math::sqrt(float(p_sample_count));
		float theta = float(i) * golden_angle;

		r_kernel[i * 4] = Math::cos(theta) * r;
		r_kernel[i * 4 + 1] = Math::sin(theta) * r;
	}
}

RID RendererSceneRenderRD::sky_allocate() { return data->sky.allocate_sky_rid(); }

void RendererSceneRenderRD::sky_initialize(RID p_rid) { data->sky.initialize_sky_rid(p_rid); }

void RendererSceneRenderRD::sky_set_radiance_size(RID p_sky, int p_radiance_size)
{
	data->sky.sky_set_radiance_size(p_sky, p_radiance_size);
}

void RendererSceneRenderRD::sky_set_mode(RID p_sky, RSE::SkyMode p_mode)
{
	data->sky.sky_set_mode(p_sky, p_mode);
}

void RendererSceneRenderRD::sky_set_material(RID p_sky, RID p_material)
{
	data->sky.sky_set_material(p_sky, p_material);
}

Ref<Image> RendererSceneRenderRD::sky_bake_panorama(
	RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size)
{
	return data->sky.sky_bake_panorama(p_sky, p_energy, p_bake_irradiance, p_size);
}

void RendererSceneRenderRD::environment_glow_set_use_bicubic_upscale(bool p_enable)
{
	data->glow_bicubic_upscale = p_enable;
}

void RendererSceneRenderRD::environment_set_volumetric_fog_volume_size(int p_size, int p_depth)
{
	data->volumetric_fog_size = p_size;
	data->volumetric_fog_depth = p_depth;
}

void RendererSceneRenderRD::environment_set_volumetric_fog_filter_active(bool p_enable)
{
	data->volumetric_fog_filter_active = p_enable;
}

void RendererSceneRenderRD::environment_set_sdfgi_ray_count(
	RSE::EnvironmentSDFGIRayCount p_ray_count)
{
	RendererRD::GI::sdfgi_ray_count = p_ray_count;
}

void RendererSceneRenderRD::environment_set_sdfgi_frames_to_converge(
	RSE::EnvironmentSDFGIFramesToConverge p_frames)
{
	RendererRD::GI::sdfgi_frames_to_converge = p_frames;
}

void RendererSceneRenderRD::environment_set_sdfgi_frames_to_update_light(
	RSE::EnvironmentSDFGIFramesToUpdateLight p_update)
{
	RendererRD::GI::sdfgi_frames_to_update_light = p_update;
}

Ref<Image> RendererSceneRenderRD::environment_bake_panorama(
	RID p_env, bool p_bake_irradiance, const Size2i& p_size)
{
	ERR_FAIL_COND_V(p_env.is_null(), Ref<Image>());

	RSE::EnvironmentBG environment_background = RendererSceneRender::environment_get_background(p_env);

	if (environment_background == RSE::ENV_BG_CAMERA_FEED ||
		environment_background == RSE::ENV_BG_CANVAS ||
		environment_background == RSE::ENV_BG_KEEP) {
		return Ref<Image>(); // nothing to bake
	}

	RSE::EnvironmentAmbientSource ambient_source = RendererSceneRender::RendererSceneRender::environment_get_ambient_source(p_env);

	bool use_ambient_light = false;
	bool use_octmap = false;
	if (ambient_source == RSE::ENV_AMBIENT_SOURCE_BG &&
		(environment_background == RSE::ENV_BG_CLEAR_COLOR ||
			environment_background == RSE::ENV_BG_COLOR)) {
		use_ambient_light = true;
	}
	else {
		use_octmap = (ambient_source == RSE::ENV_AMBIENT_SOURCE_BG &&
						 environment_background == RSE::ENV_BG_SKY) ||
					 ambient_source == RSE::ENV_AMBIENT_SOURCE_SKY;
		use_ambient_light = use_octmap || ambient_source == RSE::ENV_AMBIENT_SOURCE_COLOR;
	}
	use_octmap = use_octmap || (environment_background == RSE::ENV_BG_SKY &&
								   RendererSceneRender::RendererSceneRender::environment_get_sky(p_env).is_valid());

	Color ambient_color;
	float ambient_color_sky_mix = 0.0;
	if (use_ambient_light) {
		ambient_color_sky_mix = RendererSceneRender::RendererSceneRender::environment_get_ambient_sky_contribution(p_env);
		const float ambient_energy = RendererSceneRender::RendererSceneRender::environment_get_ambient_light_energy(p_env);
		ambient_color = RendererSceneRender::RendererSceneRender::environment_get_ambient_light(p_env);
		ambient_color = ambient_color.srgb_to_linear();
		ambient_color.r *= ambient_energy;
		ambient_color.g *= ambient_energy;
		ambient_color.b *= ambient_energy;
	}

	if (use_octmap) {
		Ref<Image> panorama = sky_bake_panorama(RendererSceneRender::RendererSceneRender::environment_get_sky(p_env),
			RendererSceneRender::RendererSceneRender::environment_get_bg_energy_multiplier(p_env), p_bake_irradiance, p_size);
		if (use_ambient_light && panorama.is_valid()) {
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
		const float bg_energy_multiplier = RendererSceneRender::RendererSceneRender::environment_get_bg_energy_multiplier(p_env);
		Color panorama_color = ((environment_background == RSE::ENV_BG_CLEAR_COLOR)
									? RendererTextureStorage::get_default_clear_color()
									: RendererSceneRender::RendererSceneRender::environment_get_bg_color(p_env));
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

/* REFLECTION PROBE */

RID RendererSceneRenderRD::reflection_probe_create_framebuffer(RID p_color, RID p_depth)
{
	Vector<RID> fb;
	fb.push_back(p_color);
	fb.push_back(p_depth);
	return RD::framebuffer_create(fb);
}

/* FOG VOLUME INSTANCE */

RID RendererSceneRenderRD::fog_volume_instance_create(RID p_fog_volume)
{
	return RendererRD::Fog::fog_volume_instance_create(p_fog_volume);
}

void RendererSceneRenderRD::fog_volume_instance_set_transform(
	RID p_fog_volume_instance, const Transform3D& p_transform)
{
	RendererRD::Fog::fog_volume_instance_set_transform(
		p_fog_volume_instance, p_transform);
}

void RendererSceneRenderRD::fog_volume_instance_set_active(RID p_fog_volume_instance, bool p_active)
{
	RendererRD::Fog::fog_volume_instance_set_active(
		p_fog_volume_instance, p_active);
}

RID RendererSceneRenderRD::fog_volume_instance_get_volume(RID p_fog_volume_instance)
{
	return RendererRD::Fog::fog_volume_instance_get_volume(p_fog_volume_instance);
}

Vector3 RendererSceneRenderRD::fog_volume_instance_get_position(RID p_fog_volume_instance)
{
	return RendererRD::Fog::fog_volume_instance_get_position(
		p_fog_volume_instance);
}

/* VOXEL data->GI */

RID RendererSceneRenderRD::voxel_gi_instance_create(RID p_base)
{
	return RendererRD::GI::voxel_gi_instance_create(p_base);
}

void RendererSceneRenderRD::voxel_gi_instance_set_transform_to_data(
	RID p_probe, const Transform3D& p_xform)
{
	if (!is_dynamic_gi_supported()) {
		return;
	}

	RendererRD::GI::voxel_gi_instance_set_transform_to_data(p_probe, p_xform);
}

bool RendererSceneRenderRD::voxel_gi_needs_update(RID p_probe)
{
	if (!is_dynamic_gi_supported()) {
		return false;
	}

	return RendererRD::GI::voxel_gi_needs_update(p_probe);
}

void RendererSceneRenderRD::voxel_gi_update(RID p_probe, bool p_update_light_instances,
	const Vector<RID>& p_light_instances,
	const PagedArray<RenderGeometryInstance*>& p_dynamic_objects)
{
	if (!is_dynamic_gi_supported()) {
		return;
	}

	RendererRD::GI::voxel_gi_update(p_probe, p_update_light_instances, p_light_instances, p_dynamic_objects);
}

void RendererSceneRenderRD::_debug_sdfgi_probes(Ref<RenderSceneBuffersRD> p_render_buffers,
	RID p_framebuffer, const uint32_t p_view_count, const Projection* p_camera_with_transforms)
{
	ERR_FAIL_COND(p_render_buffers.is_null());

	if (!p_render_buffers->has_custom_data(RB_SCOPE_SDFGI)) {
		return; // nothing to debug
	}

	Ref<RendererRD::GI::SDFGI> sdfgi = p_render_buffers->get_custom_data(RB_SCOPE_SDFGI);

	sdfgi->debug_probes(p_framebuffer, p_view_count, p_camera_with_transforms);
}

////////////////////////////////
Ref<RenderSceneBuffers> RendererSceneRenderRD::render_buffers_create()
{
	Ref<RenderSceneBuffersRD> rb;
	rb.instantiate();

	rb->set_can_be_storage(_render_buffers_can_be_storage());
	rb->set_max_cluster_elements(data->max_cluster_elements);
	rb->set_preferred_data_format(_render_buffers_get_preferred_color_format());
	if (data->vrs) {
		rb->set_vrs(data->vrs);
	}

	setup_render_buffer_data(rb);

	return rb;
}

bool RendererSceneRenderRD::_compositor_effects_has_flag(const RenderDataRD* p_render_data,
	RSE::CompositorEffectFlags p_flag, RSE::CompositorEffectCallbackType p_callback_type)
{
	if (p_render_data->compositor.is_null()) {
		return false;
	}

	if (p_render_data->reflection_probe.is_valid()) {
		return false;
	}

	ERR_FAIL_COND_V(!RendererCompositorStorage::is_compositor(p_render_data->compositor), false);
	Vector<RID> re_rids = RendererCompositorStorage::compositor_get_compositor_effects(
		p_render_data->compositor, p_callback_type, true);

	for (RID rid : re_rids) {
		if (RendererCompositorStorage::compositor_effect_get_flag(rid, p_flag)) {
			return true;
		}
	}

	return false;
}

bool RendererSceneRenderRD::_has_compositor_effect(
	RSE::CompositorEffectCallbackType p_callback_type, const RenderDataRD* p_render_data)
{
	if (p_render_data->compositor.is_null()) {
		return false;
	}

	if (p_render_data->reflection_probe.is_valid()) {
		return false;
	}

	ERR_FAIL_COND_V(!RendererCompositorStorage::is_compositor(p_render_data->compositor), false);

	Vector<RID> effects = RendererCompositorStorage::compositor_get_compositor_effects(
		p_render_data->compositor, p_callback_type, true);

	return effects.size() > 0;
}

void RendererSceneRenderRD::_render_buffers_ensure_screen_texture(const RenderDataRD* p_render_data)
{
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	if (!rb->has_internal_texture()) {
		// We're likely rendering reflection probes where we can't use our backbuffers.
		return;
	}

	bool can_use_storage = _render_buffers_can_be_storage();
	Size2i size = rb->get_internal_size();

	// When upscaling, the blur texture needs to be at the target size for post-processing to work.
	// We prefer to use a dedicated backbuffer copy texture instead if the blur texture is not an
	// option so shader effects work correctly.
	Size2i target_size = rb->get_target_size();
	bool internal_size_matches =
		(size.width == target_size.width) && (size.height == target_size.height);
	bool reuse_blur_texture = !rb->has_upscaled_texture() || internal_size_matches;
	if (reuse_blur_texture) {
		rb->allocate_blur_textures();
	}
	else {
		if (!rb->has_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_COLOR)) {
			uint32_t usage_bits =
				RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT;
			usage_bits |= can_use_storage ? RDC::TEXTURE_USAGE_STORAGE_BIT
										  : RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
			// This needs to have mipmaps if any shader needs textureLod to work on screen_texture
			uint32_t mipmaps_required =
				Image::get_image_required_mipmaps(size.x, size.y, Image::FORMAT_RGBAH);
			rb->create_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_COLOR, rb->get_base_data_format(),
				usage_bits, RenderingDeviceCommons::TEXTURE_SAMPLES_1, {0, 0}, 0U,
				mipmaps_required);
		}
	}
}

void RendererSceneRenderRD::_render_buffers_copy_screen_texture(const RenderDataRD* p_render_data)
{
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	if (!rb->has_internal_texture()) {
		// We're likely rendering reflection probes where we can't use our backbuffers.
		return;
	}

	RD::draw_command_begin_label("Copy Screen Texture");

	String texture_name;
	bool can_use_storage = _render_buffers_can_be_storage();
	Size2i size = rb->get_internal_size();

	// When upscaling, the blur texture needs to be at the target size for post-processing to work.
	// We prefer to use a dedicated backbuffer copy texture instead if the blur texture is not an
	// option so shader effects work correctly.
	Size2i target_size = rb->get_target_size();
	bool internal_size_matches =
		(size.width == target_size.width) && (size.height == target_size.height);
	bool reuse_blur_texture = !rb->has_upscaled_texture() || internal_size_matches;
	if (reuse_blur_texture) {
		texture_name = RB_TEX_BLUR_0;
	}
	else {
		texture_name = RB_TEX_BACK_COLOR;
	}

	for (uint32_t v = 0; v < rb->get_view_count(); v++) {
		RID texture = rb->get_internal_texture(v);
		int mipmaps = int(rb->get_texture_format(RB_SCOPE_BUFFERS, texture_name).mipmaps);
		RID dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, texture_name, v, 0);

		if (can_use_storage) {
			RendererRD::CopyEffects::copy_to_rect(texture, dest, Rect2i(0, 0, size.x, size.y));
		}
		else {
			RID fb = FramebufferCacheRD::get_cache(dest);
			RendererRD::CopyEffects::copy_to_fb_rect(texture, fb, Rect2i(0, 0, size.x, size.y));
		}

		for (int i = 1; i < mipmaps; i++) {
			RID source = dest;
			dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, texture_name, v, i);
			Size2i msize = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, texture_name, i);

			if (can_use_storage) {
				RendererRD::CopyEffects::make_mipmap(source, dest, msize);
			}
			else {
				RendererRD::CopyEffects::make_mipmap_raster(source, dest, msize);
			}
		}
	}

	RD::draw_command_end_label();
}

void RendererSceneRenderRD::_render_buffers_ensure_depth_texture(const RenderDataRD* p_render_data)
{
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	if (!rb->has_depth_texture()) {
		// We're likely rendering reflection probes where we can't use our backbuffers.
		return;
	}

	// Note, this only creates our back depth texture if we haven't already created it.
	uint32_t usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT;
	usage_bits |= RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;
	usage_bits |= RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT; // Set this as color attachment because
														  // we're copying data into it, it's not
														  // actually used as a depth buffer

	rb->create_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH, RDC::DATA_FORMAT_R32_SFLOAT, usage_bits,
		RDC::TEXTURE_SAMPLES_1);
}

void RendererSceneRenderRD::_render_buffers_copy_depth_texture(
	const RenderDataRD* p_render_data, bool p_use_msaa)
{
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	if (!rb->has_depth_texture()) {
		// We're likely rendering reflection probes where we can't use our backbuffers.
		return;
	}

	RD::draw_command_begin_label("Copy Depth Texture");

	bool can_use_storage = _render_buffers_can_be_storage();
	Size2i size = rb->get_internal_size();
	for (uint32_t v = 0; v < p_render_data->scene_data->view_count; v++) {
		RID depth_texture = rb->get_depth_texture(v);
		RID depth_back_texture = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH, v, 0);

		if (can_use_storage) {
			RendererRD::CopyEffects::copy_depth_to_rect(
				depth_texture, depth_back_texture, Rect2i(0, 0, size.x, size.y));
		}
		else {
			RID depth_back_fb = FramebufferCacheRD::get_cache(depth_back_texture);
			if (p_use_msaa) {
				static const int texture_multisamples[RSE::VIEWPORT_MSAA_MAX] = {1, 2, 4, 8};

				data->resolve_effects->resolve_depth_raster(
					rb->get_depth_msaa(v), depth_back_fb, texture_multisamples[rb->get_msaa_3d()]);
			}
			else {
				RendererRD::CopyEffects::copy_to_fb_rect(
					depth_texture, depth_back_fb, Rect2i(0, 0, size.x, size.y));
			}
		}
	}

	RD::draw_command_end_label();
}

void RendererSceneRenderRD::_render_buffers_post_process_and_tonemap(
	const RenderDataRD* p_render_data, bool p_use_msaa)
{
	ERR_FAIL_NULL(p_render_data);

	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	ERR_FAIL_COND_MSG(p_render_data->reflection_probe.is_valid(),
		"Post processes should not be applied on reflection probes.");

	// Glow, auto exposure and DoF (if enabled).

	Size2i target_size = rb->get_target_size();
	bool can_use_effects =
		target_size.x >= 8 && target_size.y >= 8; // FIXME I think this should check internal size,
												  // we do all our post processing at this size...
	can_use_effects &= _debug_draw_can_use_effects(data->debug_draw);
	bool can_use_storage = _render_buffers_can_be_storage();

	RSE::ViewportScaling3DMode scale_mode = rb->get_scaling_3d_mode();
	bool use_upscaled_texture = rb->has_upscaled_texture() &&
								(scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_FSR2 ||
									scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL);
	RendererRD::SpatialUpscaler* spatial_upscaler = nullptr;
	if (can_use_effects) {
		if (scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_FSR) {
			spatial_upscaler = data->fsr;
		}
		else if (scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_SPATIAL) {
#if METAL_ENABLED
			spatial_upscaler = data->mfx_spatial;
#endif
		}
	}

	bool use_fxaa = rb->get_screen_space_aa() == RSE::VIEWPORT_SCREEN_SPACE_AA_FXAA;
	bool use_smaa = data->smaa && rb->get_screen_space_aa() == RSE::VIEWPORT_SCREEN_SPACE_AA_SMAA;
	// If doing bilinear or nearest scaling + FXAA / SMAA, the framebuffer must be scaled in a
	// framebuffer copy after AA is applied.
	bool using_scaling_pass =
		spatial_upscaler ||
		((use_fxaa || use_smaa) && (scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR ||
									   scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_NEAREST));

	RID render_target = rb->get_render_target();
	RID color_texture =
		use_upscaled_texture ? rb->get_upscaled_texture() : rb->get_internal_texture();
	Size2i color_size = use_upscaled_texture ? target_size : rb->get_internal_size();

	bool dest_is_msaa_2d =
		rb->get_view_count() == 1 &&
		RendererRD::TextureStorage::render_target_get_msaa(render_target) != RSE::VIEWPORT_MSAA_DISABLED;

	bool using_dof =
		RendererCameraAttributes::camera_attributes_uses_dof(p_render_data->camera_attributes);

	if (using_dof && p_render_data->transparent_bg) {
		WARN_PRINT_ONCE("Depth of field is not supported in viewports with a transparent "
						"background. Disabling DoF in transparent viewport.");
		using_dof = false;
	}

	if (can_use_effects && using_dof) {
		RENDER_TIMESTAMP("Depth of Field");
		RD::draw_command_begin_label("DOF");

		rb->allocate_blur_textures();

		RendererRD::BokehDOF::BokehBuffers buffers;

		// Textures we use
		std::get<0>(buffers) = color_size;
		std::get<3>(buffers) = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, 0, 0);
		std::get<4>(buffers)[0] = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, 0, 0);
		std::get<4>(buffers)[1] = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, 0, 1);

		if (can_use_storage) {
			for (uint32_t i = 0; i < rb->get_view_count(); i++) {
				std::get<1>(buffers) = use_upscaled_texture ? rb->get_upscaled_texture(i)
															: rb->get_internal_texture(i);
				std::get<2>(buffers) = rb->get_depth_texture(i);

				// In stereo p_render_data->z_near and p_render_data->z_far can be offset for our
				// combined frustum.
				float z_near = p_render_data->scene_data->view_projection[i].get_z_near();
				float z_far = p_render_data->scene_data->view_projection[i].get_z_far();
				data->bokeh_dof->bokeh_dof_compute(buffers, p_render_data->camera_attributes, z_near,
					z_far, p_render_data->scene_data->cam_orthogonal);
			};
		}
		else {
			// Set framebuffers.
			std::get<6>(buffers) = rb->weight_buffers[1].second;
			std::get<7>(buffers)[0] = rb->weight_buffers[2].second;
			std::get<7>(buffers)[1] = rb->weight_buffers[3].second;
			std::get<9>(buffers)[0] = rb->weight_buffers[0].first;
			std::get<9>(buffers)[1] = rb->weight_buffers[1].first;
			std::get<9>(buffers)[2] = rb->weight_buffers[2].first;
			std::get<9>(buffers)[3] = rb->weight_buffers[3].first;

			// Set weight buffers.
			std::get<8>(buffers) = rb->weight_buffers[0].second;

			for (uint32_t i = 0; i < rb->get_view_count(); i++) {
				std::get<1>(buffers) = use_upscaled_texture ? rb->get_upscaled_texture(i)
															: rb->get_internal_texture(i);
				std::get<2>(buffers) =
					p_use_msaa ? rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH, i, 0)
							   : rb->get_depth_texture(i);
				std::get<5>(buffers) = FramebufferCacheRD::get_cache(
					std::get<1>(buffers)); // TODO move this into bokeh_dof_raster, we can do this
										   // internally

				// In stereo p_render_data->z_near and p_render_data->z_far can be offset for our
				// combined frustum.
				float z_near = p_render_data->scene_data->view_projection[i].get_z_near();
				float z_far = p_render_data->scene_data->view_projection[i].get_z_far();
				data->bokeh_dof->bokeh_dof_raster(buffers, p_render_data->camera_attributes, z_near,
					z_far, p_render_data->scene_data->cam_orthogonal);
			}
		}
		RD::draw_command_end_label();
	}

	float auto_exposure_scale = 1.0;

	if (can_use_effects && RendererCameraAttributes::camera_attributes_uses_auto_exposure(
							   p_render_data->camera_attributes)) {
		RENDER_TIMESTAMP("Auto exposure");

		RD::draw_command_begin_label("Auto Exposure");

		Ref<RendererRD::Luminance::LuminanceBuffers> luminance_buffers =
			data->luminance->get_luminance_buffers(rb);

		uint64_t auto_exposure_version =
			RendererCameraAttributes::camera_attributes_get_auto_exposure_version(
				p_render_data->camera_attributes);
		bool set_immediate = auto_exposure_version != rb->get_auto_exposure_version();
		rb->set_auto_exposure_version(auto_exposure_version);

		double step = RendererCameraAttributes::camera_attributes_get_auto_exposure_adjust_speed(
						  p_render_data->camera_attributes) *
					  data->time_step;
		float auto_exposure_min_sensitivity =
			RendererCameraAttributes::camera_attributes_get_auto_exposure_min_sensitivity(
				p_render_data->camera_attributes);
		float auto_exposure_max_sensitivity =
			RendererCameraAttributes::camera_attributes_get_auto_exposure_max_sensitivity(
				p_render_data->camera_attributes);
		data->luminance->luminance_reduction(rb->get_internal_texture(), rb->get_internal_size(),
			luminance_buffers, auto_exposure_min_sensitivity, auto_exposure_max_sensitivity, step,
			set_immediate);

		// Swap final reduce with prev luminance.

		auto_exposure_scale = RendererCameraAttributes::camera_attributes_get_auto_exposure_scale(
			p_render_data->camera_attributes);

		Renderer::redraw_request(); // Redraw all the time if auto exposure rendering
												  // is on.
		RD::draw_command_end_label();
	}

	if (can_use_effects && p_render_data->environment.is_valid() &&
		RendererSceneRender::environment_get_glow_enabled(p_render_data->environment)) {
		RENDER_TIMESTAMP("Glow");

		rb->allocate_blur_textures();

		int mipmaps = int(rb->get_texture_format(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1).mipmaps);
		Vector<float> glow_levels = RendererSceneRender::environment_get_glow_levels(p_render_data->environment);
		bool use_debanding =
			rb->get_use_debanding() && !RendererRD::TextureStorage::render_target_is_using_hdr(render_target);

		int max_glow_index = -1;
		int min_glow_level = RSE::MAX_GLOW_LEVELS;
		for (int i = 0; i < RSE::MAX_GLOW_LEVELS; i++) {
			if (glow_levels[i] > 0.01) {
				max_glow_index = MAX(max_glow_index, i);
				min_glow_level = MIN(min_glow_level, i);
			}
		}

		max_glow_index = MIN(max_glow_index, mipmaps - 1);

		float luminance_multiplier = rb->get_luminance_multiplier();
		if (can_use_storage) {
			RD::draw_command_begin_label("Gaussian Glow");
			RID luminance_texture;
			if (RendererCameraAttributes::camera_attributes_uses_auto_exposure(
					p_render_data->camera_attributes)) {
				luminance_texture = data->luminance->get_current_luminance_buffer(
					rb); // this will return and empty RID if we don't have an auto exposure buffer
			}
			for (uint32_t l = 0; l < rb->get_view_count(); l++) {
				Size2i vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, 0);
				RID source = rb->get_internal_texture(l);
				RID dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, 0);
				RendererRD::CopyEffects::gaussian_glow(source, dest, vp_size,
					RendererSceneRender::environment_get_glow_strength(p_render_data->environment), true,
					RendererSceneRender::environment_get_glow_hdr_luminance_cap(p_render_data->environment),
					RendererSceneRender::environment_get_exposure(p_render_data->environment),
					RendererSceneRender::environment_get_glow_bloom(p_render_data->environment),
					RendererSceneRender::environment_get_glow_hdr_bleed_threshold(p_render_data->environment),
					RendererSceneRender::environment_get_glow_hdr_bleed_scale(p_render_data->environment),
					luminance_texture, auto_exposure_scale);

				for (int i = 1; i < (max_glow_index + 1); i++) {
					source = dest;
					vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, i);
					dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, i);
					RendererRD::CopyEffects::gaussian_glow(source, dest, vp_size,
						RendererSceneRender::environment_get_glow_strength(p_render_data->environment));
				}
			}
			RD::draw_command_end_label();
		}
		else {
			// For the mobile renderer we blur down and up the mip chain. Which works out to
			// (2*level-1) passes. This allows us to gather our levels at low resolutions and
			// ultimately save a lot of texture read bandwidth. The tradeoff is that we need to use
			// single-pass blur to minimize the number of render passes.

			RID source;
			RID dest;

			for (uint32_t l = 0; l < rb->get_view_count(); l++) {
				RD::draw_command_begin_label("Gaussian Glow downsample");

				Size2i source_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_COLOR, 0);

				source = rb->get_internal_texture(l);
				dest = rb->get_texture_slice(
					RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, 1); // Level 1 is quarter res.

				RendererRD::CopyEffects::gaussian_glow_downsample_raster(source, dest, luminance_multiplier,
					source_size, RendererSceneRender::environment_get_glow_strength(p_render_data->environment), true,
					RendererSceneRender::environment_get_glow_hdr_luminance_cap(p_render_data->environment),
					RendererSceneRender::environment_get_exposure(p_render_data->environment),
					RendererSceneRender::environment_get_glow_bloom(p_render_data->environment),
					RendererSceneRender::environment_get_glow_hdr_bleed_threshold(p_render_data->environment),
					RendererSceneRender::environment_get_glow_hdr_bleed_scale(p_render_data->environment));

				Size2i vp_size;
				for (int i = 1; i < (max_glow_index + 1); i++) {
					source = dest;
					vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, i);
					dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, i + 1);

					RendererRD::CopyEffects::gaussian_glow_downsample_raster(source, dest,
						luminance_multiplier, vp_size,
						RendererSceneRender::environment_get_glow_strength(p_render_data->environment));
				}
				RD::draw_command_end_label();
				RD::draw_command_begin_label("Gaussian Glow upsample");

				if (max_glow_index <= 0) {
					// Only layer 1 is visible, just copy over.
					source = RendererRD::TextureStorage::texture_rd_get_default(RendererRD::TextureStorage::
							DEFAULT_RD_TEXTURE_BLACK); // Technically a waste, but oh well. I'm not
													   // optimizing for the case of only level 1.
					vp_size = rb->get_texture_slice_size(
						RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, 2); // RB_TEX_BLUR_0 is double the size of
															 // RB_TEX_BLUR_1, so go up a mip level.
					dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, l, 2);
					RID blend_tex = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, 1);
					source_size = vp_size;

					RendererRD::CopyEffects::gaussian_glow_upsample_raster(source, dest, blend_tex,
						luminance_multiplier, source_size, vp_size, glow_levels[0], 0.0,
						use_debanding);
				}

				for (int i = max_glow_index - 1; i >= 0; i--) {
					source = dest;
					source_size =
						rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, i + 3);
					vp_size = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0,
						i + 2); // RB_TEX_BLUR_0 is double the size of RB_TEX_BLUR_1, so go up a mip
								// level.
					dest = rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, l, i + 2);
					RID blend_tex =
						rb->get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, l, i + 1);

					RendererRD::CopyEffects::gaussian_glow_upsample_raster(source, dest, blend_tex,
						luminance_multiplier, source_size, vp_size, glow_levels[i],
						i == (max_glow_index - 1) ? glow_levels[i + 1] : 1.0, use_debanding);
				}
				RD::draw_command_end_label();
			}
		}
	}

	{
		RENDER_TIMESTAMP("Tonemap");
		RD::draw_command_begin_label("Tonemap");

		RendererRD::ToneMapper::TonemapSettings tonemap = RendererRD::ToneMapper::make_tonemap_settings();

		bool using_hdr = RendererRD::TextureStorage::render_target_is_using_hdr(render_target);

		std::get<16>(tonemap) = data->luminance->get_current_luminance_buffer(rb);
		if (can_use_effects &&
			RendererCameraAttributes::camera_attributes_uses_auto_exposure(
				p_render_data->camera_attributes) &&
			std::get<16>(tonemap).is_valid()) {
			std::get<14>(tonemap) = true;
			std::get<15>(tonemap) = auto_exposure_scale;
		}
		else {
			std::get<16>(tonemap) = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
		}

		if (can_use_effects && p_render_data->environment.is_valid() &&
			RendererSceneRender::environment_get_glow_enabled(p_render_data->environment)) {
			std::get<0>(tonemap) = true;
			std::get<1>(tonemap) = RendererSceneRender::environment_get_glow_blend_mode(p_render_data->environment);
			std::get<2>(tonemap) =
				std::get<1>(tonemap) == RSE::ENV_GLOW_BLEND_MODE_MIX
					? RendererSceneRender::environment_get_glow_mix(p_render_data->environment)
					: RendererSceneRender::environment_get_glow_intensity(p_render_data->environment);
			for (int i = 0; i < RSE::MAX_GLOW_LEVELS; i++) {
				std::get<4>(tonemap)[i] = RendererSceneRender::environment_get_glow_levels(p_render_data->environment)[i];
			}

			Size2i msize = rb->get_texture_slice_size(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, 0);
			std::get<5>(tonemap).x = msize.width;
			std::get<5>(tonemap).y = msize.height;
			std::get<6>(tonemap) = data->glow_bicubic_upscale;

			if (can_use_storage) {
				std::get<7>(tonemap) = rb->get_texture(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1);
			}
			else {
				std::get<7>(tonemap) = rb->get_texture_slice(
					RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, 0, 2, rb->get_view_count());
			}

			if (RendererSceneRender::environment_get_glow_map(p_render_data->environment).is_valid()) {
				std::get<3>(tonemap) =
					RendererSceneRender::environment_get_glow_map_strength(p_render_data->environment);
				std::get<8>(tonemap) = RendererRD::TextureStorage::texture_get_rd_texture(
					RendererSceneRender::environment_get_glow_map(p_render_data->environment));
			}
			else {
				std::get<3>(tonemap) = 0.0f;
				std::get<8>(tonemap) = RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
			}

		}
		else {
			std::get<7>(tonemap) = RendererRD::TextureStorage::texture_rd_get_default(
				rb->get_view_count() > 1
					? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
					: RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
			std::get<8>(tonemap) = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
		}

		std::get<25>(tonemap) = use_fxaa;
		std::get<27>(tonemap) = Vector2i(color_size.x, color_size.y);

		if (p_render_data->environment.is_valid()) {
			// When we are using RGB10A2 render buffer format, our scene
			// is limited to a maximum of 2.0. In this case we should limit
			// the max white of tonemappers, specifically AgX which defaults
			// to a high white value.
			bool limit_agx_white =
				rb->get_base_data_format() == RDC::DATA_FORMAT_A2B10G10R10_UNORM_PACK32;

			// When using HDR 2D, we use the parent window's output max value.
			// Otherwise, we're tonemapping to an SDR low bit depth buffer, so
			// we need to use SDR range with a max value of 1.0.
			float max_value = using_hdr ? p_render_data->window_output_max_value : 1.0;

			std::get<9>(tonemap) = RendererSceneRender::environment_get_tone_mapper(p_render_data->environment);
			RendererEnvironmentStorage::TonemapParameters params =
				RendererSceneRender::environment_get_tonemap_parameters(
					p_render_data->environment, limit_agx_white, max_value);
			std::get<10>(tonemap)[0] = params[0];
			std::get<10>(tonemap)[1] = params[1];
			std::get<10>(tonemap)[2] = params[2];
			std::get<10>(tonemap)[3] = params[3];
			std::get<12>(tonemap) =
				RendererSceneRender::environment_get_white(p_render_data->environment, limit_agx_white, max_value);
			std::get<11>(tonemap) = RendererSceneRender::environment_get_exposure(p_render_data->environment);
			std::get<13>(tonemap) = max_value;
		}

		std::get<22>(tonemap) = false;
		std::get<23>(tonemap) = false;
		std::get<24>(tonemap) = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		std::get<31>(tonemap) = !using_hdr;

		if (can_use_effects && p_render_data->environment.is_valid()) {
			std::get<18>(tonemap) = RendererSceneRender::environment_get_adjustments_enabled(p_render_data->environment);
			std::get<19>(tonemap) = RendererSceneRender::environment_get_adjustments_brightness(p_render_data->environment);
			std::get<20>(tonemap) = RendererSceneRender::environment_get_adjustments_contrast(p_render_data->environment);
			std::get<21>(tonemap) = RendererSceneRender::environment_get_adjustments_saturation(p_render_data->environment);
			if (RendererSceneRender::environment_get_adjustments_enabled(p_render_data->environment) &&
				RendererSceneRender::environment_get_color_correction(p_render_data->environment).is_valid()) {
				std::get<22>(tonemap) = true;
				std::get<23>(tonemap) =
					RendererSceneRender::environment_get_use_1d_color_correction(p_render_data->environment);
				std::get<24>(tonemap) = RendererRD::TextureStorage::texture_get_rd_texture(
					RendererSceneRender::environment_get_color_correction(p_render_data->environment),
					!std::get<31>(tonemap));
			}
		}

		std::get<17>(tonemap) = rb->get_luminance_multiplier();
		std::get<29>(tonemap) = rb->get_view_count();

		RID dest_fb;
		RDC::DataFormat dest_fb_format;
		if (using_scaling_pass || use_smaa) {
			// If we use a spatial upscaler to upscale or data->SMAA to antialias we need to write our
			// result into an intermediate buffer. Note that this is cached so we only create the
			// texture the first time.
			dest_fb_format = rb->get_base_data_format();
			RID dest_texture =
				rb->create_texture(SNAME("Tonemapper"), SNAME("destination"), dest_fb_format,
					RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT |
						RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT,
					RDC::TEXTURE_SAMPLES_1, color_size, 0, 1, true, true);
			dest_fb = FramebufferCacheRD::get_cache(dest_texture);
			std::get<28>(tonemap) = color_size;
		}
		else {
			// If we do a nearest or bilinear upscale, we just render into our render target and our
			// shader will upscale automatically. Target size in this case is lying as we never get
			// our real target size communicated. Bit nasty but...

			if (dest_is_msaa_2d) {
				dest_fb = FramebufferCacheRD::get_cache(
					RendererRD::TextureStorage::render_target_get_rd_texture_msaa(render_target));
				RendererRD::TextureStorage::render_target_set_msaa_needs_resolve(
					render_target, true); // Make sure this gets resolved.
			}
			else {
				dest_fb = RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target);
			}

			std::get<28>(tonemap) = RendererRD::TextureStorage::render_target_get_size(render_target);
			std::get<30>(tonemap) = scale_mode != RSE::VIEWPORT_SCALING_3D_MODE_NEAREST;
		}

		std::get<26>(tonemap) =
			RendererRD::ToneMapper::DEBANDING_MODE_DISABLED;
		if (rb->get_use_debanding() && !using_hdr) {
			if (use_smaa) {
				// data->SMAA will apply 8-bit debanding.
				if (!can_use_storage) {
					// When can_use_storage is false, the intermediate destination buffer will be 10
					// bit, so additional tonemap debanding is needed. This stage of debanding is
					// especially needed for glow effects.
					std::get<26>(tonemap) = RendererRD::ToneMapper::DEBANDING_MODE_10_BIT;
				}
			}
			else {
				// The final destination buffer of this viewport will be 8-bit integer, so match
				// that format.
				std::get<26>(tonemap) =
					RendererRD::ToneMapper::DEBANDING_MODE_8_BIT;
			}
		}

		if (can_use_storage) {
			data->tone_mapper->tonemapper(color_texture, dest_fb, tonemap);
		}
		else {
			data->tone_mapper->tonemapper_mobile(color_texture, dest_fb, tonemap);
		}

		RD::draw_command_end_label();
	}

	if (use_smaa) {
		RENDER_TIMESTAMP("data->SMAA");
		RD::draw_command_begin_label("data->SMAA");

		bool using_hdr = RendererRD::TextureStorage::render_target_is_using_hdr(render_target);

		RID dest_fb;
		if (using_scaling_pass) {
			rb->create_texture(SNAME("data->SMAA"), SNAME("destination"), rb->get_base_data_format(),
				RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT |
					RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT,
				RDC::TEXTURE_SAMPLES_1, Size2i(), 0, 1, true, true);
		}
		if (rb->get_view_count() > 1) {
			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				RID source_texture =
					rb->get_texture_slice(SNAME("Tonemapper"), SNAME("destination"), v, 0);

				RID dest_texture;
				if (using_scaling_pass) {
					dest_texture = rb->get_texture_slice(SNAME("data->SMAA"), SNAME("destination"), v, 0);
				}
				else {
					dest_texture =
						RendererRD::TextureStorage::render_target_get_rd_texture_slice(render_target, v);
				}
				dest_fb = FramebufferCacheRD::get_cache(dest_texture);

				data->smaa->process(rb, source_texture, dest_fb, rb->get_use_debanding() && !using_hdr);
			}
		}
		else {
			RID source_texture = rb->get_texture(SNAME("Tonemapper"), SNAME("destination"));

			if (using_scaling_pass) {
				RID dest_texture = rb->create_texture(SNAME("data->SMAA"), SNAME("destination"),
					rb->get_base_data_format(),
					RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT |
						RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT,
					RDC::TEXTURE_SAMPLES_1, Size2i(), 0, 1, true, true);
				dest_fb = FramebufferCacheRD::get_cache(dest_texture);
			}
			else {
				if (dest_is_msaa_2d) {
					dest_fb = FramebufferCacheRD::get_cache(
						RendererRD::TextureStorage::render_target_get_rd_texture_msaa(render_target));
					RendererRD::TextureStorage::render_target_set_msaa_needs_resolve(
						render_target, true); // Make sure this gets resolved.
				}
				else {
					dest_fb = RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target);
				}
			}

			data->smaa->process(rb, source_texture, dest_fb, rb->get_use_debanding() && !using_hdr);
		}

		RD::draw_command_end_label();
	}

	if (rb.is_valid() && using_scaling_pass) {
		RD::draw_command_begin_label(
			spatial_upscaler ? spatial_upscaler->get_label() : "3D Viewport Scaling");

		if (spatial_upscaler) {
			spatial_upscaler->ensure_context(rb);

			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				RID source_texture = rb->get_texture_slice(
					use_smaa ? SNAME("data->SMAA") : SNAME("Tonemapper"), SNAME("destination"), v, 0);
				RID dest_texture =
					RendererRD::TextureStorage::render_target_get_rd_texture_slice(render_target, v);

				spatial_upscaler->process(rb, source_texture, dest_texture);
			}
		}
		else {
			// If no spatial upscaler is set, we are using bilinear or nearest filtering for
			// scaling. This is only necessary if screen-space antialiasing is active, otherwise
			// this happens automatically during tonemapping.
			RID source_texture = rb->get_texture(
				use_smaa ? SNAME("data->SMAA") : SNAME("Tonemapper"), SNAME("destination"));
			RID dest_texture = RendererRD::TextureStorage::render_target_get_rd_texture(render_target);
			RID dest_fb = FramebufferCacheRD::get_cache(dest_texture);
			RendererRD::CopyEffects::copy_to_fb_rect(source_texture, dest_fb,
				Rect2i(Point2i(), rb->get_target_size()), false, false, false, false, RID(),
				rb->get_view_count() > 1, false, false, false, Rect2(), 1.0,
				scale_mode != RSE::VIEWPORT_SCALING_3D_MODE_NEAREST);
		}

		if (dest_is_msaa_2d) {
			// We can't upscale directly into our MSAA buffer so we need to do a copy
			RID source_texture = RendererRD::TextureStorage::render_target_get_rd_texture(render_target);
			RID dest_fb = FramebufferCacheRD::get_cache(
				RendererRD::TextureStorage::render_target_get_rd_texture_msaa(render_target));
			RendererRD::CopyEffects::copy_to_fb_rect(
				source_texture, dest_fb, Rect2i(Point2i(), rb->get_target_size()));

			RendererRD::TextureStorage::render_target_set_msaa_needs_resolve(
				render_target, true); // Make sure this gets resolved.
		}

		RD::draw_command_end_label();
	}

	RendererRD::TextureStorage::render_target_disable_clear_request(render_target);
}

void RendererSceneRenderRD::_post_process_subpass(
	RID p_source_texture, RID p_framebuffer, const RenderDataRD* p_render_data)
{
	RD::draw_command_begin_label("Post Process Subpass");

	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	// FIXME: Our input it our internal_texture, shouldn't this be using internal_size ??
	// Seeing we don't support data->FSR in our mobile renderer right now target_size = internal_size...
	Size2i target_size = rb->get_target_size();
	bool can_use_effects =
		target_size.x >= 8 && target_size.y >= 8 && data->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_DISABLED;

	RD::DrawListID draw_list = RD::draw_list_switch_to_next_pass();

	RendererRD::ToneMapper::TonemapSettings tonemap = RendererRD::ToneMapper::make_tonemap_settings();

	bool using_hdr = RendererRD::TextureStorage::render_target_is_using_hdr(rb->get_render_target());

	if (p_render_data->environment.is_valid()) {
		// When we are using RGB10A2 render buffer format, our scene
		// is limited to a maximum of 2.0. In this case we should limit
		// the max white of tonemappers, specifically AgX which defaults
		// to a high white value.
		bool limit_agx_white =
			rb->get_base_data_format() == RDC::DATA_FORMAT_A2B10G10R10_UNORM_PACK32;

		// When using HDR 2D, we use the parent window's output max value.
		// Otherwise, we're tonemapping to an SDR low bit depth buffer, so
		// we need to use SDR range with a max value of 1.0.
		float max_value = using_hdr ? p_render_data->window_output_max_value : 1.0;

		std::get<9>(tonemap) = RendererSceneRender::environment_get_tone_mapper(p_render_data->environment);
		RendererEnvironmentStorage::TonemapParameters params = RendererSceneRender::environment_get_tonemap_parameters(
			p_render_data->environment, limit_agx_white, max_value);
		std::get<10>(tonemap)[0] = params[0];
		std::get<10>(tonemap)[1] = params[1];
		std::get<10>(tonemap)[2] = params[2];
		std::get<10>(tonemap)[3] = params[3];
		std::get<11>(tonemap) = RendererSceneRender::environment_get_exposure(p_render_data->environment);
		std::get<12>(tonemap) =
			RendererSceneRender::environment_get_white(p_render_data->environment, limit_agx_white, max_value);
		std::get<13>(tonemap) = max_value;
	}

	// We don't support glow or auto exposure here, if they are needed, don't use subpasses!
	// The problem is that we need to use the result so far and process them before we can
	// apply this to our results.
	if (can_use_effects && p_render_data->environment.is_valid() &&
		RendererSceneRender::environment_get_glow_enabled(p_render_data->environment)) {
		ERR_FAIL_MSG("Glow is not supported when using subpasses.");
	}

	if (can_use_effects && RendererCameraAttributes::camera_attributes_uses_auto_exposure(
							   p_render_data->camera_attributes)) {
		ERR_FAIL_MSG("Auto Exposure is not supported when using subpasses.");
	}

	std::get<0>(tonemap) = false;
	std::get<7>(tonemap) = RendererRD::TextureStorage::texture_rd_get_default(
		rb->get_view_count() > 1 ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								 : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
	std::get<8>(tonemap) = RendererRD::TextureStorage::texture_rd_get_default(
		RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
	std::get<14>(tonemap) = false;
	std::get<16>(tonemap) = RendererRD::TextureStorage::texture_rd_get_default(
		RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);

	std::get<22>(tonemap) = false;
	std::get<23>(tonemap) = false;
	std::get<24>(tonemap) = RendererRD::TextureStorage::texture_rd_get_default(
		RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
	std::get<31>(tonemap) = !using_hdr;

	if (can_use_effects && p_render_data->environment.is_valid()) {
		std::get<18>(tonemap) = RendererSceneRender::environment_get_adjustments_enabled(p_render_data->environment);
		std::get<19>(tonemap) = RendererSceneRender::environment_get_adjustments_brightness(p_render_data->environment);
		std::get<20>(tonemap) = RendererSceneRender::environment_get_adjustments_contrast(p_render_data->environment);
		std::get<21>(tonemap) = RendererSceneRender::environment_get_adjustments_saturation(p_render_data->environment);
		if (RendererSceneRender::environment_get_adjustments_enabled(p_render_data->environment) &&
			RendererSceneRender::environment_get_color_correction(p_render_data->environment).is_valid()) {
			std::get<22>(tonemap) = true;
			std::get<23>(tonemap) =
				RendererSceneRender::environment_get_use_1d_color_correction(p_render_data->environment);
			std::get<24>(tonemap) = RendererRD::TextureStorage::texture_get_rd_texture(
				RendererSceneRender::environment_get_color_correction(p_render_data->environment),
				!std::get<31>(tonemap));
		}
	}

	std::get<27>(tonemap) = Vector2i(target_size.x, target_size.y);

	std::get<17>(tonemap) = rb->get_luminance_multiplier();
	std::get<29>(tonemap) = rb->get_view_count();

	if (rb->get_use_debanding() && !using_hdr) {
		std::get<26>(tonemap) =
			RendererRD::ToneMapper::DEBANDING_MODE_8_BIT;
	}
	else {
		std::get<26>(tonemap) =
			RendererRD::ToneMapper::DEBANDING_MODE_DISABLED;
	}

	data->tone_mapper->tonemapper_subpass(draw_list, p_source_texture,
		RD::framebuffer_get_format(p_framebuffer), tonemap);

	RD::draw_command_end_label();
}

void RendererSceneRenderRD::_disable_clear_request(const RenderDataRD* p_render_data)
{
	ERR_FAIL_COND(p_render_data->render_buffers.is_null());

	RendererRD::TextureStorage::render_target_disable_clear_request(
		p_render_data->render_buffers->get_render_target());
}

bool RendererSceneRenderRD::_debug_draw_can_use_effects(RSE::ViewportDebugDraw p_debug_draw)
{
	bool can_use_effects = true;
	switch (p_debug_draw) {
	// No debug draw, use camera effects
	case RSE::VIEWPORT_DEBUG_DRAW_DISABLED:
		can_use_effects = true;
		break;
	// Modes that completely override rendering to draw debug information should disable camera
	// effects.
	case RSE::VIEWPORT_DEBUG_DRAW_UNSHADED:
	case RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW:
	case RSE::VIEWPORT_DEBUG_DRAW_WIREFRAME:
	case RSE::VIEWPORT_DEBUG_DRAW_VOXEL_GI_ALBEDO:
	case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_OMNI_LIGHTS:
	case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_SPOT_LIGHTS:
	case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_AREA_LIGHTS:
	case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_DECALS:
	case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_REFLECTION_PROBES:
	case RSE::VIEWPORT_DEBUG_DRAW_INTERNAL_BUFFER:
		can_use_effects = false;
		break;
	// Modes that draws information over part of the viewport needs camera effects because we see
	// partially the normal draw mode.
	case RSE::VIEWPORT_DEBUG_DRAW_SHADOW_ATLAS:
	case RSE::VIEWPORT_DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS:
	case RSE::VIEWPORT_DEBUG_DRAW_DECAL_ATLAS:
	case RSE::VIEWPORT_DEBUG_DRAW_AREA_LIGHT_ATLAS:
	case RSE::VIEWPORT_DEBUG_DRAW_MOTION_VECTORS:
	// Modes that draws a buffer over viewport needs camera effects because if the buffer is not
	// available it will be equivalent to normal draw mode.
	case RSE::VIEWPORT_DEBUG_DRAW_NORMAL_BUFFER:
	case RSE::VIEWPORT_DEBUG_DRAW_SSAO:
	case RSE::VIEWPORT_DEBUG_DRAW_SSIL:
	case RSE::VIEWPORT_DEBUG_DRAW_SDFGI:
	case RSE::VIEWPORT_DEBUG_DRAW_GI_BUFFER:
	case RSE::VIEWPORT_DEBUG_DRAW_OCCLUDERS:
		can_use_effects = true;
		break;
	// Other debug draw modes keep camera effects.
	case RSE::VIEWPORT_DEBUG_DRAW_LIGHTING:
	case RSE::VIEWPORT_DEBUG_DRAW_VOXEL_GI_LIGHTING:
	case RSE::VIEWPORT_DEBUG_DRAW_VOXEL_GI_EMISSION:
	case RSE::VIEWPORT_DEBUG_DRAW_SCENE_LUMINANCE:
	case RSE::VIEWPORT_DEBUG_DRAW_PSSM_SPLITS:
	case RSE::VIEWPORT_DEBUG_DRAW_SDFGI_PROBES:
	case RSE::VIEWPORT_DEBUG_DRAW_DISABLE_LOD:
		can_use_effects = true;
		break;
	default:
		break;
	}

	return can_use_effects;
}

void RendererSceneRenderRD::_render_buffers_debug_draw(const RenderDataRD* p_render_data)
{
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	RID render_target = rb->get_render_target();

	if (data->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_SHADOW_ATLAS) {
		if (p_render_data->shadow_atlas.is_valid()) {
			RID shadow_atlas_texture =
				RendererRD::LightStorage::shadow_atlas_get_texture(
					p_render_data->shadow_atlas);

			if (shadow_atlas_texture.is_null()) {
				shadow_atlas_texture = RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
			}

			Size2 rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);
			RendererRD::CopyEffects::copy_to_fb_rect(shadow_atlas_texture,
				RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target),
				Rect2i(Vector2(), rtsize / 2), false, true);
		}
	}

	if (data->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_DIRECTIONAL_SHADOW_ATLAS) {
		if (RendererRD::LightStorage::directional_shadow_get_texture()
				.is_valid()) {
			RID shadow_atlas_texture =
				RendererRD::LightStorage::directional_shadow_get_texture();
			Size2i rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);
			RID dest_fb = RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target);

			// Determine our display size, try and keep square by using the smallest edge.
			Size2i size = 2 * rtsize / 3;
			if (size.x < size.y) {
				size.y = size.x;
			}
			else if (size.y < size.x) {
				size.x = size.y;
			}

			RendererRD::CopyEffects::copy_to_fb_rect(
				shadow_atlas_texture, dest_fb, Rect2i(Vector2(), size), false, true);

			// Visualize our view frustum to show coverage.
			for (int i = 0; i < p_render_data->render_shadow_count; i++) {
				RID light = p_render_data->render_shadows[i].first.first;
				RID base = RendererRD::LightStorage::light_instance_get_base_light(light);

				if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_DIRECTIONAL) {
					data->debug_effects->draw_shadow_frustum(light,
						p_render_data->scene_data->cam_projection,
						p_render_data->scene_data->cam_transform, dest_fb, Rect2(Size2(), size));
				}
			}
		}
	}

	if (data->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_DECAL_ATLAS) {
		RID decal_atlas = RendererRD::TextureStorage::decal_atlas_get_texture();

		if (decal_atlas.is_valid()) {
			Size2i rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);

			RendererRD::CopyEffects::copy_to_fb_rect(decal_atlas,
				RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target),
				Rect2i(Vector2(), rtsize / 2), false, false, true);
		}
	}

	if (data->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_AREA_LIGHT_ATLAS) {
		RID area_light_atlas =
			RendererRD::TextureStorage::area_light_atlas_get_texture();

		if (area_light_atlas.is_valid()) {
			Size2i rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);

			RendererRD::CopyEffects::copy_to_fb_rect(area_light_atlas,
				RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target),
				Rect2i(Vector2(), rtsize / 2), false, false, true);
		}
	}

	if (data->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_SCENE_LUMINANCE) {
		RID luminance_texture = data->luminance->get_current_luminance_buffer(rb);
		if (luminance_texture.is_valid()) {
			Size2i rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);

			RendererRD::CopyEffects::copy_to_fb_rect(luminance_texture,
				RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target),
				Rect2(Vector2(), rtsize / 8), false, true);
		}
	}

	if (data->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_INTERNAL_BUFFER) {
		Size2 rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);
		RendererRD::CopyEffects::copy_to_fb_rect(rb->get_internal_texture(),
			RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target),
			Rect2(Vector2(), rtsize), false, false);
	}

	if (data->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_NORMAL_BUFFER &&
		_render_buffers_get_normal_texture(rb).is_valid()) {
		Size2 rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);
		RendererRD::CopyEffects::copy_to_fb_rect(_render_buffers_get_normal_texture(rb),
			RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target),
			Rect2(Vector2(), rtsize), false, false, false, false, RID(), false, false, false, true);
	}

	if (data->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_OCCLUDERS) {
		if (p_render_data->occluder_debug_tex.is_valid()) {
			Size2i rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);
			RendererRD::CopyEffects::copy_to_fb_rect(
				RendererRD::TextureStorage::texture_get_rd_texture(p_render_data->occluder_debug_tex),
				RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target),
				Rect2i(Vector2(), rtsize), true, false);
		}
	}

	if (data->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_MOTION_VECTORS &&
		_render_buffers_get_velocity_texture(rb).is_valid()) {
		RID velocity = _render_buffers_get_velocity_texture(rb);
		RID depth = rb->get_depth_texture();
		RID dest_fb = RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target);
		Size2i resolution = rb->get_internal_size();

		data->debug_effects->draw_motion_vectors(velocity, depth, dest_fb,
			p_render_data->scene_data->cam_projection, p_render_data->scene_data->cam_transform,
			p_render_data->scene_data->prev_cam_projection,
			p_render_data->scene_data->prev_cam_transform, resolution);
	}
}

RID RendererSceneRenderRD::render_buffers_get_default_voxel_gi_buffer()
{
	return RendererRD::GI::default_voxel_gi_buffer;
}

RDC::DataFormat RendererSceneRenderRD::_render_buffers_get_preferred_color_format()
{
	return RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
}

bool RendererSceneRenderRD::_render_buffers_can_be_storage() { return true; }

void RendererSceneRenderRD::gi_set_use_half_resolution(bool p_enable)
{
	RendererRD::GI::half_resolution = p_enable;
}

void RendererSceneRenderRD::positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality)
{
	ERR_FAIL_INDEX_MSG(p_quality, RSE::SHADOW_QUALITY_MAX,
		"Shadow quality too high, please see Renderer's ShadowQuality enum");

	if (data->shadows_quality != p_quality) {
		data->shadows_quality = p_quality;

		switch (data->shadows_quality) {
		case RSE::SHADOW_QUALITY_HARD: {
			data->penumbra_shadow_samples = 4;
			data->soft_shadow_samples = 0;
			data->shadows_quality_radius = 1.0;
		} break;
		case RSE::SHADOW_QUALITY_SOFT_VERY_LOW: {
			data->penumbra_shadow_samples = 4;
			data->soft_shadow_samples = 1;
			data->shadows_quality_radius = 1.5;
		} break;
		case RSE::SHADOW_QUALITY_SOFT_LOW: {
			data->penumbra_shadow_samples = 8;
			data->soft_shadow_samples = 4;
			data->shadows_quality_radius = 2.0;
		} break;
		case RSE::SHADOW_QUALITY_SOFT_MEDIUM: {
			data->penumbra_shadow_samples = 12;
			data->soft_shadow_samples = 8;
			data->shadows_quality_radius = 2.0;
		} break;
		case RSE::SHADOW_QUALITY_SOFT_HIGH: {
			data->penumbra_shadow_samples = 24;
			data->soft_shadow_samples = 16;
			data->shadows_quality_radius = 3.0;
		} break;
		case RSE::SHADOW_QUALITY_SOFT_ULTRA: {
			data->penumbra_shadow_samples = 32;
			data->soft_shadow_samples = 32;
			data->shadows_quality_radius = 4.0;
		} break;
		case RSE::SHADOW_QUALITY_MAX:
			break;
		}
		get_vogel_disk(data->penumbra_shadow_kernel, data->penumbra_shadow_samples);
		get_vogel_disk(data->soft_shadow_kernel, data->soft_shadow_samples);
	}

	_update_shader_quality_settings();
}

void RendererSceneRenderRD::directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality)
{
	ERR_FAIL_INDEX_MSG(p_quality, RSE::SHADOW_QUALITY_MAX,
		"Shadow quality too high, please see Renderer's ShadowQuality enum");

	if (data->directional_shadow_quality != p_quality) {
		data->directional_shadow_quality = p_quality;

		switch (data->directional_shadow_quality) {
		case RSE::SHADOW_QUALITY_HARD: {
			data->directional_penumbra_shadow_samples = 4;
			data->directional_soft_shadow_samples = 0;
			data->directional_shadow_quality_radius = 1.0;
		} break;
		case RSE::SHADOW_QUALITY_SOFT_VERY_LOW: {
			data->directional_penumbra_shadow_samples = 4;
			data->directional_soft_shadow_samples = 1;
			data->directional_shadow_quality_radius = 1.5;
		} break;
		case RSE::SHADOW_QUALITY_SOFT_LOW: {
			data->directional_penumbra_shadow_samples = 8;
			data->directional_soft_shadow_samples = 4;
			data->directional_shadow_quality_radius = 2.0;
		} break;
		case RSE::SHADOW_QUALITY_SOFT_MEDIUM: {
			data->directional_penumbra_shadow_samples = 12;
			data->directional_soft_shadow_samples = 8;
			data->directional_shadow_quality_radius = 2.0;
		} break;
		case RSE::SHADOW_QUALITY_SOFT_HIGH: {
			data->directional_penumbra_shadow_samples = 24;
			data->directional_soft_shadow_samples = 16;
			data->directional_shadow_quality_radius = 3.0;
		} break;
		case RSE::SHADOW_QUALITY_SOFT_ULTRA: {
			data->directional_penumbra_shadow_samples = 32;
			data->directional_soft_shadow_samples = 32;
			data->directional_shadow_quality_radius = 4.0;
		} break;
		case RSE::SHADOW_QUALITY_MAX:
			break;
		}
		get_vogel_disk(data->directional_penumbra_shadow_kernel, data->directional_penumbra_shadow_samples);
		get_vogel_disk(data->directional_soft_shadow_kernel, data->directional_soft_shadow_samples);
	}

	_update_shader_quality_settings();
}

void RendererSceneRenderRD::decals_set_filter(RSE::DecalFilter p_filter)
{
	if (data->decals_filter == p_filter) {
		return;
	}
	data->decals_filter = p_filter;
	_update_shader_quality_settings();
}

void RendererSceneRenderRD::light_projectors_set_filter(RSE::LightProjectorFilter p_filter)
{
	if (data->light_projectors_filter == p_filter) {
		return;
	}
	data->light_projectors_filter = p_filter;
	_update_shader_quality_settings();
}

void RendererSceneRenderRD::lightmaps_set_bicubic_filter(bool p_enable)
{
	if (data->lightmap_filter_bicubic == p_enable) {
		return;
	}
	data->lightmap_filter_bicubic = p_enable;
	_update_shader_quality_settings();
}

void RendererSceneRenderRD::material_set_use_debanding(bool p_enable)
{
	data->material_use_debanding = p_enable;
	_update_shader_quality_settings();
}

int RendererSceneRenderRD::get_roughness_layers() { return data->sky.roughness_layers; }

bool RendererSceneRenderRD::is_using_radiance_octmap_array()
{
	return data->sky.sky_use_octmap_array;
}

void RendererSceneRenderRD::_update_vrs(Ref<RenderSceneBuffersRD> p_render_buffers)
{
	if (p_render_buffers.is_null()) {
		return;
	}

	RID render_target = p_render_buffers->get_render_target();
	if (render_target.is_null()) {
		// must be rendering reflection probes
		return;
	}

	if (data->vrs) {
		RSE::ViewportVRSMode vrs_mode = RendererRD::TextureStorage::render_target_get_vrs_mode(render_target);
		if (vrs_mode != RSE::VIEWPORT_VRS_DISABLED) {
			RID vrs_texture = p_render_buffers->get_texture(RB_SCOPE_VRS, RB_TEXTURE);

			// We use get_cache_multipass instead of get_cache_multiview because the default
			// behavior is for our vrs_texture to be used as the data->VRS attachment. In this particular
			// case we're writing to it so it needs to be set as our color attachment

			Vector<RID> textures;
			textures.push_back(vrs_texture);

			Vector<RD::FramebufferPass> passes;
			RD::FramebufferPass pass;
			pass.color_attachments.push_back(0);
			passes.push_back(pass);

			RID vrs_fb = FramebufferCacheRD::get_cache_multipass(
				textures, passes, p_render_buffers->get_view_count());

			data->vrs->update_vrs_texture(vrs_fb, p_render_buffers->get_render_target());
		}
	}
}

bool RendererSceneRenderRD::_needs_post_prepass_render(RenderDataRD* p_render_data, bool p_use_gi)
{
	if (p_render_data->render_buffers.is_valid()) {
		if (p_render_data->render_buffers->has_custom_data(RB_SCOPE_SDFGI)) {
			return true;
		}
	}
	return false;
}

void RendererSceneRenderRD::_post_prepass_render(RenderDataRD* p_render_data, bool p_use_gi)
{
	if (p_render_data->render_buffers.is_valid() && p_use_gi) {
		if (!p_render_data->render_buffers->has_custom_data(RB_SCOPE_SDFGI)) {
			return;
		}

		Ref<RendererRD::GI::SDFGI> sdfgi =
			p_render_data->render_buffers->get_custom_data(RB_SCOPE_SDFGI);
		sdfgi->update_probes(p_render_data->environment,
			data->sky.sky_owner.get_or_null(RendererSceneRender::environment_get_sky(p_render_data->environment)));
	}
}

void RendererSceneRenderRD::render_scene(const Ref<RenderSceneBuffers>& p_render_buffers,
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
	// getting this here now so we can direct call a bunch of things more easily
	ERR_FAIL_COND(p_render_buffers.is_null());
	Ref<RenderSceneBuffersRD> rb = p_render_buffers;
	ERR_FAIL_COND(rb.is_null());

	// setup scene data
	RenderSceneDataRD scene_data;
	{
		// Our first camera is used by default
		scene_data.cam_transform = p_camera_data->main_transform;
		scene_data.cam_projection = p_camera_data->main_projection;
		scene_data.cam_orthogonal = p_camera_data->is_orthogonal;
		scene_data.camera_visible_layers = p_camera_data->visible_layers;
		scene_data.taa_jitter = p_camera_data->taa_jitter;

		scene_data.taa_frame_count = p_camera_data->taa_frame_count;
		scene_data.main_cam_transform = p_camera_data->main_transform;
		scene_data.flip_y = !p_reflection_probe.is_valid();

		scene_data.view_count = p_camera_data->view_count;
		for (uint32_t v = 0; v < p_camera_data->view_count; v++) {
			scene_data.view_eye_offset[v] = p_camera_data->view_offset[v].origin;
			scene_data.view_projection[v] = p_camera_data->view_projection[v];
		}

		scene_data.prev_cam_transform = p_prev_camera_data->main_transform;
		scene_data.prev_cam_projection = p_prev_camera_data->main_projection;
		scene_data.prev_taa_jitter = p_prev_camera_data->taa_jitter;

		for (uint32_t v = 0; v < p_camera_data->view_count; v++) {
			scene_data.prev_view_projection[v] = p_prev_camera_data->view_projection[v];
		}

		scene_data.z_near = p_camera_data->main_projection.get_z_near();
		scene_data.z_far = p_camera_data->main_projection.get_z_far();

		// this should be the same for all cameras..
		const float lod_distance_multiplier = p_camera_data->main_projection.get_lod_multiplier();

		// Also, take into account resolution scaling for the multiplier, since we have more leeway
		// with quality degradation visibility. Conversely, allow upwards scaling, too, for
		// increased mesh detail at high res.
		const float scaling_3d_scale = GLOBAL_GET_CACHED(float, "rendering/scaling_3d/scale");
		scene_data.lod_distance_multiplier = lod_distance_multiplier * (1.0 / scaling_3d_scale);

		if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_DISABLE_LOD) {
			scene_data.screen_mesh_lod_threshold = 0.0;
		}
		else {
			scene_data.screen_mesh_lod_threshold = p_screen_mesh_lod_threshold;
		}

		if (p_shadow_atlas.is_valid()) {
			int shadow_atlas_size = RendererRD::LightStorage::shadow_atlas_get_size(p_shadow_atlas);
			scene_data.shadow_atlas_pixel_size.x = 1.0 / shadow_atlas_size;
			scene_data.shadow_atlas_pixel_size.y = 1.0 / shadow_atlas_size;
		}
		{
			int directional_shadow_size = RendererRD::LightStorage::directional_shadow_get_size();
			scene_data.directional_shadow_pixel_size.x = 1.0 / directional_shadow_size;
			scene_data.directional_shadow_pixel_size.y = 1.0 / directional_shadow_size;
		}

		if (p_environment.is_valid()) {
			RID sky_rid = RendererSceneRender::environment_get_sky(p_environment);
			if (sky_rid.is_valid()) {
				int radiance_size = data->sky.sky_get_radiance_size(sky_rid);
				scene_data.radiance_pixel_size = 1.0f / radiance_size;
				float uv_border_size = data->sky.sky_get_uv_border_size(sky_rid);
				scene_data.radiance_border_size = uv_border_size;
			}
		}

		if (p_reflection_atlas.is_valid()) {
			float border_size = RendererRD::LightStorage::reflection_atlas_get_border_size(p_reflection_atlas);
			scene_data.reflection_atlas_border_size.x = border_size;
			scene_data.reflection_atlas_border_size.y = 1.0f - border_size * 2.0;
		}

		scene_data.time = data->time;
		scene_data.time_step = data->time_step;
	}

	// assign render data
	RenderDataRD render_data;
	{
		render_data.render_buffers = rb;
		render_data.scene_data = &scene_data;

		render_data.instances = &p_instances;
		render_data.lights = &p_lights;
		render_data.reflection_probes = &p_reflection_probes;
		render_data.voxel_gi_instances = &p_voxel_gi_instances;
		render_data.decals = &p_decals;
		render_data.lightmaps = &p_lightmaps;
		render_data.fog_volumes = &p_fog_volumes;
		render_data.environment = p_environment;
		render_data.compositor = p_compositor;
		render_data.camera_attributes = p_camera_attributes;
		render_data.shadow_atlas = p_shadow_atlas;
		render_data.occluder_debug_tex = p_occluder_debug_tex;
		render_data.reflection_atlas = p_reflection_atlas;
		render_data.reflection_probe = p_reflection_probe;
		render_data.reflection_probe_pass = p_reflection_probe_pass;

		render_data.render_shadows = p_render_shadows;
		render_data.render_shadow_count = p_render_shadow_count;
		render_data.render_sdfgi_regions = p_render_sdfgi_regions;
		render_data.render_sdfgi_region_count = p_render_sdfgi_region_count;
		render_data.sdfgi_update_data = p_sdfgi_update_data;
		render_data.window_output_max_value = p_window_output_max_value;

		render_data.render_info = r_render_info;

		if (p_render_buffers.is_valid() && p_reflection_probe.is_null()) {
			render_data.transparent_bg =
				RendererRD::TextureStorage::render_target_get_transparent(rb->get_render_target());
			render_data.render_region =
				RendererRD::TextureStorage::render_target_get_render_region(rb->get_render_target());
		}
	}

	PagedArray<RID> empty;

	if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_UNSHADED ||
		get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW) {
		render_data.lights = &empty;
		render_data.reflection_probes = &empty;
		render_data.voxel_gi_instances = &empty;
		render_data.lightmaps = &empty;
	}

	if (get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_UNSHADED ||
		get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW ||
		get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_LIGHTING ||
		get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_PSSM_SPLITS) {
		render_data.decals = &empty;
	}

	Color clear_color;
	if (p_render_buffers.is_valid() && p_reflection_probe.is_null()) {
		clear_color =
			RendererRD::TextureStorage::render_target_get_clear_request_color(rb->get_render_target());
	}
	else {
		clear_color = RendererTextureStorage::get_default_clear_color();
	}

	// calls _pre_opaque_render between depth pre-pass and opaque pass
	_render_scene(&render_data, clear_color);
}

void RendererSceneRenderRD::render_material(const Transform3D& p_cam_transform,
	const Projection& p_cam_projection, bool p_cam_orthogonal,
	const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
	const Rect2i& p_region)
{
	_render_material(p_cam_transform, p_cam_projection, p_cam_orthogonal, p_instances,
		p_framebuffer, p_region, 1.0);
}

void RendererSceneRenderRD::render_particle_collider_heightfield(RID p_collider,
	const Transform3D& p_transform, const PagedArray<RenderGeometryInstance*>& p_instances)
{
	ERR_FAIL_COND(!RendererRD::ParticlesStorage::particles_collision_is_heightfield(p_collider));
	Vector3 extents = RendererRD::ParticlesStorage::particles_collision_get_extents(p_collider) *
					  p_transform.basis.get_scale();
	Projection cm;
	cm.set_orthogonal(-extents.x, extents.x, -extents.z, extents.z, 0, extents.y * 2.0);

	Vector3 cam_pos = p_transform.origin;
	cam_pos.y += extents.y;

	Transform3D cam_xform;
	cam_xform.set_look_at(cam_pos, cam_pos - p_transform.basis.get_column(Vector3::AXIS_Y),
		-p_transform.basis.get_column(Vector3::AXIS_Z).normalized());

	RID fb = RendererRD::ParticlesStorage::particles_collision_get_heightfield_framebuffer(p_collider);

	_render_particle_collider_heightfield(fb, cam_xform, cm, p_instances);
}

bool RendererSceneRenderRD::free(RID p_rid)
{
	if (RendererSceneRender::is_environment(p_rid)) {
		RendererSceneRender::environment_free(p_rid);
	}
	else if (RendererSceneRender::is_compositor(p_rid)) {
		RendererSceneRender::compositor_free(p_rid);
	}
	else if (RendererSceneRender::is_compositor_effect(p_rid)) {
		RendererSceneRender::compositor_effect_free(p_rid);
	}
	else if (RendererCameraAttributes::owns_camera_attributes(p_rid)) {
		RendererCameraAttributes::camera_attributes_free(p_rid);
	}
	else if (RendererRD::GI::voxel_gi_instance_owns(p_rid)) {
		RendererRD::GI::voxel_gi_instance_free(p_rid);
	}
	else if (data->sky.sky_owner.owns(p_rid)) {
		data->sky.update_dirty_skys();
		data->sky.free_sky(p_rid);
	}
	else if (RendererRD::Fog::owns_fog_volume_instance(p_rid)) {
		RendererRD::Fog::fog_instance_free(p_rid);
	}
	else {
		return false;
	}

	return true;
}

void RendererSceneRenderRD::set_debug_draw_mode(RSE::ViewportDebugDraw p_debug_draw)
{
	data->debug_draw = p_debug_draw;
}

void RendererSceneRenderRD::update() { data->sky.update_dirty_skys(); }

void RendererSceneRenderRD::set_time(double p_time, double p_step)
{
	data->time = p_time;
	data->time_step = p_step;
}

void RendererSceneRenderRD::screen_space_roughness_limiter_set_active(
	bool p_enable, float p_amount, float p_limit)
{
	data->screen_space_roughness_limiter = p_enable;
	data->screen_space_roughness_limiter_amount = p_amount;
	data->screen_space_roughness_limiter_limit = p_limit;
}

bool RendererSceneRenderRD::screen_space_roughness_limiter_is_active()
{
	return data->screen_space_roughness_limiter;
}

float RendererSceneRenderRD::screen_space_roughness_limiter_get_amount()
{
	return data->screen_space_roughness_limiter_amount;
}

float RendererSceneRenderRD::screen_space_roughness_limiter_get_limit()
{
	return data->screen_space_roughness_limiter_limit;
}

void RendererSceneRenderRD::sdfgi_set_debug_probe_select(
	const Vector3& p_position, const Vector3& p_dir)
{
	RendererRD::GI::sdfgi_debug_probe_pos = p_position;
	RendererRD::GI::sdfgi_debug_probe_dir = p_dir;
}

bool RendererSceneRenderRD::is_vrs_supported()
{
	return RD::has_feature(RDC::SUPPORTS_ATTACHMENT_VRS);
}

bool RendererSceneRenderRD::is_dynamic_gi_supported()
{
	// usable by default (unless low end = true)
	return true;
}

bool RendererSceneRenderRD::is_volumetric_supported()
{
	// usable by default (unless low end = true)
	return true;
}

void RendererSceneRenderRD::initialize()
{
	data = memnew(RendererSceneRenderRD::Data);
	data->cull_argument.set_page_pool(&data->cull_argument_pool);
	uint32_t max_elem = get_max_elements();
	if (max_elem >= 32) {
		data->max_cluster_elements = max_elem;
	}

	RendererRD::ForwardIDStorage::initialize();
	RendererRD::LightStorage::set_max_cluster_elements(data->max_cluster_elements);
	RendererRD::TextureStorage::set_max_decals(data->max_cluster_elements);

	data->directional_penumbra_shadow_kernel = memnew_arr(float, 128);
	data->directional_soft_shadow_kernel = memnew_arr(float, 128);
	data->penumbra_shadow_kernel = memnew_arr(float, 128);
	data->soft_shadow_kernel = memnew_arr(float, 128);
	positional_soft_shadow_filter_set_quality(RSE::SHADOW_QUALITY_SOFT_LOW);
	directional_soft_shadow_filter_set_quality(RSE::SHADOW_QUALITY_SOFT_LOW);

	RendererRD::CopyEffects::initialize(0);
	RendererRD::SSEffects::initialize();

	data->bokeh_dof = memnew(RendererRD::BokehDOF(false));
	data->debug_effects = memnew(RendererRD::DebugEffects);
	data->luminance = memnew(RendererRD::Luminance(false));
	data->smaa = memnew(RendererRD::SMAA);
	data->tone_mapper = memnew(RendererRD::ToneMapper(false));
	data->fsr = memnew(RendererRD::SpatialUpscaler(RendererRD::SpatialUpscaler::KIND_FSR));
	if (is_vrs_supported()) {
		data->vrs = memnew(RendererRD::VRS);
	}
	data->resolve_effects = memnew(RendererRD::Resolve(false));
#ifdef METAL_ENABLED
	data->mfx_spatial =
		memnew(RendererRD::SpatialUpscaler(RendererRD::SpatialUpscaler::KIND_METALFX));
#endif
	data->sky.init();
	RendererRD::GI::initialize(&data->sky);

	_update_shader_quality_settings();
}

void RendererSceneRenderRD::finalize()
{
	if (!data) {
		return;
	}
	RendererRD::GI::free();
	if (data->directional_penumbra_shadow_kernel) {
		memdelete_arr(data->directional_penumbra_shadow_kernel);
	}
	if (data->directional_soft_shadow_kernel) {
		memdelete_arr(data->directional_soft_shadow_kernel);
	}
	if (data->penumbra_shadow_kernel) {
		memdelete_arr(data->penumbra_shadow_kernel);
	}
	if (data->soft_shadow_kernel) {
		memdelete_arr(data->soft_shadow_kernel);
	}
#ifdef METAL_ENABLED
	if (data->mfx_spatial) {
		memdelete(data->mfx_spatial);
	}
#endif
	if (data->resolve_effects) {
		memdelete(data->resolve_effects);
	}
	if (data->vrs) {
		memdelete(data->vrs);
	}
	if (data->fsr) {
		memdelete(data->fsr);
	}
	if (data->tone_mapper) {
		memdelete(data->tone_mapper);
	}
	if (data->smaa) {
		memdelete(data->smaa);
	}
	if (data->luminance) {
		memdelete(data->luminance);
	}
	if (data->debug_effects) {
		memdelete(data->debug_effects);
	}
	if (data->bokeh_dof) {
		memdelete(data->bokeh_dof);
	}
	RendererRD::ForwardIDStorage::reset();
	RendererRD::SSEffects::finalize();
	RendererRD::CopyEffects::finalize();
	memdelete(data);
	data = nullptr;
}

uint32_t RendererSceneRenderRD::get_max_elements()
{
	return GLOBAL_GET_CACHED(uint32_t, "rendering/limits/cluster_builder/max_clustered_elements");
}

void RendererSceneRenderRD::setup_render_buffer_data(Ref<RenderSceneBuffersRD> p_render_buffers)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		RendererSceneRenderImplementation::RenderForwardClustered::setup_render_buffer_data(p_render_buffers);
	}
}

void RendererSceneRenderRD::_render_scene(RenderDataRD* p_render_data, const Color& p_default_color)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		RendererSceneRenderImplementation::RenderForwardClustered::_render_scene(p_render_data, p_default_color);
	}
}

void RendererSceneRenderRD::_render_uv2(const PagedArray<RenderGeometryInstance*>& p_instances,
	RID p_framebuffer, const Rect2i& p_region)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		RendererSceneRenderImplementation::RenderForwardClustered::_render_uv2(p_instances, p_framebuffer, p_region);
	}
}

void RendererSceneRenderRD::_render_material(const Transform3D& p_cam_transform,
	const Projection& p_cam_projection, bool p_cam_orthogonal,
	const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
	const Rect2i& p_region, float p_exposure_normalization)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		RendererSceneRenderImplementation::RenderForwardClustered::_render_material(p_cam_transform, p_cam_projection, p_cam_orthogonal, p_instances, p_framebuffer, p_region, p_exposure_normalization);
	}
}

void RendererSceneRenderRD::_render_sdfgi(Ref<RenderSceneBuffersRD> p_render_buffers,
	const Vector3i& p_from, const Vector3i& p_size, const AABB& p_bounds,
	const PagedArray<RenderGeometryInstance*>& p_instances, const RID& p_albedo_texture,
	const RID& p_emission_texture, const RID& p_emission_aniso_texture,
	const RID& p_geom_facing_texture, float p_exposure_normalization)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		RendererSceneRenderImplementation::RenderForwardClustered::_render_sdfgi(p_render_buffers, p_from, p_size, p_bounds, p_instances, p_albedo_texture, p_emission_texture, p_emission_aniso_texture, p_geom_facing_texture, p_exposure_normalization);
	}
}

void RendererSceneRenderRD::_render_particle_collider_heightfield(RID p_fb,
	const Transform3D& p_cam_transform, const Projection& p_cam_projection,
	const PagedArray<RenderGeometryInstance*>& p_instances)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		RendererSceneRenderImplementation::RenderForwardClustered::_render_particle_collider_heightfield(p_fb, p_cam_transform, p_cam_projection, p_instances);
	}
}

RID RendererSceneRenderRD::_render_buffers_get_normal_texture(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		return RendererSceneRenderImplementation::RenderForwardClustered::_render_buffers_get_normal_texture(p_render_buffers);
	}
	return RID();
}

RID RendererSceneRenderRD::_render_buffers_get_velocity_texture(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		return RendererSceneRenderImplementation::RenderForwardClustered::_render_buffers_get_velocity_texture(p_render_buffers);
	}
	return RID();
}

void RendererSceneRenderRD::base_uniforms_changed()
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		RendererSceneRenderImplementation::RenderForwardClustered::base_uniforms_changed();
	}
}

void RendererSceneRenderRD::_process_compositor_effects(
	RSE::CompositorEffectCallbackType p_callback_type, const RenderDataRD* p_render_data)
{
}

void RendererRD::Fog::volumetric_fog_update(
	const RendererRD::Fog::VolumetricFogSettings& p_settings, const Projection& p_cam_projection,
	const Transform3D& p_cam_transform, const Transform3D& p_view_transform, RID p_environment,
	int p_directional_light_count, bool p_use_temporal_reprojection, int p_frame_index, int p_step,
	const PagedArray<RID>& p_lights)
{
}

ClusterBuilderSharedDataRD::ClusterBuilderSharedDataRD()
{
	RD::VertexFormatID vertex_format;
	{
		Vector<RDC::VertexAttribute> attributes;
		RDC::VertexAttribute va;
		va.format = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
		va.stride = sizeof(float) * 3;
		attributes.push_back(va);
		vertex_format = RD::vertex_format_create(attributes);
	}

	{
		RD::FramebufferFormatID fb_format;
		RDC::PipelineColorBlendState blend_state;
		RDC::PipelineRasterizationState rasterization_state;
		RDC::PipelineMultisampleState ms;
		rasterization_state.enable_depth_clamp = true;
		std::get<0>(ms) = RDC::TEXTURE_SAMPLES_4;

		Vector<String> variants;
		variants.push_back("");
		variants.push_back("\n#define USE_ATTACHMENT\n");

		int shader_variant = 0;
		if (RD::has_feature(RDC::SUPPORTS_FRAGMENT_SHADER_WITH_ONLY_SIDE_EFFECTS)) {
			fb_format = RD::framebuffer_format_create_empty();
			blend_state = RDC::PipelineColorBlendState::create_disabled();
			shader_variant = 0;
		}
		else {
			Vector<RD::AttachmentFormat> afs;
			afs.push_back(RD::AttachmentFormat());
			afs.write[0].usage_flags = RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
			fb_format = RD::framebuffer_format_create(afs);
			blend_state = RDC::PipelineColorBlendState::create_blend();
			shader_variant = 1;
		}

		cluster_render_shader.initialize(variants);
		cluster_render_shader_version = cluster_render_shader.version_create();
		cluster_render_shader_rid = cluster_render_shader.version_get_shader(cluster_render_shader_version, shader_variant);
		cluster_render_shader_pipelines[CLUSTER_PIPELINE_NORMAL] = RD::render_pipeline_create(
			cluster_render_shader_rid, fb_format, vertex_format, RDC::RENDER_PRIMITIVE_TRIANGLES,
			rasterization_state, RDC::PipelineMultisampleState(), RDC::PipelineDepthStencilState(),
			blend_state, 0);
		cluster_render_shader_pipelines[CLUSTER_PIPELINE_MSAA] = RD::render_pipeline_create(
			cluster_render_shader_rid, fb_format, vertex_format, RDC::RENDER_PRIMITIVE_TRIANGLES,
			rasterization_state, ms, RDC::PipelineDepthStencilState(), blend_state, 0);
	}
	{
		Vector<String> versions;
		versions.push_back("");
		cluster_store_shader.initialize(versions);
		cluster_store_shader_version = cluster_store_shader.version_create();
		cluster_store_shader_rid = cluster_store_shader.version_get_shader(cluster_store_shader_version, 0);
		cluster_store_shader_pipeline = RD::compute_pipeline_create(cluster_store_shader_rid);
	}
	{
		Vector<String> versions;
		versions.push_back("");
		cluster_debug_shader.initialize(versions);
		cluster_debug_shader_version = cluster_debug_shader.version_create();
		cluster_debug_shader_rid = cluster_debug_shader.version_get_shader(cluster_debug_shader_version, 0);
		cluster_debug_shader_pipeline = RD::compute_pipeline_create(cluster_debug_shader_rid);
	}

	{ // Sphere mesh data.
		static const uint32_t icosphere_vertex_count = 42;
		static const float icosphere_vertices[icosphere_vertex_count * 3] = {
			0, 0, -1, 0.7236073f, -0.5257253f, -0.4472195f, -0.276388f, -0.8506492f, -0.4472199f, -0.8944262f, 0, -0.4472156f, -0.276388f, 0.8506492f, -0.4472199f, 0.7236073f, 0.5257253f, -0.4472195f, 0.276388f, -0.8506492f, 0.4472199f, -0.7236073f, -0.5257253f, 0.4472195f, -0.7236073f, 0.5257253f, 0.4472195f, 0.276388f, 0.8506492f, 0.4472199f, 0.8944262f, 0, 0.4472156f, 0, 0, 1, -0.1624555f, -0.4999952f, -0.8506544f, 0.4253227f, -0.3090114f, -0.8506542f, 0.2628688f, -0.8090116f, -0.5257377f, 0.8506479f, 0, -0.5257359f, 0.4253227f, 0.3090114f, -0.8506542f, -0.5257298f, 0, -0.8506517f, -0.6881894f, -0.4999969f, -0.5257362f, -0.1624555f, 0.4999952f, -0.8506544f, -0.6881894f, 0.4999969f, -0.5257362f, 0.2628688f, 0.8090116f, -0.5257377f, 0.9510579f, -0.3090126f, 0, 0.9510579f, 0.3090126f, 0, 0, -1, 0, 0.5877856f, -0.8090167f, 0, -0.9510579f, -0.3090126f, 0, -0.5877856f, -0.8090167f, 0, -0.5877856f, 0.8090167f, 0, -0.9510579f, 0.3090126f, 0, 0.5877856f, 0.8090167f, 0, 0, 1, 0, 0.6881894f, -0.4999969f, 0.5257362f, -0.2628688f, -0.8090116f, 0.5257377f, -0.8506479f, 0, 0.5257359f, -0.2628688f, 0.8090116f, 0.5257377f, 0.6881894f, 0.4999969f, 0.5257362f, 0.1624555f, -0.4999952f, 0.8506544f, 0.5257298f, 0, 0.8506517f, -0.4253227f, -0.3090114f, 0.8506542f, -0.4253227f, 0.3090114f, 0.8506542f, 0.1624555f, 0.4999952f, 0.8506544f
		};
		static const uint32_t icosphere_triangle_count = 80;
		static const uint16_t icosphere_triangle_indices[icosphere_triangle_count * 3] = {
			0, 13, 12, 1, 13, 15, 0, 12, 17, 0, 17, 19, 0, 19, 16, 1, 15, 22, 2, 14, 24, 3, 18, 26, 4, 20, 28, 5, 21, 30, 1, 22, 25, 2, 24, 27, 3, 26, 29, 4, 28, 31, 5, 30, 23, 6, 32, 37, 7, 33, 39, 8, 34, 40, 9, 35, 41, 10, 36, 38, 38, 41, 11, 38, 36, 41, 36, 9, 41, 41, 40, 11, 41, 35, 40, 35, 8, 40, 40, 39, 11, 40, 34, 39, 34, 7, 39, 39, 37, 11, 39, 33, 37, 33, 6, 37, 37, 38, 11, 37, 32, 38, 32, 10, 38, 23, 36, 10, 23, 30, 36, 30, 9, 36, 31, 35, 9, 31, 28, 35, 28, 8, 35, 29, 34, 8, 29, 26, 34, 26, 7, 34, 27, 33, 7, 27, 24, 33, 24, 6, 33, 25, 32, 6, 25, 22, 32, 22, 10, 32, 30, 31, 9, 30, 21, 31, 21, 4, 31, 28, 29, 8, 28, 20, 29, 20, 3, 29, 26, 27, 7, 26, 18, 27, 18, 2, 27, 24, 25, 6, 24, 14, 25, 14, 1, 25, 22, 23, 10, 22, 15, 23, 15, 5, 23, 16, 21, 5, 16, 19, 21, 19, 4, 21, 19, 20, 4, 19, 17, 20, 17, 3, 20, 17, 18, 3, 17, 12, 18, 12, 2, 18, 15, 16, 5, 15, 13, 16, 13, 0, 16, 12, 14, 2, 12, 13, 14, 13, 1, 14
		};

		Vector<uint8_t> vertex_data;
		vertex_data.resize(sizeof(float) * icosphere_vertex_count * 3);
		memcpy(vertex_data.ptrw(), icosphere_vertices, vertex_data.size());
		sphere_vertex_buffer = RD::vertex_buffer_create(vertex_data.size(), vertex_data);

		Vector<uint8_t> index_data;
		index_data.resize(sizeof(uint16_t) * icosphere_triangle_count * 3);
		memcpy(index_data.ptrw(), icosphere_triangle_indices, index_data.size());
		sphere_index_buffer = RD::index_buffer_create(icosphere_triangle_count * 3, RDC::INDEX_BUFFER_FORMAT_UINT16, index_data);

		Vector<RID> buffers;
		buffers.push_back(sphere_vertex_buffer);
		sphere_vertex_array = RD::vertex_array_create(icosphere_vertex_count, vertex_format, buffers);
		sphere_index_array = RD::index_array_create(sphere_index_buffer, 0, icosphere_triangle_count * 3);

		float min_d = 1e20f;
		for (uint32_t i = 0; i < icosphere_triangle_count; i++) {
			Vector3 vertices[3];
			for (uint32_t j = 0; j < 3; j++) {
				uint32_t index = icosphere_triangle_indices[i * 3 + j];
				for (uint32_t k = 0; k < 3; k++) {
					vertices[j][k] = icosphere_vertices[index * 3 + k];
				}
			}
			Plane p(vertices[0], vertices[1], vertices[2]);
			min_d = MIN(Math::abs(p.d), min_d);
		}
		sphere_overfit = 1.0f / min_d;
	}

	{ // Cone mesh data.
		static const uint32_t cone_vertex_count = 33;
		static const float cone_vertices[cone_vertex_count * 3] = {
			0, 1, -1, 0.1950903f, 0.9807853f, -1, 0.3826835f, 0.9238795f, -1, 0.5555703f, 0.8314696f, -1, 0.7071068f, 0.7071068f, -1, 0.8314697f, 0.5555702f, -1, 0.9238795f, 0.3826834f, -1, 0.9807853f, 0.1950903f, -1, 1, 0, -1, 0.9807853f, -0.1950902f, -1, 0.9238796f, -0.3826833f, -1, 0.8314697f, -0.5555702f, -1, 0.7071068f, -0.7071068f, -1, 0.5555702f, -0.8314697f, -1, 0.3826833f, -0.9238796f, -1, 0.1950901f, -0.9807853f, -1, -3.25841e-7f, -1, -1, -0.1950907f, -0.9807852f, -1, -0.3826839f, -0.9238793f, -1, -0.5555707f, -0.8314693f, -1, -0.7071073f, -0.7071063f, -1, -0.83147f, -0.5555697f, -1, -0.9238799f, -0.3826827f, -1, 0, 0, 0, -0.9807854f, -0.1950894f, -1, -1, 9.65599e-7f, -1, -0.9807851f, 0.1950913f, -1, -0.9238791f, 0.3826845f, -1, -0.8314689f, 0.5555713f, -1, -0.7071059f, 0.7071077f, -1, -0.5555691f, 0.8314704f, -1, -0.3826821f, 0.9238801f, -1, -0.1950888f, 0.9807856f, -1
		};
		static const uint32_t cone_triangle_count = 62;
		static const uint16_t cone_triangle_indices[cone_triangle_count * 3] = {
			0, 23, 1, 1, 23, 2, 2, 23, 3, 3, 23, 4, 4, 23, 5, 5, 23, 6, 6, 23, 7, 7, 23, 8, 8, 23, 9, 9, 23, 10, 10, 23, 11, 11, 23, 12, 12, 23, 13, 13, 23, 14, 14, 23, 15, 15, 23, 16, 16, 23, 17, 17, 23, 18, 18, 23, 19, 19, 23, 20, 20, 23, 21, 21, 23, 22, 22, 23, 24, 24, 23, 25, 25, 23, 26, 26, 23, 27, 27, 23, 28, 28, 23, 29, 29, 23, 30, 30, 23, 31, 31, 23, 32, 32, 23, 0, 7, 15, 24, 32, 0, 1, 1, 2, 3, 3, 4, 5, 5, 6, 3, 6, 7, 3, 7, 8, 9, 9, 10, 7, 10, 11, 7, 11, 12, 15, 12, 13, 15, 13, 14, 15, 15, 16, 17, 17, 18, 19, 19, 20, 24, 20, 21, 24, 21, 22, 24, 24, 25, 26, 26, 27, 28, 28, 29, 30, 30, 31, 32, 32, 1, 3, 15, 17, 24, 17, 19, 24, 24, 26, 32, 26, 28, 32, 28, 30, 32, 32, 3, 7, 7, 11, 15, 32, 7, 24
		};

		Vector<uint8_t> vertex_data;
		vertex_data.resize(sizeof(float) * cone_vertex_count * 3);
		memcpy(vertex_data.ptrw(), cone_vertices, vertex_data.size());
		cone_vertex_buffer = RD::vertex_buffer_create(vertex_data.size(), vertex_data);

		Vector<uint8_t> index_data;
		index_data.resize(sizeof(uint16_t) * cone_triangle_count * 3);
		memcpy(index_data.ptrw(), cone_triangle_indices, index_data.size());
		cone_index_buffer = RD::index_buffer_create(cone_triangle_count * 3, RDC::INDEX_BUFFER_FORMAT_UINT16, index_data);

		Vector<RID> buffers;
		buffers.push_back(cone_vertex_buffer);
		cone_vertex_array = RD::vertex_array_create(cone_vertex_count, vertex_format, buffers);
		cone_index_array = RD::index_array_create(cone_index_buffer, 0, cone_triangle_count * 3);
		cone_overfit = 1.05f;
	}

	{ // Box mesh data.
		static const uint32_t box_vertex_count = 8;
		static const float box_vertices[box_vertex_count * 3] = {
			-1, -1, -1, -1, -1, 1, -1, 1, -1, -1, 1, 1, 1, -1, -1, 1, -1, 1, 1, 1, -1, 1, 1, 1
		};
		static const uint32_t box_triangle_count = 12;
		static const uint16_t box_triangle_indices[box_triangle_count * 3] = {
			1, 2, 0, 3, 6, 2, 7, 4, 6, 5, 0, 4, 6, 0, 2, 3, 5, 7, 1, 3, 2, 3, 7, 6, 7, 5, 4, 5, 1, 0, 6, 4, 0, 3, 1, 5
		};

		Vector<uint8_t> vertex_data;
		vertex_data.resize(sizeof(float) * box_vertex_count * 3);
		memcpy(vertex_data.ptrw(), box_vertices, vertex_data.size());
		box_vertex_buffer = RD::vertex_buffer_create(vertex_data.size(), vertex_data);

		Vector<uint8_t> index_data;
		index_data.resize(sizeof(uint16_t) * box_triangle_count * 3);
		memcpy(index_data.ptrw(), box_triangle_indices, index_data.size());
		box_index_buffer = RD::index_buffer_create(box_triangle_count * 3, RDC::INDEX_BUFFER_FORMAT_UINT16, index_data);

		Vector<RID> buffers;
		buffers.push_back(box_vertex_buffer);
		box_vertex_array = RD::vertex_array_create(box_vertex_count, vertex_format, buffers);
		box_index_array = RD::index_array_create(box_index_buffer, 0, box_triangle_count * 3);
	}
}

ClusterBuilderSharedDataRD::~ClusterBuilderSharedDataRD()
{
	RD::free_rid(sphere_vertex_buffer);
	RD::free_rid(sphere_index_buffer);
	RD::free_rid(cone_vertex_buffer);
	RD::free_rid(cone_index_buffer);
	RD::free_rid(box_vertex_buffer);
	RD::free_rid(box_index_buffer);

	cluster_render_shader.version_free(cluster_render_shader_version);
	cluster_store_shader.version_free(cluster_store_shader_version);
	cluster_debug_shader.version_free(cluster_debug_shader_version);
}

/////////////////////////////

void ClusterBuilderRD::_clear()
{
	if (cluster_buffer.is_null()) {
		return;
	}

	RD::free_rid(cluster_buffer);
	RD::free_rid(cluster_render_buffer);
	RD::free_rid(element_buffer);
	cluster_buffer = RID();
	cluster_render_buffer = RID();
	element_buffer = RID();

	memfree(render_elements);

	render_elements = nullptr;
	render_element_max = 0;
	render_element_count = 0;

	RD::free_rid(framebuffer);
	framebuffer = RID();

	cluster_render_uniform_set = RID();
	cluster_store_uniform_set = RID();
}

void ClusterBuilderRD::setup(Size2i p_screen_size, uint32_t p_max_elements, RID p_depth_buffer,
	RID p_depth_buffer_sampler, RID p_color_buffer)
{
	ERR_FAIL_COND(p_max_elements == 0);
	ERR_FAIL_COND(p_screen_size.x < 1);
	ERR_FAIL_COND(p_screen_size.y < 1);

	_clear();

	screen_size = p_screen_size;

	cluster_screen_size.width =
		Math::division_round_up((uint32_t)p_screen_size.width, cluster_size);
	cluster_screen_size.height =
		Math::division_round_up((uint32_t)p_screen_size.height, cluster_size);

	max_elements_by_type = p_max_elements;
	if (max_elements_by_type % 32) { // Needs to be aligned to 32.
		max_elements_by_type += 32 - (max_elements_by_type % 32);
	}

	cluster_buffer_size = cluster_screen_size.x * cluster_screen_size.y *
						  (max_elements_by_type / 32 + 32) * ELEMENT_TYPE_MAX * 4;

	render_element_max = max_elements_by_type * ELEMENT_TYPE_MAX;

	uint32_t element_tag_bits_size = render_element_max / 32;
	uint32_t element_tag_depth_bits_size = render_element_max;

	cluster_render_buffer_size =
		cluster_screen_size.x * cluster_screen_size.y *
		(element_tag_bits_size + element_tag_depth_bits_size) *
		4; // Tag bits (element was used) and tag depth (depth range in which it was used).

	cluster_render_buffer = RD::storage_buffer_create(cluster_render_buffer_size);
	cluster_buffer = RD::storage_buffer_create(cluster_buffer_size);

	render_elements =
		static_cast<RenderElementData*>(memalloc(sizeof(RenderElementData) * render_element_max));
	render_element_count = 0;

	element_buffer =
		RD::storage_buffer_create(sizeof(RenderElementData) * render_element_max);

	uint32_t div_value = 1 << divisor;
	if (use_msaa) {
		framebuffer = RD::framebuffer_create_empty(
			p_screen_size / div_value, RDC::TEXTURE_SAMPLES_4);
	}
	else {
		framebuffer = RD::framebuffer_create_empty(p_screen_size / div_value);
	}

	{
		Vector<RD::Uniform> uniforms;
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
			u.binding = 1;
			u.append_id(state_uniform);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 2;
			u.append_id(element_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 3;
			u.append_id(cluster_render_buffer);
			uniforms.push_back(u);
		}

		cluster_render_uniform_set =
			RD::uniform_set_create(uniforms, shared->cluster_render_shader_rid, 0);
	}

	{
		Vector<RD::Uniform> uniforms;
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 1;
			u.append_id(cluster_render_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 2;
			u.append_id(cluster_buffer);
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 3;
			u.append_id(element_buffer);
			uniforms.push_back(u);
		}

		cluster_store_uniform_set =
			RD::uniform_set_create(uniforms, shared->cluster_store_shader_rid, 0);
	}

	if (p_color_buffer.is_valid()) {
		Vector<RD::Uniform> uniforms;
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 1;
			u.append_id(cluster_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
			u.binding = 2;
			u.append_id(p_color_buffer);
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			u.binding = 3;
			u.append_id(p_depth_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
			u.binding = 4;
			u.append_id(p_depth_buffer_sampler);
			uniforms.push_back(u);
		}

		debug_uniform_set =
			RD::uniform_set_create(uniforms, shared->cluster_debug_shader_rid, 0);
	}
	else {
		debug_uniform_set = RID();
	}
}

void ClusterBuilderRD::begin(
	const Transform3D& p_view_transform, const Projection& p_cam_projection, bool p_flip_y)
{
	view_xform = p_view_transform.affine_inverse();
	projection = p_cam_projection;
	z_near = projection.get_z_near();
	z_far = projection.get_z_far();
	camera_orthogonal = p_cam_projection.is_orthogonal();
	adjusted_projection = projection;
	if (!camera_orthogonal) {
		adjusted_projection.adjust_perspective_znear(0.0001);
	}

	Projection correction;
	correction.set_depth_correction(p_flip_y);
	projection = correction * projection;
	adjusted_projection = correction * adjusted_projection;

	// Reset counts.
	render_element_count = 0;
	for (uint32_t i = 0; i < ELEMENT_TYPE_MAX; i++) {
		cluster_count_by_type[i] = 0;
	}
}

RID ClusterBuilderRD::get_cluster_buffer() const { return cluster_buffer; }

uint32_t ClusterBuilderRD::get_cluster_size() const { return cluster_size; }

uint32_t ClusterBuilderRD::get_max_cluster_elements() const { return max_elements_by_type; }

void ClusterBuilderRD::set_shared(ClusterBuilderSharedDataRD* p_shared) { shared = p_shared; }

ClusterBuilderRD::~ClusterBuilderRD()
{
	_clear();
	RD::free_rid(state_uniform);
}

void ClusterBuilderRD::debug(ClusterBuilderRD::ElementType) {}

ClusterBuilderRD::ClusterBuilderRD()
{
	state_uniform = RD::uniform_buffer_create(24 * sizeof(uint32_t));
}

void ClusterBuilderRD::bake_cluster()
{
	if (cluster_buffer.is_null() || !shared) {
		return;
	}
	RD::buffer_clear(cluster_buffer, 0, cluster_buffer_size);

	if (render_element_count > 0) {
		RD::buffer_clear(cluster_render_buffer, 0, cluster_render_buffer_size);

		{
			uint32_t state_buf[24] = {};
			RendererRD::MaterialStorage::store_camera(adjusted_projection, reinterpret_cast<float*>(state_buf));
			reinterpret_cast<float*>(state_buf)[16] = 1.0f / z_far;
			state_buf[17] = Math::get_shift_from_power_of_2(cluster_size) - divisor;
			state_buf[18] = cluster_screen_size.x;
			state_buf[20] = render_element_max / 32;
			state_buf[19] = state_buf[20] + render_element_max;
			RD::buffer_update(state_uniform, 0, sizeof(state_buf), state_buf);
		}

		RD::buffer_update(element_buffer, 0, sizeof(RenderElementData) * render_element_count, render_elements);

		{
			RD::DrawListID draw_list = RD::draw_list_begin(framebuffer);
			uint32_t push_constant[4] = {};

			RD::draw_list_bind_render_pipeline(draw_list,
				shared->cluster_render_shader_pipelines[use_msaa
						? ClusterBuilderSharedDataRD::CLUSTER_PIPELINE_MSAA
						: ClusterBuilderSharedDataRD::CLUSTER_PIPELINE_NORMAL]);
			RD::draw_list_bind_uniform_set(draw_list, cluster_render_uniform_set, 0);

			for (uint32_t i = 0; i < render_element_count; i++) {
				push_constant[0] = i;
				switch (render_elements[i].type) {
				case ELEMENT_TYPE_OMNI_LIGHT: {
					RD::draw_list_bind_vertex_array(draw_list, shared->sphere_vertex_array);
					RD::draw_list_bind_index_array(draw_list, shared->sphere_index_array);
				} break;
				case ELEMENT_TYPE_SPOT_LIGHT: {
					if (render_elements[i].has_wide_spot_angle) {
						RD::draw_list_bind_vertex_array(draw_list, shared->sphere_vertex_array);
						RD::draw_list_bind_index_array(draw_list, shared->sphere_index_array);
					}
					else {
						RD::draw_list_bind_vertex_array(draw_list, shared->cone_vertex_array);
						RD::draw_list_bind_index_array(draw_list, shared->cone_index_array);
					}
				} break;
				case ELEMENT_TYPE_AREA_LIGHT:
				case ELEMENT_TYPE_DECAL:
				case ELEMENT_TYPE_REFLECTION_PROBE:
				default: {
					RD::draw_list_bind_vertex_array(draw_list, shared->box_vertex_array);
					RD::draw_list_bind_index_array(draw_list, shared->box_index_array);
				} break;
				}

				RD::draw_list_set_push_constant(draw_list, push_constant, sizeof(push_constant));
				RD::draw_list_draw(draw_list, true, 1);
			}
			RD::draw_list_end();
		}

		{
			RD::ComputeListID compute_list = RD::compute_list_begin();
			RD::compute_list_bind_compute_pipeline(compute_list, shared->cluster_store_shader_pipeline);
			RD::compute_list_bind_uniform_set(compute_list, cluster_store_uniform_set, 0);

			uint32_t store_pc[8] = {};
			store_pc[0] = render_element_max / 32 + render_element_max;
			store_pc[1] = render_element_max / 32;
			store_pc[2] = cluster_screen_size.x;
			store_pc[3] = cluster_screen_size.y;
			store_pc[4] = Math::division_round_up(render_element_count, 32U);
			store_pc[5] = max_elements_by_type / 32;

			RD::compute_list_set_push_constant(compute_list, store_pc, sizeof(store_pc));
			RD::compute_list_dispatch_threads(compute_list, cluster_screen_size.x, cluster_screen_size.y, 1);
			RD::compute_list_end();
		}
	}
}

