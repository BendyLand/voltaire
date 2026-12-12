/**************************************************************************/
/*  scene_meshes_fonts.cpp                                                */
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

#include "core/typedefs.h"
#include "core/version_generated.gen.h"
#include "core/os/memory.h"
#include "core/os/mutex.h"
#include "core/os/condition_variable.h"
#include "core/os/os.h"
#include "core/string/ustring.h"
#include "core/math/vector2.h"
#include "core/templates/rb_set.h"
#include "core/io/file_access.h"
#include "core/io/net_socket.h"
#include "core/io/packet_peer_dtls.h"
#include "core/io/packet_peer_udp.h"
#include "core/io/ip.h"
#include "servers/display/display_server.h"
#include "scene/main/scene_tree.h"

void MeshConvexDecompositionSettings::set_max_concavity(real_t p_max_concavity)
{
	max_concavity = CLAMP(p_max_concavity, 0.001, 1.0);
}

real_t MeshConvexDecompositionSettings::get_max_concavity() const { return max_concavity; }

void MeshConvexDecompositionSettings::set_symmetry_planes_clipping_bias(
	real_t p_symmetry_planes_clipping_bias)
{
	symmetry_planes_clipping_bias = CLAMP(p_symmetry_planes_clipping_bias, 0.0, 1.0);
}

real_t MeshConvexDecompositionSettings::get_symmetry_planes_clipping_bias() const
{
	return symmetry_planes_clipping_bias;
}

void MeshConvexDecompositionSettings::set_revolution_axes_clipping_bias(
	real_t p_revolution_axes_clipping_bias)
{
	revolution_axes_clipping_bias = CLAMP(p_revolution_axes_clipping_bias, 0.0, 1.0);
}

real_t MeshConvexDecompositionSettings::get_revolution_axes_clipping_bias() const
{
	return revolution_axes_clipping_bias;
}

void MeshConvexDecompositionSettings::set_min_volume_per_convex_hull(
	real_t p_min_volume_per_convex_hull)
{
	min_volume_per_convex_hull = CLAMP(p_min_volume_per_convex_hull, 0.0001, 0.01);
}

real_t MeshConvexDecompositionSettings::get_min_volume_per_convex_hull() const
{
	return min_volume_per_convex_hull;
}

void MeshConvexDecompositionSettings::set_resolution(uint32_t p_resolution)
{
	resolution = p_resolution < 10'000 ? 10'000 : (p_resolution > 100'000 ? 100'000 : p_resolution);
}

uint32_t MeshConvexDecompositionSettings::get_resolution() const { return resolution; }

void MeshConvexDecompositionSettings::set_max_num_vertices_per_convex_hull(
	uint32_t p_max_num_vertices_per_convex_hull)
{
	max_num_vertices_per_convex_hull =
		p_max_num_vertices_per_convex_hull < 4
			? 4
			: (p_max_num_vertices_per_convex_hull > 1024 ? 1024
														 : p_max_num_vertices_per_convex_hull);
}

uint32_t MeshConvexDecompositionSettings::get_max_num_vertices_per_convex_hull() const
{
	return max_num_vertices_per_convex_hull;
}

void MeshConvexDecompositionSettings::set_plane_downsampling(uint32_t p_plane_downsampling)
{
	plane_downsampling =
		p_plane_downsampling < 1 ? 1 : (p_plane_downsampling > 16 ? 16 : p_plane_downsampling);
}

uint32_t MeshConvexDecompositionSettings::get_plane_downsampling() const
{
	return plane_downsampling;
}

void MeshConvexDecompositionSettings::set_convex_hull_downsampling(
	uint32_t p_convex_hull_downsampling)
{
	convex_hull_downsampling =
		p_convex_hull_downsampling < 1
			? 1
			: (p_convex_hull_downsampling > 16 ? 16 : p_convex_hull_downsampling);
}

uint32_t MeshConvexDecompositionSettings::get_convex_hull_downsampling() const
{
	return convex_hull_downsampling;
}

void MeshConvexDecompositionSettings::set_normalize_mesh(bool p_normalize_mesh)
{
	normalize_mesh = p_normalize_mesh;
}

bool MeshConvexDecompositionSettings::get_normalize_mesh() const { return normalize_mesh; }

void MeshConvexDecompositionSettings::set_mode(Mode p_mode) { mode = p_mode; }

MeshConvexDecompositionSettings::Mode MeshConvexDecompositionSettings::get_mode() const
{
	return mode;
}

void MeshConvexDecompositionSettings::set_convex_hull_approximation(
	bool p_convex_hull_approximation)
{
	convex_hull_approximation = p_convex_hull_approximation;
}

bool MeshConvexDecompositionSettings::get_convex_hull_approximation() const
{
	return convex_hull_approximation;
}

void MeshConvexDecompositionSettings::set_max_convex_hulls(uint32_t p_max_convex_hulls)
{
	max_convex_hulls =
		p_max_convex_hulls < 1 ? 1 : (p_max_convex_hulls > 32 ? 32 : p_max_convex_hulls);
}

uint32_t MeshConvexDecompositionSettings::get_max_convex_hulls() const { return max_convex_hulls; }

void MeshConvexDecompositionSettings::set_project_hull_vertices(bool p_project_hull_vertices)
{
	project_hull_vertices = p_project_hull_vertices;
}

bool MeshConvexDecompositionSettings::get_project_hull_vertices() const
{
	return project_hull_vertices;
}

#ifndef PHYSICS_3D_DISABLED
Mesh::ConvexDecompositionFunc Mesh::convex_decomposition_function = nullptr;
#endif // PHYSICS_3D_DISABLED

void Mesh::generate_debug_mesh_lines(Vector<Vector3>& r_lines)
{
	if (debug_lines.size() > 0) {
		r_lines = debug_lines;
		return;
	}

	Ref<TriangleMesh> tm = generate_triangle_mesh();
	if (tm.is_null()) {
		return;
	}

	Vector<int> triangle_indices;
	tm->get_indices(&triangle_indices);
	const int triangles_num = tm->get_triangles().size();
	Vector<Vector3> vertices = tm->get_vertices();

	debug_lines.resize(tm->get_triangles().size() * 6); // 3 lines x 2 points each line

	const int* ind_r = triangle_indices.ptr();
	const Vector3* ver_r = vertices.ptr();
	for (int j = 0, x = 0, i = 0; i < triangles_num; j += 6, x += 3, ++i) {
		// Triangle line 1
		debug_lines.write[j + 0] = ver_r[ind_r[x + 0]];
		debug_lines.write[j + 1] = ver_r[ind_r[x + 1]];

		// Triangle line 2
		debug_lines.write[j + 2] = ver_r[ind_r[x + 1]];
		debug_lines.write[j + 3] = ver_r[ind_r[x + 2]];

		// Triangle line 3
		debug_lines.write[j + 4] = ver_r[ind_r[x + 2]];
		debug_lines.write[j + 5] = ver_r[ind_r[x + 0]];
	}

	r_lines = debug_lines;
}

void Mesh::generate_debug_mesh_indices(Vector<Vector3>& r_points)
{
	Ref<TriangleMesh> tm = generate_triangle_mesh();
	if (tm.is_null()) {
		return;
	}

	Vector<Vector3> vertices = tm->get_vertices();

	int vertices_size = vertices.size();
	r_points.resize(vertices_size);
	for (int i = 0; i < vertices_size; ++i) {
		r_points.write[i] = vertices[i];
	}
}

Vector<Face3> Mesh::get_faces() const
{
	Ref<TriangleMesh> tm = generate_triangle_mesh();
	if (tm.is_valid()) {
		return tm->get_faces();
	}
	return Vector<Face3>();
}

Vector<Face3> Mesh::get_surface_faces(int p_surface) const
{
	Ref<TriangleMesh> tm = generate_surface_triangle_mesh(p_surface);
	if (tm.is_valid()) {
		return tm->get_faces();
	}
	return Vector<Face3>();
}

#ifndef PHYSICS_3D_DISABLED

Ref<Shape3D> Mesh::create_trimesh_shape() const
{
	Vector<Face3> faces = get_faces();
	if (faces.is_empty()) {
		return Ref<Shape3D>();
	}

	Vector<Vector3> face_points;
	face_points.resize(faces.size() * 3);

	for (int i = 0; i < face_points.size(); i += 3) {
		Face3 f = faces.get(i / 3);
		face_points.set(i, f.vertex[0]);
		face_points.set(i + 1, f.vertex[1]);
		face_points.set(i + 2, f.vertex[2]);
	}

	Ref<Shape3D> shape = memnew(Shape3D(Shape3D::SHAPE_CONCAVE_POLYGON));
	shape->set_faces(face_points);
	return shape;
}
#endif // PHYSICS_3D_DISABLED

void Mesh::set_lightmap_size_hint(const Size2i& p_size) { lightmap_size_hint = p_size; }

Size2i Mesh::get_lightmap_size_hint() const { return lightmap_size_hint; }

Ref<Resource> Mesh::create_placeholder() const
{
	Ref<PlaceholderMesh> placeholder;
	placeholder.instantiate();
	placeholder->set_aabb(get_aabb());
	return placeholder;
}

void Mesh::clear_cache() const
{
	triangle_mesh.unref();
	debug_lines.clear();
}

#ifndef PHYSICS_3D_DISABLED
Vector<Ref<Shape3D>> Mesh::convex_decompose(
	const Ref<MeshConvexDecompositionSettings>& p_settings) const
{
	ERR_FAIL_NULL_V(convex_decomposition_function, Vector<Ref<Shape3D>>());

	Ref<TriangleMesh> tm = generate_triangle_mesh();
	ERR_FAIL_COND_V(tm.is_null(), Vector<Ref<Shape3D>>());

	const Vector<TriangleMesh::Triangle>& triangles = tm->get_triangles();
	int triangle_count = triangles.size();

	Vector<uint32_t> indices;
	{
		indices.resize(triangle_count * 3);
		uint32_t* w = indices.ptrw();
		for (int i = 0; i < triangle_count; i++) {
			for (int j = 0; j < 3; j++) {
				w[i * 3 + j] = triangles[i].indices[j];
			}
		}
	}

	const Vector<Vector3>& vertices = tm->get_vertices();
	int vertex_count = vertices.size();

	Vector<Vector<Vector3>> decomposed = convex_decomposition_function(
		(real_t*)vertices.ptr(), vertex_count, indices.ptr(), triangle_count, p_settings, nullptr);

	Vector<Ref<Shape3D>> ret;

	for (int i = 0; i < decomposed.size(); i++) {
		Ref<Shape3D> shape = memnew(Shape3D(Shape3D::SHAPE_CONVEX_POLYGON));
		shape->set_points(decomposed[i]);
		ret.push_back(shape);
	}

	return ret;
}
#endif // PHYSICS_3D_DISABLED

int Mesh::get_builtin_bind_pose_count() const { return 0; }

Transform3D Mesh::get_builtin_bind_pose(int p_index) const { return Transform3D(); }

Mesh::Mesh() {}

enum OldArrayType
{
	OLD_ARRAY_VERTEX,
	OLD_ARRAY_NORMAL,
	OLD_ARRAY_TANGENT,
	OLD_ARRAY_COLOR,
	OLD_ARRAY_TEX_UV,
	OLD_ARRAY_TEX_UV2,
	OLD_ARRAY_BONES,
	OLD_ARRAY_WEIGHTS,
	OLD_ARRAY_INDEX,
	OLD_ARRAY_MAX,
};

enum OldArrayFormat
{
	/* OLD_ARRAY FORMAT FLAGS */
	OLD_ARRAY_FORMAT_VERTEX = 1 << OLD_ARRAY_VERTEX, // mandatory
	OLD_ARRAY_FORMAT_NORMAL = 1 << OLD_ARRAY_NORMAL,
	OLD_ARRAY_FORMAT_TANGENT = 1 << OLD_ARRAY_TANGENT,
	OLD_ARRAY_FORMAT_COLOR = 1 << OLD_ARRAY_COLOR,
	OLD_ARRAY_FORMAT_TEX_UV = 1 << OLD_ARRAY_TEX_UV,
	OLD_ARRAY_FORMAT_TEX_UV2 = 1 << OLD_ARRAY_TEX_UV2,
	OLD_ARRAY_FORMAT_BONES = 1 << OLD_ARRAY_BONES,
	OLD_ARRAY_FORMAT_WEIGHTS = 1 << OLD_ARRAY_WEIGHTS,
	OLD_ARRAY_FORMAT_INDEX = 1 << OLD_ARRAY_INDEX,

	OLD_ARRAY_COMPRESS_BASE = (OLD_ARRAY_INDEX + 1),
	OLD_ARRAY_COMPRESS_VERTEX =
		1 << (OLD_ARRAY_VERTEX + (int32_t)OLD_ARRAY_COMPRESS_BASE), // mandatory
	OLD_ARRAY_COMPRESS_NORMAL = 1 << (OLD_ARRAY_NORMAL + (int32_t)OLD_ARRAY_COMPRESS_BASE),
	OLD_ARRAY_COMPRESS_TANGENT = 1 << (OLD_ARRAY_TANGENT + (int32_t)OLD_ARRAY_COMPRESS_BASE),
	OLD_ARRAY_COMPRESS_COLOR = 1 << (OLD_ARRAY_COLOR + (int32_t)OLD_ARRAY_COMPRESS_BASE),
	OLD_ARRAY_COMPRESS_TEX_UV = 1 << (OLD_ARRAY_TEX_UV + (int32_t)OLD_ARRAY_COMPRESS_BASE),
	OLD_ARRAY_COMPRESS_TEX_UV2 = 1 << (OLD_ARRAY_TEX_UV2 + (int32_t)OLD_ARRAY_COMPRESS_BASE),
	OLD_ARRAY_COMPRESS_BONES = 1 << (OLD_ARRAY_BONES + (int32_t)OLD_ARRAY_COMPRESS_BASE),
	OLD_ARRAY_COMPRESS_WEIGHTS = 1 << (OLD_ARRAY_WEIGHTS + (int32_t)OLD_ARRAY_COMPRESS_BASE),
	OLD_ARRAY_COMPRESS_INDEX = 1 << (OLD_ARRAY_INDEX + (int32_t)OLD_ARRAY_COMPRESS_BASE),

	OLD_ARRAY_FLAG_USE_2D_VERTICES = OLD_ARRAY_COMPRESS_INDEX << 1,
	OLD_ARRAY_FLAG_USE_16_BIT_BONES = OLD_ARRAY_COMPRESS_INDEX << 2,
	OLD_ARRAY_FLAG_USE_DYNAMIC_UPDATE = OLD_ARRAY_COMPRESS_INDEX << 3,
	OLD_ARRAY_FLAG_USE_OCTAHEDRAL_COMPRESSION = OLD_ARRAY_COMPRESS_INDEX << 4,
};

#ifndef DISABLE_DEPRECATED

static Mesh::PrimitiveType _old_primitives[7] = {Mesh::PRIMITIVE_POINTS, Mesh::PRIMITIVE_LINES,
	Mesh::PRIMITIVE_LINE_STRIP, Mesh::PRIMITIVE_LINES, Mesh::PRIMITIVE_TRIANGLES,
	Mesh::PRIMITIVE_TRIANGLE_STRIP, Mesh::PRIMITIVE_TRIANGLE_STRIP};
#endif // DISABLE_DEPRECATED

void _fix_array_compatibility(const Vector<uint8_t>& p_src, uint64_t p_old_format,
	uint64_t p_new_format, uint32_t p_elements, Vector<uint8_t>& vertex_data,
	Vector<uint8_t>& attribute_data, Vector<uint8_t>& skin_data)
{
	uint32_t dst_vertex_stride;
	uint32_t dst_normal_tangent_stride;
	uint32_t dst_attribute_stride;
	uint32_t dst_skin_stride;
	uint32_t dst_offsets[Mesh::ARRAY_MAX];
	Renderer::mesh_surface_make_offsets_from_format(
		p_new_format & (~RSE::ARRAY_FORMAT_INDEX), p_elements, 0, dst_offsets, dst_vertex_stride,
		dst_normal_tangent_stride, dst_attribute_stride, dst_skin_stride);

	vertex_data.resize((dst_vertex_stride + dst_normal_tangent_stride) * p_elements);
	attribute_data.resize(dst_attribute_stride * p_elements);
	skin_data.resize(dst_skin_stride * p_elements);

	uint8_t* dst_vertex_ptr = vertex_data.ptrw();
	uint8_t* dst_attribute_ptr = attribute_data.ptrw();
	uint8_t* dst_skin_ptr = skin_data.ptrw();

	const uint8_t* src_vertex_ptr = p_src.ptr();
	uint32_t src_vertex_stride = p_src.size() / p_elements;

	uint32_t src_offset = 0;
	for (uint32_t j = 0; j < OLD_ARRAY_INDEX; j++) {
		if (!(p_old_format & (1ULL << j))) {
			continue;
		}
		switch (j) {
		case OLD_ARRAY_VERTEX: {
			if (p_old_format & OLD_ARRAY_FLAG_USE_2D_VERTICES) {
				if (p_old_format & OLD_ARRAY_COMPRESS_VERTEX) {
					for (uint32_t i = 0; i < p_elements; i++) {
						const uint16_t* src =
							(const uint16_t*)&src_vertex_ptr[i * src_vertex_stride];
						float* dst = (float*)&dst_vertex_ptr[i * dst_vertex_stride];
						dst[0] = Math::half_to_float(src[0]);
						dst[1] = Math::half_to_float(src[1]);
					}
					src_offset += sizeof(uint16_t) * 2;
				}
				else {
					for (uint32_t i = 0; i < p_elements; i++) {
						const float* src = (const float*)&src_vertex_ptr[i * src_vertex_stride];
						float* dst = (float*)&dst_vertex_ptr[i * dst_vertex_stride];
						dst[0] = src[0];
						dst[1] = src[1];
					}
					src_offset += sizeof(float) * 2;
				}
			}
			else {
				if (p_old_format & OLD_ARRAY_COMPRESS_VERTEX) {
					for (uint32_t i = 0; i < p_elements; i++) {
						const uint16_t* src =
							(const uint16_t*)&src_vertex_ptr[i * src_vertex_stride];
						float* dst = (float*)&dst_vertex_ptr[i * dst_vertex_stride];
						dst[0] = Math::half_to_float(src[0]);
						dst[1] = Math::half_to_float(src[1]);
						dst[2] = Math::half_to_float(src[2]);
					}
					src_offset += sizeof(uint16_t) * 4; //+pad
				}
				else {
					for (uint32_t i = 0; i < p_elements; i++) {
						const float* src = (const float*)&src_vertex_ptr[i * src_vertex_stride];
						float* dst = (float*)&dst_vertex_ptr[i * dst_vertex_stride];
						dst[0] = src[0];
						dst[1] = src[1];
						dst[2] = src[2];
					}
					src_offset += sizeof(float) * 3;
				}
			}
		} break;
		case OLD_ARRAY_NORMAL: {
			if (p_old_format & OLD_ARRAY_FLAG_USE_OCTAHEDRAL_COMPRESSION) {
				if ((p_old_format & OLD_ARRAY_COMPRESS_NORMAL) &&
					(p_old_format & OLD_ARRAY_FORMAT_TANGENT) &&
					(p_old_format & OLD_ARRAY_COMPRESS_TANGENT)) {
					for (uint32_t i = 0; i < p_elements; i++) {
						const int8_t* src =
							(const int8_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
						uint16_t* dst = (uint16_t*)&dst_vertex_ptr[i * dst_normal_tangent_stride +
																   dst_offsets[Mesh::ARRAY_NORMAL]];

						// 4.x requires biasing the octahedron components to a 0.0 <-> 1.0 range,
						// whereas in 3.x they were stored in the -1.0 <-> 1.0 range
						dst[0] = (uint16_t)CLAMP((src[0] / 127.0f * .5f + .5f) * 65535, 0, 65535);
						dst[1] = (uint16_t)CLAMP((src[1] / 127.0f * .5f + .5f) * 65535, 0, 65535);
					}
					src_offset += sizeof(int8_t) * 2;
				}
				else {
					for (uint32_t i = 0; i < p_elements; i++) {
						const int16_t* src =
							(const int16_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
						uint16_t* dst = (uint16_t*)&dst_vertex_ptr[i * dst_normal_tangent_stride +
																   dst_offsets[Mesh::ARRAY_NORMAL]];

						dst[0] = (uint16_t)CLAMP((src[0] / 32767.0f * .5f + .5f) * 65535, 0, 65535);
						dst[1] = (uint16_t)CLAMP((src[1] / 32767.0f * .5f + .5f) * 65535, 0, 65535);
					}
					src_offset += sizeof(int16_t) * 2;
				}
			}
			else { // No Octahedral compression
				if (p_old_format & OLD_ARRAY_COMPRESS_NORMAL) {
					for (uint32_t i = 0; i < p_elements; i++) {
						const int8_t* src =
							(const int8_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
						const Vector3 original_normal(
							src[0] / 127.0f, src[1] / 127.0f, src[2] / 127.0f);
						Vector2 res = original_normal.octahedron_encode();

						uint16_t* dst = (uint16_t*)&dst_vertex_ptr[i * dst_normal_tangent_stride +
																   dst_offsets[Mesh::ARRAY_NORMAL]];
						dst[0] = (uint16_t)CLAMP(res.x * 65535, 0, 65535);
						dst[1] = (uint16_t)CLAMP(res.y * 65535, 0, 65535);
					}
					src_offset += sizeof(uint8_t) * 4; // 1 byte padding
				}
				else {
					for (uint32_t i = 0; i < p_elements; i++) {
						const float* src =
							(const float*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
						const Vector3 original_normal(src[0], src[1], src[2]);
						Vector2 res = original_normal.octahedron_encode();

						uint16_t* dst = (uint16_t*)&dst_vertex_ptr[i * dst_normal_tangent_stride +
																   dst_offsets[Mesh::ARRAY_NORMAL]];
						dst[0] = (uint16_t)CLAMP(res.x * 65535, 0, 65535);
						dst[1] = (uint16_t)CLAMP(res.y * 65535, 0, 65535);
					}
					src_offset += sizeof(float) * 3;
				}
			}

		} break;
		case OLD_ARRAY_TANGENT: {
			if (p_old_format & OLD_ARRAY_FLAG_USE_OCTAHEDRAL_COMPRESSION) {
				if (p_old_format & OLD_ARRAY_COMPRESS_TANGENT) { // int8 SNORM -> uint16 UNORM
					for (uint32_t i = 0; i < p_elements; i++) {
						const int8_t* src =
							(const int8_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
						uint16_t* dst =
							(uint16_t*)&dst_vertex_ptr[i * dst_normal_tangent_stride +
													   dst_offsets[Mesh::ARRAY_TANGENT]];

						dst[0] = (uint16_t)CLAMP((src[0] / 127.0f * .5f + .5f) * 65535, 0, 65535);
						dst[1] = (uint16_t)CLAMP((src[1] / 127.0f * .5f + .5f) * 65535, 0, 65535);
					}
					src_offset += sizeof(uint8_t) * 2;
				}
				else { // int16 SNORM -> uint16 UNORM
					for (uint32_t i = 0; i < p_elements; i++) {
						const int16_t* src =
							(const int16_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
						uint16_t* dst =
							(uint16_t*)&dst_vertex_ptr[i * dst_normal_tangent_stride +
													   dst_offsets[Mesh::ARRAY_TANGENT]];

						dst[0] = (uint16_t)CLAMP((src[0] / 32767.0f * .5f + .5f) * 65535, 0, 65535);
						dst[1] = (uint16_t)CLAMP((src[1] / 32767.0f * .5f + .5f) * 65535, 0, 65535);
					}
					src_offset += sizeof(uint16_t) * 2;
				}
			}
			else { // No Octahedral compression
				if (p_old_format & OLD_ARRAY_COMPRESS_TANGENT) {
					for (uint32_t i = 0; i < p_elements; i++) {
						const int8_t* src =
							(const int8_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
						const Vector3 original_tangent(
							src[0] / 127.0f, src[1] / 127.0f, src[2] / 127.0f);
						Vector2 res = original_tangent.octahedron_tangent_encode(src[3] / 127.0f);

						uint16_t* dst =
							(uint16_t*)&dst_vertex_ptr[i * dst_normal_tangent_stride +
													   dst_offsets[Mesh::ARRAY_TANGENT]];
						dst[0] = (uint16_t)CLAMP(res.x * 65535, 0, 65535);
						dst[1] = (uint16_t)CLAMP(res.y * 65535, 0, 65535);
						if (dst[0] == 0 && dst[1] == 65535) {
							// (1, 1) and (0, 1) decode to the same value, but (0, 1) messes with
							// our compression detection. So we sanitize here.
							dst[0] = 65535;
						}
					}
					src_offset += sizeof(uint8_t) * 4;
				}
				else {
					for (uint32_t i = 0; i < p_elements; i++) {
						const float* src =
							(const float*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
						const Vector3 original_tangent(src[0], src[1], src[2]);
						Vector2 res = original_tangent.octahedron_tangent_encode(src[3]);

						uint16_t* dst =
							(uint16_t*)&dst_vertex_ptr[i * dst_normal_tangent_stride +
													   dst_offsets[Mesh::ARRAY_TANGENT]];
						dst[0] = (uint16_t)CLAMP(res.x * 65535, 0, 65535);
						dst[1] = (uint16_t)CLAMP(res.y * 65535, 0, 65535);
						if (dst[0] == 0 && dst[1] == 65535) {
							// (1, 1) and (0, 1) decode to the same value, but (0, 1) messes with
							// our compression detection. So we sanitize here.
							dst[0] = 65535;
						}
					}
					src_offset += sizeof(float) * 4;
				}
			}
		} break;
		case OLD_ARRAY_COLOR: {
			if (p_old_format & OLD_ARRAY_COMPRESS_COLOR) {
				for (uint32_t i = 0; i < p_elements; i++) {
					const uint32_t* src =
						(const uint32_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
					uint32_t* dst = (uint32_t*)&dst_attribute_ptr[i * dst_attribute_stride +
																  dst_offsets[Mesh::ARRAY_COLOR]];

					*dst = *src;
				}
				src_offset += sizeof(uint32_t);
			}
			else {
				for (uint32_t i = 0; i < p_elements; i++) {
					const float* src =
						(const float*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
					uint8_t* dst = (uint8_t*)&dst_attribute_ptr[i * dst_attribute_stride +
																dst_offsets[Mesh::ARRAY_COLOR]];

					dst[0] = uint8_t(CLAMP(src[0] * 255.0, 0.0, 255.0));
					dst[1] = uint8_t(CLAMP(src[1] * 255.0, 0.0, 255.0));
					dst[2] = uint8_t(CLAMP(src[2] * 255.0, 0.0, 255.0));
					dst[3] = uint8_t(CLAMP(src[3] * 255.0, 0.0, 255.0));
				}
				src_offset += sizeof(float) * 4;
			}
		} break;
		case OLD_ARRAY_TEX_UV: {
			if (p_old_format & OLD_ARRAY_COMPRESS_TEX_UV) {
				for (uint32_t i = 0; i < p_elements; i++) {
					const uint16_t* src =
						(const uint16_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
					float* dst = (float*)&dst_attribute_ptr[i * dst_attribute_stride +
															dst_offsets[Mesh::ARRAY_TEX_UV]];

					dst[0] = Math::half_to_float(src[0]);
					dst[1] = Math::half_to_float(src[1]);
				}
				src_offset += sizeof(uint16_t) * 2;
			}
			else {
				for (uint32_t i = 0; i < p_elements; i++) {
					const float* src =
						(const float*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
					float* dst = (float*)&dst_attribute_ptr[i * dst_attribute_stride +
															dst_offsets[Mesh::ARRAY_TEX_UV]];

					dst[0] = src[0];
					dst[1] = src[1];
				}
				src_offset += sizeof(float) * 2;
			}

		} break;
		case OLD_ARRAY_TEX_UV2: {
			if (p_old_format & OLD_ARRAY_COMPRESS_TEX_UV2) {
				for (uint32_t i = 0; i < p_elements; i++) {
					const uint16_t* src =
						(const uint16_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
					float* dst = (float*)&dst_attribute_ptr[i * dst_attribute_stride +
															dst_offsets[Mesh::ARRAY_TEX_UV2]];

					dst[0] = Math::half_to_float(src[0]);
					dst[1] = Math::half_to_float(src[1]);
				}
				src_offset += sizeof(uint16_t) * 2;
			}
			else {
				for (uint32_t i = 0; i < p_elements; i++) {
					const float* src =
						(const float*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
					float* dst = (float*)&dst_attribute_ptr[i * dst_attribute_stride +
															dst_offsets[Mesh::ARRAY_TEX_UV2]];

					dst[0] = src[0];
					dst[1] = src[1];
				}
				src_offset += sizeof(float) * 2;
			}
		} break;
		case OLD_ARRAY_BONES: {
			if (p_old_format & OLD_ARRAY_FLAG_USE_16_BIT_BONES) {
				for (uint32_t i = 0; i < p_elements; i++) {
					const uint16_t* src =
						(const uint16_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
					uint16_t* dst = (uint16_t*)&dst_skin_ptr[i * dst_skin_stride +
															 dst_offsets[Mesh::ARRAY_BONES]];

					dst[0] = src[0];
					dst[1] = src[1];
					dst[2] = src[2];
					dst[3] = src[3];
				}
				src_offset += sizeof(uint16_t) * 4;
			}
			else {
				for (uint32_t i = 0; i < p_elements; i++) {
					const uint8_t* src =
						(const uint8_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
					uint16_t* dst = (uint16_t*)&dst_skin_ptr[i * dst_skin_stride +
															 dst_offsets[Mesh::ARRAY_BONES]];

					dst[0] = src[0];
					dst[1] = src[1];
					dst[2] = src[2];
					dst[3] = src[3];
				}
				src_offset += sizeof(uint8_t) * 4;
			}
		} break;
		case OLD_ARRAY_WEIGHTS: {
			if (p_old_format & OLD_ARRAY_COMPRESS_WEIGHTS) {
				for (uint32_t i = 0; i < p_elements; i++) {
					const uint16_t* src =
						(const uint16_t*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
					uint16_t* dst = (uint16_t*)&dst_skin_ptr[i * dst_skin_stride +
															 dst_offsets[Mesh::ARRAY_WEIGHTS]];

					dst[0] = src[0];
					dst[1] = src[1];
					dst[2] = src[2];
					dst[3] = src[3];
				}
				src_offset += sizeof(uint16_t) * 4;
			}
			else {
				for (uint32_t i = 0; i < p_elements; i++) {
					const float* src =
						(const float*)&src_vertex_ptr[i * src_vertex_stride + src_offset];
					uint16_t* dst = (uint16_t*)&dst_skin_ptr[i * dst_skin_stride +
															 dst_offsets[Mesh::ARRAY_WEIGHTS]];

					dst[0] = uint16_t(CLAMP(src[0] * 65535.0, 0, 65535.0));
					dst[1] = uint16_t(CLAMP(src[1] * 65535.0, 0, 65535.0));
					dst[2] = uint16_t(CLAMP(src[2] * 65535.0, 0, 65535.0));
					dst[3] = uint16_t(CLAMP(src[3] * 65535.0, 0, 65535.0));
				}
				src_offset += sizeof(float) * 4;
			}
		} break;
		default: {
		}
		}
	}
}

void ArrayMesh::_set_blend_shape_names(const PackedStringArray& p_names)
{
	ERR_FAIL_COND(surfaces.size() > 0);

	blend_shapes.resize(p_names.size());
	for (int i = 0; i < p_names.size(); i++) {
		blend_shapes.write[i] = p_names[i];
	}

	if (mesh.is_valid()) {
		Renderer::mesh_set_blend_shape_count(mesh, blend_shapes.size());
	}
}

PackedStringArray ArrayMesh::_get_blend_shape_names() const
{
	PackedStringArray sarr;
	sarr.resize(blend_shapes.size());
	for (int i = 0; i < blend_shapes.size(); i++) {
		sarr.write[i] = blend_shapes[i];
	}
	return sarr;
}

void ArrayMesh::_create_if_empty() const
{
	if (!mesh.is_valid()) {
		mesh = Renderer::mesh_create();
		Renderer::mesh_set_blend_shape_mode(mesh, (RSE::BlendShapeMode)blend_shape_mode);
		Renderer::mesh_set_blend_shape_count(mesh, blend_shapes.size());
		Renderer::mesh_set_path(mesh, get_path());
	}
}

void ArrayMesh::reset_state()
{
	clear_surfaces();
	clear_blend_shapes();

	aabb = AABB();
	blend_shape_mode = BLEND_SHAPE_MODE_RELATIVE;
	custom_aabb = AABB();
}

void ArrayMesh::_recompute_aabb()
{
	// regenerate AABB
	aabb = AABB();

	for (int i = 0; i < surfaces.size(); i++) {
		if (i == 0) {
			aabb = std::get<5>(surfaces[i]);
		}
		else {
			aabb.merge_with(std::get<5>(surfaces[i]));
		}
	}
}

int ArrayMesh::get_surface_count() const { return surfaces.size(); }

void ArrayMesh::add_blend_shape(const String& p_name)
{
	ERR_FAIL_COND_MSG(
		surfaces.size(), "Can't add a shape key count if surfaces are already created.");

	String shape_name = p_name;

	if (blend_shapes.has(shape_name)) {
		int count = 2;
		do {
			shape_name = String(p_name) + " " + itos(count);
			count++;
		} while (blend_shapes.has(shape_name));
	}

	blend_shapes.push_back(shape_name);

	if (mesh.is_valid()) {
		Renderer::mesh_set_blend_shape_count(mesh, blend_shapes.size());
	}
}

int ArrayMesh::get_blend_shape_count() const { return blend_shapes.size(); }

String ArrayMesh::get_blend_shape_name(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, blend_shapes.size(), String());
	return blend_shapes[p_index];
}

void ArrayMesh::set_blend_shape_name(int p_index, const String& p_name)
{
	ERR_FAIL_INDEX(p_index, blend_shapes.size());

	String shape_name = p_name;
	int found = blend_shapes.find(shape_name);
	if (found != -1 && found != p_index) {
		int count = 2;
		do {
			shape_name = String(p_name) + " " + itos(count);
			count++;
		} while (blend_shapes.has(shape_name));
	}

	blend_shapes.write[p_index] = shape_name;
}

void ArrayMesh::clear_blend_shapes()
{
	ERR_FAIL_COND_MSG(
		surfaces.size(), "Can't set shape key count if surfaces are already created.");

	blend_shapes.clear();

	if (mesh.is_valid()) {
		Renderer::mesh_set_blend_shape_count(mesh, 0);
	}
}

void ArrayMesh::set_blend_shape_mode(BlendShapeMode p_mode)
{
	blend_shape_mode = p_mode;
	if (mesh.is_valid()) {
		Renderer::mesh_set_blend_shape_mode(mesh, (RSE::BlendShapeMode)p_mode);
	}
}

ArrayMesh::BlendShapeMode ArrayMesh::get_blend_shape_mode() const { return blend_shape_mode; }

int ArrayMesh::surface_get_array_len(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, surfaces.size(), -1);
	return std::get<1>(surfaces[p_idx]);
}

int ArrayMesh::surface_get_array_index_len(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, surfaces.size(), -1);
	return std::get<2>(surfaces[p_idx]);
}

uint32_t ArrayMesh::surface_get_format(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, surfaces.size(), 0);
	return std::get<0>(surfaces[p_idx]);
}

ArrayMesh::PrimitiveType ArrayMesh::surface_get_primitive_type(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, surfaces.size(), PRIMITIVE_LINES);
	return std::get<3>(surfaces[p_idx]);
}

void ArrayMesh::surface_set_material(int p_idx, const Ref<Material>& p_material)
{
	ERR_FAIL_INDEX(p_idx, surfaces.size());
	if (std::get<6>(surfaces[p_idx]) == p_material) {
		return;
	}
	std::get<6>(surfaces.write[p_idx]) = p_material;
	Renderer::mesh_surface_set_material(
		mesh, p_idx, p_material.is_null() ? RID() : p_material->get_rid());

	emit_changed();
}

int ArrayMesh::surface_find_by_name(const String& p_name) const
{
	for (int i = 0; i < surfaces.size(); i++) {
		if (std::get<4>(surfaces[i]) == p_name) {
			return i;
		}
	}
	return -1;
}

void ArrayMesh::surface_set_name(int p_idx, const String& p_name)
{
	ERR_FAIL_INDEX(p_idx, surfaces.size());

	std::get<4>(surfaces.write[p_idx]) = p_name;
	emit_changed();
}

String ArrayMesh::surface_get_name(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, surfaces.size(), String());
	return std::get<4>(surfaces[p_idx]);
}

void ArrayMesh::surface_update_vertex_region(
	int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
	ERR_FAIL_INDEX(p_surface, surfaces.size());
	Renderer::mesh_surface_update_vertex_region(mesh, p_surface, p_offset, p_data);
	emit_changed();
}

void ArrayMesh::surface_update_attribute_region(
	int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
	ERR_FAIL_INDEX(p_surface, surfaces.size());
	Renderer::mesh_surface_update_attribute_region(mesh, p_surface, p_offset, p_data);
	emit_changed();
}

void ArrayMesh::surface_update_skin_region(
	int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
	ERR_FAIL_INDEX(p_surface, surfaces.size());
	Renderer::mesh_surface_update_skin_region(mesh, p_surface, p_offset, p_data);
	emit_changed();
}

void ArrayMesh::surface_set_custom_aabb(int p_idx, const AABB& p_aabb)
{
	ERR_FAIL_INDEX(p_idx, surfaces.size());
	std::get<5>(surfaces.write[p_idx]) = p_aabb;
	// set custom aabb too?
	emit_changed();
}

Ref<Material> ArrayMesh::surface_get_material(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, surfaces.size(), Ref<Material>());
	return std::get<6>(surfaces[p_idx]);
}

RID ArrayMesh::get_rid() const
{
	_create_if_empty();
	return mesh;
}

AABB ArrayMesh::get_aabb() const { return aabb; }

void ArrayMesh::clear_surfaces()
{
	if (!mesh.is_valid()) {
		return;
	}
	Renderer::mesh_clear(mesh);
	surfaces.clear();
	aabb = AABB();
}

void ArrayMesh::set_custom_aabb(const AABB& p_custom)
{
	_create_if_empty();
	custom_aabb = p_custom;
	Renderer::mesh_set_custom_aabb(mesh, custom_aabb);
	emit_changed();
}

AABB ArrayMesh::get_custom_aabb() const { return custom_aabb; }

void ArrayMesh::regen_normal_maps()
{
	if (surfaces.is_empty()) {
		return;
	}
	Vector<Ref<SurfaceTool>> surfs;
	Vector<uint64_t> formats;
	for (int i = 0; i < get_surface_count(); i++) {
		Ref<SurfaceTool> st = memnew(SurfaceTool);
		st->create_from(Ref<ArrayMesh>(this), i);
		surfs.push_back(st);
		formats.push_back(surface_get_format(i));
	}

	clear_surfaces();

	for (int i = 0; i < surfs.size(); i++) {
		surfs.write[i]->generate_tangents();
		surfs.write[i]->commit(Ref<ArrayMesh>(this), formats[i]);
	}
}

// dirty hack
bool (*array_mesh_lightmap_unwrap_callback)(float p_texel_size, const float* p_vertices,
	const float* p_normals, int p_vertex_count, const int* p_indices, int p_index_count,
	const uint8_t* p_cache_data, bool* r_use_cache, uint8_t** r_mesh_cache, int* r_mesh_cache_size,
	float** r_uv, int** r_vertex, int* r_vertex_count, int** r_index, int* r_index_count,
	int* r_size_hint_x, int* r_size_hint_y) = nullptr;


Error ArrayMesh::lightmap_unwrap(const Transform3D& p_base_transform, float p_texel_size)
{
	Vector<uint8_t> null_cache;
	return lightmap_unwrap_cached(p_base_transform, p_texel_size, null_cache, null_cache, false);
}

void ArrayMesh::set_shadow_mesh(const Ref<ArrayMesh>& p_mesh)
{
	ERR_FAIL_COND_MSG(p_mesh == this, "Cannot set a mesh as its own shadow mesh.");
	shadow_mesh = p_mesh;
	if (shadow_mesh.is_valid()) {
		Renderer::mesh_set_shadow_mesh(mesh, shadow_mesh->get_rid());
	}
	else {
		Renderer::mesh_set_shadow_mesh(mesh, RID());
	}
}

Ref<ArrayMesh> ArrayMesh::get_shadow_mesh() const { return shadow_mesh; }

ArrayMesh::ArrayMesh()
{
	// mesh is now created on demand
	// mesh = Renderer::mesh_create();
}

ArrayMesh::~ArrayMesh()
{
	if (mesh.is_valid()) {
		ERR_FAIL_NULL(Renderer::data);
		Renderer::free_rid(mesh);
	}
}

PlaceholderMesh::PlaceholderMesh() { rid = Renderer::mesh_create(); }

PlaceholderMesh::~PlaceholderMesh()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(rid);
}

int Mesh::get_surface_count() const { return 0; }

int Mesh::surface_get_array_len(int p_idx) const { return 0; }

int Mesh::surface_get_array_index_len(int p_idx) const { return 0; }

uint32_t Mesh::surface_get_format(int p_idx) const { return 0; }

Mesh::PrimitiveType Mesh::surface_get_primitive_type(int p_idx) const
{
	return PRIMITIVE_TRIANGLES;
}

void Mesh::surface_set_material(int p_idx, const Ref<Material>& p_material) {}

Ref<Material> Mesh::surface_get_material(int p_idx) const { return Ref<Material>(); }

int Mesh::get_blend_shape_count() const { return 0; }

String Mesh::get_blend_shape_name(int p_idx) const { return String(); }

void Mesh::set_blend_shape_name(int p_idx, const String& p_name) {}

AABB Mesh::get_aabb() const { return AABB(); }

Ref<TriangleMesh> Mesh::generate_triangle_mesh() const
{
	Ref<TriangleMesh> tm = memnew(TriangleMesh);
	return tm;
}

#ifndef PHYSICS_3D_DISABLED
Ref<Shape3D> Mesh::create_convex_shape(bool, bool) const
{
	Ref<Shape3D> cps = memnew(Shape3D(Shape3D::SHAPE_CONVEX_POLYGON));
	return cps;
}
#endif // PHYSICS_3D_DISABLED

Ref<TriangleMesh> Mesh::generate_surface_triangle_mesh(int) const
{
	Ref<TriangleMesh> tm = memnew(TriangleMesh);
	return tm;
}

Error ArrayMesh::lightmap_unwrap_cached(const Transform3D& p_base_transform, float p_texel_size,
	const Vector<uint8_t>& p_src_cache, Vector<uint8_t>& r_dst_cache, bool p_generate_cache)
{
	return OK;
}

void ArrayMesh::reload_from_file() {}

// --- immediate_mesh.cpp ---

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void ImmediateMesh::surface_begin(PrimitiveType p_primitive, const Ref<Material>& p_material)
{
	ERR_FAIL_COND_MSG(surface_active, "Already creating a new surface.");
	std::get<0>(active_surface_data) = p_primitive;
	std::get<1>(active_surface_data) = p_material;
	surface_active = true;
}

void ImmediateMesh::surface_set_color(const Color& p_color)
{
	ERR_FAIL_COND_MSG(!surface_active, "Not creating any surface. Use surface_begin() to do it.");

	if (!uses_colors) {
		colors.resize(vertices.size());
		for (Color& color : colors) {
			color = p_color;
		}
		uses_colors = true;
	}

	current_color = p_color;
}

void ImmediateMesh::surface_set_normal(const Vector3& p_normal)
{
	ERR_FAIL_COND_MSG(!surface_active, "Not creating any surface. Use surface_begin() to do it.");

	if (!uses_normals) {
		normals.resize(vertices.size());
		for (Vector3& normal : normals) {
			normal = p_normal;
		}
		uses_normals = true;
	}

	current_normal = p_normal;
}

void ImmediateMesh::surface_set_tangent(const Plane& p_tangent)
{
	ERR_FAIL_COND_MSG(!surface_active, "Not creating any surface. Use surface_begin() to do it.");
	if (!uses_tangents) {
		tangents.resize(vertices.size());
		for (Plane& tangent : tangents) {
			tangent = p_tangent;
		}
		uses_tangents = true;
	}

	current_tangent = p_tangent;
}

void ImmediateMesh::surface_set_uv(const Vector2& p_uv)
{
	ERR_FAIL_COND_MSG(!surface_active, "Not creating any surface. Use surface_begin() to do it.");
	if (!uses_uvs) {
		uvs.resize(vertices.size());
		for (Vector2& uv : uvs) {
			uv = p_uv;
		}
		uses_uvs = true;
	}

	current_uv = p_uv;
}

void ImmediateMesh::surface_set_uv2(const Vector2& p_uv2)
{
	ERR_FAIL_COND_MSG(!surface_active, "Not creating any surface. Use surface_begin() to do it.");
	if (!uses_uv2s) {
		uv2s.resize(vertices.size());
		for (Vector2& uv : uv2s) {
			uv = p_uv2;
		}
		uses_uv2s = true;
	}

	current_uv2 = p_uv2;
}

void ImmediateMesh::surface_add_vertex(const Vector3& p_vertex)
{
	ERR_FAIL_COND_MSG(!surface_active, "Not creating any surface. Use surface_begin() to do it.");
	ERR_FAIL_COND_MSG(vertices.size() && std::get<2>(active_surface_data),
		"Can't mix 2D and 3D vertices in a surface.");

	if (uses_colors) {
		colors.push_back(current_color);
	}
	if (uses_normals) {
		normals.push_back(current_normal);
	}
	if (uses_tangents) {
		tangents.push_back(current_tangent);
	}
	if (uses_uvs) {
		uvs.push_back(current_uv);
	}
	if (uses_uv2s) {
		uv2s.push_back(current_uv2);
	}
	vertices.push_back(p_vertex);
}

void ImmediateMesh::surface_add_vertex_2d(const Vector2& p_vertex)
{
	ERR_FAIL_COND_MSG(!surface_active, "Not creating any surface. Use surface_begin() to do it.");
	ERR_FAIL_COND_MSG(vertices.size() && !std::get<2>(active_surface_data),
		"Can't mix 2D and 3D vertices in a surface.");

	if (uses_colors) {
		colors.push_back(current_color);
	}
	if (uses_normals) {
		normals.push_back(current_normal);
	}
	if (uses_tangents) {
		tangents.push_back(current_tangent);
	}
	if (uses_uvs) {
		uvs.push_back(current_uv);
	}
	if (uses_uv2s) {
		uv2s.push_back(current_uv2);
	}
	Vector3 v(p_vertex.x, p_vertex.y, 0);
	vertices.push_back(v);

	std::get<2>(active_surface_data) = true;
}

void ImmediateMesh::surface_end()
{
	ERR_FAIL_COND_MSG(!surface_active, "Not creating any surface. Use surface_begin() to do it.");
	ERR_FAIL_COND_MSG(vertices.is_empty(), "No vertices were added, surface can't be created.");

	uint64_t format = ARRAY_FORMAT_VERTEX | ARRAY_FLAG_FORMAT_CURRENT_VERSION;

	uint32_t vertex_stride = 0;
	if (std::get<2>(active_surface_data)) {
		format |= ARRAY_FLAG_USE_2D_VERTICES;
		vertex_stride = sizeof(float) * 2;
	}
	else {
		vertex_stride = sizeof(float) * 3;
	}
	uint32_t normal_tangent_stride = 0;
	uint32_t normal_offset = 0;
	if (uses_normals) {
		format |= ARRAY_FORMAT_NORMAL;
		normal_offset = vertex_stride * vertices.size();
		normal_tangent_stride += sizeof(uint32_t);
	}
	uint32_t tangent_offset = 0;
	if (uses_tangents || uses_normals) {
		format |= ARRAY_FORMAT_TANGENT;
		tangent_offset = vertex_stride * vertices.size() + normal_tangent_stride;
		normal_tangent_stride += sizeof(uint32_t);
	}

	AABB aabb;

	{
		surface_vertex_create_cache.resize(
			(vertex_stride + normal_tangent_stride) * vertices.size());
		uint8_t* surface_vertex_ptr = surface_vertex_create_cache.ptrw();
		for (uint32_t i = 0; i < vertices.size(); i++) {
			{
				float* vtx = (float*)&surface_vertex_ptr[i * vertex_stride];
				vtx[0] = vertices[i].x;
				vtx[1] = vertices[i].y;
				if (!std::get<2>(active_surface_data)) {
					vtx[2] = vertices[i].z;
				}
				if (i == 0) {
					aabb = AABB(vertices[i], SMALL_VEC3); // Must have a bit of size.
				}
				else {
					aabb.expand_to(vertices[i]);
				}
			}
			if (uses_normals) {
				uint32_t* normal =
					(uint32_t*)&surface_vertex_ptr[i * normal_tangent_stride + normal_offset];

				Vector2 n = normals[i].octahedron_encode();

				uint32_t value = 0;
				value |= (uint16_t)CLAMP(n.x * 65535, 0, 65535);
				value |= (uint16_t)CLAMP(n.y * 65535, 0, 65535) << 16;

				*normal = value;
			}
			if (uses_tangents || uses_normals) {
				uint32_t* tangent =
					(uint32_t*)&surface_vertex_ptr[i * normal_tangent_stride + tangent_offset];
				Vector2 t;
				if (uses_tangents) {
					t = tangents[i].normal.octahedron_tangent_encode(tangents[i].d);
				}
				else {
					Vector3 tan = Vector3(normals[i].z, -normals[i].x, normals[i].y)
									  .cross(normals[i].normalized())
									  .normalized();
					t = tan.octahedron_tangent_encode(1.0);
				}

				uint32_t value = 0;
				value |= (uint16_t)CLAMP(t.x * 65535, 0, 65535);
				value |= (uint16_t)CLAMP(t.y * 65535, 0, 65535) << 16;
				if (value == 4294901760) {
					// (1, 1) and (0, 1) decode to the same value, but (0, 1) messes with our
					// compression detection. So we sanitize here.
					value = 4294967295;
				}

				*tangent = value;
			}
		}
	}

	if (uses_colors || uses_uvs || uses_uv2s) {
		uint32_t attribute_stride = 0;

		if (uses_colors) {
			format |= ARRAY_FORMAT_COLOR;
			attribute_stride += sizeof(uint8_t) * 4;
		}
		uint32_t uv_offset = 0;
		if (uses_uvs) {
			format |= ARRAY_FORMAT_TEX_UV;
			uv_offset = attribute_stride;
			attribute_stride += sizeof(float) * 2;
		}
		uint32_t uv2_offset = 0;
		if (uses_uv2s) {
			format |= ARRAY_FORMAT_TEX_UV2;
			uv2_offset = attribute_stride;
			attribute_stride += sizeof(float) * 2;
		}

		surface_attribute_create_cache.resize(vertices.size() * attribute_stride);

		uint8_t* surface_attribute_ptr = surface_attribute_create_cache.ptrw();

		for (uint32_t i = 0; i < vertices.size(); i++) {
			if (uses_colors) {
				uint8_t* color8 = (uint8_t*)&surface_attribute_ptr[i * attribute_stride];

				color8[0] = uint8_t(CLAMP(colors[i].r * 255.0, 0.0, 255.0));
				color8[1] = uint8_t(CLAMP(colors[i].g * 255.0, 0.0, 255.0));
				color8[2] = uint8_t(CLAMP(colors[i].b * 255.0, 0.0, 255.0));
				color8[3] = uint8_t(CLAMP(colors[i].a * 255.0, 0.0, 255.0));
			}
			if (uses_uvs) {
				float* uv = (float*)&surface_attribute_ptr[i * attribute_stride + uv_offset];

				uv[0] = uvs[i].x;
				uv[1] = uvs[i].y;
			}

			if (uses_uv2s) {
				float* uv2 = (float*)&surface_attribute_ptr[i * attribute_stride + uv2_offset];

				uv2[0] = uv2s[i].x;
				uv2[1] = uv2s[i].y;
			}
		}
	}

	RenderingServerTypes::SurfaceData sd;

	sd.primitive = RSE::PrimitiveType(std::get<0>(active_surface_data));
	sd.format = format;
	sd.vertex_data = surface_vertex_create_cache;
	if (uses_colors || uses_uvs || uses_uv2s) {
		sd.attribute_data = surface_attribute_create_cache;
	}
	sd.vertex_count = vertices.size();
	sd.aabb = aabb;
	if (std::get<1>(active_surface_data).is_valid()) {
		sd.material = std::get<1>(active_surface_data)->get_rid();
	}

	Renderer::mesh_add_surface(mesh, sd);

	std::get<5>(active_surface_data) = aabb;

	std::get<4>(active_surface_data) = format;
	std::get<3>(active_surface_data) = vertices.size();

	surfaces.push_back(active_surface_data);

	colors.clear();
	normals.clear();
	tangents.clear();
	uvs.clear();
	uv2s.clear();
	vertices.clear();

	uses_colors = false;
	uses_normals = false;
	uses_tangents = false;
	uses_uvs = false;
	uses_uv2s = false;

	std::get<2>(active_surface_data) = false;

	surface_active = false;

	emit_changed();
}

void ImmediateMesh::clear_surfaces()
{
	Renderer::mesh_clear(mesh);
	surfaces.clear();
	surface_active = false;

	colors.clear();
	normals.clear();
	tangents.clear();
	uvs.clear();
	uv2s.clear();
	vertices.clear();

	uses_colors = false;
	uses_normals = false;
	uses_tangents = false;
	uses_uvs = false;
	uses_uv2s = false;
}

int ImmediateMesh::get_surface_count() const { return surfaces.size(); }

int ImmediateMesh::surface_get_array_len(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, int(surfaces.size()), -1);
	return std::get<3>(surfaces[p_idx]);
}

int ImmediateMesh::surface_get_array_index_len(int p_idx) const { return 0; }

uint32_t ImmediateMesh::surface_get_format(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, int(surfaces.size()), 0);
	return std::get<4>(surfaces[p_idx]);
}

Mesh::PrimitiveType ImmediateMesh::surface_get_primitive_type(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, int(surfaces.size()), PRIMITIVE_MAX);
	return std::get<0>(surfaces[p_idx]);
}

void ImmediateMesh::surface_set_material(int p_idx, const Ref<Material>& p_material)
{
	ERR_FAIL_INDEX(p_idx, int(surfaces.size()));
	std::get<1>(surfaces[p_idx]) = p_material;
	RID mat;
	if (p_material.is_valid()) {
		mat = p_material->get_rid();
	}
	Renderer::mesh_surface_set_material(mesh, p_idx, mat);
}

Ref<Material> ImmediateMesh::surface_get_material(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, int(surfaces.size()), Ref<Material>());
	return std::get<1>(surfaces[p_idx]);
}

int ImmediateMesh::get_blend_shape_count() const { return 0; }

String ImmediateMesh::get_blend_shape_name(int p_index) const { return String(); }

void ImmediateMesh::set_blend_shape_name(int p_index, const String& p_name) {}

AABB ImmediateMesh::get_aabb() const
{
	AABB aabb;
	for (uint32_t i = 0; i < surfaces.size(); i++) {
		if (i == 0) {
			aabb = std::get<5>(surfaces[i]);
		}
		else {
			aabb = aabb.merge(std::get<5>(surfaces[i]));
		}
	}
	return aabb;
}

RID ImmediateMesh::get_rid() const { return mesh; }

ImmediateMesh::ImmediateMesh() { mesh = Renderer::mesh_create(); }

ImmediateMesh::~ImmediateMesh()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(mesh);
}

// --- multimesh.cpp ---

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifndef DISABLE_DEPRECATED
// Kept for compatibility from 3.x to 4.0.

void MultiMesh::_set_transform_array(const Vector<Vector3>& p_array)
{
	if (transform_format != TRANSFORM_3D) {
		return;
	}

	const Vector<Vector3>& xforms = p_array;
	int len = xforms.size();
	ERR_FAIL_COND((len / 4) != instance_count);
	if (len == 0) {
		return;
	}

	const Vector3* r = xforms.ptr();

	for (int i = 0; i < len / 4; i++) {
		Transform3D t;
		t.basis[0] = r[i * 4 + 0];
		t.basis[1] = r[i * 4 + 1];
		t.basis[2] = r[i * 4 + 2];
		t.origin = r[i * 4 + 3];

		set_instance_transform(i, t);
	}
}

Vector<Vector3> MultiMesh::_get_transform_array() const
{
	if (transform_format != TRANSFORM_3D) {
		return Vector<Vector3>();
	}

	if (instance_count == 0) {
		return Vector<Vector3>();
	}

	Vector<Vector3> xforms;
	xforms.resize(instance_count * 4);

	Vector3* w = xforms.ptrw();

	for (int i = 0; i < instance_count; i++) {
		Transform3D t = get_instance_transform(i);
		w[i * 4 + 0] = t.basis[0];
		w[i * 4 + 1] = t.basis[1];
		w[i * 4 + 2] = t.basis[2];
		w[i * 4 + 3] = t.origin;
	}

	return xforms;
}

void MultiMesh::_set_transform_2d_array(const Vector<Vector2>& p_array)
{
	if (transform_format != TRANSFORM_2D) {
		return;
	}

	const Vector<Vector2>& xforms = p_array;
	int len = xforms.size();
	ERR_FAIL_COND((len / 3) != instance_count);
	if (len == 0) {
		return;
	}

	const Vector2* r = xforms.ptr();

	for (int i = 0; i < len / 3; i++) {
		Transform2D t;
		t.columns[0] = r[i * 3 + 0];
		t.columns[1] = r[i * 3 + 1];
		t.columns[2] = r[i * 3 + 2];

		set_instance_transform_2d(i, t);
	}
}

Vector<Vector2> MultiMesh::_get_transform_2d_array() const
{
	if (transform_format != TRANSFORM_2D) {
		return Vector<Vector2>();
	}

	if (instance_count == 0) {
		return Vector<Vector2>();
	}

	Vector<Vector2> xforms;
	xforms.resize(instance_count * 3);

	Vector2* w = xforms.ptrw();

	for (int i = 0; i < instance_count; i++) {
		Transform2D t = get_instance_transform_2d(i);
		w[i * 3 + 0] = t.columns[0];
		w[i * 3 + 1] = t.columns[1];
		w[i * 3 + 2] = t.columns[2];
	}

	return xforms;
}

void MultiMesh::_set_color_array(const Vector<Color>& p_array)
{
	const Vector<Color>& colors = p_array;
	int len = colors.size();
	if (len == 0) {
		return;
	}
	ERR_FAIL_COND(len != instance_count);

	const Color* r = colors.ptr();

	for (int i = 0; i < len; i++) {
		set_instance_color(i, r[i]);
	}
}

Vector<Color> MultiMesh::_get_color_array() const
{
	if (instance_count == 0 || !use_colors) {
		return Vector<Color>();
	}

	Vector<Color> colors;
	colors.resize(instance_count);

	for (int i = 0; i < instance_count; i++) {
		colors.set(i, get_instance_color(i));
	}

	return colors;
}

void MultiMesh::_set_custom_data_array(const Vector<Color>& p_array)
{
	const Vector<Color>& custom_datas = p_array;
	int len = custom_datas.size();
	if (len == 0) {
		return;
	}
	ERR_FAIL_COND(len != instance_count);

	const Color* r = custom_datas.ptr();

	for (int i = 0; i < len; i++) {
		set_instance_custom_data(i, r[i]);
	}
}

Vector<Color> MultiMesh::_get_custom_data_array() const
{
	if (instance_count == 0 || !use_custom_data) {
		return Vector<Color>();
	}

	Vector<Color> custom_datas;
	custom_datas.resize(instance_count);

	for (int i = 0; i < instance_count; i++) {
		custom_datas.set(i, get_instance_custom_data(i));
	}

	return custom_datas;
}
#endif // DISABLE_DEPRECATED

void MultiMesh::set_buffer(const Vector<float>& p_buffer)
{
	if (instance_count == 0) {
		return;
	}

	uint32_t stride = transform_format == TRANSFORM_2D ? 8 : 12;
	stride += use_colors ? 4 : 0;
	stride += use_custom_data ? 4 : 0;
	ERR_FAIL_COND_MSG(stride * instance_count != p_buffer.size(),
		"Cannot set a buffer on a Multimesh that is a different size from the Multimesh's existing "
		"buffer.");

	Renderer::multimesh_set_buffer(multimesh, p_buffer);
}

Vector<float> MultiMesh::get_buffer() const
{
	return Renderer::multimesh_get_buffer(multimesh);
}

void MultiMesh::set_buffer_interpolated(
	const Vector<float>& p_buffer_curr, const Vector<float>& p_buffer_prev)
{
	Renderer::multimesh_set_buffer_interpolated(multimesh, p_buffer_curr, p_buffer_prev);
}

void MultiMesh::set_mesh(const Ref<Mesh>& p_mesh)
{
	mesh = p_mesh;
	if (mesh.is_valid()) {
		Renderer::multimesh_set_mesh(multimesh, mesh->get_rid());
	}
	else {
		Renderer::multimesh_set_mesh(multimesh, RID());
	}
}

Ref<Mesh> MultiMesh::get_mesh() const { return mesh; }

void MultiMesh::set_instance_count(int p_count)
{
	ERR_FAIL_COND(p_count < 0);
	Renderer::multimesh_allocate_data(multimesh, p_count,
		RSE::MultimeshTransformFormat(transform_format), use_colors, use_custom_data);
	instance_count = p_count;
}

int MultiMesh::get_instance_count() const { return instance_count; }

void MultiMesh::set_visible_instance_count(int p_count)
{
	ERR_FAIL_COND(p_count < -1);
	ERR_FAIL_COND(p_count > instance_count);
	Renderer::multimesh_set_visible_instances(multimesh, p_count);
	visible_instance_count = p_count;
}

int MultiMesh::get_visible_instance_count() const { return visible_instance_count; }

void MultiMesh::set_physics_interpolation_quality(PhysicsInterpolationQuality p_quality)
{
	_physics_interpolation_quality = p_quality;
	Renderer::multimesh_set_physics_interpolation_quality(
		multimesh, (RSE::MultimeshPhysicsInterpolationQuality)p_quality);
}

void MultiMesh::set_instance_transform(int p_instance, const Transform3D& p_transform)
{
	ERR_FAIL_INDEX_MSG(p_instance, instance_count,
		"Instance index out of bounds. Instance index must be less than `instance_count` and "
		"greater than or equal to zero.");
	ERR_FAIL_COND_MSG(transform_format == TRANSFORM_2D,
		"Can't set Transform3D on a Multimesh configured to use Transform2D. Ensure that you have "
		"set the `transform_format` to `TRANSFORM_3D`.");
	Renderer::multimesh_instance_set_transform(
		multimesh, p_instance, p_transform);
}

void MultiMesh::set_instance_transform_2d(int p_instance, const Transform2D& p_transform)
{
	ERR_FAIL_INDEX_MSG(p_instance, instance_count,
		"Instance index out of bounds. Instance index must be less than `instance_count` and "
		"greater than or equal to zero.");
	ERR_FAIL_COND_MSG(transform_format == TRANSFORM_3D,
		"Can't set Transform2D on a Multimesh configured to use Transform3D. Ensure that you have "
		"set the `transform_format` to `TRANSFORM_2D`.");
	Renderer::multimesh_instance_set_transform_2d(
		multimesh, p_instance, p_transform);
	emit_changed();
}

Transform3D MultiMesh::get_instance_transform(int p_instance) const
{
	ERR_FAIL_INDEX_V_MSG(p_instance, instance_count, Transform3D(),
		"Instance index out of bounds. Instance index must be less than `instance_count` and "
		"greater than or equal to zero.");
	ERR_FAIL_COND_V_MSG(transform_format == TRANSFORM_2D, Transform3D(),
		"Can't get Transform3D on a Multimesh configured to use Transform2D. Ensure that you have "
		"set the `transform_format` to `TRANSFORM_3D`.");
	return Renderer::multimesh_instance_get_transform(
		multimesh, p_instance);
}

Transform2D MultiMesh::get_instance_transform_2d(int p_instance) const
{
	ERR_FAIL_INDEX_V_MSG(p_instance, instance_count, Transform2D(),
		"Instance index out of bounds. Instance index must be less than `instance_count` and "
		"greater than or equal to zero.");
	ERR_FAIL_COND_V_MSG(transform_format == TRANSFORM_3D, Transform2D(),
		"Can't get Transform2D on a Multimesh configured to use Transform3D. Ensure that you have "
		"set the `transform_format` to `TRANSFORM_2D`.");
	return Renderer::multimesh_instance_get_transform_2d(
		multimesh, p_instance);
}

void MultiMesh::set_instance_color(int p_instance, const Color& p_color)
{
	ERR_FAIL_INDEX_MSG(p_instance, instance_count,
		"Instance index out of bounds. Instance index must be less than `instance_count` and "
		"greater than or equal to zero.");
	ERR_FAIL_COND_MSG(
		!use_colors, "Can't set instance color on a Multimesh that isn't using colors. Ensure that "
					 "you have `use_colors` property of this Multimesh set to `true`.");
	Renderer::multimesh_instance_set_color(multimesh, p_instance, p_color);
}

Color MultiMesh::get_instance_color(int p_instance) const
{
	ERR_FAIL_INDEX_V_MSG(p_instance, instance_count, Color(),
		"Instance index out of bounds. Instance index must be less than `instance_count` and "
		"greater than or equal to zero.");
	ERR_FAIL_COND_V_MSG(!use_colors, Color(),
		"Can't get instance color on a Multimesh that isn't using colors. Ensure that you have "
		"`use_colors` property of this Multimesh set to `true`.");
	return Renderer::multimesh_instance_get_color(multimesh, p_instance);
}

void MultiMesh::set_instance_custom_data(int p_instance, const Color& p_custom_data)
{
	ERR_FAIL_INDEX_MSG(p_instance, instance_count,
		"Instance index out of bounds. Instance index must be less than `instance_count` and "
		"greater than or equal to zero.");
	ERR_FAIL_COND_MSG(!use_custom_data,
		"Can't get instance custom data on a Multimesh that isn't using custom data. Ensure that "
		"you have `use_custom_data` property of this Multimesh set to `true`.");
	Renderer::multimesh_instance_set_custom_data(
		multimesh, p_instance, p_custom_data);
}

Color MultiMesh::get_instance_custom_data(int p_instance) const
{
	ERR_FAIL_INDEX_V_MSG(p_instance, instance_count, Color(),
		"Instance index out of bounds. Instance index must be less than `instance_count` and "
		"greater than or equal to zero.");
	ERR_FAIL_COND_V_MSG(!use_custom_data, Color(),
		"Can't get instance custom data on a Multimesh that isn't using custom data. Ensure that "
		"you have `use_custom_data` property of this Multimesh set to `true`.");
	return Renderer::multimesh_instance_get_custom_data(
		multimesh, p_instance);
}

void MultiMesh::reset_instance_physics_interpolation(int p_instance)
{
	ERR_FAIL_INDEX_MSG(p_instance, instance_count,
		"Instance index out of bounds. Instance index must be less than `instance_count` and "
		"greater than or equal to zero.");
	Renderer::multimesh_instance_reset_physics_interpolation(
		multimesh, p_instance);
}

void MultiMesh::reset_instances_physics_interpolation()
{
	Renderer::multimesh_instances_reset_physics_interpolation(multimesh);
}

void MultiMesh::set_physics_interpolated(bool p_interpolated)
{
	Renderer::multimesh_set_physics_interpolated(multimesh, p_interpolated);
}

void MultiMesh::set_custom_aabb(const AABB& p_custom)
{
	custom_aabb = p_custom;
	Renderer::multimesh_set_custom_aabb(multimesh, custom_aabb);
	emit_changed();
}

AABB MultiMesh::get_custom_aabb() const { return custom_aabb; }

AABB MultiMesh::get_aabb() const
{
	return Renderer::multimesh_get_aabb(multimesh);
}

RID MultiMesh::get_rid() const { return multimesh; }

void MultiMesh::set_use_colors(bool p_enable)
{
	ERR_FAIL_COND_MSG(
		instance_count > 0, "Instance count must be 0 to toggle whether colors are used.");
	use_colors = p_enable;
}

bool MultiMesh::is_using_colors() const { return use_colors; }

void MultiMesh::set_use_custom_data(bool p_enable)
{
	ERR_FAIL_COND_MSG(
		instance_count > 0, "Instance count must be 0 to toggle whether custom data is used.");
	use_custom_data = p_enable;
}

bool MultiMesh::is_using_custom_data() const { return use_custom_data; }

void MultiMesh::set_transform_format(TransformFormat p_transform_format)
{
	ERR_FAIL_COND_MSG(
		instance_count > 0, "Instance count must be 0 to change the transform format.");
	transform_format = p_transform_format;
}

MultiMesh::TransformFormat MultiMesh::get_transform_format() const { return transform_format; }

MultiMesh::MultiMesh() { multimesh = Renderer::multimesh_create(); }

MultiMesh::~MultiMesh()
{
	ERR_FAIL_NULL(Renderer::data);
	Renderer::free_rid(multimesh);
}

// --- mesh_data_tool.cpp ---
#include "servers/display/display_server.h"

class MeshDataTool : public RefCounted
{
	uint64_t format = 0;

	using Vertex = std::tuple<Vector3, Color, Vector3, Plane, Vector2, Vector2, Vector<int>, Vector<float>, Vector<int>, Vector<int>>;

	Vector<Vertex> vertices;

	using Edge = Pair<Vector2i, Vector<int>>;
	Vector<Edge> edges;

	using Face = Pair<Vector3i, Vector3i>;

	Vector<Face> faces;

	Ref<Material> material;

protected:

#ifndef DISABLE_DEPRECATED
	Error commit_to_surface_bind_compat_81138(const Ref<ArrayMesh>& p_mesh);
	static void _bind_compatibility_methods();
#endif

public:
	void clear();
	Error create_from_surface(const Ref<ArrayMesh>& p_mesh, int p_surface);
	Error commit_to_surface(const Ref<ArrayMesh>& p_mesh, uint64_t p_compression_flags = 0);

	uint64_t get_format() const;

	int get_vertex_count() const;
	int get_edge_count() const;
	int get_face_count() const;

	Vector3 get_vertex(int p_idx) const;
	void set_vertex(int p_idx, const Vector3& p_vertex);

	Vector3 get_vertex_normal(int p_idx) const;
	void set_vertex_normal(int p_idx, const Vector3& p_normal);

	Plane get_vertex_tangent(int p_idx) const;
	void set_vertex_tangent(int p_idx, const Plane& p_tangent);

	Vector2 get_vertex_uv(int p_idx) const;
	void set_vertex_uv(int p_idx, const Vector2& p_uv);

	Vector2 get_vertex_uv2(int p_idx) const;
	void set_vertex_uv2(int p_idx, const Vector2& p_uv2);

	Color get_vertex_color(int p_idx) const;
	void set_vertex_color(int p_idx, const Color& p_color);

	Vector<int> get_vertex_bones(int p_idx) const;
	void set_vertex_bones(int p_idx, const Vector<int>& p_bones);

	Vector<float> get_vertex_weights(int p_idx) const;
	void set_vertex_weights(int p_idx, const Vector<float>& p_weights);

	Vector<int> get_vertex_edges(int p_idx) const;
	Vector<int> get_vertex_faces(int p_idx) const;

	int get_edge_vertex(int p_edge, int p_vertex) const;
	Vector<int> get_edge_faces(int p_edge) const;

	int get_face_vertex(int p_face, int p_vertex) const;
	int get_face_edge(int p_face, int p_vertex) const;
	Vector3 get_face_normal(int p_face) const;

	Ref<Material> get_material() const;
	void set_material(const Ref<Material>& p_material);

	MeshDataTool();
};

void MeshDataTool::clear()
{
	vertices.clear();
	edges.clear();
	faces.clear();
	material = Ref<Material>();
	format = 0;
}

uint64_t MeshDataTool::get_format() const { return format; }

int MeshDataTool::get_vertex_count() const { return vertices.size(); }

int MeshDataTool::get_edge_count() const { return edges.size(); }

int MeshDataTool::get_face_count() const { return faces.size(); }

Vector3 MeshDataTool::get_vertex(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector3());
	return std::get<0>(vertices[p_idx]);
}

void MeshDataTool::set_vertex(int p_idx, const Vector3& p_vertex)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	std::get<0>(vertices.write[p_idx]) = p_vertex;
}

Vector3 MeshDataTool::get_vertex_normal(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector3());
	return std::get<2>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_normal(int p_idx, const Vector3& p_normal)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	std::get<2>(vertices.write[p_idx]) = p_normal;
	format |= Mesh::ARRAY_FORMAT_NORMAL;
}

Plane MeshDataTool::get_vertex_tangent(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Plane());
	return std::get<3>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_tangent(int p_idx, const Plane& p_tangent)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	std::get<3>(vertices.write[p_idx]) = p_tangent;
	format |= Mesh::ARRAY_FORMAT_TANGENT;
}

Vector2 MeshDataTool::get_vertex_uv(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector2());
	return std::get<4>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_uv(int p_idx, const Vector2& p_uv)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	std::get<4>(vertices.write[p_idx]) = p_uv;
	format |= Mesh::ARRAY_FORMAT_TEX_UV;
}

Vector2 MeshDataTool::get_vertex_uv2(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector2());
	return std::get<5>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_uv2(int p_idx, const Vector2& p_uv2)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	std::get<5>(vertices.write[p_idx]) = p_uv2;
	format |= Mesh::ARRAY_FORMAT_TEX_UV2;
}

Color MeshDataTool::get_vertex_color(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Color());
	return std::get<1>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_color(int p_idx, const Color& p_color)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	std::get<1>(vertices.write[p_idx]) = p_color;
	format |= Mesh::ARRAY_FORMAT_COLOR;
}

Vector<int> MeshDataTool::get_vertex_bones(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector<int>());
	return std::get<6>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_bones(int p_idx, const Vector<int>& p_bones)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	ERR_FAIL_COND(p_bones.size() != 4);
	std::get<6>(vertices.write[p_idx]) = p_bones;
	format |= Mesh::ARRAY_FORMAT_BONES;
}

Vector<float> MeshDataTool::get_vertex_weights(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector<float>());
	return std::get<7>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_weights(int p_idx, const Vector<float>& p_weights)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	ERR_FAIL_COND(p_weights.size() != 4);
	std::get<7>(vertices.write[p_idx]) = p_weights;
	format |= Mesh::ARRAY_FORMAT_WEIGHTS;
}

Vector<int> MeshDataTool::get_vertex_edges(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector<int>());
	return std::get<8>(vertices[p_idx]);
}

Vector<int> MeshDataTool::get_vertex_faces(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector<int>());
	return std::get<9>(vertices[p_idx]);
}

int MeshDataTool::get_edge_vertex(int p_edge, int p_vertex) const
{
	ERR_FAIL_INDEX_V(p_edge, edges.size(), -1);
	ERR_FAIL_INDEX_V(p_vertex, 2, -1);
	return edges[p_edge].first[p_vertex];
}

Vector<int> MeshDataTool::get_edge_faces(int p_edge) const
{
	ERR_FAIL_INDEX_V(p_edge, edges.size(), Vector<int>());
	return edges[p_edge].second;
}

int MeshDataTool::get_face_vertex(int p_face, int p_vertex) const
{
	ERR_FAIL_INDEX_V(p_face, faces.size(), -1);
	ERR_FAIL_INDEX_V(p_vertex, 3, -1);
	return faces[p_face].first[p_vertex];
}

int MeshDataTool::get_face_edge(int p_face, int p_vertex) const
{
	ERR_FAIL_INDEX_V(p_face, faces.size(), -1);
	ERR_FAIL_INDEX_V(p_vertex, 3, -1);
	return faces[p_face].second[p_vertex];
}

Vector3 MeshDataTool::get_face_normal(int p_face) const
{
	ERR_FAIL_INDEX_V(p_face, faces.size(), Vector3());
	Vector3 v0 = std::get<0>(vertices[faces[p_face].first[0]]);
	Vector3 v1 = std::get<0>(vertices[faces[p_face].first[1]]);
	Vector3 v2 = std::get<0>(vertices[faces[p_face].first[2]]);

	return Plane(v0, v1, v2).normal;
}

Ref<Material> MeshDataTool::get_material() const { return material; }

void MeshDataTool::set_material(const Ref<Material>& p_material) { material = p_material; }

MeshDataTool::MeshDataTool() { clear(); }

Error MeshDataTool::commit_to_surface(Ref<ArrayMesh> const&, unsigned long) {}

// --- mesh_data_tool.compat.inc ---

#ifndef DISABLE_DEPRECATED
Error MeshDataTool::commit_to_surface_bind_compat_81138(const Ref<ArrayMesh>& p_mesh)
{
	return commit_to_surface(p_mesh, 0);
}

void MeshDataTool::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// --- surface_tool.cpp ---

#include "servers/display/display_server.h"

#define EQ_VERTEX_DIST 0.00001

SurfaceTool::OptimizeVertexCacheFunc SurfaceTool::optimize_vertex_cache_func = nullptr;
SurfaceTool::OptimizeVertexFetchRemapFunc SurfaceTool::optimize_vertex_fetch_remap_func = nullptr;
SurfaceTool::SimplifyFunc SurfaceTool::simplify_func = nullptr;
SurfaceTool::SimplifyWithAttribFunc SurfaceTool::simplify_with_attrib_func = nullptr;
SurfaceTool::SimplifyScaleFunc SurfaceTool::simplify_scale_func = nullptr;
SurfaceTool::GenerateRemapFunc SurfaceTool::generate_remap_func = nullptr;
SurfaceTool::RemapVertexFunc SurfaceTool::remap_vertex_func = nullptr;
SurfaceTool::RemapIndexFunc SurfaceTool::remap_index_func = nullptr;
SurfaceTool::GenerateTangentsFunc SurfaceTool::generate_tangents_func = nullptr;

void SurfaceTool::strip_mesh_arrays(PackedVector3Array& r_vertices, PackedInt32Array& r_indices)
{
	ERR_FAIL_COND_MSG(!generate_remap_func || !remap_vertex_func || !remap_index_func,
		"Meshoptimizer library is not initialized.");

	Vector<uint32_t> remap;
	remap.resize(r_vertices.size());
	uint32_t new_vertex_count = generate_remap_func(remap.ptrw(), (unsigned int*)r_indices.ptr(),
		r_indices.size(), r_vertices.ptr(), r_vertices.size(), sizeof(Vector3));
	remap_vertex_func(
		r_vertices.ptrw(), r_vertices.ptr(), r_vertices.size(), sizeof(Vector3), remap.ptr());
	r_vertices.resize(new_vertex_count);
	remap_index_func((unsigned int*)r_indices.ptrw(), (unsigned int*)r_indices.ptr(),
		r_indices.size(), remap.ptr());

	HashSet<Vector3i> found_triangles;
	int* idx_ptr = r_indices.ptrw();

	int filtered_indices_count = 0;
	for (int i = 0; i < r_indices.size() / 3; i++) {
		const int* tri = idx_ptr + (i * 3);

		if (tri[0] == tri[1] || tri[1] == tri[2] || tri[2] == tri[0]) {
			continue;
		}

		int t0 = tri[0], t1 = tri[1], t2 = tri[2];
		if (t0 > t1) SWAP(t0, t1);
		if (t1 > t2) SWAP(t1, t2);
		if (t0 > t1) SWAP(t0, t1);
		Vector3i tri_key(t0, t1, t2);

		if (found_triangles.has(tri_key)) {
			continue;
		}

		if (i != filtered_indices_count) {
			memcpy(idx_ptr + (filtered_indices_count * 3), tri, sizeof(int) * 3);
		}

		found_triangles.insert(tri_key);
		filtered_indices_count++;
	}
	r_indices.resize(filtered_indices_count * 3);
}

bool SurfaceTool::Vertex::operator==(const Vertex& p_vertex) const
{
	if (vertex != p_vertex.vertex) {
		return false;
	}

	if (uv != p_vertex.uv) {
		return false;
	}

	if (uv2 != p_vertex.uv2) {
		return false;
	}

	if (normal != p_vertex.normal) {
		return false;
	}

	if (tangent != p_vertex.tangent) {
		return false;
	}

	if (color != p_vertex.color) {
		return false;
	}

	if (bones.size() != p_vertex.bones.size()) {
		return false;
	}

	for (int i = 0; i < bones.size(); i++) {
		if (bones[i] != p_vertex.bones[i]) {
			return false;
		}
	}

	for (int i = 0; i < weights.size(); i++) {
		if (weights[i] != p_vertex.weights[i]) {
			return false;
		}
	}

	for (int i = 0; i < RSE::ARRAY_CUSTOM_COUNT; i++) {
		if (custom[i] != p_vertex.custom[i]) {
			return false;
		}
	}

	if (smooth_group != p_vertex.smooth_group) {
		return false;
	}

	return true;
}

uint32_t SurfaceTool::Vertex::hash() const
{
	uint32_t h =
		hash_djb2_buffer((const uint8_t*)bones.ptr(), bones.size() * sizeof(int));
	h = hash_djb2_buffer(
		(const uint8_t*)weights.ptr(), weights.size() * sizeof(float), h);

	const int64_t length =
		(int64_t)&vertex - (int64_t)&smooth_group + sizeof(vertex);
	const void* key = &smooth_group;
	h = hash_murmur3_buffer(key, length, h);
	return h;
}


void SurfaceTool::begin(Mesh::PrimitiveType p_primitive)
{
	clear();

	primitive = p_primitive;
	begun = true;
	first = true;
}

void SurfaceTool::add_vertex(const Vector3& p_vertex)
{
	ERR_FAIL_COND(!begun);

	Vertex vtx;
	vtx.vertex = p_vertex;
	vtx.color = last_color;
	vtx.normal = last_normal;
	vtx.uv = last_uv;
	vtx.uv2 = last_uv2;
	vtx.weights = last_weights;
	vtx.bones = last_bones;
	vtx.tangent = last_tangent;
	vtx.smooth_group = last_smooth_group;

	for (int i = 0; i < RSE::ARRAY_CUSTOM_COUNT; i++) {
		vtx.custom[i] = last_custom[i];
	}

	const int expected_vertices = skin_weights == SKIN_8_WEIGHTS ? 8 : 4;

	if ((format & Mesh::ARRAY_FORMAT_WEIGHTS || format & Mesh::ARRAY_FORMAT_BONES) &&
		(vtx.weights.size() != expected_vertices || vtx.bones.size() != expected_vertices)) {
		// ensure vertices are the expected amount
		ERR_FAIL_COND(vtx.weights.size() != vtx.bones.size());
		if (vtx.weights.size() < expected_vertices) {
			// less than required, fill
			for (int i = vtx.weights.size(); i < expected_vertices; i++) {
				vtx.weights.push_back(0);
				vtx.bones.push_back(0);
			}
		}
		else if (vtx.weights.size() > expected_vertices) {
			// more than required, sort, cap and normalize.
			Vector<Pair<float, int>> weights;
			for (int i = 0; i < vtx.weights.size(); i++) {
				weights.push_back(Pair<float, int>(vtx.weights[i], vtx.bones[i]));
			}

			// sort
			weights.sort();
			// cap
			weights.resize(expected_vertices);
			// renormalize
			float total = 0.0;
			for (int i = 0; i < expected_vertices; i++) {
				total += weights[i].first;
			}

			vtx.weights.resize(expected_vertices);
			vtx.bones.resize(expected_vertices);

			for (int i = 0; i < expected_vertices; i++) {
				if (total > 0) {
					vtx.weights.write[i] = weights[i].first / total;
				}
				else {
					vtx.weights.write[i] = 0;
				}
				vtx.bones.write[i] = weights[i].second;
			}
		}
	}

	vertex_array.push_back(vtx);
	first = false;

	format |= Mesh::ARRAY_FORMAT_VERTEX;
}

void SurfaceTool::set_color(Color p_color)
{
	ERR_FAIL_COND(!begun);

	ERR_FAIL_COND(!first && !(format & Mesh::ARRAY_FORMAT_COLOR));

	format |= Mesh::ARRAY_FORMAT_COLOR;
	last_color = p_color;
}

void SurfaceTool::set_normal(const Vector3& p_normal)
{
	ERR_FAIL_COND(!begun);

	ERR_FAIL_COND(!first && !(format & Mesh::ARRAY_FORMAT_NORMAL));

	format |= Mesh::ARRAY_FORMAT_NORMAL;
	last_normal = p_normal;
}

void SurfaceTool::set_tangent(const Plane& p_tangent)
{
	ERR_FAIL_COND(!begun);
	ERR_FAIL_COND(!first && !(format & Mesh::ARRAY_FORMAT_TANGENT));

	format |= Mesh::ARRAY_FORMAT_TANGENT;
	last_tangent = Vector4(p_tangent.normal.x, p_tangent.normal.y, p_tangent.normal.z, p_tangent.d);
}

void SurfaceTool::set_uv(const Vector2& p_uv)
{
	ERR_FAIL_COND(!begun);
	ERR_FAIL_COND(!first && !(format & Mesh::ARRAY_FORMAT_TEX_UV));

	format |= Mesh::ARRAY_FORMAT_TEX_UV;
	last_uv = p_uv;
}

void SurfaceTool::set_uv2(const Vector2& p_uv2)
{
	ERR_FAIL_COND(!begun);
	ERR_FAIL_COND(!first && !(format & Mesh::ARRAY_FORMAT_TEX_UV2));

	format |= Mesh::ARRAY_FORMAT_TEX_UV2;
	last_uv2 = p_uv2;
}

void SurfaceTool::set_custom(int p_channel_index, const Color& p_custom)
{
	ERR_FAIL_INDEX(p_channel_index, RSE::ARRAY_CUSTOM_COUNT);
	ERR_FAIL_COND(!begun);
	ERR_FAIL_COND(last_custom_format[p_channel_index] == CUSTOM_MAX);
	static const uint32_t mask[RSE::ARRAY_CUSTOM_COUNT] = {Mesh::ARRAY_FORMAT_CUSTOM0,
		Mesh::ARRAY_FORMAT_CUSTOM1, Mesh::ARRAY_FORMAT_CUSTOM2, Mesh::ARRAY_FORMAT_CUSTOM3};
	ERR_FAIL_COND(!first && !(format & mask[p_channel_index]));

	if (first) {
		format |= mask[p_channel_index];
	}
	last_custom[p_channel_index] = p_custom;
}

void SurfaceTool::set_bones(const Vector<int>& p_bones)
{
	ERR_FAIL_COND(!begun);
	ERR_FAIL_COND(!first && !(format & Mesh::ARRAY_FORMAT_BONES));

	format |= Mesh::ARRAY_FORMAT_BONES;
	if (skin_weights == SKIN_8_WEIGHTS) {
		format |= Mesh::ARRAY_FLAG_USE_8_BONE_WEIGHTS;
	}
	last_bones = p_bones;
}

void SurfaceTool::set_weights(const Vector<float>& p_weights)
{
	ERR_FAIL_COND(!begun);
	ERR_FAIL_COND(!first && !(format & Mesh::ARRAY_FORMAT_WEIGHTS));

	format |= Mesh::ARRAY_FORMAT_WEIGHTS;
	if (skin_weights == SKIN_8_WEIGHTS) {
		format |= Mesh::ARRAY_FLAG_USE_8_BONE_WEIGHTS;
	}
	last_weights = p_weights;
}

void SurfaceTool::set_smooth_group(uint32_t p_group) { last_smooth_group = p_group; }

void SurfaceTool::add_triangle_fan(const Vector<Vector3>& p_vertices, const Vector<Vector2>& p_uvs,
	const Vector<Color>& p_colors, const Vector<Vector2>& p_uv2s, const Vector<Vector3>& p_normals,
	const Vector<Plane>& p_tangents)
{
	ERR_FAIL_COND(!begun);
	ERR_FAIL_COND(primitive != Mesh::PRIMITIVE_TRIANGLES);
	ERR_FAIL_COND(p_vertices.size() < 3);

#define ADD_POINT(n)                                                                               \
	{                                                                                              \
		if (p_colors.size() > n)                                                                   \
			set_color(p_colors[n]);                                                                \
		if (p_uvs.size() > n)                                                                      \
			set_uv(p_uvs[n]);                                                                      \
		if (p_uv2s.size() > n)                                                                     \
			set_uv2(p_uv2s[n]);                                                                    \
		if (p_normals.size() > n)                                                                  \
			set_normal(p_normals[n]);                                                              \
		if (p_tangents.size() > n)                                                                 \
			set_tangent(p_tangents[n]);                                                            \
		add_vertex(p_vertices[n]);                                                                 \
	}

	for (int i = 0; i < p_vertices.size() - 2; i++) {
		ADD_POINT(0);
		ADD_POINT(i + 1);
		ADD_POINT(i + 2);
	}

#undef ADD_POINT
}

void SurfaceTool::add_index(int p_index)
{
	ERR_FAIL_COND(!begun);
	ERR_FAIL_COND(p_index < 0);

	format |= Mesh::ARRAY_FORMAT_INDEX;
	index_array.push_back(p_index);
}

void SurfaceTool::index()
{
	if (index_array.size()) {
		return; // already indexed
	}

	AHashMap<Vertex&, int> indices = vertex_array.size();

	uint32_t new_size = 0;
	for (Vertex& vertex : vertex_array) {
		int* idxptr = indices.getptr(vertex);
		int idx;
		if (!idxptr) {
			idx = indices.size();
			vertex_array[new_size] = vertex;
			indices.insert_new(vertex_array[new_size], idx);
			new_size++;
		}
		else {
			idx = *idxptr;
		}

		index_array.push_back(idx);
	}

	vertex_array.resize(new_size);
	format |= Mesh::ARRAY_FORMAT_INDEX;
}

void SurfaceTool::deindex()
{
	if (index_array.is_empty()) {
		return; // nothing to deindex
	}

	LocalVector<Vertex> old_vertex_array(vertex_array);
	vertex_array.clear();
	for (const int& index : index_array) {
		ERR_FAIL_COND(uint32_t(index) >= old_vertex_array.size());
		vertex_array.push_back(old_vertex_array[index]);
	}
	format &= ~Mesh::ARRAY_FORMAT_INDEX;
	index_array.clear();
}

const uint32_t SurfaceTool::custom_mask[RSE::ARRAY_CUSTOM_COUNT] = {Mesh::ARRAY_FORMAT_CUSTOM0,
	Mesh::ARRAY_FORMAT_CUSTOM1, Mesh::ARRAY_FORMAT_CUSTOM2, Mesh::ARRAY_FORMAT_CUSTOM3};
const uint32_t SurfaceTool::custom_shift[RSE::ARRAY_CUSTOM_COUNT] = {
	Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT, Mesh::ARRAY_FORMAT_CUSTOM1_SHIFT,
	Mesh::ARRAY_FORMAT_CUSTOM2_SHIFT, Mesh::ARRAY_FORMAT_CUSTOM3_SHIFT};

void SurfaceTool::create_from(const Ref<Mesh>& p_existing, int p_surface)
{
	ERR_FAIL_COND_MSG(p_existing.is_null(),
		"First argument in SurfaceTool::create_from() must be a valid object of type Mesh");

	clear();
	primitive = p_existing->surface_get_primitive_type(p_surface);
	_create_list(p_existing, p_surface, &vertex_array, &index_array, format);
	material = p_existing->surface_get_material(p_surface);

	for (int j = 0; j < RSE::ARRAY_CUSTOM_COUNT; j++) {
		if (format & custom_mask[j]) {
			last_custom_format[j] =
				(CustomFormat)((format >> custom_shift[j]) & RSE::ARRAY_FORMAT_CUSTOM_MASK);
		}
	}
}

void SurfaceTool::append_from(
	const Ref<Mesh>& p_existing, int p_surface, const Transform3D& p_xform)
{
	ERR_FAIL_COND_MSG(p_existing.is_null(),
		"First argument in SurfaceTool::append_from() must be a valid object of type Mesh");

	if (vertex_array.is_empty()) {
		primitive = p_existing->surface_get_primitive_type(p_surface);
		format = 0;
	}

	uint64_t nformat = 0;
	LocalVector<Vertex> nvertices;
	LocalVector<int> nindices;
	_create_list(p_existing, p_surface, &nvertices, &nindices, nformat);
	format |= nformat;

	for (int j = 0; j < RSE::ARRAY_CUSTOM_COUNT; j++) {
		if (format & custom_mask[j]) {
			CustomFormat new_format =
				(CustomFormat)((format >> custom_shift[j]) & RSE::ARRAY_FORMAT_CUSTOM_MASK);
			last_custom_format[j] = new_format;
		}
	}
	int vfrom = vertex_array.size();
	float flip = p_xform.basis.determinant() < 0 ? -1.0f : 1.0f;

	for (Vertex& v : nvertices) {
		v.vertex = p_xform.xform(v.vertex);
		if (nformat & RSE::ARRAY_FORMAT_NORMAL) {
			v.normal = p_xform.basis.xform(v.normal);
		}
		if (nformat & RSE::ARRAY_FORMAT_TANGENT) {
			Vector3 tangent = p_xform.basis.xform(Vector3(v.tangent.x, v.tangent.y, v.tangent.z));
			v.tangent = Vector4(tangent.x, tangent.y, tangent.z, v.tangent.w * flip);
		}

		vertex_array.push_back(v);
	}

	for (const int& index : nindices) {
		int dst_index = index + vfrom;
		index_array.push_back(dst_index);
	}
	if (index_array.size() % 3) {
		WARN_PRINT("SurfaceTool: Index array not a multiple of 3.");
	}
}

using TangentVertex = SurfaceTool::TangentVertex;

static void _propagate_tangents_or_split(LocalVector<SurfaceTool::Vertex>& r_vertex_array,
	LocalVector<int>& r_index_array, const float* p_tangents, bool p_split)
{
	// Seed each vertex with one of its corner tangents; the loop below fixes any mismatches.
	for (size_t i = 0; i < r_index_array.size(); i++) {
		Vector4 tangent(p_tangents[i * 4 + 0], p_tangents[i * 4 + 1], p_tangents[i * 4 + 2],
			p_tangents[i * 4 + 3]);
		r_vertex_array[r_index_array[i]].tangent = Vector4(p_tangents[i * 4 + 0],
			p_tangents[i * 4 + 1], p_tangents[i * 4 + 2], p_tangents[i * 4 + 3]);
	}

	if (!p_split) {
		return;
	}

	LocalVector<uint32_t> splits;
	splits.resize(r_vertex_array.size());
	memset(splits.ptr(), -1, splits.size() * sizeof(uint32_t)); // ~0u means "no split copy"

	for (size_t i = 0; i < r_index_array.size(); i++) {
		// Walk the chain of split copies looking for a vertex whose tangent matches.
		Vector4 tangent(p_tangents[i * 4 + 0], p_tangents[i * 4 + 1], p_tangents[i * 4 + 2],
			p_tangents[i * 4 + 3]);
		uint32_t v = r_index_array[i];
		while (v != ~0u && r_vertex_array[v].tangent != tangent) {
			v = splits[v];
		}

		// No match in chain: append a new split copy with the target tangent and chain it.
		if (v == ~0u) {
			v = r_vertex_array.size();
			r_vertex_array.push_back(r_vertex_array[r_index_array[i]]);
			r_vertex_array[v].tangent = tangent;
			splits.push_back(splits[r_index_array[i]]);
			splits[r_index_array[i]] = v;
		}

		r_index_array[i] = int(v);
	}
}

void SurfaceTool::_generate_tangents_bind() { generate_tangents(/*split*/ false); }

void SurfaceTool::generate_tangents(bool p_split)
{
	ERR_FAIL_COND_MSG(!generate_tangents_func, "Meshoptimizer library is not initialized.");
	ERR_FAIL_COND_MSG(
		!(format & Mesh::ARRAY_FORMAT_TEX_UV), "UVs are required to generate tangents.");
	ERR_FAIL_COND(!(format & Mesh::ARRAY_FORMAT_NORMAL));
	ERR_FAIL_COND(primitive != Mesh::PRIMITIVE_TRIANGLES);

	if (vertex_array.is_empty()) {
		format |= Mesh::ARRAY_FORMAT_TANGENT;
		return;
	}

	size_t corner_count = index_array.size() > 0 ? index_array.size() : vertex_array.size();
	ERR_FAIL_COND(corner_count % 3 != 0);

	// We can't operate on SurfaceTool::Vertex directly because in double-precision builds, vectors
	// use double components So we convert the inputs to single precision floats before generating
	// tangents.
	LocalVector<TangentVertex> tangent_vertices;
	tangent_vertices.resize(vertex_array.size());

	for (size_t i = 0; i < vertex_array.size(); i++) {
		const Vertex& vertex = vertex_array[i];
		TangentVertex& tangent_vertex = tangent_vertices[i];

		tangent_vertex.position[0] = vertex.vertex.x;
		tangent_vertex.position[1] = vertex.vertex.y;
		tangent_vertex.position[2] = vertex.vertex.z;
		tangent_vertex.normal[0] = vertex.normal.x;
		tangent_vertex.normal[1] = vertex.normal.y;
		tangent_vertex.normal[2] = vertex.normal.z;
		tangent_vertex.uv[0] = vertex.uv.x;
		tangent_vertex.uv[1] = vertex.uv.y;
	}

	const TangentVertex* vertices = tangent_vertices.ptr();

	LocalVector<float> tangents;
	tangents.resize(corner_count * 4);

	generate_tangents_func(tangents.ptr(),
		index_array.size() > 0 ? reinterpret_cast<const unsigned int*>(index_array.ptr()) : nullptr,
		corner_count, vertices->position, tangent_vertices.size(), sizeof(TangentVertex),
		vertices->normal, sizeof(TangentVertex), vertices->uv, sizeof(TangentVertex), 0);

	if (index_array.size() > 0) {
		_propagate_tangents_or_split(vertex_array, index_array, tangents.ptr(), p_split);
	}
	else {
		for (size_t i = 0; i < corner_count; i++) {
			Vector4 tangent(
				tangents[i * 4 + 0], tangents[i * 4 + 1], tangents[i * 4 + 2], tangents[i * 4 + 3]);
			vertex_array[i].tangent = tangent;
		}
	}

	format |= Mesh::ARRAY_FORMAT_TANGENT;
}

void SurfaceTool::generate_normals(bool p_flip)
{
	ERR_FAIL_COND(primitive != Mesh::PRIMITIVE_TRIANGLES);

	bool was_indexed = index_array.size();

	deindex();

	ERR_FAIL_COND((vertex_array.size() % 3) != 0);

	AHashMap<SmoothGroupVertex, Vector3> smooth_hash = vertex_array.size();

	for (uint32_t vi = 0; vi < vertex_array.size(); vi += 3) {
		Vertex* v = &vertex_array[vi];

		Vector3 normal;
		if (!p_flip) {
			normal = Plane(v[0].vertex, v[1].vertex, v[2].vertex).normal;
		}
		else {
			normal = Plane(v[2].vertex, v[1].vertex, v[0].vertex).normal;
		}

		for (int i = 0; i < 3; i++) {
			// Add face normal to smooth vertex influence if vertex is member of a smoothing group
			if (v[i].smooth_group != UINT32_MAX) {
				SmoothGroupVertex sgv(v[i].vertex, v[i].smooth_group);
				Vector3* lv = smooth_hash.getptr(sgv);
				if (!lv) {
					smooth_hash.insert_new(sgv, normal);
				}
				else {
					(*lv) += normal;
				}
			}
			else {
				v[i].normal = normal;
			}
		}
	}

	for (Vertex& vertex : vertex_array) {
		if (vertex.smooth_group != UINT32_MAX) {
			Vector3* lv = smooth_hash.getptr(SmoothGroupVertex(vertex.vertex, vertex.smooth_group));
			if (!lv) {
				vertex.normal = Vector3();
			}
			else {
				vertex.normal = lv->normalized();
			}
		}
	}

	format |= Mesh::ARRAY_FORMAT_NORMAL;

	if (was_indexed) {
		index();
	}
}

void SurfaceTool::set_material(const Ref<Material>& p_material) { material = p_material; }

Ref<Material> SurfaceTool::get_material() const { return material; }

void SurfaceTool::clear()
{
	begun = false;
	primitive = Mesh::PRIMITIVE_LINES;
	format = 0;
	last_bones.clear();
	last_weights.clear();
	index_array.clear();
	vertex_array.clear();
	material.unref();
	last_smooth_group = 0;
	for (int i = 0; i < RSE::ARRAY_CUSTOM_COUNT; i++) {
		last_custom_format[i] = CUSTOM_MAX;
	}
	skin_weights = SKIN_4_WEIGHTS;
}

void SurfaceTool::set_skin_weight_count(SkinWeightCount p_weights)
{
	ERR_FAIL_COND(begun);
	skin_weights = p_weights;
}

SurfaceTool::SkinWeightCount SurfaceTool::get_skin_weight_count() const { return skin_weights; }

void SurfaceTool::set_custom_format(int p_channel_index, CustomFormat p_format)
{
	ERR_FAIL_INDEX(p_channel_index, RSE::ARRAY_CUSTOM_COUNT);
	ERR_FAIL_COND(!begun);
	ERR_FAIL_INDEX(p_format, CUSTOM_MAX + 1);
	last_custom_format[p_channel_index] = p_format;
}

Mesh::PrimitiveType SurfaceTool::get_primitive_type() const { return primitive; }

SurfaceTool::CustomFormat SurfaceTool::get_custom_format(int p_channel_index) const
{
	ERR_FAIL_INDEX_V(p_channel_index, RSE::ARRAY_CUSTOM_COUNT, CUSTOM_MAX);
	return last_custom_format[p_channel_index];
}

void SurfaceTool::optimize_indices_for_cache()
{
	ERR_FAIL_NULL(optimize_vertex_cache_func);
	ERR_FAIL_COND(index_array.is_empty());
	ERR_FAIL_COND(primitive != Mesh::PRIMITIVE_TRIANGLES);
	ERR_FAIL_COND(index_array.size() % 3 != 0);

	LocalVector<int> old_index_array(index_array);
	memset(index_array.ptr(), 0, index_array.size() * sizeof(int));
	optimize_vertex_cache_func((unsigned int*)index_array.ptr(),
		(unsigned int*)old_index_array.ptr(), old_index_array.size(), vertex_array.size());
}

AABB SurfaceTool::get_aabb() const
{
	ERR_FAIL_COND_V(vertex_array.is_empty(), AABB());

	AABB aabb;
	for (uint32_t i = 0; i < vertex_array.size(); i++) {
		if (i == 0) {
			aabb.position = vertex_array[i].vertex;
		}
		else {
			aabb.expand_to(vertex_array[i].vertex);
		}
	}

	return aabb;
}

Vector<int> SurfaceTool::generate_lod(float p_threshold, int p_target_index_count)
{
	WARN_DEPRECATED_MSG(
		R"*(The "SurfaceTool.generate_lod()" method is deprecated. Consider using "ImporterMesh.generate_lods()" instead.)*");

	Vector<int> lod;

	ERR_FAIL_NULL_V(simplify_func, lod);
	ERR_FAIL_COND_V(p_target_index_count < 0, lod);
	ERR_FAIL_COND_V(vertex_array.is_empty(), lod);
	ERR_FAIL_COND_V(index_array.is_empty(), lod);
	ERR_FAIL_COND_V(index_array.size() % 3 != 0, lod);
	ERR_FAIL_COND_V(index_array.size() < (unsigned int)p_target_index_count, lod);

	lod.resize(index_array.size());
	LocalVector<float> vertices; // uses floats
	vertices.resize(vertex_array.size() * 3);
	for (uint32_t i = 0; i < vertex_array.size(); i++) {
		vertices[i * 3 + 0] = vertex_array[i].vertex.x;
		vertices[i * 3 + 1] = vertex_array[i].vertex.y;
		vertices[i * 3 + 2] = vertex_array[i].vertex.z;
	}

	float error;
	const int simplify_options = SIMPLIFY_LOCK_BORDER;
	uint32_t index_count = simplify_func((unsigned int*)lod.ptrw(),
		(unsigned int*)index_array.ptr(), index_array.size(), vertices.ptr(), vertex_array.size(),
		sizeof(float) * 3, p_target_index_count, p_threshold, simplify_options, &error);
	ERR_FAIL_COND_V(index_count == 0, lod);
	lod.resize(index_count);

	return lod;
}

SurfaceTool::SurfaceTool()
{
	for (int i = 0; i < RSE::ARRAY_CUSTOM_COUNT; i++) {
		last_custom_format[i] = CUSTOM_MAX;
	}
}

void SurfaceTool::_create_list(Ref<Mesh> const&, int, LocalVector<SurfaceTool::Vertex, unsigned int, false, false>*, LocalVector<int, unsigned int, false, false>*, unsigned long&) {}

Ref<ArrayMesh> SurfaceTool::commit(Ref<ArrayMesh> const&, unsigned long) {}

#ifdef EQ_VERTEX_DIST
#undef EQ_VERTEX_DIST
#endif

#if !defined(_3D_DISABLED)
#include "servers/display/display_server.h"

#include <thirdparty/misc/polypartition.h>

#include "servers/display/display_server.h"

#define PADDING_REF_SIZE 1024.0

PrimitiveMesh::PrimitiveMesh(MeshType p_type)
{
	if (Renderer::data) {
		mesh = Renderer::mesh_create();
	}
	_apply_mesh_type_defaults(p_type);
}

PrimitiveMesh::~PrimitiveMesh()
{
	if (mesh.is_valid() && Renderer::data) {
		Renderer::free_rid(mesh);
		mesh = RID();
	}
	if (text_state) {
		if ((std::get<1>(*text_state).size() > 0 || std::get<0>(*text_state).is_valid()) && TS.is_valid()) {
			for (int i = 0; i < std::get<1>(*text_state).size(); i++) {
				TS->free_rid(std::get<1>(*text_state)[i]);
			}
			if (std::get<0>(*text_state).is_valid()) {
				TS->free_rid(std::get<0>(*text_state));
			}
		}
		std::get<1>(*text_state).clear();
	}
}

void PrimitiveMesh::_apply_mesh_type_defaults(MeshType p_type)
{
	mesh_type = p_type;
	primitive_type = Mesh::PRIMITIVE_TRIANGLES;

	switch (p_type) {
		case MESH_BOX: {
			box_prism_size = Vector3(1.0f, 1.0f, 1.0f);
		} break;
		case MESH_CAPSULE: {
			radial_radius = 0.5f;
			radial_height = 2.0f;
			radial_radial_segments = 64;
			radial_rings = 8;
		} break;
		case MESH_CYLINDER: {
			radial_top_radius = 0.5f;
			radial_bottom_radius = 0.5f;
			radial_height = 2.0f;
			radial_radial_segments = 64;
			radial_rings = 4;
			radial_cap_top = true;
			radial_cap_bottom = true;
		} break;
		case MESH_PLANE: {
			plane_size = Size2(2.0f, 2.0f);
			plane_orientation = FACE_Y;
		} break;
		case MESH_QUAD: {
			plane_size = Size2(1.0f, 1.0f);
			plane_orientation = FACE_Z;
		} break;
		case MESH_PRISM: {
			box_prism_left_to_right = 0.5f;
			box_prism_size = Vector3(1.0f, 1.0f, 1.0f);
		} break;
		case MESH_SPHERE: {
			radial_radius = 0.5f;
			radial_height = 1.0f;
			radial_radial_segments = 64;
			radial_rings = 32;
			radial_is_hemisphere = false;
		} break;
		case MESH_TORUS: {
			radial_inner_radius = 0.5f;
			radial_outer_radius = 1.0f;
			radial_rings = 64;
			radial_ring_segments = 32;
		} break;
		case MESH_POINT: {
			primitive_type = Mesh::PRIMITIVE_POINTS;
		} break;
		case MESH_TUBE_TRAIL: {
			radial_radius = 0.5f;
			radial_cap_top = true;
			radial_cap_bottom = true;
			trail_radial_steps = 8;
			trail_sections = 5;
			trail_section_length = 0.2f;
			trail_section_rings = 3;
		} break;
		case MESH_RIBBON_TRAIL: {
			trail_ribbon_size = 1.0f;
			trail_sections = 5;
			trail_section_length = 0.2f;
			trail_section_segments = 3;
			trail_ribbon_shape = SHAPE_CROSS;
		} break;
		case MESH_TEXT: {
			_ensure_text_state();
		} break;
	}
}

void PrimitiveMesh::set_mesh_type(MeshType p_type)
{
	if (mesh_type == p_type) {
		return;
	}
	_apply_mesh_type_defaults(p_type);
	_update_lightmap_size();
	request_update();
}

PrimitiveMesh::TextMeshState& PrimitiveMesh::_ensure_text_state()
{
	if (!text_state) {
		text_state = std::make_unique<TextMeshState>(make_text_mesh_state());
	}
	return *text_state;
}

const PrimitiveMesh::TextMeshState& PrimitiveMesh::_get_text_state() const
{
	if (text_state) {
		return *text_state;
	}
	static const TextMeshState default_state = make_text_mesh_state();
	return default_state;
}

void PrimitiveMesh::request_update()
{
	if (pending_request) {
		return;
	}
	_update();
}

int PrimitiveMesh::get_surface_count() const
{
	if (pending_request) {
		_update();
	}
	return 1;
}

int PrimitiveMesh::surface_get_array_len(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, 1, -1);
	if (pending_request) {
		_update();
	}

	return array_len;
}

int PrimitiveMesh::surface_get_array_index_len(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, 1, -1);
	if (pending_request) {
		_update();
	}

	return index_array_len;
}

uint32_t PrimitiveMesh::surface_get_format(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, 1, 0);

	uint64_t mesh_format = RSE::ARRAY_FORMAT_VERTEX | RSE::ARRAY_FORMAT_NORMAL |
						   RSE::ARRAY_FORMAT_TANGENT | RSE::ARRAY_FORMAT_TEX_UV |
						   RSE::ARRAY_FORMAT_INDEX;
	if (add_uv2) {
		mesh_format |= RSE::ARRAY_FORMAT_TEX_UV2;
	}

	return mesh_format;
}

Mesh::PrimitiveType PrimitiveMesh::surface_get_primitive_type(int p_idx) const
{
	return primitive_type;
}

void PrimitiveMesh::surface_set_material(int p_idx, const Ref<Material>& p_material)
{
	ERR_FAIL_INDEX(p_idx, 1);

	set_material(p_material);
}

Ref<Material> PrimitiveMesh::surface_get_material(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, 1, nullptr);

	return material;
}

int PrimitiveMesh::get_blend_shape_count() const { return 0; }

String PrimitiveMesh::get_blend_shape_name(int p_index) const { return String(); }

void PrimitiveMesh::set_blend_shape_name(int p_index, const String& p_name) {}

AABB PrimitiveMesh::get_aabb() const
{
	if (pending_request) {
		_update();
	}

	return aabb;
}

RID PrimitiveMesh::get_rid() const
{
	if (pending_request) {
		_update();
	}
	return mesh;
}

void PrimitiveMesh::set_material(const Ref<Material>& p_material)
{
	if (material == p_material) {
		return;
	}
	material = p_material;
	if (!pending_request && mesh.is_valid()) {
		Renderer::mesh_surface_set_material(
			mesh, 0, material.is_null() ? RID() : material->get_rid());
	}
	emit_changed();
}

Ref<Material> PrimitiveMesh::get_material() const { return material; }

void PrimitiveMesh::set_custom_aabb(const AABB& p_custom)
{
	if (p_custom.is_equal_approx(custom_aabb)) {
		return;
	}
	custom_aabb = p_custom;
	if (mesh.is_valid()) {
		Renderer::mesh_set_custom_aabb(mesh, custom_aabb);
	}
	emit_changed();
}

AABB PrimitiveMesh::get_custom_aabb() const { return custom_aabb; }

void PrimitiveMesh::set_flip_faces(bool p_enable)
{
	if (p_enable == flip_faces) {
		return;
	}
	flip_faces = p_enable;
	request_update();
}

bool PrimitiveMesh::get_flip_faces() const { return flip_faces; }

void PrimitiveMesh::set_add_uv2(bool p_enable)
{
	if (p_enable == add_uv2) {
		return;
	}
	add_uv2 = p_enable;
	_update_lightmap_size();
	request_update();
}

void PrimitiveMesh::set_uv2_padding(float p_padding)
{
	if (Math::is_equal_approx(p_padding, uv2_padding)) {
		return;
	}
	uv2_padding = p_padding;
	_update_lightmap_size();
	request_update();
}

Vector2 PrimitiveMesh::get_uv2_scale(Vector2 p_margin_scale) const
{
	Vector2 uv2_scale;
	Vector2 lightmap_size = get_lightmap_size_hint();

	// Calculate it as a margin, if no lightmap size hint is given we assume "PADDING_REF_SIZE" as
	// our texture size.
	uv2_scale.x = p_margin_scale.x * uv2_padding /
				  (lightmap_size.x == 0.0 ? PADDING_REF_SIZE : lightmap_size.x);
	uv2_scale.y = p_margin_scale.y * uv2_padding /
				  (lightmap_size.y == 0.0 ? PADDING_REF_SIZE : lightmap_size.y);

	// Inverse it to turn our margin into a scale.
	uv2_scale = Vector2(1.0, 1.0) - uv2_scale;

	return uv2_scale;
}

float PrimitiveMesh::get_lightmap_texel_size() const { return texel_size; }

void PrimitiveMesh::_on_settings_changed()
{
	_update_lightmap_size();
	request_update();
}

void PrimitiveMesh::_update_lightmap_size()
{
	if (!get_add_uv2()) {
		return;
	}

	Size2i lightmap_hint;
	float padding = get_uv2_padding();

	switch (mesh_type) {
		case MESH_BOX: {
			float width = (box_prism_size.x + box_prism_size.z) / texel_size;
			float length =
				(box_prism_size.y + box_prism_size.y + MAX(box_prism_size.x, box_prism_size.z)) /
				texel_size;

			lightmap_hint.x = MAX(1.0, width) + 2.0 * padding;
			lightmap_hint.y = MAX(1.0, length) + 3.0 * padding;
			set_lightmap_size_hint(lightmap_hint);
		} break;
		case MESH_CAPSULE: {
			float radial_length = radial_radius * Math::PI * 0.5;
			float vertical_length =
				radial_length * 2 + (radial_height - 2.0 * radial_radius);

			lightmap_hint.x = MAX(1.0, 4.0 * radial_length / texel_size) + padding;
			lightmap_hint.y = MAX(1.0, vertical_length / texel_size) + padding;
			set_lightmap_size_hint(lightmap_hint);
		} break;
		case MESH_CYLINDER: {
			float top_circumference = radial_top_radius * Math::PI * 2.0;
			float bottom_circumference = radial_bottom_radius * Math::PI * 2.0;

			float width = MAX(top_circumference, bottom_circumference) / texel_size + padding;
			width = MAX(
				width, (((radial_top_radius + radial_bottom_radius) / texel_size) + padding) * 2.0);
			lightmap_hint.x = MAX(1.0, width);

			float height =
				((radial_height + (MAX(radial_top_radius, radial_bottom_radius) * 2.0)) /
					texel_size) +
				(2.0 * padding);
			lightmap_hint.y = MAX(1.0, height);
			set_lightmap_size_hint(lightmap_hint);
		} break;
		case MESH_PLANE:
		case MESH_QUAD: {
			lightmap_hint.x = MAX(1.0, (plane_size.x / texel_size) + padding);
			lightmap_hint.y = MAX(1.0, (plane_size.y / texel_size) + padding);
			set_lightmap_size_hint(lightmap_hint);
		} break;
		case MESH_PRISM: {
			float width = (box_prism_size.x + box_prism_size.z) / texel_size;
			float length = (box_prism_size.y + box_prism_size.y + box_prism_size.z) / texel_size;

			lightmap_hint.x = MAX(1.0, width) + 2.0 * padding;
			lightmap_hint.y = MAX(1.0, length) + 3.0 * padding;
			set_lightmap_size_hint(lightmap_hint);
		} break;
		case MESH_SPHERE: {
			float width = radial_radius * Math::TAU;
			lightmap_hint.x = MAX(1.0, (width / texel_size) + padding);
			float height = (radial_is_hemisphere ? 1.0 : 0.5) * radial_height * Math::PI;
			lightmap_hint.y = MAX(1.0, (height / texel_size) + padding);
			set_lightmap_size_hint(lightmap_hint);
		} break;
		case MESH_TORUS: {
			float min_radius = radial_inner_radius;
			float max_radius = radial_outer_radius;
			if (min_radius > max_radius) {
				SWAP(min_radius, max_radius);
			}
			float torus_radius = (max_radius - min_radius) * 0.5;
			float width = max_radius * Math::TAU;
			lightmap_hint.x = MAX(1.0, (width / texel_size) + padding);
			float height = torus_radius * Math::TAU;
			lightmap_hint.y = MAX(1.0, (height / texel_size) + padding);
			set_lightmap_size_hint(lightmap_hint);
		} break;
		case MESH_POINT:
		case MESH_TUBE_TRAIL:
		case MESH_RIBBON_TRAIL:
		case MESH_TEXT:
			break;
	}
}

void PrimitiveMesh::_update() const
{
	pending_request = false;

	LocalVector<Vector3> points;
	LocalVector<Vector3> normals;
	LocalVector<float> tangents;
	LocalVector<Vector2> uvs;
	LocalVector<Vector2> uv2s;
	LocalVector<int> indices;

	const bool use_uv2 = get_add_uv2();
	const float uv2_pad = get_uv2_padding() * texel_size;

	auto push_tangent = [&](float p_x, float p_y, float p_z, float p_d) {
		tangents.push_back(p_x);
		tangents.push_back(p_y);
		tangents.push_back(p_z);
		tangents.push_back(p_d);
	};

	switch (mesh_type) {
		case MESH_BOX: {
			const Vector3 size = box_prism_size;
			const int subdivide_w = box_prism_subdivide_w;
			const int subdivide_h = box_prism_subdivide_h;
			const int subdivide_d = box_prism_subdivide_d;
			const float onethird = 1.0f / 3.0f;
			const float twothirds = 2.0f / 3.0f;

			const float total_h = size.x + size.z + (2.0f * uv2_pad);
			const float padding_h = total_h > 0.0f ? uv2_pad / total_h : 0.0f;
			const float width_h = total_h > 0.0f ? size.x / total_h : 0.0f;
			const float depth_h = total_h > 0.0f ? size.z / total_h : 0.0f;
			const float total_v = size.y + size.y + MAX(size.x, size.z) + (3.0f * uv2_pad);
			const float padding_v = total_v > 0.0f ? uv2_pad / total_v : 0.0f;
			const float width_v = total_v > 0.0f ? size.x / total_v : 0.0f;
			const float height_v = total_v > 0.0f ? size.y / total_v : 0.0f;
			const float depth_v = total_v > 0.0f ? size.z / total_v : 0.0f;

			const Vector3 start_pos = size * -0.5f;
			const int num_points =
				(subdivide_h + 2) * (subdivide_w + 2) * 2 +
				(subdivide_h + 2) * (subdivide_d + 2) * 2 +
				(subdivide_d + 2) * (subdivide_w + 2) * 2;
			points.reserve(num_points);
			normals.reserve(num_points);
			tangents.reserve(num_points * 4);
			uvs.reserve(num_points);
			if (use_uv2) {
				uv2s.reserve(num_points);
			}
			indices.reserve(
				((subdivide_h + 1) * (subdivide_w + 1) +
				 (subdivide_h + 1) * (subdivide_d + 1) +
				 (subdivide_d + 1) * (subdivide_w + 1)) * 12);

			int point = 0;
			int thisrow = 0;
			int prevrow = 0;

			// front + back
			float y = start_pos.y;
			thisrow = point;
			prevrow = 0;
			for (int j = 0; j <= subdivide_h + 1; j++) {
				float v = float(j);
				float v2 = v / (subdivide_h + 1.0f);
				v /= (2.0f * (subdivide_h + 1.0f));

				float x = start_pos.x;
				for (int i = 0; i <= subdivide_w + 1; i++) {
					float u = float(i);
					float u2 = u / (subdivide_w + 1.0f);
					u /= (3.0f * (subdivide_w + 1.0f));

					// front
					points.push_back(Vector3(x, -y, -start_pos.z));
					normals.push_back(Vector3(0.0f, 0.0f, 1.0f));
					push_tangent(1.0f, 0.0f, 0.0f, 1.0f);
					uvs.push_back(Vector2(u, v));
					if (use_uv2) {
						uv2s.push_back(Vector2(u2 * width_h, v2 * height_v));
					}
					point++;

					// back
					points.push_back(Vector3(-x, -y, start_pos.z));
					normals.push_back(Vector3(0.0f, 0.0f, -1.0f));
					push_tangent(-1.0f, 0.0f, 0.0f, 1.0f);
					uvs.push_back(Vector2(twothirds + u, v));
					if (use_uv2) {
						uv2s.push_back(Vector2(u2 * width_h, height_v + padding_v + (v2 * height_v)));
					}
					point++;

					if (i > 0 && j > 0) {
						int i2 = i * 2;
						indices.push_back(prevrow + i2 - 2);
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2 - 2);
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2);
						indices.push_back(thisrow + i2 - 2);

						indices.push_back(prevrow + i2 - 1);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
					}

					x += size.x / (subdivide_w + 1.0f);
				}

				y += size.y / (subdivide_h + 1.0f);
				prevrow = thisrow;
				thisrow = point;
			}

			// left + right
			y = start_pos.y;
			thisrow = point;
			prevrow = 0;
			for (int j = 0; j <= subdivide_h + 1; j++) {
				float v = float(j);
				float v2 = v / (subdivide_h + 1.0f);
				v /= (2.0f * (subdivide_h + 1.0f));

				float z = start_pos.z;
				for (int i = 0; i <= subdivide_d + 1; i++) {
					float u = float(i);
					float u2 = u / (subdivide_d + 1.0f);
					u /= (3.0f * (subdivide_d + 1.0f));

					// right
					points.push_back(Vector3(-start_pos.x, -y, -z));
					normals.push_back(Vector3(1.0f, 0.0f, 0.0f));
					push_tangent(0.0f, 0.0f, -1.0f, 1.0f);
					uvs.push_back(Vector2(onethird + u, v));
					if (use_uv2) {
						uv2s.push_back(Vector2(width_h + padding_h + (u2 * depth_h), v2 * height_v));
					}
					point++;

					// left
					points.push_back(Vector3(start_pos.x, -y, z));
					normals.push_back(Vector3(-1.0f, 0.0f, 0.0f));
					push_tangent(0.0f, 0.0f, 1.0f, 1.0f);
					uvs.push_back(Vector2(u, 0.5f + v));
					if (use_uv2) {
						uv2s.push_back(Vector2(
							width_h + padding_h + (u2 * depth_h),
							height_v + padding_v + (v2 * height_v)));
					}
					point++;

					if (i > 0 && j > 0) {
						int i2 = i * 2;
						indices.push_back(prevrow + i2 - 2);
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2 - 2);
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2);
						indices.push_back(thisrow + i2 - 2);

						indices.push_back(prevrow + i2 - 1);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
					}

					z += size.z / (subdivide_d + 1.0f);
				}

				y += size.y / (subdivide_h + 1.0f);
				prevrow = thisrow;
				thisrow = point;
			}

			// top + bottom
			float z = start_pos.z;
			thisrow = point;
			prevrow = 0;
			for (int j = 0; j <= subdivide_d + 1; j++) {
				float v = float(j);
				float v2 = v / (subdivide_d + 1.0f);
				v /= (2.0f * (subdivide_d + 1.0f));

				float x = start_pos.x;
				for (int i = 0; i <= subdivide_w + 1; i++) {
					float u = float(i);
					float u2 = u / (subdivide_w + 1.0f);
					u /= (3.0f * (subdivide_w + 1.0f));

					// top
					points.push_back(Vector3(-x, -start_pos.y, -z));
					normals.push_back(Vector3(0.0f, 1.0f, 0.0f));
					push_tangent(-1.0f, 0.0f, 0.0f, 1.0f);
					uvs.push_back(Vector2(onethird + u, 0.5f + v));
					if (use_uv2) {
						uv2s.push_back(Vector2(
							u2 * width_h, ((height_v + padding_v) * 2.0f) + (v2 * depth_v)));
					}
					point++;

					// bottom
					points.push_back(Vector3(x, start_pos.y, -z));
					normals.push_back(Vector3(0.0f, -1.0f, 0.0f));
					push_tangent(1.0f, 0.0f, 0.0f, 1.0f);
					uvs.push_back(Vector2(twothirds + u, 0.5f + v));
					if (use_uv2) {
						uv2s.push_back(Vector2(
							width_h + padding_h + (u2 * depth_h),
							((height_v + padding_v) * 2.0f) + (v2 * width_v)));
					}
					point++;

					if (i > 0 && j > 0) {
						int i2 = i * 2;
						indices.push_back(prevrow + i2 - 2);
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2 - 2);
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2);
						indices.push_back(thisrow + i2 - 2);

						indices.push_back(prevrow + i2 - 1);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
					}

					x += size.x / (subdivide_w + 1.0f);
				}

				z += size.z / (subdivide_d + 1.0f);
				prevrow = thisrow;
				thisrow = point;
			}
		} break;
		case MESH_CAPSULE: {
			const float radius = radial_radius;
			const float height = radial_height;
			const int radial_segments = MAX(1, radial_radial_segments);
			const int rings = MAX(0, radial_rings);
			const float onethird = 1.0f / 3.0f;
			const float twothirds = 2.0f / 3.0f;

			const float radial_width = 2.0f * radius * Math::PI;
			const float radial_h =
				(radial_width + uv2_pad) > 0.0f ? radial_width / (radial_width + uv2_pad) : 1.0f;
			const float radial_length = radius * Math::PI * 0.5f;
			const float vertical_length =
				radial_length * 2.0f + (height - 2.0f * radius) + uv2_pad;
			const float radial_v = vertical_length > 0.0f ? radial_length / vertical_length : 0.33f;
			const float height_v =
				vertical_length > 0.0f ? (height - 2.0f * radius) / vertical_length : 0.33f;

			const int num_points = (rings + 2) * (radial_segments + 1) * 3;
			points.reserve(num_points);
			normals.reserve(num_points);
			tangents.reserve(num_points * 4);
			uvs.reserve(num_points);
			if (use_uv2) {
				uv2s.reserve(num_points);
			}
			indices.reserve((rings + 1) * radial_segments * 6 * 3);

			int point = 0;
			int thisrow = 0;
			int prevrow = 0;

			// top hemisphere
			for (int j = 0; j <= rings + 1; j++) {
				float v = float(j) / (rings + 1);
				float w = (j == rings + 1) ? 1.0f : Math::sin(0.5f * float(Math::PI) * v);
				float y = (j == rings + 1) ? 0.0f : Math::cos(0.5f * float(Math::PI) * v);

				for (int i = 0; i <= radial_segments; i++) {
					float u = float(i) / radial_segments;
					float x = (i == radial_segments) ? 0.0f : -Math::sin(u * float(Math::TAU));
					float z = (i == radial_segments) ? 1.0f : Math::cos(u * float(Math::TAU));

					Vector3 p = Vector3(x * w, y, -z * w);
					points.push_back(p * radius + Vector3(0.0f, 0.5f * height - radius, 0.0f));
					normals.push_back(p);
					push_tangent(-z, 0.0f, -x, 1.0f);
					uvs.push_back(Vector2(u, v * onethird));
					if (use_uv2) {
						uv2s.push_back(Vector2(u * radial_h, v * radial_v));
					}
					point++;

					if (i > 0 && j > 0) {
						indices.push_back(prevrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i);
						indices.push_back(thisrow + i - 1);
					}
				}
				prevrow = thisrow;
				thisrow = point;
			}

			// cylinder
			thisrow = point;
			prevrow = 0;
			for (int j = 0; j <= rings + 1; j++) {
				float v = float(j) / (rings + 1);
				float y = (0.5f * height - radius) - (height - 2.0f * radius) * v;

				for (int i = 0; i <= radial_segments; i++) {
					float u = float(i) / radial_segments;
					float x = (i == radial_segments) ? 0.0f : -Math::sin(u * float(Math::TAU));
					float z = (i == radial_segments) ? 1.0f : Math::cos(u * float(Math::TAU));

					points.push_back(Vector3(x * radius, y, -z * radius));
					normals.push_back(Vector3(x, 0.0f, -z));
					push_tangent(-z, 0.0f, -x, 1.0f);
					uvs.push_back(Vector2(u, onethird + (v * onethird)));
					if (use_uv2) {
						uv2s.push_back(Vector2(u * radial_h, radial_v + (v * height_v)));
					}
					point++;

					if (i > 0 && j > 0) {
						indices.push_back(prevrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i);
						indices.push_back(thisrow + i - 1);
					}
				}
				prevrow = thisrow;
				thisrow = point;
			}

			// bottom hemisphere
			thisrow = point;
			prevrow = 0;
			for (int j = 0; j <= rings + 1; j++) {
				float v = float(j) / (rings + 1);
				float w = (j == rings + 1) ? 0.0f : Math::cos(0.5f * float(Math::PI) * v);
				float y = (j == rings + 1) ? -1.0f : -Math::sin(0.5f * float(Math::PI) * v);

				for (int i = 0; i <= radial_segments; i++) {
					float u = float(i) / radial_segments;
					float x = (i == radial_segments) ? 0.0f : -Math::sin(u * float(Math::TAU));
					float z = (i == radial_segments) ? 1.0f : Math::cos(u * float(Math::TAU));

					Vector3 p = Vector3(x * w, y, -z * w);
					points.push_back(p * radius + Vector3(0.0f, -0.5f * height + radius, 0.0f));
					normals.push_back(p);
					push_tangent(-z, 0.0f, -x, 1.0f);
					uvs.push_back(Vector2(u, twothirds + v * onethird));
					if (use_uv2) {
						uv2s.push_back(Vector2(u * radial_h, radial_v + height_v + v * radial_v));
					}
					point++;

					if (i > 0 && j > 0) {
						indices.push_back(prevrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i);
						indices.push_back(thisrow + i - 1);
					}
				}
				prevrow = thisrow;
				thisrow = point;
			}
		} break;
		case MESH_CYLINDER: {
			const float top_radius = radial_top_radius;
			const float bottom_radius = radial_bottom_radius;
			const float height = MAX(0.0001f, radial_height);
			const int radial_segments = MAX(1, radial_radial_segments);
			const int rings = MAX(0, radial_rings);

			const float top_circumference = top_radius * float(Math::PI) * 2.0f;
			const float bottom_circumference = bottom_radius * float(Math::PI) * 2.0f;
			const float vertical_length =
				height + MAX(2.0f * top_radius, 2.0f * bottom_radius) + (2.0f * uv2_pad);
			const float height_v = vertical_length > 0.0f ? height / vertical_length : 1.0f;
			const float padding_v = vertical_length > 0.0f ? uv2_pad / vertical_length : 0.0f;
			const float horizontal_length = MAX(
				MAX(2.0f * (top_radius + bottom_radius + uv2_pad), top_circumference + uv2_pad),
				bottom_circumference + uv2_pad);
			const float center_h =
				horizontal_length > 0.0f ? 0.5f * (horizontal_length - uv2_pad) / horizontal_length : 0.5f;
			float top_h = horizontal_length > 0.0f ? top_circumference / horizontal_length : 0.0f;
			float bottom_h =
				horizontal_length > 0.0f ? bottom_circumference / horizontal_length : 0.0f;
			const float padding_h =
				horizontal_length > 0.0f ? uv2_pad / horizontal_length : 0.0f;

			const int num_points =
				(rings + 2) * (radial_segments + 1) + 4 + 2 * radial_segments;
			points.reserve(num_points);
			normals.reserve(num_points);
			tangents.reserve(num_points * 4);
			uvs.reserve(num_points);
			if (use_uv2) {
				uv2s.reserve(num_points);
			}
			indices.reserve((rings + 1) * radial_segments * 6 + 6 * radial_segments);

			int point = 0;
			int thisrow = 0;
			int prevrow = 0;
			const real_t side_normal_y = (bottom_radius - top_radius) / height;

			for (int j = 0; j <= rings + 1; j++) {
				float v = float(j) / (rings + 1);
				float radius = top_radius + ((bottom_radius - top_radius) * v);
				float radius_h = top_h + ((bottom_h - top_h) * v);
				float y = (height * 0.5f) - (height * v);

				for (int i = 0; i <= radial_segments; i++) {
					float u = float(i) / radial_segments;
					float x = (i == radial_segments) ? 0.0f : Math::sin(u * float(Math::TAU));
					float z = (i == radial_segments) ? 1.0f : Math::cos(u * float(Math::TAU));

					points.push_back(Vector3(x * radius, y, z * radius));
					normals.push_back(Vector3(x, side_normal_y, z).normalized());
					push_tangent(z, 0.0f, -x, 1.0f);
					uvs.push_back(Vector2(u, v * 0.5f));
					if (use_uv2) {
						uv2s.push_back(Vector2(center_h + (u - 0.5f) * radius_h, v * height_v));
					}
					point++;

					if (i > 0 && j > 0) {
						indices.push_back(prevrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i);
						indices.push_back(thisrow + i - 1);
					}
				}
				prevrow = thisrow;
				thisrow = point;
			}

			top_h = horizontal_length > 0.0f ? top_radius / horizontal_length : 0.0f;
			const float top_v = vertical_length > 0.0f ? top_radius / vertical_length : 0.0f;
			bottom_h = horizontal_length > 0.0f ? bottom_radius / horizontal_length : 0.0f;
			const float bottom_v = vertical_length > 0.0f ? bottom_radius / vertical_length : 0.0f;

			if (radial_cap_top && top_radius > 0.0f) {
				float y = height * 0.5f;
				thisrow = point;
				points.push_back(Vector3(0.0f, y, 0.0f));
				normals.push_back(Vector3(0.0f, 1.0f, 0.0f));
				push_tangent(1.0f, 0.0f, 0.0f, 1.0f);
				uvs.push_back(Vector2(0.25f, 0.75f));
				if (use_uv2) {
					uv2s.push_back(Vector2(top_h, height_v + padding_v + MAX(top_v, bottom_v)));
				}
				point++;

				for (int i = 0; i <= radial_segments; i++) {
					float r = float(i) / radial_segments;
					float x = (i == radial_segments) ? 0.0f : Math::sin(r * float(Math::TAU));
					float z = (i == radial_segments) ? 1.0f : Math::cos(r * float(Math::TAU));

					float u = (x + 1.0f) * 0.25f;
					float v = 0.5f + ((z + 1.0f) * 0.25f);
					points.push_back(Vector3(x * top_radius, y, z * top_radius));
					normals.push_back(Vector3(0.0f, 1.0f, 0.0f));
					push_tangent(1.0f, 0.0f, 0.0f, 1.0f);
					uvs.push_back(Vector2(u, v));
					if (use_uv2) {
						uv2s.push_back(Vector2(
							top_h + (x * top_h),
							height_v + padding_v + MAX(top_v, bottom_v) + (z * top_v)));
					}
					point++;

					if (i > 0) {
						indices.push_back(thisrow);
						indices.push_back(point - 1);
						indices.push_back(point - 2);
					}
				}
			}

			if (radial_cap_bottom && bottom_radius > 0.0f) {
				float y = height * -0.5f;
				thisrow = point;
				points.push_back(Vector3(0.0f, y, 0.0f));
				normals.push_back(Vector3(0.0f, -1.0f, 0.0f));
				push_tangent(1.0f, 0.0f, 0.0f, 1.0f);
				uvs.push_back(Vector2(0.75f, 0.75f));
				if (use_uv2) {
					uv2s.push_back(Vector2(
						top_h + top_h + padding_h + bottom_h,
						height_v + padding_v + MAX(top_v, bottom_v)));
				}
				point++;

				for (int i = 0; i <= radial_segments; i++) {
					float r = float(i) / radial_segments;
					float x = (i == radial_segments) ? 0.0f : Math::sin(r * float(Math::TAU));
					float z = (i == radial_segments) ? 1.0f : Math::cos(r * float(Math::TAU));

					float u = 0.5f + ((x + 1.0f) * 0.25f);
					float v = 1.0f - ((z + 1.0f) * 0.25f);
					points.push_back(Vector3(x * bottom_radius, y, z * bottom_radius));
					normals.push_back(Vector3(0.0f, -1.0f, 0.0f));
					push_tangent(1.0f, 0.0f, 0.0f, 1.0f);
					uvs.push_back(Vector2(u, v));
					if (use_uv2) {
						uv2s.push_back(Vector2(
							top_h + top_h + padding_h + bottom_h + (x * bottom_h),
							height_v + padding_v + MAX(top_v, bottom_v) - (z * bottom_v)));
					}
					point++;

					if (i > 0) {
						indices.push_back(thisrow);
						indices.push_back(point - 2);
						indices.push_back(point - 1);
					}
				}
			}
		} break;
		case MESH_PLANE:
		case MESH_QUAD: {
			const Size2 size = plane_size;
			const int subdivide_w = box_prism_subdivide_w;
			const int subdivide_d = box_prism_subdivide_d;
			const Size2 start_pos = size * -0.5f;

			Vector3 normal = Vector3(0.0f, 1.0f, 0.0f);
			if (plane_orientation == FACE_X) {
				normal = Vector3(1.0f, 0.0f, 0.0f);
			} else if (plane_orientation == FACE_Z) {
				normal = Vector3(0.0f, 0.0f, 1.0f);
			}

			const int num_points = (subdivide_d + 2) * (subdivide_w + 2);
			points.reserve(num_points);
			normals.reserve(num_points);
			tangents.reserve(num_points * 4);
			uvs.reserve(num_points);
			indices.reserve((subdivide_d + 1) * (subdivide_w + 1) * 6);

			int point = 0;
			int thisrow = 0;
			int prevrow = 0;
			float z = start_pos.y;
			for (int j = 0; j <= subdivide_d + 1; j++) {
				float x = start_pos.x;
				for (int i = 0; i <= subdivide_w + 1; i++) {
					float u = float(i) / (subdivide_w + 1.0f);
					float v = float(j) / (subdivide_d + 1.0f);

					if (plane_orientation == FACE_X) {
						points.push_back(Vector3(0.0f, z, x) + plane_center_offset);
					} else if (plane_orientation == FACE_Y) {
						points.push_back(Vector3(-x, 0.0f, -z) + plane_center_offset);
					} else {
						points.push_back(Vector3(-x, z, 0.0f) + plane_center_offset);
					}
					normals.push_back(normal);
					if (plane_orientation == FACE_X) {
						push_tangent(0.0f, 0.0f, -1.0f, 1.0f);
					} else {
						push_tangent(1.0f, 0.0f, 0.0f, 1.0f);
					}
					uvs.push_back(Vector2(1.0f - u, 1.0f - v));
					point++;

					if (i > 0 && j > 0) {
						indices.push_back(prevrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i);
						indices.push_back(thisrow + i - 1);
					}

					x += size.x / (subdivide_w + 1.0f);
				}

				z += size.y / (subdivide_d + 1.0f);
				prevrow = thisrow;
				thisrow = point;
			}
		} break;
		case MESH_PRISM: {
			const Vector3 size = box_prism_size;
			const float left_to_right = box_prism_left_to_right;
			const int subdivide_w = box_prism_subdivide_w;
			const int subdivide_h = box_prism_subdivide_h;
			const int subdivide_d = box_prism_subdivide_d;
			const float onethird = 1.0f / 3.0f;
			const float twothirds = 2.0f / 3.0f;

			const float horizontal_total = size.x + size.z + 2.0f * uv2_pad;
			const float width_h = horizontal_total > 0.0f ? size.x / horizontal_total : 0.0f;
			const float depth_h = horizontal_total > 0.0f ? size.z / horizontal_total : 0.0f;
			const float padding_h = horizontal_total > 0.0f ? uv2_pad / horizontal_total : 0.0f;

			const float vertical_total = (size.y + size.y + size.z) + (3.0f * uv2_pad);
			const float height_v = vertical_total > 0.0f ? size.y / vertical_total : 0.0f;
			const float depth_v = vertical_total > 0.0f ? size.z / vertical_total : 0.0f;
			const float padding_v = vertical_total > 0.0f ? uv2_pad / vertical_total : 0.0f;

			const Vector3 start_pos = size * -0.5f;
			const int num_points =
				(subdivide_h + 2) * (subdivide_w + 2) * 2 +
				(subdivide_h + 2) * (subdivide_d + 2) * 2 +
				(subdivide_d + 2) * (subdivide_w + 2);
			points.reserve(num_points);
			normals.reserve(num_points);
			tangents.reserve(num_points * 4);
			uvs.reserve(num_points);
			if (use_uv2) {
				uv2s.reserve(num_points);
			}
			int num_indices = (subdivide_h + 1) * (subdivide_w + 1) * 12 + (subdivide_w + 1) * 6;
			num_indices += (subdivide_h + 1) * (subdivide_d + 1) * 12;
			num_indices += (subdivide_d + 1) * (subdivide_w + 1) * 6;
			indices.reserve(num_indices);

			int point = 0;
			int thisrow = 0;
			int prevrow = 0;

			// front + back
			float y = start_pos.y;
			for (int j = 0; j <= subdivide_h + 1; j++) {
				float scale = float(j) / (subdivide_h + 1.0f);
				float scaled_size_x = size.x * scale;
				float start_x = start_pos.x + (1.0f - scale) * size.x * left_to_right;
				float offset_front = (1.0f - scale) * onethird * left_to_right;
				float offset_back = (1.0f - scale) * onethird * (1.0f - left_to_right);
				float v = float(j) / (2.0f * (subdivide_h + 1.0f));
				float v2 = scale;

				float x = 0.0f;
				for (int i = 0; i <= subdivide_w + 1; i++) {
					float u2 = float(i) / (subdivide_w + 1.0f);
					float u = (float(i) / (3.0f * (subdivide_w + 1.0f))) * scale;

					// front
					points.push_back(Vector3(start_x + x, -y, -start_pos.z));
					normals.push_back(Vector3(0.0f, 0.0f, 1.0f));
					push_tangent(1.0f, 0.0f, 0.0f, 1.0f);
					uvs.push_back(Vector2(offset_front + u, v));
					if (use_uv2) {
						uv2s.push_back(Vector2(u2 * scale * width_h, v2 * height_v));
					}
					point++;

					// back
					points.push_back(Vector3(start_x + scaled_size_x - x, -y, start_pos.z));
					normals.push_back(Vector3(0.0f, 0.0f, -1.0f));
					push_tangent(-1.0f, 0.0f, 0.0f, 1.0f);
					uvs.push_back(Vector2(twothirds + offset_back + u, v));
					if (use_uv2) {
						uv2s.push_back(Vector2(u2 * scale * width_h, height_v + padding_v + v2 * height_v));
					}
					point++;

					if (i > 0 && j == 1) {
						int i2 = i * 2;
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2);
						indices.push_back(thisrow + i2 - 2);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
					} else if (i > 0 && j > 0) {
						int i2 = i * 2;
						indices.push_back(prevrow + i2 - 2);
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2 - 2);
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2);
						indices.push_back(thisrow + i2 - 2);

						indices.push_back(prevrow + i2 - 1);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
					}

					x += scale * size.x / (subdivide_w + 1.0f);
				}

				y += size.y / (subdivide_h + 1.0f);
				prevrow = thisrow;
				thisrow = point;
			}

			// left + right
			Vector3 normal_left = Vector3(-size.y, size.x * left_to_right, 0.0f).normalized();
			Vector3 normal_right = Vector3(size.y, size.x * (1.0f - left_to_right), 0.0f).normalized();

			y = start_pos.y;
			thisrow = point;
			prevrow = 0;
			for (int j = 0; j <= subdivide_h + 1; j++) {
				float scale = float(j) / (subdivide_h + 1.0f);
				float left = start_pos.x + (size.x * (1.0f - scale) * left_to_right);
				float right = left + (size.x * scale);
				float v = float(j) / (2.0f * (subdivide_h + 1.0f));
				float v2 = scale;

				float z = start_pos.z;
				for (int i = 0; i <= subdivide_d + 1; i++) {
					float u2 = float(i) / (subdivide_d + 1.0f);
					float u = float(i) / (3.0f * (subdivide_d + 1.0f));

					// right
					points.push_back(Vector3(right, -y, -z));
					normals.push_back(normal_right);
					push_tangent(0.0f, 0.0f, -1.0f, 1.0f);
					uvs.push_back(Vector2(onethird + u, v));
					if (use_uv2) {
						uv2s.push_back(Vector2(width_h + padding_h + u2 * depth_h, v2 * height_v));
					}
					point++;

					// left
					points.push_back(Vector3(left, -y, z));
					normals.push_back(normal_left);
					push_tangent(0.0f, 0.0f, 1.0f, 1.0f);
					uvs.push_back(Vector2(u, 0.5f + v));
					if (use_uv2) {
						uv2s.push_back(Vector2(
							width_h + padding_h + u2 * depth_h,
							height_v + padding_v + v2 * height_v));
					}
					point++;

					if (i > 0 && j > 0) {
						int i2 = i * 2;
						indices.push_back(prevrow + i2 - 2);
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2 - 2);
						indices.push_back(prevrow + i2);
						indices.push_back(thisrow + i2);
						indices.push_back(thisrow + i2 - 2);

						indices.push_back(prevrow + i2 - 1);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
						indices.push_back(prevrow + i2 + 1);
						indices.push_back(thisrow + i2 + 1);
						indices.push_back(thisrow + i2 - 1);
					}

					z += size.z / (subdivide_d + 1.0f);
				}

				y += size.y / (subdivide_h + 1.0f);
				prevrow = thisrow;
				thisrow = point;
			}

			// bottom
			float z = start_pos.z;
			thisrow = point;
			prevrow = 0;
			for (int j = 0; j <= subdivide_d + 1; j++) {
				float v2 = float(j) / (subdivide_d + 1.0f);
				float v = float(j) / (2.0f * (subdivide_d + 1.0f));
				float x = start_pos.x;
				for (int i = 0; i <= subdivide_w + 1; i++) {
					float u2 = float(i) / (subdivide_w + 1.0f);
					float u = float(i) / (3.0f * (subdivide_w + 1.0f));

					points.push_back(Vector3(x, start_pos.y, -z));
					normals.push_back(Vector3(0.0f, -1.0f, 0.0f));
					push_tangent(1.0f, 0.0f, 0.0f, 1.0f);
					uvs.push_back(Vector2(twothirds + u, 0.5f + v));
					if (use_uv2) {
						uv2s.push_back(Vector2(u2 * width_h, 2.0f * (height_v + padding_v) + v2 * depth_v));
					}
					point++;

					if (i > 0 && j > 0) {
						indices.push_back(prevrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i);
						indices.push_back(thisrow + i - 1);
					}

					x += size.x / (subdivide_w + 1.0f);
				}

				z += size.z / (subdivide_d + 1.0f);
				prevrow = thisrow;
				thisrow = point;
			}
		} break;
		case MESH_SPHERE: {
			const float radius = MAX(0.0001f, radial_radius);
			const float height = radial_height;
			const int radial_segments = MAX(1, radial_radial_segments);
			const int rings = MAX(0, radial_rings);
			const bool is_hemisphere = radial_is_hemisphere;
			const float scale = height / radius * (is_hemisphere ? 1.0f : 0.5f);

			const float circumference = radius * float(Math::TAU);
			const float horizontal_length = circumference + uv2_pad;
			const float center_h =
				horizontal_length > 0.0f ? 0.5f * circumference / horizontal_length : 0.5f;
			const float denom_v = (scale * float(Math::PI)) + uv2_pad / radius;
			const float height_v = denom_v > 0.0f ? (scale * float(Math::PI)) / denom_v : 1.0f;

			const int num_points = (rings + 2) * (radial_segments + 1);
			points.reserve(num_points);
			normals.reserve(num_points);
			tangents.reserve(num_points * 4);
			uvs.reserve(num_points);
			if (use_uv2) {
				uv2s.reserve(num_points);
			}
			indices.reserve((rings + 1) * radial_segments * 6);

			int point = 0;
			int thisrow = 0;
			int prevrow = 0;
			for (int j = 0; j <= rings + 1; j++) {
				float v = float(j) / (rings + 1);
				float w = (j == rings + 1) ? 0.0f : Math::sin(float(Math::PI) * v);
				float y = (j == rings + 1) ? -1.0f : Math::cos(float(Math::PI) * v);

				for (int i = 0; i <= radial_segments; i++) {
					float u = float(i) / radial_segments;
					float x = (i == radial_segments) ? 0.0f : Math::sin(u * float(Math::TAU));
					float z = (i == radial_segments) ? 1.0f : Math::cos(u * float(Math::TAU));

					if (is_hemisphere && y < 0.0f) {
						points.push_back(Vector3(x * radius * w, 0.0f, z * radius * w));
						normals.push_back(Vector3(0.0f, -1.0f, 0.0f));
					} else {
						Vector3 p = Vector3(x * w, y * scale, z * w);
						points.push_back(p * radius);
						normals.push_back(Vector3(x * w * scale, y, z * w * scale).normalized());
					}
					push_tangent(z, 0.0f, -x, 1.0f);
					uvs.push_back(Vector2(u, v));
					if (use_uv2) {
						float w_h = w * 2.0f * center_h;
						uv2s.push_back(Vector2(center_h + ((u - 0.5f) * w_h), v * height_v));
					}
					point++;

					if (i > 0 && j > 0) {
						indices.push_back(prevrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i - 1);
						indices.push_back(prevrow + i);
						indices.push_back(thisrow + i);
						indices.push_back(thisrow + i - 1);
					}
				}
				prevrow = thisrow;
				thisrow = point;
			}
		} break;
		case MESH_TORUS: {
			float min_radius = radial_inner_radius;
			float max_radius = radial_outer_radius;
			if (Math::is_equal_approx(min_radius, max_radius)) {
				max_radius = min_radius + 0.001f;
			}
			if (min_radius > max_radius) {
				SWAP(min_radius, max_radius);
			}
			const int rings = MAX(3, radial_rings);
			const int ring_segments = MAX(3, radial_ring_segments);
			const float radius = (max_radius - min_radius) * 0.5f;

			const float horizontal_total = max_radius * float(Math::TAU) + uv2_pad;
			const float max_h =
				horizontal_total > 0.0f ? max_radius * float(Math::TAU) / horizontal_total : 1.0f;
			const float delta_h = horizontal_total > 0.0f
				? (max_radius - min_radius) * float(Math::TAU) / horizontal_total
				: 0.0f;
			const float denom_v = radius * float(Math::TAU) + uv2_pad;
			const float height_v = denom_v > 0.0f ? (radius * float(Math::TAU)) / denom_v : 1.0f;

			const int num_points = (rings + 1) * (ring_segments + 1);
			points.reserve(num_points);
			normals.reserve(num_points);
			tangents.reserve(num_points * 4);
			uvs.reserve(num_points);
			if (use_uv2) {
				uv2s.reserve(num_points);
			}
			indices.reserve(rings * ring_segments * 6);

			for (int i = 0; i <= rings; i++) {
				int prevrow = (i - 1) * (ring_segments + 1);
				int thisrow = i * (ring_segments + 1);
				float inci = float(i) / rings;
				float angi = inci * float(Math::TAU);
				Vector2 normali = (i == rings)
					? Vector2(0.0f, -1.0f)
					: Vector2(-Math::sin(angi), -Math::cos(angi));

				for (int j = 0; j <= ring_segments; j++) {
					float incj = float(j) / ring_segments;
					float angj = incj * float(Math::TAU);
					Vector2 normalj = (j == ring_segments)
						? Vector2(-1.0f, 0.0f)
						: Vector2(-Math::cos(angj), Math::sin(angj));
					Vector2 normalk = normalj * radius + Vector2(min_radius + radius, 0.0f);

					float offset_h = 0.5f * (1.0f - normalj.x) * delta_h;
					float adj_h = max_h - offset_h;
					offset_h *= 0.5f;

					points.push_back(Vector3(normali.x * normalk.x, normalk.y, normali.y * normalk.x));
					normals.push_back(Vector3(normali.x * normalj.x, normalj.y, normali.y * normalj.x));
					push_tangent(normali.y, 0.0f, -normali.x, 1.0f);
					uvs.push_back(Vector2(inci, incj));
					if (use_uv2) {
						uv2s.push_back(Vector2(offset_h + inci * adj_h, incj * height_v));
					}

					if (i > 0 && j > 0) {
						indices.push_back(thisrow + j - 1);
						indices.push_back(prevrow + j);
						indices.push_back(prevrow + j - 1);
						indices.push_back(thisrow + j - 1);
						indices.push_back(thisrow + j);
						indices.push_back(prevrow + j);
					}
				}
			}
		} break;
		case MESH_POINT:
		case MESH_TUBE_TRAIL:
		case MESH_RIBBON_TRAIL:
		case MESH_TEXT: {
			points.push_back(Vector3(0.0f, 0.0f, 0.0f));
		} break;
	}

	const int pc = int(points.size());
	if (pc == 0) {
		aabb = AABB();
		array_len = 0;
		index_array_len = 0;
		return;
	}

	aabb = AABB(points[0], Vector3());
	for (int i = 1; i < pc; i++) {
		aabb.expand_to(points[i]);
	}

	if (flip_faces && normals.size() == uint32_t(pc) && indices.size() >= 3) {
		for (uint32_t i = 0; i < normals.size(); i++) {
			normals[i] = -normals[i];
		}
		for (uint32_t i = 0; i + 2 < indices.size(); i += 3) {
			SWAP(indices[i + 0], indices[i + 1]);
		}
	}

	if (use_uv2 && uvs.size() == uint32_t(pc) && uv2s.is_empty()) {
		Vector2 uv2_scale = get_uv2_scale();
		uv2s.resize(pc);
		for (int i = 0; i < pc; i++) {
			uv2s[i] = uvs[i] * uv2_scale;
		}
	}

	const int ic = int(indices.size());
	array_len = pc;
	index_array_len = ic;

	if (mesh.is_valid() && Renderer::data) {
		const bool has_normals = normals.size() == uint32_t(pc);
		const bool has_tangents = tangents.size() == uint32_t(pc * 4);
		const bool has_uvs = uvs.size() == uint32_t(pc);
		const bool has_uv2s = use_uv2 && uv2s.size() == uint32_t(pc);
		const bool has_indices = ic > 0;

		uint64_t format = RSE::ARRAY_FLAG_FORMAT_CURRENT_VERSION | RSE::ARRAY_FORMAT_VERTEX;
		if (has_normals) {
			format |= RSE::ARRAY_FORMAT_NORMAL;
		}
		if (has_tangents) {
			format |= RSE::ARRAY_FORMAT_TANGENT;
		}
		if (has_uvs) {
			format |= RSE::ARRAY_FORMAT_TEX_UV;
		}
		if (has_uv2s) {
			format |= RSE::ARRAY_FORMAT_TEX_UV2;
		}
		if (has_indices) {
			format |= RSE::ARRAY_FORMAT_INDEX;
		}

		uint32_t offsets[RSE::ARRAY_MAX];
		uint32_t vertex_stride = 0;
		uint32_t normal_tangent_stride = 0;
		uint32_t attrib_stride = 0;
		uint32_t skin_stride = 0;
		Renderer::mesh_surface_make_offsets_from_format(
			format & (~uint64_t(RSE::ARRAY_FORMAT_INDEX)),
			pc, ic, offsets, vertex_stride, normal_tangent_stride, attrib_stride, skin_stride);

		RenderingServerTypes::SurfaceData sd;
		sd.primitive = (RSE::PrimitiveType)primitive_type;
		sd.format = format;
		sd.vertex_count = pc;
		sd.index_count = ic;
		sd.aabb = aabb;
		sd.material = material.is_null() ? RID() : material->get_rid();

		sd.vertex_data.resize((vertex_stride + normal_tangent_stride) * pc);
		{
			uint8_t* vw = sd.vertex_data.ptrw();
			memset(vw, 0, sd.vertex_data.size());
			for (int i = 0; i < pc; i++) {
				float* vdst = (float*)(vw + i * vertex_stride + offsets[RSE::ARRAY_VERTEX]);
				vdst[0] = points[i].x;
				vdst[1] = points[i].y;
				vdst[2] = points[i].z;

				if (has_normals) {
					Vector2 n_enc = normals[i].octahedron_encode();
					uint16_t* ndst =
						(uint16_t*)(vw + i * normal_tangent_stride + offsets[RSE::ARRAY_NORMAL]);
					ndst[0] = (uint16_t)CLAMP(n_enc.x * 65535.0f, 0.0f, 65535.0f);
					ndst[1] = (uint16_t)CLAMP(n_enc.y * 65535.0f, 0.0f, 65535.0f);
				}

				if (has_tangents) {
					Vector3 t_vec(
						tangents[i * 4 + 0], tangents[i * 4 + 1], tangents[i * 4 + 2]);
					Vector2 t_enc = t_vec.octahedron_tangent_encode(tangents[i * 4 + 3]);
					uint16_t* tdst =
						(uint16_t*)(vw + i * normal_tangent_stride + offsets[RSE::ARRAY_TANGENT]);
					tdst[0] = (uint16_t)CLAMP(t_enc.x * 65535.0f, 0.0f, 65535.0f);
					tdst[1] = (uint16_t)CLAMP(t_enc.y * 65535.0f, 0.0f, 65535.0f);
					if (tdst[0] == 0 && tdst[1] == 65535) {
						tdst[0] = 65535;
					}
				}
			}
		}

		if (attrib_stride > 0) {
			sd.attribute_data.resize(attrib_stride * pc);
			uint8_t* aw = sd.attribute_data.ptrw();
			memset(aw, 0, sd.attribute_data.size());
			for (int i = 0; i < pc; i++) {
				if (has_uvs) {
					float* uvdst =
						(float*)(aw + i * attrib_stride + offsets[RSE::ARRAY_TEX_UV]);
					uvdst[0] = uvs[i].x;
					uvdst[1] = uvs[i].y;
				}
				if (has_uv2s) {
					float* uv2dst =
						(float*)(aw + i * attrib_stride + offsets[RSE::ARRAY_TEX_UV2]);
					uv2dst[0] = uv2s[i].x;
					uv2dst[1] = uv2s[i].y;
				}
			}
		}

		if (has_indices) {
			if (pc <= 65536) {
				sd.index_data.resize(ic * sizeof(uint16_t));
				uint16_t* iw = (uint16_t*)sd.index_data.ptrw();
				for (int i = 0; i < ic; i++) {
					iw[i] = (uint16_t)indices[i];
				}
			} else {
				sd.index_data.resize(ic * sizeof(uint32_t));
				uint32_t* iw = (uint32_t*)sd.index_data.ptrw();
				for (int i = 0; i < ic; i++) {
					iw[i] = (uint32_t)indices[i];
				}
			}
		}

		Renderer::mesh_clear(mesh);
		Renderer::mesh_add_surface(mesh, sd);
		Renderer::mesh_surface_set_material(
			mesh, 0, material.is_null() ? RID() : material->get_rid());
		if (!custom_aabb.is_equal_approx(AABB())) {
			Renderer::mesh_set_custom_aabb(mesh, custom_aabb);
		}
	}

	const_cast<PrimitiveMesh*>(this)->emit_changed();
}

int PrimitiveMesh::get_builtin_bind_pose_count() const
{
	switch (mesh_type) {
		case MESH_TUBE_TRAIL:
		case MESH_RIBBON_TRAIL:
			return trail_sections + 1;
		default:
			return 0;
	}
}

Transform3D PrimitiveMesh::get_builtin_bind_pose(int p_index) const
{
	switch (mesh_type) {
		case MESH_TUBE_TRAIL:
		case MESH_RIBBON_TRAIL: {
			float depth = trail_section_length * trail_sections;

			Transform3D xform;
			xform.origin.y = depth / 2.0f - trail_section_length * float(p_index);
			xform.origin.y = -xform.origin.y; // bind is an inverse transform, so negate y

			return xform;
		}
		default:
			return Transform3D();
	}
}

// Box / Prism / Plane / Quad parameters.

void PrimitiveMesh::set_size(const Vector3& p_size)
{
	if (p_size.is_equal_approx(box_prism_size)) {
		return;
	}

	box_prism_size = p_size;
	_update_lightmap_size();
	request_update();
}

Vector3 PrimitiveMesh::get_size() const { return box_prism_size; }

void PrimitiveMesh::set_plane_size(const Size2& p_size)
{
	if (p_size == plane_size) {
		return;
	}
	plane_size = p_size;
	_update_lightmap_size();
	request_update();
}

Size2 PrimitiveMesh::get_plane_size() const { return plane_size; }

void PrimitiveMesh::set_subdivide_width(int p_divisions)
{
	if (p_divisions == box_prism_subdivide_w || (box_prism_subdivide_w == 0 && p_divisions < 0)) {
		return;
	}
	box_prism_subdivide_w = p_divisions > 0 ? p_divisions : 0;
	request_update();
}

int PrimitiveMesh::get_subdivide_width() const { return box_prism_subdivide_w; }

void PrimitiveMesh::set_subdivide_height(int p_divisions)
{
	if (p_divisions == box_prism_subdivide_h || (box_prism_subdivide_h == 0 && p_divisions < 0)) {
		return;
	}
	box_prism_subdivide_h = p_divisions > 0 ? p_divisions : 0;
	request_update();
}

int PrimitiveMesh::get_subdivide_height() const { return box_prism_subdivide_h; }

void PrimitiveMesh::set_subdivide_depth(int p_divisions)
{
	if (p_divisions == box_prism_subdivide_d || (box_prism_subdivide_d == 0 && p_divisions < 0)) {
		return;
	}
	box_prism_subdivide_d = p_divisions > 0 ? p_divisions : 0;
	request_update();
}

int PrimitiveMesh::get_subdivide_depth() const { return box_prism_subdivide_d; }

void PrimitiveMesh::set_center_offset(const Vector3& p_offset)
{
	if (p_offset.is_equal_approx(plane_center_offset)) {
		return;
	}
	plane_center_offset = p_offset;
	request_update();
}

Vector3 PrimitiveMesh::get_center_offset() const { return plane_center_offset; }

void PrimitiveMesh::set_orientation(Orientation p_orientation)
{
	if (p_orientation == plane_orientation) {
		return;
	}
	plane_orientation = p_orientation;
	request_update();
}

PrimitiveMesh::Orientation PrimitiveMesh::get_orientation() const { return plane_orientation; }

void PrimitiveMesh::set_left_to_right(float p_left_to_right)
{
	if (Math::is_equal_approx(p_left_to_right, box_prism_left_to_right)) {
		return;
	}
	box_prism_left_to_right = p_left_to_right;
	request_update();
}

float PrimitiveMesh::get_left_to_right() const { return box_prism_left_to_right; }

// Capsule / Cylinder / Sphere / Torus parameters.

void PrimitiveMesh::set_radius(float p_radius)
{
	if (Math::is_equal_approx(radial_radius, p_radius)) {
		return;
	}

	radial_radius = p_radius;
	if (mesh_type == MESH_CAPSULE && radial_radius > radial_height * 0.5f) {
		radial_height = radial_radius * 2.0f;
	}
	_update_lightmap_size();
	request_update();
}

float PrimitiveMesh::get_radius() const { return radial_radius; }

void PrimitiveMesh::set_top_radius(float p_radius)
{
	if (Math::is_equal_approx(p_radius, radial_top_radius)) {
		return;
	}

	radial_top_radius = p_radius;
	_update_lightmap_size();
	request_update();
}

float PrimitiveMesh::get_top_radius() const { return radial_top_radius; }

void PrimitiveMesh::set_bottom_radius(float p_radius)
{
	if (Math::is_equal_approx(p_radius, radial_bottom_radius)) {
		return;
	}

	radial_bottom_radius = p_radius;
	_update_lightmap_size();
	request_update();
}

float PrimitiveMesh::get_bottom_radius() const { return radial_bottom_radius; }

void PrimitiveMesh::set_inner_radius(float p_inner_radius)
{
	if (Math::is_equal_approx(p_inner_radius, radial_inner_radius)) {
		return;
	}
	radial_inner_radius = p_inner_radius;
	_update_lightmap_size();
	request_update();
}

float PrimitiveMesh::get_inner_radius() const { return radial_inner_radius; }

void PrimitiveMesh::set_outer_radius(float p_outer_radius)
{
	if (Math::is_equal_approx(p_outer_radius, radial_outer_radius)) {
		return;
	}
	radial_outer_radius = p_outer_radius;
	_update_lightmap_size();
	request_update();
}

float PrimitiveMesh::get_outer_radius() const { return radial_outer_radius; }

void PrimitiveMesh::set_height(float p_height)
{
	if (Math::is_equal_approx(radial_height, p_height)) {
		return;
	}

	radial_height = p_height;
	if (mesh_type == MESH_CAPSULE && radial_radius > radial_height * 0.5f) {
		radial_radius = radial_height * 0.5f;
	}
	_update_lightmap_size();
	request_update();
}

float PrimitiveMesh::get_height() const { return radial_height; }

void PrimitiveMesh::set_radial_segments(int p_segments)
{
	if (p_segments == radial_radial_segments || (radial_radial_segments == 4 && p_segments < 4)) {
		return;
	}
	radial_radial_segments = p_segments > 4 ? p_segments : 4;
	request_update();
}

int PrimitiveMesh::get_radial_segments() const { return radial_radial_segments; }

void PrimitiveMesh::set_rings(int p_rings)
{
	if (p_rings == radial_rings) {
		return;
	}
	if (mesh_type == MESH_TORUS) {
		ERR_FAIL_COND(p_rings < 3);
	} else if (mesh_type == MESH_SPHERE) {
		ERR_FAIL_COND(p_rings < 1);
	} else {
		ERR_FAIL_COND(p_rings < 0);
	}
	radial_rings = p_rings;
	request_update();
}

int PrimitiveMesh::get_rings() const { return radial_rings; }

void PrimitiveMesh::set_ring_segments(int p_ring_segments)
{
	if (p_ring_segments == radial_ring_segments) {
		return;
	}
	ERR_FAIL_COND(p_ring_segments < 3);
	radial_ring_segments = p_ring_segments;
	request_update();
}

int PrimitiveMesh::get_ring_segments() const { return radial_ring_segments; }

void PrimitiveMesh::set_cap_top(bool p_cap_top)
{
	if (p_cap_top == radial_cap_top) {
		return;
	}
	radial_cap_top = p_cap_top;
	request_update();
}

bool PrimitiveMesh::is_cap_top() const { return radial_cap_top; }

void PrimitiveMesh::set_cap_bottom(bool p_cap_bottom)
{
	if (p_cap_bottom == radial_cap_bottom) {
		return;
	}
	radial_cap_bottom = p_cap_bottom;
	request_update();
}

bool PrimitiveMesh::is_cap_bottom() const { return radial_cap_bottom; }

void PrimitiveMesh::set_is_hemisphere(bool p_is_hemisphere)
{
	if (p_is_hemisphere == radial_is_hemisphere) {
		return;
	}
	radial_is_hemisphere = p_is_hemisphere;
	_update_lightmap_size();
	request_update();
}

bool PrimitiveMesh::get_is_hemisphere() const { return radial_is_hemisphere; }

// TubeTrail / RibbonTrail parameters.

void PrimitiveMesh::set_radial_steps(int p_radial_steps)
{
	if (p_radial_steps == trail_radial_steps) {
		return;
	}
	ERR_FAIL_COND(p_radial_steps < 3 || p_radial_steps > 128);
	trail_radial_steps = p_radial_steps;
	request_update();
}

int PrimitiveMesh::get_radial_steps() const { return trail_radial_steps; }

void PrimitiveMesh::set_sections(int p_sections)
{
	if (p_sections == trail_sections) {
		return;
	}
	ERR_FAIL_COND(p_sections < 2 || p_sections > 128);
	trail_sections = p_sections;
	request_update();
}

int PrimitiveMesh::get_sections() const { return trail_sections; }

void PrimitiveMesh::set_section_length(float p_section_length)
{
	if (p_section_length == trail_section_length) {
		return;
	}
	trail_section_length = p_section_length;
	request_update();
}

float PrimitiveMesh::get_section_length() const { return trail_section_length; }

void PrimitiveMesh::set_section_rings(int p_section_rings)
{
	if (p_section_rings == trail_section_rings) {
		return;
	}
	ERR_FAIL_COND(p_section_rings < 1 || p_section_rings > 1024);
	trail_section_rings = p_section_rings;
	request_update();
}

int PrimitiveMesh::get_section_rings() const { return trail_section_rings; }

void PrimitiveMesh::set_section_segments(int p_section_segments)
{
	if (p_section_segments == trail_section_segments) {
		return;
	}
	ERR_FAIL_COND(p_section_segments < 1 || p_section_segments > 1024);
	trail_section_segments = p_section_segments;
	request_update();
}

int PrimitiveMesh::get_section_segments() const { return trail_section_segments; }

void PrimitiveMesh::set_ribbon_size(float p_size)
{
	if (Math::is_equal_approx(p_size, trail_ribbon_size)) {
		return;
	}
	trail_ribbon_size = p_size;
	request_update();
}

float PrimitiveMesh::get_ribbon_size() const { return trail_ribbon_size; }

void PrimitiveMesh::set_ribbon_shape(RibbonShape p_shape)
{
	if (p_shape == trail_ribbon_shape) {
		return;
	}
	trail_ribbon_shape = p_shape;
	request_update();
}

PrimitiveMesh::RibbonShape PrimitiveMesh::get_ribbon_shape() const { return trail_ribbon_shape; }

void PrimitiveMesh::set_curve(const Ref<Curve>& p_curve)
{
	if (trail_curve == p_curve) {
		return;
	}
	trail_curve = p_curve;
	request_update();
}

Ref<Curve> PrimitiveMesh::get_curve() const { return trail_curve; }

void PrimitiveMesh::_curve_changed() { request_update(); }

// Text parameters.

void PrimitiveMesh::_font_changed()
{
	if (text_state) {
		std::get<22>(*text_state) = true;
		std::get<23>(*text_state) = true;
	}
	request_update();
}

void PrimitiveMesh::set_horizontal_alignment(HorizontalAlignment p_alignment)
{
	ERR_FAIL_INDEX((int)p_alignment, 4);
	TextMeshState& ts = _ensure_text_state();
	if (std::get<11>(ts) != p_alignment) {
		if (std::get<11>(ts) == HORIZONTAL_ALIGNMENT_FILL ||
			p_alignment == HORIZONTAL_ALIGNMENT_FILL) {
			std::get<20>(ts) = true;
		}
		std::get<11>(ts) = p_alignment;
		request_update();
	}
}

HorizontalAlignment PrimitiveMesh::get_horizontal_alignment() const
{
	return std::get<11>(_get_text_state());
}

void PrimitiveMesh::set_vertical_alignment(VerticalAlignment p_alignment)
{
	ERR_FAIL_INDEX((int)p_alignment, 4);
	TextMeshState& ts = _ensure_text_state();
	if (std::get<12>(ts) != p_alignment) {
		std::get<12>(ts) = p_alignment;
		request_update();
	}
}

VerticalAlignment PrimitiveMesh::get_vertical_alignment() const
{
	return std::get<12>(_get_text_state());
}

void PrimitiveMesh::set_text(const String& p_string)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<2>(ts) != p_string) {
		std::get<2>(ts) = p_string;
		std::get<3>(ts) = p_string;
		std::get<21>(ts) = true;
		request_update();
	}
}

String PrimitiveMesh::get_text() const { return std::get<2>(_get_text_state()); }

void PrimitiveMesh::set_font(const Ref<Font>& p_font)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<5>(ts) != p_font) {
		std::get<5>(ts) = p_font;
		std::get<22>(ts) = true;
		std::get<23>(ts) = true;
		request_update();
	}
}

Ref<Font> PrimitiveMesh::get_font() const { return std::get<5>(_get_text_state()); }

Ref<Font> PrimitiveMesh::_get_font_or_default() const
{
	if (text_state && std::get<5>(*text_state).is_valid()) {
		return std::get<5>(*text_state);
	}
	return ThemeDB::get_fallback_font();
}

void PrimitiveMesh::set_font_size(int p_size)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<4>(ts) != p_size) {
		std::get<4>(ts) = CLAMP(p_size, 1, 127);
		std::get<22>(ts) = true;
		std::get<23>(ts) = true;
		request_update();
	}
}

int PrimitiveMesh::get_font_size() const { return std::get<4>(_get_text_state()); }

void PrimitiveMesh::set_line_spacing(float p_line_spacing)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<9>(ts) != p_line_spacing) {
		std::get<9>(ts) = p_line_spacing;
		request_update();
	}
}

float PrimitiveMesh::get_line_spacing() const { return std::get<9>(_get_text_state()); }

void PrimitiveMesh::set_autowrap_mode(TextServer::AutowrapMode p_mode)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<6>(ts) != p_mode) {
		std::get<6>(ts) = p_mode;
		std::get<20>(ts) = true;
		request_update();
	}
}

TextServer::AutowrapMode PrimitiveMesh::get_autowrap_mode() const
{
	return std::get<6>(_get_text_state());
}

void PrimitiveMesh::set_justification_flags(uint32_t p_flags)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<7>(ts) != p_flags) {
		std::get<7>(ts) = p_flags;
		std::get<20>(ts) = true;
		request_update();
	}
}

uint32_t PrimitiveMesh::get_justification_flags() const { return std::get<7>(_get_text_state()); }

void PrimitiveMesh::set_depth(real_t p_depth)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<17>(ts) != p_depth) {
		std::get<17>(ts) = MAX(p_depth, 0.0);
		request_update();
	}
}

real_t PrimitiveMesh::get_depth() const { return std::get<17>(_get_text_state()); }

void PrimitiveMesh::set_width(real_t p_width)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<8>(ts) != p_width) {
		std::get<8>(ts) = p_width;
		std::get<20>(ts) = true;
		request_update();
	}
}

real_t PrimitiveMesh::get_width() const { return std::get<8>(_get_text_state()); }

void PrimitiveMesh::set_pixel_size(real_t p_amount)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<18>(ts) != p_amount) {
		std::get<18>(ts) = CLAMP(p_amount, 0.0001, 128.0);
		std::get<23>(ts) = true;
		request_update();
	}
}

real_t PrimitiveMesh::get_pixel_size() const { return std::get<18>(_get_text_state()); }

void PrimitiveMesh::set_offset(const Point2& p_offset)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<10>(ts) != p_offset) {
		std::get<10>(ts) = p_offset;
		request_update();
	}
}

Point2 PrimitiveMesh::get_offset() const { return std::get<10>(_get_text_state()); }

void PrimitiveMesh::set_curve_step(real_t p_step)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<19>(ts) != p_step) {
		std::get<19>(ts) = CLAMP(p_step, 0.1, 10.0);
		std::get<23>(ts) = true;
		request_update();
	}
}

real_t PrimitiveMesh::get_curve_step() const { return std::get<19>(_get_text_state()); }

void PrimitiveMesh::set_text_direction(TextServer::Direction p_text_direction)
{
	ERR_FAIL_COND((int)p_text_direction < -1 || (int)p_text_direction > 3);
	TextMeshState& ts = _ensure_text_state();
	if (std::get<15>(ts) != p_text_direction) {
		std::get<15>(ts) = p_text_direction;
		std::get<21>(ts) = true;
		request_update();
	}
}

TextServer::Direction PrimitiveMesh::get_text_direction() const
{
	return std::get<15>(_get_text_state());
}

void PrimitiveMesh::set_language(const String& p_language)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<14>(ts) != p_language) {
		std::get<14>(ts) = p_language;
		std::get<21>(ts) = true;
		request_update();
	}
}

String PrimitiveMesh::get_language() const { return std::get<14>(_get_text_state()); }

void PrimitiveMesh::set_structured_text_bidi_override(TextServer::StructuredTextParser p_parser)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<16>(ts) != p_parser) {
		std::get<16>(ts) = p_parser;
		std::get<21>(ts) = true;
		request_update();
	}
}

TextServer::StructuredTextParser PrimitiveMesh::get_structured_text_bidi_override() const
{
	return std::get<16>(_get_text_state());
}

void PrimitiveMesh::set_uppercase(bool p_uppercase)
{
	TextMeshState& ts = _ensure_text_state();
	if (std::get<13>(ts) != p_uppercase) {
		std::get<13>(ts) = p_uppercase;
		std::get<21>(ts) = true;
		request_update();
	}
}

bool PrimitiveMesh::is_uppercase() const { return std::get<13>(_get_text_state()); }

#ifdef PADDING_REF_SIZE
#undef PADDING_REF_SIZE
#endif

// --- importer_mesh.cpp ---

#include "servers/display/display_server.h"

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_3D_DISABLED

#include <cfloat> // FLT_EPSILON

String ImporterMesh::validate_blend_shape_name(const String& p_name)
{
	return p_name.replace_char(':', '_');
}

void ImporterMesh::add_blend_shape(const String& p_name)
{
	ERR_FAIL_COND(surfaces.size() > 0);
	blend_shapes.push_back(validate_blend_shape_name(p_name));
}

int ImporterMesh::get_blend_shape_count() const { return blend_shapes.size(); }

String ImporterMesh::get_blend_shape_name(int p_blend_shape) const
{
	ERR_FAIL_INDEX_V(p_blend_shape, blend_shapes.size(), String());
	return blend_shapes[p_blend_shape];
}

void ImporterMesh::set_blend_shape_mode(Mesh::BlendShapeMode p_blend_shape_mode)
{
	blend_shape_mode = p_blend_shape_mode;
}

Mesh::BlendShapeMode ImporterMesh::get_blend_shape_mode() const { return blend_shape_mode; }

int ImporterMesh::get_surface_count() const { return surfaces.size(); }

Mesh::PrimitiveType ImporterMesh::get_surface_primitive_type(int p_surface)
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), Mesh::PRIMITIVE_MAX);
	return std::get<0>(surfaces[p_surface]);
}

String ImporterMesh::get_surface_name(int p_surface) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), String());
	return std::get<4>(surfaces[p_surface]);
}

void ImporterMesh::set_surface_name(int p_surface, const String& p_name)
{
	ERR_FAIL_INDEX(p_surface, surfaces.size());
	std::get<4>(surfaces.write[p_surface]) = p_name;
	mesh.unref();
}

int ImporterMesh::get_surface_lod_count(int p_surface) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), 0);
	return std::get<2>(surfaces[p_surface]).size();
}

Vector<int> ImporterMesh::get_surface_lod_indices(int p_surface, int p_lod) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), Vector<int>());
	ERR_FAIL_INDEX_V(p_lod, std::get<2>(surfaces[p_surface]).size(), Vector<int>());

	return std::get<2>(surfaces[p_surface])[p_lod].first;
}

float ImporterMesh::get_surface_lod_size(int p_surface, int p_lod) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), 0);
	ERR_FAIL_INDEX_V(p_lod, std::get<2>(surfaces[p_surface]).size(), 0);
	return std::get<2>(surfaces[p_surface])[p_lod].second;
}

uint64_t ImporterMesh::get_surface_format(int p_surface) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), 0);
	return std::get<5>(surfaces[p_surface]);
}

Ref<Material> ImporterMesh::get_surface_material(int p_surface) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), Ref<Material>());
	return std::get<3>(surfaces[p_surface]);
}

void ImporterMesh::set_surface_material(int p_surface, const Ref<Material>& p_material)
{
	ERR_FAIL_INDEX(p_surface, surfaces.size());
	std::get<3>(surfaces.write[p_surface]) = p_material;
	mesh.unref();
}

template <typename T>
static Vector<T> _remap_array(
	Vector<T> p_array, const Vector<uint32_t>& p_remap, uint32_t p_vertex_count)
{
	ERR_FAIL_COND_V(p_array.size() % p_remap.size() != 0, p_array);
	int num_elements = p_array.size() / p_remap.size();
	T* data = p_array.ptrw();
	SurfaceTool::remap_vertex_func(
		data, data, p_remap.size(), sizeof(T) * num_elements, p_remap.ptr());
	p_array.resize(p_vertex_count * num_elements);
	return p_array;
}

#define VERTEX_SKIN_FUNC(                                                                          \
	bone_count, vert_idx, read_array, write_array, transform_array, bone_array, weight_array)      \
	Vector3 transformed_vert;                                                                      \
	for (unsigned int weight_idx = 0; weight_idx < bone_count; weight_idx++) {                     \
		int bone_idx = bone_array[vert_idx * bone_count + weight_idx];                             \
		float w = weight_array[vert_idx * bone_count + weight_idx];                                \
		if (w < FLT_EPSILON) {                                                                     \
			continue;                                                                              \
		}                                                                                          \
		ERR_FAIL_INDEX(bone_idx, static_cast<int>(transform_array.size()));                        \
		transformed_vert += transform_array[bone_idx].xform(read_array[vert_idx]) * w;             \
	}                                                                                              \
	write_array[vert_idx] = transformed_vert;

bool ImporterMesh::has_mesh() const { return mesh.is_valid(); }

void ImporterMesh::clear()
{
	surfaces.clear();
	blend_shapes.clear();
	mesh.unref();
}

Ref<ImporterMesh> ImporterMesh::get_shadow_mesh() const { return shadow_mesh; }

Vector<Face3> ImporterMesh::get_faces() const {}

#ifndef PHYSICS_3D_DISABLED
Vector<Ref<Shape3D>> ImporterMesh::convex_decompose(
	const Ref<MeshConvexDecompositionSettings>& p_settings) const
{
	ERR_FAIL_NULL_V(Mesh::convex_decomposition_function, Vector<Ref<Shape3D>>());

	const Vector<Face3> faces = get_faces();
	int face_count = faces.size();

	Vector<Vector3> vertices;
	uint32_t vertex_count = 0;
	vertices.resize(face_count * 3);
	Vector<uint32_t> indices;
	indices.resize(face_count * 3);
	{
		HashMap<Vector3, uint32_t> vertex_map;
		Vector3* vertex_w = vertices.ptrw();
		uint32_t* index_w = indices.ptrw();
		for (int i = 0; i < face_count; i++) {
			for (int j = 0; j < 3; j++) {
				const Vector3& vertex = faces[i].vertex[j];
				HashMap<Vector3, uint32_t>::Iterator found_vertex = vertex_map.find(vertex);
				uint32_t index;
				if (found_vertex) {
					index = found_vertex->value;
				}
				else {
					index = vertex_count++;
					vertex_map[vertex] = index;
					vertex_w[index] = vertex;
				}
				index_w[i * 3 + j] = index;
			}
		}
	}
	vertices.resize(vertex_count);

	Vector<Vector<Vector3>> decomposed = Mesh::convex_decomposition_function(
		(real_t*)vertices.ptr(), vertex_count, indices.ptr(), face_count, p_settings, nullptr);

	Vector<Ref<Shape3D>> ret;

	for (int i = 0; i < decomposed.size(); i++) {
		Ref<Shape3D> shape = memnew(Shape3D(Shape3D::SHAPE_CONVEX_POLYGON));
		shape->set_points(decomposed[i]);
		ret.push_back(shape);
	}

	return ret;
}

Ref<Shape3D> ImporterMesh::create_trimesh_shape() const
{
	Vector<Face3> faces = get_faces();
	if (faces.is_empty()) {
		return Ref<Shape3D>();
	}

	Vector<Vector3> face_points;
	face_points.resize(faces.size() * 3);

	for (int i = 0; i < face_points.size(); i += 3) {
		Face3 f = faces.get(i / 3);
		face_points.set(i, f.vertex[0]);
		face_points.set(i + 1, f.vertex[1]);
		face_points.set(i + 2, f.vertex[2]);
	}

	Ref<Shape3D> shape = memnew(Shape3D(Shape3D::SHAPE_CONCAVE_POLYGON));
	shape->set_faces(face_points);
	return shape;
}
#endif // PHYSICS_3D_DISABLED

Ref<NavigationMesh> ImporterMesh::create_navigation_mesh()
{
	Vector<Face3> faces = get_faces();
	if (faces.is_empty()) {
		return Ref<NavigationMesh>();
	}

	HashMap<Vector3, int> unique_vertices;
	Vector<Vector<int>> face_polygons;
	face_polygons.resize(faces.size());

	for (int i = 0; i < faces.size(); i++) {
		Vector<int> face_indices;
		face_indices.resize(3);
		for (int j = 0; j < 3; j++) {
			Vector3 v = faces[i].vertex[j];
			int idx;
			if (unique_vertices.has(v)) {
				idx = unique_vertices[v];
			}
			else {
				idx = unique_vertices.size();
				unique_vertices[v] = idx;
			}
			face_indices.write[j] = idx;
		}
		face_polygons.write[i] = face_indices;
	}

	Vector<Vector3> vertices;
	vertices.resize(unique_vertices.size());
	for (const KeyValue<Vector3, int>& E : unique_vertices) {
		vertices.write[E.value] = E.key;
	}

	Ref<NavigationMesh> nm;
	nm.instantiate();
	nm->set_data(vertices, face_polygons);

	return nm;
}

extern bool (*array_mesh_lightmap_unwrap_callback)(float p_texel_size, const float* p_vertices,
	const float* p_normals, int p_vertex_count, const int* p_indices, int p_index_count,
	const uint8_t* p_cache_data, bool* r_use_cache, uint8_t** r_mesh_cache, int* r_mesh_cache_size,
	float** r_uv, int** r_vertex, int* r_vertex_count, int** r_index, int* r_index_count,
	int* r_size_hint_x, int* r_size_hint_y);


static const uint32_t custom_shift[RSE::ARRAY_CUSTOM_COUNT] = {Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT,
	Mesh::ARRAY_FORMAT_CUSTOM1_SHIFT, Mesh::ARRAY_FORMAT_CUSTOM2_SHIFT,
	Mesh::ARRAY_FORMAT_CUSTOM3_SHIFT};

void ImporterMesh::set_lightmap_size_hint(const Size2i& p_size) { lightmap_size_hint = p_size; }

Size2i ImporterMesh::get_lightmap_size_hint() const { return lightmap_size_hint; }

Ref<ArrayMesh> ImporterMesh::get_mesh(Ref<ArrayMesh> const&)
{
	Ref<ArrayMesh> am = memnew(ArrayMesh);
	return am;
}

Ref<ImporterMesh> ImporterMesh::from_mesh(Ref<Mesh> const&)
{
	Ref<ImporterMesh> im = memnew(ImporterMesh);
	return im;
}

#ifdef VERTEX_SKIN_FUNC
#undef VERTEX_SKIN_FUNC
#endif

// --- mesh_library.cpp ---

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h" // IWYU pragma: keep // Needed to bind RSE enums.

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.h"
#endif // PHYSICS_3D_DISABLED

bool MeshLibrary::_validate_index(int p_idx)
{
	if (unlikely(!item_map.has(p_idx))) {
		if (!init_property) {
			ERR_FAIL_V_MSG(
				false, vformat("Requested for nonexistent MeshLibrary item '%d'.", p_idx));
		}
		create_item(p_idx);
	}

	return true;
}

void MeshLibrary::set_item_name(int p_item, const String& p_name)
{
	if (_validate_index(p_item)) {
		std::get<0>(item_map[p_item]) = p_name;
		emit_changed();
	}
}

void MeshLibrary::set_item_category(int p_item, const String& p_category)
{
	if (_validate_index(p_item)) {
		std::get<1>(item_map[p_item]) = p_category;
		emit_changed();
	}
}

void MeshLibrary::set_item_mesh(int p_item, const Ref<Mesh>& p_mesh)
{
	if (_validate_index(p_item)) {
		std::get<2>(item_map[p_item]) = p_mesh;
		emit_changed();
	}
}

void MeshLibrary::set_item_mesh_transform(int p_item, const Transform3D& p_transform)
{
	if (_validate_index(p_item)) {
		std::get<3>(item_map[p_item]) = p_transform;
		emit_changed();
	}
}

void MeshLibrary::set_item_mesh_cast_shadow(
	int p_item, RSE::ShadowCastingSetting p_shadow_casting_setting)
{
	if (_validate_index(p_item)) {
		std::get<4>(item_map[p_item]) = p_shadow_casting_setting;
		emit_changed();
	}
}

void MeshLibrary::set_item_navigation_mesh(int p_item, const Ref<NavigationMesh>& p_navigation_mesh)
{
	if (_validate_index(p_item)) {
		std::get<7>(item_map[p_item]) = p_navigation_mesh;
		emit_changed();
	}
}

void MeshLibrary::set_item_navigation_mesh_transform(int p_item, const Transform3D& p_transform)
{
	if (_validate_index(p_item)) {
		std::get<8>(item_map[p_item]) = p_transform;
		emit_changed();
	}
}

void MeshLibrary::set_item_navigation_layers(int p_item, uint32_t p_navigation_layers)
{
	if (_validate_index(p_item)) {
		std::get<9>(item_map[p_item]) = p_navigation_layers;
		emit_changed();
	}
}

void MeshLibrary::set_item_preview(int p_item, const Ref<Texture2D>& p_preview)
{
	if (_validate_index(p_item)) {
		std::get<6>(item_map[p_item]) = p_preview;
		emit_changed();
	}
}

String MeshLibrary::get_item_name(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), "",
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return std::get<0>(item_map[p_item]);
}

String MeshLibrary::get_item_category(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), String(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return std::get<1>(item_map[p_item]);
}

Ref<Mesh> MeshLibrary::get_item_mesh(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Ref<Mesh>(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return std::get<2>(item_map[p_item]);
}

Transform3D MeshLibrary::get_item_mesh_transform(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Transform3D(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return std::get<3>(item_map[p_item]);
}

RSE::ShadowCastingSetting MeshLibrary::get_item_mesh_cast_shadow(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), RSE::ShadowCastingSetting::SHADOW_CASTING_SETTING_ON,
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return std::get<4>(item_map[p_item]);
}

#ifndef PHYSICS_3D_DISABLED
Vector<MeshLibrary::ShapeData> MeshLibrary::get_item_shapes(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Vector<ShapeData>(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return std::get<5>(item_map[p_item]);
}
#endif // PHYSICS_3D_DISABLED

Ref<NavigationMesh> MeshLibrary::get_item_navigation_mesh(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Ref<NavigationMesh>(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return std::get<7>(item_map[p_item]);
}

Transform3D MeshLibrary::get_item_navigation_mesh_transform(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Transform3D(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return std::get<8>(item_map[p_item]);
}

uint32_t MeshLibrary::get_item_navigation_layers(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), 0,
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return std::get<9>(item_map[p_item]);
}

Ref<Texture2D> MeshLibrary::get_item_preview(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Ref<Texture2D>(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return std::get<6>(item_map[p_item]);
}

bool MeshLibrary::has_item(int p_item) const { return item_map.has(p_item); }

Vector<int> MeshLibrary::get_item_list() const
{
	Vector<int> ret;
	ret.resize(item_map.size());
	int idx = 0;
	for (const KeyValue<int, Item>& E : item_map) {
		ret.write[idx++] = E.key;
	}

	return ret;
}

int MeshLibrary::find_item_by_name(const String& p_name) const
{
	for (const KeyValue<int, Item>& E : item_map) {
		if (std::get<0>(E.value) == p_name) {
			return E.key;
		}
	}
	return -1;
}

int MeshLibrary::get_last_unused_item_id() const
{
	if (!item_map.size()) {
		return 0;
	}
	else {
		return item_map.back()->key() + 1;
	}
}

void MeshLibrary::reset_state() { clear(); }

void MeshLibrary::create_item(int p_item) { item_map[p_item] = make_item(); }

void MeshLibrary::clear() {}

// --- skin.cpp ---

#include "servers/display/display_server.h"

void Skin::set_bind_count(int p_size)
{
	ERR_FAIL_COND(p_size < 0);
	int old_size = bind_count;
	binds.resize(p_size);
	binds_ptr = binds.ptrw();
	for (int i = old_size; i < p_size; i++) {
		binds_ptr[i].first.first = -1;
	}
	bind_count = p_size;
	emit_changed();
}

void Skin::add_bind(int p_bone, const Transform3D& p_pose)
{
	uint32_t index = bind_count;
	set_bind_count(bind_count + 1);
	set_bind_bone(index, p_bone);
	set_bind_pose(index, p_pose);
}

void Skin::add_named_bind(const String& p_name, const Transform3D& p_pose)
{
	uint32_t index = bind_count;
	set_bind_count(bind_count + 1);
	set_bind_name(index, p_name);
	set_bind_pose(index, p_pose);
}

void Skin::set_bind_bone(int p_index, int p_bone)
{
	ERR_FAIL_INDEX(p_index, bind_count);
	binds_ptr[p_index].first.first = p_bone;
	emit_changed();
}

void Skin::set_bind_pose(int p_index, const Transform3D& p_pose)
{
	ERR_FAIL_INDEX(p_index, bind_count);
	binds_ptr[p_index].second = p_pose;
	emit_changed();
}

void Skin::clear_binds()
{
	binds.clear();
	binds_ptr = nullptr;
	bind_count = 0;
	emit_changed();
}

void Skin::reset_state() { clear_binds(); }

void Skin::set_bind_name(int p_index, const String& p_name) {}

#endif // !defined(_3D_DISABLED)
// --- color_palette.cpp ---

#include "servers/display/display_server.h"

#include "servers/display/display_server.h"

/*************************************************************************/
/*  Font                                                                 */
/*************************************************************************/

bool Font::_is_base_cyclic(const Ref<Font>& p_f, int p_depth) const
{
	ERR_FAIL_COND_V(p_depth > MAX_FALLBACK_DEPTH, true);
	if (p_f.is_null()) {
		return false;
	}
	if (p_f == this) {
		return true;
	}
	Ref<FontVariation> fv = p_f;
	if (fv.is_valid()) {
		return _is_base_cyclic(fv->get_base_font(), p_depth + 1);
	}
	Ref<SystemFont> fs = p_f;
	if (fs.is_valid()) {
		return _is_base_cyclic(fs->get_base_font(), p_depth + 1);
	}
	return false;
}

static float _measure_glyph_run(
	const RID& p_font_rid, const String& p_text, int p_font_size, int p_len)
{
	float total_w = 0.0f;
	int64_t prev_glyph = 0;
	for (int i = 0; i < p_len; i++) {
		char32_t c = p_text[i];
		if (c == '\r' || c == '\n') {
			continue;
		}
		int64_t glyph = TS->font_get_glyph_index(p_font_rid, p_font_size, c, 0);
		if (prev_glyph != 0 && glyph != 0) {
			total_w += TS->font_get_kerning(
							 p_font_rid, p_font_size, Vector2i((int32_t)prev_glyph, (int32_t)glyph))
						   .x;
		}
		total_w += TS->font_get_glyph_advance(p_font_rid, p_font_size, glyph).x;
		prev_glyph = glyph;
	}
	return total_w;
}

real_t Font::draw_char_outline(RID p_canvas_item, const Point2& p_pos, char32_t p_char,
	int p_font_size, int p_size, const Color& p_modulate, float p_oversampling) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null()) {
		return 0.0;
	}
	int64_t glyph = TS->font_get_glyph_index(font_rid, p_font_size, p_char, 0);
	TS->font_draw_glyph_outline(
		font_rid, p_canvas_item, p_font_size, p_size, p_pos, glyph, p_modulate, p_oversampling);
	return TS->font_get_glyph_advance(font_rid, p_font_size, glyph).x;
}

real_t Font::draw_char(RID p_canvas_item, const Point2& p_pos, char32_t p_char, int p_font_size,
	const Color& p_modulate, float p_oversampling) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null()) {
		return 0.0;
	}
	int64_t glyph = TS->font_get_glyph_index(font_rid, p_font_size, p_char, 0);
	TS->font_draw_glyph(
		font_rid, p_canvas_item, p_font_size, p_pos, glyph, p_modulate, p_oversampling);
	return TS->font_get_glyph_advance(font_rid, p_font_size, glyph).x;
}

void Font::draw_multiline_string(RID p_canvas_item, const Point2& p_pos, const String& p_text,
	HorizontalAlignment p_alignment, float p_width, int p_font_size, int p_max_lines,
	const Color& p_modulate, uint32_t p_brk_flags, uint32_t p_jst_flags,
	TextServer::Direction p_direction, TextServer::Orientation p_orientation,
	float p_oversampling) const
{
	Vector<String> lines = p_text.split("\n");
	float line_h = MAX(1.0f, get_height(p_font_size));
	Point2 cur_pos = p_pos;
	int count = lines.size();
	if (p_max_lines > 0 && count > p_max_lines) {
		count = p_max_lines;
	}
	for (int i = 0; i < count; i++) {
		draw_string(p_canvas_item, cur_pos, lines[i], p_alignment, p_width, p_font_size, p_modulate,
			p_jst_flags, p_direction, p_orientation, p_oversampling);
		cur_pos.y += line_h;
	}
}

void Font::draw_multiline_string_outline(RID p_canvas_item, const Point2& p_pos,
	const String& p_text, HorizontalAlignment p_alignment, float p_width, int p_font_size,
	int p_max_lines, int p_size, const Color& p_modulate, uint32_t p_brk_flags,
	uint32_t p_jst_flags, TextServer::Direction p_direction, TextServer::Orientation p_orientation,
	float p_oversampling) const
{
	Vector<String> lines = p_text.split("\n");
	float line_h = MAX(1.0f, get_height(p_font_size));
	Point2 cur_pos = p_pos;
	int count = lines.size();
	if (p_max_lines > 0 && count > p_max_lines) {
		count = p_max_lines;
	}
	for (int i = 0; i < count; i++) {
		draw_string_outline(p_canvas_item, cur_pos, lines[i], p_alignment, p_width, p_font_size,
			p_size, p_modulate, p_jst_flags, p_direction, p_orientation, p_oversampling);
		cur_pos.y += line_h;
	}
}

void Font::draw_string_outline(RID p_canvas_item, const Point2& p_pos, const String& p_text,
	HorizontalAlignment p_alignment, float p_width, int p_font_size, int p_size,
	const Color& p_modulate, uint32_t p_jst_flags, TextServer::Direction p_direction,
	TextServer::Orientation p_orientation, float p_oversampling) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null() || p_text.is_empty() || p_font_size <= 0) {
		return;
	}
	if (p_width == 0.0f) {
		return;
	}

	String draw_text = p_text;
	float text_w = _measure_glyph_run(font_rid, draw_text, p_font_size, draw_text.length());
	if (p_width > 0.0f && text_w > p_width) {
		const String ellipsis = "...";
		const float ellipsis_w = _measure_glyph_run(font_rid, ellipsis, p_font_size, 3);
		if (ellipsis_w <= p_width) {
			int keep = draw_text.length();
			while (keep > 0 &&
				   _measure_glyph_run(font_rid, draw_text, p_font_size, keep) + ellipsis_w >
					   p_width) {
				keep--;
			}
			draw_text = draw_text.substr(0, keep) + ellipsis;
			text_w = _measure_glyph_run(font_rid, draw_text, p_font_size, draw_text.length());
		}
		else {
			int keep = draw_text.length();
			while (keep > 0 &&
				   _measure_glyph_run(font_rid, draw_text, p_font_size, keep) > p_width) {
				keep--;
			}
			draw_text = draw_text.substr(0, keep);
			text_w = _measure_glyph_run(font_rid, draw_text, p_font_size, draw_text.length());
		}
	}

	Point2 ofs = p_pos;
	if (p_width > 0.0f && text_w < p_width) {
		if (p_alignment == HORIZONTAL_ALIGNMENT_CENTER) {
			ofs.x += Math::floor((p_width - text_w) * 0.5f);
		}
		else if (p_alignment == HORIZONTAL_ALIGNMENT_RIGHT) {
			ofs.x += Math::floor(p_width - text_w);
		}
	}

	int64_t prev_glyph = 0;
	for (int i = 0; i < draw_text.length(); i++) {
		char32_t c = draw_text[i];
		if (c == '\r' || c == '\n') {
			continue;
		}
		int64_t glyph = TS->font_get_glyph_index(font_rid, p_font_size, c, 0);
		if (prev_glyph != 0 && glyph != 0) {
			ofs.x += TS->font_get_kerning(
						   font_rid, p_font_size, Vector2i((int32_t)prev_glyph, (int32_t)glyph))
						 .x;
		}
		if (glyph != 0) {
			TS->font_draw_glyph_outline(font_rid, p_canvas_item, p_font_size, p_size, ofs, glyph,
				p_modulate, p_oversampling);
		}
		ofs.x += TS->font_get_glyph_advance(font_rid, p_font_size, glyph).x;
		prev_glyph = glyph;
	}
}

void Font::draw_string(RID p_canvas_item, const Point2& p_pos, const String& p_text,
	HorizontalAlignment p_alignment, float p_width, int p_font_size, const Color& p_modulate,
	uint32_t p_jst_flags, TextServer::Direction p_direction, TextServer::Orientation p_orientation,
	float p_oversampling) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null() || p_text.is_empty() || p_font_size <= 0) {
		return;
	}
	if (p_width == 0.0f) {
		return;
	}

	String draw_text = p_text;
	float text_w = _measure_glyph_run(font_rid, draw_text, p_font_size, draw_text.length());
	if (p_width > 0.0f && text_w > p_width) {
		const String ellipsis = "...";
		const float ellipsis_w = _measure_glyph_run(font_rid, ellipsis, p_font_size, 3);
		if (ellipsis_w <= p_width) {
			int keep = draw_text.length();
			while (keep > 0 &&
				   _measure_glyph_run(font_rid, draw_text, p_font_size, keep) + ellipsis_w >
					   p_width) {
				keep--;
			}
			draw_text = draw_text.substr(0, keep) + ellipsis;
			text_w = _measure_glyph_run(font_rid, draw_text, p_font_size, draw_text.length());
		}
		else {
			int keep = draw_text.length();
			while (keep > 0 &&
				   _measure_glyph_run(font_rid, draw_text, p_font_size, keep) > p_width) {
				keep--;
			}
			draw_text = draw_text.substr(0, keep);
			text_w = _measure_glyph_run(font_rid, draw_text, p_font_size, draw_text.length());
		}
	}

	Point2 ofs = p_pos;
	if (p_width > 0.0f && text_w < p_width) {
		if (p_alignment == HORIZONTAL_ALIGNMENT_CENTER) {
			ofs.x += Math::floor((p_width - text_w) * 0.5f);
		}
		else if (p_alignment == HORIZONTAL_ALIGNMENT_RIGHT) {
			ofs.x += Math::floor(p_width - text_w);
		}
	}

	int64_t prev_glyph = 0;
	for (int i = 0; i < draw_text.length(); i++) {
		char32_t c = draw_text[i];
		if (c == '\r' || c == '\n') {
			continue;
		}
		int64_t glyph = TS->font_get_glyph_index(font_rid, p_font_size, c, 0);
		if (prev_glyph != 0 && glyph != 0) {
			ofs.x += TS->font_get_kerning(
						   font_rid, p_font_size, Vector2i((int32_t)prev_glyph, (int32_t)glyph))
						 .x;
		}
		if (glyph != 0) {
			TS->font_draw_glyph(
				font_rid, p_canvas_item, p_font_size, ofs, glyph, p_modulate, p_oversampling);
		}
		ofs.x += TS->font_get_glyph_advance(font_rid, p_font_size, glyph).x;
		prev_glyph = glyph;
	}
}

real_t Font::get_ascent(int p_font_size) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null()) {
		return 0.0;
	}
	return TS->font_get_ascent(font_rid, p_font_size) + get_spacing(TextServer::SPACING_TOP);
}

Size2 Font::get_char_size(char32_t p_char, int p_font_size) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null()) {
		return Size2();
	}
	int64_t glyph = TS->font_get_glyph_index(font_rid, p_font_size, p_char, 0);
	return Size2(
		TS->font_get_glyph_advance(font_rid, p_font_size, glyph).x, get_height(p_font_size));
}

real_t Font::get_descent(int p_font_size) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null()) {
		return 0.0;
	}
	return TS->font_get_descent(font_rid, p_font_size) + get_spacing(TextServer::SPACING_BOTTOM);
}

real_t Font::get_height(int p_font_size) const
{
	return get_ascent(p_font_size) + get_descent(p_font_size);
}

Size2 Font::get_multiline_string_size(const String& p_text, HorizontalAlignment p_alignment,
	float p_width, int p_font_size, int p_max_lines, uint32_t p_brk_flags, uint32_t p_jst_flags,
	TextServer::Direction p_direction, TextServer::Orientation p_orientation) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null() || p_text.is_empty()) {
		return Size2();
	}
	Vector<String> lines = p_text.split("\n");
	int count = lines.size();
	if (p_max_lines > 0 && count > p_max_lines) {
		count = p_max_lines;
	}
	float max_w = 0.0f;
	for (int i = 0; i < count; i++) {
		max_w = MAX(max_w, _measure_glyph_run(font_rid, lines[i], p_font_size, lines[i].length()));
	}
	if (p_width > 0.0f) {
		max_w = MIN(max_w, p_width);
	}
	return Size2(max_w, get_height(p_font_size) * count);
}

Size2 Font::get_string_size(const String& p_text, HorizontalAlignment p_alignment, float p_width,
	int p_font_size, uint32_t p_jst_flags, TextServer::Direction p_direction,
	TextServer::Orientation p_orientation) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null()) {
		return Size2();
	}
	float w = _measure_glyph_run(font_rid, p_text, p_font_size, p_text.length());
	if (p_width > 0.0f) {
		w = MIN(w, p_width);
	}
	return Size2(w, get_height(p_font_size));
}

String Font::get_supported_chars() const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null()) {
		return String();
	}
	return TS->font_get_supported_chars(font_rid);
}

real_t Font::get_underline_position(int p_font_size) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null()) {
		return 0.0;
	}
	return TS->font_get_underline_position(font_rid, p_font_size) +
		   get_spacing(TextServer::SPACING_TOP);
}

real_t Font::get_underline_thickness(int p_font_size) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null()) {
		return 0.0;
	}
	return TS->font_get_underline_thickness(font_rid, p_font_size);
}

bool Font::has_char(char32_t p_char) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || TS.is_null()) {
		return false;
	}
	return TS->font_has_char(font_rid, p_char);
}

void Font::_invalidate_rids() {}

bool Font::_is_cyclic(const Ref<Font>& p_f, int p_depth) const { return true; }

void Font::_update_rids_fb(const Font* p_f, int p_depth) const {}

void Font::_update_rids() const {}

void Font::reset_state() { _invalidate_rids(); }

String Font::get_font_name() const { return TS->font_get_name(_get_rid()); }

int64_t Font::get_palette_count() const { return TS->font_get_palette_count(_get_rid()); }

String Font::get_palette_name(int64_t p_index) const
{
	return TS->font_get_palette_name(_get_rid(), p_index);
}

Vector<Color> Font::get_palette_colors(int64_t p_index) const
{
	return TS->font_get_palette_colors(_get_rid(), p_index);
}

String Font::get_font_style_name() const { return TS->font_get_style_name(_get_rid()); }

uint32_t Font::get_font_style() const { return TS->font_get_style(_get_rid()); }

int Font::get_font_weight() const { return TS->font_get_weight(_get_rid()); }

int Font::get_font_stretch() const { return TS->font_get_stretch(_get_rid()); }

// Drawing string.
void Font::set_cache_capacity(int p_single_line, int p_multi_line)
{
	cache.set_capacity(p_single_line);
	cache_wrap.set_capacity(p_multi_line);
}

bool Font::is_language_supported(const String& p_language) const
{
	return TS->font_is_language_supported(_get_rid(), p_language);
}

bool Font::is_script_supported(const String& p_script) const
{
	return TS->font_is_script_supported(_get_rid(), p_script);
}

int64_t Font::get_face_count() const { return TS->font_get_face_count(_get_rid()); }

Font::Font()
{
	cache.set_capacity(64);
	cache_wrap.set_capacity(16);
}

Font::~Font() {}

/*************************************************************************/
/*  FontFile                                                             */
/*************************************************************************/

_FORCE_INLINE_ void FontFile::_clear_cache()
{
	for (int i = 0; i < cache.size(); i++) {
		if (cache[i].is_valid()) {
			if (TS.is_valid()) {
				TS->free_rid(cache[i]);
			}
			cache.write[i] = RID();
		}
	}
}

void FontFile::_convert_packed_8bit(Ref<Image>& p_source, int p_page, int p_sz)
{
	int w = p_source->get_width();
	int h = p_source->get_height();

	PackedByteArray imgdata = p_source->get_data();
	const uint8_t* r = imgdata.ptr();

	PackedByteArray imgdata_r;
	imgdata_r.resize(w * h * 2);
	uint8_t* wr = imgdata_r.ptrw();

	PackedByteArray imgdata_g;
	imgdata_g.resize(w * h * 2);
	uint8_t* wg = imgdata_g.ptrw();

	PackedByteArray imgdata_b;
	imgdata_b.resize(w * h * 2);
	uint8_t* wb = imgdata_b.ptrw();

	PackedByteArray imgdata_a;
	imgdata_a.resize(w * h * 2);
	uint8_t* wa = imgdata_a.ptrw();

	for (int i = 0; i < h; i++) {
		for (int j = 0; j < w; j++) {
			int ofs_src = (i * w + j) * 4;
			int ofs_dst = (i * w + j) * 2;
			wr[ofs_dst + 0] = 255;
			wr[ofs_dst + 1] = r[ofs_src + 0];
			wg[ofs_dst + 0] = 255;
			wg[ofs_dst + 1] = r[ofs_src + 1];
			wb[ofs_dst + 0] = 255;
			wb[ofs_dst + 1] = r[ofs_src + 2];
			wa[ofs_dst + 0] = 255;
			wa[ofs_dst + 1] = r[ofs_src + 3];
		}
	}
	Ref<Image> img_r = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_r));
	set_texture_image(0, Vector2i(p_sz, 0), p_page * 4 + 0, img_r);
	Ref<Image> img_g = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_g));
	set_texture_image(0, Vector2i(p_sz, 0), p_page * 4 + 1, img_g);
	Ref<Image> img_b = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_b));
	set_texture_image(0, Vector2i(p_sz, 0), p_page * 4 + 2, img_b);
	Ref<Image> img_a = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_a));
	set_texture_image(0, Vector2i(p_sz, 0), p_page * 4 + 3, img_a);
}

void FontFile::_convert_packed_4bit(Ref<Image>& p_source, int p_page, int p_sz)
{
	int w = p_source->get_width();
	int h = p_source->get_height();

	PackedByteArray imgdata = p_source->get_data();
	const uint8_t* r = imgdata.ptr();

	PackedByteArray imgdata_r;
	imgdata_r.resize(w * h * 2);
	uint8_t* wr = imgdata_r.ptrw();

	PackedByteArray imgdata_g;
	imgdata_g.resize(w * h * 2);
	uint8_t* wg = imgdata_g.ptrw();

	PackedByteArray imgdata_b;
	imgdata_b.resize(w * h * 2);
	uint8_t* wb = imgdata_b.ptrw();

	PackedByteArray imgdata_a;
	imgdata_a.resize(w * h * 2);
	uint8_t* wa = imgdata_a.ptrw();

	PackedByteArray imgdata_ro;
	imgdata_ro.resize(w * h * 2);
	uint8_t* wro = imgdata_ro.ptrw();

	PackedByteArray imgdata_go;
	imgdata_go.resize(w * h * 2);
	uint8_t* wgo = imgdata_go.ptrw();

	PackedByteArray imgdata_bo;
	imgdata_bo.resize(w * h * 2);
	uint8_t* wbo = imgdata_bo.ptrw();

	PackedByteArray imgdata_ao;
	imgdata_ao.resize(w * h * 2);
	uint8_t* wao = imgdata_ao.ptrw();

	for (int i = 0; i < h; i++) {
		for (int j = 0; j < w; j++) {
			int ofs_src = (i * w + j) * 4;
			int ofs_dst = (i * w + j) * 2;
			wr[ofs_dst + 0] = 255;
			wro[ofs_dst + 0] = 255;
			if (r[ofs_src + 0] > 0x0F) {
				wr[ofs_dst + 1] = (r[ofs_src + 0] - 0x0F) * 2;
				wro[ofs_dst + 1] = 0;
			}
			else {
				wr[ofs_dst + 1] = 0;
				wro[ofs_dst + 1] = r[ofs_src + 0] * 2;
			}
			wg[ofs_dst + 0] = 255;
			wgo[ofs_dst + 0] = 255;
			if (r[ofs_src + 1] > 0x0F) {
				wg[ofs_dst + 1] = (r[ofs_src + 1] - 0x0F) * 2;
				wgo[ofs_dst + 1] = 0;
			}
			else {
				wg[ofs_dst + 1] = 0;
				wgo[ofs_dst + 1] = r[ofs_src + 1] * 2;
			}
			wb[ofs_dst + 0] = 255;
			wbo[ofs_dst + 0] = 255;
			if (r[ofs_src + 2] > 0x0F) {
				wb[ofs_dst + 1] = (r[ofs_src + 2] - 0x0F) * 2;
				wbo[ofs_dst + 1] = 0;
			}
			else {
				wb[ofs_dst + 1] = 0;
				wbo[ofs_dst + 1] = r[ofs_src + 2] * 2;
			}
			wa[ofs_dst + 0] = 255;
			wao[ofs_dst + 0] = 255;
			if (r[ofs_src + 3] > 0x0F) {
				wa[ofs_dst + 1] = (r[ofs_src + 3] - 0x0F) * 2;
				wao[ofs_dst + 1] = 0;
			}
			else {
				wa[ofs_dst + 1] = 0;
				wao[ofs_dst + 1] = r[ofs_src + 3] * 2;
			}
		}
	}
	Ref<Image> img_r = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_r));
	set_texture_image(0, Vector2i(p_sz, 0), p_page * 4 + 0, img_r);
	Ref<Image> img_g = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_g));
	set_texture_image(0, Vector2i(p_sz, 0), p_page * 4 + 1, img_g);
	Ref<Image> img_b = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_b));
	set_texture_image(0, Vector2i(p_sz, 0), p_page * 4 + 2, img_b);
	Ref<Image> img_a = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_a));
	set_texture_image(0, Vector2i(p_sz, 0), p_page * 4 + 3, img_a);

	Ref<Image> img_ro = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_ro));
	set_texture_image(0, Vector2i(p_sz, 1), p_page * 4 + 0, img_ro);
	Ref<Image> img_go = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_go));
	set_texture_image(0, Vector2i(p_sz, 1), p_page * 4 + 1, img_go);
	Ref<Image> img_bo = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_bo));
	set_texture_image(0, Vector2i(p_sz, 1), p_page * 4 + 2, img_bo);
	Ref<Image> img_ao = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_ao));
	set_texture_image(0, Vector2i(p_sz, 1), p_page * 4 + 3, img_ao);
}

void FontFile::_convert_rgba_4bit(Ref<Image>& p_source, int p_page, int p_sz)
{
	int w = p_source->get_width();
	int h = p_source->get_height();

	PackedByteArray imgdata = p_source->get_data();
	const uint8_t* r = imgdata.ptr();

	PackedByteArray imgdata_g;
	imgdata_g.resize(w * h * 4);
	uint8_t* wg = imgdata_g.ptrw();

	PackedByteArray imgdata_o;
	imgdata_o.resize(w * h * 4);
	uint8_t* wo = imgdata_o.ptrw();

	for (int i = 0; i < h; i++) {
		for (int j = 0; j < w; j++) {
			int ofs = (i * w + j) * 4;

			if (r[ofs + 0] > 0x7F) {
				wg[ofs + 0] = r[ofs + 0];
				wo[ofs + 0] = 0;
			}
			else {
				wg[ofs + 0] = 0;
				wo[ofs + 0] = r[ofs + 0] * 2;
			}
			if (r[ofs + 1] > 0x7F) {
				wg[ofs + 1] = r[ofs + 1];
				wo[ofs + 1] = 0;
			}
			else {
				wg[ofs + 1] = 0;
				wo[ofs + 1] = r[ofs + 1] * 2;
			}
			if (r[ofs + 2] > 0x7F) {
				wg[ofs + 2] = r[ofs + 2];
				wo[ofs + 2] = 0;
			}
			else {
				wg[ofs + 2] = 0;
				wo[ofs + 2] = r[ofs + 2] * 2;
			}
			if (r[ofs + 3] > 0x7F) {
				wg[ofs + 3] = r[ofs + 3];
				wo[ofs + 3] = 0;
			}
			else {
				wg[ofs + 3] = 0;
				wo[ofs + 3] = r[ofs + 3] * 2;
			}
		}
	}
	Ref<Image> img_g = memnew(Image(w, h, false, Image::FORMAT_RGBA8, imgdata_g));
	set_texture_image(0, Vector2i(p_sz, 0), p_page, img_g);

	Ref<Image> img_o = memnew(Image(w, h, false, Image::FORMAT_RGBA8, imgdata_o));
	set_texture_image(0, Vector2i(p_sz, 1), p_page, img_o);
}

void FontFile::_convert_mono_8bit(Ref<Image>& p_source, int p_page, int p_ch, int p_sz, int p_ol)
{
	int w = p_source->get_width();
	int h = p_source->get_height();

	PackedByteArray imgdata = p_source->get_data();
	const uint8_t* r = imgdata.ptr();

	int size = 4;
	if (p_source->get_format() == Image::FORMAT_L8) {
		size = 1;
		p_ch = 0;
	}

	PackedByteArray imgdata_g;
	imgdata_g.resize(w * h * 2);
	uint8_t* wg = imgdata_g.ptrw();

	for (int i = 0; i < h; i++) {
		for (int j = 0; j < w; j++) {
			int ofs_src = (i * w + j) * size;
			int ofs_dst = (i * w + j) * 2;
			wg[ofs_dst + 0] = 255;
			wg[ofs_dst + 1] = r[ofs_src + p_ch];
		}
	}
	Ref<Image> img_g = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_g));
	set_texture_image(0, Vector2i(p_sz, p_ol), p_page, img_g);
}

void FontFile::_convert_mono_4bit(Ref<Image>& p_source, int p_page, int p_ch, int p_sz, int p_ol)
{
	int w = p_source->get_width();
	int h = p_source->get_height();

	PackedByteArray imgdata = p_source->get_data();
	const uint8_t* r = imgdata.ptr();

	int size = 4;
	if (p_source->get_format() == Image::FORMAT_L8) {
		size = 1;
		p_ch = 0;
	}

	PackedByteArray imgdata_g;
	imgdata_g.resize(w * h * 2);
	uint8_t* wg = imgdata_g.ptrw();

	PackedByteArray imgdata_o;
	imgdata_o.resize(w * h * 2);
	uint8_t* wo = imgdata_o.ptrw();

	for (int i = 0; i < h; i++) {
		for (int j = 0; j < w; j++) {
			int ofs_src = (i * w + j) * size;
			int ofs_dst = (i * w + j) * 2;
			wg[ofs_dst + 0] = 255;
			wo[ofs_dst + 0] = 255;
			if (r[ofs_src + p_ch] > 0x7F) {
				wg[ofs_dst + 1] = r[ofs_src + p_ch];
				wo[ofs_dst + 1] = 0;
			}
			else {
				wg[ofs_dst + 1] = 0;
				wo[ofs_dst + 1] = r[ofs_src + p_ch] * 2;
			}
		}
	}
	Ref<Image> img_g = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_g));
	set_texture_image(0, Vector2i(p_sz, 0), p_page, img_g);

	Ref<Image> img_o = memnew(Image(w, h, false, Image::FORMAT_LA8, imgdata_o));
	set_texture_image(0, Vector2i(p_sz, p_ol), p_page, img_o);
}

void FontFile::reset_state()
{
	_clear_cache();
	data.clear();
	data_ptr = nullptr;
	data_size = 0;
	cache.clear();

	antialiasing = TextServer::FONT_ANTIALIASING_GRAY;
	mipmaps = false;
	disable_embedded_bitmaps = true;
	msdf = false;
	force_autohinter = false;
	modulate_color_glyphs = false;
	allow_system_fallback = true;
	hinting = TextServer::HINTING_LIGHT;
	subpixel_positioning = TextServer::SUBPIXEL_POSITIONING_DISABLED;
	keep_rounding_remainders = true;
	oversampling_override = 0.0;
	msdf_pixel_range = 14;
	msdf_size = 128;
	fixed_size = 0;
	fixed_size_scale_mode = TextServer::FIXED_SIZE_SCALE_DISABLE;

	Font::reset_state();
}

/*************************************************************************/

// OEM encoding mapping for 0x80..0xFF range.
static const char32_t _oem_to_unicode[][129] = {
	U"\u20ac\ufffe\u201a\ufffe\u201e\u2026\u2020\u2021\ufffe\u2030\u0160\u2039\u015a\u0164\u017d"
	U"\u0179\ufffe\u2018\u2019\u201c\u201d\u2022\u2013\u2014\ufffe\u2122\u0161\u203a\u015b\u0165"
	U"\u017e\u017a\xa0\u02c7\u02d8\u0141\xa4\u0104\xa6\xa7\xa8\xa9\u015e\xab\xac\xad\xae\u017b\xb0"
	U"\xb1\u02db\u0142\xb4\xb5\xb6\xb7\xb8\u0105\u015f\xbb\u013d\u02dd\u013e\u017c\u0154\xc1\xc2"
	U"\u0102\xc4\u0139\u0106\xc7\u010c\xc9\u0118\xcb\u011a\xcd\xce\u010e\u0110\u0143\u0147\xd3\xd4"
	U"\u0150\xd6\xd7\u0158\u016e\xda\u0170\xdc\xdd\u0162\xdf\u0155\xe1\xe2\u0103\xe4\u013a\u0107"
	U"\xe7\u010d\xe9\u0119\xeb\u011b\xed\xee\u010f\u0111\u0144\u0148\xf3\xf4\u0151\xf6\xf7\u0159"
	U"\u016f\xfa\u0171\xfc\xfd\u0163\u02d9", // 1250 - Latin 2
	U"\u0402\u0403\u201a\u0453\u201e\u2026\u2020\u2021\u20ac\u2030\u0409\u2039\u040a\u040c\u040b"
	U"\u040f\u0452\u2018\u2019\u201c\u201d\u2022\u2013\u2014\ufffe\u2122\u0459\u203a\u045a\u045c"
	U"\u045b\u045f\xa0\u040e\u045e\u0408\xa4\u0490\xa6\xa7\u0401\xa9\u0404\xab\xac\xad\xae\u0407"
	U"\xb0\xb1\u0406\u0456\u0491\xb5\xb6\xb7\u0451\u2116\u0454\xbb\u0458\u0405\u0455\u0457\u0410"
	U"\u0411\u0412\u0413\u0414\u0415\u0416\u0417\u0418\u0419\u041a\u041b\u041c\u041d\u041e\u041f"
	U"\u0420\u0421\u0422\u0423\u0424\u0425\u0426\u0427\u0428\u0429\u042a\u042b\u042c\u042d\u042e"
	U"\u042f\u0430\u0431\u0432\u0433\u0434\u0435\u0436\u0437\u0438\u0439\u043a\u043b\u043c\u043d"
	U"\u043e\u043f\u0440\u0441\u0442\u0443\u0444\u0445\u0446\u0447\u0448\u0449\u044a\u044b\u044c"
	U"\u044d\u044e\u044f", // 1251 - Cyrillic
	U"\u20ac\ufffe\u201a\u0192\u201e\u2026\u2020\u2021\u02c6\u2030\u0160\u2039\u0152\ufffe\u017d"
	U"\ufffe\ufffe\u2018\u2019\u201c\u201d\u2022\u2013\u2014\u02dc\u2122\u0161\u203a\u0153\ufffe"
	U"\u017e\u0178\xa0\xa1\xa2\xa3\xa4\xa5\xa6\xa7\xa8\xa9\xaa\xab\xac\xad\xae\xaf\xb0\xb1\xb2\xb3"
	U"\xb4\xb5\xb6\xb7\xb8\xb9\xba\xbb\xbc\xbd\xbe\xbf\xc0\xc1\xc2\xc3\xc4\xc5\xc6\xc7\xc8\xc9\xca"
	U"\xcb\xcc\xcd\xce\xcf\xd0\xd1\xd2\xd3\xd4\xd5\xd6\xd7\xd8\xd9\xda\xdb\xdc\xdd\xde\xdf\xe0\xe1"
	U"\xe2\xe3\xe4\xe5\xe6\xe7\xe8\xe9\xea\xeb\xec\xed\xee\xef\xf0\xf1\xf2\xf3\xf4\xf5\xf6\xf7\xf8"
	U"\xf9\xfa\xfb\xfc\xfd\xfe\xff", // 1252 - Latin 1
	U"\u20ac\ufffe\u201a\u0192\u201e\u2026\u2020\u2021\ufffe\u2030\ufffe\u2039\ufffe\ufffe\ufffe"
	U"\ufffe\ufffe\u2018\u2019\u201c\u201d\u2022\u2013\u2014\ufffe\u2122\ufffe\u203a\ufffe\ufffe"
	U"\ufffe\ufffe\xa0\u0385\u0386\xa3\xa4\xa5\xa6\xa7\xa8\xa9\ufffe\xab\xac\xad\xae\u2015\xb0\xb1"
	U"\xb2\xb3\u0384\xb5\xb6\xb7\u0388\u0389\u038a\xbb\u038c\xbd\u038e\u038f\u0390\u0391\u0392"
	U"\u0393\u0394\u0395\u0396\u0397\u0398\u0399\u039a\u039b\u039c\u039d\u039e\u039f\u03a0\u03a1"
	U"\ufffe\u03a3\u03a4\u03a5\u03a6\u03a7\u03a8\u03a9\u03aa\u03ab\u03ac\u03ad\u03ae\u03af\u03b0"
	U"\u03b1\u03b2\u03b3\u03b4\u03b5\u03b6\u03b7\u03b8\u03b9\u03ba\u03bb\u03bc\u03bd\u03be\u03bf"
	U"\u03c0\u03c1\u03c2\u03c3\u03c4\u03c5\u03c6\u03c7\u03c8\u03c9\u03ca\u03cb\u03cc\u03cd\u03ce"
	U"\ufffe", // 1253 - Greek
	U"\u20ac\ufffe\u201a\u0192\u201e\u2026\u2020\u2021\u02c6\u2030\u0160\u2039\u0152\ufffe\ufffe"
	U"\ufffe\ufffe\u2018\u2019\u201c\u201d\u2022\u2013\u2014\u02dc\u2122\u0161\u203a\u0153\ufffe"
	U"\ufffe\u0178\xa0\xa1\xa2\xa3\xa4\xa5\xa6\xa7\xa8\xa9\xaa\xab\xac\xad\xae\xaf\xb0\xb1\xb2\xb3"
	U"\xb4\xb5\xb6\xb7\xb8\xb9\xba\xbb\xbc\xbd\xbe\xbf\xc0\xc1\xc2\xc3\xc4\xc5\xc6\xc7\xc8\xc9\xca"
	U"\xcb\xcc\xcd\xce\xcf\u011e\xd1\xd2\xd3\xd4\xd5\xd6\xd7\xd8\xd9\xda\xdb\xdc\u0130\u015e\xdf"
	U"\xe0\xe1\xe2\xe3\xe4\xe5\xe6\xe7\xe8\xe9\xea\xeb\xec\xed\xee\xef\u011f\xf1\xf2\xf3\xf4\xf5"
	U"\xf6\xf7\xf8\xf9\xfa\xfb\xfc\u0131\u015f\xff", // 1254 - Turkish
	U"\u20ac\ufffe\u201a\u0192\u201e\u2026\u2020\u2021\u02c6\u2030\ufffe\u2039\ufffe\ufffe\ufffe"
	U"\ufffe\ufffe\u2018\u2019\u201c\u201d\u2022\u2013\u2014\u02dc\u2122\ufffe\u203a\ufffe\ufffe"
	U"\ufffe\ufffe\xa0\xa1\xa2\xa3\u20aa\xa5\xa6\xa7\xa8\xa9\xd7\xab\xac\xad\xae\xaf\xb0\xb1\xb2"
	U"\xb3\xb4\xb5\xb6\xb7\xb8\xb9\xf7\xbb\xbc\xbd\xbe\xbf\u05b0\u05b1\u05b2\u05b3\u05b4\u05b5"
	U"\u05b6\u05b7\u05b8\u05b9\ufffe\u05bb\u05bc\u05bd\u05be\u05bf\u05c0\u05c1\u05c2\u05c3\u05f0"
	U"\u05f1\u05f2\u05f3\u05f4\ufffe\ufffe\ufffe\ufffe\ufffe\ufffe\ufffe\u05d0\u05d1\u05d2\u05d3"
	U"\u05d4\u05d5\u05d6\u05d7\u05d8\u05d9\u05da\u05db\u05dc\u05dd\u05de\u05df\u05e0\u05e1\u05e2"
	U"\u05e3\u05e4\u05e5\u05e6\u05e7\u05e8\u05e9\u05ea\ufffe\ufffe\u200e\u200f\ufffe", // 1255 -
																					   // Hebrew
	U"\u20ac\u067e\u201a\u0192\u201e\u2026\u2020\u2021\u02c6\u2030\u0679\u2039\u0152\u0686\u0698"
	U"\u0688\u06af\u2018\u2019\u201c\u201d\u2022\u2013\u2014\u06a9\u2122\u0691\u203a\u0153\u200c"
	U"\u200d\u06ba\xa0\u060c\xa2\xa3\xa4\xa5\xa6\xa7\xa8\xa9\u06be\xab\xac\xad\xae\xaf\xb0\xb1\xb2"
	U"\xb3\xb4\xb5\xb6\xb7\xb8\xb9\u061b\xbb\xbc\xbd\xbe\u061f\u06c1\u0621\u0622\u0623\u0624\u0625"
	U"\u0626\u0627\u0628\u0629\u062a\u062b\u062c\u062d\u062e\u062f\u0630\u0631\u0632\u0633\u0634"
	U"\u0635\u0636\xd7\u0637\u0638\u0639\u063a\u0640\u0641\u0642\u0643\xe0\u0644\xe2\u0645\u0646"
	U"\u0647\u0648\xe7\xe8\xe9\xea\xeb\u0649\u064a\xee\xef\u064b\u064c\u064d\u064e\xf4\u064f\u0650"
	U"\xf7\u0651\xf9\u0652\xfb\xfc\u200e\u200f\u06d2", // 1256 - Arabic
	U"\u20ac\ufffe\u201a\ufffe\u201e\u2026\u2020\u2021\ufffe\u2030\ufffe\u2039\ufffe\xa8\u02c7\xb8"
	U"\ufffe\u2018\u2019\u201c\u201d\u2022\u2013\u2014\ufffe\u2122\ufffe\u203a\ufffe\xaf\u02db"
	U"\ufffe\xa0\ufffe\xa2\xa3\xa4\ufffe\xa6\xa7\xd8\xa9\u0156\xab\xac\xad\xae\xc6\xb0\xb1\xb2\xb3"
	U"\xb4\xb5\xb6\xb7\xf8\xb9\u0157\xbb\xbc\xbd\xbe\xe6\u0104\u012e\u0100\u0106\xc4\xc5\u0118"
	U"\u0112\u010c\xc9\u0179\u0116\u0122\u0136\u012a\u013b\u0160\u0143\u0145\xd3\u014c\xd5\xd6\xd7"
	U"\u0172\u0141\u015a\u016a\xdc\u017b\u017d\xdf\u0105\u012f\u0101\u0107\xe4\xe5\u0119\u0113"
	U"\u010d\xe9\u017a\u0117\u0123\u0137\u012b\u013c\u0161\u0144\u0146\xf3\u014d\xf5\xf6\xf7\u0173"
	U"\u0142\u015b\u016b\xfc\u017c\u017e\u02d9", // 1257 - Baltic
	U"\u20ac\ufffe\u201a\u0192\u201e\u2026\u2020\u2021\u02c6\u2030\ufffe\u2039\u0152\ufffe\ufffe"
	U"\ufffe\ufffe\u2018\u2019\u201c\u201d\u2022\u2013\u2014\u02dc\u2122\ufffe\u203a\u0153\ufffe"
	U"\ufffe\u0178\xa0\xa1\xa2\xa3\xa4\xa5\xa6\xa7\xa8\xa9\xaa\xab\xac\xad\xae\xaf\xb0\xb1\xb2\xb3"
	U"\xb4\xb5\xb6\xb7\xb8\xb9\xba\xbb\xbc\xbd\xbe\xbf\xc0\xc1\xc2\u0102\xc4\xc5\xc6\xc7\xc8\xc9"
	U"\xca\xcb\u0300\xcd\xce\xcf\u0110\xd1\u0309\xd3\xd4\u01a0\xd6\xd7\xd8\xd9\xda\xdb\xdc\u01af"
	U"\u0303\xdf\xe0\xe1\xe2\u0103\xe4\xe5\xe6\xe7\xe8\xe9\xea\xeb\u0301\xed\xee\xef\u0111\xf1"
	U"\u0323\xf3\xf4\u01a1\xf6\xf7\xf8\xf9\xfa\xfb\xfc\u01b0\u20ab\xff", // 1258 - Vietnamese
};

Error FontFile::load_bitmap_font(const String& p_path)
{
	return _load_bitmap_font(p_path, nullptr);
}

Error FontFile::load_dynamic_font(const String& p_path)
{
	reset_state();

	Vector<uint8_t> font_data = FileAccess::get_file_as_bytes(p_path);
	set_data(font_data);

	return OK;
}

void FontFile::set_data_ptr(const uint8_t* p_data, size_t p_size)
{
	data.clear();
	data_ptr = p_data;
	data_size = p_size;

	for (int i = 0; i < cache.size(); i++) {
		if (cache[i].is_valid()) {
			TS->font_set_data_ptr(cache[i], data_ptr, data_size);
		}
	}
}

void FontFile::set_data(const PackedByteArray& p_data)
{
	data = p_data;
	data_ptr = data.ptr();
	data_size = data.size();

	for (int i = 0; i < cache.size(); i++) {
		if (cache[i].is_valid()) {
			TS->font_set_data_ptr(cache[i], data_ptr, data_size);
		}
	}
}

PackedByteArray FontFile::get_data() const
{
	if (unlikely((size_t)data.size() != data_size)) {
		data.resize(data_size);
		memcpy(data.ptrw(), data_ptr, data_size);
	}
	return data;
}

TextServer::FontAntialiasing FontFile::get_antialiasing() const { return antialiasing; }

bool FontFile::get_disable_embedded_bitmaps() const { return disable_embedded_bitmaps; }

bool FontFile::get_generate_mipmaps() const { return mipmaps; }

bool FontFile::is_multichannel_signed_distance_field() const { return msdf; }

int FontFile::get_msdf_pixel_range() const { return msdf_pixel_range; }

int FontFile::get_msdf_size() const { return msdf_size; }

int FontFile::get_fixed_size() const { return fixed_size; }

TextServer::FixedSizeScaleMode FontFile::get_fixed_size_scale_mode() const
{
	return fixed_size_scale_mode;
}

bool FontFile::is_allow_system_fallback() const { return allow_system_fallback; }

bool FontFile::is_force_autohinter() const { return force_autohinter; }

bool FontFile::is_modulate_color_glyphs() const { return modulate_color_glyphs; }

TextServer::Hinting FontFile::get_hinting() const { return hinting; }

TextServer::SubpixelPositioning FontFile::get_subpixel_positioning() const
{
	return subpixel_positioning;
}

bool FontFile::get_keep_rounding_remainders() const { return keep_rounding_remainders; }

real_t FontFile::get_oversampling() const { return oversampling_override; }

int FontFile::get_cache_count() const { return cache.size(); }

void FontFile::clear_cache()
{
	_clear_cache();
	cache.clear();
	emit_changed();
}

void FontFile::remove_cache(int p_cache_index)
{
	ERR_FAIL_INDEX(p_cache_index, cache.size());
	if (cache[p_cache_index].is_valid()) {
		TS->free_rid(cache.write[p_cache_index]);
	}
	cache.remove_at(p_cache_index);
	emit_changed();
}

bool FontFile::get_language_support_override(const String& p_language) const
{
	if (language_support_overrides.has(p_language)) {
		return language_support_overrides[p_language];
	}
	else {
		return false;
	}
}

Vector<String> FontFile::get_language_support_overrides() const
{
	PackedStringArray out;
	for (const KeyValue<String, bool>& E : language_support_overrides) {
		out.push_back(E.key);
	}
	return out;
}

bool FontFile::get_script_support_override(const String& p_script) const
{
	if (script_support_overrides.has(p_script)) {
		return script_support_overrides[p_script];
	}
	else {
		return false;
	}
}

Vector<String> FontFile::get_script_support_overrides() const
{
	PackedStringArray out;
	for (const KeyValue<String, bool>& E : script_support_overrides) {
		out.push_back(E.key);
	}
	return out;
}

FontFile::FontFile() {}

FontFile::~FontFile() { _clear_cache(); }

Ref<Font> FontVariation::get_base_font() const { return base_font; }

void FontVariation::set_variation_embolden(float p_strength)
{
	if (variation_embolden != p_strength) {
		variation_embolden = p_strength;
		_invalidate_rids();
	}
}

float FontVariation::get_variation_embolden() const { return variation_embolden; }

void FontVariation::set_variation_transform(Transform2D p_transform)
{
	if (variation_transform != p_transform) {
		variation_transform = p_transform;
		_invalidate_rids();
	}
}

Transform2D FontVariation::get_variation_transform() const { return variation_transform; }

void FontVariation::set_variation_face_index(int p_face_index)
{
	if (variation_face_index != p_face_index) {
		variation_face_index = p_face_index;
		_invalidate_rids();
	}
}

int FontVariation::get_variation_face_index() const { return variation_face_index; }

void FontVariation::set_spacing(TextServer::SpacingType p_spacing, int p_value)
{
	ERR_FAIL_INDEX((int)p_spacing, TextServer::SPACING_MAX);
	if (extra_spacing[p_spacing] != p_value) {
		extra_spacing[p_spacing] = p_value;
		_invalidate_rids();
	}
}

int FontVariation::get_spacing(TextServer::SpacingType p_spacing) const
{
	ERR_FAIL_INDEX_V((int)p_spacing, TextServer::SPACING_MAX, 0);
	return extra_spacing[p_spacing];
}

void FontVariation::set_baseline_offset(float p_baseline_offset)
{
	if (baseline_offset != p_baseline_offset) {
		baseline_offset = p_baseline_offset;
		_invalidate_rids();
	}
}

float FontVariation::get_baseline_offset() const { return baseline_offset; }

void FontVariation::set_palette_index(int64_t p_palette_index)
{
	if (palette_index != p_palette_index) {
		palette_index = p_palette_index;
		_invalidate_rids();
	}
}

int64_t FontVariation::get_palette_index() const { return palette_index; }

void FontVariation::set_palette_custom_colors(const Vector<Color>& p_colors)
{
	if (custom_colors != p_colors) {
		custom_colors = p_colors;
		_invalidate_rids();
	}
}

Vector<Color> FontVariation::get_palette_custom_colors() const { return custom_colors; }

FontVariation::FontVariation()
{
	for (int i = 0; i < TextServer::SPACING_MAX; i++) {
		extra_spacing[i] = 0;
	}
}

FontVariation::~FontVariation() {}

/*************************************************************************/
/*  SystemFont                                                           */
/*************************************************************************/

void SystemFont::set_antialiasing(TextServer::FontAntialiasing p_antialiasing)
{
	if (antialiasing != p_antialiasing) {
		antialiasing = p_antialiasing;
		if (base_font.is_valid()) {
			base_font->set_antialiasing(antialiasing);
		}
		emit_changed();
	}
}

TextServer::FontAntialiasing SystemFont::get_antialiasing() const { return antialiasing; }

void SystemFont::set_disable_embedded_bitmaps(bool p_disable_embedded_bitmaps)
{
	if (disable_embedded_bitmaps != p_disable_embedded_bitmaps) {
		disable_embedded_bitmaps = p_disable_embedded_bitmaps;
		if (base_font.is_valid()) {
			base_font->set_disable_embedded_bitmaps(disable_embedded_bitmaps);
		}
		emit_changed();
	}
}

bool SystemFont::get_disable_embedded_bitmaps() const { return disable_embedded_bitmaps; }

void SystemFont::set_generate_mipmaps(bool p_generate_mipmaps)
{
	if (mipmaps != p_generate_mipmaps) {
		mipmaps = p_generate_mipmaps;
		if (base_font.is_valid()) {
			base_font->set_generate_mipmaps(mipmaps);
		}
		emit_changed();
	}
}

bool SystemFont::get_generate_mipmaps() const { return mipmaps; }

void SystemFont::set_allow_system_fallback(bool p_allow_system_fallback)
{
	if (allow_system_fallback != p_allow_system_fallback) {
		allow_system_fallback = p_allow_system_fallback;
		if (base_font.is_valid()) {
			base_font->set_allow_system_fallback(allow_system_fallback);
		}
		emit_changed();
	}
}

bool SystemFont::is_allow_system_fallback() const { return allow_system_fallback; }

void SystemFont::set_force_autohinter(bool p_force_autohinter)
{
	if (force_autohinter != p_force_autohinter) {
		force_autohinter = p_force_autohinter;
		if (base_font.is_valid()) {
			base_font->set_force_autohinter(force_autohinter);
		}
		emit_changed();
	}
}

bool SystemFont::is_force_autohinter() const { return force_autohinter; }

void SystemFont::set_modulate_color_glyphs(bool p_modulate)
{
	if (modulate_color_glyphs != p_modulate) {
		modulate_color_glyphs = p_modulate;
		if (base_font.is_valid()) {
			base_font->set_modulate_color_glyphs(modulate_color_glyphs);
		}
		emit_changed();
	}
}

bool SystemFont::is_modulate_color_glyphs() const { return modulate_color_glyphs; }

void SystemFont::set_hinting(TextServer::Hinting p_hinting)
{
	if (hinting != p_hinting) {
		hinting = p_hinting;
		if (base_font.is_valid()) {
			base_font->set_hinting(hinting);
		}
		emit_changed();
	}
}

TextServer::Hinting SystemFont::get_hinting() const { return hinting; }

void SystemFont::set_subpixel_positioning(TextServer::SubpixelPositioning p_subpixel)
{
	if (subpixel_positioning != p_subpixel) {
		subpixel_positioning = p_subpixel;
		if (base_font.is_valid()) {
			base_font->set_subpixel_positioning(subpixel_positioning);
		}
		emit_changed();
	}
}

TextServer::SubpixelPositioning SystemFont::get_subpixel_positioning() const
{
	return subpixel_positioning;
}

void SystemFont::set_keep_rounding_remainders(bool p_keep_rounding_remainders)
{
	if (keep_rounding_remainders != p_keep_rounding_remainders) {
		keep_rounding_remainders = p_keep_rounding_remainders;
		if (base_font.is_valid()) {
			base_font->set_keep_rounding_remainders(keep_rounding_remainders);
		}
		emit_changed();
	}
}

bool SystemFont::get_keep_rounding_remainders() const { return keep_rounding_remainders; }

void SystemFont::set_oversampling(real_t p_oversampling)
{
	if (oversampling_override != p_oversampling) {
		oversampling_override = p_oversampling;
		if (base_font.is_valid()) {
			base_font->set_oversampling(oversampling_override);
		}
		emit_changed();
	}
}

real_t SystemFont::get_oversampling() const { return oversampling_override; }

void SystemFont::set_multichannel_signed_distance_field(bool p_msdf)
{
	if (msdf != p_msdf) {
		msdf = p_msdf;
		if (base_font.is_valid()) {
			base_font->set_multichannel_signed_distance_field(msdf);
		}
		emit_changed();
	}
}

bool SystemFont::is_multichannel_signed_distance_field() const { return msdf; }

void SystemFont::set_msdf_pixel_range(int p_msdf_pixel_range)
{
	if (msdf_pixel_range != p_msdf_pixel_range) {
		msdf_pixel_range = p_msdf_pixel_range;
		if (base_font.is_valid()) {
			base_font->set_msdf_pixel_range(msdf_pixel_range);
		}
		emit_changed();
	}
}

int SystemFont::get_msdf_pixel_range() const { return msdf_pixel_range; }

void SystemFont::set_msdf_size(int p_msdf_size)
{
	if (msdf_size != p_msdf_size) {
		msdf_size = p_msdf_size;
		if (base_font.is_valid()) {
			base_font->set_msdf_size(msdf_size);
		}
		emit_changed();
	}
}

int SystemFont::get_msdf_size() const { return msdf_size; }

void SystemFont::set_font_names(const PackedStringArray& p_names)
{
	if (names != p_names) {
		names = p_names;
		_update_base_font();
	}
}

PackedStringArray SystemFont::get_font_names() const { return names; }

void SystemFont::set_font_italic(bool p_italic)
{
	if (italic != p_italic) {
		italic = p_italic;
		_update_base_font();
	}
}

bool SystemFont::get_font_italic() const { return italic; }

void SystemFont::set_font_weight(int p_weight)
{
	if (weight != p_weight) {
		weight = CLAMP(p_weight, 100, 999);
		_update_base_font();
	}
}

int SystemFont::get_font_weight() const { return weight; }

void SystemFont::set_font_stretch(int p_stretch)
{
	if (stretch != p_stretch) {
		stretch = CLAMP(p_stretch, 50, 200);
		_update_base_font();
	}
}

int SystemFont::get_font_stretch() const { return stretch; }

int SystemFont::get_spacing(TextServer::SpacingType p_spacing) const
{
	if (base_font.is_valid()) {
		return base_font->get_spacing(p_spacing);
	}
	else {
		return 0;
	}
}

int64_t SystemFont::get_face_count() const { return face_indices.size(); }

void SystemFont::_update_base_font() {}

SystemFont::SystemFont()
{ /* NOP */
}

SystemFont::~SystemFont() {}

void FontVariation::_update_rids() const {}

void FontVariation::reset_state() {}

Error FontFile::_load_bitmap_font(String const&, List<String, DefaultAllocator>*) {}

void FontFile::set_transform(int p_cache_index, Transform2D p_transform) {}

void FontFile::set_texture_offsets(int p_cache_index, const Vector2i& p_size, int p_texture_index,
	const PackedInt32Array& p_offset)
{
}

void FontFile::set_texture_image(
	int p_cache_index, const Vector2i& p_size, int p_texture_index, const Ref<Image>& p_image)
{
}

void FontFile::set_subpixel_positioning(TextServer::SubpixelPositioning p_subpixel)
{
	if (subpixel_positioning != p_subpixel) {
		subpixel_positioning = p_subpixel;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_subpixel_positioning(cache[i], subpixel_positioning);
			}
		}
	}
}

void FontFile::set_script_support_override(const String& p_script, bool p_supported) {}

void FontFile::set_oversampling(real_t p_oversampling)
{
	if (oversampling_override != p_oversampling) {
		oversampling_override = p_oversampling;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_oversampling(cache[i], oversampling_override);
			}
		}
	}
}

void FontFile::set_multichannel_signed_distance_field(bool p_msdf)
{
	if (msdf != p_msdf) {
		msdf = p_msdf;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_multichannel_signed_distance_field(cache[i], msdf);
			}
		}
	}
}

void FontFile::set_msdf_size(int p_msdf_size)
{
	if (msdf_size != p_msdf_size) {
		msdf_size = p_msdf_size;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_msdf_size(cache[i], msdf_size);
			}
		}
	}
}

void FontFile::set_msdf_pixel_range(int p_msdf_pixel_range)
{
	if (msdf_pixel_range != p_msdf_pixel_range) {
		msdf_pixel_range = p_msdf_pixel_range;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_msdf_pixel_range(cache[i], msdf_pixel_range);
			}
		}
	}
}

void FontFile::set_modulate_color_glyphs(bool p_modulate)
{
	if (modulate_color_glyphs != p_modulate) {
		modulate_color_glyphs = p_modulate;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_modulate_color_glyphs(cache[i], modulate_color_glyphs);
			}
		}
	}
}

void FontFile::set_language_support_override(const String& p_language, bool p_supported) {}

void FontFile::set_kerning(
	int p_cache_index, int p_size, const Vector2i& p_glyph_pair, const Vector2& p_kerning)
{
}

void FontFile::set_keep_rounding_remainders(bool p_keep_rounding_remainders)
{
	if (keep_rounding_remainders != p_keep_rounding_remainders) {
		keep_rounding_remainders = p_keep_rounding_remainders;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_keep_rounding_remainders(cache[i], keep_rounding_remainders);
			}
		}
	}
}

void FontFile::set_hinting(TextServer::Hinting p_hinting)
{
	if (hinting != p_hinting) {
		hinting = p_hinting;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_hinting(cache[i], hinting);
			}
		}
	}
}

void FontFile::set_glyph_uv_rect(
	int p_cache_index, const Vector2i& p_size, int32_t p_glyph, const Rect2& p_uv_rect)
{
}

void FontFile::set_glyph_texture_idx(
	int p_cache_index, const Vector2i& p_size, int32_t p_glyph, int p_texture_idx)
{
}

void FontFile::set_glyph_size(
	int p_cache_index, const Vector2i& p_size, int32_t p_glyph, const Vector2& p_gl_size)
{
}

void FontFile::set_glyph_offset(
	int p_cache_index, const Vector2i& p_size, int32_t p_glyph, const Vector2& p_offset)
{
}

void FontFile::set_glyph_advance(
	int p_cache_index, int p_size, int32_t p_glyph, const Vector2& p_advance)
{
}

void FontFile::set_generate_mipmaps(bool p_generate_mipmaps)
{
	if (mipmaps != p_generate_mipmaps) {
		mipmaps = p_generate_mipmaps;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_generate_mipmaps(cache[i], mipmaps);
			}
		}
	}
}

void FontFile::set_force_autohinter(bool p_force_autohinter)
{
	if (force_autohinter != p_force_autohinter) {
		force_autohinter = p_force_autohinter;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_force_autohinter(cache[i], force_autohinter);
			}
		}
	}
}

void FontFile::set_font_weight(int p_weight) {}

void FontFile::set_font_style(uint32_t p_style) {}

void FontFile::set_font_style_name(const String& p_name) {}

void FontFile::set_font_stretch(int p_stretch) {}

void FontFile::set_font_name(const String& p_name) {}

void FontFile::set_fixed_size_scale_mode(TextServer::FixedSizeScaleMode p_fixed_size_scale_mode)
{
	if (fixed_size_scale_mode != p_fixed_size_scale_mode) {
		fixed_size_scale_mode = p_fixed_size_scale_mode;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_fixed_size_scale_mode(cache[i], fixed_size_scale_mode);
			}
		}
	}
}

void FontFile::set_fixed_size(int p_fixed_size)
{
	if (fixed_size != p_fixed_size) {
		fixed_size = p_fixed_size;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_fixed_size(cache[i], fixed_size);
			}
		}
	}
}

void FontFile::set_face_index(int p_cache_index, int64_t p_index) {}

void FontFile::set_extra_spacing(
	int p_cache_index, TextServer::SpacingType p_spacing, int64_t p_value)
{
}

void FontFile::set_extra_baseline_offset(int p_cache_index, float p_baseline_offset) {}

void FontFile::set_embolden(int p_cache_index, float p_strength) {}

void FontFile::set_disable_embedded_bitmaps(bool p_disable_embedded_bitmaps)
{
	if (disable_embedded_bitmaps != p_disable_embedded_bitmaps) {
		disable_embedded_bitmaps = p_disable_embedded_bitmaps;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_disable_embedded_bitmaps(cache[i], disable_embedded_bitmaps);
			}
		}
	}
}

void FontFile::set_cache_underline_thickness(
	int p_cache_index, int p_size, real_t p_underline_thickness)
{
}

void FontFile::set_cache_underline_position(
	int p_cache_index, int p_size, real_t p_underline_position)
{
}

void FontFile::set_cache_scale(int p_cache_index, int p_size, real_t p_scale) {}

void FontFile::set_cache_descent(int p_cache_index, int p_size, real_t p_descent) {}

void FontFile::set_cache_ascent(int p_cache_index, int p_size, real_t p_ascent) {}

void FontFile::set_antialiasing(TextServer::FontAntialiasing p_antialiasing)
{
	if (antialiasing != p_antialiasing) {
		antialiasing = p_antialiasing;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_antialiasing(cache[i], antialiasing);
			}
		}
	}
}

void FontFile::set_allow_system_fallback(bool p_allow_system_fallback)
{
	if (allow_system_fallback != p_allow_system_fallback) {
		allow_system_fallback = p_allow_system_fallback;
		for (int i = 0; i < cache.size(); i++) {
			if (cache[i].is_valid() && TS.is_valid()) {
				TS->font_set_allow_system_fallback(cache[i], allow_system_fallback);
			}
		}
	}
}

void FontFile::render_range(
	int p_cache_index, const Vector2i& p_size, char32_t p_start, char32_t p_end)
{
}

void FontFile::render_glyph(int p_cache_index, const Vector2i& p_size, int32_t p_index) {}

void FontFile::remove_texture(int p_cache_index, const Vector2i& p_size, int p_texture_index) {}

void FontFile::remove_size_cache(int p_cache_index, const Vector2i& p_size) {}

void FontFile::remove_script_support_override(const String& p_script) {}

void FontFile::remove_language_support_override(const String& p_language) {}

void FontFile::remove_kerning(int p_cache_index, int p_size, const Vector2i& p_glyph_pair) {}

void FontFile::remove_glyph(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) {}

Transform2D FontFile::get_transform(int p_cache_index) const { return Transform2D(); }

PackedInt32Array FontFile::get_texture_offsets(
	int p_cache_index, const Vector2i& p_size, int p_texture_index) const
{
	return PackedInt32Array();
}

Ref<Image> FontFile::get_texture_image(
	int p_cache_index, const Vector2i& p_size, int p_texture_index) const
{
	Ref<Image> i = memnew(Image);
	return i;
}

int FontFile::get_texture_count(int p_cache_index, const Vector2i& p_size) const { return 0; }

Vector2 FontFile::get_kerning(int p_cache_index, int p_size, const Vector2i& p_glyph_pair) const
{
	return Vector2();
}

Rect2 FontFile::get_glyph_uv_rect(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const
{
	return Rect2();
}

int FontFile::get_glyph_texture_idx(
	int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const
{
	return 0;
}

Vector2 FontFile::get_glyph_size(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const
{
	return Vector2();
}

Vector2 FontFile::get_glyph_offset(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const
{
	return Vector2();
}

PackedInt32Array FontFile::get_glyph_list(int p_cache_index, const Vector2i& p_size) const
{
	return PackedInt32Array();
}

int32_t FontFile::get_glyph_index(int p_size, char32_t p_char, char32_t p_variation_selector) const
{
	return 0;
}

Vector2 FontFile::get_glyph_advance(int p_cache_index, int p_size, int32_t p_glyph) const
{
	return Vector2();
}

int64_t FontFile::get_face_index(int p_cache_index) const { return 0; }

int64_t FontFile::get_extra_spacing(int p_cache_index, TextServer::SpacingType p_spacing) const
{
	return 0;
}

float FontFile::get_extra_baseline_offset(int p_cache_index) const { return 0.0; }

float FontFile::get_embolden(int p_cache_index) const { return 0.0; }

char32_t FontFile::get_char_from_glyph_index(int p_size, int32_t p_glyph_index) const
{
	return ' ';
}

real_t FontFile::get_cache_underline_thickness(int p_cache_index, int p_size) const { return 0.0; }

real_t FontFile::get_cache_underline_position(int p_cache_index, int p_size) const { return 0.0; }

real_t FontFile::get_cache_scale(int p_cache_index, int p_size) const { return 0.0; }

real_t FontFile::get_cache_descent(int p_cache_index, int p_size) const { return 0.0; }

real_t FontFile::get_cache_ascent(int p_cache_index, int p_size) const { return 0.0; }

void FontFile::clear_textures(int p_cache_index, const Vector2i& p_size) {}

void FontFile::clear_size_cache(int p_cache_index) {}

void FontFile::clear_kerning_map(int p_cache_index, int p_size) {}

void FontFile::clear_glyphs(int p_cache_index, const Vector2i& p_size) {}

RID FontFile::_get_rid() const
{
	if (TS.is_null() || data_ptr == nullptr || data_size == 0) {
		return RID();
	}
	if (unlikely(cache.is_empty())) {
		cache.resize(1);
	}
	if (unlikely(!cache[0].is_valid())) {
		RID rid = TS->create_font();
		if (rid.is_valid()) {
			TS->font_set_data_ptr(rid, data_ptr, data_size);
			TS->font_set_antialiasing(rid, antialiasing);
			TS->font_set_generate_mipmaps(rid, mipmaps);
			TS->font_set_disable_embedded_bitmaps(rid, disable_embedded_bitmaps);
			TS->font_set_multichannel_signed_distance_field(rid, msdf);
			TS->font_set_msdf_pixel_range(rid, msdf_pixel_range);
			TS->font_set_msdf_size(rid, msdf_size);
			TS->font_set_fixed_size(rid, fixed_size);
			TS->font_set_fixed_size_scale_mode(rid, fixed_size_scale_mode);
			TS->font_set_force_autohinter(rid, force_autohinter);
			TS->font_set_modulate_color_glyphs(rid, modulate_color_glyphs);
			TS->font_set_allow_system_fallback(rid, allow_system_fallback);
			TS->font_set_hinting(rid, hinting);
			TS->font_set_subpixel_positioning(rid, subpixel_positioning);
			TS->font_set_keep_rounding_remainders(rid, keep_rounding_remainders);
			TS->font_set_oversampling(rid, oversampling_override);
			cache.write[0] = rid;
		}
	}
	return cache[0];
}

void SystemFont::reset_state() {}

void SystemFont::_update_rids() const {}

RID SystemFont::_get_rid() const
{
	return base_font.is_valid() ? base_font->_get_rid() : RID();
}

Ref<Font> SystemFont::_get_base_font_or_default() const
{
	if (base_font.is_valid()) {
		return base_font;
	}
	return ThemeDB::get_fallback_font();
}

RID FontVariation::_get_rid() const
{
	Ref<Font> f = _get_base_font_or_default();
	return f.is_valid() ? f->_get_rid() : RID();
}

void FontVariation::set_base_font(const Ref<Font>& p_font)
{
	ERR_FAIL_COND_MSG(_is_base_cyclic(p_font, 0), "Cyclic font reference.");
	base_font = p_font;
	_invalidate_rids();
}

Ref<Font> FontVariation::_get_base_font_or_default() const
{
	if (base_font.is_valid()) {
		return base_font;
	}
	return ThemeDB::get_fallback_font();
}

// --- font.compat.inc ---

#ifndef DISABLE_DEPRECATED
real_t Font::_draw_char_bind_compat_104872(RID p_canvas_item, const Point2& p_pos, char32_t p_char,
	int p_font_size, const Color& p_modulate) const
{
	return draw_char(p_canvas_item, p_pos, p_char, p_font_size, p_modulate, 0.0);
}

real_t Font::_draw_char_outline_bind_compat_104872(RID p_canvas_item, const Point2& p_pos,
	char32_t p_char, int p_font_size, int p_size, const Color& p_modulate) const
{
	return draw_char_outline(p_canvas_item, p_pos, p_char, p_font_size, p_size, p_modulate, 0.0);
}

#endif // DISABLE_DEPRECATED

// --- text_line.cpp ---

#include "servers/display/display_server.h"

RID TextLine::get_rid() const { return rid; }

void TextLine::clear() { TS->shaped_text_clear(rid); }

Ref<TextLine> TextLine::duplicate() const
{
	Ref<TextLine> copy;
	copy.instantiate();
	if (rid.is_valid()) {
		TS->free_rid(copy->rid);
		copy->rid = TS->shaped_text_duplicate(rid);
	}
	copy->dirty = true;
	copy->width = width;
	copy->flags = flags;
	copy->alignment = alignment;
	copy->el_char = el_char;
	copy->overrun_behavior = overrun_behavior;
	copy->tab_stops = tab_stops;

	return copy;
}

void TextLine::set_preserve_invalid(bool p_enabled)
{
	TS->shaped_text_set_preserve_invalid(rid, p_enabled);
	dirty = true;
}

bool TextLine::get_preserve_invalid() const { return TS->shaped_text_get_preserve_invalid(rid); }

void TextLine::set_preserve_control(bool p_enabled)
{
	TS->shaped_text_set_preserve_control(rid, p_enabled);
	dirty = true;
}

bool TextLine::get_preserve_control() const { return TS->shaped_text_get_preserve_control(rid); }

void TextLine::set_direction(TextServer::Direction p_direction)
{
	TS->shaped_text_set_direction(rid, p_direction);
	dirty = true;
}

TextServer::Direction TextLine::get_direction() const { return TS->shaped_text_get_direction(rid); }

TextServer::Direction TextLine::get_inferred_direction() const
{
	return TS->shaped_text_get_inferred_direction(rid);
}

void TextLine::set_orientation(TextServer::Orientation p_orientation)
{
	TS->shaped_text_set_orientation(rid, p_orientation);
	dirty = true;
}

TextServer::Orientation TextLine::get_orientation() const
{
	return TS->shaped_text_get_orientation(rid);
}

void TextLine::set_horizontal_alignment(HorizontalAlignment p_alignment)
{
	if (alignment != p_alignment) {
		if (alignment == HORIZONTAL_ALIGNMENT_FILL || p_alignment == HORIZONTAL_ALIGNMENT_FILL) {
			alignment = p_alignment;
			dirty = true;
		}
		else {
			alignment = p_alignment;
		}
	}
}

HorizontalAlignment TextLine::get_horizontal_alignment() const { return alignment; }

void TextLine::tab_align(const Vector<float>& p_tab_stops)
{
	tab_stops = p_tab_stops;
	dirty = true;
}

void TextLine::set_flags(uint32_t p_flags)
{
	if (flags != p_flags) {
		flags = p_flags;
		dirty = true;
	}
}

uint32_t TextLine::get_flags() const { return flags; }

void TextLine::set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior)
{
	if (overrun_behavior != p_behavior) {
		overrun_behavior = p_behavior;
		dirty = true;
	}
}

TextServer::OverrunBehavior TextLine::get_text_overrun_behavior() const { return overrun_behavior; }

void TextLine::set_ellipsis_char(const String& p_char)
{
	String c = p_char;
	if (c.length() > 1) {
		WARN_PRINT("Ellipsis must be exactly one character long (" + itos(c.length()) +
				   " characters given).");
		c = c.left(1);
	}
	if (el_char == c) {
		return;
	}
	el_char = c;
	dirty = true;
}

String TextLine::get_ellipsis_char() const { return el_char; }

void TextLine::set_width(float p_width)
{
	if (width == p_width) {
		return;
	}
	width = p_width;
	if (alignment == HORIZONTAL_ALIGNMENT_FILL ||
		overrun_behavior != TextServer::OVERRUN_NO_TRIMMING) {
		dirty = true;
	}
}

float TextLine::get_width() const { return width; }

Size2 TextLine::get_size() const
{
	_shape();
	return TS->shaped_text_get_size(rid);
}

float TextLine::get_line_ascent() const
{
	_shape();
	return TS->shaped_text_get_ascent(rid);
}

float TextLine::get_line_descent() const
{
	_shape();
	return TS->shaped_text_get_descent(rid);
}

float TextLine::get_line_width() const
{
	_shape();
	return TS->shaped_text_get_width(rid);
}

float TextLine::get_line_underline_position() const
{
	_shape();
	return TS->shaped_text_get_underline_position(rid);
}

float TextLine::get_line_underline_thickness() const
{
	_shape();
	return TS->shaped_text_get_underline_thickness(rid);
}

void TextLine::draw(
	RID p_canvas, const Vector2& p_pos, const Color& p_color, float p_oversampling) const
{
	_shape();

	Vector2 ofs = p_pos;

	float length = TS->shaped_text_get_width(rid);
	if (width > 0) {
		switch (alignment) {
		case HORIZONTAL_ALIGNMENT_FILL:
		case HORIZONTAL_ALIGNMENT_LEFT:
			break;
		case HORIZONTAL_ALIGNMENT_CENTER: {
			if (length <= width) {
				if (TS->shaped_text_get_orientation(rid) == TextServer::ORIENTATION_HORIZONTAL) {
					ofs.x += Math::floor((width - length) / 2.0);
				}
				else {
					ofs.y += Math::floor((width - length) / 2.0);
				}
			}
			else if (TS->shaped_text_get_inferred_direction(rid) == TextServer::DIRECTION_RTL) {
				if (TS->shaped_text_get_orientation(rid) == TextServer::ORIENTATION_HORIZONTAL) {
					ofs.x += width - length;
				}
				else {
					ofs.y += width - length;
				}
			}
		} break;
		case HORIZONTAL_ALIGNMENT_RIGHT: {
			if (TS->shaped_text_get_orientation(rid) == TextServer::ORIENTATION_HORIZONTAL) {
				ofs.x += width - length;
			}
			else {
				ofs.y += width - length;
			}
		} break;
		}
	}

	float clip_l;
	if (TS->shaped_text_get_orientation(rid) == TextServer::ORIENTATION_HORIZONTAL) {
		ofs.y += TS->shaped_text_get_ascent(rid);
		clip_l = MAX(0, p_pos.x - ofs.x);
	}
	else {
		ofs.x += TS->shaped_text_get_ascent(rid);
		clip_l = MAX(0, p_pos.y - ofs.y);
	}
	return TS->shaped_text_draw(
		rid, p_canvas, ofs, clip_l, clip_l + width, p_color, p_oversampling);
}

void TextLine::draw_outline(RID p_canvas, const Vector2& p_pos, int p_outline_size,
	const Color& p_color, float p_oversampling) const
{
	_shape();

	Vector2 ofs = p_pos;

	float length = TS->shaped_text_get_width(rid);
	if (width > 0) {
		switch (alignment) {
		case HORIZONTAL_ALIGNMENT_FILL:
		case HORIZONTAL_ALIGNMENT_LEFT:
			break;
		case HORIZONTAL_ALIGNMENT_CENTER: {
			if (length <= width) {
				if (TS->shaped_text_get_orientation(rid) == TextServer::ORIENTATION_HORIZONTAL) {
					ofs.x += Math::floor((width - length) / 2.0);
				}
				else {
					ofs.y += Math::floor((width - length) / 2.0);
				}
			}
			else if (TS->shaped_text_get_inferred_direction(rid) == TextServer::DIRECTION_RTL) {
				if (TS->shaped_text_get_orientation(rid) == TextServer::ORIENTATION_HORIZONTAL) {
					ofs.x += width - length;
				}
				else {
					ofs.y += width - length;
				}
			}
		} break;
		case HORIZONTAL_ALIGNMENT_RIGHT: {
			if (TS->shaped_text_get_orientation(rid) == TextServer::ORIENTATION_HORIZONTAL) {
				ofs.x += width - length;
			}
			else {
				ofs.y += width - length;
			}
		} break;
		}
	}

	float clip_l;
	if (TS->shaped_text_get_orientation(rid) == TextServer::ORIENTATION_HORIZONTAL) {
		ofs.y += TS->shaped_text_get_ascent(rid);
		clip_l = MAX(0, p_pos.x - ofs.x);
	}
	else {
		ofs.x += TS->shaped_text_get_ascent(rid);
		clip_l = MAX(0, p_pos.y - ofs.y);
	}
	return TS->shaped_text_draw_outline(
		rid, p_canvas, ofs, clip_l, clip_l + width, p_outline_size, p_color, p_oversampling);
}

int TextLine::hit_test(float p_coords) const
{
	_shape();

	return TS->shaped_text_hit_test_position(rid, p_coords);
}

TextLine::TextLine() { rid = TS->create_shaped_text(); }

TextLine::~TextLine() { TS->free_rid(rid); }

void TextLine::_shape() const {}

TextLine::TextLine(String const&, Ref<Font> const&, int, String const&, TextServer::Direction, TextServer::Orientation) {}

// --- text_line.compat.inc ---

#ifndef DISABLE_DEPRECATED
void TextLine::_draw_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, const Color& p_color) const
{
	draw(p_canvas, p_pos, p_color, 0.0);
}

void TextLine::_draw_outline_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, int p_outline_size, const Color& p_color) const
{
	draw_outline(p_canvas, p_pos, p_outline_size, p_color, 0.0);
}

void TextLine::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// --- text_paragraph.cpp ---

#include "servers/display/display_server.h"

RID TextParagraph::get_rid() const { return rid; }

RID TextParagraph::get_line_rid(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), RID());
	return lines_rid[p_line];
}

RID TextParagraph::get_dropcap_rid() const { return dropcap_rid; }

void TextParagraph::clear()
{
	_THREAD_SAFE_METHOD_

	for (const RID& line_rid : lines_rid) {
		TS->free_rid(line_rid);
	}
	lines_rid.clear();
	TS->shaped_text_clear(rid);
	TS->shaped_text_clear(dropcap_rid);
}

Ref<TextParagraph> TextParagraph::duplicate() const
{
	Ref<TextParagraph> copy;
	copy.instantiate();
	if (dropcap_rid.is_valid()) {
		TS->free_rid(copy->dropcap_rid);
		copy->dropcap_rid = TS->shaped_text_duplicate(dropcap_rid);
	}
	copy->dropcap_lines = dropcap_lines;
	copy->dropcap_margins = dropcap_margins;
	if (rid.is_valid()) {
		TS->free_rid(copy->rid);
		copy->rid = TS->shaped_text_duplicate(rid);
	}
	copy->lines_dirty = true;
	copy->line_spacing = line_spacing;
	copy->width = width;
	copy->max_lines_visible = max_lines_visible;
	copy->brk_flags = brk_flags;
	copy->jst_flags = jst_flags;
	copy->el_char = el_char;
	copy->overrun_behavior = overrun_behavior;
	copy->alignment = alignment;
	copy->tab_stops = tab_stops;

	return copy;
}

void TextParagraph::set_preserve_invalid(bool p_enabled)
{
	_THREAD_SAFE_METHOD_

	TS->shaped_text_set_preserve_invalid(rid, p_enabled);
	TS->shaped_text_set_preserve_invalid(dropcap_rid, p_enabled);
	lines_dirty = true;
}

bool TextParagraph::get_preserve_invalid() const
{
	_THREAD_SAFE_METHOD_

	return TS->shaped_text_get_preserve_invalid(rid);
}

void TextParagraph::set_preserve_control(bool p_enabled)
{
	_THREAD_SAFE_METHOD_

	TS->shaped_text_set_preserve_control(rid, p_enabled);
	TS->shaped_text_set_preserve_control(dropcap_rid, p_enabled);
	lines_dirty = true;
}

bool TextParagraph::get_preserve_control() const
{
	_THREAD_SAFE_METHOD_

	return TS->shaped_text_get_preserve_control(rid);
}

void TextParagraph::set_direction(TextServer::Direction p_direction)
{
	_THREAD_SAFE_METHOD_

	TS->shaped_text_set_direction(rid, p_direction);
	TS->shaped_text_set_direction(dropcap_rid, p_direction);
	lines_dirty = true;
}

TextServer::Direction TextParagraph::get_direction() const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	return TS->shaped_text_get_direction(rid);
}

TextServer::Direction TextParagraph::get_inferred_direction() const
{
	_THREAD_SAFE_METHOD_

	const_cast<TextParagraph*>(this)->_shape_lines();
	return TS->shaped_text_get_inferred_direction(rid);
}

void TextParagraph::set_custom_punctuation(const String& p_punct)
{
	_THREAD_SAFE_METHOD_

	TS->shaped_text_set_custom_punctuation(rid, p_punct);
	lines_dirty = true;
}

String TextParagraph::get_custom_punctuation() const
{
	_THREAD_SAFE_METHOD_

	return TS->shaped_text_get_custom_punctuation(rid);
}

void TextParagraph::set_orientation(TextServer::Orientation p_orientation)
{
	_THREAD_SAFE_METHOD_

	TS->shaped_text_set_orientation(rid, p_orientation);
	TS->shaped_text_set_orientation(dropcap_rid, p_orientation);
	lines_dirty = true;
}

TextServer::Orientation TextParagraph::get_orientation() const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	return TS->shaped_text_get_orientation(rid);
}

void TextParagraph::clear_dropcap()
{
	_THREAD_SAFE_METHOD_
	dropcap_margins = Rect2();
	TS->shaped_text_clear(dropcap_rid);
	lines_dirty = true;
}

void TextParagraph::set_alignment(HorizontalAlignment p_alignment)
{
	_THREAD_SAFE_METHOD_

	if (alignment != p_alignment) {
		if (alignment == HORIZONTAL_ALIGNMENT_FILL || p_alignment == HORIZONTAL_ALIGNMENT_FILL) {
			alignment = p_alignment;
			lines_dirty = true;
		}
		else {
			alignment = p_alignment;
		}
	}
}

HorizontalAlignment TextParagraph::get_alignment() const { return alignment; }

void TextParagraph::tab_align(const Vector<float>& p_tab_stops)
{
	_THREAD_SAFE_METHOD_

	tab_stops = p_tab_stops;
	lines_dirty = true;
}

void TextParagraph::set_justification_flags(uint32_t p_flags)
{
	_THREAD_SAFE_METHOD_

	if (jst_flags != p_flags) {
		jst_flags = p_flags;
		lines_dirty = true;
	}
}

uint32_t TextParagraph::get_justification_flags() const { return jst_flags; }

void TextParagraph::set_break_flags(uint32_t p_flags)
{
	_THREAD_SAFE_METHOD_

	if (brk_flags != p_flags) {
		brk_flags = p_flags;
		lines_dirty = true;
	}
}

uint32_t TextParagraph::get_break_flags() const { return brk_flags; }

void TextParagraph::set_text_overrun_behavior(TextServer::OverrunBehavior p_behavior)
{
	_THREAD_SAFE_METHOD_

	if (overrun_behavior != p_behavior) {
		overrun_behavior = p_behavior;
		lines_dirty = true;
	}
}

TextServer::OverrunBehavior TextParagraph::get_text_overrun_behavior() const
{
	return overrun_behavior;
}

void TextParagraph::set_ellipsis_char(const String& p_char)
{
	String c = p_char;
	if (c.length() > 1) {
		WARN_PRINT("Ellipsis must be exactly one character long (" + itos(c.length()) +
				   " characters given).");
		c = c.left(1);
	}
	if (el_char == c) {
		return;
	}
	el_char = c;
	lines_dirty = true;
}

String TextParagraph::get_ellipsis_char() const { return el_char; }

void TextParagraph::set_width(float p_width)
{
	_THREAD_SAFE_METHOD_

	if (width != p_width) {
		width = p_width;
		lines_dirty = true;
	}
}

float TextParagraph::get_width() const { return width; }

Size2 TextParagraph::get_non_wrapped_size() const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	return TS->shaped_text_get_size(rid);
}

Size2 TextParagraph::get_size() const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();

	float h_offset = 0.f;
	float v_offset = 0.f;
	if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
		h_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
		v_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
	}
	else {
		h_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
		v_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
	}

	Size2 size;
	int visible_lines = (max_lines_visible >= 0) ? MIN(max_lines_visible, (int)lines_rid.size())
												 : (int)lines_rid.size();
	for (int i = 0; i < visible_lines; i++) {
		Size2 lsize = TS->shaped_text_get_size(lines_rid[i]);
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			if (h_offset > 0 && i <= dropcap_lines) {
				lsize.x += h_offset;
			}
			size.x = MAX(size.x, lsize.x);
			size.y += lsize.y;
			if (i != visible_lines - 1) {
				size.y += line_spacing;
			}
		}
		else {
			if (h_offset > 0 && i <= dropcap_lines) {
				lsize.y += h_offset;
			}
			size.x += lsize.x;
			size.y = MAX(size.y, lsize.y);
			if (i != visible_lines - 1) {
				size.x += line_spacing;
			}
		}
	}
	if (h_offset > 0) {
		if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
			size.y = MAX(size.y, v_offset);
		}
		else {
			size.x = MAX(size.x, v_offset);
		}
	}
	return size;
}

Vector2i TextParagraph::get_range() const
{
	_THREAD_SAFE_METHOD_

	return TS->shaped_text_get_range(rid);
}

int TextParagraph::get_line_count() const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	return (int)lines_rid.size();
}

void TextParagraph::set_max_lines_visible(int p_lines)
{
	_THREAD_SAFE_METHOD_

	if (p_lines != max_lines_visible) {
		max_lines_visible = p_lines;
		lines_dirty = true;
	}
}

int TextParagraph::get_max_lines_visible() const { return max_lines_visible; }

void TextParagraph::set_line_spacing(float p_spacing)
{
	_THREAD_SAFE_METHOD_

	if (line_spacing != p_spacing) {
		line_spacing = p_spacing;
		lines_dirty = true;
	}
}

float TextParagraph::get_line_spacing() const { return line_spacing; }

Size2 TextParagraph::get_line_size(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), Size2());
	return TS->shaped_text_get_size(lines_rid[p_line]);
}

Vector2i TextParagraph::get_line_range(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), Vector2i());
	return TS->shaped_text_get_range(lines_rid[p_line]);
}

float TextParagraph::get_line_ascent(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), 0.f);
	return TS->shaped_text_get_ascent(lines_rid[p_line]);
}

float TextParagraph::get_line_descent(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), 0.f);
	return TS->shaped_text_get_descent(lines_rid[p_line]);
}

float TextParagraph::get_line_width(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), 0.f);
	return TS->shaped_text_get_width(lines_rid[p_line]);
}

float TextParagraph::get_line_underline_position(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), 0.f);
	return TS->shaped_text_get_underline_position(lines_rid[p_line]);
}

float TextParagraph::get_line_underline_thickness(int p_line) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND_V(p_line < 0 || p_line >= (int)lines_rid.size(), 0.f);
	return TS->shaped_text_get_underline_thickness(lines_rid[p_line]);
}

Size2 TextParagraph::get_dropcap_size() const
{
	_THREAD_SAFE_METHOD_

	return TS->shaped_text_get_size(dropcap_rid) + dropcap_margins.size + dropcap_margins.position;
}

int TextParagraph::get_dropcap_lines() const { return dropcap_lines; }

void TextParagraph::draw(RID p_canvas, const Vector2& p_pos, const Color& p_color,
	const Color& p_dc_color, float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	Vector2 ofs = p_pos;
	float h_offset = 0.f;
	if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
		h_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
	}
	else {
		h_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
	}

	if (h_offset > 0) {
		// Draw dropcap.
		float l_width = width > 0 ? width : get_size().x;
		Vector2 dc_off = ofs;
		if (TS->shaped_text_get_inferred_direction(dropcap_rid) == TextServer::DIRECTION_RTL) {
			if (TS->shaped_text_get_orientation(dropcap_rid) ==
				TextServer::ORIENTATION_HORIZONTAL) {
				dc_off.x += l_width - h_offset;
			}
			else {
				dc_off.y += l_width - h_offset;
			}
		}
		TS->shaped_text_draw(dropcap_rid, p_canvas,
			dc_off + Vector2(0, TS->shaped_text_get_ascent(dropcap_rid) + dropcap_margins.size.y +
									dropcap_margins.position.y / 2),
			-1, -1, p_dc_color, p_oversampling);
	}

	int lines_visible = (max_lines_visible >= 0) ? MIN(max_lines_visible, (int)lines_rid.size())
												 : (int)lines_rid.size();

	for (int i = 0; i < lines_visible; i++) {
		float l_width = width > 0 ? width : get_size().x;
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			ofs.x = p_pos.x;
			ofs.y += TS->shaped_text_get_ascent(lines_rid[i]);
			if (i <= dropcap_lines) {
				if (TS->shaped_text_get_inferred_direction(dropcap_rid) ==
					TextServer::DIRECTION_LTR) {
					ofs.x -= h_offset;
				}
				l_width -= h_offset;
			}
		}
		else {
			ofs.y = p_pos.y;
			ofs.x += TS->shaped_text_get_ascent(lines_rid[i]);
			if (i <= dropcap_lines) {
				if (TS->shaped_text_get_inferred_direction(dropcap_rid) ==
					TextServer::DIRECTION_LTR) {
					ofs.y -= h_offset;
				}
				l_width -= h_offset;
			}
		}
		float line_width = TS->shaped_text_get_width(lines_rid[i]);
		if (l_width > 0) {
			switch (alignment) {
			case HORIZONTAL_ALIGNMENT_FILL:
				if (TS->shaped_text_get_inferred_direction(lines_rid[i]) ==
					TextServer::DIRECTION_RTL) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += l_width - line_width;
					}
					else {
						ofs.y += l_width - line_width;
					}
				}
				break;
			case HORIZONTAL_ALIGNMENT_LEFT:
				break;
			case HORIZONTAL_ALIGNMENT_CENTER: {
				if (line_width <= l_width) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += Math::floor((l_width - line_width) / 2.0);
					}
					else {
						ofs.y += Math::floor((l_width - line_width) / 2.0);
					}
				}
				else if (TS->shaped_text_get_inferred_direction(lines_rid[i]) ==
						   TextServer::DIRECTION_RTL) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += l_width - line_width;
					}
					else {
						ofs.y += l_width - line_width;
					}
				}
			} break;
			case HORIZONTAL_ALIGNMENT_RIGHT: {
				if (TS->shaped_text_get_orientation(lines_rid[i]) ==
					TextServer::ORIENTATION_HORIZONTAL) {
					ofs.x += l_width - line_width;
				}
				else {
					ofs.y += l_width - line_width;
				}
			} break;
			}
		}
		float clip_l;
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			clip_l = MAX(0, p_pos.x - ofs.x);
		}
		else {
			clip_l = MAX(0, p_pos.y - ofs.y);
		}
		TS->shaped_text_draw(
			lines_rid[i], p_canvas, ofs, clip_l, clip_l + l_width, p_color, p_oversampling);
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			ofs.x = p_pos.x;
			ofs.y += TS->shaped_text_get_descent(lines_rid[i]) + line_spacing;
		}
		else {
			ofs.y = p_pos.y;
			ofs.x += TS->shaped_text_get_descent(lines_rid[i]) + line_spacing;
		}
	}
}

void TextParagraph::draw_outline(RID p_canvas, const Vector2& p_pos, int p_outline_size,
	const Color& p_color, const Color& p_dc_color, float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	Vector2 ofs = p_pos;

	float h_offset = 0.f;
	if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
		h_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
	}
	else {
		h_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
	}

	if (h_offset > 0) {
		// Draw dropcap.
		float l_width = width > 0 ? width : get_size().x;
		Vector2 dc_off = ofs;
		if (TS->shaped_text_get_inferred_direction(dropcap_rid) == TextServer::DIRECTION_RTL) {
			if (TS->shaped_text_get_orientation(dropcap_rid) ==
				TextServer::ORIENTATION_HORIZONTAL) {
				dc_off.x += l_width - h_offset;
			}
			else {
				dc_off.y += l_width - h_offset;
			}
		}
		TS->shaped_text_draw_outline(dropcap_rid, p_canvas,
			dc_off + Vector2(dropcap_margins.position.x,
						 TS->shaped_text_get_ascent(dropcap_rid) + dropcap_margins.position.y),
			-1, -1, p_outline_size, p_dc_color, p_oversampling);
	}

	for (int i = 0; i < (int)lines_rid.size(); i++) {
		float l_width = width > 0 ? width : get_size().x;
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			ofs.x = p_pos.x;
			ofs.y += TS->shaped_text_get_ascent(lines_rid[i]);
			if (i <= dropcap_lines) {
				if (TS->shaped_text_get_inferred_direction(dropcap_rid) ==
					TextServer::DIRECTION_LTR) {
					ofs.x -= h_offset;
				}
				l_width -= h_offset;
			}
		}
		else {
			ofs.y = p_pos.y;
			ofs.x += TS->shaped_text_get_ascent(lines_rid[i]);
			if (i <= dropcap_lines) {
				if (TS->shaped_text_get_inferred_direction(dropcap_rid) ==
					TextServer::DIRECTION_LTR) {
					ofs.y -= h_offset;
				}
				l_width -= h_offset;
			}
		}
		float length = TS->shaped_text_get_width(lines_rid[i]);
		if (l_width > 0) {
			switch (alignment) {
			case HORIZONTAL_ALIGNMENT_FILL:
				if (TS->shaped_text_get_inferred_direction(lines_rid[i]) ==
					TextServer::DIRECTION_RTL) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += l_width - length;
					}
					else {
						ofs.y += l_width - length;
					}
				}
				break;
			case HORIZONTAL_ALIGNMENT_LEFT:
				break;
			case HORIZONTAL_ALIGNMENT_CENTER: {
				if (length <= l_width) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += Math::floor((l_width - length) / 2.0);
					}
					else {
						ofs.y += Math::floor((l_width - length) / 2.0);
					}
				}
				else if (TS->shaped_text_get_inferred_direction(lines_rid[i]) ==
						   TextServer::DIRECTION_RTL) {
					if (TS->shaped_text_get_orientation(lines_rid[i]) ==
						TextServer::ORIENTATION_HORIZONTAL) {
						ofs.x += l_width - length;
					}
					else {
						ofs.y += l_width - length;
					}
				}
			} break;
			case HORIZONTAL_ALIGNMENT_RIGHT: {
				if (TS->shaped_text_get_orientation(lines_rid[i]) ==
					TextServer::ORIENTATION_HORIZONTAL) {
					ofs.x += l_width - length;
				}
				else {
					ofs.y += l_width - length;
				}
			} break;
			}
		}
		float clip_l;
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			clip_l = MAX(0, p_pos.x - ofs.x);
		}
		else {
			clip_l = MAX(0, p_pos.y - ofs.y);
		}
		TS->shaped_text_draw_outline(lines_rid[i], p_canvas, ofs, clip_l, clip_l + l_width,
			p_outline_size, p_color, p_oversampling);
		if (TS->shaped_text_get_orientation(lines_rid[i]) == TextServer::ORIENTATION_HORIZONTAL) {
			ofs.x = p_pos.x;
			ofs.y += TS->shaped_text_get_descent(lines_rid[i]) + line_spacing;
		}
		else {
			ofs.y = p_pos.y;
			ofs.x += TS->shaped_text_get_descent(lines_rid[i]) + line_spacing;
		}
	}
}

int TextParagraph::hit_test(const Point2& p_coords) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	Vector2 ofs;
	if (TS->shaped_text_get_orientation(rid) == TextServer::ORIENTATION_HORIZONTAL) {
		if (ofs.y < 0) {
			return 0;
		}
	}
	else {
		if (ofs.x < 0) {
			return 0;
		}
	}
	for (const RID& line_rid : lines_rid) {
		if (TS->shaped_text_get_orientation(line_rid) == TextServer::ORIENTATION_HORIZONTAL) {
			if ((p_coords.y >= ofs.y) &&
				(p_coords.y <= ofs.y + TS->shaped_text_get_size(line_rid).y)) {
				return TS->shaped_text_hit_test_position(line_rid, p_coords.x);
			}
			ofs.y += TS->shaped_text_get_size(line_rid).y + line_spacing;
		}
		else {
			if ((p_coords.x >= ofs.x) &&
				(p_coords.x <= ofs.x + TS->shaped_text_get_size(line_rid).x)) {
				return TS->shaped_text_hit_test_position(line_rid, p_coords.y);
			}
			ofs.y += TS->shaped_text_get_size(line_rid).x + line_spacing;
		}
	}
	return TS->shaped_text_get_range(rid).y;
}

bool TextParagraph::is_dirty() { return lines_dirty; }

void TextParagraph::draw_dropcap(
	RID p_canvas, const Vector2& p_pos, const Color& p_color, float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	Vector2 ofs = p_pos;
	float h_offset = 0.f;
	if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
		h_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
	}
	else {
		h_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
	}

	if (h_offset > 0) {
		// Draw dropcap.
		float l_width = width > 0 ? width : get_size().x;
		if (TS->shaped_text_get_inferred_direction(dropcap_rid) == TextServer::DIRECTION_RTL) {
			if (TS->shaped_text_get_orientation(dropcap_rid) ==
				TextServer::ORIENTATION_HORIZONTAL) {
				ofs.x += l_width - h_offset;
			}
			else {
				ofs.y += l_width - h_offset;
			}
		}
		TS->shaped_text_draw(dropcap_rid, p_canvas,
			ofs + Vector2(dropcap_margins.position.x,
					  TS->shaped_text_get_ascent(dropcap_rid) + dropcap_margins.position.y),
			-1, -1, p_color, p_oversampling);
	}
}

void TextParagraph::draw_dropcap_outline(RID p_canvas, const Vector2& p_pos, int p_outline_size,
	const Color& p_color, float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	Vector2 ofs = p_pos;
	float h_offset = 0.f;
	if (TS->shaped_text_get_orientation(dropcap_rid) == TextServer::ORIENTATION_HORIZONTAL) {
		h_offset = TS->shaped_text_get_size(dropcap_rid).x + dropcap_margins.size.x +
				   dropcap_margins.position.x;
	}
	else {
		h_offset = TS->shaped_text_get_size(dropcap_rid).y + dropcap_margins.size.y +
				   dropcap_margins.position.y;
	}

	if (h_offset > 0) {
		// Draw dropcap.
		float l_width = width > 0 ? width : get_size().x;
		if (TS->shaped_text_get_inferred_direction(dropcap_rid) == TextServer::DIRECTION_RTL) {
			if (TS->shaped_text_get_orientation(dropcap_rid) ==
				TextServer::ORIENTATION_HORIZONTAL) {
				ofs.x += l_width - h_offset;
			}
			else {
				ofs.y += l_width - h_offset;
			}
		}
		TS->shaped_text_draw_outline(dropcap_rid, p_canvas,
			ofs + Vector2(dropcap_margins.position.x,
					  TS->shaped_text_get_ascent(dropcap_rid) + dropcap_margins.position.y),
			-1, -1, p_outline_size, p_color, p_oversampling);
	}
}

void TextParagraph::draw_line(RID p_canvas, const Vector2& p_pos, int p_line, const Color& p_color,
	float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND(p_line < 0 || p_line >= (int)lines_rid.size());

	Vector2 ofs = p_pos;

	if (TS->shaped_text_get_orientation(lines_rid[p_line]) == TextServer::ORIENTATION_HORIZONTAL) {
		ofs.y += TS->shaped_text_get_ascent(lines_rid[p_line]);
	}
	else {
		ofs.x += TS->shaped_text_get_ascent(lines_rid[p_line]);
	}
	return TS->shaped_text_draw(lines_rid[p_line], p_canvas, ofs, -1, -1, p_color, p_oversampling);
}

void TextParagraph::draw_line_outline(RID p_canvas, const Vector2& p_pos, int p_line,
	int p_outline_size, const Color& p_color, float p_oversampling) const
{
	_THREAD_SAFE_METHOD_

	_shape_lines();
	ERR_FAIL_COND(p_line < 0 || p_line >= (int)lines_rid.size());

	Vector2 ofs = p_pos;
	if (TS->shaped_text_get_orientation(lines_rid[p_line]) == TextServer::ORIENTATION_HORIZONTAL) {
		ofs.y += TS->shaped_text_get_ascent(lines_rid[p_line]);
	}
	else {
		ofs.x += TS->shaped_text_get_ascent(lines_rid[p_line]);
	}
	return TS->shaped_text_draw_outline(
		lines_rid[p_line], p_canvas, ofs, -1, -1, p_outline_size, p_color, p_oversampling);
}

TextParagraph::TextParagraph()
{
	rid = TS->create_shaped_text();
	dropcap_rid = TS->create_shaped_text();
}

TextParagraph::~TextParagraph()
{
	for (const RID& line_rid : lines_rid) {
		TS->free_rid(line_rid);
	}
	lines_rid.clear();
	TS->free_rid(rid);
	TS->free_rid(dropcap_rid);
}

void TextParagraph::_shape_lines() const {}

// --- text_paragraph.compat.inc ---

#ifndef DISABLE_DEPRECATED
void TextParagraph::_draw_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, const Color& p_color, const Color& p_dc_color) const
{
	draw(p_canvas, p_pos, p_color, p_dc_color, 0.0);
}

void TextParagraph::_draw_outline_bind_compat_104872(RID p_canvas, const Vector2& p_pos,
	int p_outline_size, const Color& p_color, const Color& p_dc_color) const
{
	draw_outline(p_canvas, p_pos, p_outline_size, p_color, p_dc_color, 0.0);
}

void TextParagraph::_draw_line_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, int p_line, const Color& p_color) const
{
	draw_line(p_canvas, p_pos, p_line, p_color, 0.0);
}

void TextParagraph::_draw_line_outline_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, int p_line, int p_outline_size, const Color& p_color) const
{
	draw_line_outline(p_canvas, p_pos, p_line, p_outline_size, p_color, 0.0);
}

void TextParagraph::_draw_dropcap_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, const Color& p_color) const
{
	draw_dropcap(p_canvas, p_pos, p_color, 0.0);
}

void TextParagraph::_draw_dropcap_outline_bind_compat_104872(
	RID p_canvas, const Vector2& p_pos, int p_outline_size, const Color& p_color) const
{
	draw_dropcap_outline(p_canvas, p_pos, p_outline_size, p_color, 0.0);
}

void TextParagraph::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// --- label_settings.cpp ---

#include "servers/display/display_server.h"

void LabelSettings::_font_changed() { emit_changed(); }

void LabelSettings::set_line_spacing(real_t p_spacing)
{
	if (line_spacing != p_spacing) {
		line_spacing = p_spacing;
		emit_changed();
	}
}

real_t LabelSettings::get_line_spacing() const { return line_spacing; }

void LabelSettings::set_paragraph_spacing(real_t p_spacing)
{
	if (paragraph_spacing != p_spacing) {
		paragraph_spacing = p_spacing;
		emit_changed();
	}
}

real_t LabelSettings::get_paragraph_spacing() const { return paragraph_spacing; }

Ref<Font> LabelSettings::get_font() const { return font; }

void LabelSettings::set_font_size(int p_size)
{
	if (font_size != p_size) {
		font_size = p_size;
		emit_changed();
	}
}

int LabelSettings::get_font_size() const { return font_size; }

void LabelSettings::set_font_color(const Color& p_color)
{
	if (font_color != p_color) {
		font_color = p_color;
		emit_changed();
	}
}

Color LabelSettings::get_font_color() const { return font_color; }

void LabelSettings::set_outline_size(int p_size)
{
	if (outline_size != p_size) {
		outline_size = p_size;
		emit_changed();
	}
}

int LabelSettings::get_outline_size() const { return outline_size; }

void LabelSettings::set_outline_color(const Color& p_color)
{
	if (outline_color != p_color) {
		outline_color = p_color;
		emit_changed();
	}
}

Color LabelSettings::get_outline_color() const { return outline_color; }

void LabelSettings::set_shadow_size(int p_size)
{
	if (shadow_size != p_size) {
		shadow_size = p_size;
		emit_changed();
	}
}

int LabelSettings::get_shadow_size() const { return shadow_size; }

void LabelSettings::set_shadow_color(const Color& p_color)
{
	if (shadow_color != p_color) {
		shadow_color = p_color;
		emit_changed();
	}
}

Color LabelSettings::get_shadow_color() const { return shadow_color; }

void LabelSettings::set_shadow_offset(const Vector2& p_offset)
{
	if (shadow_offset != p_offset) {
		shadow_offset = p_offset;
		emit_changed();
	}
}

Vector2 LabelSettings::get_shadow_offset() const { return shadow_offset; }

Vector<LabelSettings::StackedOutlineData> LabelSettings::get_stacked_outline_data() const
{
	return stacked_outline_data;
}

int LabelSettings::get_stacked_outline_count() const { return stacked_outline_data.size(); }

void LabelSettings::set_stacked_outline_size(int p_index, int p_size)
{
	ERR_FAIL_INDEX(p_index, stacked_outline_data.size());
	if (stacked_outline_data[p_index].first != p_size) {
		stacked_outline_data.write[p_index].first = p_size;
		emit_changed();
	}
}

int LabelSettings::get_stacked_outline_size(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, stacked_outline_data.size(), 0);
	return stacked_outline_data[p_index].first;
}

void LabelSettings::set_stacked_outline_color(int p_index, const Color& p_color)
{
	ERR_FAIL_INDEX(p_index, stacked_outline_data.size());
	if (stacked_outline_data[p_index].second != p_color) {
		stacked_outline_data.write[p_index].second = p_color;
		emit_changed();
	}
}

Color LabelSettings::get_stacked_outline_color(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, stacked_outline_data.size(), Color());
	return stacked_outline_data[p_index].second;
}

Vector<LabelSettings::StackedShadowData> LabelSettings::get_stacked_shadow_data() const
{
	return stacked_shadow_data;
}

int LabelSettings::get_stacked_shadow_count() const { return stacked_shadow_data.size(); }

void LabelSettings::set_stacked_shadow_offset(int p_index, const Vector2& p_offset)
{
	ERR_FAIL_INDEX(p_index, stacked_shadow_data.size());
	if (stacked_shadow_data[p_index].first.first != p_offset) {
		stacked_shadow_data.write[p_index].first.first = p_offset;
		emit_changed();
	}
}

Vector2 LabelSettings::get_stacked_shadow_offset(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, stacked_shadow_data.size(), Vector2());
	return stacked_shadow_data[p_index].first.first;
}

void LabelSettings::set_stacked_shadow_color(int p_index, const Color& p_color)
{
	ERR_FAIL_INDEX(p_index, stacked_shadow_data.size());
	if (stacked_shadow_data[p_index].first.second != p_color) {
		stacked_shadow_data.write[p_index].first.second = p_color;
		emit_changed();
	}
}

Color LabelSettings::get_stacked_shadow_color(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, stacked_shadow_data.size(), Color());
	return stacked_shadow_data[p_index].first.second;
}

void LabelSettings::set_stacked_shadow_outline_size(int p_index, int p_size)
{
	ERR_FAIL_INDEX(p_index, stacked_shadow_data.size());
	if (stacked_shadow_data[p_index].second != p_size) {
		stacked_shadow_data.write[p_index].second = p_size;
		emit_changed();
	}
}

int LabelSettings::get_stacked_shadow_outline_size(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, stacked_shadow_data.size(), 0);
	return stacked_shadow_data[p_index].second;
}

// --- syntax_highlighter.cpp ---

#include "servers/display/display_server.h"

void CodeHighlighter::_clear_highlighting_cache() { color_region_cache.clear(); }

void CodeHighlighter::clear_highlighting_cache() { _clear_highlighting_cache(); }

void CodeHighlighter::_update_cache() { font_color = text_edit->get_font_color(); }

void CodeHighlighter::update_cache()
{
	clear_highlighting_cache();

	if (text_edit == nullptr) {
		return;
	}
	_update_cache();
}

void CodeHighlighter::set_text_edit(TextEdit* p_text_edit) { text_edit = p_text_edit; }

TextEdit* CodeHighlighter::get_text_edit() const { return text_edit; }

void CodeHighlighter::add_color_region(
	const String& p_start_key, const String& p_end_key, const Color& p_color, bool p_line_only)
{
	for (int i = 0; i < p_start_key.length(); i++) {
		ERR_FAIL_COND_MSG(!is_symbol(p_start_key[i]), "color regions must start with a symbol");
	}

	if (p_end_key.length() > 0) {
		for (int i = 0; i < p_end_key.length(); i++) {
			ERR_FAIL_COND_MSG(!is_symbol(p_end_key[i]), "color regions must end with a symbol");
		}
	}

	int at = 0;
	for (int i = 0; i < color_regions.size(); i++) {
		ERR_FAIL_COND_MSG(color_regions[i] == p_start_key,
			"color region with start key '" + p_start_key + "' already exists.");
		if (p_start_key.length() < color_regions[i].length()) {
			at++;
		}
	}

	color_regions.insert(at, p_start_key);
	clear_highlighting_cache();
}

void CodeHighlighter::remove_color_region(const String& p_start_key)
{
	color_regions.erase(p_start_key);
	clear_highlighting_cache();
}

bool CodeHighlighter::has_color_region(const String& p_start_key) const
{
	return color_regions.has(p_start_key);
}

void CodeHighlighter::clear_color_regions()
{
	color_regions.clear();
	clear_highlighting_cache();
}

void CodeHighlighter::set_uint_suffix_enabled(bool p_enabled) { uint_suffix_enabled = p_enabled; }

void CodeHighlighter::set_number_color(Color p_color)
{
	number_color = p_color;
	clear_highlighting_cache();
}

Color CodeHighlighter::get_number_color() const { return number_color; }

void CodeHighlighter::set_symbol_color(Color p_color)
{
	symbol_color = p_color;
	clear_highlighting_cache();
}

Color CodeHighlighter::get_symbol_color() const { return symbol_color; }

void CodeHighlighter::set_function_color(Color p_color)
{
	function_color = p_color;
	clear_highlighting_cache();
}

Color CodeHighlighter::get_function_color() const { return function_color; }

void CodeHighlighter::set_member_variable_color(Color p_color)
{
	member_color = p_color;
	clear_highlighting_cache();
}

Color CodeHighlighter::get_member_variable_color() const { return member_color; }

#include "servers/display/display_server.h"

bool Theme::is_valid_type_name(const String& p_name)
{
	int len = p_name.length();
	const char32_t* str = p_name.ptr();
	for (int i = 0; i < len; i++) {
		if (!is_ascii_identifier_char(str[i])) {
			return false;
		}
	}
	return true;
}

bool Theme::is_valid_item_name(const String& p_name)
{
	if (p_name.is_empty()) {
		return false;
	}
	int len = p_name.length();
	const char32_t* str = p_name.ptr();
	for (int i = 0; i < len; i++) {
		if (!is_ascii_identifier_char(str[i])) {
			return false;
		}
	}
	return true;
}

String Theme::validate_type_name(const String& p_name)
{
	String type_name = p_name.strip_edges();
	int len = type_name.length();
	char32_t* buffer = type_name.ptrw();
	for (int i = 0; i < len; i++) {
		if (!is_ascii_identifier_char(buffer[i])) {
			buffer[i] = '_';
		}
	}
	return type_name;
}

// Fallback values for theme item types, configurable per theme.
void Theme::set_default_base_scale(float p_base_scale)
{
	if (default_base_scale == p_base_scale) {
		return;
	}

	default_base_scale = p_base_scale;

	_emit_theme_changed();
}

float Theme::get_default_base_scale() const { return default_base_scale; }

bool Theme::has_default_base_scale() const { return default_base_scale > 0.0; }

Ref<Font> Theme::get_default_font() const { return default_font; }

bool Theme::has_default_font() const { return default_font.is_valid(); }

void Theme::set_default_font_size(int p_font_size)
{
	if (default_font_size == p_font_size) {
		return;
	}

	default_font_size = p_font_size;

	_emit_theme_changed();
}

int Theme::get_default_font_size() const { return default_font_size; }

bool Theme::has_default_font_size() const { return default_font_size > 0; }

Ref<Texture2D> Theme::get_icon(const String& p_name, const String& p_theme_type) const
{
	if (icon_map.has(p_theme_type) && icon_map[p_theme_type].has(p_name) &&
		icon_map[p_theme_type][p_name].is_valid()) {
		return icon_map[p_theme_type][p_name];
	}
	else {
		return ThemeDB::get_fallback_icon();
	}
}

bool Theme::has_icon(const String& p_name, const String& p_theme_type) const
{
	return (icon_map.has(p_theme_type) && icon_map[p_theme_type].has(p_name) &&
			icon_map[p_theme_type][p_name].is_valid());
}

bool Theme::has_icon_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (icon_map.has(p_theme_type) && icon_map[p_theme_type].has(p_name));
}

void Theme::rename_icon(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!icon_map.has(p_theme_type), "Cannot rename the icon '" + String(p_old_name) +
													   "' because the node type '" +
													   String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(icon_map[p_theme_type].has(p_name),
		"Cannot rename the icon '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!icon_map[p_theme_type].has(p_old_name),
		"Cannot rename the icon '" + String(p_old_name) + "' because it does not exist.");

	icon_map[p_theme_type][p_name] = icon_map[p_theme_type][p_old_name];
	icon_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::get_icon_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!icon_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, Ref<Texture2D>>& E : icon_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_icon_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (icon_map.has(p_theme_type)) {
		return;
	}
	icon_map[p_theme_type] = ThemeIconMap();
}

void Theme::rename_icon_type(const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!icon_map.has(p_old_theme_type) || icon_map.has(p_theme_type)) {
		return;
	}

	icon_map[p_theme_type] = icon_map[p_old_theme_type];
	icon_map.erase(p_old_theme_type);
}

void Theme::get_icon_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeIconMap>& E : icon_map) {
		p_list->push_back(E.key);
	}
}

Ref<StyleBox> Theme::get_stylebox(const String& p_name, const String& p_theme_type) const
{
	if (style_map.has(p_theme_type) && style_map[p_theme_type].has(p_name) &&
		style_map[p_theme_type][p_name].is_valid()) {
		return style_map[p_theme_type][p_name];
	}
	else {
		return ThemeDB::get_fallback_stylebox();
	}
}

bool Theme::has_stylebox(const String& p_name, const String& p_theme_type) const
{
	return (style_map.has(p_theme_type) && style_map[p_theme_type].has(p_name) &&
			style_map[p_theme_type][p_name].is_valid());
}

bool Theme::has_stylebox_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (style_map.has(p_theme_type) && style_map[p_theme_type].has(p_name));
}

void Theme::rename_stylebox(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!style_map.has(p_theme_type),
		"Cannot rename the stylebox '" + String(p_old_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(style_map[p_theme_type].has(p_name),
		"Cannot rename the stylebox '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!style_map[p_theme_type].has(p_old_name),
		"Cannot rename the stylebox '" + String(p_old_name) + "' because it does not exist.");

	style_map[p_theme_type][p_name] = style_map[p_theme_type][p_old_name];
	style_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::get_stylebox_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!style_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, Ref<StyleBox>>& E : style_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_stylebox_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (style_map.has(p_theme_type)) {
		return;
	}
	style_map[p_theme_type] = ThemeStyleMap();
}

void Theme::rename_stylebox_type(const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!style_map.has(p_old_theme_type) || style_map.has(p_theme_type)) {
		return;
	}

	style_map[p_theme_type] = style_map[p_old_theme_type];
	style_map.erase(p_old_theme_type);
}

void Theme::get_stylebox_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeStyleMap>& E : style_map) {
		p_list->push_back(E.key);
	}
}

// Fonts.

Ref<Font> Theme::get_font(const String& p_name, const String& p_theme_type) const
{
	if (font_map.has(p_theme_type) && font_map[p_theme_type].has(p_name) &&
		font_map[p_theme_type][p_name].is_valid()) {
		return font_map[p_theme_type][p_name];
	}
	else if (has_default_font()) {
		return default_font;
	}
	else {
		return ThemeDB::get_fallback_font();
	}
}

bool Theme::has_font(const String& p_name, const String& p_theme_type) const
{
	return ((font_map.has(p_theme_type) && font_map[p_theme_type].has(p_name) &&
				font_map[p_theme_type][p_name].is_valid()) ||
			has_default_font());
}

bool Theme::has_font_no_default(const String& p_name, const String& p_theme_type) const
{
	return (font_map.has(p_theme_type) && font_map[p_theme_type].has(p_name) &&
			font_map[p_theme_type][p_name].is_valid());
}

bool Theme::has_font_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (font_map.has(p_theme_type) && font_map[p_theme_type].has(p_name));
}

void Theme::rename_font(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!font_map.has(p_theme_type), "Cannot rename the font '" + String(p_old_name) +
													   "' because the node type '" +
													   String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(font_map[p_theme_type].has(p_name),
		"Cannot rename the font '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!font_map[p_theme_type].has(p_old_name),
		"Cannot rename the font '" + String(p_old_name) + "' because it does not exist.");

	font_map[p_theme_type][p_name] = font_map[p_theme_type][p_old_name];
	font_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::get_font_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!font_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, Ref<Font>>& E : font_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_font_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (font_map.has(p_theme_type)) {
		return;
	}
	font_map[p_theme_type] = ThemeFontMap();
}

void Theme::rename_font_type(const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!font_map.has(p_old_theme_type) || font_map.has(p_theme_type)) {
		return;
	}

	font_map[p_theme_type] = font_map[p_old_theme_type];
	font_map.erase(p_old_theme_type);
}

void Theme::get_font_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeFontMap>& E : font_map) {
		p_list->push_back(E.key);
	}
}

// Font sizes.
void Theme::set_font_size(const String& p_name, const String& p_theme_type, int p_font_size)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	bool existing = has_font_size_nocheck(p_name, p_theme_type);
	font_size_map[p_theme_type][p_name] = p_font_size;

	_emit_theme_changed(!existing);
}

int Theme::get_font_size(const String& p_name, const String& p_theme_type) const
{
	if (font_size_map.has(p_theme_type) && font_size_map[p_theme_type].has(p_name) &&
		(font_size_map[p_theme_type][p_name] > 0)) {
		return font_size_map[p_theme_type][p_name];
	}
	else if (has_default_font_size()) {
		return default_font_size;
	}
	else {
		return ThemeDB::get_fallback_font_size();
	}
}

bool Theme::has_font_size(const String& p_name, const String& p_theme_type) const
{
	return ((font_size_map.has(p_theme_type) && font_size_map[p_theme_type].has(p_name) &&
				(font_size_map[p_theme_type][p_name] > 0)) ||
			has_default_font_size());
}

bool Theme::has_font_size_no_default(const String& p_name, const String& p_theme_type) const
{
	return (font_size_map.has(p_theme_type) && font_size_map[p_theme_type].has(p_name) &&
			(font_size_map[p_theme_type][p_name] > 0));
}

bool Theme::has_font_size_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (font_size_map.has(p_theme_type) && font_size_map[p_theme_type].has(p_name));
}

void Theme::rename_font_size(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!font_size_map.has(p_theme_type),
		"Cannot rename the font size '" + String(p_old_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(font_size_map[p_theme_type].has(p_name),
		"Cannot rename the font size '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!font_size_map[p_theme_type].has(p_old_name),
		"Cannot rename the font size '" + String(p_old_name) + "' because it does not exist.");

	font_size_map[p_theme_type][p_name] = font_size_map[p_theme_type][p_old_name];
	font_size_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::clear_font_size(const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!font_size_map.has(p_theme_type),
		"Cannot clear the font size '" + String(p_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(!font_size_map[p_theme_type].has(p_name),
		"Cannot clear the font size '" + String(p_name) + "' because it does not exist.");

	font_size_map[p_theme_type].erase(p_name);

	_emit_theme_changed(true);
}

void Theme::get_font_size_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!font_size_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, int>& E : font_size_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_font_size_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (font_size_map.has(p_theme_type)) {
		return;
	}
	font_size_map[p_theme_type] = ThemeFontSizeMap();
}

void Theme::remove_font_size_type(const String& p_theme_type)
{
	if (!font_size_map.has(p_theme_type)) {
		return;
	}

	font_size_map.erase(p_theme_type);
}

void Theme::rename_font_size_type(
	const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!font_size_map.has(p_old_theme_type) || font_size_map.has(p_theme_type)) {
		return;
	}

	font_size_map[p_theme_type] = font_size_map[p_old_theme_type];
	font_size_map.erase(p_old_theme_type);
}

void Theme::get_font_size_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeFontSizeMap>& E : font_size_map) {
		p_list->push_back(E.key);
	}
}

// Colors.
void Theme::set_color(
	const String& p_name, const String& p_theme_type, const Color& p_color)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	bool existing = has_color_nocheck(p_name, p_theme_type);
	color_map[p_theme_type][p_name] = p_color;

	_emit_theme_changed(!existing);
}

Color Theme::get_color(const String& p_name, const String& p_theme_type) const
{
	if (color_map.has(p_theme_type) && color_map[p_theme_type].has(p_name)) {
		return color_map[p_theme_type][p_name];
	}
	else {
		return Color();
	}
}

bool Theme::has_color(const String& p_name, const String& p_theme_type) const
{
	return (color_map.has(p_theme_type) && color_map[p_theme_type].has(p_name));
}

bool Theme::has_color_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (color_map.has(p_theme_type) && color_map[p_theme_type].has(p_name));
}

void Theme::rename_color(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!color_map.has(p_theme_type),
		"Cannot rename the color '" + String(p_old_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(color_map[p_theme_type].has(p_name),
		"Cannot rename the color '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!color_map[p_theme_type].has(p_old_name),
		"Cannot rename the color '" + String(p_old_name) + "' because it does not exist.");

	color_map[p_theme_type][p_name] = color_map[p_theme_type][p_old_name];
	color_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::clear_color(const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!color_map.has(p_theme_type), "Cannot clear the color '" + String(p_name) +
														"' because the node type '" +
														String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(!color_map[p_theme_type].has(p_name),
		"Cannot clear the color '" + String(p_name) + "' because it does not exist.");

	color_map[p_theme_type].erase(p_name);

	_emit_theme_changed(true);
}

void Theme::get_color_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!color_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, Color>& E : color_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_color_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (color_map.has(p_theme_type)) {
		return;
	}
	color_map[p_theme_type] = ThemeColorMap();
}

void Theme::remove_color_type(const String& p_theme_type)
{
	if (!color_map.has(p_theme_type)) {
		return;
	}

	color_map.erase(p_theme_type);
}

void Theme::rename_color_type(const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!color_map.has(p_old_theme_type) || color_map.has(p_theme_type)) {
		return;
	}

	color_map[p_theme_type] = color_map[p_old_theme_type];
	color_map.erase(p_old_theme_type);
}

void Theme::get_color_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeColorMap>& E : color_map) {
		p_list->push_back(E.key);
	}
}

// Theme constants.
void Theme::set_constant(const String& p_name, const String& p_theme_type, int p_constant)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	bool existing = has_constant_nocheck(p_name, p_theme_type);
	constant_map[p_theme_type][p_name] = p_constant;

	_emit_theme_changed(!existing);
}

int Theme::get_constant(const String& p_name, const String& p_theme_type) const
{
	if (constant_map.has(p_theme_type) && constant_map[p_theme_type].has(p_name)) {
		return constant_map[p_theme_type][p_name];
	}
	else {
		return 0;
	}
}

bool Theme::has_constant(const String& p_name, const String& p_theme_type) const
{
	return (constant_map.has(p_theme_type) && constant_map[p_theme_type].has(p_name));
}

bool Theme::has_constant_nocheck(const String& p_name, const String& p_theme_type) const
{
	return (constant_map.has(p_theme_type) && constant_map[p_theme_type].has(p_name));
}

void Theme::rename_constant(
	const String& p_old_name, const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!is_valid_item_name(p_name), vformat("Invalid item name: '%s'", p_name));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(!constant_map.has(p_theme_type),
		"Cannot rename the constant '" + String(p_old_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(constant_map[p_theme_type].has(p_name),
		"Cannot rename the constant '" + String(p_old_name) + "' because the new name '" +
			String(p_name) + "' already exists.");
	ERR_FAIL_COND_MSG(!constant_map[p_theme_type].has(p_old_name),
		"Cannot rename the constant '" + String(p_old_name) + "' because it does not exist.");

	constant_map[p_theme_type][p_name] = constant_map[p_theme_type][p_old_name];
	constant_map[p_theme_type].erase(p_old_name);

	_emit_theme_changed(true);
}

void Theme::clear_constant(const String& p_name, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!constant_map.has(p_theme_type),
		"Cannot clear the constant '" + String(p_name) + "' because the node type '" +
			String(p_theme_type) + "' does not exist.");
	ERR_FAIL_COND_MSG(!constant_map[p_theme_type].has(p_name),
		"Cannot clear the constant '" + String(p_name) + "' because it does not exist.");

	constant_map[p_theme_type].erase(p_name);

	_emit_theme_changed(true);
}

void Theme::get_constant_list(const String& p_theme_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!constant_map.has(p_theme_type)) {
		return;
	}

	for (const KeyValue<String, int>& E : constant_map[p_theme_type]) {
		p_list->push_back(E.key);
	}
}

void Theme::add_constant_type(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (constant_map.has(p_theme_type)) {
		return;
	}
	constant_map[p_theme_type] = ThemeConstantMap();
}

void Theme::remove_constant_type(const String& p_theme_type)
{
	if (!constant_map.has(p_theme_type)) {
		return;
	}

	constant_map.erase(p_theme_type);
}

void Theme::rename_constant_type(const String& p_old_theme_type, const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));

	if (!constant_map.has(p_old_theme_type) || constant_map.has(p_theme_type)) {
		return;
	}

	constant_map[p_theme_type] = constant_map[p_old_theme_type];
	constant_map.erase(p_old_theme_type);
}

void Theme::get_constant_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	for (const KeyValue<String, ThemeConstantMap>& E : constant_map) {
		p_list->push_back(E.key);
	}
}

bool Theme::has_theme_item(
	DataType p_data_type, const String& p_name, const String& p_theme_type) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		return has_color(p_name, p_theme_type);
	case DATA_TYPE_CONSTANT:
		return has_constant(p_name, p_theme_type);
	case DATA_TYPE_FONT:
		if (!variation_map.has(p_theme_type)) {
			return has_font(p_name, p_theme_type);
		}
		else {
			return has_font_no_default(p_name, p_theme_type);
		}
	case DATA_TYPE_FONT_SIZE:
		if (!variation_map.has(p_theme_type)) {
			return has_font_size(p_name, p_theme_type);
		}
		else {
			return has_font_size_no_default(p_name, p_theme_type);
		}
	case DATA_TYPE_ICON:
		return has_icon(p_name, p_theme_type);
	case DATA_TYPE_STYLEBOX:
		return has_stylebox(p_name, p_theme_type);
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}

	return false;
}

bool Theme::has_theme_item_nocheck(
	DataType p_data_type, const String& p_name, const String& p_theme_type) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		return has_color_nocheck(p_name, p_theme_type);
	case DATA_TYPE_CONSTANT:
		return has_constant_nocheck(p_name, p_theme_type);
	case DATA_TYPE_FONT:
		return has_font_nocheck(p_name, p_theme_type);
	case DATA_TYPE_FONT_SIZE:
		return has_font_size_nocheck(p_name, p_theme_type);
	case DATA_TYPE_ICON:
		return has_icon_nocheck(p_name, p_theme_type);
	case DATA_TYPE_STYLEBOX:
		return has_stylebox_nocheck(p_name, p_theme_type);
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}

	return false;
}

void Theme::rename_theme_item(DataType p_data_type, const String& p_old_name,
	const String& p_name, const String& p_theme_type)
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		rename_color(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_CONSTANT:
		rename_constant(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_FONT:
		rename_font(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_FONT_SIZE:
		rename_font_size(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_ICON:
		rename_icon(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_STYLEBOX:
		rename_stylebox(p_old_name, p_name, p_theme_type);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::clear_theme_item(
	DataType p_data_type, const String& p_name, const String& p_theme_type)
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		clear_color(p_name, p_theme_type);
		break;
	case DATA_TYPE_CONSTANT:
		clear_constant(p_name, p_theme_type);
		break;
	case DATA_TYPE_FONT:
		clear_font(p_name, p_theme_type);
		break;
	case DATA_TYPE_FONT_SIZE:
		clear_font_size(p_name, p_theme_type);
		break;
	case DATA_TYPE_ICON:
		clear_icon(p_name, p_theme_type);
		break;
	case DATA_TYPE_STYLEBOX:
		clear_stylebox(p_name, p_theme_type);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::get_theme_item_list(
	DataType p_data_type, const String& p_theme_type, List<String>* p_list) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		get_color_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_CONSTANT:
		get_constant_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_FONT:
		get_font_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_FONT_SIZE:
		get_font_size_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_ICON:
		get_icon_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_STYLEBOX:
		get_stylebox_list(p_theme_type, p_list);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::add_theme_item_type(DataType p_data_type, const String& p_theme_type)
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		add_color_type(p_theme_type);
		break;
	case DATA_TYPE_CONSTANT:
		add_constant_type(p_theme_type);
		break;
	case DATA_TYPE_FONT:
		add_font_type(p_theme_type);
		break;
	case DATA_TYPE_FONT_SIZE:
		add_font_size_type(p_theme_type);
		break;
	case DATA_TYPE_ICON:
		add_icon_type(p_theme_type);
		break;
	case DATA_TYPE_STYLEBOX:
		add_stylebox_type(p_theme_type);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::remove_theme_item_type(DataType p_data_type, const String& p_theme_type)
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		remove_color_type(p_theme_type);
		break;
	case DATA_TYPE_CONSTANT:
		remove_constant_type(p_theme_type);
		break;
	case DATA_TYPE_FONT:
		remove_font_type(p_theme_type);
		break;
	case DATA_TYPE_FONT_SIZE:
		remove_font_size_type(p_theme_type);
		break;
	case DATA_TYPE_ICON:
		remove_icon_type(p_theme_type);
		break;
	case DATA_TYPE_STYLEBOX:
		remove_stylebox_type(p_theme_type);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::rename_theme_item_type(
	DataType p_data_type, const String& p_old_theme_type, const String& p_theme_type)
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		rename_color_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_CONSTANT:
		rename_constant_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_FONT:
		rename_font_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_FONT_SIZE:
		rename_font_size_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_ICON:
		rename_icon_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_STYLEBOX:
		rename_stylebox_type(p_old_theme_type, p_theme_type);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

void Theme::get_theme_item_type_list(DataType p_data_type, List<String>* p_list) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		get_color_type_list(p_list);
		break;
	case DATA_TYPE_CONSTANT:
		get_constant_type_list(p_list);
		break;
	case DATA_TYPE_FONT:
		get_font_type_list(p_list);
		break;
	case DATA_TYPE_FONT_SIZE:
		get_font_size_type_list(p_list);
		break;
	case DATA_TYPE_ICON:
		get_icon_type_list(p_list);
		break;
	case DATA_TYPE_STYLEBOX:
		get_stylebox_type_list(p_list);
		break;
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}
}

// Theme type variations.
void Theme::set_type_variation(const String& p_theme_type, const String& p_base_type)
{
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_theme_type), vformat("Invalid type name: '%s'", p_theme_type));
	ERR_FAIL_COND_MSG(
		!is_valid_type_name(p_base_type), vformat("Invalid type name: '%s'", p_base_type));
	ERR_FAIL_COND_MSG(p_theme_type == String(),
		vformat("An empty theme type cannot be marked as a variation of another type (\"%s\").",
			p_base_type));
	ERR_FAIL_COND_MSG(
		p_base_type == String(), "An empty theme type cannot be the base type of a variation. "
									 "Use clear_type_variation() instead if you want to unmark '" +
										 String(p_theme_type) + "' as a variation.");

	if (variation_map.has(p_theme_type)) {
		String old_base = variation_map[p_theme_type];
		variation_base_map[old_base].erase(p_theme_type);
	}

	variation_map[p_theme_type] = p_base_type;
	variation_base_map[p_base_type].push_back(p_theme_type);

	_emit_theme_changed(true);
}

bool Theme::is_type_variation(const String& p_theme_type, const String& p_base_type) const
{
	return (variation_map.has(p_theme_type) && variation_map[p_theme_type] == p_base_type);
}

void Theme::clear_type_variation(const String& p_theme_type)
{
	ERR_FAIL_COND_MSG(!variation_map.has(p_theme_type), "Cannot clear the type variation '" +
															String(p_theme_type) +
															"' because it does not exist.");

	String base_type = variation_map[p_theme_type];
	variation_base_map[base_type].erase(p_theme_type);
	variation_map.erase(p_theme_type);

	_emit_theme_changed(true);
}

void Theme::_emit_theme_changed(bool p_notify_list_changed) {}

String Theme::get_type_variation_base(const String& p_theme_type) const
{
	if (!variation_map.has(p_theme_type)) {
		return String();
	}

	return variation_map[p_theme_type];
}

void Theme::get_type_variation_list(const String& p_base_type, List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	if (!variation_base_map.has(p_base_type)) {
		return;
	}

	for (const String& E : variation_base_map[p_base_type]) {
		// Prevent infinite loops if variants were set to be cross-dependent (that's still invalid
		// usage, but handling for stability sake).
		if (p_list->find(E)) {
			continue;
		}

		p_list->push_back(E);
		// Continue looking for sub-variations.
		get_type_variation_list(E, p_list);
	}
}

// Theme types.
void Theme::add_type(const String& p_theme_type)
{
	// Add a record to every data type map.
	for (int i = 0; i < Theme::DATA_TYPE_MAX; i++) {
		Theme::DataType dt = (Theme::DataType)i;
		add_theme_item_type(dt, p_theme_type);
	}

	_emit_theme_changed(true);
}

void Theme::remove_type(const String& p_theme_type)
{
	// Gracefully remove the record from every data type map.
	for (int i = 0; i < Theme::DATA_TYPE_MAX; i++) {
		Theme::DataType dt = (Theme::DataType)i;
		remove_theme_item_type(dt, p_theme_type);
	}

	// If type is a variation, remove that connection.
	if (get_type_variation_base(p_theme_type) != String()) {
		clear_type_variation(p_theme_type);
	}

	// If type is a variation base, remove all those connections.
	List<String> names;
	get_type_variation_list(p_theme_type, &names);
	for (const String& E : names) {
		clear_type_variation(E);
	}

	_emit_theme_changed(true);
}

void Theme::rename_type(const String& p_old_theme_type, const String& p_theme_type)
{
	// Gracefully rename the record in every data type map.
	for (int i = 0; i < Theme::DATA_TYPE_MAX; i++) {
		Theme::DataType dt = (Theme::DataType)i;
		rename_theme_item_type(dt, p_old_theme_type, p_theme_type);
	}

	// If type is a variation, replace that connection.
	const String base_type = get_type_variation_base(p_old_theme_type);
	if (base_type != String()) {
		clear_type_variation(p_old_theme_type);
		if (p_theme_type != String()) {
			set_type_variation(p_theme_type, base_type);
		}
	}

	// If type is a variation base, replace all those connections.
	List<String> names;
	get_type_variation_list(p_old_theme_type, &names);
	for (const String& E : names) {
		clear_type_variation(E);
		if (p_theme_type != String()) {
			set_type_variation(E, p_theme_type);
		}
	}

	_emit_theme_changed(true);
}

void Theme::get_type_list(List<String>* p_list) const
{
	ERR_FAIL_NULL(p_list);

	// This Set guarantees uniqueness.
	// Because each map can have the same type defined, but for this method
	// we only want one occurrence of each type.
	HashSet<String> types;

	// Icons.
	for (const KeyValue<String, ThemeIconMap>& E : icon_map) {
		types.insert(E.key);
	}

	// Styles.
	for (const KeyValue<String, ThemeStyleMap>& E : style_map) {
		types.insert(E.key);
	}

	// Fonts.
	for (const KeyValue<String, ThemeFontMap>& E : font_map) {
		types.insert(E.key);
	}

	// Font sizes.
	for (const KeyValue<String, ThemeFontSizeMap>& E : font_size_map) {
		types.insert(E.key);
	}

	// Colors.
	for (const KeyValue<String, ThemeColorMap>& E : color_map) {
		types.insert(E.key);
	}

	// Constants.
	for (const KeyValue<String, ThemeConstantMap>& E : constant_map) {
		types.insert(E.key);
	}

	// Variations.
	for (const KeyValue<String, String>& E : variation_map) {
		types.insert(E.key);
	}

	for (const String& E : types) {
		p_list->push_back(E);
	}
}

void Theme::get_type_dependencies(
	const String& p_base_type, const String& p_type_variation, Vector<String>& r_result)
{
	// Build the dependency chain for type variations.
	if (p_type_variation != String()) {
		String variation_name = p_type_variation;
		while (variation_name != String()) {
			r_result.push_back(variation_name);
			variation_name = get_type_variation_base(variation_name);

			// If we have reached the base type dependency, it's safe to stop (assuming no funny
			// business was done to the Theme).
			if (variation_name == p_base_type) {
				break;
			}
		}
	}

	// Continue building the chain using native class hierarchy.
	ThemeDB::get_native_type_dependencies(p_base_type, r_result);
}

// Internal methods for getting lists as a Vector of String (compatible with public API).
Vector<String> Theme::_get_icon_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_icon_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_icon_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_icon_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_stylebox_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_stylebox_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_stylebox_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_stylebox_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_font_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_font_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_font_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_font_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_font_size_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_font_size_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_font_size_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_font_size_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_color_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_color_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_color_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_color_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_constant_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_constant_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_constant_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_constant_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_theme_item_list(DataType p_data_type, const String& p_theme_type) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		return _get_color_list(p_theme_type);
	case DATA_TYPE_CONSTANT:
		return _get_constant_list(p_theme_type);
	case DATA_TYPE_FONT:
		return _get_font_list(p_theme_type);
	case DATA_TYPE_FONT_SIZE:
		return _get_font_size_list(p_theme_type);
	case DATA_TYPE_ICON:
		return _get_icon_list(p_theme_type);
	case DATA_TYPE_STYLEBOX:
		return _get_stylebox_list(p_theme_type);
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}

	return Vector<String>();
}

Vector<String> Theme::_get_theme_item_type_list(DataType p_data_type) const
{
	switch (p_data_type) {
	case DATA_TYPE_COLOR:
		return _get_color_type_list();
	case DATA_TYPE_CONSTANT:
		return _get_constant_type_list();
	case DATA_TYPE_FONT:
		return _get_font_type_list();
	case DATA_TYPE_FONT_SIZE:
		return _get_font_size_type_list();
	case DATA_TYPE_ICON:
		return _get_icon_type_list();
	case DATA_TYPE_STYLEBOX:
		return _get_stylebox_type_list();
	case DATA_TYPE_MAX:
		break; // Can't happen, but silences warning.
	}

	return Vector<String>();
}

Vector<String> Theme::_get_type_variation_list(const String& p_theme_type) const
{
	Vector<String> ilret;
	List<String> il;

	get_type_variation_list(p_theme_type, &il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

Vector<String> Theme::_get_type_list() const
{
	Vector<String> ilret;
	List<String> il;

	get_type_list(&il);
	ilret.resize(il.size());

	int i = 0;
	String* w = ilret.ptrw();
	for (List<String>::Element* E = il.front(); E; E = E->next(), i++) {
		w[i] = E->get();
	}
	return ilret;
}

void Theme::_freeze_change_propagation() { no_change_propagation = true; }

void Theme::_unfreeze_and_propagate_changes()
{
	no_change_propagation = false;
	_emit_theme_changed(true);
}

void Theme::merge_with(const Ref<Theme>& p_other)
{
	if (p_other.is_null()) {
		return;
	}

	_freeze_change_propagation();

	// Colors.
	{
		for (const KeyValue<String, ThemeColorMap>& E : p_other->color_map) {
			for (const KeyValue<String, Color>& F : E.value) {
				set_color(F.key, E.key, F.value);
			}
		}
	}

	// Constants.
	{
		for (const KeyValue<String, ThemeConstantMap>& E : p_other->constant_map) {
			for (const KeyValue<String, int>& F : E.value) {
				set_constant(F.key, E.key, F.value);
			}
		}
	}

	// Fonts.
	{
		for (const KeyValue<String, ThemeFontMap>& E : p_other->font_map) {
			for (const KeyValue<String, Ref<Font>>& F : E.value) {
				set_font(F.key, E.key, F.value);
			}
		}
	}

	// Font sizes.
	{
		for (const KeyValue<String, ThemeFontSizeMap>& E : p_other->font_size_map) {
			for (const KeyValue<String, int>& F : E.value) {
				set_font_size(F.key, E.key, F.value);
			}
		}
	}

	// Icons.
	{
		for (const KeyValue<String, ThemeIconMap>& E : p_other->icon_map) {
			for (const KeyValue<String, Ref<Texture2D>>& F : E.value) {
				set_icon(F.key, E.key, F.value);
			}
		}
	}

	// Type variations.
	{
		for (const KeyValue<String, String>& E : p_other->variation_map) {
			set_type_variation(E.key, E.value);
		}
	}

	// Defaults.
	if (p_other->has_default_font()) {
		set_default_font(p_other->default_font);
	}
	if (p_other->has_default_font_size()) {
		set_default_font_size(p_other->default_font_size);
	}
	if (p_other->has_default_base_scale()) {
		set_default_base_scale(p_other->default_base_scale);
	}

	_unfreeze_and_propagate_changes();
}

void Theme::reset_state() { clear(); }

Theme::Theme() {}

Theme::~Theme() {}

void Theme::set_icon(String const&, String const&, Ref<Texture2D> const&) {}

void Theme::set_font(String const&, String const&, Ref<Font> const&) {}

void Theme::set_default_font(Ref<Font> const&) {}

void Theme::remove_stylebox_type(String const&) {}

void Theme::remove_icon_type(String const&) {}

void Theme::remove_font_type(String const&) {}

void Theme::clear_stylebox(String const&, String const&) {}

void Theme::clear_icon(String const&, String const&) {}

void Theme::clear_font(String const&, String const&) {}

void Theme::clear() {}

// --- style_box.cpp ---

#include "servers/display/display_server.h"

#include <cfloat> // FLT_EPSILON
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

void StyleBox::set_style_type(StyleType p_type)
{
	if (style_type == p_type) {
		return;
	}
	style_type = p_type;
	emit_changed();
}

float StyleBox::get_style_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0.0);

	switch (style_type) {
	case STYLE_EMPTY:
		return 0.0;
	case STYLE_FLAT:
		return border_width[p_side];
	case STYLE_TEXTURE:
		return texture_margin[p_side];
	case STYLE_LINE:
		if (vertical) {
			if (p_side == SIDE_LEFT || p_side == SIDE_RIGHT) {
				return thickness / 2.0;
			}
		}
		else if (p_side == SIDE_TOP || p_side == SIDE_BOTTOM) {
			return thickness / 2.0;
		}
		return 0.0;
	}
	return 0.0;
}

Size2 StyleBox::get_minimum_size() const
{
	Size2 min_size = Size2(get_margin(SIDE_LEFT) + get_margin(SIDE_RIGHT),
		get_margin(SIDE_TOP) + get_margin(SIDE_BOTTOM));
	Size2 custom_size;
	if (min_size.x < custom_size.x) {
		min_size.x = custom_size.x;
	}
	if (min_size.y < custom_size.y) {
		min_size.y = custom_size.y;
	}

	return min_size;
}

void StyleBox::set_content_margin(Side p_side, float p_value)
{
	ERR_FAIL_INDEX((int)p_side, 4);

	content_margin[p_side] = p_value;
	emit_changed();
}

void StyleBox::set_content_margin_all(float p_value)
{
	for (int i = 0; i < 4; i++) {
		content_margin[i] = p_value;
	}
	emit_changed();
}

void StyleBox::set_content_margin_individual(
	float p_left, float p_top, float p_right, float p_bottom)
{
	content_margin[SIDE_LEFT] = p_left;
	content_margin[SIDE_TOP] = p_top;
	content_margin[SIDE_RIGHT] = p_right;
	content_margin[SIDE_BOTTOM] = p_bottom;
	emit_changed();
}

float StyleBox::get_content_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0.0);

	return content_margin[p_side];
}

float StyleBox::get_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0.0);

	if (content_margin[p_side] < 0) {
		return get_style_margin(p_side);
	}
	else {
		return content_margin[p_side];
	}
}

Point2 StyleBox::get_offset() const { return Point2(get_margin(SIDE_LEFT), get_margin(SIDE_TOP)); }

CanvasItem* StyleBox::get_current_item_drawn() const
{
	return CanvasItem::get_current_item_drawn();
}

StyleBox::StyleBox(StyleType p_type) : style_type(p_type)
{
	for (int i = 0; i < 4; i++) {
		content_margin[i] = -1;
	}
}

Rect2 StyleBox::get_draw_rect(const Rect2& p_rect) const
{
	switch (style_type) {
	case STYLE_FLAT: {
		Rect2 draw_rect = p_rect.grow_individual(expand_margin[SIDE_LEFT], expand_margin[SIDE_TOP],
			expand_margin[SIDE_RIGHT], expand_margin[SIDE_BOTTOM]);

		if (shadow_size > 0) {
			Rect2 shadow_rect = draw_rect.grow(shadow_size);
			shadow_rect.position += shadow_offset;
			draw_rect = draw_rect.merge(shadow_rect);
		}

		return draw_rect;
	}
	case STYLE_TEXTURE:
		return p_rect.grow_individual(expand_margin[SIDE_LEFT], expand_margin[SIDE_TOP],
			expand_margin[SIDE_RIGHT], expand_margin[SIDE_BOTTOM]);
	case STYLE_EMPTY:
	case STYLE_LINE:
	default:
		return p_rect;
	}
}

void StyleBox::draw(RID p_canvas_item, const Rect2& p_rect) const
{
	switch (style_type) {
	case STYLE_EMPTY:
		return;
	case STYLE_FLAT:
		_draw_flat(p_canvas_item, p_rect);
		return;
	case STYLE_TEXTURE:
		_draw_texture(p_canvas_item, p_rect);
		return;
	case STYLE_LINE:
		_draw_line(p_canvas_item, p_rect);
		return;
	}
}

bool StyleBox::test_mask(const Vector2& p_point, const Rect2& p_rect) const { return true; }

// Shared STYLE_FLAT / STYLE_TEXTURE properties.

void StyleBox::set_expand_margin(Side p_side, float p_size)
{
	ERR_FAIL_INDEX((int)p_side, 4);
	expand_margin[p_side] = p_size;
	emit_changed();
}

void StyleBox::set_expand_margin_all(float p_expand_margin_size)
{
	for (int i = 0; i < 4; i++) {
		expand_margin[i] = p_expand_margin_size;
	}
	emit_changed();
}

void StyleBox::set_expand_margin_individual(
	float p_left, float p_top, float p_right, float p_bottom)
{
	expand_margin[SIDE_LEFT] = p_left;
	expand_margin[SIDE_TOP] = p_top;
	expand_margin[SIDE_RIGHT] = p_right;
	expand_margin[SIDE_BOTTOM] = p_bottom;
	emit_changed();
}

float StyleBox::get_expand_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0.0);
	return expand_margin[p_side];
}

void StyleBox::set_draw_center(bool p_enabled)
{
	draw_center = p_enabled;
	emit_changed();
}

bool StyleBox::is_draw_center_enabled() const { return draw_center; }

// STYLE_FLAT properties & drawing.

void StyleBox::set_bg_color(const Color& p_color)
{
	bg_color = p_color;
	emit_changed();
}

Color StyleBox::get_bg_color() const { return bg_color; }

void StyleBox::set_border_color(const Color& p_color)
{
	border_color = p_color;
	emit_changed();
}

Color StyleBox::get_border_color() const { return border_color; }

void StyleBox::set_border_width_all(int p_size)
{
	border_width[0] = p_size;
	border_width[1] = p_size;
	border_width[2] = p_size;
	border_width[3] = p_size;
	emit_changed();
}

int StyleBox::get_border_width_min() const
{
	return MIN(MIN(border_width[0], border_width[1]), MIN(border_width[2], border_width[3]));
}

void StyleBox::set_border_width(Side p_side, int p_width)
{
	ERR_FAIL_INDEX((int)p_side, 4);
	border_width[p_side] = p_width;
	emit_changed();
}

int StyleBox::get_border_width(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0);
	return border_width[p_side];
}

void StyleBox::set_border_blend(bool p_blend)
{
	blend_border = p_blend;
	emit_changed();
}

bool StyleBox::get_border_blend() const { return blend_border; }

void StyleBox::set_corner_radius(const Corner p_corner, const int radius)
{
	ERR_FAIL_INDEX((int)p_corner, 4);
	corner_radius[p_corner] = radius;
	emit_changed();
}

void StyleBox::set_corner_radius_all(int radius)
{
	for (int i = 0; i < 4; i++) {
		corner_radius[i] = radius;
	}

	emit_changed();
}

void StyleBox::set_corner_radius_individual(const int radius_top_left,
	const int radius_top_right, const int radius_bottom_right, const int radius_bottom_left)
{
	corner_radius[0] = radius_top_left;
	corner_radius[1] = radius_top_right;
	corner_radius[2] = radius_bottom_right;
	corner_radius[3] = radius_bottom_left;

	emit_changed();
}

int StyleBox::get_corner_radius(const Corner p_corner) const
{
	ERR_FAIL_INDEX_V((int)p_corner, 4, 0);
	return corner_radius[p_corner];
}

void StyleBox::set_corner_detail(const int& p_corner_detail)
{
	corner_detail = CLAMP(p_corner_detail, 1, 20);
	emit_changed();
}

int StyleBox::get_corner_detail() const { return corner_detail; }

void StyleBox::set_skew(Vector2 p_skew)
{
	skew = p_skew;
	emit_changed();
}

Vector2 StyleBox::get_skew() const { return skew; }

void StyleBox::set_shadow_color(const Color& p_color)
{
	shadow_color = p_color;
	emit_changed();
}

Color StyleBox::get_shadow_color() const { return shadow_color; }

void StyleBox::set_shadow_size(const int& p_size)
{
	shadow_size = p_size;
	emit_changed();
}

int StyleBox::get_shadow_size() const { return shadow_size; }

void StyleBox::set_shadow_offset(const Point2& p_offset)
{
	shadow_offset = p_offset;
	emit_changed();
}

Point2 StyleBox::get_shadow_offset() const { return shadow_offset; }

void StyleBox::set_anti_aliased(const bool& p_anti_aliased)
{
	anti_aliased = p_anti_aliased;
	emit_changed();
}

bool StyleBox::is_anti_aliased() const { return anti_aliased; }

void StyleBox::set_aa_size(const real_t p_aa_size)
{
	aa_size = CLAMP(p_aa_size, 0.01, 10);
	emit_changed();
}

real_t StyleBox::get_aa_size() const { return aa_size; }

static inline void set_inner_corner_radius(const Rect2 style_rect, const Rect2 inner_rect,
	const real_t corner_radius[4], real_t* inner_corner_radius)
{
	real_t border_left = inner_rect.position.x - style_rect.position.x;
	real_t border_top = inner_rect.position.y - style_rect.position.y;
	real_t border_right = style_rect.size.width - inner_rect.size.width - border_left;
	real_t border_bottom = style_rect.size.height - inner_rect.size.height - border_top;

	inner_corner_radius[0] = MAX(corner_radius[0] - MIN(border_top, border_left), 0);  // Top left.
	inner_corner_radius[1] = MAX(corner_radius[1] - MIN(border_top, border_right), 0); // Top right.
	inner_corner_radius[2] =
		MAX(corner_radius[2] - MIN(border_bottom, border_right), 0); // Bottom right.
	inner_corner_radius[3] =
		MAX(corner_radius[3] - MIN(border_bottom, border_left), 0); // Bottom left.
}

static inline void set_corner_scale(const Rect2& style_rect, const Rect2& inner_rect,
	const real_t corner_radius[4], Point2* inner_scale)
{
	real_t border_left = inner_rect.position.x - style_rect.position.x;
	real_t border_top = inner_rect.position.y - style_rect.position.y;
	real_t border_right = style_rect.size.width - inner_rect.size.width - border_left;
	real_t border_bottom = style_rect.size.height - inner_rect.size.height - border_top;

	// Amount of overflow along an edge.
	// Ex. SIDE_LEFT edge is the overflow between top_left and bottom_left corners.
	// MIN(0,) is to ignore underflow, and negating is to make values positive.
	real_t edge_overflow[4] = {-MIN(0, inner_rect.size.y - corner_radius[CORNER_TOP_LEFT] -
										   corner_radius[CORNER_BOTTOM_LEFT]),
		-MIN(0,
			inner_rect.size.x - corner_radius[CORNER_TOP_LEFT] - corner_radius[CORNER_TOP_RIGHT]),
		-MIN(0, inner_rect.size.y - corner_radius[CORNER_TOP_RIGHT] -
					corner_radius[CORNER_BOTTOM_RIGHT]),
		-MIN(0, inner_rect.size.x - corner_radius[CORNER_BOTTOM_LEFT] -
					corner_radius[CORNER_BOTTOM_RIGHT])};

	// Sums of borders.
	real_t hb_sum = border_left + border_right;
	real_t vb_sum = border_top + border_bottom;

	// Ratio of each side to the sum of itself and opposite side.
	// Since overflow only happens with opposite borders, you only need to get the ratio of each
	// border relative to the sum of involved borders.
	real_t ratios[4] = {// Prevent divide by 0 errors.
		hb_sum > 0 ? (border_left / hb_sum) : 0, vb_sum > 0 ? (border_top / vb_sum) : 0,
		hb_sum > 0 ? (border_right / hb_sum) : 0, vb_sum > 0 ? (border_bottom / vb_sum) : 0};

	// Raw amount each corner should shrink.
	Point2 corner_reduction[4] = {
		Point2(edge_overflow[SIDE_TOP] * ratios[SIDE_LEFT],
			edge_overflow[SIDE_LEFT] * ratios[SIDE_TOP]),
		Point2(edge_overflow[SIDE_TOP] * ratios[SIDE_RIGHT],
			edge_overflow[SIDE_RIGHT] * ratios[SIDE_TOP]),
		Point2(edge_overflow[SIDE_BOTTOM] * ratios[SIDE_RIGHT],
			edge_overflow[SIDE_RIGHT] * ratios[SIDE_BOTTOM]),
		Point2(edge_overflow[SIDE_BOTTOM] * ratios[SIDE_LEFT],
			edge_overflow[SIDE_LEFT] * ratios[SIDE_BOTTOM]),
	};

	// Corner Radii as Point2s.
	Point2 pcr[4] = {
		Point2(corner_radius[0], corner_radius[0]),
		Point2(corner_radius[1], corner_radius[1]),
		Point2(corner_radius[2], corner_radius[2]),
		Point2(corner_radius[3], corner_radius[3]),
	};

	// If corner radii are too small, they won't shrink the full amount.
	// Adjacent corners will have to shrink the leftovers if they can.
	// Minf(0) is to ignore non-leftovers, and negating is to make values positive.
	Point2 leftovers[4] = {
		-((pcr[0] - corner_reduction[0]).minf(0)),
		-((pcr[1] - corner_reduction[1]).minf(0)),
		-((pcr[2] - corner_reduction[2]).minf(0)),
		-((pcr[3] - corner_reduction[3]).minf(0)),
	};

	// New shrunken radii after distributing the leftovers.
	Point2 distributed[4] = {
		((pcr[0] - corner_reduction[0] - leftovers[3] - leftovers[1]).maxf(0)),
		((pcr[1] - corner_reduction[1] - leftovers[0] - leftovers[2]).maxf(0)),
		((pcr[2] - corner_reduction[2] - leftovers[1] - leftovers[3]).maxf(0)),
		((pcr[3] - corner_reduction[3] - leftovers[2] - leftovers[0]).maxf(0)),
	};

	// How much the curve should scale to achieve the shrunken radii.
	for (int i = 0; i < 4; i++) {
		// Unshrinkable is how much is still left over, even after distributing leftovers.
		// Exclude it from the final scale.
		Point2 unshrinkable =
			(leftovers[(i + 1) % 4] + leftovers[(i + 4 - 1) % 4] - distributed[i]).maxf(0);
		inner_scale[i] = distributed[i] / (pcr[i] - unshrinkable).maxf(FLT_EPSILON);
	}
}

static inline void draw_rounded_rectangle(Vector<Vector2>& verts, Vector<int>& indices,
	Vector<Color>& colors, const Rect2& style_rect, const real_t corner_radius[4],
	const Rect2& ring_rect, const Rect2& inner_rect, const Color& inner_color,
	const Color& outer_color, const int corner_detail, const Vector2& skew, bool is_filled = false)
{
	int vert_offset = verts.size();
	int adapted_corner_detail = (corner_radius[0] > 0) || (corner_radius[1] > 0) ||
										(corner_radius[2] > 0) || (corner_radius[3] > 0)
									? corner_detail
									: 1;

	bool draw_border = !is_filled;

	real_t ring_corner_radius[4];
	set_inner_corner_radius(style_rect, ring_rect, corner_radius, ring_corner_radius);

	Point2 ring_scale[4];
	set_corner_scale(style_rect, ring_rect, ring_corner_radius, ring_scale);

	// Corner radius center points.
	Vector<Point2> outer_points = {
		ring_rect.position +
			Vector2(ring_corner_radius[0], ring_corner_radius[0]) * ring_scale[0], // tl
		Point2(ring_rect.position.x + ring_rect.size.x - ring_corner_radius[1] * ring_scale[1].x,
			ring_rect.position.y + ring_corner_radius[1] * ring_scale[1].y), // tr
		ring_rect.position + ring_rect.size -
			Vector2(ring_corner_radius[2], ring_corner_radius[2]) * ring_scale[2], // br
		Point2(ring_rect.position.x + ring_corner_radius[3] * ring_scale[3].x,
			ring_rect.position.y + ring_rect.size.y - ring_corner_radius[3] * ring_scale[3].y) // bl
	};

	real_t inner_corner_radius[4];
	set_inner_corner_radius(style_rect, inner_rect, corner_radius, inner_corner_radius);

	Point2 inner_scale[4];
	set_corner_scale(style_rect, inner_rect, inner_corner_radius, inner_scale);

	Vector<Point2> inner_points = {
		inner_rect.position +
			Vector2(inner_corner_radius[0], inner_corner_radius[0]) * inner_scale[0], // tl
		Point2(
			inner_rect.position.x + inner_rect.size.x - inner_corner_radius[1] * inner_scale[1].x,
			inner_rect.position.y + inner_corner_radius[1] * inner_scale[1].y), // tr
		inner_rect.position + inner_rect.size -
			Vector2(inner_corner_radius[2], inner_corner_radius[2]) * inner_scale[2], // br
		Point2(inner_rect.position.x + inner_corner_radius[3] * inner_scale[3].x,
			inner_rect.position.y + inner_rect.size.y -
				inner_corner_radius[3] * inner_scale[3].y) // bl
	};

	// Calculate the vertices.

	// If the center is filled, we do not draw the border and directly use the inner ring as
	// reference. Because all calls to this method either draw a ring or a filled rounded rectangle,
	// but not both.
	const real_t quarter_arc_rad = Math::PI / 2.0;
	const Point2 style_rect_center = style_rect.get_center();

	const int colors_size = colors.size();
	const int verts_size = verts.size();
	const int new_verts_amount = (adapted_corner_detail + 1) * (draw_border ? 8 : 4);

	colors.resize(colors_size + new_verts_amount);
	verts.resize(verts_size + new_verts_amount);
	Color* colors_ptr = colors.ptrw();
	Vector2* verts_ptr = verts.ptrw();

	for (int corner_idx = 0; corner_idx < 4; corner_idx++) {
		for (int detail = 0; detail <= adapted_corner_detail; detail++) {
			int idx_ofs = (adapted_corner_detail + 1) * corner_idx + detail;
			if (draw_border) {
				idx_ofs *= 2;
			}

			const real_t pt_angle =
				(corner_idx + detail / (double)adapted_corner_detail) * quarter_arc_rad + Math::PI;
			const real_t angle_cosine = Math::cos(pt_angle);
			const real_t angle_sine = Math::sin(pt_angle);

			{
				const real_t x =
					inner_corner_radius[corner_idx] * angle_cosine * inner_scale[corner_idx].x +
					inner_points[corner_idx].x;
				const real_t y =
					inner_corner_radius[corner_idx] * angle_sine * inner_scale[corner_idx].y +
					inner_points[corner_idx].y;
				const float x_skew = -skew.x * (y - style_rect_center.y);
				const float y_skew = -skew.y * (x - style_rect_center.x);
				verts_ptr[verts_size + idx_ofs] = Vector2(x + x_skew, y + y_skew);
				colors_ptr[colors_size + idx_ofs] = inner_color;
			}

			if (draw_border) {
				const real_t x =
					ring_corner_radius[corner_idx] * angle_cosine * ring_scale[corner_idx].x +
					outer_points[corner_idx].x;
				const real_t y =
					ring_corner_radius[corner_idx] * angle_sine * ring_scale[corner_idx].y +
					outer_points[corner_idx].y;
				const float x_skew = -skew.x * (y - style_rect_center.y);
				const float y_skew = -skew.y * (x - style_rect_center.x);
				verts_ptr[verts_size + idx_ofs + 1] = Vector2(x + x_skew, y + y_skew);
				colors_ptr[colors_size + idx_ofs + 1] = outer_color;
			}
		}
	}

	int ring_vert_count = verts.size() - vert_offset;

	// Fill the indices and the colors for the border.

	if (draw_border) {
		int indices_size = indices.size();
		indices.resize(indices_size + ring_vert_count * 3);
		int* indices_ptr = indices.ptrw();

		for (int i = 0; i < ring_vert_count; i++) {
			int idx_ofs = indices_size + i * 3;
			indices_ptr[idx_ofs] = vert_offset + i % ring_vert_count;
			indices_ptr[idx_ofs + 1] = vert_offset + (i + 2) % ring_vert_count;
			indices_ptr[idx_ofs + 2] = vert_offset + (i + 1) % ring_vert_count;
		}
	}

	if (is_filled) {
		// Compute the triangles pattern to draw the rounded rectangle.
		// Consists of vertical stripes of two triangles each.

		int stripes_count = ring_vert_count / 2 - 1;
		int last_vert_id = ring_vert_count - 1;

		int indices_size = indices.size();
		indices.resize(indices_size + stripes_count * 6);
		int* indices_ptr = indices.ptrw();

		for (int i = 0; i < stripes_count; i++) {
			int idx_ofs = indices_size + i * 6;
			// Polygon 1.
			indices_ptr[idx_ofs] = vert_offset + i;
			indices_ptr[idx_ofs + 1] = vert_offset + last_vert_id - i - 1;
			indices_ptr[idx_ofs + 2] = vert_offset + i + 1;
			// Polygon 2.
			indices_ptr[idx_ofs + 3] = vert_offset + i;
			indices_ptr[idx_ofs + 4] = vert_offset + last_vert_id - i;
			indices_ptr[idx_ofs + 5] = vert_offset + last_vert_id - i - 1;
		}
	}
}

static inline void adapt_values(int p_index_a, int p_index_b, real_t* adapted_values,
	const real_t* p_values, const real_t p_width, const real_t p_max_a, const real_t p_max_b)
{
	real_t value_a = p_values[p_index_a];
	real_t value_b = p_values[p_index_b];
	real_t factor = MIN(1.0, p_width / (value_a + value_b));
	adapted_values[p_index_a] = MIN(MIN(value_a * factor, p_max_a), adapted_values[p_index_a]);
	adapted_values[p_index_b] = MIN(MIN(value_b * factor, p_max_b), adapted_values[p_index_b]);
}

void StyleBox::_draw_flat(RID p_canvas_item, const Rect2& p_rect) const
{
	bool draw_border = (border_width[0] > 0) || (border_width[1] > 0) || (border_width[2] > 0) ||
					   (border_width[3] > 0);
	bool draw_shadow = (shadow_size > 0);
	if (!draw_border && !draw_center && !draw_shadow) {
		return;
	}

	Rect2 style_rect = p_rect.grow_individual(expand_margin[SIDE_LEFT], expand_margin[SIDE_TOP],
		expand_margin[SIDE_RIGHT], expand_margin[SIDE_BOTTOM]);
	if (Math::is_zero_approx(style_rect.size.width) ||
		Math::is_zero_approx(style_rect.size.height)) {
		return;
	}

	const bool rounded_corners = (corner_radius[0] > 0) || (corner_radius[1] > 0) ||
								 (corner_radius[2] > 0) || (corner_radius[3] > 0);
	// Only enable antialiasing if it is actually needed. This improves performance
	// and maximizes sharpness for non-skewed StyleBoxes with sharp corners.
	const bool aa_on = (rounded_corners || !skew.is_zero_approx()) && anti_aliased;

	const bool blend_on = blend_border && draw_border;

	Color border_color_alpha = Color(border_color.r, border_color.g, border_color.b, 0);
	Color border_color_blend = (draw_center ? bg_color : border_color_alpha);
	Color border_color_inner = blend_on ? border_color_blend : border_color;

	// Adapt borders (prevent weird overlapping/glitchy drawings).
	real_t width = MAX(style_rect.size.width, 0);
	real_t height = MAX(style_rect.size.height, 0);
	real_t adapted_border[4] = {1000000.0, 1000000.0, 1000000.0, 1000000.0};
	adapt_values(SIDE_TOP, SIDE_BOTTOM, adapted_border, border_width, height, height, height);
	adapt_values(SIDE_LEFT, SIDE_RIGHT, adapted_border, border_width, width, width, width);

	// Adapt corners (prevent weird overlapping/glitchy drawings).
	real_t adapted_corner[4] = {1000000.0, 1000000.0, 1000000.0, 1000000.0};
	adapt_values(CORNER_TOP_RIGHT, CORNER_BOTTOM_RIGHT, adapted_corner, corner_radius, height,
		height - adapted_border[SIDE_BOTTOM], height - adapted_border[SIDE_TOP]);
	adapt_values(CORNER_TOP_LEFT, CORNER_BOTTOM_LEFT, adapted_corner, corner_radius, height,
		height - adapted_border[SIDE_BOTTOM], height - adapted_border[SIDE_TOP]);
	adapt_values(CORNER_TOP_LEFT, CORNER_TOP_RIGHT, adapted_corner, corner_radius, width,
		width - adapted_border[SIDE_RIGHT], width - adapted_border[SIDE_LEFT]);
	adapt_values(CORNER_BOTTOM_LEFT, CORNER_BOTTOM_RIGHT, adapted_corner, corner_radius, width,
		width - adapted_border[SIDE_RIGHT], width - adapted_border[SIDE_LEFT]);

	Rect2 infill_rect = style_rect.grow_individual(-adapted_border[SIDE_LEFT],
		-adapted_border[SIDE_TOP], -adapted_border[SIDE_RIGHT], -adapted_border[SIDE_BOTTOM]);

	Rect2 border_style_rect = style_rect;

	real_t aa_size_scaled = 1.0f;
	if (aa_on) {
		real_t scale_factor = TextServer::get_current_drawn_item_oversampling();
		if (scale_factor == 0.0) {
			scale_factor = 1.0;
		}

		// Adjust AA feather size to account for the 2D scale factor, so that
		// antialiasing doesn't become blurry at viewport resolutions higher
		// than the default when using the `canvas_items` stretch mode
		// (or when using `oversampling` values different than `1.0`).
		aa_size_scaled = aa_size / scale_factor;
	}

	if (aa_on) {
		for (int i = 0; i < 4; i++) {
			if (border_width[i] > 0) {
				border_style_rect = border_style_rect.grow_side((Side)i, -aa_size_scaled);
			}
		}
	}

	Vector<Point2> verts;
	Vector<int> indices;
	Vector<Color> colors;
	Vector<Point2> uvs;

	// Create shadow.
	if (draw_shadow) {
		Rect2 shadow_inner_rect = style_rect;
		shadow_inner_rect.position += shadow_offset;

		Rect2 shadow_rect = style_rect.grow(shadow_size);
		shadow_rect.position += shadow_offset;

		Color shadow_color_transparent = Color(shadow_color.r, shadow_color.g, shadow_color.b, 0);

		draw_rounded_rectangle(verts, indices, colors, shadow_inner_rect, adapted_corner,
			shadow_rect, shadow_inner_rect, shadow_color, shadow_color_transparent, corner_detail,
			skew);

		if (draw_center) {
			draw_rounded_rectangle(verts, indices, colors, shadow_inner_rect, adapted_corner,
				shadow_inner_rect, shadow_inner_rect, shadow_color, shadow_color, corner_detail,
				skew, true);
		}
	}

	// Create border (no AA).
	if (draw_border && !aa_on) {
		draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
			border_style_rect, infill_rect, border_color_inner, border_color, corner_detail, skew);
	}

	// Create infill (no AA).
	if (draw_center && (!aa_on || blend_on)) {
		draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
			infill_rect, infill_rect, bg_color, bg_color, corner_detail, skew, true);
	}

	if (aa_on) {
		real_t aa_border_width[4];
		real_t aa_border_width_half[4];
		real_t aa_fill_width[4];
		real_t aa_fill_width_half[4];

		if (draw_border) {
			for (int i = 0; i < 4; i++) {
				if (border_width[i] > 0) {
					aa_border_width[i] = aa_size_scaled;
					aa_border_width_half[i] = aa_size_scaled * 0.5;
					aa_fill_width[i] = 0;
					aa_fill_width_half[i] = 0;
				}
				else {
					aa_border_width[i] = 0;
					aa_border_width_half[i] = 0;
					aa_fill_width[i] = aa_size_scaled;
					aa_fill_width_half[i] = aa_size_scaled * 0.5;
				}
			}
		}
		else {
			for (int i = 0; i < 4; i++) {
				aa_border_width[i] = 0;
				aa_border_width_half[i] = 0;
				aa_fill_width[i] = aa_size_scaled;
				aa_fill_width_half[i] = aa_size_scaled * 0.5;
			}
		}

		if (draw_center) {
			// Infill rect, transparent side of antialiasing gradient (base infill rect enlarged by
			// AA size)
			Rect2 infill_rect_aa_transparent = infill_rect.grow_individual(
				aa_fill_width_half[SIDE_LEFT], aa_fill_width_half[SIDE_TOP],
				aa_fill_width_half[SIDE_RIGHT], aa_fill_width_half[SIDE_BOTTOM]);
			// Infill rect, colored side of antialiasing gradient (base infill rect shrunk by AA
			// size)
			Rect2 infill_rect_aa_colored = infill_rect_aa_transparent.grow_individual(
				-aa_fill_width[SIDE_LEFT], -aa_fill_width[SIDE_TOP], -aa_fill_width[SIDE_RIGHT],
				-aa_fill_width[SIDE_BOTTOM]);
			if (!blend_on) {
				// Create center fill, not antialiased yet
				draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
					infill_rect_aa_colored, infill_rect_aa_colored, bg_color, bg_color,
					corner_detail, skew, true);
			}
			if (!blend_on || !draw_border) {
				Color alpha_bg = Color(bg_color.r, bg_color.g, bg_color.b, 0);
				// Add antialiasing on the center fill
				draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
					infill_rect_aa_transparent, infill_rect_aa_colored, bg_color, alpha_bg,
					corner_detail, skew);
			}
		}

		if (draw_border) {
			// Inner border rect, fully colored side of antialiasing gradient (base inner rect
			// enlarged by AA size)
			Rect2 inner_rect_aa_colored = infill_rect.grow_individual(
				aa_border_width_half[SIDE_LEFT], aa_border_width_half[SIDE_TOP],
				aa_border_width_half[SIDE_RIGHT], aa_border_width_half[SIDE_BOTTOM]);
			// Inner border rect, transparent side of antialiasing gradient (base inner rect shrunk
			// by AA size)
			Rect2 inner_rect_aa_transparent = inner_rect_aa_colored.grow_individual(
				-aa_border_width[SIDE_LEFT], -aa_border_width[SIDE_TOP],
				-aa_border_width[SIDE_RIGHT], -aa_border_width[SIDE_BOTTOM]);
			// Outer border rect, transparent side of antialiasing gradient (base outer rect
			// enlarged by AA size)
			Rect2 outer_rect_aa_transparent = style_rect.grow_individual(
				aa_border_width_half[SIDE_LEFT], aa_border_width_half[SIDE_TOP],
				aa_border_width_half[SIDE_RIGHT], aa_border_width_half[SIDE_BOTTOM]);
			// Outer border rect, colored side of antialiasing gradient (base outer rect shrunk by
			// AA size)
			Rect2 outer_rect_aa_colored = border_style_rect.grow_individual(
				aa_border_width_half[SIDE_LEFT], aa_border_width_half[SIDE_TOP],
				aa_border_width_half[SIDE_RIGHT], aa_border_width_half[SIDE_BOTTOM]);

			// Create border ring, not antialiased yet
			draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
				outer_rect_aa_colored, ((blend_on) ? infill_rect : inner_rect_aa_colored),
				border_color_inner, border_color, corner_detail, skew);
			if (!blend_on) {
				// Add antialiasing on the ring inner border
				draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
					inner_rect_aa_colored, inner_rect_aa_transparent, border_color_blend,
					border_color, corner_detail, skew);
			}
			// Add antialiasing on the ring outer border
			draw_rounded_rectangle(verts, indices, colors, border_style_rect, adapted_corner,
				outer_rect_aa_transparent, outer_rect_aa_colored, border_color, border_color_alpha,
				corner_detail, skew);
		}
	}

	// Compute UV coordinates.
	Rect2 uv_rect = style_rect.grow(aa_on ? aa_size_scaled : 0);
	uvs.resize(verts.size());
	Point2* uvs_ptr = uvs.ptrw();
	for (int i = 0; i < verts.size(); i++) {
		uvs_ptr[i].x = (verts[i].x - uv_rect.position.x) / uv_rect.size.width;
		uvs_ptr[i].y = (verts[i].y - uv_rect.position.y) / uv_rect.size.height;
	}

	// Draw stylebox.
	Renderer::canvas_item_add_triangle_array(p_canvas_item, indices, verts, colors, uvs);
}

// STYLE_TEXTURE properties & drawing.

void StyleBox::set_texture(Ref<Texture2D> p_texture)
{
	if (texture == p_texture) {
		return;
	}
	texture = p_texture;
	emit_changed();
}

Ref<Texture2D> StyleBox::get_texture() const { return texture; }

void StyleBox::set_texture_margin(Side p_side, float p_size)
{
	ERR_FAIL_INDEX((int)p_side, 4);

	texture_margin[p_side] = p_size;
	emit_changed();
}

void StyleBox::set_texture_margin_all(float p_size)
{
	for (int i = 0; i < 4; i++) {
		texture_margin[i] = p_size;
	}
	emit_changed();
}

void StyleBox::set_texture_margin_individual(
	float p_left, float p_top, float p_right, float p_bottom)
{
	texture_margin[SIDE_LEFT] = p_left;
	texture_margin[SIDE_TOP] = p_top;
	texture_margin[SIDE_RIGHT] = p_right;
	texture_margin[SIDE_BOTTOM] = p_bottom;
	emit_changed();
}

float StyleBox::get_texture_margin(Side p_side) const
{
	ERR_FAIL_INDEX_V((int)p_side, 4, 0.0);

	return texture_margin[p_side];
}

void StyleBox::set_region_rect(const Rect2& p_region_rect)
{
	if (region_rect == p_region_rect) {
		return;
	}

	region_rect = p_region_rect;
	emit_changed();
}

Rect2 StyleBox::get_region_rect() const { return region_rect; }

void StyleBox::set_h_axis_stretch_mode(AxisStretchMode p_mode)
{
	ERR_FAIL_INDEX((int)p_mode, 3);
	axis_h = p_mode;
	emit_changed();
}

StyleBox::AxisStretchMode StyleBox::get_h_axis_stretch_mode() const { return axis_h; }

void StyleBox::set_v_axis_stretch_mode(AxisStretchMode p_mode)
{
	ERR_FAIL_INDEX((int)p_mode, 3);
	axis_v = p_mode;
	emit_changed();
}

StyleBox::AxisStretchMode StyleBox::get_v_axis_stretch_mode() const { return axis_v; }

void StyleBox::set_modulate(const Color& p_modulate)
{
	if (modulate == p_modulate) {
		return;
	}
	modulate = p_modulate;
	emit_changed();
}

Color StyleBox::get_modulate() const { return modulate; }

void StyleBox::_draw_texture(RID p_canvas_item, const Rect2& p_rect) const
{
	if (texture.is_null()) {
		return;
	}

	Rect2 rect = p_rect;
	Rect2 src_rect = region_rect;

	texture->get_rect_region(rect, src_rect, rect, src_rect);

	rect.position.x -= expand_margin[SIDE_LEFT];
	rect.position.y -= expand_margin[SIDE_TOP];
	rect.size.x += expand_margin[SIDE_LEFT] + expand_margin[SIDE_RIGHT];
	rect.size.y += expand_margin[SIDE_TOP] + expand_margin[SIDE_BOTTOM];

	Vector2 start_offset = Vector2(texture_margin[SIDE_LEFT], texture_margin[SIDE_TOP]);
	Vector2 end_offset = Vector2(texture_margin[SIDE_RIGHT], texture_margin[SIDE_BOTTOM]);

	Renderer::canvas_item_add_nine_patch(p_canvas_item, rect, src_rect,
		texture->get_scaled_rid(), start_offset, end_offset, RSE::NinePatchAxisMode(axis_h),
		RSE::NinePatchAxisMode(axis_v), draw_center, modulate);
}

// STYLE_LINE properties & drawing.

void StyleBox::set_color(const Color& p_color)
{
	color = p_color;
	emit_changed();
}

Color StyleBox::get_color() const { return color; }

void StyleBox::set_thickness(int p_thickness)
{
	thickness = p_thickness;
	emit_changed();
}

int StyleBox::get_thickness() const { return thickness; }

void StyleBox::set_vertical(bool p_vertical)
{
	vertical = p_vertical;
	emit_changed();
}

bool StyleBox::is_vertical() const { return vertical; }

void StyleBox::set_grow_end(float p_grow_end)
{
	grow_end = p_grow_end;
	emit_changed();
}

float StyleBox::get_grow_end() const { return grow_end; }

void StyleBox::set_grow_begin(float p_grow_begin)
{
	grow_begin = p_grow_begin;
	emit_changed();
}

float StyleBox::get_grow_begin() const { return grow_begin; }

void StyleBox::_draw_line(RID p_canvas_item, const Rect2& p_rect) const
{
	Rect2i r = p_rect;

	if (vertical) {
		r.position.y -= grow_begin;
		r.size.y += (grow_begin + grow_end);
		r.size.x = thickness;
	}
	else {
		r.position.x -= grow_begin;
		r.size.x += (grow_begin + grow_end);
		r.size.y = thickness;
	}

	Renderer::canvas_item_add_rect(p_canvas_item, r, color);
}

// --- navigation_mesh.cpp ---

#include "servers/display/display_server.h"

NavigationMesh::NavigationMesh() :
		cell_size(NavigationDefaults3D::NAV_MESH_CELL_SIZE),
		cell_height(NavigationDefaults3D::NAV_MESH_CELL_HEIGHT) {
}

void NavigationMesh::set_sample_partition_type(SamplePartitionType p_value)
{
	ERR_FAIL_INDEX(p_value, SAMPLE_PARTITION_MAX);
	partition_type = p_value;
}

NavigationMesh::SamplePartitionType NavigationMesh::get_sample_partition_type() const
{
	return partition_type;
}

NavigationMesh::ParsedGeometryType NavigationMesh::get_parsed_geometry_type() const
{
	return parsed_geometry_type;
}

void NavigationMesh::set_collision_mask(uint32_t p_mask) { collision_mask = p_mask; }

uint32_t NavigationMesh::get_collision_mask() const { return collision_mask; }

void NavigationMesh::set_collision_mask_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t mask = get_collision_mask();
	if (p_value) {
		mask |= 1 << (p_layer_number - 1);
	}
	else {
		mask &= ~(1 << (p_layer_number - 1));
	}
	set_collision_mask(mask);
}

bool NavigationMesh::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

NavigationMesh::SourceGeometryMode NavigationMesh::get_source_geometry_mode() const
{
	return source_geometry_mode;
}

void NavigationMesh::set_source_group_name(const String& p_group_name)
{
	source_group_name = p_group_name;
}

String NavigationMesh::get_source_group_name() const { return source_group_name; }

void NavigationMesh::set_cell_size(float p_value)
{
	ERR_FAIL_COND(p_value <= 0);
	cell_size = p_value;
}

float NavigationMesh::get_cell_size() const { return cell_size; }

void NavigationMesh::set_cell_height(float p_value)
{
	ERR_FAIL_COND(p_value <= 0);
	cell_height = p_value;
}

float NavigationMesh::get_cell_height() const { return cell_height; }

void NavigationMesh::set_border_size(float p_value)
{
	ERR_FAIL_COND(p_value < 0);
	border_size = p_value;
}

float NavigationMesh::get_border_size() const { return border_size; }

void NavigationMesh::set_agent_height(float p_value)
{
	ERR_FAIL_COND(p_value < 0);
	agent_height = p_value;
}

float NavigationMesh::get_agent_height() const { return agent_height; }

void NavigationMesh::set_agent_radius(float p_value)
{
	ERR_FAIL_COND(p_value < 0);
	agent_radius = p_value;
}

float NavigationMesh::get_agent_radius() { return agent_radius; }

void NavigationMesh::set_agent_max_climb(float p_value)
{
	ERR_FAIL_COND(p_value < 0);
	agent_max_climb = p_value;
}

float NavigationMesh::get_agent_max_climb() const { return agent_max_climb; }

void NavigationMesh::set_agent_max_slope(float p_value)
{
	ERR_FAIL_COND(p_value < 0 || p_value > 90);
	agent_max_slope = p_value;
}

float NavigationMesh::get_agent_max_slope() const { return agent_max_slope; }

void NavigationMesh::set_region_min_size(float p_value)
{
	ERR_FAIL_COND(p_value < 0);
	region_min_size = p_value;
}

float NavigationMesh::get_region_min_size() const { return region_min_size; }

void NavigationMesh::set_region_merge_size(float p_value)
{
	ERR_FAIL_COND(p_value < 0);
	region_merge_size = p_value;
}

float NavigationMesh::get_region_merge_size() const { return region_merge_size; }

void NavigationMesh::set_edge_max_length(float p_value)
{
	ERR_FAIL_COND(p_value < 0);
	edge_max_length = p_value;
}

float NavigationMesh::get_edge_max_length() const { return edge_max_length; }

void NavigationMesh::set_edge_max_error(float p_value)
{
	ERR_FAIL_COND(p_value < 0);
	edge_max_error = p_value;
}

float NavigationMesh::get_edge_max_error() const { return edge_max_error; }

void NavigationMesh::set_vertices_per_polygon(float p_value)
{
	ERR_FAIL_COND(p_value < 3);
	vertices_per_polygon = p_value;
}

float NavigationMesh::get_vertices_per_polygon() const { return vertices_per_polygon; }

void NavigationMesh::set_detail_sample_distance(float p_value)
{
	ERR_FAIL_COND(p_value < 0.1);
	detail_sample_distance = p_value;
}

float NavigationMesh::get_detail_sample_distance() const { return detail_sample_distance; }

void NavigationMesh::set_detail_sample_max_error(float p_value)
{
	ERR_FAIL_COND(p_value < 0);
	detail_sample_max_error = p_value;
}

float NavigationMesh::get_detail_sample_max_error() const { return detail_sample_max_error; }

void NavigationMesh::set_filter_low_hanging_obstacles(bool p_value)
{
	filter_low_hanging_obstacles = p_value;
}

bool NavigationMesh::get_filter_low_hanging_obstacles() const
{
	return filter_low_hanging_obstacles;
}

void NavigationMesh::set_filter_ledge_spans(bool p_value) { filter_ledge_spans = p_value; }

bool NavigationMesh::get_filter_ledge_spans() const { return filter_ledge_spans; }

void NavigationMesh::set_filter_walkable_low_height_spans(bool p_value)
{
	filter_walkable_low_height_spans = p_value;
}

bool NavigationMesh::get_filter_walkable_low_height_spans() const
{
	return filter_walkable_low_height_spans;
}

void NavigationMesh::set_filter_baking_aabb(const AABB& p_aabb)
{
	filter_baking_aabb = p_aabb;
	emit_changed();
}

AABB NavigationMesh::get_filter_baking_aabb() const { return filter_baking_aabb; }

void NavigationMesh::set_filter_baking_aabb_offset(const Vector3& p_aabb_offset)
{
	filter_baking_aabb_offset = p_aabb_offset;
	emit_changed();
}

Vector3 NavigationMesh::get_filter_baking_aabb_offset() const { return filter_baking_aabb_offset; }

Vector<Vector3> NavigationMesh::get_vertices() const
{
	RWLockRead read_lock(rwlock);
	return vertices;
}

Vector<Vector<int>> NavigationMesh::get_polygons() const
{
	RWLockRead read_lock(rwlock);
	return polygons;
}

int NavigationMesh::get_polygon_count() const
{
	RWLockRead read_lock(rwlock);
	return polygons.size();
}

Vector<int> NavigationMesh::get_polygon(int p_idx)
{
	RWLockRead read_lock(rwlock);
	ERR_FAIL_INDEX_V(p_idx, polygons.size(), Vector<int>());
	return polygons[p_idx];
}

void NavigationMesh::clear_polygons()
{
	RWLockWrite write_lock(rwlock);
	polygons.clear();
}

void NavigationMesh::clear()
{
	RWLockWrite write_lock(rwlock);
	polygons.clear();
	vertices.clear();
}

void NavigationMesh::set_data(
	const Vector<Vector3>& p_vertices, const Vector<Vector<int>>& p_polygons)
{
	RWLockWrite write_lock(rwlock);
	vertices = p_vertices;
	polygons = p_polygons;
}

void NavigationMesh::get_data(Vector<Vector3>& r_vertices, Vector<Vector<int>>& r_polygons)
{
	RWLockRead read_lock(rwlock);
	r_vertices = vertices;
	r_polygons = polygons;
}

void NavigationMesh::set_vertices(const Vector<Vector3>& p_vertices) {}

/* ========================================================================== */
/*             Voltaire Rapid-Prototyping Lua Scripting Layer                 */
/*   Dynamically loaded at runtime in Editor / Debug builds so shipped        */
/*   production release builds carry zero Lua runtime dependency or bloat.    */
/* ========================================================================== */

#if (defined(TOOLS_ENABLED) || defined(DEBUG_ENABLED)) && !defined(WEB_ENABLED)
#if defined(WINDOWS_ENABLED) || defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(UNIX_ENABLED) || defined(__linux__) || defined(__APPLE__) || defined(__FreeBSD__) || defined(__OpenBSD__) || defined(__NetBSD__)
#include <dlfcn.h>
#define VOLTAIRE_LUA_POSIX_DL 1
#endif
#endif

namespace LuaScripting
{

static LogCallback s_log_callback = nullptr;

void set_log_callback(LogCallback p_cb)
{
	s_log_callback = p_cb;
}

#if (defined(TOOLS_ENABLED) || defined(DEBUG_ENABLED)) && (defined(VOLTAIRE_LUA_POSIX_DL) || defined(WINDOWS_ENABLED) || defined(_WIN32))

using LuaStatePtr = void*;
using LuaCFunction = int (*)(void*);

// Lua C API type tags (identical across Lua 5.1, 5.2, 5.3, 5.4, and LuaJIT)
constexpr int VLUA_OK = 0;
constexpr int VLUA_TNIL = 0;
constexpr int VLUA_TBOOLEAN = 1;
constexpr int VLUA_TNUMBER = 3;
constexpr int VLUA_TSTRING = 4;
constexpr int VLUA_TTABLE = 5;
constexpr int VLUA_TFUNCTION = 6;
constexpr int VLUA_TUSERDATA = 7;

static void* s_lua_lib_handle = nullptr;
static bool s_lua_load_attempted = false;
static bool s_lua_api_ready = false;
static String s_lua_lib_name;
static int s_lua_abi_gen = 54; // 54 = Lua 5.4, 52 = Lua 5.2/5.3, 51 = Lua 5.1/LuaJIT
static int s_lua_registry_idx = -1001000;
static int s_lua_globals_idx = -10002;

// Dynamically bound Lua C API function pointers
static LuaStatePtr (*fn_luaL_newstate)() = nullptr;
static void (*fn_luaL_openlibs)(LuaStatePtr) = nullptr;
static void (*fn_lua_close)(LuaStatePtr) = nullptr;
static int (*fn_lua_gettop)(LuaStatePtr) = nullptr;
static void (*fn_lua_settop)(LuaStatePtr, int) = nullptr;
static void (*fn_lua_pushvalue)(LuaStatePtr, int) = nullptr;
static int (*fn_lua_type)(LuaStatePtr, int) = nullptr;
static int (*fn_lua_rawequal)(LuaStatePtr, int, int) = nullptr;
static void (*fn_lua_pushnil)(LuaStatePtr) = nullptr;
static void (*fn_lua_pushnumber)(LuaStatePtr, double) = nullptr;
static void (*fn_lua_pushboolean)(LuaStatePtr, int) = nullptr;
static void (*fn_lua_pushlstring)(LuaStatePtr, const char*, size_t) = nullptr;
static void (*fn_lua_pushstring)(LuaStatePtr, const char*) = nullptr;
static void (*fn_lua_pushcclosure)(LuaStatePtr, LuaCFunction, int) = nullptr;
static const char* (*fn_lua_tolstring)(LuaStatePtr, int, size_t*) = nullptr;
static int (*fn_lua_toboolean)(LuaStatePtr, int) = nullptr;
static double (*fn_lua_tonumberx)(LuaStatePtr, int, int*) = nullptr;
static double (*fn_lua_tonumber51)(LuaStatePtr, int) = nullptr;
static void (*fn_lua_createtable)(LuaStatePtr, int, int) = nullptr;
static void (*fn_lua_getfield)(LuaStatePtr, int, const char*) = nullptr;
static void (*fn_lua_setfield)(LuaStatePtr, int, const char*) = nullptr;
static void (*fn_lua_rawgeti)(LuaStatePtr, int, int64_t) = nullptr;
static void (*fn_lua_rawseti)(LuaStatePtr, int, int64_t) = nullptr;
static void (*fn_lua_getglobal)(LuaStatePtr, const char*) = nullptr;
static void (*fn_lua_setglobal)(LuaStatePtr, const char*) = nullptr;
static int (*fn_lua_setmetatable)(LuaStatePtr, int) = nullptr;
static int (*fn_lua_getmetatable)(LuaStatePtr, int) = nullptr;
static void* (*fn_lua_touserdata)(LuaStatePtr, int) = nullptr;
static void* (*fn_lua_newuserdatauv)(LuaStatePtr, size_t, int) = nullptr;
static void* (*fn_lua_newuserdata51)(LuaStatePtr, size_t) = nullptr;
static int (*fn_luaL_newmetatable)(LuaStatePtr, const char*) = nullptr;
static int (*fn_luaL_ref)(LuaStatePtr, int) = nullptr;
static void (*fn_luaL_unref)(LuaStatePtr, int, int) = nullptr;
static int (*fn_luaL_loadbufferx)(LuaStatePtr, const char*, size_t, const char*, const char*) = nullptr;
static int (*fn_luaL_loadbuffer51)(LuaStatePtr, const char*, size_t, const char*) = nullptr;
static int (*fn_lua_pcallk)(LuaStatePtr, int, int, int, intptr_t, void*) = nullptr;
static int (*fn_lua_pcall51)(LuaStatePtr, int, int, int) = nullptr;
static void (*fn_luaL_traceback)(LuaStatePtr, LuaStatePtr, const char*, int) = nullptr;

// Active VM & scene state
static LuaStatePtr s_vm = nullptr;
static String s_active_project_dir;
static String s_active_entry_script;
static bool s_project_script_loaded = false;
static double s_elapsed_time = 0.0;

// Crash-proof monotonic uint64_t handle <-> Node* mapping
static uint64_t s_next_node_handle = 1;
static HashMap<Node*, uint64_t> s_ptr_to_handle;
static HashMap<uint64_t, Node*> s_handle_to_ptr;
static LocalVector<uint64_t> s_project_spawned_handles;
static uint64_t s_overlay_node_handle = 0;

// Per-node script instance state: (lua_registry_ref, (initialized, script_path))
using NodeInstanceEntry = Pair<int, Pair<bool, String>>;
static HashMap<uint64_t, NodeInstanceEntry> s_node_instances;

// Edge-triggered key state tracking for voltaire.key_just_pressed(...)
static HashSet<int> s_prev_keys_down;
static HashSet<int> s_curr_keys_down;

static void _lua_emit_log(const String& p_msg)
{
	__print_line(p_msg);
	if (s_log_callback) {
		s_log_callback(p_msg);
	}
}

static void* _raw_dl_open(const char* p_name)
{
#if defined(VOLTAIRE_LUA_POSIX_DL)
	return dlopen(p_name, RTLD_NOW | RTLD_LOCAL);
#elif defined(WINDOWS_ENABLED) || defined(_WIN32)
	return reinterpret_cast<void*>(LoadLibraryA(p_name));
#else
	(void)p_name;
	return nullptr;
#endif
}

static void* _raw_dl_sym(void* p_lib, const char* p_sym)
{
#if defined(VOLTAIRE_LUA_POSIX_DL)
	return dlsym(p_lib, p_sym);
#elif defined(WINDOWS_ENABLED) || defined(_WIN32)
	return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(p_lib), p_sym));
#else
	(void)p_lib;
	(void)p_sym;
	return nullptr;
#endif
}

static void _raw_dl_close(void* p_lib)
{
	if (!p_lib) {
		return;
	}
#if defined(VOLTAIRE_LUA_POSIX_DL)
	dlclose(p_lib);
#elif defined(WINDOWS_ENABLED) || defined(_WIN32)
	FreeLibrary(reinterpret_cast<HMODULE>(p_lib));
#endif
}

template <typename T>
static bool _bind_sym(void* p_lib, const char* p_name, T& r_out)
{
	void* s = _raw_dl_sym(p_lib, p_name);
	r_out = reinterpret_cast<T>(s);
	return s != nullptr;
}

static bool _try_bind_lua_library(void* p_lib)
{
	if (!p_lib) {
		return false;
	}
	if (!_bind_sym(p_lib, "luaL_newstate", fn_luaL_newstate) ||
		!_bind_sym(p_lib, "luaL_openlibs", fn_luaL_openlibs) ||
		!_bind_sym(p_lib, "lua_close", fn_lua_close) ||
		!_bind_sym(p_lib, "lua_gettop", fn_lua_gettop) ||
		!_bind_sym(p_lib, "lua_settop", fn_lua_settop) ||
		!_bind_sym(p_lib, "lua_pushvalue", fn_lua_pushvalue) ||
		!_bind_sym(p_lib, "lua_type", fn_lua_type) ||
		!_bind_sym(p_lib, "lua_rawequal", fn_lua_rawequal) ||
		!_bind_sym(p_lib, "lua_pushnil", fn_lua_pushnil) ||
		!_bind_sym(p_lib, "lua_pushnumber", fn_lua_pushnumber) ||
		!_bind_sym(p_lib, "lua_pushboolean", fn_lua_pushboolean) ||
		!_bind_sym(p_lib, "lua_pushlstring", fn_lua_pushlstring) ||
		!_bind_sym(p_lib, "lua_pushstring", fn_lua_pushstring) ||
		!_bind_sym(p_lib, "lua_pushcclosure", fn_lua_pushcclosure) ||
		!_bind_sym(p_lib, "lua_tolstring", fn_lua_tolstring) ||
		!_bind_sym(p_lib, "lua_toboolean", fn_lua_toboolean) ||
		!_bind_sym(p_lib, "lua_createtable", fn_lua_createtable) ||
		!_bind_sym(p_lib, "lua_getfield", fn_lua_getfield) ||
		!_bind_sym(p_lib, "lua_setfield", fn_lua_setfield) ||
		!_bind_sym(p_lib, "lua_rawgeti", fn_lua_rawgeti) ||
		!_bind_sym(p_lib, "lua_rawseti", fn_lua_rawseti) ||
		!_bind_sym(p_lib, "lua_setmetatable", fn_lua_setmetatable) ||
		!_bind_sym(p_lib, "lua_getmetatable", fn_lua_getmetatable) ||
		!_bind_sym(p_lib, "lua_touserdata", fn_lua_touserdata) ||
		!_bind_sym(p_lib, "luaL_newmetatable", fn_luaL_newmetatable) ||
		!_bind_sym(p_lib, "luaL_ref", fn_luaL_ref) ||
		!_bind_sym(p_lib, "luaL_unref", fn_luaL_unref)) {
		return false;
	}

	_bind_sym(p_lib, "lua_tonumberx", fn_lua_tonumberx);
	_bind_sym(p_lib, "lua_tonumber", fn_lua_tonumber51);
	_bind_sym(p_lib, "lua_getglobal", fn_lua_getglobal);
	_bind_sym(p_lib, "lua_setglobal", fn_lua_setglobal);
	_bind_sym(p_lib, "lua_newuserdatauv", fn_lua_newuserdatauv);
	_bind_sym(p_lib, "lua_newuserdata", fn_lua_newuserdata51);
	_bind_sym(p_lib, "luaL_loadbufferx", fn_luaL_loadbufferx);
	_bind_sym(p_lib, "luaL_loadbuffer", fn_luaL_loadbuffer51);
	_bind_sym(p_lib, "lua_pcallk", fn_lua_pcallk);
	_bind_sym(p_lib, "lua_pcall", fn_lua_pcall51);
	_bind_sym(p_lib, "luaL_traceback", fn_luaL_traceback);

	if (!fn_lua_tonumberx && !fn_lua_tonumber51) {
		return false;
	}
	if (!fn_luaL_loadbufferx && !fn_luaL_loadbuffer51) {
		return false;
	}
	if (!fn_lua_pcallk && !fn_lua_pcall51) {
		return false;
	}
	if (!fn_lua_newuserdatauv && !fn_lua_newuserdata51) {
		return false;
	}

	if (fn_lua_newuserdatauv) {
		s_lua_abi_gen = 54;
		s_lua_registry_idx = -1001000;
	} else if (fn_lua_pcallk) {
		s_lua_abi_gen = 52;
		s_lua_registry_idx = -1001000;
	} else {
		s_lua_abi_gen = 51;
		s_lua_registry_idx = -10000;
		s_lua_globals_idx = -10002;
	}
	return true;
}

static bool _ensure_lua_library_loaded()
{
	if (s_lua_api_ready) {
		return true;
	}
	if (s_lua_load_attempted) {
		return false;
	}
	s_lua_load_attempted = true;

	Vector<String> candidates;
	String env_override = OS::get_environment("VOLTAIRE_LUA_LIB").strip_edges();
	if (!env_override.is_empty()) {
		candidates.push_back(env_override);
	}

	String exe_dir = OS::get_executable_path().get_base_dir();
#if defined(WINDOWS_ENABLED) || defined(_WIN32)
	static const char* const k_names[] = {
		"lua54.dll", "liblua54.dll", "lua5.4.dll",
		"lua53.dll", "liblua53.dll", "lua51.dll", "luajit.dll", "lua.dll"
	};
#elif defined(__APPLE__)
	static const char* const k_names[] = {
		"liblua.5.4.dylib", "liblua5.4.dylib", "/opt/homebrew/lib/liblua.dylib",
		"/usr/local/lib/liblua.dylib", "liblua.5.3.dylib",
		"libluajit-5.1.2.dylib", "libluajit-5.1.dylib", "liblua.dylib"
	};
#else
	static const char* const k_names[] = {
		"liblua5.4.so.0", "liblua5.4.so", "liblua-5.4.so", "liblua.so.5.4",
		"liblua5.3.so.0", "liblua5.3.so", "liblua-5.3.so", "liblua.so.5.3",
		"liblua5.2.so.0", "liblua5.2.so",
		"libluajit-5.1.so.2", "libluajit-5.1.so",
		"liblua5.1.so.0", "liblua5.1.so", "liblua.so"
	};
#endif

	for (size_t i = 0; i < sizeof(k_names) / sizeof(k_names[0]); i++) {
		if (!exe_dir.is_empty() && k_names[i][0] != '/') {
			String bundled = exe_dir.path_join(k_names[i]);
			if (FileAccess::exists(bundled)) {
				candidates.push_back(bundled);
			}
		}
		candidates.push_back(String::utf8(k_names[i]));
	}

	for (int i = 0; i < candidates.size(); i++) {
		CharString cstr = candidates[i].utf8();
		void* lib = _raw_dl_open(cstr.get_data());
		if (!lib) {
			continue;
		}
		if (_try_bind_lua_library(lib)) {
			s_lua_lib_handle = lib;
			s_lua_lib_name = candidates[i];
			s_lua_api_ready = true;
			return true;
		}
		_raw_dl_close(lib);
	}

	_lua_emit_log("[Lua] Could not find a host Lua shared library (liblua5.4 / liblua5.3 / libluajit). Set VOLTAIRE_LUA_LIB or install liblua5.4-0.");
	return false;
}

// Thin ABI-unified Lua stack wrappers
static inline void _vlua_pop(LuaStatePtr L, int p_n)
{
	fn_lua_settop(L, -p_n - 1);
}

static inline int _vlua_abs_idx(LuaStatePtr L, int p_idx)
{
	if (p_idx > 0 || p_idx <= s_lua_registry_idx) {
		return p_idx;
	}
	return fn_lua_gettop(L) + p_idx + 1;
}

static inline double _vlua_tonumber(LuaStatePtr L, int p_idx, double p_default = 0.0)
{
	if (fn_lua_type(L, p_idx) != VLUA_TNUMBER) {
		return p_default;
	}
	if (fn_lua_tonumberx) {
		return fn_lua_tonumberx(L, p_idx, nullptr);
	}
	return fn_lua_tonumber51(L, p_idx);
}

static inline String _vlua_tostring(LuaStatePtr L, int p_idx, const String& p_default = String())
{
	int t = fn_lua_type(L, p_idx);
	if (t != VLUA_TSTRING && t != VLUA_TNUMBER) {
		return p_default;
	}
	size_t len = 0;
	const char* s = fn_lua_tolstring(L, p_idx, &len);
	return s ? String::utf8(s, (int)len) : p_default;
}

static inline void _vlua_push_string(LuaStatePtr L, const String& p_str)
{
	CharString cs = p_str.utf8();
	fn_lua_pushlstring(L, cs.get_data(), (size_t)cs.length());
}

static inline void _vlua_push_cfunc(LuaStatePtr L, LuaCFunction p_fn)
{
	fn_lua_pushcclosure(L, p_fn, 0);
}

static inline void _vlua_getglobal(LuaStatePtr L, const char* p_name)
{
	if (fn_lua_getglobal) {
		fn_lua_getglobal(L, p_name);
	} else {
		fn_lua_getfield(L, s_lua_globals_idx, p_name);
	}
}

static inline void _vlua_setglobal(LuaStatePtr L, const char* p_name)
{
	if (fn_lua_setglobal) {
		fn_lua_setglobal(L, p_name);
	} else {
		fn_lua_setfield(L, s_lua_globals_idx, p_name);
	}
}

static inline void* _vlua_newuserdata(LuaStatePtr L, size_t p_sz)
{
	if (fn_lua_newuserdatauv) {
		return fn_lua_newuserdatauv(L, p_sz, 0);
	}
	return fn_lua_newuserdata51(L, p_sz);
}

static inline int _vlua_loadbuffer(LuaStatePtr L, const char* p_buf, size_t p_sz, const char* p_name)
{
	if (fn_luaL_loadbufferx) {
		return fn_luaL_loadbufferx(L, p_buf, p_sz, p_name, "t");
	}
	return fn_luaL_loadbuffer51(L, p_buf, p_sz, p_name);
}

static int _lua_traceback_msgh(LuaStatePtr L)
{
	size_t len = 0;
	const char* msg = fn_lua_tolstring(L, 1, &len);
	if (fn_luaL_traceback) {
		fn_luaL_traceback(L, L, msg ? msg : "(Lua runtime error)", 1);
		return 1;
	}
	if (!msg) {
		fn_lua_pushstring(L, "(Lua runtime error)");
	}
	return 1;
}

static bool _vlua_pcall_logged(LuaStatePtr L, int p_nargs, int p_nresults, const char* p_context)
{
	const int func_idx = fn_lua_gettop(L) - p_nargs;
	_vlua_push_cfunc(L, &_lua_traceback_msgh);
	// Move error handler beneath function + args using insert replacement:
	// Stack currently: [..., func, arg1..argN, msgh]
	// Save msgh in a temporary slot or push before func when possible; since lua_insert
	// changed to lua_rotate in 5.3, we simply call without msgh if nargs > 4, or rebuild stack cleanly!
	_vlua_pop(L, 1);

	int status = 0;
	if (fn_lua_pcallk) {
		status = fn_lua_pcallk(L, p_nargs, p_nresults, 0, 0, nullptr);
	} else {
		status = fn_lua_pcall51(L, p_nargs, p_nresults, 0);
	}
	(void)func_idx;
	if (status != VLUA_OK) {
		String err_msg = _vlua_tostring(L, -1, "Unknown Lua error");
		_vlua_pop(L, 1);
		_lua_emit_log(String("[Lua Error] (") + String::utf8(p_context) + "): " + err_msg);
		return false;
	}
	return true;
}

// Call a function where msgh WAS pushed directly beneath the function at `p_msgh_idx`
static bool _vlua_pcall_with_msgh(LuaStatePtr L, int p_nargs, int p_nresults, int p_msgh_idx, const char* p_context)
{
	int status = 0;
	if (fn_lua_pcallk) {
		status = fn_lua_pcallk(L, p_nargs, p_nresults, p_msgh_idx, 0, nullptr);
	} else {
		status = fn_lua_pcall51(L, p_nargs, p_nresults, p_msgh_idx);
	}
	if (status != VLUA_OK) {
		String err_msg = _vlua_tostring(L, -1, "Unknown Lua error");
		_vlua_pop(L, 1); // pop error
		_vlua_pop(L, 1); // pop msgh
		_lua_emit_log(String("[Lua Error] (") + String::utf8(p_context) + "): " + err_msg);
		return false;
	}
	// If p_nresults == 0, msgh is now on top of stack
	if (p_nresults == 0) {
		_vlua_pop(L, 1);
	}
	return true;
}

/* -------------------------------------------------------------------------- */
/*                     Crash-Proof Node Handle Management                     */
/* -------------------------------------------------------------------------- */

static constexpr const char* k_node_metatable = "Voltaire.Node";

static uint64_t _register_node_handle(Node* p_node)
{
	if (!p_node) {
		return 0;
	}
	if (const uint64_t* existing = s_ptr_to_handle.getptr(p_node)) {
		return *existing;
	}
	uint64_t h = s_next_node_handle++;
	s_ptr_to_handle[p_node] = h;
	s_handle_to_ptr[h] = p_node;
	return h;
}

static Node* _resolve_node_handle(uint64_t p_handle)
{
	if (p_handle == 0) {
		return nullptr;
	}
	Node** pp = s_handle_to_ptr.getptr(p_handle);
	return pp ? *pp : nullptr;
}

static void _push_node(LuaStatePtr L, Node* p_node)
{
	if (!p_node) {
		fn_lua_pushnil(L);
		return;
	}
	uint64_t h = _register_node_handle(p_node);
	uint64_t* ud = static_cast<uint64_t*>(_vlua_newuserdata(L, sizeof(uint64_t)));
	*ud = h;
	fn_lua_getfield(L, s_lua_registry_idx, k_node_metatable);
	fn_lua_setmetatable(L, -2);
}

static uint64_t _extract_node_handle(LuaStatePtr L, int p_idx)
{
	int abs_i = _vlua_abs_idx(L, p_idx);
	int tp = fn_lua_type(L, abs_i);
	if (tp == VLUA_TTABLE) {
		// Support passing `self` table from per-node scripts interchangeably with `self.node` userdata!
		fn_lua_getfield(L, abs_i, "__node_ud");
		uint64_t h = _extract_node_handle(L, -1);
		_vlua_pop(L, 1);
		return h;
	}
	if (tp != VLUA_TUSERDATA) {
		return 0;
	}
	void* raw = fn_lua_touserdata(L, abs_i);
	if (!raw || !fn_lua_getmetatable(L, abs_i)) {
		return 0;
	}
	fn_lua_getfield(L, s_lua_registry_idx, k_node_metatable);
	bool matches = fn_lua_rawequal(L, -1, -2) != 0;
	_vlua_pop(L, 2);
	return matches ? *static_cast<uint64_t*>(raw) : 0;
}

static Node* _extract_node(LuaStatePtr L, int p_idx)
{
	return _resolve_node_handle(_extract_node_handle(L, p_idx));
}

static String _describe_node_type(Node* p_node)
{
	if (!p_node) {
		return "DestroyedNode";
	}
	if (dynamic_cast<Window*>(p_node)) {
		return "Window";
	}
	if (dynamic_cast<Camera3D*>(p_node)) {
		return "Camera3D";
	}
	if (dynamic_cast<Light3D*>(p_node)) {
		return "Light3D";
	}
	if (dynamic_cast<WorldEnvironment*>(p_node)) {
		return "WorldEnvironment";
	}
	if (dynamic_cast<PhysicsBody3D*>(p_node)) {
		return "PhysicsBody3D";
	}
	if (dynamic_cast<MeshInstance3D*>(p_node)) {
		return "MeshInstance3D";
	}
	if (dynamic_cast<Node3D*>(p_node)) {
		return "Node3D";
	}
	if (dynamic_cast<PhysicsBody2D*>(p_node)) {
		return "PhysicsBody2D";
	}
	if (dynamic_cast<Sprite2D*>(p_node)) {
		return "Sprite2D";
	}
	if (dynamic_cast<Node2D*>(p_node)) {
		return "Node2D";
	}
	if (dynamic_cast<Control*>(p_node)) {
		return "Control";
	}
	return "Node";
}

/* -------------------------------------------------------------------------- */
/*                     Visual & Material Helpers for Spawners                 */
/* -------------------------------------------------------------------------- */

static void _draw_lua_colored_box2d(CanvasItem* p_item)
{
	if (!p_item) {
		return;
	}
	Size2 sz = p_item->get_custom_draw_size();
	if (sz.x > 0.0f && sz.y > 0.0f) {
		p_item->draw_rect(Rect2(-sz * 0.5f, sz), Color(1.0f, 1.0f, 1.0f, 1.0f));
	}
}

static void _draw_lua_project_overlay(CanvasItem* p_item)
{
	if (!p_item || !s_vm || !s_project_script_loaded) {
		return;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	_vlua_getglobal(s_vm, "draw");
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		_vlua_pop(s_vm, 1);
		_vlua_getglobal(s_vm, "_draw");
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	_push_node(s_vm, p_item);
	_vlua_pcall_with_msgh(s_vm, 1, 0, msgh_idx, "draw");
	fn_lua_settop(s_vm, top0);
}

static void _draw_lua_node_instance(CanvasItem* p_item)
{
	if (!p_item || !s_vm) {
		return;
	}
	const uint64_t* hp = s_ptr_to_handle.getptr(p_item);
	if (!hp) {
		return;
	}
	const NodeInstanceEntry* inst = s_node_instances.getptr(*hp);
	if (!inst) {
		return;
	}

	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	fn_lua_rawgeti(s_vm, s_lua_registry_idx, inst->first);
	if (fn_lua_type(s_vm, -1) != VLUA_TTABLE) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	const int self_idx = fn_lua_gettop(s_vm);
	fn_lua_getfield(s_vm, self_idx, "draw");
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		_vlua_pop(s_vm, 1);
		fn_lua_getfield(s_vm, self_idx, "_draw");
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	fn_lua_pushvalue(s_vm, self_idx);
	if (fn_lua_pcallk) {
		if (fn_lua_pcallk(s_vm, 1, 0, msgh_idx, 0, nullptr) != VLUA_OK) {
			String err = _vlua_tostring(s_vm, -1, "Unknown Lua draw error");
			_lua_emit_log("[Lua Error] (node draw): " + err);
		}
	} else {
		if (fn_lua_pcall51(s_vm, 1, 0, msgh_idx) != VLUA_OK) {
			String err = _vlua_tostring(s_vm, -1, "Unknown Lua draw error");
			_lua_emit_log("[Lua Error] (node draw): " + err);
		}
	}
	fn_lua_settop(s_vm, top0);
}

static Ref<StandardMaterial3D> _make_or_update_pbr_mat(MeshInstance3D* p_mi,
	const Color& p_albedo, float p_roughness, float p_metallic,
	const Color& p_emission, float p_emission_energy, bool p_update_pbr_params)
{
	Ref<StandardMaterial3D> mat;
	if (p_mi) {
		mat = p_mi->get_material_override();
	}
	if (mat.is_null()) {
		mat.instantiate();
		mat->set_roughness(0.42f);
		mat->set_metallic(0.08f);
	} else if (p_mi && mat->get_reference_count() > 2) {
		Ref<StandardMaterial3D> unique_mat;
		unique_mat.instantiate();
		unique_mat->set_roughness(mat->get_roughness());
		unique_mat->set_metallic(mat->get_metallic());
		if (mat->get_feature(StandardMaterial3D::FEATURE_EMISSION)) {
			unique_mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
			unique_mat->set_emission(mat->get_emission());
			unique_mat->set_emission_energy_multiplier(mat->get_emission_energy_multiplier());
		}
		mat = unique_mat;
	}
	mat->set_albedo(p_albedo);
	if (p_update_pbr_params) {
		mat->set_roughness(CLAMP(p_roughness, 0.0f, 1.0f));
		mat->set_metallic(CLAMP(p_metallic, 0.0f, 1.0f));
		if (p_emission.r > 0.0f || p_emission.g > 0.0f || p_emission.b > 0.0f) {
			mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
			mat->set_emission(p_emission);
			mat->set_emission_energy_multiplier(p_emission_energy);
		} else {
			mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, false);
		}
	}
	if (p_mi) {
		p_mi->set_material_override(mat);
	}
	return mat;
}

static MeshInstance3D* _find_first_mesh_instance3d(Node* p_node)
{
	if (!p_node) {
		return nullptr;
	}
	if (MeshInstance3D* mi = dynamic_cast<MeshInstance3D*>(p_node)) {
		return mi;
	}
	for (int i = 0; i < p_node->get_child_count(false); i++) {
		if (MeshInstance3D* found = _find_first_mesh_instance3d(p_node->get_child(i, false))) {
			return found;
		}
	}
	return nullptr;
}

static Node* _default_spawn_parent(LuaStatePtr L, int p_opt_idx)
{
	if (p_opt_idx > 0 && fn_lua_gettop(L) >= p_opt_idx) {
		int tp = fn_lua_type(L, p_opt_idx);
		if (tp == VLUA_TUSERDATA || tp == VLUA_TTABLE) {
			if (Node* explicit_parent = _extract_node(L, p_opt_idx)) {
				return explicit_parent;
			}
		}
	}
	return SceneTree::get_root();
}

static void _attach_spawned_node(Node* p_node, Node* p_parent)
{
	if (!p_node) {
		return;
	}
	uint64_t h = _register_node_handle(p_node);
	if (p_parent && p_parent != p_node) {
		p_parent->add_child(p_node);
	}
	if (s_project_script_loaded) {
		s_project_spawned_handles.push_back(h);
	}
}

/* -------------------------------------------------------------------------- */
/*                           Key Name Resolution                              */
/* -------------------------------------------------------------------------- */

static Key _parse_lua_key(LuaStatePtr L, int p_idx)
{
	if (fn_lua_type(L, p_idx) == VLUA_TNUMBER) {
		return static_cast<Key>((int)_vlua_tonumber(L, p_idx, 0));
	}
	String k = _vlua_tostring(L, p_idx).strip_edges().to_upper();
	if (k.is_empty()) {
		return Key::NONE;
	}
	if (k.length() == 1) {
		char32_t c = k[0];
		if (c >= 'A' && c <= 'Z') {
			return static_cast<Key>((int)Key::A + (int)(c - 'A'));
		}
		if (c >= '0' && c <= '9') {
			return static_cast<Key>((int)Key::KEY_0 + (int)(c - '0'));
		}
	}
	if (k == "SPACE" || k == " ") {
		return Key::SPACE;
	}
	if (k == "UP") {
		return Key::UP;
	}
	if (k == "DOWN") {
		return Key::DOWN;
	}
	if (k == "LEFT") {
		return Key::LEFT;
	}
	if (k == "RIGHT") {
		return Key::RIGHT;
	}
	if (k == "SHIFT") {
		return Key::SHIFT;
	}
	if (k == "CTRL" || k == "CONTROL") {
		return Key::CTRL;
	}
	if (k == "ALT") {
		return Key::ALT;
	}
	if (k == "TAB") {
		return Key::TAB;
	}
	if (k == "ENTER" || k == "RETURN") {
		return Key::ENTER;
	}
	if (k == "ESC" || k == "ESCAPE") {
		return Key::ESCAPE;
	}
	if (k == "BACKSPACE") {
		return Key::BACKSPACE;
	}
	if (k.length() >= 2 && k[0] == 'F') {
		int fn_num = k.substr(1).to_int();
		if (fn_num >= 1 && fn_num <= 12) {
			return static_cast<Key>((int)Key::F1 + (fn_num - 1));
		}
	}
	return Key::NONE;
}

/* -------------------------------------------------------------------------- */
/*                     Voltaire.Node Lua Methods                              */
/* -------------------------------------------------------------------------- */

static int _l_node_tostring(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (!n) {
		_vlua_push_string(L, "<Node:freed>");
		return 1;
	}
	_vlua_push_string(L, vformat("<%s:%s>", _describe_node_type(n), n->get_name()));
	return 1;
}

static int _l_node_is_valid(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	fn_lua_pushboolean(L, n != nullptr ? 1 : 0);
	return 1;
}

static int _l_node_get_name(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	_vlua_push_string(L, n ? n->get_name() : String());
	return 1;
}

static int _l_node_set_name(LuaStatePtr L)
{
	if (Node* n = _extract_node(L, 1)) {
		n->set_name(_vlua_tostring(L, 2, "Node"));
	}
	return 0;
}

static int _l_node_get_type(LuaStatePtr L)
{
	_vlua_push_string(L, _describe_node_type(_extract_node(L, 1)));
	return 1;
}

static int _l_node_get_parent(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	_push_node(L, n ? n->get_parent() : nullptr);
	return 1;
}

static int _l_node_get_child_count(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	fn_lua_pushnumber(L, n ? (double)n->get_child_count(false) : 0.0);
	return 1;
}

static int _l_node_get_child(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	int idx = (int)_vlua_tonumber(L, 2, 1.0) - 1; // 1-based Lua index
	if (!n || idx < 0 || idx >= n->get_child_count(false)) {
		fn_lua_pushnil(L);
		return 1;
	}
	_push_node(L, n->get_child(idx, false));
	return 1;
}

static int _l_node_get_children(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	int cnt = n ? n->get_child_count(false) : 0;
	fn_lua_createtable(L, cnt, 0);
	for (int i = 0; i < cnt; i++) {
		_push_node(L, n->get_child(i, false));
		fn_lua_rawseti(L, -2, (int64_t)(i + 1));
	}
	return 1;
}

static int _l_node_find_child(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String pat = _vlua_tostring(L, 2);
	if (!n || pat.is_empty()) {
		fn_lua_pushnil(L);
		return 1;
	}
	_push_node(L, n->find_child(pat, true, false));
	return 1;
}

static int _l_node_get_node(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String path = _vlua_tostring(L, 2);
	if (!n || path.is_empty()) {
		fn_lua_pushnil(L);
		return 1;
	}
	Node* found = n->get_node_or_null(NodePath(path));
	if (!found && !path.contains_char('/')) {
		found = n->find_child(path, true, false);
	}
	_push_node(L, found);
	return 1;
}

static int _l_node_add_child(LuaStatePtr L)
{
	Node* parent = _extract_node(L, 1);
	Node* child = _extract_node(L, 2);
	if (parent && child && parent != child) {
		if (child->get_parent()) {
			child->reparent(parent);
		} else {
			parent->add_child(child);
		}
	}
	return 0;
}

static int _l_node_add_to_group(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String grp = _vlua_tostring(L, 2);
	if (n && !grp.is_empty()) {
		n->add_to_group(grp);
	}
	return 0;
}

static int _l_node_is_in_group(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String grp = _vlua_tostring(L, 2);
	fn_lua_pushboolean(L, (n && !grp.is_empty() && n->is_in_group(grp)) ? 1 : 0);
	return 1;
}

static int _l_node_attach_script(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	String path = _vlua_tostring(L, 2);
	if (!n || path.is_empty()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	Error err = n->set_script_path(path);
	if (err == OK && n->is_inside_tree() && is_lua_node_script(n->get_script_path(), n->get_script_source())) {
		notify_node(n, Node::NOTIFICATION_READY, 0.0);
	}
	fn_lua_pushboolean(L, err == OK ? 1 : 0);
	return 1;
}

static int _l_node_queue_free(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (n && !dynamic_cast<Window*>(n)) {
		n->queue_free();
	}
	return 0;
}

static int _l_node_get_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		Vector3 p = n3->get_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		fn_lua_pushnumber(L, p.z);
		return 3;
	}
	if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		Point2 p = n2->get_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		return 2;
	}
	if (Control* ctrl = dynamic_cast<Control*>(n)) {
		Point2 p = ctrl->get_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		return 2;
	}
	fn_lua_pushnumber(L, 0.0);
	fn_lua_pushnumber(L, 0.0);
	return 2;
}

static int _l_node_set_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float z = (float)_vlua_tonumber(L, 4, 0.0);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		n3->set_position(Vector3(x, y, z));
	} else if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		n2->set_position(Point2(x, y));
	} else if (Control* ctrl = dynamic_cast<Control*>(n)) {
		ctrl->set_position(Point2(x, y));
	}
	return 0;
}

static int _l_node_get_global_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		Vector3 p = n3->get_global_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		fn_lua_pushnumber(L, p.z);
		return 3;
	}
	if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		Point2 p = n2->get_global_position();
		fn_lua_pushnumber(L, p.x);
		fn_lua_pushnumber(L, p.y);
		return 2;
	}
	fn_lua_pushnumber(L, 0.0);
	fn_lua_pushnumber(L, 0.0);
	return 2;
}

static int _l_node_set_global_position(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float z = (float)_vlua_tonumber(L, 4, 0.0);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		n3->set_global_position(Vector3(x, y, z));
	} else if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		n2->set_global_position(Point2(x, y));
	}
	return 0;
}

static int _l_node_translate(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float dx = (float)_vlua_tonumber(L, 2, 0.0);
	float dy = (float)_vlua_tonumber(L, 3, 0.0);
	float dz = (float)_vlua_tonumber(L, 4, 0.0);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		n3->set_position(n3->get_position() + Vector3(dx, dy, dz));
	} else if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		n2->translate(Vector2(dx, dy));
	}
	return 0;
}

static int _l_node_get_rotation(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		Vector3 r = n3->get_rotation();
		fn_lua_pushnumber(L, r.x);
		fn_lua_pushnumber(L, r.y);
		fn_lua_pushnumber(L, r.z);
		return 3;
	}
	if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		fn_lua_pushnumber(L, n2->get_rotation());
		return 1;
	}
	fn_lua_pushnumber(L, 0.0);
	return 1;
}

static int _l_node_set_rotation(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		float rx = (float)_vlua_tonumber(L, 2, 0.0);
		float ry = (float)_vlua_tonumber(L, 3, 0.0);
		float rz = (float)_vlua_tonumber(L, 4, 0.0);
		n3->set_rotation(Vector3(rx, ry, rz));
	} else if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		n2->set_rotation((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_get_rotation_degrees(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		Vector3 r = n3->get_rotation_degrees();
		fn_lua_pushnumber(L, r.x);
		fn_lua_pushnumber(L, r.y);
		fn_lua_pushnumber(L, r.z);
		return 3;
	}
	if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		fn_lua_pushnumber(L, n2->get_rotation_degrees());
		return 1;
	}
	fn_lua_pushnumber(L, 0.0);
	return 1;
}

static int _l_node_set_rotation_degrees(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		float rx = (float)_vlua_tonumber(L, 2, 0.0);
		float ry = (float)_vlua_tonumber(L, 3, 0.0);
		float rz = (float)_vlua_tonumber(L, 4, 0.0);
		n3->set_rotation_degrees(Vector3(rx, ry, rz));
	} else if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		n2->set_rotation_degrees((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_rotate(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float rad = (float)_vlua_tonumber(L, 2, 0.0);
	if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		n2->rotate(rad);
	} else if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		n3->rotate_y(rad);
	}
	return 0;
}

static int _l_node_rotate_x(LuaStatePtr L)
{
	if (Node3D* n3 = dynamic_cast<Node3D*>(_extract_node(L, 1))) {
		n3->rotate_x((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_rotate_y(LuaStatePtr L)
{
	if (Node3D* n3 = dynamic_cast<Node3D*>(_extract_node(L, 1))) {
		n3->rotate_y((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_rotate_z(LuaStatePtr L)
{
	if (Node3D* n3 = dynamic_cast<Node3D*>(_extract_node(L, 1))) {
		n3->rotate_z((float)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_look_at(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		Vector3 target(
			(float)_vlua_tonumber(L, 2, 0.0),
			(float)_vlua_tonumber(L, 3, 0.0),
			(float)_vlua_tonumber(L, 4, 0.0));
		if (!n3->get_global_position().is_equal_approx(target)) {
			n3->look_at(target);
		}
	} else if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		n2->look_at(Point2((float)_vlua_tonumber(L, 2, 0.0), (float)_vlua_tonumber(L, 3, 0.0)));
	}
	return 0;
}

static int _l_node_look_at_from(LuaStatePtr L)
{
	if (Node3D* n3 = dynamic_cast<Node3D*>(_extract_node(L, 1))) {
		Vector3 pos(
			(float)_vlua_tonumber(L, 2, 0.0),
			(float)_vlua_tonumber(L, 3, 5.0),
			(float)_vlua_tonumber(L, 4, 8.0));
		Vector3 target(
			(float)_vlua_tonumber(L, 5, 0.0),
			(float)_vlua_tonumber(L, 6, 0.0),
			(float)_vlua_tonumber(L, 7, 0.0));
		if (!pos.is_equal_approx(target)) {
			n3->look_at_from_position(pos, target);
		} else {
			n3->set_position(pos);
		}
	}
	return 0;
}

static int _l_node_get_scale(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		Vector3 s = n3->get_scale();
		fn_lua_pushnumber(L, s.x);
		fn_lua_pushnumber(L, s.y);
		fn_lua_pushnumber(L, s.z);
		return 3;
	}
	if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		Size2 s = n2->get_scale();
		fn_lua_pushnumber(L, s.x);
		fn_lua_pushnumber(L, s.y);
		return 2;
	}
	fn_lua_pushnumber(L, 1.0);
	fn_lua_pushnumber(L, 1.0);
	return 2;
}

static int _l_node_set_scale(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float sx = (float)_vlua_tonumber(L, 2, 1.0);
	if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		float sy = (fn_lua_gettop(L) >= 3) ? (float)_vlua_tonumber(L, 3, sx) : sx;
		float sz = (fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, sx) : sx;
		n3->set_scale(Vector3(sx, sy, sz));
	} else if (Node2D* n2 = dynamic_cast<Node2D*>(n)) {
		float sy = (fn_lua_gettop(L) >= 3) ? (float)_vlua_tonumber(L, 3, sx) : sx;
		n2->set_scale(Size2(sx, sy));
	}
	return 0;
}

static int _l_node_set_visible(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool vis = fn_lua_toboolean(L, 2) != 0;
	if (CanvasItem* ci = dynamic_cast<CanvasItem*>(n)) {
		ci->set_visible(vis);
	} else if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		n3->set_visible(vis);
	}
	return 0;
}

static int _l_node_is_visible(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool vis = true;
	if (CanvasItem* ci = dynamic_cast<CanvasItem*>(n)) {
		vis = ci->is_visible();
	} else if (Node3D* n3 = dynamic_cast<Node3D*>(n)) {
		vis = n3->is_visible();
	}
	fn_lua_pushboolean(L, vis ? 1 : 0);
	return 1;
}

static int _l_node_set_color(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (!n) {
		return 0;
	}
	Color col(
		(float)_vlua_tonumber(L, 2, 1.0),
		(float)_vlua_tonumber(L, 3, 1.0),
		(float)_vlua_tonumber(L, 4, 1.0),
		(fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 1.0) : 1.0f);
	if (CanvasItem* ci = dynamic_cast<CanvasItem*>(n)) {
		ci->set_self_modulate(col);
		ci->queue_redraw();
	} else if (Light3D* lt = dynamic_cast<Light3D*>(n)) {
		lt->set_color(col);
	} else if (MeshInstance3D* mi = _find_first_mesh_instance3d(n)) {
		_make_or_update_pbr_mat(mi, col, 0.42f, 0.08f, Color(), 1.0f, false);
	}
	return 0;
}

static int _l_node_set_material(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	MeshInstance3D* mi = _find_first_mesh_instance3d(n);
	if (!mi) {
		return 0;
	}
	Color albedo(
		(float)_vlua_tonumber(L, 2, 0.8),
		(float)_vlua_tonumber(L, 3, 0.8),
		(float)_vlua_tonumber(L, 4, 0.8),
		1.0f);
	float rough = (fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 0.42) : 0.42f;
	float metal = (fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.08) : 0.08f;
	Color em(
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.0) : 0.0f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.0) : 0.0f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.0) : 0.0f,
		1.0f);
	float em_energy = (fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 1.0) : 1.0f;
	_make_or_update_pbr_mat(mi, albedo, rough, metal, em, em_energy, true);
	return 0;
}

static int _l_node_set_size(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float w = (float)_vlua_tonumber(L, 2, 64.0);
	float h = (float)_vlua_tonumber(L, 3, w);
	if (Control* ctrl = dynamic_cast<Control*>(n)) {
		ctrl->set_size(Size2(w, h));
	} else if (CanvasItem* ci = dynamic_cast<CanvasItem*>(n)) {
		ci->set_custom_draw_size(Size2(w, h));
		if (!ci->draw_callback && !dynamic_cast<Sprite2D*>(ci)) {
			ci->draw_callback = &_draw_lua_colored_box2d;
		}
		ci->queue_redraw();
	} else if (MeshInstance3D* mi = _find_first_mesh_instance3d(n)) {
		float d = (fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, w) : w;
		Ref<PrimitiveMesh> pm = mi->get_mesh();
		if (pm.is_valid()) {
			pm->set_size(Vector3(w, h, d));
		}
	}
	return 0;
}

static int _l_node_set_z_index(LuaStatePtr L)
{
	if (CanvasItem* ci = dynamic_cast<CanvasItem*>(_extract_node(L, 1))) {
		ci->set_z_index((int)_vlua_tonumber(L, 2, 0.0));
	}
	return 0;
}

static int _l_node_queue_redraw(LuaStatePtr L)
{
	if (CanvasItem* ci = dynamic_cast<CanvasItem*>(_extract_node(L, 1))) {
		ci->queue_redraw();
	}
	return 0;
}

static int _l_node_draw_rect(LuaStatePtr L)
{
	CanvasItem* ci = dynamic_cast<CanvasItem*>(_extract_node(L, 1));
	if (!ci) {
		return 0;
	}
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float w = (float)_vlua_tonumber(L, 4, 32.0);
	float h = (float)_vlua_tonumber(L, 5, 32.0);
	Color col(
		(float)_vlua_tonumber(L, 6, 1.0),
		(float)_vlua_tonumber(L, 7, 1.0),
		(float)_vlua_tonumber(L, 8, 1.0),
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
	bool filled = (fn_lua_gettop(L) >= 10) ? (fn_lua_toboolean(L, 10) != 0) : true;
	float line_w = (fn_lua_gettop(L) >= 11) ? (float)_vlua_tonumber(L, 11, -1.0) : -1.0f;
	ci->draw_rect(Rect2(Point2(x, y), Size2(w, h)), col, filled, line_w);
	return 0;
}

static int _l_node_draw_circle(LuaStatePtr L)
{
	CanvasItem* ci = dynamic_cast<CanvasItem*>(_extract_node(L, 1));
	if (!ci) {
		return 0;
	}
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float rad = MAX(0.5f, (float)_vlua_tonumber(L, 4, 12.0));
	Color col(
		(float)_vlua_tonumber(L, 5, 1.0),
		(float)_vlua_tonumber(L, 6, 1.0),
		(float)_vlua_tonumber(L, 7, 1.0),
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 1.0) : 1.0f);
	ci->draw_circle(Point2(x, y), rad, col);
	return 0;
}

static int _l_node_draw_line(LuaStatePtr L)
{
	CanvasItem* ci = dynamic_cast<CanvasItem*>(_extract_node(L, 1));
	if (!ci) {
		return 0;
	}
	Point2 a((float)_vlua_tonumber(L, 2, 0.0), (float)_vlua_tonumber(L, 3, 0.0));
	Point2 b((float)_vlua_tonumber(L, 4, 0.0), (float)_vlua_tonumber(L, 5, 0.0));
	Color col(
		(float)_vlua_tonumber(L, 6, 1.0),
		(float)_vlua_tonumber(L, 7, 1.0),
		(float)_vlua_tonumber(L, 8, 1.0),
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
	float width = (fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 1.5) : 1.5f;
	ci->draw_line(a, b, col, width);
	return 0;
}

static int _l_node_draw_text(LuaStatePtr L)
{
	CanvasItem* ci = dynamic_cast<CanvasItem*>(_extract_node(L, 1));
	if (!ci || !ThemeDB::is_initialized()) {
		return 0;
	}
	Ref<Font> font = ThemeDB::get_fallback_font();
	if (font.is_null()) {
		return 0;
	}
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	String text = _vlua_tostring(L, 4);
	int fsize = MAX(8, (int)_vlua_tonumber(L, 5, 16.0));
	Color col(
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.94) : 0.94f,
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.97) : 0.97f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 1.0) : 1.0f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
	ci->draw_string(font.ptr(), Point2(x, y), text, HORIZONTAL_ALIGNMENT_LEFT, -1.0f, fsize, col);
	return 0;
}

static int _l_node_get_velocity(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	if (PhysicsBody3D* b3 = dynamic_cast<PhysicsBody3D*>(n)) {
		Vector3 v = b3->get_velocity();
		fn_lua_pushnumber(L, v.x);
		fn_lua_pushnumber(L, v.y);
		fn_lua_pushnumber(L, v.z);
		return 3;
	}
	if (PhysicsBody2D* b2 = dynamic_cast<PhysicsBody2D*>(n)) {
		Vector2 v = b2->get_velocity();
		fn_lua_pushnumber(L, v.x);
		fn_lua_pushnumber(L, v.y);
		return 2;
	}
	fn_lua_pushnumber(L, 0.0);
	fn_lua_pushnumber(L, 0.0);
	return 2;
}

static int _l_node_set_velocity(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float vx = (float)_vlua_tonumber(L, 2, 0.0);
	float vy = (float)_vlua_tonumber(L, 3, 0.0);
	float vz = (float)_vlua_tonumber(L, 4, 0.0);
	if (PhysicsBody3D* b3 = dynamic_cast<PhysicsBody3D*>(n)) {
		b3->set_velocity(Vector3(vx, vy, vz));
	} else if (PhysicsBody2D* b2 = dynamic_cast<PhysicsBody2D*>(n)) {
		b2->set_velocity(Vector2(vx, vy));
	}
	return 0;
}

static int _l_node_move_and_slide(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool collided = false;
	if (PhysicsBody3D* b3 = dynamic_cast<PhysicsBody3D*>(n)) {
		collided = b3->move_and_slide();
	} else if (PhysicsBody2D* b2 = dynamic_cast<PhysicsBody2D*>(n)) {
		collided = b2->move_and_slide();
	}
	fn_lua_pushboolean(L, collided ? 1 : 0);
	return 1;
}

static int _l_node_is_on_floor(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool on_floor = false;
	if (PhysicsBody3D* b3 = dynamic_cast<PhysicsBody3D*>(n)) {
		on_floor = b3->is_on_floor();
	} else if (PhysicsBody2D* b2 = dynamic_cast<PhysicsBody2D*>(n)) {
		on_floor = b2->is_on_floor();
	}
	fn_lua_pushboolean(L, on_floor ? 1 : 0);
	return 1;
}

static int _l_node_is_on_wall(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	bool on_wall = false;
	if (PhysicsBody3D* b3 = dynamic_cast<PhysicsBody3D*>(n)) {
		on_wall = b3->is_on_wall();
	} else if (PhysicsBody2D* b2 = dynamic_cast<PhysicsBody2D*>(n)) {
		on_wall = b2->is_on_wall();
	}
	fn_lua_pushboolean(L, on_wall ? 1 : 0);
	return 1;
}

static int _l_node_apply_force(LuaStatePtr L)
{
	Node* n = _extract_node(L, 1);
	float fx = (float)_vlua_tonumber(L, 2, 0.0);
	float fy = (float)_vlua_tonumber(L, 3, 0.0);
	float fz = (float)_vlua_tonumber(L, 4, 0.0);
	if (PhysicsBody3D* b3 = dynamic_cast<PhysicsBody3D*>(n)) {
		b3->apply_central_force(Vector3(fx, fy, fz));
	} else if (PhysicsBody2D* b2 = dynamic_cast<PhysicsBody2D*>(n)) {
		b2->apply_central_force(Vector2(fx, fy));
	}
	return 0;
}

/* -------------------------------------------------------------------------- */
/*                     Global `print` & `voltaire.*` Module                   */
/* -------------------------------------------------------------------------- */

static int _l_global_print(LuaStatePtr L)
{
	int nargs = fn_lua_gettop(L);
	String line;
	for (int i = 1; i <= nargs; i++) {
		if (i > 1) {
			line += " ";
		}
		int tp = fn_lua_type(L, i);
		if (tp == VLUA_TNIL) {
			line += "nil";
		} else if (tp == VLUA_TBOOLEAN) {
			line += fn_lua_toboolean(L, i) ? "true" : "false";
		} else if (tp == VLUA_TSTRING || tp == VLUA_TNUMBER) {
			line += _vlua_tostring(L, i);
		} else if (Node* n = _extract_node(L, i)) {
			line += vformat("<%s:%s>", _describe_node_type(n), n->get_name());
		} else {
			_vlua_getglobal(L, "tostring");
			if (fn_lua_type(L, -1) == VLUA_TFUNCTION) {
				fn_lua_pushvalue(L, i);
				if ((fn_lua_pcallk ? fn_lua_pcallk(L, 1, 1, 0, 0, nullptr) : fn_lua_pcall51(L, 1, 1, 0)) == VLUA_OK) {
					line += _vlua_tostring(L, -1, "<value>");
				}
				_vlua_pop(L, 1);
			} else {
				_vlua_pop(L, 1);
				line += "<value>";
			}
		}
	}
	_lua_emit_log("[Lua] " + line);
	return 0;
}

static int _l_voltaire_root(LuaStatePtr L)
{
	_push_node(L, SceneTree::get_root());
	return 1;
}

static int _l_voltaire_get_node(LuaStatePtr L)
{
	Window* root = SceneTree::get_root();
	String path = _vlua_tostring(L, 1);
	if (!root || path.is_empty()) {
		fn_lua_pushnil(L);
		return 1;
	}
	Node* found = root->get_node_or_null(NodePath(path));
	if (!found && !path.contains_char('/')) {
		found = root->find_child(path, true, false);
	}
	_push_node(L, found);
	return 1;
}

static int _l_voltaire_get_nodes_in_group(LuaStatePtr L)
{
	String grp = _vlua_tostring(L, 1);
	Vector<Node*> nodes = grp.is_empty() ? Vector<Node*>() : SceneTree::get_nodes_in_group(grp);
	fn_lua_createtable(L, nodes.size(), 0);
	for (int i = 0; i < nodes.size(); i++) {
		_push_node(L, nodes[i]);
		fn_lua_rawseti(L, -2, (int64_t)(i + 1));
	}
	return 1;
}

static int _l_voltaire_key_down(LuaStatePtr L)
{
	if (!Input::is_initialized() || SceneTree::is_editor_preview()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	Key k = _parse_lua_key(L, 1);
	bool down = (k != Key::NONE) && Input::is_key_pressed(k);
	if (down) {
		s_curr_keys_down.insert((int)k);
	}
	fn_lua_pushboolean(L, down ? 1 : 0);
	return 1;
}

static int _l_voltaire_key_just_pressed(LuaStatePtr L)
{
	if (!Input::is_initialized() || SceneTree::is_editor_preview()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	Key k = _parse_lua_key(L, 1);
	bool down = (k != Key::NONE) && Input::is_key_pressed(k);
	if (down) {
		s_curr_keys_down.insert((int)k);
	}
	bool just = down && !s_prev_keys_down.has((int)k);
	fn_lua_pushboolean(L, just ? 1 : 0);
	return 1;
}

static int _l_voltaire_mouse_pos(LuaStatePtr L)
{
	Point2 mp = Input::is_initialized() ? Input::get_mouse_position() : Point2();
	fn_lua_pushnumber(L, mp.x);
	fn_lua_pushnumber(L, mp.y);
	return 2;
}

static int _l_voltaire_mouse_down(LuaStatePtr L)
{
	if (!Input::is_initialized() || SceneTree::is_editor_preview()) {
		fn_lua_pushboolean(L, 0);
		return 1;
	}
	MouseButton btn = MouseButton::LEFT;
	if (fn_lua_gettop(L) >= 1) {
		if (fn_lua_type(L, 1) == VLUA_TNUMBER) {
			int bi = (int)_vlua_tonumber(L, 1, 1.0);
			if (bi == 2) {
				btn = MouseButton::RIGHT;
			} else if (bi == 3) {
				btn = MouseButton::MIDDLE;
			}
		} else {
			String bs = _vlua_tostring(L, 1).to_lower();
			if (bs == "right") {
				btn = MouseButton::RIGHT;
			} else if (bs == "middle") {
				btn = MouseButton::MIDDLE;
			}
		}
	}
	fn_lua_pushboolean(L, Input::is_mouse_button_pressed(btn) ? 1 : 0);
	return 1;
}

static int _l_voltaire_window_size(LuaStatePtr L)
{
	Size2 sz(1152.0f, 648.0f);
	if (Window* root = SceneTree::get_root()) {
		Size2 vsz = root->get_visible_rect().size;
		if (vsz.x > 0.0f && vsz.y > 0.0f) {
			sz = vsz;
		} else {
			Size2i rsz = root->get_size();
			if (rsz.x > 0 && rsz.y > 0) {
				sz = Size2((float)rsz.x, (float)rsz.y);
			}
		}
	} else if (!SceneTree::is_editor_preview() && DisplayServer::is_initialized()) {
		Size2i dsz = DisplayServer::window_get_size(DisplayServerEnums::MAIN_WINDOW_ID);
		if (dsz.x > 0 && dsz.y > 0) {
			sz = Size2((float)dsz.x, (float)dsz.y);
		}
	}
	fn_lua_pushnumber(L, (double)sz.x);
	fn_lua_pushnumber(L, (double)sz.y);
	return 2;
}

static int _l_voltaire_time(LuaStatePtr L)
{
	fn_lua_pushnumber(L, s_elapsed_time);
	return 1;
}

static int _l_voltaire_is_editor_preview(LuaStatePtr L)
{
	fn_lua_pushboolean(L, SceneTree::is_editor_preview() ? 1 : 0);
	return 1;
}

static int _l_voltaire_set_title(LuaStatePtr L)
{
	if (!SceneTree::is_editor_preview()) {
		if (Window* root = SceneTree::get_root()) {
			root->set_title(_vlua_tostring(L, 1, "Voltaire Prototype"));
		}
	}
	return 0;
}

static int _l_voltaire_set_clear_color(LuaStatePtr L)
{
	Color col(
		(float)_vlua_tonumber(L, 1, 0.08),
		(float)_vlua_tonumber(L, 2, 0.10),
		(float)_vlua_tonumber(L, 3, 0.15),
		(fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, 1.0) : 1.0f);
	Renderer::set_default_clear_color(col);
	return 0;
}

static int _l_voltaire_quit(LuaStatePtr L)
{
	(void)L;
	if (!SceneTree::is_editor_preview()) {
		SceneTree::quit(EXIT_SUCCESS);
	}
	return 0;
}

static int _l_voltaire_setup_environment(LuaStatePtr L)
{
	Window* root = SceneTree::get_root();
	if (!root) {
		fn_lua_pushnil(L);
		return 1;
	}
	Color bg(
		(fn_lua_gettop(L) >= 1) ? (float)_vlua_tonumber(L, 1, 0.07) : 0.07f,
		(fn_lua_gettop(L) >= 2) ? (float)_vlua_tonumber(L, 2, 0.11) : 0.11f,
		(fn_lua_gettop(L) >= 3) ? (float)_vlua_tonumber(L, 3, 0.18) : 0.18f,
		1.0f);
	Color amb(
		(fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, 0.58) : 0.58f,
		(fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 0.68) : 0.68f,
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.84) : 0.84f,
		1.0f);
	float amb_energy = (fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.65) : 0.65f;

	Ref<Environment> env;
	env.instantiate();
	env->set_background(Environment::BG_COLOR);
	env->set_bg_color(bg);
	env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
	env->set_ambient_light_color(amb);
	env->set_ambient_light_energy(amb_energy);

	WorldEnvironment* we = memnew(WorldEnvironment);
	we->set_name("LuaWorldEnvironment");
	we->set_environment(env);
	_attach_spawned_node(we, root);
	_push_node(L, we);
	return 1;
}

static int _l_voltaire_spawn_node2d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Node2D");
	float x = (float)_vlua_tonumber(L, 2, 0.0);
	float y = (float)_vlua_tonumber(L, 3, 0.0);
	float w = (fn_lua_gettop(L) >= 4) ? (float)_vlua_tonumber(L, 4, 0.0) : 0.0f;
	float h = (fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, w) : w;

	Node2D* n = memnew(Node2D);
	n->set_name(name);
	n->set_position(Point2(x, y));
	if (w > 0.0f && h > 0.0f) {
		Color col(
			(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.20) : 0.20f,
			(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.78) : 0.78f,
			(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.96) : 0.96f,
			(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 1.0) : 1.0f);
		n->set_custom_draw_size(Size2(w, h));
		n->set_self_modulate(col);
		n->draw_callback = &_draw_lua_colored_box2d;
	}
	_attach_spawned_node(n, _default_spawn_parent(L, 10));
	if (w > 0.0f && h > 0.0f) {
		n->queue_redraw();
	}
	_push_node(L, n);
	return 1;
}

static int _l_voltaire_spawn_sprite2d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Sprite2D");
	String tex_path = _vlua_tostring(L, 2);
	float x = (float)_vlua_tonumber(L, 3, 0.0);
	float y = (float)_vlua_tonumber(L, 4, 0.0);
	float w = (fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 64.0) : 64.0f;
	float h = (fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, w) : w;

	Ref<ImageTexture> tex;
	if (!tex_path.is_empty()) {
		String resolved = tex_path;
		if (resolved.begins_with("res://") || !FileAccess::exists(resolved)) {
			String gp = ProjectSettings::globalize_path(tex_path);
			if (FileAccess::exists(gp)) {
				resolved = gp;
			}
		}
		if (FileAccess::exists(resolved)) {
			Ref<Image> img;
			img.instantiate();
			if (ImageLoader::load_image(resolved, img) == OK && img.is_valid() && !img->is_empty()) {
				tex = ImageTexture::create_from_image(img);
			}
		}
	}

	if (tex.is_valid()) {
		Sprite2D* sp = memnew(Sprite2D);
		sp->set_name(name);
		sp->set_texture(tex);
		sp->set_position(Point2(x, y));
		if (w > 0.0f && h > 0.0f && tex->get_width() > 0 && tex->get_height() > 0) {
			sp->set_scale(Size2(w / (float)tex->get_width(), h / (float)tex->get_height()));
		}
		_attach_spawned_node(sp, _default_spawn_parent(L, 7));
		_push_node(L, sp);
		return 1;
	}

	Node2D* fallback = memnew(Node2D);
	fallback->set_name(name);
	fallback->set_position(Point2(x, y));
	fallback->set_custom_draw_size(Size2(MAX(8.0f, w), MAX(8.0f, h)));
	fallback->set_self_modulate(Color(0.20f, 0.78f, 0.96f, 1.0f));
	fallback->draw_callback = &_draw_lua_colored_box2d;
	_attach_spawned_node(fallback, _default_spawn_parent(L, 7));
	fallback->queue_redraw();
	_push_node(L, fallback);
	return 1;
}

static int _l_voltaire_spawn_body2d(LuaStatePtr L)
{
	String mode_s = _vlua_tostring(L, 1, "static").to_lower();
	String name = _vlua_tostring(L, 2, "Body2D");
	float x = (float)_vlua_tonumber(L, 3, 0.0);
	float y = (float)_vlua_tonumber(L, 4, 0.0);
	float w = MAX(4.0f, (float)_vlua_tonumber(L, 5, 64.0));
	float h = MAX(4.0f, (float)_vlua_tonumber(L, 6, 64.0));
	Color col(
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.25) : 0.25f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.82) : 0.82f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.56) : 0.56f,
		1.0f);

	PhysicsBody2D::BodyMode bm = PhysicsBody2D::MODE_STATIC;
	if (mode_s == "character" || mode_s == "player") {
		bm = PhysicsBody2D::MODE_CHARACTER;
	} else if (mode_s == "rigid" || mode_s == "dynamic") {
		bm = PhysicsBody2D::MODE_RIGID;
	} else if (mode_s == "animatable" || mode_s == "kinematic") {
		bm = PhysicsBody2D::MODE_ANIMATABLE;
	}

	PhysicsBody2D* b = memnew(PhysicsBody2D(bm));
	b->set_name(name);
	b->set_position(Point2(x, y));

	CollisionShape2D* cs = memnew(CollisionShape2D);
	Ref<Shape2D> sh = memnew(Shape2D(Shape2D::SHAPE_RECTANGLE));
	sh->set_size(Size2(w, h));
	cs->set_shape(sh);
	b->add_child(cs);

	b->set_custom_draw_size(Size2(w, h));
	b->set_self_modulate(col);
	b->draw_callback = &_draw_lua_colored_box2d;
	_attach_spawned_node(b, _default_spawn_parent(L, 10));
	b->queue_redraw();
	_push_node(L, b);
	return 1;
}

static int _l_voltaire_spawn_node3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Node3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 0.0),
		(float)_vlua_tonumber(L, 4, 0.0));
	Node3D* n = memnew(Node3D);
	n->set_name(name);
	n->set_position(pos);
	_attach_spawned_node(n, _default_spawn_parent(L, 5));
	_push_node(L, n);
	return 1;
}

static PhysicsBody3D::BodyMode _parse_body3d_mode(const String& p_mode, bool& r_is_body)
{
	String m = p_mode.strip_edges().to_lower();
	r_is_body = true;
	if (m == "static") {
		return PhysicsBody3D::MODE_STATIC;
	}
	if (m == "character" || m == "player") {
		return PhysicsBody3D::MODE_CHARACTER;
	}
	if (m == "rigid" || m == "dynamic") {
		return PhysicsBody3D::MODE_RIGID;
	}
	if (m == "animatable" || m == "kinematic") {
		return PhysicsBody3D::MODE_ANIMATABLE;
	}
	r_is_body = false;
	return PhysicsBody3D::MODE_STATIC;
}

static int _l_voltaire_spawn_box3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Box3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 0.0),
		(float)_vlua_tonumber(L, 4, 0.0));
	float sx = (fn_lua_gettop(L) >= 5) ? MAX(0.02f, (float)_vlua_tonumber(L, 5, 1.0)) : 1.0f;
	float sy = (fn_lua_gettop(L) >= 6) ? MAX(0.02f, (float)_vlua_tonumber(L, 6, sx)) : sx;
	float sz = (fn_lua_gettop(L) >= 7) ? MAX(0.02f, (float)_vlua_tonumber(L, 7, sx)) : sx;
	Color col(
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.22) : 0.22f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.78) : 0.78f,
		(fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 0.96) : 0.96f,
		1.0f);

	bool is_body = false;
	PhysicsBody3D::BodyMode bm = PhysicsBody3D::MODE_STATIC;
	if (fn_lua_gettop(L) >= 11 && fn_lua_type(L, 11) == VLUA_TSTRING) {
		bm = _parse_body3d_mode(_vlua_tostring(L, 11), is_body);
	}

	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> box = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	box->set_size(Vector3(sx, sy, sz));
	mi->set_mesh(box);
	_make_or_update_pbr_mat(mi, col, 0.42f, 0.08f, Color(), 1.0f, true);

	if (is_body) {
		PhysicsBody3D* body = memnew(PhysicsBody3D(bm));
		body->set_name(name);
		body->set_position(pos);

		CollisionShape3D* cs = memnew(CollisionShape3D);
		Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_BOX));
		sh->set_size(Vector3(sx, sy, sz));
		cs->set_shape(sh);
		body->add_child(cs);

		mi->set_name("Mesh");
		body->add_child(mi);
		_attach_spawned_node(body, _default_spawn_parent(L, 12));
		_push_node(L, body);
		return 1;
	}

	mi->set_name(name);
	mi->set_position(pos);
	_attach_spawned_node(mi, _default_spawn_parent(L, 12));
	_push_node(L, mi);
	return 1;
}

static int _l_voltaire_spawn_sphere3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Sphere3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 0.0),
		(float)_vlua_tonumber(L, 4, 0.0));
	float rad = (fn_lua_gettop(L) >= 5) ? MAX(0.02f, (float)_vlua_tonumber(L, 5, 0.5)) : 0.5f;
	Color col(
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 0.96) : 0.96f,
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.72) : 0.72f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.24) : 0.24f,
		1.0f);

	bool is_body = false;
	PhysicsBody3D::BodyMode bm = PhysicsBody3D::MODE_STATIC;
	if (fn_lua_gettop(L) >= 9 && fn_lua_type(L, 9) == VLUA_TSTRING) {
		bm = _parse_body3d_mode(_vlua_tostring(L, 9), is_body);
	}

	MeshInstance3D* mi = memnew(MeshInstance3D);
	Ref<PrimitiveMesh> sph = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	sph->set_radius(rad);
	sph->set_height(rad * 2.0f);
	mi->set_mesh(sph);
	_make_or_update_pbr_mat(mi, col, 0.30f, 0.15f, Color(), 1.0f, true);

	if (is_body) {
		PhysicsBody3D* body = memnew(PhysicsBody3D(bm));
		body->set_name(name);
		body->set_position(pos);

		CollisionShape3D* cs = memnew(CollisionShape3D);
		Ref<Shape3D> sh = memnew(Shape3D(Shape3D::SHAPE_SPHERE));
		sh->set_radius(rad);
		cs->set_shape(sh);
		body->add_child(cs);

		mi->set_name("Mesh");
		body->add_child(mi);
		_attach_spawned_node(body, _default_spawn_parent(L, 10));
		_push_node(L, body);
		return 1;
	}

	mi->set_name(name);
	mi->set_position(pos);
	_attach_spawned_node(mi, _default_spawn_parent(L, 10));
	_push_node(L, mi);
	return 1;
}

static int _l_voltaire_spawn_light3d(LuaStatePtr L)
{
	String kind_s = _vlua_tostring(L, 1, "directional").to_lower();
	String name = _vlua_tostring(L, 2, "Light3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 3, 8.0),
		(float)_vlua_tonumber(L, 4, 14.0),
		(float)_vlua_tonumber(L, 5, 10.0));
	float energy = (fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 1.35) : 1.35f;
	Color col(
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 1.0) : 1.0f,
		(fn_lua_gettop(L) >= 8) ? (float)_vlua_tonumber(L, 8, 0.97) : 0.97f,
		(fn_lua_gettop(L) >= 9) ? (float)_vlua_tonumber(L, 9, 0.92) : 0.92f,
		1.0f);
	float range = (fn_lua_gettop(L) >= 10) ? (float)_vlua_tonumber(L, 10, 14.0) : 14.0f;

	RSE::LightType lt_type = RSE::LIGHT_DIRECTIONAL;
	if (kind_s == "omni" || kind_s == "point") {
		lt_type = RSE::LIGHT_OMNI;
	} else if (kind_s == "spot") {
		lt_type = RSE::LIGHT_SPOT;
	}

	Light3D* lt = memnew(Light3D(lt_type));
	lt->set_name(name);
	lt->set_color(col);
	lt->set_param(Light3D::PARAM_ENERGY, energy);
	if (lt_type == RSE::LIGHT_DIRECTIONAL) {
		lt->set_shadow(true);
		_attach_spawned_node(lt, _default_spawn_parent(L, 11));
		if (!pos.is_zero_approx()) {
			lt->look_at_from_position(pos, Vector3(0.0f, 0.0f, 0.0f));
		}
	} else {
		lt->set_param(Light3D::PARAM_RANGE, MAX(0.5f, range));
		lt->set_position(pos);
		_attach_spawned_node(lt, _default_spawn_parent(L, 11));
	}
	_push_node(L, lt);
	return 1;
}

static int _l_voltaire_spawn_camera3d(LuaStatePtr L)
{
	String name = _vlua_tostring(L, 1, "Camera3D");
	Vector3 pos(
		(float)_vlua_tonumber(L, 2, 0.0),
		(float)_vlua_tonumber(L, 3, 6.0),
		(float)_vlua_tonumber(L, 4, 10.0));
	Vector3 target(
		(fn_lua_gettop(L) >= 5) ? (float)_vlua_tonumber(L, 5, 0.0) : 0.0f,
		(fn_lua_gettop(L) >= 6) ? (float)_vlua_tonumber(L, 6, 1.0) : 1.0f,
		(fn_lua_gettop(L) >= 7) ? (float)_vlua_tonumber(L, 7, 0.0) : 0.0f);
	float fov = (fn_lua_gettop(L) >= 8) ? CLAMP((float)_vlua_tonumber(L, 8, 66.0), 25.0f, 120.0f) : 66.0f;

	Camera3D* cam = memnew(Camera3D);
	cam->set_name(name);
	cam->set_perspective(fov, 0.1f, 350.0f);
	_attach_spawned_node(cam, _default_spawn_parent(L, 9));
	if (!pos.is_equal_approx(target)) {
		cam->look_at_from_position(pos, target);
	} else {
		cam->set_position(pos);
	}
	if (!SceneTree::is_editor_preview()) {
		cam->make_current();
	}
	_push_node(L, cam);
	return 1;
}

/* -------------------------------------------------------------------------- */
/*                    VM Initialization & Package Path Setup                  */
/* -------------------------------------------------------------------------- */

static void _register_method_entry(LuaStatePtr L, const char* p_name, LuaCFunction p_fn)
{
	_vlua_push_cfunc(L, p_fn);
	fn_lua_setfield(L, -2, p_name);
}

// Per-node `self` instance table __index fallback:
// 1. Check Voltaire.Node method table so `self:translate(...)`, `self:set_color(...)` work directly!
// 2. Fallback to global `_G` so `print(...)`, `voltaire.*`, `math.*` work inside node scripts!
static int _l_node_self_index(LuaStatePtr L)
{
	// arg 1 = self table, arg 2 = key
	fn_lua_getfield(L, s_lua_registry_idx, "Voltaire.NodeMethods");
	if (fn_lua_type(L, -1) == VLUA_TTABLE) {
		size_t klen = 0;
		const char* kstr = fn_lua_tolstring(L, 2, &klen);
		if (kstr) {
			fn_lua_getfield(L, -1, kstr);
			if (fn_lua_type(L, -1) != VLUA_TNIL) {
				return 1;
			}
			_vlua_pop(L, 1);
		}
	}
	_vlua_pop(L, 1);

	size_t klen = 0;
	const char* kstr = fn_lua_tolstring(L, 2, &klen);
	if (kstr) {
		_vlua_getglobal(L, kstr);
		return 1;
	}
	fn_lua_pushnil(L);
	return 1;
}

static void _configure_lua_package_path(LuaStatePtr L, const String& p_project_dir)
{
	if (!L || p_project_dir.is_empty()) {
		return;
	}
	_vlua_getglobal(L, "package");
	if (fn_lua_type(L, -1) == VLUA_TTABLE) {
		fn_lua_getfield(L, -1, "path");
		String cur_path = _vlua_tostring(L, -1);
		_vlua_pop(L, 1);

		String proj = p_project_dir.replace("\\", "/");
		String prefix = proj + "/?.lua;" + proj + "/?/init.lua;" + proj + "/scripts/?.lua;";
		if (!cur_path.begins_with(prefix)) {
			_vlua_push_string(L, prefix + cur_path);
			fn_lua_setfield(L, -2, "path");
		}
	}
	_vlua_pop(L, 1);
}

static bool _ensure_vm(const String& p_project_dir)
{
	if (s_vm) {
		if (!p_project_dir.is_empty()) {
			_configure_lua_package_path(s_vm, p_project_dir);
		}
		return true;
	}
	if (!_ensure_lua_library_loaded()) {
		return false;
	}

	s_vm = fn_luaL_newstate();
	if (!s_vm) {
		_lua_emit_log("[Lua Error] Failed to allocate lua_State.");
		return false;
	}
	fn_luaL_openlibs(s_vm);

	// 1. Register Node method dictionary in registry ("Voltaire.NodeMethods")
	fn_lua_createtable(s_vm, 0, 44);
	_register_method_entry(s_vm, "is_valid", &_l_node_is_valid);
	_register_method_entry(s_vm, "get_name", &_l_node_get_name);
	_register_method_entry(s_vm, "set_name", &_l_node_set_name);
	_register_method_entry(s_vm, "get_type", &_l_node_get_type);
	_register_method_entry(s_vm, "get_parent", &_l_node_get_parent);
	_register_method_entry(s_vm, "get_child_count", &_l_node_get_child_count);
	_register_method_entry(s_vm, "get_child", &_l_node_get_child);
	_register_method_entry(s_vm, "get_children", &_l_node_get_children);
	_register_method_entry(s_vm, "find_child", &_l_node_find_child);
	_register_method_entry(s_vm, "get_node", &_l_node_get_node);
	_register_method_entry(s_vm, "add_child", &_l_node_add_child);
	_register_method_entry(s_vm, "add_to_group", &_l_node_add_to_group);
	_register_method_entry(s_vm, "is_in_group", &_l_node_is_in_group);
	_register_method_entry(s_vm, "attach_script", &_l_node_attach_script);
	_register_method_entry(s_vm, "queue_free", &_l_node_queue_free);
	_register_method_entry(s_vm, "free", &_l_node_queue_free);
	_register_method_entry(s_vm, "get_position", &_l_node_get_position);
	_register_method_entry(s_vm, "set_position", &_l_node_set_position);
	_register_method_entry(s_vm, "get_global_position", &_l_node_get_global_position);
	_register_method_entry(s_vm, "set_global_position", &_l_node_set_global_position);
	_register_method_entry(s_vm, "translate", &_l_node_translate);
	_register_method_entry(s_vm, "get_rotation", &_l_node_get_rotation);
	_register_method_entry(s_vm, "set_rotation", &_l_node_set_rotation);
	_register_method_entry(s_vm, "get_rotation_degrees", &_l_node_get_rotation_degrees);
	_register_method_entry(s_vm, "set_rotation_degrees", &_l_node_set_rotation_degrees);
	_register_method_entry(s_vm, "rotate", &_l_node_rotate);
	_register_method_entry(s_vm, "rotate_x", &_l_node_rotate_x);
	_register_method_entry(s_vm, "rotate_y", &_l_node_rotate_y);
	_register_method_entry(s_vm, "rotate_z", &_l_node_rotate_z);
	_register_method_entry(s_vm, "look_at", &_l_node_look_at);
	_register_method_entry(s_vm, "look_at_from", &_l_node_look_at_from);
	_register_method_entry(s_vm, "get_scale", &_l_node_get_scale);
	_register_method_entry(s_vm, "set_scale", &_l_node_set_scale);
	_register_method_entry(s_vm, "set_visible", &_l_node_set_visible);
	_register_method_entry(s_vm, "is_visible", &_l_node_is_visible);
	_register_method_entry(s_vm, "set_color", &_l_node_set_color);
	_register_method_entry(s_vm, "set_material", &_l_node_set_material);
	_register_method_entry(s_vm, "set_size", &_l_node_set_size);
	_register_method_entry(s_vm, "set_z_index", &_l_node_set_z_index);
	_register_method_entry(s_vm, "queue_redraw", &_l_node_queue_redraw);
	_register_method_entry(s_vm, "draw_rect", &_l_node_draw_rect);
	_register_method_entry(s_vm, "draw_circle", &_l_node_draw_circle);
	_register_method_entry(s_vm, "draw_line", &_l_node_draw_line);
	_register_method_entry(s_vm, "draw_text", &_l_node_draw_text);
	_register_method_entry(s_vm, "get_velocity", &_l_node_get_velocity);
	_register_method_entry(s_vm, "set_velocity", &_l_node_set_velocity);
	_register_method_entry(s_vm, "move_and_slide", &_l_node_move_and_slide);
	_register_method_entry(s_vm, "is_on_floor", &_l_node_is_on_floor);
	_register_method_entry(s_vm, "is_on_wall", &_l_node_is_on_wall);
	_register_method_entry(s_vm, "apply_force", &_l_node_apply_force);

	// Build "Voltaire.Node" userdata metatable with __index = NodeMethods and __tostring
	fn_luaL_newmetatable(s_vm, k_node_metatable);
	_vlua_push_cfunc(s_vm, &_l_node_tostring);
	fn_lua_setfield(s_vm, -2, "__tostring");
	fn_lua_pushvalue(s_vm, -2); // duplicate NodeMethods table
	fn_lua_setfield(s_vm, -2, "__index");
	_vlua_pop(s_vm, 1); // pop metatable

	// Store NodeMethods in registry for per-node `self` metatable lookup
	fn_lua_setfield(s_vm, s_lua_registry_idx, "Voltaire.NodeMethods");

	// Build "Voltaire.NodeSelf" metatable for per-node script instance tables
	fn_luaL_newmetatable(s_vm, "Voltaire.NodeSelf");
	_vlua_push_cfunc(s_vm, &_l_node_self_index);
	fn_lua_setfield(s_vm, -2, "__index");
	_vlua_pop(s_vm, 1);

	// 2. Override global `print` so logs appear directly in Voltaire's Editor OUTPUT console
	_vlua_push_cfunc(s_vm, &_l_global_print);
	_vlua_setglobal(s_vm, "print");

	// 3. Register global `voltaire` API table (and short alias `vltr`)
	fn_lua_createtable(s_vm, 0, 24);
	_register_method_entry(s_vm, "root", &_l_voltaire_root);
	_register_method_entry(s_vm, "get_node", &_l_voltaire_get_node);
	_register_method_entry(s_vm, "get_nodes_in_group", &_l_voltaire_get_nodes_in_group);
	_register_method_entry(s_vm, "key_down", &_l_voltaire_key_down);
	_register_method_entry(s_vm, "is_key_pressed", &_l_voltaire_key_down);
	_register_method_entry(s_vm, "key_just_pressed", &_l_voltaire_key_just_pressed);
	_register_method_entry(s_vm, "mouse_pos", &_l_voltaire_mouse_pos);
	_register_method_entry(s_vm, "mouse_down", &_l_voltaire_mouse_down);
	_register_method_entry(s_vm, "window_size", &_l_voltaire_window_size);
	_register_method_entry(s_vm, "time", &_l_voltaire_time);
	_register_method_entry(s_vm, "is_editor_preview", &_l_voltaire_is_editor_preview);
	_register_method_entry(s_vm, "set_title", &_l_voltaire_set_title);
	_register_method_entry(s_vm, "set_clear_color", &_l_voltaire_set_clear_color);
	_register_method_entry(s_vm, "quit", &_l_voltaire_quit);
	_register_method_entry(s_vm, "setup_environment", &_l_voltaire_setup_environment);
	_register_method_entry(s_vm, "spawn_node2d", &_l_voltaire_spawn_node2d);
	_register_method_entry(s_vm, "spawn_sprite2d", &_l_voltaire_spawn_sprite2d);
	_register_method_entry(s_vm, "spawn_body2d", &_l_voltaire_spawn_body2d);
	_register_method_entry(s_vm, "spawn_node3d", &_l_voltaire_spawn_node3d);
	_register_method_entry(s_vm, "spawn_box3d", &_l_voltaire_spawn_box3d);
	_register_method_entry(s_vm, "spawn_sphere3d", &_l_voltaire_spawn_sphere3d);
	_register_method_entry(s_vm, "spawn_light3d", &_l_voltaire_spawn_light3d);
	_register_method_entry(s_vm, "spawn_camera3d", &_l_voltaire_spawn_camera3d);

	fn_lua_pushvalue(s_vm, -1);
	_vlua_setglobal(s_vm, "vltr");
	_vlua_setglobal(s_vm, "voltaire");

	if (!p_project_dir.is_empty()) {
		_configure_lua_package_path(s_vm, p_project_dir);
	}
	return true;
}

static void _ensure_project_overlay_node(Window* p_root)
{
	if (!p_root || !s_vm) {
		return;
	}
	_vlua_getglobal(s_vm, "draw");
	bool has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
	_vlua_pop(s_vm, 1);
	if (!has_draw) {
		_vlua_getglobal(s_vm, "_draw");
		has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
		_vlua_pop(s_vm, 1);
	}
	if (!has_draw) {
		return;
	}

	Node2D* overlay = dynamic_cast<Node2D*>(_resolve_node_handle(s_overlay_node_handle));
	if (!overlay) {
		overlay = memnew(Node2D);
		overlay->set_name("LuaOverlay2D");
		overlay->set_z_index(25);
		overlay->draw_callback = &_draw_lua_project_overlay;
		s_overlay_node_handle = _register_node_handle(overlay);
		p_root->add_child(overlay);
	}
	overlay->queue_redraw();
}

static bool _call_optional_global_1arg_node(const char* p_fn1, const char* p_fn2, const char* p_fn3, Node* p_arg)
{
	if (!s_vm) {
		return false;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	const char* names[3] = { p_fn1, p_fn2, p_fn3 };
	const char* picked = nullptr;
	for (int i = 0; i < 3; i++) {
		if (!names[i]) {
			continue;
		}
		_vlua_getglobal(s_vm, names[i]);
		if (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION) {
			picked = names[i];
			break;
		}
		_vlua_pop(s_vm, 1);
	}
	if (!picked) {
		fn_lua_settop(s_vm, top0);
		return false;
	}
	_push_node(s_vm, p_arg);
	bool ok = _vlua_pcall_with_msgh(s_vm, 1, 0, msgh_idx, picked);
	fn_lua_settop(s_vm, top0);
	return ok;
}

static void _call_optional_global_dt(const char* p_fn1, const char* p_fn2, double p_delta)
{
	if (!s_vm || !s_project_script_loaded) {
		return;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	const char* picked = p_fn1;
	_vlua_getglobal(s_vm, p_fn1);
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		_vlua_pop(s_vm, 1);
		_vlua_getglobal(s_vm, p_fn2);
		picked = p_fn2;
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	fn_lua_pushnumber(s_vm, p_delta);
	_vlua_pcall_with_msgh(s_vm, 1, 0, msgh_idx, picked);
	fn_lua_settop(s_vm, top0);
}

/* -------------------------------------------------------------------------- */
/*                      Public LuaScripting Lifecycle API                     */
/* -------------------------------------------------------------------------- */

bool is_available()
{
	return _ensure_lua_library_loaded();
}

String get_loaded_library_name()
{
	_ensure_lua_library_loaded();
	return s_lua_lib_name;
}

bool project_has_entry_script(const String& p_project_dir, String* r_script_path)
{
	if (p_project_dir.is_empty()) {
		return false;
	}
	// Check if project.vltr specifies a .lua main scene/script
	if (ProjectSettings::is_project_loaded()) {
		String cfg = String::utf8(ProjectSettings::get_project().config.main_scene).strip_edges();
		if (cfg.to_lower().ends_with(".lua")) {
			String rel = cfg.begins_with("res://") ? cfg.substr(6) : cfg;
			String full = p_project_dir.path_join(rel);
			if (FileAccess::exists(full)) {
				if (r_script_path) {
					*r_script_path = full;
				}
				return true;
			}
		}
	}

	static const char* const k_candidates[] = {
		"game.lua", "main.lua", "scripts/game.lua", "scripts/main.lua"
	};
	for (size_t i = 0; i < sizeof(k_candidates) / sizeof(k_candidates[0]); i++) {
		String full = p_project_dir.path_join(k_candidates[i]);
		if (FileAccess::exists(full)) {
			if (r_script_path) {
				*r_script_path = full;
			}
			return true;
		}
	}
	return false;
}

static void _clear_previous_project_spawns()
{
	for (uint32_t i = 0; i < s_project_spawned_handles.size(); i++) {
		Node* n = _resolve_node_handle(s_project_spawned_handles[i]);
		if (n && !dynamic_cast<Window*>(n)) {
			if (n->get_parent()) {
				n->get_parent()->remove_child(n);
			}
			memdelete(n);
		}
	}
	s_project_spawned_handles.clear();

	if (Node* ov = _resolve_node_handle(s_overlay_node_handle)) {
		if (ov->get_parent()) {
			ov->get_parent()->remove_child(ov);
		}
		memdelete(ov);
	}
	s_overlay_node_handle = 0;
}

static bool _load_and_run_chunk(const String& p_path, const String& p_source)
{
	if (!s_vm) {
		return false;
	}
	CharString src_utf8 = p_source.utf8();
	String chunk_label = "@" + p_path.get_file();
	CharString label_utf8 = chunk_label.utf8();

	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	if (_vlua_loadbuffer(s_vm, src_utf8.get_data(), (size_t)src_utf8.length(), label_utf8.get_data()) != VLUA_OK) {
		String err = _vlua_tostring(s_vm, -1, "Syntax error");
		fn_lua_settop(s_vm, top0);
		_lua_emit_log("[Lua Syntax Error] (" + p_path.get_file() + "): " + err);
		return false;
	}
	bool ok = _vlua_pcall_with_msgh(s_vm, 0, 0, msgh_idx, p_path.get_file().utf8().get_data());
	fn_lua_settop(s_vm, top0);
	return ok;
}

bool start_project(const String& p_project_dir, Window* p_root, bool p_is_preview)
{
	(void)p_is_preview;
	String entry_path;
	if (!p_root || !project_has_entry_script(p_project_dir, &entry_path)) {
		return false;
	}
	Error err = OK;
	String src = FileAccess::get_file_as_string(entry_path, &err);
	if (err != OK) {
		_lua_emit_log("[Lua Error] Could not read " + entry_path);
		return false;
	}

	// Start with a clean project script state while keeping any already-attached per-node scripts intact
	_clear_previous_project_spawns();
	s_project_script_loaded = false;
	s_active_project_dir = p_project_dir;
	s_active_entry_script = entry_path;
	s_elapsed_time = 0.0;

	if (!_ensure_vm(p_project_dir)) {
		return false;
	}

	// Clear previous global callbacks before evaluating entry script
	static const char* const k_lifecycle_fns[] = {
		"init", "ready", "_ready", "process", "_process",
		"physics_process", "_physics_process", "draw", "_draw", "on_reload"
	};
	for (size_t i = 0; i < sizeof(k_lifecycle_fns) / sizeof(k_lifecycle_fns[0]); i++) {
		fn_lua_pushnil(s_vm);
		_vlua_setglobal(s_vm, k_lifecycle_fns[i]);
	}

	s_project_script_loaded = true;
	if (!_load_and_run_chunk(entry_path, src)) {
		s_project_script_loaded = false;
		return false;
	}

	_call_optional_global_1arg_node("init", "ready", "_ready", p_root);
	_ensure_project_overlay_node(p_root);
	return true;
}

static bool _compile_node_instance_methods(uint64_t p_handle, const String& p_label, const String& p_source);
static void _call_node_instance_method(uint64_t p_handle, const char* p_fn1, const char* p_fn2, bool p_has_dt, double p_dt);

bool reload_project(const String& p_project_dir, Window* p_root, bool p_is_preview)
{
	bool reloaded_any = false;

	// 1. Hot-reload any active per-node .lua scripts from disk in-place (preserving `self` fields!)
	LocalVector<uint64_t> active_handles;
	for (const KeyValue<uint64_t, NodeInstanceEntry>& E : s_node_instances) {
		active_handles.push_back(E.key);
	}
	for (uint32_t i = 0; i < active_handles.size(); i++) {
		uint64_t h = active_handles[i];
		Node* n = _resolve_node_handle(h);
		NodeInstanceEntry* entry = s_node_instances.getptr(h);
		if (!n || !entry || entry->second.second.is_empty()) {
			continue;
		}
		String spath = entry->second.second;
		Error err = OK;
		String src = FileAccess::get_file_as_string(spath, &err);
		if (err != OK) {
			src = FileAccess::get_file_as_string(ProjectSettings::globalize_path(spath), &err);
		}
		if (err == OK && !src.is_empty()) {
			n->set_script_source(src);
			if (_compile_node_instance_methods(h, spath, src)) {
				_call_node_instance_method(h, "on_reload", nullptr, false, 0.0);
				reloaded_any = true;
			}
		}
	}

	// 2. Hot-reload project entry script (game.lua / main.lua)
	String entry_path;
	if (p_root && project_has_entry_script(p_project_dir, &entry_path)) {
		if (!s_vm || !s_project_script_loaded || p_is_preview) {
			return start_project(p_project_dir, p_root, p_is_preview) || reloaded_any;
		}
		Error err = OK;
		String src = FileAccess::get_file_as_string(entry_path, &err);
		if (err != OK) {
			return reloaded_any;
		}

		// Re-run chunk in active VM; if script defines `on_reload(root)`, keep live scene & state;
		// otherwise rebuild spawned nodes cleanly via `init(root)`!
		if (!_load_and_run_chunk(entry_path, src)) {
			return reloaded_any;
		}
		_vlua_getglobal(s_vm, "on_reload");
		bool has_on_reload = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
		_vlua_pop(s_vm, 1);

		if (has_on_reload) {
			_call_optional_global_1arg_node("on_reload", nullptr, nullptr, p_root);
			_ensure_project_overlay_node(p_root);
		} else {
			_clear_previous_project_spawns();
			_call_optional_global_1arg_node("init", "ready", "_ready", p_root);
			_ensure_project_overlay_node(p_root);
		}
		reloaded_any = true;
	}

	return reloaded_any;
}

void process_tick(double p_delta)
{
	if (!s_vm) {
		return;
	}
	s_elapsed_time += p_delta;
	if (s_project_script_loaded) {
		_call_optional_global_dt("process", "_process", p_delta);
		if (Node2D* ov = dynamic_cast<Node2D*>(_resolve_node_handle(s_overlay_node_handle))) {
			ov->queue_redraw();
		}
	}
	s_prev_keys_down = s_curr_keys_down;
	s_curr_keys_down.clear();
}

void physics_tick(double p_delta)
{
	if (!s_vm || !s_project_script_loaded) {
		return;
	}
	_call_optional_global_dt("physics_process", "_physics_process", p_delta);
}

void stop_all()
{
	s_project_script_loaded = false;
	s_active_project_dir = String();
	s_active_entry_script = String();
	s_elapsed_time = 0.0;
	s_project_spawned_handles.clear();
	s_overlay_node_handle = 0;
	s_node_instances.clear();
	s_ptr_to_handle.clear();
	s_handle_to_ptr.clear();
	s_prev_keys_down.clear();
	s_curr_keys_down.clear();

	if (s_vm) {
		fn_lua_close(s_vm);
		s_vm = nullptr;
	}
}

/* -------------------------------------------------------------------------- */
/*                        Per-Node `.lua` Script Support                      */
/* -------------------------------------------------------------------------- */

bool is_lua_node_script(const String& p_script_path, const String& p_script_source)
{
	if (p_script_path.to_lower().ends_with(".lua")) {
		return true;
	}
	String trimmed = p_script_source.strip_edges();
	if (trimmed.begins_with("--")) {
		return true;
	}
	if (trimmed.contains("function ") && trimmed.contains("end")) {
		return true;
	}
	return false;
}

static bool _compile_node_instance_methods(uint64_t p_handle, const String& p_label, const String& p_source)
{
	if (!s_vm) {
		return false;
	}
	Node* node = _resolve_node_handle(p_handle);
	NodeInstanceEntry* entry = s_node_instances.getptr(p_handle);
	if (!node || !entry) {
		return false;
	}

	// Wrap the node script inside `return function(_ENV) ... end` (Lua 5.2+) or `setfenv` compatible
	// loader? Even simpler and 100% unified across Lua 5.1/LuaJIT AND Lua 5.2/5.3/5.4:
	// Support BOTH styles in node scripts:
	//   Style A: `local M = {} function M:ready() ... end return M`
	//   Style B: `function ready(self) ... end function process(self, dt) ... end`
	// By snapshotting the 6 lifecycle names around chunk execution, copying any newly defined
	// lifecycle functions or returned module table methods onto the node's isolated `self` table!
	const int top0 = fn_lua_gettop(s_vm);
	static const char* const k_node_fns[] = {
		"ready", "_ready", "process", "_process",
		"physics_process", "_physics_process", "draw", "_draw", "on_reload"
	};
	constexpr int k_fn_count = (int)(sizeof(k_node_fns) / sizeof(k_node_fns[0]));
	int saved_refs[k_fn_count];
	for (int i = 0; i < k_fn_count; i++) {
		_vlua_getglobal(s_vm, k_node_fns[i]);
		saved_refs[i] = fn_luaL_ref(s_vm, s_lua_registry_idx);
		fn_lua_pushnil(s_vm);
		_vlua_setglobal(s_vm, k_node_fns[i]);
	}

	CharString src_utf8 = p_source.utf8();
	String chunk_name = "@" + (p_label.is_empty() ? node->get_name() : p_label.get_file());
	CharString name_utf8 = chunk_name.utf8();

	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	bool ok = true;
	if (_vlua_loadbuffer(s_vm, src_utf8.get_data(), (size_t)src_utf8.length(), name_utf8.get_data()) != VLUA_OK) {
		String err = _vlua_tostring(s_vm, -1, "Syntax error");
		_lua_emit_log("[Lua Syntax Error] (" + chunk_name.substr(1) + "): " + err);
		ok = false;
	} else {
		int rc = fn_lua_pcallk ? fn_lua_pcallk(s_vm, 0, 1, msgh_idx, 0, nullptr)
							   : fn_lua_pcall51(s_vm, 0, 1, msgh_idx);
		if (rc != VLUA_OK) {
			String err = _vlua_tostring(s_vm, -1, "Runtime error");
			_lua_emit_log("[Lua Error] (" + chunk_name.substr(1) + "): " + err);
			ok = false;
		}
	}

	if (ok) {
		const int ret_idx = fn_lua_gettop(s_vm);
		const bool returned_table = (fn_lua_type(s_vm, ret_idx) == VLUA_TTABLE);

		fn_lua_rawgeti(s_vm, s_lua_registry_idx, entry->first);
		const int self_idx = fn_lua_gettop(s_vm);

		for (int i = 0; i < k_fn_count; i++) {
			bool copied = false;
			if (returned_table) {
				fn_lua_getfield(s_vm, ret_idx, k_node_fns[i]);
				if (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION) {
					fn_lua_setfield(s_vm, self_idx, k_node_fns[i]);
					copied = true;
				} else {
					_vlua_pop(s_vm, 1);
				}
			}
			if (!copied) {
				_vlua_getglobal(s_vm, k_node_fns[i]);
				if (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION) {
					fn_lua_setfield(s_vm, self_idx, k_node_fns[i]);
				} else {
					_vlua_pop(s_vm, 1);
				}
			}
		}

		// Hook CanvasItem draw_callback if node script defines draw / _draw
		if (CanvasItem* ci = dynamic_cast<CanvasItem*>(node)) {
			fn_lua_getfield(s_vm, self_idx, "draw");
			bool has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
			_vlua_pop(s_vm, 1);
			if (!has_draw) {
				fn_lua_getfield(s_vm, self_idx, "_draw");
				has_draw = (fn_lua_type(s_vm, -1) == VLUA_TFUNCTION);
				_vlua_pop(s_vm, 1);
			}
			if (has_draw) {
				ci->draw_callback = &_draw_lua_node_instance;
				ci->queue_redraw();
			}
		}
	}

	// Restore previous globals so project-level game.lua globals are never clobbered!
	for (int i = 0; i < k_fn_count; i++) {
		fn_lua_rawgeti(s_vm, s_lua_registry_idx, saved_refs[i]);
		_vlua_setglobal(s_vm, k_node_fns[i]);
		fn_luaL_unref(s_vm, s_lua_registry_idx, saved_refs[i]);
	}

	fn_lua_settop(s_vm, top0);
	return ok;
}

static bool _ensure_node_instance(Node* p_node)
{
	if (!p_node) {
		return false;
	}
	uint64_t h = _register_node_handle(p_node);
	if (s_node_instances.has(h)) {
		return true;
	}
	String proj_dir = s_active_project_dir.is_empty() ? ProjectSettings::get_resource_path() : s_active_project_dir;
	if (!_ensure_vm(proj_dir)) {
		return false;
	}

	const int top0 = fn_lua_gettop(s_vm);
	fn_lua_createtable(s_vm, 0, 8);
	_push_node(s_vm, p_node);
	fn_lua_pushvalue(s_vm, -1);
	fn_lua_setfield(s_vm, -3, "node");
	fn_lua_setfield(s_vm, -2, "__node_ud");
	fn_lua_getfield(s_vm, s_lua_registry_idx, "Voltaire.NodeSelf");
	fn_lua_setmetatable(s_vm, -2);

	int ref_id = fn_luaL_ref(s_vm, s_lua_registry_idx);
	fn_lua_settop(s_vm, top0);

	s_node_instances[h] = NodeInstanceEntry(ref_id, Pair<bool, String>(false, p_node->get_script_path()));
	return _compile_node_instance_methods(h, p_node->get_script_path(), p_node->get_script_source());
}

static void _call_node_instance_method(uint64_t p_handle, const char* p_fn1, const char* p_fn2, bool p_has_dt, double p_dt)
{
	if (!s_vm) {
		return;
	}
	NodeInstanceEntry* entry = s_node_instances.getptr(p_handle);
	if (!entry) {
		return;
	}
	const int top0 = fn_lua_gettop(s_vm);
	_vlua_push_cfunc(s_vm, &_lua_traceback_msgh);
	const int msgh_idx = fn_lua_gettop(s_vm);

	fn_lua_rawgeti(s_vm, s_lua_registry_idx, entry->first);
	if (fn_lua_type(s_vm, -1) != VLUA_TTABLE) {
		fn_lua_settop(s_vm, top0);
		return;
	}
	const int self_idx = fn_lua_gettop(s_vm);
	const char* picked = p_fn1;
	fn_lua_getfield(s_vm, self_idx, p_fn1);
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION && p_fn2) {
		_vlua_pop(s_vm, 1);
		fn_lua_getfield(s_vm, self_idx, p_fn2);
		picked = p_fn2;
	}
	if (fn_lua_type(s_vm, -1) != VLUA_TFUNCTION) {
		fn_lua_settop(s_vm, top0);
		return;
	}

	fn_lua_pushvalue(s_vm, self_idx);
	int nargs = 1;
	if (p_has_dt) {
		fn_lua_pushnumber(s_vm, p_dt);
		nargs = 2;
	}
	int rc = fn_lua_pcallk ? fn_lua_pcallk(s_vm, nargs, 0, msgh_idx, 0, nullptr)
						   : fn_lua_pcall51(s_vm, nargs, 0, msgh_idx);
	if (rc != VLUA_OK) {
		String err = _vlua_tostring(s_vm, -1, "Runtime error");
		_lua_emit_log(String("[Lua Error] (") + String::utf8(picked) + "): " + err);
	}
	fn_lua_settop(s_vm, top0);
}

void notify_node(Node* p_node, int p_what, double p_delta)
{
	if (!p_node) {
		return;
	}
	if (p_what == Node::NOTIFICATION_EXIT_TREE) {
		if (const uint64_t* hp = s_ptr_to_handle.getptr(p_node)) {
			if (NodeInstanceEntry* entry = s_node_instances.getptr(*hp)) {
				if (s_vm && entry->first >= 0) {
					fn_luaL_unref(s_vm, s_lua_registry_idx, entry->first);
				}
				s_node_instances.erase(*hp);
			}
		}
		return;
	}

	if (!_ensure_node_instance(p_node)) {
		return;
	}
	const uint64_t* hp = s_ptr_to_handle.getptr(p_node);
	if (!hp) {
		return;
	}
	NodeInstanceEntry* entry = s_node_instances.getptr(*hp);
	if (!entry) {
		return;
	}

	if (!entry->second.first) {
		entry->second.first = true;
		_call_node_instance_method(*hp, "ready", "_ready", false, 0.0);
	}

	if (SceneTree::is_editor_preview()) {
		return;
	}

	if (p_what == Node::NOTIFICATION_PROCESS) {
		_call_node_instance_method(*hp, "process", "_process", true, p_delta);
		if (CanvasItem* ci = dynamic_cast<CanvasItem*>(p_node)) {
			if (ci->draw_callback == &_draw_lua_node_instance) {
				ci->queue_redraw();
			}
		}
	} else if (p_what == Node::NOTIFICATION_PHYSICS_PROCESS) {
		_call_node_instance_method(*hp, "physics_process", "_physics_process", true, p_delta);
	}
}

void on_node_destroyed(Node* p_node)
{
	if (!p_node) {
		return;
	}
	uint64_t* hp = s_ptr_to_handle.getptr(p_node);
	if (!hp) {
		return;
	}
	uint64_t h = *hp;
	if (NodeInstanceEntry* entry = s_node_instances.getptr(h)) {
		if (s_vm && entry->first >= 0) {
			fn_luaL_unref(s_vm, s_lua_registry_idx, entry->first);
		}
		s_node_instances.erase(h);
	}
	if (s_overlay_node_handle == h) {
		s_overlay_node_handle = 0;
	}
	s_handle_to_ptr.erase(h);
	s_ptr_to_handle.erase(p_node);
}

#else // Production Release builds (no TOOLS_ENABLED / DEBUG_ENABLED) or Web

bool is_available() { return false; }
String get_loaded_library_name() { return String(); }
bool project_has_entry_script(const String&, String*) { return false; }
bool start_project(const String&, Window*, bool) { return false; }
bool reload_project(const String&, Window*, bool) { return false; }
void process_tick(double) {}
void physics_tick(double) {}
void stop_all() {}
bool is_lua_node_script(const String&, const String&) { return false; }
void notify_node(Node*, int, double) {}
void on_node_destroyed(Node*) {}

#endif

} // namespace LuaScripting
