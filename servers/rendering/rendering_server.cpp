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

