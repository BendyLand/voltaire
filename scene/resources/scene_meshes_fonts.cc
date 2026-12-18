/**************************************************************************/
/*  scene_meshes_fonts.cc                                                 */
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

// ---------------------------------------------------------------------------
// MeshConvexDecompositionSettings
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// MultiMesh
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// MeshDataTool
// ---------------------------------------------------------------------------

class MeshDataTool : public RefCounted
{
	uint64_t format = 0;

	using Vertex = FlatTuple<Vector3, Color, Vector3, Plane, Vector2, Vector2, Vector<int>, Vector<float>, Vector<int>, Vector<int>>;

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
	return tuple_get<0>(vertices[p_idx]);
}

void MeshDataTool::set_vertex(int p_idx, const Vector3& p_vertex)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	tuple_get<0>(vertices.write[p_idx]) = p_vertex;
}

Vector3 MeshDataTool::get_vertex_normal(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector3());
	return tuple_get<2>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_normal(int p_idx, const Vector3& p_normal)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	tuple_get<2>(vertices.write[p_idx]) = p_normal;
	format |= Mesh::ARRAY_FORMAT_NORMAL;
}

Plane MeshDataTool::get_vertex_tangent(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Plane());
	return tuple_get<3>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_tangent(int p_idx, const Plane& p_tangent)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	tuple_get<3>(vertices.write[p_idx]) = p_tangent;
	format |= Mesh::ARRAY_FORMAT_TANGENT;
}

Vector2 MeshDataTool::get_vertex_uv(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector2());
	return tuple_get<4>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_uv(int p_idx, const Vector2& p_uv)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	tuple_get<4>(vertices.write[p_idx]) = p_uv;
	format |= Mesh::ARRAY_FORMAT_TEX_UV;
}

Vector2 MeshDataTool::get_vertex_uv2(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector2());
	return tuple_get<5>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_uv2(int p_idx, const Vector2& p_uv2)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	tuple_get<5>(vertices.write[p_idx]) = p_uv2;
	format |= Mesh::ARRAY_FORMAT_TEX_UV2;
}

Color MeshDataTool::get_vertex_color(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Color());
	return tuple_get<1>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_color(int p_idx, const Color& p_color)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	tuple_get<1>(vertices.write[p_idx]) = p_color;
	format |= Mesh::ARRAY_FORMAT_COLOR;
}

Vector<int> MeshDataTool::get_vertex_bones(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector<int>());
	return tuple_get<6>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_bones(int p_idx, const Vector<int>& p_bones)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	ERR_FAIL_COND(p_bones.size() != 4);
	tuple_get<6>(vertices.write[p_idx]) = p_bones;
	format |= Mesh::ARRAY_FORMAT_BONES;
}

Vector<float> MeshDataTool::get_vertex_weights(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector<float>());
	return tuple_get<7>(vertices[p_idx]);
}

void MeshDataTool::set_vertex_weights(int p_idx, const Vector<float>& p_weights)
{
	ERR_FAIL_INDEX(p_idx, vertices.size());
	ERR_FAIL_COND(p_weights.size() != 4);
	tuple_get<7>(vertices.write[p_idx]) = p_weights;
	format |= Mesh::ARRAY_FORMAT_WEIGHTS;
}

Vector<int> MeshDataTool::get_vertex_edges(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector<int>());
	return tuple_get<8>(vertices[p_idx]);
}

Vector<int> MeshDataTool::get_vertex_faces(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, vertices.size(), Vector<int>());
	return tuple_get<9>(vertices[p_idx]);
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
	Vector3 v0 = tuple_get<0>(vertices[faces[p_face].first[0]]);
	Vector3 v1 = tuple_get<0>(vertices[faces[p_face].first[1]]);
	Vector3 v2 = tuple_get<0>(vertices[faces[p_face].first[2]]);

	return Plane(v0, v1, v2).normal;
}

Ref<Material> MeshDataTool::get_material() const { return material; }

void MeshDataTool::set_material(const Ref<Material>& p_material) { material = p_material; }

MeshDataTool::MeshDataTool() { clear(); }

Error MeshDataTool::commit_to_surface(const Ref<ArrayMesh>& p_mesh, uint64_t p_compression_flags)
{
	(void)p_mesh;
	(void)p_compression_flags;
	return OK;
}

#ifndef DISABLE_DEPRECATED
Error MeshDataTool::commit_to_surface_bind_compat_81138(const Ref<ArrayMesh>& p_mesh)
{
	return commit_to_surface(p_mesh, 0);
}

void MeshDataTool::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

// ---------------------------------------------------------------------------
// SurfaceTool
// ---------------------------------------------------------------------------

#define EQ_VERTEX_DIST 0.00001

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

void SurfaceTool::_create_list(const Ref<Mesh>& p_existing, int p_surface,
	LocalVector<SurfaceTool::Vertex>* r_vertex, LocalVector<int>* r_index, uint64_t& lformat)
{
	(void)p_existing;
	(void)p_surface;
	(void)r_vertex;
	(void)r_index;
	(void)lformat;
}

Ref<ArrayMesh> SurfaceTool::commit(const Ref<ArrayMesh>& p_existing, uint64_t p_compress_flags)
{
	(void)p_compress_flags;
	return p_existing;
}

#ifdef EQ_VERTEX_DIST
#undef EQ_VERTEX_DIST
#endif

// ---------------------------------------------------------------------------
// Mesh
// ---------------------------------------------------------------------------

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

bool (*array_mesh_lightmap_unwrap_callback)(float p_texel_size, const float* p_vertices,
	const float* p_normals, int p_vertex_count, const int* p_indices, int p_index_count,
	const uint8_t* p_cache_data, bool* r_use_cache, uint8_t** r_mesh_cache, int* r_mesh_cache_size,
	float** r_uv, int** r_vertex, int* r_vertex_count, int** r_index, int* r_index_count,
	int* r_size_hint_x, int* r_size_hint_y) = nullptr;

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
	placeholder.instantiate(KIND_PLACEHOLDER);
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

int Mesh::get_builtin_bind_pose_count() const
{
	if (kind == KIND_PRIMITIVE && prim_data) {
		switch (prim_data->mesh_type) {
		case MESH_TUBE_TRAIL:
		case MESH_RIBBON_TRAIL:
			return prim_data->trail_sections + 1;
		default:
			return 0;
		}
	}
	return 0;
}

Transform3D Mesh::get_builtin_bind_pose(int p_index) const
{
	if (kind == KIND_PRIMITIVE && prim_data) {
		switch (prim_data->mesh_type) {
		case MESH_TUBE_TRAIL:
		case MESH_RIBBON_TRAIL: {
			float depth = prim_data->trail_section_length * prim_data->trail_sections;
			Transform3D xform;
			xform.origin.y = depth / 2.0f - prim_data->trail_section_length * float(p_index);
			xform.origin.y = -xform.origin.y; // bind is an inverse transform, so negate y
			return xform;
		}
		default:
			return Transform3D();
		}
	}
	return Transform3D();
}

Mesh::Mesh(Kind p_kind) : kind(p_kind)
{
	switch (kind) {
	case KIND_ARRAY: {
		array_data = memnew(ArrayData);
	} break;
	case KIND_PRIMITIVE: {
		prim_data = memnew(PrimitiveData);
		if (Renderer::data) {
			prim_data->mesh = Renderer::mesh_create();
		}
		_apply_mesh_type_defaults(MESH_BOX);
	} break;
	case KIND_IMMEDIATE: {
		imm_data = memnew(ImmediateData);
		if (Renderer::data) {
			imm_data->mesh = Renderer::mesh_create();
		}
	} break;
	case KIND_PLACEHOLDER: {
		placeholder_data = memnew(PlaceholderData);
		if (Renderer::data) {
			placeholder_data->rid = Renderer::mesh_create();
		}
	} break;
	}
}

Mesh::Mesh(MeshType p_primitive_type) : kind(KIND_PRIMITIVE)
{
	prim_data = memnew(PrimitiveData);
	if (Renderer::data) {
		prim_data->mesh = Renderer::mesh_create();
	}
	_apply_mesh_type_defaults(p_primitive_type);
}

Mesh::~Mesh()
{
	if (array_data) {
		if (array_data->mesh.is_valid() && Renderer::data) {
			Renderer::free_rid(array_data->mesh);
		}
		memdelete(array_data);
		array_data = nullptr;
	}
	if (placeholder_data) {
		if (placeholder_data->rid.is_valid() && Renderer::data) {
			Renderer::free_rid(placeholder_data->rid);
		}
		memdelete(placeholder_data);
		placeholder_data = nullptr;
	}
	if (imm_data) {
		if (imm_data->mesh.is_valid() && Renderer::data) {
			Renderer::free_rid(imm_data->mesh);
		}
		memdelete(imm_data);
		imm_data = nullptr;
	}
	if (prim_data) {
		if (prim_data->mesh.is_valid() && Renderer::data) {
			Renderer::free_rid(prim_data->mesh);
			prim_data->mesh = RID();
		}
		if (prim_data->text_state) {
			if ((prim_data->text_state->lines_rid.size() > 0 ||
					prim_data->text_state->text_rid.is_valid()) &&
				(TS != nullptr)) {
				for (int i = 0; i < prim_data->text_state->lines_rid.size(); i++) {
					TS->free_rid(prim_data->text_state->lines_rid[i]);
				}
				if (prim_data->text_state->text_rid.is_valid()) {
					TS->free_rid(prim_data->text_state->text_rid);
				}
			}
			prim_data->text_state->lines_rid.clear();
			memdelete(prim_data->text_state);
			prim_data->text_state = nullptr;
		}
		memdelete(prim_data);
		prim_data = nullptr;
	}
}

void Mesh::_set_blend_shape_names(const PackedStringArray& p_names)
{
	ERR_FAIL_NULL(array_data);
	ERR_FAIL_COND(array_data->surfaces.size() > 0);

	array_data->blend_shapes.resize(p_names.size());
	for (int i = 0; i < p_names.size(); i++) {
		array_data->blend_shapes.write[i] = p_names[i];
	}

	if (array_data->mesh.is_valid()) {
		Renderer::mesh_set_blend_shape_count(array_data->mesh, array_data->blend_shapes.size());
	}
}

PackedStringArray Mesh::_get_blend_shape_names() const
{
	PackedStringArray sarr;
	if (!array_data) {
		return sarr;
	}
	sarr.resize(array_data->blend_shapes.size());
	for (int i = 0; i < array_data->blend_shapes.size(); i++) {
		sarr.write[i] = array_data->blend_shapes[i];
	}
	return sarr;
}

void Mesh::_create_if_empty() const
{
	if (array_data && !array_data->mesh.is_valid()) {
		array_data->mesh = Renderer::mesh_create();
		Renderer::mesh_set_blend_shape_mode(
			array_data->mesh, (RSE::BlendShapeMode)array_data->blend_shape_mode);
		Renderer::mesh_set_blend_shape_count(array_data->mesh, array_data->blend_shapes.size());
		Renderer::mesh_set_path(array_data->mesh, get_path());
	}
}

void Mesh::reset_state()
{
	if (kind == KIND_ARRAY && array_data) {
		clear_surfaces();
		clear_blend_shapes();
		array_data->aabb = AABB();
		array_data->blend_shape_mode = BLEND_SHAPE_MODE_RELATIVE;
		array_data->custom_aabb = AABB();
	}
}

void Mesh::reload_from_file() {}

void Mesh::_recompute_aabb()
{
	if (!array_data) {
		return;
	}
	array_data->aabb = AABB();
	for (int i = 0; i < array_data->surfaces.size(); i++) {
		if (i == 0) {
			array_data->aabb = array_data->surfaces[i].aabb;
		}
		else {
			array_data->aabb.merge_with(array_data->surfaces[i].aabb);
		}
	}
}

int Mesh::get_surface_count() const
{
	switch (kind) {
	case KIND_ARRAY:
		return array_data ? array_data->surfaces.size() : 0;
	case KIND_PRIMITIVE:
		if (!prim_data) {
			return 0;
		}
		if (prim_data->pending_request) {
			_update_primitive();
		}
		return 1;
	case KIND_IMMEDIATE:
		return imm_data ? imm_data->surfaces.size() : 0;
	case KIND_PLACEHOLDER:
		return 0;
	}
	return 0;
}

void Mesh::add_blend_shape(const String& p_name)
{
	ERR_FAIL_NULL(array_data);
	ERR_FAIL_COND_MSG(array_data->surfaces.size(),
		"Can't add a shape key count if surfaces are already created.");

	String shape_name = p_name;
	if (array_data->blend_shapes.has(shape_name)) {
		int count = 2;
		do {
			shape_name = String(p_name) + " " + itos(count);
			count++;
		} while (array_data->blend_shapes.has(shape_name));
	}

	array_data->blend_shapes.push_back(shape_name);

	if (array_data->mesh.is_valid()) {
		Renderer::mesh_set_blend_shape_count(array_data->mesh, array_data->blend_shapes.size());
	}
}

int Mesh::get_blend_shape_count() const
{
	return (kind == KIND_ARRAY && array_data) ? array_data->blend_shapes.size() : 0;
}

String Mesh::get_blend_shape_name(int p_index) const
{
	if (kind != KIND_ARRAY || !array_data) {
		return String();
	}
	ERR_FAIL_INDEX_V(p_index, array_data->blend_shapes.size(), String());
	return array_data->blend_shapes[p_index];
}

void Mesh::set_blend_shape_name(int p_index, const String& p_name)
{
	if (kind != KIND_ARRAY || !array_data) {
		return;
	}
	ERR_FAIL_INDEX(p_index, array_data->blend_shapes.size());

	String shape_name = p_name;
	int found = array_data->blend_shapes.find(shape_name);
	if (found != -1 && found != p_index) {
		int count = 2;
		do {
			shape_name = String(p_name) + " " + itos(count);
			count++;
		} while (array_data->blend_shapes.has(shape_name));
	}

	array_data->blend_shapes.write[p_index] = shape_name;
}

void Mesh::clear_blend_shapes()
{
	ERR_FAIL_NULL(array_data);
	ERR_FAIL_COND_MSG(array_data->surfaces.size(),
		"Can't set shape key count if surfaces are already created.");

	array_data->blend_shapes.clear();

	if (array_data->mesh.is_valid()) {
		Renderer::mesh_set_blend_shape_count(array_data->mesh, 0);
	}
}

void Mesh::set_blend_shape_mode(BlendShapeMode p_mode)
{
	ERR_FAIL_NULL(array_data);
	array_data->blend_shape_mode = p_mode;
	if (array_data->mesh.is_valid()) {
		Renderer::mesh_set_blend_shape_mode(array_data->mesh, (RSE::BlendShapeMode)p_mode);
	}
}

Mesh::BlendShapeMode Mesh::get_blend_shape_mode() const
{
	return array_data ? array_data->blend_shape_mode : BLEND_SHAPE_MODE_RELATIVE;
}

int Mesh::surface_get_array_len(int p_idx) const
{
	switch (kind) {
	case KIND_ARRAY:
		ERR_FAIL_NULL_V(array_data, -1);
		ERR_FAIL_INDEX_V(p_idx, array_data->surfaces.size(), -1);
		return array_data->surfaces[p_idx].array_length;
	case KIND_PRIMITIVE:
		ERR_FAIL_NULL_V(prim_data, -1);
		ERR_FAIL_INDEX_V(p_idx, 1, -1);
		if (prim_data->pending_request) {
			_update_primitive();
		}
		return prim_data->array_len;
	case KIND_IMMEDIATE:
		ERR_FAIL_NULL_V(imm_data, -1);
		ERR_FAIL_INDEX_V(p_idx, int(imm_data->surfaces.size()), -1);
		return imm_data->surfaces[p_idx].array_len;
	case KIND_PLACEHOLDER:
		return 0;
	}
	return 0;
}

int Mesh::surface_get_array_index_len(int p_idx) const
{
	switch (kind) {
	case KIND_ARRAY:
		ERR_FAIL_NULL_V(array_data, -1);
		ERR_FAIL_INDEX_V(p_idx, array_data->surfaces.size(), -1);
		return array_data->surfaces[p_idx].index_array_length;
	case KIND_PRIMITIVE:
		ERR_FAIL_NULL_V(prim_data, -1);
		ERR_FAIL_INDEX_V(p_idx, 1, -1);
		if (prim_data->pending_request) {
			_update_primitive();
		}
		return prim_data->index_array_len;
	case KIND_IMMEDIATE:
	case KIND_PLACEHOLDER:
		return 0;
	}
	return 0;
}

uint32_t Mesh::surface_get_format(int p_idx) const
{
	switch (kind) {
	case KIND_ARRAY:
		ERR_FAIL_NULL_V(array_data, 0);
		ERR_FAIL_INDEX_V(p_idx, array_data->surfaces.size(), 0);
		return array_data->surfaces[p_idx].format;
	case KIND_PRIMITIVE: {
		ERR_FAIL_NULL_V(prim_data, 0);
		ERR_FAIL_INDEX_V(p_idx, 1, 0);
		uint64_t mesh_format = RSE::ARRAY_FORMAT_VERTEX | RSE::ARRAY_FORMAT_NORMAL |
							   RSE::ARRAY_FORMAT_TANGENT | RSE::ARRAY_FORMAT_TEX_UV |
							   RSE::ARRAY_FORMAT_INDEX;
		if (prim_data->add_uv2) {
			mesh_format |= RSE::ARRAY_FORMAT_TEX_UV2;
		}
		return mesh_format;
	}
	case KIND_IMMEDIATE:
		ERR_FAIL_NULL_V(imm_data, 0);
		ERR_FAIL_INDEX_V(p_idx, int(imm_data->surfaces.size()), 0);
		return imm_data->surfaces[p_idx].format;
	case KIND_PLACEHOLDER:
		return 0;
	}
	return 0;
}

Mesh::PrimitiveType Mesh::surface_get_primitive_type(int p_idx) const
{
	switch (kind) {
	case KIND_ARRAY:
		ERR_FAIL_NULL_V(array_data, PRIMITIVE_LINES);
		ERR_FAIL_INDEX_V(p_idx, array_data->surfaces.size(), PRIMITIVE_LINES);
		return array_data->surfaces[p_idx].primitive;
	case KIND_PRIMITIVE:
		return prim_data ? prim_data->primitive_type : PRIMITIVE_TRIANGLES;
	case KIND_IMMEDIATE:
		ERR_FAIL_NULL_V(imm_data, PRIMITIVE_MAX);
		ERR_FAIL_INDEX_V(p_idx, int(imm_data->surfaces.size()), PRIMITIVE_MAX);
		return imm_data->surfaces[p_idx].primitive;
	case KIND_PLACEHOLDER:
		return PRIMITIVE_TRIANGLES;
	}
	return PRIMITIVE_TRIANGLES;
}

void Mesh::surface_set_material(int p_idx, const Ref<Material>& p_material)
{
	switch (kind) {
	case KIND_ARRAY: {
		ERR_FAIL_NULL(array_data);
		ERR_FAIL_INDEX(p_idx, array_data->surfaces.size());
		if (array_data->surfaces[p_idx].material == p_material) {
			return;
		}
		array_data->surfaces.write[p_idx].material = p_material;
		Renderer::mesh_surface_set_material(
			array_data->mesh, p_idx, p_material.is_null() ? RID() : p_material->get_rid());
		emit_changed();
	} break;
	case KIND_PRIMITIVE: {
		ERR_FAIL_INDEX(p_idx, 1);
		set_material(p_material);
	} break;
	case KIND_IMMEDIATE: {
		ERR_FAIL_NULL(imm_data);
		ERR_FAIL_INDEX(p_idx, int(imm_data->surfaces.size()));
		imm_data->surfaces[p_idx].material = p_material;
		RID mat;
		if (p_material.is_valid()) {
			mat = p_material->get_rid();
		}
		Renderer::mesh_surface_set_material(imm_data->mesh, p_idx, mat);
	} break;
	case KIND_PLACEHOLDER:
		break;
	}
}

Ref<Material> Mesh::surface_get_material(int p_idx) const
{
	switch (kind) {
	case KIND_ARRAY:
		ERR_FAIL_NULL_V(array_data, Ref<Material>());
		ERR_FAIL_INDEX_V(p_idx, array_data->surfaces.size(), Ref<Material>());
		return array_data->surfaces[p_idx].material;
	case KIND_PRIMITIVE:
		ERR_FAIL_NULL_V(prim_data, Ref<Material>());
		ERR_FAIL_INDEX_V(p_idx, 1, nullptr);
		return prim_data->material;
	case KIND_IMMEDIATE:
		ERR_FAIL_NULL_V(imm_data, Ref<Material>());
		ERR_FAIL_INDEX_V(p_idx, int(imm_data->surfaces.size()), Ref<Material>());
		return imm_data->surfaces[p_idx].material;
	case KIND_PLACEHOLDER:
		return Ref<Material>();
	}
	return Ref<Material>();
}

int Mesh::surface_find_by_name(const String& p_name) const
{
	if (!array_data) {
		return -1;
	}
	for (int i = 0; i < array_data->surfaces.size(); i++) {
		if (array_data->surfaces[i].name == p_name) {
			return i;
		}
	}
	return -1;
}

void Mesh::surface_set_name(int p_idx, const String& p_name)
{
	ERR_FAIL_NULL(array_data);
	ERR_FAIL_INDEX(p_idx, array_data->surfaces.size());
	array_data->surfaces.write[p_idx].name = p_name;
	emit_changed();
}

String Mesh::surface_get_name(int p_idx) const
{
	ERR_FAIL_NULL_V(array_data, String());
	ERR_FAIL_INDEX_V(p_idx, array_data->surfaces.size(), String());
	return array_data->surfaces[p_idx].name;
}

void Mesh::surface_update_vertex_region(
	int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
	ERR_FAIL_NULL(array_data);
	ERR_FAIL_INDEX(p_surface, array_data->surfaces.size());
	Renderer::mesh_surface_update_vertex_region(array_data->mesh, p_surface, p_offset, p_data);
	emit_changed();
}

void Mesh::surface_update_attribute_region(
	int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
	ERR_FAIL_NULL(array_data);
	ERR_FAIL_INDEX(p_surface, array_data->surfaces.size());
	Renderer::mesh_surface_update_attribute_region(array_data->mesh, p_surface, p_offset, p_data);
	emit_changed();
}

void Mesh::surface_update_skin_region(
	int p_surface, int p_offset, const Vector<uint8_t>& p_data)
{
	ERR_FAIL_NULL(array_data);
	ERR_FAIL_INDEX(p_surface, array_data->surfaces.size());
	Renderer::mesh_surface_update_skin_region(array_data->mesh, p_surface, p_offset, p_data);
	emit_changed();
}

void Mesh::surface_set_custom_aabb(int p_idx, const AABB& p_aabb)
{
	ERR_FAIL_NULL(array_data);
	ERR_FAIL_INDEX(p_idx, array_data->surfaces.size());
	array_data->surfaces.write[p_idx].aabb = p_aabb;
	emit_changed();
}

RID Mesh::get_rid() const
{
	switch (kind) {
	case KIND_ARRAY:
		_create_if_empty();
		return array_data ? array_data->mesh : RID();
	case KIND_PRIMITIVE:
		if (!prim_data) {
			return RID();
		}
		if (prim_data->pending_request) {
			_update_primitive();
		}
		return prim_data->mesh;
	case KIND_IMMEDIATE:
		return imm_data ? imm_data->mesh : RID();
	case KIND_PLACEHOLDER:
		return placeholder_data ? placeholder_data->rid : RID();
	}
	return RID();
}

AABB Mesh::get_aabb() const
{
	switch (kind) {
	case KIND_ARRAY:
		return array_data ? array_data->aabb : AABB();
	case KIND_PRIMITIVE:
		if (!prim_data) {
			return AABB();
		}
		if (prim_data->pending_request) {
			_update_primitive();
		}
		return prim_data->aabb;
	case KIND_IMMEDIATE: {
		AABB aabb;
		if (imm_data) {
			for (uint32_t i = 0; i < imm_data->surfaces.size(); i++) {
				if (i == 0) {
					aabb = imm_data->surfaces[i].aabb;
				}
				else {
					aabb = aabb.merge(imm_data->surfaces[i].aabb);
				}
			}
		}
		return aabb;
	}
	case KIND_PLACEHOLDER:
		return placeholder_data ? placeholder_data->aabb : AABB();
	}
	return AABB();
}

void Mesh::set_aabb(const AABB& p_aabb)
{
	if (placeholder_data) {
		placeholder_data->aabb = p_aabb;
	}
}

void Mesh::clear_surfaces()
{
	if (kind == KIND_ARRAY && array_data) {
		if (!array_data->mesh.is_valid()) {
			return;
		}
		Renderer::mesh_clear(array_data->mesh);
		array_data->surfaces.clear();
		array_data->aabb = AABB();
	}
	else if (kind == KIND_IMMEDIATE && imm_data) {
		Renderer::mesh_clear(imm_data->mesh);
		imm_data->surfaces.clear();
		imm_data->surface_active = false;
		imm_data->colors.clear();
		imm_data->normals.clear();
		imm_data->tangents.clear();
		imm_data->uvs.clear();
		imm_data->uv2s.clear();
		imm_data->vertices.clear();
		imm_data->uses_colors = false;
		imm_data->uses_normals = false;
		imm_data->uses_tangents = false;
		imm_data->uses_uvs = false;
		imm_data->uses_uv2s = false;
	}
}

void Mesh::set_custom_aabb(const AABB& p_custom)
{
	if (kind == KIND_ARRAY && array_data) {
		_create_if_empty();
		array_data->custom_aabb = p_custom;
		Renderer::mesh_set_custom_aabb(array_data->mesh, array_data->custom_aabb);
		emit_changed();
	}
	else if (kind == KIND_PRIMITIVE && prim_data) {
		if (p_custom.is_equal_approx(prim_data->custom_aabb)) {
			return;
		}
		prim_data->custom_aabb = p_custom;
		if (prim_data->mesh.is_valid()) {
			Renderer::mesh_set_custom_aabb(prim_data->mesh, prim_data->custom_aabb);
		}
		emit_changed();
	}
}

AABB Mesh::get_custom_aabb() const
{
	if (kind == KIND_ARRAY && array_data) {
		return array_data->custom_aabb;
	}
	if (kind == KIND_PRIMITIVE && prim_data) {
		return prim_data->custom_aabb;
	}
	return AABB();
}

void Mesh::regen_normal_maps()
{
	if (!array_data || array_data->surfaces.is_empty()) {
		return;
	}
	Vector<Ref<SurfaceTool>> surfs;
	Vector<uint64_t> formats;
	for (int i = 0; i < get_surface_count(); i++) {
		Ref<SurfaceTool> st = memnew(SurfaceTool);
		st->create_from(Ref<Mesh>(this), i);
		surfs.push_back(st);
		formats.push_back(surface_get_format(i));
	}

	clear_surfaces();

	for (int i = 0; i < surfs.size(); i++) {
		surfs.write[i]->generate_tangents();
		surfs.write[i]->commit(Ref<Mesh>(this), formats[i]);
	}
}

Error Mesh::lightmap_unwrap(const Transform3D& p_base_transform, float p_texel_size)
{
	Vector<uint8_t> null_cache;
	return lightmap_unwrap_cached(p_base_transform, p_texel_size, null_cache, null_cache, false);
}

Error Mesh::lightmap_unwrap_cached(const Transform3D& p_base_transform, float p_texel_size,
	const Vector<uint8_t>& p_src_cache, Vector<uint8_t>& r_dst_cache, bool p_generate_cache)
{
	return OK;
}

void Mesh::set_shadow_mesh(const Ref<Mesh>& p_mesh)
{
	ERR_FAIL_NULL(array_data);
	ERR_FAIL_COND_MSG(p_mesh == this, "Cannot set a mesh as its own shadow mesh.");
	array_data->shadow_mesh = p_mesh;
	if (array_data->shadow_mesh.is_valid()) {
		Renderer::mesh_set_shadow_mesh(array_data->mesh, array_data->shadow_mesh->get_rid());
	}
	else {
		Renderer::mesh_set_shadow_mesh(array_data->mesh, RID());
	}
}

Ref<Mesh> Mesh::get_shadow_mesh() const
{
	return array_data ? array_data->shadow_mesh : Ref<Mesh>();
}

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

// Immediate mesh methods.

void Mesh::surface_begin(PrimitiveType p_primitive, const Ref<Material>& p_material)
{
	ERR_FAIL_NULL(imm_data);
	ERR_FAIL_COND_MSG(imm_data->surface_active, "Already creating a new surface.");
	imm_data->active_surface_data.primitive = p_primitive;
	imm_data->active_surface_data.material = p_material;
	imm_data->surface_active = true;
}

void Mesh::surface_set_color(const Color& p_color)
{
	ERR_FAIL_NULL(imm_data);
	ERR_FAIL_COND_MSG(!imm_data->surface_active, "Not creating any surface. Use surface_begin() to do it.");

	if (!imm_data->uses_colors) {
		imm_data->colors.resize(imm_data->vertices.size());
		for (Color& color : imm_data->colors) {
			color = p_color;
		}
		imm_data->uses_colors = true;
	}
	imm_data->current_color = p_color;
}

void Mesh::surface_set_normal(const Vector3& p_normal)
{
	ERR_FAIL_NULL(imm_data);
	ERR_FAIL_COND_MSG(!imm_data->surface_active, "Not creating any surface. Use surface_begin() to do it.");

	if (!imm_data->uses_normals) {
		imm_data->normals.resize(imm_data->vertices.size());
		for (Vector3& normal : imm_data->normals) {
			normal = p_normal;
		}
		imm_data->uses_normals = true;
	}
	imm_data->current_normal = p_normal;
}

void Mesh::surface_set_tangent(const Plane& p_tangent)
{
	ERR_FAIL_NULL(imm_data);
	ERR_FAIL_COND_MSG(!imm_data->surface_active, "Not creating any surface. Use surface_begin() to do it.");
	if (!imm_data->uses_tangents) {
		imm_data->tangents.resize(imm_data->vertices.size());
		for (Plane& tangent : imm_data->tangents) {
			tangent = p_tangent;
		}
		imm_data->uses_tangents = true;
	}
	imm_data->current_tangent = p_tangent;
}

void Mesh::surface_set_uv(const Vector2& p_uv)
{
	ERR_FAIL_NULL(imm_data);
	ERR_FAIL_COND_MSG(!imm_data->surface_active, "Not creating any surface. Use surface_begin() to do it.");
	if (!imm_data->uses_uvs) {
		imm_data->uvs.resize(imm_data->vertices.size());
		for (Vector2& uv : imm_data->uvs) {
			uv = p_uv;
		}
		imm_data->uses_uvs = true;
	}
	imm_data->current_uv = p_uv;
}

void Mesh::surface_set_uv2(const Vector2& p_uv2)
{
	ERR_FAIL_NULL(imm_data);
	ERR_FAIL_COND_MSG(!imm_data->surface_active, "Not creating any surface. Use surface_begin() to do it.");
	if (!imm_data->uses_uv2s) {
		imm_data->uv2s.resize(imm_data->vertices.size());
		for (Vector2& uv : imm_data->uv2s) {
			uv = p_uv2;
		}
		imm_data->uses_uv2s = true;
	}
	imm_data->current_uv2 = p_uv2;
}

void Mesh::surface_add_vertex(const Vector3& p_vertex)
{
	ERR_FAIL_NULL(imm_data);
	ERR_FAIL_COND_MSG(!imm_data->surface_active, "Not creating any surface. Use surface_begin() to do it.");
	ERR_FAIL_COND_MSG(imm_data->vertices.size() && imm_data->active_surface_data.vertex_2d,
		"Can't mix 2D and 3D vertices in a surface.");

	if (imm_data->uses_colors) {
		imm_data->colors.push_back(imm_data->current_color);
	}
	if (imm_data->uses_normals) {
		imm_data->normals.push_back(imm_data->current_normal);
	}
	if (imm_data->uses_tangents) {
		imm_data->tangents.push_back(imm_data->current_tangent);
	}
	if (imm_data->uses_uvs) {
		imm_data->uvs.push_back(imm_data->current_uv);
	}
	if (imm_data->uses_uv2s) {
		imm_data->uv2s.push_back(imm_data->current_uv2);
	}
	imm_data->vertices.push_back(p_vertex);
}

void Mesh::surface_add_vertex_2d(const Vector2& p_vertex)
{
	ERR_FAIL_NULL(imm_data);
	ERR_FAIL_COND_MSG(!imm_data->surface_active, "Not creating any surface. Use surface_begin() to do it.");
	ERR_FAIL_COND_MSG(imm_data->vertices.size() && !imm_data->active_surface_data.vertex_2d,
		"Can't mix 2D and 3D vertices in a surface.");

	if (imm_data->uses_colors) {
		imm_data->colors.push_back(imm_data->current_color);
	}
	if (imm_data->uses_normals) {
		imm_data->normals.push_back(imm_data->current_normal);
	}
	if (imm_data->uses_tangents) {
		imm_data->tangents.push_back(imm_data->current_tangent);
	}
	if (imm_data->uses_uvs) {
		imm_data->uvs.push_back(imm_data->current_uv);
	}
	if (imm_data->uses_uv2s) {
		imm_data->uv2s.push_back(imm_data->current_uv2);
	}
	imm_data->vertices.push_back(Vector3(p_vertex.x, p_vertex.y, 0));
	imm_data->active_surface_data.vertex_2d = true;
}

void Mesh::surface_end()
{
	ERR_FAIL_NULL(imm_data);
	ERR_FAIL_COND_MSG(!imm_data->surface_active, "Not creating any surface. Use surface_begin() to do it.");
	ERR_FAIL_COND_MSG(imm_data->vertices.is_empty(), "No vertices were added, surface can't be created.");

	const Vector3 SMALL_VEC3 = Vector3(CMP_EPSILON, CMP_EPSILON, CMP_EPSILON);
	uint64_t format = ARRAY_FORMAT_VERTEX | ARRAY_FLAG_FORMAT_CURRENT_VERSION;

	uint32_t vertex_stride = 0;
	if (imm_data->active_surface_data.vertex_2d) {
		format |= ARRAY_FLAG_USE_2D_VERTICES;
		vertex_stride = sizeof(float) * 2;
	}
	else {
		vertex_stride = sizeof(float) * 3;
	}
	uint32_t normal_tangent_stride = 0;
	uint32_t normal_offset = 0;
	if (imm_data->uses_normals) {
		format |= ARRAY_FORMAT_NORMAL;
		normal_offset = vertex_stride * imm_data->vertices.size();
		normal_tangent_stride += sizeof(uint32_t);
	}
	uint32_t tangent_offset = 0;
	if (imm_data->uses_tangents || imm_data->uses_normals) {
		format |= ARRAY_FORMAT_TANGENT;
		tangent_offset = vertex_stride * imm_data->vertices.size() + normal_tangent_stride;
		normal_tangent_stride += sizeof(uint32_t);
	}

	AABB aabb;
	{
		imm_data->surface_vertex_create_cache.resize(
			(vertex_stride + normal_tangent_stride) * imm_data->vertices.size());
		uint8_t* surface_vertex_ptr = imm_data->surface_vertex_create_cache.ptrw();
		for (uint32_t i = 0; i < imm_data->vertices.size(); i++) {
			{
				float* vtx = (float*)&surface_vertex_ptr[i * vertex_stride];
				vtx[0] = imm_data->vertices[i].x;
				vtx[1] = imm_data->vertices[i].y;
				if (!imm_data->active_surface_data.vertex_2d) {
					vtx[2] = imm_data->vertices[i].z;
				}
				if (i == 0) {
					aabb = AABB(imm_data->vertices[i], SMALL_VEC3);
				}
				else {
					aabb.expand_to(imm_data->vertices[i]);
				}
			}
			if (imm_data->uses_normals) {
				uint32_t* normal =
					(uint32_t*)&surface_vertex_ptr[i * normal_tangent_stride + normal_offset];
				Vector2 n = imm_data->normals[i].octahedron_encode();
				uint32_t value = 0;
				value |= (uint16_t)CLAMP(n.x * 65535, 0, 65535);
				value |= (uint16_t)CLAMP(n.y * 65535, 0, 65535) << 16;
				*normal = value;
			}
			if (imm_data->uses_tangents || imm_data->uses_normals) {
				uint32_t* tangent =
					(uint32_t*)&surface_vertex_ptr[i * normal_tangent_stride + tangent_offset];
				Vector2 t;
				if (imm_data->uses_tangents) {
					t = imm_data->tangents[i].normal.octahedron_tangent_encode(
						imm_data->tangents[i].d);
				}
				else {
					Vector3 tan = Vector3(imm_data->normals[i].z, -imm_data->normals[i].x,
						imm_data->normals[i].y)
									  .cross(imm_data->normals[i].normalized())
									  .normalized();
					t = tan.octahedron_tangent_encode(1.0);
				}

				uint32_t value = 0;
				value |= (uint16_t)CLAMP(t.x * 65535, 0, 65535);
				value |= (uint16_t)CLAMP(t.y * 65535, 0, 65535) << 16;
				if (value == 4294901760) {
					value = 4294967295;
				}
				*tangent = value;
			}
		}
	}

	if (imm_data->uses_colors || imm_data->uses_uvs || imm_data->uses_uv2s) {
		uint32_t attribute_stride = 0;
		if (imm_data->uses_colors) {
			format |= ARRAY_FORMAT_COLOR;
			attribute_stride += sizeof(uint8_t) * 4;
		}
		uint32_t uv_offset = 0;
		if (imm_data->uses_uvs) {
			format |= ARRAY_FORMAT_TEX_UV;
			uv_offset = attribute_stride;
			attribute_stride += sizeof(float) * 2;
		}
		uint32_t uv2_offset = 0;
		if (imm_data->uses_uv2s) {
			format |= ARRAY_FORMAT_TEX_UV2;
			uv2_offset = attribute_stride;
			attribute_stride += sizeof(float) * 2;
		}

		imm_data->surface_attribute_create_cache.resize(
			imm_data->vertices.size() * attribute_stride);
		uint8_t* surface_attribute_ptr = imm_data->surface_attribute_create_cache.ptrw();

		for (uint32_t i = 0; i < imm_data->vertices.size(); i++) {
			if (imm_data->uses_colors) {
				uint8_t* color8 = (uint8_t*)&surface_attribute_ptr[i * attribute_stride];
				color8[0] = uint8_t(CLAMP(imm_data->colors[i].r * 255.0, 0.0, 255.0));
				color8[1] = uint8_t(CLAMP(imm_data->colors[i].g * 255.0, 0.0, 255.0));
				color8[2] = uint8_t(CLAMP(imm_data->colors[i].b * 255.0, 0.0, 255.0));
				color8[3] = uint8_t(CLAMP(imm_data->colors[i].a * 255.0, 0.0, 255.0));
			}
			if (imm_data->uses_uvs) {
				float* uv = (float*)&surface_attribute_ptr[i * attribute_stride + uv_offset];
				uv[0] = imm_data->uvs[i].x;
				uv[1] = imm_data->uvs[i].y;
			}
			if (imm_data->uses_uv2s) {
				float* uv2 = (float*)&surface_attribute_ptr[i * attribute_stride + uv2_offset];
				uv2[0] = imm_data->uv2s[i].x;
				uv2[1] = imm_data->uv2s[i].y;
			}
		}
	}

	RenderingServerTypes::SurfaceData sd;
	sd.primitive = RSE::PrimitiveType(imm_data->active_surface_data.primitive);
	sd.format = format;
	sd.vertex_data = imm_data->surface_vertex_create_cache;
	if (imm_data->uses_colors || imm_data->uses_uvs || imm_data->uses_uv2s) {
		sd.attribute_data = imm_data->surface_attribute_create_cache;
	}
	sd.vertex_count = imm_data->vertices.size();
	sd.aabb = aabb;
	if (imm_data->active_surface_data.material.is_valid()) {
		sd.material = imm_data->active_surface_data.material->get_rid();
	}

	Renderer::mesh_add_surface(imm_data->mesh, sd);

	imm_data->active_surface_data.aabb = aabb;
	imm_data->active_surface_data.format = format;
	imm_data->active_surface_data.array_len = imm_data->vertices.size();
	imm_data->surfaces.push_back(imm_data->active_surface_data);

	imm_data->colors.clear();
	imm_data->normals.clear();
	imm_data->tangents.clear();
	imm_data->uvs.clear();
	imm_data->uv2s.clear();
	imm_data->vertices.clear();

	imm_data->uses_colors = false;
	imm_data->uses_normals = false;
	imm_data->uses_tangents = false;
	imm_data->uses_uvs = false;
	imm_data->uses_uv2s = false;

	imm_data->active_surface_data.vertex_2d = false;
	imm_data->surface_active = false;

	emit_changed();
}

// Primitive mesh methods.

#if !defined(_3D_DISABLED)
#include <thirdparty/misc/polypartition.h>

#define PADDING_REF_SIZE 1024.0

void Mesh::_apply_mesh_type_defaults(MeshType p_type)
{
	if (!prim_data) {
		return;
	}
	prim_data->mesh_type = p_type;
	prim_data->primitive_type = PRIMITIVE_TRIANGLES;

	switch (p_type) {
	case MESH_BOX: {
		prim_data->box_prism_size = Vector3(1.0f, 1.0f, 1.0f);
	} break;
	case MESH_CAPSULE: {
		prim_data->radial_radius = 0.5f;
		prim_data->radial_height = 2.0f;
		prim_data->radial_radial_segments = 64;
		prim_data->radial_rings = 8;
	} break;
	case MESH_CYLINDER: {
		prim_data->radial_top_radius = 0.5f;
		prim_data->radial_bottom_radius = 0.5f;
		prim_data->radial_height = 2.0f;
		prim_data->radial_radial_segments = 64;
		prim_data->radial_rings = 4;
		prim_data->radial_cap_top = true;
		prim_data->radial_cap_bottom = true;
	} break;
	case MESH_PLANE: {
		prim_data->plane_size = Size2(2.0f, 2.0f);
		prim_data->plane_orientation = FACE_Y;
	} break;
	case MESH_QUAD: {
		prim_data->plane_size = Size2(1.0f, 1.0f);
		prim_data->plane_orientation = FACE_Z;
	} break;
	case MESH_PRISM: {
		prim_data->box_prism_left_to_right = 0.5f;
		prim_data->box_prism_size = Vector3(1.0f, 1.0f, 1.0f);
	} break;
	case MESH_SPHERE: {
		prim_data->radial_radius = 0.5f;
		prim_data->radial_height = 1.0f;
		prim_data->radial_radial_segments = 64;
		prim_data->radial_rings = 32;
		prim_data->radial_is_hemisphere = false;
	} break;
	case MESH_TORUS: {
		prim_data->radial_inner_radius = 0.5f;
		prim_data->radial_outer_radius = 1.0f;
		prim_data->radial_rings = 64;
		prim_data->radial_ring_segments = 32;
	} break;
	case MESH_POINT: {
		prim_data->primitive_type = PRIMITIVE_POINTS;
	} break;
	case MESH_TUBE_TRAIL: {
		prim_data->radial_radius = 0.5f;
		prim_data->radial_cap_top = true;
		prim_data->radial_cap_bottom = true;
		prim_data->trail_radial_steps = 8;
		prim_data->trail_sections = 5;
		prim_data->trail_section_length = 0.2f;
		prim_data->trail_section_rings = 3;
	} break;
	case MESH_RIBBON_TRAIL: {
		prim_data->trail_ribbon_size = 1.0f;
		prim_data->trail_sections = 5;
		prim_data->trail_section_length = 0.2f;
		prim_data->trail_section_segments = 3;
		prim_data->trail_ribbon_shape = SHAPE_CROSS;
	} break;
	case MESH_TEXT: {
		_ensure_text_state();
	} break;
	}
}

void Mesh::set_mesh_type(MeshType p_type)
{
	if (!prim_data || prim_data->mesh_type == p_type) {
		return;
	}
	_apply_mesh_type_defaults(p_type);
	_update_lightmap_size();
	request_update();
}

Mesh::TextMeshState& Mesh::_ensure_text_state()
{
	static TextMeshState dummy_state;
	if (!prim_data) {
		return dummy_state;
	}
	if (!prim_data->text_state) {
		prim_data->text_state = memnew(TextMeshState);
	}
	return *prim_data->text_state;
}

const Mesh::TextMeshState& Mesh::_get_text_state() const
{
	if (prim_data && prim_data->text_state) {
		return *prim_data->text_state;
	}
	static const TextMeshState default_state{};
	return default_state;
}

void Mesh::request_update()
{
	if (!prim_data || prim_data->pending_request) {
		return;
	}
	_update_primitive();
}

void Mesh::set_material(const Ref<Material>& p_material)
{
	if (!prim_data || prim_data->material == p_material) {
		return;
	}
	prim_data->material = p_material;
	if (!prim_data->pending_request && prim_data->mesh.is_valid()) {
		Renderer::mesh_surface_set_material(
			prim_data->mesh, 0, prim_data->material.is_null() ? RID() : prim_data->material->get_rid());
	}
	emit_changed();
}

Ref<Material> Mesh::get_material() const
{
	return prim_data ? prim_data->material : Ref<Material>();
}

void Mesh::set_flip_faces(bool p_enable)
{
	if (!prim_data || p_enable == prim_data->flip_faces) {
		return;
	}
	prim_data->flip_faces = p_enable;
	request_update();
}

bool Mesh::get_flip_faces() const
{
	return prim_data ? prim_data->flip_faces : false;
}

void Mesh::set_add_uv2(bool p_enable)
{
	if (!prim_data || p_enable == prim_data->add_uv2) {
		return;
	}
	prim_data->add_uv2 = p_enable;
	_update_lightmap_size();
	request_update();
}

void Mesh::set_uv2_padding(float p_padding)
{
	if (!prim_data || Math::is_equal_approx(p_padding, prim_data->uv2_padding)) {
		return;
	}
	prim_data->uv2_padding = p_padding;
	_update_lightmap_size();
	request_update();
}

Vector2 Mesh::get_uv2_scale(Vector2 p_margin_scale) const
{
	Vector2 uv2_scale;
	Vector2 lightmap_size = get_lightmap_size_hint();
	float pad = get_uv2_padding();

	uv2_scale.x =
		p_margin_scale.x * pad / (lightmap_size.x == 0.0 ? PADDING_REF_SIZE : lightmap_size.x);
	uv2_scale.y =
		p_margin_scale.y * pad / (lightmap_size.y == 0.0 ? PADDING_REF_SIZE : lightmap_size.y);

	uv2_scale = Vector2(1.0, 1.0) - uv2_scale;
	return uv2_scale;
}

float Mesh::get_lightmap_texel_size() const
{
	return prim_data ? prim_data->texel_size : 0.2f;
}

void Mesh::_on_settings_changed()
{
	_update_lightmap_size();
	request_update();
}

void Mesh::_update_lightmap_size()
{
	if (!prim_data || !get_add_uv2()) {
		return;
	}

	Size2i lightmap_hint;
	float padding = get_uv2_padding();
	const float texel_size = prim_data->texel_size;

	switch (prim_data->mesh_type) {
	case MESH_BOX: {
		float width = (prim_data->box_prism_size.x + prim_data->box_prism_size.z) / texel_size;
		float length = (prim_data->box_prism_size.y + prim_data->box_prism_size.y +
						   MAX(prim_data->box_prism_size.x, prim_data->box_prism_size.z)) /
					   texel_size;
		lightmap_hint.x = MAX(1.0, width) + 2.0 * padding;
		lightmap_hint.y = MAX(1.0, length) + 3.0 * padding;
		set_lightmap_size_hint(lightmap_hint);
	} break;
	case MESH_CAPSULE: {
		float radial_length = prim_data->radial_radius * Math::PI * 0.5;
		float vertical_length =
			radial_length * 2 + (prim_data->radial_height - 2.0 * prim_data->radial_radius);
		lightmap_hint.x = MAX(1.0, 4.0 * radial_length / texel_size) + padding;
		lightmap_hint.y = MAX(1.0, vertical_length / texel_size) + padding;
		set_lightmap_size_hint(lightmap_hint);
	} break;
	case MESH_CYLINDER: {
		float top_circumference = prim_data->radial_top_radius * Math::PI * 2.0;
		float bottom_circumference = prim_data->radial_bottom_radius * Math::PI * 2.0;
		float width = MAX(top_circumference, bottom_circumference) / texel_size + padding;
		width = MAX(width,
			(((prim_data->radial_top_radius + prim_data->radial_bottom_radius) / texel_size) +
				padding) *
				2.0);
		lightmap_hint.x = MAX(1.0, width);
		float height =
			((prim_data->radial_height +
				 (MAX(prim_data->radial_top_radius, prim_data->radial_bottom_radius) * 2.0)) /
				texel_size) +
			(2.0 * padding);
		lightmap_hint.y = MAX(1.0, height);
		set_lightmap_size_hint(lightmap_hint);
	} break;
	case MESH_PLANE:
	case MESH_QUAD: {
		lightmap_hint.x = MAX(1.0, (prim_data->plane_size.x / texel_size) + padding);
		lightmap_hint.y = MAX(1.0, (prim_data->plane_size.y / texel_size) + padding);
		set_lightmap_size_hint(lightmap_hint);
	} break;
	case MESH_PRISM: {
		float width = (prim_data->box_prism_size.x + prim_data->box_prism_size.z) / texel_size;
		float length = (prim_data->box_prism_size.y + prim_data->box_prism_size.y +
						   prim_data->box_prism_size.z) /
					   texel_size;
		lightmap_hint.x = MAX(1.0, width) + 2.0 * padding;
		lightmap_hint.y = MAX(1.0, length) + 3.0 * padding;
		set_lightmap_size_hint(lightmap_hint);
	} break;
	case MESH_SPHERE: {
		float width = prim_data->radial_radius * Math::TAU;
		lightmap_hint.x = MAX(1.0, (width / texel_size) + padding);
		float height =
			(prim_data->radial_is_hemisphere ? 1.0 : 0.5) * prim_data->radial_height * Math::PI;
		lightmap_hint.y = MAX(1.0, (height / texel_size) + padding);
		set_lightmap_size_hint(lightmap_hint);
	} break;
	case MESH_TORUS: {
		float min_radius = prim_data->radial_inner_radius;
		float max_radius = prim_data->radial_outer_radius;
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

void Mesh::_update_primitive() const
{
	if (!prim_data) {
		return;
	}
	prim_data->pending_request = false;

	LocalVector<Vector3> points;
	LocalVector<Vector3> normals;
	LocalVector<float> tangents;
	LocalVector<Vector2> uvs;
	LocalVector<Vector2> uv2s;
	LocalVector<int> indices;

	const bool use_uv2 = get_add_uv2();
	const float uv2_pad = get_uv2_padding() * prim_data->texel_size;

	auto push_tangent = [&](float p_x, float p_y, float p_z, float p_d) {
		tangents.push_back(p_x);
		tangents.push_back(p_y);
		tangents.push_back(p_z);
		tangents.push_back(p_d);
	};

	switch (prim_data->mesh_type) {
		case MESH_BOX: {
			const Vector3 size = prim_data->box_prism_size;
			const int subdivide_w = prim_data->box_prism_subdivide_w;
			const int subdivide_h = prim_data->box_prism_subdivide_h;
			const int subdivide_d = prim_data->box_prism_subdivide_d;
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
			const float radius = prim_data->radial_radius;
			const float height = prim_data->radial_height;
			const int radial_segments = MAX(1, prim_data->radial_radial_segments);
			const int rings = MAX(0, prim_data->radial_rings);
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
			const float top_radius = prim_data->radial_top_radius;
			const float bottom_radius = prim_data->radial_bottom_radius;
			const float height = MAX(0.0001f, prim_data->radial_height);
			const int radial_segments = MAX(1, prim_data->radial_radial_segments);
			const int rings = MAX(0, prim_data->radial_rings);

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

			if (prim_data->radial_cap_top && top_radius > 0.0f) {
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

			if (prim_data->radial_cap_bottom && bottom_radius > 0.0f) {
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
			const Size2 size = prim_data->plane_size;
			const int subdivide_w = prim_data->box_prism_subdivide_w;
			const int subdivide_d = prim_data->box_prism_subdivide_d;
			const Orientation plane_orientation = prim_data->plane_orientation;
			const Vector3 plane_center_offset = prim_data->plane_center_offset;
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
			const Vector3 size = prim_data->box_prism_size;
			const float left_to_right = prim_data->box_prism_left_to_right;
			const int subdivide_w = prim_data->box_prism_subdivide_w;
			const int subdivide_h = prim_data->box_prism_subdivide_h;
			const int subdivide_d = prim_data->box_prism_subdivide_d;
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
			const float radius = MAX(0.0001f, prim_data->radial_radius);
			const float height = prim_data->radial_height;
			const int radial_segments = MAX(1, prim_data->radial_radial_segments);
			const int rings = MAX(0, prim_data->radial_rings);
			const bool is_hemisphere = prim_data->radial_is_hemisphere;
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
			float min_radius = prim_data->radial_inner_radius;
			float max_radius = prim_data->radial_outer_radius;
			if (Math::is_equal_approx(min_radius, max_radius)) {
				max_radius = min_radius + 0.001f;
			}
			if (min_radius > max_radius) {
				SWAP(min_radius, max_radius);
			}
			const int rings = MAX(3, prim_data->radial_rings);
			const int ring_segments = MAX(3, prim_data->radial_ring_segments);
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
		prim_data->aabb = AABB();
		prim_data->array_len = 0;
		prim_data->index_array_len = 0;
		return;
	}

	prim_data->aabb = AABB(points[0], Vector3());
	for (int i = 1; i < pc; i++) {
		prim_data->aabb.expand_to(points[i]);
	}

	if (prim_data->flip_faces && normals.size() == uint32_t(pc) && indices.size() >= 3) {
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
	prim_data->array_len = pc;
	prim_data->index_array_len = ic;

	if (prim_data->mesh.is_valid() && Renderer::data) {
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
		sd.primitive = (RSE::PrimitiveType)prim_data->primitive_type;
		sd.format = format;
		sd.vertex_count = pc;
		sd.index_count = ic;
		sd.aabb = prim_data->aabb;
		sd.material = prim_data->material.is_null() ? RID() : prim_data->material->get_rid();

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

		Renderer::mesh_clear(prim_data->mesh);
		Renderer::mesh_add_surface(prim_data->mesh, sd);
		Renderer::mesh_surface_set_material(prim_data->mesh, 0,
			prim_data->material.is_null() ? RID() : prim_data->material->get_rid());
		if (!prim_data->custom_aabb.is_equal_approx(AABB())) {
			Renderer::mesh_set_custom_aabb(prim_data->mesh, prim_data->custom_aabb);
		}
	}

	const_cast<Mesh*>(this)->emit_changed();
}

// Box / Prism / Plane / Quad parameters.

void Mesh::set_size(const Vector3& p_size)
{
	if (!prim_data || p_size.is_equal_approx(prim_data->box_prism_size)) {
		return;
	}
	prim_data->box_prism_size = p_size;
	_update_lightmap_size();
	request_update();
}

Vector3 Mesh::get_size() const
{
	return prim_data ? prim_data->box_prism_size : Vector3(1.0f, 1.0f, 1.0f);
}

void Mesh::set_plane_size(const Size2& p_size)
{
	if (!prim_data || p_size == prim_data->plane_size) {
		return;
	}
	prim_data->plane_size = p_size;
	_update_lightmap_size();
	request_update();
}

Size2 Mesh::get_plane_size() const
{
	return prim_data ? prim_data->plane_size : Size2(2.0f, 2.0f);
}

void Mesh::set_subdivide_width(int p_divisions)
{
	if (!prim_data || p_divisions == prim_data->box_prism_subdivide_w ||
		(prim_data->box_prism_subdivide_w == 0 && p_divisions < 0)) {
		return;
	}
	prim_data->box_prism_subdivide_w = p_divisions > 0 ? p_divisions : 0;
	request_update();
}

int Mesh::get_subdivide_width() const
{
	return prim_data ? prim_data->box_prism_subdivide_w : 0;
}

void Mesh::set_subdivide_height(int p_divisions)
{
	if (!prim_data || p_divisions == prim_data->box_prism_subdivide_h ||
		(prim_data->box_prism_subdivide_h == 0 && p_divisions < 0)) {
		return;
	}
	prim_data->box_prism_subdivide_h = p_divisions > 0 ? p_divisions : 0;
	request_update();
}

int Mesh::get_subdivide_height() const
{
	return prim_data ? prim_data->box_prism_subdivide_h : 0;
}

void Mesh::set_subdivide_depth(int p_divisions)
{
	if (!prim_data || p_divisions == prim_data->box_prism_subdivide_d ||
		(prim_data->box_prism_subdivide_d == 0 && p_divisions < 0)) {
		return;
	}
	prim_data->box_prism_subdivide_d = p_divisions > 0 ? p_divisions : 0;
	request_update();
}

int Mesh::get_subdivide_depth() const
{
	return prim_data ? prim_data->box_prism_subdivide_d : 0;
}

void Mesh::set_center_offset(const Vector3& p_offset)
{
	if (!prim_data || p_offset.is_equal_approx(prim_data->plane_center_offset)) {
		return;
	}
	prim_data->plane_center_offset = p_offset;
	request_update();
}

Vector3 Mesh::get_center_offset() const
{
	return prim_data ? prim_data->plane_center_offset : Vector3();
}

void Mesh::set_orientation(Orientation p_orientation)
{
	if (!prim_data || p_orientation == prim_data->plane_orientation) {
		return;
	}
	prim_data->plane_orientation = p_orientation;
	request_update();
}

Mesh::Orientation Mesh::get_orientation() const
{
	return prim_data ? prim_data->plane_orientation : FACE_Y;
}

void Mesh::set_left_to_right(float p_left_to_right)
{
	if (!prim_data || Math::is_equal_approx(p_left_to_right, prim_data->box_prism_left_to_right)) {
		return;
	}
	prim_data->box_prism_left_to_right = p_left_to_right;
	request_update();
}

float Mesh::get_left_to_right() const
{
	return prim_data ? prim_data->box_prism_left_to_right : 0.5f;
}

// Capsule / Cylinder / Sphere / Torus parameters.

void Mesh::set_radius(float p_radius)
{
	if (!prim_data || Math::is_equal_approx(prim_data->radial_radius, p_radius)) {
		return;
	}
	prim_data->radial_radius = p_radius;
	if (prim_data->mesh_type == MESH_CAPSULE &&
		prim_data->radial_radius > prim_data->radial_height * 0.5f) {
		prim_data->radial_height = prim_data->radial_radius * 2.0f;
	}
	_update_lightmap_size();
	request_update();
}

float Mesh::get_radius() const
{
	return prim_data ? prim_data->radial_radius : 0.5f;
}

void Mesh::set_top_radius(float p_radius)
{
	if (!prim_data || Math::is_equal_approx(p_radius, prim_data->radial_top_radius)) {
		return;
	}
	prim_data->radial_top_radius = p_radius;
	_update_lightmap_size();
	request_update();
}

float Mesh::get_top_radius() const
{
	return prim_data ? prim_data->radial_top_radius : 0.5f;
}

void Mesh::set_bottom_radius(float p_radius)
{
	if (!prim_data || Math::is_equal_approx(p_radius, prim_data->radial_bottom_radius)) {
		return;
	}
	prim_data->radial_bottom_radius = p_radius;
	_update_lightmap_size();
	request_update();
}

float Mesh::get_bottom_radius() const
{
	return prim_data ? prim_data->radial_bottom_radius : 0.5f;
}

void Mesh::set_inner_radius(float p_inner_radius)
{
	if (!prim_data || Math::is_equal_approx(p_inner_radius, prim_data->radial_inner_radius)) {
		return;
	}
	prim_data->radial_inner_radius = p_inner_radius;
	_update_lightmap_size();
	request_update();
}

float Mesh::get_inner_radius() const
{
	return prim_data ? prim_data->radial_inner_radius : 0.5f;
}

void Mesh::set_outer_radius(float p_outer_radius)
{
	if (!prim_data || Math::is_equal_approx(p_outer_radius, prim_data->radial_outer_radius)) {
		return;
	}
	prim_data->radial_outer_radius = p_outer_radius;
	_update_lightmap_size();
	request_update();
}

float Mesh::get_outer_radius() const
{
	return prim_data ? prim_data->radial_outer_radius : 1.0f;
}

void Mesh::set_height(float p_height)
{
	if (!prim_data || Math::is_equal_approx(prim_data->radial_height, p_height)) {
		return;
	}
	prim_data->radial_height = p_height;
	if (prim_data->mesh_type == MESH_CAPSULE &&
		prim_data->radial_radius > prim_data->radial_height * 0.5f) {
		prim_data->radial_radius = prim_data->radial_height * 0.5f;
	}
	_update_lightmap_size();
	request_update();
}

float Mesh::get_height() const
{
	return prim_data ? prim_data->radial_height : 2.0f;
}

void Mesh::set_radial_segments(int p_segments)
{
	if (!prim_data || p_segments == prim_data->radial_radial_segments ||
		(prim_data->radial_radial_segments == 4 && p_segments < 4)) {
		return;
	}
	prim_data->radial_radial_segments = p_segments > 4 ? p_segments : 4;
	request_update();
}

int Mesh::get_radial_segments() const
{
	return prim_data ? prim_data->radial_radial_segments : 64;
}

void Mesh::set_rings(int p_rings)
{
	if (!prim_data || p_rings == prim_data->radial_rings) {
		return;
	}
	if (prim_data->mesh_type == MESH_TORUS) {
		ERR_FAIL_COND(p_rings < 3);
	}
	else if (prim_data->mesh_type == MESH_SPHERE) {
		ERR_FAIL_COND(p_rings < 1);
	}
	else {
		ERR_FAIL_COND(p_rings < 0);
	}
	prim_data->radial_rings = p_rings;
	request_update();
}

int Mesh::get_rings() const
{
	return prim_data ? prim_data->radial_rings : 8;
}

void Mesh::set_ring_segments(int p_ring_segments)
{
	if (!prim_data || p_ring_segments == prim_data->radial_ring_segments) {
		return;
	}
	ERR_FAIL_COND(p_ring_segments < 3);
	prim_data->radial_ring_segments = p_ring_segments;
	request_update();
}

int Mesh::get_ring_segments() const
{
	return prim_data ? prim_data->radial_ring_segments : 32;
}

void Mesh::set_cap_top(bool p_cap_top)
{
	if (!prim_data || p_cap_top == prim_data->radial_cap_top) {
		return;
	}
	prim_data->radial_cap_top = p_cap_top;
	request_update();
}

bool Mesh::is_cap_top() const
{
	return prim_data ? prim_data->radial_cap_top : true;
}

void Mesh::set_cap_bottom(bool p_cap_bottom)
{
	if (!prim_data || p_cap_bottom == prim_data->radial_cap_bottom) {
		return;
	}
	prim_data->radial_cap_bottom = p_cap_bottom;
	request_update();
}

bool Mesh::is_cap_bottom() const
{
	return prim_data ? prim_data->radial_cap_bottom : true;
}

void Mesh::set_is_hemisphere(bool p_is_hemisphere)
{
	if (!prim_data || p_is_hemisphere == prim_data->radial_is_hemisphere) {
		return;
	}
	prim_data->radial_is_hemisphere = p_is_hemisphere;
	_update_lightmap_size();
	request_update();
}

bool Mesh::get_is_hemisphere() const
{
	return prim_data ? prim_data->radial_is_hemisphere : false;
}

// TubeTrail / RibbonTrail parameters.

void Mesh::set_radial_steps(int p_radial_steps)
{
	if (!prim_data || p_radial_steps == prim_data->trail_radial_steps) {
		return;
	}
	ERR_FAIL_COND(p_radial_steps < 3 || p_radial_steps > 128);
	prim_data->trail_radial_steps = p_radial_steps;
	request_update();
}

int Mesh::get_radial_steps() const
{
	return prim_data ? prim_data->trail_radial_steps : 8;
}

void Mesh::set_sections(int p_sections)
{
	if (!prim_data || p_sections == prim_data->trail_sections) {
		return;
	}
	ERR_FAIL_COND(p_sections < 2 || p_sections > 128);
	prim_data->trail_sections = p_sections;
	request_update();
}

int Mesh::get_sections() const
{
	return prim_data ? prim_data->trail_sections : 5;
}

void Mesh::set_section_length(float p_section_length)
{
	if (!prim_data || p_section_length == prim_data->trail_section_length) {
		return;
	}
	prim_data->trail_section_length = p_section_length;
	request_update();
}

float Mesh::get_section_length() const
{
	return prim_data ? prim_data->trail_section_length : 0.2f;
}

void Mesh::set_section_rings(int p_section_rings)
{
	if (!prim_data || p_section_rings == prim_data->trail_section_rings) {
		return;
	}
	ERR_FAIL_COND(p_section_rings < 1 || p_section_rings > 1024);
	prim_data->trail_section_rings = p_section_rings;
	request_update();
}

int Mesh::get_section_rings() const
{
	return prim_data ? prim_data->trail_section_rings : 3;
}

void Mesh::set_section_segments(int p_section_segments)
{
	if (!prim_data || p_section_segments == prim_data->trail_section_segments) {
		return;
	}
	ERR_FAIL_COND(p_section_segments < 1 || p_section_segments > 1024);
	prim_data->trail_section_segments = p_section_segments;
	request_update();
}

int Mesh::get_section_segments() const
{
	return prim_data ? prim_data->trail_section_segments : 3;
}

void Mesh::set_ribbon_size(float p_size)
{
	if (!prim_data || Math::is_equal_approx(p_size, prim_data->trail_ribbon_size)) {
		return;
	}
	prim_data->trail_ribbon_size = p_size;
	request_update();
}

float Mesh::get_ribbon_size() const
{
	return prim_data ? prim_data->trail_ribbon_size : 1.0f;
}

void Mesh::set_ribbon_shape(RibbonShape p_shape)
{
	if (!prim_data || p_shape == prim_data->trail_ribbon_shape) {
		return;
	}
	prim_data->trail_ribbon_shape = p_shape;
	request_update();
}

Mesh::RibbonShape Mesh::get_ribbon_shape() const
{
	return prim_data ? prim_data->trail_ribbon_shape : SHAPE_CROSS;
}

void Mesh::set_curve(const Ref<Curve>& p_curve)
{
	if (!prim_data || prim_data->trail_curve == p_curve) {
		return;
	}
	prim_data->trail_curve = p_curve;
	request_update();
}

Ref<Curve> Mesh::get_curve() const
{
	return prim_data ? prim_data->trail_curve : Ref<Curve>();
}

void Mesh::_curve_changed() { request_update(); }

// Text parameters.

void Mesh::_font_changed()
{
	if (prim_data && prim_data->text_state) {
		prim_data->text_state->dirty_font = true;
		prim_data->text_state->dirty_cache = true;
	}
	request_update();
}

void Mesh::set_horizontal_alignment(HorizontalAlignment p_alignment)
{
	if (!prim_data) {
		return;
	}
	ERR_FAIL_INDEX((int)p_alignment, 4);
	TextMeshState& ts = _ensure_text_state();
	if (ts.horizontal_alignment != p_alignment) {
		if (ts.horizontal_alignment == HORIZONTAL_ALIGNMENT_FILL ||
			p_alignment == HORIZONTAL_ALIGNMENT_FILL) {
			ts.dirty_lines = true;
		}
		ts.horizontal_alignment = p_alignment;
		request_update();
	}
}

HorizontalAlignment Mesh::get_horizontal_alignment() const
{
	return _get_text_state().horizontal_alignment;
}

void Mesh::set_vertical_alignment(VerticalAlignment p_alignment)
{
	if (!prim_data) {
		return;
	}
	ERR_FAIL_INDEX((int)p_alignment, 4);
	TextMeshState& ts = _ensure_text_state();
	if (ts.vertical_alignment != p_alignment) {
		ts.vertical_alignment = p_alignment;
		request_update();
	}
}

VerticalAlignment Mesh::get_vertical_alignment() const
{
	return _get_text_state().vertical_alignment;
}

void Mesh::set_text(const String& p_string)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.text != p_string) {
		ts.text = p_string;
		ts.xl_text = p_string;
		ts.dirty_text = true;
		request_update();
	}
}

String Mesh::get_text() const { return _get_text_state().text; }

void Mesh::set_font(const Ref<Font>& p_font)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.font_override != p_font) {
		ts.font_override = p_font;
		ts.dirty_font = true;
		ts.dirty_cache = true;
		request_update();
	}
}

Ref<Font> Mesh::get_font() const { return _get_text_state().font_override; }

Ref<Font> Mesh::_get_font_or_default() const
{
	if (prim_data && prim_data->text_state && prim_data->text_state->font_override.is_valid()) {
		return prim_data->text_state->font_override;
	}
	return ThemeDB::get_fallback_font();
}

void Mesh::set_font_size(int p_size)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.font_size != p_size) {
		ts.font_size = CLAMP(p_size, 1, 127);
		ts.dirty_font = true;
		ts.dirty_cache = true;
		request_update();
	}
}

int Mesh::get_font_size() const { return _get_text_state().font_size; }

void Mesh::set_line_spacing(float p_line_spacing)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.line_spacing != p_line_spacing) {
		ts.line_spacing = p_line_spacing;
		request_update();
	}
}

float Mesh::get_line_spacing() const { return _get_text_state().line_spacing; }

void Mesh::set_autowrap_mode(TextServer::AutowrapMode p_mode)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.autowrap_mode != p_mode) {
		ts.autowrap_mode = p_mode;
		ts.dirty_lines = true;
		request_update();
	}
}

TextServer::AutowrapMode Mesh::get_autowrap_mode() const
{
	return _get_text_state().autowrap_mode;
}

void Mesh::set_justification_flags(uint32_t p_flags)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.jst_flags != p_flags) {
		ts.jst_flags = p_flags;
		ts.dirty_lines = true;
		request_update();
	}
}

uint32_t Mesh::get_justification_flags() const { return _get_text_state().jst_flags; }

void Mesh::set_depth(real_t p_depth)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.depth != p_depth) {
		ts.depth = MAX(p_depth, 0.0);
		request_update();
	}
}

real_t Mesh::get_depth() const { return _get_text_state().depth; }

void Mesh::set_width(real_t p_width)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.width != p_width) {
		ts.width = p_width;
		ts.dirty_lines = true;
		request_update();
	}
}

real_t Mesh::get_width() const { return _get_text_state().width; }

void Mesh::set_pixel_size(real_t p_amount)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.pixel_size != p_amount) {
		ts.pixel_size = CLAMP(p_amount, 0.0001, 128.0);
		ts.dirty_cache = true;
		request_update();
	}
}

real_t Mesh::get_pixel_size() const { return _get_text_state().pixel_size; }

void Mesh::set_offset(const Point2& p_offset)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.lbl_offset != p_offset) {
		ts.lbl_offset = p_offset;
		request_update();
	}
}

Point2 Mesh::get_offset() const { return _get_text_state().lbl_offset; }

void Mesh::set_curve_step(real_t p_step)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.curve_step != p_step) {
		ts.curve_step = CLAMP(p_step, 0.1, 10.0);
		ts.dirty_cache = true;
		request_update();
	}
}

real_t Mesh::get_curve_step() const { return _get_text_state().curve_step; }

void Mesh::set_text_direction(TextServer::Direction p_text_direction)
{
	if (!prim_data) {
		return;
	}
	ERR_FAIL_COND((int)p_text_direction < -1 || (int)p_text_direction > 3);
	TextMeshState& ts = _ensure_text_state();
	if (ts.direction != p_text_direction) {
		ts.direction = p_text_direction;
		ts.dirty_text = true;
		request_update();
	}
}

TextServer::Direction Mesh::get_text_direction() const
{
	return _get_text_state().direction;
}

void Mesh::set_language(const String& p_language)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.language != p_language) {
		ts.language = p_language;
		ts.dirty_text = true;
		request_update();
	}
}

String Mesh::get_language() const { return _get_text_state().language; }

void Mesh::set_structured_text_bidi_override(TextServer::StructuredTextParser p_parser)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.st_parser != p_parser) {
		ts.st_parser = p_parser;
		ts.dirty_text = true;
		request_update();
	}
}

TextServer::StructuredTextParser Mesh::get_structured_text_bidi_override() const
{
	return _get_text_state().st_parser;
}

void Mesh::set_uppercase(bool p_uppercase)
{
	if (!prim_data) {
		return;
	}
	TextMeshState& ts = _ensure_text_state();
	if (ts.uppercase != p_uppercase) {
		ts.uppercase = p_uppercase;
		ts.dirty_text = true;
		request_update();
	}
}

bool Mesh::is_uppercase() const { return _get_text_state().uppercase; }

#ifdef PADDING_REF_SIZE
#undef PADDING_REF_SIZE
#endif

// ---------------------------------------------------------------------------
// ImporterMesh
// ---------------------------------------------------------------------------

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

extern bool (*array_mesh_lightmap_unwrap_callback)(float p_texel_size, const float* p_vertices,
	const float* p_normals, int p_vertex_count, const int* p_indices, int p_index_count,
	const uint8_t* p_cache_data, bool* r_use_cache, uint8_t** r_mesh_cache, int* r_mesh_cache_size,
	float** r_uv, int** r_vertex, int* r_vertex_count, int** r_index, int* r_index_count,
	int* r_size_hint_x, int* r_size_hint_y);

static const uint32_t custom_shift[RSE::ARRAY_CUSTOM_COUNT] = {Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT,
	Mesh::ARRAY_FORMAT_CUSTOM1_SHIFT, Mesh::ARRAY_FORMAT_CUSTOM2_SHIFT,
	Mesh::ARRAY_FORMAT_CUSTOM3_SHIFT};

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
	return tuple_get<0>(surfaces[p_surface]);
}

String ImporterMesh::get_surface_name(int p_surface) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), String());
	return tuple_get<4>(surfaces[p_surface]);
}

void ImporterMesh::set_surface_name(int p_surface, const String& p_name)
{
	ERR_FAIL_INDEX(p_surface, surfaces.size());
	tuple_get<4>(surfaces.write[p_surface]) = p_name;
	mesh.unref();
}

int ImporterMesh::get_surface_lod_count(int p_surface) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), 0);
	return tuple_get<2>(surfaces[p_surface]).size();
}

Vector<int> ImporterMesh::get_surface_lod_indices(int p_surface, int p_lod) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), Vector<int>());
	ERR_FAIL_INDEX_V(p_lod, tuple_get<2>(surfaces[p_surface]).size(), Vector<int>());

	return tuple_get<2>(surfaces[p_surface])[p_lod].first;
}

float ImporterMesh::get_surface_lod_size(int p_surface, int p_lod) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), 0);
	ERR_FAIL_INDEX_V(p_lod, tuple_get<2>(surfaces[p_surface]).size(), 0);
	return tuple_get<2>(surfaces[p_surface])[p_lod].second;
}

uint64_t ImporterMesh::get_surface_format(int p_surface) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), 0);
	return tuple_get<5>(surfaces[p_surface]);
}

Ref<Material> ImporterMesh::get_surface_material(int p_surface) const
{
	ERR_FAIL_INDEX_V(p_surface, surfaces.size(), Ref<Material>());
	return tuple_get<3>(surfaces[p_surface]);
}

void ImporterMesh::set_surface_material(int p_surface, const Ref<Material>& p_material)
{
	ERR_FAIL_INDEX(p_surface, surfaces.size());
	tuple_get<3>(surfaces.write[p_surface]) = p_material;
	mesh.unref();
}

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

// ---------------------------------------------------------------------------
// MeshLibrary
// ---------------------------------------------------------------------------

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
		tuple_get<0>(item_map[p_item]) = p_name;
		emit_changed();
	}
}

void MeshLibrary::set_item_category(int p_item, const String& p_category)
{
	if (_validate_index(p_item)) {
		tuple_get<1>(item_map[p_item]) = p_category;
		emit_changed();
	}
}

void MeshLibrary::set_item_mesh(int p_item, const Ref<Mesh>& p_mesh)
{
	if (_validate_index(p_item)) {
		tuple_get<2>(item_map[p_item]) = p_mesh;
		emit_changed();
	}
}

void MeshLibrary::set_item_mesh_transform(int p_item, const Transform3D& p_transform)
{
	if (_validate_index(p_item)) {
		tuple_get<3>(item_map[p_item]) = p_transform;
		emit_changed();
	}
}

void MeshLibrary::set_item_mesh_cast_shadow(
	int p_item, RSE::ShadowCastingSetting p_shadow_casting_setting)
{
	if (_validate_index(p_item)) {
		tuple_get<4>(item_map[p_item]) = p_shadow_casting_setting;
		emit_changed();
	}
}

void MeshLibrary::set_item_navigation_mesh(int p_item, const Ref<NavigationMesh>& p_navigation_mesh)
{
	if (_validate_index(p_item)) {
		tuple_get<7>(item_map[p_item]) = p_navigation_mesh;
		emit_changed();
	}
}

void MeshLibrary::set_item_navigation_mesh_transform(int p_item, const Transform3D& p_transform)
{
	if (_validate_index(p_item)) {
		tuple_get<8>(item_map[p_item]) = p_transform;
		emit_changed();
	}
}

void MeshLibrary::set_item_navigation_layers(int p_item, uint32_t p_navigation_layers)
{
	if (_validate_index(p_item)) {
		tuple_get<9>(item_map[p_item]) = p_navigation_layers;
		emit_changed();
	}
}

void MeshLibrary::set_item_preview(int p_item, const Ref<Texture2D>& p_preview)
{
	if (_validate_index(p_item)) {
		tuple_get<6>(item_map[p_item]) = p_preview;
		emit_changed();
	}
}

String MeshLibrary::get_item_name(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), "",
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return tuple_get<0>(item_map[p_item]);
}

String MeshLibrary::get_item_category(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), String(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return tuple_get<1>(item_map[p_item]);
}

Ref<Mesh> MeshLibrary::get_item_mesh(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Ref<Mesh>(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return tuple_get<2>(item_map[p_item]);
}

Transform3D MeshLibrary::get_item_mesh_transform(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Transform3D(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return tuple_get<3>(item_map[p_item]);
}

RSE::ShadowCastingSetting MeshLibrary::get_item_mesh_cast_shadow(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), RSE::ShadowCastingSetting::SHADOW_CASTING_SETTING_ON,
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return tuple_get<4>(item_map[p_item]);
}

#ifndef PHYSICS_3D_DISABLED
Vector<MeshLibrary::ShapeData> MeshLibrary::get_item_shapes(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Vector<ShapeData>(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return tuple_get<5>(item_map[p_item]);
}
#endif // PHYSICS_3D_DISABLED

Ref<NavigationMesh> MeshLibrary::get_item_navigation_mesh(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Ref<NavigationMesh>(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return tuple_get<7>(item_map[p_item]);
}

Transform3D MeshLibrary::get_item_navigation_mesh_transform(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Transform3D(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return tuple_get<8>(item_map[p_item]);
}

uint32_t MeshLibrary::get_item_navigation_layers(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), 0,
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return tuple_get<9>(item_map[p_item]);
}

Ref<Texture2D> MeshLibrary::get_item_preview(int p_item) const
{
	ERR_FAIL_COND_V_MSG(!item_map.has(p_item), Ref<Texture2D>(),
		"Requested for nonexistent MeshLibrary item '" + itos(p_item) + "'.");
	return tuple_get<6>(item_map[p_item]);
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
		if (tuple_get<0>(E.value) == p_name) {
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

// ---------------------------------------------------------------------------
// Skin
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// Font
// ---------------------------------------------------------------------------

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

bool Font::_is_base_cyclic(const Ref<Font>& p_f, int p_depth) const
{
	ERR_FAIL_COND_V(p_depth > MAX_FALLBACK_DEPTH, true);
	if (p_f.is_null()) {
		return false;
	}
	if (p_f == this) {
		return true;
	}
	if (p_f->kind == KIND_VARIATION || p_f->kind == KIND_SYSTEM) {
		return _is_base_cyclic(p_f->get_base_font(), p_depth + 1);
	}
	return false;
}

real_t Font::draw_char_outline(RID p_canvas_item, const Point2& p_pos, char32_t p_char,
	int p_font_size, int p_size, const Color& p_modulate, float p_oversampling) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || (TS == nullptr)) {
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
	if (!font_rid.is_valid() || (TS == nullptr)) {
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
	if (!font_rid.is_valid() || (TS == nullptr) || p_text.is_empty() || p_font_size <= 0) {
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
	if (!font_rid.is_valid() || (TS == nullptr) || p_text.is_empty() || p_font_size <= 0) {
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
	if (!font_rid.is_valid() || (TS == nullptr)) {
		return 0.0;
	}
	return TS->font_get_ascent(font_rid, p_font_size) + get_spacing(TextServer::SPACING_TOP);
}

Size2 Font::get_char_size(char32_t p_char, int p_font_size) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || (TS == nullptr)) {
		return Size2();
	}
	int64_t glyph = TS->font_get_glyph_index(font_rid, p_font_size, p_char, 0);
	return Size2(
		TS->font_get_glyph_advance(font_rid, p_font_size, glyph).x, get_height(p_font_size));
}

real_t Font::get_descent(int p_font_size) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || (TS == nullptr)) {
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
	if (!font_rid.is_valid() || (TS == nullptr) || p_text.is_empty()) {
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
	if (!font_rid.is_valid() || (TS == nullptr)) {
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
	if (!font_rid.is_valid() || (TS == nullptr)) {
		return String();
	}
	return TS->font_get_supported_chars(font_rid);
}

real_t Font::get_underline_position(int p_font_size) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || (TS == nullptr)) {
		return 0.0;
	}
	return TS->font_get_underline_position(font_rid, p_font_size) +
		   get_spacing(TextServer::SPACING_TOP);
}

real_t Font::get_underline_thickness(int p_font_size) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || (TS == nullptr)) {
		return 0.0;
	}
	return TS->font_get_underline_thickness(font_rid, p_font_size);
}

bool Font::has_char(char32_t p_char) const
{
	RID font_rid = _get_rid();
	if (!font_rid.is_valid() || (TS == nullptr)) {
		return false;
	}
	return TS->font_has_char(font_rid, p_char);
}

void Font::_invalidate_rids() {}

bool Font::_is_cyclic(const Ref<Font>& p_f, int p_depth) const { return true; }

void Font::_update_rids_fb(const Font* p_f, int p_depth) const {}

void Font::_update_rids() const {}

void Font::reset_state()
{
	if (kind == KIND_FILE) {
		_clear_cache();
		file_data.data.clear();
		file_data.data_ptr = nullptr;
		file_data.data_size = 0;
		file_data.rids.clear();

		file_data.antialiasing = TextServer::FONT_ANTIALIASING_GRAY;
		file_data.mipmaps = false;
		file_data.disable_embedded_bitmaps = true;
		file_data.msdf = false;
		file_data.force_autohinter = false;
		file_data.modulate_color_glyphs = false;
		file_data.allow_system_fallback = true;
		file_data.hinting = TextServer::HINTING_LIGHT;
		file_data.subpixel_positioning = TextServer::SUBPIXEL_POSITIONING_DISABLED;
		file_data.keep_rounding_remainders = true;
		file_data.oversampling_override = 0.0;
		file_data.msdf_pixel_range = 14;
		file_data.msdf_size = 128;
		file_data.fixed_size = 0;
		file_data.fixed_size_scale_mode = TextServer::FIXED_SIZE_SCALE_DISABLE;
	}
	_invalidate_rids();
}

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

int Font::get_font_weight() const
{
	if (kind == KIND_SYSTEM && sys_data) {
		return sys_data->weight;
	}
	return TS->font_get_weight(_get_rid());
}

int Font::get_font_stretch() const
{
	if (kind == KIND_SYSTEM && sys_data) {
		return sys_data->stretch;
	}
	return TS->font_get_stretch(_get_rid());
}

int Font::get_spacing(TextServer::SpacingType p_spacing) const
{
	ERR_FAIL_INDEX_V((int)p_spacing, TextServer::SPACING_MAX, 0);
	if (kind == KIND_VARIATION && var_data) {
		return var_data->extra_spacing[p_spacing];
	}
	if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
		return sys_data->base_font->get_spacing(p_spacing);
	}
	return 0;
}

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

int64_t Font::get_face_count() const
{
	if (kind == KIND_SYSTEM && sys_data) {
		return sys_data->face_indices.size();
	}
	return TS->font_get_face_count(_get_rid());
}

Font::Font(Kind p_kind) : kind(p_kind)
{
	cache.set_capacity(64);
	cache_wrap.set_capacity(16);
	if (kind == KIND_VARIATION) {
		var_data = memnew(VariationData);
	}
	else if (kind == KIND_SYSTEM) {
		sys_data = memnew(SystemData);
	}
}

Font::~Font()
{
	_clear_cache();
	if (var_data) {
		memdelete(var_data);
		var_data = nullptr;
	}
	if (sys_data) {
		memdelete(sys_data);
		sys_data = nullptr;
	}
}

_FORCE_INLINE_ void Font::_clear_cache()
{
	for (int i = 0; i < file_data.rids.size(); i++) {
		if (file_data.rids[i].is_valid()) {
			if ((TS != nullptr)) {
				TS->free_rid(file_data.rids[i]);
			}
			file_data.rids.write[i] = RID();
		}
	}
}

void Font::_convert_packed_8bit(Ref<Image>& p_source, int p_page, int p_sz)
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

void Font::_convert_packed_4bit(Ref<Image>& p_source, int p_page, int p_sz)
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

void Font::_convert_rgba_4bit(Ref<Image>& p_source, int p_page, int p_sz)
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

void Font::_convert_mono_8bit(Ref<Image>& p_source, int p_page, int p_ch, int p_sz, int p_ol)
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

void Font::_convert_mono_4bit(Ref<Image>& p_source, int p_page, int p_ch, int p_sz, int p_ol)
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

Error Font::load_bitmap_font(const String& p_path)
{
	return _load_bitmap_font(p_path, nullptr);
}

Error Font::load_dynamic_font(const String& p_path)
{
	reset_state();
	Vector<uint8_t> font_data = FileAccess::get_file_as_bytes(p_path);
	set_data(font_data);
	return OK;
}

void Font::set_data_ptr(const uint8_t* p_data, size_t p_size)
{
	file_data.data.clear();
	file_data.data_ptr = p_data;
	file_data.data_size = p_size;

	for (int i = 0; i < file_data.rids.size(); i++) {
		if (file_data.rids[i].is_valid() && (TS != nullptr)) {
			TS->font_set_data_ptr(file_data.rids[i], file_data.data_ptr, file_data.data_size);
		}
	}
}

void Font::set_data(const PackedByteArray& p_data)
{
	file_data.data = p_data;
	file_data.data_ptr = file_data.data.ptr();
	file_data.data_size = file_data.data.size();

	for (int i = 0; i < file_data.rids.size(); i++) {
		if (file_data.rids[i].is_valid() && (TS != nullptr)) {
			TS->font_set_data_ptr(file_data.rids[i], file_data.data_ptr, file_data.data_size);
		}
	}
}

PackedByteArray Font::get_data() const
{
	if (unlikely((size_t)file_data.data.size() != file_data.data_size)) {
		file_data.data.resize(file_data.data_size);
		memcpy(file_data.data.ptrw(), file_data.data_ptr, file_data.data_size);
	}
	return file_data.data;
}

TextServer::FontAntialiasing Font::get_antialiasing() const { return file_data.antialiasing; }
bool Font::get_disable_embedded_bitmaps() const { return file_data.disable_embedded_bitmaps; }
bool Font::get_generate_mipmaps() const { return file_data.mipmaps; }
bool Font::is_multichannel_signed_distance_field() const { return file_data.msdf; }
int Font::get_msdf_pixel_range() const { return file_data.msdf_pixel_range; }
int Font::get_msdf_size() const { return file_data.msdf_size; }
int Font::get_fixed_size() const { return file_data.fixed_size; }
TextServer::FixedSizeScaleMode Font::get_fixed_size_scale_mode() const { return file_data.fixed_size_scale_mode; }
bool Font::is_allow_system_fallback() const { return file_data.allow_system_fallback; }
bool Font::is_force_autohinter() const { return file_data.force_autohinter; }
bool Font::is_modulate_color_glyphs() const { return file_data.modulate_color_glyphs; }
TextServer::Hinting Font::get_hinting() const { return file_data.hinting; }
TextServer::SubpixelPositioning Font::get_subpixel_positioning() const { return file_data.subpixel_positioning; }
bool Font::get_keep_rounding_remainders() const { return file_data.keep_rounding_remainders; }
real_t Font::get_oversampling() const { return file_data.oversampling_override; }
int Font::get_cache_count() const { return file_data.rids.size(); }

void Font::clear_cache()
{
	_clear_cache();
	file_data.rids.clear();
	emit_changed();
}

void Font::remove_cache(int p_cache_index)
{
	ERR_FAIL_INDEX(p_cache_index, file_data.rids.size());
	if (file_data.rids[p_cache_index].is_valid() && (TS != nullptr)) {
		TS->free_rid(file_data.rids.write[p_cache_index]);
	}
	file_data.rids.remove_at(p_cache_index);
	emit_changed();
}

bool Font::get_language_support_override(const String& p_language) const
{
	return file_data.language_support_overrides.has(p_language)
		? file_data.language_support_overrides[p_language]
		: false;
}

Vector<String> Font::get_language_support_overrides() const
{
	PackedStringArray out;
	for (const KeyValue<String, bool>& E : file_data.language_support_overrides) {
		out.push_back(E.key);
	}
	return out;
}

bool Font::get_script_support_override(const String& p_script) const
{
	return file_data.script_support_overrides.has(p_script)
		? file_data.script_support_overrides[p_script]
		: false;
}

Vector<String> Font::get_script_support_overrides() const
{
	PackedStringArray out;
	for (const KeyValue<String, bool>& E : file_data.script_support_overrides) {
		out.push_back(E.key);
	}
	return out;
}

Ref<Font> Font::get_base_font() const
{
	if (kind == KIND_VARIATION && var_data) {
		return var_data->base_font;
	}
	if (kind == KIND_SYSTEM && sys_data) {
		return sys_data->base_font;
	}
	return Ref<Font>();
}

void Font::set_base_font(const Ref<Font>& p_font)
{
	if (!var_data) {
		return;
	}
	ERR_FAIL_COND_MSG(_is_base_cyclic(p_font, 0), "Cyclic font reference.");
	var_data->base_font = p_font;
	_invalidate_rids();
}

Ref<Font> Font::_get_base_font_or_default() const
{
	Ref<Font> bf = get_base_font();
	if (bf.is_valid()) {
		return bf;
	}
	return ThemeDB::get_fallback_font();
}

void Font::set_variation_embolden(float p_strength)
{
	if (var_data && var_data->variation_embolden != p_strength) {
		var_data->variation_embolden = p_strength;
		_invalidate_rids();
	}
}

float Font::get_variation_embolden() const { return var_data ? var_data->variation_embolden : 0.0f; }

void Font::set_variation_transform(Transform2D p_transform)
{
	if (var_data && var_data->variation_transform != p_transform) {
		var_data->variation_transform = p_transform;
		_invalidate_rids();
	}
}

Transform2D Font::get_variation_transform() const { return var_data ? var_data->variation_transform : Transform2D(); }

void Font::set_variation_face_index(int p_face_index)
{
	if (var_data && var_data->variation_face_index != p_face_index) {
		var_data->variation_face_index = p_face_index;
		_invalidate_rids();
	}
}

int Font::get_variation_face_index() const { return var_data ? var_data->variation_face_index : 0; }

void Font::set_spacing(TextServer::SpacingType p_spacing, int p_value)
{
	ERR_FAIL_INDEX((int)p_spacing, TextServer::SPACING_MAX);
	if (var_data && var_data->extra_spacing[p_spacing] != p_value) {
		var_data->extra_spacing[p_spacing] = p_value;
		_invalidate_rids();
	}
}

void Font::set_baseline_offset(float p_baseline_offset)
{
	if (var_data && var_data->baseline_offset != p_baseline_offset) {
		var_data->baseline_offset = p_baseline_offset;
		_invalidate_rids();
	}
}

float Font::get_baseline_offset() const { return var_data ? var_data->baseline_offset : 0.0f; }

void Font::set_palette_index(int64_t p_palette_index)
{
	if (var_data && var_data->palette_index != p_palette_index) {
		var_data->palette_index = p_palette_index;
		_invalidate_rids();
	}
}

int64_t Font::get_palette_index() const { return var_data ? var_data->palette_index : 0; }

void Font::set_palette_custom_colors(const Vector<Color>& p_colors)
{
	if (var_data && var_data->custom_colors != p_colors) {
		var_data->custom_colors = p_colors;
		_invalidate_rids();
	}
}

Vector<Color> Font::get_palette_custom_colors() const { return var_data ? var_data->custom_colors : Vector<Color>(); }

void Font::set_font_names(const PackedStringArray& p_names)
{
	if (sys_data && sys_data->names != p_names) {
		sys_data->names = p_names;
		_update_base_font();
	}
}

PackedStringArray Font::get_font_names() const { return sys_data ? sys_data->names : PackedStringArray(); }

void Font::set_font_italic(bool p_italic)
{
	if (sys_data && sys_data->italic != p_italic) {
		sys_data->italic = p_italic;
		_update_base_font();
	}
}

bool Font::get_font_italic() const { return sys_data ? sys_data->italic : false; }

void Font::_update_base_font() {}

Error Font::_load_bitmap_font(const String&, List<String>*) { return ERR_UNAVAILABLE; }

void Font::set_transform(int p_cache_index, Transform2D p_transform) {}

void Font::set_texture_offsets(int p_cache_index, const Vector2i& p_size, int p_texture_index,
	const PackedInt32Array& p_offset) {}

void Font::set_texture_image(
	int p_cache_index, const Vector2i& p_size, int p_texture_index, const Ref<Image>& p_image) {}

void Font::set_subpixel_positioning(TextServer::SubpixelPositioning p_subpixel)
{
	if (file_data.subpixel_positioning != p_subpixel) {
		file_data.subpixel_positioning = p_subpixel;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_subpixel_positioning(p_subpixel);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_subpixel_positioning(file_data.rids[i], file_data.subpixel_positioning);
			}
		}
	}
}

void Font::set_script_support_override(const String& p_script, bool p_supported) {}

void Font::set_oversampling(real_t p_oversampling)
{
	if (file_data.oversampling_override != p_oversampling) {
		file_data.oversampling_override = p_oversampling;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_oversampling(p_oversampling);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_oversampling(file_data.rids[i], file_data.oversampling_override);
			}
		}
	}
}

void Font::set_multichannel_signed_distance_field(bool p_msdf)
{
	if (file_data.msdf != p_msdf) {
		file_data.msdf = p_msdf;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_multichannel_signed_distance_field(p_msdf);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_multichannel_signed_distance_field(file_data.rids[i], file_data.msdf);
			}
		}
	}
}

void Font::set_msdf_size(int p_msdf_size)
{
	if (file_data.msdf_size != p_msdf_size) {
		file_data.msdf_size = p_msdf_size;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_msdf_size(p_msdf_size);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_msdf_size(file_data.rids[i], file_data.msdf_size);
			}
		}
	}
}

void Font::set_msdf_pixel_range(int p_msdf_pixel_range)
{
	if (file_data.msdf_pixel_range != p_msdf_pixel_range) {
		file_data.msdf_pixel_range = p_msdf_pixel_range;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_msdf_pixel_range(p_msdf_pixel_range);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_msdf_pixel_range(file_data.rids[i], file_data.msdf_pixel_range);
			}
		}
	}
}

void Font::set_modulate_color_glyphs(bool p_modulate)
{
	if (file_data.modulate_color_glyphs != p_modulate) {
		file_data.modulate_color_glyphs = p_modulate;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_modulate_color_glyphs(p_modulate);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_modulate_color_glyphs(file_data.rids[i], file_data.modulate_color_glyphs);
			}
		}
	}
}

void Font::set_language_support_override(const String& p_language, bool p_supported) {}

void Font::set_kerning(
	int p_cache_index, int p_size, const Vector2i& p_glyph_pair, const Vector2& p_kerning) {}

void Font::set_keep_rounding_remainders(bool p_keep_rounding_remainders)
{
	if (file_data.keep_rounding_remainders != p_keep_rounding_remainders) {
		file_data.keep_rounding_remainders = p_keep_rounding_remainders;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_keep_rounding_remainders(p_keep_rounding_remainders);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_keep_rounding_remainders(file_data.rids[i], file_data.keep_rounding_remainders);
			}
		}
	}
}

void Font::set_hinting(TextServer::Hinting p_hinting)
{
	if (file_data.hinting != p_hinting) {
		file_data.hinting = p_hinting;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_hinting(p_hinting);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_hinting(file_data.rids[i], file_data.hinting);
			}
		}
	}
}

void Font::set_glyph_uv_rect(
	int p_cache_index, const Vector2i& p_size, int32_t p_glyph, const Rect2& p_uv_rect) {}

void Font::set_glyph_texture_idx(
	int p_cache_index, const Vector2i& p_size, int32_t p_glyph, int p_texture_idx) {}

void Font::set_glyph_size(
	int p_cache_index, const Vector2i& p_size, int32_t p_glyph, const Vector2& p_gl_size) {}

void Font::set_glyph_offset(
	int p_cache_index, const Vector2i& p_size, int32_t p_glyph, const Vector2& p_offset) {}

void Font::set_glyph_advance(
	int p_cache_index, int p_size, int32_t p_glyph, const Vector2& p_advance) {}

void Font::set_generate_mipmaps(bool p_generate_mipmaps)
{
	if (file_data.mipmaps != p_generate_mipmaps) {
		file_data.mipmaps = p_generate_mipmaps;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_generate_mipmaps(p_generate_mipmaps);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_generate_mipmaps(file_data.rids[i], file_data.mipmaps);
			}
		}
	}
}

void Font::set_force_autohinter(bool p_force_autohinter)
{
	if (file_data.force_autohinter != p_force_autohinter) {
		file_data.force_autohinter = p_force_autohinter;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_force_autohinter(p_force_autohinter);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_force_autohinter(file_data.rids[i], file_data.force_autohinter);
			}
		}
	}
}

void Font::set_font_weight(int p_weight)
{
	if (kind == KIND_SYSTEM && sys_data && sys_data->weight != p_weight) {
		sys_data->weight = CLAMP(p_weight, 100, 999);
		_update_base_font();
	}
}

void Font::set_font_style(uint32_t p_style) {}

void Font::set_font_style_name(const String& p_name) {}

void Font::set_font_stretch(int p_stretch)
{
	if (kind == KIND_SYSTEM && sys_data && sys_data->stretch != p_stretch) {
		sys_data->stretch = CLAMP(p_stretch, 50, 200);
		_update_base_font();
	}
}

void Font::set_font_name(const String& p_name) {}

void Font::set_fixed_size_scale_mode(TextServer::FixedSizeScaleMode p_fixed_size_scale_mode)
{
	if (file_data.fixed_size_scale_mode != p_fixed_size_scale_mode) {
		file_data.fixed_size_scale_mode = p_fixed_size_scale_mode;
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_fixed_size_scale_mode(file_data.rids[i], file_data.fixed_size_scale_mode);
			}
		}
	}
}

void Font::set_fixed_size(int p_fixed_size)
{
	if (file_data.fixed_size != p_fixed_size) {
		file_data.fixed_size = p_fixed_size;
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_fixed_size(file_data.rids[i], file_data.fixed_size);
			}
		}
	}
}

void Font::set_face_index(int p_cache_index, int64_t p_index) {}

void Font::set_extra_spacing(
	int p_cache_index, TextServer::SpacingType p_spacing, int64_t p_value) {}

void Font::set_extra_baseline_offset(int p_cache_index, float p_baseline_offset) {}

void Font::set_embolden(int p_cache_index, float p_strength) {}

void Font::set_disable_embedded_bitmaps(bool p_disable_embedded_bitmaps)
{
	if (file_data.disable_embedded_bitmaps != p_disable_embedded_bitmaps) {
		file_data.disable_embedded_bitmaps = p_disable_embedded_bitmaps;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_disable_embedded_bitmaps(p_disable_embedded_bitmaps);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_disable_embedded_bitmaps(file_data.rids[i], file_data.disable_embedded_bitmaps);
			}
		}
	}
}

void Font::set_cache_underline_thickness(
	int p_cache_index, int p_size, real_t p_underline_thickness) {}

void Font::set_cache_underline_position(
	int p_cache_index, int p_size, real_t p_underline_position) {}

void Font::set_cache_scale(int p_cache_index, int p_size, real_t p_scale) {}

void Font::set_cache_descent(int p_cache_index, int p_size, real_t p_descent) {}

void Font::set_cache_ascent(int p_cache_index, int p_size, real_t p_ascent) {}

void Font::set_antialiasing(TextServer::FontAntialiasing p_antialiasing)
{
	if (file_data.antialiasing != p_antialiasing) {
		file_data.antialiasing = p_antialiasing;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_antialiasing(p_antialiasing);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_antialiasing(file_data.rids[i], file_data.antialiasing);
			}
		}
	}
}

void Font::set_allow_system_fallback(bool p_allow_system_fallback)
{
	if (file_data.allow_system_fallback != p_allow_system_fallback) {
		file_data.allow_system_fallback = p_allow_system_fallback;
		if (kind == KIND_SYSTEM && sys_data && sys_data->base_font.is_valid()) {
			sys_data->base_font->set_allow_system_fallback(p_allow_system_fallback);
			emit_changed();
		}
		for (int i = 0; i < file_data.rids.size(); i++) {
			if (file_data.rids[i].is_valid() && (TS != nullptr)) {
				TS->font_set_allow_system_fallback(file_data.rids[i], file_data.allow_system_fallback);
			}
		}
	}
}

void Font::render_range(
	int p_cache_index, const Vector2i& p_size, char32_t p_start, char32_t p_end) {}

void Font::render_glyph(int p_cache_index, const Vector2i& p_size, int32_t p_index) {}

void Font::remove_texture(int p_cache_index, const Vector2i& p_size, int p_texture_index) {}

void Font::remove_size_cache(int p_cache_index, const Vector2i& p_size) {}

void Font::remove_script_support_override(const String& p_script) {}

void Font::remove_language_support_override(const String& p_language) {}

void Font::remove_kerning(int p_cache_index, int p_size, const Vector2i& p_glyph_pair) {}

void Font::remove_glyph(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) {}

Transform2D Font::get_transform(int p_cache_index) const { return Transform2D(); }

PackedInt32Array Font::get_texture_offsets(
	int p_cache_index, const Vector2i& p_size, int p_texture_index) const { return PackedInt32Array(); }

Ref<Image> Font::get_texture_image(
	int p_cache_index, const Vector2i& p_size, int p_texture_index) const
{
	Ref<Image> i = memnew(Image);
	return i;
}

int Font::get_texture_count(int p_cache_index, const Vector2i& p_size) const { return 0; }

Vector2 Font::get_kerning(int p_cache_index, int p_size, const Vector2i& p_glyph_pair) const { return Vector2(); }

Rect2 Font::get_glyph_uv_rect(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const { return Rect2(); }

int Font::get_glyph_texture_idx(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const { return 0; }

Vector2 Font::get_glyph_size(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const { return Vector2(); }

Vector2 Font::get_glyph_offset(int p_cache_index, const Vector2i& p_size, int32_t p_glyph) const { return Vector2(); }

PackedInt32Array Font::get_glyph_list(int p_cache_index, const Vector2i& p_size) const { return PackedInt32Array(); }

int32_t Font::get_glyph_index(int p_size, char32_t p_char, char32_t p_variation_selector) const { return 0; }

Vector2 Font::get_glyph_advance(int p_cache_index, int p_size, int32_t p_glyph) const { return Vector2(); }

int64_t Font::get_face_index(int p_cache_index) const { return 0; }

int64_t Font::get_extra_spacing(int p_cache_index, TextServer::SpacingType p_spacing) const { return 0; }

float Font::get_extra_baseline_offset(int p_cache_index) const { return 0.0f; }

float Font::get_embolden(int p_cache_index) const { return 0.0f; }

char32_t Font::get_char_from_glyph_index(int p_size, int32_t p_glyph_index) const { return ' '; }

real_t Font::get_cache_underline_thickness(int p_cache_index, int p_size) const { return 0.0f; }

real_t Font::get_cache_underline_position(int p_cache_index, int p_size) const { return 0.0f; }

real_t Font::get_cache_scale(int p_cache_index, int p_size) const { return 0.0f; }

real_t Font::get_cache_descent(int p_cache_index, int p_size) const { return 0.0f; }

real_t Font::get_cache_ascent(int p_cache_index, int p_size) const { return 0.0f; }

void Font::clear_textures(int p_cache_index, const Vector2i& p_size) {}

void Font::clear_size_cache(int p_cache_index) {}

void Font::clear_kerning_map(int p_cache_index, int p_size) {}

void Font::clear_glyphs(int p_cache_index, const Vector2i& p_size) {}

RID Font::_get_rid() const
{
	if (kind == KIND_VARIATION) {
		Ref<Font> f = _get_base_font_or_default();
		return f.is_valid() ? f->_get_rid() : RID();
	}
	if (kind == KIND_SYSTEM) {
		return (sys_data && sys_data->base_font.is_valid()) ? sys_data->base_font->_get_rid() : RID();
	}
	if ((TS == nullptr) || file_data.data_ptr == nullptr || file_data.data_size == 0) {
		return RID();
	}
	if (unlikely(file_data.rids.is_empty())) {
		file_data.rids.resize(1);
	}
	if (unlikely(!file_data.rids[0].is_valid())) {
		RID rid = TS->create_font();
		if (rid.is_valid()) {
			TS->font_set_data_ptr(rid, file_data.data_ptr, file_data.data_size);
			TS->font_set_antialiasing(rid, file_data.antialiasing);
			TS->font_set_generate_mipmaps(rid, file_data.mipmaps);
			TS->font_set_disable_embedded_bitmaps(rid, file_data.disable_embedded_bitmaps);
			TS->font_set_multichannel_signed_distance_field(rid, file_data.msdf);
			TS->font_set_msdf_pixel_range(rid, file_data.msdf_pixel_range);
			TS->font_set_msdf_size(rid, file_data.msdf_size);
			TS->font_set_fixed_size(rid, file_data.fixed_size);
			TS->font_set_fixed_size_scale_mode(rid, file_data.fixed_size_scale_mode);
			TS->font_set_force_autohinter(rid, file_data.force_autohinter);
			TS->font_set_modulate_color_glyphs(rid, file_data.modulate_color_glyphs);
			TS->font_set_allow_system_fallback(rid, file_data.allow_system_fallback);
			TS->font_set_hinting(rid, file_data.hinting);
			TS->font_set_subpixel_positioning(rid, file_data.subpixel_positioning);
			TS->font_set_keep_rounding_remainders(rid, file_data.keep_rounding_remainders);
			TS->font_set_oversampling(rid, file_data.oversampling_override);
			file_data.rids.write[0] = rid;
		}
	}
	return file_data.rids[0];
}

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

// ---------------------------------------------------------------------------
// TextLine
// ---------------------------------------------------------------------------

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

// ---------------------------------------------------------------------------
// NavigationMesh
// ---------------------------------------------------------------------------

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

