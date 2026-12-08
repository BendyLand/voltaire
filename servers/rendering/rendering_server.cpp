/**************************************************************************/
/*  rendering_server.cpp                                                  */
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
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "core/version_generated.gen.h"
#include "core/os/os.h"
#include "core/os/memory.h"
#include "core/os/mutex.h"
#include "core/io/file_access.h"
#include "core/io/net_socket.h"
#include "core/io/packet_peer_dtls.h"
#include "core/io/packet_peer_udp.h"
#include "core/io/ip.h"
#include "scene/main/scene_tree.h"

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

RID Renderer::get_test_texture()
{
	if (data->test_texture.is_valid()) {
		return data->test_texture;
	};

#define TEST_TEXTURE_SIZE 256

	Vector<uint8_t> test_data;
	test_data.resize(TEST_TEXTURE_SIZE * TEST_TEXTURE_SIZE * 3);

	{
		uint8_t* w = test_data.ptrw();

		for (int x = 0; x < TEST_TEXTURE_SIZE; x++) {
			for (int y = 0; y < TEST_TEXTURE_SIZE; y++) {
				Color c;
				int r = 255 - (x + y) / 2;

				if ((x % (TEST_TEXTURE_SIZE / 8)) < 2 || (y % (TEST_TEXTURE_SIZE / 8)) < 2) {
					c.r = y;
					c.g = r;
					c.b = x;

				}
				else {
					c.r = r;
					c.g = x;
					c.b = y;
				}

				w[(y * TEST_TEXTURE_SIZE + x) * 3 + 0] = uint8_t(CLAMP(c.r, 0, 255));
				w[(y * TEST_TEXTURE_SIZE + x) * 3 + 1] = uint8_t(CLAMP(c.g, 0, 255));
				w[(y * TEST_TEXTURE_SIZE + x) * 3 + 2] = uint8_t(CLAMP(c.b, 0, 255));
			}
		}
	}

	Ref<Image> img_data =
		memnew(Image(TEST_TEXTURE_SIZE, TEST_TEXTURE_SIZE, false, Image::FORMAT_RGB8, test_data));

	data->test_texture = texture_2d_create(img_data);

	return data->test_texture;
}

void Renderer::_free_internal_rids()
{
	if (data->test_texture.is_valid()) {
		free_rid(data->test_texture);
	}
	if (data->white_texture.is_valid()) {
		free_rid(data->white_texture);
	}
	if (data->test_material.is_valid()) {
		free_rid(data->test_material);
	}
}

RID Renderer::get_white_texture()
{
	if (data->white_texture.is_valid()) {
		return data->white_texture;
	}

	Vector<uint8_t> wt;
	wt.resize(16 * 3);
	{
		uint8_t* w = wt.ptrw();
		for (int i = 0; i < 16 * 3; i++) {
			w[i] = 255;
		}
	}
	Ref<Image> white = memnew(Image(4, 4, false, Image::FORMAT_RGB8, wt));
	data->white_texture = texture_2d_create(white);
	return data->white_texture;
}

void _get_axis_angle(
	const Vector3& p_normal, const Vector4& p_tangent, float& r_angle, Vector3& r_axis)
{
	Vector3 normal = p_normal.normalized();
	Vector3 tangent = Vector3(p_tangent.x, p_tangent.y, p_tangent.z).normalized();
	float d = p_tangent.w;
	Vector3 binormal = normal.cross(tangent).normalized();
	real_t angle;

	Basis tbn = Basis();
	tbn.rows[0] = tangent;
	tbn.rows[1] = binormal;
	tbn.rows[2] = normal;
	tbn.get_axis_angle(r_axis, angle);
	r_angle = float(angle);

	if (d < 0.0) {
		r_angle = CLAMP((1.0 - r_angle / Math::PI) * 0.5, 0.0, 0.49999);
	}
	else {
		r_angle = CLAMP((r_angle / Math::PI) * 0.5 + 0.5, 0.500008, 1.0);
	}
}

// The inputs to this function should match the outputs of _get_axis_angle. I.e. p_axis is a
// normalized vector and p_angle includes the binormal direction.
void _get_tbn_from_axis_angle(
	const Vector3& p_axis, float p_angle, Vector3& r_normal, Vector4& r_tangent)
{
	float binormal_sign = p_angle > 0.5 ? 1.0 : -1.0;
	float angle = Math::abs(p_angle * 2.0 - 1.0) * Math::PI;

	Basis tbn = Basis(p_axis, angle);
	Vector3 tan = tbn.rows[0];
	r_tangent = Vector4(tan.x, tan.y, tan.z, binormal_sign);
	r_normal = tbn.rows[2];
}

AABB _compute_aabb_from_points(const Vector3* p_data, int p_length)
{
	if (p_length == 0) {
		return AABB();
	}

	Vector3 min = p_data[0];
	Vector3 max = p_data[0];

	for (int i = 1; i < p_length; ++i) {
		min = min.min(p_data[i]);
		max = max.max(p_data[i]);
	}

	return AABB(min, max - min);
}

uint32_t Renderer::mesh_surface_get_format_offset(
	uint32_t p_format, int p_vertex_len, int p_array_index)
{
	ERR_FAIL_INDEX_V(p_array_index, RSE::ARRAY_MAX, 0);
	p_format = uint64_t(p_format) & ~RSE::ARRAY_FORMAT_INDEX;
	uint32_t offsets[RSE::ARRAY_MAX];
	uint32_t vstr;
	uint32_t ntstr;
	uint32_t astr;
	uint32_t sstr;
	mesh_surface_make_offsets_from_format(
		p_format, p_vertex_len, 0, offsets, vstr, ntstr, astr, sstr);
	return offsets[p_array_index];
}

uint32_t Renderer::mesh_surface_get_format_vertex_stride(uint32_t p_format, int p_vertex_len)
{
	p_format = uint64_t(p_format) & ~RSE::ARRAY_FORMAT_INDEX;
	uint32_t offsets[RSE::ARRAY_MAX];
	uint32_t vstr;
	uint32_t ntstr;
	uint32_t astr;
	uint32_t sstr;
	mesh_surface_make_offsets_from_format(
		p_format, p_vertex_len, 0, offsets, vstr, ntstr, astr, sstr);
	return vstr;
}

uint32_t Renderer::mesh_surface_get_format_normal_tangent_stride(
	uint32_t p_format, int p_vertex_len)
{
	p_format = uint64_t(p_format) & ~RSE::ARRAY_FORMAT_INDEX;
	uint32_t offsets[RSE::ARRAY_MAX];
	uint32_t vstr;
	uint32_t ntstr;
	uint32_t astr;
	uint32_t sstr;
	mesh_surface_make_offsets_from_format(
		p_format, p_vertex_len, 0, offsets, vstr, ntstr, astr, sstr);
	return ntstr;
}

uint32_t Renderer::mesh_surface_get_format_attribute_stride(uint32_t p_format, int p_vertex_len)
{
	p_format = uint64_t(p_format) & ~RSE::ARRAY_FORMAT_INDEX;
	uint32_t offsets[RSE::ARRAY_MAX];
	uint32_t vstr;
	uint32_t ntstr;
	uint32_t astr;
	uint32_t sstr;
	mesh_surface_make_offsets_from_format(
		p_format, p_vertex_len, 0, offsets, vstr, ntstr, astr, sstr);
	return astr;
}

uint32_t Renderer::mesh_surface_get_format_skin_stride(uint32_t p_format, int p_vertex_len)
{
	p_format = uint64_t(p_format) & ~RSE::ARRAY_FORMAT_INDEX;
	uint32_t offsets[RSE::ARRAY_MAX];
	uint32_t vstr;
	uint32_t ntstr;
	uint32_t astr;
	uint32_t sstr;
	mesh_surface_make_offsets_from_format(
		p_format, p_vertex_len, 0, offsets, vstr, ntstr, astr, sstr);
	return sstr;
}

uint32_t Renderer::mesh_surface_get_format_index_stride(uint32_t p_format, int p_vertex_len)
{
	if (!(p_format & RSE::ARRAY_FORMAT_INDEX)) {
		return 0;
	}

	// Determine whether using 16 or 32 bits indices.
	if (p_vertex_len <= (1 << 16) && p_vertex_len > 0) {
		return 2;
	}
	else {
		return 4;
	}
}

void Renderer::mesh_surface_make_offsets_from_format(uint64_t p_format, int p_vertex_len,
	int p_index_len, uint32_t* r_offsets, uint32_t& r_vertex_element_size,
	uint32_t& r_normal_element_size, uint32_t& r_attrib_element_size, uint32_t& r_skin_element_size)
{
	r_vertex_element_size = 0;
	r_normal_element_size = 0;
	r_attrib_element_size = 0;
	r_skin_element_size = 0;

	uint32_t* size_accum = nullptr;

	for (int i = 0; i < RSE::ARRAY_MAX; i++) {
		r_offsets[i] = 0; // Reset

		if (i == RSE::ARRAY_VERTEX) {
			size_accum = &r_vertex_element_size;
		}
		else if (i == RSE::ARRAY_NORMAL) {
			size_accum = &r_normal_element_size;
		}
		else if (i == RSE::ARRAY_COLOR) {
			size_accum = &r_attrib_element_size;
		}
		else if (i == RSE::ARRAY_BONES) {
			size_accum = &r_skin_element_size;
		}

		if (!(p_format & (1ULL << i))) { // No array
			continue;
		}

		int elem_size = 0;

		switch (i) {
		case RSE::ARRAY_VERTEX: {
			if (p_format & RSE::ARRAY_FLAG_USE_2D_VERTICES) {
				elem_size = 2;
			}
			else {
				elem_size = (p_format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) ? 2 : 3;
			}

			elem_size *= sizeof(float);
		} break;
		case RSE::ARRAY_NORMAL: {
			elem_size = 4;
		} break;
		case RSE::ARRAY_TANGENT: {
			elem_size = (p_format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) ? 0 : 4;
		} break;
		case RSE::ARRAY_COLOR: {
			elem_size = 4;
		} break;
		case RSE::ARRAY_TEX_UV: {
			elem_size = (p_format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) ? 4 : 8;
		} break;
		case RSE::ARRAY_TEX_UV2: {
			elem_size = (p_format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) ? 4 : 8;
		} break;
		case RSE::ARRAY_CUSTOM0:
		case RSE::ARRAY_CUSTOM1:
		case RSE::ARRAY_CUSTOM2:
		case RSE::ARRAY_CUSTOM3: {
			uint64_t format =
				(p_format >> (RSE::ARRAY_FORMAT_CUSTOM_BASE +
								 (RSE::ARRAY_FORMAT_CUSTOM_BITS * (i - RSE::ARRAY_CUSTOM0)))) &
				RSE::ARRAY_FORMAT_CUSTOM_MASK;
			switch (format) {
			case RSE::ARRAY_CUSTOM_RGBA8_UNORM: {
				elem_size = 4;
			} break;
			case RSE::ARRAY_CUSTOM_RGBA8_SNORM: {
				elem_size = 4;
			} break;
			case RSE::ARRAY_CUSTOM_RG_HALF: {
				elem_size = 4;
			} break;
			case RSE::ARRAY_CUSTOM_RGBA_HALF: {
				elem_size = 8;
			} break;
			case RSE::ARRAY_CUSTOM_R_FLOAT: {
				elem_size = 4;
			} break;
			case RSE::ARRAY_CUSTOM_RG_FLOAT: {
				elem_size = 8;
			} break;
			case RSE::ARRAY_CUSTOM_RGB_FLOAT: {
				elem_size = 12;
			} break;
			case RSE::ARRAY_CUSTOM_RGBA_FLOAT: {
				elem_size = 16;
			} break;
			}
		} break;
		case RSE::ARRAY_WEIGHTS: {
			uint32_t bone_count = (p_format & RSE::ARRAY_FLAG_USE_8_BONE_WEIGHTS) ? 8 : 4;
			elem_size = sizeof(uint16_t) * bone_count;

		} break;
		case RSE::ARRAY_BONES: {
			uint32_t bone_count = (p_format & RSE::ARRAY_FLAG_USE_8_BONE_WEIGHTS) ? 8 : 4;
			elem_size = sizeof(uint16_t) * bone_count;
		} break;
		case RSE::ARRAY_INDEX: {
			if (p_index_len <= 0) {
				ERR_PRINT("index_array_len==NO_INDEX_ARRAY");
				break;
			}
			/* determine whether using 16 or 32 bits indices */
			if (p_vertex_len <= (1 << 16) && p_vertex_len > 0) {
				elem_size = 2;
			}
			else {
				elem_size = 4;
			}
			r_offsets[i] = elem_size;
			continue;
		}
		default: {
			ERR_FAIL();
		}
		}

		if (size_accum != nullptr) {
			r_offsets[i] = (*size_accum);
			if (i == RSE::ARRAY_NORMAL || i == RSE::ARRAY_TANGENT) {
				r_offsets[i] += r_vertex_element_size * p_vertex_len;
			}
			(*size_accum) += elem_size;
		}
		else {
			r_offsets[i] = 0;
		}
	}
}

Rect2 Renderer::debug_canvas_item_get_rect(RID p_item)
{
#ifdef TOOLS_ENABLED
	return _debug_canvas_item_get_rect(p_item);
#else
	return Rect2();
#endif
}

int Renderer::global_shader_uniform_type_get_shader_datatype(RSE::GlobalShaderParameterType p_type)
{
	switch (p_type) {
	case RSE::GLOBAL_VAR_TYPE_BOOL:
		return ShaderLanguage::TYPE_BOOL;
	case RSE::GLOBAL_VAR_TYPE_BVEC2:
		return ShaderLanguage::TYPE_BVEC2;
	case RSE::GLOBAL_VAR_TYPE_BVEC3:
		return ShaderLanguage::TYPE_BVEC3;
	case RSE::GLOBAL_VAR_TYPE_BVEC4:
		return ShaderLanguage::TYPE_BVEC4;
	case RSE::GLOBAL_VAR_TYPE_INT:
		return ShaderLanguage::TYPE_INT;
	case RSE::GLOBAL_VAR_TYPE_IVEC2:
		return ShaderLanguage::TYPE_IVEC2;
	case RSE::GLOBAL_VAR_TYPE_IVEC3:
		return ShaderLanguage::TYPE_IVEC3;
	case RSE::GLOBAL_VAR_TYPE_IVEC4:
		return ShaderLanguage::TYPE_IVEC4;
	case RSE::GLOBAL_VAR_TYPE_RECT2I:
		return ShaderLanguage::TYPE_IVEC4;
	case RSE::GLOBAL_VAR_TYPE_UINT:
		return ShaderLanguage::TYPE_UINT;
	case RSE::GLOBAL_VAR_TYPE_UVEC2:
		return ShaderLanguage::TYPE_UVEC2;
	case RSE::GLOBAL_VAR_TYPE_UVEC3:
		return ShaderLanguage::TYPE_UVEC3;
	case RSE::GLOBAL_VAR_TYPE_UVEC4:
		return ShaderLanguage::TYPE_UVEC4;
	case RSE::GLOBAL_VAR_TYPE_FLOAT:
		return ShaderLanguage::TYPE_FLOAT;
	case RSE::GLOBAL_VAR_TYPE_VEC2:
		return ShaderLanguage::TYPE_VEC2;
	case RSE::GLOBAL_VAR_TYPE_VEC3:
		return ShaderLanguage::TYPE_VEC3;
	case RSE::GLOBAL_VAR_TYPE_VEC4:
		return ShaderLanguage::TYPE_VEC4;
	case RSE::GLOBAL_VAR_TYPE_COLOR:
		return ShaderLanguage::TYPE_VEC4;
	case RSE::GLOBAL_VAR_TYPE_RECT2:
		return ShaderLanguage::TYPE_VEC4;
	case RSE::GLOBAL_VAR_TYPE_MAT2:
		return ShaderLanguage::TYPE_MAT2;
	case RSE::GLOBAL_VAR_TYPE_MAT3:
		return ShaderLanguage::TYPE_MAT3;
	case RSE::GLOBAL_VAR_TYPE_MAT4:
		return ShaderLanguage::TYPE_MAT4;
	case RSE::GLOBAL_VAR_TYPE_TRANSFORM_2D:
		return ShaderLanguage::TYPE_MAT3;
	case RSE::GLOBAL_VAR_TYPE_TRANSFORM:
		return ShaderLanguage::TYPE_MAT4;
	case RSE::GLOBAL_VAR_TYPE_SAMPLER2D:
		return ShaderLanguage::TYPE_SAMPLER2D;
	case RSE::GLOBAL_VAR_TYPE_SAMPLER2DARRAY:
		return ShaderLanguage::TYPE_SAMPLER2DARRAY;
	case RSE::GLOBAL_VAR_TYPE_SAMPLER3D:
		return ShaderLanguage::TYPE_SAMPLER3D;
	case RSE::GLOBAL_VAR_TYPE_SAMPLERCUBE:
		return ShaderLanguage::TYPE_SAMPLERCUBE;
	case RSE::GLOBAL_VAR_TYPE_SAMPLEREXT:
		return ShaderLanguage::TYPE_SAMPLEREXT;
	default:
		return ShaderLanguage::TYPE_MAX; // Invalid or not found.
	}
}

String Renderer::get_current_rendering_driver_name()
{
	// Needs to remain in OS, since it's actually OS that interacts with it, but it's better exposed
	// here.
	return ::OS::get_current_rendering_driver_name();
}

String Renderer::get_current_rendering_method()
{
	// Needs to remain in OS, since it's actually OS that interacts with it, but it's better exposed
	// here.
	return ::OS::get_current_rendering_method();
}

Vector<uint8_t> _convert_surface_version_1_to_surface_version_2(uint64_t p_format,
	Vector<uint8_t> p_vertex_data, uint32_t p_vertex_count, uint32_t p_old_stride,
	uint32_t p_vertex_size, uint32_t p_normal_size, uint32_t p_position_stride,
	uint32_t p_normal_tangent_stride)
{
	Vector<uint8_t> new_vertex_data;
	new_vertex_data.resize(p_vertex_data.size());
	uint8_t* dst_vertex_ptr = new_vertex_data.ptrw();

	const uint8_t* src_vertex_ptr = p_vertex_data.ptr();

	uint32_t position_size = p_position_stride * p_vertex_count;

	for (uint32_t j = 0; j < RSE::ARRAY_COLOR; j++) {
		if (!(p_format & (1ULL << j))) {
			continue;
		}
		switch (j) {
		case RSE::ARRAY_VERTEX: {
			if (p_format & RSE::ARRAY_FLAG_USE_2D_VERTICES) {
				for (uint32_t i = 0; i < p_vertex_count; i++) {
					const float* src = (const float*)&src_vertex_ptr[i * p_old_stride];
					float* dst = (float*)&dst_vertex_ptr[i * p_position_stride];
					dst[0] = src[0];
					dst[1] = src[1];
				}
			}
			else {
				for (uint32_t i = 0; i < p_vertex_count; i++) {
					const float* src = (const float*)&src_vertex_ptr[i * p_old_stride];
					float* dst = (float*)&dst_vertex_ptr[i * p_position_stride];
					dst[0] = src[0];
					dst[1] = src[1];
					dst[2] = src[2];
				}
			}
		} break;
		case RSE::ARRAY_NORMAL: {
			for (uint32_t i = 0; i < p_vertex_count; i++) {
				const uint16_t* src =
					(const uint16_t*)&src_vertex_ptr[i * p_old_stride + p_vertex_size];
				uint16_t* dst =
					(uint16_t*)&dst_vertex_ptr[i * p_normal_tangent_stride + position_size];

				dst[0] = src[0];
				dst[1] = src[1];
			}
		} break;
		case RSE::ARRAY_TANGENT: {
			for (uint32_t i = 0; i < p_vertex_count; i++) {
				const uint16_t* src =
					(const uint16_t*)&src_vertex_ptr[i * p_old_stride + p_vertex_size +
													 p_normal_size];
				uint16_t* dst = (uint16_t*)&dst_vertex_ptr[i * p_normal_tangent_stride +
														   position_size + p_normal_size];

				dst[0] = src[0];
				dst[1] = src[1];
			}
		} break;
		}
	}
	return new_vertex_data;
}

void Renderer::mesh_add_surface_from_planes(RID p_mesh, const Vector<Plane>& p_planes)
{
	Geometry3D::MeshData mdata = Geometry3D::build_convex_mesh(p_planes);
	mesh_add_surface_from_mesh_data(p_mesh, mdata);
}

#ifndef DISABLE_DEPRECATED
void Renderer::set_boot_image(
	const Ref<Image>& p_image, const Color& p_color, bool p_scale, bool p_use_filter)
{
	RSE::SplashStretchMode stretch_mode =
		p_scale ? RSE::SPLASH_STRETCH_MODE_KEEP : RSE::SPLASH_STRETCH_MODE_DISABLED;
	set_boot_image_with_stretch(p_image, p_color, stretch_mode, p_use_filter);
}
#endif

RID Renderer::instance_create2(RID p_base, RID p_scenario)
{
	RID instance = instance_create();
	instance_set_base(instance, p_base);
	instance_set_scenario(instance, p_scenario);
	return instance;
}

bool Renderer::is_render_loop_enabled() { return data->render_loop_enabled; }

void Renderer::set_render_loop_enabled(bool p_enabled) { data->render_loop_enabled = p_enabled; }

void Renderer::fix_surface_compatibility(
	RenderingServerTypes::SurfaceData& p_surface, const String& p_path)
{
}

RID Renderer::_make_test_cube() { return RID(); }

void Renderer::mesh_add_surface_from_mesh_data(RID p_mesh, const Geometry3D::MeshData& p_mesh_data)
{
}

RID Renderer::make_sphere_mesh(int p_lats, int p_lons, real_t p_radius) { return RID(); }

void Renderer::get_argument_options(
	const String& p_function, int p_idx, List<String>* r_options)
{
}

void Renderer::initialize()
{
	data = memnew(Data);
	RendererCameraAttributes::initialize();
	RendererCompositorStorage::initialize();
	RendererEnvironmentStorage::initialize();
	RendererCompositor::create();

	viewport = memnew(RendererViewport);
	canvas = memnew(RendererCanvasCull);
	RendererSceneCull::initialize();
	RendererCompositor::initialize();
}

void Renderer::finalize()
{
	StandardMaterial3D::finish_shaders();
	RendererSceneCull::finalize();
	memdelete(viewport);
	viewport = nullptr;
	memdelete(canvas);
	canvas = nullptr;
	RendererCompositor::finalize();
	canvas_render = nullptr;
	RendererEnvironmentStorage::finalize();
	RendererCompositorStorage::finalize();
	RendererCameraAttributes::finalize();
	if (data) {
		memdelete(data);
		data = nullptr;
	}
}

void Renderer::sync() {}

void Renderer::tick()
{
	if (Renderer::canvas) {
		Renderer::canvas->tick();
	}
	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::tick();
	}
}

void Renderer::pre_draw(bool p_will_draw)
{
	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::pre_draw(p_will_draw);
	}
}

/* STATE & QUERIES */

double Renderer::get_frame_setup_time_cpu() { return data ? data->backend_frame_setup_time : 0.0; }

bool Renderer::has_changed() { return data && data->backend_changes > 0; }

Color Renderer::get_default_clear_color()
{
	return RendererTextureStorage::get_default_clear_color();
}

void Renderer::set_default_clear_color(const Color& p_color)
{
	RendererTextureStorage::set_default_clear_color(p_color);
}

uint64_t Renderer::get_rendering_info(RSE::RenderingInfo p_info)
{
	if (!Renderer::viewport || !Renderer::canvas_render || !RendererSceneCull::is_initialized()) {
		return 0;
	}

	if (p_info == RSE::RENDERING_INFO_TOTAL_OBJECTS_IN_FRAME) {
		return Renderer::viewport->get_total_objects_drawn();
	}
	else if (p_info == RSE::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME) {
		return Renderer::viewport->get_total_primitives_drawn();
	}
	else if (p_info == RSE::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME) {
		return Renderer::viewport->get_total_draw_calls_used();
	}
	else if (p_info == RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_CANVAS) {
		return Renderer::canvas_render->get_pipeline_compilations(RSE::PIPELINE_SOURCE_CANVAS);
	}
	else if (p_info == RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_MESH) {
		return Renderer::canvas_render->get_pipeline_compilations(RSE::PIPELINE_SOURCE_MESH) +
			   RendererSceneCull::get_pipeline_compilations(RSE::PIPELINE_SOURCE_MESH);
	}
	else if (p_info == RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_SURFACE) {
		return RendererSceneCull::get_pipeline_compilations(RSE::PIPELINE_SOURCE_SURFACE);
	}
	else if (p_info == RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_DRAW) {
		return Renderer::canvas_render->get_pipeline_compilations(RSE::PIPELINE_SOURCE_DRAW) +
			   RendererSceneCull::get_pipeline_compilations(RSE::PIPELINE_SOURCE_DRAW);
	}
	else if (p_info == RSE::RENDERING_INFO_PIPELINE_COMPILATIONS_SPECIALIZATION) {
		return Renderer::canvas_render->get_pipeline_compilations(RSE::PIPELINE_SOURCE_SPECIALIZATION) +
			   RendererSceneCull::get_pipeline_compilations(RSE::PIPELINE_SOURCE_SPECIALIZATION);
	}
	return RendererUtilities::get_rendering_info(p_info);
}

RenderingDeviceEnums::DeviceType Renderer::get_video_adapter_type()
{
	return RendererUtilities::get_video_adapter_type();
}

void Renderer::set_frame_profiling_enabled(bool p_enable)
{
	RendererUtilities::capturing_timestamps = p_enable;
}

uint64_t Renderer::get_frame_profile_frame()
{
	return data ? data->backend_frame_profile_frame : 0;
}

void Renderer::sdfgi_set_debug_probe_select(const Vector3& p_position, const Vector3& p_dir)
{
	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::sdfgi_set_debug_probe_select(p_position, p_dir);
	}
}

void Renderer::set_print_gpu_profile(bool p_enable)
{
	RendererUtilities::capturing_timestamps = p_enable;
	if (data) {
		data->backend_print_gpu_profile = p_enable;
	}
}

RID Renderer::get_test_cube()
{
	if (!data) {
		return RID();
	}
	if (!data->backend_test_cube.is_valid()) {
		data->backend_test_cube = _make_test_cube();
	}
	return data->backend_test_cube;
}

bool Renderer::has_os_feature(const String& p_feature)
{
	return RendererUtilities::has_os_feature(p_feature);
}

void Renderer::set_debug_generate_wireframes(bool p_generate)
{
	RendererUtilities::set_debug_generate_wireframes(p_generate);
}

bool Renderer::is_low_end() { return RendererCompositor::is_low_end(); }

Size2i Renderer::get_maximum_viewport_size()
{
	return RendererUtilities::get_maximum_viewport_size();
}

void Renderer::set_physics_interpolation_enabled(bool p_enabled)
{
	if (Renderer::canvas) {
		Renderer::canvas->set_physics_interpolation_enabled(p_enabled);
	}
	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::set_physics_interpolation_enabled(p_enabled);
	}
}

bool Renderer::is_on_render_thread() { return true; }

void Renderer::global_shader_parameters_clear()
{
	RendererMaterialStorage::global_shader_parameters_clear();
}

void Renderer::global_shader_parameters_load_settings(bool p_load_textures)
{
	RendererMaterialStorage::global_shader_parameters_load_settings(p_load_textures);
}

RID Renderer::texture_2d_create(const Ref<Image>& p_image)
{
	RID ret = RendererTextureStorage::texture_allocate();
	RendererTextureStorage::texture_2d_initialize(ret, p_image);
	return ret;
}

RID Renderer::texture_2d_layered_create(
	const Vector<Ref<Image>>& p_layers, RSE::TextureLayeredType p_layered_type)
{
	RID ret = RendererTextureStorage::texture_allocate();
	RendererTextureStorage::texture_2d_layered_initialize(ret, p_layers, p_layered_type);
	return ret;
}

RID Renderer::texture_3d_create(Image::Format p_format, int p_width, int p_height, int p_depth,
	bool p_mipmaps, const Vector<Ref<Image>>& p_data)
{
	RID ret = RendererTextureStorage::texture_allocate();
	RendererTextureStorage::texture_3d_initialize(
		ret, p_format, p_width, p_height, p_depth, p_mipmaps, p_data);
	return ret;
}

RID Renderer::texture_2d_placeholder_create()
{
	RID ret = RendererTextureStorage::texture_allocate();
	RendererTextureStorage::texture_2d_placeholder_initialize(ret);
	return ret;
}

RID Renderer::texture_2d_layered_placeholder_create(RSE::TextureLayeredType p_layered_type)
{
	RID ret = RendererTextureStorage::texture_allocate();
	RendererTextureStorage::texture_2d_layered_placeholder_initialize(ret, p_layered_type);
	return ret;
}

RID Renderer::texture_3d_placeholder_create()
{
	RID ret = RendererTextureStorage::texture_allocate();
	RendererTextureStorage::texture_3d_placeholder_initialize(ret);
	return ret;
}

RID Renderer::texture_proxy_create(RID p_base)
{
	RID ret = RendererTextureStorage::texture_allocate();
	RendererTextureStorage::texture_proxy_initialize(ret, p_base);
	return ret;
}

RID Renderer::texture_drawable_create(int p_width, int p_height,
	RSE::TextureDrawableFormat p_format, const Color& p_color, bool p_with_mipmaps)
{
	RID ret = RendererTextureStorage::texture_allocate();
	RendererTextureStorage::texture_drawable_initialize(
		ret, p_width, p_height, p_format, p_color, p_with_mipmaps);
	return ret;
}

void Renderer::texture_2d_update(RID p_texture, const Ref<Image>& p_image, int p_layer)
{
	RendererTextureStorage::texture_2d_update(p_texture, p_image, p_layer);
}

void Renderer::texture_3d_update(RID p_texture, const Vector<Ref<Image>>& p_data)
{
	RendererTextureStorage::texture_3d_update(p_texture, p_data);
}

void Renderer::texture_proxy_update(RID p_proxy, RID p_base)
{
	RendererTextureStorage::texture_proxy_update(p_proxy, p_base);
}

Ref<Image> Renderer::texture_2d_get(RID p_texture)
{
	return RendererTextureStorage::texture_2d_get(p_texture);
}

Ref<Image> Renderer::texture_2d_layer_get(RID p_texture, int p_layer)
{
	return RendererTextureStorage::texture_2d_layer_get(p_texture, p_layer);
}

Vector<Ref<Image>> Renderer::texture_3d_get(RID p_texture)
{
	return RendererTextureStorage::texture_3d_get(p_texture);
}

void Renderer::texture_replace(RID p_texture, RID p_by_texture)
{
	RendererTextureStorage::texture_replace(p_texture, p_by_texture);
}

void Renderer::texture_set_size_override(RID p_texture, int p_width, int p_height)
{
	RendererTextureStorage::texture_set_size_override(p_texture, p_width, p_height);
}

void Renderer::texture_set_path(RID p_texture, const String& p_path)
{
	RendererTextureStorage::texture_set_path(p_texture, p_path);
}

RID Renderer::texture_drawable_get_default_material()
{
	return RendererTextureStorage::texture_drawable_get_default_material();
}

void Renderer::texture_drawable_generate_mipmaps(RID p_texture)
{
	RendererTextureStorage::texture_drawable_generate_mipmaps(p_texture);
}

uint64_t Renderer::texture_get_native_handle(RID p_texture, bool p_srgb)
{
	return RendererTextureStorage::texture_get_native_handle(p_texture, p_srgb);
}

void Renderer::canvas_set_modulate(RID p_canvas, const Color& p_color)
{
	Renderer::canvas->canvas_set_modulate(p_canvas, p_color);
}

void Renderer::canvas_set_parent(RID p_canvas, RID p_parent, float p_scale)
{
	Renderer::canvas->canvas_set_parent(p_canvas, p_parent, p_scale);
}

void Renderer::canvas_set_item_repeat(RID p_item, const Point2& p_repeat_size, int p_repeat_times)
{
	Renderer::canvas->canvas_set_item_repeat(p_item, p_repeat_size, p_repeat_times);
}

void Renderer::canvas_texture_set_channel(
	RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture)
{
	Renderer::canvas->canvas_texture_set_channel(p_canvas_texture, p_channel, p_texture);
}

void Renderer::canvas_texture_set_shading_parameters(
	RID p_texture, const Color& p_color, float p_shininess)
{
	Renderer::canvas->canvas_texture_set_shading_parameters(p_texture, p_color, p_shininess);
}

void Renderer::canvas_texture_set_texture_filter(
	RID p_texture, RSE::CanvasItemTextureFilter p_filter)
{
	Renderer::canvas->canvas_texture_set_texture_filter(p_texture, p_filter);
}

void Renderer::canvas_texture_set_texture_repeat(
	RID p_texture, RSE::CanvasItemTextureRepeat p_repeat)
{
	Renderer::canvas->canvas_texture_set_texture_repeat(p_texture, p_repeat);
}

void Renderer::canvas_item_set_parent(RID p_item, RID p_parent)
{
	Renderer::canvas->canvas_item_set_parent(p_item, p_parent);
}

void Renderer::canvas_item_set_visible(RID p_item, bool p_visible)
{
	Renderer::canvas->canvas_item_set_visible(p_item, p_visible);
}

void Renderer::canvas_item_set_transform(RID p_item, const Transform2D& p_transform)
{
	Renderer::canvas->canvas_item_set_transform(p_item, p_transform);
}

void Renderer::canvas_item_set_clip(RID p_item, bool p_clip)
{
	Renderer::canvas->canvas_item_set_clip(p_item, p_clip);
}

void Renderer::canvas_item_set_custom_rect(RID p_item, bool p_custom_rect, const Rect2& p_rect)
{
	Renderer::canvas->canvas_item_set_custom_rect(p_item, p_custom_rect, p_rect);
}

void Renderer::canvas_item_set_modulate(RID p_item, const Color& p_color)
{
	Renderer::canvas->canvas_item_set_modulate(p_item, p_color);
}

void Renderer::canvas_item_set_self_modulate(RID p_item, const Color& p_color)
{
	Renderer::canvas->canvas_item_set_self_modulate(p_item, p_color);
}

void Renderer::canvas_item_set_draw_behind_parent(RID p_item, bool p_enable)
{
	Renderer::canvas->canvas_item_set_draw_behind_parent(p_item, p_enable);
}

void Renderer::canvas_item_set_use_identity_transform(RID p_item, bool p_enable)
{
	Renderer::canvas->canvas_item_set_use_identity_transform(p_item, p_enable);
}

void Renderer::canvas_item_set_sort_children_by_y(RID p_item, bool p_enable)
{
	Renderer::canvas->canvas_item_set_sort_children_by_y(p_item, p_enable);
}

void Renderer::canvas_item_set_z_index(RID p_item, int p_z)
{
	Renderer::canvas->canvas_item_set_z_index(p_item, p_z);
}

void Renderer::canvas_item_set_z_as_relative_to_parent(RID p_item, bool p_enable)
{
	Renderer::canvas->canvas_item_set_z_as_relative_to_parent(p_item, p_enable);
}

void Renderer::canvas_item_set_copy_to_backbuffer(RID p_item, bool p_enable, const Rect2& p_rect)
{
	Renderer::canvas->canvas_item_set_copy_to_backbuffer(p_item, p_enable, p_rect);
}

void Renderer::canvas_item_clear(RID p_item) { Renderer::canvas->canvas_item_clear(p_item); }

void Renderer::canvas_item_set_draw_index(RID p_item, int p_index)
{
	Renderer::canvas->canvas_item_set_draw_index(p_item, p_index);
}

void Renderer::canvas_item_set_material(RID p_item, RID p_material)
{
	Renderer::canvas->canvas_item_set_material(p_item, p_material);
}

void Renderer::canvas_item_set_use_parent_material(RID p_item, bool p_enable)
{
	Renderer::canvas->canvas_item_set_use_parent_material(p_item, p_enable);
}

void Renderer::canvas_item_set_canvas_group_mode(RID p_item, RSE::CanvasGroupMode p_mode,
	float p_clear_margin, bool p_fit_empty, float p_fit_margin, bool p_blur_mipmaps)
{
	Renderer::canvas->canvas_item_set_canvas_group_mode(
		p_item, p_mode, p_clear_margin, p_fit_empty, p_fit_margin, p_blur_mipmaps);
}

void Renderer::canvas_item_set_interpolated(RID p_item, bool p_interpolated)
{
	Renderer::canvas->canvas_item_set_interpolated(p_item, p_interpolated);
}

void Renderer::canvas_item_reset_physics_interpolation(RID p_item)
{
	Renderer::canvas->canvas_item_reset_physics_interpolation(p_item);
}

void Renderer::canvas_item_set_light_mask(RID p_item, int p_mask)
{
	Renderer::canvas->canvas_item_set_light_mask(p_item, p_mask);
}

void Renderer::canvas_item_set_visibility_layer(RID p_item, uint32_t p_visibility_layer)
{
	Renderer::canvas->canvas_item_set_visibility_layer(p_item, p_visibility_layer);
}

void Renderer::canvas_item_set_default_texture_filter(
	RID p_item, RSE::CanvasItemTextureFilter p_filter)
{
	Renderer::canvas->canvas_item_set_default_texture_filter(p_item, p_filter);
}

void Renderer::canvas_item_add_line(RID p_item, const Point2& p_from, const Point2& p_to,
	const Color& p_color, float p_width, bool p_antialiased)
{
	Renderer::canvas->canvas_item_add_line(p_item, p_from, p_to, p_color, p_width, p_antialiased);
}

void Renderer::canvas_item_add_polyline(RID p_item, const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, float p_width, bool p_antialiased)
{
	Renderer::canvas->canvas_item_add_polyline(p_item, p_points, p_colors, p_width, p_antialiased);
}

void Renderer::canvas_item_add_multiline(RID p_item, const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, float p_width, bool p_antialiased)
{
	Renderer::canvas->canvas_item_add_multiline(p_item, p_points, p_colors, p_width, p_antialiased);
}

void Renderer::canvas_item_add_rect(
	RID p_item, const Rect2& p_rect, const Color& p_color, bool p_antialiased)
{
	Renderer::canvas->canvas_item_add_rect(p_item, p_rect, p_color, p_antialiased);
}

void Renderer::canvas_item_add_circle(
	RID p_item, const Point2& p_pos, float p_radius, const Color& p_color, bool p_antialiased)
{
	Renderer::canvas->canvas_item_add_circle(p_item, p_pos, p_radius, p_color, p_antialiased);
}

void Renderer::canvas_item_add_ellipse(RID p_item, const Point2& p_pos, float p_major,
	float p_minor, const Color& p_color, bool p_antialiased)
{
	Renderer::canvas->canvas_item_add_ellipse(p_item, p_pos, p_major, p_minor, p_color, p_antialiased);
}

void Renderer::canvas_item_add_texture_rect(RID p_item, const Rect2& p_rect, RID p_texture,
	bool p_tile, const Color& p_modulate, bool p_transpose)
{
	Renderer::canvas->canvas_item_add_texture_rect(
		p_item, p_rect, p_texture, p_tile, p_modulate, p_transpose);
}

void Renderer::canvas_item_add_texture_rect_region(RID p_item, const Rect2& p_rect, RID p_texture,
	const Rect2& p_src_rect, const Color& p_modulate, bool p_transpose, bool p_clip_uv)
{
	Renderer::canvas->canvas_item_add_texture_rect_region(
		p_item, p_rect, p_texture, p_src_rect, p_modulate, p_transpose, p_clip_uv);
}

void Renderer::canvas_item_add_msdf_texture_rect_region(RID p_item, const Rect2& p_rect,
	RID p_texture, const Rect2& p_src_rect, const Color& p_modulate, int p_outline_size,
	float p_px_range, float p_scale)
{
	Renderer::canvas->canvas_item_add_msdf_texture_rect_region(
		p_item, p_rect, p_texture, p_src_rect, p_modulate, p_outline_size, p_px_range, p_scale);
}

void Renderer::canvas_item_add_lcd_texture_rect_region(RID p_item, const Rect2& p_rect,
	RID p_texture, const Rect2& p_src_rect, const Color& p_modulate)
{
	Renderer::canvas->canvas_item_add_lcd_texture_rect_region(
		p_item, p_rect, p_texture, p_src_rect, p_modulate);
}

void Renderer::canvas_item_add_nine_patch(RID p_item, const Rect2& p_rect, const Rect2& p_source,
	RID p_texture, const Vector2& p_topleft, const Vector2& p_bottomright,
	RSE::NinePatchAxisMode p_x_axis_mode, RSE::NinePatchAxisMode p_y_axis_mode, bool p_draw_center,
	const Color& p_modulate)
{
	Renderer::canvas->canvas_item_add_nine_patch(p_item, p_rect, p_source, p_texture, p_topleft,
		p_bottomright, p_x_axis_mode, p_y_axis_mode, p_draw_center, p_modulate);
}

void Renderer::canvas_item_add_primitive(RID p_item, const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, const Vector<Point2>& p_uvs, RID p_texture)
{
	Renderer::canvas->canvas_item_add_primitive(p_item, p_points, p_colors, p_uvs, p_texture);
}

void Renderer::canvas_item_add_polygon(RID p_item, const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, const Vector<Point2>& p_uvs, RID p_texture)
{
	Renderer::canvas->canvas_item_add_polygon(p_item, p_points, p_colors, p_uvs, p_texture);
}

void Renderer::canvas_item_add_triangle_array(RID p_item, const Vector<int>& p_indices,
	const Vector<Point2>& p_points, const Vector<Color>& p_colors, const Vector<Point2>& p_uvs,
	const Vector<int>& p_bones, const Vector<float>& p_weights, RID p_texture, int p_count)
{
	Renderer::canvas->canvas_item_add_triangle_array(
		p_item, p_indices, p_points, p_colors, p_uvs, p_bones, p_weights, p_texture, p_count);
}

void Renderer::canvas_item_add_mesh(RID p_item, const RID& p_mesh, const Transform2D& p_transform,
	const Color& p_modulate, RID p_texture)
{
	Renderer::canvas->canvas_item_add_mesh(p_item, p_mesh, p_transform, p_modulate, p_texture);
}

void Renderer::canvas_item_add_multimesh(RID p_item, RID p_mesh, RID p_texture)
{
	Renderer::canvas->canvas_item_add_multimesh(p_item, p_mesh, p_texture);
}

void Renderer::canvas_item_add_set_transform(RID p_item, const Transform2D& p_transform)
{
	Renderer::canvas->canvas_item_add_set_transform(p_item, p_transform);
}

void Renderer::canvas_item_add_animation_slice(RID p_item, double p_animation_length,
	double p_slice_begin, double p_slice_end, double p_offset)
{
	Renderer::canvas->canvas_item_add_animation_slice(
		p_item, p_animation_length, p_slice_begin, p_slice_end, p_offset);
}

void Renderer::canvas_item_attach_skeleton(RID p_item, RID p_skeleton)
{
	Renderer::canvas->canvas_item_attach_skeleton(p_item, p_skeleton);
}

void Renderer::viewport_set_size(RID p_viewport, int p_width, int p_height, int p_view_count)
{
	Renderer::viewport->viewport_set_size(p_viewport, p_width, p_height, p_view_count);
}

void Renderer::viewport_set_active(RID p_viewport, bool p_active)
{
	Renderer::viewport->viewport_set_active(p_viewport, p_active);
}

void Renderer::viewport_set_parent_viewport(RID p_viewport, RID p_parent_viewport)
{
	Renderer::viewport->viewport_set_parent_viewport(p_viewport, p_parent_viewport);
}

void Renderer::viewport_attach_to_screen(
	RID p_viewport, const Rect2& p_rect, DisplayServerEnums::WindowID p_screen)
{
	Renderer::viewport->viewport_attach_to_screen(p_viewport, p_rect, p_screen);
}

void Renderer::viewport_set_render_direct_to_screen(RID p_viewport, bool p_enable)
{
	Renderer::viewport->viewport_set_render_direct_to_screen(p_viewport, p_enable);
}

void Renderer::viewport_set_update_mode(RID p_viewport, RSE::ViewportUpdateMode p_mode)
{
	Renderer::viewport->viewport_set_update_mode(p_viewport, p_mode);
}

RSE::ViewportUpdateMode Renderer::viewport_get_update_mode(RID p_viewport)
{
	return Renderer::viewport->viewport_get_update_mode(p_viewport);
}

void Renderer::viewport_set_clear_mode(RID p_viewport, RSE::ViewportClearMode p_clear_mode)
{
	Renderer::viewport->viewport_set_clear_mode(p_viewport, p_clear_mode);
}

RID Renderer::viewport_get_render_target(RID p_viewport)
{
	return Renderer::viewport->viewport_get_render_target(p_viewport);
}

RID Renderer::viewport_get_texture(RID p_viewport)
{
	return Renderer::viewport->viewport_get_texture(p_viewport);
}

void Renderer::viewport_set_disable_3d(RID p_viewport, bool p_disable)
{
	Renderer::viewport->viewport_set_disable_3d(p_viewport, p_disable);
}

void Renderer::viewport_set_disable_2d(RID p_viewport, bool p_disable)
{
	Renderer::viewport->viewport_set_disable_2d(p_viewport, p_disable);
}

void Renderer::viewport_attach_camera(RID p_viewport, RID p_camera)
{
	Renderer::viewport->viewport_attach_camera(p_viewport, p_camera);
}

void Renderer::viewport_set_scenario(RID p_viewport, RID p_scenario)
{
	Renderer::viewport->viewport_set_scenario(p_viewport, p_scenario);
}

void Renderer::viewport_attach_canvas(RID p_viewport, RID p_canvas)
{
	Renderer::viewport->viewport_attach_canvas(p_viewport, p_canvas);
}

void Renderer::viewport_remove_canvas(RID p_viewport, RID p_canvas)
{
	Renderer::viewport->viewport_remove_canvas(p_viewport, p_canvas);
}

void Renderer::viewport_set_canvas_transform(
	RID p_viewport, RID p_canvas, const Transform2D& p_offset)
{
	Renderer::viewport->viewport_set_canvas_transform(p_viewport, p_canvas, p_offset);
}

void Renderer::viewport_set_transparent_background(RID p_viewport, bool p_enabled)
{
	Renderer::viewport->viewport_set_transparent_background(p_viewport, p_enabled);
}

void Renderer::viewport_set_use_hdr_2d(RID p_viewport, bool p_use_hdr)
{
	Renderer::viewport->viewport_set_use_hdr_2d(p_viewport, p_use_hdr);
}

bool Renderer::viewport_is_using_hdr_2d(RID p_viewport)
{
	return Renderer::viewport->viewport_is_using_hdr_2d(p_viewport);
}

void Renderer::viewport_set_snap_2d_transforms_to_pixel(RID p_viewport, bool p_enabled)
{
	Renderer::viewport->viewport_set_snap_2d_transforms_to_pixel(p_viewport, p_enabled);
}

void Renderer::viewport_set_snap_2d_vertices_to_pixel(RID p_viewport, bool p_enabled)
{
	Renderer::viewport->viewport_set_snap_2d_vertices_to_pixel(p_viewport, p_enabled);
}

void Renderer::viewport_set_global_canvas_transform(RID p_viewport, const Transform2D& p_transform)
{
	Renderer::viewport->viewport_set_global_canvas_transform(p_viewport, p_transform);
}

void Renderer::viewport_set_canvas_stacking(
	RID p_viewport, RID p_canvas, int p_layer, int p_sublayer)
{
	Renderer::viewport->viewport_set_canvas_stacking(p_viewport, p_canvas, p_layer, p_sublayer);
}

void Renderer::viewport_set_sdf_oversize_and_scale(
	RID p_viewport, RSE::ViewportSDFOversize p_oversize, RSE::ViewportSDFScale p_scale)
{
	Renderer::viewport->viewport_set_sdf_oversize_and_scale(p_viewport, p_oversize, p_scale);
}

void Renderer::viewport_set_positional_shadow_atlas_size(RID p_viewport, int p_size, bool p_16_bits)
{
	Renderer::viewport->viewport_set_positional_shadow_atlas_size(p_viewport, p_size, p_16_bits);
}

void Renderer::viewport_set_positional_shadow_atlas_quadrant_subdivision(
	RID p_viewport, int p_quadrant, int p_subdiv)
{
	Renderer::viewport->viewport_set_positional_shadow_atlas_quadrant_subdivision(
		p_viewport, p_quadrant, p_subdiv);
}

void Renderer::viewport_set_msaa_3d(RID p_viewport, RSE::ViewportMSAA p_msaa)
{
	Renderer::viewport->viewport_set_msaa_3d(p_viewport, p_msaa);
}

void Renderer::viewport_set_msaa_2d(RID p_viewport, RSE::ViewportMSAA p_msaa)
{
	Renderer::viewport->viewport_set_msaa_2d(p_viewport, p_msaa);
}

void Renderer::viewport_set_screen_space_aa(RID p_viewport, RSE::ViewportScreenSpaceAA p_mode)
{
	Renderer::viewport->viewport_set_screen_space_aa(p_viewport, p_mode);
}

void Renderer::viewport_set_use_taa(RID p_viewport, bool p_use_taa)
{
	Renderer::viewport->viewport_set_use_taa(p_viewport, p_use_taa);
}

void Renderer::viewport_set_use_debanding(RID p_viewport, bool p_use_debanding)
{
	Renderer::viewport->viewport_set_use_debanding(p_viewport, p_use_debanding);
}

void Renderer::viewport_set_mesh_lod_threshold(RID p_viewport, float p_pixels)
{
	Renderer::viewport->viewport_set_mesh_lod_threshold(p_viewport, p_pixels);
}

int Renderer::viewport_get_render_info(
	RID p_viewport, RSE::ViewportRenderInfoType p_type, RSE::ViewportRenderInfo p_info)
{
	return Renderer::viewport->viewport_get_render_info(p_viewport, p_type, p_info);
}

void Renderer::viewport_set_debug_draw(RID p_viewport, RSE::ViewportDebugDraw p_draw)
{
	Renderer::viewport->viewport_set_debug_draw(p_viewport, p_draw);
}

void Renderer::viewport_set_measure_render_time(RID p_viewport, bool p_enable)
{
	Renderer::viewport->viewport_set_measure_render_time(p_viewport, p_enable);
}

double Renderer::viewport_get_measured_render_time_cpu(RID p_viewport)
{
	return Renderer::viewport->viewport_get_measured_render_time_cpu(p_viewport);
}

double Renderer::viewport_get_measured_render_time_gpu(RID p_viewport)
{
	return Renderer::viewport->viewport_get_measured_render_time_gpu(p_viewport);
}

RID Renderer::viewport_find_from_screen_attachment(DisplayServerEnums::WindowID p_id)
{
	return Renderer::viewport->viewport_find_from_screen_attachment(p_id);
}

void Renderer::viewport_set_scaling_3d_mode(
	RID p_viewport, RSE::ViewportScaling3DMode p_scaling_3d_mode)
{
	Renderer::viewport->viewport_set_scaling_3d_mode(p_viewport, p_scaling_3d_mode);
}

void Renderer::viewport_set_scaling_3d_scale(RID p_viewport, float p_scaling_3d_scale)
{
	Renderer::viewport->viewport_set_scaling_3d_scale(p_viewport, p_scaling_3d_scale);
}

void Renderer::viewport_set_fsr_sharpness(RID p_viewport, float p_fsr_sharpness)
{
	Renderer::viewport->viewport_set_fsr_sharpness(p_viewport, p_fsr_sharpness);
}

void Renderer::viewport_set_texture_mipmap_bias(RID p_viewport, float p_texture_mipmap_bias)
{
	Renderer::viewport->viewport_set_texture_mipmap_bias(p_viewport, p_texture_mipmap_bias);
}

void Renderer::viewport_set_anisotropic_filtering_level(
	RID p_viewport, RSE::ViewportAnisotropicFiltering p_anisotropic_filtering_level)
{
	Renderer::viewport->viewport_set_anisotropic_filtering_level(
		p_viewport, p_anisotropic_filtering_level);
}

void Renderer::viewport_set_canvas_cull_mask(RID p_viewport, uint32_t p_canvas_cull_mask)
{
	Renderer::viewport->viewport_set_canvas_cull_mask(p_viewport, p_canvas_cull_mask);
}

void Renderer::viewport_set_vrs_update_mode(RID p_viewport, RSE::ViewportVRSUpdateMode p_mode)
{
	Renderer::viewport->viewport_set_vrs_update_mode(p_viewport, p_mode);
}

void Renderer::viewport_set_vrs_texture(RID p_viewport, RID p_texture)
{
	Renderer::viewport->viewport_set_vrs_texture(p_viewport, p_texture);
}

void Renderer::scenario_set_environment(RID p_scenario, RID p_environment)
{
	RendererSceneCull::scenario_set_environment(p_scenario, p_environment);
}

void Renderer::scenario_set_fallback_environment(RID p_scenario, RID p_environment)
{
	RendererSceneCull::scenario_set_fallback_environment(p_scenario, p_environment);
}

void Renderer::scenario_set_camera_attributes(RID p_scenario, RID p_camera_attributes)
{
	RendererSceneCull::scenario_set_camera_attributes(p_scenario, p_camera_attributes);
}

void Renderer::scenario_set_compositor(RID p_scenario, RID p_compositor)
{
	RendererSceneCull::scenario_set_compositor(p_scenario, p_compositor);
}

void Renderer::instance_set_base(RID p_instance, RID p_base)
{
	RendererSceneCull::instance_set_base(p_instance, p_base);
}

void Renderer::instance_set_scenario(RID p_instance, RID p_scenario)
{
	RendererSceneCull::instance_set_scenario(p_instance, p_scenario);
}

void Renderer::instance_set_layer_mask(RID p_instance, uint32_t p_mask)
{
	RendererSceneCull::instance_set_layer_mask(p_instance, p_mask);
}

void Renderer::instance_set_pivot_data(
	RID p_instance, float p_sorting_offset, bool p_use_aabb_center)
{
	RendererSceneCull::instance_set_pivot_data(p_instance, p_sorting_offset, p_use_aabb_center);
}

void Renderer::instance_set_transform(RID p_instance, const Transform3D& p_transform)
{
	RendererSceneCull::instance_set_transform(p_instance, p_transform);
}

void Renderer::instance_set_blend_shape_weight(RID p_instance, int p_shape, float p_weight)
{
	RendererSceneCull::instance_set_blend_shape_weight(p_instance, p_shape, p_weight);
}

void Renderer::instance_set_surface_override_material(RID p_instance, int p_surface, RID p_material)
{
	RendererSceneCull::instance_set_surface_override_material(p_instance, p_surface, p_material);
}

void Renderer::instance_set_visible(RID p_instance, bool p_visible)
{
	RendererSceneCull::instance_set_visible(p_instance, p_visible);
}

void Renderer::instance_teleport(RID p_instance) { RendererSceneCull::instance_teleport(p_instance); }

void Renderer::instance_attach_skeleton(RID p_instance, RID p_skeleton)
{
	RendererSceneCull::instance_attach_skeleton(p_instance, p_skeleton);
}

void Renderer::instance_set_extra_visibility_margin(RID p_instance, real_t p_margin)
{
	RendererSceneCull::instance_set_extra_visibility_margin(p_instance, p_margin);
}

void Renderer::instance_geometry_set_flag(
	RID p_instance, RSE::InstanceFlags p_flags, bool p_enabled)
{
	RendererSceneCull::instance_geometry_set_flag(p_instance, p_flags, p_enabled);
}

void Renderer::instance_geometry_set_cast_shadows_setting(
	RID p_instance, RSE::ShadowCastingSetting p_shadow_casting_setting)
{
	RendererSceneCull::instance_geometry_set_cast_shadows_setting(p_instance, p_shadow_casting_setting);
}

void Renderer::instance_geometry_set_material_override(RID p_instance, RID p_material)
{
	RendererSceneCull::instance_geometry_set_material_override(p_instance, p_material);
}

void Renderer::instance_geometry_set_material_overlay(RID p_instance, RID p_material)
{
	RendererSceneCull::instance_geometry_set_material_overlay(p_instance, p_material);
}

void Renderer::instance_geometry_set_lod_bias(RID p_instance, float p_lod_bias)
{
	RendererSceneCull::instance_geometry_set_lod_bias(p_instance, p_lod_bias);
}

void Renderer::camera_set_perspective(
	RID p_camera, float p_fovy_degrees, float p_z_near, float p_z_far)
{
	RendererSceneCull::camera_set_perspective(p_camera, p_fovy_degrees, p_z_near, p_z_far);
}

void Renderer::camera_set_orthogonal(RID p_camera, float p_size, float p_z_near, float p_z_far)
{
	RendererSceneCull::camera_set_orthogonal(p_camera, p_size, p_z_near, p_z_far);
}

void Renderer::camera_set_frustum(
	RID p_camera, float p_size, Vector2 p_offset, float p_z_near, float p_z_far)
{
	RendererSceneCull::camera_set_frustum(p_camera, p_size, p_offset, p_z_near, p_z_far);
}

void Renderer::camera_set_transform(RID p_camera, const Transform3D& p_transform)
{
	RendererSceneCull::camera_set_transform(p_camera, p_transform);
}

void Renderer::camera_set_cull_mask(RID p_camera, uint32_t p_layers)
{
	RendererSceneCull::camera_set_cull_mask(p_camera, p_layers);
}

void Renderer::camera_set_environment(RID p_camera, RID p_env)
{
	RendererSceneCull::camera_set_environment(p_camera, p_env);
}

void Renderer::camera_set_camera_attributes(RID p_camera, RID p_attributes)
{
	RendererSceneCull::camera_set_camera_attributes(p_camera, p_attributes);
}

void Renderer::camera_set_compositor(RID p_camera, RID p_compositor)
{
	RendererSceneCull::camera_set_compositor(p_camera, p_compositor);
}

void Renderer::camera_set_use_vertical_aspect(RID p_camera, bool p_enable)
{
	RendererSceneCull::camera_set_use_vertical_aspect(p_camera, p_enable);
}

RID Renderer::mesh_create()
{
	RID ret = RendererMeshStorage::mesh_allocate();
	RendererMeshStorage::mesh_initialize(ret);
	return ret;
}

void Renderer::mesh_add_surface(RID p_mesh, const RenderingServerTypes::SurfaceData& p_surface)
{
	RendererMeshStorage::mesh_add_surface(p_mesh, p_surface);
}

void Renderer::mesh_set_blend_shape_count(RID p_mesh, int p_blend_shape_count)
{
	RendererMeshStorage::mesh_set_blend_shape_count(p_mesh, p_blend_shape_count);
}

void Renderer::mesh_set_blend_shape_mode(RID p_mesh, RSE::BlendShapeMode p_mode)
{
	RendererMeshStorage::mesh_set_blend_shape_mode(p_mesh, p_mode);
}

void Renderer::mesh_set_custom_aabb(RID p_mesh, const AABB& p_aabb)
{
	RendererMeshStorage::mesh_set_custom_aabb(p_mesh, p_aabb);
}

void Renderer::mesh_set_path(RID p_mesh, const String& p_path)
{
	RendererMeshStorage::mesh_set_path(p_mesh, p_path);
}

void Renderer::mesh_set_shadow_mesh(RID p_mesh, RID p_shadow_mesh)
{
	RendererMeshStorage::mesh_set_shadow_mesh(p_mesh, p_shadow_mesh);
}

void Renderer::mesh_clear(RID p_mesh) { RendererMeshStorage::mesh_clear(p_mesh); }

void Renderer::mesh_surface_set_material(RID p_mesh, int p_surface, RID p_material)
{
	RendererMeshStorage::mesh_surface_set_material(p_mesh, p_surface, p_material);
}

void Renderer::mesh_surface_update_vertex_region(
	RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
	RendererMeshStorage::mesh_surface_update_vertex_region(p_mesh, p_surface, p_offset, p_data);
}

void Renderer::mesh_surface_update_attribute_region(
	RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
	RendererMeshStorage::mesh_surface_update_attribute_region(p_mesh, p_surface, p_offset, p_data);
}

void Renderer::mesh_surface_update_skin_region(
	RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
	RendererMeshStorage::mesh_surface_update_skin_region(p_mesh, p_surface, p_offset, p_data);
}

RenderingServerTypes::SurfaceData Renderer::mesh_get_surface(RID p_mesh, int p_surface)
{
	return RendererMeshStorage::mesh_get_surface(p_mesh, p_surface);
}

RID Renderer::shader_create()
{
	RID ret = RendererMaterialStorage::shader_allocate();
	RendererMaterialStorage::shader_initialize(ret, false);
	return ret;
}

RID Renderer::shader_create_from_code(const String& p_code, const String& p_path_hint)
{
	RID shader = RendererMaterialStorage::shader_allocate();
	RendererMaterialStorage::shader_initialize(shader, false);
	RendererMaterialStorage::shader_set_path_hint(shader, p_path_hint);
	RendererMaterialStorage::shader_set_code(shader, p_code);
	return shader;
}

void Renderer::shader_set_code(RID p_shader, const String& p_code)
{
	RendererMaterialStorage::shader_set_code(p_shader, p_code);
}

void Renderer::shader_set_path_hint(RID p_shader, const String& p_path)
{
	RendererMaterialStorage::shader_set_path_hint(p_shader, p_path);
}

void Renderer::shader_set_default_texture_parameter(
	RID p_shader, const String& p_name, RID p_texture, int p_index)
{
	RendererMaterialStorage::shader_set_default_texture_parameter(
		p_shader, p_name, p_texture, p_index);
}

RID Renderer::material_create()
{
	RID ret = RendererMaterialStorage::material_allocate();
	RendererMaterialStorage::material_initialize(ret);
	return ret;
}

void Renderer::material_set_shader(RID p_shader_material, RID p_shader)
{
	RendererMaterialStorage::material_set_shader(p_shader_material, p_shader);
}

void Renderer::material_set_param_ubo(RID p_material, const uint8_t* p_data, uint32_t p_size)
{
	RendererMaterialStorage::material_set_param_ubo(p_material, p_data, p_size);
}

void Renderer::material_set_render_priority(RID p_material, int priority)
{
	RendererMaterialStorage::material_set_render_priority(p_material, priority);
}

void Renderer::material_set_next_pass(RID p_material, RID p_next_material)
{
	RendererMaterialStorage::material_set_next_pass(p_material, p_next_material);
}

void Renderer::material_set_use_debanding(bool p_enable)
{
	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::material_set_use_debanding(p_enable);
	}
}

void Renderer::free_rid(RID p_rid)
{
	if (!p_rid.is_valid()) {
		return;
	}

	if (Renderer::viewport && Renderer::viewport->free(p_rid)) {
		return;
	}
	if (RendererSceneCull::is_initialized() && RendererSceneCull::free(p_rid)) {
		return;
	}
	if (RendererUtilities::free(p_rid)) {
		return;
	}
}

RID Renderer::canvas_create()
{
	RID ret = Renderer::canvas->canvas_allocate();
	Renderer::canvas->canvas_initialize(ret);
	return ret;
}

RID Renderer::canvas_texture_create()
{
	RID ret = Renderer::canvas->canvas_texture_allocate();
	Renderer::canvas->canvas_texture_initialize(ret);
	return ret;
}

RID Renderer::canvas_item_create()
{
	RID ret = Renderer::canvas->canvas_item_allocate();
	Renderer::canvas->canvas_item_initialize(ret);
	return ret;
}

RID Renderer::canvas_light_create()
{
	RID ret = Renderer::canvas->canvas_light_allocate();
	Renderer::canvas->canvas_light_initialize(ret);
	return ret;
}

RID Renderer::canvas_light_occluder_create()
{
	RID ret = Renderer::canvas->canvas_light_occluder_allocate();
	Renderer::canvas->canvas_light_occluder_initialize(ret);
	return ret;
}

RID Renderer::canvas_occluder_polygon_create()
{
	RID ret = Renderer::canvas->canvas_occluder_polygon_allocate();
	Renderer::canvas->canvas_occluder_polygon_initialize(ret);
	return ret;
}

RID Renderer::viewport_create()
{
	RID ret = Renderer::viewport->viewport_allocate();
	Renderer::viewport->viewport_initialize(ret);
	return ret;
}

RID Renderer::scenario_create()
{
	RID ret = RendererSceneCull::scenario_allocate();
	RendererSceneCull::scenario_initialize(ret);
	return ret;
}

RID Renderer::instance_create()
{
	RID ret = RendererSceneCull::instance_allocate();
	RendererSceneCull::instance_initialize(ret);
	return ret;
}

RID Renderer::camera_create()
{
	RID ret = RendererSceneCull::camera_allocate();
	RendererSceneCull::camera_initialize(ret);
	return ret;
}

String Renderer::get_video_adapter_name() { return RendererUtilities::get_video_adapter_name(); }

String Renderer::get_video_adapter_vendor()
{
	return RendererUtilities::get_video_adapter_vendor();
}

String Renderer::get_video_adapter_api_version()
{
	return RendererUtilities::get_video_adapter_api_version();
}

void Renderer::set_boot_image_with_stretch(const Ref<Image>& p_image, const Color& p_color,
	RSE::SplashStretchMode p_mode, bool p_use_filter)
{
	if (RendererCompositor::is_initialized()) {
		RendererCompositor::set_boot_image_with_stretch(p_image, p_color, p_mode, p_use_filter);
	}
}

void Renderer::canvas_light_occluder_set_interpolated(RID p_occluder, bool p_interpolated)
{
	Renderer::canvas->canvas_light_occluder_set_interpolated(p_occluder, p_interpolated);
}

void Renderer::canvas_light_occluder_reset_physics_interpolation(RID p_occluder)
{
	Renderer::canvas->canvas_light_occluder_reset_physics_interpolation(p_occluder);
}

void Renderer::canvas_light_occluder_attach_to_canvas(RID p_occluder, RID p_canvas)
{
	Renderer::canvas->canvas_light_occluder_attach_to_canvas(p_occluder, p_canvas);
}

void Renderer::canvas_light_occluder_set_transform(RID p_occluder, const Transform2D& p_xform)
{
	Renderer::canvas->canvas_light_occluder_set_transform(p_occluder, p_xform);
}

void Renderer::canvas_light_occluder_set_light_mask(RID p_occluder, int p_mask)
{
	Renderer::canvas->canvas_light_occluder_set_light_mask(p_occluder, p_mask);
}

void Renderer::canvas_light_occluder_set_as_sdf_collision(RID p_occluder, bool p_enable)
{
	Renderer::canvas->canvas_light_occluder_set_as_sdf_collision(p_occluder, p_enable);
}

void Renderer::canvas_occluder_polygon_set_shape(
	RID p_polygon, const Vector<Vector2>& p_shape, bool p_closed)
{
	Renderer::canvas->canvas_occluder_polygon_set_shape(p_polygon, p_shape, p_closed);
}

void Renderer::canvas_occluder_polygon_set_cull_mode(
	RID p_polygon, RSE::CanvasOccluderPolygonCullMode p_mode)
{
	Renderer::canvas->canvas_occluder_polygon_set_cull_mode(p_polygon, p_mode);
}

Rect2 Renderer::_debug_canvas_item_get_rect(RID p_item)
{
	return Renderer::canvas ? Renderer::canvas->_debug_canvas_item_get_rect(p_item) : Rect2();
}

void Renderer::canvas_light_set_texture_offset(RID p_light, const Vector2& p_offset)
{
	Renderer::canvas->canvas_light_set_texture_offset(p_light, p_offset);
}

void Renderer::canvas_light_attach_to_canvas(RID p_light, RID p_canvas)
{
	Renderer::canvas->canvas_light_attach_to_canvas(p_light, p_canvas);
}

void Renderer::canvas_light_set_transform(RID p_light, const Transform2D& p_transform)
{
	Renderer::canvas->canvas_light_set_transform(p_light, p_transform);
}

void Renderer::canvas_light_set_texture_scale(RID p_light, float p_scale)
{
	Renderer::canvas->canvas_light_set_texture_scale(p_light, p_scale);
}

void Renderer::canvas_light_set_mode(RID p_light, RSE::CanvasLightMode p_mode)
{
	Renderer::canvas->canvas_light_set_mode(p_light, p_mode);
}

void Renderer::canvas_light_set_directional_distance(RID p_light, float p_distance)
{
	Renderer::canvas->canvas_light_set_directional_distance(p_light, p_distance);
}

void Renderer::canvas_light_set_interpolated(RID p_light, bool p_interpolated)
{
	Renderer::canvas->canvas_light_set_interpolated(p_light, p_interpolated);
}

void Renderer::canvas_light_set_enabled(RID p_light, bool p_enabled)
{
	Renderer::canvas->canvas_light_set_enabled(p_light, p_enabled);
}

void Renderer::canvas_light_set_color(RID p_light, const Color& p_color)
{
	Renderer::canvas->canvas_light_set_color(p_light, p_color);
}

void Renderer::canvas_light_set_height(RID p_light, float p_height)
{
	Renderer::canvas->canvas_light_set_height(p_light, p_height);
}

void Renderer::canvas_light_set_energy(RID p_light, float p_energy)
{
	Renderer::canvas->canvas_light_set_energy(p_light, p_energy);
}

void Renderer::canvas_light_set_z_range(RID p_light, int p_min_z, int p_max_z)
{
	Renderer::canvas->canvas_light_set_z_range(p_light, p_min_z, p_max_z);
}

void Renderer::canvas_light_set_layer_range(RID p_light, int p_min_layer, int p_max_layer)
{
	Renderer::canvas->canvas_light_set_layer_range(p_light, p_min_layer, p_max_layer);
}

void Renderer::canvas_light_set_item_cull_mask(RID p_light, int p_mask)
{
	Renderer::canvas->canvas_light_set_item_cull_mask(p_light, p_mask);
}

void Renderer::canvas_light_set_item_shadow_cull_mask(RID p_light, int p_mask)
{
	Renderer::canvas->canvas_light_set_item_shadow_cull_mask(p_light, p_mask);
}

void Renderer::canvas_light_set_shadow_enabled(RID p_light, bool p_enabled)
{
	Renderer::canvas->canvas_light_set_shadow_enabled(p_light, p_enabled);
}

void Renderer::canvas_light_set_shadow_filter(RID p_light, RSE::CanvasLightShadowFilter p_filter)
{
	Renderer::canvas->canvas_light_set_shadow_filter(p_light, p_filter);
}

void Renderer::canvas_light_set_shadow_color(RID p_light, const Color& p_color)
{
	Renderer::canvas->canvas_light_set_shadow_color(p_light, p_color);
}

void Renderer::canvas_light_set_blend_mode(RID p_light, RSE::CanvasLightBlendMode p_mode)
{
	Renderer::canvas->canvas_light_set_blend_mode(p_light, p_mode);
}

void Renderer::canvas_light_reset_physics_interpolation(RID p_light)
{
	Renderer::canvas->canvas_light_reset_physics_interpolation(p_light);
}

void Renderer::canvas_light_set_shadow_smooth(RID p_light, float p_smooth)
{
	Renderer::canvas->canvas_light_set_shadow_smooth(p_light, p_smooth);
}

RID Renderer::lightmap_create()
{
	RID ret = RendererLightStorage::lightmap_allocate();
	RendererLightStorage::lightmap_initialize(ret);
	return ret;
}

PackedVector3Array Renderer::lightmap_get_probe_capture_points(RID p_lightmap)
{
	return RendererLightStorage::lightmap_get_probe_capture_points(p_lightmap);
}

PackedColorArray Renderer::lightmap_get_probe_capture_sh(RID p_lightmap)
{
	return RendererLightStorage::lightmap_get_probe_capture_sh(p_lightmap);
}

PackedInt32Array Renderer::lightmap_get_probe_capture_tetrahedra(RID p_lightmap)
{
	return RendererLightStorage::lightmap_get_probe_capture_tetrahedra(p_lightmap);
}

PackedInt32Array Renderer::lightmap_get_probe_capture_bsp_tree(RID p_lightmap)
{
	return RendererLightStorage::lightmap_get_probe_capture_bsp_tree(p_lightmap);
}

void Renderer::lightmap_set_probe_capture_data(RID p_lightmap, const PackedVector3Array& p_points,
	const PackedColorArray& p_sh, const PackedInt32Array& p_tetrahedra,
	const PackedInt32Array& p_bsp_tree)
{
	RendererLightStorage::lightmap_set_probe_capture_data(
		p_lightmap, p_points, p_sh, p_tetrahedra, p_bsp_tree);
}

void Renderer::lightmap_set_probe_bounds(RID p_lightmap, const AABB& p_bounds)
{
	RendererLightStorage::lightmap_set_probe_bounds(p_lightmap, p_bounds);
}

void Renderer::lightmap_set_probe_interior(RID p_lightmap, bool p_interior)
{
	RendererLightStorage::lightmap_set_probe_interior(p_lightmap, p_interior);
}

void Renderer::lightmap_set_baked_exposure_normalization(RID p_lightmap, float p_normalization)
{
	RendererLightStorage::lightmap_set_baked_exposure_normalization(p_lightmap, p_normalization);
}

void Renderer::lightmap_set_textures(RID p_lightmap, RID p_light, bool p_uses_spherical_harmonics)
{
	RendererLightStorage::lightmap_set_textures(p_lightmap, p_light, p_uses_spherical_harmonics);
}

void Renderer::lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow)
{
	RendererLightStorage::lightmap_set_shadowmask_textures(p_lightmap, p_shadow);
}

void Renderer::lightmap_set_shadowmask_mode(RID p_lightmap, RSE::ShadowmaskMode p_mode)
{
	RendererLightStorage::lightmap_set_shadowmask_mode(p_lightmap, p_mode);
}

RSE::ShadowmaskMode Renderer::lightmap_get_shadowmask_mode(RID p_lightmap)
{
	return RendererLightStorage::lightmap_get_shadowmask_mode(p_lightmap);
}

void Renderer::light_set_negative(RID p_light, bool p_enable)
{
	RendererLightStorage::light_set_negative(p_light, p_enable);
}

void Renderer::light_set_distance_fade(
	RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length)
{
	RendererLightStorage::light_set_distance_fade(p_light, p_enabled, p_begin, p_shadow, p_length);
}

void Renderer::light_set_cull_mask(RID p_light, uint32_t p_mask)
{
	RendererLightStorage::light_set_cull_mask(p_light, p_mask);
}

void Renderer::light_set_reverse_cull_face_mode(RID p_light, bool p_enabled)
{
	RendererLightStorage::light_set_reverse_cull_face_mode(p_light, p_enabled);
}

void Renderer::light_set_shadow_caster_mask(RID p_light, uint32_t p_caster_mask)
{
	RendererLightStorage::light_set_shadow_caster_mask(p_light, p_caster_mask);
}

void Renderer::light_set_bake_mode(RID p_light, RSE::LightBakeMode p_bake_mode)
{
	RendererLightStorage::light_set_bake_mode(p_light, p_bake_mode);
}

void Renderer::light_directional_set_blend_splits(RID p_light, bool p_enable)
{
	RendererLightStorage::light_directional_set_blend_splits(p_light, p_enable);
}

void Renderer::light_directional_set_sky_mode(RID p_light, RSE::LightDirectionalSkyMode p_mode)
{
	RendererLightStorage::light_directional_set_sky_mode(p_light, p_mode);
}

void Renderer::light_omni_set_shadow_mode(RID p_light, RSE::LightOmniShadowMode p_mode)
{
	RendererLightStorage::light_omni_set_shadow_mode(p_light, p_mode);
}

void Renderer::light_area_set_normalize_energy(RID p_light, bool p_enable)
{
	RendererLightStorage::light_area_set_normalize_energy(p_light, p_enable);
}

RID Renderer::camera_attributes_create()
{
	RID ret = RendererCameraAttributes::camera_attributes_allocate();
	RendererCameraAttributes::camera_attributes_initialize(ret);
	return ret;
}

void Renderer::camera_attributes_set_auto_exposure(RID p_camera_attributes, bool p_enable,
	float p_min_sensitivity, float p_max_sensitivity, float p_speed, float p_scale)
{
	RendererCameraAttributes::camera_attributes_set_auto_exposure(
		p_camera_attributes, p_enable, p_min_sensitivity, p_max_sensitivity, p_speed, p_scale);
}

void Renderer::camera_attributes_set_dof_blur(RID p_camera_attributes, bool p_far_enable,
	float p_far_distance, float p_far_transition, bool p_near_enable, float p_near_distance,
	float p_near_transition, float p_amount)
{
	RendererCameraAttributes::camera_attributes_set_dof_blur(p_camera_attributes, p_far_enable,
		p_far_distance, p_far_transition, p_near_enable, p_near_distance, p_near_transition,
		p_amount);
}

void Renderer::camera_attributes_set_exposure(
	RID p_camera_attributes, float p_multiplier, float p_normalization)
{
	RendererCameraAttributes::camera_attributes_set_exposure(
		p_camera_attributes, p_multiplier, p_normalization);
}

RID Renderer::environment_create()
{
	RID ret = RendererSceneCull::environment_allocate();
	RendererSceneCull::environment_initialize(ret);
	return ret;
}

void Renderer::environment_set_background(RID p_env, RSE::EnvironmentBG p_bg)
{
	RendererSceneCull::environment_set_background(p_env, p_bg);
}

void Renderer::environment_set_sky_orientation(RID p_env, const Basis& p_orientation)
{
	RendererSceneCull::environment_set_sky_orientation(p_env, p_orientation);
}

void Renderer::environment_set_fog_depth(RID p_env, float p_curve, float p_begin, float p_end)
{
	RendererSceneCull::environment_set_fog_depth(p_env, p_curve, p_begin, p_end);
}

void Renderer::environment_set_volumetric_fog(RID p_env, bool p_enable, float p_density,
	const Color& p_albedo, const Color& p_emission, float p_emission_energy, float p_anisotropy,
	float p_length, float p_detail_spread, float p_gi_inject, bool p_temporal_reprojection,
	float p_temporal_reprojection_amount, float p_ambient_inject, float p_sky_affect)
{
	RendererSceneCull::environment_set_volumetric_fog(p_env, p_enable, p_density, p_albedo, p_emission,
		p_emission_energy, p_anisotropy, p_length, p_detail_spread, p_gi_inject,
		p_temporal_reprojection, p_temporal_reprojection_amount, p_ambient_inject, p_sky_affect);
}

void Renderer::environment_set_glow(RID p_env, bool p_enable, Vector<float> p_levels,
	float p_intensity, float p_strength, float p_mix, float p_bloom_threshold,
	RSE::EnvironmentGlowBlendMode p_blend_mode, float p_hdr_bleed_threshold,
	float p_hdr_bleed_scale, float p_hdr_luminance_cap, float p_glow_map_strength, RID p_glow_map)
{
	RendererSceneCull::environment_set_glow(p_env, p_enable, p_levels, p_intensity, p_strength, p_mix,
		p_bloom_threshold, p_blend_mode, p_hdr_bleed_threshold, p_hdr_bleed_scale,
		p_hdr_luminance_cap, p_glow_map_strength, p_glow_map);
}

void Renderer::environment_set_sky(RID p_env, RID p_sky)
{
	RendererSceneCull::environment_set_sky(p_env, p_sky);
}

void Renderer::environment_set_sky_custom_fov(RID p_env, float p_scale)
{
	RendererSceneCull::environment_set_sky_custom_fov(p_env, p_scale);
}

void Renderer::environment_set_bg_color(RID p_env, const Color& p_color)
{
	RendererSceneCull::environment_set_bg_color(p_env, p_color);
}

void Renderer::environment_set_bg_energy(RID p_env, float p_energy, float p_multiplier)
{
	RendererSceneCull::environment_set_bg_energy(p_env, p_energy, p_multiplier);
}

void Renderer::environment_set_canvas_max_layer(RID p_env, int p_max_layer)
{
	RendererSceneCull::environment_set_canvas_max_layer(p_env, p_max_layer);
}

void Renderer::environment_set_camera_feed_id(RID p_env, int p_camera_feed_id)
{
	RendererSceneCull::environment_set_camera_feed_id(p_env, p_camera_feed_id);
}

void Renderer::environment_set_ambient_light(RID p_env, const Color& p_color,
	RSE::EnvironmentAmbientSource p_ambient, float p_energy, float p_sky_contribution,
	RSE::EnvironmentReflectionSource p_reflection_source)
{
	RendererSceneCull::environment_set_ambient_light(
		p_env, p_color, p_ambient, p_energy, p_sky_contribution, p_reflection_source);
}

void Renderer::environment_set_tonemap(
	RID p_env, RSE::EnvironmentToneMapper p_tone_mapper, float p_exposure, float p_white)
{
	RendererSceneCull::environment_set_tonemap(p_env, p_tone_mapper, p_exposure, p_white);
}

void Renderer::environment_set_tonemap_agx_contrast(RID p_env, float p_contrast)
{
	RendererSceneCull::environment_set_tonemap_agx_contrast(p_env, p_contrast);
}

void Renderer::environment_set_ssr(RID p_env, bool p_enable, int p_max_steps, float p_fade_in,
	float p_fade_out, float p_depth_tolerance)
{
	RendererSceneCull::environment_set_ssr(
		p_env, p_enable, p_max_steps, p_fade_in, p_fade_out, p_depth_tolerance);
}

void Renderer::environment_set_ssao(RID p_env, bool p_enable, float p_radius, float p_intensity,
	float p_power, float p_detail, float p_horizon, float p_sharpness, float p_light_affect,
	float p_ao_channel_affect)
{
	RendererSceneCull::environment_set_ssao(p_env, p_enable, p_radius, p_intensity, p_power, p_detail,
		p_horizon, p_sharpness, p_light_affect, p_ao_channel_affect);
}

void Renderer::environment_set_ssil(RID p_env, bool p_enable, float p_radius, float p_intensity,
	float p_sharpness, float p_normal_rejection)
{
	RendererSceneCull::environment_set_ssil(
		p_env, p_enable, p_radius, p_intensity, p_sharpness, p_normal_rejection);
}

void Renderer::environment_set_sdfgi(RID p_env, bool p_enable, int p_cascades,
	float p_min_cell_size, RSE::EnvironmentSDFGIYScale p_y_scale, bool p_use_occlusion,
	float p_bounce_feedback, bool p_read_sky, float p_energy, float p_normal_bias,
	float p_probe_bias)
{
	RendererSceneCull::environment_set_sdfgi(p_env, p_enable, p_cascades, p_min_cell_size, p_y_scale,
		p_use_occlusion, p_bounce_feedback, p_read_sky, p_energy, p_normal_bias, p_probe_bias);
}

void Renderer::environment_set_fog(RID p_env, bool p_enable, const Color& p_light_color,
	float p_light_energy, float p_sun_scatter, float p_density, float p_height,
	float p_height_density, float p_aerial_perspective, float p_sky_affect,
	RSE::EnvironmentFogMode p_mode)
{
	RendererSceneCull::environment_set_fog(p_env, p_enable, p_light_color, p_light_energy, p_sun_scatter,
		p_density, p_height, p_height_density, p_aerial_perspective, p_sky_affect, p_mode);
}

void Renderer::environment_set_adjustment(RID p_env, bool p_enable, float p_brightness,
	float p_contrast, float p_saturation, bool p_use_1d_color_correction, RID p_color_correction)
{
	RendererSceneCull::environment_set_adjustment(p_env, p_enable, p_brightness, p_contrast, p_saturation,
		p_use_1d_color_correction, p_color_correction);
}

RID Renderer::compositor_create()
{
	RID ret = RendererSceneCull::compositor_allocate();
	RendererSceneCull::compositor_initialize(ret);
	return ret;
}

void Renderer::compositor_effect_set_enabled(RID p_effect, bool p_enabled)
{
	RendererSceneCull::compositor_effect_set_enabled(p_effect, p_enabled);
}

void Renderer::compositor_effect_set_flag(
	RID p_effect, RSE::CompositorEffectFlags p_flag, bool p_set)
{
	RendererSceneCull::compositor_effect_set_flag(p_effect, p_flag, p_set);
}

RID Renderer::sky_create()
{
	RID ret = RendererSceneCull::sky_allocate();
	RendererSceneCull::sky_initialize(ret);
	return ret;
}

void Renderer::sky_set_radiance_size(RID p_sky, int p_radiance_size)
{
	RendererSceneCull::sky_set_radiance_size(p_sky, p_radiance_size);
}

void Renderer::sky_set_mode(RID p_sky, RSE::SkyMode p_mode)
{
	RendererSceneCull::sky_set_mode(p_sky, p_mode);
}

void Renderer::sky_set_material(RID p_sky, RID p_material)
{
	RendererSceneCull::sky_set_material(p_sky, p_material);
}

RID Renderer::occluder_create()
{
	RID ret = RendererSceneCull::occluder_allocate();
	RendererSceneCull::occluder_initialize(ret);
	return ret;
}

void Renderer::occluder_set_mesh(
	RID p_occluder, const PackedVector3Array& p_vertices, const PackedInt32Array& p_indices)
{
	RendererSceneCull::occluder_set_mesh(p_occluder, p_vertices, p_indices);
}

RID Renderer::multimesh_create()
{
	RID ret = RendererMeshStorage::multimesh_allocate();
	RendererMeshStorage::multimesh_initialize(ret);
	return ret;
}

void Renderer::multimesh_allocate_data(RID p_multimesh, int p_instances,
	RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors, bool p_use_custom_data,
	bool p_use_indirect)
{
	RendererMeshStorage::multimesh_allocate_data(p_multimesh, p_instances, p_transform_format,
		p_use_colors, p_use_custom_data, p_use_indirect);
}

AABB Renderer::multimesh_get_aabb(RID p_multimesh)
{
	return RendererMeshStorage::multimesh_get_aabb(p_multimesh);
}

void Renderer::multimesh_instance_set_color(RID p_multimesh, int p_index, const Color& p_color)
{
	RendererMeshStorage::multimesh_instance_set_color(p_multimesh, p_index, p_color);
}

void Renderer::multimesh_instance_set_custom_data(
	RID p_multimesh, int p_index, const Color& p_color)
{
	RendererMeshStorage::multimesh_instance_set_custom_data(p_multimesh, p_index, p_color);
}

Vector<float> Renderer::multimesh_get_buffer(RID p_multimesh)
{
	return RendererMeshStorage::multimesh_get_buffer(p_multimesh);
}

void Renderer::multimesh_set_visible_instances(RID p_multimesh, int p_visible)
{
	RendererMeshStorage::multimesh_set_visible_instances(p_multimesh, p_visible);
}

void Renderer::multimesh_instance_set_transform_2d(
	RID p_multimesh, int p_index, const Transform2D& p_transform)
{
	RendererMeshStorage::multimesh_instance_set_transform_2d(p_multimesh, p_index, p_transform);
}

Transform3D Renderer::multimesh_instance_get_transform(RID p_multimesh, int p_index)
{
	return RendererMeshStorage::multimesh_instance_get_transform(p_multimesh, p_index);
}

Transform2D Renderer::multimesh_instance_get_transform_2d(RID p_multimesh, int p_index)
{
	return RendererMeshStorage::multimesh_instance_get_transform_2d(p_multimesh, p_index);
}

void Renderer::multimesh_set_custom_aabb(RID p_multimesh, const AABB& p_aabb)
{
	RendererMeshStorage::multimesh_set_custom_aabb(p_multimesh, p_aabb);
}

void Renderer::multimesh_set_buffer(RID p_multimesh, const Vector<float>& p_buffer)
{
	RendererMeshStorage::multimesh_set_buffer(p_multimesh, p_buffer);
}

void Renderer::multimesh_set_buffer_interpolated(
	RID p_multimesh, const Vector<float>& p_buffer, const Vector<float>& p_buffer_prev)
{
	RendererMeshStorage::multimesh_set_buffer_interpolated(p_multimesh, p_buffer, p_buffer_prev);
}

void Renderer::multimesh_set_mesh(RID p_multimesh, RID p_mesh)
{
	RendererMeshStorage::multimesh_set_mesh(p_multimesh, p_mesh);
}

void Renderer::multimesh_set_physics_interpolation_quality(
	RID p_multimesh, RSE::MultimeshPhysicsInterpolationQuality p_quality)
{
	RendererMeshStorage::multimesh_set_physics_interpolation_quality(p_multimesh, p_quality);
}

void Renderer::multimesh_instance_set_transform(
	RID p_multimesh, int p_index, const Transform3D& p_transform)
{
	RendererMeshStorage::multimesh_instance_set_transform(p_multimesh, p_index, p_transform);
}

Color Renderer::multimesh_instance_get_color(RID p_multimesh, int p_index)
{
	return RendererMeshStorage::multimesh_instance_get_color(p_multimesh, p_index);
}

Color Renderer::multimesh_instance_get_custom_data(RID p_multimesh, int p_index)
{
	return RendererMeshStorage::multimesh_instance_get_custom_data(p_multimesh, p_index);
}

void Renderer::multimesh_instance_reset_physics_interpolation(RID p_multimesh, int p_index)
{
	RendererMeshStorage::multimesh_instance_reset_physics_interpolation(p_multimesh, p_index);
}

void Renderer::multimesh_instances_reset_physics_interpolation(RID p_multimesh)
{
	RendererMeshStorage::multimesh_instances_reset_physics_interpolation(p_multimesh);
}

void Renderer::multimesh_set_physics_interpolated(RID p_multimesh, bool p_interpolated)
{
	RendererMeshStorage::multimesh_set_physics_interpolated(p_multimesh, p_interpolated);
}

RID Renderer::skeleton_create()
{
	RID ret = RendererMeshStorage::skeleton_allocate();
	RendererMeshStorage::skeleton_initialize(ret);
	return ret;
}

void Renderer::skeleton_bone_set_transform_2d(
	RID p_skeleton, int p_bone, const Transform2D& p_transform)
{
	RendererMeshStorage::skeleton_bone_set_transform_2d(p_skeleton, p_bone, p_transform);
}

void Renderer::skeleton_set_base_transform_2d(RID p_skeleton, const Transform2D& p_base_transform)
{
	RendererMeshStorage::skeleton_set_base_transform_2d(p_skeleton, p_base_transform);
}

RID Renderer::texture_external_create(int p_width, int p_height, uint64_t p_external_buffer)
{
	RID ret = RendererTextureStorage::texture_allocate();
	RendererTextureStorage::texture_external_initialize(ret, p_width, p_height, p_external_buffer);
	return ret;
}

void Renderer::texture_external_update(
	RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
{
	RendererTextureStorage::texture_external_update(
		p_texture, p_width, p_height, p_external_buffer);
}

RID Renderer::decal_create()
{
	RID ret = RendererTextureStorage::decal_allocate();
	RendererTextureStorage::decal_initialize(ret);
	return ret;
}

void Renderer::decal_set_modulate(RID p_decal, const Color& p_modulate)
{
	RendererTextureStorage::decal_set_modulate(p_decal, p_modulate);
}

void Renderer::decal_set_emission_energy(RID p_decal, float p_energy)
{
	RendererTextureStorage::decal_set_emission_energy(p_decal, p_energy);
}

void Renderer::decal_set_albedo_mix(RID p_decal, float p_mix)
{
	RendererTextureStorage::decal_set_albedo_mix(p_decal, p_mix);
}

void Renderer::decal_set_fade(RID p_decal, float p_above, float p_below)
{
	RendererTextureStorage::decal_set_fade(p_decal, p_above, p_below);
}

void Renderer::decal_set_normal_fade(RID p_decal, float p_fade)
{
	RendererTextureStorage::decal_set_normal_fade(p_decal, p_fade);
}

void Renderer::decal_set_distance_fade(RID p_decal, bool p_enabled, float p_begin, float p_length)
{
	RendererTextureStorage::decal_set_distance_fade(p_decal, p_enabled, p_begin, p_length);
}

RID Renderer::particles_create()
{
	RID ret = RendererParticlesStorage::particles_allocate();
	RendererParticlesStorage::particles_initialize(ret);
	return ret;
}

void Renderer::particles_set_mode(RID p_particles, RSE::ParticlesMode p_mode)
{
	RendererParticlesStorage::particles_set_mode(p_particles, p_mode);
}

void Renderer::particles_set_draw_passes(RID p_particles, int p_count)
{
	RendererParticlesStorage::particles_set_draw_passes(p_particles, p_count);
}

void Renderer::particles_set_draw_pass_mesh(RID p_particles, int p_pass, RID p_mesh)
{
	RendererParticlesStorage::particles_set_draw_pass_mesh(p_particles, p_pass, p_mesh);
}

void Renderer::particles_restart(RID p_particles)
{
	RendererParticlesStorage::particles_restart(p_particles);
}

void Renderer::particles_set_emitting(RID p_particles, bool p_emitting)
{
	RendererParticlesStorage::particles_set_emitting(p_particles, p_emitting);
}

void Renderer::particles_set_seed(RID p_particles, uint32_t p_seed)
{
	RendererParticlesStorage::particles_set_seed(p_particles, p_seed);
}

void Renderer::particles_request_process_time(
	RID p_particles, real_t p_time, real_t p_interpolation)
{
	RendererParticlesStorage::particles_request_process_time(p_particles, p_time, p_interpolation);
}

void Renderer::particles_set_one_shot(RID p_particles, bool p_one_shot)
{
	RendererParticlesStorage::particles_set_one_shot(p_particles, p_one_shot);
}

void Renderer::particles_set_emission_transform(RID p_particles, const Transform3D& p_transform)
{
	RendererParticlesStorage::particles_set_emission_transform(p_particles, p_transform);
}

void Renderer::particles_set_use_local_coordinates(RID p_particles, bool p_enable)
{
	RendererParticlesStorage::particles_set_use_local_coordinates(p_particles, p_enable);
}

AABB Renderer::particles_get_current_aabb(RID p_particles)
{
	return RendererParticlesStorage::particles_get_current_aabb(p_particles);
}

void Renderer::particles_emit(RID p_particles, const Transform3D& p_transform,
	const Vector3& p_velocity, const Color& p_color, const Color& p_custom, uint32_t p_emit_flags)
{
	RendererParticlesStorage::particles_emit(
		p_particles, p_transform, p_velocity, p_color, p_custom, p_emit_flags);
}

void Renderer::particles_set_amount(RID p_particles, int p_amount)
{
	RendererParticlesStorage::particles_set_amount(p_particles, p_amount);
}

void Renderer::particles_set_amount_ratio(RID p_particles, float p_ratio)
{
	RendererParticlesStorage::particles_set_amount_ratio(p_particles, p_ratio);
}

void Renderer::particles_set_lifetime(RID p_particles, double p_lifetime)
{
	RendererParticlesStorage::particles_set_lifetime(p_particles, p_lifetime);
}

void Renderer::particles_set_fixed_fps(RID p_particles, int p_fps)
{
	RendererParticlesStorage::particles_set_fixed_fps(p_particles, p_fps);
}

void Renderer::particles_set_fractional_delta(RID p_particles, bool p_enable)
{
	RendererParticlesStorage::particles_set_fractional_delta(p_particles, p_enable);
}

void Renderer::particles_set_interpolate(RID p_particles, bool p_enable)
{
	RendererParticlesStorage::particles_set_interpolate(p_particles, p_enable);
}

void Renderer::particles_set_pre_process_time(RID p_particles, double p_time)
{
	RendererParticlesStorage::particles_set_pre_process_time(p_particles, p_time);
}

void Renderer::particles_set_explosiveness_ratio(RID p_particles, float p_ratio)
{
	RendererParticlesStorage::particles_set_explosiveness_ratio(p_particles, p_ratio);
}

void Renderer::particles_set_randomness_ratio(RID p_particles, float p_ratio)
{
	RendererParticlesStorage::particles_set_randomness_ratio(p_particles, p_ratio);
}

void Renderer::particles_set_draw_order(RID p_particles, RSE::ParticlesDrawOrder p_order)
{
	RendererParticlesStorage::particles_set_draw_order(p_particles, p_order);
}

void Renderer::particles_set_speed_scale(RID p_particles, double p_scale)
{
	RendererParticlesStorage::particles_set_speed_scale(p_particles, p_scale);
}

void Renderer::particles_set_collision_base_size(RID p_particles, float p_size)
{
	RendererParticlesStorage::particles_set_collision_base_size(p_particles, p_size);
}

void Renderer::particles_set_transform_align_channel_filter(
	RID p_particles, RSE::ParticlesTransformAlignCustomSrc p_channel)
{
	RendererParticlesStorage::particles_set_transform_align_channel_filter(p_particles, p_channel);
}

void Renderer::particles_set_interp_to_end(RID p_particles, float p_interp)
{
	RendererParticlesStorage::particles_set_interp_to_end(p_particles, p_interp);
}

void Renderer::particles_set_trails(RID p_particles, bool p_enable, float p_length_sec)
{
	RendererParticlesStorage::particles_set_trails(p_particles, p_enable, p_length_sec);
}

void Renderer::particles_set_transform_align_axis(
	RID p_particles, RSE::ParticlesTransformAlignAxis p_axis)
{
	RendererParticlesStorage::particles_set_transform_align_axis(p_particles, p_axis);
}

RID Renderer::particles_collision_create()
{
	RID ret = RendererParticlesStorage::particles_collision_allocate();
	RendererParticlesStorage::particles_collision_initialize(ret);
	return ret;
}

void Renderer::particles_collision_set_collision_type(
	RID p_particles_collision, RSE::ParticlesCollisionType p_type)
{
	RendererParticlesStorage::particles_collision_set_collision_type(p_particles_collision, p_type);
}

void Renderer::particles_collision_height_field_update(RID p_particles_collision)
{
	RendererParticlesStorage::particles_collision_height_field_update(p_particles_collision);
}

void Renderer::particles_collision_set_cull_mask(RID p_particles_collision, uint32_t p_cull_mask)
{
	RendererParticlesStorage::particles_collision_set_cull_mask(p_particles_collision, p_cull_mask);
}

void Renderer::particles_collision_set_field_texture(RID p_particles_collision, RID p_texture)
{
	RendererParticlesStorage::particles_collision_set_field_texture(p_particles_collision, p_texture);
}

void Renderer::particles_collision_set_height_field_mask(RID p_particles_collision, uint32_t p_mask)
{
	RendererParticlesStorage::particles_collision_set_height_field_mask(p_particles_collision, p_mask);
}

void Renderer::particles_collision_set_attractor_strength(
	RID p_particles_collision, real_t p_strength)
{
	RendererParticlesStorage::particles_collision_set_attractor_strength(
		p_particles_collision, p_strength);
}

void Renderer::particles_collision_set_attractor_attenuation(
	RID p_particles_collision, real_t p_attenuation)
{
	RendererParticlesStorage::particles_collision_set_attractor_attenuation(
		p_particles_collision, p_attenuation);
}

void Renderer::particles_collision_set_sphere_radius(
	RID p_particles_collision, real_t p_radius)
{
	RendererParticlesStorage::particles_collision_set_sphere_radius(
		p_particles_collision, p_radius);
}

void Renderer::particles_collision_set_box_extents(
	RID p_particles_collision, const Vector3& p_extents)
{
	RendererParticlesStorage::particles_collision_set_box_extents(
		p_particles_collision, p_extents);
}

void Renderer::canvas_light_set_texture(RID p_light, RID p_texture)
{
	Renderer::canvas->canvas_light_set_texture(p_light, p_texture);
}

RID Renderer::directional_light_create()
{
	RID ret = RendererLightStorage::directional_light_allocate();
	RendererLightStorage::directional_light_initialize(ret);
	return ret;
}

RID Renderer::omni_light_create()
{
	RID ret = RendererLightStorage::omni_light_allocate();
	RendererLightStorage::omni_light_initialize(ret);
	return ret;
}

RID Renderer::spot_light_create()
{
	RID ret = RendererLightStorage::spot_light_allocate();
	RendererLightStorage::spot_light_initialize(ret);
	return ret;
}

RID Renderer::area_light_create()
{
	RID ret = RendererLightStorage::area_light_allocate();
	RendererLightStorage::area_light_initialize(ret);
	return ret;
}

void Renderer::light_set_color(RID p_light, const Color& p_color)
{
	RendererLightStorage::light_set_color(p_light, p_color);
}

void Renderer::light_set_param(RID p_light, RSE::LightParam p_param, float p_value)
{
	RendererLightStorage::light_set_param(p_light, p_param, p_value);
}

void Renderer::light_set_shadow(RID p_light, bool p_enabled)
{
	RendererLightStorage::light_set_shadow(p_light, p_enabled);
}

void Renderer::light_set_projector(RID p_light, RID p_texture)
{
	RendererLightStorage::light_set_projector(p_light, p_texture);
}

void Renderer::light_directional_set_shadow_mode(
	RID p_light, RSE::LightDirectionalShadowMode p_mode)
{
	RendererLightStorage::light_directional_set_shadow_mode(p_light, p_mode);
}

void Renderer::light_area_set_size(RID p_light, const Vector2& p_size)
{
	RendererLightStorage::light_area_set_size(p_light, p_size);
}

void Renderer::light_area_set_texture(RID p_light, RID p_texture)
{
	RendererLightStorage::light_area_set_texture(p_light, p_texture);
}

RID Renderer::fog_volume_create()
{
	RID ret = RendererFog::fog_volume_allocate();
	RendererFog::fog_volume_initialize(ret);
	return ret;
}

void Renderer::fog_volume_set_shape(RID p_fog_volume, RSE::FogVolumeShape p_shape)
{
	RendererFog::fog_volume_set_shape(p_fog_volume, p_shape);
}

RID Renderer::voxel_gi_create()
{
	RID ret = RendererGI::voxel_gi_allocate();
	RendererGI::voxel_gi_initialize(ret);
	return ret;
}

void Renderer::voxel_gi_allocate_data(RID p_voxel_gi, const Transform3D& p_to_cell_xform,
	const AABB& p_aabb, const Vector3i& p_octree_size, const Vector<uint8_t>& p_octree_cells,
	const Vector<uint8_t>& p_data_cells, const Vector<uint8_t>& p_distance_field,
	const Vector<int>& p_level_counts)
{
	RendererGI::voxel_gi_allocate_data(p_voxel_gi, p_to_cell_xform, p_aabb, p_octree_size,
		p_octree_cells, p_data_cells, p_distance_field, p_level_counts);
}

Vector<uint8_t> Renderer::voxel_gi_get_octree_cells(RID p_voxel_gi)
{
	return RendererGI::voxel_gi_get_octree_cells(p_voxel_gi);
}

Vector<uint8_t> Renderer::voxel_gi_get_data_cells(RID p_voxel_gi)
{
	return RendererGI::voxel_gi_get_data_cells(p_voxel_gi);
}

Vector<uint8_t> Renderer::voxel_gi_get_distance_field(RID p_voxel_gi)
{
	return RendererGI::voxel_gi_get_distance_field(p_voxel_gi);
}

Vector<int> Renderer::voxel_gi_get_level_counts(RID p_voxel_gi)
{
	return RendererGI::voxel_gi_get_level_counts(p_voxel_gi);
}

void Renderer::voxel_gi_set_dynamic_range(RID p_voxel_gi, float p_range)
{
	RendererGI::voxel_gi_set_dynamic_range(p_voxel_gi, p_range);
}

void Renderer::voxel_gi_set_propagation(RID p_voxel_gi, float p_propagation)
{
	RendererGI::voxel_gi_set_propagation(p_voxel_gi, p_propagation);
}

void Renderer::voxel_gi_set_energy(RID p_voxel_gi, float p_energy)
{
	RendererGI::voxel_gi_set_energy(p_voxel_gi, p_energy);
}

void Renderer::voxel_gi_set_bias(RID p_voxel_gi, float p_bias)
{
	RendererGI::voxel_gi_set_bias(p_voxel_gi, p_bias);
}

void Renderer::voxel_gi_set_normal_bias(RID p_voxel_gi, float p_bias)
{
	RendererGI::voxel_gi_set_normal_bias(p_voxel_gi, p_bias);
}

void Renderer::voxel_gi_set_interior(RID p_voxel_gi, bool p_interior)
{
	RendererGI::voxel_gi_set_interior(p_voxel_gi, p_interior);
}

void Renderer::voxel_gi_set_use_two_bounces(RID p_voxel_gi, bool p_use_two_bounces)
{
	RendererGI::voxel_gi_set_use_two_bounces(p_voxel_gi, p_use_two_bounces);
}

void Renderer::voxel_gi_set_baked_exposure_normalization(RID p_voxel_gi, float p_normalization)
{
	RendererGI::voxel_gi_set_baked_exposure_normalization(p_voxel_gi, p_normalization);
}

RID Renderer::reflection_probe_create()
{
	RID ret = RendererLightStorage::reflection_probe_allocate();
	RendererLightStorage::reflection_probe_initialize(ret);
	return ret;
}

void Renderer::reflection_probe_set_ambient_color(RID p_probe, const Color& p_color)
{
	RendererLightStorage::reflection_probe_set_ambient_color(p_probe, p_color);
}

void Renderer::reflection_probe_set_intensity(RID p_probe, float p_intensity)
{
	RendererLightStorage::reflection_probe_set_intensity(p_probe, p_intensity);
}

void Renderer::reflection_probe_set_ambient_energy(RID p_probe, float p_energy)
{
	RendererLightStorage::reflection_probe_set_ambient_energy(p_probe, p_energy);
}

void Renderer::reflection_probe_set_max_distance(RID p_probe, float p_distance)
{
	RendererLightStorage::reflection_probe_set_max_distance(p_probe, p_distance);
}

void Renderer::reflection_probe_set_mesh_lod_threshold(RID p_probe, float p_ratio)
{
	RendererLightStorage::reflection_probe_set_mesh_lod_threshold(p_probe, p_ratio);
}

void Renderer::reflection_probe_set_enable_box_projection(RID p_probe, bool p_enable)

{
	RendererLightStorage::reflection_probe_set_enable_box_projection(p_probe, p_enable);
}

void Renderer::reflection_probe_set_as_interior(RID p_probe, bool p_enable)
{
	RendererLightStorage::reflection_probe_set_as_interior(p_probe, p_enable);
}

void Renderer::reflection_probe_set_enable_shadows(RID p_probe, bool p_enable)
{
	RendererLightStorage::reflection_probe_set_enable_shadows(p_probe, p_enable);
}

void Renderer::reflection_probe_set_cull_mask(RID p_probe, uint32_t p_layers)
{
	RendererLightStorage::reflection_probe_set_cull_mask(p_probe, p_layers);
}

void Renderer::reflection_probe_set_reflection_mask(RID p_probe, uint32_t p_layers)
{
	RendererLightStorage::reflection_probe_set_reflection_mask(p_probe, p_layers);
}

void Renderer::reflection_probe_set_update_mode(RID p_probe, RSE::ReflectionProbeUpdateMode p_mode)
{
	RendererLightStorage::reflection_probe_set_update_mode(p_probe, p_mode);
}

void Renderer::draw(bool p_swap_buffers, double frame_step)
{
	RendererCompositor::begin_frame(frame_step);

	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::update();
	}

	if (RendererUtilities::update_dirty_resources) {
		RendererUtilities::update_dirty_resources();
	}

	if (canvas) {
		canvas->update();
	}

	if (RendererParticlesStorage::update_particles) {
		RendererParticlesStorage::update_particles();
	}

	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::render_probes();
	}

	if (viewport) {
		viewport->draw_viewports(p_swap_buffers);
	}

	if (RendererCanvasRender::update) {
		RendererCanvasRender::update();
	}

	RendererCompositor::end_frame(p_swap_buffers);

	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::update_visibility_notifiers();
	}
}

// Merged from servers/rendering/dummy/rasterizer_dummy.cpp

void RasterizerDummy::_ensure_data()
{
	if (!data) {
		data = memnew(Data);
	}
	if (!data->dummy_compiler) {
		data->dummy_compiler = memnew(ShaderCompiler);
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();
		data->dummy_compiler->initialize(actions);
	}
}

RID RasterizerDummy::lightmap_allocate() { return _get_data()->lightmap_owner.allocate_rid(); }
void RasterizerDummy::lightmap_initialize(RID p_lightmap) { _get_data()->lightmap_owner.initialize_rid(p_lightmap, false); }

void RasterizerDummy::lightmap_free(RID p_rid)
{
	if (!data) {
		return;
	}
	lightmap_set_textures(p_rid, RID(), false);
	data->lightmap_owner.free(p_rid);
}

RID RasterizerDummy::lightmap_instance_create(RID p_lightmap)
{
	return _get_data()->lightmap_instance_owner.make_rid(p_lightmap);
}

void RasterizerDummy::lightmap_instance_free(RID p_lightmap)
{
	if (!data) {
		return;
	}
	data->lightmap_instance_owner.free(p_lightmap);
}

void RasterizerDummy::global_shader_parameter_remove(const String& p_name)
{
	Data* d = _get_data();
	if (d->global_shader_variables.has(p_name)) {
		d->global_shader_variables.erase(p_name);
	}
}

Vector<String> RasterizerDummy::global_shader_parameter_get_list()
{
	Data* d = _get_data();
	Vector<String> names;
	for (const KeyValue<String, RSE::GlobalShaderParameterType>& E : d->global_shader_variables) {
		names.push_back(E.key);
	}
	names.sort();
	return names;
}

RID RasterizerDummy::shader_allocate() { return _get_data()->shader_owner.allocate_rid(); }
void RasterizerDummy::shader_initialize(RID p_rid, bool p_embedded) { _get_data()->shader_owner.initialize_rid(p_rid, DummyShaderUniforms()); }

void RasterizerDummy::shader_free(RID p_rid)
{
	if (!data) {
		return;
	}
	DummyShaderUniforms* shader = data->shader_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(shader);
	data->shader_owner.free(p_rid);
}

void RasterizerDummy::shader_set_code(RID p_shader, const String& p_code)
{
	Data* d = _get_data();
	DummyShaderUniforms* shader = d->shader_owner.get_or_null(p_shader);
	ERR_FAIL_NULL(shader);
	if (p_code.is_empty()) {
		return;
	}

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
	else if (mode_string == "fog") {
		new_mode = RSE::SHADER_FOG;
	}
	else if (mode_string == "texture_blit") {
		new_mode = RSE::SHADER_TEXTURE_BLIT;
	}
	else {
		ERR_FAIL_MSG("Shader type " + mode_string + " not supported in Dummy renderer.");
	}
	ShaderCompiler::IdentifierActions actions;
	std::get<7>(actions) = shader;
	ShaderCompiler::GeneratedCode gen_code;
	Error err = d->dummy_compiler->compile(new_mode, p_code, &actions, "", gen_code);
	ERR_FAIL_COND_MSG(err != OK, "Shader compilation failed.");
}

RID RasterizerDummy::material_allocate() { return _get_data()->material_owner.allocate_rid(); }
void RasterizerDummy::material_initialize(RID p_rid) { _get_data()->material_owner.initialize_rid(p_rid, Pair<RID, RID>()); }

void RasterizerDummy::material_free(RID p_rid)
{
	if (!data) {
		return;
	}
	Pair<RID, RID>* material = data->material_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(material);
	data->material_owner.free(p_rid);
}

void RasterizerDummy::material_set_shader(RID p_material, RID p_shader)
{
	Pair<RID, RID>* material = _get_data()->material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	material->first = p_shader;
}

void RasterizerDummy::material_set_next_pass(RID p_material, RID p_next_pass)
{
	Pair<RID, RID>* material = _get_data()->material_owner.get_or_null(p_material);
	ERR_FAIL_NULL(material);
	material->second = p_next_pass;
}

RSE::GlobalShaderParameterType RasterizerDummy::global_shader_parameter_get_type(const String& p_name) { return RSE::GLOBAL_VAR_TYPE_MAX; }
void RasterizerDummy::global_shader_parameters_load_settings(bool p_load_uniforms) {}

RSE::InstanceType RasterizerDummy::get_base_type(RID p_rid)
{
	if (owns_mesh(p_rid)) {
		return RSE::INSTANCE_MESH;
	}
	else if (owns_multimesh(p_rid)) {
		return RSE::INSTANCE_MULTIMESH;
	}
	else if (owns_lightmap(p_rid)) {
		return RSE::INSTANCE_LIGHTMAP;
	}
	return RSE::INSTANCE_NONE;
}

bool RasterizerDummy::free(RID p_rid)
{
	if (owns_lightmap(p_rid)) {
		lightmap_free(p_rid);
		return true;
	}
	else if (owns_lightmap_instance(p_rid)) {
		lightmap_instance_free(p_rid);
		return true;
	}
	else if (owns_texture(p_rid)) {
		texture_free(p_rid);
		return true;
	}
	else if (owns_canvas_texture(p_rid)) {
		canvas_texture_free(p_rid);
		return true;
	}
	else if (owns_render_target(p_rid)) {
		render_target_free(p_rid);
		return true;
	}
	else if (owns_mesh(p_rid)) {
		mesh_free(p_rid);
		return true;
	}
	else if (owns_multimesh(p_rid)) {
		multimesh_free(p_rid);
		return true;
	}
	else if (owns_shader(p_rid)) {
		shader_free(p_rid);
		return true;
	}
	else if (owns_material(p_rid)) {
		material_free(p_rid);
		return true;
	}
	return false;
}

void RasterizerDummy::base_update_dependency(RID p_base, DependencyTracker* p_instance)
{
	if (owns_mesh(p_base)) {
		DummyMesh* mesh = get_mesh(p_base);
		p_instance->update_dependency(&mesh->second.second);
	}
}

bool RasterizerSceneDummy::free(RID p_rid)
{
	if (is_environment(p_rid)) {
		environment_free(p_rid);
		return true;
	}
	else if (is_compositor(p_rid)) {
		compositor_free(p_rid);
		return true;
	}
	else if (is_compositor_effect(p_rid)) {
		compositor_effect_free(p_rid);
		return true;
	}
	else if (RendererCameraAttributes::owns_camera_attributes(p_rid)) {
		RendererCameraAttributes::camera_attributes_free(p_rid);
		return true;
	}
	return false;
}

void RasterizerDummy::initialize()
{
	_ensure_data();
	if (!scene) {
		scene = memnew(RasterizerSceneDummy);
	}
	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::set_scene_render(scene);
	}
}

void RasterizerDummy::begin_frame(double frame_step)
{
	frame++;
	delta = frame_step;
	time += frame_step;

	if (RendererCanvasRender::set_time) {
		RendererCanvasRender::set_time(time);
	}
	if (scene) {
		scene->set_time(time, frame_step);
	}
}

void RasterizerDummy::end_frame(bool p_present)
{
	if (p_present) {
		DisplayServer::swap_buffers();
	}
}

void RasterizerDummy::finalize()
{
	if (RendererSceneCull::is_initialized() && RendererSceneCull::get_scene_render() == scene) {
		RendererSceneCull::set_scene_render(nullptr);
	}
	if (scene) {
		memdelete(scene);
		scene = nullptr;
	}
	if (data) {
		if (data->dummy_compiler) {
			memdelete(data->dummy_compiler);
			data->dummy_compiler = nullptr;
		}
		memdelete(data);
		data = nullptr;
	}
}

void RasterizerDummy::make_current()
{
	RendererCompositor::low_end = false;
	RendererCompositor::bind_compositor<RasterizerDummy>();
}

void RasterizerDummy::bind_material_storage()
{
	RendererMaterialStorage::bind<RasterizerDummy>();
}

void RasterizerDummy::bind_canvas()
{
	RendererCanvasRender::bind<RasterizerDummy>();
	RendererCanvasRender::initialize = &RasterizerDummy::_noop;
	RendererCanvasRender::finalize = &RasterizerDummy::_noop;
	RendererCanvasRender::set_time = &RasterizerDummy::set_time;
	RendererCanvasRender::update = &RasterizerDummy::update;
	RendererCanvasRender::free = &RasterizerDummy::_noop_free;
}

void RasterizerDummy::bind_utilities()
{
	RendererUtilities::visibility_notifier_allocate = &RasterizerDummy::visibility_notifier_allocate;
	RendererUtilities::visibility_notifier_initialize = &RasterizerDummy::visibility_notifier_initialize;
	RendererUtilities::visibility_notifier_free = &RasterizerDummy::visibility_notifier_free;
	RendererUtilities::visibility_notifier_set_aabb = &RasterizerDummy::visibility_notifier_set_aabb;
	RendererUtilities::visibility_notifier_get_aabb = &RasterizerDummy::visibility_notifier_get_aabb;
	RendererUtilities::visibility_notifier_call = &RasterizerDummy::visibility_notifier_call;

	RendererUtilities::free = &RasterizerDummy::free;
	RendererUtilities::get_base_type = &RasterizerDummy::get_base_type;
	RendererUtilities::base_update_dependency = &RasterizerDummy::base_update_dependency;

	RendererUtilities::capture_timestamps_begin = &RasterizerDummy::capture_timestamps_begin;
	RendererUtilities::capture_timestamp = &RasterizerDummy::capture_timestamp;
	RendererUtilities::get_captured_timestamps_count = &RasterizerDummy::get_captured_timestamps_count;
	RendererUtilities::get_captured_timestamps_frame = &RasterizerDummy::get_captured_timestamps_frame;
	RendererUtilities::get_captured_timestamp_gpu_time = &RasterizerDummy::get_captured_timestamp_gpu_time;
	RendererUtilities::get_captured_timestamp_cpu_time = &RasterizerDummy::get_captured_timestamp_cpu_time;
	RendererUtilities::get_captured_timestamp_name = &RasterizerDummy::get_captured_timestamp_name;

	RendererUtilities::update_dirty_resources = &RasterizerDummy::update_dirty_resources;
	RendererUtilities::set_debug_generate_wireframes = &RasterizerDummy::set_debug_generate_wireframes;
	RendererUtilities::has_os_feature = &RasterizerDummy::has_os_feature;
	RendererUtilities::update_memory_info = &RasterizerDummy::update_memory_info;

	RendererUtilities::get_rendering_info = &RasterizerDummy::get_rendering_info;
	RendererUtilities::get_video_adapter_name = &RasterizerDummy::get_video_adapter_name;
	RendererUtilities::get_video_adapter_vendor = &RasterizerDummy::get_video_adapter_vendor;
	RendererUtilities::get_video_adapter_type = &RasterizerDummy::get_video_adapter_type;
	RendererUtilities::get_video_adapter_api_version = &RasterizerDummy::get_video_adapter_api_version;

	RendererUtilities::get_maximum_viewport_size = &RasterizerDummy::get_maximum_viewport_size;
	RendererUtilities::get_maximum_shader_varyings = &RasterizerDummy::get_maximum_shader_varyings;
	RendererUtilities::get_maximum_uniform_buffer_size = &RasterizerDummy::get_maximum_uniform_buffer_size;
}

RendererSceneRender* RasterizerDummy::get_scene() { return scene; }

#include "servers/display/display_server.h"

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
			std::get<4>(*occluder_poly).erase(occluder);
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
			std::get<4>(*occluder_poly).insert(occluder);
			occluder->occluder = std::get<3>(*occluder_poly);
			occluder->aabb_cache = std::get<1>(*occluder_poly);
			occluder->cull_cache = std::get<2>(*occluder_poly);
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
	std::get<3>(*occluder_poly) = Renderer::canvas_render->occluder_polygon_create();
}

void RendererCanvasCull::canvas_occluder_polygon_set_shape(
	RID p_occluder_polygon, const Vector<Vector2>& p_shape, bool p_closed)
{
	LightOccluderPolygon* occluder_poly =
		canvas_light_occluder_polygon_owner.get_or_null(p_occluder_polygon);
	ERR_FAIL_NULL(occluder_poly);

	uint32_t pc = p_shape.size();
	ERR_FAIL_COND(pc < 2);

	std::get<1>(*occluder_poly) = Rect2();
	const Vector2* r = p_shape.ptr();
	for (uint32_t i = 0; i < pc; i++) {
		if (i == 0) {
			std::get<1>(*occluder_poly).position = r[i];
		}
		else {
			std::get<1>(*occluder_poly).expand_to(r[i]);
		}
	}

	Renderer::canvas_render->occluder_polygon_set_shape(std::get<3>(*occluder_poly), p_shape, p_closed);

	for (RendererCanvasRender::LightOccluderInstance* E : std::get<4>(*occluder_poly)) {
		E->aabb_cache = std::get<1>(*occluder_poly);
	}
}

void RendererCanvasCull::canvas_occluder_polygon_set_cull_mode(
	RID p_occluder_polygon, RSE::CanvasOccluderPolygonCullMode p_mode)
{
	LightOccluderPolygon* occluder_poly =
		canvas_light_occluder_polygon_owner.get_or_null(p_occluder_polygon);
	ERR_FAIL_NULL(occluder_poly);
	std::get<2>(*occluder_poly) = p_mode;
	Renderer::canvas_render->occluder_polygon_set_cull_mode(std::get<3>(*occluder_poly), p_mode);
	for (RendererCanvasRender::LightOccluderInstance* E : std::get<4>(*occluder_poly)) {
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

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifndef XR_DISABLED
#include "servers/display/display_server.h"
#endif // XR_DISABLED

static Transform2D _canvas_get_transform(RendererViewport::Viewport* p_viewport,
	RendererCanvasCull::Canvas* p_canvas, RendererViewport::Viewport::CanvasData* p_canvas_data,
	const Vector2& p_vp_size)
{
	Transform2D xf = p_viewport->global_transform;

	Vector2 pixel_snap_offset;
	if (p_viewport->snap_2d_transforms_to_pixel) {
		// We use `floor(p + 0.5)` to snap canvas items, but `ceil(p - 0.5)`
		// to snap viewport transform because the viewport transform is inverse
		// to the camera transform. Also, if the viewport size is not divisible
		// by 2, the center point is offset by 0.5 px and we need to add 0.5
		// before rounding to cancel it out.
		pixel_snap_offset.x = (p_viewport->size.width % 2) ? 0.0 : -0.5;
		pixel_snap_offset.y = (p_viewport->size.height % 2) ? 0.0 : -0.5;
	}

	float scale = 1.0;
	if (p_viewport->canvas_map.has(p_canvas->parent)) {
		Transform2D c_xform = p_viewport->canvas_map[p_canvas->parent].first.second;
		if (p_viewport->snap_2d_transforms_to_pixel) {
			c_xform.columns[2] =
				(c_xform.columns[2] * p_canvas->parent_scale + pixel_snap_offset).ceil() /
				p_canvas->parent_scale;
		}
		xf = xf * c_xform;
		scale = p_canvas->parent_scale;
	}

	Transform2D c_xform = p_canvas_data->first.second;
	if (p_viewport->snap_2d_transforms_to_pixel) {
		c_xform.columns[2] = (c_xform.columns[2] + pixel_snap_offset).ceil();
	}
	xf = xf * c_xform;

	if (scale != 1.0 && !Renderer::canvas->disable_scale) {
		Vector2 pivot = p_vp_size * 0.5;
		Transform2D xfpivot;
		xfpivot.set_origin(pivot);
		Transform2D xfscale;
		xfscale.scale(Vector2(scale, scale));

		xf = xfpivot.affine_inverse() * xf;
		xf = xfscale * xf;
		xf = xfpivot * xf;
	}

	return xf;
}

Vector<RendererViewport::Viewport*> RendererViewport::_sort_active_viewports()
{
	// We need to sort the viewports in a "topological order", children first and
	// parents last. We also need to keep sibling viewports in the original order
	// from top to bottom.

	Vector<Viewport*> result;
	List<Viewport*> nodes;

	for (int i = active_viewports.size() - 1; i >= 0; --i) {
		Viewport* viewport = active_viewports[i];
		if (viewport->parent.is_valid()) {
			continue;
		}

		nodes.push_back(viewport);
		result.insert(0, viewport);
	}

	while (!nodes.is_empty()) {
		const Viewport* node = nodes.front()->get();
		nodes.pop_front();

		for (int i = active_viewports.size() - 1; i >= 0; --i) {
			Viewport* child = active_viewports[i];
			if (child->parent != node->self) {
				continue;
			}

			if (!nodes.find(child)) {
				nodes.push_back(child);
				result.insert(0, child);
			}
		}
	}

	return result;
}

void RendererViewport::_configure_3d_render_buffers(Viewport* p_viewport)
{
	if (p_viewport->render_buffers.is_valid()) {
		if (p_viewport->size.width == 0 || p_viewport->size.height == 0) {
			p_viewport->render_buffers.unref();
		}
		else {
			const float EPSILON = 0.0001;
			float scaling_3d_scale = p_viewport->scaling_3d_scale;
			RSE::ViewportScaling3DMode scaling_3d_mode = p_viewport->scaling_3d_mode;
			bool upscaler_available = p_viewport->fsr_enabled;
			RSE::ViewportScaling3DType scaling_type = RSE::scaling_3d_mode_type(scaling_3d_mode);

			if ((!upscaler_available || (scaling_type == RSE::VIEWPORT_SCALING_3D_TYPE_SPATIAL)) &&
				scaling_3d_scale >= (1.0 - EPSILON) && scaling_3d_scale <= (1.0 + EPSILON)) {
				// No 3D scaling for spatial modes? Ignore scaling mode, this just introduces
				// overhead.
				// - Mobile can't perform optimal path
				// - FSR does an extra pass (or 2 extra passes if 2D-MSAA is enabled)
				// Scaling = 1.0 on FSR2 and MetalFX temporal has benefits
				scaling_3d_scale = 1.0;
				scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_OFF;
			}

			if (scaling_3d_mode != RSE::VIEWPORT_SCALING_3D_MODE_OFF &&
				scaling_3d_mode != RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR &&
				scaling_3d_mode != RSE::VIEWPORT_SCALING_3D_MODE_NEAREST &&
				OS::get_current_rendering_method() == "gl_compatibility") {
				scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR;
				scaling_type = RSE::scaling_3d_mode_type(scaling_3d_mode);
				WARN_PRINT_ONCE("MetalFX and FSR upscaling are not supported in the Compatibility "
								"renderer. Falling back to bilinear scaling.");
			}

			if ((scaling_3d_mode == RSE::VIEWPORT_SCALING_3D_MODE_FSR ||
					scaling_3d_mode == RSE::VIEWPORT_SCALING_3D_MODE_FSR2 ||
					scaling_3d_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL) &&
				OS::get_current_rendering_method() == "mobile") {
				scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR;
				scaling_type = RSE::scaling_3d_mode_type(scaling_3d_mode);
				WARN_PRINT_ONCE("MetalFX temporal and FSR upscaling are not supported in the "
								"Mobile renderer. Falling back to bilinear scaling.");
			}

			if (scaling_3d_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL &&
				!RD::has_feature(RDC::SUPPORTS_METALFX_TEMPORAL)) {
				if (RD::has_feature(RDC::SUPPORTS_METALFX_SPATIAL)) {
					// Prefer MetalFX spatial if it is supported, which will be much more efficient
					// than FSR2, as the hardware already will struggle with FSR2.
					scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_METALFX_SPATIAL;
					WARN_PRINT_ONCE(
						"MetalFX temporal upscaling is not supported by the current renderer or "
						"hardware. Falling back to MetalFX Spatial scaling.");
				}
				else {
					scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_FSR2;
					WARN_PRINT_ONCE("MetalFX upscaling is not supported by the current renderer or "
									"hardware. Falling back to FSR 2 scaling.");
				}
				scaling_type = RSE::scaling_3d_mode_type(scaling_3d_mode);
			}

			if (scaling_3d_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_SPATIAL &&
				!RD::has_feature(RDC::SUPPORTS_METALFX_SPATIAL)) {
				scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_FSR;
				WARN_PRINT_ONCE("MetalFX spatial upscaling is not supported by the current "
								"renderer or hardware. Falling back to FSR scaling.");
			}

			RSE::ViewportMSAA msaa_3d = p_viewport->msaa_3d;

			// If MetalFX Temporal upscaling is supported, verify limits.
			if (scaling_3d_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL) {
				double min_scale =
					(double)RD::limit_get(RDC::LIMIT_METALFX_TEMPORAL_SCALER_MIN_SCALE) /
					1'000'000.0;
				double max_scale =
					(double)RD::limit_get(RDC::LIMIT_METALFX_TEMPORAL_SCALER_MAX_SCALE) /
					1'000'000.0;
				if ((double)scaling_3d_scale < min_scale || (double)scaling_3d_scale > max_scale) {
					scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_FSR2;
					WARN_PRINT_ONCE(
						vformat("MetalFX temporal upscaling scale is outside limits; scale must be "
								"between %f and %f. Falling back to FSR 2 3D resolution scaling.",
							min_scale, max_scale));
				}
				else if (msaa_3d != RSE::VIEWPORT_MSAA_DISABLED) {
					WARN_PRINT_ONCE("MetalFX temporal upscaling does not support 3D MSAA. "
									"Disabling 3D MSAA internally.");
					msaa_3d = RSE::VIEWPORT_MSAA_DISABLED;
				}
			}

			bool scaling_3d_is_not_bilinear =
				scaling_3d_mode != RSE::VIEWPORT_SCALING_3D_MODE_OFF &&
				scaling_3d_mode != RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR;
			bool use_taa = p_viewport->use_taa;

			if (scaling_3d_is_not_bilinear && scaling_3d_scale >= (1.0 + EPSILON)) {
				// FSR, MetalFX, and nearest-neighbor scaling are not designed for downsampling.
				// Fall back to bilinear scaling.
				WARN_PRINT_ONCE(
					"FSR, MetalFX, and nearest-neighbor 3D resolution scaling are not designed for "
					"downsampling. Falling back to bilinear 3D resolution scaling.");
				scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR;
				scaling_type = RSE::scaling_3d_mode_type(scaling_3d_mode);
			}

			if (scaling_3d_is_not_bilinear &&
				scaling_3d_mode != RSE::VIEWPORT_SCALING_3D_MODE_NEAREST && !upscaler_available) {
				// FSR is not actually available.
				// Fall back to bilinear scaling.
				WARN_PRINT_ONCE("FSR 3D resolution scaling is not available. Falling back to "
								"bilinear 3D resolution scaling.");
				scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR;
				scaling_type = RSE::scaling_3d_mode_type(scaling_3d_mode);
			}

			if (use_taa && scaling_type == RSE::VIEWPORT_SCALING_3D_TYPE_TEMPORAL) {
				// Temporal upscalers can't be used with TAA.
				// Turn it off and prefer using the temporal upscaler.
				WARN_PRINT_ONCE("FSR 2 or MetalFX Temporal is not compatible with TAA. Disabling "
								"TAA internally.");
				use_taa = false;
			}

			int target_width;
			int target_height;
			int render_width;
			int render_height;

			switch (scaling_3d_mode) {
			case RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR:
			case RSE::VIEWPORT_SCALING_3D_MODE_NEAREST:
				// Clamp 3D rendering resolution to reasonable values supported on most hardware.
				// This prevents freezing the engine or outright crashing on lower-end GPUs.
				target_width = p_viewport->size.width;
				target_height = p_viewport->size.height;
				render_width = CLAMP(target_width * scaling_3d_scale, 1, 16384);
				render_height = CLAMP(target_height * scaling_3d_scale, 1, 16384);
				break;
			case RSE::VIEWPORT_SCALING_3D_MODE_METALFX_SPATIAL:
			case RSE::VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL:
			case RSE::VIEWPORT_SCALING_3D_MODE_FSR:
			case RSE::VIEWPORT_SCALING_3D_MODE_FSR2:
				target_width = p_viewport->size.width;
				target_height = p_viewport->size.height;
				render_width = MAX(target_width * scaling_3d_scale,
					1.0); // target_width / (target_width * scaling)
				render_height = MAX(target_height * scaling_3d_scale, 1.0);
				break;
			case RSE::VIEWPORT_SCALING_3D_MODE_OFF:
				target_width = p_viewport->size.width;
				target_height = p_viewport->size.height;
				render_width = target_width;
				render_height = target_height;
				break;
			default:
				// This is an unknown mode.
				WARN_PRINT_ONCE(vformat(
					"Unknown scaling mode: %d. Disabling 3D resolution scaling.", scaling_3d_mode));
				scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_OFF;
				scaling_3d_scale = 1.0;
				target_width = p_viewport->size.width;
				target_height = p_viewport->size.height;
				render_width = target_width;
				render_height = target_height;
				break;
			}

			uint32_t jitter_phase_count = 0;
			if (scaling_type == RSE::VIEWPORT_SCALING_3D_TYPE_TEMPORAL) {
				// Implementation has been copied from ffxFsr2GetJitterPhaseCount.
				// Also used for MetalFX Temporal scaling.
				jitter_phase_count =
					uint32_t(8.0f * std::pow(float(target_width) / render_width, 2.0f));
			}
			else if (use_taa) {
				// Default jitter count for TAA.
				jitter_phase_count = 16;
			}

			p_viewport->internal_size = Size2(render_width, render_height);
			p_viewport->jitter_phase_count = jitter_phase_count;

			// At resolution scales lower than 1.0, use negative texture mipmap bias
			// to compensate for the loss of sharpness.
			const float texture_mipmap_bias =
				std::log2(MIN(scaling_3d_scale, 1.0)) + p_viewport->texture_mipmap_bias;

			RenderSceneBuffersConfiguration rb_config;
			rb_config.set_render_target(p_viewport->render_target);
			rb_config.set_internal_size(Size2i(render_width, render_height));
			rb_config.set_target_size(Size2(target_width, target_height));
			rb_config.set_view_count(p_viewport->view_count);
			rb_config.set_scaling_3d_mode(scaling_3d_mode);
			rb_config.set_msaa_3d(msaa_3d);
			rb_config.set_screen_space_aa(p_viewport->screen_space_aa);
			rb_config.set_fsr_sharpness(p_viewport->fsr_sharpness);
			rb_config.set_texture_mipmap_bias(texture_mipmap_bias);
			rb_config.set_anisotropic_filtering_level(p_viewport->anisotropic_filtering_level);
			rb_config.set_use_taa(use_taa);
			rb_config.set_use_debanding(p_viewport->use_debanding);

			p_viewport->render_buffers->configure(&rb_config);
		}
	}
}

void RendererViewport::_draw_3d(Viewport* p_viewport)
{
#ifndef _3D_DISABLED
	RENDER_TIMESTAMP("> Render 3D Scene");

	Ref<XRInterface> xr_interface;
#ifndef XR_DISABLED
	if (p_viewport->use_xr) {
		xr_interface = XRServer::get_primary_interface();
	}
#endif // XR_DISABLED

	if (p_viewport->use_occlusion_culling) {
		if (p_viewport->occlusion_buffer_dirty) {
			float aspect = p_viewport->size.aspect();
			int max_size = occlusion_rays_per_thread * MAX(1, OS::get_processor_count());

			int viewport_size = p_viewport->size.width * p_viewport->size.height;
			max_size = CLAMP(max_size, viewport_size / (32 * 32), viewport_size / (2 * 2));

			float height = Math::sqrt(max_size / aspect);
			Size2i new_size = Size2i(height * aspect, height);
			RendererSceneOcclusionCull::buffer_set_size(p_viewport->self, new_size);
			p_viewport->occlusion_buffer_dirty = false;
		}
	}

	float screen_mesh_lod_threshold =
		p_viewport->size.width > 0 ? (p_viewport->mesh_lod_threshold / float(p_viewport->size.width)) : 0.0f;
	RendererSceneCull::render_camera(p_viewport->render_buffers, p_viewport->camera,
		p_viewport->scenario, p_viewport->self, p_viewport->internal_size,
		p_viewport->jitter_phase_count, screen_mesh_lod_threshold, p_viewport->shadow_atlas,
		xr_interface, p_viewport->window_output_max_value, &p_viewport->render_info);

	RENDER_TIMESTAMP("< Render 3D Scene");
#endif // _3D_DISABLED
}

void RendererViewport::_draw_viewport(Viewport* p_viewport)
{
	if (p_viewport->measure_render_time) {
		String rt_id = "vp_begin_" + itos(p_viewport->self.get_id());
		RendererUtilities::capture_timestamp(rt_id);
		timestamp_vp_map[rt_id] = p_viewport->self;
	}

	if (OS::get_current_rendering_method() == "gl_compatibility") {
		// This is currently needed for GLES to keep the current window being rendered to up to date
		DisplayServer::gl_window_make_current(p_viewport->viewport_to_screen);
	}

	/* Camera should always be BEFORE any other 3D */

	bool can_draw_2d =
		!p_viewport->disable_2d &&
		p_viewport->view_count == 1; // Stereo rendering does not support 2D, no depth data
	bool scenario_draw_canvas_bg =
		false; // draw canvas, or some layer of it, as BG for 3D instead of in front
	int scenario_canvas_max_layer = 0;
	bool force_clear_render_target = false;

	for (int i = 0; i < RSE::VIEWPORT_RENDER_INFO_TYPE_MAX; i++) {
		for (int j = 0; j < RSE::VIEWPORT_RENDER_INFO_MAX; j++) {
			p_viewport->render_info[i][j] = 0;
		}
	}

	if (RendererSceneCull::is_scenario(p_viewport->scenario)) {
		RID environment = RendererSceneCull::scenario_get_environment(p_viewport->scenario);
		if (RendererSceneCull::is_environment(environment)) {
			if (can_draw_2d && !viewport_is_environment_disabled(p_viewport)) {
				scenario_draw_canvas_bg =
					RendererSceneCull::environment_get_background(environment) == RSE::ENV_BG_CANVAS;
				scenario_canvas_max_layer =
					RendererSceneCull::environment_get_canvas_max_layer(environment);
			}
			else if (RendererSceneCull::environment_get_background(environment) ==
					   RSE::ENV_BG_CANVAS) {
				// The scene renderer will still copy over the last frame, so we need to clear the
				// render target.
				force_clear_render_target = true;
			}
		}

		p_viewport->window_output_max_value = 1.0;
		DisplayServerEnums::WindowID parent_window = _get_containing_window(p_viewport);
		if (RD::data && parent_window != DisplayServerEnums::INVALID_WINDOW_ID) {
			RenderingContextDriver* context_driver = RD::get_context_driver();
			if (context_driver->window_get_hdr_output_enabled(parent_window)) {
				p_viewport->window_output_max_value =
					context_driver->window_get_output_max_linear_value(parent_window);
			}
		}
	}

	bool can_draw_3d = RendererSceneCull::is_camera(p_viewport->camera) && !p_viewport->disable_3d;

	if ((scenario_draw_canvas_bg || can_draw_3d) && !p_viewport->render_buffers.is_valid()) {
		// wants to draw 3D but there is no render buffer, create
		p_viewport->render_buffers = RendererSceneCull::render_buffers_create();

		_configure_3d_render_buffers(p_viewport);
	}

	Color bgcolor = p_viewport->transparent_bg ? Color(0, 0, 0, 0)
											   : RendererTextureStorage::get_default_clear_color();

	if (p_viewport->clear_mode != RSE::VIEWPORT_CLEAR_NEVER) {
		RendererTextureStorage::render_target_request_clear(p_viewport->render_target, bgcolor);
		if (p_viewport->clear_mode == RSE::VIEWPORT_CLEAR_ONLY_NEXT_FRAME) {
			p_viewport->clear_mode = RSE::VIEWPORT_CLEAR_NEVER;
		}
	}

	if (!scenario_draw_canvas_bg && can_draw_3d) {
		if (force_clear_render_target) {
			RendererTextureStorage::render_target_do_clear_request(p_viewport->render_target);
		}
		_draw_3d(p_viewport);
	}

	if (can_draw_2d) {
		RBMap<Viewport::CanvasKey, Viewport::CanvasData*> canvas_map;

		Rect2 clip_rect(0, 0, p_viewport->size.x, p_viewport->size.y);
		RendererCanvasRender::Light* lights = nullptr;
		RendererCanvasRender::Light* lights_with_shadow = nullptr;

		RendererCanvasRender::Light* directional_lights = nullptr;
		RendererCanvasRender::Light* directional_lights_with_shadow = nullptr;

		if (p_viewport->sdf_active) {
			// Process SDF.

			Rect2 sdf_rect =
				RendererTextureStorage::render_target_get_sdf_rect(p_viewport->render_target);

			RendererCanvasRender::LightOccluderInstance* occluders = nullptr;

			// Make list of occluders.
			for (KeyValue<RID, Viewport::CanvasData>& E : p_viewport->canvas_map) {
				RendererCanvasCull::Canvas* canvas =
					static_cast<RendererCanvasCull::Canvas*>(E.value.first.first);
				Transform2D xf =
					_canvas_get_transform(p_viewport, canvas, &E.value, clip_rect.size);

				for (RendererCanvasRender::LightOccluderInstance* F : canvas->occluders) {
					if (!F->enabled) {
						continue;
					}

					if (!Renderer::canvas->interpolation_enabled ||
						!F->interpolated) {
						F->xform_cache = xf * F->xform_curr;
					}
					else {
						real_t f = Engine::get_physics_interpolation_fraction();
						TransformInterpolator::interpolate_transform_2d(
							F->xform_prev, F->xform_curr, F->xform_cache, f);
						F->xform_cache = xf * F->xform_cache;
					}

					if (sdf_rect.intersects_transformed(F->xform_cache, F->aabb_cache)) {
						F->next = occluders;
						occluders = F;
					}
				}
			}

			Renderer::canvas_render->render_sdf(p_viewport->render_target, occluders);
			RendererTextureStorage::render_target_mark_sdf_enabled(p_viewport->render_target, true);

			p_viewport->sdf_active = false; // If used, gets set active again.
		}
		else {
			RendererTextureStorage::render_target_mark_sdf_enabled(
				p_viewport->render_target, false);
		}

		Rect2 shadow_rect;

		int shadow_count = 0;
		int directional_light_count = 0;

		RENDER_TIMESTAMP("Cull 2D Lights");
		for (KeyValue<RID, Viewport::CanvasData>& E : p_viewport->canvas_map) {
			RendererCanvasCull::Canvas* canvas =
				static_cast<RendererCanvasCull::Canvas*>(E.value.first.first);

			Transform2D xf = _canvas_get_transform(p_viewport, canvas, &E.value, clip_rect.size);

			// Find lights in canvas.

			for (RendererCanvasRender::Light* F : canvas->lights) {
				RendererCanvasRender::Light* cl = F;
				if (cl->enabled && cl->texture.is_valid()) {
					// not super efficient..
					Size2 tsize = RendererTextureStorage::texture_size_with_proxy(cl->texture);
					tsize *= cl->scale;

					Vector2 offset = tsize / 2.0;
					Rect2 local_rect = Rect2(-offset + cl->texture_offset, tsize);

					if (!Renderer::canvas->interpolation_enabled ||
						!cl->interpolated) {
						cl->xform_cache = xf * cl->xform_curr;
					}
					else {
						real_t f = Engine::get_physics_interpolation_fraction();
						TransformInterpolator::interpolate_transform_2d(
							cl->xform_prev, cl->xform_curr, cl->xform_cache, f);
						cl->xform_cache = xf * cl->xform_cache;
					}

					cl->rect_cache = cl->xform_cache.xform(local_rect);

					if (clip_rect.intersects(cl->rect_cache)) {
						cl->filter_next_ptr = lights;
						lights = cl;
						Transform2D scale;
						scale.scale(local_rect.size);
						scale.columns[2] = local_rect.position;
						cl->light_shader_xform = cl->xform_cache * scale;
						if (cl->use_shadow) {
							cl->shadows_next_ptr = lights_with_shadow;
							if (lights_with_shadow == nullptr) {
								shadow_rect = cl->rect_cache;
							}
							else {
								shadow_rect = shadow_rect.merge(cl->rect_cache);
							}
							lights_with_shadow = cl;
							cl->radius_cache = local_rect.size.length();
						}
					}
				}
			}

			for (RendererCanvasRender::Light* F : canvas->directional_lights) {
				RendererCanvasRender::Light* cl = F;
				if (cl->enabled) {
					cl->filter_next_ptr = directional_lights;
					directional_lights = cl;
					if (!Renderer::canvas->interpolation_enabled ||
						!cl->interpolated) {
						cl->xform_cache = xf * cl->xform_curr;
					}
					else {
						real_t f = Engine::get_physics_interpolation_fraction();
						TransformInterpolator::interpolate_transform_2d(
							cl->xform_prev, cl->xform_curr, cl->xform_cache, f);
						cl->xform_cache = xf * cl->xform_cache;
					}
					cl->xform_cache.columns[2] = Vector2(); // translation is pointless
					if (cl->use_shadow) {
						cl->shadows_next_ptr = directional_lights_with_shadow;
						directional_lights_with_shadow = cl;
					}

					directional_light_count++;

					if (directional_light_count == RSE::MAX_2D_DIRECTIONAL_LIGHTS) {
						break;
					}
				}
			}

			canvas_map[Viewport::CanvasKey(E.key, E.value.second.first, E.value.second.second)] = &E.value;
		}

		if (lights_with_shadow) {
			// update shadows if any

			RendererCanvasRender::LightOccluderInstance* occluders = nullptr;

			RENDER_TIMESTAMP("> Render PointLight2D Shadows");
			RENDER_TIMESTAMP("Cull LightOccluder2Ds");

			// make list of occluders
			for (KeyValue<RID, Viewport::CanvasData>& E : p_viewport->canvas_map) {
				RendererCanvasCull::Canvas* canvas =
					static_cast<RendererCanvasCull::Canvas*>(E.value.first.first);
				Transform2D xf =
					_canvas_get_transform(p_viewport, canvas, &E.value, clip_rect.size);

				for (RendererCanvasRender::LightOccluderInstance* F : canvas->occluders) {
					if (!F->enabled) {
						continue;
					}
					if (!Renderer::canvas->interpolation_enabled ||
						!F->interpolated) {
						F->xform_cache = xf * F->xform_curr;
					}
					else {
						real_t f = Engine::get_physics_interpolation_fraction();
						TransformInterpolator::interpolate_transform_2d(
							F->xform_prev, F->xform_curr, F->xform_cache, f);
						F->xform_cache = xf * F->xform_cache;
					}
					if (shadow_rect.intersects_transformed(F->xform_cache, F->aabb_cache)) {
						F->next = occluders;
						occluders = F;
					}
				}
			}
			// update the light shadowmaps with them

			RendererCanvasRender::Light* light = lights_with_shadow;
			while (light) {
				RENDER_TIMESTAMP("Render PointLight2D Shadow");

				Renderer::canvas_render->light_update_shadow(light->light_internal, shadow_count++,
					light->xform_cache.affine_inverse(), light->item_shadow_mask,
					light->radius_cache / 1000.0, light->radius_cache * 1.1, occluders,
					light->rect_cache);
				light = light->shadows_next_ptr;
			}

			RENDER_TIMESTAMP("< Render PointLight2D Shadows");
		}

		if (directional_lights_with_shadow) {
			// update shadows if any
			RendererCanvasRender::Light* light = directional_lights_with_shadow;
			while (light) {
				Vector2 light_dir =
					-light->xform_cache.columns[1].normalized(); // Y is light direction
				float cull_distance = light->directional_distance;

				Vector2 light_dir_sign;
				light_dir_sign.x = (Math::abs(light_dir.x) < CMP_EPSILON)
									   ? 0.0
									   : ((light_dir.x > 0.0) ? 1.0 : -1.0);
				light_dir_sign.y = (Math::abs(light_dir.y) < CMP_EPSILON)
									   ? 0.0
									   : ((light_dir.y > 0.0) ? 1.0 : -1.0);

				Vector2 points[6];
				int point_count = 0;

				for (int j = 0; j < 4; j++) {
					static const Vector2 signs[4] = {
						Vector2(1, 1), Vector2(1, 0), Vector2(0, 0), Vector2(0, 1)};
					Vector2 sign_cmp = signs[j] * 2.0 - Vector2(1.0, 1.0);
					Vector2 point = clip_rect.position + clip_rect.size * signs[j];

					if (sign_cmp == light_dir_sign) {
						// both point in same direction, plot offsetted
						points[point_count++] = point + light_dir * cull_distance;
					}
					else if (sign_cmp.x == light_dir_sign.x || sign_cmp.y == light_dir_sign.y) {
						int next_j = (j + 1) % 4;
						Vector2 next_sign_cmp = signs[next_j] * 2.0 - Vector2(1.0, 1.0);

						// one point in the same direction, plot segment

						if (next_sign_cmp.x == light_dir_sign.x ||
							next_sign_cmp.y == light_dir_sign.y) {
							if (light_dir_sign.x != 0.0 || light_dir_sign.y != 0.0) {
								points[point_count++] = point;
							}
							points[point_count++] = point + light_dir * cull_distance;
						}
						else {
							points[point_count++] = point + light_dir * cull_distance;
							if (light_dir_sign.x != 0.0 || light_dir_sign.y != 0.0) {
								points[point_count++] = point;
							}
						}
					}
					else {
						// plot normally
						points[point_count++] = point;
					}
				}

				Vector2 xf_points[6];

				RendererCanvasRender::LightOccluderInstance* occluders = nullptr;

				RENDER_TIMESTAMP("> Render DirectionalLight2D Shadows");

				// Make list of occluders.
				for (KeyValue<RID, Viewport::CanvasData>& E : p_viewport->canvas_map) {
					RendererCanvasCull::Canvas* canvas =
						static_cast<RendererCanvasCull::Canvas*>(E.value.first.first);
					Transform2D xf =
						_canvas_get_transform(p_viewport, canvas, &E.value, clip_rect.size);

					for (RendererCanvasRender::LightOccluderInstance* F : canvas->occluders) {
						if (!F->enabled) {
							continue;
						}
						if (!Renderer::canvas->interpolation_enabled ||
							!F->interpolated) {
							F->xform_cache = xf * F->xform_curr;
						}
						else {
							real_t f = Engine::get_physics_interpolation_fraction();
							TransformInterpolator::interpolate_transform_2d(
								F->xform_prev, F->xform_curr, F->xform_cache, f);
							F->xform_cache = xf * F->xform_cache;
						}
						Transform2D localizer = F->xform_cache.affine_inverse();

						for (int j = 0; j < point_count; j++) {
							xf_points[j] = localizer.xform(points[j]);
						}
						if (F->aabb_cache.intersects_filled_polygon(xf_points, point_count)) {
							F->next = occluders;
							occluders = F;
						}
					}
				}

				Renderer::canvas_render->light_update_directional_shadow(light->light_internal,
					shadow_count++, light->xform_cache, light->item_shadow_mask, cull_distance,
					clip_rect, occluders);

				light = light->shadows_next_ptr;
			}

			RENDER_TIMESTAMP("< Render DirectionalLight2D Shadows");
		}

		if (scenario_draw_canvas_bg && canvas_map.begin() &&
			canvas_map.begin()->key.get_layer() > scenario_canvas_max_layer) {
			// There may be an outstanding clear request if a clear was requested, but no 2D
			// elements were drawn. Clear now otherwise we copy over garbage from the render target.
			RendererTextureStorage::render_target_do_clear_request(p_viewport->render_target);
			if (!can_draw_3d) {
				RendererSceneCull::render_empty_scene(p_viewport->render_buffers,
					p_viewport->scenario, p_viewport->shadow_atlas,
					p_viewport->window_output_max_value);
			}
			else {
				_draw_3d(p_viewport);
			}
			scenario_draw_canvas_bg = false;
		}

		int canvas_idx = 0;
		for (const KeyValue<Viewport::CanvasKey, Viewport::CanvasData*>& E : canvas_map) {
			RendererCanvasCull::Canvas* canvas =
				static_cast<RendererCanvasCull::Canvas*>(E.value->first.first);

			Transform2D xform = _canvas_get_transform(p_viewport, canvas, E.value, clip_rect.size);

			RendererCanvasRender::Light* canvas_lights = nullptr;
			RendererCanvasRender::Light* canvas_directional_lights = nullptr;

			RendererCanvasRender::Light* ptr = lights;
			while (ptr) {
				if (E.value->second.first >= ptr->layer_min && E.value->second.first <= ptr->layer_max) {
					ptr->next_ptr = canvas_lights;
					canvas_lights = ptr;
				}
				ptr = ptr->filter_next_ptr;
			}

			ptr = directional_lights;
			while (ptr) {
				if (E.value->second.first >= ptr->layer_min && E.value->second.first <= ptr->layer_max) {
					ptr->next_ptr = canvas_directional_lights;
					canvas_directional_lights = ptr;
				}
				ptr = ptr->filter_next_ptr;
			}

			RENDER_TIMESTAMP("> Render Canvas " + itos(canvas_idx));

			Renderer::canvas->render_canvas(p_viewport->render_target, canvas, xform, canvas_lights,
				canvas_directional_lights, clip_rect, p_viewport->texture_filter,
				p_viewport->texture_repeat, p_viewport->snap_2d_transforms_to_pixel,
				p_viewport->snap_2d_vertices_to_pixel, p_viewport->canvas_cull_mask,
				&p_viewport->render_info);

			RENDER_TIMESTAMP("< Render Canvas " + itos(canvas_idx));

			if (Renderer::canvas->was_sdf_used()) {
				p_viewport->sdf_active = true;
			}

			if (scenario_draw_canvas_bg && E.key.get_layer() >= scenario_canvas_max_layer) {
				// There may be an outstanding clear request if a clear was requested, but no 2D
				// elements were drawn. Clear now otherwise we copy over garbage from the render
				// target.
				RendererTextureStorage::render_target_do_clear_request(p_viewport->render_target);
				if (!can_draw_3d) {
					RendererSceneCull::render_empty_scene(p_viewport->render_buffers,
						p_viewport->scenario, p_viewport->shadow_atlas,
						p_viewport->window_output_max_value);
				}
				else {
					_draw_3d(p_viewport);
				}

				scenario_draw_canvas_bg = false;
			}

			canvas_idx++;
		}

		if (scenario_draw_canvas_bg) {
			// There may be an outstanding clear request if a clear was requested, but no 2D
			// elements were drawn. Clear now otherwise we copy over garbage from the render target.
			RendererTextureStorage::render_target_do_clear_request(p_viewport->render_target);
			if (!can_draw_3d) {
				RendererSceneCull::render_empty_scene(p_viewport->render_buffers,
					p_viewport->scenario, p_viewport->shadow_atlas,
					p_viewport->window_output_max_value);
			}
			else {
				_draw_3d(p_viewport);
			}
		}
	}

	if (RendererTextureStorage::render_target_is_clear_requested(p_viewport->render_target)) {
		// was never cleared in the end, force clear it
		RendererTextureStorage::render_target_do_clear_request(p_viewport->render_target);
	}

	if (RendererTextureStorage::render_target_get_msaa_needs_resolve(p_viewport->render_target)) {
		WARN_PRINT_ONCE("2D MSAA is enabled while there is no 2D content. Disable 2D MSAA for "
						"better performance.");
		RendererTextureStorage::render_target_do_msaa_resolve(p_viewport->render_target);
	}

	if (p_viewport->measure_render_time) {
		String rt_id = "vp_end_" + itos(p_viewport->self.get_id());
		RendererUtilities::capture_timestamp(rt_id);
		timestamp_vp_map[rt_id] = p_viewport->self;
	}
}

DisplayServerEnums::WindowID RendererViewport::_get_containing_window(Viewport* p_viewport)
{
	if (p_viewport->viewport_to_screen != DisplayServerEnums::INVALID_WINDOW_ID) {
		return p_viewport->viewport_to_screen;
	}

	if (p_viewport->parent.is_valid()) {
		Viewport* parent = viewport_owner.get_or_null(p_viewport->parent);
		if (parent) {
			return _get_containing_window(parent);
		}
	}

	return DisplayServerEnums::INVALID_WINDOW_ID;
}

RID RendererViewport::viewport_allocate() { return viewport_owner.allocate_rid(); }

void RendererViewport::viewport_initialize(RID p_rid)
{
	viewport_owner.initialize_rid(p_rid);
	Viewport* viewport = viewport_owner.get_or_null(p_rid);
	viewport->self = p_rid;
	viewport->render_target = RendererTextureStorage::render_target_create();
	viewport->shadow_atlas = RendererLightStorage::shadow_atlas_create();
	viewport->viewport_render_direct_to_screen = false;

	viewport->fsr_enabled = RendererCompositor::is_low_end() && !viewport->disable_3d;
}

#ifndef XR_DISABLED
void RendererViewport::viewport_set_use_xr(RID p_viewport, bool p_use_xr)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	if (viewport->use_xr == p_use_xr) {
		return;
	}

	viewport->use_xr = p_use_xr;

	// Re-configure the 3D render buffers when disabling XR. They'll get
	// re-configured when enabling XR in draw_viewports().
	if (!p_use_xr) {
		viewport->view_count = 1;
		_configure_3d_render_buffers(viewport);
	}
}
#endif // !XR_DISABLED

void RendererViewport::viewport_set_scaling_3d_mode(
	RID p_viewport, RSE::ViewportScaling3DMode p_mode)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);
	const String rendering_method = OS::get_current_rendering_method();
	if (rendering_method != "forward_plus") {
		if (p_mode == RSE::VIEWPORT_SCALING_3D_MODE_FSR) {
			WARN_PRINT_ONCE_ED(
				"FSR1 3D scaling is only available when using the Forward+ renderer.");
			return;
		}
		if (p_mode == RSE::VIEWPORT_SCALING_3D_MODE_FSR2) {
			WARN_PRINT_ONCE_ED(
				"FSR2 3D scaling is only available when using the Forward+ renderer.");
			return;
		}
		if (p_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL) {
			WARN_PRINT_ONCE_ED(
				"MetalFX Temporal 3D scaling is only available when using the Forward+ renderer.");
			return;
		}
	}
	if (rendering_method == "gl_compatibility" &&
		p_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_SPATIAL) {
		WARN_PRINT_ONCE_ED("MetalFX Spatial 3D scaling is only available when using the Forward+ "
						   "or Mobile renderer.");
		return;
	}

	if (viewport->scaling_3d_mode == p_mode) {
		return;
	}

	bool motion_vectors_before = _viewport_requires_motion_vectors(viewport);
	viewport->scaling_3d_mode = p_mode;

	bool motion_vectors_after = _viewport_requires_motion_vectors(viewport);
	if (motion_vectors_before != motion_vectors_after) {
		num_viewports_with_motion_vectors += motion_vectors_after ? 1 : -1;
	}

	_configure_3d_render_buffers(viewport);
}

void RendererViewport::viewport_set_fsr_sharpness(RID p_viewport, float p_sharpness)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->fsr_sharpness = p_sharpness;
	_configure_3d_render_buffers(viewport);
}

void RendererViewport::viewport_set_texture_mipmap_bias(RID p_viewport, float p_mipmap_bias)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->texture_mipmap_bias = p_mipmap_bias;
	_configure_3d_render_buffers(viewport);
}

void RendererViewport::viewport_set_anisotropic_filtering_level(
	RID p_viewport, RSE::ViewportAnisotropicFiltering p_anisotropic_filtering_level)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->anisotropic_filtering_level = p_anisotropic_filtering_level;
	_configure_3d_render_buffers(viewport);
}

void RendererViewport::viewport_set_scaling_3d_scale(RID p_viewport, float p_scaling_3d_scale)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	// Clamp to reasonable values that are actually useful.
	// Values above 2.0 don't serve a practical purpose since the viewport
	// isn't displayed with mipmaps.
	if (viewport->scaling_3d_scale == CLAMP(p_scaling_3d_scale, 0.1, 2.0)) {
		return;
	}

	viewport->scaling_3d_scale = CLAMP(p_scaling_3d_scale, 0.1, 2.0);
	_configure_3d_render_buffers(viewport);
}

void RendererViewport::viewport_set_size(
	RID p_viewport, int p_width, int p_height, int p_view_count)
{
	ERR_FAIL_COND(p_width < 0 || p_height < 0 || p_view_count < 0);

	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	_viewport_set_size(viewport, p_width, p_height, p_view_count);
}

void RendererViewport::_viewport_set_size(
	Viewport* p_viewport, int p_width, int p_height, uint32_t p_view_count)
{
	Size2i new_size(p_width, p_height);
	if (p_viewport->size != new_size || p_viewport->view_count != p_view_count) {
		p_viewport->size = new_size;
		p_viewport->view_count = p_view_count;

		RendererTextureStorage::render_target_set_size(
			p_viewport->render_target, p_width, p_height, p_view_count);
		_configure_3d_render_buffers(p_viewport);

		p_viewport->occlusion_buffer_dirty = true;
	}
}

bool RendererViewport::_viewport_requires_motion_vectors(Viewport* p_viewport)
{
	return p_viewport->use_taa ||
		   RSE::scaling_3d_mode_type(p_viewport->scaling_3d_mode) ==
			   RSE::VIEWPORT_SCALING_3D_TYPE_TEMPORAL ||
		   p_viewport->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_MOTION_VECTORS ||
		   p_viewport->force_motion_vectors;
}

void RendererViewport::viewport_set_active(RID p_viewport, bool p_active)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	if (p_active) {
		ERR_FAIL_COND_MSG(
			active_viewports.has(viewport), "Can't make active a Viewport that is already active.");
		viewport->occlusion_buffer_dirty = true;
		active_viewports.push_back(viewport);
	}
	else {
		active_viewports.erase(viewport);
	}

	sorted_active_viewports_dirty = true;
}

void RendererViewport::viewport_set_parent_viewport(RID p_viewport, RID p_parent_viewport)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->parent = p_parent_viewport;
}

void RendererViewport::viewport_set_clear_mode(RID p_viewport, RSE::ViewportClearMode p_clear_mode)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->clear_mode = p_clear_mode;
}

void RendererViewport::viewport_attach_to_screen(
	RID p_viewport, const Rect2& p_rect, DisplayServerEnums::WindowID p_screen)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	if (p_screen != DisplayServerEnums::INVALID_WINDOW_ID) {
		// If using OpenGL we can optimize this operation by rendering directly to system_fbo
		// instead of rendering to fbo and copying to system_fbo after
		if (RendererCompositor::is_low_end() && viewport->viewport_render_direct_to_screen) {
			RendererTextureStorage::render_target_set_size(
				viewport->render_target, p_rect.size.x, p_rect.size.y, viewport->view_count);
			RendererTextureStorage::render_target_set_position(
				viewport->render_target, p_rect.position.x, p_rect.position.y);
		}

		viewport->viewport_to_screen_rect = p_rect;
		viewport->viewport_to_screen = p_screen;
	}
	else {
		// if render_direct_to_screen was used, reset size and position
		if (RendererCompositor::is_low_end() && viewport->viewport_render_direct_to_screen) {
			RendererTextureStorage::render_target_set_position(viewport->render_target, 0, 0);
			RendererTextureStorage::render_target_set_size(
				viewport->render_target, viewport->size.x, viewport->size.y, viewport->view_count);
		}

		viewport->viewport_to_screen_rect = Rect2();
		viewport->viewport_to_screen = DisplayServerEnums::INVALID_WINDOW_ID;
	}
}

void RendererViewport::viewport_set_render_direct_to_screen(RID p_viewport, bool p_enable)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	if (p_enable == viewport->viewport_render_direct_to_screen) {
		return;
	}

	// if disabled, reset render_target size and position
	if (!p_enable) {
		RendererTextureStorage::render_target_set_position(viewport->render_target, 0, 0);
		RendererTextureStorage::render_target_set_size(
			viewport->render_target, viewport->size.x, viewport->size.y, viewport->view_count);
	}

	RendererTextureStorage::render_target_set_direct_to_screen(viewport->render_target, p_enable);
	viewport->viewport_render_direct_to_screen = p_enable;

	// if attached to screen already, setup screen size and position, this needs to happen after
	// setting flag to avoid an unnecessary buffer allocation
	if (RendererCompositor::is_low_end() && viewport->viewport_to_screen_rect != Rect2() &&
		p_enable) {
		RendererTextureStorage::render_target_set_size(viewport->render_target,
			viewport->viewport_to_screen_rect.size.x, viewport->viewport_to_screen_rect.size.y,
			viewport->view_count);
		RendererTextureStorage::render_target_set_position(viewport->render_target,
			viewport->viewport_to_screen_rect.position.x,
			viewport->viewport_to_screen_rect.position.y);
	}
}

void RendererViewport::viewport_set_update_mode(RID p_viewport, RSE::ViewportUpdateMode p_mode)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->update_mode = p_mode;
}

RSE::ViewportUpdateMode RendererViewport::viewport_get_update_mode(RID p_viewport) const
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL_V(viewport, RSE::VIEWPORT_UPDATE_DISABLED);

	return viewport->update_mode;
}

RID RendererViewport::viewport_get_render_target(RID p_viewport) const
{
	const Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL_V(viewport, RID());

	return viewport->render_target;
}

RID RendererViewport::viewport_get_texture(RID p_viewport) const
{
	const Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL_V(viewport, RID());

	return RendererTextureStorage::render_target_get_texture(viewport->render_target);
}

RID RendererViewport::viewport_get_occluder_debug_texture(RID p_viewport) const
{
	const Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL_V(viewport, RID());

	if (viewport->use_occlusion_culling &&
		viewport->debug_draw == RSE::VIEWPORT_DEBUG_DRAW_OCCLUDERS) {
		return RendererSceneOcclusionCull::buffer_get_debug_texture(p_viewport);
	}
	return RID();
}

void RendererViewport::viewport_set_prev_camera_data(
	RID p_viewport, const RendererSceneRender::CameraData* p_camera_data)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);
	uint64_t frame = RendererCompositor::get_frame_number();
	if (viewport->prev_camera_data_frame != frame) {
		viewport->prev_camera_data = *p_camera_data;
		viewport->prev_camera_data_frame = frame;
	}
}

const RendererSceneRender::CameraData* RendererViewport::viewport_get_prev_camera_data(
	RID p_viewport)
{
	const Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL_V(viewport, nullptr);
	return &viewport->prev_camera_data;
}

void RendererViewport::viewport_set_disable_2d(RID p_viewport, bool p_disable)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->disable_2d = p_disable;
}

void RendererViewport::viewport_set_environment_mode(
	RID p_viewport, RSE::ViewportEnvironmentMode p_mode)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->disable_environment = p_mode;
}

bool RendererViewport::viewport_is_environment_disabled(Viewport* viewport)
{
	ERR_FAIL_NULL_V(viewport, false);

	if (viewport->parent.is_valid() &&
		viewport->disable_environment == RSE::VIEWPORT_ENVIRONMENT_INHERIT) {
		Viewport* parent = viewport_owner.get_or_null(viewport->parent);
		return viewport_is_environment_disabled(parent);
	}
	return viewport->disable_environment == RSE::VIEWPORT_ENVIRONMENT_DISABLED;
}

void RendererViewport::viewport_set_disable_3d(RID p_viewport, bool p_disable)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->disable_3d = p_disable;
}

void RendererViewport::viewport_attach_camera(RID p_viewport, RID p_camera)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->camera = p_camera;
}

void RendererViewport::viewport_set_scenario(RID p_viewport, RID p_scenario)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	if (viewport->scenario.is_valid()) {
		RendererSceneCull::scenario_remove_viewport_visibility_mask(viewport->scenario, p_viewport);
	}

	viewport->scenario = p_scenario;
	if (viewport->use_occlusion_culling) {
		RendererSceneOcclusionCull::buffer_set_scenario(p_viewport, p_scenario);
	}
}

void RendererViewport::viewport_attach_canvas(RID p_viewport, RID p_canvas)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	ERR_FAIL_COND(viewport->canvas_map.has(p_canvas));
	RendererCanvasCull::Canvas* canvas = Renderer::canvas->canvas_owner.get_or_null(p_canvas);
	ERR_FAIL_NULL(canvas);

	canvas->viewports.insert(p_viewport);
	viewport->canvas_map[p_canvas] = Viewport::CanvasData();
	viewport->canvas_map[p_canvas].second.first = 0;
	viewport->canvas_map[p_canvas].second.second = 0;
	viewport->canvas_map[p_canvas].first.first = canvas;
}

void RendererViewport::viewport_remove_canvas(RID p_viewport, RID p_canvas)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	RendererCanvasCull::Canvas* canvas = Renderer::canvas->canvas_owner.get_or_null(p_canvas);
	ERR_FAIL_NULL(canvas);

	viewport->canvas_map.erase(p_canvas);
	canvas->viewports.erase(p_viewport);
}

void RendererViewport::viewport_set_canvas_transform(
	RID p_viewport, RID p_canvas, const Transform2D& p_offset)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	ERR_FAIL_COND(!viewport->canvas_map.has(p_canvas));
	viewport->canvas_map[p_canvas].first.second = p_offset;
}

void RendererViewport::viewport_set_transparent_background(RID p_viewport, bool p_enabled)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);
	if (viewport->transparent_bg == p_enabled) {
		return;
	}

	RendererTextureStorage::render_target_set_transparent(viewport->render_target, p_enabled);
	viewport->transparent_bg = p_enabled;
}

void RendererViewport::viewport_set_global_canvas_transform(
	RID p_viewport, const Transform2D& p_transform)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->global_transform = p_transform;
}

void RendererViewport::viewport_set_canvas_stacking(
	RID p_viewport, RID p_canvas, int p_layer, int p_sublayer)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	ERR_FAIL_COND(!viewport->canvas_map.has(p_canvas));
	viewport->canvas_map[p_canvas].second.first = p_layer;
	viewport->canvas_map[p_canvas].second.second = p_sublayer;
}

void RendererViewport::viewport_set_positional_shadow_atlas_size(
	RID p_viewport, int p_size, bool p_16_bits)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->shadow_atlas_size = p_size;
	viewport->shadow_atlas_16_bits = p_16_bits;

	RendererLightStorage::shadow_atlas_set_size(
		viewport->shadow_atlas, viewport->shadow_atlas_size, viewport->shadow_atlas_16_bits);
}

void RendererViewport::viewport_set_positional_shadow_atlas_quadrant_subdivision(
	RID p_viewport, int p_quadrant, int p_subdiv)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	RendererLightStorage::shadow_atlas_set_quadrant_subdivision(
		viewport->shadow_atlas, p_quadrant, p_subdiv);
}

void RendererViewport::viewport_set_msaa_2d(RID p_viewport, RSE::ViewportMSAA p_msaa)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	if (viewport->msaa_2d == p_msaa) {
		return;
	}
	viewport->msaa_2d = p_msaa;
	RendererTextureStorage::render_target_set_msaa(viewport->render_target, p_msaa);
}

void RendererViewport::viewport_set_msaa_3d(RID p_viewport, RSE::ViewportMSAA p_msaa)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	if (viewport->msaa_3d == p_msaa) {
		return;
	}
	viewport->msaa_3d = p_msaa;
	_configure_3d_render_buffers(viewport);
}

void RendererViewport::viewport_set_use_hdr_2d(RID p_viewport, bool p_use_hdr_2d)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	if (viewport->use_hdr_2d == p_use_hdr_2d) {
		return;
	}
	viewport->use_hdr_2d = p_use_hdr_2d;
	RendererTextureStorage::render_target_set_use_hdr(viewport->render_target, p_use_hdr_2d);
	_configure_3d_render_buffers(viewport);
}

bool RendererViewport::viewport_is_using_hdr_2d(RID p_viewport) const
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL_V(viewport, false);

	return viewport->use_hdr_2d;
}

void RendererViewport::viewport_set_screen_space_aa(
	RID p_viewport, RSE::ViewportScreenSpaceAA p_mode)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);
	if (OS::get_current_rendering_method() == "gl_compatibility" &&
		p_mode != RSE::VIEWPORT_SCREEN_SPACE_AA_DISABLED) {
		WARN_PRINT_ONCE_ED(
			"Screen-space AA is only available when using the Forward+ or Mobile renderer.");
		return;
	}

	if (viewport->screen_space_aa == p_mode) {
		return;
	}
	viewport->screen_space_aa = p_mode;
	_configure_3d_render_buffers(viewport);
}

void RendererViewport::viewport_set_use_taa(RID p_viewport, bool p_use_taa)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);
	if (OS::get_current_rendering_method() != "forward_plus") {
		WARN_PRINT_ONCE_ED("TAA is only available when using the Forward+ renderer.");
		return;
	}

	if (viewport->use_taa == p_use_taa) {
		return;
	}

	bool motion_vectors_before = _viewport_requires_motion_vectors(viewport);
	viewport->use_taa = p_use_taa;

	bool motion_vectors_after = _viewport_requires_motion_vectors(viewport);
	if (motion_vectors_before != motion_vectors_after) {
		num_viewports_with_motion_vectors += motion_vectors_after ? 1 : -1;
	}

	_configure_3d_render_buffers(viewport);
}

void RendererViewport::viewport_set_use_debanding(RID p_viewport, bool p_use_debanding)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	if (viewport->use_debanding == p_use_debanding) {
		return;
	}
	viewport->use_debanding = p_use_debanding;
	RendererTextureStorage::render_target_set_use_debanding(
		viewport->render_target, p_use_debanding);
	_configure_3d_render_buffers(viewport);
}

void RendererViewport::viewport_set_force_motion_vectors(
	RID p_viewport, bool p_force_motion_vectors)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	_viewport_set_force_motion_vectors(viewport, p_force_motion_vectors);
}

void RendererViewport::_viewport_set_force_motion_vectors(
	RendererViewport::Viewport* p_viewport, bool p_force_motion_vectors)
{
	if (p_viewport->force_motion_vectors == p_force_motion_vectors) {
		return;
	}

	bool motion_vectors_before = _viewport_requires_motion_vectors(p_viewport);
	p_viewport->force_motion_vectors = p_force_motion_vectors;

	bool motion_vectors_after = _viewport_requires_motion_vectors(p_viewport);
	if (motion_vectors_before != motion_vectors_after) {
		num_viewports_with_motion_vectors += motion_vectors_after ? 1 : -1;
	}

	_configure_3d_render_buffers(p_viewport);
}

void RendererViewport::viewport_set_use_occlusion_culling(
	RID p_viewport, bool p_use_occlusion_culling)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	if (viewport->use_occlusion_culling == p_use_occlusion_culling) {
		return;
	}
	viewport->use_occlusion_culling = p_use_occlusion_culling;

	if (viewport->use_occlusion_culling) {
		RendererSceneOcclusionCull::add_buffer(p_viewport);
		RendererSceneOcclusionCull::buffer_set_scenario(p_viewport, viewport->scenario);
	}
	else {
		RendererSceneOcclusionCull::remove_buffer(p_viewport);
	}

	viewport->occlusion_buffer_dirty = true;
}

void RendererViewport::viewport_set_occlusion_rays_per_thread(int p_rays_per_thread)
{
	if (occlusion_rays_per_thread == p_rays_per_thread) {
		return;
	}

	occlusion_rays_per_thread = p_rays_per_thread;

	for (int i = 0; i < active_viewports.size(); i++) {
		active_viewports[i]->occlusion_buffer_dirty = true;
	}
}

void RendererViewport::viewport_set_occlusion_culling_build_quality(
	RSE::ViewportOcclusionCullingBuildQuality p_quality)
{
	RendererSceneOcclusionCull::set_build_quality(p_quality);
}

void RendererViewport::viewport_set_mesh_lod_threshold(RID p_viewport, float p_pixels)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->mesh_lod_threshold = p_pixels;
}

int RendererViewport::viewport_get_render_info(
	RID p_viewport, RSE::ViewportRenderInfoType p_type, RSE::ViewportRenderInfo p_info)
{
	ERR_FAIL_INDEX_V(p_type, RSE::VIEWPORT_RENDER_INFO_TYPE_MAX, -1);
	ERR_FAIL_INDEX_V(p_info, RSE::VIEWPORT_RENDER_INFO_MAX, -1);

	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	if (!viewport) {
		return 0; // there should be a lock here..
	}

	return viewport->render_info[p_type][p_info];
}

void RendererViewport::viewport_set_debug_draw(RID p_viewport, RSE::ViewportDebugDraw p_draw)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	bool motion_vectors_before = _viewport_requires_motion_vectors(viewport);
	viewport->debug_draw = p_draw;

	bool motion_vectors_after = _viewport_requires_motion_vectors(viewport);
	if (motion_vectors_before != motion_vectors_after) {
		num_viewports_with_motion_vectors += motion_vectors_after ? 1 : -1;
	}
}

void RendererViewport::viewport_set_measure_render_time(RID p_viewport, bool p_enable)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->measure_render_time = p_enable;
}

float RendererViewport::viewport_get_measured_render_time_cpu(RID p_viewport) const
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL_V(viewport, 0);

	return double(viewport->time_cpu_end - viewport->time_cpu_begin) / 1000.0;
}

float RendererViewport::viewport_get_measured_render_time_gpu(RID p_viewport) const
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL_V(viewport, 0);

	return double((viewport->time_gpu_end - viewport->time_gpu_begin) / 1000) / 1000.0;
}

void RendererViewport::viewport_set_snap_2d_transforms_to_pixel(RID p_viewport, bool p_enabled)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);
	viewport->snap_2d_transforms_to_pixel = p_enabled;
}

void RendererViewport::viewport_set_snap_2d_vertices_to_pixel(RID p_viewport, bool p_enabled)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);
	viewport->snap_2d_vertices_to_pixel = p_enabled;
}

void RendererViewport::viewport_set_default_canvas_item_texture_filter(
	RID p_viewport, RSE::CanvasItemTextureFilter p_filter)
{
	ERR_FAIL_COND_MSG(p_filter == RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT,
		"Viewport does not accept DEFAULT as texture filter (it's the topmost choice already).)");
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->texture_filter = p_filter;
}

void RendererViewport::viewport_set_default_canvas_item_texture_repeat(
	RID p_viewport, RSE::CanvasItemTextureRepeat p_repeat)
{
	ERR_FAIL_COND_MSG(p_repeat == RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT,
		"Viewport does not accept DEFAULT as texture repeat (it's the topmost choice already).)");
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	viewport->texture_repeat = p_repeat;
}

void RendererViewport::viewport_set_sdf_oversize_and_scale(
	RID p_viewport, RSE::ViewportSDFOversize p_size, RSE::ViewportSDFScale p_scale)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	RendererTextureStorage::render_target_set_sdf_size_and_scale(
		viewport->render_target, p_size, p_scale);
}

RID RendererViewport::viewport_find_from_screen_attachment(DisplayServerEnums::WindowID p_id) const
{
	RID* rids = nullptr;
	uint32_t rid_count = viewport_owner.get_rid_count();
	rids = (RID*)alloca(sizeof(RID) * rid_count);
	viewport_owner.fill_owned_buffer(rids);
	for (uint32_t i = 0; i < rid_count; i++) {
		Viewport* viewport = viewport_owner.get_or_null(rids[i]);
		if (viewport->viewport_to_screen == p_id) {
			return rids[i];
		}
	}
	return RID();
}

void RendererViewport::viewport_set_vrs_mode(RID p_viewport, RSE::ViewportVRSMode p_mode)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	RendererTextureStorage::render_target_set_vrs_mode(viewport->render_target, p_mode);
	_configure_3d_render_buffers(viewport);
}

void RendererViewport::viewport_set_vrs_update_mode(
	RID p_viewport, RSE::ViewportVRSUpdateMode p_mode)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	RendererTextureStorage::render_target_set_vrs_update_mode(viewport->render_target, p_mode);
}

void RendererViewport::viewport_set_vrs_texture(RID p_viewport, RID p_texture)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);

	RendererTextureStorage::render_target_set_vrs_texture(viewport->render_target, p_texture);
	_configure_3d_render_buffers(viewport);
}

bool RendererViewport::free(RID p_rid)
{
	if (viewport_owner.owns(p_rid)) {
		Viewport* viewport = viewport_owner.get_or_null(p_rid);

		RendererTextureStorage::render_target_free(viewport->render_target);
		RendererLightStorage::shadow_atlas_free(viewport->shadow_atlas);
		if (viewport->render_buffers.is_valid()) {
			viewport->render_buffers.unref();
		}

		while (viewport->canvas_map.begin()) {
			viewport_remove_canvas(p_rid, viewport->canvas_map.begin()->key);
		}

		viewport_set_scenario(p_rid, RID());
		active_viewports.erase(viewport);
		sorted_active_viewports_dirty = true;

		if (viewport->use_occlusion_culling) {
			RendererSceneOcclusionCull::remove_buffer(p_rid);
		}

		if (_viewport_requires_motion_vectors(viewport)) {
			num_viewports_with_motion_vectors--;
		}

		viewport_owner.free(p_rid);

		return true;
	}

	return false;
}

void RendererViewport::handle_timestamp(
	String p_timestamp, uint64_t p_cpu_time, uint64_t p_gpu_time)
{
	RID* vp = timestamp_vp_map.getptr(p_timestamp);
	if (!vp) {
		return;
	}

	Viewport* viewport = viewport_owner.get_or_null(*vp);
	if (!viewport) {
		return;
	}

	if (p_timestamp.begins_with("vp_begin")) {
		viewport->time_cpu_begin = p_cpu_time;
		viewport->time_gpu_begin = p_gpu_time;
	}

	if (p_timestamp.begins_with("vp_end")) {
		viewport->time_cpu_end = p_cpu_time;
		viewport->time_gpu_end = p_gpu_time;
	}
}

void RendererViewport::viewport_set_canvas_cull_mask(RID p_viewport, uint32_t p_canvas_cull_mask)
{
	Viewport* viewport = viewport_owner.get_or_null(p_viewport);
	ERR_FAIL_NULL(viewport);
	viewport->canvas_cull_mask = p_canvas_cull_mask;
}

// Workaround for setting this on thread.
void RendererViewport::call_set_vsync_mode(
	DisplayServerEnums::VSyncMode p_mode, DisplayServerEnums::WindowID p_window)
{
	DisplayServer::window_set_vsync_mode(p_mode, p_window);
}

int RendererViewport::get_total_objects_drawn() const { return total_objects_drawn; }

int RendererViewport::get_total_primitives_drawn() const { return total_vertices_drawn; }

int RendererViewport::get_total_draw_calls_used() const { return total_draw_calls_used; }

int RendererViewport::get_num_viewports_with_motion_vectors() const
{
	return num_viewports_with_motion_vectors;
}

void RendererViewport::draw_viewports(bool p_swap_buffers)
{
	draw_viewports_pass++;
	total_objects_drawn = 0;
	total_vertices_drawn = 0;
	total_draw_calls_used = 0;

	uint32_t rid_count = viewport_owner.get_rid_count();

	if (rid_count == 0) {
		if (p_swap_buffers) {
			DisplayServer::swap_buffers();
		}
		return;
	}

	LocalVector<RID> rids;
	rids.resize(rid_count);
	viewport_owner.fill_owned_buffer(rids.ptr());

	LocalVector<Viewport*> viewports;
	for (uint32_t i = 0; i < rid_count; i++) {
		Viewport* v = viewport_owner.get_or_null(rids[i]);
		if (!v) {
			continue;
		}

		if (v->update_mode == RenderingServerEnums::VIEWPORT_UPDATE_DISABLED) {
			continue;
		}

		if (v->update_mode == RenderingServerEnums::VIEWPORT_UPDATE_ONCE) {
			v->update_mode = RenderingServerEnums::VIEWPORT_UPDATE_DISABLED;
		}

		viewports.push_back(v);
	}

	auto viewport_cmp = [](const RendererViewport::Viewport* p_left, const RendererViewport::Viewport* p_right) {
		if (p_right->parent == p_left->self) {
			return true;
		}
		if (p_left->parent == p_right->self) {
			return false;
		}
		return p_left->parent < p_right->parent;
	};
	viewports.sort_custom<decltype(viewport_cmp)>(viewport_cmp);

	HashMap<DisplayServerEnums::WindowID, LocalVector<RenderingServerTypes::BlitToScreen>>
		blit_to_screen;

	for (uint32_t i = 0; i < viewports.size(); i++) {
		Viewport* v = viewports[i];
		_draw_viewport(v);
		if (v->viewport_to_screen != DisplayServerEnums::INVALID_WINDOW_ID &&
			v->render_target.is_valid()) {
			RenderingServerTypes::BlitToScreen blit = RenderingServerTypes::make_blit_to_screen();
			std::get<0>(blit) = v->render_target;
			std::get<1>(blit) = Rect2(0, 0, v->size.x, v->size.y);

			if (v->viewport_to_screen_rect.size.x > 0.0f &&
				v->viewport_to_screen_rect.size.y > 0.0f &&
				v->viewport_to_screen_rect.size.x <= 16384.0f &&
				v->viewport_to_screen_rect.size.y <= 16384.0f) {
				std::get<2>(blit) = v->viewport_to_screen_rect;
			}
			else {
				std::get<2>(blit) = Rect2(0, 0, v->size.x, v->size.y);
			}

			blit_to_screen[v->viewport_to_screen].push_back(blit);
		}
	}

	for (KeyValue<DisplayServerEnums::WindowID, LocalVector<RenderingServerTypes::BlitToScreen>>&
			 E : blit_to_screen) {
		RendererCompositor::blit_render_targets_to_screen(E.key, E.value.ptr(), E.value.size());
	}

	if (p_swap_buffers) {
		DisplayServer::swap_buffers();
	}
}

#include "servers/display/display_server.h"

#if defined(RD_ENABLED)
#include "servers/display/display_server.h"
#endif

#if defined(GLES3_ENABLED)
#include "servers/display/display_server.h"
#endif

#include "servers/display/display_server.h"

#ifndef XR_DISABLED
#include "servers/display/display_server.h"
#endif // XR_DISABLED
#include "servers/display/display_server.h"

void RendererSceneRender::CameraData::set_camera(const Transform3D p_transform,
	const Projection p_projection, bool p_is_orthogonal, bool p_vaspect,
	const Vector2& p_taa_jitter, float p_taa_frame_count, uint32_t p_visible_layers)
{
	view_count = 1;
	is_orthogonal = p_is_orthogonal;
	vaspect = p_vaspect;

	main_transform = p_transform;
	main_projection = p_projection;

	visible_layers = p_visible_layers;
	view_offset[0] = Transform3D();
	view_projection[0] = p_projection;
	taa_jitter = p_taa_jitter;
	taa_frame_count = p_taa_frame_count;
}

void RendererSceneRender::CameraData::set_multiview_camera(uint32_t p_view_count,
	const Transform3D* p_transforms, const Projection* p_projections, bool p_is_orthogonal,
	bool p_vaspect, uint32_t p_visible_layers)
{
	ERR_FAIL_COND_MSG(p_view_count != 2, "Incorrect view count for stereoscopic view");

	visible_layers = p_visible_layers;
	view_count = p_view_count;
	is_orthogonal = p_is_orthogonal;
	vaspect = p_vaspect;
	Vector<Plane> planes[2];

	/////////////////////////////////////////////////////////////////////////////
	// Figure out our center transform

	// 1. obtain our planes
	for (uint32_t v = 0; v < view_count; v++) {
		planes[v] = p_projections[v].get_projection_planes(p_transforms[v]);
	}

	// 2. average and normalize plane normals to obtain z vector, cross them to obtain y vector, and
	// from there the x vector for combined camera basis.
	Vector3 n0 = planes[0][Projection::PLANE_LEFT].normal;
	Vector3 n1 = planes[1][Projection::PLANE_RIGHT].normal;
	Vector3 z = (n0 + n1).normalized();
	Vector3 y = n0.cross(n1).normalized();
	Vector3 x = y.cross(z).normalized();
	y = z.cross(x).normalized();
	main_transform.basis.set_columns(x, y, z);

	// 3. create a horizon plane with one of the eyes and the up vector as normal.
	Plane horizon(y, p_transforms[0].origin);

	// 4. Intersect horizon, left and right to obtain the combined camera origin.
	ERR_FAIL_COND_MSG(!horizon.intersect_3(planes[0][Projection::PLANE_LEFT],
						  planes[1][Projection::PLANE_RIGHT], &main_transform.origin),
		"Can't determine camera origin");

	// handy to have the inverse of the transform we just build
	Transform3D main_transform_inv = main_transform.inverse();

	// 5. figure out far plane, this could use some improvement, we may have our far plane too close
	// like this, not sure if this matters
	Vector3 far_center = (planes[0][Projection::PLANE_FAR].get_center() +
							 planes[1][Projection::PLANE_FAR].get_center()) *
						 0.5;
	Plane far_plane = Plane(-z, far_center);

	/////////////////////////////////////////////////////////////////////////////
	// Figure out our top/bottom planes

	// 6. Intersect far and left planes with top planes from both eyes, save the point with highest
	// y as top_left.
	Vector3 top_left, other;
	ERR_FAIL_COND_MSG(!far_plane.intersect_3(planes[0][Projection::PLANE_LEFT],
						  planes[0][Projection::PLANE_TOP], &top_left),
		"Can't determine left camera far/left/top vector");
	ERR_FAIL_COND_MSG(!far_plane.intersect_3(planes[1][Projection::PLANE_LEFT],
						  planes[1][Projection::PLANE_TOP], &other),
		"Can't determine right camera far/left/top vector");
	if (y.dot(top_left) < y.dot(other)) {
		top_left = other;
	}

	// 7. Intersect far and left planes with bottom planes from both eyes, save the point with
	// lowest y as bottom_left.
	Vector3 bottom_left;
	ERR_FAIL_COND_MSG(!far_plane.intersect_3(planes[0][Projection::PLANE_LEFT],
						  planes[0][Projection::PLANE_BOTTOM], &bottom_left),
		"Can't determine left camera far/left/bottom vector");
	ERR_FAIL_COND_MSG(!far_plane.intersect_3(planes[1][Projection::PLANE_LEFT],
						  planes[1][Projection::PLANE_BOTTOM], &other),
		"Can't determine right camera far/left/bottom vector");
	if (y.dot(other) < y.dot(bottom_left)) {
		bottom_left = other;
	}

	// 8. Intersect far and right planes with top planes from both eyes, save the point with highest
	// y as top_right.
	Vector3 top_right;
	ERR_FAIL_COND_MSG(!far_plane.intersect_3(planes[0][Projection::PLANE_RIGHT],
						  planes[0][Projection::PLANE_TOP], &top_right),
		"Can't determine left camera far/right/top vector");
	ERR_FAIL_COND_MSG(!far_plane.intersect_3(planes[1][Projection::PLANE_RIGHT],
						  planes[1][Projection::PLANE_TOP], &other),
		"Can't determine right camera far/right/top vector");
	if (y.dot(top_right) < y.dot(other)) {
		top_right = other;
	}

	//  9. Intersect far and right planes with bottom planes from both eyes, save the point with
	//  lowest y as bottom_right.
	Vector3 bottom_right;
	ERR_FAIL_COND_MSG(!far_plane.intersect_3(planes[0][Projection::PLANE_RIGHT],
						  planes[0][Projection::PLANE_BOTTOM], &bottom_right),
		"Can't determine left camera far/right/bottom vector");
	ERR_FAIL_COND_MSG(!far_plane.intersect_3(planes[1][Projection::PLANE_RIGHT],
						  planes[1][Projection::PLANE_BOTTOM], &other),
		"Can't determine right camera far/right/bottom vector");
	if (y.dot(other) < y.dot(bottom_right)) {
		bottom_right = other;
	}

	// 10. Create top plane with these points: camera origin, top_left, top_right
	Plane top(main_transform.origin, top_left, top_right);

	// 11. Create bottom plane with these points: camera origin, bottom_left, bottom_right
	Plane bottom(main_transform.origin, bottom_left, bottom_right);

	/////////////////////////////////////////////////////////////////////////////
	// Figure out our near plane points

	// 12. Create a near plane using -camera z and the eye further along in that axis.
	Plane near_plane;
	Vector3 neg_z = -z;
	if (neg_z.dot(p_transforms[1].origin) < neg_z.dot(p_transforms[0].origin)) {
		near_plane = Plane(neg_z, p_transforms[0].origin);
	}
	else {
		near_plane = Plane(neg_z, p_transforms[1].origin);
	}

	// 13. Intersect near plane with bottm/left planes, to obtain min_vec then top/right to obtain
	// max_vec
	Vector3 min_vec;
	ERR_FAIL_COND_MSG(!near_plane.intersect_3(bottom, planes[0][Projection::PLANE_LEFT], &min_vec),
		"Can't determine left camera near/left/bottom vector");
	ERR_FAIL_COND_MSG(!near_plane.intersect_3(bottom, planes[1][Projection::PLANE_LEFT], &other),
		"Can't determine right camera near/left/bottom vector");
	if (x.dot(other) < x.dot(min_vec)) {
		min_vec = other;
	}

	Vector3 max_vec;
	ERR_FAIL_COND_MSG(!near_plane.intersect_3(top, planes[0][Projection::PLANE_RIGHT], &max_vec),
		"Can't determine left camera near/right/top vector");
	ERR_FAIL_COND_MSG(!near_plane.intersect_3(top, planes[1][Projection::PLANE_RIGHT], &other),
		"Can't determine right camera near/right/top vector");
	if (x.dot(max_vec) < x.dot(other)) {
		max_vec = other;
	}

	// 14. transform these points by the inverse camera to obtain local_min_vec and local_max_vec
	Vector3 local_min_vec = main_transform_inv.xform(min_vec);
	Vector3 local_max_vec = main_transform_inv.xform(max_vec);

	// 15. get x and y from these to obtain left, top, right bottom for the frustum. Get the
	// distance from near plane to camera origin to obtain near, and the distance from the far plane
	// to the camera origin to obtain far.
	float z_near = -near_plane.distance_to(main_transform.origin);
	float z_far = -far_plane.distance_to(main_transform.origin);

	// 16. Use this to build the combined camera matrix.
	main_projection.set_frustum(
		local_min_vec.x, local_max_vec.x, local_min_vec.y, local_max_vec.y, z_near, z_far);

	// 3. Copy our view data
	for (uint32_t v = 0; v < view_count; v++) {
		view_offset[v] = main_transform_inv * p_transforms[v];
		view_projection[v] = p_projections[v] * Projection(view_offset[v].inverse());
	}
}

RID RendererSceneRender::compositor_effect_allocate()
{
	return RendererCompositorStorage::compositor_effect_allocate();
}

void RendererSceneRender::compositor_effect_initialize(RID p_rid)
{
	RendererCompositorStorage::compositor_effect_initialize(p_rid);
}

void RendererSceneRender::compositor_effect_free(RID p_rid)
{
	RendererCompositorStorage::compositor_effect_free(p_rid);
}

bool RendererSceneRender::is_compositor_effect(RID p_effect)
{
	return RendererCompositorStorage::is_compositor_effect(p_effect);
}

void RendererSceneRender::compositor_effect_set_enabled(RID p_effect, bool p_enabled)
{
	RendererCompositorStorage::compositor_effect_set_enabled(p_effect, p_enabled);
}

void RendererSceneRender::compositor_effect_set_flag(
	RID p_effect, RSE::CompositorEffectFlags p_flag, bool p_set)
{
	RendererCompositorStorage::compositor_effect_set_flag(p_effect, p_flag, p_set);
}

RID RendererSceneRender::compositor_allocate() { return RendererCompositorStorage::compositor_allocate(); }

void RendererSceneRender::compositor_initialize(RID p_rid)
{
	RendererCompositorStorage::compositor_initialize(p_rid);
}

void RendererSceneRender::compositor_free(RID p_rid) { RendererCompositorStorage::compositor_free(p_rid); }

bool RendererSceneRender::is_compositor(RID p_rid)
{
	return RendererCompositorStorage::is_compositor(p_rid);
}

RID RendererSceneRender::environment_allocate()
{
	return RendererEnvironmentStorage::environment_allocate();
}

void RendererSceneRender::environment_initialize(RID p_rid)
{
	RendererEnvironmentStorage::environment_initialize(p_rid);
}

void RendererSceneRender::environment_free(RID p_rid)
{
	RendererEnvironmentStorage::environment_free(p_rid);
}

bool RendererSceneRender::is_environment(RID p_rid)
{
	return RendererEnvironmentStorage::is_environment(p_rid);
}

void RendererSceneRender::environment_set_background(RID p_env, RSE::EnvironmentBG p_bg)
{
	RendererEnvironmentStorage::environment_set_background(p_env, p_bg);
}

void RendererSceneRender::environment_set_sky(RID p_env, RID p_sky)
{
	RendererEnvironmentStorage::environment_set_sky(p_env, p_sky);
}

void RendererSceneRender::environment_set_sky_custom_fov(RID p_env, float p_scale)
{
	RendererEnvironmentStorage::environment_set_sky_custom_fov(p_env, p_scale);
}

void RendererSceneRender::environment_set_sky_orientation(RID p_env, const Basis& p_orientation)
{
	RendererEnvironmentStorage::environment_set_sky_orientation(p_env, p_orientation);
}

void RendererSceneRender::environment_set_bg_color(RID p_env, const Color& p_color)
{
	RendererEnvironmentStorage::environment_set_bg_color(p_env, p_color);
}

void RendererSceneRender::environment_set_bg_energy(
	RID p_env, float p_multiplier, float p_exposure_value)
{
	RendererEnvironmentStorage::environment_set_bg_energy(p_env, p_multiplier, p_exposure_value);
}

void RendererSceneRender::environment_set_canvas_max_layer(RID p_env, int p_max_layer)
{
	RendererEnvironmentStorage::environment_set_canvas_max_layer(p_env, p_max_layer);
}

void RendererSceneRender::environment_set_ambient_light(RID p_env, const Color& p_color,
	RSE::EnvironmentAmbientSource p_ambient, float p_energy, float p_sky_contribution,
	RSE::EnvironmentReflectionSource p_reflection_source)
{
	RendererEnvironmentStorage::environment_set_ambient_light(
		p_env, p_color, p_ambient, p_energy, p_sky_contribution, p_reflection_source);
}

RSE::EnvironmentBG RendererSceneRender::environment_get_background(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_background(p_env);
}

RID RendererSceneRender::environment_get_sky(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sky(p_env);
}

float RendererSceneRender::environment_get_sky_custom_fov(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sky_custom_fov(p_env);
}

Basis RendererSceneRender::environment_get_sky_orientation(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sky_orientation(p_env);
}

Color RendererSceneRender::environment_get_bg_color(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_bg_color(p_env);
}

float RendererSceneRender::environment_get_bg_energy_multiplier(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_bg_energy_multiplier(p_env);
}

float RendererSceneRender::environment_get_bg_intensity(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_bg_intensity(p_env);
}

int RendererSceneRender::environment_get_canvas_max_layer(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_canvas_max_layer(p_env);
}

RSE::EnvironmentAmbientSource RendererSceneRender::environment_get_ambient_source(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ambient_source(p_env);
}

Color RendererSceneRender::environment_get_ambient_light(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ambient_light(p_env);
}

float RendererSceneRender::environment_get_ambient_light_energy(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ambient_light_energy(p_env);
}

float RendererSceneRender::environment_get_ambient_sky_contribution(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ambient_sky_contribution(p_env);
}

RSE::EnvironmentReflectionSource RendererSceneRender::environment_get_reflection_source(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_reflection_source(p_env);
}

void RendererSceneRender::environment_set_camera_feed_id(RID p_env, int p_camera_feed_id)
{
	RendererEnvironmentStorage::environment_set_camera_feed_id(p_env, p_camera_feed_id);
}

int RendererSceneRender::environment_get_camera_feed_id(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_camera_feed_id(p_env);
}

void RendererSceneRender::environment_set_tonemap(
	RID p_env, RSE::EnvironmentToneMapper p_tone_mapper, float p_exposure, float p_white)
{
	RendererEnvironmentStorage::environment_set_tonemap(p_env, p_tone_mapper, p_exposure, p_white);
}

RSE::EnvironmentToneMapper RendererSceneRender::environment_get_tone_mapper(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_tone_mapper(p_env);
}

float RendererSceneRender::environment_get_exposure(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_exposure(p_env);
}

float RendererSceneRender::environment_get_white(
	RID p_env, bool p_limit_agx_white, float p_output_max_value)
{
	return RendererEnvironmentStorage::environment_get_white(p_env, p_limit_agx_white, p_output_max_value);
}

void RendererSceneRender::environment_set_tonemap_agx_contrast(RID p_env, float p_agx_contrast)
{
	RendererEnvironmentStorage::environment_set_tonemap_agx_contrast(p_env, p_agx_contrast);
}

float RendererSceneRender::environment_get_tonemap_agx_contrast(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_tonemap_agx_contrast(p_env);
}

RendererEnvironmentStorage::TonemapParameters
RendererSceneRender::environment_get_tonemap_parameters(
	RID p_env, bool p_limit_agx_white, float p_output_max_value)
{
	return RendererEnvironmentStorage::environment_get_tonemap_parameters(
		p_env, p_limit_agx_white, p_output_max_value);
}

void RendererSceneRender::environment_set_fog(RID p_env, bool p_enable, const Color& p_light_color,
	float p_light_energy, float p_sun_scatter, float p_density, float p_height,
	float p_height_density, float p_aerial_perspective, float p_sky_affect,
	RSE::EnvironmentFogMode p_mode)
{
	RendererEnvironmentStorage::environment_set_fog(p_env, p_enable, p_light_color, p_light_energy,
		p_sun_scatter, p_density, p_height, p_height_density, p_aerial_perspective, p_sky_affect,
		p_mode);
}

bool RendererSceneRender::environment_get_fog_enabled(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_enabled(p_env);
}

RSE::EnvironmentFogMode RendererSceneRender::environment_get_fog_mode(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_mode(p_env);
}

Color RendererSceneRender::environment_get_fog_light_color(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_light_color(p_env);
}

float RendererSceneRender::environment_get_fog_light_energy(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_light_energy(p_env);
}

float RendererSceneRender::environment_get_fog_sun_scatter(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_sun_scatter(p_env);
}

float RendererSceneRender::environment_get_fog_density(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_density(p_env);
}

float RendererSceneRender::environment_get_fog_sky_affect(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_sky_affect(p_env);
}

float RendererSceneRender::environment_get_fog_height(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_height(p_env);
}

float RendererSceneRender::environment_get_fog_height_density(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_height_density(p_env);
}

float RendererSceneRender::environment_get_fog_aerial_perspective(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_aerial_perspective(p_env);
}

void RendererSceneRender::environment_set_fog_depth(
	RID p_env, float p_curve, float p_begin, float p_end)
{
	RendererEnvironmentStorage::environment_set_fog_depth(p_env, p_curve, p_begin, p_end);
}

float RendererSceneRender::environment_get_fog_depth_curve(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_depth_curve(p_env);
}

float RendererSceneRender::environment_get_fog_depth_begin(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_depth_begin(p_env);
}

float RendererSceneRender::environment_get_fog_depth_end(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_fog_depth_end(p_env);
}

void RendererSceneRender::environment_set_volumetric_fog(RID p_env, bool p_enable, float p_density,
	const Color& p_albedo, const Color& p_emission, float p_emission_energy, float p_anisotropy,
	float p_length, float p_detail_spread, float p_gi_inject, bool p_temporal_reprojection,
	float p_temporal_reprojection_amount, float p_ambient_inject, float p_sky_affect)
{
	RendererEnvironmentStorage::environment_set_volumetric_fog(p_env, p_enable, p_density, p_albedo,
		p_emission, p_emission_energy, p_anisotropy, p_length, p_detail_spread, p_gi_inject,
		p_temporal_reprojection, p_temporal_reprojection_amount, p_ambient_inject, p_sky_affect);
}

bool RendererSceneRender::environment_get_volumetric_fog_enabled(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_enabled(p_env);
}

float RendererSceneRender::environment_get_volumetric_fog_density(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_density(p_env);
}

Color RendererSceneRender::environment_get_volumetric_fog_scattering(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_scattering(p_env);
}

Color RendererSceneRender::environment_get_volumetric_fog_emission(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_emission(p_env);
}

float RendererSceneRender::environment_get_volumetric_fog_emission_energy(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_emission_energy(p_env);
}

float RendererSceneRender::environment_get_volumetric_fog_anisotropy(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_anisotropy(p_env);
}

float RendererSceneRender::environment_get_volumetric_fog_length(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_length(p_env);
}

float RendererSceneRender::environment_get_volumetric_fog_detail_spread(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_detail_spread(p_env);
}

float RendererSceneRender::environment_get_volumetric_fog_gi_inject(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_gi_inject(p_env);
}

float RendererSceneRender::environment_get_volumetric_fog_sky_affect(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_sky_affect(p_env);
}

bool RendererSceneRender::environment_get_volumetric_fog_temporal_reprojection(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_temporal_reprojection(p_env);
}

float RendererSceneRender::environment_get_volumetric_fog_temporal_reprojection_amount(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_temporal_reprojection_amount(p_env);
}

float RendererSceneRender::environment_get_volumetric_fog_ambient_inject(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_volumetric_fog_ambient_inject(p_env);
}

void RendererSceneRender::environment_set_glow(RID p_env, bool p_enable, Vector<float> p_levels,
	float p_intensity, float p_strength, float p_mix, float p_bloom_threshold,
	RSE::EnvironmentGlowBlendMode p_blend_mode, float p_hdr_bleed_threshold,
	float p_hdr_bleed_scale, float p_hdr_luminance_cap, float p_glow_map_strength, RID p_glow_map)
{
	RendererEnvironmentStorage::environment_set_glow(p_env, p_enable, p_levels, p_intensity, p_strength,
		p_mix, p_bloom_threshold, p_blend_mode, p_hdr_bleed_threshold, p_hdr_bleed_scale,
		p_hdr_luminance_cap, p_glow_map_strength, p_glow_map);
}

bool RendererSceneRender::environment_get_glow_enabled(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_enabled(p_env);
}

Vector<float> RendererSceneRender::environment_get_glow_levels(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_levels(p_env);
}

float RendererSceneRender::environment_get_glow_intensity(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_intensity(p_env);
}

float RendererSceneRender::environment_get_glow_strength(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_strength(p_env);
}

float RendererSceneRender::environment_get_glow_bloom(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_bloom(p_env);
}

float RendererSceneRender::environment_get_glow_mix(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_mix(p_env);
}

RSE::EnvironmentGlowBlendMode RendererSceneRender::environment_get_glow_blend_mode(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_blend_mode(p_env);
}

float RendererSceneRender::environment_get_glow_hdr_bleed_threshold(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_hdr_bleed_threshold(p_env);
}

float RendererSceneRender::environment_get_glow_hdr_luminance_cap(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_hdr_luminance_cap(p_env);
}

float RendererSceneRender::environment_get_glow_hdr_bleed_scale(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_hdr_bleed_scale(p_env);
}

float RendererSceneRender::environment_get_glow_map_strength(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_map_strength(p_env);
}

RID RendererSceneRender::environment_get_glow_map(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_glow_map(p_env);
}

void RendererSceneRender::environment_set_ssr(RID p_env, bool p_enable, int p_max_steps,
	float p_fade_int, float p_fade_out, float p_depth_tolerance)
{
	RendererEnvironmentStorage::environment_set_ssr(
		p_env, p_enable, p_max_steps, p_fade_int, p_fade_out, p_depth_tolerance);
}

bool RendererSceneRender::environment_get_ssr_enabled(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssr_enabled(p_env);
}

int RendererSceneRender::environment_get_ssr_max_steps(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssr_max_steps(p_env);
}

float RendererSceneRender::environment_get_ssr_fade_in(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssr_fade_in(p_env);
}

float RendererSceneRender::environment_get_ssr_fade_out(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssr_fade_out(p_env);
}

float RendererSceneRender::environment_get_ssr_depth_tolerance(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssr_depth_tolerance(p_env);
}

void RendererSceneRender::environment_set_ssao(RID p_env, bool p_enable, float p_radius,
	float p_intensity, float p_power, float p_detail, float p_horizon, float p_sharpness,
	float p_light_affect, float p_ao_channel_affect)
{
	RendererEnvironmentStorage::environment_set_ssao(p_env, p_enable, p_radius, p_intensity, p_power,
		p_detail, p_horizon, p_sharpness, p_light_affect, p_ao_channel_affect);
}

bool RendererSceneRender::environment_get_ssao_enabled(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssao_enabled(p_env);
}

float RendererSceneRender::environment_get_ssao_radius(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssao_radius(p_env);
}

float RendererSceneRender::environment_get_ssao_intensity(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssao_intensity(p_env);
}

float RendererSceneRender::environment_get_ssao_power(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssao_power(p_env);
}

float RendererSceneRender::environment_get_ssao_detail(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssao_detail(p_env);
}

float RendererSceneRender::environment_get_ssao_horizon(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssao_horizon(p_env);
}

float RendererSceneRender::environment_get_ssao_sharpness(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssao_sharpness(p_env);
}

float RendererSceneRender::environment_get_ssao_direct_light_affect(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssao_direct_light_affect(p_env);
}

float RendererSceneRender::environment_get_ssao_ao_channel_affect(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssao_ao_channel_affect(p_env);
}

void RendererSceneRender::environment_set_ssil(RID p_env, bool p_enable, float p_radius,
	float p_intensity, float p_sharpness, float p_normal_rejection)
{
	RendererEnvironmentStorage::environment_set_ssil(
		p_env, p_enable, p_radius, p_intensity, p_sharpness, p_normal_rejection);
}

bool RendererSceneRender::environment_get_ssil_enabled(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssil_enabled(p_env);
}

float RendererSceneRender::environment_get_ssil_radius(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssil_radius(p_env);
}

float RendererSceneRender::environment_get_ssil_intensity(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssil_intensity(p_env);
}

float RendererSceneRender::environment_get_ssil_sharpness(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssil_sharpness(p_env);
}

float RendererSceneRender::environment_get_ssil_normal_rejection(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_ssil_normal_rejection(p_env);
}

void RendererSceneRender::environment_set_sdfgi(RID p_env, bool p_enable, int p_cascades,
	float p_min_cell_size, RSE::EnvironmentSDFGIYScale p_y_scale, bool p_use_occlusion,
	float p_bounce_feedback, bool p_read_sky, float p_energy, float p_normal_bias,
	float p_probe_bias)
{
	RendererEnvironmentStorage::environment_set_sdfgi(p_env, p_enable, p_cascades, p_min_cell_size,
		p_y_scale, p_use_occlusion, p_bounce_feedback, p_read_sky, p_energy, p_normal_bias,
		p_probe_bias);
}

bool RendererSceneRender::environment_get_sdfgi_enabled(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sdfgi_enabled(p_env);
}

int RendererSceneRender::environment_get_sdfgi_cascades(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sdfgi_cascades(p_env);
}

float RendererSceneRender::environment_get_sdfgi_min_cell_size(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sdfgi_min_cell_size(p_env);
}

bool RendererSceneRender::environment_get_sdfgi_use_occlusion(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sdfgi_use_occlusion(p_env);
}

float RendererSceneRender::environment_get_sdfgi_bounce_feedback(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sdfgi_bounce_feedback(p_env);
}

bool RendererSceneRender::environment_get_sdfgi_read_sky_light(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sdfgi_read_sky_light(p_env);
}

float RendererSceneRender::environment_get_sdfgi_energy(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sdfgi_energy(p_env);
}

float RendererSceneRender::environment_get_sdfgi_normal_bias(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sdfgi_normal_bias(p_env);
}

float RendererSceneRender::environment_get_sdfgi_probe_bias(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sdfgi_probe_bias(p_env);
}

RSE::EnvironmentSDFGIYScale RendererSceneRender::environment_get_sdfgi_y_scale(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_sdfgi_y_scale(p_env);
}

void RendererSceneRender::environment_set_adjustment(RID p_env, bool p_enable, float p_brightness,
	float p_contrast, float p_saturation, bool p_use_1d_color_correction, RID p_color_correction)
{
	RendererEnvironmentStorage::environment_set_adjustment(p_env, p_enable, p_brightness, p_contrast,
		p_saturation, p_use_1d_color_correction, p_color_correction);
}

bool RendererSceneRender::environment_get_adjustments_enabled(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_adjustments_enabled(p_env);
}

float RendererSceneRender::environment_get_adjustments_brightness(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_adjustments_brightness(p_env);
}

float RendererSceneRender::environment_get_adjustments_contrast(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_adjustments_contrast(p_env);
}

float RendererSceneRender::environment_get_adjustments_saturation(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_adjustments_saturation(p_env);
}

bool RendererSceneRender::environment_get_use_1d_color_correction(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_use_1d_color_correction(p_env);
}

RID RendererSceneRender::environment_get_color_correction(RID p_env)
{
	return RendererEnvironmentStorage::environment_get_color_correction(p_env);
}

RenderGeometryInstance* RendererSceneRender::geometry_instance_create(RID p_base)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		return RendererSceneRenderImplementation::RenderForwardClustered::geometry_instance_create(p_base);
	}
	return nullptr;
}

void RendererSceneRender::geometry_instance_free(RenderGeometryInstance* p_geometry_instance)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		RendererSceneRenderImplementation::RenderForwardClustered::geometry_instance_free(p_geometry_instance);
	}
}

uint32_t RendererSceneRender::geometry_instance_get_pair_mask()
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		return RendererSceneRenderImplementation::RenderForwardClustered::geometry_instance_get_pair_mask();
	}
	return 0;
}

uint32_t RendererSceneRender::get_max_lights_total() { return 0; }

uint32_t RendererSceneRender::get_max_lights_per_mesh() { return 0; }

void RendererSceneRender::mesh_generate_pipelines(RID p_mesh, bool p_background_compilation)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		RendererSceneRenderImplementation::RenderForwardClustered::mesh_generate_pipelines(p_mesh, p_background_compilation);
	}
}

uint32_t RendererSceneRender::get_pipeline_compilations(
	RenderingServerEnums::PipelineSource p_source)
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		return RendererSceneRenderImplementation::RenderForwardClustered::get_pipeline_compilations(p_source);
	}
	return 0;
}

void RendererSceneRender::sdfgi_update(const Ref<RenderSceneBuffers>& p_render_buffers,
	RID p_environment, const Vector3& p_world_position)
{
}

int RendererSceneRender::sdfgi_get_pending_region_count(
	const Ref<RenderSceneBuffers>& p_render_buffers) const
{
	return 0;
}

AABB RendererSceneRender::sdfgi_get_pending_region_bounds(
	const Ref<RenderSceneBuffers>& p_render_buffers, int p_region) const
{
	return AABB();
}

uint32_t RendererSceneRender::sdfgi_get_pending_region_cascade(
	const Ref<RenderSceneBuffers>& p_render_buffers, int p_region) const
{
	return 0;
}

void RendererSceneRender::environment_set_ssr_half_size(bool p_enable) {}

void RendererSceneRender::environment_set_ssr_roughness_quality(
	RenderingServerEnums::EnvironmentSSRRoughnessQuality p_quality)
{
}

void RendererSceneRender::environment_set_ssao_quality(
	RenderingServerEnums::EnvironmentSSAOQuality p_quality, bool p_half_size,
	float p_adaptive_target, int p_blur_passes, float p_fadeout_from, float p_fadeout_to)
{
}

void RendererSceneRender::environment_set_ssil_quality(
	RenderingServerEnums::EnvironmentSSILQuality p_quality, bool p_half_size,
	float p_adaptive_target, int p_blur_passes, float p_fadeout_from, float p_fadeout_to)
{
}

void RendererSceneRender::sub_surface_scattering_set_quality(
	RenderingServerEnums::SubSurfaceScatteringQuality p_quality)
{
}

void RendererSceneRender::sub_surface_scattering_set_scale(float p_scale, float p_depth_scale) {}

RID RendererSceneRender::sky_allocate()
{
	if (RendererSceneRenderRD::is_initialized()) {
		return RendererSceneRenderRD::sky_allocate();
	}
	return RID();
}

void RendererSceneRender::sky_initialize(RID p_rid)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::sky_initialize(p_rid);
	}
}

void RendererSceneRender::sky_set_radiance_size(RID p_sky, int p_radiance_size)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::sky_set_radiance_size(p_sky, p_radiance_size);
	}
}

void RendererSceneRender::sky_set_mode(RID p_sky, RenderingServerEnums::SkyMode p_mode)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::sky_set_mode(p_sky, p_mode);
	}
}

void RendererSceneRender::sky_set_material(RID p_sky, RID p_material)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::sky_set_material(p_sky, p_material);
	}
}

Ref<Image> RendererSceneRender::sky_bake_panorama(
	RID p_sky, float p_energy, bool p_bake_irradiance, const Vector2i& p_size)
{
	if (RendererSceneRenderRD::is_initialized()) {
		return RendererSceneRenderRD::sky_bake_panorama(p_sky, p_energy, p_bake_irradiance, p_size);
	}
	return Ref<Image>();
}

void RendererSceneRender::environment_set_volumetric_fog_volume_size(int p_size, int p_depth) {}

void RendererSceneRender::environment_set_volumetric_fog_filter_active(bool p_enable) {}

void RendererSceneRender::environment_glow_set_use_bicubic_upscale(bool p_enable) {}

void RendererSceneRender::environment_set_sdfgi_ray_count(
	RenderingServerEnums::EnvironmentSDFGIRayCount p_count)
{
}

void RendererSceneRender::environment_set_sdfgi_frames_to_converge(
	RenderingServerEnums::EnvironmentSDFGIFramesToConverge p_frames)
{
}

void RendererSceneRender::environment_set_sdfgi_frames_to_update_light(
	RenderingServerEnums::EnvironmentSDFGIFramesToUpdateLight p_frames)
{
}

Ref<Image> RendererSceneRender::environment_bake_panorama(
	RID p_env, bool p_bake_irradiance, const Vector2i& p_size)
{
	return Ref<Image>();
}

void RendererSceneRender::positional_soft_shadow_filter_set_quality(
	RenderingServerEnums::ShadowQuality p_quality)
{
}

void RendererSceneRender::directional_soft_shadow_filter_set_quality(
	RenderingServerEnums::ShadowQuality p_quality)
{
}

RID RendererSceneRender::fog_volume_instance_create(RID p_fog_volume) { return RID(); }

void RendererSceneRender::fog_volume_instance_set_transform(
	RID p_instance, const Transform3D& p_transform)
{
}

void RendererSceneRender::fog_volume_instance_set_active(RID p_instance, bool p_active) {}

RID RendererSceneRender::fog_volume_instance_get_volume(RID p_instance) const { return RID(); }

Vector3 RendererSceneRender::fog_volume_instance_get_position(RID p_instance) const
{
	return Vector3();
}

RID RendererSceneRender::voxel_gi_instance_create(RID p_base) { return RID(); }

void RendererSceneRender::voxel_gi_instance_set_transform_to_data(
	RID p_probe, const Transform3D& p_xform)
{
}

bool RendererSceneRender::voxel_gi_needs_update(RID p_probe) const { return false; }

void RendererSceneRender::voxel_gi_update(RID p_probe, bool p_update_light_instances,
	const Vector<RID>& p_light_instances,
	const PagedArray<RenderGeometryInstance*>& p_dynamic_objects)
{
}

void RendererSceneRender::voxel_gi_set_quality(RenderingServerEnums::VoxelGIQuality p_quality) {}

void RendererSceneRender::render_scene(const Ref<RenderSceneBuffers>& p_render_buffers,
	const CameraData* p_camera_data, const CameraData* p_prev_camera_data,
	const PagedArray<RenderGeometryInstance*>& p_instances, const PagedArray<RID>& p_lights,
	const PagedArray<RID>& p_reflection_probes, const PagedArray<RID>& p_voxel_gi_instances,
	const PagedArray<RID>& p_decals, const PagedArray<RID>& p_lightmaps,
	const PagedArray<RID>& p_fog_volumes, RID p_environment, RID p_camera_attributes,
	RID p_compositor, RID p_shadow_atlas, RID p_occlusion_buffer, RID p_reflection_atlas,
	RID p_reflection_probe, int p_reflection_probe_pass, float p_screen_mesh_lod_threshold,
	const RenderShadowData* p_render_shadow_data, int p_render_shadow_count,
	const RenderSDFGIData* p_render_sdfgi_data, int p_render_sdfgi_count,
	float p_sdfgi_cascade_size, const RenderSDFGIUpdateData* p_render_sdfgi_update_data,
	RenderingServerTypes::RenderInfo* p_render_info)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::render_scene(p_render_buffers, p_camera_data, p_prev_camera_data,
			p_instances, p_lights, p_reflection_probes, p_voxel_gi_instances, p_decals, p_lightmaps,
			p_fog_volumes, p_environment, p_camera_attributes, p_compositor, p_shadow_atlas,
			p_occlusion_buffer, p_reflection_atlas, p_reflection_probe, p_reflection_probe_pass,
			p_screen_mesh_lod_threshold, p_render_shadow_data, p_render_shadow_count,
			p_render_sdfgi_data, p_render_sdfgi_count, p_sdfgi_cascade_size,
			p_render_sdfgi_update_data, p_render_info);
	}
}

void RendererSceneRender::render_material(const Transform3D& p_cam_transform,
	const Projection& p_cam_projection, bool p_cam_orthogonal,
	const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
	const Rect2i& p_region)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::render_material(p_cam_transform, p_cam_projection, p_cam_orthogonal,
			p_instances, p_framebuffer, p_region);
	}
}

void RendererSceneRender::render_particle_collider_heightfield(RID p_collider,
	const Transform3D& p_transform, const PagedArray<RenderGeometryInstance*>& p_instances)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::render_particle_collider_heightfield(p_collider, p_transform, p_instances);
	}
}

void RendererSceneRender::set_scene_pass(uint64_t p_pass)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::set_scene_pass(p_pass);
	}
}

void RendererSceneRender::set_time(double p_time, double p_step)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::set_time(p_time, p_step);
	}
}

void RendererSceneRender::set_debug_draw_mode(RenderingServerEnums::ViewportDebugDraw p_debug_draw)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::set_debug_draw_mode(p_debug_draw);
	}
}

Ref<RenderSceneBuffers> RendererSceneRender::render_buffers_create()
{
	if (RendererSceneRenderRD::is_initialized()) {
		return RendererSceneRenderRD::render_buffers_create();
	}
	return Ref<RenderSceneBuffers>();
}

void RendererSceneRender::gi_set_use_half_resolution(bool p_enable)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::gi_set_use_half_resolution(p_enable);
	}
}

void RendererSceneRender::screen_space_roughness_limiter_set_active(
	bool p_enable, float p_amount, float p_limit)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::screen_space_roughness_limiter_set_active(p_enable, p_amount, p_limit);
	}
}

bool RendererSceneRender::screen_space_roughness_limiter_is_active()
{
	if (RendererSceneRenderRD::is_initialized()) {
		return RendererSceneRenderRD::screen_space_roughness_limiter_is_active();
	}
	return false;
}

bool RendererSceneRender::free(RID p_rid)
{
	if (RendererSceneRenderRD::is_initialized()) {
		return RendererSceneRenderRD::free(p_rid);
	}
	return false;
}

void RendererSceneRender::sdfgi_set_debug_probe_select(
	const Vector3& p_position, const Vector3& p_dir)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::sdfgi_set_debug_probe_select(p_position, p_dir);
	}
}

void RendererSceneRender::decals_set_filter(RenderingServerEnums::DecalFilter p_filter)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::decals_set_filter(p_filter);
	}
}

void RendererSceneRender::light_projectors_set_filter(
	RenderingServerEnums::LightProjectorFilter p_filter)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::light_projectors_set_filter(p_filter);
	}
}

void RendererSceneRender::lightmaps_set_bicubic_filter(bool p_enable)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::lightmaps_set_bicubic_filter(p_enable);
	}
}

void RendererSceneRender::material_set_use_debanding(bool p_enable)
{
	if (RendererSceneRenderRD::is_initialized()) {
		RendererSceneRenderRD::material_set_use_debanding(p_enable);
	}
}

void RendererSceneRender::update()
{
	if (RendererSceneRenderImplementation::RenderForwardClustered::is_initialized()) {
		RendererSceneRenderImplementation::RenderForwardClustered::update();
	}
}

Error RendererCompositor::create()
{
	String driver_name = "";
	if (DisplayServer::is_initialized()) {
		driver_name = OS::get_current_rendering_driver_name();
	}

	if (driver_name == "dummy" || driver_name.is_empty()) {
		RasterizerDummy::make_current();
		return OK;
	}

#if defined(GLES3_ENABLED)
	if (driver_name == "opengl3" || driver_name == "opengl3_es" || driver_name == "opengl3_angle") {
		RasterizerGLES3::make_current(driver_name == "opengl3");
		return OK;
	}
#endif

#if defined(RD_ENABLED)
	if (!low_end) {
		RendererCompositorRD::make_current();
		if (DisplayServer::is_initialized()) {
			Error err = DisplayServer::init_rendering_device();
			ERR_FAIL_COND_V_MSG(
				err != OK, err, "Failed to initialize RenderingDevice via DisplayServer.");
		}
		return OK;
	}
#endif

	RasterizerDummy::make_current();
	return OK;
}

bool RendererCompositor::is_xr_enabled()
{
#ifndef XR_DISABLED
	return xr_enabled;
#else
	return false;
#endif
}

void RendererCompositorRD::bind_utilities()
{
	RendererUtilities::visibility_notifier_allocate =
		&RendererRD::Utilities::visibility_notifier_allocate;
	RendererUtilities::visibility_notifier_initialize =
		&RendererRD::Utilities::visibility_notifier_initialize;
	RendererUtilities::visibility_notifier_free = &RendererRD::Utilities::visibility_notifier_free;
	RendererUtilities::visibility_notifier_set_aabb =
		&RendererRD::Utilities::visibility_notifier_set_aabb;
	RendererUtilities::visibility_notifier_get_aabb =
		&RendererRD::Utilities::visibility_notifier_get_aabb;
	RendererUtilities::visibility_notifier_call = &RendererRD::Utilities::visibility_notifier_call;

	RendererUtilities::free = &RendererRD::Utilities::free;
	RendererUtilities::get_base_type = &RendererRD::Utilities::get_base_type;
	RendererUtilities::base_update_dependency = &RendererRD::Utilities::base_update_dependency;

	RendererUtilities::capture_timestamps_begin = &RendererRD::Utilities::capture_timestamps_begin;
	RendererUtilities::capture_timestamp = &RendererRD::Utilities::capture_timestamp;
	RendererUtilities::get_captured_timestamps_count =
		&RendererRD::Utilities::get_captured_timestamps_count;
	RendererUtilities::get_captured_timestamps_frame =
		&RendererRD::Utilities::get_captured_timestamps_frame;
	RendererUtilities::get_captured_timestamp_gpu_time =
		&RendererRD::Utilities::get_captured_timestamp_gpu_time;
	RendererUtilities::get_captured_timestamp_cpu_time =
		&RendererRD::Utilities::get_captured_timestamp_cpu_time;
	RendererUtilities::get_captured_timestamp_name =
		&RendererRD::Utilities::get_captured_timestamp_name;

	RendererUtilities::update_dirty_resources = &RendererRD::Utilities::update_dirty_resources;
	RendererUtilities::set_debug_generate_wireframes =
		&RendererRD::Utilities::set_debug_generate_wireframes;
	RendererUtilities::has_os_feature = &RendererRD::Utilities::has_os_feature;
	RendererUtilities::update_memory_info = &RendererRD::Utilities::update_memory_info;

	RendererUtilities::get_rendering_info = &RendererRD::Utilities::get_rendering_info;
	RendererUtilities::get_video_adapter_name = &RendererRD::Utilities::get_video_adapter_name;
	RendererUtilities::get_video_adapter_vendor = &RendererRD::Utilities::get_video_adapter_vendor;
	RendererUtilities::get_video_adapter_type = &RendererRD::Utilities::get_video_adapter_type;
	RendererUtilities::get_video_adapter_api_version =
		&RendererRD::Utilities::get_video_adapter_api_version;

	RendererUtilities::get_maximum_viewport_size =
		&RendererRD::Utilities::get_maximum_viewport_size;
	RendererUtilities::get_maximum_shader_varyings =
		&RendererRD::Utilities::get_maximum_shader_varyings;
	RendererUtilities::get_maximum_uniform_buffer_size =
		&RendererRD::Utilities::get_maximum_uniform_buffer_size;
}

const Rect2& RCR::Item::get_rect() const
{
	if (custom_rect || (!rect_dirty && !update_when_visible && skeleton == RID())) {
		return rect;
	}

	// must update rect

	if (commands == nullptr) {
		rect = Rect2();
		rect_dirty = false;
		return rect;
	}

	Transform2D xf;
	bool found_xform = false;
	bool first = true;

	const Item::Command* c = commands;

	while (c) {
		Rect2 r;

		switch (c->type) {
		case Item::Command::TYPE_RECT: {
			const Item::CommandRect* crect = reinterpret_cast<const Item::CommandRect*>(c);
			r = crect->rect;

		} break;
		case Item::Command::TYPE_NINEPATCH: {
			const Item::CommandNinePatch* style = reinterpret_cast<const Item::CommandNinePatch*>(c);
			r = style->rect;
		} break;

		case Item::Command::TYPE_POLYGON: {
			const Item::CommandPolygon* polygon = reinterpret_cast<const Item::CommandPolygon*>(c);
			r = polygon->rect;
		} break;
		case Item::Command::TYPE_PRIMITIVE: {
			const Item::CommandPrimitive* primitive = reinterpret_cast<const Item::CommandPrimitive*>(c);
			for (uint32_t j = 0; j < primitive->point_count; j++) {
				if (j == 0) {
					r.position = primitive->points[0];
				}
				else {
					r.expand_to(primitive->points[j]);
				}
			}
		} break;
		case Item::Command::TYPE_MESH: {
			const Item::CommandMesh* mesh = reinterpret_cast<const Item::CommandMesh*>(c);
			AABB aabb = RendererMeshStorage::mesh_get_aabb(mesh->mesh, skeleton);

			r = Rect2(aabb.position.x, aabb.position.y, aabb.size.x, aabb.size.y);

		} break;
		case Item::Command::TYPE_MULTIMESH: {
			const Item::CommandMultiMesh* multimesh = reinterpret_cast<const Item::CommandMultiMesh*>(c);
			AABB aabb = RendererMeshStorage::multimesh_get_aabb(multimesh->multimesh);

			r = Rect2(aabb.position.x, aabb.position.y, aabb.size.x, aabb.size.y);

		} break;
		case Item::Command::TYPE_PARTICLES: {
			const Item::CommandParticles* particles_cmd =
				reinterpret_cast<const Item::CommandParticles*>(c);
			if (particles_cmd->particles.is_valid()) {
				AABB aabb = RendererParticlesStorage::particles_get_aabb(particles_cmd->particles);
				r = Rect2(aabb.position.x, aabb.position.y, aabb.size.x, aabb.size.y);
			}

		} break;
		case Item::Command::TYPE_TRANSFORM: {
			const Item::CommandTransform* transform = reinterpret_cast<const Item::CommandTransform*>(c);
			xf = transform->xform;
			found_xform = true;
			[[fallthrough]];
		}
		default: {
			c = c->next;
			continue;
		}
		}

		if (found_xform) {
			r = xf.xform(r);
		}

		if (first) {
			rect = r;
			first = false;
		}
		else {
			rect = rect.merge(r);
		}
		c = c->next;
	}

	rect_dirty = false;
	return rect;
}

void RCR::Item::clear()
{
	static_assert(std::is_trivially_destructible_v<Command>);

	Command* c = commands;
	while (c) {
		Command* n = c->next;
		switch (c->type) {
		case Command::TYPE_POLYGON:
			if (c->polygon_id && RendererCanvasRender::free_polygon) {
				RendererCanvasRender::free_polygon(c->polygon_id);
			}
			break;
		case Command::TYPE_MESH:
			if (c->mesh_instance.is_valid()) {
				RendererMeshStorage::mesh_instance_free(c->mesh_instance);
			}
			break;
		default:
			break;
		}
		if (c == commands) {
			memfree(commands);
			commands = nullptr;
		}
		c = n;
	}
	{
		uint32_t cbc = MIN((current_block + 1), (uint32_t)blocks.size());
		CommandBlock* blockptr = blocks.ptrw();
		for (uint32_t i = 0; i < cbc; i++) {
			blockptr[i].first = 0;
		}
	}

	last_command = nullptr;
	commands = nullptr;
	current_block = 0;
	clip = false;
	rect_dirty = true;
	final_clip_owner = nullptr;
	material_owner = nullptr;
	light_masked = false;
}

void RCR::Item::Command::create_polygon(const Vector<int>& p_indices, const Vector<Point2>& p_points,
	const Vector<Color>& p_colors, const Vector<Point2>& p_uvs,
	const Vector<int>& p_bones,
	const Vector<float>& p_weights, int p_count)
{
	ERR_FAIL_COND(polygon_id != 0);
	int count = p_count < 0 ? p_indices.size() : p_count * 3;
	ERR_FAIL_COND(count > p_indices.size());
	{
		uint32_t pc = p_points.size();
		const Vector2* v2 = p_points.ptr();
		rect.position = *v2;
		for (uint32_t i = 1; i < pc; i++) {
			rect.expand_to(v2[i]);
		}
	}
	polygon_id = RendererCanvasRender::request_polygon(
		p_indices, p_points, p_colors, p_uvs, p_bones, p_weights, count);
}

void RenderGeometryInstance::set_skeleton(RID p_skeleton) {
	if (!data) {
		return;
	}
	data->skeleton = p_skeleton;

	_mark_dirty();
	data->dirty_dependencies = true;
}

void RenderGeometryInstance::set_material_override(RID p_override) {
	if (!data) {
		return;
	}
	data->material_override = p_override;

	_mark_dirty();
	data->dirty_dependencies = true;
}

void RenderGeometryInstance::set_material_overlay(RID p_overlay) {
	if (!data) {
		return;
	}
	data->material_overlay = p_overlay;

	_mark_dirty();
	data->dirty_dependencies = true;
}

void RenderGeometryInstance::set_surface_materials(const Vector<RID> &p_materials) {
	if (!data) {
		return;
	}
	data->surface_materials = p_materials;

	_mark_dirty();
	data->dirty_dependencies = true;
}

void RenderGeometryInstance::set_mesh_instance(RID p_mesh_instance) {
	mesh_instance = p_mesh_instance;

	_mark_dirty();
}

void RenderGeometryInstance::set_transform(const Transform3D &p_transform, const AABB &p_aabb, const AABB &p_transformed_aabb) {
	transform = p_transform;
	mirror = p_transform.basis.determinant() < 0;
	if (data) {
		data->aabb = p_aabb;
	}
	transformed_aabb = p_transformed_aabb;

	Vector3 model_scale_vec = p_transform.basis.get_scale_abs();
	// handle non uniform scale here

	float max_scale = MAX(model_scale_vec.x, MAX(model_scale_vec.y, model_scale_vec.z));
	float min_scale = MIN(model_scale_vec.x, MIN(model_scale_vec.y, model_scale_vec.z));
	non_uniform_scale = max_scale >= 0.0 && (min_scale / max_scale) < 0.999;

	lod_model_scale = max_scale;
}

void RenderGeometryInstance::set_pivot_data(float p_sorting_offset, bool p_use_aabb_center) {
	sorting_offset = p_sorting_offset;
	use_aabb_center = p_use_aabb_center;
}

void RenderGeometryInstance::set_lod_bias(float p_lod_bias) {
	lod_bias = p_lod_bias;
}

void RenderGeometryInstance::set_layer_mask(uint32_t p_layer_mask) {
	layer_mask = p_layer_mask;
}

void RenderGeometryInstance::set_fade_range(bool p_enable_near, float p_near_begin, float p_near_end, bool p_enable_far, float p_far_begin, float p_far_end) {
	fade_near = p_enable_near;
	fade_near_begin = p_near_begin;
	fade_near_end = p_near_end;
	fade_far = p_enable_far;
	fade_far_begin = p_far_begin;
	fade_far_end = p_far_end;
}

void RenderGeometryInstance::set_parent_fade_alpha(float p_alpha) {
	parent_fade_alpha = p_alpha;
}

void RenderGeometryInstance::set_transparency(float p_transparency) {
	force_alpha = CLAMP(1.0 - p_transparency, 0, 1);
}

void RenderGeometryInstance::set_use_baked_light(bool p_enable) {
	if (!data) {
		return;
	}
	data->use_baked_light = p_enable;

	_mark_dirty();
}

void RenderGeometryInstance::set_use_dynamic_gi(bool p_enable) {
	if (!data) {
		return;
	}
	data->use_dynamic_gi = p_enable;

	_mark_dirty();
}

void RenderGeometryInstance::set_instance_shader_uniforms_offset(int32_t p_offset) {
	shader_uniforms_offset = p_offset;

	_mark_dirty();
}

void RenderGeometryInstance::set_cast_double_sided_shadows(bool p_enable) {
	if (!data) {
		return;
	}
	data->cast_double_sided_shadows = p_enable;

	_mark_dirty();
}

void RenderGeometryInstance::reset_motion_vectors() {
}

Transform3D RenderGeometryInstance::get_transform() {
	return transform;
}

AABB RenderGeometryInstance::get_aabb() {
	return data ? data->aabb : AABB();
}

#include "servers/display/display_server.h"

#ifdef DEBUG_ENABLED
#endif
#include "servers/display/display_server.h"

#ifdef DEBUG_ENABLED
#endif
#include "servers/display/display_server.h"
#include "servers/display/display_server.h" // IWYU pragma: keep // Needed to bind RSE enums.
#include "servers/display/display_server.h"

void RendererCameraAttributes::initialize()
{
	if (_initialized) {
		return;
	}
	dof_blur_quality = RSE::DOF_BLUR_QUALITY_MEDIUM;
	dof_blur_bokeh_shape = RSE::DOF_BOKEH_HEXAGON;
	dof_blur_use_jitter = false;
	auto_exposure_counter = 2;
	_initialized = true;
}

void RendererCameraAttributes::finalize()
{
	if (!_initialized) {
		return;
	}
	_initialized = false;
}

RID RendererCameraAttributes::camera_attributes_allocate()
{
	return camera_attributes_owner.allocate_rid();
}

void RendererCameraAttributes::camera_attributes_initialize(RID p_rid)
{
	camera_attributes_owner.initialize_rid(p_rid, CameraAttributes());
}

void RendererCameraAttributes::camera_attributes_free(RID p_rid)
{
	camera_attributes_owner.free(p_rid);
}

void RendererCameraAttributes::camera_attributes_set_dof_blur_quality(
	RSE::DOFBlurQuality p_quality, bool p_use_jitter)
{
	dof_blur_quality = p_quality;
	dof_blur_use_jitter = p_use_jitter;
}

void RendererCameraAttributes::camera_attributes_set_dof_blur_bokeh_shape(RSE::DOFBokehShape p_shape)
{
	dof_blur_bokeh_shape = p_shape;
}

void RendererCameraAttributes::camera_attributes_set_dof_blur(RID p_camera_attributes,
	bool p_far_enable, float p_far_distance, float p_far_transition, bool p_near_enable,
	float p_near_distance, float p_near_transition, float p_amount)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL(cam_attributes);
#ifdef DEBUG_ENABLED
	if (OS::get_current_rendering_method() == "gl_compatibility" &&
		(p_far_enable || p_near_enable)) {
		WARN_PRINT_ONCE_ED(
			"Depth of field blur is only available when using the Forward+ or Mobile renderer.");
	}
#endif
	cam_attributes->dof_blur_far_enabled = p_far_enable;
	cam_attributes->dof_blur_far_distance = p_far_distance;
	cam_attributes->dof_blur_far_transition = p_far_transition;

	cam_attributes->dof_blur_near_enabled = p_near_enable;
	cam_attributes->dof_blur_near_distance = p_near_distance;
	cam_attributes->dof_blur_near_transition = p_near_transition;

	cam_attributes->dof_blur_amount = p_amount;
}

bool RendererCameraAttributes::camera_attributes_get_dof_far_enabled(RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, false);
	return cam_attributes->dof_blur_far_enabled;
}

float RendererCameraAttributes::camera_attributes_get_dof_far_distance(RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 0.0);
	return cam_attributes->dof_blur_far_distance;
}

float RendererCameraAttributes::camera_attributes_get_dof_far_transition(RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 0.0);
	return cam_attributes->dof_blur_far_transition;
}

bool RendererCameraAttributes::camera_attributes_get_dof_near_enabled(RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, false);
	return cam_attributes->dof_blur_near_enabled;
}

float RendererCameraAttributes::camera_attributes_get_dof_near_distance(RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 0.0);
	return cam_attributes->dof_blur_near_distance;
}

float RendererCameraAttributes::camera_attributes_get_dof_near_transition(RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 0.0);
	return cam_attributes->dof_blur_near_transition;
}

float RendererCameraAttributes::camera_attributes_get_dof_blur_amount(RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 0.0);
	return cam_attributes->dof_blur_amount;
}

void RendererCameraAttributes::camera_attributes_set_exposure(
	RID p_camera_attributes, float p_multiplier, float p_exposure_normalization)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL(cam_attributes);
	cam_attributes->exposure_multiplier = p_multiplier;
	cam_attributes->exposure_normalization = p_exposure_normalization;
}

float RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
	RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 1.0);

	return cam_attributes->exposure_multiplier * cam_attributes->exposure_normalization;
}

void RendererCameraAttributes::camera_attributes_set_auto_exposure(RID p_camera_attributes,
	bool p_enable, float p_min_sensitivity, float p_max_sensitivity, float p_speed, float p_scale)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL(cam_attributes);
	if (!cam_attributes->use_auto_exposure && p_enable) {
		cam_attributes->auto_exposure_version = ++auto_exposure_counter;
	}
#ifdef DEBUG_ENABLED
	if ((OS::get_current_rendering_method() == "gl_compatibility" ||
			OS::get_current_rendering_method() == "mobile") &&
		p_enable) {
		WARN_PRINT_ONCE_ED("Auto-exposure is only available when using the Forward+ renderer.");
	}
#endif
	cam_attributes->use_auto_exposure = p_enable;
	cam_attributes->auto_exposure_min_sensitivity = p_min_sensitivity;
	cam_attributes->auto_exposure_max_sensitivity = p_max_sensitivity;
	cam_attributes->auto_exposure_adjust_speed = p_speed;
	cam_attributes->auto_exposure_scale = p_scale;
}

float RendererCameraAttributes::camera_attributes_get_auto_exposure_min_sensitivity(
	RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 0.0);
	return cam_attributes->auto_exposure_min_sensitivity;
}

float RendererCameraAttributes::camera_attributes_get_auto_exposure_max_sensitivity(
	RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 0.0);
	return cam_attributes->auto_exposure_max_sensitivity;
}

float RendererCameraAttributes::camera_attributes_get_auto_exposure_adjust_speed(
	RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 0.0);
	return cam_attributes->auto_exposure_adjust_speed;
}

float RendererCameraAttributes::camera_attributes_get_auto_exposure_scale(RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 0.0);
	return cam_attributes->auto_exposure_scale;
}

uint64_t RendererCameraAttributes::camera_attributes_get_auto_exposure_version(
	RID p_camera_attributes)
{
	CameraAttributes* cam_attributes = camera_attributes_owner.get_or_null(p_camera_attributes);
	ERR_FAIL_NULL_V(cam_attributes, 0);
	return cam_attributes->auto_exposure_version;
}

void RendererCompositorStorage::initialize()
{
	if (_initialized) {
		return;
	}
	num_compositor_effects_with_motion_vectors = 0;
	_initialized = true;
}

void RendererCompositorStorage::finalize()
{
	if (!_initialized) {
		return;
	}
	_initialized = false;
}

RID RendererCompositorStorage::compositor_effect_allocate()
{
	return compositor_effects_owner.allocate_rid();
}

void RendererCompositorStorage::compositor_effect_initialize(RID p_rid)
{
	compositor_effects_owner.initialize_rid(p_rid, CompositorEffect(true, {}));
}

bool RendererCompositorStorage::compositor_effect_get_enabled(RID p_effect)
{
	CompositorEffect* effect = compositor_effects_owner.get_or_null(p_effect);
	ERR_FAIL_NULL_V(effect, false);

	return effect->first;
}

RSE::CompositorEffectCallbackType RendererCompositorStorage::compositor_effect_get_callback_type(
	RID p_effect)
{
	CompositorEffect* effect = compositor_effects_owner.get_or_null(p_effect);
	ERR_FAIL_NULL_V(effect, RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_MAX);

	return effect->second.first;
}

RID RendererCompositorStorage::compositor_allocate() { return compositor_owner.allocate_rid(); }

void RendererCompositorStorage::compositor_initialize(RID p_rid)
{
	compositor_owner.initialize_rid(p_rid, Compositor());
}

void RendererCompositorStorage::compositor_free(RID p_rid) { compositor_owner.free(p_rid); }

void RendererCompositorStorage::compositor_set_compositor_effects(
	RID p_compositor, const Vector<RID>& p_effects)
{
	Compositor* compositor = compositor_owner.get_or_null(p_compositor);
	ERR_FAIL_NULL(compositor);

	compositor->clear();
	for (const RID& effect : p_effects) {
		if (is_compositor_effect(effect)) {
			compositor->push_back(effect);
		}
	}
}

Vector<RID> RendererCompositorStorage::compositor_get_compositor_effects(
	RID p_compositor, RSE::CompositorEffectCallbackType p_callback_type, bool p_enabled_only)
{
	Compositor* compositor = compositor_owner.get_or_null(p_compositor);
	ERR_FAIL_NULL_V(compositor, Vector<RID>());

	if (p_enabled_only || p_callback_type != RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_ANY) {
		Vector<RID> effects;

		for (RID rid : *compositor) {
			if ((!p_enabled_only || compositor_effect_get_enabled(rid)) &&
				(p_callback_type == RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_ANY ||
					compositor_effect_get_callback_type(rid) == p_callback_type)) {
				effects.push_back(rid);
			}
		}

		return effects;
	}
	else {
		return *compositor;
	}
}

void RendererCompositorStorage::compositor_effect_set_flag(
	RID p_effect, RenderingServerEnums::CompositorEffectFlags p_flag, bool p_set)
{
}

void RendererCompositorStorage::compositor_effect_set_enabled(RID p_effect, bool p_enabled) {}

bool RendererCompositorStorage::compositor_effect_get_flag(
	RID p_effect, RenderingServerEnums::CompositorEffectFlags p_flag)
{
	return false;
}

void RendererCompositorStorage::compositor_effect_free(RID p_effect) {}

// Storage

void RendererEnvironmentStorage::initialize()
{
	if (_initialized) {
		return;
	}
	_initialized = true;
}

void RendererEnvironmentStorage::finalize()
{
	if (!_initialized) {
		return;
	}
	_initialized = false;
}

// Environment

RID RendererEnvironmentStorage::environment_allocate() {
	return environment_owner.allocate_rid();
}

void RendererEnvironmentStorage::environment_initialize(RID p_rid) {
	environment_owner.initialize_rid(p_rid, Environment());
}

void RendererEnvironmentStorage::environment_free(RID p_rid) {
	environment_owner.free(p_rid);
}

// Background

void RendererEnvironmentStorage::environment_set_background(RID p_env, RSE::EnvironmentBG p_bg) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->background = p_bg;
}

void RendererEnvironmentStorage::environment_set_sky(RID p_env, RID p_sky) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->sky = p_sky;
}

void RendererEnvironmentStorage::environment_set_sky_custom_fov(RID p_env, float p_scale) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->sky_custom_fov = p_scale;
}

void RendererEnvironmentStorage::environment_set_sky_orientation(RID p_env, const Basis &p_orientation) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->sky_orientation = p_orientation;
}

void RendererEnvironmentStorage::environment_set_bg_color(RID p_env, const Color &p_color) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->bg_color = p_color;
}

void RendererEnvironmentStorage::environment_set_bg_energy(RID p_env, float p_multiplier, float p_intensity) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->bg_energy_multiplier = p_multiplier;
	env->bg_intensity = p_intensity;
}

void RendererEnvironmentStorage::environment_set_canvas_max_layer(RID p_env, int p_max_layer) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->canvas_max_layer = p_max_layer;
}

void RendererEnvironmentStorage::environment_set_ambient_light(RID p_env, const Color &p_color, RSE::EnvironmentAmbientSource p_ambient, float p_energy, float p_sky_contribution, RSE::EnvironmentReflectionSource p_reflection_source) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->ambient_light = p_color;
	env->ambient_source = p_ambient;
	env->ambient_light_energy = p_energy;
	env->ambient_sky_contribution = p_sky_contribution;
	env->reflection_source = p_reflection_source;
}

RSE::EnvironmentBG RendererEnvironmentStorage::environment_get_background(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, RSE::ENV_BG_CLEAR_COLOR);
	return env->background;
}

RID RendererEnvironmentStorage::environment_get_sky(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, RID());
	return env->sky;
}

float RendererEnvironmentStorage::environment_get_sky_custom_fov(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->sky_custom_fov;
}

Basis RendererEnvironmentStorage::environment_get_sky_orientation(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, Basis());
	return env->sky_orientation;
}

Color RendererEnvironmentStorage::environment_get_bg_color(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, Color());
	return env->bg_color;
}

float RendererEnvironmentStorage::environment_get_bg_energy_multiplier(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->bg_energy_multiplier;
}

float RendererEnvironmentStorage::environment_get_bg_intensity(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->bg_intensity;
}

int RendererEnvironmentStorage::environment_get_canvas_max_layer(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0);
	return env->canvas_max_layer;
}

RSE::EnvironmentAmbientSource RendererEnvironmentStorage::environment_get_ambient_source(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, RSE::ENV_AMBIENT_SOURCE_BG);
	return env->ambient_source;
}

Color RendererEnvironmentStorage::environment_get_ambient_light(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, Color());
	return env->ambient_light;
}

float RendererEnvironmentStorage::environment_get_ambient_light_energy(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->ambient_light_energy;
}

float RendererEnvironmentStorage::environment_get_ambient_sky_contribution(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->ambient_sky_contribution;
}

RSE::EnvironmentReflectionSource RendererEnvironmentStorage::environment_get_reflection_source(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, RSE::ENV_REFLECTION_SOURCE_BG);
	return env->reflection_source;
}

void RendererEnvironmentStorage::environment_set_camera_feed_id(RID p_env, int p_camera_feed_id) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->camera_feed_id = p_camera_feed_id;
}

int RendererEnvironmentStorage::environment_get_camera_feed_id(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, -1);
	return env->camera_feed_id;
}

// Tonemap

void RendererEnvironmentStorage::environment_set_tonemap(RID p_env, RSE::EnvironmentToneMapper p_tone_mapper, float p_exposure, float p_white) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->exposure = p_exposure;
	env->tone_mapper = p_tone_mapper;
	env->white = p_white;
}

RSE::EnvironmentToneMapper RendererEnvironmentStorage::environment_get_tone_mapper(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, RSE::ENV_TONE_MAPPER_LINEAR);
	return env->tone_mapper;
}

float RendererEnvironmentStorage::environment_get_exposure(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->exposure;
}

float RendererEnvironmentStorage::environment_get_white(RID p_env, bool p_limit_agx_white, float p_output_max_value) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);

	// Glow with screen blend mode does not work when white < 1.0, so make sure
	// it is at least 1.0 for all tonemappers:
	if (env->tone_mapper == RSE::ENV_TONE_MAPPER_LINEAR) {
		return p_output_max_value;
	} else if (env->tone_mapper == RSE::ENV_TONE_MAPPER_FILMIC || env->tone_mapper == RSE::ENV_TONE_MAPPER_ACES) {
		// Filmic and ACES only support SDR; their white is stable regardless
		// of output_max_value.
		return MAX(1.0, env->white);
	} else if (env->tone_mapper == RSE::ENV_TONE_MAPPER_AGX) {
		// AgX works best with a high white. 2.0 is the minimum required for
		// good behavior with Mobile rendering method.
		if (p_limit_agx_white) {
			return 2.0;
		} else {
			float agx_white = MAX(2.0, env->white);
			// Instead of constraining by matching the output_max_value, constrain
			// by multiplying to ensure the desired non-uniform scaling behavior
			// is maintained in the shoulder.
			return agx_white * p_output_max_value;
		}
	} else { // Reinhard
		// The Reinhard tonemapper is not designed to have a white parameter
		// that is less than the output max value. This is especially important
		// in the variable Extended Dynamic Range (EDR) paradigm where the
		// output max value may change to be greater or less than the white
		// parameter, depending on the available dynamic range.
		return MAX(p_output_max_value, env->white);
	}
}

void RendererEnvironmentStorage::environment_set_tonemap_agx_contrast(RID p_env, float p_agx_contrast) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->tonemap_agx_contrast = p_agx_contrast;
}

float RendererEnvironmentStorage::environment_get_tonemap_agx_contrast(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->tonemap_agx_contrast;
}

RendererEnvironmentStorage::TonemapParameters RendererEnvironmentStorage::environment_get_tonemap_parameters(RID p_env, bool p_limit_agx_white, float p_output_max_value) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, TonemapParameters());

	float white = environment_get_white(p_env, p_limit_agx_white, p_output_max_value);
	TonemapParameters tonemap_parameters = TonemapParameters();

	if (env->tone_mapper == RSE::ENV_TONE_MAPPER_LINEAR) {
		// Linear has no tonemapping parameters
	} else if (env->tone_mapper == RSE::ENV_TONE_MAPPER_REINHARD) {
		tonemap_parameters[0] = (white * white) / p_output_max_value;
	} else if (env->tone_mapper == RSE::ENV_TONE_MAPPER_FILMIC) {
		// These constants must match those in the shader code.
		// exposure_bias: Input scale (color *= bias, white *= bias) to make the brightness consistent with other tonemappers
		// also useful to scale the input to the range that the tonemapper is designed for (some require very high input values).
		// Has no effect on the curve's general shape or visual properties.
		const float exposure_bias = 2.0f;
		const float A = 0.22f * exposure_bias * exposure_bias; // bias baked into constants for performance
		const float B = 0.30f * exposure_bias;
		const float C = 0.10f;
		const float D = 0.20f;
		const float E = 0.01f;
		const float F = 0.30f;

		tonemap_parameters[0] = ((white * (A * white + C * B) + D * E) / (white * (A * white + B) + D * F)) - E / F;
	} else if (env->tone_mapper == RSE::ENV_TONE_MAPPER_ACES) {
		// These constants must match those in the shader code.
		const float exposure_bias = 1.8f;
		const float A = 0.0245786f;
		const float B = 0.000090537f;
		const float C = 0.983729f;
		const float D = 0.432951f;
		const float E = 0.238081f;

		white *= exposure_bias;
		float white_tonemapped = (white * (white + A) - B) / (white * (C * white + D) + E);
		tonemap_parameters[0] = white_tonemapped;
	} else if (env->tone_mapper == RSE::ENV_TONE_MAPPER_AGX) {
		// Calculate allenwp tonemapping curve parameters on the CPU to improve shader performance.
		// Source and details: https://allenwp.com/blog/2025/05/29/allenwp-tonemapping-curve/

		// These constants must match the those in the shader code.
		// 18% "middle gray" is perceptually 50% of the brightness of reference white.
		const float awp_crossover_point = 0.18;
		// When output_max_value and/or awp_crossover_point are no longer constant, awp_shoulder_max can
		// be calculated on the CPU and passed in as tonemap_parameters.tonemap_e.
		const float awp_shoulder_max = p_output_max_value - awp_crossover_point;

		float awp_high_clip = white;

		// awp_toe_a is a solution generated by Mathematica that ensures intersection at awp_crossover_point.
		float awp_toe_a = ((1.0 / awp_crossover_point) - 1.0) * pow(awp_crossover_point, env->tonemap_agx_contrast);
		// Slope formula is simply the derivative of the toe function with an input of awp_crossover_point.
		float awp_slope_denom = pow(awp_crossover_point, env->tonemap_agx_contrast) + awp_toe_a;
		float awp_slope = (env->tonemap_agx_contrast * pow(awp_crossover_point, env->tonemap_agx_contrast - 1.0) * awp_toe_a) / (awp_slope_denom * awp_slope_denom);

		float awp_w = awp_high_clip - awp_crossover_point;
		awp_w = awp_w * awp_w;
		awp_w = awp_w / awp_shoulder_max;
		awp_w = awp_w * awp_slope;

		tonemap_parameters[0] = env->tonemap_agx_contrast;
		tonemap_parameters[1] = awp_toe_a;
		tonemap_parameters[2] = awp_slope;
		tonemap_parameters[3] = awp_w;
	}

	return tonemap_parameters;
}

// Fog

void RendererEnvironmentStorage::environment_set_fog(RID p_env, bool p_enable, const Color &p_light_color, float p_light_energy, float p_sun_scatter, float p_density, float p_height, float p_height_density, float p_fog_aerial_perspective, float p_sky_affect, RSE::EnvironmentFogMode p_mode) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->fog_enabled = p_enable;
	env->fog_mode = p_mode;
	env->fog_light_color = p_light_color;
	env->fog_light_energy = p_light_energy;
	env->fog_sun_scatter = p_sun_scatter;
	env->fog_density = p_density;
	env->fog_height = p_height;
	env->fog_height_density = p_height_density;
	env->fog_aerial_perspective = p_fog_aerial_perspective;
	env->fog_sky_affect = p_sky_affect;
}

bool RendererEnvironmentStorage::environment_get_fog_enabled(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, false);
	return env->fog_enabled;
}

RSE::EnvironmentFogMode RendererEnvironmentStorage::environment_get_fog_mode(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, RSE::ENV_FOG_MODE_EXPONENTIAL);
	return env->fog_mode;
}

Color RendererEnvironmentStorage::environment_get_fog_light_color(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, Color(0.5, 0.6, 0.7));
	return env->fog_light_color;
}

float RendererEnvironmentStorage::environment_get_fog_light_energy(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->fog_light_energy;
}

float RendererEnvironmentStorage::environment_get_fog_sun_scatter(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->fog_sun_scatter;
}

float RendererEnvironmentStorage::environment_get_fog_density(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.001);
	return env->fog_density;
}

float RendererEnvironmentStorage::environment_get_fog_height(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->fog_height;
}

float RendererEnvironmentStorage::environment_get_fog_height_density(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->fog_height_density;
}

float RendererEnvironmentStorage::environment_get_fog_aerial_perspective(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->fog_aerial_perspective;
}

float RendererEnvironmentStorage::environment_get_fog_sky_affect(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->fog_sky_affect;
}

// Depth Fog

void RendererEnvironmentStorage::environment_set_fog_depth(RID p_env, float p_curve, float p_begin, float p_end) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	env->fog_depth_curve = p_curve;
	env->fog_depth_begin = p_begin;
	env->fog_depth_end = p_end;
}

float RendererEnvironmentStorage::environment_get_fog_depth_curve(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->fog_depth_curve;
}

float RendererEnvironmentStorage::environment_get_fog_depth_begin(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->fog_depth_begin;
}

float RendererEnvironmentStorage::environment_get_fog_depth_end(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->fog_depth_end;
}

// Volumetric Fog

void RendererEnvironmentStorage::environment_set_volumetric_fog(RID p_env, bool p_enable, float p_density, const Color &p_albedo, const Color &p_emission, float p_emission_energy, float p_anisotropy, float p_length, float p_detail_spread, float p_gi_inject, bool p_temporal_reprojection, float p_temporal_reprojection_amount, float p_ambient_inject, float p_sky_affect) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
#ifdef DEBUG_ENABLED
	if (OS::get_current_rendering_method() != "forward_plus" && p_enable) {
		WARN_PRINT_ONCE_ED("Volumetric fog is only available when using the Forward+ renderer.");
	}
#endif
	env->volumetric_fog_enabled = p_enable;
	env->volumetric_fog_density = p_density;
	env->volumetric_fog_scattering = p_albedo;
	env->volumetric_fog_emission = p_emission;
	env->volumetric_fog_emission_energy = p_emission_energy;
	env->volumetric_fog_anisotropy = p_anisotropy;
	env->volumetric_fog_length = p_length;
	env->volumetric_fog_detail_spread = p_detail_spread;
	env->volumetric_fog_gi_inject = p_gi_inject;
	env->volumetric_fog_temporal_reprojection = p_temporal_reprojection;
	env->volumetric_fog_temporal_reprojection_amount = p_temporal_reprojection_amount;
	env->volumetric_fog_ambient_inject = p_ambient_inject;
	env->volumetric_fog_sky_affect = p_sky_affect;
}

bool RendererEnvironmentStorage::environment_get_volumetric_fog_enabled(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, false);
	return env->volumetric_fog_enabled;
}

float RendererEnvironmentStorage::environment_get_volumetric_fog_density(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.01);
	return env->volumetric_fog_density;
}

Color RendererEnvironmentStorage::environment_get_volumetric_fog_scattering(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, Color(1, 1, 1));
	return env->volumetric_fog_scattering;
}

Color RendererEnvironmentStorage::environment_get_volumetric_fog_emission(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, Color(0, 0, 0));
	return env->volumetric_fog_emission;
}

float RendererEnvironmentStorage::environment_get_volumetric_fog_emission_energy(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->volumetric_fog_emission_energy;
}

float RendererEnvironmentStorage::environment_get_volumetric_fog_anisotropy(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.2);
	return env->volumetric_fog_anisotropy;
}

float RendererEnvironmentStorage::environment_get_volumetric_fog_length(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 64.0);
	return env->volumetric_fog_length;
}

float RendererEnvironmentStorage::environment_get_volumetric_fog_detail_spread(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 2.0);
	return env->volumetric_fog_detail_spread;
}

float RendererEnvironmentStorage::environment_get_volumetric_fog_gi_inject(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->volumetric_fog_gi_inject;
}

float RendererEnvironmentStorage::environment_get_volumetric_fog_sky_affect(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->volumetric_fog_sky_affect;
}

bool RendererEnvironmentStorage::environment_get_volumetric_fog_temporal_reprojection(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, true);
	return env->volumetric_fog_temporal_reprojection;
}

float RendererEnvironmentStorage::environment_get_volumetric_fog_temporal_reprojection_amount(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.9);
	return env->volumetric_fog_temporal_reprojection_amount;
}

float RendererEnvironmentStorage::environment_get_volumetric_fog_ambient_inject(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->volumetric_fog_ambient_inject;
}

// GLOW

void RendererEnvironmentStorage::environment_set_glow(RID p_env, bool p_enable, Vector<float> p_levels, float p_intensity, float p_strength, float p_mix, float p_bloom_threshold, RSE::EnvironmentGlowBlendMode p_blend_mode, float p_hdr_bleed_threshold, float p_hdr_bleed_scale, float p_hdr_luminance_cap, float p_glow_map_strength, RID p_glow_map) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
	ERR_FAIL_COND_MSG(p_levels.size() != 7, "Size of array of glow levels must be 7");
	env->glow_enabled = p_enable;
	env->glow_levels = p_levels;
	env->glow_intensity = p_intensity;
	env->glow_strength = p_strength;
	env->glow_mix = p_mix;
	env->glow_bloom = p_bloom_threshold;
	env->glow_blend_mode = p_blend_mode;
	env->glow_hdr_bleed_threshold = p_hdr_bleed_threshold;
	env->glow_hdr_bleed_scale = p_hdr_bleed_scale;
	env->glow_hdr_luminance_cap = p_hdr_luminance_cap;
	env->glow_map_strength = p_glow_map_strength;
	env->glow_map = p_glow_map;
}

bool RendererEnvironmentStorage::environment_get_glow_enabled(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, false);
	return env->glow_enabled;
}

Vector<float> RendererEnvironmentStorage::environment_get_glow_levels(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, Vector<float>());
	return env->glow_levels;
}

float RendererEnvironmentStorage::environment_get_glow_intensity(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.3);
	return env->glow_intensity;
}

float RendererEnvironmentStorage::environment_get_glow_strength(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->glow_strength;
}

float RendererEnvironmentStorage::environment_get_glow_bloom(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->glow_bloom;
}

float RendererEnvironmentStorage::environment_get_glow_mix(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.01);
	return env->glow_mix;
}

RSE::EnvironmentGlowBlendMode RendererEnvironmentStorage::environment_get_glow_blend_mode(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, RSE::ENV_GLOW_BLEND_MODE_SCREEN);
	return env->glow_blend_mode;
}

float RendererEnvironmentStorage::environment_get_glow_hdr_bleed_threshold(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->glow_hdr_bleed_threshold;
}

float RendererEnvironmentStorage::environment_get_glow_hdr_luminance_cap(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 12.0);
	return env->glow_hdr_luminance_cap;
}

float RendererEnvironmentStorage::environment_get_glow_hdr_bleed_scale(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 2.0);
	return env->glow_hdr_bleed_scale;
}

float RendererEnvironmentStorage::environment_get_glow_map_strength(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->glow_map_strength;
}

RID RendererEnvironmentStorage::environment_get_glow_map(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, RID());
	return env->glow_map;
}

// SSR

void RendererEnvironmentStorage::environment_set_ssr(RID p_env, bool p_enable, int p_max_steps, float p_fade_int, float p_fade_out, float p_depth_tolerance) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
#ifdef DEBUG_ENABLED
	if (OS::get_current_rendering_method() != "forward_plus" && p_enable) {
		WARN_PRINT_ONCE_ED("Screen-space reflections (SSR) are only available when using the Forward+ renderer.");
	}
#endif
	env->ssr_enabled = p_enable;
	env->ssr_max_steps = p_max_steps;
	env->ssr_fade_in = p_fade_int;
	env->ssr_fade_out = p_fade_out;
	env->ssr_depth_tolerance = p_depth_tolerance;
}

bool RendererEnvironmentStorage::environment_get_ssr_enabled(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, false);
	return env->ssr_enabled;
}

int RendererEnvironmentStorage::environment_get_ssr_max_steps(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 64);
	return env->ssr_max_steps;
}

float RendererEnvironmentStorage::environment_get_ssr_fade_in(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.15);
	return env->ssr_fade_in;
}

float RendererEnvironmentStorage::environment_get_ssr_fade_out(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 2.0);
	return env->ssr_fade_out;
}

float RendererEnvironmentStorage::environment_get_ssr_depth_tolerance(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.5);
	return env->ssr_depth_tolerance;
}

// SSAO

void RendererEnvironmentStorage::environment_set_ssao(RID p_env, bool p_enable, float p_radius, float p_intensity, float p_power, float p_detail, float p_horizon, float p_sharpness, float p_light_affect, float p_ao_channel_affect) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
#ifdef DEBUG_ENABLED
	if (OS::get_current_rendering_method() == "mobile" && p_enable) {
		WARN_PRINT_ONCE_ED("Screen-space ambient occlusion (SSAO) is only available when using the Forward+ or Compatibility renderers.");
	}
#endif
	env->ssao_enabled = p_enable;
	env->ssao_radius = p_radius;
	env->ssao_intensity = p_intensity;
	env->ssao_power = p_power;
	env->ssao_detail = p_detail;
	env->ssao_horizon = p_horizon;
	env->ssao_sharpness = p_sharpness;
	env->ssao_direct_light_affect = p_light_affect;
	env->ssao_ao_channel_affect = p_ao_channel_affect;
}

bool RendererEnvironmentStorage::environment_get_ssao_enabled(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, false);
	return env->ssao_enabled;
}

float RendererEnvironmentStorage::environment_get_ssao_radius(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->ssao_radius;
}

float RendererEnvironmentStorage::environment_get_ssao_intensity(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 2.0);
	return env->ssao_intensity;
}

float RendererEnvironmentStorage::environment_get_ssao_power(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.5);
	return env->ssao_power;
}

float RendererEnvironmentStorage::environment_get_ssao_detail(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.5);
	return env->ssao_detail;
}

float RendererEnvironmentStorage::environment_get_ssao_horizon(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.06);
	return env->ssao_horizon;
}

float RendererEnvironmentStorage::environment_get_ssao_sharpness(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.98);
	return env->ssao_sharpness;
}

float RendererEnvironmentStorage::environment_get_ssao_direct_light_affect(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->ssao_direct_light_affect;
}

float RendererEnvironmentStorage::environment_get_ssao_ao_channel_affect(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.0);
	return env->ssao_ao_channel_affect;
}

// SSIL

void RendererEnvironmentStorage::environment_set_ssil(RID p_env, bool p_enable, float p_radius, float p_intensity, float p_sharpness, float p_normal_rejection) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
#ifdef DEBUG_ENABLED
	if (OS::get_current_rendering_method() != "forward_plus" && p_enable) {
		WARN_PRINT_ONCE_ED("Screen-space indirect lighting (SSIL) is only available when using the Forward+ renderer.");
	}
#endif
	env->ssil_enabled = p_enable;
	env->ssil_radius = p_radius;
	env->ssil_intensity = p_intensity;
	env->ssil_sharpness = p_sharpness;
	env->ssil_normal_rejection = p_normal_rejection;
}

bool RendererEnvironmentStorage::environment_get_ssil_enabled(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, false);
	return env->ssil_enabled;
}

float RendererEnvironmentStorage::environment_get_ssil_radius(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 5.0);
	return env->ssil_radius;
}

float RendererEnvironmentStorage::environment_get_ssil_intensity(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->ssil_intensity;
}

float RendererEnvironmentStorage::environment_get_ssil_sharpness(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.98);
	return env->ssil_sharpness;
}

float RendererEnvironmentStorage::environment_get_ssil_normal_rejection(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->ssil_normal_rejection;
}

// SDFGI

void RendererEnvironmentStorage::environment_set_sdfgi(RID p_env, bool p_enable, int p_cascades, float p_min_cell_size, RSE::EnvironmentSDFGIYScale p_y_scale, bool p_use_occlusion, float p_bounce_feedback, bool p_read_sky, float p_energy, float p_normal_bias, float p_probe_bias) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);
#ifdef DEBUG_ENABLED
	if (OS::get_current_rendering_method() != "forward_plus" && p_enable) {
		WARN_PRINT_ONCE_ED("SDFGI is only available when using the Forward+ renderer.");
	}
#endif
	env->sdfgi_enabled = p_enable;
	env->sdfgi_cascades = p_cascades;
	env->sdfgi_min_cell_size = p_min_cell_size;
	env->sdfgi_use_occlusion = p_use_occlusion;
	env->sdfgi_bounce_feedback = p_bounce_feedback;
	env->sdfgi_read_sky_light = p_read_sky;
	env->sdfgi_energy = p_energy;
	env->sdfgi_normal_bias = p_normal_bias;
	env->sdfgi_probe_bias = p_probe_bias;
	env->sdfgi_y_scale = p_y_scale;
}

bool RendererEnvironmentStorage::environment_get_sdfgi_enabled(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, false);
	return env->sdfgi_enabled;
}

int RendererEnvironmentStorage::environment_get_sdfgi_cascades(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 4);
	return env->sdfgi_cascades;
}

float RendererEnvironmentStorage::environment_get_sdfgi_min_cell_size(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.2);
	return env->sdfgi_min_cell_size;
}

bool RendererEnvironmentStorage::environment_get_sdfgi_use_occlusion(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, false);
	return env->sdfgi_use_occlusion;
}

float RendererEnvironmentStorage::environment_get_sdfgi_bounce_feedback(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 0.5);
	return env->sdfgi_bounce_feedback;
}

bool RendererEnvironmentStorage::environment_get_sdfgi_read_sky_light(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, true);
	return env->sdfgi_read_sky_light;
}

float RendererEnvironmentStorage::environment_get_sdfgi_energy(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->sdfgi_energy;
}

float RendererEnvironmentStorage::environment_get_sdfgi_normal_bias(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.1);
	return env->sdfgi_normal_bias;
}

float RendererEnvironmentStorage::environment_get_sdfgi_probe_bias(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.1);
	return env->sdfgi_probe_bias;
}

RSE::EnvironmentSDFGIYScale RendererEnvironmentStorage::environment_get_sdfgi_y_scale(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, RSE::ENV_SDFGI_Y_SCALE_75_PERCENT);
	return env->sdfgi_y_scale;
}

// Adjustments

void RendererEnvironmentStorage::environment_set_adjustment(RID p_env, bool p_enable, float p_brightness, float p_contrast, float p_saturation, bool p_use_1d_color_correction, RID p_color_correction) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL(env);

	env->adjustments_enabled = p_enable;
	// Scale brightness via the nonlinear sRGB transfer function to provide a
	// somewhat perceptually uniform brightness adjustment.
	env->adjustments_brightness = p_brightness < 0.04045f ? p_brightness * (1.0f / 12.92f) : Math::pow(float((p_brightness + 0.055f) * (1.0f / (1.055f))), 2.4f);
	env->adjustments_contrast = p_contrast;
	env->adjustments_saturation = p_saturation;
	env->use_1d_color_correction = p_use_1d_color_correction;
	env->color_correction = p_color_correction;
}

bool RendererEnvironmentStorage::environment_get_adjustments_enabled(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, false);
	return env->adjustments_enabled;
}

float RendererEnvironmentStorage::environment_get_adjustments_brightness(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->adjustments_brightness;
}

float RendererEnvironmentStorage::environment_get_adjustments_contrast(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->adjustments_contrast;
}

float RendererEnvironmentStorage::environment_get_adjustments_saturation(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, 1.0);
	return env->adjustments_saturation;
}

bool RendererEnvironmentStorage::environment_get_use_1d_color_correction(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, false);
	return env->use_1d_color_correction;
}

RID RendererEnvironmentStorage::environment_get_color_correction(RID p_env) {
	Environment *env = environment_owner.get_or_null(p_env);
	ERR_FAIL_NULL_V(env, RID());
	return env->color_correction;
}

void RendererMeshStorage::multimesh_allocate_data(RID p_multimesh, int p_instances,
	RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors, bool p_use_custom_data,
	bool p_use_indirect)
{
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi) {
		std::get<0>(*mmi) = p_transform_format;
		std::get<1>(*mmi) = p_use_colors;
		std::get<2>(*mmi) = p_use_custom_data;
		std::get<7>(*mmi) = p_instances;

		std::get<4>(*mmi) = p_transform_format == RSE::MULTIMESH_TRANSFORM_2D ? 8 : 12;
		std::get<5>(*mmi) = p_use_colors ? 4 : 0;
		std::get<6>(*mmi) = p_use_custom_data ? 4 : 0;

		std::get<3>(*mmi) = std::get<4>(*mmi) + std::get<5>(*mmi) + std::get<6>(*mmi);

		int size_in_floats = p_instances * std::get<3>(*mmi);
		std::get<13>(*mmi).resize_initialized(size_in_floats);
		std::get<12>(*mmi).resize_initialized(size_in_floats);
		std::get<14>(*mmi).resize_initialized(size_in_floats);
	}

	_multimesh_allocate_data(p_multimesh, p_instances, p_transform_format, p_use_colors,
		p_use_custom_data, p_use_indirect);
}

int RendererMeshStorage::multimesh_get_instance_count(RID p_multimesh)
{
	return _multimesh_get_instance_count(p_multimesh);
}

void RendererMeshStorage::multimesh_set_mesh(RID p_multimesh, RID p_mesh)
{
	_multimesh_set_mesh(p_multimesh, p_mesh);
}

void RendererMeshStorage::multimesh_instance_set_transform(
	RID p_multimesh, int p_index, const Transform3D& p_transform)
{
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi && std::get<9>(*mmi)) {
		ERR_FAIL_COND(p_index >= std::get<7>(*mmi));
		ERR_FAIL_COND(std::get<4>(*mmi) != 12);

		int start = p_index * std::get<3>(*mmi);
		float* ptr = std::get<13>(*mmi).ptrw();
		ptr += start;

		const Transform3D& t = p_transform;
		ptr[0] = t.basis.rows[0][0];
		ptr[1] = t.basis.rows[0][1];
		ptr[2] = t.basis.rows[0][2];
		ptr[3] = t.origin.x;
		ptr[4] = t.basis.rows[1][0];
		ptr[5] = t.basis.rows[1][1];
		ptr[6] = t.basis.rows[1][2];
		ptr[7] = t.origin.y;
		ptr[8] = t.basis.rows[2][0];
		ptr[9] = t.basis.rows[2][1];
		ptr[10] = t.basis.rows[2][2];
		ptr[11] = t.origin.z;

		_multimesh_add_to_interpolation_lists(p_multimesh, *mmi);

		return;
	}

	_multimesh_instance_set_transform(p_multimesh, p_index, p_transform);
}

void RendererMeshStorage::multimesh_instance_set_transform_2d(
	RID p_multimesh, int p_index, const Transform2D& p_transform)
{
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi && std::get<9>(*mmi)) {
		ERR_FAIL_COND(p_index >= std::get<7>(*mmi));
		ERR_FAIL_COND(std::get<4>(*mmi) != 8);

		int start = p_index * std::get<3>(*mmi);
		float* ptr = std::get<13>(*mmi).ptrw();
		ptr += start;

		const Transform2D& t = p_transform;

		ptr[0] = t.columns[0][0];
		ptr[1] = t.columns[1][0];
		ptr[2] = 0;
		ptr[3] = t.columns[2][0];
		ptr[4] = t.columns[0][1];
		ptr[5] = t.columns[1][1];
		ptr[6] = 0;
		ptr[7] = t.columns[2][1];

		_multimesh_add_to_interpolation_lists(p_multimesh, *mmi);

		return;
	}

	_multimesh_instance_set_transform_2d(p_multimesh, p_index, p_transform);
}

void RendererMeshStorage::multimesh_instance_set_color(
	RID p_multimesh, int p_index, const Color& p_color)
{
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi && std::get<9>(*mmi)) {
		ERR_FAIL_COND(p_index >= std::get<7>(*mmi));
		ERR_FAIL_COND(std::get<5>(*mmi) == 0);

		int start = (p_index * std::get<3>(*mmi)) + std::get<4>(*mmi);
		float* ptr = std::get<13>(*mmi).ptrw();
		ptr += start;

		if (std::get<5>(*mmi) == 4) {
			for (int n = 0; n < 4; n++) {
				ptr[n] = p_color[n];
			}
		}
		else {
#ifdef DEV_ENABLED
			// The options are currently 4 or zero, but just in case this changes in future...
			ERR_FAIL_COND(std::get<5>(*mmi) != 0);
#endif
		}
		_multimesh_add_to_interpolation_lists(p_multimesh, *mmi);
		return;
	}

	_multimesh_instance_set_color(p_multimesh, p_index, p_color);
}

void RendererMeshStorage::multimesh_instance_set_custom_data(
	RID p_multimesh, int p_index, const Color& p_color)
{
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi && std::get<9>(*mmi)) {
		ERR_FAIL_COND(p_index >= std::get<7>(*mmi));
		ERR_FAIL_COND(std::get<6>(*mmi) == 0);

		int start = (p_index * std::get<3>(*mmi)) + std::get<4>(*mmi) + std::get<5>(*mmi);
		float* ptr = std::get<13>(*mmi).ptrw();
		ptr += start;

		if (std::get<6>(*mmi) == 4) {
			for (int n = 0; n < 4; n++) {
				ptr[n] = p_color[n];
			}
		}
		else {
#ifdef DEV_ENABLED
			// The options are currently 4 or zero, but just in case this changes in future...
			ERR_FAIL_COND(std::get<6>(*mmi) != 0);
#endif
		}
		_multimesh_add_to_interpolation_lists(p_multimesh, *mmi);
		return;
	}

	_multimesh_instance_set_custom_data(p_multimesh, p_index, p_color);
}

void RendererMeshStorage::multimesh_set_custom_aabb(RID p_multimesh, const AABB& p_aabb)
{
	_multimesh_set_custom_aabb(p_multimesh, p_aabb);
}

AABB RendererMeshStorage::multimesh_get_custom_aabb(RID p_multimesh)
{
	return _multimesh_get_custom_aabb(p_multimesh);
}

RID RendererMeshStorage::multimesh_get_mesh(RID p_multimesh)
{
	return _multimesh_get_mesh(p_multimesh);
}

Transform3D RendererMeshStorage::multimesh_instance_get_transform(
	RID p_multimesh, int p_index)
{
	return _multimesh_instance_get_transform(p_multimesh, p_index);
}

Transform2D RendererMeshStorage::multimesh_instance_get_transform_2d(
	RID p_multimesh, int p_index)
{
	return _multimesh_instance_get_transform_2d(p_multimesh, p_index);
}

Color RendererMeshStorage::multimesh_instance_get_color(RID p_multimesh, int p_index)
{
	return _multimesh_instance_get_color(p_multimesh, p_index);
}

Color RendererMeshStorage::multimesh_instance_get_custom_data(RID p_multimesh, int p_index)
{
	return _multimesh_instance_get_custom_data(p_multimesh, p_index);
}

void RendererMeshStorage::multimesh_set_buffer(RID p_multimesh, const Vector<float>& p_buffer)
{
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi && std::get<9>(*mmi)) {
		ERR_FAIL_COND_MSG(p_buffer.size() != std::get<13>(*mmi).size(),
			"Buffer should have " + itos(std::get<13>(*mmi).size()) + " elements, got " +
				itos(p_buffer.size()) + " instead.");

		std::get<13>(*mmi) = p_buffer;
		_multimesh_add_to_interpolation_lists(p_multimesh, *mmi);

		return;
	}

	_multimesh_set_buffer(p_multimesh, p_buffer);
}

RID RendererMeshStorage::multimesh_get_command_buffer_rd_rid(RID p_multimesh)
{
	return _multimesh_get_command_buffer_rd_rid(p_multimesh);
}

RID RendererMeshStorage::multimesh_get_buffer_rd_rid(RID p_multimesh)
{
	return _multimesh_get_buffer_rd_rid(p_multimesh);
}

Vector<float> RendererMeshStorage::multimesh_get_buffer(RID p_multimesh)
{
	return _multimesh_get_buffer(p_multimesh);
}

void RendererMeshStorage::multimesh_set_buffer_interpolated(
	RID p_multimesh, const Vector<float>& p_buffer, const Vector<float>& p_buffer_prev)
{
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi) {
		ERR_FAIL_COND_MSG(p_buffer.size() != std::get<13>(*mmi).size(),
			"Buffer for current frame should have " + itos(std::get<13>(*mmi).size()) +
				" elements, got " + itos(p_buffer.size()) + " instead.");
		ERR_FAIL_COND_MSG(p_buffer_prev.size() != std::get<12>(*mmi).size(),
			"Buffer for previous frame should have " + itos(std::get<12>(*mmi).size()) +
				" elements, got " + itos(p_buffer_prev.size()) + " instead.");

		// We are assuming that std::get<9>(*mmi) is the case. (Can possibly assert this?)
		// Even if this flag hasn't been set - just calling this function suggests interpolation is
		// desired.
		std::get<12>(*mmi) = p_buffer_prev;
		std::get<13>(*mmi) = p_buffer;
		_multimesh_add_to_interpolation_lists(p_multimesh, *mmi);
	}
}

void RendererMeshStorage::multimesh_set_physics_interpolated(RID p_multimesh, bool p_interpolated)
{
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi) {
		if (p_interpolated == std::get<9>(*mmi)) {
			return;
		}

		std::get<9>(*mmi) = p_interpolated;

		// If we are turning on physics interpolation, as a convenience,
		// we want to get the current buffer data from the backend,
		// and reset all the instances.
		if (p_interpolated) {
			std::get<13>(*mmi) = _multimesh_get_buffer(p_multimesh);
			std::get<12>(*mmi) = std::get<13>(*mmi);
			std::get<14>(*mmi) = std::get<13>(*mmi);
		}
	}
}

void RendererMeshStorage::multimesh_set_physics_interpolation_quality(
	RID p_multimesh, RSE::MultimeshPhysicsInterpolationQuality p_quality)
{
	ERR_FAIL_COND((p_quality < 0) || (p_quality > 1));
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi) {
		std::get<8>(*mmi) = (int)p_quality;
	}
}

void RendererMeshStorage::multimesh_instance_reset_physics_interpolation(
	RID p_multimesh, int p_index)
{
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi) {
		ERR_FAIL_INDEX(p_index, std::get<7>(*mmi));

		float* w = std::get<12>(*mmi).ptrw();
		const float* r = std::get<13>(*mmi).ptr();
		int start = p_index * std::get<3>(*mmi);

		for (int n = 0; n < std::get<3>(*mmi); n++) {
			w[start + n] = r[start + n];
		}
	}
}

void RendererMeshStorage::multimesh_instances_reset_physics_interpolation(RID p_multimesh)
{
	MultiMeshInterpolator* mmi = _multimesh_get_interpolator(p_multimesh);
	if (mmi && std::get<13>(*mmi).size()) {
		// We don't want to invoke COW here, so copy the data directly.
		ERR_FAIL_COND(std::get<12>(*mmi).size() != std::get<13>(*mmi).size());
		float* w = std::get<12>(*mmi).ptrw();
		const float* r = std::get<13>(*mmi).ptr();
		memcpy(w, r, sizeof(float) * std::get<13>(*mmi).size());
	}
}

void RendererMeshStorage::multimesh_set_visible_instances(RID p_multimesh, int p_visible)
{
	return _multimesh_set_visible_instances(p_multimesh, p_visible);
}

int RendererMeshStorage::multimesh_get_visible_instances(RID p_multimesh)
{
	return _multimesh_get_visible_instances(p_multimesh);
}

AABB RendererMeshStorage::multimesh_get_aabb(RID p_multimesh)
{
	return _multimesh_get_aabb(p_multimesh);
}

void RendererMeshStorage::_multimesh_add_to_interpolation_lists(
	RID p_multimesh, MultiMeshInterpolator& r_mmi)
{
	if (!std::get<10>(r_mmi)) {
		std::get<10>(r_mmi) = true;
		_interpolation_data.first.push_back(p_multimesh);
	}

	if (!std::get<11>(r_mmi)) {
		std::get<11>(r_mmi) = true;
		_interpolation_data.second.first[_interpolation_data.second.second].push_back(p_multimesh);
	}
}

void RendererMeshStorage::update_interpolation_tick(bool p_process)
{
	// Detect any that were on the previous transform list that are no longer active,
	// we should remove them from the interpolate list.
	LocalVector<RID>& prev_list = _interpolation_data.second.first[1 - _interpolation_data.second.second];
	for (unsigned int n = 0; n < prev_list.size(); n++) {
		const RID& rid = prev_list[n];

		bool active = true;

		// No longer active? (Either the instance deleted or no longer being transformed.)

		MultiMeshInterpolator* mmi = _multimesh_get_interpolator(rid);
		if (mmi && !std::get<11>(*mmi)) {
			active = false;
			std::get<10>(*mmi) = false;

			// Make sure the most recent transform is set...
			std::get<14>(*mmi) =
				std::get<13>(*mmi); // TODO: Copy data rather than use Packed = function?

			// ... and that both prev and current are the same, just in case of any interpolations.
			std::get<12>(*mmi) = std::get<13>(*mmi);

			// Update the actual stable buffer to the backend.
			_multimesh_set_buffer(rid, std::get<14>(*mmi));
		}

		if (!mmi) {
			active = false;
		}

		if (!active) {
			_interpolation_data.first.erase(rid);
		}
	}

	LocalVector<RID>& curr_list = _interpolation_data.second.first[_interpolation_data.second.second];
	if (p_process) {
		for (unsigned int i = 0; i < curr_list.size(); i++) {
			const RID& rid = curr_list[i];

			MultiMeshInterpolator* mmi = _multimesh_get_interpolator(rid);
			if (mmi) {
				// Reset for next tick.
				std::get<11>(*mmi) = false;
				std::get<12>(*mmi) = std::get<13>(*mmi);
			}
		}
	}

	// If any have left the transform list, remove from the interpolate list.

	// We maintain a mirror list for the transform updates, so we can detect when an instance
	// is no longer being transformed, and remove it from the interpolate list.
	_interpolation_data.second.second ^= 1;
	_interpolation_data.second.first[_interpolation_data.second.second].clear();
}

void RendererMeshStorage::update_interpolation_frame(bool p_process)
{
	if (p_process) {
		// Only need 32 bits for interpolation, don't use real_t.
		float f = Engine::get_physics_interpolation_fraction();

		for (unsigned int c = 0; c < _interpolation_data.first.size(); c++) {
			const RID& rid = _interpolation_data.first[c];

			// We could use the TransformInterpolator here to slerp transforms, but that might be
			// too expensive, so just using a Basis lerp for now.
			MultiMeshInterpolator* mmi = _multimesh_get_interpolator(rid);
			if (mmi) {
				// Make sure arrays are the correct size.
				DEV_ASSERT(std::get<12>(*mmi).size() == std::get<13>(*mmi).size());

				if (std::get<14>(*mmi).size() < std::get<13>(*mmi).size()) {
					std::get<14>(*mmi).resize(std::get<13>(*mmi).size());
				}
				DEV_ASSERT(std::get<14>(*mmi).size() >= std::get<13>(*mmi).size());

				DEV_ASSERT((std::get<13>(*mmi).size() % std::get<3>(*mmi)) == 0);
				int num = std::get<13>(*mmi).size() / std::get<3>(*mmi);

				const float* pf_prev = std::get<12>(*mmi).ptr();
				const float* pf_curr = std::get<13>(*mmi).ptr();
				float* pf_int = std::get<14>(*mmi).ptrw();

				bool use_lerp = std::get<8>(*mmi) == 0;

				// Temporary transform (needed for swizzling).
				Transform3D tp, tc, tr; // (transform prev, curr and result)

				// Test for cache friendliness versus doing branchless.
				for (int n = 0; n < num; n++) {
					// Transform.
					if (use_lerp) {
						for (int i = 0; i < std::get<4>(*mmi); i++) {
							pf_int[i] = Math::lerp(pf_prev[i], pf_curr[i], f);
						}
					}
					else {
						// Silly swizzling, this will slow things down.
						// No idea why it is using this format...
						// ... maybe due to the shader.
						tp.basis.rows[0][0] = pf_prev[0];
						tp.basis.rows[0][1] = pf_prev[1];
						tp.basis.rows[0][2] = pf_prev[2];
						tp.basis.rows[1][0] = pf_prev[4];
						tp.basis.rows[1][1] = pf_prev[5];
						tp.basis.rows[1][2] = pf_prev[6];
						tp.basis.rows[2][0] = pf_prev[8];
						tp.basis.rows[2][1] = pf_prev[9];
						tp.basis.rows[2][2] = pf_prev[10];
						tp.origin.x = pf_prev[3];
						tp.origin.y = pf_prev[7];
						tp.origin.z = pf_prev[11];

						tc.basis.rows[0][0] = pf_curr[0];
						tc.basis.rows[0][1] = pf_curr[1];
						tc.basis.rows[0][2] = pf_curr[2];
						tc.basis.rows[1][0] = pf_curr[4];
						tc.basis.rows[1][1] = pf_curr[5];
						tc.basis.rows[1][2] = pf_curr[6];
						tc.basis.rows[2][0] = pf_curr[8];
						tc.basis.rows[2][1] = pf_curr[9];
						tc.basis.rows[2][2] = pf_curr[10];
						tc.origin.x = pf_curr[3];
						tc.origin.y = pf_curr[7];
						tc.origin.z = pf_curr[11];

						TransformInterpolator::interpolate_transform_3d(tp, tc, tr, f);

						pf_int[0] = tr.basis.rows[0][0];
						pf_int[1] = tr.basis.rows[0][1];
						pf_int[2] = tr.basis.rows[0][2];
						pf_int[4] = tr.basis.rows[1][0];
						pf_int[5] = tr.basis.rows[1][1];
						pf_int[6] = tr.basis.rows[1][2];
						pf_int[8] = tr.basis.rows[2][0];
						pf_int[9] = tr.basis.rows[2][1];
						pf_int[10] = tr.basis.rows[2][2];
						pf_int[3] = tr.origin.x;
						pf_int[7] = tr.origin.y;
						pf_int[11] = tr.origin.z;
					}

					pf_prev += std::get<4>(*mmi);
					pf_curr += std::get<4>(*mmi);
					pf_int += std::get<4>(*mmi);

					// Color.
					if (std::get<5>(*mmi) == 4) {
						for (int i = 0; i < 4; i++) {
							pf_int[i] = Math::lerp(pf_prev[i], pf_curr[i], f);
						}

						pf_prev += 4;
						pf_curr += 4;
						pf_int += 4;
					}

					// Custom data.
					if (std::get<6>(*mmi) == 4) {
						for (int i = 0; i < 4; i++) {
							pf_int[i] = Math::lerp(pf_prev[i], pf_curr[i], f);
						}

						pf_prev += 4;
						pf_curr += 4;
						pf_int += 4;
					}
				}

				_multimesh_set_buffer(rid, std::get<14>(*mmi));

				// TODO: Make sure AABBs are constantly up to date through the interpolation?
				// NYI.
			}
		}
	}
}

void Dependency::changed_notify(DependencyChangedNotification p_notification) {
	for (const KeyValue<DependencyTracker *, uint32_t> &E : instances) {
		if (E.key->changed_callback) {
			E.key->changed_callback(p_notification, E.key);
		}
	}
}

void Dependency::deleted_notify(const RID &p_rid) {
	for (const KeyValue<DependencyTracker *, uint32_t> &E : instances) {
		if (E.key->deleted_callback) {
			E.key->deleted_callback(p_rid, E.key);
		}
	}
	for (const KeyValue<DependencyTracker *, uint32_t> &E : instances) {
		E.key->dependencies.erase(this);
	}
	instances.clear();
}

Dependency::~Dependency() {
#ifdef DEBUG_ENABLED
	if (instances.size()) {
		WARN_PRINT("Leaked instance dependency: Bug - did not call instance_notify_deleted when freeing.");
		for (const KeyValue<DependencyTracker *, uint32_t> &E : instances) {
			E.key->dependencies.erase(this);
		}
	}
#endif
}

#include "servers/display/display_server.h"

#ifndef XR_DISABLED
#include "servers/display/display_server.h"
#endif

// #define DEBUG_CULL_TIME
#ifdef DEBUG_CULL_TIME
#endif

#ifdef LIGHT_CULLER_DEBUG_FLASH
#endif
#include "servers/display/display_server.h"

#include "core/version_generated.gen.h"

/* HALTON SEQUENCE */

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
	std::get<0>(*camera) = CAMERA_PERSPECTIVE;
	std::get<1>(*camera) = p_fovy_degrees;
	std::get<2>(*camera) = p_z_near;
	std::get<3>(*camera) = p_z_far;
}

void RendererSceneCull::camera_set_orthogonal(
	RID p_camera, float p_size, float p_z_near, float p_z_far)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	std::get<0>(*camera) = CAMERA_ORTHOGONAL;
	std::get<4>(*camera) = p_size;
	std::get<2>(*camera) = p_z_near;
	std::get<3>(*camera) = p_z_far;
}

void RendererSceneCull::camera_set_frustum(
	RID p_camera, float p_size, Vector2 p_offset, float p_z_near, float p_z_far)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	std::get<0>(*camera) = CAMERA_FRUSTUM;
	std::get<4>(*camera) = p_size;
	std::get<5>(*camera) = p_offset;
	std::get<2>(*camera) = p_z_near;
	std::get<3>(*camera) = p_z_far;
}

void RendererSceneCull::camera_set_transform(RID p_camera, const Transform3D& p_transform)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);

	std::get<11>(*camera) = p_transform.orthonormalized();
}

void RendererSceneCull::camera_set_cull_mask(RID p_camera, uint32_t p_layers)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);

	std::get<6>(*camera) = p_layers;
}

void RendererSceneCull::camera_set_environment(RID p_camera, RID p_env)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	std::get<8>(*camera) = p_env;
}

void RendererSceneCull::camera_set_camera_attributes(RID p_camera, RID p_attributes)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	std::get<9>(*camera) = p_attributes;
}

void RendererSceneCull::camera_set_compositor(RID p_camera, RID p_compositor)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	std::get<10>(*camera) = p_compositor;
}

void RendererSceneCull::camera_set_use_vertical_aspect(RID p_camera, bool p_enable)
{
	Camera* camera = data->camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	std::get<7>(*camera) = p_enable;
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
		std::get<5>(vd) = instance->visibility_range_begin;
		std::get<6>(vd) = instance->visibility_range_end;
		std::get<7>(vd) = instance->visibility_range_begin_margin;
		std::get<8>(vd) = instance->visibility_range_end_margin;
		std::get<2>(vd) = p_fade_mode;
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
		std::get<4>(vd) = p_instance;
		std::get<5>(vd) = p_instance->visibility_range_begin;
		std::get<6>(vd) = p_instance->visibility_range_end;
		std::get<7>(vd) = p_instance->visibility_range_begin_margin;
		std::get<8>(vd) = p_instance->visibility_range_end_margin;
		std::get<3>(vd) = p_instance->transformed_aabb.get_center();
		std::get<1>(vd) = p_instance->array_index;
		std::get<2>(vd) = p_instance->visibility_range_fade_mode;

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
		std::get<3>(p_instance->scenario->instance_visibility[p_instance->visibility_index]) =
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
			std::get<1>(swapped_instance->scenario->instance_visibility[swapped_instance->visibility_index]) =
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
	std::get<3>(data->cull_shadows[p_shadow_index]) = splits;
	std::get<0>(data->cull_shadows[p_shadow_index]) = light->instance;
	std::get<1>(data->cull_shadows[p_shadow_index]) =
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

			std::get<0>(std::get<2>(data->cull_shadows[p_shadow_index])[i]) = Frustum(light_frustum_planes);
			std::get<1>(std::get<2>(data->cull_shadows[p_shadow_index])[i]) = ortho_camera;
			std::get<2>(std::get<2>(data->cull_shadows[p_shadow_index])[i]) = ortho_transform;
			std::get<3>(std::get<2>(data->cull_shadows[p_shadow_index])[i]) = z_max - z_min_cam;
			std::get<4>(std::get<2>(data->cull_shadows[p_shadow_index])[i]) = distances[i + 1];
			std::get<5>(std::get<2>(data->cull_shadows[p_shadow_index])[i]) =
				radius * 2.0 / texture_size;
			std::get<6>(std::get<2>(data->cull_shadows[p_shadow_index])[i]) = (z_max - z_min_cam);
			std::get<7>(std::get<2>(data->cull_shadows[p_shadow_index])[i]) =
				z_max - z_vec.dot(p_cam_transform.origin);
			std::get<8>(std::get<2>(data->cull_shadows[p_shadow_index])[i]) = uv_scale;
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
	float dist = p_camera_pos.distance_to(std::get<3>(r_vis_data));
	const RSE::VisibilityRangeFadeMode& fade_mode = std::get<2>(r_vis_data);

	float begin_offset = -std::get<7>(r_vis_data);
	float end_offset = std::get<8>(r_vis_data);

	if (fade_mode == RSE::VISIBILITY_RANGE_FADE_DISABLED &&
		!(p_viewport_mask & std::get<0>(r_vis_data))) {
		begin_offset = -begin_offset;
		end_offset = -end_offset;
	}

	if (std::get<6>(r_vis_data) > 0.0f && dist > std::get<6>(r_vis_data) + end_offset) {
		std::get<0>(r_vis_data) &= ~p_viewport_mask;
		return -1;
	}
	else if (std::get<5>(r_vis_data) > 0.0f && dist < std::get<5>(r_vis_data) + begin_offset) {
		std::get<0>(r_vis_data) &= ~p_viewport_mask;
		return 1;
	}
	else {
		std::get<0>(r_vis_data) |= p_viewport_mask;
		if (p_fade_check) {
			if (fade_mode != RSE::VISIBILITY_RANGE_FADE_DISABLED) {
				std::get<9>(r_vis_data) = 1.0f;
				if (std::get<6>(r_vis_data) > 0.0f && dist > std::get<6>(r_vis_data) - end_offset) {
					if (fade_mode == RSE::VISIBILITY_RANGE_FADE_DEPENDENCIES) {
						std::get<9>(r_vis_data) =
							MIN(1.0f, (dist - (std::get<6>(r_vis_data) - end_offset)) /
										  (2.0f * std::get<8>(r_vis_data)));
					}
					return 2;
				}
				else if (std::get<5>(r_vis_data) > 0.0f &&
						   dist < std::get<5>(r_vis_data) - begin_offset) {
					if (fade_mode == RSE::VISIBILITY_RANGE_FADE_DEPENDENCIES) {
						std::get<9>(r_vis_data) =
							MIN(1.0f, 1.0 - (dist - (std::get<5>(r_vis_data) + begin_offset)) /
												(2.0f * std::get<7>(r_vis_data)));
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
	if (camera && data->scene_render->is_environment(std::get<8>(*camera))) {
		return std::get<8>(*camera);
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
	if (camera && data->scene_render->is_compositor(std::get<10>(*camera))) {
		return std::get<10>(*camera);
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
						std::get<10>(*cache) != RendererLightStorage::light_has_shadow(instance->base) ||
						std::get<0>(*cache) != RendererLightStorage::light_get_type(instance->base) ||
						std::get<1>(*cache) != instance->transform ||
						std::get<2>(*cache) != RendererLightStorage::light_get_color(instance->base) ||
						std::get<3>(*cache) != RendererLightStorage::light_get_param(
											 instance->base, RSE::LIGHT_PARAM_ENERGY) ||
						std::get<4>(*cache) != RendererLightStorage::light_get_param(
												instance->base, RSE::LIGHT_PARAM_INTENSITY) ||
						std::get<5>(*cache) != RendererLightStorage::light_get_param(instance->base,
												  RSE::LIGHT_PARAM_INDIRECT_ENERGY) ||
						std::get<6>(*cache) != RendererLightStorage::light_get_param(
											 instance->base, RSE::LIGHT_PARAM_RANGE) ||
						std::get<7>(*cache) != RendererLightStorage::light_get_param(
												  instance->base, RSE::LIGHT_PARAM_ATTENUATION) ||
						std::get<8>(*cache) != RendererLightStorage::light_get_param(
												 instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE) ||
						std::get<9>(*cache) !=
							RendererLightStorage::light_get_param(
								instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION) ||
						std::get<12>(*cache) !=
							RendererLightStorage::light_area_get_size(instance->base) ||
						std::get<13>(*cache) !=
							RendererLightStorage::light_area_get_normalize_energy(instance->base) ||
						std::get<14>(*cache) !=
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
						std::get<10>(*cache) != RendererLightStorage::light_has_shadow(instance->base) ||
						std::get<0>(*cache) != RendererLightStorage::light_get_type(instance->base) ||
						std::get<1>(*cache) != instance->transform ||
						std::get<2>(*cache) != RendererLightStorage::light_get_color(instance->base) ||
						std::get<3>(*cache) != RendererLightStorage::light_get_param(
											 instance->base, RSE::LIGHT_PARAM_ENERGY) ||
						std::get<4>(*cache) != RendererLightStorage::light_get_param(
												instance->base, RSE::LIGHT_PARAM_INTENSITY) ||
						std::get<5>(*cache) != RendererLightStorage::light_get_param(instance->base,
												  RSE::LIGHT_PARAM_INDIRECT_ENERGY) ||
						std::get<6>(*cache) != RendererLightStorage::light_get_param(
											 instance->base, RSE::LIGHT_PARAM_RANGE) ||
						std::get<7>(*cache) != RendererLightStorage::light_get_param(
												  instance->base, RSE::LIGHT_PARAM_ATTENUATION) ||
						std::get<8>(*cache) != RendererLightStorage::light_get_param(
												 instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE) ||
						std::get<9>(*cache) !=
							RendererLightStorage::light_get_param(
								instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION) ||
						std::get<11>(*cache) !=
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
					std::get<10>(*cache) = RendererLightStorage::light_has_shadow(instance->base);
					std::get<0>(*cache) = RendererLightStorage::light_get_type(instance->base);
					std::get<1>(*cache) = instance->transform;
					std::get<2>(*cache) = RendererLightStorage::light_get_color(instance->base);
					std::get<3>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_ENERGY);
					std::get<4>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_INTENSITY);
					std::get<5>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_INDIRECT_ENERGY);
					std::get<6>(*cache) =
						RendererLightStorage::light_get_param(instance->base, RSE::LIGHT_PARAM_RANGE);
					std::get<7>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_ATTENUATION);
					std::get<8>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE);
					std::get<9>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION);
					std::get<12>(*cache) = RendererLightStorage::light_area_get_size(instance->base);
					std::get<13>(*cache) =
						RendererLightStorage::light_area_get_normalize_energy(instance->base);
					std::get<14>(*cache) =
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
					std::get<10>(*cache) = RendererLightStorage::light_has_shadow(instance->base);
					std::get<0>(*cache) = RendererLightStorage::light_get_type(instance->base);
					std::get<1>(*cache) = instance->transform;
					std::get<2>(*cache) = RendererLightStorage::light_get_color(instance->base);
					std::get<3>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_ENERGY);
					std::get<4>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_INTENSITY);
					std::get<5>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_INDIRECT_ENERGY);
					std::get<6>(*cache) =
						RendererLightStorage::light_get_param(instance->base, RSE::LIGHT_PARAM_RANGE);
					std::get<7>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_ATTENUATION);
					std::get<8>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE);
					std::get<9>(*cache) = RendererLightStorage::light_get_param(
						instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION);
					std::get<11>(*cache) =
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
		Transform3D transform = std::get<11>(*camera);
		Projection projection;
		bool vaspect = std::get<7>(*camera);
		bool is_orthogonal = false;

		switch (std::get<0>(*camera)) {
		case CAMERA_ORTHOGONAL: {
			projection.set_orthogonal(
				std::get<4>(*camera), aspect, std::get<2>(*camera), std::get<3>(*camera), vaspect);
			is_orthogonal = true;
		} break;
		case CAMERA_PERSPECTIVE: {
			projection.set_perspective(
				std::get<1>(*camera), aspect, std::get<2>(*camera), std::get<3>(*camera), vaspect);
		} break;
		case CAMERA_FRUSTUM: {
			projection.set_frustum(std::get<4>(*camera), aspect, std::get<5>(*camera),
				std::get<2>(*camera), std::get<3>(*camera), vaspect);
		} break;
		}

		camera_data.set_camera(transform, projection, is_orthogonal, vaspect, jitter,
			taa_frame_count, std::get<6>(*camera));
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
				v, aspect, std::get<2>(*camera), std::get<3>(*camera));
		}

		if (unlikely(XRServer::is_camera_locked_to_origin())) {
			Transform3D camera_reset = p_xr_interface->get_camera_transform().affine_inverse() *
									   XRServer::get_reference_frame().affine_inverse();
			for (uint32_t v = 0; v < view_count; v++) {
				transforms[v] *= camera_reset;
			}
		}

		if (view_count == 1) {
			camera_data.set_camera(transforms[0], projections[0], false, std::get<7>(*camera),
				jitter, p_jitter_phase_count, std::get<6>(*camera));
		}
		else if (view_count == 2) {
			camera_data.set_multiview_camera(view_count, transforms, projections, false,
				std::get<7>(*camera), std::get<6>(*camera));
		}
#endif
	}

	uint32_t visible_layers = std::get<6>(*camera);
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
				InstanceData& idata = scenario->instance_data[std::get<1>(vd)];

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
		uint32_t cascade_count = std::get<3>(data->cull_shadows[j]);
		for (uint32_t k = 0; k < cascade_count; k++) {
			if (data->max_shadows_used < MAX_UPDATE_SHADOWS) {
				const ShadowCascade& c = std::get<2>(data->cull_shadows[j])[k];
				RendererLightStorage::light_instance_set_shadow_transform(
					std::get<0>(data->cull_shadows[j]), std::get<1>(c), std::get<2>(c),
					std::get<3>(c), std::get<4>(c), k, std::get<5>(c), std::get<6>(c),
					std::get<7>(c), std::get<8>(c));
				data->render_shadow_data[data->max_shadows_used].first.first =
					std::get<0>(data->cull_shadows[j]);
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
					data->scene_cull_result.lights.push_back(idata.instance);
					data->scene_cull_result.light_instances.push_back(
						RID::from_uint64(idata.instance_data_rid));
					if (p_shadow_atlas.is_valid() &&
						RendererLightStorage::light_has_shadow(idata.base_rid)) {
						RendererLightStorage::light_instance_mark_visible(
							RID::from_uint64(idata.instance_data_rid));
					}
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
							fade = std::get<9>(scenario->instance_visibility[parent_idx]);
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
				uint32_t cascade_count = std::get<3>(data->cull_shadows[j]);
				uint32_t caster_mask = std::get<1>(data->cull_shadows[j]);
				for (uint32_t k = 0; k < cascade_count; k++) {
					if (data->light_culler &&
						!data->light_culler->cull_directional_light(
							scenario->instance_aabbs[i], j, k)) {
						continue;
					}
					const Frustum& shadow_frustum =
						std::get<0>(std::get<2>(data->cull_shadows[j])[k]);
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
	std::get<0>(data->sdfgi_update_data) = false;
	std::get<4>(data->sdfgi_update_data) = &directional_lights;
	std::get<5>(data->sdfgi_update_data) = scenario->dynamic_lights.ptr();
	std::get<6>(data->sdfgi_update_data) = scenario->dynamic_lights.size();

	for (int i = 0; i < directional_lights.size(); i++) {
		data->scene_cull_result.light_instances.push_back(directional_lights[i]);
	}

	RID camera_attributes =
		std::get<9>(*camera).is_valid() ? std::get<9>(*camera) : scenario->camera_attributes;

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
			float shadow_far = camera_projection.is_orthogonal() ? camera_far : MIN(lsource.range, camera_far);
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

#include "servers/display/display_server.h"

void RendererCompositorRD::blit_render_targets_to_screen(DisplayServerEnums::WindowID p_screen,
    const RenderingServerTypes::BlitToScreen* p_render_targets, int p_amount)
{
    Error err = RD::screen_prepare_for_drawing(p_screen);
    if (err != OK) {
        return;
    }

    BlitPipelines blit_pipelines =
        _get_blit_pipelines_for_format(RD::screen_get_framebuffer_format(p_screen));

    RD::DrawListID draw_list = RD::draw_list_begin_for_screen(p_screen);
	// magneta overlay
    // RD::DrawListID draw_list = RD::draw_list_begin_for_screen(p_screen, Color(1, 0, 1, 1));
    ERR_FAIL_COND(draw_list == RDC::INVALID_ID);

    const RDC::ColorSpace color_space = RD::screen_get_color_space(p_screen);
    const float reference_luminance =
        RD::get_context_driver()->window_get_hdr_output_reference_luminance(p_screen);
    const float linear_luminance_scale =
        RD::get_context_driver()->window_get_hdr_output_linear_luminance_scale(p_screen);
    const float output_max_value =
        RD::get_context_driver()->window_get_output_max_linear_value(p_screen);
    const float reference_multiplier =
        _compute_reference_multiplier(color_space, reference_luminance, linear_luminance_scale);

    for (int i = 0; i < p_amount; i++) {
        RID rd_texture = RendererRD::TextureStorage::render_target_get_rd_texture(
            std::get<0>(p_render_targets[i]));
        ERR_CONTINUE(rd_texture.is_null());

        RDC::TextureFormat tex_format = RD::texture_get_format(rd_texture);
        int tex_w = tex_format.width;
        int tex_h = tex_format.height;
		static uint64_t blit_dbg = 0;
        if (tex_w <= 0 || tex_h <= 0) {
            continue;
        }

        BlitMode mode = std::get<5>(p_render_targets[i])
                            ? BLIT_MODE_LENS
                            : (std::get<3>(p_render_targets[i]) ? BLIT_MODE_USE_LAYER
                                                                        : BLIT_MODE_NORMAL);

        HashMap<RID, RID>::Iterator it = render_target_descriptors.find(rd_texture);
        RID uniform_set;

        if (it && !RD::uniform_set_is_valid(it->value)) {
            render_target_descriptors.remove(it);
            it = HashMap<RID, RID>::Iterator();
        }

        if (!it) {
            for (HashMap<RID, RID>::Iterator E = render_target_descriptors.begin(); E;) {
                HashMap<RID, RID>::Iterator next = E;
                ++next;
                if (!RD::uniform_set_is_valid(E->value)) {
                    render_target_descriptors.remove(E);
                }
                E = next;
            }

            Vector<RD::Uniform> uniforms;
            RD::Uniform u;
            u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
            u.binding = 0;
            u.append_id(blit->sampler);
            u.append_id(rd_texture);
            uniforms.push_back(u);

            uniform_set = RD::uniform_set_create(
                uniforms, blit->shader.version_get_shader(blit->shader_version, 0), 0);
            ERR_CONTINUE(uniform_set.is_null());

            render_target_descriptors.insert(rd_texture, uniform_set);
        }
        else {
            uniform_set = it->value;
        }

        Size2 screen_size(RD::screen_get_width(p_screen), RD::screen_get_height(p_screen));
        if (screen_size.width <= 0.0f || screen_size.height <= 0.0f) {
            continue;
        }

        Rect2 dst_rect = Rect2((float)std::get<2>(p_render_targets[i]).position.x,
            (float)std::get<2>(p_render_targets[i]).position.y,
            (float)std::get<2>(p_render_targets[i]).size.width,
            (float)std::get<2>(p_render_targets[i]).size.height);

        if (dst_rect.size.width <= 0.0f || dst_rect.size.height <= 0.0f ||
            dst_rect.position.x > 32768.0f || dst_rect.position.x < -32768.0f ||
            dst_rect.size.width > 32768.0f || dst_rect.size.height > 32768.0f) {
            dst_rect = Rect2(Point2(), screen_size);
        }

        Rect2 src_rect = Rect2((float)std::get<1>(p_render_targets[i]).position.x,
            (float)std::get<1>(p_render_targets[i]).position.y,
            (float)std::get<1>(p_render_targets[i]).size.width,
            (float)std::get<1>(p_render_targets[i]).size.height);

        if (src_rect.size.width <= 0.0f || src_rect.size.height <= 0.0f ||
            src_rect.position.x > 32768.0f || src_rect.position.x < -32768.0f ||
            src_rect.size.width > 32768.0f || src_rect.size.height > 32768.0f) {
            src_rect = Rect2(0.0f, 0.0f, (float)tex_w, (float)tex_h);
        }

        RD::draw_list_bind_render_pipeline(draw_list, blit_pipelines[mode]);
        RD::draw_list_bind_index_array(draw_list, blit->array);
        RD::draw_list_bind_uniform_set(draw_list, uniform_set, 0);

        const int screen_rotation_degrees = -RD::screen_get_pre_rotation_degrees(p_screen);
        float screen_rotation = Math::deg_to_rad((float)screen_rotation_degrees);

        blit->push_constant.rotation_cos = Math::cos(screen_rotation);
        blit->push_constant.rotation_sin = Math::sin(screen_rotation);
        if (screen_rotation_degrees % 180 != 0) {
            SWAP(screen_size.width, screen_size.height);
        }

        blit->push_constant.src_rect[0] = src_rect.position.x / tex_w;
        blit->push_constant.src_rect[1] = src_rect.position.y / tex_h;
        blit->push_constant.src_rect[2] = src_rect.size.width / tex_w;
        blit->push_constant.src_rect[3] = src_rect.size.height / tex_h;

        blit->push_constant.dst_rect[0] = dst_rect.position.x / screen_size.width;
        blit->push_constant.dst_rect[1] = dst_rect.position.y / screen_size.height;
        blit->push_constant.dst_rect[2] = dst_rect.size.width / screen_size.width;
        blit->push_constant.dst_rect[3] = dst_rect.size.height / screen_size.height;

        blit->push_constant.layer = std::get<4>(p_render_targets[i]);
        blit->push_constant.eye_center[0] = std::get<6>(p_render_targets[i]).x;
        blit->push_constant.eye_center[1] = std::get<6>(p_render_targets[i]).y;
        blit->push_constant.k1 = std::get<7>(p_render_targets[i]);
        blit->push_constant.k2 = std::get<8>(p_render_targets[i]);
        blit->push_constant.upscale = std::get<9>(p_render_targets[i]);
        blit->push_constant.aspect_ratio = std::get<10>(p_render_targets[i]);
        blit->push_constant.source_is_srgb =
            !RendererRD::TextureStorage::render_target_is_using_hdr(std::get<0>(p_render_targets[i]));
        blit->push_constant.use_debanding =
            RendererRD::TextureStorage::render_target_is_using_debanding(std::get<0>(p_render_targets[i]));
        blit->push_constant.target_color_space = color_space;
        blit->push_constant.reference_multiplier = reference_multiplier;
        blit->push_constant.output_max_value = output_max_value;

        RD::draw_list_set_push_constant(draw_list, &blit->push_constant, sizeof(BlitPushConstant));
        RD::draw_list_draw(draw_list, true);
    }

    RD::draw_list_end();
}

void RendererCompositorRD::begin_frame(double frame_step)
{
	frame++;
	delta = frame_step;
	time += frame_step;

	double time_roll_over = GLOBAL_GET_CACHED(double, "rendering/limits/time/time_rollover_secs");
	if (time_roll_over <= 0.0) {
		time_roll_over = 3600.0;
	}
	time = Math::fmod(time, time_roll_over);

	if (RendererCanvasRender::set_time) {
		RendererCanvasRender::set_time(time);
	}
	RendererSceneRenderRD::set_time(time, frame_step);
}

void RendererCompositorRD::end_frame(bool p_present) { RD::swap_buffers(p_present); }

static RendererSceneRender* rd_scene_render_bridge = nullptr;

void RendererCompositorRD::initialize()
{
	if (blit) {
		return;
	}

	UniformSetCacheRD::initialize();
	FramebufferCacheRD::initialize();

	RendererRD::TextureStorage::initialize();
	RendererRD::MaterialStorage::initialize();
	RendererRD::MeshStorage::initialize();
	RendererRD::LightStorage::initialize();
	RendererRD::Fog::initialize();
	RendererCanvasRenderRD::initialize();
	RendererRD::TextureStorage::_tex_blit_shader_initialize();
	RendererSceneRenderRD::initialize();
	RendererSceneRenderImplementation::RenderForwardClustered::initialize();
	if (!rd_scene_render_bridge) {
		rd_scene_render_bridge = memnew(RendererSceneRender);
	}
	if (RendererSceneCull::is_initialized()) {
		RendererSceneCull::set_scene_render(rd_scene_render_bridge);
	}
	bind_canvas_render();
	bind_mesh_storage();

	{
		blit = memnew(Blit);
		Vector<String> blit_modes;
		blit_modes.push_back("\n");
		blit_modes.push_back("\n#define USE_LAYER\n");
		blit_modes.push_back("\n#define USE_LAYER\n#define APPLY_LENS_DISTORTION\n");
		blit_modes.push_back("\n");

		blit->shader.initialize(blit_modes);
		blit->shader_version = blit->shader.version_create();
		RID s_rid = blit->shader.version_get_shader(blit->shader_version, 0);
		(void)s_rid;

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
		blit->index_buffer = RD::index_buffer_create(6, RDC::INDEX_BUFFER_FORMAT_UINT16, pv);
		blit->array = RD::index_array_create(blit->index_buffer, 0, 6);
		blit->sampler = RD::sampler_create(RDC::SamplerState());
	}
}

void RendererCompositorRD::finalize()
{
	static bool finalized = false;
	if (finalized) {
		return;
	}
	finalized = true;

	RendererRD::TextureStorage::_tex_blit_shader_free();
	RendererCanvasRenderRD::finalize();
	if (RendererSceneCull::is_initialized() && RendererSceneCull::get_scene_render() == rd_scene_render_bridge) {
		RendererSceneCull::set_scene_render(nullptr);
	}
	if (rd_scene_render_bridge) {
		memdelete(rd_scene_render_bridge);
		rd_scene_render_bridge = nullptr;
	}
	RendererSceneRenderImplementation::RenderForwardClustered::finalize();
	RendererSceneRenderRD::finalize();
	RendererRD::Fog::finalize();
	RendererRD::GI::finalize();
	RendererRD::ParticlesStorage::finalize();
	RendererRD::LightStorage::finalize();
	RendererRD::MeshStorage::finalize();
	RendererRD::MaterialStorage::finalize();
	RendererRD::TextureStorage::finalize();

	render_target_descriptors.clear();

	if (blit) {
		blit->shader.version_free(blit->shader_version);
		RD::free_rid(blit->index_buffer);
		RD::free_rid(blit->sampler);

		memdelete(blit);
		blit = nullptr;
	}

	FramebufferCacheRD::finalize();
	UniformSetCacheRD::finalize();
}

float RendererCompositorRD::_compute_reference_multiplier(RDC::ColorSpace p_color_space,
	const float p_reference_luminance, const float p_linear_luminance_scale)
{
	switch (p_color_space) {
	case RDC::COLOR_SPACE_REC709_LINEAR:
		return p_reference_luminance / p_linear_luminance_scale;
	default:
		return 1.0f;
	}
}

void RendererCompositorRD::set_boot_image_with_stretch(const Ref<Image>& p_image,
	const Color& p_color, RSE::SplashStretchMode p_stretch_mode, bool p_use_filter)
{
	if (p_image.is_null() || p_image->is_empty()) {
		return;
	}

	Error err = RD::screen_prepare_for_drawing(DisplayServerEnums::MAIN_WINDOW_ID);
	if (err != OK) {
		return;
	}

	BlitPipelines blit_pipelines = _get_blit_pipelines_for_format(
		RD::screen_get_framebuffer_format(DisplayServerEnums::MAIN_WINDOW_ID));

	RID texture = RendererRD::TextureStorage::texture_allocate();
	RendererRD::TextureStorage::texture_2d_initialize(texture, p_image);
	RID rd_texture = RendererRD::TextureStorage::texture_get_rd_texture(texture, false);

	RDC::SamplerState sampler_state;
	sampler_state.min_filter =
		p_use_filter ? RDC::SAMPLER_FILTER_LINEAR : RDC::SAMPLER_FILTER_NEAREST;
	sampler_state.mag_filter =
		p_use_filter ? RDC::SAMPLER_FILTER_LINEAR : RDC::SAMPLER_FILTER_NEAREST;
	sampler_state.max_lod = 0;
	RID sampler = RD::sampler_create(sampler_state);

	RID uset;
	{
		Vector<RD::Uniform> uniforms;
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
		u.binding = 0;
		u.append_id(sampler);
		u.append_id(rd_texture);
		uniforms.push_back(u);
		uset = RD::uniform_set_create(
			uniforms, blit->shader.version_get_shader(blit->shader_version, BLIT_MODE_NORMAL), 0);
	}

	Size2 window_size = DisplayServer::window_get_size();

	Rect2 screenrect = RenderingServerTypes::get_splash_stretched_screen_rect(
		p_image->get_size(), window_size, p_stretch_mode);
	screenrect.position /= window_size;
	screenrect.size /= window_size;

	const RDC::ColorSpace color_space =
		RD::screen_get_color_space(DisplayServerEnums::MAIN_WINDOW_ID);
	const float reference_luminance =
		RD::get_context_driver()->window_get_hdr_output_reference_luminance(
			DisplayServerEnums::MAIN_WINDOW_ID);
	const float linear_luminance_scale =
		RD::get_context_driver()->window_get_hdr_output_linear_luminance_scale(
			DisplayServerEnums::MAIN_WINDOW_ID);
	const float output_max_value = RD::get_context_driver()->window_get_output_max_linear_value(
		DisplayServerEnums::MAIN_WINDOW_ID);
	const float reference_multiplier =
		_compute_reference_multiplier(color_space, reference_luminance, linear_luminance_scale);

	Color clear_color = p_color;
	if (color_space != RDC::COLOR_SPACE_REC709_NONLINEAR_SRGB) {
		clear_color = p_color.srgb_to_linear();

		clear_color.r *= reference_multiplier;
		clear_color.g *= reference_multiplier;
		clear_color.b *= reference_multiplier;
	}

	RD::DrawListID draw_list =
		RD::draw_list_begin_for_screen(DisplayServerEnums::MAIN_WINDOW_ID, clear_color);

	RD::draw_list_bind_render_pipeline(draw_list, blit_pipelines[BLIT_MODE_NORMAL_ALPHA]);
	RD::draw_list_bind_index_array(draw_list, blit->array);
	RD::draw_list_bind_uniform_set(draw_list, uset, 0);

	const int screen_rotation_degrees =
		-RD::screen_get_pre_rotation_degrees(DisplayServerEnums::MAIN_WINDOW_ID);
	float screen_rotation = Math::deg_to_rad((float)screen_rotation_degrees);
	blit->push_constant.rotation_cos = Math::cos(screen_rotation);
	blit->push_constant.rotation_sin = Math::sin(screen_rotation);
	blit->push_constant.src_rect[0] = 0.0;
	blit->push_constant.src_rect[1] = 0.0;
	blit->push_constant.src_rect[2] = 1.0;
	blit->push_constant.src_rect[3] = 1.0;
	blit->push_constant.dst_rect[0] = screenrect.position.x;
	blit->push_constant.dst_rect[1] = screenrect.position.y;
	blit->push_constant.dst_rect[2] = screenrect.size.width;
	blit->push_constant.dst_rect[3] = screenrect.size.height;
	blit->push_constant.layer = 0;
	blit->push_constant.eye_center[0] = 0;
	blit->push_constant.eye_center[1] = 0;
	blit->push_constant.k1 = 0;
	blit->push_constant.k2 = 0;
	blit->push_constant.upscale = 1.0;
	blit->push_constant.aspect_ratio = 1.0;
	blit->push_constant.source_is_srgb = true;
	blit->push_constant.use_debanding = false;
	blit->push_constant.target_color_space = color_space;
	blit->push_constant.reference_multiplier = reference_multiplier;
	blit->push_constant.output_max_value = output_max_value;

	RD::draw_list_set_push_constant(draw_list, &blit->push_constant, sizeof(BlitPushConstant));
	RD::draw_list_draw(draw_list, true);

	RD::draw_list_end();

	RD::swap_buffers(true);

	RendererRD::TextureStorage::texture_free(texture);
	RD::free_rid(sampler);
}

void RendererCompositorRD::bind_canvas_render()
{
	RendererCanvasRender::canvas_render_items = &RendererCanvasRenderRD::canvas_render_items;
	RendererCanvasRender::set_time = &RendererCanvasRenderRD::set_time;
	RendererCanvasRender::request_polygon = &RendererCanvasRenderRD::request_polygon;
	RendererCanvasRender::free_polygon = &RendererCanvasRenderRD::free_polygon;
	RendererCanvasRender::light_create = &RendererCanvasRenderRD::light_create;
	RendererCanvasRender::light_set_texture = &RendererCanvasRenderRD::light_set_texture;
	RendererCanvasRender::light_set_use_shadow = &RendererCanvasRenderRD::light_set_use_shadow;
	RendererCanvasRender::light_update_shadow = &RendererCanvasRenderRD::light_update_shadow;
	RendererCanvasRender::light_update_directional_shadow =
		&RendererCanvasRenderRD::light_update_directional_shadow;
	RendererCanvasRender::render_sdf = &RendererCanvasRenderRD::render_sdf;
	RendererCanvasRender::occluder_polygon_create =
		&RendererCanvasRenderRD::occluder_polygon_create;
	RendererCanvasRender::occluder_polygon_set_shape =
		&RendererCanvasRenderRD::occluder_polygon_set_shape;
	RendererCanvasRender::occluder_polygon_set_cull_mode =
		&RendererCanvasRenderRD::occluder_polygon_set_cull_mode;
	RendererCanvasRender::set_shadow_texture_size =
		&RendererCanvasRenderRD::set_shadow_texture_size;
	RendererCanvasRender::free = &RendererCanvasRenderRD::free;
	RendererCanvasRender::update = &RendererCanvasRenderRD::update;
	RendererCanvasRender::set_debug_redraw = &RendererCanvasRenderRD::set_debug_redraw;
	RendererCanvasRender::get_pipeline_compilations =
		&RendererCanvasRenderRD::get_pipeline_compilations;
}

void RendererCompositorRD::bind_mesh_storage()
{
	RendererMeshStorage::mesh_allocate = &RendererRD::MeshStorage::mesh_allocate;
	RendererMeshStorage::mesh_initialize = &RendererRD::MeshStorage::mesh_initialize;
	RendererMeshStorage::mesh_free = &RendererRD::MeshStorage::mesh_free;
	RendererMeshStorage::mesh_set_blend_shape_count =
		&RendererRD::MeshStorage::mesh_set_blend_shape_count;
	RendererMeshStorage::mesh_needs_instance = &RendererRD::MeshStorage::mesh_needs_instance;
	RendererMeshStorage::mesh_add_surface = &RendererRD::MeshStorage::mesh_add_surface;
	RendererMeshStorage::mesh_get_blend_shape_count =
		&RendererRD::MeshStorage::mesh_get_blend_shape_count;
	RendererMeshStorage::mesh_set_blend_shape_mode =
		&RendererRD::MeshStorage::mesh_set_blend_shape_mode;
	RendererMeshStorage::mesh_get_blend_shape_mode =
		&RendererRD::MeshStorage::mesh_get_blend_shape_mode;
	RendererMeshStorage::mesh_surface_update_vertex_region =
		&RendererRD::MeshStorage::mesh_surface_update_vertex_region;
	RendererMeshStorage::mesh_surface_update_attribute_region =
		&RendererRD::MeshStorage::mesh_surface_update_attribute_region;
	RendererMeshStorage::mesh_surface_update_skin_region =
		&RendererRD::MeshStorage::mesh_surface_update_skin_region;
	RendererMeshStorage::mesh_surface_update_index_region =
		&RendererRD::MeshStorage::mesh_surface_update_index_region;
	RendererMeshStorage::mesh_surface_set_material =
		&RendererRD::MeshStorage::mesh_surface_set_material;
	RendererMeshStorage::mesh_surface_get_material =
		&RendererRD::MeshStorage::mesh_surface_get_material;
	RendererMeshStorage::mesh_get_surface = [](RID p_mesh, int p_surface) {
		return RendererRD::MeshStorage::mesh_get_surface(p_mesh, p_surface);
	};
	RendererMeshStorage::mesh_surface_get_vertex_buffer_rd_rid =
		&RendererRD::MeshStorage::mesh_surface_get_vertex_buffer_rd_rid;
	RendererMeshStorage::mesh_surface_get_attribute_buffer_rd_rid =
		&RendererRD::MeshStorage::mesh_surface_get_attribute_buffer_rd_rid;
	RendererMeshStorage::mesh_surface_get_skin_buffer_rd_rid =
		&RendererRD::MeshStorage::mesh_surface_get_skin_buffer_rd_rid;
	RendererMeshStorage::mesh_surface_get_index_buffer_rd_rid =
		&RendererRD::MeshStorage::mesh_surface_get_index_buffer_rd_rid;
	RendererMeshStorage::mesh_get_surface_count = &RendererRD::MeshStorage::mesh_get_surface_count;
	RendererMeshStorage::mesh_set_custom_aabb = &RendererRD::MeshStorage::mesh_set_custom_aabb;
	RendererMeshStorage::mesh_get_custom_aabb = &RendererRD::MeshStorage::mesh_get_custom_aabb;
	RendererMeshStorage::mesh_get_aabb = &RendererRD::MeshStorage::mesh_get_aabb;
	RendererMeshStorage::mesh_set_path = &RendererRD::MeshStorage::mesh_set_path;
	RendererMeshStorage::mesh_get_path = &RendererRD::MeshStorage::mesh_get_path;
	RendererMeshStorage::mesh_set_shadow_mesh = &RendererRD::MeshStorage::mesh_set_shadow_mesh;
	RendererMeshStorage::mesh_clear = &RendererRD::MeshStorage::mesh_clear;
	RendererMeshStorage::mesh_surface_remove = &RendererRD::MeshStorage::mesh_surface_remove;
	RendererMeshStorage::mesh_debug_usage = &RendererRD::MeshStorage::mesh_debug_usage;

	RendererMeshStorage::mesh_instance_create = &RendererRD::MeshStorage::mesh_instance_create;
	RendererMeshStorage::mesh_instance_free = &RendererRD::MeshStorage::mesh_instance_free;
	RendererMeshStorage::mesh_instance_set_skeleton =
		&RendererRD::MeshStorage::mesh_instance_set_skeleton;
	RendererMeshStorage::mesh_instance_set_blend_shape_weight =
		&RendererRD::MeshStorage::mesh_instance_set_blend_shape_weight;
	RendererMeshStorage::mesh_instance_check_for_update =
		&RendererRD::MeshStorage::mesh_instance_check_for_update;
	RendererMeshStorage::mesh_instance_set_canvas_item_transform =
		&RendererRD::MeshStorage::mesh_instance_set_canvas_item_transform;
	RendererMeshStorage::update_mesh_instances = &RendererRD::MeshStorage::update_mesh_instances;

	RendererMeshStorage::_multimesh_allocate = &RendererRD::MeshStorage::_multimesh_allocate;
	RendererMeshStorage::_multimesh_initialize = &RendererRD::MeshStorage::_multimesh_initialize;
	RendererMeshStorage::_multimesh_free = &RendererRD::MeshStorage::_multimesh_free;
	RendererMeshStorage::_multimesh_allocate_data =
		&RendererRD::MeshStorage::_multimesh_allocate_data;
	RendererMeshStorage::_multimesh_get_instance_count =
		&RendererRD::MeshStorage::_multimesh_get_instance_count;
	RendererMeshStorage::_multimesh_set_mesh = &RendererRD::MeshStorage::_multimesh_set_mesh;
	RendererMeshStorage::_multimesh_instance_set_transform =
		&RendererRD::MeshStorage::_multimesh_instance_set_transform;
	RendererMeshStorage::_multimesh_instance_set_transform_2d =
		&RendererRD::MeshStorage::_multimesh_instance_set_transform_2d;
	RendererMeshStorage::_multimesh_instance_set_color =
		&RendererRD::MeshStorage::_multimesh_instance_set_color;
	RendererMeshStorage::_multimesh_instance_set_custom_data =
		&RendererRD::MeshStorage::_multimesh_instance_set_custom_data;
	RendererMeshStorage::_multimesh_set_custom_aabb =
		&RendererRD::MeshStorage::_multimesh_set_custom_aabb;
	RendererMeshStorage::_multimesh_get_custom_aabb =
		&RendererRD::MeshStorage::_multimesh_get_custom_aabb;
	RendererMeshStorage::_multimesh_get_mesh = &RendererRD::MeshStorage::_multimesh_get_mesh;
	RendererMeshStorage::_multimesh_instance_get_transform =
		&RendererRD::MeshStorage::_multimesh_instance_get_transform;
	RendererMeshStorage::_multimesh_instance_get_transform_2d =
		&RendererRD::MeshStorage::_multimesh_instance_get_transform_2d;
	RendererMeshStorage::_multimesh_instance_get_color =
		&RendererRD::MeshStorage::_multimesh_instance_get_color;
	RendererMeshStorage::_multimesh_instance_get_custom_data =
		&RendererRD::MeshStorage::_multimesh_instance_get_custom_data;
	RendererMeshStorage::_multimesh_set_buffer = &RendererRD::MeshStorage::_multimesh_set_buffer;
	RendererMeshStorage::_multimesh_get_command_buffer_rd_rid =
		&RendererRD::MeshStorage::_multimesh_get_command_buffer_rd_rid;
	RendererMeshStorage::_multimesh_get_buffer_rd_rid =
		&RendererRD::MeshStorage::_multimesh_get_buffer_rd_rid;
	RendererMeshStorage::_multimesh_get_buffer = &RendererRD::MeshStorage::_multimesh_get_buffer;
	RendererMeshStorage::_multimesh_set_visible_instances =
		&RendererRD::MeshStorage::_multimesh_set_visible_instances;
	RendererMeshStorage::_multimesh_get_visible_instances =
		&RendererRD::MeshStorage::_multimesh_get_visible_instances;
	RendererMeshStorage::_multimesh_get_aabb = &RendererRD::MeshStorage::_multimesh_get_aabb;
	RendererMeshStorage::_multimesh_get_interpolator =
		&RendererRD::MeshStorage::_multimesh_get_interpolator;

	RendererMeshStorage::skeleton_allocate = &RendererRD::MeshStorage::skeleton_allocate;
	RendererMeshStorage::skeleton_initialize = &RendererRD::MeshStorage::skeleton_initialize;
	RendererMeshStorage::skeleton_free = &RendererRD::MeshStorage::skeleton_free;
	RendererMeshStorage::skeleton_allocate_data = &RendererRD::MeshStorage::skeleton_allocate_data;
	RendererMeshStorage::skeleton_set_base_transform_2d =
		&RendererRD::MeshStorage::skeleton_set_base_transform_2d;
	RendererMeshStorage::skeleton_get_bone_count =
		&RendererRD::MeshStorage::skeleton_get_bone_count;
	RendererMeshStorage::skeleton_bone_set_transform =
		&RendererRD::MeshStorage::skeleton_bone_set_transform;
	RendererMeshStorage::skeleton_bone_get_transform =
		&RendererRD::MeshStorage::skeleton_bone_get_transform;
	RendererMeshStorage::skeleton_bone_set_transform_2d =
		&RendererRD::MeshStorage::skeleton_bone_set_transform_2d;
	RendererMeshStorage::skeleton_bone_get_transform_2d =
		&RendererRD::MeshStorage::skeleton_bone_get_transform_2d;
	RendererMeshStorage::skeleton_update_dependency =
		&RendererRD::MeshStorage::skeleton_update_dependency;
}

RendererCompositorRD::BlitPipelines RendererCompositorRD::_get_blit_pipelines_for_format(
	RenderingDevice::FramebufferFormatID format)
{
	HashMap<RenderingDevice::FramebufferFormatID, BlitPipelines>::Iterator it =
		blit->pipelines_by_format.find(format);
	if (it != blit->pipelines_by_format.end()) {
		return it->value;
	}

	BlitPipelines pipelines;
	for (int i = 0; i < BLIT_MODE_MAX; i++) {
		pipelines[i] = RD::render_pipeline_create(
			blit->shader.version_get_shader(blit->shader_version, i), format, RDC::INVALID_ID,
			RDC::RENDER_PRIMITIVE_TRIANGLES, RDC::PipelineRasterizationState(),
			RDC::PipelineMultisampleState(), RDC::PipelineDepthStencilState(),
			i == BLIT_MODE_NORMAL_ALPHA ? RDC::PipelineColorBlendState::create_blend()
										: RDC::PipelineColorBlendState::create_disabled(),
			0);
	}
	blit->pipelines_by_format.insert(format, pipelines);
	return pipelines;
}

#include "servers/display/display_server.h"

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

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void RendererCanvasRenderRD::_update_transform_2d_to_mat4(
	const Transform2D& p_transform, float* p_mat4)
{
	p_mat4[0] = p_transform.columns[0][0];
	p_mat4[1] = p_transform.columns[0][1];
	p_mat4[2] = 0;
	p_mat4[3] = 0;
	p_mat4[4] = p_transform.columns[1][0];
	p_mat4[5] = p_transform.columns[1][1];
	p_mat4[6] = 0;
	p_mat4[7] = 0;
	p_mat4[8] = 0;
	p_mat4[9] = 0;
	p_mat4[10] = 1;
	p_mat4[11] = 0;
	p_mat4[12] = p_transform.columns[2][0];
	p_mat4[13] = p_transform.columns[2][1];
	p_mat4[14] = 0;
	p_mat4[15] = 1;
}

void RendererCanvasRenderRD::_update_transform_2d_to_mat2x4(
	const Transform2D& p_transform, float* p_mat2x4)
{
	p_mat2x4[0] = p_transform.columns[0][0];
	p_mat2x4[1] = p_transform.columns[1][0];
	p_mat2x4[2] = 0;
	p_mat2x4[3] = p_transform.columns[2][0];

	p_mat2x4[4] = p_transform.columns[0][1];
	p_mat2x4[5] = p_transform.columns[1][1];
	p_mat2x4[6] = 0;
	p_mat2x4[7] = p_transform.columns[2][1];
}

void RendererCanvasRenderRD::_update_transform_2d_to_mat2x3(
	const Transform2D& p_transform, float* p_mat2x3)
{
	p_mat2x3[0] = p_transform.columns[0][0];
	p_mat2x3[1] = p_transform.columns[0][1];
	p_mat2x3[2] = p_transform.columns[1][0];
	p_mat2x3[3] = p_transform.columns[1][1];
	p_mat2x3[4] = p_transform.columns[2][0];
	p_mat2x3[5] = p_transform.columns[2][1];
}

void RendererCanvasRenderRD::_update_transform_to_mat4(
	const Transform3D& p_transform, float* p_mat4)
{
	p_mat4[0] = p_transform.basis.rows[0][0];
	p_mat4[1] = p_transform.basis.rows[1][0];
	p_mat4[2] = p_transform.basis.rows[2][0];
	p_mat4[3] = 0;
	p_mat4[4] = p_transform.basis.rows[0][1];
	p_mat4[5] = p_transform.basis.rows[1][1];
	p_mat4[6] = p_transform.basis.rows[2][1];
	p_mat4[7] = 0;
	p_mat4[8] = p_transform.basis.rows[0][2];
	p_mat4[9] = p_transform.basis.rows[1][2];
	p_mat4[10] = p_transform.basis.rows[2][2];
	p_mat4[11] = 0;
	p_mat4[12] = p_transform.origin.x;
	p_mat4[13] = p_transform.origin.y;
	p_mat4[14] = p_transform.origin.z;
	p_mat4[15] = 1;
}

PolygonID RendererCanvasRenderRD::request_polygon(
	const Vector<int>& p_indices, const Vector<Point2>& p_points, const Vector<Color>& p_colors,
	const Vector<Point2>& p_uvs, const Vector<int>& p_bones, const Vector<float>& p_weights,
	int p_count)
{
	// Care must be taken to generate array formats
	// in ways where they could be reused, so we will
	// put single-occurring elements first, and repeated
	// elements later. This way the generated formats are
	// the same no matter the length of the arrays.
	// This dramatically reduces the amount of pipeline objects
	// that need to be created for these formats.

	uint32_t vertex_count = p_points.size();
	uint32_t stride = 2; // vertices always repeat
	if ((uint32_t)p_colors.size() == vertex_count || p_colors.size() == 1) {
		stride += 4;
	}
	if ((uint32_t)p_uvs.size() == vertex_count) {
		stride += 2;
	}
	if ((uint32_t)p_bones.size() == vertex_count * 4 &&
		(uint32_t)p_weights.size() == vertex_count * 4) {
		stride += 4;
	}

	uint32_t buffer_size = stride * p_points.size();

	Vector<uint8_t> polygon_buffer;
	polygon_buffer.resize(buffer_size * sizeof(float));
	Vector<RDC::VertexAttribute> descriptions;
	descriptions.resize(5);
	Vector<RID> buffers;
	buffers.resize(5);

	{
		uint8_t* r = polygon_buffer.ptrw();
		float* fptr = reinterpret_cast<float*>(r);
		uint32_t* uptr = reinterpret_cast<uint32_t*>(r);
		uint32_t base_offset = 0;
		{ // vertices
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
			vd.offset = base_offset * sizeof(float);
			vd.location = RSE::ARRAY_VERTEX;
			vd.stride = stride * sizeof(float);

			descriptions.write[0] = vd;

			const Vector2* points_ptr = p_points.ptr();

			for (uint32_t i = 0; i < vertex_count; i++) {
				fptr[base_offset + i * stride + 0] = points_ptr[i].x;
				fptr[base_offset + i * stride + 1] = points_ptr[i].y;
			}

			base_offset += 2;
		}

		// colors
		if ((uint32_t)p_colors.size() == vertex_count || p_colors.size() == 1) {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
			vd.offset = base_offset * sizeof(float);
			vd.location = RSE::ARRAY_COLOR;
			vd.stride = stride * sizeof(float);

			descriptions.write[1] = vd;

			if (p_colors.size() == 1) {
				Color color = p_colors[0];
				for (uint32_t i = 0; i < vertex_count; i++) {
					fptr[base_offset + i * stride + 0] = color.r;
					fptr[base_offset + i * stride + 1] = color.g;
					fptr[base_offset + i * stride + 2] = color.b;
					fptr[base_offset + i * stride + 3] = color.a;
				}
			}
			else {
				const Color* color_ptr = p_colors.ptr();

				for (uint32_t i = 0; i < vertex_count; i++) {
					fptr[base_offset + i * stride + 0] = color_ptr[i].r;
					fptr[base_offset + i * stride + 1] = color_ptr[i].g;
					fptr[base_offset + i * stride + 2] = color_ptr[i].b;
					fptr[base_offset + i * stride + 3] = color_ptr[i].a;
				}
			}
			base_offset += 4;
		}
		else {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
			vd.offset = 0;
			vd.location = RSE::ARRAY_COLOR;
			vd.stride = 0;

			descriptions.write[1] = vd;
			buffers.write[1] = RendererRD::MeshStorage::mesh_get_default_rd_buffer(
				RendererRD::MeshStorage::DEFAULT_RD_BUFFER_COLOR);
		}

		// uvs
		if ((uint32_t)p_uvs.size() == vertex_count) {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
			vd.offset = base_offset * sizeof(float);
			vd.location = RSE::ARRAY_TEX_UV;
			vd.stride = stride * sizeof(float);

			descriptions.write[2] = vd;

			const Vector2* uv_ptr = p_uvs.ptr();

			for (uint32_t i = 0; i < vertex_count; i++) {
				fptr[base_offset + i * stride + 0] = uv_ptr[i].x;
				fptr[base_offset + i * stride + 1] = uv_ptr[i].y;
			}
			base_offset += 2;
		}
		else {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
			vd.offset = 0;
			vd.location = RSE::ARRAY_TEX_UV;
			vd.stride = 0;

			descriptions.write[2] = vd;
			buffers.write[2] = RendererRD::MeshStorage::mesh_get_default_rd_buffer(
				RendererRD::MeshStorage::DEFAULT_RD_BUFFER_TEX_UV);
		}

		// bones
		if ((uint32_t)p_indices.size() == vertex_count * 4 &&
			(uint32_t)p_weights.size() == vertex_count * 4) {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R16G16B16A16_UINT;
			vd.offset = base_offset * sizeof(float);
			vd.location = RSE::ARRAY_BONES;
			vd.stride = stride * sizeof(float);

			descriptions.write[3] = vd;

			const int* bone_ptr = p_bones.ptr();

			for (uint32_t i = 0; i < vertex_count; i++) {
				uint16_t* bone16w = (uint16_t*)&uptr[base_offset + i * stride];

				bone16w[0] = bone_ptr[i * 4 + 0];
				bone16w[1] = bone_ptr[i * 4 + 1];
				bone16w[2] = bone_ptr[i * 4 + 2];
				bone16w[3] = bone_ptr[i * 4 + 3];
			}

			base_offset += 2;
		}
		else {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32B32A32_UINT;
			vd.offset = 0;
			vd.location = RSE::ARRAY_BONES;
			vd.stride = 0;

			descriptions.write[3] = vd;
			buffers.write[3] = RendererRD::MeshStorage::mesh_get_default_rd_buffer(
				RendererRD::MeshStorage::DEFAULT_RD_BUFFER_BONES);
		}

		// weights
		if ((uint32_t)p_weights.size() == vertex_count * 4) {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R16G16B16A16_UNORM;
			vd.offset = base_offset * sizeof(float);
			vd.location = RSE::ARRAY_WEIGHTS;
			vd.stride = stride * sizeof(float);

			descriptions.write[4] = vd;

			const float* weight_ptr = p_weights.ptr();

			for (uint32_t i = 0; i < vertex_count; i++) {
				uint16_t* weight16w = (uint16_t*)&uptr[base_offset + i * stride];

				weight16w[0] = CLAMP(weight_ptr[i * 4 + 0] * 65535, 0, 65535);
				weight16w[1] = CLAMP(weight_ptr[i * 4 + 1] * 65535, 0, 65535);
				weight16w[2] = CLAMP(weight_ptr[i * 4 + 2] * 65535, 0, 65535);
				weight16w[3] = CLAMP(weight_ptr[i * 4 + 3] * 65535, 0, 65535);
			}

			base_offset += 2;
		}
		else {
			RDC::VertexAttribute vd;
			vd.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
			vd.offset = 0;
			vd.location = RSE::ARRAY_WEIGHTS;
			vd.stride = 0;

			descriptions.write[4] = vd;
			buffers.write[4] = RendererRD::MeshStorage::mesh_get_default_rd_buffer(
				RendererRD::MeshStorage::DEFAULT_RD_BUFFER_WEIGHTS);
		}

		// check that everything is as it should be
		ERR_FAIL_COND_V(base_offset != stride, 0); // bug
	}

	RD::VertexFormatID vertex_id = RD::vertex_format_create(descriptions);
	ERR_FAIL_COND_V(vertex_id == RDC::INVALID_ID, 0);

	RendererRD::PolygonBuffers pb;
	std::get<1>(pb) = RD::vertex_buffer_create(polygon_buffer.size(), polygon_buffer);
	for (int i = 0; i < descriptions.size(); i++) {
		if (buffers[i] == RID()) { // if put in vertex, use as vertex
			buffers.write[i] = std::get<1>(pb);
		}
	}

	std::get<2>(pb) = RD::vertex_array_create(p_points.size(), vertex_id, buffers);
	std::get<5>(pb) = vertex_count;

	if (p_indices.size()) {
		// create indices, as indices were requested
		Vector<uint8_t> index_buffer;
		index_buffer.resize(p_count * sizeof(int32_t));
		{
			uint8_t* w = index_buffer.ptrw();
			memcpy(w, p_indices.ptr(), sizeof(int32_t) * p_indices.size());
		}
		std::get<3>(pb) =
			RD::index_buffer_create(p_count, RDC::INDEX_BUFFER_FORMAT_UINT32, index_buffer);
		std::get<4>(pb) = RD::index_array_create(std::get<3>(pb), 0, p_count);
		std::get<5>(pb) = p_count;
	}

	std::get<0>(pb) = vertex_id;

	PolygonID id = RendererRD::polygon_buffers.second++;

	RendererRD::polygon_buffers.first[id] = pb;

	return id;
}

void RendererCanvasRenderRD::free_polygon(PolygonID p_polygon)
{
	RendererRD::PolygonBuffers* pb_ptr = RendererRD::polygon_buffers.first.getptr(p_polygon);
	ERR_FAIL_NULL(pb_ptr);

	RendererRD::PolygonBuffers& pb = *pb_ptr;

	if (std::get<4>(pb).is_valid()) {
		RD::free_rid(std::get<4>(pb));
	}
	if (std::get<3>(pb).is_valid()) {
		RD::free_rid(std::get<3>(pb));
	}

	RD::free_rid(std::get<2>(pb));
	RD::free_rid(std::get<1>(pb));

	RendererRD::polygon_buffers.first.erase(p_polygon);
}

static RDC::RenderPrimitive _primitive_type_to_render_primitive(RSE::PrimitiveType p_primitive)
{
	switch (p_primitive) {
	case RSE::PRIMITIVE_POINTS:
		return RDC::RENDER_PRIMITIVE_POINTS;
	case RSE::PRIMITIVE_LINES:
		return RDC::RENDER_PRIMITIVE_LINES;
	case RSE::PRIMITIVE_LINE_STRIP:
		return RDC::RENDER_PRIMITIVE_LINESTRIPS;
	case RSE::PRIMITIVE_TRIANGLES:
		return RDC::RENDER_PRIMITIVE_TRIANGLES;
	case RSE::PRIMITIVE_TRIANGLE_STRIP:
		return RDC::RENDER_PRIMITIVE_TRIANGLE_STRIPS;
	default:
		return RDC::RENDER_PRIMITIVE_MAX;
	}
}

_FORCE_INLINE_ static uint32_t _indices_to_primitives(
	RSE::PrimitiveType p_primitive, uint32_t p_indices)
{
	static const uint32_t divisor[RSE::PRIMITIVE_MAX] = {1, 2, 1, 3, 1};
	static const uint32_t subtractor[RSE::PRIMITIVE_MAX] = {0, 0, 1, 0, 2};
	return (p_indices - subtractor[p_primitive]) / divisor[p_primitive];
}

RID RendererCanvasRenderRD::_create_base_uniform_set(RID p_to_render_target, bool p_backbuffer)
{
	// re create canvas state
	thread_local LocalVector<RD::Uniform> uniforms;
	uniforms.clear();

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		u.binding = 1;
		u.append_id(RendererRD::state.canvas_state_buffer);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		u.binding = 2;
		u.append_id(RendererRD::state.lights_storage_buffer);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 3;
		u.append_id(RendererRD::TextureStorage::decal_atlas_get_texture());
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 4;
		u.append_id(RendererRD::state.shadow_texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		u.binding = 5;
		u.append_id(RendererRD::state.shadow_sampler);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 6;
		RID screen;
		if (p_backbuffer) {
			screen = RendererRD::TextureStorage::render_target_get_rd_texture(p_to_render_target);
		}
		else {
			screen =
				RendererRD::TextureStorage::render_target_get_rd_backbuffer(p_to_render_target);
			if (screen.is_null()) { // unallocated backbuffer
				screen = RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_WHITE);
			}
		}
		u.append_id(screen);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.binding = 7;
		RID sdf = RendererRD::TextureStorage::render_target_get_sdf_texture(p_to_render_target);
		u.append_id(sdf);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		u.binding = 9;
		u.append_id(RendererRD::MaterialStorage::global_shader_uniforms_get_storage_buffer());
		uniforms.push_back(u);
	}

	RendererRD::MaterialStorage::samplers_rd_get_default().append_uniforms(
		uniforms, SAMPLERS_BINDING_FIRST_INDEX);

	RID uniform_set =
		RD::uniform_set_create(uniforms, RendererRD::shader_default_version_rd_shader, BASE_UNIFORM_SET);
	if (p_backbuffer) {
		RendererRD::TextureStorage::render_target_set_backbuffer_uniform_set(
			p_to_render_target, uniform_set);
	}
	else {
		RendererRD::TextureStorage::render_target_set_framebuffer_uniform_set(
			p_to_render_target, uniform_set);
	}

	return uniform_set;
}

void RendererCanvasRenderRD::canvas_render_items(RID p_to_render_target, RCR::Item* p_item_list,
	const Color& p_modulate, Light* p_light_list, Light* p_directional_light_list,
	const Transform2D& p_canvas_transform, RSE::CanvasItemTextureFilter p_default_filter,
	RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
	bool& r_sdf_used, RenderingServerTypes::RenderInfo* r_render_info)
{
	r_sdf_used = false;
	int item_count = 0;

	// setup canvas state uniforms if needed

	Transform2D canvas_transform_inverse = p_canvas_transform.affine_inverse();

	// setup directional lights if exist

	uint32_t light_count = 0;
	uint32_t directional_light_count = 0;
	{
		Light* l = p_directional_light_list;
		uint32_t index = 0;

		while (l) {
			if (index == MAX_LIGHTS_PER_RENDER) {
				l->render_index_cache = -1;
				l = l->next_ptr;
				continue;
			}

			CanvasLight* clight = canvas_light_owner.get_or_null(l->light_internal);
			if (!clight) { // unused or invalid texture
				l->render_index_cache = -1;
				l = l->next_ptr;
				ERR_CONTINUE(!clight);
			}

			Vector2 canvas_light_dir = l->xform_cache.columns[1].normalized();

			RendererRD::state.light_uniforms[index].position[0] = -canvas_light_dir.x;
			RendererRD::state.light_uniforms[index].position[1] = -canvas_light_dir.y;

			_update_transform_2d_to_mat2x4(
				std::get<4>(*clight), RendererRD::state.light_uniforms[index].shadow_matrix);

			RendererRD::state.light_uniforms[index].height = l->height; // 0..1 here

			for (int i = 0; i < 4; i++) {
				RendererRD::state.light_uniforms[index].shadow_color[i] =
					uint8_t(CLAMP(int32_t(l->shadow_color[i] * 255.0), 0, 255));
				RendererRD::state.light_uniforms[index].color[i] = l->color[i];
			}

			RendererRD::state.light_uniforms[index].color[3] *=
				l->energy; // use alpha for energy, so base color can go separate

			if (RendererRD::state.shadow_fb.is_valid()) {
				RendererRD::state.light_uniforms[index].shadow_pixel_size =
					(1.0 / RendererRD::state.shadow_texture_size) * (1.0 + l->shadow_smooth);
				RendererRD::state.light_uniforms[index].shadow_z_far_inv = 1.0 / std::get<2>(*clight);
				RendererRD::state.light_uniforms[index].shadow_y_ofs = std::get<3>(*clight);
			}
			else {
				RendererRD::state.light_uniforms[index].shadow_pixel_size = 1.0;
				RendererRD::state.light_uniforms[index].shadow_z_far_inv = 1.0;
				RendererRD::state.light_uniforms[index].shadow_y_ofs = 0;
			}

			RendererRD::state.light_uniforms[index].flags = l->blend_mode << LIGHT_FLAGS_BLEND_SHIFT;
			RendererRD::state.light_uniforms[index].flags |= l->shadow_filter << LIGHT_FLAGS_FILTER_SHIFT;
			if (std::get<1>(*clight)) {
				RendererRD::state.light_uniforms[index].flags |= LIGHT_FLAGS_HAS_SHADOW;
			}

			l->render_index_cache = index;

			index++;
			l = l->next_ptr;
		}

		light_count = index;
		directional_light_count = light_count;
		using_directional_lights = directional_light_count > 0;
	}

	// setup lights if exist

	{
		Light* l = p_light_list;
		uint32_t index = light_count;

		while (l) {
			if (index == MAX_LIGHTS_PER_RENDER) {
				l->render_index_cache = -1;
				l = l->next_ptr;
				continue;
			}

			CanvasLight* clight = canvas_light_owner.get_or_null(l->light_internal);
			if (!clight) { // unused or invalid texture
				l->render_index_cache = -1;
				l = l->next_ptr;
				ERR_CONTINUE(!clight);
			}

			Transform2D final_xform;
			if (!Renderer::canvas->interpolation_enabled || !l->interpolated ||
				!l->on_interpolate_transform_list) {
				final_xform = l->xform_curr;
			}
			else {
				real_t f = Engine::get_physics_interpolation_fraction();
				TransformInterpolator::interpolate_transform_2d(
					l->xform_prev, l->xform_curr, final_xform, f);
			}
			// Convert light position to canvas coordinates, as all computation is done in canvas
			// coordinates to avoid precision loss.
			Vector2 canvas_light_pos = p_canvas_transform.xform(final_xform.get_origin());
			RendererRD::state.light_uniforms[index].position[0] = canvas_light_pos.x;
			RendererRD::state.light_uniforms[index].position[1] = canvas_light_pos.y;

			_update_transform_2d_to_mat2x4(
				l->light_shader_xform.affine_inverse(), RendererRD::state.light_uniforms[index].matrix);
			_update_transform_2d_to_mat2x4(
				l->xform_cache.affine_inverse(), RendererRD::state.light_uniforms[index].shadow_matrix);

			RendererRD::state.light_uniforms[index].height =
				l->height *
				(p_canvas_transform.columns[0].length() + p_canvas_transform.columns[1].length()) *
				0.5; // approximate height conversion to the canvas size, since all calculations are
					 // done in canvas coords to avoid precision loss
			for (int i = 0; i < 4; i++) {
				RendererRD::state.light_uniforms[index].shadow_color[i] =
					uint8_t(CLAMP(int32_t(l->shadow_color[i] * 255.0), 0, 255));
				RendererRD::state.light_uniforms[index].color[i] = l->color[i];
			}

			RendererRD::state.light_uniforms[index].color[3] *=
				l->energy; // use alpha for energy, so base color can go separate

			if (RendererRD::state.shadow_fb.is_valid()) {
				RendererRD::state.light_uniforms[index].shadow_pixel_size =
					(1.0 / RendererRD::state.shadow_texture_size) * (1.0 + l->shadow_smooth);
				RendererRD::state.light_uniforms[index].shadow_z_far_inv = 1.0 / std::get<2>(*clight);
				RendererRD::state.light_uniforms[index].shadow_y_ofs = std::get<3>(*clight);
			}
			else {
				RendererRD::state.light_uniforms[index].shadow_pixel_size = 1.0;
				RendererRD::state.light_uniforms[index].shadow_z_far_inv = 1.0;
				RendererRD::state.light_uniforms[index].shadow_y_ofs = 0;
			}

			RendererRD::state.light_uniforms[index].flags = l->blend_mode << LIGHT_FLAGS_BLEND_SHIFT;
			RendererRD::state.light_uniforms[index].flags |= l->shadow_filter << LIGHT_FLAGS_FILTER_SHIFT;
			if (std::get<1>(*clight)) {
				RendererRD::state.light_uniforms[index].flags |= LIGHT_FLAGS_HAS_SHADOW;
			}

			if (std::get<0>(*clight).is_valid()) {
				Rect2 atlas_rect =
					RendererRD::TextureStorage::decal_atlas_get_texture_rect(std::get<0>(*clight));
				RendererRD::state.light_uniforms[index].atlas_rect[0] = atlas_rect.position.x;
				RendererRD::state.light_uniforms[index].atlas_rect[1] = atlas_rect.position.y;
				RendererRD::state.light_uniforms[index].atlas_rect[2] = atlas_rect.size.width;
				RendererRD::state.light_uniforms[index].atlas_rect[3] = atlas_rect.size.height;

			}
			else {
				RendererRD::state.light_uniforms[index].atlas_rect[0] = 0;
				RendererRD::state.light_uniforms[index].atlas_rect[1] = 0;
				RendererRD::state.light_uniforms[index].atlas_rect[2] = 0;
				RendererRD::state.light_uniforms[index].atlas_rect[3] = 0;
			}

			l->render_index_cache = index;

			index++;
			l = l->next_ptr;
		}

		light_count = index;
	}

	if (light_count > 0) {
		RD::buffer_update(RendererRD::state.lights_storage_buffer, 0,
			sizeof(RendererRD::LightUniform) * light_count, &RendererRD::state.light_uniforms[0]);
	}

	bool use_linear_colors =
		RendererRD::TextureStorage::render_target_is_using_hdr(p_to_render_target);

	{
		// update canvas state uniform buffer
		RendererRD::State::Buffer state_buffer;

		Size2i ssize = RendererRD::TextureStorage::render_target_get_size(p_to_render_target);

		Transform3D screen_transform;
		screen_transform.translate_local(-(ssize.width / 2.0f), -(ssize.height / 2.0f), 0.0f);
		screen_transform.scale(Vector3(2.0f / ssize.width, 2.0f / ssize.height, 1.0f));
		_update_transform_to_mat4(screen_transform, state_buffer.screen_transform);
		_update_transform_2d_to_mat4(p_canvas_transform, state_buffer.canvas_transform);

		Transform2D normal_transform = p_canvas_transform;
		normal_transform.columns[0].normalize();
		normal_transform.columns[1].normalize();
		normal_transform.columns[2] = Vector2();
		_update_transform_2d_to_mat4(normal_transform, state_buffer.canvas_normal_transform);

		Color modulate = p_modulate;
		if (use_linear_colors) {
			modulate = p_modulate.srgb_to_linear();
		}
		state_buffer.canvas_modulate[0] = modulate.r;
		state_buffer.canvas_modulate[1] = modulate.g;
		state_buffer.canvas_modulate[2] = modulate.b;
		state_buffer.canvas_modulate[3] = modulate.a;

		Size2 render_target_size =
			RendererRD::TextureStorage::render_target_get_size(p_to_render_target);
		state_buffer.screen_pixel_size[0] = 1.0 / render_target_size.x;
		state_buffer.screen_pixel_size[1] = 1.0 / render_target_size.y;

		state_buffer.time = RendererRD::state.time;
		state_buffer.use_pixel_snap = p_snap_2d_vertices_to_pixel;

		state_buffer.directional_light_count = directional_light_count;

		Vector2 canvas_scale = p_canvas_transform.get_scale();

		state_buffer.sdf_to_screen[0] = render_target_size.width / canvas_scale.x;
		state_buffer.sdf_to_screen[1] = render_target_size.height / canvas_scale.y;

		state_buffer.screen_to_sdf[0] = 1.0 / state_buffer.sdf_to_screen[0];
		state_buffer.screen_to_sdf[1] = 1.0 / state_buffer.sdf_to_screen[1];

		Rect2 sdf_rect = RendererRD::TextureStorage::render_target_get_sdf_rect(p_to_render_target);
		Rect2 sdf_tex_rect(sdf_rect.position / canvas_scale, sdf_rect.size / canvas_scale);

		state_buffer.sdf_to_tex[0] = 1.0 / sdf_tex_rect.size.width;
		state_buffer.sdf_to_tex[1] = 1.0 / sdf_tex_rect.size.height;
		state_buffer.sdf_to_tex[2] = -sdf_tex_rect.position.x / sdf_tex_rect.size.width;
		state_buffer.sdf_to_tex[3] = -sdf_tex_rect.position.y / sdf_tex_rect.size.height;

		// print_line("w: " + itos(ssize.width) + " s: " + rtos(canvas_scale));
		state_buffer.tex_to_sdf = 1.0 / ((canvas_scale.x + canvas_scale.y) * 0.5);
		state_buffer.shadow_pixel_size = 1.0f / (float)(RendererRD::state.shadow_texture_size);

		state_buffer.flags = use_linear_colors ? CANVAS_FLAGS_CONVERT_ATTRIBUTES_TO_LINEAR : 0;

		RD::buffer_update(RendererRD::state.canvas_state_buffer, 0,
			sizeof(RendererRD::State::Buffer), &state_buffer);
	}

	{ // default filter/repeat
		default_filter = p_default_filter;
		default_repeat = p_default_repeat;
	}

	RCR::Item* ci = p_item_list;

	// fill the list until rendering is possible.
	bool material_screen_texture_cached = false;
	bool material_screen_texture_mipmaps_cached = false;

	Rect2 back_buffer_rect;
	bool backbuffer_copy = false;
	bool backbuffer_gen_mipmaps = false;

	RCR::Item* canvas_group_owner = nullptr;
	bool skip_item = false;

	bool update_skeletons = false;
	bool time_used = false;

	bool backbuffer_cleared = false;

	RenderTarget to_render_target;
	to_render_target.first = p_to_render_target;
	to_render_target.second = use_linear_colors;

	while (ci) {
		if (ci->has_copy_back_buffer && canvas_group_owner == nullptr) {
			backbuffer_copy = true;

			if (ci->copy_back_buffer_full) {
				back_buffer_rect = Rect2();
			}
			else {
				back_buffer_rect = ci->copy_back_buffer_rect;
			}
		}

		RID material = ci->material_owner == nullptr ? ci->material : ci->material_owner->material;

		if (material.is_valid()) {
			RendererRD::CanvasMaterialData* md =
				static_cast<RendererRD::CanvasMaterialData*>(RendererRD::MaterialStorage::material_get_data(
					material, RendererRD::MaterialStorage::SHADER_TYPE_2D));
			if (md && md->shader_data->is_valid()) {
				if (md->shader_data->uses_screen_texture && canvas_group_owner == nullptr) {
					if (!material_screen_texture_cached) {
						backbuffer_copy = true;
						back_buffer_rect = Rect2();
						backbuffer_gen_mipmaps = md->shader_data->uses_screen_texture_mipmaps;
					}
					else if (!material_screen_texture_mipmaps_cached) {
						backbuffer_gen_mipmaps = md->shader_data->uses_screen_texture_mipmaps;
					}
				}

				if (md->shader_data->uses_sdf) {
					r_sdf_used = true;
				}
				if (md->shader_data->uses_time) {
					time_used = true;
				}
			}
		}

		if (ci->skeleton.is_valid()) {
			const RCR::Item::Command* c = ci->commands;

			while (c) {
				if (c->type == RCR::Item::Command::TYPE_MESH) {
					const RCR::Item::CommandMesh* cm = reinterpret_cast<const RCR::Item::CommandMesh*>(c);
					if (cm->mesh_instance.is_valid()) {
						RendererRD::MeshStorage::mesh_instance_check_for_update(cm->mesh_instance);
						RendererRD::MeshStorage::mesh_instance_set_canvas_item_transform(
							cm->mesh_instance, canvas_transform_inverse * ci->final_transform);
						update_skeletons = true;
					}
				}
				c = c->next;
			}
		}

		if (ci->canvas_group_owner != nullptr) {
			if (canvas_group_owner == nullptr) {
				// Canvas group begins here, render until before this item
				if (update_skeletons) {
					RendererRD::MeshStorage::update_mesh_instances();
					update_skeletons = false;
				}
				_render_batch_items(to_render_target, item_count, canvas_transform_inverse,
					p_light_list, r_sdf_used, false, r_render_info);
				item_count = 0;

				if (ci->canvas_group_owner->canvas_group->first.first !=
					RSE::CANVAS_GROUP_MODE_TRANSPARENT) {
					Rect2i group_rect = ci->canvas_group_owner->global_rect_cache;
					RendererRD::TextureStorage::render_target_copy_to_back_buffer(
						p_to_render_target, group_rect, false);
					if (ci->canvas_group_owner->canvas_group->first.first ==
						RSE::CANVAS_GROUP_MODE_CLIP_AND_DRAW) {
						ci->canvas_group_owner->use_canvas_group = false;
						items[item_count++] = ci->canvas_group_owner;
					}
				}
				else if (!backbuffer_cleared) {
					RendererRD::TextureStorage::render_target_clear_back_buffer(
						p_to_render_target, Rect2i(), Color(0, 0, 0, 0));
					backbuffer_cleared = true;
				}

				backbuffer_copy = false;
				canvas_group_owner = ci->canvas_group_owner; // continue until owner found
			}

			ci->canvas_group_owner = nullptr; // must be cleared
		}

		if (canvas_group_owner == nullptr && ci->canvas_group != nullptr &&
			ci->canvas_group->first.first != RSE::CANVAS_GROUP_MODE_CLIP_AND_DRAW) {
			skip_item = true;
		}

		if (ci == canvas_group_owner) {
			if (update_skeletons) {
				RendererRD::MeshStorage::update_mesh_instances();
				update_skeletons = false;
			}

			_render_batch_items(to_render_target, item_count, canvas_transform_inverse,
				p_light_list, r_sdf_used, true, r_render_info);
			item_count = 0;

			if (ci->canvas_group->second.second.first) {
				RendererRD::TextureStorage::render_target_gen_back_buffer_mipmaps(
					p_to_render_target, ci->global_rect_cache);
			}

			canvas_group_owner = nullptr;
			// Backbuffer is dirty now and needs to be re-cleared if another CanvasGroup needs it.
			backbuffer_cleared = false;

			// Tell the renderer to paint this as a canvas group
			ci->use_canvas_group = true;
		}
		else {
			ci->use_canvas_group = false;
		}

		if (backbuffer_copy) {
			// render anything pending, including clearing if no items
			if (update_skeletons) {
				RendererRD::MeshStorage::update_mesh_instances();
				update_skeletons = false;
			}

			_render_batch_items(to_render_target, item_count, canvas_transform_inverse,
				p_light_list, r_sdf_used, false, r_render_info);
			item_count = 0;

			RendererRD::TextureStorage::render_target_copy_to_back_buffer(
				p_to_render_target, back_buffer_rect, backbuffer_gen_mipmaps);

			backbuffer_copy = false;
			material_screen_texture_cached =
				true; // After a backbuffer copy, screen texture makes no further copies.
			material_screen_texture_mipmaps_cached = backbuffer_gen_mipmaps;
			backbuffer_gen_mipmaps = false;
		}

		if (backbuffer_gen_mipmaps) {
			RendererRD::TextureStorage::render_target_gen_back_buffer_mipmaps(
				p_to_render_target, back_buffer_rect);

			backbuffer_gen_mipmaps = false;
			material_screen_texture_mipmaps_cached = true;
		}

		if (skip_item) {
			skip_item = false;
		}
		else {
			items[item_count++] = ci;
		}

		if (!ci->next || item_count == MAX_RENDER_ITEMS - 1) {
			if (update_skeletons) {
				RendererRD::MeshStorage::update_mesh_instances();
				update_skeletons = false;
			}

			_render_batch_items(to_render_target, item_count, canvas_transform_inverse,
				p_light_list, r_sdf_used, canvas_group_owner != nullptr, r_render_info);
			// then reset
			item_count = 0;
		}

		ci = ci->next;
	}

	if (time_used) {
		Renderer::redraw_request();
	}

	texture_info_map.clear();

	// Save the previous instance data pointer in case more items are rendered in the same frame.
	RendererRD::state.prev_instance_data = RendererRD::state.instance_data;
	RendererRD::state.prev_instance_data_index = RendererRD::state.instance_data_index;

	RendererRD::state.instance_data = nullptr;
	if (RendererRD::state.instance_data_index > 0) {
		// If there was any remaining instance data, it must be flushed.
		RID buf = RendererRD::state.instance_buffers._get(0);
		RD::buffer_flush(buf);
		RendererRD::state.instance_data_index = 0;
	}
}

RID RendererCanvasRenderRD::light_create()
{
	CanvasLight canvas_light;
	return canvas_light_owner.make_rid(canvas_light);
}

void RendererCanvasRenderRD::light_set_texture(RID p_rid, RID p_texture)
{
	CanvasLight* cl = canvas_light_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(cl);
	if (std::get<0>(*cl) == p_texture) {
		return;
	}

	ERR_FAIL_COND(p_texture.is_valid() && !RendererRD::TextureStorage::owns_texture(p_texture));

	if (std::get<0>(*cl).is_valid()) {
		RendererRD::TextureStorage::texture_remove_from_decal_atlas(std::get<0>(*cl));
	}
	std::get<0>(*cl) = p_texture;

	if (std::get<0>(*cl).is_valid()) {
		RendererRD::TextureStorage::texture_add_to_decal_atlas(std::get<0>(*cl));
	}
}

void RendererCanvasRenderRD::light_set_use_shadow(RID p_rid, bool p_enable)
{
	CanvasLight* cl = canvas_light_owner.get_or_null(p_rid);
	ERR_FAIL_NULL(cl);

	std::get<1>(*cl) = p_enable;
}

void RendererCanvasRenderRD::_update_shadow_atlas()
{
	if (RendererRD::state.shadow_fb == RID()) {
		// ah, we lack the shadow texture..
		RD::free_rid(RendererRD::state.shadow_texture); // erase placeholder

		Vector<RID> fb_textures;

		{ // texture
			RDC::TextureFormat tf;
			tf.texture_type = RDC::TEXTURE_TYPE_2D;
			tf.width = RendererRD::state.shadow_texture_size;
			tf.height = MAX_LIGHTS_PER_RENDER * 2;
			tf.usage_bits =
				RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT;
			tf.format = RDC::DATA_FORMAT_R32_SFLOAT;

			RendererRD::state.shadow_texture = RD::texture_create(tf, RDD::TextureView());
			fb_textures.push_back(RendererRD::state.shadow_texture);
		}
		{
			RDC::TextureFormat tf;
			tf.texture_type = RDC::TEXTURE_TYPE_2D;
			tf.width = RendererRD::state.shadow_texture_size;
			tf.height = MAX_LIGHTS_PER_RENDER * 2;
			tf.usage_bits = RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
			tf.format = RDC::DATA_FORMAT_D32_SFLOAT;
			tf.is_discardable = true;
			// chunks to write
			RendererRD::state.shadow_depth_texture = RD::texture_create(tf, RDD::TextureView());
			fb_textures.push_back(RendererRD::state.shadow_depth_texture);
		}

		RendererRD::state.shadow_fb = RD::framebuffer_create(fb_textures);
	}
}

RID RendererCanvasRenderRD::occluder_polygon_create()
{
	OccluderPolygon occluder;
	std::get<1>(occluder) = 0;
	std::get<6>(occluder) = 0;
	std::get<7>(occluder) = 0;
	std::get<0>(occluder) = RSE::CANVAS_OCCLUDER_POLYGON_CULL_DISABLED;
	return occluder_polygon_owner.make_rid(occluder);
}

void RendererCanvasRenderRD::occluder_polygon_set_shape(
	RID p_occluder, const Vector<Vector2>& p_points, bool p_closed)
{
	OccluderPolygon* oc = occluder_polygon_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(oc);

	Vector<Vector2> lines;

	if (p_points.size()) {
		int lc = p_points.size() * 2;

		lines.resize(lc - (p_closed ? 0 : 2));
		{
			Vector2* w = lines.ptrw();
			const Vector2* r = p_points.ptr();

			int max = lc / 2;
			if (!p_closed) {
				max--;
			}
			for (int i = 0; i < max; i++) {
				Vector2 a = r[i];
				Vector2 b = r[(i + 1) % (lc / 2)];
				w[i * 2 + 0] = a;
				w[i * 2 + 1] = b;
			}
		}
	}

	if ((std::get<1>(*oc) != lines.size() || lines.is_empty()) && std::get<3>(*oc).is_valid()) {
		RD::free_rid(std::get<3>(*oc));
		RD::free_rid(std::get<2>(*oc));
		RD::free_rid(std::get<5>(*oc));
		RD::free_rid(std::get<4>(*oc));

		std::get<3>(*oc) = RID();
		std::get<2>(*oc) = RID();
		std::get<5>(*oc) = RID();
		std::get<4>(*oc) = RID();

		std::get<1>(*oc) = lines.size();
	}

	if (lines.size()) {
		std::get<1>(*oc) = lines.size();
		Vector<uint8_t> geometry;
		Vector<uint8_t> indices;
		int lc = lines.size();

		geometry.resize(lc * 6 * sizeof(float));
		indices.resize(lc * 3 * sizeof(uint16_t));

		{
			uint8_t* vw = geometry.ptrw();
			float* vwptr = reinterpret_cast<float*>(vw);
			uint8_t* iw = indices.ptrw();
			uint16_t* iwptr = (uint16_t*)iw;

			const Vector2* lr = lines.ptr();

			const int POLY_HEIGHT = 16384;

			for (int i = 0; i < lc / 2; i++) {
				vwptr[i * 12 + 0] = lr[i * 2 + 0].x;
				vwptr[i * 12 + 1] = lr[i * 2 + 0].y;
				vwptr[i * 12 + 2] = POLY_HEIGHT;

				vwptr[i * 12 + 3] = lr[i * 2 + 1].x;
				vwptr[i * 12 + 4] = lr[i * 2 + 1].y;
				vwptr[i * 12 + 5] = POLY_HEIGHT;

				vwptr[i * 12 + 6] = lr[i * 2 + 1].x;
				vwptr[i * 12 + 7] = lr[i * 2 + 1].y;
				vwptr[i * 12 + 8] = -POLY_HEIGHT;

				vwptr[i * 12 + 9] = lr[i * 2 + 0].x;
				vwptr[i * 12 + 10] = lr[i * 2 + 0].y;
				vwptr[i * 12 + 11] = -POLY_HEIGHT;

				iwptr[i * 6 + 0] = i * 4 + 0;
				iwptr[i * 6 + 1] = i * 4 + 1;
				iwptr[i * 6 + 2] = i * 4 + 2;

				iwptr[i * 6 + 3] = i * 4 + 2;
				iwptr[i * 6 + 4] = i * 4 + 3;
				iwptr[i * 6 + 5] = i * 4 + 0;
			}
		}

		// if same buffer len is being set, just use buffer_update to avoid a pipeline flush

		if (std::get<3>(*oc).is_null()) {
			// create from scratch
			// vertices
			std::get<2>(*oc) = RD::vertex_buffer_create(lc * 6 * sizeof(float), geometry);

			Vector<RID> buffer;
			buffer.push_back(std::get<2>(*oc));
			std::get<3>(*oc) =
				RD::vertex_array_create(4 * lc / 2, shadow_render_vertex_format, buffer);
			std::get<5>(*oc) = RD::index_array_create(std::get<4>(*oc), 0, 3 * lc);
		}
	}

	// sdf

	Vector<int> sdf_indices;

	if (p_points.size()) {
		if (p_closed) {
			sdf_indices = Geometry2D::triangulate_polygon(p_points);
			std::get<12>(*oc) = false;
		}
		else {
			int max = p_points.size();
			sdf_indices.resize(max * 2);

			int* iw = sdf_indices.ptrw();
			for (int i = 0; i < max; i++) {
				iw[i * 2 + 0] = i;
				iw[i * 2 + 1] = (i + 1) % max;
			}
			std::get<12>(*oc) = true;
		}
	}

	if (((std::get<7>(*oc) != sdf_indices.size() && std::get<6>(*oc) != p_points.size()) ||
			p_points.is_empty()) &&
		std::get<9>(*oc).is_valid()) {
		RD::free_rid(std::get<9>(*oc));
		RD::free_rid(std::get<8>(*oc));
		RD::free_rid(std::get<11>(*oc));
		RD::free_rid(std::get<10>(*oc));

		std::get<9>(*oc) = RID();
		std::get<8>(*oc) = RID();
		std::get<11>(*oc) = RID();
		std::get<10>(*oc) = RID();

		std::get<7>(*oc) = sdf_indices.size();
		std::get<6>(*oc) = p_points.size();

		std::get<12>(*oc) = false;
	}

	if (sdf_indices.size()) {
		if (std::get<9>(*oc).is_null()) {
			// create from scratch
			// vertices
#ifdef REAL_T_IS_DOUBLE
			PackedFloat32Array float_points;
			float_points.resize(p_points.size() * 2);
			float* float_points_ptr = (float*)float_points.ptrw();
			for (int i = 0; i < p_points.size(); i++) {
				float_points_ptr[i * 2] = p_points[i].x;
				float_points_ptr[i * 2 + 1] = p_points[i].y;
			}
			std::get<8>(*oc) = RD::vertex_buffer_create(
				p_points.size() * 2 * sizeof(float), float_points.span().reinterpret<uint8_t>());
#else
			std::get<8>(*oc) = RD::vertex_buffer_create(
				p_points.size() * 2 * sizeof(float), p_points.span().reinterpret<uint8_t>());
#endif
			std::get<11>(*oc) =
				RD::index_array_create(std::get<10>(*oc), 0, sdf_indices.size());

			Vector<RID> buffer;
			buffer.push_back(std::get<8>(*oc));
			std::get<9>(*oc) =
				RD::vertex_array_create(p_points.size(), shadow_render_sdf_vertex_format, buffer);
		}
	}
}

void RendererCanvasRenderRD::occluder_polygon_set_cull_mode(
	RID p_occluder, RSE::CanvasOccluderPolygonCullMode p_mode)
{
	OccluderPolygon* oc = occluder_polygon_owner.get_or_null(p_occluder);
	ERR_FAIL_NULL(oc);
	std::get<0>(*oc) = p_mode;
}

void RendererRD::CanvasShaderData::_clear_vertex_input_mask_cache()
{
	for (uint32_t i = 0; i < VERTEX_INPUT_MASKS_SIZE; i++) {
		vertex_input_masks[i].store(0);
	}
}

void RendererRD::CanvasShaderData::_create_pipeline(PipelineKey p_pipeline_key)
{
#if PRINT_PIPELINE_COMPILATION_KEYS
	print_line("HASH:", p_pipeline_key.hash(), "VERSION:", version,
		"VARIANT:", p_pipeline_key.variant, "FRAMEBUFFER:", p_pipeline_key.framebuffer_format_id,
		"VERTEX:", p_pipeline_key.vertex_format_id, "PRIMITIVE:", p_pipeline_key.render_primitive,
		"SPEC PACKED #0:", p_pipeline_key.shader_specialization,
		"LCD:", p_pipeline_key.lcd_blend);
#endif

	RendererRD::MaterialStorage::ShaderData::BlendMode blend_mode_rd =
		RendererRD::MaterialStorage::ShaderData::BlendMode(blend_mode);
	RDC::PipelineColorBlendState blend_state;
	RDC::PipelineColorBlendState::Attachment attachment;
	uint32_t dynamic_state_flags = 0;
	if (p_pipeline_key.lcd_blend) {
		attachment.enable_blend = true;
		attachment.alpha_blend_op = RDC::BLEND_OP_ADD;
		attachment.color_blend_op = RDC::BLEND_OP_ADD;
		attachment.src_color_blend_factor = RDC::BLEND_FACTOR_CONSTANT_COLOR;
		attachment.dst_color_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
		attachment.src_alpha_blend_factor = RDC::BLEND_FACTOR_ONE;
		attachment.dst_alpha_blend_factor = RDC::BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		dynamic_state_flags = RDC::DYNAMIC_STATE_BLEND_CONSTANTS;
	}
	else {
		attachment =
			RendererRD::MaterialStorage::ShaderData::blend_mode_to_blend_attachment(blend_mode_rd);
	}

	blend_state.attachments.push_back(attachment);

	RDC::PipelineMultisampleState multisample_state;
	std::get<0>(multisample_state) =
		RD::framebuffer_format_get_texture_samples(p_pipeline_key.framebuffer_format_id, 0);

	// Convert the specialization from the key to pipeline specialization constants.
	Vector<RDC::PipelineSpecializationConstant> specialization_constants;
	RDC::PipelineSpecializationConstant sc;
	sc.constant_id = 0;
	sc.int_value = p_pipeline_key.shader_specialization;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT;
	specialization_constants.push_back(sc);

	RID shader_rid = get_shader(p_pipeline_key.variant, p_pipeline_key.ubershader);
	ERR_FAIL_COND(shader_rid.is_null());

	RID pipeline = RD::render_pipeline_create(shader_rid, p_pipeline_key.framebuffer_format_id,
		p_pipeline_key.vertex_format_id, p_pipeline_key.render_primitive,
		RDC::PipelineRasterizationState(), multisample_state, RDC::PipelineDepthStencilState(),
		blend_state, dynamic_state_flags, 0, specialization_constants);
	ERR_FAIL_COND(pipeline.is_null());

	pipeline_hash_map.add_compiled_pipeline(p_pipeline_key.hash(), pipeline);
}

bool RendererRD::CanvasShaderData::is_animated() const { return false; }

bool RendererRD::CanvasShaderData::casts_shadows() const { return false; }

RenderingServerTypes::ShaderNativeSourceCode
RendererRD::CanvasShaderData::get_native_source_code() const
{
	MutexLock lock(shader_mutex);
	return shader_canvas_shader.version_get_native_source_code(version);
}

Pair<ShaderRD*, RID> RendererRD::CanvasShaderData::get_native_shader_and_version() const
{
	return {&shader_canvas_shader, version};
}

uint64_t RendererRD::CanvasShaderData::get_vertex_input_mask(
	ShaderVariant p_shader_variant, bool p_ubershader)
{
	// Vertex input masks require knowledge of the shader. Since querying the shader can be
	// expensive due to high contention and the necessary mutex, we cache the result instead.
	uint32_t input_mask_index = p_shader_variant + (p_ubershader ? SHADER_VARIANT_MAX : 0);
	uint64_t input_mask = vertex_input_masks[input_mask_index].load(std::memory_order_relaxed);
	if (input_mask == 0) {
		RID shader_rid = get_shader(p_shader_variant, p_ubershader);
		ERR_FAIL_COND_V(shader_rid.is_null(), 0);

		input_mask = RD::shader_get_vertex_input_attribute_mask(shader_rid);
		vertex_input_masks[input_mask_index].store(input_mask, std::memory_order_relaxed);
	}

	return input_mask;
}

bool RendererRD::CanvasShaderData::is_valid() const
{
	if (version.is_valid()) {
		MutexLock lock(shader_mutex);
		return shader_canvas_shader.version_is_valid(version);
	}
	else {
		return false;
	}
}

RendererRD::CanvasShaderData::CanvasShaderData()
{
	pipeline_hash_map.set_creation_object_and_function(this, &CanvasShaderData::_create_pipeline);
	pipeline_hash_map.set_compilations(&shader_pipeline_compilations[0], &shader_mutex);
}

RendererRD::MaterialStorage::ShaderData* RendererCanvasRenderRD::_create_shader_func()
{
	RendererRD::CanvasShaderData* shader_data = memnew(RendererRD::CanvasShaderData);
	return shader_data;
}

RendererRD::MaterialStorage::MaterialData* RendererCanvasRenderRD::_create_material_func(
	RendererRD::CanvasShaderData* p_shader)
{
	RendererRD::CanvasMaterialData* material_data = memnew(RendererRD::CanvasMaterialData);
	material_data->shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

void RendererCanvasRenderRD::set_time(double p_time) { RendererRD::state.time = p_time; }

void RendererCanvasRenderRD::update() {}

bool RendererCanvasRenderRD::free(RID p_rid)
{
	if (canvas_light_owner.owns(p_rid)) {
		CanvasLight* cl = canvas_light_owner.get_or_null(p_rid);
		ERR_FAIL_NULL_V(cl, false);
		light_set_use_shadow(p_rid, false);
		canvas_light_owner.free(p_rid);
	}
	else if (occluder_polygon_owner.owns(p_rid)) {
		occluder_polygon_set_shape(p_rid, Vector<Vector2>(), false);
		occluder_polygon_owner.free(p_rid);
	}
	else {
		return false;
	}

	return true;
}

void RendererCanvasRenderRD::set_shadow_texture_size(int p_size)
{
	p_size = MAX(1, Math::nearest_power_of_2_templated(p_size));
	if (p_size == RendererRD::state.shadow_texture_size) {
		return;
	}
	RendererRD::state.shadow_texture_size = p_size;
	if (RendererRD::state.shadow_fb.is_valid()) {
		RD::free_rid(RendererRD::state.shadow_texture);
		RD::free_rid(RendererRD::state.shadow_depth_texture);
		RendererRD::state.shadow_fb = RID();

		{
			// create a default shadow texture to keep uniform set happy (and that it gets erased
			// when a new one is created)
			RDC::TextureFormat tf;
			tf.texture_type = RDC::TEXTURE_TYPE_2D;
			tf.width = 4;
			tf.height = 4;
			tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT;
			tf.format = RDC::DATA_FORMAT_R32_SFLOAT;

			RendererRD::state.shadow_texture = RD::texture_create(tf, RDD::TextureView());
		}
	}
}

void RendererCanvasRenderRD::set_debug_redraw(bool p_enabled, double p_time, const Color& p_color)
{
	debug_redraw = p_enabled;
	debug_redraw_time = p_time;
	debug_redraw_color = p_color;
}

uint32_t RendererCanvasRenderRD::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	MutexLock lock(RendererRD::shader_mutex);
	return RendererRD::shader_pipeline_compilations[p_source];
}

void RendererCanvasRenderRD::_render_batch_items(RenderTarget p_to_render_target, int p_item_count,
	const Transform2D& p_canvas_transform_inverse, Light* p_lights, bool& r_sdf_used,
	bool p_to_backbuffer, RenderingServerTypes::RenderInfo* r_render_info)
{
	// Record batches
	{
		RCR::Item* current_clip = nullptr;

		// First item always forms its own batch.
		bool batch_broken = false;
		RendererRD::Batch* current_batch = _new_batch(batch_broken);

		for (int i = 0; i < p_item_count; i++) {
			RCR::Item* ci = items[i];

			if (ci->final_clip_owner != current_batch->clip) {
				current_batch = _new_batch(batch_broken);
				current_batch->clip = ci->final_clip_owner;
				current_clip = ci->final_clip_owner;
			}

			RID material =
				ci->material_owner == nullptr ? ci->material : ci->material_owner->material;

			if (ci->use_canvas_group) {
				if (ci->canvas_group->first.first == RSE::CANVAS_GROUP_MODE_CLIP_AND_DRAW) {
					material = default_clip_children_material;
				}
				else {
					if (material.is_null()) {
						if (ci->canvas_group->first.first == RSE::CANVAS_GROUP_MODE_CLIP_ONLY) {
							material = default_clip_children_material;
						}
						else {
							material = default_canvas_group_material;
						}
					}
				}
			}

			if (material != current_batch->material) {
				current_batch = _new_batch(batch_broken);

				RendererRD::CanvasMaterialData* material_data = nullptr;
				if (material.is_valid()) {
					material_data = static_cast<RendererRD::CanvasMaterialData*>(
						RendererRD::MaterialStorage::material_get_data(
							material, RendererRD::MaterialStorage::SHADER_TYPE_2D));
				}

				current_batch->material = material;
				current_batch->material_data = material_data;
			}

			if (ci->repeat_source_item == nullptr || ci->repeat_size == Vector2()) {
				Transform2D base_transform = p_canvas_transform_inverse * ci->final_transform;
				_record_item_commands(ci, p_to_render_target, base_transform, current_clip,
					p_lights, batch_broken, r_sdf_used, current_batch);
			}
			else {
				Point2 start_pos = ci->repeat_size * -(ci->repeat_times / 2);
				Point2 offset;
				int repeat_times_x = ci->repeat_size.x ? ci->repeat_times : 0;
				int repeat_times_y = ci->repeat_size.y ? ci->repeat_times : 0;
				for (int ry = 0; ry <= repeat_times_y; ry++) {
					offset.y = start_pos.y + ry * ci->repeat_size.y;
					for (int rx = 0; rx <= repeat_times_x; rx++) {
						offset.x = start_pos.x + rx * ci->repeat_size.x;
						Transform2D base_transform = ci->final_transform;
						base_transform.columns[2] +=
							ci->repeat_source_item->final_transform.basis_xform(offset);
						base_transform = p_canvas_transform_inverse * base_transform;
						_record_item_commands(ci, p_to_render_target, base_transform, current_clip,
							p_lights, batch_broken, r_sdf_used, current_batch);
					}
				}
			}
		}
	}

	if (RendererRD::state.canvas_instance_batches.is_empty()) {
		return;
	}

	// Render batches
	RID framebuffer;
	RID fb_uniform_set;
	bool clear = false;
	Color clear_color;

	if (p_to_backbuffer) {
		framebuffer = RendererRD::TextureStorage::render_target_get_rd_backbuffer_framebuffer(
			p_to_render_target.first);
		fb_uniform_set = RendererRD::TextureStorage::render_target_get_backbuffer_uniform_set(
			p_to_render_target.first);
	}
	else {
		framebuffer = RendererRD::TextureStorage::render_target_get_rd_framebuffer(
			p_to_render_target.first);
		RendererRD::TextureStorage::render_target_set_msaa_needs_resolve(
			p_to_render_target.first, false);

		if (RendererRD::TextureStorage::render_target_is_clear_requested(
				p_to_render_target.first)) {
			clear = true;
			clear_color = RendererRD::TextureStorage::render_target_get_clear_request_color(
				p_to_render_target.first);
			if (RendererRD::TextureStorage::render_target_is_using_hdr(
					p_to_render_target.first)) {
				clear_color = clear_color.srgb_to_linear();
			}
			RendererRD::TextureStorage::render_target_disable_clear_request(
				p_to_render_target.first);
		}
		fb_uniform_set = RendererRD::TextureStorage::render_target_get_framebuffer_uniform_set(
			p_to_render_target.first);
	}

	if (fb_uniform_set.is_null() || !RD::uniform_set_is_valid(fb_uniform_set)) {
		fb_uniform_set = _create_base_uniform_set(p_to_render_target.first, p_to_backbuffer);
	}

	RD::FramebufferFormatID fb_format = RD::framebuffer_get_format(framebuffer);

	Vector<Color> clear_colors;
	if (clear) {
		clear_colors.push_back(clear_color);
	}
	RD::DrawListID draw_list = RD::draw_list_begin(framebuffer,
		clear ? RD::DRAW_CLEAR_COLOR_0 : RD::DRAW_DEFAULT_ALL, clear_colors, 1.0f, 0, Rect2(),
		RDC::BreadcrumbMarker::UI_PASS);

	RD::draw_list_bind_uniform_set(draw_list, fb_uniform_set, BASE_UNIFORM_SET);
	RD::draw_list_bind_uniform_set(
		draw_list, RendererRD::state.default_transforms_uniform_set, TRANSFORMS_UNIFORM_SET);

	RCR::Item* current_clip = nullptr;
	RendererRD::state.current_batch_uniform_set = RID();

	for (uint32_t i = 0; i <= RendererRD::state.current_batch_index; i++) {
		RendererRD::Batch* current_batch = &RendererRD::state.canvas_instance_batches[i];
		if (current_batch->instance_count == 0) {
			continue;
		}

		if (current_clip != current_batch->clip) {
			current_clip = current_batch->clip;
			if (current_clip) {
				RD::draw_list_enable_scissor(draw_list, current_clip->final_clip_rect);
			}
			else {
				RD::draw_list_disable_scissor(draw_list);
			}
		}

		RendererRD::CanvasShaderData* shader_data = RendererRD::shader_default_version_data;
		RendererRD::CanvasMaterialData* material_data = current_batch->material_data;
		if (material_data) {
			if (material_data->shader_data->version.is_valid() &&
				material_data->shader_data->is_valid()) {
				shader_data = material_data->shader_data;
				RID uniform_set =
					RendererRD::TextureStorage::render_target_is_using_hdr(
						p_to_render_target.first)
						? material_data->uniform_set
						: material_data->uniform_set_srgb;
				if (uniform_set.is_valid() && RD::uniform_set_is_valid(uniform_set)) {
					RD::draw_list_bind_uniform_set(draw_list, uniform_set, MATERIAL_UNIFORM_SET);
					material_data->set_as_used();
				}
			}
		}

		_render_batch(draw_list, shader_data, fb_format, p_lights, current_batch, r_render_info);
	}

	RD::draw_list_end();

	RendererRD::state.current_batch_index = 0;
	RendererRD::state.canvas_instance_batches.clear();
}

void RendererCanvasRenderRD::_record_item_commands(const RCR::Item* p_item, RenderTarget p_render_target,
	const Transform2D& p_base_transform, RCR::Item*& r_current_clip, Light* p_lights,
	bool& r_batch_broken, bool& r_sdf_used, RendererRD::Batch*& r_current_batch)
{
	const RSE::CanvasItemTextureFilter texture_filter =
		p_item->texture_filter == RSE::CANVAS_ITEM_TEXTURE_FILTER_DEFAULT ? default_filter
																		  : p_item->texture_filter;
	const RSE::CanvasItemTextureRepeat texture_repeat =
		p_item->texture_repeat == RSE::CANVAS_ITEM_TEXTURE_REPEAT_DEFAULT ? default_repeat
																		  : p_item->texture_repeat;

	Transform2D base_transform = p_base_transform;

	RendererRD::InstanceData template_instance;
	memset(&template_instance, 0, sizeof(RendererRD::InstanceData));

	Transform2D draw_transform; // Used by transform command
	_update_transform_2d_to_mat2x3(base_transform, template_instance.world);

	Color base_color = p_item->final_modulate;
	bool use_linear_colors = p_render_target.second;
	template_instance.instance_uniforms_ofs =
		static_cast<uint32_t>(p_item->instance_allocated_shader_uniforms_offset);

	bool reclip = false;

	bool skipping = false;

	uint16_t light_count = 0;
	uint16_t shadow_mask = 0;

	{
		Light* light = p_lights;

		while (light) {
			if (light->render_index_cache >= 0 && p_item->light_mask & light->item_mask &&
				p_item->z_final >= light->z_min && p_item->z_final <= light->z_max &&
				p_item->global_rect_cache.intersects(light->rect_cache)) {
				uint32_t light_index = light->render_index_cache;
				// TODO: consider making lights a per-batch property and then baking light
				// operations in the shader for better performance.
				template_instance.lights[light_count >> 2] |= light_index
															  << ((light_count & 3) * 8);

				if (p_item->light_mask & light->item_shadow_mask) {
					shadow_mask |= 1 << light_count;
				}

				light_count++;

				if (light_count == MAX_LIGHTS_PER_ITEM - 1) {
					break;
				}
			}
			light = light->next_ptr;
		}

		template_instance.flags |= light_count << INSTANCE_FLAGS_LIGHT_COUNT_SHIFT;
		template_instance.flags |= shadow_mask << INSTANCE_FLAGS_SHADOW_MASKED_SHIFT;
	}

	bool use_lighting = (light_count > 0 || using_directional_lights);

	if (use_lighting != r_current_batch->use_lighting) {
		r_current_batch = _new_batch(r_batch_broken);
		r_current_batch->use_lighting = use_lighting;
	}

	const RCR::Item::Command* c = p_item->commands;
	while (c) {
		if (skipping && c->type != RCR::Item::Command::TYPE_ANIMATION_SLICE) {
			c = c->next;
			continue;
		}

		switch (c->type) {
		case RCR::Item::Command::TYPE_RECT: {
			const RCR::Item::CommandRect* rect = reinterpret_cast<const RCR::Item::CommandRect*>(c);

			// 1: If commands are different, start a new batch.
			if (r_current_batch->command_type != RCR::Item::Command::TYPE_RECT) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->command_type = RCR::Item::Command::TYPE_RECT;
				r_current_batch->command = c;
				// default variant
				r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_QUAD;
				r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
				r_current_batch->flags = 0;
			}

			RSE::CanvasItemTextureRepeat rect_repeat = texture_repeat;
			if (bool(rect->flags & CANVAS_RECT_TILE)) {
				rect_repeat = RSE::CanvasItemTextureRepeat::CANVAS_ITEM_TEXTURE_REPEAT_ENABLED;
			}

			Color modulated = rect->modulate * base_color;
			if (use_linear_colors) {
				modulated = modulated.srgb_to_linear();
			}

			bool has_blend = bool(rect->flags & CANVAS_RECT_LCD);
			// Start a new batch if the blend mode has changed,
			// or blend mode is enabled and the modulation has changed.
			if (has_blend != r_current_batch->has_blend ||
				(has_blend && modulated != r_current_batch->modulate)) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->has_blend = has_blend;
				r_current_batch->modulate = modulated;
				r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_QUAD;
				r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
			}

			bool has_msdf = bool(rect->flags & CANVAS_RECT_MSDF);
			RendererRD::TextureState tex_state(
				rect->texture, texture_filter, rect_repeat, has_msdf, use_linear_colors);
			RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
			if (!tex_info) {
				tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
				_prepare_batch_texture_info(rect->texture, tex_state, tex_info);
			}

			if (has_msdf != r_current_batch->use_msdf ||
				rect->px_range != r_current_batch->msdf_pix_range ||
				rect->outline != r_current_batch->msdf_outline) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->use_msdf = has_msdf;
				r_current_batch->msdf_pix_range = rect->px_range;
				r_current_batch->msdf_outline = rect->outline;
			}

			bool has_lcd = bool(rect->flags & CANVAS_RECT_LCD);
			if (has_lcd != r_current_batch->use_lcd) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->use_lcd = has_lcd;
			}

			if (r_current_batch->tex_info != tex_info) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->tex_info = tex_info;
			}

			RendererRD::InstanceData* instance_data = new_instance_data(*r_current_batch, template_instance);
			Rect2 src_rect;
			Rect2 dst_rect;

			if (rect->texture.is_valid()) {
				src_rect = (rect->flags & CANVAS_RECT_REGION)
							   ? Rect2(rect->source.position * std::get<5>(*tex_info),
									 rect->source.size * std::get<5>(*tex_info))
							   : Rect2(0, 0, 1, 1);
				dst_rect = Rect2(rect->rect.position, rect->rect.size);

				if (dst_rect.size.width < 0) {
					dst_rect.position.x += dst_rect.size.width;
					dst_rect.size.width *= -1;
				}
				if (dst_rect.size.height < 0) {
					dst_rect.position.y += dst_rect.size.height;
					dst_rect.size.height *= -1;
				}

				if (rect->flags & CANVAS_RECT_FLIP_H) {
					src_rect.size.x *= -1;
				}

				if (rect->flags & CANVAS_RECT_FLIP_V) {
					src_rect.size.y *= -1;
				}

				if (rect->flags & CANVAS_RECT_TRANSPOSE) {
					instance_data->flags |= INSTANCE_FLAGS_TRANSPOSE_RECT;
				}

				if (rect->flags & CANVAS_RECT_CLIP_UV) {
					instance_data->flags |= INSTANCE_FLAGS_CLIP_RECT_UV;
				}

			}
			else {
				dst_rect = Rect2(rect->rect.position, rect->rect.size);

				if (dst_rect.size.width < 0) {
					dst_rect.position.x += dst_rect.size.width;
					dst_rect.size.width *= -1;
				}
				if (dst_rect.size.height < 0) {
					dst_rect.position.y += dst_rect.size.height;
					dst_rect.size.height *= -1;
				}

				src_rect = Rect2(0, 0, 1, 1);
			}

			instance_data->modulation[0] = modulated.r;
			instance_data->modulation[1] = modulated.g;
			instance_data->modulation[2] = modulated.b;
			instance_data->modulation[3] = modulated.a;

			instance_data->src_rect[0] = src_rect.position.x;
			instance_data->src_rect[1] = src_rect.position.y;
			instance_data->src_rect[2] = src_rect.size.width;
			instance_data->src_rect[3] = src_rect.size.height;

			instance_data->dst_rect[0] = dst_rect.position.x;
			instance_data->dst_rect[1] = dst_rect.position.y;
			instance_data->dst_rect[2] = dst_rect.size.width;
			instance_data->dst_rect[3] = dst_rect.size.height;

			_add_to_batch(r_batch_broken, r_current_batch);
		} break;

		case RCR::Item::Command::TYPE_NINEPATCH: {
			const RCR::Item::CommandNinePatch* np = reinterpret_cast<const RCR::Item::CommandNinePatch*>(c);

			if (r_current_batch->command_type != RCR::Item::Command::TYPE_NINEPATCH) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->command_type = RCR::Item::Command::TYPE_NINEPATCH;
				r_current_batch->command = c;
				r_current_batch->has_blend = false;
				r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_NINEPATCH;
				r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
				r_current_batch->flags = 0;
				r_current_batch->use_msdf = false;
				r_current_batch->use_lcd = false;
			}

			RendererRD::TextureState tex_state(
				np->texture, texture_filter, texture_repeat, false, use_linear_colors);
			RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
			if (!tex_info) {
				tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
				_prepare_batch_texture_info(np->texture, tex_state, tex_info);
			}

			if (r_current_batch->tex_info != tex_info) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->tex_info = tex_info;
			}

			RendererRD::InstanceData* instance_data = new_instance_data(*r_current_batch, template_instance);

			Rect2 src_rect;
			Rect2 dst_rect(
				np->rect.position.x, np->rect.position.y, np->rect.size.x, np->rect.size.y);

			if (np->texture.is_valid() && np->source != Rect2()) {
				src_rect = Rect2(np->source.position.x * std::get<5>(*tex_info).width,
					np->source.position.y * std::get<5>(*tex_info).height,
					np->source.size.x * std::get<5>(*tex_info).width,
					np->source.size.y * std::get<5>(*tex_info).height);
				instance_data->ninepatch_pixel_size[0] = 1.0 / np->source.size.width;
				instance_data->ninepatch_pixel_size[1] = 1.0 / np->source.size.height;
			}
			else {
				src_rect = Rect2(0, 0, 1, 1);
				// Set the default ninepatch pixel size to the full texture size.
				instance_data->ninepatch_pixel_size[0] = std::get<5>(*tex_info).width;
				instance_data->ninepatch_pixel_size[1] = std::get<5>(*tex_info).height;
			}

			Color modulated = np->color * base_color;
			if (use_linear_colors) {
				modulated = modulated.srgb_to_linear();
			}

			instance_data->modulation[0] = modulated.r;
			instance_data->modulation[1] = modulated.g;
			instance_data->modulation[2] = modulated.b;
			instance_data->modulation[3] = modulated.a;

			instance_data->src_rect[0] = src_rect.position.x;
			instance_data->src_rect[1] = src_rect.position.y;
			instance_data->src_rect[2] = src_rect.size.width;
			instance_data->src_rect[3] = src_rect.size.height;

			instance_data->dst_rect[0] = dst_rect.position.x;
			instance_data->dst_rect[1] = dst_rect.position.y;
			instance_data->dst_rect[2] = dst_rect.size.width;
			instance_data->dst_rect[3] = dst_rect.size.height;

			instance_data->flags |= int(np->axis_x) << INSTANCE_FLAGS_NINEPATCH_H_MODE_SHIFT;
			instance_data->flags |= int(np->axis_y) << INSTANCE_FLAGS_NINEPATCH_V_MODE_SHIFT;

			if (np->draw_center) {
				instance_data->flags |= INSTANCE_FLAGS_NINEPACH_DRAW_CENTER;
			}

			instance_data->ninepatch_margins[0] = np->margin[SIDE_LEFT];
			instance_data->ninepatch_margins[1] = np->margin[SIDE_TOP];
			instance_data->ninepatch_margins[2] = np->margin[SIDE_RIGHT];
			instance_data->ninepatch_margins[3] = np->margin[SIDE_BOTTOM];

			_add_to_batch(r_batch_broken, r_current_batch);
		} break;

		case RCR::Item::Command::TYPE_POLYGON: {
			const RCR::Item::CommandPolygon* polygon = reinterpret_cast<const RCR::Item::CommandPolygon*>(c);

			// Polygon's can't be batched, so always create a new batch
			r_current_batch = _new_batch(r_batch_broken);

			r_current_batch->command_type = RCR::Item::Command::TYPE_POLYGON;
			r_current_batch->has_blend = false;
			r_current_batch->command = c;
			r_current_batch->flags = 0;
			r_current_batch->use_msdf = false;
			r_current_batch->use_lcd = false;

			RendererRD::TextureState tex_state(
				polygon->texture, texture_filter, texture_repeat, false, use_linear_colors);
			RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
			if (!tex_info) {
				tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
				_prepare_batch_texture_info(polygon->texture, tex_state, tex_info);
			}

			if (r_current_batch->tex_info != tex_info) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->tex_info = tex_info;
			}

			// pipeline variant
			{
				ERR_CONTINUE(polygon->primitive < 0 || polygon->primitive >= RSE::PRIMITIVE_MAX);
				r_current_batch->shader_variant = polygon->primitive == RSE::PRIMITIVE_POINTS
													  ? RendererRD::SHADER_VARIANT_ATTRIBUTES_POINTS
													  : RendererRD::SHADER_VARIANT_ATTRIBUTES;
				r_current_batch->render_primitive =
					_primitive_type_to_render_primitive(polygon->primitive);
			}

			RendererRD::InstanceData* instance_data =
				new_instance_data(*r_current_batch, template_instance, true);

			Color color = base_color;
			if (use_linear_colors) {
				color = color.srgb_to_linear();
			}

			instance_data->modulation[0] = color.r;
			instance_data->modulation[1] = color.g;
			instance_data->modulation[2] = color.b;
			instance_data->modulation[3] = color.a;
		} break;

		case RCR::Item::Command::TYPE_PRIMITIVE: {
			const RCR::Item::CommandPrimitive* primitive = reinterpret_cast<const RCR::Item::CommandPrimitive*>(c);

			if (primitive->point_count != r_current_batch->primitive_points ||
				r_current_batch->command_type != RCR::Item::Command::TYPE_PRIMITIVE) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->command_type = RCR::Item::Command::TYPE_PRIMITIVE;
				r_current_batch->has_blend = false;
				r_current_batch->command = c;
				r_current_batch->primitive_points = primitive->point_count;
				r_current_batch->flags = 0;

				ERR_CONTINUE(primitive->point_count == 0 || primitive->point_count > 4);

				switch (primitive->point_count) {
				case 1:
					r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_PRIMITIVE_POINTS;
					r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_POINTS;
					break;
				case 2:
					r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_PRIMITIVE;
					r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_LINES;
					break;
				case 3:
				case 4:
					r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_PRIMITIVE;
					r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
					break;
				default:
					// Unknown point count.
					break;
				}
			}

			RendererRD::TextureState tex_state(
				primitive->texture, texture_filter, texture_repeat, false, use_linear_colors);
			RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
			if (!tex_info) {
				tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
				_prepare_batch_texture_info(primitive->texture, tex_state, tex_info);
			}

			if (r_current_batch->tex_info != tex_info) {
				r_current_batch = _new_batch(r_batch_broken);
				r_current_batch->tex_info = tex_info;
			}

			RendererRD::InstanceData* instance_data = new_instance_data(*r_current_batch, template_instance);

			for (uint32_t j = 0; j < MIN(3u, primitive->point_count); j++) {
				instance_data->points[j * 2 + 0] = primitive->points[j].x;
				instance_data->points[j * 2 + 1] = primitive->points[j].y;
				instance_data->uvs[j * 2 + 0] = primitive->uvs[j].x;
				instance_data->uvs[j * 2 + 1] = primitive->uvs[j].y;
				Color col = primitive->colors[j] * base_color;
				if (use_linear_colors) {
					col = col.srgb_to_linear();
				}
				instance_data->colors[j * 2 + 0] =
					(uint32_t(Math::make_half_float(col.g)) << 16) | Math::make_half_float(col.r);
				instance_data->colors[j * 2 + 1] =
					(uint32_t(Math::make_half_float(col.a)) << 16) | Math::make_half_float(col.b);
			}

			_add_to_batch(r_batch_broken, r_current_batch);

			if (primitive->point_count == 4) {
				instance_data = new_instance_data(*r_current_batch, template_instance);

				for (uint32_t j = 0; j < 3; j++) {
					int offset = j == 0 ? 0 : 1;
					// Second triangle in the quad. Uses vertices 0, 2, 3.
					instance_data->points[j * 2 + 0] = primitive->points[j + offset].x;
					instance_data->points[j * 2 + 1] = primitive->points[j + offset].y;
					instance_data->uvs[j * 2 + 0] = primitive->uvs[j + offset].x;
					instance_data->uvs[j * 2 + 1] = primitive->uvs[j + offset].y;
					Color col = primitive->colors[j + offset] * base_color;
					if (use_linear_colors) {
						col = col.srgb_to_linear();
					}
					instance_data->colors[j * 2 + 0] =
						(uint32_t(Math::make_half_float(col.g)) << 16) |
						Math::make_half_float(col.r);
					instance_data->colors[j * 2 + 1] =
						(uint32_t(Math::make_half_float(col.a)) << 16) |
						Math::make_half_float(col.b);
				}

				_add_to_batch(r_batch_broken, r_current_batch);
			}
		} break;

		case RCR::Item::Command::TYPE_MESH:
		case RCR::Item::Command::TYPE_MULTIMESH:
		case RCR::Item::Command::TYPE_PARTICLES: {
			// Mesh's can't be batched, so always create a new batch
			r_current_batch = _new_batch(r_batch_broken);
			r_current_batch->command = c;
			r_current_batch->command_type = c->type;
			r_current_batch->has_blend = false;
			r_current_batch->flags = 0;
			r_current_batch->use_msdf = false;
			r_current_batch->use_lcd = false;

			RendererRD::InstanceData* instance_data = nullptr;

			Color modulate(1, 1, 1, 1);
			if (c->type == RCR::Item::Command::TYPE_MESH) {
				const RCR::Item::CommandMesh* m = reinterpret_cast<const RCR::Item::CommandMesh*>(c);
				RendererRD::TextureState tex_state(
					m->texture, texture_filter, texture_repeat, false, use_linear_colors);
				RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
				if (!tex_info) {
					tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
					_prepare_batch_texture_info(m->texture, tex_state, tex_info);
				}
				r_current_batch->tex_info = tex_info;
				instance_data = new_instance_data(*r_current_batch, template_instance, true);

				r_current_batch->mesh_instance_count = 1;
				_update_transform_2d_to_mat2x3(
					base_transform * draw_transform * m->transform, instance_data->world);
				modulate = m->modulate;
			}
			else if (c->type == RCR::Item::Command::TYPE_MULTIMESH) {
				const RCR::Item::CommandMultiMesh* mm = reinterpret_cast<const RCR::Item::CommandMultiMesh*>(c);
				RID multimesh = mm->multimesh;

				if (RendererRD::MeshStorage::multimesh_get_transform_format(multimesh) !=
					RSE::MULTIMESH_TRANSFORM_2D) {
					break;
				}

				r_current_batch->mesh_instance_count =
					RendererRD::MeshStorage::multimesh_get_instances_to_draw(multimesh);
				if (r_current_batch->mesh_instance_count == 0) {
					break;
				}

				RendererRD::TextureState tex_state(
					mm->texture, texture_filter, texture_repeat, false, use_linear_colors);
				RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
				if (!tex_info) {
					tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
					_prepare_batch_texture_info(mm->texture, tex_state, tex_info);
				}
				r_current_batch->tex_info = tex_info;
				instance_data = new_instance_data(*r_current_batch, template_instance, true);

				r_current_batch->flags |= 1; // multimesh, trails disabled

				if (RendererRD::MeshStorage::multimesh_uses_colors(mm->multimesh)) {
					r_current_batch->flags |= BATCH_FLAGS_INSTANCING_HAS_COLORS;
				}
				if (RendererRD::MeshStorage::multimesh_uses_custom_data(mm->multimesh)) {
					r_current_batch->flags |= BATCH_FLAGS_INSTANCING_HAS_CUSTOM_DATA;
				}
			}
			else if (c->type == RCR::Item::Command::TYPE_PARTICLES) {
				const RCR::Item::CommandParticles* pt = reinterpret_cast<const RCR::Item::CommandParticles*>(c);
				RendererRD::TextureState tex_state(
					pt->texture, texture_filter, texture_repeat, false, use_linear_colors);
				RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
				if (!tex_info) {
					tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
					_prepare_batch_texture_info(pt->texture, tex_state, tex_info);
				}
				r_current_batch->tex_info = tex_info;
				instance_data = new_instance_data(*r_current_batch, template_instance, true);

				uint32_t divisor = 1;
				r_current_batch->mesh_instance_count =
					RendererRD::ParticlesStorage::particles_get_amount(pt->particles, divisor);
				r_current_batch->flags |= (divisor & BATCH_FLAGS_INSTANCING_MASK);
				r_current_batch->mesh_instance_count /= divisor;

				RID particles = pt->particles;

				r_current_batch->flags |= BATCH_FLAGS_INSTANCING_HAS_COLORS;
				r_current_batch->flags |= BATCH_FLAGS_INSTANCING_HAS_CUSTOM_DATA;

				if (RendererRD::ParticlesStorage::particles_has_collision(particles) &&
					RendererRD::TextureStorage::render_target_is_sdf_enabled(
						p_render_target.first)) {
					// Pass collision information.
					Transform2D xform = p_item->final_transform;

					RID sdf_texture = RendererRD::TextureStorage::render_target_get_sdf_texture(
						p_render_target.first);

					Rect2 to_screen;
					{
						Rect2 sdf_rect = RendererRD::TextureStorage::render_target_get_sdf_rect(
							p_render_target.first);

						to_screen.size =
							Vector2(1.0 / sdf_rect.size.width, 1.0 / sdf_rect.size.height);
						to_screen.position = -sdf_rect.position * to_screen.size;
					}

					RendererRD::ParticlesStorage::particles_set_canvas_sdf_collision(
						pt->particles, true, xform, to_screen, sdf_texture);
				}
				else {
					RendererRD::ParticlesStorage::particles_set_canvas_sdf_collision(
						pt->particles, false, Transform2D(), Rect2(), RID());
				}
				r_sdf_used |= RendererRD::ParticlesStorage::particles_has_collision(particles);
			}

			Color modulated = modulate * base_color;
			if (use_linear_colors) {
				modulated = modulated.srgb_to_linear();
			}

			instance_data->modulation[0] = modulated.r;
			instance_data->modulation[1] = modulated.g;
			instance_data->modulation[2] = modulated.b;
			instance_data->modulation[3] = modulated.a;
		} break;

		case RCR::Item::Command::TYPE_TRANSFORM: {
			const RCR::Item::CommandTransform* transform = reinterpret_cast<const RCR::Item::CommandTransform*>(c);
			draw_transform = transform->xform;
			_update_transform_2d_to_mat2x3(
				base_transform * transform->xform, template_instance.world);
		} break;

		case RCR::Item::Command::TYPE_CLIP_IGNORE: {
			const RCR::Item::CommandClipIgnore* ci = reinterpret_cast<const RCR::Item::CommandClipIgnore*>(c);
			if (r_current_clip) {
				if (ci->ignore != reclip) {
					r_current_batch = _new_batch(r_batch_broken);
					if (ci->ignore) {
						r_current_batch->clip = nullptr;
						reclip = true;
					}
					else {
						r_current_batch->clip = r_current_clip;
						reclip = false;
					}
				}
			}
		} break;

		case RCR::Item::Command::TYPE_ANIMATION_SLICE: {
			const RCR::Item::CommandAnimationSlice* as =
				reinterpret_cast<const RCR::Item::CommandAnimationSlice*>(c);
			double current_time = RendererCompositor::get_total_time();
			double local_time = Math::fposmod(current_time - as->offset, as->animation_length);
			skipping = !(local_time >= as->slice_begin && local_time < as->slice_end);

			Renderer::redraw_request(); // animation visible means redraw request
		} break;
		}

		c = c->next;
		r_batch_broken = false;
	}

#ifdef DEBUG_ENABLED
	if (debug_redraw && p_item->debug_redraw_time > 0.0) {
		Color dc = debug_redraw_color;
		dc.a *= p_item->debug_redraw_time / debug_redraw_time;

		// 1: If commands are different, start a new batch.
		if (r_current_batch->command_type != RCR::Item::Command::TYPE_RECT) {
			r_current_batch = _new_batch(r_batch_broken);
			r_current_batch->command_type = RCR::Item::Command::TYPE_RECT;
			// it is ok to be null for a TYPE_RECT
			r_current_batch->command = nullptr;
			// default variant
			r_current_batch->shader_variant = RendererRD::SHADER_VARIANT_QUAD;
			r_current_batch->render_primitive = RDC::RENDER_PRIMITIVE_TRIANGLES;
			r_current_batch->flags = 0;
		}

		// 2: If the current batch has lighting, start a new batch.
		if (r_current_batch->use_lighting) {
			r_current_batch = _new_batch(r_batch_broken);
			r_current_batch->use_lighting = false;
		}

		// 3: If the current batch has blend, start a new batch.
		if (r_current_batch->has_blend) {
			r_current_batch = _new_batch(r_batch_broken);
			r_current_batch->has_blend = false;
		}

		RendererRD::TextureState tex_state(
			default_canvas_texture, texture_filter, texture_repeat, false, use_linear_colors);
		RendererRD::TextureInfo* tex_info = texture_info_map.getptr(tex_state);
		if (!tex_info) {
			tex_info = &texture_info_map.insert(tex_state, RendererRD::TextureInfo())->value;
			_prepare_batch_texture_info(default_canvas_texture, tex_state, tex_info);
		}

		if (r_current_batch->tex_info != tex_info) {
			r_current_batch = _new_batch(r_batch_broken);
			r_current_batch->tex_info = tex_info;
		}

		_update_transform_2d_to_mat2x3(base_transform, template_instance.world);
		RendererRD::InstanceData* instance_data = new_instance_data(*r_current_batch, template_instance);

		Rect2 src_rect;
		Rect2 dst_rect;

		dst_rect = p_item->rect;
		if (dst_rect.size.width < 0) {
			dst_rect.position.x += dst_rect.size.width;
			dst_rect.size.width *= -1;
		}
		if (dst_rect.size.height < 0) {
			dst_rect.position.y += dst_rect.size.height;
			dst_rect.size.height *= -1;
		}

		src_rect = Rect2(0, 0, 1, 1);

		instance_data->modulation[0] = dc.r;
		instance_data->modulation[1] = dc.g;
		instance_data->modulation[2] = dc.b;
		instance_data->modulation[3] = dc.a;

		instance_data->src_rect[0] = src_rect.position.x;
		instance_data->src_rect[1] = src_rect.position.y;
		instance_data->src_rect[2] = src_rect.size.width;
		instance_data->src_rect[3] = src_rect.size.height;

		instance_data->dst_rect[0] = dst_rect.position.x;
		instance_data->dst_rect[1] = dst_rect.position.y;
		instance_data->dst_rect[2] = dst_rect.size.width;
		instance_data->dst_rect[3] = dst_rect.size.height;

		_add_to_batch(r_batch_broken, r_current_batch);

		p_item->debug_redraw_time -= RendererCompositor::get_frame_delta_time();

		Renderer::redraw_request();

		r_batch_broken = false;
	}
#endif

	if (r_current_clip && reclip) {
		// will make it re-enable clipping if needed afterwards
		r_current_clip = nullptr;
	}
}

void RendererCanvasRenderRD::_before_evict(RendererCanvasRenderRD::RIDSetKey& p_key, RID& p_rid)
{
	RD::uniform_set_set_invalidation_callback(p_rid, nullptr, nullptr);
	RD::free_rid(p_rid);
}

void RendererCanvasRenderRD::_uniform_set_invalidation_callback(void* p_userdata)
{
	const RIDSetKey* key = static_cast<RIDSetKey*>(p_userdata);
	rid_set_to_uniform_set.erase(*key);
}

void RendererCanvasRenderRD::_canvas_texture_invalidation_callback(bool p_deleted, void* p_userdata)
{
	KeyValue<RID, TightLocalVector<RID>>* kv =
		static_cast<KeyValue<RID, TightLocalVector<RID>>*>(p_userdata);
	for (RID rid : kv->value) {
		// The invalidation callback will also take care of clearing rid_set_to_uniform_set cache.
		RD::free_rid(rid);
	}
	kv->value.clear();
	if (p_deleted) {
		canvas_texture_to_uniform_set.erase(kv->key);
	}
}

void RendererCanvasRenderRD::_render_batch(RD::DrawListID p_draw_list,
	RendererRD::CanvasShaderData* p_shader_data, RenderingDevice::FramebufferFormatID p_framebuffer_format,
	Light* p_lights, const RendererRD::Batch* p_batch, RenderingServerTypes::RenderInfo* r_render_info)
{
	{
		RIDSetKey key(std::get<0>(*p_batch->tex_info));

		const RID* uniform_set = rid_set_to_uniform_set.getptr(key);
		if (uniform_set == nullptr) {
			RD::Uniform* uniform_ptrw = RendererRD::state.batch_texture_uniforms.ptrw();
			uniform_ptrw[0] = RD::Uniform(RDC::UNIFORM_TYPE_TEXTURE, 0, std::get<1>(*p_batch->tex_info));
			uniform_ptrw[1] = RD::Uniform(RDC::UNIFORM_TYPE_TEXTURE, 1, std::get<2>(*p_batch->tex_info));
			uniform_ptrw[2] =
				RD::Uniform(RDC::UNIFORM_TYPE_TEXTURE, 2, std::get<3>(*p_batch->tex_info));
			uniform_ptrw[3] = RD::Uniform(RDC::UNIFORM_TYPE_SAMPLER, 3, std::get<4>(*p_batch->tex_info));

			RID rid = RD::uniform_set_create(
				RendererRD::state.batch_texture_uniforms, RendererRD::shader_default_version_rd_shader, BATCH_UNIFORM_SET);
			ERR_FAIL_COND_MSG(rid.is_null(), "Failed to create uniform set for batch.");

			const RIDCache::Pair* iter = rid_set_to_uniform_set.insert(key, rid);
			uniform_set = &iter->second;
			RD::uniform_set_set_invalidation_callback(
				rid, RendererCanvasRenderRD::_uniform_set_invalidation_callback, (void*)&iter->first);

			// If this is a CanvasTexture, it must be tracked so that any changes to the diffuse,
			// normal, or specular channels invalidate all associated uniform sets.
			if (RendererRD::TextureStorage::owns_canvas_texture(std::get<0>(*p_batch->tex_info).texture)) {
				KeyValue<RID, TightLocalVector<RID>>* kv = nullptr;
				if (HashMap<RID, TightLocalVector<RID>>::Iterator i =
						canvas_texture_to_uniform_set.find(std::get<0>(*p_batch->tex_info).texture);
					i == canvas_texture_to_uniform_set.end()) {
					kv = &*canvas_texture_to_uniform_set.insert(
						std::get<0>(*p_batch->tex_info).texture, {*uniform_set});
				}
				else {
					i->value.push_back(rid);
					kv = &*i;
				}
				RendererRD::TextureStorage::canvas_texture_set_invalidation_callback(
					std::get<0>(*p_batch->tex_info).texture,
					RendererCanvasRenderRD::_canvas_texture_invalidation_callback, kv);
			}
		}

		if (RendererRD::state.current_batch_uniform_set != *uniform_set) {
			RendererRD::state.current_batch_uniform_set = *uniform_set;
			RD::draw_list_bind_uniform_set(p_draw_list, *uniform_set, BATCH_UNIFORM_SET);
		}
	}

	RID pipeline;
	RendererRD::PipelineKey pipeline_key;
	pipeline_key.framebuffer_format_id = p_framebuffer_format;
	pipeline_key.variant = p_batch->shader_variant;
	pipeline_key.render_primitive = p_batch->render_primitive;
	pipeline_key.shader_specialization = (p_batch->use_lighting ? 1u : 0u) | (p_batch->use_msdf ? 2u : 0u) | (p_batch->use_lcd ? 4u : 0u);
	pipeline_key.lcd_blend = p_batch->has_blend;

	switch (p_batch->command_type) {
	case RCR::Item::Command::TYPE_RECT:
	case RCR::Item::Command::TYPE_NINEPATCH: {
		RendererRD::PushConstant push_constant = p_batch->push_constant();

		pipeline_key.vertex_format_id = RendererRD::shader_quad_vertex_format_id;
		pipeline =
			_get_pipeline_specialization_or_ubershader(p_shader_data, pipeline_key, push_constant);
		RD::draw_list_bind_render_pipeline(p_draw_list, pipeline);
		if (p_batch->has_blend) {
			RD::draw_list_set_blend_constants(p_draw_list, p_batch->modulate);
		}

		RD::draw_list_set_push_constant(p_draw_list, &push_constant, sizeof(push_constant));
		FixedVector<RID, 1> vb = {p_batch->instance_buffer};
		FixedVector<uint64_t, 1> vo = {
			uint64_t(p_batch->start) * sizeof(RendererRD::InstanceData)};
		RD::draw_list_bind_vertex_buffers_format(
			p_draw_list, RendererRD::shader_quad_vertex_format_id, 1, vb, vo);
		RD::draw_list_bind_index_array(p_draw_list, RendererRD::shader_quad_index_array);
		RD::draw_list_draw(p_draw_list, true, p_batch->instance_count);

		if (r_render_info) {
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME] +=
				p_batch->instance_count;
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] +=
				2 * p_batch->instance_count;
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME]++;
		}
	} break;

	case RCR::Item::Command::TYPE_POLYGON: {
		ERR_FAIL_NULL(p_batch->command);
		RendererRD::PushConstantAttributes push_constant = p_batch->push_constant_attributes();

		const RCR::Item::CommandPolygon* polygon =
			reinterpret_cast<const RCR::Item::CommandPolygon*>(p_batch->command);

		RendererRD::PolygonBuffers* pb = RendererRD::polygon_buffers.first.getptr(polygon->polygon_id);
		ERR_FAIL_NULL(pb);

		pipeline_key.vertex_format_id = std::get<0>(*pb);
		pipeline =
			_get_pipeline_specialization_or_ubershader(p_shader_data, pipeline_key, push_constant);
		RD::draw_list_bind_render_pipeline(p_draw_list, pipeline);

		RD::draw_list_set_push_constant(p_draw_list, &push_constant, sizeof(push_constant));
		RD::draw_list_bind_vertex_array(p_draw_list, std::get<2>(*pb));
		if (std::get<4>(*pb).is_valid()) {
			RD::draw_list_bind_index_array(p_draw_list, std::get<4>(*pb));
		}

		RD::draw_list_draw(p_draw_list, std::get<4>(*pb).is_valid());
		if (r_render_info) {
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME]++;
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] +=
				_indices_to_primitives(polygon->primitive, std::get<5>(*pb));
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME]++;
		}
	} break;

	case RCR::Item::Command::TYPE_PRIMITIVE: {
		ERR_FAIL_NULL(p_batch->command);

		const RCR::Item::CommandPrimitive* primitive =
			reinterpret_cast<const RCR::Item::CommandPrimitive*>(p_batch->command);

		RendererRD::PushConstant push_constant = p_batch->push_constant();
		pipeline_key.vertex_format_id = RendererRD::shader_primitive_vertex_format_id;
		pipeline =
			_get_pipeline_specialization_or_ubershader(p_shader_data, pipeline_key, push_constant);
		RD::draw_list_bind_render_pipeline(p_draw_list, pipeline);

		RD::draw_list_set_push_constant(p_draw_list, &push_constant, sizeof(push_constant));
		FixedVector<RID, 1> vb = {p_batch->instance_buffer};
		FixedVector<uint64_t, 1> vo = {
			uint64_t(p_batch->start) * sizeof(RendererRD::InstanceData)};
		RD::draw_list_bind_vertex_buffers_format(
			p_draw_list, RendererRD::shader_primitive_vertex_format_id, 1, vb, vo);
		RD::draw_list_bind_index_array(
			p_draw_list, primitive_arrays_index_array[MIN(3u, primitive->point_count) - 1]);
		uint32_t instance_count = p_batch->instance_count;
		RD::draw_list_draw(p_draw_list, true, instance_count);

		if (r_render_info) {
			const RSE::PrimitiveType rs_primitive[5] = {RSE::PRIMITIVE_POINTS,
				RSE::PRIMITIVE_POINTS, RSE::PRIMITIVE_LINES, RSE::PRIMITIVE_TRIANGLES,
				RSE::PRIMITIVE_TRIANGLES};
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME] += instance_count;
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] +=
				_indices_to_primitives(
					rs_primitive[p_batch->primitive_points], p_batch->primitive_points) *
				instance_count;
			(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
							   [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME]++;
		}
	} break;

	case RCR::Item::Command::TYPE_MESH:
	case RCR::Item::Command::TYPE_MULTIMESH:
	case RCR::Item::Command::TYPE_PARTICLES: {
		ERR_FAIL_NULL(p_batch->command);

		RendererRD::PushConstantAttributes push_constant = p_batch->push_constant_attributes();

		RID mesh;
		RID mesh_instance;

		if (p_batch->command_type == RCR::Item::Command::TYPE_MESH) {
			const RCR::Item::CommandMesh* m = reinterpret_cast<const RCR::Item::CommandMesh*>(p_batch->command);
			mesh = m->mesh;
			mesh_instance = m->mesh_instance;
		}
		else if (p_batch->command_type == RCR::Item::Command::TYPE_MULTIMESH) {
			const RCR::Item::CommandMultiMesh* mm =
				reinterpret_cast<const RCR::Item::CommandMultiMesh*>(p_batch->command);
			RID multimesh = mm->multimesh;
			mesh = RendererRD::MeshStorage::_multimesh_get_mesh(multimesh);

			RID uniform_set = RendererRD::MeshStorage::multimesh_get_2d_uniform_set(
				multimesh, RendererRD::shader_default_version_rd_shader, TRANSFORMS_UNIFORM_SET);
			RD::draw_list_bind_uniform_set(p_draw_list, uniform_set, TRANSFORMS_UNIFORM_SET);
		}
		else if (p_batch->command_type == RCR::Item::Command::TYPE_PARTICLES) {
			const RCR::Item::CommandParticles* pt =
				reinterpret_cast<const RCR::Item::CommandParticles*>(p_batch->command);
			RID particles = pt->particles;
			mesh = RendererRD::ParticlesStorage::particles_get_draw_pass_mesh(particles, 0);

			ERR_BREAK(RendererRD::ParticlesStorage::particles_get_mode(particles) != RSE::PARTICLES_MODE_2D);
			RendererRD::ParticlesStorage::particles_request_process(particles);

			if (RendererRD::ParticlesStorage::particles_is_inactive(particles)) {
				break;
			}

			Renderer::redraw_request(); // Active particles means redraw request.

			int dpc = RendererRD::ParticlesStorage::particles_get_draw_passes(particles);
			if (dpc == 0) {
				break; // Nothing to draw.
			}

			RID uniform_set = RendererRD::ParticlesStorage::particles_get_instance_buffer_uniform_set(
				pt->particles, RendererRD::shader_default_version_rd_shader, TRANSFORMS_UNIFORM_SET);
			RD::draw_list_bind_uniform_set(p_draw_list, uniform_set, TRANSFORMS_UNIFORM_SET);
		}

		if (mesh.is_null()) {
			break;
		}

		uint32_t surf_count = RendererRD::MeshStorage::mesh_get_surface_count(mesh);

		for (uint32_t j = 0; j < surf_count; j++) {
			void* surface = RendererRD::MeshStorage::mesh_get_surface(mesh, j);

			RSE::PrimitiveType primitive =
				RendererRD::MeshStorage::mesh_surface_get_primitive(surface);
			ERR_CONTINUE(primitive < 0 || primitive >= RSE::PRIMITIVE_MAX);

			RID vertex_array;
			pipeline_key.variant = primitive == RSE::PRIMITIVE_POINTS
									   ? RendererRD::SHADER_VARIANT_ATTRIBUTES_POINTS
									   : RendererRD::SHADER_VARIANT_ATTRIBUTES;
			pipeline_key.render_primitive = _primitive_type_to_render_primitive(primitive);
			pipeline_key.vertex_format_id = RD::INVALID_FORMAT_ID;

			pipeline = _get_pipeline_specialization_or_ubershader(p_shader_data, pipeline_key,
				push_constant, mesh_instance, surface, j, &vertex_array);
			RD::draw_list_bind_render_pipeline(p_draw_list, pipeline);

			RD::draw_list_set_push_constant(p_draw_list, &push_constant, sizeof(push_constant));

			RID index_array = RendererRD::MeshStorage::mesh_surface_get_index_array(surface, 0);

			if (index_array.is_valid()) {
				RD::draw_list_bind_index_array(p_draw_list, index_array);
			}

			RD::draw_list_bind_vertex_array(p_draw_list, vertex_array);
			RD::draw_list_draw(p_draw_list, index_array.is_valid(), p_batch->mesh_instance_count);

			if (r_render_info) {
				(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
								   [RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME]++;
				(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
								   [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] +=
					_indices_to_primitives(primitive,
						RendererRD::MeshStorage::mesh_surface_get_vertices_drawn_count(surface)) *
					p_batch->mesh_instance_count;
				(*r_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_CANVAS]
								   [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME]++;
			}
		}
	} break;
	case RCR::Item::Command::TYPE_TRANSFORM:
	case RCR::Item::Command::TYPE_CLIP_IGNORE:
	case RCR::Item::Command::TYPE_ANIMATION_SLICE: {
		// Can ignore these as they only impact batch creation.
	} break;
	}
}

RendererRD::InstanceData* RendererCanvasRenderRD::new_instance_data(
	RendererRD::Batch& p_current_batch, const RendererRD::InstanceData& template_instance, bool p_use_push_data)
{
	RendererRD::InstanceData* instance_data = nullptr;

	if (unlikely(p_use_push_data)) {
		instance_data = &p_current_batch.push_data;
		// instance_count must be > 0 to indicate the batch has been used when calling _new_batch,
		// so we set a flag.
		p_current_batch.instance_count = PUSH_DATA_INSTANCE_COUNT;
	}
	else {
		// Return the intermediary instance data to prevent the caller from accidentally reading
		// write-combined memory pages, which has huge performance implications.
		instance_data = &RendererRD::state.intermediary_instance_data;
	}

	memcpy(instance_data, &template_instance, sizeof(RendererRD::InstanceData));
	return instance_data;
}

RendererRD::Batch* RendererCanvasRenderRD::_new_batch(bool& r_batch_broken)
{
	if (RendererRD::state.canvas_instance_batches.is_empty()) {
		RendererRD::Batch new_batch;
		// First try to reuse previous instance buffer if possible.
		if (RendererRD::state.prev_instance_data &&
			RendererRD::state.prev_instance_data_index < RendererRD::state.max_instances_per_buffer) {
			bool must_remap = RendererRD::state.instance_buffers.prepare_for_map(true);
			// must_remap will be false if we're preparing to map the buffer for the same frame and
			// can reuse the existing UMA buffer.
			if (!must_remap) {
				RendererRD::state.instance_data = RendererRD::state.prev_instance_data;
				RendererRD::state.instance_data_index = RendererRD::state.prev_instance_data_index;
			}
			RendererRD::state.prev_instance_data = nullptr;
			RendererRD::state.prev_instance_data_index = 0;
		}
		// This will still be a valid point when multiple calls to _render_batch_items
		// are made in the same draw call.
		if (RendererRD::state.instance_data == nullptr) {
			// If there is no existing instance buffer, we must allocate a new one.
			_allocate_instance_buffer();
		}
		else {
			// Otherwise, just use the existing one from where it last left off.
			new_batch.start = RendererRD::state.instance_data_index;
		}
		new_batch.instance_buffer = RendererRD::state.instance_buffers._get(0);
		RendererRD::state.canvas_instance_batches.push_back(new_batch);
		return RendererRD::state.canvas_instance_batches.ptr();
	}

	if (r_batch_broken ||
		RendererRD::state.canvas_instance_batches[RendererRD::state.current_batch_index].instance_count == 0) {
		return &RendererRD::state.canvas_instance_batches[RendererRD::state.current_batch_index];
	}

	r_batch_broken = true;

	// Copy the properties of the current batch, we will manually update the things that changed.
	RendererRD::Batch new_batch = RendererRD::state.canvas_instance_batches[RendererRD::state.current_batch_index];
	new_batch.instance_count = 0;
	new_batch.start = RendererRD::state.instance_data_index;
	memset(&new_batch.push_data, 0, sizeof(new_batch.push_data));
	RendererRD::state.current_batch_index++;
	RendererRD::state.canvas_instance_batches.push_back(new_batch);
	return &RendererRD::state.canvas_instance_batches[RendererRD::state.current_batch_index];
}

void RendererCanvasRenderRD::_add_to_batch(bool& r_batch_broken, RendererRD::Batch*& r_current_batch)
{
	DEV_ASSERT(r_current_batch->command_type == RCR::Item::Command::TYPE_RECT ||
			   r_current_batch->command_type == RCR::Item::Command::TYPE_NINEPATCH ||
			   r_current_batch->command_type == RCR::Item::Command::TYPE_PRIMITIVE);
	r_current_batch->instance_count++;
	memcpy(&RendererRD::state.instance_data[RendererRD::state.instance_data_index], &RendererRD::state.intermediary_instance_data,
		sizeof(RendererRD::InstanceData));
	RendererRD::state.instance_data_index++;
	if (RendererRD::state.instance_data_index >= RendererRD::state.max_instances_per_buffer) {
		RD::buffer_flush(r_current_batch->instance_buffer);
		RendererRD::state.instance_data = nullptr;
		_allocate_instance_buffer();
		RendererRD::state.instance_data_index = 0;
		r_batch_broken = false; // Force a new batch to be created
		r_current_batch = _new_batch(r_batch_broken);
		r_current_batch->instance_buffer = RendererRD::state.instance_buffers._get(0);
	}
}

void RendererCanvasRenderRD::_allocate_instance_buffer()
{
	RendererRD::state.instance_buffers.prepare_for_upload();
	RendererRD::state.instance_data =
		reinterpret_cast<RendererRD::InstanceData*>(RendererRD::state.instance_buffers.map_raw_for_upload(0));
}

void RendererCanvasRenderRD::_prepare_batch_texture_info(
	RID p_texture, RendererRD::TextureState& p_state, RendererRD::TextureInfo* p_info)
{
	if (p_texture.is_null()) {
		p_texture = default_canvas_texture;
	}

	RendererRD::TextureStorage::CanvasTextureInfo info =
		RendererRD::TextureStorage::canvas_texture_get_info(p_texture, p_state.texture_filter(),
			p_state.texture_repeat(), p_state.linear_colors(), p_state.texture_is_data());
	// something odd happened
	if (std::get<0>(info).is_null()) {
		_prepare_batch_texture_info(default_canvas_texture, p_state, p_info);
		return;
	}

	std::get<0>(*p_info) = p_state;
	std::get<1>(*p_info) = std::get<0>(info);
	std::get<2>(*p_info) = std::get<1>(info);
	std::get<3>(*p_info) = std::get<2>(info);
	std::get<4>(*p_info) = std::get<3>(info);

	// cache values to be copied to instance data
	if (std::get<5>(info).a < 0.999) {
		std::get<7>(*p_info) |= BATCH_FLAGS_DEFAULT_SPECULAR_MAP_USED;
	}

	if (std::get<7>(info)) {
		std::get<7>(*p_info) |= BATCH_FLAGS_DEFAULT_NORMAL_MAP_USED;
	}

	uint8_t a = uint8_t(CLAMP(std::get<5>(info).a * 255.0, 0.0, 255.0));
	uint8_t b = uint8_t(CLAMP(std::get<5>(info).b * 255.0, 0.0, 255.0));
	uint8_t g = uint8_t(CLAMP(std::get<5>(info).g * 255.0, 0.0, 255.0));
	uint8_t r = uint8_t(CLAMP(std::get<5>(info).r * 255.0, 0.0, 255.0));
	std::get<6>(*p_info) =
		uint32_t(a) << 24 | uint32_t(b) << 16 | uint32_t(g) << 8 | uint32_t(r);

	std::get<5>(*p_info) = Vector2(1.0 / float(std::get<4>(info).width), 1.0 / float(std::get<4>(info).height));
}

void RendererCanvasRenderRD::initialize()
{
	// preallocate slots for uniform set 3
	RendererRD::state.batch_texture_uniforms.resize(4);

	{ // shader variants
		String global_defines;
		global_defines += "#define MAX_LIGHTS " + itos(MAX_LIGHTS_PER_RENDER) + "\n";
		global_defines += "\n#define SAMPLERS_BINDING_FIRST_INDEX " +
						  itos(SAMPLERS_BINDING_FIRST_INDEX) + "\n";

		RendererRD::state.light_uniforms =
			memnew_arr(RendererRD::LightUniform, MAX_LIGHTS_PER_RENDER);
		Vector<String> variants;
		const uint32_t ubershader_iterations = 1;
		for (uint32_t ubershader = 0; ubershader < ubershader_iterations; ubershader++) {
			const String base_define = ubershader ? "\n#define UBERSHADER\n" : "";
			variants.push_back(base_define + ""); // SHADER_VARIANT_QUAD
			variants.push_back(base_define + "#define USE_NINEPATCH\n"); // SHADER_VARIANT_NINEPATCH
			variants.push_back(base_define + "#define USE_PRIMITIVE\n"); // SHADER_VARIANT_PRIMITIVE
			variants.push_back(base_define +
							   "#define USE_PRIMITIVE\n#define USE_POINT_SIZE\n"); // PRIMITIVE_POINTS
			variants.push_back(
				base_define + "#define USE_ATTRIBUTES\n"); // SHADER_VARIANT_ATTRIBUTES
			variants.push_back(base_define +
							   "#define USE_ATTRIBUTES\n#define USE_POINT_SIZE\n"); // ATTRIBUTES_POINTS
		}

		RendererRD::shader_canvas_shader.initialize(variants, global_defines, {}, {});

		RendererRD::shader_default_version_data = memnew(RendererRD::CanvasShaderData);
		RendererRD::shader_default_version_data->version =
			RendererRD::shader_canvas_shader.version_create();
		RendererRD::shader_default_version_data->blend_mode =
			RendererRD::MaterialStorage::ShaderData::BLEND_MODE_MIX;
		RendererRD::shader_default_version_rd_shader =
			RendererRD::shader_default_version_data->get_shader(
				RendererRD::SHADER_VARIANT_QUAD, false);
	}

	{
		// shader compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		std::get<0>(actions)["VERTEX"] = "vertex";
		std::get<0>(actions)["LIGHT_VERTEX"] = "light_vertex";
		std::get<0>(actions)["SHADOW_VERTEX"] = "shadow_vertex";
		std::get<0>(actions)["UV"] = "uv";
		std::get<0>(actions)["POINT_SIZE"] = "point_size";

		std::get<0>(actions)["MODEL_MATRIX"] = "model_matrix";
		std::get<0>(actions)["CANVAS_MATRIX"] = "canvas_data.canvas_transform";
		std::get<0>(actions)["SCREEN_MATRIX"] = "canvas_data.screen_transform";
		std::get<0>(actions)["TIME"] = "canvas_data.time";
		std::get<0>(actions)["PI"] = String::num(Math::PI);
		std::get<0>(actions)["TAU"] = String::num(Math::TAU);
		std::get<0>(actions)["E"] = String::num(Math::E);
		std::get<0>(actions)["AT_LIGHT_PASS"] = "false";
		std::get<0>(actions)["INSTANCE_CUSTOM"] = "instance_custom";

		std::get<0>(actions)["COLOR"] = "color";
		std::get<0>(actions)["NORMAL"] = "normal";
		std::get<0>(actions)["NORMAL_MAP"] = "normal_map";
		std::get<0>(actions)["NORMAL_MAP_DEPTH"] = "normal_map_depth";
		std::get<0>(actions)["TEXTURE"] = "color_texture";
		std::get<0>(actions)["TEXTURE_PIXEL_SIZE"] = "read_draw_data_color_texture_pixel_size";
		std::get<0>(actions)["NORMAL_TEXTURE"] = "normal_texture";
		std::get<0>(actions)["SPECULAR_SHININESS_TEXTURE"] = "specular_texture";
		std::get<0>(actions)["SPECULAR_SHININESS"] = "specular_shininess";
		std::get<0>(actions)["SCREEN_UV"] = "screen_uv";
		std::get<0>(actions)["REGION_RECT"] = "region_rect";
		std::get<0>(actions)["SCREEN_PIXEL_SIZE"] = "canvas_data.screen_pixel_size";
		std::get<0>(actions)["FRAGCOORD"] = "gl_FragCoord";
		std::get<0>(actions)["POINT_COORD"] = "gl_PointCoord";
		std::get<0>(actions)["INSTANCE_ID"] = "gl_InstanceIndex";
		std::get<0>(actions)["VERTEX_ID"] = "gl_VertexIndex";

		std::get<0>(actions)["CUSTOM0"] = "custom0";
		std::get<0>(actions)["CUSTOM1"] = "custom1";

		std::get<0>(actions)["LIGHT_POSITION"] = "light_position";
		std::get<0>(actions)["LIGHT_DIRECTION"] = "light_direction";
		std::get<0>(actions)["LIGHT_IS_DIRECTIONAL"] = "is_directional";
		std::get<0>(actions)["LIGHT_COLOR"] = "light_color";
		std::get<0>(actions)["LIGHT_ENERGY"] = "light_energy";
		std::get<0>(actions)["LIGHT"] = "light";
		std::get<0>(actions)["SHADOW_MODULATE"] = "shadow_modulate";

		std::get<0>(actions)["texture_sdf"] = "texture_sdf";
		std::get<0>(actions)["texture_sdf_normal"] = "texture_sdf_normal";
		std::get<0>(actions)["sdf_to_screen_uv"] = "sdf_to_screen_uv";
		std::get<0>(actions)["screen_uv_to_sdf"] = "screen_uv_to_sdf";

		std::get<2>(actions)["COLOR"] = "#define COLOR_USED\n";
		std::get<2>(actions)["SCREEN_UV"] = "#define SCREEN_UV_USED\n";
		std::get<2>(actions)["SCREEN_PIXEL_SIZE"] = "@SCREEN_UV";
		std::get<2>(actions)["NORMAL"] = "#define NORMAL_USED\n";
		std::get<2>(actions)["NORMAL_MAP"] = "#define NORMAL_MAP_USED\n";
		std::get<2>(actions)["SPECULAR_SHININESS"] = "#define SPECULAR_SHININESS_USED\n";
		std::get<2>(actions)["POINT_SIZE"] = "#define USE_POINT_SIZE\n";
		std::get<2>(actions)["CUSTOM0"] = "#define CUSTOM0_USED\n";
		std::get<2>(actions)["CUSTOM1"] = "#define CUSTOM1_USED\n";

		std::get<1>(actions)["skip_vertex_transform"] = "#define SKIP_TRANSFORM_USED\n";
		std::get<1>(actions)["unshaded"] = "#define MODE_UNSHADED\n";
		std::get<1>(actions)["light_only"] = "#define MODE_LIGHT_ONLY\n";
		std::get<1>(actions)["world_vertex_coords"] = "#define USE_WORLD_VERTEX_COORDS\n";

		std::get<3>(actions)["TEXTURE"] = "texture_sampler";
		std::get<3>(actions)["NORMAL_TEXTURE"] = "texture_sampler";
		std::get<3>(actions)["SPECULAR_SHININESS_TEXTURE"] = "texture_sampler";
		std::get<6>(actions) = 1;
		std::get<7>(actions) = MATERIAL_UNIFORM_SET;
		std::get<8>(actions) = "material.";
		std::get<4>(actions) = ShaderLanguage::FILTER_LINEAR;
		std::get<5>(actions) = ShaderLanguage::REPEAT_DISABLE;
		std::get<11>(actions) = 9;

		std::get<9>(actions) = "global_shader_uniforms.data";
		std::get<10>(actions) = "read_draw_data_instance_offset";

		RendererRD::shader_compiler.initialize(actions);
	}

	{ // shadow rendering
		Vector<String> versions;
		versions.push_back("\n#define MODE_SHADOW\n");
		versions.push_back("\n#define MODE_SHADOW\n#define POSITIONAL_SHADOW\n");
		versions.push_back("\n#define MODE_SDF\n");
		shadow_render_shader.initialize(versions);

		{
			Vector<RD::AttachmentFormat> attachments;

			RD::AttachmentFormat af_color;
			af_color.format = RDC::DATA_FORMAT_R32_SFLOAT;
			af_color.usage_flags =
				RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
			attachments.push_back(af_color);

			RD::AttachmentFormat af_depth;
			af_depth.format = RDC::DATA_FORMAT_D32_SFLOAT;
			af_depth.usage_flags = RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
			attachments.push_back(af_depth);

			shadow_render_framebuffer_format = RD::framebuffer_format_create(attachments);
		}

		{
			Vector<RD::AttachmentFormat> attachments;

			RD::AttachmentFormat af_color;
			af_color.format = RDC::DATA_FORMAT_R8_UNORM;
			af_color.usage_flags = RDC::TEXTURE_USAGE_SAMPLING_BIT |
								   RDC::TEXTURE_USAGE_STORAGE_BIT |
								   RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
			attachments.push_back(af_color);

			shadow_render_sdf_framebuffer_format = RD::framebuffer_format_create(attachments);
		}

		Vector<RDC::VertexAttribute> vf;
		RDC::VertexAttribute vd;
		vd.format = RDC::DATA_FORMAT_R32G32B32_SFLOAT;
		vd.stride = sizeof(float) * 3;
		vd.location = 0;
		vd.offset = 0;
		vf.push_back(vd);
		shadow_render_vertex_format = RD::vertex_format_create(vf);

		vd.format = RDC::DATA_FORMAT_R32G32_SFLOAT;
		vd.stride = sizeof(float) * 2;
		vf.write[0] = vd;
		shadow_render_sdf_vertex_format = RD::vertex_format_create(vf);

		shadow_render_shader_version = shadow_render_shader.version_create();

		for (int i = 0; i < 2; i++) {
			RDC::PipelineRasterizationState rs;
			RDC::PipelineDepthStencilState ds;
			ds.enable_depth_write = true;
			ds.enable_depth_test = true;
			ds.depth_compare_operator = RDC::COMPARE_OP_LESS;
			shadow_render_pipelines[i] = RD::render_pipeline_create(
				shadow_render_shader.version_get_shader(
					shadow_render_shader_version, ShadowRenderMode(i)),
				shadow_render_framebuffer_format, shadow_render_vertex_format,
				RDC::RENDER_PRIMITIVE_TRIANGLES, rs, RDC::PipelineMultisampleState(), ds,
				RDC::PipelineColorBlendState::create_disabled(), 0);
		}

		for (int i = 0; i < 2; i++) {
			shadow_render_sdf_pipelines[i] = RD::render_pipeline_create(
				shadow_render_shader.version_get_shader(
					shadow_render_shader_version, SHADOW_RENDER_MODE_SDF),
				shadow_render_sdf_framebuffer_format, shadow_render_sdf_vertex_format,
				i == 0 ? RDC::RENDER_PRIMITIVE_TRIANGLES : RDC::RENDER_PRIMITIVE_LINES,
				RDC::PipelineRasterizationState(), RDC::PipelineMultisampleState(),
				RDC::PipelineDepthStencilState(), RDC::PipelineColorBlendState::create_disabled(),
				0);
		}

		RD::shader_destroy_modules(shadow_render_shader.version_get_shader(
			shadow_render_shader_version, SHADOW_RENDER_MODE_DIRECTIONAL_SHADOW));
		RD::shader_destroy_modules(shadow_render_shader.version_get_shader(
			shadow_render_shader_version, SHADOW_RENDER_MODE_POSITIONAL_SHADOW));
		RD::shader_destroy_modules(shadow_render_shader.version_get_shader(
			shadow_render_shader_version, SHADOW_RENDER_MODE_SDF));
	}

	{ // bindings
		RendererRD::state.canvas_state_buffer =
			RD::uniform_buffer_create(sizeof(RendererRD::State::Buffer));
		RendererRD::state.lights_storage_buffer =
			RD::storage_buffer_create(sizeof(RendererRD::LightUniform) * MAX_LIGHTS_PER_RENDER);

		RDC::SamplerState shadow_sampler_state;
		shadow_sampler_state.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
		shadow_sampler_state.min_filter = RDC::SAMPLER_FILTER_NEAREST;
		shadow_sampler_state.repeat_u = RDC::SAMPLER_REPEAT_MODE_REPEAT;
		RendererRD::state.shadow_sampler = RD::sampler_create(shadow_sampler_state);
	}

	{
		RendererRD::polygon_buffers.second = 1;
	}

	{ // default index buffer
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
		RendererRD::shader_quad_index_buffer =
			RD::index_buffer_create(6, RDC::INDEX_BUFFER_FORMAT_UINT16, pv);
		RendererRD::shader_quad_index_array =
			RD::index_array_create(RendererRD::shader_quad_index_buffer, 0, 6);
	}

	{
		Vector<RDC::VertexAttribute> vf;
		uint32_t offset = 0;
		RDC::VertexAttribute vd;
		vd.format = RDC::DATA_FORMAT_R32G32B32A32_SFLOAT;
		vd.stride = sizeof(RendererRD::InstanceData);
		vd.frequency = RDC::VERTEX_FREQUENCY_INSTANCE;
		vd.location = 8;
		vd.binding = 0;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_A

		vd.location = 9;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_B

		vd.location = 10;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_C

		vd.location = 11;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_D

		vd.location = 12;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_E

		uint32_t attrib_F_index = vf.size();
		vd.location = 13;
		vd.offset = offset;
		offset += sizeof(float) * 4;
		vf.push_back(vd); // attrib_F (RECT, NINEPATCH)

		vd.format = RDC::DATA_FORMAT_R32G32B32A32_UINT;
		vd.location = 14;
		vd.offset = offset;
		offset += sizeof(uint32_t) * 4;
		vf.push_back(vd); // attrib_G

		vd.location = 15;
		vd.offset = offset;
		offset += sizeof(uint32_t) * 4;
		vf.push_back(vd); // attrib_H

		// RECT, NINEPATCH
		RendererRD::shader_quad_vertex_format_id = RD::vertex_format_create(vf);

		// PRIMITIVE
		vf.write[attrib_F_index].format = RDC::DATA_FORMAT_R32G32B32A32_UINT;
		RendererRD::shader_primitive_vertex_format_id = RD::vertex_format_create(vf);
	}

	{ // primitive
		primitive_arrays_index_array[0] =
			RD::index_array_create(RendererRD::shader_quad_index_buffer, 0, 1);
		primitive_arrays_index_array[1] =
			RD::index_array_create(RendererRD::shader_quad_index_buffer, 0, 2);
		primitive_arrays_index_array[2] =
			RD::index_array_create(RendererRD::shader_quad_index_buffer, 0, 3);
		primitive_arrays_index_array[3] =
			RD::index_array_create(RendererRD::shader_quad_index_buffer, 0, 6);
	}

	{
		// default shadow texture to keep uniform set happy
		RDC::TextureFormat tf;
		tf.texture_type = RDC::TEXTURE_TYPE_2D;
		tf.width = 4;
		tf.height = 4;
		tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT;
		tf.format = RDC::DATA_FORMAT_R32_SFLOAT;

		RendererRD::state.shadow_texture = RD::texture_create(tf, RDD::TextureView());
	}

	{
		Vector<RD::Uniform> uniforms;
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 0;
			u.append_id(RendererRD::MeshStorage::get_default_rd_storage_buffer());
			uniforms.push_back(u);
		}

		RendererRD::state.default_transforms_uniform_set = RD::uniform_set_create(
			uniforms, RendererRD::shader_default_version_rd_shader, TRANSFORMS_UNIFORM_SET);
	}

	default_canvas_texture = RendererRD::TextureStorage::canvas_texture_allocate();
	RendererRD::TextureStorage::canvas_texture_initialize(default_canvas_texture);

	RendererRD::TextureStorage::CanvasTextureInfo info =
		RendererRD::TextureStorage::canvas_texture_get_info(
			default_canvas_texture, default_filter, default_repeat, false, false);
	std::get<1>(default_texture_info) = std::get<0>(info);
	std::get<2>(default_texture_info) = std::get<1>(info);
	std::get<3>(default_texture_info) = std::get<2>(info);
	std::get<4>(default_texture_info) = std::get<3>(info);

	RendererRD::state.shadow_texture_size = 2048;

	RendererRD::MaterialStorage::shader_set_data_request_function(
		RendererRD::MaterialStorage::SHADER_TYPE_2D, _create_shader_funcs);
	RendererRD::MaterialStorage::material_set_data_request_function(
		RendererRD::MaterialStorage::SHADER_TYPE_2D, _create_material_funcs);

	RendererRD::state.time = 0;

	{
		default_canvas_group_shader = RendererRD::MaterialStorage::shader_allocate();
		RendererRD::MaterialStorage::shader_initialize(default_canvas_group_shader);

		RendererRD::MaterialStorage::shader_set_code(default_canvas_group_shader, R"(
// Default CanvasGroup shader.

shader_type canvas_item;
render_mode unshaded;

uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, filter_nearest;

void fragment() {
	vec4 c = textureLod(screen_texture, SCREEN_UV, 0.0);

	if (c.a > 0.0001) {
		c.rgb /= c.a;
	}

	COLOR *= c;
}
)");
		default_canvas_group_material = RendererRD::MaterialStorage::material_allocate();
		RendererRD::MaterialStorage::material_initialize(default_canvas_group_material);
		RendererRD::MaterialStorage::material_set_shader(
			default_canvas_group_material, default_canvas_group_shader);
	}

	{
		default_clip_children_shader = RendererRD::MaterialStorage::shader_allocate();
		RendererRD::MaterialStorage::shader_initialize(default_clip_children_shader);

		RendererRD::MaterialStorage::shader_set_code(default_clip_children_shader, R"(
// Default clip children shader.

shader_type canvas_item;
render_mode unshaded;

uniform sampler2D screen_texture : hint_screen_texture, repeat_disable, filter_nearest;

void fragment() {
	vec4 c = textureLod(screen_texture, SCREEN_UV, 0.0);
	COLOR.rgb = c.rgb;
}
)");
		default_clip_children_material = RendererRD::MaterialStorage::material_allocate();
		RendererRD::MaterialStorage::material_initialize(default_clip_children_material);
		RendererRD::MaterialStorage::material_set_shader(
			default_clip_children_material, default_clip_children_shader);
	}

	{
		uint32_t cache_size = 1024;
		rid_set_to_uniform_set.set_capacity(cache_size);
	}

	{
		RendererRD::state.max_instances_per_buffer = 16384;
		RendererRD::state.max_instance_buffer_size =
			RendererRD::state.max_instances_per_buffer * sizeof(RendererRD::InstanceData);
		RendererRD::state.canvas_instance_batches.reserve(200);
		RendererRD::state.instance_buffers.set_vertex_size(
			0, RendererRD::state.max_instance_buffer_size);
	}
}

void RendererCanvasRenderRD::finalize()
{
	if (default_canvas_group_material.is_valid()) {
		RendererRD::MaterialStorage::material_free(default_canvas_group_material);
		default_canvas_group_material = RID();
	}
	if (default_canvas_group_shader.is_valid()) {
		RendererRD::MaterialStorage::shader_free(default_canvas_group_shader);
		default_canvas_group_shader = RID();
	}

	if (default_clip_children_material.is_valid()) {
		RendererRD::MaterialStorage::material_free(default_clip_children_material);
		default_clip_children_material = RID();
	}
	if (default_clip_children_shader.is_valid()) {
		RendererRD::MaterialStorage::shader_free(default_clip_children_shader);
		default_clip_children_shader = RID();
	}

	{
		if (RendererRD::state.canvas_state_buffer.is_valid()) {
			RD::free_rid(RendererRD::state.canvas_state_buffer);
		}

		if (RendererRD::state.light_uniforms) {
			memdelete_arr(RendererRD::state.light_uniforms);
			RendererRD::state.light_uniforms = nullptr;
		}
		if (RendererRD::state.lights_storage_buffer.is_valid()) {
			RD::free_rid(RendererRD::state.lights_storage_buffer);
		}
	}

	// shadow rendering
	{
		if (shadow_render_shader_version.is_valid()) {
			shadow_render_shader.version_free(shadow_render_shader_version);
			shadow_render_shader_version = RID();
		}
		// this will also automatically clear all pipelines
		if (RendererRD::state.shadow_sampler.is_valid()) {
			RD::free_rid(RendererRD::state.shadow_sampler);
		}
	}

	// buffers
	{
		if (RendererRD::shader_quad_index_array.is_valid()) {
			RD::free_rid(RendererRD::shader_quad_index_array);
		}
		if (RendererRD::shader_quad_index_buffer.is_valid()) {
			RD::free_rid(RendererRD::shader_quad_index_buffer);
		}
		// primitives are erase by dependency
	}

	if (RendererRD::state.shadow_fb.is_valid()) {
		RD::free_rid(RendererRD::state.shadow_depth_texture);
	}
	if (RendererRD::state.shadow_texture.is_valid()) {
		RD::free_rid(RendererRD::state.shadow_texture);
	}

	if (RendererRD::state.shadow_occluder_buffer.is_valid()) {
		RD::free_rid(RendererRD::state.shadow_occluder_buffer);
	}

	RendererRD::state.instance_buffers.uninit();

	if (default_canvas_texture.is_valid()) {
		// Disable the callback, as we're tearing everything down
		RendererRD::TextureStorage::canvas_texture_set_invalidation_callback(
			default_canvas_texture, nullptr, nullptr);
		RendererRD::TextureStorage::canvas_texture_free(default_canvas_texture);
		default_canvas_texture = RID();
	}
	// pipelines don't need freeing, they are all gone after shaders are gone

	if (RendererRD::shader_default_version_data) {
		memdelete(RendererRD::shader_default_version_data);
		RendererRD::shader_default_version_data = nullptr;
	}
}

RID RendererCanvasRenderRD::_get_pipeline_specialization_or_ubershader(
	RendererRD::CanvasShaderData* p_shader_data, RendererRD::PipelineKey& r_pipeline_key,
	RendererRD::PushConstant& r_push_constant, RID p_mesh_instance, void* p_surface,
	uint32_t p_surface_index, RID* r_vertex_array)
{
	r_pipeline_key.ubershader = 0;

	const uint32_t ubershader_iterations = 1;
	while (r_pipeline_key.ubershader < ubershader_iterations) {
		if (r_vertex_array != nullptr) {
			uint64_t input_mask = p_shader_data->get_vertex_input_mask(
				r_pipeline_key.variant, r_pipeline_key.ubershader);
			if (p_mesh_instance.is_valid()) {
				RendererRD::MeshStorage::mesh_instance_surface_get_vertex_arrays_and_format(
					p_mesh_instance, p_surface_index, input_mask, false, false, *r_vertex_array,
					r_pipeline_key.vertex_format_id);
			}
			else {
				RendererRD::MeshStorage::mesh_surface_get_vertex_arrays_and_format(p_surface,
					input_mask, false, false, *r_vertex_array, r_pipeline_key.vertex_format_id);
			}
		}

		if (r_pipeline_key.ubershader) {
			r_push_constant.shader_specialization = r_pipeline_key.shader_specialization;
			r_pipeline_key.shader_specialization = {};
		}
		else {
			r_push_constant.shader_specialization = {};
		}

		bool wait_for_compilation = r_pipeline_key.ubershader || ubershader_iterations == 1;
		RSE::PipelineSource source = RSE::PIPELINE_SOURCE_CANVAS;
		RID pipeline = p_shader_data->pipeline_hash_map.get_pipeline(
			r_pipeline_key, r_pipeline_key.hash(), wait_for_compilation, source);
		if (pipeline.is_valid()) {
			return pipeline;
		}

		r_pipeline_key.ubershader++;
	}

	return RID();
}

RID RendererRD::CanvasShaderData::get_shader(
	ShaderVariant p_shader_variant, bool p_ubershader) const
{
	if (version.is_valid()) {
		uint32_t variant_index = p_shader_variant + (p_ubershader ? SHADER_VARIANT_MAX : 0);
		MutexLock lock(shader_mutex);
		return shader_canvas_shader.version_get_shader(version, variant_index);
	}
	else {
		return RID();
	}
}

RendererRD::CanvasShaderData::~CanvasShaderData()
{
	pipeline_hash_map.clear_pipelines();

	if (version.is_valid()) {
		MutexLock lock(shader_mutex);
		shader_canvas_shader.version_free(version);
	}
}

void RendererCanvasRenderRD::light_update_shadow(RID p_light, int p_shadow_index,
	const Transform2D& p_light_xform, int p_light_mask, float p_near, float p_far,
	LightOccluderInstance* p_occluders, const Rect2& p_light_rect)
{
}

void RendererCanvasRenderRD::light_update_directional_shadow(RID p_light, int p_shadow_index,
	const Transform2D& p_light_xform, int p_light_mask, float p_cull_distance,
	const Rect2& p_clip_rect, LightOccluderInstance* p_occluders)
{
}

void RendererCanvasRenderRD::render_sdf(
	RID p_render_target, LightOccluderInstance* p_occluders)
{
}

void RendererRD::CanvasShaderData::set_code(const String& p_code)
{
	code = p_code;
	ubo_size = 0;
	uniforms.clear();
	uses_screen_texture = false;
	uses_screen_texture_mipmaps = false;
	uses_sdf = false;
	uses_time = false;
	_clear_vertex_input_mask_cache();

	if (code.is_empty()) {
		return;
	}

	ShaderCompiler::GeneratedCode gen_code;

	blend_mode = BLEND_MODE_MIX;

	ShaderCompiler::IdentifierActions actions;
	std::get<0>(actions)["vertex"] = ShaderCompiler::STAGE_VERTEX;
	std::get<0>(actions)["fragment"] = ShaderCompiler::STAGE_FRAGMENT;
	std::get<0>(actions)["light"] = ShaderCompiler::STAGE_FRAGMENT;

	std::get<1>(actions)["blend_add"] = Pair<int*, int>(&blend_mode, BLEND_MODE_ADD);
	std::get<1>(actions)["blend_mix"] = Pair<int*, int>(&blend_mode, BLEND_MODE_MIX);
	std::get<1>(actions)["blend_sub"] = Pair<int*, int>(&blend_mode, BLEND_MODE_SUB);
	std::get<1>(actions)["blend_mul"] = Pair<int*, int>(&blend_mode, BLEND_MODE_MUL);
	std::get<1>(actions)["blend_premul_alpha"] =
		Pair<int*, int>(&blend_mode, BLEND_MODE_PREMULTIPLIED_ALPHA);
	std::get<1>(actions)["blend_disabled"] =
		Pair<int*, int>(&blend_mode, BLEND_MODE_DISABLED);

	std::get<3>(actions)["texture_sdf"] = &uses_sdf;
	std::get<3>(actions)["texture_sdf_normal"] = &uses_sdf;
	std::get<3>(actions)["TIME"] = &uses_time;

	std::get<7>(actions) = &uniforms;

	MutexLock lock(shader_mutex);

	Error err = shader_compiler.compile(RSE::SHADER_CANVAS_ITEM, code, &actions, path, gen_code);
	if (err != OK) {
		if (version.is_valid()) {
			shader_canvas_shader.version_free(version);
			version = RID();
		}
		ERR_FAIL_MSG("Shader compilation failed.");
	}

	uses_screen_texture_mipmaps = std::get<10>(gen_code);
	uses_screen_texture = std::get<11>(gen_code);

	pipeline_hash_map.clear_pipelines();

	if (version.is_null()) {
		version = shader_canvas_shader.version_create(false);
	}

	shader_canvas_shader.version_set_code(version, std::get<6>(gen_code), std::get<4>(gen_code),
		std::get<5>(gen_code)[ShaderCompiler::STAGE_VERTEX],
		std::get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], std::get<0>(gen_code));

	ubo_size = std::get<3>(gen_code);
	ubo_offsets = std::get<2>(gen_code);
	texture_uniforms = std::get<1>(gen_code);
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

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
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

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

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "main/splash.gen.h"
#include "servers/display/display_server.h"

#ifndef XR_DISABLED
#include "servers/display/display_server.h"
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

#include "servers/display/display_server.h"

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

#include "servers/display/display_server.h"

#ifdef METAL_ENABLED
#include "servers/display/display_server.h"

#include <MetalFX/MetalFX.hpp>
#endif

#ifndef _MSC_VER
#include <cwchar>
#define wcscpy_s wcscpy
#endif

using namespace RendererRD;

/* FSR */

FSR::~FSR()
{
	pipeline.free();
	fsr_shader.version_free(shader_version);
}

void RendererRD::FSR::ensure_context(Ref<RenderSceneBuffersRD> p_render_buffers) {}

void RendererRD::FSR::process(
	Ref<RenderSceneBuffersRD> p_buffers, RID p_color_image, RID p_dst_image)
{
}

FSR::FSR()
{
	Vector<String> modes;
	modes.push_back("\n");
	modes.push_back("\n#define SAMPLE_SLOW_FALLBACK\n");

	fsr_shader.initialize(modes);
	shader_version = fsr_shader.version_create();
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



MFXSpatialEffect::MFXSpatialEffect() {}

MFXSpatialEffect::~MFXSpatialEffect() {}

void MFXSpatialEffect::callback(
	RDD* p_driver, RDD::CommandBufferID p_command_buffer, CallbackArgs* p_userdata)
{
	MDCommandBufferBase* obj = (MDCommandBufferBase*)(p_command_buffer.id);
	obj->end();

	MTL::Texture* src_texture = reinterpret_cast<MTL::Texture*>(std::get<2>(*p_userdata).id);
	MTL::Texture* dst_texture = reinterpret_cast<MTL::Texture*>(std::get<3>(*p_userdata).id);

	MTLFX::SpatialScalerBase* scaler = std::get<1>(*p_userdata);
	scaler->setColorTexture(src_texture);
	scaler->setOutputTexture(dst_texture);
	MTLFX::SpatialScaler* s = static_cast<MTLFX::SpatialScaler*>(scaler);
	MTL3::MDCommandBuffer* cmd = (MTL3::MDCommandBuffer*)(p_command_buffer.id);
	s->encodeToCommandBuffer(cmd->get_command_buffer());
	obj->retain_resource(scaler);

	free_callback_args(&p_userdata);
}

void MFXSpatialEffect::ensure_context(Ref<RenderSceneBuffersRD> p_render_buffers)
{
	p_render_buffers->ensure_mfx(this);
}

void MFXSpatialEffect::process(Ref<RenderSceneBuffersRD> p_render_buffers, RID p_src, RID p_dst)
{
	MFXSpatialContext* ctx = p_render_buffers->get_mfx_spatial_context();
	DEV_ASSERT(ctx); // this should have been done by the caller via ensure_context

	CallbackArgs* userdata = args_allocator.alloc(this, ctx,
		RDD::TextureID(RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, p_src)),
		RDD::TextureID(RD::get_driver_resource(RDC::DRIVER_RESOURCE_TEXTURE, p_dst)));
	RD::CallbackResource res[2] = {
		RD::CallbackResource(p_src, Pair<RD::CallbackResourceType, RD::CallbackResourceUsage>(RD::CALLBACK_RESOURCE_TYPE_TEXTURE, RD::CALLBACK_RESOURCE_USAGE_TEXTURE_SAMPLE)),
		RD::CallbackResource(p_dst, Pair<RD::CallbackResourceType, RD::CallbackResourceUsage>(RD::CALLBACK_RESOURCE_TYPE_TEXTURE, RD::CALLBACK_RESOURCE_USAGE_STORAGE_IMAGE_READ_WRITE))};
	RD::driver_callback_add((RDD::DriverCallback)MFXSpatialEffect::callback, userdata,
		VectorView<RD::CallbackResource>(res, 2));
}

MFXSpatialContext* MFXSpatialEffect::create_context(CreateParams p_params) const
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

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h" // IWYU pragma: keep. RENDER_TIMESTAMP macro uses RSG.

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
	SpatialUpscaler* spatial_upscaler = nullptr;
	if (can_use_effects) {
		if (scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_FSR) {
			spatial_upscaler = data->fsr;
		}
		else if (scale_mode == RSE::VIEWPORT_SCALING_3D_MODE_METALFX_SPATIAL) {
#if METAL_ENABLED
			spatial_upscaler = mfx_spatial;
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
	data->fsr = memnew(RendererRD::FSR);
	if (is_vrs_supported()) {
		data->vrs = memnew(RendererRD::VRS);
	}
	data->resolve_effects = memnew(RendererRD::Resolve(false));
#ifdef METAL_ENABLED
	data->mfx_spatial = memnew(RendererRD::MFXSpatialEffect);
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

