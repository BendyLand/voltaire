/**************************************************************************/
/*  rendering_rd_textures_meshes.cc                                       */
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


// ---------------------------------------------------------------------------
// RendererRD::Samplers & MaterialStorage
// ---------------------------------------------------------------------------

using namespace RendererRD;

_FORCE_INLINE_ static void _fill_std140_ubo_value(ShaderLanguage::DataType type,
	const Vector<ShaderLanguage::Scalar>& value, uint8_t* data, bool p_use_linear_color)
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
		float* gui = reinterpret_cast<float*>(data);
		gui[0] = value[0].real;

	} break;
	case ShaderLanguage::TYPE_VEC2: {
		float* gui = reinterpret_cast<float*>(data);

		for (int i = 0; i < 2; i++) {
			gui[i] = value[i].real;
		}

	} break;
	case ShaderLanguage::TYPE_VEC3: {
		Color c = Color(value[0].real, value[1].real, value[2].real);
		if (p_use_linear_color) {
			c = c.srgb_to_linear();
		}

		float* gui = reinterpret_cast<float*>(data);

		for (int i = 0; i < 3; i++) {
			gui[i] = c[i];
		}

	} break;
	case ShaderLanguage::TYPE_VEC4: {
		Color c = Color(value[0].real, value[1].real, value[2].real, value[3].real);
		if (p_use_linear_color) {
			c = c.srgb_to_linear();
		}

		float* gui = reinterpret_cast<float*>(data);

		for (int i = 0; i < 4; i++) {
			gui[i] = c[i];
		}
	} break;
	case ShaderLanguage::TYPE_MAT2: {
		float* gui = reinterpret_cast<float*>(data);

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
		float* gui = reinterpret_cast<float*>(data);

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
		float* gui = reinterpret_cast<float*>(data);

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

template void Samplers::append_uniforms(
	LocalVector<RD::Uniform>& p_uniforms, int p_first_index) const;

template void Samplers::append_uniforms(Vector<RD::Uniform>& p_uniforms, int p_first_index) const;

template <typename Collection>
void Samplers::append_uniforms(Collection& p_uniforms, int p_first_index) const
{
	// Binding ids are aligned with samplers_inc.glsl.
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 0,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST][RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 1,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR][RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 2,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 3,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 4,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 5,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 6,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST][RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 7,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR][RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 8,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 9,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 10,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
	p_uniforms.push_back(RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, p_first_index + 11,
		rids[RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC]
			[RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED]));
}

bool Samplers::is_valid() const { return rids[1][1].is_valid(); }

bool Samplers::is_null() const { return rids[1][1].is_null(); }

void RendererRD::MaterialStorage::ShaderData::set_path_hint(const String& p_hint) { path = p_hint; }

void RendererRD::MaterialStorage::ShaderData::set_default_texture_parameter(
	const String& p_name, RID p_texture, int p_index)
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



bool RendererRD::MaterialStorage::ShaderData::is_parameter_texture(const String& p_param) const
{
	if (!uniforms.has(p_param)) {
		return false;
	}

	return uniforms[p_param].is_texture();
}

RDC::PipelineColorBlendState::Attachment
RendererRD::MaterialStorage::ShaderData::blend_mode_to_blend_attachment(BlendMode p_mode)
{
	RDC::PipelineColorBlendState::Attachment attachment;

	switch (p_mode) {
	case BLEND_MODE_MIX: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	} break;
	case BLEND_MODE_ADD: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
	} break;
	case BLEND_MODE_SUB: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_REVERSE_SUBTRACT;
		attachment.color_blend_op = RDC::BLEND_OP_REVERSE_SUBTRACT;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
	} break;
	case BLEND_MODE_MUL: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_DST_COLOR;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ZERO;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_DST_ALPHA;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ZERO;
	} break;
	case BLEND_MODE_ALPHA_TO_COVERAGE: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_SRC_ALPHA;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ZERO;
	} break;
	case BLEND_MODE_PREMULTIPLIED_ALPHA: {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
	} break;
	case BLEND_MODE_DISABLED:
	default: {
		// Use default attachment values.
	} break;
	}

	return attachment;
}

bool RendererRD::MaterialStorage::ShaderData::blend_mode_uses_blend_alpha(BlendMode p_mode)
{
	switch (p_mode) {
	case BLEND_MODE_MIX:
		return false;
	case BLEND_MODE_ADD:
		return true;
	case BLEND_MODE_SUB:
		return true;
	case BLEND_MODE_MUL:
		return true;
	case BLEND_MODE_ALPHA_TO_COVERAGE:
		return false;
	case BLEND_MODE_PREMULTIPLIED_ALPHA:
		return true;
	case BLEND_MODE_DISABLED:
	default:
		return false;
	}
}

bool RendererRD::MaterialStorage::ShaderData::is_animated() const { return false; }

bool RendererRD::MaterialStorage::ShaderData::casts_shadows() const { return false; }

RenderingServerTypes::ShaderNativeSourceCode
RendererRD::MaterialStorage::ShaderData::get_native_source_code() const
{
	switch (shader_type) {
	case SHADER_TYPE_TEXTURE_BLIT:
		return TextureStorage::tex_blit_shader.version_get_native_source_code(version);
	case SHADER_TYPE_SKY:
		return RendererSceneRenderRD::data->sky.sky_shader.version_get_native_source_code(version);
	case SHADER_TYPE_FOG:
		return Fog::volumetric_fog_shader.version_get_native_source_code(version);
	case SHADER_TYPE_PARTICLES:
		return ParticlesStorage::particles_shader.version_get_native_source_code(version);
	default:
		return RenderingServerTypes::ShaderNativeSourceCode();
	}
}

Pair<ShaderRD*, RID> RendererRD::MaterialStorage::ShaderData::get_native_shader_and_version() const
{
	switch (shader_type) {
	case SHADER_TYPE_TEXTURE_BLIT:
		return {&TextureStorage::tex_blit_shader, version};
	case SHADER_TYPE_SKY:
		return {&RendererSceneRenderRD::data->sky.sky_shader, version};
	case SHADER_TYPE_FOG:
		return {&Fog::volumetric_fog_shader, version};
	case SHADER_TYPE_PARTICLES:
		return {&ParticlesStorage::particles_shader, version};
	default:
		return {nullptr, RID()};
	}
}

RendererRD::MaterialStorage::ShaderData::~ShaderData()
{
	switch (shader_type) {
	case SHADER_TYPE_TEXTURE_BLIT:
		if (version.is_valid()) {
			TextureStorage::tex_blit_shader.version_free(version);
		}
		break;
	case SHADER_TYPE_SKY:
		ERR_FAIL_NULL(RendererSceneRenderRD::data);
		for (int i = 0; i < 9; i++) {
			pipelines[i].clear();
		}
		if (version.is_valid()) {
			RendererSceneRenderRD::data->sky.sky_shader.version_free(version);
		}
		break;
	case SHADER_TYPE_FOG:
		pipeline.free();
		if (version.is_valid()) {
			Fog::volumetric_fog_shader.version_free(version);
		}
		break;
	case SHADER_TYPE_PARTICLES:
		pipeline.free();
		if (version.is_valid()) {
			ParticlesStorage::particles_shader.version_free(version);
		}
		break;
	default:
		break;
	}
}

void RendererRD::MaterialStorage::ShaderData::set_code(const String& p_code)
{
	if (shader_type == SHADER_TYPE_FOG) {
		code = p_code;
		valid = false;
		ubo_size = 0;
		uniforms.clear();
		if (code.is_empty()) {
			return;
		}
		ShaderCompiler::GeneratedCode gen_code;
		ShaderCompiler::IdentifierActions actions;
		tuple_get<0>(actions)["fog"] = ShaderCompiler::STAGE_COMPUTE;
		uses_time = false;
		tuple_get<3>(actions)["TIME"] = &uses_time;
		tuple_get<7>(actions) = &uniforms;
		Error err = Fog::volumetric_fog_compiler.compile(RSE::SHADER_FOG, code, &actions, path, gen_code);
		ERR_FAIL_COND_MSG(err != OK, "Fog shader compilation failed.");
		if (version.is_null()) {
			version = Fog::volumetric_fog_shader.version_create();
		}
		else {
			pipeline.free();
		}
		Fog::volumetric_fog_shader.version_set_compute_code(version, tuple_get<6>(gen_code), tuple_get<4>(gen_code),
			tuple_get<5>(gen_code)[ShaderCompiler::STAGE_COMPUTE], tuple_get<0>(gen_code));
		ERR_FAIL_COND(!Fog::volumetric_fog_shader.version_is_valid(version));
		ubo_size = tuple_get<3>(gen_code);
		ubo_offsets = tuple_get<2>(gen_code);
		texture_uniforms = tuple_get<1>(gen_code);
		valid = true;
	}
	else if (shader_type == SHADER_TYPE_SKY) {
		code = p_code;
		valid = false;
		ubo_size = 0;
		uniforms.clear();
		for (int i = 0; i < 9; i++) {
			pipelines[i].clear();
		}
		if (code.is_empty() || !RendererSceneRenderRD::data) {
			return;
		}
		ShaderCompiler::GeneratedCode gen_code;
		ShaderCompiler::IdentifierActions actions;
		tuple_get<0>(actions)["sky"] = ShaderCompiler::STAGE_FRAGMENT;
		uses_time = false;
		uses_position = false;
		uses_half_res = false;
		uses_quarter_res = false;
		uses_light = false;
		tuple_get<2>(actions)["use_half_res"] = &uses_half_res;
		tuple_get<2>(actions)["use_quarter_res"] = &uses_quarter_res;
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

		SkyRD& sky = RendererSceneRenderRD::data->sky;
		Error err = sky.sky_shader_compiler.compile(RSE::SHADER_SKY, code, &actions, path, gen_code);
		ERR_FAIL_COND_MSG(err != OK, "Sky shader compilation failed.");
		if (version.is_null()) {
			version = sky.sky_shader.version_create();
		}
		sky.sky_shader.version_set_code(version, tuple_get<6>(gen_code), tuple_get<4>(gen_code),
			String(), tuple_get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], tuple_get<0>(gen_code));
		ERR_FAIL_COND(!sky.sky_shader.version_is_valid(version));

		for (int i = 0; i < 9; i++) {
			if (sky.sky_shader.is_variant_enabled(i)) {
				RID shader_variant = sky.sky_shader.version_get_shader(version, i);
				pipelines[i].setup(shader_variant, RDC::RENDER_PRIMITIVE_TRIANGLES,
					RDC::PipelineRasterizationState(), RDC::PipelineMultisampleState(),
					RDC::PipelineDepthStencilState(), RDC::PipelineColorBlendState::create_disabled(), 0);
			}
		}

		ubo_size = tuple_get<3>(gen_code);
		ubo_offsets = tuple_get<2>(gen_code);
		texture_uniforms = tuple_get<1>(gen_code);
		valid = true;
	}
}

RendererRD::MaterialStorage::MaterialData::~MaterialData()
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

	for (int i = 0; i < 2; i++) {
		if (uniform_buffer[i].is_valid()) {
			RD::free_rid(uniform_buffer[i]);
		}
	}

	if (is_tex_blit) {
		free_parameters_uniform_set(tex_blit_uniform_set);
	}
}

RID RendererRD::MaterialStorage::MaterialData::get_default_texture_id(
	ShaderLanguage::DataType p_type, ShaderLanguage::ShaderNode::Uniform::Hint p_hint)
{
	RID rd_texture;

	switch (p_type) {
	case ShaderLanguage::TYPE_ISAMPLER2D:
	case ShaderLanguage::TYPE_USAMPLER2D:
	case ShaderLanguage::TYPE_SAMPLER2D: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			rd_texture =
				RendererRD::TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_TRANSPARENT);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_ANISOTROPY: {
			rd_texture =
				RendererRD::TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_ANISO);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_NORMAL: {
			rd_texture =
				RendererRD::TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_NORMAL);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_ROUGHNESS_NORMAL: {
			rd_texture =
				RendererRD::TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_NORMAL);
		} break;
		default: {
			rd_texture =
				RendererRD::TextureStorage::texture_rd_get_default(TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
		} break;
		}
	} break;

	case ShaderLanguage::TYPE_SAMPLERCUBE: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_TRANSPARENT);
		} break;
		default: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_WHITE);
		} break;
		}
	} break;
	case ShaderLanguage::TYPE_SAMPLERCUBEARRAY: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_WHITE: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_WHITE);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_TRANSPARENT);
		} break;
		default: { // previously this only had the black texture available. Keeping black as the
				   // default to minimize breaking anything.
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_CUBEMAP_ARRAY_BLACK);
		} break;
		}
	} break;

	case ShaderLanguage::TYPE_ISAMPLER3D:
	case ShaderLanguage::TYPE_USAMPLER3D:
	case ShaderLanguage::TYPE_SAMPLER3D: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_3D_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_3D_TRANSPARENT);
		} break;
		default: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		} break;
		}
	} break;

	case ShaderLanguage::TYPE_ISAMPLER2DARRAY:
	case ShaderLanguage::TYPE_USAMPLER2DARRAY:
	case ShaderLanguage::TYPE_SAMPLER2DARRAY: {
		switch (p_hint) {
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_BLACK: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK);
		} break;
		case ShaderLanguage::ShaderNode::Uniform::HINT_DEFAULT_TRANSPARENT: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_TRANSPARENT);
		} break;
		default: {
			rd_texture = RendererRD::TextureStorage::texture_rd_get_default(
				TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
		} break;
		}
	} break;

	default: {
	}
	}

	return rd_texture;
}

void RendererRD::MaterialStorage::MaterialData::free_parameters_uniform_set(RID p_uniform_set)
{
	if (p_uniform_set.is_valid() && RD::uniform_set_is_valid(p_uniform_set)) {
		RD::uniform_set_set_invalidation_callback(p_uniform_set, nullptr, nullptr);
		RD::free_rid(p_uniform_set);
	}
}

void RendererRD::MaterialStorage::MaterialData::set_as_used()
{
	for (int i = 0; i < render_target_cache.size(); i++) {
		render_target_cache[i]->was_used = true;
	}
}

RendererRD::MaterialStorage::ShaderData* RendererRD::MaterialStorage::_create_tex_blit_shader_func()
{
	return memnew(MaterialStorage::ShaderData(SHADER_TYPE_TEXTURE_BLIT));
}

RendererRD::MaterialStorage::MaterialData* RendererRD::MaterialStorage::_create_tex_blit_material_func(
	MaterialStorage::ShaderData* p_shader)
{
	MaterialStorage::MaterialData* material_data = memnew(MaterialStorage::MaterialData);
	material_data->is_tex_blit = true;
	material_data->tex_blit_shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

bool RendererRD::MaterialStorage::free(RID p_rid)
{
	if (owns_shader(p_rid)) {
		shader_free(p_rid);
		return true;
	}
	else if (owns_material(p_rid)) {
		material_free(p_rid);
		return true;
	}

	return false;
}

int32_t RendererRD::MaterialStorage::_global_shader_uniform_allocate(uint32_t p_elements)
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

void RendererRD::MaterialStorage::_global_shader_uniform_mark_buffer_dirty(int32_t p_index, int32_t p_elements)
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

void RendererRD::MaterialStorage::global_shader_parameter_remove(const String& p_name)
{
	if (!global_shader_uniforms.variables.has(p_name)) {
		return;
	}
	const GlobalShaderUniforms::Variable& gv = global_shader_uniforms.variables[p_name];

	if (tuple_get<2>(gv) >= 0) {
		global_shader_uniforms.buffer_usage[tuple_get<2>(gv)] = 0;
		global_shader_uniforms.must_update_buffer_materials = true;
	}
	else {
		global_shader_uniforms.must_update_texture_materials = true;
	}

	global_shader_uniforms.variables.erase(p_name);
}

Vector<String> RendererRD::MaterialStorage::global_shader_parameter_get_list()
{
	if (!Engine::is_editor_hint()) {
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

RSE::GlobalShaderParameterType RendererRD::MaterialStorage::global_shader_parameter_get_type_internal(
	const String& p_name)
{
	if (!global_shader_uniforms.variables.has(p_name)) {
		return RSE::GLOBAL_VAR_TYPE_MAX;
	}

	return tuple_get<1>(global_shader_uniforms.variables[p_name]);
}

RSE::GlobalShaderParameterType RendererRD::MaterialStorage::global_shader_parameter_get_type(
	const String& p_name)
{
	if (!Engine::is_editor_hint()) {
		ERR_FAIL_V_MSG(RSE::GLOBAL_VAR_TYPE_MAX, "This function should never be used outside the "
												 "editor, it can severely damage performance.");
	}

	return global_shader_parameter_get_type_internal(p_name);
}

void RendererRD::MaterialStorage::global_shader_parameters_clear()
{
	global_shader_uniforms.variables.clear(); // not right but for now enough
}

RID RendererRD::MaterialStorage::global_shader_uniforms_get_storage_buffer()
{
	return global_shader_uniforms.buffer;
}

int32_t RendererRD::MaterialStorage::global_shader_parameters_instance_allocate(RID p_instance)
{
	ERR_FAIL_COND_V(global_shader_uniforms.instance_buffer_pos.has(p_instance), -1);
	int32_t pos = _global_shader_uniform_allocate(ShaderLanguage::MAX_INSTANCE_UNIFORM_INDICES);
	global_shader_uniforms.instance_buffer_pos[p_instance] = pos; // save anyway
	ERR_FAIL_COND_V_MSG(pos < 0, -1,
		"Too many instances using shader instance variables. Increase buffer size in Project "
		"Settings.");
	global_shader_uniforms.buffer_usage[pos] =
		ShaderLanguage::MAX_INSTANCE_UNIFORM_INDICES;
	return pos;
}

void RendererRD::MaterialStorage::global_shader_parameters_instance_free(RID p_instance)
{
	ERR_FAIL_COND(!global_shader_uniforms.instance_buffer_pos.has(p_instance));
	int32_t pos = global_shader_uniforms.instance_buffer_pos[p_instance];
	if (pos >= 0) {
		global_shader_uniforms.buffer_usage[pos] = 0;
	}
	global_shader_uniforms.instance_buffer_pos.erase(p_instance);
}

void RendererRD::MaterialStorage::_update_global_shader_uniforms()
{
	if (global_shader_uniforms.buffer_dirty_region_count > 0) {
		uint32_t total_regions = 1 + (global_shader_uniforms.buffer_size /
										 GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE);
		if (total_regions / global_shader_uniforms.buffer_dirty_region_count <= 4) {
			// 25% of regions dirty, just update all buffer
			memset(global_shader_uniforms.buffer_dirty_regions, 0, sizeof(bool) * total_regions);
		}
		else {
			uint32_t region_byte_size = sizeof(GlobalShaderUniforms::Value) *
										GlobalShaderUniforms::BUFFER_DIRTY_REGION_SIZE;

			for (uint32_t i = 0; i < total_regions; i++) {
				if (global_shader_uniforms.buffer_dirty_regions[i]) {
					global_shader_uniforms.buffer_dirty_regions[i] = false;
				}
			}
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

RID RendererRD::MaterialStorage::shader_allocate() { return shader_owner.allocate_rid(); }

void RendererRD::MaterialStorage::shader_initialize(RID p_rid, bool p_embedded)
{
	Shader shader;
	tuple_get<0>(shader) = memnew(Mutex);
	tuple_get<1>(shader) = nullptr;
	tuple_get<4>(shader) = SHADER_TYPE_MAX;
	tuple_get<7>(shader) = p_embedded;

	shader_owner.initialize_rid(p_rid, shader);

	if (p_embedded) {
		// Add to the global embedded set.
		MutexLock lock(embedded_set_mutex);
		embedded_set.insert(p_rid);
	}
}

void RendererRD::MaterialStorage::shader_free(RID p_rid)
{
	Shader* shader = shader_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(shader);

	{
		MutexLock lock(*tuple_get<0>(*shader));

		// make material unreference this
		while (tuple_get<6>(*shader).size()) {
			material_set_shader((*tuple_get<6>(*shader).begin())->self, RID());
		}

		// clear data if exists
		if (tuple_get<1>(*shader)) {
			if (tuple_get<4>(*shader) == SHADER_TYPE_3D) {
				Pair<ShaderRD*, RID> native = tuple_get<1>(*shader)->get_native_shader_and_version();
				tuple_get<1>(*shader)->set_code(String());
				if (native.first && native.second.is_valid()) {
					native.first->version_free(native.second);
				}
			}
			memdelete(tuple_get<1>(*shader));
		}
	}

	if (tuple_get<7>(*shader)) {
		// Remove from the global embedded set.
		MutexLock lock(embedded_set_mutex);
		embedded_set.erase(p_rid);
	}

	memdelete(tuple_get<0>(*shader));

	shader_owner.free(p_rid);
}

void RendererRD::MaterialStorage::shader_set_code(RID p_shader, const String& p_code)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);

	MutexLock lock(*tuple_get<0>(*shader));

	tuple_get<2>(*shader) = p_code;
	String mode_string = ShaderLanguage::get_shader_type(p_code);

	ShaderType new_type;
	if (mode_string == "canvas_item") {
		new_type = SHADER_TYPE_2D;
	}
	else if (mode_string == "particles") {
		new_type = SHADER_TYPE_PARTICLES;
	}
	else if (mode_string == "spatial") {
		new_type = SHADER_TYPE_3D;
	}
	else if (mode_string == "sky") {
		new_type = SHADER_TYPE_SKY;
	}
	else if (mode_string == "fog") {
		new_type = SHADER_TYPE_FOG;
	}
	else if (mode_string == "texture_blit") {
		new_type = SHADER_TYPE_TEXTURE_BLIT;
	}
	else {
		new_type = SHADER_TYPE_MAX;
	}

	if (new_type != tuple_get<4>(*shader)) {
		if (tuple_get<1>(*shader)) {
			memdelete(tuple_get<1>(*shader));
			tuple_get<1>(*shader) = nullptr;
		}

		for (Material* E : tuple_get<6>(*shader)) {
			Material* material = E;
			material->shader_type = new_type;
			if (material->data) {
				memdelete(material->data);
				material->data = nullptr;
			}
		}

		tuple_get<4>(*shader) = new_type;

		if (new_type < SHADER_TYPE_MAX && shader_data_request_func[new_type]) {
			tuple_get<1>(*shader) = shader_data_request_func[new_type]();
		}
		else {
			tuple_get<4>(*shader) = SHADER_TYPE_MAX; // invalid
		}

		for (Material* E : tuple_get<6>(*shader)) {
			Material* material = E;
			if (tuple_get<1>(*shader)) {
				material->data = material_get_data_request_function(new_type)(tuple_get<1>(*shader));
				material->data->self = material->self;
				material->data->set_next_pass(material->next_pass);
				material->data->set_render_priority(material->priority);
			}
			material->shader_type = new_type;
		}

		if (tuple_get<1>(*shader)) {
			for (const KeyValue<String, HashMap<int, RID>>& E :
				tuple_get<5>(*shader)) {
				for (const KeyValue<int, RID>& E2 : E.value) {
					tuple_get<1>(*shader)->set_default_texture_parameter(E.key, E2.value, E2.key);
				}
			}
		}
	}

	if (tuple_get<1>(*shader)) {
		tuple_get<1>(*shader)->set_path_hint(tuple_get<3>(*shader));
		tuple_get<1>(*shader)->set_code(p_code);
	}

	for (Material* E : tuple_get<6>(*shader)) {
		Material* material = E;
		material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
		_material_queue_update(material, true, true);
	}
}

void RendererRD::MaterialStorage::shader_set_path_hint(RID p_shader, const String& p_path)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);

	tuple_get<3>(*shader) = p_path;
	if (tuple_get<1>(*shader)) {
		tuple_get<1>(*shader)->set_path_hint(p_path);
	}
}

String RendererRD::MaterialStorage::shader_get_code(RID p_shader)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, String());
	return tuple_get<2>(*shader);
}

void RendererRD::MaterialStorage::shader_set_default_texture_parameter(
	RID p_shader, const String& p_name, RID p_texture, int p_index)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);

	if (p_texture.is_valid() && TextureStorage::owns_texture(p_texture)) {
		if (!tuple_get<5>(*shader).has(p_name)) {
			tuple_get<5>(*shader)[p_name] = HashMap<int, RID>();
		}
		tuple_get<5>(*shader)[p_name][p_index] = p_texture;
	}
	else {
		if (tuple_get<5>(*shader).has(p_name) &&
			tuple_get<5>(*shader)[p_name].has(p_index)) {
			tuple_get<5>(*shader)[p_name].erase(p_index);

			if (tuple_get<5>(*shader)[p_name].is_empty()) {
				tuple_get<5>(*shader).erase(p_name);
			}
		}
	}
	if (tuple_get<1>(*shader)) {
		tuple_get<1>(*shader)->set_default_texture_parameter(p_name, p_texture, p_index);
	}

	{
		MutexLock lock(*tuple_get<0>(*shader));

		for (Material* E : tuple_get<6>(*shader)) {
			Material* material = E;
			_material_queue_update(material, false, true);
		}
	}
}

RID RendererRD::MaterialStorage::shader_get_default_texture_parameter(
	RID p_shader, const String& p_name, int p_index)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, RID());
	if (tuple_get<5>(*shader).has(p_name) &&
		tuple_get<5>(*shader)[p_name].has(p_index)) {
		return tuple_get<5>(*shader)[p_name][p_index];
	}

	return RID();
}

void RendererRD::MaterialStorage::shader_set_data_request_function(
	ShaderType p_shader_type, ShaderDataRequestFunction p_function)
{
	ERR_FAIL_INDEX(p_shader_type, SHADER_TYPE_MAX);
	shader_data_request_func[p_shader_type] = p_function;
}

RendererRD::MaterialStorage::ShaderData* RendererRD::MaterialStorage::shader_get_data(RID p_shader)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, nullptr);
	return tuple_get<1>(*shader);
}

RenderingServerTypes::ShaderNativeSourceCode RendererRD::MaterialStorage::shader_get_native_source_code(
	RID p_shader)
{
	Shader* shader = shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL_V(shader, RenderingServerTypes::ShaderNativeSourceCode());
	if (tuple_get<1>(*shader)) {
		return tuple_get<1>(*shader)->get_native_source_code();
	}
	return RenderingServerTypes::ShaderNativeSourceCode();
}

void RendererRD::MaterialStorage::shader_embedded_set_lock() { embedded_set_mutex.lock(); }

const HashSet<RID>& RendererRD::MaterialStorage::shader_embedded_set_get() { return embedded_set; }

void RendererRD::MaterialStorage::shader_embedded_set_unlock() { embedded_set_mutex.unlock(); }

void RendererRD::MaterialStorage::_material_uniform_set_erased(void* p_material)
{
	RID rid = *(RID*)p_material;
	Material* material = MaterialStorage::get_material(rid);
	if (material) {
		if (material->data) {
			// Uniform set may be gone because a dependency was erased. This happens
			// if a texture is deleted, so re-create it.
			MaterialStorage::_material_queue_update(material, false, true);
		}
		material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
	}
}

void RendererRD::MaterialStorage::_material_queue_update(Material* material, bool p_uniform, bool p_texture)
{
	MutexLock lock(material_update_list_mutex);
	material->uniform_dirty = material->uniform_dirty || p_uniform;
	material->texture_dirty = material->texture_dirty || p_texture;

	if (material->update_element.in_list()) {
		return;
	}

	material_update_list.add(&material->update_element);
}

RID RendererRD::MaterialStorage::material_allocate() { return material_owner.allocate_rid(); }

void RendererRD::MaterialStorage::material_initialize(RID p_rid)
{
	material_owner.initialize_rid(p_rid);
	Material* material = material_owner.get_or_null(p_rid);
	material->self = p_rid;
}

void RendererRD::MaterialStorage::material_set_shader(RID p_material, RID p_shader)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);

	if (material->data) {
		memdelete(material->data);
		material->data = nullptr;
	}

	if (material->shader) {
		{
			MutexLock lock(*tuple_get<0>(*material->shader));
			tuple_get<6>(*material->shader).erase(material);
		}

		material->shader = nullptr;
		material->shader_type = SHADER_TYPE_MAX;
	}

	if (p_shader.is_null()) {
		material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
		material->shader_id = 0;
		return;
	}

	Shader* shader = get_shader(p_shader);
	ERR_FAIL_NULL(shader);

	MutexLock lock(*tuple_get<0>(*shader));

	material->shader = shader;
	material->shader_type = tuple_get<4>(*shader);
	material->shader_id = p_shader.get_local_index();
	tuple_get<6>(*shader).insert(material);

	if (tuple_get<4>(*shader) == SHADER_TYPE_MAX) {
		return;
	}

	ERR_FAIL_NULL(tuple_get<1>(*shader));

	material->data = material_data_request_func[tuple_get<4>(*shader)](tuple_get<1>(*shader));
	material->data->self = p_material;
	material->data->set_next_pass(material->next_pass);
	material->data->set_render_priority(material->priority);
	// updating happens later
	material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
	_material_queue_update(material, true, true);
}

RendererRD::MaterialStorage::ShaderData* RendererRD::MaterialStorage::material_get_shader_data(RID p_material)
{
	const MaterialStorage::Material* material = MaterialStorage::get_material(p_material);
	if (material && material->shader && tuple_get<1>(*material->shader)) {
		return tuple_get<1>(*material->shader);
	}

	return nullptr;
}

void RendererRD::MaterialStorage::material_set_next_pass(RID p_material, RID p_next_material)
{
	Material* material = material_owner.get_or_null(p_material);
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

void RendererRD::MaterialStorage::material_set_render_priority(RID p_material, int priority)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	material->priority = priority;
	if (material->data) {
		material->data->set_render_priority(priority);
	}
	material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
}

bool RendererRD::MaterialStorage::material_is_animated(RID p_material)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL_V(material, false);
	if (material->shader && tuple_get<1>(*material->shader)) {
		if (tuple_get<1>(*material->shader)->is_animated()) {
			return true;
		}
		else if (material->next_pass.is_valid()) {
			return material_is_animated(material->next_pass);
		}
	}
	return false; // by default nothing is animated
}

bool RendererRD::MaterialStorage::material_casts_shadows(RID p_material)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL_V(material, true);
	if (material->shader && tuple_get<1>(*material->shader)) {
		if (tuple_get<1>(*material->shader)->casts_shadows()) {
			return true;
		}
		else if (material->next_pass.is_valid()) {
			return material_casts_shadows(material->next_pass);
		}
	}
	return true; // by default everything casts shadows
}

RSE::CullMode RendererRD::MaterialStorage::material_get_cull_mode(RID p_material)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL_V(material, RSE::CULL_MODE_DISABLED);
	ERR_FAIL_NULL_V(material->shader, RSE::CULL_MODE_DISABLED);
	if (tuple_get<4>(*material->shader) == ShaderType::SHADER_TYPE_3D && tuple_get<1>(*material->shader)) {
		ShaderData* base_sd = tuple_get<1>(*material->shader);
		if (base_sd->backend_3d_kind == ShaderData::BACKEND_3D_FORWARD_CLUSTERED) {
			RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData* sd_clustered =
				static_cast<RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData*>(base_sd);
			return (RSE::CullMode)sd_clustered->cull_mode;
		}
		if (base_sd->backend_3d_kind == ShaderData::BACKEND_3D_FORWARD_MOBILE) {
			RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData* sd_mobile =
				static_cast<RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData*>(base_sd);
			return (RSE::CullMode)sd_mobile->cull_mode;
		}
	}
	return RSE::CULL_MODE_DISABLED;
}

void RendererRD::MaterialStorage::material_set_param_ubo(
	RID p_material, const uint8_t* p_data, uint32_t p_size)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	ERR_FAIL_COND(p_data == nullptr || p_size == 0);
	ERR_FAIL_NULL(material->data);

	uint32_t alloc_size = (p_size + 15u) & ~15u;
	RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData* sd_clustered =
		nullptr;
	RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData* sd_mobile = nullptr;
	if (material->shader_type == ShaderType::SHADER_TYPE_3D && material->shader &&
		tuple_get<1>(*material->shader)) {
		ShaderData* base_sd = tuple_get<1>(*material->shader);
		if (base_sd->backend_3d_kind == ShaderData::BACKEND_3D_FORWARD_CLUSTERED) {
			sd_clustered = static_cast<
				RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData*>(base_sd);
			if (sd_clustered->ubo_size > alloc_size) {
				alloc_size = (sd_clustered->ubo_size + 15u) & ~15u;
			}
		} else if (base_sd->backend_3d_kind == ShaderData::BACKEND_3D_FORWARD_MOBILE) {
			sd_mobile = static_cast<
				RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData*>(base_sd);
			if (sd_mobile->ubo_size > alloc_size) {
				alloc_size = (sd_mobile->ubo_size + 15u) & ~15u;
			}
		}
	}

	bool buffer_recreated = false;
	if (material->data->ubo_data[0].size() != (int)alloc_size ||
		material->data->uniform_buffer[0].is_null()) {
		if (material->data->uniform_buffer[0].is_valid()) {
			RD::free_rid(material->data->uniform_buffer[0]);
			material->data->uniform_buffer[0] = RID();
		}
		material->data->ubo_data[0].resize_initialized(alloc_size);
		memset(material->data->ubo_data[0].ptrw(), 0, alloc_size);
		memcpy(material->data->ubo_data[0].ptrw(), p_data, p_size);
		material->data->uniform_buffer[0] =
			RD::uniform_buffer_create(alloc_size, material->data->ubo_data[0]);
		buffer_recreated = true;
	}
	else if (memcmp(material->data->ubo_data[0].ptr(), p_data, p_size) != 0) {
		memcpy(material->data->ubo_data[0].ptrw(), p_data, p_size);
		RD::buffer_update(material->data->uniform_buffer[0], 0, p_size, p_data);
	}

	constexpr uint32_t SPATIAL_MATERIAL_UNIFORM_SET = 3;
	if (sd_clustered && sd_clustered->ubo_size > 0) {
		RendererSceneRenderImplementation::SceneShaderForwardClustered::MaterialData* md =
			static_cast<
				RendererSceneRenderImplementation::SceneShaderForwardClustered::MaterialData*>(
				material->data);
		if (buffer_recreated || md->uniform_set.is_null() ||
			!RD::uniform_set_is_valid(md->uniform_set)) {
			if (md->uniform_set.is_valid()) {
				md->free_parameters_uniform_set(md->uniform_set);
				md->uniform_set = RID();
			}
			uint32_t pass_flags = sd_clustered->uses_alpha_pass()
				? RendererSceneRenderImplementation::SceneShaderForwardClustered::
					  PIPELINE_COLOR_PASS_FLAG_TRANSPARENT
				: 0;
			RID shader_rd = sd_clustered->get_shader_variant(
				RendererSceneRenderImplementation::SceneShaderForwardClustered::
					PIPELINE_VERSION_COLOR_PASS,
				pass_flags, false);
			if (shader_rd.is_valid()) {
				Vector<RD::Uniform> uniforms;
				RD::Uniform u;
				u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
				u.binding = 0;
				u.append_id(material->data->uniform_buffer[0]);
				uniforms.push_back(u);
				md->uniform_set =
					RD::uniform_set_create(uniforms, shader_rd, SPATIAL_MATERIAL_UNIFORM_SET);
				material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
			}
		}
	}
	else if (sd_mobile && sd_mobile->ubo_size > 0) {
		RendererSceneRenderImplementation::SceneShaderForwardMobile::MaterialData* md =
			static_cast<RendererSceneRenderImplementation::SceneShaderForwardMobile::MaterialData*>(
				material->data);
		if (buffer_recreated || md->uniform_set.is_null() ||
			!RD::uniform_set_is_valid(md->uniform_set)) {
			if (md->uniform_set.is_valid()) {
				md->free_parameters_uniform_set(md->uniform_set);
				md->uniform_set = RID();
			}
			RID shader_rd = sd_mobile->get_shader_variant(
				(RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderVersion)0,
				false);
			if (shader_rd.is_valid()) {
				Vector<RD::Uniform> uniforms;
				RD::Uniform u;
				u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
				u.binding = 0;
				u.append_id(material->data->uniform_buffer[0]);
				uniforms.push_back(u);
				md->uniform_set =
					RD::uniform_set_create(uniforms, shader_rd, SPATIAL_MATERIAL_UNIFORM_SET);
				material->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_MATERIAL);
			}
		}
	}
}

void RendererRD::MaterialStorage::material_update_dependency(RID p_material, DependencyTracker* p_instance)
{
	Material* material = material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	p_instance->update_dependency(&material->dependency);
	if (material->next_pass.is_valid()) {
		material_update_dependency(material->next_pass, p_instance);
	}
}

Samplers RendererRD::MaterialStorage::samplers_rd_allocate(
	float p_mipmap_bias, RSE::ViewportAnisotropicFiltering anisotropic_filtering_level)
{
	Samplers samplers;
	samplers.mipmap_bias = p_mipmap_bias;
	samplers.anisotropic_filtering_level = (int)anisotropic_filtering_level;
	samplers.use_nearest_mipmap_filter =
		GLOBAL_GET_CACHED(bool, "rendering/textures/default_filters/use_nearest_mipmap_filter");

	RDC::SamplerFilter mip_filter = samplers.use_nearest_mipmap_filter ? RDC::SAMPLER_FILTER_NEAREST
																	   : RDC::SAMPLER_FILTER_LINEAR;
	float anisotropy_max = float(1 << samplers.anisotropic_filtering_level);

	for (int i = 1; i < RSE::CANVAS_ITEM_TEXTURE_FILTER_MAX; i++) {
		for (int j = 1; j < RSE::CANVAS_ITEM_TEXTURE_REPEAT_MAX; j++) {
			RDC::SamplerState sampler_state;
			switch (i) {
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.max_lod = 0;
			} break;
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.max_lod = 0;
			} break;
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.mip_filter = mip_filter;
				sampler_state.lod_bias = samplers.mipmap_bias;
			} break;
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.mip_filter = mip_filter;
				sampler_state.lod_bias = samplers.mipmap_bias;

			} break;
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_NEAREST;
				sampler_state.mip_filter = mip_filter;
				sampler_state.lod_bias = samplers.mipmap_bias;
				sampler_state.use_anisotropy = true;
				sampler_state.anisotropy_max = anisotropy_max;
			} break;
			case RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC: {
				sampler_state.mag_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.min_filter = RDC::SAMPLER_FILTER_LINEAR;
				sampler_state.mip_filter = mip_filter;
				sampler_state.lod_bias = samplers.mipmap_bias;
				sampler_state.use_anisotropy = true;
				sampler_state.anisotropy_max = anisotropy_max;

			} break;
			default: {
			}
			}
			switch (j) {
			case RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED: {
				sampler_state.repeat_u = RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
				sampler_state.repeat_v = RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;
				sampler_state.repeat_w = RDC::SAMPLER_REPEAT_MODE_CLAMP_TO_EDGE;

			} break;
			case RSE::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED: {
				sampler_state.repeat_u = RDC::SAMPLER_REPEAT_MODE_REPEAT;
				sampler_state.repeat_v = RDC::SAMPLER_REPEAT_MODE_REPEAT;
				sampler_state.repeat_w = RDC::SAMPLER_REPEAT_MODE_REPEAT;
			} break;
			case RSE::CANVAS_ITEM_TEXTURE_REPEAT_MIRROR: {
				sampler_state.repeat_u = RDC::SAMPLER_REPEAT_MODE_MIRRORED_REPEAT;
				sampler_state.repeat_v = RDC::SAMPLER_REPEAT_MODE_MIRRORED_REPEAT;
				sampler_state.repeat_w = RDC::SAMPLER_REPEAT_MODE_MIRRORED_REPEAT;
			} break;
			default: {
			}
			}

			samplers.rids[i][j] = RD::sampler_create(sampler_state);
		}
	}

	return samplers;
}

void RendererRD::MaterialStorage::samplers_rd_free(Samplers& p_samplers)
{
	for (int i = 1; i < RSE::CANVAS_ITEM_TEXTURE_FILTER_MAX; i++) {
		for (int j = 1; j < RSE::CANVAS_ITEM_TEXTURE_REPEAT_MAX; j++) {
			if (p_samplers.rids[i][j].is_valid()) {
				RD::free_rid(p_samplers.rids[i][j]);
				p_samplers.rids[i][j] = RID();
			}
		}
	}
}

void RendererRD::MaterialStorage::material_set_data_request_function(
	ShaderType p_shader_type, MaterialStorage::MaterialDataRequestFunction p_function)
{
	ERR_FAIL_INDEX(p_shader_type, SHADER_TYPE_MAX);
	material_data_request_func[p_shader_type] = p_function;
}

RendererRD::MaterialStorage::MaterialDataRequestFunction RendererRD::MaterialStorage::material_get_data_request_function(
	ShaderType p_shader_type)
{
	ERR_FAIL_INDEX_V(p_shader_type, SHADER_TYPE_MAX, nullptr);
	return material_data_request_func[p_shader_type];
}

void RendererRD::MaterialStorage::_update_queued_materials()
{
	SelfList<Material>::List copy;
	{
		MutexLock lock(material_update_list_mutex);
		while (SelfList<Material>* E = material_update_list.first()) {
			DEV_ASSERT(E == &E->self()->update_element);
			material_update_list.remove(E);
			copy.add(E);
		}
	}

	while (SelfList<Material>* E = copy.first()) {
		Material* material = E->self();
		copy.remove(E);
		material->texture_dirty = false;
		material->uniform_dirty = false;
	}
}

void RendererRD::MaterialStorage::global_shader_parameters_load_settings(bool p_load_uniforms) {}

void RendererRD::MaterialStorage::initialize()
{
	default_samplers = samplers_rd_allocate();

	{
		Vector<uint8_t> pv;
		pv.resize(6 * 2);
		{
			uint8_t* w = pv.ptrw();
			uint16_t* p16 = (uint16_t*)w;
			p16[0] = 0;
			p16[1] = 1;
			p16[2] = 2;
			p16[3] = 0;
			p16[4] = 2;
			p16[5] = 3;
		}
		quad_index_buffer = RD::index_buffer_create(6, RDC::INDEX_BUFFER_FORMAT_UINT16, pv);
		quad_index_array = RD::index_array_create(quad_index_buffer, 0, 6);
	}

	for (int i = 0; i < SHADER_TYPE_MAX; i++) {
		shader_data_request_func[i] = nullptr;
		material_data_request_func[i] = nullptr;
	}

	static_assert(sizeof(GlobalShaderUniforms::Value) == 16);

	global_shader_uniforms.buffer_size = 65536;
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
	global_shader_uniforms.buffer = RD::storage_buffer_create(
		sizeof(GlobalShaderUniforms::Value) * global_shader_uniforms.buffer_size);
}

void RendererRD::MaterialStorage::finalize()
{
	LocalVector<RID> owned_materials = material_owner.get_owned_list();
	for (const RID& E : owned_materials) {
		material_free(E);
	}
	LocalVector<RID> owned_shaders = shader_owner.get_owned_list();
	for (const RID& E : owned_shaders) {
		shader_free(E);
	}
	global_shader_uniforms.variables.clear();
	global_shader_uniforms.materials_using_buffer.clear();
	global_shader_uniforms.materials_using_texture.clear();
	global_shader_uniforms.instance_buffer_pos.clear();
	if (global_shader_uniforms.buffer.is_valid()) {
		RD::free_rid(global_shader_uniforms.buffer);
		global_shader_uniforms.buffer = RID();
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
	if (default_samplers.is_valid()) {
		samplers_rd_free(default_samplers);
	}
	if (quad_index_array.is_valid()) {
		RD::free_rid(quad_index_array);
		quad_index_array = RID();
	}
	if (quad_index_buffer.is_valid()) {
		RD::free_rid(quad_index_buffer);
		quad_index_buffer = RID();
	}
	// Clear global uniform tables and cache maps
	global_shader_parameters_clear();
}

void RendererRD::MaterialStorage::material_free(RID p_rid)
{
	Material* material = material_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(material);

	material_set_shader(p_rid, RID());
	material->dependency.deleted_notify(p_rid);

	if (material->data) {
		memdelete(material->data);
		material->data = nullptr;
	}

	material_owner.free(p_rid);
}

// ---------------------------------------------------------------------------
// RendererRD::TextureStorage
// ---------------------------------------------------------------------------

using namespace RendererRD;

void RendererRD::TextureStorage::CanvasTexture::clear_cache()
{
	info_cache[0] = CanvasTextureCache();
	info_cache[1] = CanvasTextureCache();
	if (invalidated_callback != nullptr) {
		invalidated_callback(false, invalidated_callback_userdata);
	}
}

RendererRD::TextureStorage::CanvasTexture::~CanvasTexture()
{
	if (invalidated_callback != nullptr) {
		invalidated_callback(true, invalidated_callback_userdata);
	}
}

void RendererRD::TextureStorage::Texture::cleanup()
{
	if (RD::texture_is_valid(rd_texture_srgb)) {
		// erase this first, as it's a dependency of the one below
		RD::free_rid(rd_texture_srgb);
	}
	if (RD::texture_is_valid(rd_texture)) {
		RD::free_rid(rd_texture);
	}
	memdelete(canvas_texture);
}

RID RendererRD::TextureStorage::RenderTarget::get_framebuffer()
{
	// We can't resolve into our overridden buffer as it won't be marked as a resolve buffer.
	// This is only applicable when OpenXR is used and 2D rendering is skipped.

	if (msaa != RSE::VIEWPORT_MSAA_DISABLED && overridden_color.is_null()) {
		// Render into our MSAA buffer and resolve into our color buffer.
		return FramebufferCacheRD::get_cache_multiview(view_count, color_multisample, color);
	}
	else {
		// Note that if we're using an overridden color buffer, we're likely cycling through a
		// texture chain. this is where our framebuffer cache comes in clutch..

		return FramebufferCacheRD::get_cache_multiview(
			view_count, overridden_color.is_valid() ? overridden_color : color);
	}
}

void RendererRD::TextureStorage::finalize()
{
	if (rt_sdf_shader_version.is_valid()) {
		rt_sdf_shader.version_free(rt_sdf_shader_version);
		rt_sdf_shader_version = RID();
	}

	free_decal_data();

	if (tuple_get<0>(decal_atlas).size()) {
		ERR_PRINT("Decal Atlas: " + itos(tuple_get<0>(decal_atlas).size()) +
				  " textures were not removed from the atlas.");
	}

	if (tuple_get<1>(decal_atlas).is_valid()) {
		RD::free_rid(tuple_get<1>(decal_atlas));
	}

	if (tuple_get<0>(area_light_atlas).size()) {
		ERR_PRINT("Area Light Atlas: " + itos(tuple_get<0>(area_light_atlas).size()) +
				  " textures were not removed from the atlas.");
	}

	if (tuple_get<1>(area_light_atlas).is_valid()) {
		RD::free_rid(tuple_get<1>(area_light_atlas));
	}

	// def textures
	for (int i = 0; i < DEFAULT_RD_TEXTURE_MAX; i++) {
		if (default_rd_textures[i].is_valid()) {
			RD::free_rid(default_rd_textures[i]);
		}
	}
}

void RendererRD::TextureStorage::_tex_blit_shader_initialize()
{
	{
		Vector<String> tex_blit_modes;
		tex_blit_modes.push_back("");											  // Only 1 Output
		tex_blit_modes.push_back("\n#define USE_OUTPUT1\n");					  // 2 Outputs
		tex_blit_modes.push_back("\n#define USE_OUTPUT1\n#define USE_OUTPUT2\n"); // 3 Outputs
		tex_blit_modes.push_back(
			"\n#define USE_OUTPUT1\n#define USE_OUTPUT2\n#define USE_OUTPUT3\n"); // 4 Outputs
		String global_defines;
		global_defines +=
			"\n#define SAMPLERS_BINDING_FIRST_INDEX " + itos(SAMPLERS_BINDING_FIRST_INDEX) + "\n";
		global_defines +=
			"#define MAX_GLOBAL_SHADER_UNIFORMS 256\n"; // TODO: this is arbitrary for now
		tex_blit_shader.initialize(tex_blit_modes, global_defines);
	}
	MaterialStorage::shader_set_data_request_function(
		MaterialStorage::SHADER_TYPE_TEXTURE_BLIT, MaterialStorage::_create_tex_blit_shader_funcs);
	MaterialStorage::material_set_data_request_function(MaterialStorage::SHADER_TYPE_TEXTURE_BLIT,
		MaterialStorage::_create_tex_blit_material_funcs);

	{
		// Setup TextureBlit compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		tuple_get<0>(actions)["TIME"] = "data.time";
		tuple_get<0>(actions)["PI"] = String::num(Math::PI);
		tuple_get<0>(actions)["TAU"] = String::num(Math::TAU);
		tuple_get<0>(actions)["E"] = String::num(Math::E);

		tuple_get<0>(actions)["FRAGCOORD"] = "gl_FragCoord";

		tuple_get<0>(actions)["UV"] = "uv";
		tuple_get<0>(actions)["MODULATE"] = "data.modulate";

		tuple_get<0>(actions)["COLOR0"] = "color0";
		tuple_get<0>(actions)["COLOR1"] = "color1";
		tuple_get<0>(actions)["COLOR2"] = "color2";
		tuple_get<0>(actions)["COLOR3"] = "color3";

		tuple_get<8>(actions) = "material.";
		tuple_get<6>(actions) = 1;
		tuple_get<7>(actions) = 1;

		tex_blit_shader_compiler.initialize(actions);
	}

	{
		// default material and shader for Texture Blit shader
		tex_blit_shader_default_shader = MaterialStorage::shader_allocate();
		MaterialStorage::shader_initialize(tex_blit_shader_default_shader);
		MaterialStorage::shader_set_code(tex_blit_shader_default_shader, R"(
// Default Texture Blit shader.

shader_type texture_blit;
render_mode blend_mix;

uniform sampler2D source_texture0 : hint_blit_source0;
uniform sampler2D source_texture1 : hint_blit_source1;
uniform sampler2D source_texture2 : hint_blit_source2;
uniform sampler2D source_texture3 : hint_blit_source3;

void blit() {
	// Copies from each whole source texture to a rect on each output texture.
	COLOR0 = texture(source_texture0, UV) * MODULATE;
	COLOR1 = texture(source_texture1, UV) * MODULATE;
	COLOR2 = texture(source_texture2, UV) * MODULATE;
	COLOR3 = texture(source_texture3, UV) * MODULATE;
}
)");
		tex_blit_shader_default_material = MaterialStorage::material_allocate();
		MaterialStorage::material_initialize(tex_blit_shader_default_material);
		MaterialStorage::material_set_shader(
			tex_blit_shader_default_material, tex_blit_shader_default_shader);
	}

	tex_blit_shader_initialized = true;
}

void RendererRD::TextureStorage::_tex_blit_shader_free()
{
	if (tex_blit_shader_initialized) {
		print_verbose("Freeing Default Tex_Blit Shader");
		MaterialStorage::material_free(tex_blit_shader_default_material);
		MaterialStorage::shader_free(tex_blit_shader_default_shader);
	}
}

bool RendererRD::TextureStorage::free(RID p_rid)
{
	if (owns_texture(p_rid)) {
		texture_free(p_rid);
		return true;
	}
	else if (owns_canvas_texture(p_rid)) {
		canvas_texture_free(p_rid);
		return true;
	}
	else if (owns_decal(p_rid)) {
		decal_free(p_rid);
		return true;
	}
	else if (owns_decal_instance(p_rid)) {
		decal_instance_free(p_rid);
		return true;
	}
	else if (owns_render_target(p_rid)) {
		render_target_free(p_rid);
		return true;
	}

	return false;
}

RID RendererRD::TextureStorage::canvas_texture_allocate()
{
	return canvas_texture_owner.allocate_rid();
}

void RendererRD::TextureStorage::canvas_texture_initialize(RID p_rid)
{
	canvas_texture_owner.initialize_rid(p_rid);
}

void RendererRD::TextureStorage::canvas_texture_free(RID p_rid)
{
	canvas_texture_owner.free(p_rid);
}

void RendererRD::TextureStorage::canvas_texture_set_channel(
	RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture)
{
	CanvasTexture* ct = canvas_texture_owner.get_or_null(p_canvas_texture);
	ERR_FAIL_NULL(ct);

	switch (p_channel) {
	case RSE::CANVAS_TEXTURE_CHANNEL_DIFFUSE: {
		ct->diffuse = p_texture;
	} break;
	case RSE::CANVAS_TEXTURE_CHANNEL_NORMAL: {
		ct->normal_map = p_texture;
	} break;
	case RSE::CANVAS_TEXTURE_CHANNEL_SPECULAR: {
		ct->specular = p_texture;
	} break;
	}
	ct->clear_cache();
}

void RendererRD::TextureStorage::canvas_texture_set_shading_parameters(
	RID p_canvas_texture, const Color& p_specular_color, float p_shininess)
{
	CanvasTexture* ct = canvas_texture_owner.get_or_null(p_canvas_texture);
	ERR_FAIL_NULL(ct);

	ct->specular_color.r = p_specular_color.r;
	ct->specular_color.g = p_specular_color.g;
	ct->specular_color.b = p_specular_color.b;
	ct->specular_color.a = p_shininess;
}

void RendererRD::TextureStorage::canvas_texture_set_texture_filter(
	RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter)
{
	CanvasTexture* ct = canvas_texture_owner.get_or_null(p_canvas_texture);
	ERR_FAIL_NULL(ct);

	ct->texture_filter = p_filter;
}

void RendererRD::TextureStorage::canvas_texture_set_texture_repeat(
	RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat)
{
	CanvasTexture* ct = canvas_texture_owner.get_or_null(p_canvas_texture);
	ERR_FAIL_NULL(ct);

	ct->texture_repeat = p_repeat;
}

RendererRD::TextureStorage::CanvasTextureInfo RendererRD::TextureStorage::canvas_texture_get_info(
	RID p_texture, RSE::CanvasItemTextureFilter p_base_filter,
	RSE::CanvasItemTextureRepeat p_base_repeat, bool p_use_srgb, bool p_texture_is_data)
{
	CanvasTexture* ct = nullptr;
	Texture* t = get_texture(p_texture);

	if (t) {
		// regular texture
		if (!t->canvas_texture) {
			t->canvas_texture = memnew(CanvasTexture);
			t->canvas_texture->diffuse = p_texture;
		}

		ct = t->canvas_texture;
		if (t->render_target) {
			t->render_target->was_used = true;
		}
	}
	else {
		ct = canvas_texture_owner.get_or_null(p_texture);
	}

	if (!ct) {
		return CanvasTextureInfo(); // invalid texture RID
	}

	RSE::CanvasItemTextureFilter filter =
		ct->texture_filter != RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT ? ct->texture_filter
																	  : p_base_filter;
	ERR_FAIL_COND_V(filter == RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT, CanvasTextureInfo());

	RSE::CanvasItemTextureRepeat repeat =
		ct->texture_repeat != RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT ? ct->texture_repeat
																	  : p_base_repeat;
	ERR_FAIL_COND_V(repeat == RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT, CanvasTextureInfo());

	CanvasTextureCache& ctc = ct->info_cache[int(p_use_srgb)];
	if (!RD::texture_is_valid(ctc[0]) || !RD::texture_is_valid(ctc[1]) ||
		!RD::texture_is_valid(ctc[2])) {
		{ // diffuse
			t = get_texture(ct->diffuse);
			if (!t) {
				ctc[0] = texture_rd_get_default(DEFAULT_RD_TEXTURE_WHITE);
				ct->size_cache = Size2i(1, 1);
			}
			else {
				ctc[0] = t->rd_texture_srgb.is_valid() && p_use_srgb && !p_texture_is_data
								  ? t->rd_texture_srgb
								  : t->rd_texture;
				ct->size_cache = Size2i(t->width_2d, t->height_2d);
				if (t->render_target) {
					t->render_target->was_used = true;
				}
			}
		}
		{ // normal
			t = get_texture(ct->normal_map);
			if (!t) {
				ctc[1] = texture_rd_get_default(DEFAULT_RD_TEXTURE_NORMAL);
				ct->use_normal_cache = false;
			}
			else {
				ctc[1] = t->rd_texture;
				ct->use_normal_cache = true;
				if (t->render_target) {
					t->render_target->was_used = true;
				}
			}
		}
		{ // specular
			t = get_texture(ct->specular);
			if (!t) {
				ctc[2] = texture_rd_get_default(DEFAULT_RD_TEXTURE_WHITE);
				ct->use_specular_cache = false;
			}
			else {
				ctc[2] = t->rd_texture;
				ct->use_specular_cache = true;
				if (t->render_target) {
					t->render_target->was_used = true;
				}
			}
		}
	}

	CanvasTextureInfo res;
	tuple_get<0>(res) = ctc[0];
	tuple_get<1>(res) = ctc[1];
	tuple_get<2>(res) = ctc[2];
	tuple_get<3>(res) = MaterialStorage::sampler_rd_get_default(filter, repeat);
	tuple_get<4>(res) = ct->size_cache;
	tuple_get<5>(res) = ct->specular_color;
	tuple_get<7>(res) = ct->use_normal_cache;
	tuple_get<8>(res) = ct->use_specular_cache;

	return res;
}

void RendererRD::TextureStorage::canvas_texture_set_invalidation_callback(
	RID p_canvas_texture, InvalidationCallback p_callback, void* p_userdata)
{
	CanvasTexture* ct = canvas_texture_owner.get_or_null(p_canvas_texture);
	if (!ct) {
		return;
	}

	ct->invalidated_callback = p_callback;
	ct->invalidated_callback_userdata = p_userdata;
}

RID RendererRD::TextureStorage::texture_allocate() { return texture_owner.allocate_rid(); }

void RendererRD::TextureStorage::texture_free(RID p_texture)
{
	Texture* t = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(t);
	ERR_FAIL_COND(t->is_render_target);

	t->cleanup();

	if (t->is_proxy && t->proxy_to.is_valid()) {
		Texture* proxy_to = texture_owner.get_or_null(t->proxy_to);
		if (proxy_to) {
			proxy_to->proxies.erase(p_texture);
		}
	}

	decal_atlas_remove_texture(p_texture);
	area_light_atlas_remove_texture(p_texture);

	for (int i = 0; i < t->proxies.size(); i++) {
		Texture* p = texture_owner.get_or_null(t->proxies[i]);
		ERR_CONTINUE(!p);
		p->proxy_to = RID();
		p->rd_texture = RID();
		p->rd_texture_srgb = RID();
	}

	texture_owner.free(p_texture);
}

void RendererRD::TextureStorage::texture_external_initialize(
	RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
{
}

void RendererRD::TextureStorage::texture_proxy_initialize(RID p_texture, RID p_base)
{
	Texture* tex = texture_owner.get_or_null(p_base);
	ERR_FAIL_NULL(tex);
	Texture proxy_tex = *tex;

	proxy_tex.rd_view.format_override = tex->rd_format;
	proxy_tex.rd_texture = RD::texture_create_shared(proxy_tex.rd_view, tex->rd_texture);
	if (proxy_tex.rd_texture_srgb.is_valid()) {
		proxy_tex.rd_view.format_override = tex->rd_format_srgb;
		proxy_tex.rd_texture_srgb = RD::texture_create_shared(proxy_tex.rd_view, tex->rd_texture);
	}
	proxy_tex.proxy_to = p_base;
	proxy_tex.is_render_target = false;
	proxy_tex.is_proxy = true;
	proxy_tex.proxies.clear();

	texture_owner.initialize_rid(p_texture, proxy_tex);

	tex->proxies.push_back(p_texture);
}

// Note: We make some big assumptions about format and usage. If developers need more control,
// they should use RD::texture_create_from_extension() instead.
RID RendererRD::TextureStorage::texture_create_from_native_handle(RSE::TextureType p_type,
	Image::Format p_format, uint64_t p_native_handle, int p_width, int p_height, int p_depth,
	int p_layers, RSE::TextureLayeredType p_layered_type)
{
	RDC::TextureType type;
	switch (p_type) {
	case RSE::TEXTURE_TYPE_2D:
		type = RDC::TEXTURE_TYPE_2D;
		break;

	case RSE::TEXTURE_TYPE_3D:
		type = RDC::TEXTURE_TYPE_3D;
		break;

	case RSE::TEXTURE_TYPE_LAYERED:
		if (p_layered_type == RSE::TEXTURE_LAYERED_2D_ARRAY) {
			type = RDC::TEXTURE_TYPE_2D_ARRAY;
		}
		else if (p_layered_type == RSE::TEXTURE_LAYERED_CUBEMAP) {
			type = RDC::TEXTURE_TYPE_CUBE;
		}
		else if (p_layered_type == RSE::TEXTURE_LAYERED_CUBEMAP_ARRAY) {
			type = RDC::TEXTURE_TYPE_CUBE_ARRAY;
		}
		else {
			// Arbitrary fallback.
			type = RDC::TEXTURE_TYPE_2D_ARRAY;
		}
		break;

	default:
		// Arbitrary fallback.
		type = RDC::TEXTURE_TYPE_2D;
	}

	// Only a rough conversion - see note above.
	RDC::DataFormat format;
	switch (p_format) {
	case Image::FORMAT_L8:
	case Image::FORMAT_R8:
		format = RDC::DATA_FORMAT_R8_UNORM;
		break;

	case Image::FORMAT_LA8:
	case Image::FORMAT_RG8:
		format = RDC::DATA_FORMAT_R8G8_UNORM;
		break;

	case Image::FORMAT_RGB8:
		format = RDC::DATA_FORMAT_R8G8B8_UNORM;
		break;

	case Image::FORMAT_RGBA8:
		format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		break;

	case Image::FORMAT_RGBA4444:
		format = RDC::DATA_FORMAT_B4G4R4A4_UNORM_PACK16;
		break;

	case Image::FORMAT_RGB565:
		format = RDC::DATA_FORMAT_B5G6R5_UNORM_PACK16;
		break;

	case Image::FORMAT_RF:
		format = RDC::DATA_FORMAT_R32_SFLOAT;
		break;

	case Image::FORMAT_RGF:
		format = RDC::DATA_FORMAT_R32G32_SFLOAT;
		break;

	case Image::FORMAT_RGBF:
		format = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
		break;

	case Image::FORMAT_RGBAF:
		format = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
		break;

	case Image::FORMAT_RH:
		format = RDC::DATA_FORMAT_R16_SFLOAT;
		break;

	case Image::FORMAT_RGH:
		format = RDC::DATA_FORMAT_R16G16_SFLOAT;
		break;

	case Image::FORMAT_RGBH:
		format = RDC::DATA_FORMAT_R16G16B16_SFLOAT;
		break;

	case Image::FORMAT_RGBAH:
		format = RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
		break;

	case Image::FORMAT_RGBE9995:
		format = RDC::DATA_FORMAT_E5B9G9R9_UFLOAT_PACK32;
		break;

	case Image::FORMAT_DXT1:
		format = RDC::DATA_FORMAT_BC1_RGB_UNORM_BLOCK;
		break;

	case Image::FORMAT_DXT3:
		format = RDC::DATA_FORMAT_BC2_UNORM_BLOCK;
		break;

	case Image::FORMAT_DXT5:
		format = RDC::DATA_FORMAT_BC3_UNORM_BLOCK;
		break;

	case Image::FORMAT_RGTC_R:
		format = RDC::DATA_FORMAT_BC4_UNORM_BLOCK;
		break;

	case Image::FORMAT_RGTC_RG:
		format = RDC::DATA_FORMAT_BC5_UNORM_BLOCK;
		break;

	case Image::FORMAT_BPTC_RGBA:
		format = RDC::DATA_FORMAT_BC7_UNORM_BLOCK;
		break;

	case Image::FORMAT_BPTC_RGBF:
		format = RDC::DATA_FORMAT_BC6H_SFLOAT_BLOCK;
		break;

	case Image::FORMAT_BPTC_RGBFU:
		format = RDC::DATA_FORMAT_BC6H_UFLOAT_BLOCK;
		break;

	case Image::FORMAT_ETC:
		format = RDC::DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_R11:
		format = RDC::DATA_FORMAT_EAC_R11_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_R11S:
		format = RDC::DATA_FORMAT_EAC_R11_SNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RG11:
		format = RDC::DATA_FORMAT_EAC_R11G11_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RG11S:
		format = RDC::DATA_FORMAT_EAC_R11G11_SNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RGB8:
		format = RDC::DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RGBA8:
		format = RDC::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RGB8A1:
		format = RDC::DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK;
		break;

	case Image::FORMAT_ETC2_RA_AS_RG:
		format = RDC::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK;
		break;

	case Image::FORMAT_DXT5_RA_AS_RG:
		format = RDC::DATA_FORMAT_BC3_UNORM_BLOCK;
		break;

	case Image::FORMAT_ASTC_4x4:
		format = RDC::DATA_FORMAT_ASTC_4x4_UNORM_BLOCK;
		break;

	case Image::FORMAT_ASTC_4x4_HDR:
		format = RDC::DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK;
		break;

	case Image::FORMAT_ASTC_6x6:
		format = RDC::DATA_FORMAT_ASTC_6x6_UNORM_BLOCK;
		break;

	case Image::FORMAT_ASTC_6x6_HDR:
		format = RDC::DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK;
		break;

	case Image::FORMAT_ASTC_8x8:
		format = RDC::DATA_FORMAT_ASTC_8x8_UNORM_BLOCK;
		break;

	case Image::FORMAT_ASTC_8x8_HDR:
		format = RDC::DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK;
		break;

	default:
		// Arbitrary fallback.
		format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	}

	// Assumed to be a color attachment - see note above.
	uint64_t usage_flags =
		RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;

	RID rd_texture = RD::texture_create_from_extension(type, format, RDC::TEXTURE_SAMPLES_1,
		usage_flags, p_native_handle, p_width, p_height, p_depth, p_layers, 1);

	RID texture = texture_allocate();
	texture_rd_initialize(texture, rd_texture, p_layered_type);

	return texture;
}

void RendererRD::TextureStorage::texture_external_update(
	RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
{
}

void RendererRD::TextureStorage::texture_proxy_update(RID p_texture, RID p_proxy_to)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);
	ERR_FAIL_COND(!tex->is_proxy);
	Texture* proxy_to = texture_owner.get_or_null(p_proxy_to);
	ERR_FAIL_NULL(proxy_to);
	ERR_FAIL_COND(proxy_to->is_proxy);

	if (tex->proxy_to.is_valid()) {
		// unlink proxy
		if (RD::texture_is_valid(tex->rd_texture)) {
			RD::free_rid(tex->rd_texture);
			tex->rd_texture = RID();
		}
		if (RD::texture_is_valid(tex->rd_texture_srgb)) {
			RD::free_rid(tex->rd_texture_srgb);
			tex->rd_texture_srgb = RID();
		}
		Texture* prev_tex = texture_owner.get_or_null(tex->proxy_to);
		ERR_FAIL_NULL(prev_tex);
		prev_tex->proxies.erase(p_texture);
	}

	// Copy canvas_texture so it doesn't leak.
	CanvasTexture* canvas_texture = tex->canvas_texture;

	*tex = *proxy_to;

	tex->proxy_to = p_proxy_to;
	tex->is_render_target = false;
	tex->is_proxy = true;
	tex->proxies.clear();
	proxy_to->proxies.push_back(p_texture);
	tex->canvas_texture = canvas_texture;

	tex->rd_view.format_override = tex->rd_format;
	tex->rd_texture = RD::texture_create_shared(tex->rd_view, proxy_to->rd_texture);
	if (tex->rd_texture_srgb.is_valid()) {
		tex->rd_view.format_override = tex->rd_format_srgb;
		tex->rd_texture_srgb = RD::texture_create_shared(tex->rd_view, proxy_to->rd_texture);
	}
}

// these two APIs can be used together or in combination with the others.
void RendererRD::TextureStorage::texture_2d_placeholder_initialize(RID p_texture)
{
	texture_2d_initialize(p_texture, texture_2d_placeholder);
}

void RendererRD::TextureStorage::texture_2d_layered_placeholder_initialize(
	RID p_texture, RSE::TextureLayeredType p_layered_type)
{
	if (p_layered_type == RSE::TEXTURE_LAYERED_2D_ARRAY) {
		texture_2d_layered_initialize(p_texture, texture_2d_array_placeholder, p_layered_type);
	}
	else {
		texture_2d_layered_initialize(p_texture, cubemap_placeholder, p_layered_type);
	}
}

void RendererRD::TextureStorage::texture_3d_placeholder_initialize(RID p_texture)
{
	texture_3d_initialize(p_texture, Image::FORMAT_RGBA8, 4, 4, 4, false, texture_3d_placeholder);
}

Ref<Image> RendererRD::TextureStorage::texture_2d_get(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Ref<Image>());

#ifdef TOOLS_ENABLED
	if (tex->image_cache_2d.is_valid() && !tex->is_render_target) {
		return tex->image_cache_2d;
	}
#endif
	Vector<uint8_t> data = RD::texture_get_data(tex->rd_texture, 0);
	ERR_FAIL_COND_V(data.is_empty(), Ref<Image>());
	Ref<Image> image;

	// Expand RGB10_A2 into RGBAH.
	if (tex->rd_format == RDC::DATA_FORMAT_A2B10G10R10_UNORM_PACK32) {
		Vector<uint8_t> new_data;
		new_data.resize(data.size() * 2);
		uint16_t* ndp = (uint16_t*)new_data.ptr();

		uint32_t* ptr = (uint32_t*)data.ptr();
		uint32_t num_pixels = data.size() / 4;

		for (uint32_t ofs = 0; ofs < num_pixels; ofs++) {
			uint32_t px = ptr[ofs];
			uint32_t r = (px & 0x3FF);
			uint32_t g = ((px >> 10) & 0x3FF);
			uint32_t b = ((px >> 20) & 0x3FF);
			uint32_t a = ((px >> 30) & 0x3);

			ndp[ofs * 4 + 0] = Math::make_half_float(float(r) / 1023.0);
			ndp[ofs * 4 + 1] = Math::make_half_float(float(g) / 1023.0);
			ndp[ofs * 4 + 2] = Math::make_half_float(float(b) / 1023.0);
			ndp[ofs * 4 + 3] = Math::make_half_float(float(a) / 3.0);
		}
		image = Image::create_from_data(
			tex->width, tex->height, tex->mipmaps > 1, tex->validated_format, new_data);
	}
	else {
		image = Image::create_from_data(
			tex->width, tex->height, tex->mipmaps > 1, tex->validated_format, data);
	}

	if (image->is_empty()) {
		const String& path_str =
			tex->path.is_empty() ? "with no path" : vformat("with path '%s'", tex->path);
		ERR_FAIL_V_MSG(Ref<Image>(), vformat("Texture %s has no data.", path_str));
	}

	if (tex->format != tex->validated_format) {
		image->convert(tex->format);
	}

#ifdef TOOLS_ENABLED
	if (Engine::is_editor_hint() && !tex->is_render_target) {
		tex->image_cache_2d = image;
	}
#endif

	return image;
}

Ref<Image> RendererRD::TextureStorage::texture_2d_layer_get(RID p_texture, int p_layer)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Ref<Image>());

	Vector<uint8_t> data = RD::texture_get_data(tex->rd_texture, p_layer);
	ERR_FAIL_COND_V(data.is_empty(), Ref<Image>());
	Ref<Image> image = Image::create_from_data(
		tex->width, tex->height, tex->mipmaps > 1, tex->validated_format, data);
	if (image->is_empty()) {
		const String& path_str =
			tex->path.is_empty() ? "with no path" : vformat("with path '%s'", tex->path);
		ERR_FAIL_V_MSG(Ref<Image>(), vformat("Texture %s has no data.", path_str));
	}
	if (tex->format != tex->validated_format) {
		image->convert(tex->format);
	}

	return image;
}

Vector<Ref<Image>> RendererRD::TextureStorage::texture_3d_get(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Vector<Ref<Image>>());
	ERR_FAIL_COND_V(tex->type != TextureStorage::TYPE_3D, Vector<Ref<Image>>());

	Vector<uint8_t> all_data = RD::texture_get_data(tex->rd_texture, 0);

	ERR_FAIL_COND_V(all_data.size() != (int)tex->buffer_size_3d, Vector<Ref<Image>>());

	Vector<Ref<Image>> ret;

	for (int i = 0; i < tex->buffer_slices_3d.size(); i++) {
		const Texture::BufferSlice3D& bs = tex->buffer_slices_3d[i];
		ERR_FAIL_COND_V(bs.first.first >= (uint32_t)all_data.size(), Vector<Ref<Image>>());
		ERR_FAIL_COND_V(
			bs.first.first + bs.first.second > (uint32_t)all_data.size(), Vector<Ref<Image>>());
		Vector<uint8_t> sub_region = all_data.slice(bs.first.first, bs.first.first + bs.first.second);

		Ref<Image> img = Image::create_from_data(
			bs.second.width, bs.second.height, false, tex->validated_format, sub_region);
		ERR_FAIL_COND_V(img->is_empty(), Vector<Ref<Image>>());
		if (img->is_empty()) {
			const String& path_str =
				tex->path.is_empty() ? "with no path" : vformat("with path '%s'", tex->path);
			ERR_FAIL_V_MSG(Vector<Ref<Image>>(), vformat("Texture %s has no data.", path_str));
		}
		if (tex->format != tex->validated_format) {
			img->convert(tex->format);
		}

		ret.push_back(img);
	}

	return ret;
}

RID RendererRD::TextureStorage::texture_drawable_get_default_material()
{
	// Return a material with a default Texture_Blit shader for DrawableTexture2D to use
	return tex_blit_shader_default_material;
}

void RendererRD::TextureStorage::texture_replace(RID p_texture, RID p_by_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);
	ERR_FAIL_COND(tex->proxy_to.is_valid()); // can't replace proxy
	Texture* by_tex = texture_owner.get_or_null(p_by_texture);
	ERR_FAIL_NULL(by_tex);
	ERR_FAIL_COND(by_tex->proxy_to.is_valid()); // can't replace proxy

	if (tex == by_tex) {
		return;
	}

	if (tex->rd_texture_srgb.is_valid()) {
		RD::free_rid(tex->rd_texture_srgb);
	}
	RD::free_rid(tex->rd_texture);

	if (tex->canvas_texture) {
		memdelete(tex->canvas_texture);
		tex->canvas_texture = nullptr;
	}

	Vector<RID> proxies_to_update = tex->proxies;
	Vector<RID> proxies_to_redirect = by_tex->proxies;

	*tex = *by_tex;

	tex->proxies = proxies_to_update; // restore proxies, so they can be updated

	if (tex->canvas_texture) {
		tex->canvas_texture->diffuse = p_texture; // update
	}

	for (int i = 0; i < proxies_to_update.size(); i++) {
		texture_proxy_update(proxies_to_update[i], p_texture);
	}
	for (int i = 0; i < proxies_to_redirect.size(); i++) {
		texture_proxy_update(proxies_to_redirect[i], p_texture);
	}
	// delete last, so proxies can be updated
	texture_owner.free(p_by_texture);

	decal_atlas_mark_dirty_on_texture(p_texture);
	area_light_atlas_mark_dirty_on_texture(p_texture);
}

void RendererRD::TextureStorage::texture_set_size_override(RID p_texture, int p_width, int p_height)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);
	ERR_FAIL_COND(tex->type != TextureStorage::TYPE_2D);

	tex->width_2d = p_width;
	tex->height_2d = p_height;
}

void RendererRD::TextureStorage::texture_set_path(RID p_texture, const String& p_path)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);

	tex->path = p_path;
}

String RendererRD::TextureStorage::texture_get_path(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, String());

	return tex->path;
}

Image::Format RendererRD::TextureStorage::texture_get_format(RID p_texture)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, Image::FORMAT_MAX);

	return tex->format;
}

void RendererRD::TextureStorage::texture_set_detect_3d_callback(
	RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);

	tex->detect_3d_callback_ud = p_userdata;
	tex->detect_3d_callback = p_callback;
}

void RendererRD::TextureStorage::texture_set_detect_normal_callback(
	RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);

	tex->detect_normal_callback_ud = p_userdata;
	tex->detect_normal_callback = p_callback;
}

void RendererRD::TextureStorage::texture_set_detect_roughness_callback(RID p_texture,
	RenderingServerTypes::TextureDetectRoughnessCallback p_callback, void* p_userdata)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL(tex);

	tex->detect_roughness_callback_ud = p_userdata;
	tex->detect_roughness_callback = p_callback;
}

void RendererRD::TextureStorage::texture_debug_usage(
	List<RenderingServerTypes::TextureInfo>* r_info)
{
	for (const RID& rid : texture_owner.get_owned_list()) {
		Texture* t = texture_owner.get_or_null(rid);
		if (!t) {
			continue;
		}
		RenderingServerTypes::TextureInfo tinfo;
		tuple_get<6>(tinfo) = t->path;
		tuple_get<4>(tinfo) = t->format;
		tuple_get<1>(tinfo) = t->width;
		tuple_get<2>(tinfo) = t->height;
		tuple_get<5>(tinfo) = Image::get_image_data_size(t->width, t->height, t->format, t->mipmaps > 1);
		tuple_get<7>(tinfo) = static_cast<RSE::TextureType>(t->type);

		switch (t->type) {
		case TextureType::TYPE_3D:
			tuple_get<3>(tinfo) = t->depth;
			tuple_get<5>(tinfo) *= t->depth;
			break;

		case TextureType::TYPE_LAYERED:
			tuple_get<3>(tinfo) = t->layers;
			tuple_get<5>(tinfo) *= t->layers;
			break;

		default:
			tuple_get<3>(tinfo) = 0;
			break;
		}

		r_info->push_back(tinfo);
	}
}

void RendererRD::TextureStorage::texture_set_force_redraw_if_visible(RID p_texture, bool p_enable)
{
}

Size2 RendererRD::TextureStorage::texture_size_with_proxy(RID p_proxy)
{
	return texture_2d_get_size(p_proxy);
}

void RendererRD::TextureStorage::texture_rd_initialize(
	RID p_texture, const RID& p_rd_texture, const RSE::TextureLayeredType p_layer_type)
{
	ERR_FAIL_COND(!RD::texture_is_valid(p_rd_texture));

	// TODO : investigate if we can support this, will need to be able to obtain the order and
	// obtain the slice info
	ERR_FAIL_COND_MSG(RD::texture_is_shared(p_rd_texture),
		"Please create the texture object using the original texture");

	RDC::TextureFormat tf = RD::texture_get_format(p_rd_texture);
	ERR_FAIL_COND(!(tf.usage_bits & RDC::TEXTURE_USAGE_SAMPLING_BIT));

	TextureFromRDFormat imfmt = make_texture_from_rd_format();
	_texture_format_from_rd(tf.format, imfmt);
	ERR_FAIL_COND(tuple_get<2>(imfmt) == Image::FORMAT_MAX);

	Texture texture;

	switch (tf.texture_type) {
	case RDC::TEXTURE_TYPE_2D: {
		ERR_FAIL_COND(tf.array_layers != 1);
		texture.type = RendererRD::TextureStorage::TYPE_2D;
	} break;
	case RDC::TEXTURE_TYPE_2D_ARRAY:
	case RDC::TEXTURE_TYPE_CUBE:
	case RDC::TEXTURE_TYPE_CUBE_ARRAY: {
		// RenderingDevice doesn't distinguish between Array textures and Cube textures
		// this condition covers TextureArrays, TextureCube, and TextureCubeArray.
		ERR_FAIL_COND(tf.array_layers == 1);
		texture.type = RendererRD::TextureStorage::TYPE_LAYERED;
		texture.layered_type = p_layer_type;
	} break;
	case RDC::TEXTURE_TYPE_3D: {
		ERR_FAIL_COND(tf.array_layers != 1);
		texture.type = RendererRD::TextureStorage::TYPE_3D;
	} break;
	default: {
		ERR_FAIL_MSG("This RD texture can't be used as a render texture");
	} break;
	}

	texture.width = tf.width;
	texture.height = tf.height;
	texture.depth = tf.depth;
	texture.layers = tf.array_layers;
	texture.mipmaps = tf.mipmaps;
	texture.format = tuple_get<2>(imfmt);
	texture.validated_format = texture.format; // ??

	RD::TextureView rd_view;
	rd_view.format_override = tuple_get<0>(imfmt) == tf.format ? RDC::DATA_FORMAT_MAX : tuple_get<0>(imfmt);
	rd_view.swizzle_r = tuple_get<3>(imfmt);
	rd_view.swizzle_g = tuple_get<4>(imfmt);
	rd_view.swizzle_b = tuple_get<5>(imfmt);
	rd_view.swizzle_a = tuple_get<6>(imfmt);

	texture.rd_type = tf.texture_type;
	texture.rd_format = tuple_get<0>(imfmt);
	texture.rd_format_srgb = tuple_get<1>(imfmt);
	texture.rd_view = rd_view;

	if (tuple_get<1>(imfmt) != RDC::DATA_FORMAT_MAX) {
		// Allow creating a shared sRGB texture even if users didn't explicitly add them.
		RD::_texture_ensure_shareable_format(p_rd_texture, texture.rd_format);
		RD::_texture_ensure_shareable_format(p_rd_texture, texture.rd_format_srgb);
	}

	// We create a shared texture here even if our view matches, so we don't obtain ownership.
	texture.rd_texture = RD::texture_create_shared(rd_view, p_rd_texture);
	if (tuple_get<1>(imfmt) != RDC::DATA_FORMAT_MAX) {
		// The texture supports sRGB override, create it for 3D usage.
		rd_view.format_override =
			tuple_get<1>(imfmt) == tf.format ? RDC::DATA_FORMAT_MAX : tuple_get<1>(imfmt);
		texture.rd_format_srgb = tuple_get<1>(imfmt);
		texture.rd_texture_srgb = RD::texture_create_shared(rd_view, p_rd_texture);
	}

	// TODO figure out what to do with slices

	texture.width_2d = texture.width;
	texture.height_2d = texture.height;
	texture.is_render_target = false;
	texture.is_proxy = false;

	texture_owner.initialize_rid(p_texture, texture);
}

RID RendererRD::TextureStorage::texture_get_rd_texture(RID p_texture, bool p_srgb)
{
	if (p_texture.is_null()) {
		return RID();
	}

	Texture* tex = texture_owner.get_or_null(p_texture);
	if (!tex) {
		return RID();
	}

	return (p_srgb && tex->rd_texture_srgb.is_valid()) ? tex->rd_texture_srgb : tex->rd_texture;
}

uint64_t RendererRD::TextureStorage::texture_get_native_handle(RID p_texture, bool p_srgb)
{
	Texture* tex = texture_owner.get_or_null(p_texture);
	ERR_FAIL_NULL_V(tex, 0);

	if (p_srgb && tex->rd_texture_srgb.is_valid()) {
		return RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, tex->rd_texture_srgb);
	}
	else {
		return RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, tex->rd_texture);
	}
}

void RendererRD::TextureStorage::_texture_format_from_rd(
	RDC::DataFormat p_rd_format, TextureFromRDFormat& r_format)
{
	switch (p_rd_format) {
	case RDC::DATA_FORMAT_R8_UNORM: {
		tuple_get<2>(r_format) = Image::FORMAT_L8;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R8_UNORM;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // luminance
	case RDC::DATA_FORMAT_R8G8_UNORM: {
		tuple_get<2>(r_format) = Image::FORMAT_LA8;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R8G8_UNORM;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_G;
	} break; // luminance-alpha
	/* already maps to L8/LA8
	case RD::DATA_FORMAT_R8_UNORM: {
		tuple_get<2>(r_format) = Image::FORMAT_R8;
		tuple_get<0>(r_format) = RD::DATA_FORMAT_R8_UNORM;
		tuple_get<3>(r_format) = RD::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RD::TEXTURE_SWIZZLE_ZERO;
		tuple_get<5>(r_format) = RD::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RD::TEXTURE_SWIZZLE_ONE;
	} break;
	case RD::DATA_FORMAT_R8G8_UNORM: {
		tuple_get<2>(r_format) = Image::FORMAT_RG8;
		tuple_get<0>(r_format) = RD::DATA_FORMAT_R8G8_UNORM;
		tuple_get<3>(r_format) = RD::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RD::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RD::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RD::TEXTURE_SWIZZLE_ONE;
	} break;
	*/
	case RDC::DATA_FORMAT_R8G8B8_UNORM:
	case RDC::DATA_FORMAT_R8G8B8_SRGB: {
		tuple_get<2>(r_format) = Image::FORMAT_RGB8;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R8G8B8_UNORM;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_R8G8B8_SRGB;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break;
	case RDC::DATA_FORMAT_R8G8B8A8_UNORM:
	case RDC::DATA_FORMAT_R8G8B8A8_SRGB: {
		tuple_get<2>(r_format) = Image::FORMAT_RGBA8;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_R8G8B8A8_SRGB;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_B8G8R8A8_UNORM:
	case RDC::DATA_FORMAT_B8G8R8A8_SRGB: {
		tuple_get<2>(r_format) = Image::FORMAT_RGBA8;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_B8G8R8A8_UNORM;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_B8G8R8A8_SRGB;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_B4G4R4A4_UNORM_PACK16: {
		tuple_get<2>(r_format) = Image::FORMAT_RGBA4444;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_B4G4R4A4_UNORM_PACK16;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_B; // needs swizzle
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_B5G6R5_UNORM_PACK16: {
		tuple_get<2>(r_format) = Image::FORMAT_RGB565;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_B5G6R5_UNORM_PACK16;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_R32_SFLOAT: {
		tuple_get<2>(r_format) = Image::FORMAT_RF;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R32_SFLOAT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // float
	case RDC::DATA_FORMAT_R32G32_SFLOAT: {
		tuple_get<2>(r_format) = Image::FORMAT_RGF;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R32G32_SFLOAT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R32G32B32_SFLOAT: {
		tuple_get<2>(r_format) = Image::FORMAT_RGBF;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R32G32B32A32_SFLOAT: {
		tuple_get<2>(r_format) = Image::FORMAT_RGBAF;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;

	} break;
	case RDC::DATA_FORMAT_R16_SFLOAT: {
		tuple_get<2>(r_format) = Image::FORMAT_RH;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16_SFLOAT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break; // half float
	case RDC::DATA_FORMAT_R16G16_SFLOAT: {
		tuple_get<2>(r_format) = Image::FORMAT_RGH;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16G16_SFLOAT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break;
	case RDC::DATA_FORMAT_R16G16B16_SFLOAT: {
		tuple_get<2>(r_format) = Image::FORMAT_RGBH;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16_SFLOAT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16G16B16A16_SFLOAT: {
		tuple_get<2>(r_format) = Image::FORMAT_RGBAH;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;

	} break;
	case RDC::DATA_FORMAT_E5B9G9R9_UFLOAT_PACK32: {
		tuple_get<2>(r_format) = Image::FORMAT_RGBE9995;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_E5B9G9R9_UFLOAT_PACK32;
		// TODO: Need to make a function in Image to swap bits for this.
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_IDENTITY;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_IDENTITY;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_IDENTITY;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_IDENTITY;
	} break;
	case RDC::DATA_FORMAT_BC1_RGB_UNORM_BLOCK:
	case RDC::DATA_FORMAT_BC1_RGB_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_DXT1;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_BC1_RGB_UNORM_BLOCK;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_BC1_RGB_SRGB_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break; // s3tc bc1
	case RDC::DATA_FORMAT_BC2_UNORM_BLOCK:
	case RDC::DATA_FORMAT_BC2_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_DXT3;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_BC2_UNORM_BLOCK;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_BC2_SRGB_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;

	} break; // bc2
	case RDC::DATA_FORMAT_BC3_UNORM_BLOCK:
	case RDC::DATA_FORMAT_BC3_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_DXT5;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_BC3_UNORM_BLOCK;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_BC3_SRGB_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break; // bc3
	case RDC::DATA_FORMAT_BC4_UNORM_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_RGTC_R;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_BC4_UNORM_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break;
	case RDC::DATA_FORMAT_BC5_UNORM_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_RGTC_RG;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_BC5_UNORM_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break;
	case RDC::DATA_FORMAT_BC7_UNORM_BLOCK:
	case RDC::DATA_FORMAT_BC7_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_BPTC_RGBA;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_BC7_UNORM_BLOCK;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_BC7_SRGB_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;

	} break; // btpc bc7
	case RDC::DATA_FORMAT_BC6H_SFLOAT_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_BPTC_RGBF;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_BC6H_SFLOAT_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // float bc6h
	case RDC::DATA_FORMAT_BC6H_UFLOAT_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_BPTC_RGBFU;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_BC6H_UFLOAT_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // unsigned float bc6hu
	case RDC::DATA_FORMAT_EAC_R11_UNORM_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ETC2_R11;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_EAC_R11_UNORM_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break; // etc2
	case RDC::DATA_FORMAT_EAC_R11_SNORM_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ETC2_R11S;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_EAC_R11_SNORM_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // signed: {} break; NOT srgb.
	case RDC::DATA_FORMAT_EAC_R11G11_UNORM_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ETC2_RG11;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_EAC_R11G11_UNORM_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_EAC_R11G11_SNORM_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ETC2_RG11S;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_EAC_R11G11_SNORM_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK:
	case RDC::DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ETC2_RGB8;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8_SRGB_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;

	} break;
	case RDC::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
	case RDC::DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ETC2_RGBA8;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK:
	case RDC::DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ETC2_RGB8A1;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8A1_UNORM_BLOCK;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_ETC2_R8G8B8A1_SRGB_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	/* already maps to FORMAT_ETC2_RGBA8
	case RD::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK:
	case RD::DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ETC2_RA_AS_RG;
		tuple_get<0>(r_format) = RD::DATA_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK;
		tuple_get<1>(r_format) = RD::DATA_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK;
		tuple_get<3>(r_format) = RD::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RD::TEXTURE_SWIZZLE_A;
		tuple_get<5>(r_format) = RD::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RD::TEXTURE_SWIZZLE_ONE;
	} break;*/
	/* already maps to FORMAT_DXT5
	case RD::DATA_FORMAT_BC3_UNORM_BLOCK:
	case RD::DATA_FORMAT_BC3_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_DXT5_RA_AS_RG;
		tuple_get<0>(r_format) = RD::DATA_FORMAT_BC3_UNORM_BLOCK;
		tuple_get<1>(r_format) = RD::DATA_FORMAT_BC3_SRGB_BLOCK;
		tuple_get<3>(r_format) = RD::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RD::TEXTURE_SWIZZLE_A;
		tuple_get<5>(r_format) = RD::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RD::TEXTURE_SWIZZLE_ONE;
	} break;
	*/
	case RDC::DATA_FORMAT_ASTC_4x4_UNORM_BLOCK: {
		// Q: Do we do as we do below, just create the sRGB variant?
		tuple_get<2>(r_format) = Image::FORMAT_ASTC_4x4;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ASTC_4x4_UNORM_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ASTC_4x4_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ASTC_4x4;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ASTC_4x4_UNORM_BLOCK;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_ASTC_4x4_SRGB_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;

	} break;
	case RDC::DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ASTC_4x4_HDR;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break; // astc 4x4
	case RDC::DATA_FORMAT_ASTC_6x6_UNORM_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ASTC_6x6;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ASTC_6x6_UNORM_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ASTC_6x6_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ASTC_6x6;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ASTC_6x6_UNORM_BLOCK;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_ASTC_6x6_SRGB_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ASTC_6x6_HDR;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ASTC_6x6_SFLOAT_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break; // astc 8x8
	case RDC::DATA_FORMAT_ASTC_8x8_UNORM_BLOCK: {
		// Q: Do we do as we do below, just create the sRGB variant?
		tuple_get<2>(r_format) = Image::FORMAT_ASTC_8x8;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ASTC_8x8_UNORM_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ASTC_8x8_SRGB_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ASTC_8x8;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ASTC_8x8_UNORM_BLOCK;
		tuple_get<1>(r_format) = RDC::DATA_FORMAT_ASTC_8x8_SRGB_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK: {
		tuple_get<2>(r_format) = Image::FORMAT_ASTC_8x8_HDR;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_ASTC_8x8_SFLOAT_BLOCK;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break; // astc 8x8
	case RDC::DATA_FORMAT_D16_UNORM: {
		tuple_get<2>(r_format) = Image::FORMAT_R16;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_D16_UNORM;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_D32_SFLOAT: {
		tuple_get<2>(r_format) = Image::FORMAT_RF;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_D32_SFLOAT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16_UNORM: {
		tuple_get<2>(r_format) = Image::FORMAT_R16;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16_UNORM;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // unorm16
	case RDC::DATA_FORMAT_R16G16_UNORM: {
		tuple_get<2>(r_format) = Image::FORMAT_RG16;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16G16_UNORM;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16G16B16_UNORM: {
		tuple_get<2>(r_format) = Image::FORMAT_RGB16;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16_UNORM;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16G16B16A16_UNORM: {
		tuple_get<2>(r_format) = Image::FORMAT_RGBA16;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16A16_UNORM;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;
	case RDC::DATA_FORMAT_R16_UINT: {
		tuple_get<2>(r_format) = Image::FORMAT_R16I;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16_UINT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break; // uint16
	case RDC::DATA_FORMAT_R16G16_UINT: {
		tuple_get<2>(r_format) = Image::FORMAT_RG16I;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16G16_UINT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_ZERO;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16G16B16_UINT: {
		tuple_get<2>(r_format) = Image::FORMAT_RGB16I;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16_UINT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_ONE;
	} break;
	case RDC::DATA_FORMAT_R16G16B16A16_UINT: {
		tuple_get<2>(r_format) = Image::FORMAT_RGBA16I;
		tuple_get<0>(r_format) = RDC::DATA_FORMAT_R16G16B16A16_UINT;
		tuple_get<3>(r_format) = RDC::TEXTURE_SWIZZLE_R;
		tuple_get<4>(r_format) = RDC::TEXTURE_SWIZZLE_G;
		tuple_get<5>(r_format) = RDC::TEXTURE_SWIZZLE_B;
		tuple_get<6>(r_format) = RDC::TEXTURE_SWIZZLE_A;
	} break;

	default: {
		ERR_FAIL_MSG("Unsupported image format");
	}
	}
}

RID RendererRD::TextureStorage::area_light_atlas_get_texture() { return tuple_get<1>(area_light_atlas); }

void RendererRD::TextureStorage::area_light_atlas_mark_dirty_on_texture(RID p_texture)
{
	if (tuple_get<0>(area_light_atlas).has(p_texture)) {
		// belongs to area light atlas..

		tuple_get<6>(area_light_atlas) = true; // mark it dirty since it was most likely modified
	}
}

void RendererRD::TextureStorage::area_light_atlas_remove_texture(RID p_texture)
{
	if (tuple_get<0>(area_light_atlas).has(p_texture)) {
		tuple_get<0>(area_light_atlas).erase(p_texture);
	}
}

void RendererRD::TextureStorage::update_area_light_atlas()
{
	ERR_FAIL_COND(!CopyEffects::is_initialized());

	if (!tuple_get<6>(area_light_atlas)) {
		return; // nothing to do
	}

	tuple_get<6>(area_light_atlas) = false;

	if (tuple_get<1>(area_light_atlas).is_valid()) {
		RD::free_rid(tuple_get<1>(area_light_atlas));
		tuple_get<1>(area_light_atlas) = RID();
		tuple_get<3>(area_light_atlas).clear();
	}

	int border = 1 << (tuple_get<4>(area_light_atlas) - 1);

	if (tuple_get<0>(area_light_atlas).size()) {
		// generate atlas
		Vector<TextureAtlasSortItem> itemsv;
		itemsv.resize(tuple_get<0>(area_light_atlas).size());
		uint32_t base_size = 1;

		int idx = 0;

		for (const KeyValue<RID, TextureAtlasTexture>& E : tuple_get<0>(area_light_atlas)) {
			TextureAtlasSortItem& si = itemsv.write[idx];

			Texture* src_tex = get_texture(E.key);
			Vector2i b_size = Vector2i(Math::ceil(float(src_tex->width) / border),
				Math::ceil(float(src_tex->height) / border));
			si.size.width = b_size.width + 1;
			si.size.height = b_size.height + 1;

			si.pixel_size =
				b_size * border; // components are either small powers of 2 or N * border
			if (src_tex->width < border) {
				si.pixel_size.width = Math::nearest_power_of_2_templated(src_tex->width);
			}
			if (src_tex->height < border) {
				si.pixel_size.height = Math::nearest_power_of_2_templated(src_tex->height);
			}

			if (base_size < (uint32_t)si.size.width) {
				base_size = Math::nearest_power_of_2_templated(si.size.width);
			}

			si.texture = E.key;
			idx++;
		}

		// sort items by size
		itemsv.sort();

		// attempt to create atlas
		int item_count = itemsv.size();
		TextureAtlasSortItem* items = itemsv.ptrw();

		int atlas_height = 0;

		while (true) {
			Vector<int> v_offsetsv;
			v_offsetsv.resize(base_size);

			int* v_offsets = v_offsetsv.ptrw();
			memset(v_offsets, 0, sizeof(int) * base_size);

			int max_height = 0;

			for (int i = 0; i < item_count; i++) {
				// best fit
				TextureAtlasSortItem& si = items[i];
				int best_idx = -1;
				int best_height = 0x7FFFFFFF;
				for (uint32_t j = 0; j <= base_size - si.size.width; j++) {
					int height = 0;
					for (int k = 0; k < si.size.width; k++) {
						int h = v_offsets[k + j];
						if (h > height) {
							height = h;
							if (height > best_height) {
								break; // already bad
							}
						}
					}

					if (height < best_height) {
						best_height = height;
						best_idx = j;
					}
				}

				// update
				for (int k = 0; k < si.size.width; k++) {
					v_offsets[k + best_idx] = best_height + si.size.height;
				}

				si.pos.x = best_idx;
				si.pos.y = best_height;

				if (si.pos.y + si.size.height > max_height) {
					max_height = si.pos.y + si.size.height;
				}
			}

			if ((uint32_t)max_height <= base_size * 2) {
				atlas_height = max_height;
				break; // good ratio, break;
			}

			base_size *= 2;
		}

		tuple_get<5>(area_light_atlas).width = base_size * border;
		tuple_get<5>(area_light_atlas).height = Math::nearest_power_of_2_templated(atlas_height * border);

		for (int i = 0; i < item_count; i++) {
			TextureAtlasTexture* t = tuple_get<0>(area_light_atlas).getptr(items[i].texture);
			t->second.position = items[i].pos * border;
			t->second.position /= Size2(tuple_get<5>(area_light_atlas));
			t->second.size = items[i].pixel_size;
			t->second.size /= Size2(tuple_get<5>(area_light_atlas));
		}
	}
	else {
		// use border as size, so it at least has enough mipmaps
		tuple_get<5>(area_light_atlas).width = border;
		tuple_get<5>(area_light_atlas).height = border;
	}

	// blit textures

	RDC::TextureFormat tformat;
	tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	tformat.width = tuple_get<5>(area_light_atlas).width;
	tformat.height = tuple_get<5>(area_light_atlas).height;
	tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT |
						 RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;
	tformat.texture_type = RDC::TEXTURE_TYPE_2D;
	tformat.mipmaps = tuple_get<4>(area_light_atlas);
	tformat.shareable_formats.push_back(RDC::DATA_FORMAT_R8G8B8A8_UNORM);

	tuple_get<1>(area_light_atlas) = RD::texture_create(tformat, RDD::TextureView());
	RD::texture_clear(
		tuple_get<1>(area_light_atlas), Color(0, 0, 0, 0), 0, tuple_get<4>(area_light_atlas), 0, 1);

	{
		// create the framebuffer

		Size2i s = tuple_get<5>(area_light_atlas);

		for (int i = 0; i < tuple_get<4>(area_light_atlas); i++) {
			TextureAtlasMipMap mm;
			mm.first.first = RD::texture_create_shared_from_slice(
				RD::TextureView(), tuple_get<1>(area_light_atlas), 0, i);
			Vector<RID> fb;
			fb.push_back(mm.first.first);
			mm.first.second = RD::framebuffer_create(fb);
			mm.second = s;
			tuple_get<3>(area_light_atlas).push_back(mm);

			s = Vector2i(s.width >> 1, s.height >> 1).maxi(1);
		}
	}

	Color clear_color(0, 0, 0, 0);
	if (tuple_get<0>(area_light_atlas).is_empty()) {
		for (int i = 0; i < tuple_get<3>(area_light_atlas).size(); i++) {
			const TextureAtlasMipMap& mm = tuple_get<3>(area_light_atlas)[i];
			RD::texture_clear(mm.first.first, clear_color, 0, 1, 0, 1);
		}
	}
}

void RendererRD::TextureStorage::texture_add_to_area_light_atlas(RID p_texture)
{
	if (!tuple_get<0>(area_light_atlas).has(p_texture)) {
		tuple_get<0>(area_light_atlas)[p_texture] = {{1u, 0u}, Rect2()};
		tuple_get<6>(area_light_atlas) = true;
	}
	else {
		TextureAtlasTexture* t = tuple_get<0>(area_light_atlas).getptr(p_texture);
		t->first.first++;
	}
}

void RendererRD::TextureStorage::texture_remove_from_area_light_atlas(RID p_texture)
{
	TextureAtlasTexture* t = tuple_get<0>(area_light_atlas).getptr(p_texture);
	ERR_FAIL_NULL(t);
	t->first.first--;
	if (t->first.first == 0) {
		tuple_get<0>(area_light_atlas).erase(p_texture);
	}
}

RID RendererRD::TextureStorage::decal_atlas_get_texture() { return tuple_get<1>(decal_atlas); }

RID RendererRD::TextureStorage::decal_atlas_get_texture_srgb() { return tuple_get<2>(decal_atlas); }

RID RendererRD::TextureStorage::decal_allocate() { return decal_owner.allocate_rid(); }

void RendererRD::TextureStorage::decal_initialize(RID p_decal)
{
	decal_owner.initialize_rid(p_decal, make_decal());
}

void RendererRD::TextureStorage::decal_free(RID p_rid)
{
	Decal* decal = decal_owner.get_or_null(p_rid);
	for (int i = 0; i < RSE::DECAL_TEXTURE_MAX; i++) {
		if (tuple_get<2>(*decal)[i].is_valid() && owns_texture(tuple_get<2>(*decal)[i])) {
			texture_remove_from_decal_atlas(tuple_get<2>(*decal)[i]);
		}
	}
	tuple_get<0>(*decal).deleted_notify(p_rid);
	decal_owner.free(p_rid);
}

void RendererRD::TextureStorage::decal_set_size(RID p_decal, const Vector3& p_size)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	tuple_get<1>(*decal) = p_size;
	tuple_get<0>(*decal).changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void RendererRD::TextureStorage::decal_set_texture(
	RID p_decal, RSE::DecalTexture p_type, RID p_texture)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	ERR_FAIL_INDEX(p_type, RSE::DECAL_TEXTURE_MAX);

	if (tuple_get<2>(*decal)[p_type] == p_texture) {
		return;
	}

	ERR_FAIL_COND(p_texture.is_valid() && !owns_texture(p_texture));

	if (tuple_get<2>(*decal)[p_type].is_valid() && owns_texture(tuple_get<2>(*decal)[p_type])) {
		texture_remove_from_decal_atlas(tuple_get<2>(*decal)[p_type]);
	}

	tuple_get<2>(*decal)[p_type] = p_texture;

	if (tuple_get<2>(*decal)[p_type].is_valid()) {
		texture_add_to_decal_atlas(tuple_get<2>(*decal)[p_type]);
	}

	tuple_get<0>(*decal).changed_notify(Dependency::DEPENDENCY_CHANGED_DECAL);
}

void RendererRD::TextureStorage::decal_set_emission_energy(RID p_decal, float p_energy)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	tuple_get<3>(*decal) = p_energy;
}

void RendererRD::TextureStorage::decal_set_albedo_mix(RID p_decal, float p_mix)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	tuple_get<4>(*decal) = p_mix;
}

void RendererRD::TextureStorage::decal_set_modulate(RID p_decal, const Color& p_modulate)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	tuple_get<5>(*decal) = p_modulate;
}

void RendererRD::TextureStorage::decal_set_cull_mask(RID p_decal, uint32_t p_layers)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	tuple_get<6>(*decal) = p_layers;
	tuple_get<0>(*decal).changed_notify(Dependency::DEPENDENCY_CHANGED_CULL_MASK);
}

void RendererRD::TextureStorage::decal_set_distance_fade(
	RID p_decal, bool p_enabled, float p_begin, float p_length)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	tuple_get<7>(*decal) = p_enabled;
	tuple_get<8>(*decal) = p_begin;
	tuple_get<9>(*decal) = p_length;
}

void RendererRD::TextureStorage::decal_set_fade(RID p_decal, float p_above, float p_below)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	tuple_get<10>(*decal) = p_above;
	tuple_get<11>(*decal) = p_below;
}

void RendererRD::TextureStorage::decal_set_normal_fade(RID p_decal, float p_fade)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL(decal);
	tuple_get<12>(*decal) = p_fade;
}

void RendererRD::TextureStorage::decal_atlas_mark_dirty_on_texture(RID p_texture)
{
	if (tuple_get<0>(decal_atlas).has(p_texture)) {
		// belongs to decal atlas..

		tuple_get<6>(decal_atlas) = true; // mark it dirty since it was most likely modified
	}
}

void RendererRD::TextureStorage::decal_atlas_remove_texture(RID p_texture)
{
	if (tuple_get<0>(decal_atlas).has(p_texture)) {
		tuple_get<0>(decal_atlas).erase(p_texture);
		// there is not much a point of making it dirty, just let it be.
	}
}

AABB RendererRD::TextureStorage::decal_get_aabb(RID p_decal)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL_V(decal, AABB());

	return AABB(-tuple_get<1>(*decal) / 2, tuple_get<1>(*decal));
}

uint32_t RendererRD::TextureStorage::decal_get_cull_mask(RID p_decal)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL_V(decal, 0);

	return tuple_get<6>(*decal);
}

Dependency* RendererRD::TextureStorage::decal_get_dependency(RID p_decal)
{
	Decal* decal = decal_owner.get_or_null(p_decal);
	ERR_FAIL_NULL_V(decal, nullptr);

	return &tuple_get<0>(*decal);
}

void RendererRD::TextureStorage::update_decal_atlas()
{
	ERR_FAIL_COND(!CopyEffects::is_initialized());

	if (!tuple_get<6>(decal_atlas)) {
		return; // nothing to do
	}

	tuple_get<6>(decal_atlas) = false;

	if (tuple_get<1>(decal_atlas).is_valid()) {
		RD::free_rid(tuple_get<1>(decal_atlas));
		tuple_get<1>(decal_atlas) = RID();
		tuple_get<2>(decal_atlas) = RID();
		tuple_get<3>(decal_atlas).clear();
	}

	int border = 1 << tuple_get<4>(decal_atlas);

	if (tuple_get<0>(decal_atlas).size()) {
		// generate atlas
		Vector<TextureAtlasSortItem> itemsv;
		itemsv.resize(tuple_get<0>(decal_atlas).size());
		uint32_t base_size = 8;

		int idx = 0;

		for (const KeyValue<RID, TextureAtlasTexture>& E : tuple_get<0>(decal_atlas)) {
			TextureAtlasSortItem& si = itemsv.write[idx];

			Texture* src_tex = get_texture(E.key);

			si.size.width = (src_tex->width / border) + 1;
			si.size.height = (src_tex->height / border) + 1;
			si.pixel_size = Size2i(src_tex->width, src_tex->height);

			if (base_size < (uint32_t)si.size.width) {
				base_size = Math::nearest_power_of_2_templated(si.size.width);
			}

			si.texture = E.key;
			idx++;
		}

		// sort items by size
		itemsv.sort();

		// attempt to create atlas
		int item_count = itemsv.size();
		TextureAtlasSortItem* items = itemsv.ptrw();

		int atlas_height = 0;

		while (true) {
			Vector<int> v_offsetsv;
			v_offsetsv.resize(base_size);

			int* v_offsets = v_offsetsv.ptrw();
			memset(v_offsets, 0, sizeof(int) * base_size);

			// Take border into account for minimum height.
			int max_height = 2;

			for (int i = 0; i < item_count; i++) {
				// best fit
				TextureAtlasSortItem& si = items[i];
				int best_idx = -1;			  // ideal x position
				int best_height = 0x7FFFFFFF; // ideal y position
				for (uint32_t j = 0; j <= base_size - si.size.width; j++) {
					int height = 0;
					for (int k = 0; k < si.size.width; k++) {
						int h = v_offsets[k + j];
						if (h > height) {
							height = h;
							if (height > best_height) {
								break; // already bad
							}
						}
					}

					if (height < best_height) {
						best_height = height;
						best_idx = j;
					}
				}

				// update
				for (int k = 0; k < si.size.width; k++) {
					v_offsets[k + best_idx] = best_height + si.size.height;
				}

				si.pos.x = best_idx;
				si.pos.y = best_height;

				if (si.pos.y + si.size.height > max_height) {
					max_height = si.pos.y + si.size.height;
				}
			}

			if ((uint32_t)max_height <= base_size * 2) {
				atlas_height = max_height;
				break; // good ratio, break;
			}

			base_size *= 2;
		}

		tuple_get<5>(decal_atlas).width = base_size * border;
		tuple_get<5>(decal_atlas).height = Math::nearest_power_of_2_templated(atlas_height * border);

		for (int i = 0; i < item_count; i++) {
			TextureAtlasTexture* t = tuple_get<0>(decal_atlas).getptr(items[i].texture);
			t->second.position = items[i].pos * border + Vector2i(border / 2, border / 2);
			t->second.size = items[i].pixel_size;

			t->second.position /= Size2(tuple_get<5>(decal_atlas));
			t->second.size /= Size2(tuple_get<5>(decal_atlas));
		}
	}
	else {
		// use border as size, so it at least has enough mipmaps
		tuple_get<5>(decal_atlas).width = border;
		tuple_get<5>(decal_atlas).height = border;
	}

	// blit textures

	RDC::TextureFormat tformat;
	tformat.format = RDC::DATA_FORMAT_R8G8B8A8_UNORM;
	tformat.width = tuple_get<5>(decal_atlas).width;
	tformat.height = tuple_get<5>(decal_atlas).height;
	tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT |
						 RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;
	tformat.texture_type = RDC::TEXTURE_TYPE_2D;
	tformat.mipmaps = tuple_get<4>(decal_atlas);
	tformat.shareable_formats.push_back(RDC::DATA_FORMAT_R8G8B8A8_UNORM);
	tformat.shareable_formats.push_back(RDC::DATA_FORMAT_R8G8B8A8_SRGB);

	tuple_get<1>(decal_atlas) = RD::texture_create(tformat, RDD::TextureView());
	RD::texture_clear(tuple_get<1>(decal_atlas), Color(0, 0, 0, 0), 0, tuple_get<4>(decal_atlas), 0, 1);

	{
		// create the framebuffer

		Size2i s = tuple_get<5>(decal_atlas);

		for (int i = 0; i < tuple_get<4>(decal_atlas); i++) {
			TextureAtlasMipMap mm;
			mm.first.first =
				RD::texture_create_shared_from_slice(RD::TextureView(), tuple_get<1>(decal_atlas), 0, i);
			Vector<RID> fb;
			fb.push_back(mm.first.first);
			mm.first.second = RD::framebuffer_create(fb);
			mm.second = s;
			tuple_get<3>(decal_atlas).push_back(mm);

			s = Vector2i(s.width >> 1, s.height >> 1).maxi(1);
		}
		{
			// create the SRGB variant
			RD::TextureView rd_view;
			rd_view.format_override = RDC::DATA_FORMAT_R8G8B8A8_SRGB;
			tuple_get<2>(decal_atlas) = RD::texture_create_shared(rd_view, tuple_get<1>(decal_atlas));
		}
	}
}

void RendererRD::TextureStorage::texture_add_to_decal_atlas(RID p_texture, bool p_panorama_to_dp)
{
	if (!tuple_get<0>(decal_atlas).has(p_texture)) {
		tuple_get<0>(decal_atlas)[p_texture] = {{1u, p_panorama_to_dp ? 1u : 0u}, Rect2()};
		tuple_get<6>(decal_atlas) = true;
	}
	else {
		TextureAtlasTexture* t = tuple_get<0>(decal_atlas).getptr(p_texture);
		t->first.first++;
		if (p_panorama_to_dp) {
			t->first.second++;
		}
	}
}

void RendererRD::TextureStorage::texture_remove_from_decal_atlas(
	RID p_texture, bool p_panorama_to_dp)
{
	TextureAtlasTexture* t = tuple_get<0>(decal_atlas).getptr(p_texture);
	ERR_FAIL_NULL(t);
	t->first.first--;
	if (p_panorama_to_dp) {
		ERR_FAIL_COND(t->first.second == 0);
		t->first.second--;
	}
	if (t->first.first == 0) {
		tuple_get<0>(decal_atlas).erase(p_texture);
		// do not mark it dirty, there is no need to since it remains working
	}
}

RID RendererRD::TextureStorage::decal_instance_create(RID p_decal)
{
	DecalInstance di;
	di.first.first = p_decal;
	di.second.second.first = ForwardIDStorage::allocate_forward_id(FORWARD_ID_TYPE_DECAL);
	di.second.second.second = 0xFFFFFFFF;
	return decal_instance_owner.make_rid(di);
}

void RendererRD::TextureStorage::decal_instance_free(RID p_decal_instance)
{
	DecalInstance* di = decal_instance_owner.get_or_null(p_decal_instance);
	ForwardIDStorage::free_forward_id(FORWARD_ID_TYPE_DECAL, di->second.second.first);
	decal_instance_owner.free(p_decal_instance);
}

void RendererRD::TextureStorage::decal_instance_set_transform(
	RID p_decal_instance, const Transform3D& p_transform)
{
	DecalInstance* di = decal_instance_owner.get_or_null(p_decal_instance);
	ERR_FAIL_NULL(di);
	di->first.second = p_transform;
}

void RendererRD::TextureStorage::decal_instance_set_sorting_offset(
	RID p_decal_instance, float p_sorting_offset)
{
	DecalInstance* di = decal_instance_owner.get_or_null(p_decal_instance);
	ERR_FAIL_NULL(di);
	di->second.first = p_sorting_offset;
}

void RendererRD::TextureStorage::free_decal_data()
{
	if (decal_buffer.is_valid()) {
		RD::free_rid(decal_buffer);
		decal_buffer = RID();
	}

	if (decals != nullptr) {
		memdelete_arr(decals);
		decals = nullptr;
	}

	if (decal_sort != nullptr) {
		memdelete_arr(decal_sort);
		decal_sort = nullptr;
	}
}

void RendererRD::TextureStorage::set_max_decals(const uint32_t p_max_decals)
{
	max_decals = p_max_decals;
	uint32_t decal_buffer_size = max_decals * sizeof(DecalData);
	decals = memnew_arr(DecalData, max_decals);
	decal_sort = memnew_arr_template<InstanceSort<DecalInstance, Decal>>(max_decals);
	decal_buffer = RD::storage_buffer_create(decal_buffer_size);
}

void RendererRD::TextureStorage::update_decal_buffer(
	const PagedArray<RID>& p_decals, const Transform3D& p_camera_xform)
{
	Transform3D uv_xform;
	uv_xform.basis.scale(Vector3(2.0, 1.0, 2.0));
	uv_xform.origin = Vector3(-1.0, 0.0, -1.0);

	uint32_t decals_size = p_decals.size();

	decal_count = 0;

	for (uint32_t i = 0; i < decals_size; i++) {
		if (decal_count == max_decals) {
			break;
		}

		DecalInstance* decal_instance = decal_instance_owner.get_or_null(p_decals[i]);
		if (!decal_instance) {
			continue;
		}
		Decal* decal = decal_owner.get_or_null(decal_instance->first.first);

		Transform3D xform = decal_instance->first.second;

		real_t distance = p_camera_xform.origin.distance_to(xform.origin);

		if (tuple_get<7>(*decal)) {
			float fade_begin = tuple_get<8>(*decal);
			float fade_length = tuple_get<9>(*decal);

			if (distance > fade_begin) {
				if (distance > fade_begin + fade_length) {
					continue; // do not use this decal, its invisible
				}
			}
		}

		decal_sort[decal_count].instance = decal_instance;
		decal_sort[decal_count].base = decal;
		decal_sort[decal_count].depth = distance - decal_instance->second.first;
		decal_count++;
	}

	if (decal_count > 0) {
		SortArray<InstanceSort<DecalInstance, Decal>> sort_array;
		sort_array.sort(decal_sort, decal_count);
	}

	bool using_forward_ids = ForwardIDStorage::uses_forward_ids();
	for (uint32_t i = 0; i < decal_count; i++) {
		DecalInstance* decal_instance = decal_sort[i].instance;
		Decal* decal = decal_sort[i].base;

		if (using_forward_ids) {
			ForwardIDStorage::map_forward_id(FORWARD_ID_TYPE_DECAL, decal_instance->second.second.first, i,
				RendererCompositor::get_frame_number());
		}

		decal_instance->second.second.second = tuple_get<6>(*decal);

		float fade = 1.0;

		if (tuple_get<7>(*decal)) {
			const real_t distance = decal_sort[i].depth + decal_instance->second.first;
			const float fade_begin = tuple_get<8>(*decal);
			const float fade_length = tuple_get<9>(*decal);

			if (distance > fade_begin) {
				// Use `smoothstep()` to make opacity changes more gradual and less noticeable to
				// the player.
				fade =
					Math::smoothstep(0.0f, 1.0f, 1.0f - float(distance - fade_begin) / fade_length);
			}
		}

		DecalData& dd = decals[i];

		Vector3 decal_extents = tuple_get<1>(*decal) / 2;

		Transform3D scale_xform;
		scale_xform.basis.scale(decal_extents);

		Transform3D xform = decal_instance->first.second;

		Transform3D camera_inverse_xform = p_camera_xform.affine_inverse();

		Transform3D to_decal_xform =
			(camera_inverse_xform * xform * scale_xform * uv_xform).affine_inverse();
		MaterialStorage::store_transform(to_decal_xform, dd.xform);

		Vector3 normal = xform.basis.get_column(Vector3::AXIS_Y).normalized();
		normal = camera_inverse_xform.basis.xform(normal); // camera is normalized, so fine

		dd.normal[0] = normal.x;
		dd.normal[1] = normal.y;
		dd.normal[2] = normal.z;
		dd.normal_fade = tuple_get<12>(*decal);

		RID albedo_tex = tuple_get<2>(*decal)[RSE::DECAL_TEXTURE_ALBEDO];
		RID emission_tex = tuple_get<2>(*decal)[RSE::DECAL_TEXTURE_EMISSION];
		if (albedo_tex.is_valid()) {
			Rect2 rect = decal_atlas_get_texture_rect(albedo_tex);
			dd.albedo_rect[0] = rect.position.x;
			dd.albedo_rect[1] = rect.position.y;
			dd.albedo_rect[2] = rect.size.x;
			dd.albedo_rect[3] = rect.size.y;
		}
		else {
			if (!emission_tex.is_valid()) {
				continue; // no albedo, no emission, no decal.
			}
			dd.albedo_rect[0] = 0;
			dd.albedo_rect[1] = 0;
			dd.albedo_rect[2] = 0;
			dd.albedo_rect[3] = 0;
		}

		RID normal_tex = tuple_get<2>(*decal)[RSE::DECAL_TEXTURE_NORMAL];

		if (normal_tex.is_valid()) {
			Rect2 rect = decal_atlas_get_texture_rect(normal_tex);
			dd.normal_rect[0] = rect.position.x;
			dd.normal_rect[1] = rect.position.y;
			dd.normal_rect[2] = rect.size.x;
			dd.normal_rect[3] = rect.size.y;

			Basis normal_xform = camera_inverse_xform.basis * xform.basis.orthonormalized();
			MaterialStorage::store_basis_3x4(normal_xform, dd.normal_xform);
		}
		else {
			dd.normal_rect[0] = 0;
			dd.normal_rect[1] = 0;
			dd.normal_rect[2] = 0;
			dd.normal_rect[3] = 0;
		}

		RID orm_tex = tuple_get<2>(*decal)[RSE::DECAL_TEXTURE_ORM];
		if (orm_tex.is_valid()) {
			Rect2 rect = decal_atlas_get_texture_rect(orm_tex);
			dd.orm_rect[0] = rect.position.x;
			dd.orm_rect[1] = rect.position.y;
			dd.orm_rect[2] = rect.size.x;
			dd.orm_rect[3] = rect.size.y;
		}
		else {
			dd.orm_rect[0] = 0;
			dd.orm_rect[1] = 0;
			dd.orm_rect[2] = 0;
			dd.orm_rect[3] = 0;
		}

		if (emission_tex.is_valid()) {
			Rect2 rect = decal_atlas_get_texture_rect(emission_tex);
			dd.emission_rect[0] = rect.position.x;
			dd.emission_rect[1] = rect.position.y;
			dd.emission_rect[2] = rect.size.x;
			dd.emission_rect[3] = rect.size.y;
		}
		else {
			dd.emission_rect[0] = 0;
			dd.emission_rect[1] = 0;
			dd.emission_rect[2] = 0;
			dd.emission_rect[3] = 0;
		}

		Color modulate = tuple_get<5>(*decal).srgb_to_linear();
		dd.modulate[0] = modulate.r;
		dd.modulate[1] = modulate.g;
		dd.modulate[2] = modulate.b;
		dd.modulate[3] = modulate.a * fade;
		dd.emission_energy = tuple_get<3>(*decal) * fade;
		dd.albedo_mix = tuple_get<4>(*decal);
		dd.mask = tuple_get<6>(*decal);
		dd.upper_fade = tuple_get<10>(*decal);
		dd.lower_fade = tuple_get<11>(*decal);

		// hook for subclass to do further processing.
		if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
			RendererSceneRenderImplementation::RenderForwardClustered::setup_added_decal(xform, decal_extents);
		}
	}

	if (decal_count > 0 && decal_buffer.is_valid()) {
		RD::buffer_update(decal_buffer, 0, sizeof(DecalData) * decal_count, decals);
	}
}

void RendererRD::TextureStorage::_clear_render_target(RenderTarget* rt)
{
	// clear overrides, we assume these are freed by the object that created them
	rt->overridden_color = RID();
	rt->overridden_depth = RID();
	rt->overridden_velocity = RID();
	rt->overridden_cached_slices.clear(); // these are automatically freed when their parent
										  // textures are freed so just clear

	// free in reverse dependency order
	if (rt->framebuffer_uniform_set.is_valid()) {
		rt->framebuffer_uniform_set = RID(); // chain deleted
	}

	if (rt->color.is_valid()) {
		RD::free_rid(rt->color);
	}
	rt->color_slices.clear(); // these are automatically freed.

	if (rt->color_multisample.is_valid()) {
		RD::free_rid(rt->color_multisample);
	}

	if (rt->backbuffer.is_valid()) {
		RD::free_rid(rt->backbuffer);
		rt->backbuffer = RID();
		rt->backbuffer_mipmaps.clear();
		rt->backbuffer_uniform_set = RID(); // chain deleted
	}

	_render_target_clear_sdf(rt);

	rt->color = RID();
	rt->color_multisample = RID();
	if (rt->texture.is_valid()) {
		Texture* tex = get_texture(rt->texture);
		tex->render_target = nullptr;
	}
}
