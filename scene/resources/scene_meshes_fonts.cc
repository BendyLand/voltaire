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
#include "core/io/resource_io.hh"
#include "core/io/net_socket.hh"
#include "core/io/ip.hh"
#include "servers/display/display_server.hh"
#include "scene/main/scene_tree.hh"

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


#if !defined(_3D_DISABLED)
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

void Skin::set_bind_name(int p_index, const String& p_name)
{
	ERR_FAIL_INDEX(p_index, bind_count);
	binds_ptr[p_index].first.second = p_name;
	emit_changed();
}

// ---------------------------------------------------------------------------
// ModelImporter3D (glTF 2.0 / GLB, FBX & OBJ+MTL via ufbx, STL, PLY)
// ---------------------------------------------------------------------------

#include <ufbx.h>

namespace ModelImporter3D
{

namespace
{

struct RawBlendTarget
{
	LocalVector<Vector3> pos_deltas;
	LocalVector<Vector3> nrm_deltas;
	LocalVector<Vector3> tan_deltas;
};

struct RawSurfaceBuild
{
	String name;
	Mesh::PrimitiveType primitive = Mesh::PRIMITIVE_TRIANGLES;
	Ref<Material> material;

	LocalVector<Vector3> positions;
	LocalVector<Vector3> normals;
	LocalVector<Vector4> tangents;
	LocalVector<Vector2> uvs;
	LocalVector<Vector2> uv2s;
	LocalVector<Color> colors; // Stored in sRGB [0..1]
	LocalVector<uint16_t> bones;
	LocalVector<float> weights;
	int bone_stride = 0; // 0, 4, or 8
	LocalVector<uint32_t> indices;
	LocalVector<RawBlendTarget> blend_targets;
};

static String _extract_lower_ext(const String& p_ext_or_path)
{
	String s = p_ext_or_path.strip_edges().to_lower();
	int q = s.find("?");
	if (q >= 0) {
		s = s.substr(0, q);
	}
	if (s.begins_with(".")) {
		s = s.substr(1);
	} else if (s.contains(".")) {
		s = s.get_extension();
	}
	return s;
}

static String _sanitize_node_name(const String& p_raw, const char* p_fallback)
{
	String out;
	for (int i = 0; i < p_raw.length(); i++) {
		char32_t c = p_raw[i];
		if (c == '/' || c == ':' || c == '@' || c == '%' || c == '"' || c < 32) {
			out += "_";
		} else {
			out += String::chr(c);
		}
	}
	out = out.strip_edges();
	if (out.is_empty()) {
		out = String::utf8(p_fallback ? p_fallback : "Node3D");
	}
	return out;
}

static String _uri_decode(const String& p_uri)
{
	CharString utf8 = p_uri.utf8();
	const char* s = utf8.get_data();
	const int len = utf8.length();
	LocalVector<char> decoded;
	decoded.reserve(len + 1);
	auto hex_val = [](char c) -> int {
		if (c >= '0' && c <= '9') return c - '0';
		if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
		if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
		return -1;
	};
	for (int i = 0; i < len; i++) {
		if (s[i] == '%' && i + 2 < len) {
			int hi = hex_val(s[i + 1]);
			int lo = hex_val(s[i + 2]);
			if (hi >= 0 && lo >= 0) {
				decoded.push_back((char)((hi << 4) | lo));
				i += 2;
				continue;
			}
		}
		decoded.push_back(s[i]);
	}
	decoded.push_back('\0');
	return String::utf8(decoded.ptr());
}

static Ref<Texture2D> _create_texture_from_image(const Ref<Image>& p_img)
{
	if (p_img.is_null() || p_img->is_empty()) {
		return Ref<Texture2D>();
	}
	if (!p_img->is_compressed() && !p_img->has_mipmaps() &&
		p_img->get_width() >= 2 && p_img->get_height() >= 2) {
		p_img->generate_mipmaps();
	}
	return ImageTexture::create_from_image(p_img);
}

static Ref<Texture2D> _load_texture_from_bytes(
	const uint8_t* p_bytes, int p_len, const String& p_hint = String())
{
	if (!p_bytes || p_len <= 4) {
		return Ref<Texture2D>();
	}
	Ref<Image> img;
	String hint = p_hint.to_lower();

	if (p_len >= 8 && p_bytes[0] == 0x89 && p_bytes[1] == 'P' && p_bytes[2] == 'N' && p_bytes[3] == 'G') {
		if (Image::_png_mem_loader_func) {
			img = Image::_png_mem_loader_func(p_bytes, p_len);
		}
	} else if (p_len >= 3 && p_bytes[0] == 0xFF && p_bytes[1] == 0xD8 && p_bytes[2] == 0xFF) {
		if (Image::_jpg_mem_loader_func) {
			img = Image::_jpg_mem_loader_func(p_bytes, p_len);
		}
	} else if (p_len >= 12 && memcmp(p_bytes, "RIFF", 4) == 0 && memcmp(p_bytes + 8, "WEBP", 4) == 0) {
		if (Image::_webp_mem_loader_func) {
			img = Image::_webp_mem_loader_func(p_bytes, p_len);
		}
	} else if (p_len >= 2 && p_bytes[0] == 'B' && p_bytes[1] == 'M') {
		if (Image::_bmp_mem_loader_func) {
			img = Image::_bmp_mem_loader_func(p_bytes, p_len);
		}
	} else if (p_len >= 4 && memcmp(p_bytes, "DDS ", 4) == 0) {
		if (Image::_dds_mem_loader_func) {
			img = Image::_dds_mem_loader_func(p_bytes, p_len);
		}
	} else if (p_len >= 6 && p_bytes[0] == 0xAB && p_bytes[1] == 'K' && p_bytes[2] == 'T' && p_bytes[3] == 'X') {
		if (Image::_ktx_mem_loader_func) {
			img = Image::_ktx_mem_loader_func(p_bytes, p_len);
		}
	}

	if ((img.is_null() || img->is_empty()) && (hint.contains("tga") || Image::_tga_mem_loader_func)) {
		if (hint.contains("tga") && Image::_tga_mem_loader_func) {
			img = Image::_tga_mem_loader_func(p_bytes, p_len);
		}
	}
	if (img.is_null() || img->is_empty()) {
		if (Image::_png_mem_loader_func) {
			img = Image::_png_mem_loader_func(p_bytes, p_len);
		}
		if ((img.is_null() || img->is_empty()) && Image::_jpg_mem_loader_func) {
			img = Image::_jpg_mem_loader_func(p_bytes, p_len);
		}
		if ((img.is_null() || img->is_empty()) && Image::_webp_mem_loader_func) {
			img = Image::_webp_mem_loader_func(p_bytes, p_len);
		}
		if ((img.is_null() || img->is_empty()) && Image::_tga_mem_loader_func) {
			img = Image::_tga_mem_loader_func(p_bytes, p_len);
		}
	}

	return _create_texture_from_image(img);
}

static bool _decode_data_uri(const String& p_uri, Vector<uint8_t>& r_bytes, String& r_mime)
{
	if (!p_uri.begins_with("data:")) {
		return false;
	}
	int comma = p_uri.find(",");
	if (comma < 0) {
		return false;
	}
	String header = p_uri.substr(5, comma - 5);
	r_mime = header.to_lower();
	String payload = p_uri.substr(comma + 1);
	if (r_mime.contains(";base64")) {
		CharString b64 = payload.utf8();
		const size_t src_len = (size_t)b64.length();
		if (src_len == 0) {
			r_bytes.clear();
			return true;
		}
		r_bytes.resize((int)(src_len * 3 / 4 + 8));
		size_t out_len = 0;
		if (CryptoCore::b64_decode(r_bytes.ptrw(), (size_t)r_bytes.size(), &out_len,
				reinterpret_cast<const uint8_t*>(b64.get_data()), src_len) != OK) {
			r_bytes.clear();
			return false;
		}
		r_bytes.resize((int)out_len);
		return true;
	}
	String decoded = _uri_decode(payload);
	CharString raw = decoded.utf8();
	r_bytes.resize(raw.length());
	if (raw.length() > 0) {
		memcpy(r_bytes.ptrw(), raw.get_data(), (size_t)raw.length());
	}
	return true;
}

static String _find_existing_external_asset(const String& p_base_dir, const String& p_raw_rel)
{
	if (p_raw_rel.is_empty()) {
		return String();
	}
	String clean = _uri_decode(p_raw_rel).replace("\\", "/").strip_edges();
	if (clean.is_empty()) {
		return String();
	}

	String direct = resolve_model_path(clean);
	if (FileAccess::exists(direct)) {
		return direct;
	}
	if (!p_base_dir.is_empty()) {
		String joined = resolve_model_path(p_base_dir.path_join(clean).simplify_path());
		if (FileAccess::exists(joined)) {
			return joined;
		}
		String fname = clean.get_file();
		if (!fname.is_empty()) {
			const char* const subdirs[] = { "", "textures", "Textures", "tex", "../textures", "../Textures" };
			for (size_t i = 0; i < sizeof(subdirs) / sizeof(subdirs[0]); i++) {
				String cand = subdirs[i][0]
								  ? p_base_dir.path_join(subdirs[i]).path_join(fname).simplify_path()
								  : p_base_dir.path_join(fname).simplify_path();
				cand = resolve_model_path(cand);
				if (FileAccess::exists(cand)) {
					return cand;
				}
			}
		}
	}
	return String();
}

static Ref<Texture2D> _load_external_texture(
	const String& p_base_dir, const String& p_raw_uri, HashMap<String, Ref<Texture2D>>& r_cache)
{
	if (p_raw_uri.is_empty()) {
		return Ref<Texture2D>();
	}
	if (p_raw_uri.begins_with("data:")) {
		Vector<uint8_t> bytes;
		String mime;
		if (_decode_data_uri(p_raw_uri, bytes, mime)) {
			return _load_texture_from_bytes(bytes.ptr(), bytes.size(), mime);
		}
		return Ref<Texture2D>();
	}

	String resolved = _find_existing_external_asset(p_base_dir, p_raw_uri);
	if (resolved.is_empty()) {
		return Ref<Texture2D>();
	}
	if (const Ref<Texture2D>* cached = r_cache.getptr(resolved)) {
		return *cached;
	}
	Ref<Image> img;
	img.instantiate();
	if (ImageLoader::load_image(resolved, img) != OK || img.is_null() || img->is_empty()) {
		return Ref<Texture2D>();
	}
	Ref<Texture2D> tex = _create_texture_from_image(img);
	if (tex.is_valid()) {
		r_cache[resolved] = tex;
	}
	return tex;
}

static void _generate_missing_normals(RawSurfaceBuild& r_surf)
{
	const uint32_t vc = r_surf.positions.size();
	if (vc == 0) {
		return;
	}
	r_surf.normals.resize(vc);
	for (uint32_t i = 0; i < vc; i++) {
		r_surf.normals[i] = Vector3();
	}

	if (r_surf.primitive == Mesh::PRIMITIVE_TRIANGLES) {
		const bool indexed = !r_surf.indices.is_empty();
		const uint32_t count = indexed ? r_surf.indices.size() : vc;
		for (uint32_t k = 0; k + 2 < count; k += 3) {
			uint32_t i0 = indexed ? r_surf.indices[k + 0] : (k + 0);
			uint32_t i1 = indexed ? r_surf.indices[k + 1] : (k + 1);
			uint32_t i2 = indexed ? r_surf.indices[k + 2] : (k + 2);
			if (i0 >= vc || i1 >= vc || i2 >= vc) {
				continue;
			}
			// Cross product matching counter-clockwise front-face winding in right-handed space
			Vector3 e1 = r_surf.positions[i1] - r_surf.positions[i0];
			Vector3 e2 = r_surf.positions[i2] - r_surf.positions[i0];
			Vector3 fn = e1.cross(e2);
			r_surf.normals[i0] += fn;
			r_surf.normals[i1] += fn;
			r_surf.normals[i2] += fn;
		}
	}

	for (uint32_t i = 0; i < vc; i++) {
		if (r_surf.normals[i].length_squared() > 1e-16f) {
			r_surf.normals[i].normalize();
		} else {
			r_surf.normals[i] = Vector3(0.0f, 1.0f, 0.0f);
		}
	}
}

static void _generate_missing_tangents(RawSurfaceBuild& r_surf)
{
	const uint32_t vc = r_surf.positions.size();
	if (vc == 0 || r_surf.normals.size() != vc || r_surf.uvs.size() != vc ||
		r_surf.primitive != Mesh::PRIMITIVE_TRIANGLES) {
		return;
	}

	if (SurfaceTool::generate_tangents_func && !r_surf.indices.is_empty() &&
		(r_surf.indices.size() % 3 == 0)) {
		const uint32_t corner_count = r_surf.indices.size();
		LocalVector<float> pos_f;
		LocalVector<float> nrm_f;
		LocalVector<float> uv_f;
		LocalVector<float> tan_out;
		pos_f.resize(vc * 3);
		nrm_f.resize(vc * 3);
		uv_f.resize(vc * 2);
		tan_out.resize(corner_count * 4);
		for (uint32_t i = 0; i < vc; i++) {
			pos_f[i * 3 + 0] = r_surf.positions[i].x;
			pos_f[i * 3 + 1] = r_surf.positions[i].y;
			pos_f[i * 3 + 2] = r_surf.positions[i].z;
			nrm_f[i * 3 + 0] = r_surf.normals[i].x;
			nrm_f[i * 3 + 1] = r_surf.normals[i].y;
			nrm_f[i * 3 + 2] = r_surf.normals[i].z;
			uv_f[i * 2 + 0] = r_surf.uvs[i].x;
			uv_f[i * 2 + 1] = r_surf.uvs[i].y;
		}
		SurfaceTool::generate_tangents_func(tan_out.ptr(),
			r_surf.indices.ptr(), corner_count,
			pos_f.ptr(), vc, sizeof(float) * 3,
			nrm_f.ptr(), sizeof(float) * 3,
			uv_f.ptr(), sizeof(float) * 2, 0);

		LocalVector<Vector3> acc_xyz;
		LocalVector<float> acc_w;
		acc_xyz.resize(vc);
		acc_w.resize(vc);
		for (uint32_t i = 0; i < vc; i++) {
			acc_xyz[i] = Vector3();
			acc_w[i] = 0.0f;
		}
		for (uint32_t k = 0; k < corner_count; k++) {
			uint32_t vi = r_surf.indices[k];
			if (vi < vc) {
				acc_xyz[vi] += Vector3(
					tan_out[k * 4 + 0], tan_out[k * 4 + 1], tan_out[k * 4 + 2]);
				acc_w[vi] += tan_out[k * 4 + 3];
			}
		}
		r_surf.tangents.resize(vc);
		for (uint32_t i = 0; i < vc; i++) {
			const Vector3& n = r_surf.normals[i];
			Vector3 ortho = acc_xyz[i] - n * n.dot(acc_xyz[i]);
			if (ortho.length_squared() > 1e-12f) {
				ortho.normalize();
				r_surf.tangents[i] = Vector4(
					ortho.x, ortho.y, ortho.z, acc_w[i] < 0.0f ? -1.0f : 1.0f);
			} else {
				Vector3 fb = Vector3(n.z, -n.x, n.y).cross(n);
				if (fb.length_squared() <= 1e-12f) {
					fb = Vector3(1.0f, 0.0f, 0.0f);
				} else {
					fb.normalize();
				}
				r_surf.tangents[i] = Vector4(fb.x, fb.y, fb.z, 1.0f);
			}
		}
		return;
	}

	// Lengyel / Gram-Schmidt triangle tangent computation fallback
	LocalVector<Vector3> tan1;
	LocalVector<Vector3> tan2;
	tan1.resize(vc);
	tan2.resize(vc);
	for (uint32_t i = 0; i < vc; i++) {
		tan1[i] = Vector3();
		tan2[i] = Vector3();
	}

	const bool indexed = !r_surf.indices.is_empty();
	const uint32_t count = indexed ? r_surf.indices.size() : vc;
	for (uint32_t k = 0; k + 2 < count; k += 3) {
		uint32_t i0 = indexed ? r_surf.indices[k + 0] : (k + 0);
		uint32_t i1 = indexed ? r_surf.indices[k + 1] : (k + 1);
		uint32_t i2 = indexed ? r_surf.indices[k + 2] : (k + 2);
		if (i0 >= vc || i1 >= vc || i2 >= vc) {
			continue;
		}
		Vector3 dp1 = r_surf.positions[i1] - r_surf.positions[i0];
		Vector3 dp2 = r_surf.positions[i2] - r_surf.positions[i0];
		Vector2 duv1 = r_surf.uvs[i1] - r_surf.uvs[i0];
		Vector2 duv2 = r_surf.uvs[i2] - r_surf.uvs[i0];
		float det = duv1.x * duv2.y - duv2.x * duv1.y;
		if (Math::abs(det) <= 1e-10f) {
			continue;
		}
		float inv_det = 1.0f / det;
		Vector3 sdir = (dp1 * duv2.y - dp2 * duv1.y) * inv_det;
		Vector3 tdir = (dp2 * duv1.x - dp1 * duv2.x) * inv_det;
		tan1[i0] += sdir;
		tan1[i1] += sdir;
		tan1[i2] += sdir;
		tan2[i0] += tdir;
		tan2[i1] += tdir;
		tan2[i2] += tdir;
	}

	r_surf.tangents.resize(vc);
	for (uint32_t i = 0; i < vc; i++) {
		const Vector3& n = r_surf.normals[i];
		const Vector3& t = tan1[i];
		Vector3 ortho = t - n * n.dot(t);
		if (ortho.length_squared() > 1e-12f) {
			ortho.normalize();
			float w = (n.cross(t).dot(tan2[i]) < 0.0f) ? -1.0f : 1.0f;
			r_surf.tangents[i] = Vector4(ortho.x, ortho.y, ortho.z, w);
		} else {
			Vector3 fb = Vector3(n.z, -n.x, n.y).cross(n);
			if (fb.length_squared() <= 1e-12f) {
				fb = Vector3(1.0f, 0.0f, 0.0f);
			} else {
				fb.normalize();
			}
			r_surf.tangents[i] = Vector4(fb.x, fb.y, fb.z, 1.0f);
		}
	}
}

static void _transform_raw_surface(RawSurfaceBuild& r_surf, const Transform3D& p_xform)
{
	if (p_xform == Transform3D()) {
		return;
	}
	const Basis nrm_basis = p_xform.basis.inverse().transposed();
	const float det_sign = (p_xform.basis.determinant() < 0.0f) ? -1.0f : 1.0f;

	for (uint32_t i = 0; i < r_surf.positions.size(); i++) {
		r_surf.positions[i] = p_xform.xform(r_surf.positions[i]);
	}
	for (uint32_t i = 0; i < r_surf.normals.size(); i++) {
		Vector3 n = nrm_basis.xform(r_surf.normals[i]);
		r_surf.normals[i] = n.length_squared() > 1e-12f ? n.normalized() : Vector3(0.0f, 1.0f, 0.0f);
	}
	for (uint32_t i = 0; i < r_surf.tangents.size(); i++) {
		Vector4 t4 = r_surf.tangents[i];
		Vector3 t = p_xform.basis.xform(Vector3(t4.x, t4.y, t4.z));
		if (t.length_squared() > 1e-12f) {
			t.normalize();
		}
		r_surf.tangents[i] = Vector4(t.x, t.y, t.z, t4.w * det_sign);
	}
	for (uint32_t b = 0; b < r_surf.blend_targets.size(); b++) {
		RawBlendTarget& bt = r_surf.blend_targets[b];
		for (uint32_t i = 0; i < bt.pos_deltas.size(); i++) {
			bt.pos_deltas[i] = p_xform.basis.xform(bt.pos_deltas[i]);
		}
		for (uint32_t i = 0; i < bt.nrm_deltas.size(); i++) {
			bt.nrm_deltas[i] = nrm_basis.xform(bt.nrm_deltas[i]);
		}
		for (uint32_t i = 0; i < bt.tan_deltas.size(); i++) {
			bt.tan_deltas[i] = p_xform.basis.xform(bt.tan_deltas[i]);
		}
	}

	// Reverse triangle winding when negative-determinant mirror scale is baked into geometry
	if (det_sign < 0.0f && r_surf.primitive == Mesh::PRIMITIVE_TRIANGLES) {
		if (!r_surf.indices.is_empty()) {
			for (uint32_t k = 0; k + 2 < r_surf.indices.size(); k += 3) {
				SWAP(r_surf.indices[k + 1], r_surf.indices[k + 2]);
			}
		} else {
			const uint32_t vc = r_surf.positions.size();
			for (uint32_t k = 0; k + 2 < vc; k += 3) {
				SWAP(r_surf.positions[k + 1], r_surf.positions[k + 2]);
				if (r_surf.normals.size() == vc) SWAP(r_surf.normals[k + 1], r_surf.normals[k + 2]);
				if (r_surf.tangents.size() == vc) SWAP(r_surf.tangents[k + 1], r_surf.tangents[k + 2]);
				if (r_surf.uvs.size() == vc) SWAP(r_surf.uvs[k + 1], r_surf.uvs[k + 2]);
				if (r_surf.uv2s.size() == vc) SWAP(r_surf.uv2s[k + 1], r_surf.uv2s[k + 2]);
				if (r_surf.colors.size() == vc) SWAP(r_surf.colors[k + 1], r_surf.colors[k + 2]);
			}
		}
	}
}

static bool _commit_raw_surface(const Ref<ArrayMesh>& p_mesh, RawSurfaceBuild& r_surf)
{
	if (p_mesh.is_null() || r_surf.positions.is_empty()) {
		return false;
	}
	const uint32_t vc = r_surf.positions.size();

	if (r_surf.normals.size() != vc && r_surf.primitive == Mesh::PRIMITIVE_TRIANGLES) {
		_generate_missing_normals(r_surf);
	}
	if (r_surf.tangents.size() != vc && r_surf.normals.size() == vc && r_surf.uvs.size() == vc &&
		r_surf.primitive == Mesh::PRIMITIVE_TRIANGLES) {
		_generate_missing_tangents(r_surf);
	}

	// Optimize index buffer for GPU post-transform vertex cache without moving vertex indices
	if (SurfaceTool::optimize_vertex_cache_func &&
		r_surf.primitive == Mesh::PRIMITIVE_TRIANGLES &&
		!r_surf.indices.is_empty() && (r_surf.indices.size() % 3 == 0)) {
		LocalVector<uint32_t> opt_idx;
		opt_idx.resize(r_surf.indices.size());
		SurfaceTool::optimize_vertex_cache_func(
			opt_idx.ptr(), r_surf.indices.ptr(), r_surf.indices.size(), vc);
		r_surf.indices = opt_idx;
	}

	const int ic = (int)r_surf.indices.size();
	const bool has_indices = (ic > 0);
	const bool has_normals = (r_surf.normals.size() == vc);
	const bool has_tangents = (r_surf.tangents.size() == vc);
	const bool has_colors = (r_surf.colors.size() == vc);
	const bool has_uv = (r_surf.uvs.size() == vc);
	const bool has_uv2 = (r_surf.uv2s.size() == vc);
	const bool has_skin = (r_surf.bone_stride == 4 || r_surf.bone_stride == 8) &&
						  r_surf.bones.size() == vc * (uint32_t)r_surf.bone_stride &&
						  r_surf.weights.size() == vc * (uint32_t)r_surf.bone_stride;
	const bool use_8_weights = (r_surf.bone_stride == 8);

	uint64_t format = Mesh::ARRAY_FORMAT_VERTEX | Mesh::ARRAY_FLAG_FORMAT_CURRENT_VERSION;
	if (has_normals) {
		format |= Mesh::ARRAY_FORMAT_NORMAL | Mesh::ARRAY_FORMAT_TANGENT;
	} else if (has_tangents) {
		format |= Mesh::ARRAY_FORMAT_TANGENT;
	}
	if (has_colors) {
		format |= Mesh::ARRAY_FORMAT_COLOR;
	}
	if (has_uv) {
		format |= Mesh::ARRAY_FORMAT_TEX_UV;
	}
	if (has_uv2) {
		format |= Mesh::ARRAY_FORMAT_TEX_UV2;
	}
	if (has_skin) {
		format |= Mesh::ARRAY_FORMAT_BONES | Mesh::ARRAY_FORMAT_WEIGHTS;
		if (use_8_weights) {
			format |= Mesh::ARRAY_FLAG_USE_8_BONE_WEIGHTS;
		}
	}
	if (has_indices) {
		format |= Mesh::ARRAY_FORMAT_INDEX;
	}

	uint32_t offsets[RSE::ARRAY_MAX];
	uint32_t vertex_stride = 0;
	uint32_t normal_tangent_stride = 0;
	uint32_t attrib_stride = 0;
	uint32_t skin_stride = 0;
	Renderer::mesh_surface_make_offsets_from_format(
		format & (~uint64_t(RSE::ARRAY_FORMAT_INDEX)),
		(int)vc, ic, offsets, vertex_stride, normal_tangent_stride, attrib_stride, skin_stride);

	const size_t single_vb_bytes = (size_t)(vertex_stride + normal_tangent_stride) * vc;
	Vector<uint8_t> vertex_data;
	vertex_data.resize((int)single_vb_bytes);
	uint8_t* vw = vertex_data.ptrw();
	memset(vw, 0, single_vb_bytes);

	auto encode_oct_normal = [](const Vector3& p_n, uint16_t* r_dst) {
		Vector3 n = p_n.length_squared() > 1e-12f ? p_n.normalized() : Vector3(0.0f, 1.0f, 0.0f);
		Vector2 enc = n.octahedron_encode();
		r_dst[0] = (uint16_t)CLAMP(enc.x * 65535.0f, 0.0f, 65535.0f);
		r_dst[1] = (uint16_t)CLAMP(enc.y * 65535.0f, 0.0f, 65535.0f);
	};
	auto encode_oct_tangent = [](const Vector3& p_t, float p_sign, const Vector3& p_fallback_n, uint16_t* r_dst) {
		Vector3 tv = p_t;
		if (tv.length_squared() <= 1e-12f) {
			Vector3 fn = p_fallback_n.length_squared() > 1e-12f ? p_fallback_n.normalized() : Vector3(0.0f, 1.0f, 0.0f);
			tv = Vector3(fn.z, -fn.x, fn.y).cross(fn);
			if (tv.length_squared() <= 1e-12f) {
				tv = Vector3(1.0f, 0.0f, 0.0f);
			}
		}
		tv.normalize();
		Vector2 enc = tv.octahedron_tangent_encode(p_sign >= 0.0f ? 1.0f : -1.0f);
		r_dst[0] = (uint16_t)CLAMP(enc.x * 65535.0f, 0.0f, 65535.0f);
		r_dst[1] = (uint16_t)CLAMP(enc.y * 65535.0f, 0.0f, 65535.0f);
		if (r_dst[0] == 0 && r_dst[1] == 65535) {
			r_dst[0] = 65535;
		}
	};

	AABB aabb;
	for (uint32_t i = 0; i < vc; i++) {
		const Vector3& p = r_surf.positions[i];
		float* vdst = reinterpret_cast<float*>(vw + i * vertex_stride + offsets[RSE::ARRAY_VERTEX]);
		vdst[0] = p.x;
		vdst[1] = p.y;
		vdst[2] = p.z;
		if (i == 0) {
			aabb = AABB(p, Vector3(CMP_EPSILON, CMP_EPSILON, CMP_EPSILON));
		} else {
			aabb.expand_to(p);
		}

		Vector3 nrm = has_normals ? r_surf.normals[i] : Vector3(0.0f, 1.0f, 0.0f);
		if (format & Mesh::ARRAY_FORMAT_NORMAL) {
			encode_oct_normal(nrm, reinterpret_cast<uint16_t*>(
				vw + i * normal_tangent_stride + offsets[RSE::ARRAY_NORMAL]));
		}
		if (format & Mesh::ARRAY_FORMAT_TANGENT) {
			Vector4 t4 = has_tangents ? r_surf.tangents[i] : Vector4(0.0f, 0.0f, 0.0f, 1.0f);
			encode_oct_tangent(Vector3(t4.x, t4.y, t4.z), t4.w, nrm, reinterpret_cast<uint16_t*>(
				vw + i * normal_tangent_stride + offsets[RSE::ARRAY_TANGENT]));
		}
	}

	Vector<uint8_t> attribute_data;
	if (attrib_stride > 0) {
		attribute_data.resize((int)(attrib_stride * vc));
		uint8_t* aw = attribute_data.ptrw();
		memset(aw, 0, attribute_data.size());
		for (uint32_t i = 0; i < vc; i++) {
			if (has_colors) {
				const Color& c = r_surf.colors[i];
				uint8_t* cdst = aw + i * attrib_stride + offsets[RSE::ARRAY_COLOR];
				cdst[0] = (uint8_t)CLAMP(Math::round(c.r * 255.0f), 0.0f, 255.0f);
				cdst[1] = (uint8_t)CLAMP(Math::round(c.g * 255.0f), 0.0f, 255.0f);
				cdst[2] = (uint8_t)CLAMP(Math::round(c.b * 255.0f), 0.0f, 255.0f);
				cdst[3] = (uint8_t)CLAMP(Math::round(c.a * 255.0f), 0.0f, 255.0f);
			}
			if (has_uv) {
				float* uvdst = reinterpret_cast<float*>(
					aw + i * attrib_stride + offsets[RSE::ARRAY_TEX_UV]);
				uvdst[0] = r_surf.uvs[i].x;
				uvdst[1] = r_surf.uvs[i].y;
			}
			if (has_uv2) {
				float* uv2dst = reinterpret_cast<float*>(
					aw + i * attrib_stride + offsets[RSE::ARRAY_TEX_UV2]);
				uv2dst[0] = r_surf.uv2s[i].x;
				uv2dst[1] = r_surf.uv2s[i].y;
			}
		}
	}

	Vector<uint8_t> skin_data;
	if (skin_stride > 0 && has_skin) {
		const int bcount = use_8_weights ? 8 : 4;
		skin_data.resize((int)(skin_stride * vc));
		uint8_t* sw = skin_data.ptrw();
		memset(sw, 0, skin_data.size());
		for (uint32_t i = 0; i < vc; i++) {
			uint16_t* bdst = reinterpret_cast<uint16_t*>(
				sw + i * skin_stride + offsets[RSE::ARRAY_BONES]);
			uint16_t* wdst = reinterpret_cast<uint16_t*>(
				sw + i * skin_stride + offsets[RSE::ARRAY_WEIGHTS]);
			float w_sum = 0.0f;
			for (int k = 0; k < bcount; k++) {
				w_sum += MAX(0.0f, r_surf.weights[i * bcount + k]);
			}
			for (int k = 0; k < bcount; k++) {
				bdst[k] = r_surf.bones[i * bcount + k];
				float nw = (w_sum > 1e-6f) ? (MAX(0.0f, r_surf.weights[i * bcount + k]) / w_sum) : 0.0f;
				wdst[k] = (uint16_t)CLAMP(Math::round(nw * 65535.0f), 0.0f, 65535.0f);
			}
		}
	}

	Vector<uint8_t> index_data;
	if (has_indices) {
		if (vc <= 65536) {
			index_data.resize((int)(ic * sizeof(uint16_t)));
			uint16_t* iw = reinterpret_cast<uint16_t*>(index_data.ptrw());
			for (int i = 0; i < ic; i++) {
				iw[i] = (uint16_t)MIN(r_surf.indices[i], vc - 1);
			}
		} else {
			index_data.resize((int)(ic * sizeof(uint32_t)));
			uint32_t* iw = reinterpret_cast<uint32_t*>(index_data.ptrw());
			for (int i = 0; i < ic; i++) {
				iw[i] = MIN(r_surf.indices[i], vc - 1);
			}
		}
	}

	Vector<uint8_t> blend_shape_data;
	const int mesh_bs_count = p_mesh->get_blend_shape_count();
	if (mesh_bs_count > 0) {
		const bool relative_mode = (p_mesh->get_blend_shape_mode() == Mesh::BLEND_SHAPE_MODE_RELATIVE);
		blend_shape_data.resize((int)(single_vb_bytes * (size_t)mesh_bs_count));
		uint8_t* bsw = blend_shape_data.ptrw();
		memset(bsw, 0, blend_shape_data.size());

		for (int b = 0; b < mesh_bs_count; b++) {
			uint8_t* slice = bsw + (size_t)b * single_vb_bytes;
			const RawBlendTarget* bt =
				(b < (int)r_surf.blend_targets.size()) ? &r_surf.blend_targets[b] : nullptr;
			for (uint32_t i = 0; i < vc; i++) {
				Vector3 dp = (bt && i < bt->pos_deltas.size()) ? bt->pos_deltas[i] : Vector3();
				Vector3 target_pos = relative_mode ? dp : (r_surf.positions[i] + dp);
				float* vdst = reinterpret_cast<float*>(
					slice + i * vertex_stride + offsets[RSE::ARRAY_VERTEX]);
				vdst[0] = target_pos.x;
				vdst[1] = target_pos.y;
				vdst[2] = target_pos.z;
				aabb.expand_to(r_surf.positions[i] + dp);

				Vector3 base_n = has_normals ? r_surf.normals[i] : Vector3(0.0f, 1.0f, 0.0f);
				Vector3 dn = (bt && i < bt->nrm_deltas.size()) ? bt->nrm_deltas[i] : Vector3();
				Vector3 target_n = (base_n + dn);
				if (format & Mesh::ARRAY_FORMAT_NORMAL) {
					encode_oct_normal(target_n, reinterpret_cast<uint16_t*>(
						slice + i * normal_tangent_stride + offsets[RSE::ARRAY_NORMAL]));
				}
				if (format & Mesh::ARRAY_FORMAT_TANGENT) {
					Vector4 bt4 = has_tangents ? r_surf.tangents[i] : Vector4(0.0f, 0.0f, 0.0f, 1.0f);
					Vector3 dt = (bt && i < bt->tan_deltas.size()) ? bt->tan_deltas[i] : Vector3();
					encode_oct_tangent(Vector3(bt4.x, bt4.y, bt4.z) + dt, bt4.w, target_n,
						reinterpret_cast<uint16_t*>(
							slice + i * normal_tangent_stride + offsets[RSE::ARRAY_TANGENT]));
				}
			}
		}
	}

	Ref<Material> mat = r_surf.material;
	if (has_colors) {
		if (mat.is_null()) {
			Ref<StandardMaterial3D> vcol_mat;
			vcol_mat.instantiate();
			vcol_mat->set_flag(StandardMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
			vcol_mat->set_flag(StandardMaterial3D::FLAG_SRGB_VERTEX_COLOR, true);
			mat = vcol_mat;
		} else {
			mat->set_flag(StandardMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
			mat->set_flag(StandardMaterial3D::FLAG_SRGB_VERTEX_COLOR, true);
		}
	}

	const int surf_idx = p_mesh->get_surface_count();
	p_mesh->add_surface(format, r_surf.primitive, vertex_data, attribute_data, skin_data,
		(int)vc, index_data, ic, aabb, blend_shape_data);
	if (surf_idx < p_mesh->get_surface_count()) {
		if (!r_surf.name.is_empty()) {
			p_mesh->surface_set_name(surf_idx, r_surf.name);
		}
		if (mat.is_valid()) {
			p_mesh->surface_set_material(surf_idx, mat);
		}
	}
	return true;
}

#ifndef PHYSICS_3D_DISABLED
static bool _detect_collision_suffix(
	const String& p_raw_name, bool& r_convex, bool& r_collider_only, String& r_clean_name)
{
	String low = p_raw_name.to_lower().strip_edges();
	r_convex = false;
	r_collider_only = false;
	r_clean_name = p_raw_name;

	struct SuffixRule
	{
		const char* suffix;
		bool convex;
		bool only;
	};
	static const SuffixRule k_rules[] = {
		{ "-convcolonly", true, true },
		{ "_convcolonly", true, true },
		{ "-colonly", false, true },
		{ "_colonly", false, true },
		{ "-convcol", true, false },
		{ "_convcol", true, false },
		{ "-col", false, false },
		{ "_col", false, false },
	};
	for (size_t i = 0; i < sizeof(k_rules) / sizeof(k_rules[0]); i++) {
		String sfx = String::utf8(k_rules[i].suffix);
		if (low.ends_with(sfx) && p_raw_name.length() > sfx.length()) {
			r_convex = k_rules[i].convex;
			r_collider_only = k_rules[i].only;
			r_clean_name = p_raw_name.substr(0, p_raw_name.length() - sfx.length());
			return true;
		}
	}
	return false;
}

static Node3D* _attach_imported_mesh_or_collider(
	const String& p_raw_name, const Ref<ArrayMesh>& p_mesh, const Vector<float>& p_morph_weights)
{
	bool is_convex = false;
	bool col_only = false;
	String clean_nm;
	const bool has_col = _detect_collision_suffix(p_raw_name, is_convex, col_only, clean_nm);

	if (has_col && col_only && p_mesh.is_valid()) {
		Ref<Shape3D> shape = is_convex ? p_mesh->create_convex_shape() : p_mesh->create_trimesh_shape();
		if (shape.is_valid()) {
			PhysicsBody3D* sb = memnew(PhysicsBody3D(PhysicsBody3D::MODE_STATIC));
			sb->set_name(_sanitize_node_name(clean_nm, "StaticBody3D"));
			CollisionShape3D* cs = memnew(CollisionShape3D);
			cs->set_name("CollisionShape3D");
			cs->set_shape(shape);
			sb->add_child(cs);
			return sb;
		}
	}

	MeshInstance3D* mi = memnew(MeshInstance3D);
	mi->set_name(_sanitize_node_name(has_col ? clean_nm : p_raw_name, "MeshInstance3D"));
	mi->set_mesh(p_mesh);
	for (int w = 0; w < p_morph_weights.size() && w < mi->get_blend_shape_count(); w++) {
		mi->set_blend_shape_value(w, p_morph_weights[w]);
	}

	if (has_col && p_mesh.is_valid()) {
		Ref<Shape3D> shape = is_convex ? p_mesh->create_convex_shape() : p_mesh->create_trimesh_shape();
		if (shape.is_valid()) {
			PhysicsBody3D* sb = memnew(PhysicsBody3D(PhysicsBody3D::MODE_STATIC));
			sb->set_name("StaticBody3D");
			CollisionShape3D* cs = memnew(CollisionShape3D);
			cs->set_name("CollisionShape3D");
			cs->set_shape(shape);
			sb->add_child(cs);
			mi->add_child(sb);
		}
	}
	return mi;
}
#endif // PHYSICS_3D_DISABLED

// ===========================================================================
// 1. glTF 2.0 (.gltf & binary .glb) Self-Contained Importer
// ===========================================================================

struct GltfJsonVal
{
	enum Type : uint8_t
	{
		T_NULL = 0,
		T_BOOL,
		T_NUM,
		T_STR,
		T_ARR,
		T_OBJ,
	};

	Type type = T_NULL;
	bool b_val = false;
	double n_val = 0.0;
	String s_val;
	LocalVector<GltfJsonVal> arr;
	LocalVector<Pair<String, GltfJsonVal>> obj;

	static const GltfJsonVal& null_singleton()
	{
		static const GltfJsonVal k_null;
		return k_null;
	}

	bool is_null() const { return type == T_NULL; }
	bool is_arr() const { return type == T_ARR; }
	bool is_obj() const { return type == T_OBJ; }
	uint32_t size() const { return type == T_ARR ? arr.size() : (type == T_OBJ ? obj.size() : 0); }

	const GltfJsonVal& operator[](uint32_t p_idx) const
	{
		return (type == T_ARR && p_idx < arr.size()) ? arr[p_idx] : null_singleton();
	}

	const GltfJsonVal* find(const char* p_key) const
	{
		if (type != T_OBJ || !p_key) {
			return nullptr;
		}
		for (uint32_t i = 0; i < obj.size(); i++) {
			if (obj[i].first == p_key) {
				return &obj[i].second;
			}
		}
		return nullptr;
	}

	bool has(const char* p_key) const { return find(p_key) != nullptr; }

	const GltfJsonVal& get(const char* p_key) const
	{
		const GltfJsonVal* f = find(p_key);
		return f ? *f : null_singleton();
	}

	bool as_bool(bool p_def = false) const { return type == T_BOOL ? b_val : p_def; }
	double as_num(double p_def = 0.0) const { return type == T_NUM ? n_val : p_def; }
	float as_float(float p_def = 0.0f) const { return type == T_NUM ? (float)n_val : p_def; }
	int as_int(int p_def = 0) const { return type == T_NUM ? (int)Math::round(n_val) : p_def; }
	String as_str(const String& p_def = String()) const { return type == T_STR ? s_val : p_def; }

	bool get_bool(const char* p_key, bool p_def = false) const { return get(p_key).as_bool(p_def); }
	double get_num(const char* p_key, double p_def = 0.0) const { return get(p_key).as_num(p_def); }
	float get_float(const char* p_key, float p_def = 0.0f) const { return get(p_key).as_float(p_def); }
	int get_int(const char* p_key, int p_def = 0) const { return get(p_key).as_int(p_def); }
	String get_str(const char* p_key, const String& p_def = String()) const { return get(p_key).as_str(p_def); }
};

struct GltfJsonParser
{
	const char* src = nullptr;
	size_t len = 0;
	size_t pos = 0;

	void skip_ws()
	{
		while (pos < len) {
			unsigned char c = (unsigned char)src[pos];
			if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
				pos++;
			} else {
				break;
			}
		}
	}

	static void append_utf8_codepoint(LocalVector<char>& r_buf, uint32_t cp)
	{
		if (cp <= 0x7Fu) {
			r_buf.push_back((char)cp);
		} else if (cp <= 0x7FFu) {
			r_buf.push_back((char)(0xC0u | (cp >> 6)));
			r_buf.push_back((char)(0x80u | (cp & 0x3Fu)));
		} else if (cp <= 0xFFFFu) {
			r_buf.push_back((char)(0xE0u | (cp >> 12)));
			r_buf.push_back((char)(0x80u | ((cp >> 6) & 0x3Fu)));
			r_buf.push_back((char)(0x80u | (cp & 0x3Fu)));
		} else if (cp <= 0x10FFFFu) {
			r_buf.push_back((char)(0xF0u | (cp >> 18)));
			r_buf.push_back((char)(0x80u | ((cp >> 12) & 0x3Fu)));
			r_buf.push_back((char)(0x80u | ((cp >> 6) & 0x3Fu)));
			r_buf.push_back((char)(0x80u | (cp & 0x3Fu)));
		}
	}

	bool parse_hex4(uint32_t& r_val)
	{
		if (pos + 4 > len) {
			return false;
		}
		uint32_t v = 0;
		for (int i = 0; i < 4; i++) {
			char c = src[pos++];
			v <<= 4;
			if (c >= '0' && c <= '9') v |= (uint32_t)(c - '0');
			else if (c >= 'a' && c <= 'f') v |= (uint32_t)(10 + c - 'a');
			else if (c >= 'A' && c <= 'F') v |= (uint32_t)(10 + c - 'A');
			else return false;
		}
		r_val = v;
		return true;
	}

	bool parse_string(String& r_out)
	{
		if (pos >= len || src[pos] != '"') {
			return false;
		}
		pos++;
		LocalVector<char> buf;
		while (pos < len) {
			char c = src[pos++];
			if (c == '"') {
				buf.push_back('\0');
				r_out = String::utf8(buf.ptr());
				return true;
			}
			if (c == '\\') {
				if (pos >= len) {
					return false;
				}
				char esc = src[pos++];
				switch (esc) {
				case '"': buf.push_back('"'); break;
				case '\\': buf.push_back('\\'); break;
				case '/': buf.push_back('/'); break;
				case 'b': buf.push_back('\b'); break;
				case 'f': buf.push_back('\f'); break;
				case 'n': buf.push_back('\n'); break;
				case 'r': buf.push_back('\r'); break;
				case 't': buf.push_back('\t'); break;
				case 'u': {
					uint32_t u1 = 0;
					if (!parse_hex4(u1)) {
						return false;
					}
					if (u1 >= 0xD800u && u1 <= 0xDBFFu && pos + 6 <= len &&
						src[pos] == '\\' && src[pos + 1] == 'u') {
						pos += 2;
						uint32_t u2 = 0;
						if (!parse_hex4(u2)) {
							return false;
						}
						if (u2 >= 0xDC00u && u2 <= 0xDFFFu) {
							u1 = 0x10000u + (((u1 - 0xD800u) << 10) | (u2 - 0xDC00u));
						}
					}
					append_utf8_codepoint(buf, u1);
				} break;
				default:
					buf.push_back(esc);
					break;
				}
			} else {
				buf.push_back(c);
			}
		}
		return false;
	}

	bool parse_value(GltfJsonVal& r_val, int p_depth = 0)
	{
		if (p_depth > 128) {
			return false;
		}
		skip_ws();
		if (pos >= len) {
			return false;
		}
		char c = src[pos];
		if (c == '"') {
			r_val.type = GltfJsonVal::T_STR;
			return parse_string(r_val.s_val);
		}
		if (c == '{') {
			pos++;
			r_val.type = GltfJsonVal::T_OBJ;
			r_val.obj.clear();
			skip_ws();
			if (pos < len && src[pos] == '}') {
				pos++;
				return true;
			}
			while (pos < len) {
				skip_ws();
				String k;
				if (!parse_string(k)) {
					return false;
				}
				skip_ws();
				if (pos >= len || src[pos] != ':') {
					return false;
				}
				pos++;
				GltfJsonVal child;
				if (!parse_value(child, p_depth + 1)) {
					return false;
				}
				r_val.obj.push_back(Pair<String, GltfJsonVal>(k, child));
				skip_ws();
				if (pos < len && src[pos] == ',') {
					pos++;
					continue;
				}
				if (pos < len && src[pos] == '}') {
					pos++;
					return true;
				}
				return false;
			}
			return false;
		}
		if (c == '[') {
			pos++;
			r_val.type = GltfJsonVal::T_ARR;
			r_val.arr.clear();
			skip_ws();
			if (pos < len && src[pos] == ']') {
				pos++;
				return true;
			}
			while (pos < len) {
				GltfJsonVal elem;
				if (!parse_value(elem, p_depth + 1)) {
					return false;
				}
				r_val.arr.push_back(elem);
				skip_ws();
				if (pos < len && src[pos] == ',') {
					pos++;
					continue;
				}
				if (pos < len && src[pos] == ']') {
					pos++;
					return true;
				}
				return false;
			}
			return false;
		}
		if (c == 't' && pos + 4 <= len && memcmp(src + pos, "true", 4) == 0) {
			pos += 4;
			r_val.type = GltfJsonVal::T_BOOL;
			r_val.b_val = true;
			return true;
		}
		if (c == 'f' && pos + 5 <= len && memcmp(src + pos, "false", 5) == 0) {
			pos += 5;
			r_val.type = GltfJsonVal::T_BOOL;
			r_val.b_val = false;
			return true;
		}
		if (c == 'n' && pos + 4 <= len && memcmp(src + pos, "null", 4) == 0) {
			pos += 4;
			r_val.type = GltfJsonVal::T_NULL;
			return true;
		}
		if (c == '-' || (c >= '0' && c <= '9')) {
			size_t start = pos;
			if (src[pos] == '-') pos++;
			while (pos < len && src[pos] >= '0' && src[pos] <= '9') pos++;
			if (pos < len && src[pos] == '.') {
				pos++;
				while (pos < len && src[pos] >= '0' && src[pos] <= '9') pos++;
			}
			if (pos < len && (src[pos] == 'e' || src[pos] == 'E')) {
				pos++;
				if (pos < len && (src[pos] == '+' || src[pos] == '-')) pos++;
				while (pos < len && src[pos] >= '0' && src[pos] <= '9') pos++;
			}
			size_t nlen = pos - start;
			if (nlen == 0 || nlen >= 127) {
				return false;
			}
			char nbuf[128];
			memcpy(nbuf, src + start, nlen);
			nbuf[nlen] = '\0';
			char* endp = nullptr;
			r_val.type = GltfJsonVal::T_NUM;
			r_val.n_val = strtod(nbuf, &endp);
			return endp != nbuf;
		}
		return false;
	}
};

struct GltfDocumentState
{
	String base_dir;
	GltfJsonVal root;
	Vector<Vector<uint8_t>> buffers;
	Vector<Ref<Texture2D>> images;
	Vector<Ref<StandardMaterial3D>> materials;
	HashMap<String, Ref<Texture2D>> ext_tex_cache;

	struct ImportedMeshEntry
	{
		Ref<ArrayMesh> mesh;
		Vector<RawSurfaceBuild> raw_surfaces;
		Vector<String> morph_names;
		Vector<float> default_weights;
	};
	Vector<ImportedMeshEntry> meshes;
};

static uint32_t _read_le32(const uint8_t* p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool _gltf_parse_container(const String& p_resolved_path, GltfDocumentState& r_doc, Error* r_error)
{
	Vector<uint8_t> file_bytes = FileAccess::get_file_as_bytes(p_resolved_path, r_error);
	if (file_bytes.size() < 4) {
		if (r_error) *r_error = ERR_FILE_CORRUPT;
		return false;
	}

	r_doc.base_dir = p_resolved_path.get_base_dir();
	const uint8_t* ptr = file_bytes.ptr();
	const size_t total = (size_t)file_bytes.size();

	Vector<uint8_t> glb_bin_chunk;
	bool has_glb_bin = false;
	const char* json_ptr = nullptr;
	size_t json_len = 0;

	// Binary .glb magic "glTF" (0x46546C67)
	if (total >= 20 && _read_le32(ptr) == 0x46546C67u) {
		uint32_t version = _read_le32(ptr + 4);
		if (version != 2) {
			if (r_error) *r_error = ERR_FILE_UNRECOGNIZED;
			return false;
		}
		size_t offset = 12;
		while (offset + 8 <= total) {
			uint32_t chunk_len = _read_le32(ptr + offset);
			uint32_t chunk_type = _read_le32(ptr + offset + 4);
			offset += 8;
			if (offset + chunk_len > total) {
				chunk_len = (uint32_t)(total - offset);
			}
			if (chunk_type == 0x4E4F534Au && !json_ptr) { // "JSON"
				json_ptr = reinterpret_cast<const char*>(ptr + offset);
				json_len = chunk_len;
			} else if (chunk_type == 0x004E4942u && !has_glb_bin) { // "BIN\0"
				glb_bin_chunk.resize((int)chunk_len);
				if (chunk_len > 0) {
					memcpy(glb_bin_chunk.ptrw(), ptr + offset, chunk_len);
				}
				has_glb_bin = true;
			}
			offset += chunk_len;
		}
		if (!json_ptr) {
			if (r_error) *r_error = ERR_FILE_CORRUPT;
			return false;
		}
	} else {
		// Skip optional UTF-8 BOM
		size_t bom = (total >= 3 && ptr[0] == 0xEF && ptr[1] == 0xBB && ptr[2] == 0xBF) ? 3 : 0;
		json_ptr = reinterpret_cast<const char*>(ptr + bom);
		json_len = total - bom;
	}

	GltfJsonParser parser;
	parser.src = json_ptr;
	parser.len = json_len;
	parser.pos = 0;
	if (!parser.parse_value(r_doc.root) || !r_doc.root.is_obj()) {
		if (r_error) *r_error = ERR_PARSE_ERROR;
		return false;
	}

	const GltfJsonVal& j_buffers = r_doc.root.get("buffers");
	r_doc.buffers.resize((int)j_buffers.size());
	for (uint32_t i = 0; i < j_buffers.size(); i++) {
		const GltfJsonVal& jb = j_buffers[i];
		String uri = jb.get_str("uri");
		if (uri.is_empty() && i == 0 && has_glb_bin) {
			r_doc.buffers.write[i] = glb_bin_chunk;
		} else if (uri.begins_with("data:")) {
			String mime;
			_decode_data_uri(uri, r_doc.buffers.write[i], mime);
		} else if (!uri.is_empty()) {
			String bin_path = _find_existing_external_asset(r_doc.base_dir, uri);
			if (!bin_path.is_empty()) {
				r_doc.buffers.write[i] = FileAccess::get_file_as_bytes(bin_path);
			}
		}
	}

	if (r_error) *r_error = OK;
	return true;
}

static int _gltf_type_components(const String& p_type)
{
	if (p_type == "SCALAR") return 1;
	if (p_type == "VEC2") return 2;
	if (p_type == "VEC3") return 3;
	if (p_type == "VEC4" || p_type == "MAT2") return 4;
	if (p_type == "MAT3") return 9;
	if (p_type == "MAT4") return 16;
	return 0;
}

static int _gltf_component_byte_size(int p_comp_type)
{
	switch (p_comp_type) {
	case 5120: // BYTE
	case 5121: // UNSIGNED_BYTE
		return 1;
	case 5122: // SHORT
	case 5123: // UNSIGNED_SHORT
		return 2;
	case 5125: // UNSIGNED_INT
	case 5126: // FLOAT
		return 4;
	default:
		return 0;
	}
}

static float _gltf_read_component_float(const uint8_t* p, int p_comp_type, bool p_normalized)
{
	switch (p_comp_type) {
	case 5120: {
		int8_t v = (int8_t)p[0];
		return p_normalized ? MAX((float)v / 127.0f, -1.0f) : (float)v;
	}
	case 5121: {
		uint8_t v = p[0];
		return p_normalized ? ((float)v / 255.0f) : (float)v;
	}
	case 5122: {
		int16_t v = (int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
		return p_normalized ? MAX((float)v / 32767.0f, -1.0f) : (float)v;
	}
	case 5123: {
		uint16_t v = (uint16_t)p[0] | ((uint16_t)p[1] << 8);
		return p_normalized ? ((float)v / 65535.0f) : (float)v;
	}
	case 5125: {
		uint32_t v = _read_le32(p);
		return p_normalized ? (float)((double)v / 4294967295.0) : (float)v;
	}
	case 5126: {
		float f = 0.0f;
		memcpy(&f, p, sizeof(float));
		return f;
	}
	default:
		return 0.0f;
	}
}

static uint32_t _gltf_read_component_uint(const uint8_t* p, int p_comp_type)
{
	switch (p_comp_type) {
	case 5120: return (uint32_t)MAX(0, (int)(int8_t)p[0]);
	case 5121: return (uint32_t)p[0];
	case 5122: return (uint32_t)MAX(0, (int)(int16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8)));
	case 5123: return (uint32_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
	case 5125: return _read_le32(p);
	case 5126: {
		float f = 0.0f;
		memcpy(&f, p, sizeof(float));
		return (uint32_t)MAX(0.0f, f);
	}
	default:
		return 0;
	}
}

static bool _gltf_get_buffer_view_slice(const GltfDocumentState& p_doc, int p_bv_idx,
	const uint8_t*& r_data, size_t& r_len, size_t& r_stride)
{
	const GltfJsonVal& bvs = p_doc.root.get("bufferViews");
	if (p_bv_idx < 0 || (uint32_t)p_bv_idx >= bvs.size()) {
		return false;
	}
	const GltfJsonVal& bv = bvs[(uint32_t)p_bv_idx];
	int buf_idx = bv.get_int("buffer", -1);
	if (buf_idx < 0 || buf_idx >= p_doc.buffers.size()) {
		return false;
	}
	const Vector<uint8_t>& buf = p_doc.buffers[buf_idx];
	size_t byte_ofs = (size_t)MAX(0, bv.get_int("byteOffset", 0));
	size_t byte_len = (size_t)MAX(0, bv.get_int("byteLength", 0));
	r_stride = (size_t)MAX(0, bv.get_int("byteStride", 0));
	if (byte_ofs + byte_len > (size_t)buf.size()) {
		if (byte_ofs >= (size_t)buf.size()) {
			return false;
		}
		byte_len = (size_t)buf.size() - byte_ofs;
	}
	r_data = buf.ptr() + byte_ofs;
	r_len = byte_len;
	return true;
}

static bool _gltf_read_accessor_floats(const GltfDocumentState& p_doc, int p_acc_idx,
	LocalVector<float>& r_out, int& r_num_components, int& r_count)
{
	const GltfJsonVal& accs = p_doc.root.get("accessors");
	if (p_acc_idx < 0 || (uint32_t)p_acc_idx >= accs.size()) {
		return false;
	}
	const GltfJsonVal& acc = accs[(uint32_t)p_acc_idx];
	const int count = acc.get_int("count", 0);
	const int comp_type = acc.get_int("componentType", 0);
	const bool normalized = acc.get_bool("normalized", false);
	const int comps = _gltf_type_components(acc.get_str("type"));
	const int comp_bytes = _gltf_component_byte_size(comp_type);
	if (count <= 0 || comps <= 0 || comp_bytes <= 0) {
		return false;
	}

	r_num_components = comps;
	r_count = count;
	r_out.resize((uint32_t)(count * comps));
	for (uint32_t i = 0; i < r_out.size(); i++) {
		r_out[i] = 0.0f;
	}

	const size_t elem_bytes = (size_t)(comps * comp_bytes);
	const int bv_idx = acc.get_int("bufferView", -1);
	if (bv_idx >= 0) {
		const uint8_t* bv_ptr = nullptr;
		size_t bv_len = 0;
		size_t bv_stride = 0;
		if (!_gltf_get_buffer_view_slice(p_doc, bv_idx, bv_ptr, bv_len, bv_stride)) {
			return false;
		}
		const size_t acc_ofs = (size_t)MAX(0, acc.get_int("byteOffset", 0));
		const size_t stride = (bv_stride >= elem_bytes) ? bv_stride : elem_bytes;
		for (int i = 0; i < count; i++) {
			size_t ofs = acc_ofs + (size_t)i * stride;
			if (ofs + elem_bytes > bv_len) {
				break;
			}
			for (int c = 0; c < comps; c++) {
				r_out[(uint32_t)(i * comps + c)] =
					_gltf_read_component_float(bv_ptr + ofs + (size_t)(c * comp_bytes), comp_type, normalized);
			}
		}
	}

	// Sparse accessor override support (frequently used by Blender for shape keys / morph targets)
	const GltfJsonVal& sparse = acc.get("sparse");
	if (sparse.is_obj()) {
		const int sp_count = sparse.get_int("count", 0);
		const GltfJsonVal& sp_idx_obj = sparse.get("indices");
		const GltfJsonVal& sp_val_obj = sparse.get("values");
		const uint8_t* idx_ptr = nullptr;
		size_t idx_len = 0, idx_stride = 0;
		const uint8_t* val_ptr = nullptr;
		size_t val_len = 0, val_stride = 0;
		const int idx_comp_type = sp_idx_obj.get_int("componentType", 5123);
		const int idx_comp_bytes = _gltf_component_byte_size(idx_comp_type);
		if (sp_count > 0 && idx_comp_bytes > 0 &&
			_gltf_get_buffer_view_slice(p_doc, sp_idx_obj.get_int("bufferView", -1), idx_ptr, idx_len, idx_stride) &&
			_gltf_get_buffer_view_slice(p_doc, sp_val_obj.get_int("bufferView", -1), val_ptr, val_len, val_stride)) {
			const size_t idx_ofs = (size_t)MAX(0, sp_idx_obj.get_int("byteOffset", 0));
			const size_t val_ofs = (size_t)MAX(0, sp_val_obj.get_int("byteOffset", 0));
			const size_t i_step = (idx_stride >= (size_t)idx_comp_bytes) ? idx_stride : (size_t)idx_comp_bytes;
			const size_t v_step = (val_stride >= elem_bytes) ? val_stride : elem_bytes;
			for (int s = 0; s < sp_count; s++) {
				size_t io = idx_ofs + (size_t)s * i_step;
				size_t vo = val_ofs + (size_t)s * v_step;
				if (io + (size_t)idx_comp_bytes > idx_len || vo + elem_bytes > val_len) {
					break;
				}
				uint32_t target_i = _gltf_read_component_uint(idx_ptr + io, idx_comp_type);
				if ((int)target_i < count) {
					for (int c = 0; c < comps; c++) {
						r_out[target_i * (uint32_t)comps + (uint32_t)c] =
							_gltf_read_component_float(val_ptr + vo + (size_t)(c * comp_bytes), comp_type, normalized);
					}
				}
			}
		}
	}
	return true;
}

static bool _gltf_read_accessor_uints(const GltfDocumentState& p_doc, int p_acc_idx,
	LocalVector<uint32_t>& r_out, int& r_num_components, int& r_count)
{
	const GltfJsonVal& accs = p_doc.root.get("accessors");
	if (p_acc_idx < 0 || (uint32_t)p_acc_idx >= accs.size()) {
		return false;
	}
	const GltfJsonVal& acc = accs[(uint32_t)p_acc_idx];
	const int count = acc.get_int("count", 0);
	const int comp_type = acc.get_int("componentType", 0);
	const int comps = _gltf_type_components(acc.get_str("type"));
	const int comp_bytes = _gltf_component_byte_size(comp_type);
	if (count <= 0 || comps <= 0 || comp_bytes <= 0) {
		return false;
	}

	r_num_components = comps;
	r_count = count;
	r_out.resize((uint32_t)(count * comps));
	for (uint32_t i = 0; i < r_out.size(); i++) {
		r_out[i] = 0;
	}

	const size_t elem_bytes = (size_t)(comps * comp_bytes);
	const int bv_idx = acc.get_int("bufferView", -1);
	if (bv_idx >= 0) {
		const uint8_t* bv_ptr = nullptr;
		size_t bv_len = 0, bv_stride = 0;
		if (!_gltf_get_buffer_view_slice(p_doc, bv_idx, bv_ptr, bv_len, bv_stride)) {
			return false;
		}
		const size_t acc_ofs = (size_t)MAX(0, acc.get_int("byteOffset", 0));
		const size_t stride = (bv_stride >= elem_bytes) ? bv_stride : elem_bytes;
		for (int i = 0; i < count; i++) {
			size_t ofs = acc_ofs + (size_t)i * stride;
			if (ofs + elem_bytes > bv_len) {
				break;
			}
			for (int c = 0; c < comps; c++) {
				r_out[(uint32_t)(i * comps + c)] =
					_gltf_read_component_uint(bv_ptr + ofs + (size_t)(c * comp_bytes), comp_type);
			}
		}
	}
	return true;
}

static Ref<Texture2D> _gltf_resolve_texture(GltfDocumentState& r_doc, const GltfJsonVal& p_tex_info,
	bool& r_nearest_filter, bool& r_repeat_wrap, Vector2& r_uv_offset, Vector2& r_uv_scale)
{
	r_nearest_filter = false;
	r_repeat_wrap = true;
	r_uv_offset = Vector2(0.0f, 0.0f);
	r_uv_scale = Vector2(1.0f, 1.0f);

	if (!p_tex_info.is_obj()) {
		return Ref<Texture2D>();
	}
	const int tex_idx = p_tex_info.get_int("index", -1);
	const GltfJsonVal& textures = r_doc.root.get("textures");
	if (tex_idx < 0 || (uint32_t)tex_idx >= textures.size()) {
		return Ref<Texture2D>();
	}

	// KHR_texture_transform UV scale/offset extension
	const GltfJsonVal& khr_xf = p_tex_info.get("extensions").get("KHR_texture_transform");
	if (khr_xf.is_obj()) {
		const GltfJsonVal& ofs = khr_xf.get("offset");
		if (ofs.size() >= 2) {
			r_uv_offset = Vector2(ofs[0].as_float(0.0f), ofs[1].as_float(0.0f));
		}
		const GltfJsonVal& sc = khr_xf.get("scale");
		if (sc.size() >= 2) {
			r_uv_scale = Vector2(sc[0].as_float(1.0f), sc[1].as_float(1.0f));
		}
	}

	const GltfJsonVal& jtex = textures[(uint32_t)tex_idx];
	int img_idx = jtex.get_int("source", -1);
	if (img_idx < 0) {
		// KHR_texture_webp fallback
		img_idx = jtex.get("extensions").get("EXT_texture_webp").get_int("source", -1);
	}
	const int samp_idx = jtex.get_int("sampler", -1);
	const GltfJsonVal& samplers = r_doc.root.get("samplers");
	if (samp_idx >= 0 && (uint32_t)samp_idx < samplers.size()) {
		const GltfJsonVal& js = samplers[(uint32_t)samp_idx];
		int mag_f = js.get_int("magFilter", 9729);
		int min_f = js.get_int("minFilter", 9987);
		if (mag_f == 9728 || min_f == 9728 || min_f == 9984 || min_f == 9986) {
			r_nearest_filter = true;
		}
		int wrap_s = js.get_int("wrapS", 10497);
		int wrap_t = js.get_int("wrapT", 10497);
		if (wrap_s == 33071 && wrap_t == 33071) {
			r_repeat_wrap = false;
		}
	}

	const GltfJsonVal& jimages = r_doc.root.get("images");
	if (img_idx < 0 || (uint32_t)img_idx >= jimages.size()) {
		return Ref<Texture2D>();
	}
	if (r_doc.images.size() != (int)jimages.size()) {
		r_doc.images.resize((int)jimages.size());
	}
	if (r_doc.images[img_idx].is_valid()) {
		return r_doc.images[img_idx];
	}

	const GltfJsonVal& jimg = jimages[(uint32_t)img_idx];
	Ref<Texture2D> loaded;
	const int bv_idx = jimg.get_int("bufferView", -1);
	if (bv_idx >= 0) {
		const uint8_t* bv_ptr = nullptr;
		size_t bv_len = 0, bv_stride = 0;
		if (_gltf_get_buffer_view_slice(r_doc, bv_idx, bv_ptr, bv_len, bv_stride)) {
			loaded = _load_texture_from_bytes(bv_ptr, (int)bv_len, jimg.get_str("mimeType"));
		}
	}
	if (loaded.is_null()) {
		String uri = jimg.get_str("uri");
		if (!uri.is_empty()) {
			loaded = _load_external_texture(r_doc.base_dir, uri, r_doc.ext_tex_cache);
		}
	}

	r_doc.images.write[img_idx] = loaded;
	return loaded;
}

static void _gltf_build_materials(GltfDocumentState& r_doc)
{
	const GltfJsonVal& jmats = r_doc.root.get("materials");
	r_doc.materials.resize((int)jmats.size());
	for (uint32_t i = 0; i < jmats.size(); i++) {
		const GltfJsonVal& jm = jmats[i];
		Ref<StandardMaterial3D> mat;
		mat.instantiate();
		String mname = jm.get_str("name");
		if (!mname.is_empty()) {
			mat->set_name(mname);
		}

		const GltfJsonVal& pbr = jm.get("pbrMetallicRoughness");
		Color base_lin(1.0f, 1.0f, 1.0f, 1.0f);
		float metallic = 1.0f;
		float roughness = 1.0f;
		bool any_nearest = false;
		bool any_repeat = true;
		bool uv_xf_set = false;
		Vector2 uv_ofs(0.0f, 0.0f);
		Vector2 uv_sc(1.0f, 1.0f);

		if (pbr.is_obj()) {
			const GltfJsonVal& bcf = pbr.get("baseColorFactor");
			if (bcf.size() >= 3) {
				base_lin.r = bcf[0].as_float(1.0f);
				base_lin.g = bcf[1].as_float(1.0f);
				base_lin.b = bcf[2].as_float(1.0f);
				base_lin.a = (bcf.size() >= 4) ? bcf[3].as_float(1.0f) : 1.0f;
			}
			metallic = CLAMP(pbr.get_float("metallicFactor", pbr.has("metallicRoughnessTexture") ? 1.0f : 0.0f), 0.0f, 1.0f);
			roughness = CLAMP(pbr.get_float("roughnessFactor", 1.0f), 0.0f, 1.0f);

			bool near_f = false, rep_w = true;
			Vector2 uvo, uvs;
			Ref<Texture2D> albedo_tex = _gltf_resolve_texture(
				r_doc, pbr.get("baseColorTexture"), near_f, rep_w, uvo, uvs);
			if (albedo_tex.is_valid()) {
				mat->set_texture(StandardMaterial3D::TEXTURE_ALBEDO, albedo_tex);
				any_nearest = near_f;
				any_repeat = rep_w;
				uv_ofs = uvo;
				uv_sc = uvs;
				uv_xf_set = true;
			}

			bool mr_near = false, mr_rep = true;
			Vector2 mr_uvo, mr_uvs;
			Ref<Texture2D> mr_tex = _gltf_resolve_texture(
				r_doc, pbr.get("metallicRoughnessTexture"), mr_near, mr_rep, mr_uvo, mr_uvs);
			if (mr_tex.is_valid()) {
				// glTF 2.0 packs Roughness in Green channel and Metallic in Blue channel
				mat->set_texture(StandardMaterial3D::TEXTURE_ROUGHNESS, mr_tex);
				mat->set_roughness_texture_channel(StandardMaterial3D::TEXTURE_CHANNEL_GREEN);
				mat->set_texture(StandardMaterial3D::TEXTURE_METALLIC, mr_tex);
				mat->set_metallic_texture_channel(StandardMaterial3D::TEXTURE_CHANNEL_BLUE);
				if (!uv_xf_set) {
					uv_ofs = mr_uvo;
					uv_sc = mr_uvs;
					uv_xf_set = true;
				}
			}
		} else {
			metallic = 0.0f;
			roughness = 0.5f;
		}

		Color base_srgb = base_lin.linear_to_srgb();
		base_srgb.a = base_lin.a;
		mat->set_albedo(base_srgb);
		mat->set_metallic(metallic);
		mat->set_roughness(roughness);

		// Normal map
		const GltfJsonVal& norm_info = jm.get("normalTexture");
		if (norm_info.is_obj()) {
			bool nf = false, rw = true;
			Vector2 uvo, uvs;
			Ref<Texture2D> ntex = _gltf_resolve_texture(r_doc, norm_info, nf, rw, uvo, uvs);
			if (ntex.is_valid()) {
				mat->set_feature(StandardMaterial3D::FEATURE_NORMAL_MAPPING, true);
				mat->set_texture(StandardMaterial3D::TEXTURE_NORMAL, ntex);
				mat->set_normal_scale(norm_info.get_float("scale", 1.0f));
			}
		}

		// Ambient occlusion map (Red channel in glTF 2.0)
		const GltfJsonVal& occ_info = jm.get("occlusionTexture");
		if (occ_info.is_obj()) {
			bool nf = false, rw = true;
			Vector2 uvo, uvs;
			Ref<Texture2D> otex = _gltf_resolve_texture(r_doc, occ_info, nf, rw, uvo, uvs);
			if (otex.is_valid()) {
				mat->set_feature(StandardMaterial3D::FEATURE_AMBIENT_OCCLUSION, true);
				mat->set_texture(StandardMaterial3D::TEXTURE_AMBIENT_OCCLUSION, otex);
				mat->set_ao_texture_channel(StandardMaterial3D::TEXTURE_CHANNEL_RED);
				mat->set_ao_light_affect(CLAMP(occ_info.get_float("strength", 1.0f), 0.0f, 1.0f));
			}
		}

		// Emission factor, texture & KHR_materials_emissive_strength
		Color em_lin(0.0f, 0.0f, 0.0f, 1.0f);
		const GltfJsonVal& emf = jm.get("emissiveFactor");
		if (emf.size() >= 3) {
			em_lin = Color(emf[0].as_float(0.0f), emf[1].as_float(0.0f), emf[2].as_float(0.0f), 1.0f);
		}
		Ref<Texture2D> em_tex;
		if (jm.get("emissiveTexture").is_obj()) {
			bool nf = false, rw = true;
			Vector2 uvo, uvs;
			em_tex = _gltf_resolve_texture(r_doc, jm.get("emissiveTexture"), nf, rw, uvo, uvs);
		}
		if (em_tex.is_valid() || em_lin.r > 0.0f || em_lin.g > 0.0f || em_lin.b > 0.0f) {
			mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
			if (em_tex.is_valid() && em_lin.r <= 0.0f && em_lin.g <= 0.0f && em_lin.b <= 0.0f) {
				em_lin = Color(1.0f, 1.0f, 1.0f, 1.0f);
			}
			mat->set_emission(em_lin.linear_to_srgb());
			if (em_tex.is_valid()) {
				mat->set_texture(StandardMaterial3D::TEXTURE_EMISSION, em_tex);
			}
			float em_strength = jm.get("extensions")
									.get("KHR_materials_emissive_strength")
									.get_float("emissiveStrength", 1.0f);
			mat->set_emission_energy_multiplier(MAX(0.0f, em_strength));
		}

		// Unlit extension
		if (jm.get("extensions").has("KHR_materials_unlit")) {
			mat->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
		}

		// Alpha mode & double-sided culling
		String alpha_mode = jm.get_str("alphaMode", "OPAQUE").to_upper();
		if (alpha_mode == "MASK") {
			mat->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA_SCISSOR);
			mat->set_alpha_scissor_threshold(CLAMP(jm.get_float("alphaCutoff", 0.5f), 0.0f, 1.0f));
		} else if (alpha_mode == "BLEND") {
			mat->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
		}
		if (jm.get_bool("doubleSided", false)) {
			mat->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
		}

		if (any_nearest) {
			mat->set_texture_filter(StandardMaterial3D::TEXTURE_FILTER_NEAREST_WITH_MIPMAPS);
		}
		mat->set_flag(StandardMaterial3D::FLAG_USE_TEXTURE_REPEAT, any_repeat);
		if (uv_xf_set && (uv_sc != Vector2(1.0f, 1.0f) || uv_ofs != Vector2(0.0f, 0.0f))) {
			mat->set_uv1_scale(Vector3(uv_sc.x, uv_sc.y, 1.0f));
			mat->set_uv1_offset(Vector3(uv_ofs.x, uv_ofs.y, 0.0f));
		}

		r_doc.materials.write[i] = mat;
	}
}

static void _gltf_build_meshes(GltfDocumentState& r_doc)
{
	const GltfJsonVal& jmeshes = r_doc.root.get("meshes");
	r_doc.meshes.resize((int)jmeshes.size());

	for (uint32_t m = 0; m < jmeshes.size(); m++) {
		const GltfJsonVal& jm = jmeshes[m];
		GltfDocumentState::ImportedMeshEntry& entry = r_doc.meshes.write[m];
		entry.mesh.instantiate();
		String mname = jm.get_str("name");
		if (!mname.is_empty()) {
			entry.mesh->set_name(mname);
		}

		const GltfJsonVal& jweights = jm.get("weights");
		for (uint32_t w = 0; w < jweights.size(); w++) {
			entry.default_weights.push_back(jweights[w].as_float(0.0f));
		}

		const GltfJsonVal& prims = jm.get("primitives");
		uint32_t max_morphs = 0;
		for (uint32_t p = 0; p < prims.size(); p++) {
			uint32_t tc = prims[p].get("targets").size();
			if (tc > max_morphs) {
				max_morphs = tc;
			}
		}

		if (max_morphs > 0) {
			entry.mesh->set_blend_shape_mode(Mesh::BLEND_SHAPE_MODE_RELATIVE);
			const GltfJsonVal& tnames = jm.get("extras").get("targetNames");
			for (uint32_t b = 0; b < max_morphs; b++) {
				String bname = (b < tnames.size()) ? tnames[b].as_str() : String();
				if (bname.is_empty()) {
					bname = "morph_" + itos((int)b);
				}
				entry.morph_names.push_back(bname);
				entry.mesh->add_blend_shape(bname);
			}
		}

		for (uint32_t p = 0; p < prims.size(); p++) {
			const GltfJsonVal& jp = prims[p];
			const GltfJsonVal& attrs = jp.get("attributes");
			if (!attrs.is_obj() || !attrs.has("POSITION")) {
				continue;
			}

			LocalVector<float> pos_f;
			int pos_c = 0, vc = 0;
			if (!_gltf_read_accessor_floats(r_doc, attrs.get_int("POSITION", -1), pos_f, pos_c, vc) ||
				pos_c < 3 || vc <= 0) {
				continue;
			}

			RawSurfaceBuild surf;
			surf.name = !mname.is_empty() ? (prims.size() > 1 ? (mname + "_" + itos((int)p)) : mname)
										  : ("surface_" + itos((int)p));
			surf.positions.resize((uint32_t)vc);
			for (int i = 0; i < vc; i++) {
				surf.positions[i] = Vector3(
					pos_f[i * pos_c + 0], pos_f[i * pos_c + 1], pos_f[i * pos_c + 2]);
			}

			if (attrs.has("NORMAL")) {
				LocalVector<float> nrm_f;
				int nc = 0, ncnt = 0;
				if (_gltf_read_accessor_floats(r_doc, attrs.get_int("NORMAL", -1), nrm_f, nc, ncnt) &&
					nc >= 3 && ncnt == vc) {
					surf.normals.resize((uint32_t)vc);
					for (int i = 0; i < vc; i++) {
						surf.normals[i] = Vector3(
							nrm_f[i * nc + 0], nrm_f[i * nc + 1], nrm_f[i * nc + 2]);
					}
				}
			}

			if (attrs.has("TANGENT")) {
				LocalVector<float> tan_f;
				int tc = 0, tcnt = 0;
				if (_gltf_read_accessor_floats(r_doc, attrs.get_int("TANGENT", -1), tan_f, tc, tcnt) &&
					tc >= 4 && tcnt == vc) {
					surf.tangents.resize((uint32_t)vc);
					for (int i = 0; i < vc; i++) {
						// Note: glTF handedness w uses +1 right-handed bitangent = cross(N, T) * w
						surf.tangents[i] = Vector4(
							tan_f[i * tc + 0], tan_f[i * tc + 1], tan_f[i * tc + 2], tan_f[i * tc + 3]);
					}
				}
			}

			if (attrs.has("TEXCOORD_0")) {
				LocalVector<float> uv_f;
				int uc = 0, ucnt = 0;
				if (_gltf_read_accessor_floats(r_doc, attrs.get_int("TEXCOORD_0", -1), uv_f, uc, ucnt) &&
					uc >= 2 && ucnt == vc) {
					surf.uvs.resize((uint32_t)vc);
					for (int i = 0; i < vc; i++) {
						surf.uvs[i] = Vector2(uv_f[i * uc + 0], uv_f[i * uc + 1]);
					}
				}
			}

			if (attrs.has("TEXCOORD_1")) {
				LocalVector<float> uv2_f;
				int uc = 0, ucnt = 0;
				if (_gltf_read_accessor_floats(r_doc, attrs.get_int("TEXCOORD_1", -1), uv2_f, uc, ucnt) &&
					uc >= 2 && ucnt == vc) {
					surf.uv2s.resize((uint32_t)vc);
					for (int i = 0; i < vc; i++) {
						surf.uv2s[i] = Vector2(uv2_f[i * uc + 0], uv2_f[i * uc + 1]);
					}
				}
			}

			if (attrs.has("COLOR_0")) {
				LocalVector<float> col_f;
				int cc = 0, ccnt = 0;
				if (_gltf_read_accessor_floats(r_doc, attrs.get_int("COLOR_0", -1), col_f, cc, ccnt) &&
					cc >= 3 && ccnt == vc) {
					surf.colors.resize((uint32_t)vc);
					for (int i = 0; i < vc; i++) {
						Color lin(col_f[i * cc + 0], col_f[i * cc + 1], col_f[i * cc + 2],
							(cc >= 4) ? col_f[i * cc + 3] : 1.0f);
						Color srgb = lin.linear_to_srgb();
						srgb.a = lin.a;
						surf.colors[i] = srgb;
					}
				}
			}

			if (attrs.has("JOINTS_0") && attrs.has("WEIGHTS_0")) {
				LocalVector<uint32_t> j0;
				LocalVector<float> w0;
				int jc0 = 0, jcnt0 = 0, wc0 = 0, wcnt0 = 0;
				if (_gltf_read_accessor_uints(r_doc, attrs.get_int("JOINTS_0", -1), j0, jc0, jcnt0) &&
					_gltf_read_accessor_floats(r_doc, attrs.get_int("WEIGHTS_0", -1), w0, wc0, wcnt0) &&
					jc0 >= 4 && wc0 >= 4 && jcnt0 == vc && wcnt0 == vc) {
					LocalVector<uint32_t> j1;
					LocalVector<float> w1;
					int jc1 = 0, jcnt1 = 0, wc1 = 0, wcnt1 = 0;
					const bool has_8 = attrs.has("JOINTS_1") && attrs.has("WEIGHTS_1") &&
									   _gltf_read_accessor_uints(r_doc, attrs.get_int("JOINTS_1", -1), j1, jc1, jcnt1) &&
									   _gltf_read_accessor_floats(r_doc, attrs.get_int("WEIGHTS_1", -1), w1, wc1, wcnt1) &&
									   jc1 >= 4 && wc1 >= 4 && jcnt1 == vc && wcnt1 == vc;
					surf.bone_stride = has_8 ? 8 : 4;
					surf.bones.resize((uint32_t)(vc * surf.bone_stride));
					surf.weights.resize((uint32_t)(vc * surf.bone_stride));
					for (int i = 0; i < vc; i++) {
						for (int k = 0; k < 4; k++) {
							surf.bones[i * surf.bone_stride + k] = (uint16_t)j0[i * jc0 + k];
							surf.weights[i * surf.bone_stride + k] = w0[i * wc0 + k];
						}
						if (has_8) {
							for (int k = 0; k < 4; k++) {
								surf.bones[i * 8 + 4 + k] = (uint16_t)j1[i * jc1 + k];
								surf.weights[i * 8 + 4 + k] = w1[i * wc1 + k];
							}
						}
					}
				}
			}

			// Morph targets
			const GltfJsonVal& jtargets = jp.get("targets");
			if (max_morphs > 0) {
				surf.blend_targets.resize(max_morphs);
				for (uint32_t b = 0; b < jtargets.size() && b < max_morphs; b++) {
					const GltfJsonVal& jt = jtargets[b];
					RawBlendTarget& bt = surf.blend_targets[b];
					if (jt.has("POSITION")) {
						LocalVector<float> dp;
						int dc = 0, dcnt = 0;
						if (_gltf_read_accessor_floats(r_doc, jt.get_int("POSITION", -1), dp, dc, dcnt) &&
							dc >= 3 && dcnt == vc) {
							bt.pos_deltas.resize((uint32_t)vc);
							for (int i = 0; i < vc; i++) {
								bt.pos_deltas[i] = Vector3(dp[i * dc + 0], dp[i * dc + 1], dp[i * dc + 2]);
							}
						}
					}
					if (jt.has("NORMAL")) {
						LocalVector<float> dn;
						int dc = 0, dcnt = 0;
						if (_gltf_read_accessor_floats(r_doc, jt.get_int("NORMAL", -1), dn, dc, dcnt) &&
							dc >= 3 && dcnt == vc) {
							bt.nrm_deltas.resize((uint32_t)vc);
							for (int i = 0; i < vc; i++) {
								bt.nrm_deltas[i] = Vector3(dn[i * dc + 0], dn[i * dc + 1], dn[i * dc + 2]);
							}
						}
					}
					if (jt.has("TANGENT")) {
						LocalVector<float> dt;
						int dc = 0, dcnt = 0;
						if (_gltf_read_accessor_floats(r_doc, jt.get_int("TANGENT", -1), dt, dc, dcnt) &&
							dc >= 3 && dcnt == vc) {
							bt.tan_deltas.resize((uint32_t)vc);
							for (int i = 0; i < vc; i++) {
								bt.tan_deltas[i] = Vector3(dt[i * dc + 0], dt[i * dc + 1], dt[i * dc + 2]);
							}
						}
					}
				}
			}

			// Indices & primitive topology
			LocalVector<uint32_t> raw_idx;
			bool has_raw_idx = false;
			if (jp.has("indices")) {
				int icomp = 0, icnt = 0;
				if (_gltf_read_accessor_uints(r_doc, jp.get_int("indices", -1), raw_idx, icomp, icnt) &&
					icomp == 1 && icnt > 0) {
					has_raw_idx = true;
				}
			}

			const int mode = jp.get_int("mode", 4); // 4 = TRIANGLES
			auto get_raw_i = [&](uint32_t k) -> uint32_t {
				return has_raw_idx ? raw_idx[k] : k;
			};
			const uint32_t elem_cnt = has_raw_idx ? raw_idx.size() : (uint32_t)vc;

			switch (mode) {
			case 0: // POINTS
				surf.primitive = Mesh::PRIMITIVE_POINTS;
				if (has_raw_idx) surf.indices = raw_idx;
				break;
			case 1: // LINES
				surf.primitive = Mesh::PRIMITIVE_LINES;
				if (has_raw_idx) surf.indices = raw_idx;
				break;
			case 2: // LINE_LOOP -> closed LINE_STRIP
				surf.primitive = Mesh::PRIMITIVE_LINE_STRIP;
				if (elem_cnt >= 2) {
					surf.indices.reserve(elem_cnt + 1);
					for (uint32_t k = 0; k < elem_cnt; k++) {
						surf.indices.push_back(get_raw_i(k));
					}
					surf.indices.push_back(get_raw_i(0));
				}
				break;
			case 3: // LINE_STRIP
				surf.primitive = Mesh::PRIMITIVE_LINE_STRIP;
				if (has_raw_idx) surf.indices = raw_idx;
				break;
			case 5: // TRIANGLE_STRIP -> triangulated TRIANGLES for full tangent/physics/cache support
				surf.primitive = Mesh::PRIMITIVE_TRIANGLES;
				if (elem_cnt >= 3) {
					surf.indices.reserve((elem_cnt - 2) * 3);
					for (uint32_t k = 0; k + 2 < elem_cnt; k++) {
						uint32_t i0 = get_raw_i(k);
						uint32_t i1 = get_raw_i(k + ((k & 1) ? 2 : 1));
						uint32_t i2 = get_raw_i(k + ((k & 1) ? 1 : 2));
						if (i0 != i1 && i1 != i2 && i0 != i2) {
							surf.indices.push_back(i0);
							surf.indices.push_back(i1);
							surf.indices.push_back(i2);
						}
					}
				}
				break;
			case 6: // TRIANGLE_FAN -> triangulated TRIANGLES
				surf.primitive = Mesh::PRIMITIVE_TRIANGLES;
				if (elem_cnt >= 3) {
					surf.indices.reserve((elem_cnt - 2) * 3);
					uint32_t i0 = get_raw_i(0);
					for (uint32_t k = 1; k + 1 < elem_cnt; k++) {
						surf.indices.push_back(i0);
						surf.indices.push_back(get_raw_i(k));
						surf.indices.push_back(get_raw_i(k + 1));
					}
				}
				break;
			case 4: // TRIANGLES
			default:
				surf.primitive = Mesh::PRIMITIVE_TRIANGLES;
				if (has_raw_idx) {
					surf.indices = raw_idx;
				} else if (vc >= 3) {
					surf.indices.resize((uint32_t)(vc - (vc % 3)));
					for (uint32_t k = 0; k < surf.indices.size(); k++) {
						surf.indices[k] = k;
					}
				}
				break;
			}

			int mat_idx = jp.get_int("material", -1);
			if (mat_idx >= 0 && mat_idx < r_doc.materials.size()) {
				surf.material = r_doc.materials[mat_idx];
			}

			entry.raw_surfaces.push_back(surf);
			RawSurfaceBuild copy_for_commit = surf;
			_commit_raw_surface(entry.mesh, copy_for_commit);
		}
	}
}

static Transform3D _gltf_parse_node_transform(const GltfJsonVal& p_jnode)
{
	const GltfJsonVal& mat = p_jnode.get("matrix");
	if (mat.size() == 16) {
		// glTF column-major 4x4 matrix
		Transform3D xf;
		xf.basis.set_column(0, Vector3(mat[0].as_float(), mat[1].as_float(), mat[2].as_float()));
		xf.basis.set_column(1, Vector3(mat[4].as_float(), mat[5].as_float(), mat[6].as_float()));
		xf.basis.set_column(2, Vector3(mat[8].as_float(), mat[9].as_float(), mat[10].as_float()));
		xf.origin = Vector3(mat[12].as_float(), mat[13].as_float(), mat[14].as_float());
		return xf;
	}

	Vector3 t(0.0f, 0.0f, 0.0f);
	Quaternion q(0.0f, 0.0f, 0.0f, 1.0f);
	Vector3 s(1.0f, 1.0f, 1.0f);

	const GltfJsonVal& jt = p_jnode.get("translation");
	if (jt.size() >= 3) {
		t = Vector3(jt[0].as_float(), jt[1].as_float(), jt[2].as_float());
	}
	const GltfJsonVal& jr = p_jnode.get("rotation");
	if (jr.size() >= 4) {
		q = Quaternion(jr[0].as_float(), jr[1].as_float(), jr[2].as_float(), jr[3].as_float());
		if (q.length_squared() > 1e-12f) {
			q.normalize();
		} else {
			q = Quaternion();
		}
	}
	const GltfJsonVal& js = p_jnode.get("scale");
	if (js.size() >= 3) {
		s = Vector3(js[0].as_float(1.0f), js[1].as_float(1.0f), js[2].as_float(1.0f));
	}

	Transform3D xf;
	xf.basis.set_quaternion_scale(q, s);
	xf.origin = t;
	return xf;
}

static String _compute_relative_path(Node* p_root, Node* p_target)
{
	if (!p_root || !p_target || p_root == p_target) {
		return ".";
	}
	Vector<String> parts;
	Node* cur = p_target;
	while (cur && cur != p_root) {
		parts.push_back(cur->get_name());
		cur = cur->get_parent();
	}
	if (cur != p_root) {
		return String();
	}
	String joined;
	for (int i = parts.size() - 1; i >= 0; i--) {
		if (!joined.is_empty()) {
			joined += "/";
		}
		joined += parts[i];
	}
	return joined;
}

static Node3D* _gltf_instantiate_scene(const String& p_resolved_path, Error* r_error)
{
	GltfDocumentState doc;
	if (!_gltf_parse_container(p_resolved_path, doc, r_error)) {
		return nullptr;
	}
	_gltf_build_materials(doc);
	_gltf_build_meshes(doc);

	const GltfJsonVal& jnodes = doc.root.get("nodes");
	const int node_count = (int)jnodes.size();

	Node3D* scene_root = memnew(Node3D);
	String base_title = p_resolved_path.get_file().get_basename();
	scene_root->set_name(_sanitize_node_name(base_title, "Model3D"));

	if (node_count == 0) {
		// Mesh-only glTF without explicit scene nodes
		for (int m = 0; m < doc.meshes.size(); m++) {
			if (doc.meshes[m].mesh.is_valid() && doc.meshes[m].mesh->get_surface_count() > 0) {
				MeshInstance3D* mi = memnew(MeshInstance3D);
				mi->set_name(_sanitize_node_name(doc.meshes[m].mesh->get_name(), "MeshInstance3D"));
				mi->set_mesh(doc.meshes[m].mesh);
				scene_root->add_child(mi);
			}
		}
		if (r_error) *r_error = OK;
		return scene_root;
	}

	Vector<int> parent_of;
	parent_of.resize(node_count);
	for (int i = 0; i < node_count; i++) {
		parent_of.write[i] = -1;
	}
	for (int i = 0; i < node_count; i++) {
		const GltfJsonVal& ch = jnodes[(uint32_t)i].get("children");
		for (uint32_t c = 0; c < ch.size(); c++) {
			int cidx = ch[c].as_int(-1);
			if (cidx >= 0 && cidx < node_count && cidx != i) {
				parent_of.write[cidx] = i;
			}
		}
	}

	Vector<Transform3D> local_xforms;
	Vector<Transform3D> global_xforms;
	local_xforms.resize(node_count);
	global_xforms.resize(node_count);
	for (int i = 0; i < node_count; i++) {
		local_xforms.write[i] = _gltf_parse_node_transform(jnodes[(uint32_t)i]);
	}
	for (int i = 0; i < node_count; i++) {
		Transform3D gx = local_xforms[i];
		int p = parent_of[i];
		int guard = 0;
		while (p >= 0 && guard++ < node_count) {
			gx = local_xforms[p] * gx;
			p = parent_of[p];
		}
		global_xforms.write[i] = gx;
	}

	// Build Skins & Skeleton3D instances
	const GltfJsonVal& jskins = doc.root.get("skins");
	Vector<Skeleton3D*> skin_skeletons;
	Vector<Ref<Skin>> skin_resources;
	Vector<int> node_to_skeleton_idx;
	Vector<String> node_to_bone_name;
	node_to_skeleton_idx.resize(node_count);
	node_to_bone_name.resize(node_count);
	for (int i = 0; i < node_count; i++) {
		node_to_skeleton_idx.write[i] = -1;
	}

	skin_skeletons.resize((int)jskins.size());
	skin_resources.resize((int)jskins.size());
	for (uint32_t s = 0; s < jskins.size(); s++) {
		const GltfJsonVal& jskin = jskins[s];
		const GltfJsonVal& joints = jskin.get("joints");
		if (joints.size() == 0) {
			skin_skeletons.write[s] = nullptr;
			continue;
		}

		Skeleton3D* skel = memnew(Skeleton3D);
		String sk_name = jskin.get_str("name");
		skel->set_name(_sanitize_node_name(
			sk_name.is_empty() ? ("Skeleton3D_" + itos((int)s)) : sk_name, "Skeleton3D"));
		scene_root->add_child(skel);
		skin_skeletons.write[s] = skel;

		HashMap<int, int> joint_node_to_bone;
		Vector<int> bone_nodes;
		for (uint32_t j = 0; j < joints.size(); j++) {
			int jnode = joints[j].as_int(-1);
			if (jnode < 0 || jnode >= node_count) {
				bone_nodes.push_back(-1);
				continue;
			}
			String raw_bn = jnodes[(uint32_t)jnode].get_str("name");
			String bname = _sanitize_node_name(
				raw_bn.is_empty() ? ("bone_" + itos((int)j)) : raw_bn, "bone");
			if (skel->find_bone(bname) >= 0) {
				bname += "_" + itos((int)j);
			}
			int bidx = skel->add_bone(bname);
			joint_node_to_bone[jnode] = bidx;
			bone_nodes.push_back(jnode);
			if (node_to_skeleton_idx[jnode] < 0) {
				node_to_skeleton_idx.write[jnode] = (int)s;
				node_to_bone_name.write[jnode] = bname;
			}
		}

		for (int j = 0; j < bone_nodes.size(); j++) {
			int jnode = bone_nodes[j];
			if (jnode < 0 || !joint_node_to_bone.has(jnode)) {
				continue;
			}
			int bidx = joint_node_to_bone[jnode];
			int pnode = parent_of[jnode];
			if (pnode >= 0 && joint_node_to_bone.has(pnode)) {
				int pbidx = joint_node_to_bone[pnode];
				if (pbidx != bidx) {
					skel->set_bone_parent(bidx, pbidx);
				}
				skel->set_bone_rest(bidx, local_xforms[jnode]);
				skel->set_bone_pose(bidx, local_xforms[jnode]);
			} else {
				skel->set_bone_rest(bidx, global_xforms[jnode]);
				skel->set_bone_pose(bidx, global_xforms[jnode]);
			}
		}

		// Inverse bind matrices
		LocalVector<float> ibm_f;
		int ibm_c = 0, ibm_cnt = 0;
		const bool has_ibm = jskin.has("inverseBindMatrices") &&
							 _gltf_read_accessor_floats(doc, jskin.get_int("inverseBindMatrices", -1), ibm_f, ibm_c, ibm_cnt) &&
							 ibm_c == 16;

		Ref<Skin> skin_res;
		skin_res.instantiate();
		for (int j = 0; j < bone_nodes.size(); j++) {
			Transform3D bind_pose;
			if (has_ibm && j < ibm_cnt) {
				const float* m = &ibm_f[j * 16];
				bind_pose.basis.set_column(0, Vector3(m[0], m[1], m[2]));
				bind_pose.basis.set_column(1, Vector3(m[4], m[5], m[6]));
				bind_pose.basis.set_column(2, Vector3(m[8], m[9], m[10]));
				bind_pose.origin = Vector3(m[12], m[13], m[14]);
			} else if (bone_nodes[j] >= 0) {
				bind_pose = global_xforms[bone_nodes[j]].affine_inverse();
			}
			int jnode = bone_nodes[j];
			if (jnode >= 0 && joint_node_to_bone.has(jnode)) {
				skin_res->add_named_bind(skel->get_bone_name(joint_node_to_bone[jnode]), bind_pose);
			} else {
				skin_res->add_bind(0, bind_pose);
			}
		}
		skin_resources.write[s] = skin_res;
	}

	const GltfJsonVal& jcams = doc.root.get("cameras");
	const GltfJsonVal& jlights = doc.root.get("extensions").get("KHR_lights_punctual").get("lights");

	Vector<Node3D*> created_nodes;
	Vector<MeshInstance3D*> mesh_instances_of;
	created_nodes.resize(node_count);
	mesh_instances_of.resize(node_count);
	for (int i = 0; i < node_count; i++) {
		created_nodes.write[i] = nullptr;
		mesh_instances_of.write[i] = nullptr;
	}

	struct PendingSkinBind
	{
		MeshInstance3D* mi = nullptr;
		Skeleton3D* skel = nullptr;
		Ref<Skin> skin;
	};
	Vector<PendingSkinBind> pending_skins;

	auto build_node_recursive = [&](auto& self, int p_idx, Node3D* p_parent_node, int p_depth) -> void {
		if (p_idx < 0 || p_idx >= node_count || p_depth > 128 || created_nodes[p_idx] != nullptr) {
			return;
		}
		const GltfJsonVal& jn = jnodes[(uint32_t)p_idx];
		String raw_name = jn.get_str("name");
		if (raw_name.is_empty()) {
			raw_name = "Node_" + itos(p_idx);
		}

		Node3D* n3 = nullptr;
		MeshInstance3D* primary_mi = nullptr;
		const int mesh_idx = jn.get_int("mesh", -1);
		const int skin_idx = jn.get_int("skin", -1);
		const int cam_idx = jn.get_int("camera", -1);
		const int light_idx = jn.get("extensions").get("KHR_lights_punctual").get_int("light", -1);

		if (mesh_idx >= 0 && mesh_idx < doc.meshes.size() && doc.meshes[mesh_idx].mesh.is_valid()) {
			const GltfDocumentState::ImportedMeshEntry& me = doc.meshes[mesh_idx];
			Vector<float> weights = me.default_weights;
			const GltfJsonVal& nw = jn.get("weights");
			if (nw.size() > 0) {
				weights.resize((int)nw.size());
				for (uint32_t w = 0; w < nw.size(); w++) {
					weights.write[w] = nw[w].as_float(0.0f);
				}
			}
#ifndef PHYSICS_3D_DISABLED
			if (skin_idx < 0) {
				n3 = _attach_imported_mesh_or_collider(raw_name, me.mesh, weights);
				primary_mi = node_as_mesh_instance_3d(n3);
			} else
#endif
			{
				MeshInstance3D* mi = memnew(MeshInstance3D);
				mi->set_name(_sanitize_node_name(raw_name, "MeshInstance3D"));
				mi->set_mesh(me.mesh);
				for (int w = 0; w < weights.size() && w < mi->get_blend_shape_count(); w++) {
					mi->set_blend_shape_value(w, weights[w]);
				}
				n3 = mi;
				primary_mi = mi;
			}

			if (primary_mi && skin_idx >= 0 && skin_idx < skin_skeletons.size() &&
				skin_skeletons[skin_idx] != nullptr) {
				PendingSkinBind psb;
				psb.mi = primary_mi;
				psb.skel = skin_skeletons[skin_idx];
				psb.skin = skin_resources[skin_idx];
				pending_skins.push_back(psb);
			}
		} else if (cam_idx >= 0 && (uint32_t)cam_idx < jcams.size()) {
			const GltfJsonVal& jc = jcams[(uint32_t)cam_idx];
			Camera3D* cam = memnew(Camera3D);
			cam->set_name(_sanitize_node_name(raw_name, "Camera3D"));
			if (jc.get_str("type") == "orthographic") {
				const GltfJsonVal& jo = jc.get("orthographic");
				cam->set_orthogonal(
					MAX(0.01f, jo.get_float("ymag", 5.0f) * 2.0f),
					MAX(0.001f, jo.get_float("znear", 0.05f)),
					MAX(0.1f, jo.get_float("zfar", 500.0f)));
			} else {
				const GltfJsonVal& jp = jc.get("perspective");
				float yfov_deg = Math::rad_to_deg(jp.get_float("yfov", 1.0471976f));
				cam->set_perspective(
					CLAMP(yfov_deg, 1.0f, 179.0f),
					MAX(0.001f, jp.get_float("znear", 0.05f)),
					MAX(1.0f, jp.get_float("zfar", 1000.0f)));
			}
			n3 = cam;
		} else if (light_idx >= 0 && (uint32_t)light_idx < jlights.size()) {
			const GltfJsonVal& jl = jlights[(uint32_t)light_idx];
			String ltype_str = jl.get_str("type", "point");
			RSE::LightType lt = RSE::LIGHT_OMNI;
			if (ltype_str == "directional") lt = RSE::LIGHT_DIRECTIONAL;
			else if (ltype_str == "spot") lt = RSE::LIGHT_SPOT;
			Light3D* light = memnew(Light3D(lt));
			light->set_name(_sanitize_node_name(raw_name, "Light3D"));
			const GltfJsonVal& lcol = jl.get("color");
			if (lcol.size() >= 3) {
				Color c_lin(lcol[0].as_float(1.0f), lcol[1].as_float(1.0f), lcol[2].as_float(1.0f), 1.0f);
				light->set_color(c_lin.linear_to_srgb());
			}
			light->set_param(Light3D::PARAM_ENERGY, MAX(0.0f, jl.get_float("intensity", 1.0f)));
			if (lt != RSE::LIGHT_DIRECTIONAL) {
				light->set_param(Light3D::PARAM_RANGE, MAX(0.1f, jl.get_float("range", 20.0f)));
				if (lt == RSE::LIGHT_SPOT) {
					float outer_rad = jl.get("spot").get_float("outerConeAngle", 0.785398f);
					light->set_param(Light3D::PARAM_SPOT_ANGLE, CLAMP(Math::rad_to_deg(outer_rad), 1.0f, 89.0f));
				}
			}
			n3 = light;
		} else {
			n3 = memnew(Node3D);
			n3->set_name(_sanitize_node_name(raw_name, "Node3D"));
		}

		// Skinned meshes in glTF 2.0 deform in skeleton/root space rather than local node space
		if (primary_mi && skin_idx >= 0 && skin_idx < skin_skeletons.size() && skin_skeletons[skin_idx]) {
			n3->set_transform(Transform3D());
			scene_root->add_child(n3);
		} else {
			n3->set_transform(local_xforms[p_idx]);
			p_parent_node->add_child(n3);
		}

		created_nodes.write[p_idx] = n3;
		mesh_instances_of.write[p_idx] = primary_mi;

		const GltfJsonVal& ch = jn.get("children");
		for (uint32_t c = 0; c < ch.size(); c++) {
			self(self, ch[c].as_int(-1), n3, p_depth + 1);
		}
	};

	const GltfJsonVal& jscenes = doc.root.get("scenes");
	int active_scene = doc.root.get_int("scene", 0);
	if (jscenes.size() > 0) {
		if (active_scene < 0 || (uint32_t)active_scene >= jscenes.size()) {
			active_scene = 0;
		}
		const GltfJsonVal& root_nodes = jscenes[(uint32_t)active_scene].get("nodes");
		for (uint32_t r = 0; r < root_nodes.size(); r++) {
			build_node_recursive(build_node_recursive, root_nodes[r].as_int(-1), scene_root, 0);
		}
	} else {
		for (int i = 0; i < node_count; i++) {
			if (parent_of[i] < 0) {
				build_node_recursive(build_node_recursive, i, scene_root, 0);
			}
		}
	}

	// Bind skin references now that skeletons and MeshInstance3Ds are parented under scene_root
	for (int i = 0; i < pending_skins.size(); i++) {
		PendingSkinBind& psb = pending_skins.write[i];
		psb.mi->set_skin(psb.skin);
		psb.mi->set_skeleton_path(NodePath("../" + psb.skel->get_name()));
	}

	// Import glTF 2.0 animations into an AnimationPlayer on scene_root
	const GltfJsonVal& janims = doc.root.get("animations");
	if (janims.size() > 0) {
		Ref<AnimationLibrary> anim_lib;
		anim_lib.instantiate();
		String first_anim_name;

		for (uint32_t a = 0; a < janims.size(); a++) {
			const GltfJsonVal& ja = janims[a];
			const GltfJsonVal& samplers = ja.get("samplers");
			const GltfJsonVal& channels = ja.get("channels");
			if (channels.size() == 0 || samplers.size() == 0) {
				continue;
			}

			Ref<Animation> anim;
			anim.instantiate();
			double max_time = 0.0;

			for (uint32_t ch_i = 0; ch_i < channels.size(); ch_i++) {
				const GltfJsonVal& jch = channels[ch_i];
				int samp_i = jch.get_int("sampler", -1);
				if (samp_i < 0 || (uint32_t)samp_i >= samplers.size()) {
					continue;
				}
				const GltfJsonVal& jtarget = jch.get("target");
				int target_node_i = jtarget.get_int("node", -1);
				String prop = jtarget.get_str("path");
				if (target_node_i < 0 || target_node_i >= node_count || prop.is_empty()) {
					continue;
				}

				const GltfJsonVal& jsamp = samplers[(uint32_t)samp_i];
				LocalVector<float> times;
				LocalVector<float> vals;
				int tc = 0, tcnt = 0, vc = 0, vcnt = 0;
				if (!_gltf_read_accessor_floats(doc, jsamp.get_int("input", -1), times, tc, tcnt) ||
					!_gltf_read_accessor_floats(doc, jsamp.get_int("output", -1), vals, vc, vcnt) ||
					tc != 1 || tcnt <= 0) {
					continue;
				}

				String interp_str = jsamp.get_str("interpolation", "LINEAR");
				const bool is_cubic = (interp_str == "CUBICSPLINE");
				Animation::InterpolationType interp =
					(interp_str == "STEP") ? Animation::INTERPOLATION_NEAREST : Animation::INTERPOLATION_LINEAR;

				String base_track_path;
				if (node_to_skeleton_idx[target_node_i] >= 0 && prop != "weights") {
					Skeleton3D* sk = skin_skeletons[node_to_skeleton_idx[target_node_i]];
					base_track_path = _compute_relative_path(scene_root, sk) + ":" + node_to_bone_name[target_node_i];
				} else if (created_nodes[target_node_i] != nullptr) {
					base_track_path = _compute_relative_path(scene_root, created_nodes[target_node_i]);
				}
				if (base_track_path.is_empty()) {
					continue;
				}

				if (prop == "translation" && vc >= 3) {
					int tidx = anim->add_track(Animation::TYPE_POSITION_3D);
					anim->track_set_path(tidx, NodePath(base_track_path));
					anim->track_set_interpolation_type(tidx, interp);
					int stride = is_cubic ? (3 * vc) : vc;
					int v_ofs = is_cubic ? vc : 0;
					for (int k = 0; k < tcnt; k++) {
						if ((k * stride + v_ofs + 2) >= (int)vals.size()) break;
						double t = MAX(0.0, (double)times[k]);
						if (t > max_time) max_time = t;
						const float* vp = &vals[k * stride + v_ofs];
						anim->position_track_insert_key(tidx, t, Vector3(vp[0], vp[1], vp[2]));
					}
				} else if (prop == "rotation" && vc >= 4) {
					int tidx = anim->add_track(Animation::TYPE_ROTATION_3D);
					anim->track_set_path(tidx, NodePath(base_track_path));
					anim->track_set_interpolation_type(tidx, interp);
					int stride = is_cubic ? (3 * vc) : vc;
					int v_ofs = is_cubic ? vc : 0;
					for (int k = 0; k < tcnt; k++) {
						if ((k * stride + v_ofs + 3) >= (int)vals.size()) break;
						double t = MAX(0.0, (double)times[k]);
						if (t > max_time) max_time = t;
						const float* vp = &vals[k * stride + v_ofs];
						Quaternion q(vp[0], vp[1], vp[2], vp[3]);
						if (q.length_squared() > 1e-12f) q.normalize();
						else q = Quaternion();
						anim->rotation_track_insert_key(tidx, t, q);
					}
				} else if (prop == "scale" && vc >= 3) {
					int tidx = anim->add_track(Animation::TYPE_SCALE_3D);
					anim->track_set_path(tidx, NodePath(base_track_path));
					anim->track_set_interpolation_type(tidx, interp);
					int stride = is_cubic ? (3 * vc) : vc;
					int v_ofs = is_cubic ? vc : 0;
					for (int k = 0; k < tcnt; k++) {
						if ((k * stride + v_ofs + 2) >= (int)vals.size()) break;
						double t = MAX(0.0, (double)times[k]);
						if (t > max_time) max_time = t;
						const float* vp = &vals[k * stride + v_ofs];
						anim->scale_track_insert_key(tidx, t, Vector3(vp[0], vp[1], vp[2]));
					}
				} else if (prop == "weights" && mesh_instances_of[target_node_i] != nullptr) {
					MeshInstance3D* mi = mesh_instances_of[target_node_i];
					const int bsc = mi->get_blend_shape_count();
					if (bsc > 0 && mi->get_mesh().is_valid()) {
						String mi_path = _compute_relative_path(scene_root, mi);
						int frame_stride = is_cubic ? (3 * bsc) : bsc;
						int v_ofs = is_cubic ? bsc : 0;
						for (int b = 0; b < bsc; b++) {
							int tidx = anim->add_track(Animation::TYPE_BLEND_SHAPE);
							anim->track_set_path(tidx,
								NodePath(mi_path + ":" + mi->get_mesh()->get_blend_shape_name(b)));
							anim->track_set_interpolation_type(tidx, interp);
							for (int k = 0; k < tcnt; k++) {
								int idx = k * frame_stride + v_ofs + b;
								if (idx >= (int)vals.size()) break;
								double t = MAX(0.0, (double)times[k]);
								if (t > max_time) max_time = t;
								anim->blend_shape_track_insert_key(tidx, t, vals[idx]);
							}
						}
					}
				}
			}

			if (anim->get_track_count() > 0) {
				anim->set_length(MAX(0.001, max_time));
				String aname = _sanitize_node_name(
					ja.get_str("name").is_empty() ? ("anim_" + itos((int)a)) : ja.get_str("name"),
					"anim");
				if (anim_lib->has_animation(aname)) {
					aname += "_" + itos((int)a);
				}
				anim->set_name(aname);
				anim_lib->add_animation(aname, anim);
				if (first_anim_name.is_empty()) {
					first_anim_name = aname;
				}
			}
		}

		if (anim_lib->get_animation_list_size() > 0) {
			AnimationPlayer* ap = memnew(AnimationPlayer);
			ap->set_name("AnimationPlayer");
			ap->set_root_node(NodePath(".."));
			ap->add_animation_library(String(), anim_lib);
			scene_root->add_child(ap);
		}
	}

	if (r_error) *r_error = OK;
	return scene_root;
}

static Ref<ArrayMesh> _gltf_load_merged_mesh(const String& p_resolved_path, Error* r_error)
{
	GltfDocumentState doc;
	if (!_gltf_parse_container(p_resolved_path, doc, r_error)) {
		return Ref<ArrayMesh>();
	}
	_gltf_build_materials(doc);
	_gltf_build_meshes(doc);

	const GltfJsonVal& jnodes = doc.root.get("nodes");
	struct MeshNodePlacement
	{
		int mesh_idx = -1;
		Transform3D global_xf;
	};
	Vector<MeshNodePlacement> placements;

	if (jnodes.size() > 0) {
		const int nc = (int)jnodes.size();
		Vector<int> parent_of;
		parent_of.resize(nc);
		for (int i = 0; i < nc; i++) parent_of.write[i] = -1;
		for (int i = 0; i < nc; i++) {
			const GltfJsonVal& ch = jnodes[(uint32_t)i].get("children");
			for (uint32_t c = 0; c < ch.size(); c++) {
				int ci = ch[c].as_int(-1);
				if (ci >= 0 && ci < nc && ci != i) parent_of.write[ci] = i;
			}
		}
		Vector<Transform3D> lxf;
		lxf.resize(nc);
		for (int i = 0; i < nc; i++) lxf.write[i] = _gltf_parse_node_transform(jnodes[(uint32_t)i]);

		for (int i = 0; i < nc; i++) {
			int midx = jnodes[(uint32_t)i].get_int("mesh", -1);
			if (midx < 0 || midx >= doc.meshes.size()) {
				continue;
			}
			// Skip invisible collider-only helper meshes when loading a visual Mesh resource
			String rname = jnodes[(uint32_t)i].get_str("name").to_lower();
			if (rname.ends_with("-colonly") || rname.ends_with("_colonly") ||
				rname.ends_with("-convcolonly") || rname.ends_with("_convcolonly")) {
				continue;
			}
			Transform3D gx = lxf[i];
			int p = parent_of[i];
			int guard = 0;
			while (p >= 0 && guard++ < nc) {
				gx = lxf[p] * gx;
				p = parent_of[p];
			}
			placements.push_back({ midx, gx });
		}
	}

	if (placements.is_empty()) {
		for (int m = 0; m < doc.meshes.size(); m++) {
			placements.push_back({ m, Transform3D() });
		}
	}

	// Fast path: single mesh at identity transform returns its pre-built ArrayMesh directly
	if (placements.size() == 1 && placements[0].global_xf == Transform3D()) {
		Ref<ArrayMesh> m = doc.meshes[placements[0].mesh_idx].mesh;
		if (m.is_valid() && m->get_surface_count() > 0) {
			if (r_error) *r_error = OK;
			return m;
		}
	}

	Ref<ArrayMesh> merged;
	merged.instantiate();
	merged->set_name(p_resolved_path.get_file().get_basename());
	if (placements.size() == 1) {
		const GltfDocumentState::ImportedMeshEntry& me = doc.meshes[placements[0].mesh_idx];
		if (!me.morph_names.is_empty()) {
			merged->set_blend_shape_mode(Mesh::BLEND_SHAPE_MODE_RELATIVE);
			for (int b = 0; b < me.morph_names.size(); b++) {
				merged->add_blend_shape(me.morph_names[b]);
			}
		}
	}

	for (int i = 0; i < placements.size(); i++) {
		const GltfDocumentState::ImportedMeshEntry& me = doc.meshes[placements[i].mesh_idx];
		for (int s = 0; s < me.raw_surfaces.size(); s++) {
			RawSurfaceBuild surf = me.raw_surfaces[s];
			if (placements.size() > 1) {
				surf.blend_targets.clear();
				surf.bone_stride = 0;
				surf.bones.clear();
				surf.weights.clear();
			}
			_transform_raw_surface(surf, placements[i].global_xf);
			_commit_raw_surface(merged, surf);
		}
	}

	if (merged->get_surface_count() == 0) {
		if (r_error) *r_error = ERR_PARSE_ERROR;
		return Ref<ArrayMesh>();
	}
	if (r_error) *r_error = OK;
	return merged;
}

// ===========================================================================
// 2. FBX (.fbx) & Wavefront OBJ + MTL (.obj) Importer via ufbx
// ===========================================================================

struct UfbxFileStreamCtx
{
	Ref<FileAccess> fa;
};

static size_t _ufbx_fa_read_fn(void* p_user, void* p_data, size_t p_size)
{
	UfbxFileStreamCtx* ctx = static_cast<UfbxFileStreamCtx*>(p_user);
	if (!ctx || ctx->fa.is_null() || p_size == 0) {
		return 0;
	}
	return (size_t)ctx->fa->get_buffer(static_cast<uint8_t*>(p_data), (uint64_t)p_size);
}

static bool _ufbx_fa_skip_fn(void* p_user, size_t p_size)
{
	UfbxFileStreamCtx* ctx = static_cast<UfbxFileStreamCtx*>(p_user);
	if (!ctx || ctx->fa.is_null()) {
		return false;
	}
	uint64_t next = ctx->fa->get_position() + (uint64_t)p_size;
	if (next > ctx->fa->get_length()) {
		return false;
	}
	ctx->fa->seek(next);
	return true;
}

static uint64_t _ufbx_fa_size_fn(void* p_user)
{
	UfbxFileStreamCtx* ctx = static_cast<UfbxFileStreamCtx*>(p_user);
	return (ctx && ctx->fa.is_valid()) ? ctx->fa->get_length() : 0;
}

static void _ufbx_fa_close_fn(void* p_user)
{
	UfbxFileStreamCtx* ctx = static_cast<UfbxFileStreamCtx*>(p_user);
	if (ctx) {
		memdelete(ctx);
	}
}

struct UfbxOpenCtx
{
	String base_dir;
};

static bool _ufbx_open_external_cb(void* p_user, ufbx_stream* r_stream,
	const char* p_path, size_t p_path_len, const ufbx_open_file_info* p_info)
{
	(void)p_info;
	if (!r_stream || !p_path || p_path_len == 0) {
		return false;
	}
	const UfbxOpenCtx* open_ctx = static_cast<const UfbxOpenCtx*>(p_user);
	String req = String::utf8(p_path, (int)p_path_len);
	String resolved = _find_existing_external_asset(open_ctx ? open_ctx->base_dir : String(), req);
	if (resolved.is_empty()) {
		return false;
	}
	Ref<FileAccess> fa = FileAccess::open(resolved, FileAccess::READ);
	if (fa.is_null()) {
		return false;
	}
	UfbxFileStreamCtx* fctx = memnew(UfbxFileStreamCtx);
	fctx->fa = fa;
	memset(r_stream, 0, sizeof(*r_stream));
	r_stream->read_fn = &_ufbx_fa_read_fn;
	r_stream->skip_fn = &_ufbx_fa_skip_fn;
	r_stream->size_fn = &_ufbx_fa_size_fn;
	r_stream->close_fn = &_ufbx_fa_close_fn;
	r_stream->user = fctx;
	return true;
}

static ufbx_scene* _ufbx_load_scene_from_path(const String& p_resolved_path, Error* r_error)
{
	Ref<FileAccess> fa = FileAccess::open(p_resolved_path, FileAccess::READ);
	if (fa.is_null()) {
		if (r_error) *r_error = ERR_FILE_CANT_OPEN;
		return nullptr;
	}

	UfbxOpenCtx open_ctx;
	open_ctx.base_dir = p_resolved_path.get_base_dir();
	CharString utf8_path = p_resolved_path.utf8();

	ufbx_load_opts opts = {};
	opts.target_axes = ufbx_axes_right_handed_y_up;
	opts.target_unit_meters = 1.0f;
	opts.space_conversion = UFBX_SPACE_CONVERSION_MODIFY_GEOMETRY;
	opts.geometry_transform_handling = UFBX_GEOMETRY_TRANSFORM_HANDLING_MODIFY_GEOMETRY;
	opts.inherit_mode_handling = UFBX_INHERIT_MODE_HANDLING_HELPER_NODES;
	opts.pivot_handling = UFBX_PIVOT_HANDLING_ADJUST_TO_PIVOT;
	opts.use_blender_pbr_material = true;
	opts.generate_missing_normals = true;
	opts.normalize_normals = true;
	opts.normalize_tangents = true;
	opts.clean_skin_weights = true;
	opts.load_external_files = true;
	opts.ignore_missing_external_files = true;
	opts.obj_search_mtl_by_filename = true;
	opts.filename.data = utf8_path.get_data();
	opts.filename.length = (size_t)utf8_path.length();
	opts.open_file_cb.fn = &_ufbx_open_external_cb;
	opts.open_file_cb.user = &open_ctx;

	UfbxFileStreamCtx* main_stream_ctx = memnew(UfbxFileStreamCtx);
	main_stream_ctx->fa = fa;
	ufbx_stream stream = {};
	stream.read_fn = &_ufbx_fa_read_fn;
	stream.skip_fn = &_ufbx_fa_skip_fn;
	stream.size_fn = &_ufbx_fa_size_fn;
	stream.close_fn = &_ufbx_fa_close_fn;
	stream.user = main_stream_ctx;

	ufbx_error uerr = {};
	ufbx_scene* scene = ufbx_load_stream(&stream, &opts, &uerr);
	if (!scene) {
		if (r_error) *r_error = ERR_PARSE_ERROR;
		return nullptr;
	}
	if (r_error) *r_error = OK;
	return scene;
}

static String _ufbx_str(ufbx_string s)
{
	return (s.data && s.length > 0) ? String::utf8(s.data, (int)s.length) : String();
}

static Transform3D _ufbx_matrix_to_transform(const ufbx_matrix& m)
{
	Transform3D xf;
	xf.basis.set_column(0, Vector3((float)m.cols[0].x, (float)m.cols[0].y, (float)m.cols[0].z));
	xf.basis.set_column(1, Vector3((float)m.cols[1].x, (float)m.cols[1].y, (float)m.cols[1].z));
	xf.basis.set_column(2, Vector3((float)m.cols[2].x, (float)m.cols[2].y, (float)m.cols[2].z));
	xf.origin = Vector3((float)m.cols[3].x, (float)m.cols[3].y, (float)m.cols[3].z);
	return xf;
}

static Transform3D _ufbx_transform_to_transform(const ufbx_transform& t)
{
	Quaternion q((float)t.rotation.x, (float)t.rotation.y, (float)t.rotation.z, (float)t.rotation.w);
	if (q.length_squared() > 1e-12f) {
		q.normalize();
	} else {
		q = Quaternion();
	}
	Vector3 sc((float)t.scale.x, (float)t.scale.y, (float)t.scale.z);
	Transform3D xf;
	xf.basis.set_quaternion_scale(q, sc);
	xf.origin = Vector3((float)t.translation.x, (float)t.translation.y, (float)t.translation.z);
	return xf;
}

static const ufbx_texture* _ufbx_unwrap_file_texture(const ufbx_texture* p_tex, int p_depth = 0)
{
	if (!p_tex || p_depth > 8) {
		return nullptr;
	}
	if (p_tex->type == UFBX_TEXTURE_FILE) {
		return p_tex;
	}
	if (p_tex->file_textures.count > 0) {
		return p_tex->file_textures.data[0];
	}
	if (p_tex->layers.count > 0 && p_tex->layers.data[0].texture) {
		return _ufbx_unwrap_file_texture(p_tex->layers.data[0].texture, p_depth + 1);
	}
	return p_tex;
}

static Ref<Texture2D> _ufbx_load_texture(const ufbx_texture* p_raw_tex, const String& p_base_dir,
	HashMap<uint32_t, Ref<Texture2D>>& r_id_cache, HashMap<String, Ref<Texture2D>>& r_ext_cache)
{
	const ufbx_texture* tex = _ufbx_unwrap_file_texture(p_raw_tex);
	if (!tex) {
		return Ref<Texture2D>();
	}
	if (const Ref<Texture2D>* cached = r_id_cache.getptr(tex->element_id)) {
		return *cached;
	}

	Ref<Texture2D> loaded;
	String rel_fn = _ufbx_str(tex->relative_filename);
	String abs_fn = _ufbx_str(tex->filename);
	String hint = !rel_fn.is_empty() ? rel_fn : abs_fn;

	if (tex->content.data && tex->content.size > 4) {
		loaded = _load_texture_from_bytes(
			static_cast<const uint8_t*>(tex->content.data), (int)tex->content.size, hint);
	}
	if (loaded.is_null() && !rel_fn.is_empty()) {
		loaded = _load_external_texture(p_base_dir, rel_fn, r_ext_cache);
	}
	if (loaded.is_null() && !abs_fn.is_empty()) {
		loaded = _load_external_texture(p_base_dir, abs_fn, r_ext_cache);
	}

	r_id_cache[tex->element_id] = loaded;
	return loaded;
}

static Ref<StandardMaterial3D> _ufbx_convert_material(const ufbx_material* p_umat,
	const String& p_base_dir, HashMap<uint32_t, Ref<StandardMaterial3D>>& r_mat_cache,
	HashMap<uint32_t, Ref<Texture2D>>& r_tex_id_cache, HashMap<String, Ref<Texture2D>>& r_ext_cache)
{
	if (!p_umat) {
		return Ref<StandardMaterial3D>();
	}
	if (const Ref<StandardMaterial3D>* cached = r_mat_cache.getptr(p_umat->element_id)) {
		return *cached;
	}

	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	String mname = _ufbx_str(p_umat->name);
	if (!mname.is_empty()) {
		mat->set_name(mname);
	}

	// Base / Diffuse Color & Texture
	Color albedo(1.0f, 1.0f, 1.0f, 1.0f);
	if (p_umat->pbr.base_color.has_value) {
		const ufbx_vec4& v = p_umat->pbr.base_color.value_vec4;
		float factor = p_umat->pbr.base_factor.has_value ? (float)p_umat->pbr.base_factor.value_real : 1.0f;
		albedo = Color(CLAMP((float)v.x * factor, 0.0f, 1.0f),
			CLAMP((float)v.y * factor, 0.0f, 1.0f),
			CLAMP((float)v.z * factor, 0.0f, 1.0f),
			p_umat->pbr.base_color.value_components >= 4 ? CLAMP((float)v.w, 0.0f, 1.0f) : 1.0f);
	} else if (p_umat->fbx.diffuse_color.has_value) {
		const ufbx_vec3& v = p_umat->fbx.diffuse_color.value_vec3;
		float factor = p_umat->fbx.diffuse_factor.has_value ? (float)p_umat->fbx.diffuse_factor.value_real : 1.0f;
		albedo = Color(CLAMP((float)v.x * factor, 0.0f, 1.0f),
			CLAMP((float)v.y * factor, 0.0f, 1.0f),
			CLAMP((float)v.z * factor, 0.0f, 1.0f), 1.0f);
	}

	if (p_umat->pbr.opacity.has_value) {
		albedo.a *= CLAMP((float)p_umat->pbr.opacity.value_real, 0.0f, 1.0f);
	} else if (p_umat->fbx.transparency_factor.has_value && !p_umat->features.pbr.enabled) {
		float tf = (float)p_umat->fbx.transparency_factor.value_real;
		if (tf > 0.001f && tf < 1.0f) {
			albedo.a = CLAMP(1.0f - tf, 0.0f, 1.0f);
		}
	}

	const ufbx_texture* base_utex = p_umat->pbr.base_color.texture
										? p_umat->pbr.base_color.texture
										: p_umat->fbx.diffuse_color.texture;
	Ref<Texture2D> albedo_tex = _ufbx_load_texture(base_utex, p_base_dir, r_tex_id_cache, r_ext_cache);
	if (albedo_tex.is_valid()) {
		mat->set_texture(StandardMaterial3D::TEXTURE_ALBEDO, albedo_tex);
		if (base_utex && base_utex->has_uv_transform) {
			mat->set_uv1_scale(Vector3((float)base_utex->uv_transform.scale.x,
				(float)base_utex->uv_transform.scale.y, 1.0f));
			mat->set_uv1_offset(Vector3((float)base_utex->uv_transform.translation.x,
				(float)base_utex->uv_transform.translation.y, 0.0f));
		}
	}
	mat->set_albedo(albedo);
	if (albedo.a < 0.999f || p_umat->pbr.opacity.texture != nullptr) {
		mat->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
	}

	// Roughness & Metallic
	float roughness = p_umat->pbr.roughness.has_value
						  ? CLAMP((float)p_umat->pbr.roughness.value_real, 0.0f, 1.0f)
						  : 0.55f;
	float metallic = p_umat->pbr.metalness.has_value
						 ? CLAMP((float)p_umat->pbr.metalness.value_real, 0.0f, 1.0f)
						 : 0.0f;
	Ref<Texture2D> rough_tex =
		_ufbx_load_texture(p_umat->pbr.roughness.texture, p_base_dir, r_tex_id_cache, r_ext_cache);
	if (rough_tex.is_valid()) {
		mat->set_texture(StandardMaterial3D::TEXTURE_ROUGHNESS, rough_tex);
		if (!p_umat->pbr.roughness.has_value) {
			roughness = 1.0f;
		}
	}
	Ref<Texture2D> metal_tex =
		_ufbx_load_texture(p_umat->pbr.metalness.texture, p_base_dir, r_tex_id_cache, r_ext_cache);
	if (metal_tex.is_valid()) {
		mat->set_texture(StandardMaterial3D::TEXTURE_METALLIC, metal_tex);
		if (!p_umat->pbr.metalness.has_value) {
			metallic = 1.0f;
		}
	}
	mat->set_roughness(roughness);
	mat->set_metallic(metallic);

	// Normal map
	const ufbx_texture* norm_utex = p_umat->pbr.normal_map.texture
										? p_umat->pbr.normal_map.texture
										: (p_umat->fbx.normal_map.texture
												  ? p_umat->fbx.normal_map.texture
												  : p_umat->fbx.bump.texture);
	Ref<Texture2D> norm_tex = _ufbx_load_texture(norm_utex, p_base_dir, r_tex_id_cache, r_ext_cache);
	if (norm_tex.is_valid()) {
		mat->set_feature(StandardMaterial3D::FEATURE_NORMAL_MAPPING, true);
		mat->set_texture(StandardMaterial3D::TEXTURE_NORMAL, norm_tex);
	}

	// Ambient occlusion
	Ref<Texture2D> ao_tex = _ufbx_load_texture(
		p_umat->pbr.ambient_occlusion.texture, p_base_dir, r_tex_id_cache, r_ext_cache);
	if (ao_tex.is_valid()) {
		mat->set_feature(StandardMaterial3D::FEATURE_AMBIENT_OCCLUSION, true);
		mat->set_texture(StandardMaterial3D::TEXTURE_AMBIENT_OCCLUSION, ao_tex);
	}

	// Emission
	const ufbx_texture* em_utex = p_umat->pbr.emission_color.texture
									  ? p_umat->pbr.emission_color.texture
									  : p_umat->fbx.emission_color.texture;
	Ref<Texture2D> em_tex = _ufbx_load_texture(em_utex, p_base_dir, r_tex_id_cache, r_ext_cache);
	Color em_col(0.0f, 0.0f, 0.0f, 1.0f);
	float em_energy = 1.0f;
	if (p_umat->pbr.emission_color.has_value) {
		const ufbx_vec3& ev = p_umat->pbr.emission_color.value_vec3;
		em_col = Color((float)ev.x, (float)ev.y, (float)ev.z, 1.0f);
		if (p_umat->pbr.emission_factor.has_value) {
			em_energy = MAX(0.0f, (float)p_umat->pbr.emission_factor.value_real);
		}
	} else if (p_umat->fbx.emission_color.has_value) {
		const ufbx_vec3& ev = p_umat->fbx.emission_color.value_vec3;
		em_col = Color((float)ev.x, (float)ev.y, (float)ev.z, 1.0f);
		if (p_umat->fbx.emission_factor.has_value) {
			em_energy = MAX(0.0f, (float)p_umat->fbx.emission_factor.value_real);
		}
	}
	if (em_tex.is_valid() || (em_energy > 0.0f && (em_col.r > 0.0f || em_col.g > 0.0f || em_col.b > 0.0f))) {
		mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
		if (em_tex.is_valid() && em_col.r <= 0.0f && em_col.g <= 0.0f && em_col.b <= 0.0f) {
			em_col = Color(1.0f, 1.0f, 1.0f, 1.0f);
		}
		mat->set_emission(em_col);
		mat->set_emission_energy_multiplier(em_energy);
		if (em_tex.is_valid()) {
			mat->set_texture(StandardMaterial3D::TEXTURE_EMISSION, em_tex);
		}
	}

	if (p_umat->features.double_sided.is_explicit && p_umat->features.double_sided.enabled) {
		mat->set_cull_mode(StandardMaterial3D::CULL_DISABLED);
	}
	if (p_umat->features.unlit.enabled) {
		mat->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	}
	mat->set_flag(StandardMaterial3D::FLAG_USE_TEXTURE_REPEAT, true);

	r_mat_cache[p_umat->element_id] = mat;
	return mat;
}

struct UfbxPackedVertexKey
{
	float pos[3];
	float nrm[3];
	float tan[4];
	float uv0[2];
	float uv1[2];
	float col[4];
	uint32_t logical_vertex;
};

static Ref<ArrayMesh> _ufbx_convert_mesh(const ufbx_mesh* p_umesh,
	const ufbx_material_list* p_override_mats, const String& p_base_dir,
	HashMap<uint32_t, Ref<StandardMaterial3D>>& r_mat_cache,
	HashMap<uint32_t, Ref<Texture2D>>& r_tex_id_cache,
	HashMap<String, Ref<Texture2D>>& r_ext_cache,
	Vector<RawSurfaceBuild>* r_out_raw_surfaces,
	Vector<float>* r_out_default_morph_weights)
{
	if (!p_umesh || p_umesh->num_faces == 0 || p_umesh->num_triangles == 0) {
		return Ref<ArrayMesh>();
	}

	Ref<ArrayMesh> out_mesh;
	out_mesh.instantiate();
	String mname = _ufbx_str(p_umesh->name);
	if (!mname.is_empty()) {
		out_mesh->set_name(mname);
	}

	// Optional blend deformer channels
	const ufbx_blend_deformer* blend_def =
		(p_umesh->blend_deformers.count > 0) ? p_umesh->blend_deformers.data[0] : nullptr;
	struct BlendLookup
	{
		LocalVector<Vector3> vertex_deltas;
	};
	LocalVector<BlendLookup> blend_lookups;
	if (blend_def && blend_def->channels.count > 0) {
		out_mesh->set_blend_shape_mode(Mesh::BLEND_SHAPE_MODE_RELATIVE);
		for (size_t ch_i = 0; ch_i < blend_def->channels.count; ch_i++) {
			const ufbx_blend_channel* bch = blend_def->channels.data[ch_i];
			if (!bch || !bch->target_shape) {
				continue;
			}
			String bname = _ufbx_str(bch->name);
			if (bname.is_empty()) {
				bname = _ufbx_str(bch->target_shape->name);
			}
			if (bname.is_empty()) {
				bname = "shape_" + itos((int)ch_i);
			}
			out_mesh->add_blend_shape(bname);
			if (r_out_default_morph_weights) {
				r_out_default_morph_weights->push_back(
					CLAMP((float)(bch->weight / 100.0), 0.0f, 1.0f));
			}

			BlendLookup bl;
			bl.vertex_deltas.resize((uint32_t)p_umesh->num_vertices);
			for (uint32_t v = 0; v < p_umesh->num_vertices; v++) {
				bl.vertex_deltas[v] = Vector3();
			}
			const ufbx_blend_shape* shape = bch->target_shape;
			for (size_t o = 0; o < shape->num_offsets; o++) {
				uint32_t vi = shape->offset_vertices.data[o];
				if (vi < p_umesh->num_vertices) {
					const ufbx_vec3& dv = shape->position_offsets.data[o];
					bl.vertex_deltas[vi] = Vector3((float)dv.x, (float)dv.y, (float)dv.z);
				}
			}
			blend_lookups.push_back(bl);
		}
	}

	const ufbx_skin_deformer* skin_def =
		(p_umesh->skin_deformers.count > 0) ? p_umesh->skin_deformers.data[0] : nullptr;
	const int skin_stride = (skin_def && skin_def->clusters.count > 0)
								? ((skin_def->max_weights_per_vertex > 4) ? 8 : 4)
								: 0;

	LocalVector<uint32_t> tri_buf;
	tri_buf.resize((uint32_t)MAX((size_t)3, p_umesh->max_face_triangles * 3));

	const size_t part_count = p_umesh->material_parts.count;
	const bool use_order = (p_umesh->material_part_usage_order.count == part_count);

	for (size_t pi = 0; pi < part_count; pi++) {
		const uint32_t part_idx = use_order ? p_umesh->material_part_usage_order.data[pi] : (uint32_t)pi;
		if (part_idx >= part_count) {
			continue;
		}
		const ufbx_mesh_part& part = p_umesh->material_parts.data[part_idx];
		if (part.num_triangles == 0) {
			continue;
		}

		LocalVector<UfbxPackedVertexKey> raw_keys;
		raw_keys.reserve((uint32_t)(part.num_triangles * 3));

		const bool has_nrm = p_umesh->vertex_normal.exists;
		const bool has_uv0 = p_umesh->vertex_uv.exists;
		const bool has_uv1 = (p_umesh->uv_sets.count >= 2 && p_umesh->uv_sets.data[1].vertex_uv.exists);
		const bool has_tan = p_umesh->vertex_tangent.exists && p_umesh->vertex_bitangent.exists;
		const bool has_col = p_umesh->vertex_color.exists;

		for (size_t fi = 0; fi < part.num_faces; fi++) {
			uint32_t face_idx = part.face_indices.data[fi];
			if (face_idx >= p_umesh->faces.count) {
				continue;
			}
			if (p_umesh->face_hole.count == p_umesh->faces.count && p_umesh->face_hole.data[face_idx]) {
				continue;
			}
			ufbx_face face = p_umesh->faces.data[face_idx];
			if (face.num_indices < 3) {
				continue;
			}
			uint32_t num_tris = ufbx_triangulate_face(
				tri_buf.ptr(), tri_buf.size(), p_umesh, face);
			for (uint32_t t = 0; t < num_tris; t++) {
				// ufbx outputs counter-clockwise triangles in right-handed space: (0, 1, 2)
				const uint32_t corner_indices[3] = {
					tri_buf[t * 3 + 0],
					tri_buf[t * 3 + 1],
					tri_buf[t * 3 + 2],
				};
				for (int c = 0; c < 3; c++) {
					uint32_t ix = corner_indices[c];
					UfbxPackedVertexKey vk;
					memset(&vk, 0, sizeof(vk));
					ufbx_vec3 vp = ufbx_get_vertex_vec3(&p_umesh->vertex_position, ix);
					vk.pos[0] = (float)vp.x;
					vk.pos[1] = (float)vp.y;
					vk.pos[2] = (float)vp.z;
					if (has_nrm) {
						ufbx_vec3 vn = ufbx_get_vertex_vec3(&p_umesh->vertex_normal, ix);
						vk.nrm[0] = (float)vn.x;
						vk.nrm[1] = (float)vn.y;
						vk.nrm[2] = (float)vn.z;
					}
					if (has_tan) {
						ufbx_vec3 vt = ufbx_get_vertex_vec3(&p_umesh->vertex_tangent, ix);
						ufbx_vec3 vb = ufbx_get_vertex_vec3(&p_umesh->vertex_bitangent, ix);
						Vector3 n_v(vk.nrm[0], vk.nrm[1], vk.nrm[2]);
						Vector3 t_v((float)vt.x, (float)vt.y, (float)vt.z);
						Vector3 b_v((float)vb.x, (float)vb.y, (float)vb.z);
						vk.tan[0] = t_v.x;
						vk.tan[1] = t_v.y;
						vk.tan[2] = t_v.z;
						vk.tan[3] = (n_v.cross(t_v).dot(b_v) < 0.0f) ? -1.0f : 1.0f;
					}
					if (has_uv0) {
						ufbx_vec2 uv = ufbx_get_vertex_vec2(&p_umesh->vertex_uv, ix);
						vk.uv0[0] = (float)uv.x;
						vk.uv0[1] = 1.0f - (float)uv.y; // FBX/OBJ bottom-left -> top-left UV
					}
					if (has_uv1) {
						ufbx_vec2 uv2 = ufbx_get_vertex_vec2(&p_umesh->uv_sets.data[1].vertex_uv, ix);
						vk.uv1[0] = (float)uv2.x;
						vk.uv1[1] = 1.0f - (float)uv2.y;
					}
					if (has_col) {
						ufbx_vec4 vc4 = ufbx_get_vertex_vec4(&p_umesh->vertex_color, ix);
						vk.col[0] = CLAMP((float)vc4.x, 0.0f, 1.0f);
						vk.col[1] = CLAMP((float)vc4.y, 0.0f, 1.0f);
						vk.col[2] = CLAMP((float)vc4.z, 0.0f, 1.0f);
						vk.col[3] = CLAMP((float)vc4.w, 0.0f, 1.0f);
					}
					vk.logical_vertex =
						(ix < p_umesh->vertex_indices.count) ? p_umesh->vertex_indices.data[ix] : 0;
					raw_keys.push_back(vk);
				}
			}
		}

		if (raw_keys.is_empty()) {
			continue;
		}

		LocalVector<uint32_t> dedup_indices;
		dedup_indices.resize(raw_keys.size());
		ufbx_vertex_stream stream = {};
		stream.data = raw_keys.ptr();
		stream.vertex_count = raw_keys.size();
		stream.vertex_size = sizeof(UfbxPackedVertexKey);
		ufbx_error ierr = {};
		size_t unique_vc = ufbx_generate_indices(
			&stream, 1, dedup_indices.ptr(), dedup_indices.size(), nullptr, &ierr);
		if (unique_vc == 0) {
			continue;
		}

		RawSurfaceBuild surf;
		surf.primitive = Mesh::PRIMITIVE_TRIANGLES;
		surf.indices = dedup_indices;
		surf.positions.resize((uint32_t)unique_vc);
		if (has_nrm) surf.normals.resize((uint32_t)unique_vc);
		if (has_tan) surf.tangents.resize((uint32_t)unique_vc);
		if (has_uv0) surf.uvs.resize((uint32_t)unique_vc);
		if (has_uv1) surf.uv2s.resize((uint32_t)unique_vc);
		if (has_col) surf.colors.resize((uint32_t)unique_vc);

		if (skin_stride > 0) {
			surf.bone_stride = skin_stride;
			surf.bones.resize((uint32_t)(unique_vc * (size_t)skin_stride));
			surf.weights.resize((uint32_t)(unique_vc * (size_t)skin_stride));
		}
		if (!blend_lookups.is_empty()) {
			surf.blend_targets.resize(blend_lookups.size());
			for (uint32_t b = 0; b < blend_lookups.size(); b++) {
				surf.blend_targets[b].pos_deltas.resize((uint32_t)unique_vc);
			}
		}

		for (uint32_t i = 0; i < unique_vc; i++) {
			const UfbxPackedVertexKey& vk = raw_keys[i];
			surf.positions[i] = Vector3(vk.pos[0], vk.pos[1], vk.pos[2]);
			if (has_nrm) surf.normals[i] = Vector3(vk.nrm[0], vk.nrm[1], vk.nrm[2]);
			if (has_tan) surf.tangents[i] = Vector4(vk.tan[0], vk.tan[1], vk.tan[2], vk.tan[3]);
			if (has_uv0) surf.uvs[i] = Vector2(vk.uv0[0], vk.uv0[1]);
			if (has_uv1) surf.uv2s[i] = Vector2(vk.uv1[0], vk.uv1[1]);
			if (has_col) surf.colors[i] = Color(vk.col[0], vk.col[1], vk.col[2], vk.col[3]);

			if (skin_stride > 0) {
				for (int k = 0; k < skin_stride; k++) {
					surf.bones[i * skin_stride + k] = 0;
					surf.weights[i * skin_stride + k] = 0.0f;
				}
				if (vk.logical_vertex < skin_def->vertices.count) {
					ufbx_skin_vertex sv = skin_def->vertices.data[vk.logical_vertex];
					uint32_t n_w = MIN((uint32_t)skin_stride, sv.num_weights);
					for (uint32_t k = 0; k < n_w; k++) {
						if (sv.weight_begin + k < skin_def->weights.count) {
							ufbx_skin_weight sw = skin_def->weights.data[sv.weight_begin + k];
							surf.bones[i * skin_stride + k] = (uint16_t)sw.cluster_index;
							surf.weights[i * skin_stride + k] = (float)sw.weight;
						}
					}
				}
			}

			for (uint32_t b = 0; b < blend_lookups.size(); b++) {
				surf.blend_targets[b].pos_deltas[i] =
					(vk.logical_vertex < blend_lookups[b].vertex_deltas.size())
						? blend_lookups[b].vertex_deltas[vk.logical_vertex]
						: Vector3();
			}
		}

		const ufbx_material* umat = nullptr;
		if (p_override_mats && part_idx < p_override_mats->count) {
			umat = p_override_mats->data[part_idx];
		} else if (part_idx < p_umesh->materials.count) {
			umat = p_umesh->materials.data[part_idx];
		}
		if (umat) {
			surf.name = _ufbx_str(umat->name);
			surf.material = _ufbx_convert_material(
				umat, p_base_dir, r_mat_cache, r_tex_id_cache, r_ext_cache);
		}
		if (surf.name.is_empty()) {
			surf.name = !mname.is_empty() ? (part_count > 1 ? (mname + "_" + itos((int)pi)) : mname)
										  : ("surface_" + itos((int)pi));
		}

		if (r_out_raw_surfaces) {
			r_out_raw_surfaces->push_back(surf);
		}
		RawSurfaceBuild copy_commit = surf;
		_commit_raw_surface(out_mesh, copy_commit);
	}

	return out_mesh->get_surface_count() > 0 ? out_mesh : Ref<ArrayMesh>();
}

static Node3D* _ufbx_instantiate_scene(const String& p_resolved_path, Error* r_error)
{
	ufbx_scene* uscene = _ufbx_load_scene_from_path(p_resolved_path, r_error);
	if (!uscene) {
		return nullptr;
	}

	const String base_dir = p_resolved_path.get_base_dir();
	HashMap<uint32_t, Ref<StandardMaterial3D>> mat_cache;
	HashMap<uint32_t, Ref<Texture2D>> tex_id_cache;
	HashMap<String, Ref<Texture2D>> ext_tex_cache;
	HashMap<uint32_t, Ref<ArrayMesh>> mesh_cache;
	HashMap<uint32_t, Vector<float>> mesh_morph_defaults;

	Node3D* scene_root = memnew(Node3D);
	scene_root->set_name(_sanitize_node_name(p_resolved_path.get_file().get_basename(), "Model3D"));

	// Build unified Skeleton3D if the FBX contains skin deformers
	Skeleton3D* skel = nullptr;
	HashMap<uint32_t, int> ufbx_node_to_bone;
	HashMap<uint32_t, Ref<Skin>> deformer_skins;

	if (uscene->skin_deformers.count > 0) {
		HashSet<uint32_t> needed_bones;
		for (size_t s = 0; s < uscene->skin_deformers.count; s++) {
			const ufbx_skin_deformer* sd = uscene->skin_deformers.data[s];
			for (size_t c = 0; c < sd->clusters.count; c++) {
				const ufbx_node* bn = sd->clusters.data[c]->bone_node;
				while (bn && !bn->is_root) {
					needed_bones.insert(bn->typed_id);
					bn = bn->parent;
				}
			}
		}

		if (!needed_bones.is_empty()) {
			skel = memnew(Skeleton3D);
			skel->set_name("Skeleton3D");
			scene_root->add_child(skel);

			// Add bones in top-down ufbx node order (parents always precede children in uscene->nodes)
			for (size_t n = 0; n < uscene->nodes.count; n++) {
				const ufbx_node* un = uscene->nodes.data[n];
				if (!un || un->is_root || !needed_bones.has(un->typed_id)) {
					continue;
				}
				String bname = _sanitize_node_name(_ufbx_str(un->name), "bone");
				if (skel->find_bone(bname) >= 0) {
					bname += "_" + itos((int)un->typed_id);
				}
				int bidx = skel->add_bone(bname);
				ufbx_node_to_bone[un->typed_id] = bidx;
				if (un->parent && ufbx_node_to_bone.has(un->parent->typed_id)) {
					skel->set_bone_parent(bidx, ufbx_node_to_bone[un->parent->typed_id]);
					Transform3D lrest = _ufbx_transform_to_transform(un->local_transform);
					skel->set_bone_rest(bidx, lrest);
					skel->set_bone_pose(bidx, lrest);
				} else {
					Transform3D grest = _ufbx_matrix_to_transform(un->node_to_world);
					skel->set_bone_rest(bidx, grest);
					skel->set_bone_pose(bidx, grest);
				}
			}

			for (size_t s = 0; s < uscene->skin_deformers.count; s++) {
				const ufbx_skin_deformer* sd = uscene->skin_deformers.data[s];
				Ref<Skin> skin_res;
				skin_res.instantiate();
				for (size_t c = 0; c < sd->clusters.count; c++) {
					const ufbx_skin_cluster* cl = sd->clusters.data[c];
					Transform3D ibm = _ufbx_matrix_to_transform(cl->geometry_to_bone);
					if (cl->bone_node && ufbx_node_to_bone.has(cl->bone_node->typed_id)) {
						int bidx = ufbx_node_to_bone[cl->bone_node->typed_id];
						skin_res->add_named_bind(skel->get_bone_name(bidx), ibm);
					} else {
						skin_res->add_bind(0, ibm);
					}
				}
				deformer_skins[sd->element_id] = skin_res;
			}
		}
	}

	HashMap<uint32_t, Node3D*> node_map;
	struct PendingUfbxSkin
	{
		MeshInstance3D* mi = nullptr;
		Ref<Skin> skin;
	};
	Vector<PendingUfbxSkin> pending_skins;

	auto build_ufbx_node = [&](auto& self, const ufbx_node* p_un, Node3D* p_parent, int p_depth) -> void {
		if (!p_un || p_depth > 128) {
			return;
		}
		if (p_un->is_root) {
			for (size_t c = 0; c < p_un->children.count; c++) {
				self(self, p_un->children.data[c], p_parent, p_depth + 1);
			}
			return;
		}

		String raw_name = _ufbx_str(p_un->name);
		if (raw_name.is_empty()) {
			raw_name = "Node_" + itos((int)p_un->typed_id);
		}

		Node3D* created = nullptr;
		bool is_skinned_mi = false;

		if (p_un->mesh) {
			Ref<ArrayMesh> amesh;
			Vector<float> morph_weights;
			const bool has_instance_mats =
				(p_un->materials.count > 0 && p_un->materials.count == p_un->mesh->materials.count);
			if (!has_instance_mats && mesh_cache.has(p_un->mesh->element_id)) {
				amesh = mesh_cache[p_un->mesh->element_id];
				if (mesh_morph_defaults.has(p_un->mesh->element_id)) {
					morph_weights = mesh_morph_defaults[p_un->mesh->element_id];
				}
			} else {
				amesh = _ufbx_convert_mesh(p_un->mesh,
					has_instance_mats ? &p_un->materials : nullptr,
					base_dir, mat_cache, tex_id_cache, ext_tex_cache, nullptr, &morph_weights);
				if (!has_instance_mats && amesh.is_valid()) {
					mesh_cache[p_un->mesh->element_id] = amesh;
					mesh_morph_defaults[p_un->mesh->element_id] = morph_weights;
				}
			}

			if (amesh.is_valid()) {
				const ufbx_skin_deformer* sd =
					(p_un->mesh->skin_deformers.count > 0) ? p_un->mesh->skin_deformers.data[0] : nullptr;
				if (sd && skel && deformer_skins.has(sd->element_id)) {
					MeshInstance3D* mi = memnew(MeshInstance3D);
					mi->set_name(_sanitize_node_name(raw_name, "MeshInstance3D"));
					mi->set_mesh(amesh);
					for (int w = 0; w < morph_weights.size() && w < mi->get_blend_shape_count(); w++) {
						mi->set_blend_shape_value(w, morph_weights[w]);
					}
					created = mi;
					is_skinned_mi = true;
					pending_skins.push_back({ mi, deformer_skins[sd->element_id] });
				} else {
#ifndef PHYSICS_3D_DISABLED
					created = _attach_imported_mesh_or_collider(raw_name, amesh, morph_weights);
#else
					MeshInstance3D* mi = memnew(MeshInstance3D);
					mi->set_name(_sanitize_node_name(raw_name, "MeshInstance3D"));
					mi->set_mesh(amesh);
					created = mi;
#endif
				}
			}
		} else if (p_un->light) {
			const ufbx_light* ul = p_un->light;
			RSE::LightType lt = RSE::LIGHT_OMNI;
			if (ul->type == UFBX_LIGHT_DIRECTIONAL) lt = RSE::LIGHT_DIRECTIONAL;
			else if (ul->type == UFBX_LIGHT_SPOT) lt = RSE::LIGHT_SPOT;
			Light3D* light = memnew(Light3D(lt));
			light->set_name(_sanitize_node_name(raw_name, "Light3D"));
			light->set_color(Color((float)ul->color.x, (float)ul->color.y, (float)ul->color.z, 1.0f));
			light->set_param(Light3D::PARAM_ENERGY, MAX(0.0f, (float)ul->intensity));
			if (lt == RSE::LIGHT_SPOT) {
				light->set_param(Light3D::PARAM_SPOT_ANGLE, CLAMP((float)ul->outer_angle, 1.0f, 89.0f));
			}
			created = light;
		} else if (p_un->camera) {
			const ufbx_camera* uc = p_un->camera;
			Camera3D* cam = memnew(Camera3D);
			cam->set_name(_sanitize_node_name(raw_name, "Camera3D"));
			float zn = MAX(0.01f, (float)uc->near_plane);
			float zf = MAX(zn + 1.0f, (float)uc->far_plane);
			if (uc->projection_mode == UFBX_PROJECTION_MODE_ORTHOGRAPHIC) {
				cam->set_orthogonal(MAX(0.1f, (float)uc->orthographic_size.y), zn, zf);
			} else {
				cam->set_perspective(CLAMP((float)uc->field_of_view_deg.y, 5.0f, 170.0f), zn, zf);
			}
			created = cam;
		}

		if (!created) {
			created = memnew(Node3D);
			created->set_name(_sanitize_node_name(raw_name, "Node3D"));
		}

		created->set_visible(p_un->visible);
		if (is_skinned_mi) {
			created->set_transform(Transform3D());
			scene_root->add_child(created);
		} else {
			created->set_transform(_ufbx_transform_to_transform(p_un->local_transform));
			p_parent->add_child(created);
		}
		node_map[p_un->typed_id] = created;

		for (size_t c = 0; c < p_un->children.count; c++) {
			self(self, p_un->children.data[c], created, p_depth + 1);
		}
	};

	build_ufbx_node(build_ufbx_node, uscene->root_node, scene_root, 0);

	if (skel) {
		for (int i = 0; i < pending_skins.size(); i++) {
			pending_skins[i].mi->set_skin(pending_skins[i].skin);
			pending_skins[i].mi->set_skeleton_path(NodePath("../" + skel->get_name()));
		}
	}

	// Bake FBX animation stacks into an AnimationPlayer on scene_root
	if (uscene->anim_stacks.count > 0) {
		Ref<AnimationLibrary> anim_lib;
		anim_lib.instantiate();

		for (size_t a = 0; a < uscene->anim_stacks.count; a++) {
			const ufbx_anim_stack* stack = uscene->anim_stacks.data[a];
			if (!stack || !stack->anim) {
				continue;
			}
			ufbx_bake_opts bopts = {};
			bopts.resample_rate = 30.0f;
			ufbx_error berr = {};
			ufbx_baked_anim* baked = ufbx_bake_anim(uscene, stack->anim, &bopts, &berr);
			if (!baked) {
				continue;
			}

			Ref<Animation> anim;
			anim.instantiate();
			double t_begin = baked->playback_time_begin;
			double duration = baked->playback_duration;
			if (duration <= 0.0) {
				t_begin = baked->key_time_min;
				duration = MAX(0.0, baked->key_time_max - baked->key_time_min);
			}

			for (size_t bn_i = 0; bn_i < baked->nodes.count; bn_i++) {
				const ufbx_baked_node& bn = baked->nodes.data[bn_i];
				String track_path;
				if (skel && ufbx_node_to_bone.has(bn.typed_id)) {
					track_path = skel->get_name() + ":" + skel->get_bone_name(ufbx_node_to_bone[bn.typed_id]);
				} else if (node_map.has(bn.typed_id)) {
					track_path = _compute_relative_path(scene_root, node_map[bn.typed_id]);
				}
				if (track_path.is_empty()) {
					continue;
				}

				if (bn.translation_keys.count > 0 && (!bn.constant_translation || bn.translation_keys.count > 1)) {
					int tidx = anim->add_track(Animation::TYPE_POSITION_3D);
					anim->track_set_path(tidx, NodePath(track_path));
					for (size_t k = 0; k < bn.translation_keys.count; k++) {
						const ufbx_baked_vec3& kv = bn.translation_keys.data[k];
						double t = CLAMP(kv.time - t_begin, 0.0, MAX(0.001, duration));
						anim->position_track_insert_key(
							tidx, t, Vector3((float)kv.value.x, (float)kv.value.y, (float)kv.value.z));
					}
				}
				if (bn.rotation_keys.count > 0 && (!bn.constant_rotation || bn.rotation_keys.count > 1)) {
					int tidx = anim->add_track(Animation::TYPE_ROTATION_3D);
					anim->track_set_path(tidx, NodePath(track_path));
					for (size_t k = 0; k < bn.rotation_keys.count; k++) {
						const ufbx_baked_quat& kv = bn.rotation_keys.data[k];
						double t = CLAMP(kv.time - t_begin, 0.0, MAX(0.001, duration));
						Quaternion q((float)kv.value.x, (float)kv.value.y, (float)kv.value.z, (float)kv.value.w);
						if (q.length_squared() > 1e-12f) q.normalize();
						else q = Quaternion();
						anim->rotation_track_insert_key(tidx, t, q);
					}
				}
				if (bn.scale_keys.count > 0 && (!bn.constant_scale || bn.scale_keys.count > 1)) {
					int tidx = anim->add_track(Animation::TYPE_SCALE_3D);
					anim->track_set_path(tidx, NodePath(track_path));
					for (size_t k = 0; k < bn.scale_keys.count; k++) {
						const ufbx_baked_vec3& kv = bn.scale_keys.data[k];
						double t = CLAMP(kv.time - t_begin, 0.0, MAX(0.001, duration));
						anim->scale_track_insert_key(
							tidx, t, Vector3((float)kv.value.x, (float)kv.value.y, (float)kv.value.z));
					}
				}
			}

			if (anim->get_track_count() > 0) {
				anim->set_length(MAX(0.001, duration));
				String aname = _sanitize_node_name(_ufbx_str(stack->name), "anim");
				if (anim_lib->has_animation(aname)) {
					aname += "_" + itos((int)a);
				}
				anim->set_name(aname);
				anim_lib->add_animation(aname, anim);
			}
			ufbx_free_baked_anim(baked);
		}

		if (anim_lib->get_animation_list_size() > 0) {
			AnimationPlayer* ap = memnew(AnimationPlayer);
			ap->set_name("AnimationPlayer");
			ap->set_root_node(NodePath(".."));
			ap->add_animation_library(String(), anim_lib);
			scene_root->add_child(ap);
		}
	}

	ufbx_free_scene(uscene);
	if (r_error) *r_error = OK;
	return scene_root;
}

static Ref<ArrayMesh> _ufbx_load_merged_mesh(const String& p_resolved_path, Error* r_error)
{
	ufbx_scene* uscene = _ufbx_load_scene_from_path(p_resolved_path, r_error);
	if (!uscene) {
		return Ref<ArrayMesh>();
	}

	const String base_dir = p_resolved_path.get_base_dir();
	HashMap<uint32_t, Ref<StandardMaterial3D>> mat_cache;
	HashMap<uint32_t, Ref<Texture2D>> tex_id_cache;
	HashMap<String, Ref<Texture2D>> ext_tex_cache;

	Vector<const ufbx_node*> mesh_nodes;
	for (size_t i = 0; i < uscene->nodes.count; i++) {
		const ufbx_node* un = uscene->nodes.data[i];
		if (!un || !un->mesh || !un->visible) {
			continue;
		}
		String low_nm = _ufbx_str(un->name).to_lower();
		if (low_nm.ends_with("-colonly") || low_nm.ends_with("_colonly") ||
			low_nm.ends_with("-convcolonly") || low_nm.ends_with("_convcolonly")) {
			continue;
		}
		mesh_nodes.push_back(un);
	}

	if (mesh_nodes.size() == 1) {
		const ufbx_node* un = mesh_nodes[0];
		Transform3D gxf = _ufbx_matrix_to_transform(un->geometry_to_world);
		if (gxf == Transform3D()) {
			const bool has_inst_mats =
				(un->materials.count > 0 && un->materials.count == un->mesh->materials.count);
			Ref<ArrayMesh> single = _ufbx_convert_mesh(un->mesh,
				has_inst_mats ? &un->materials : nullptr,
				base_dir, mat_cache, tex_id_cache, ext_tex_cache, nullptr, nullptr);
			ufbx_free_scene(uscene);
			if (single.is_null() && r_error) *r_error = ERR_PARSE_ERROR;
			return single;
		}
	}

	Ref<ArrayMesh> merged;
	merged.instantiate();
	merged->set_name(p_resolved_path.get_file().get_basename());

	if (mesh_nodes.is_empty()) {
		for (size_t m = 0; m < uscene->meshes.count; m++) {
			Vector<RawSurfaceBuild> surfs;
			_ufbx_convert_mesh(uscene->meshes.data[m], nullptr,
				base_dir, mat_cache, tex_id_cache, ext_tex_cache, &surfs, nullptr);
			for (int s = 0; s < surfs.size(); s++) {
				RawSurfaceBuild cp = surfs[s];
				cp.blend_targets.clear();
				cp.bone_stride = 0;
				cp.bones.clear();
				cp.weights.clear();
				_commit_raw_surface(merged, cp);
			}
		}
	} else {
		for (int i = 0; i < mesh_nodes.size(); i++) {
			const ufbx_node* un = mesh_nodes[i];
			const bool has_inst_mats =
				(un->materials.count > 0 && un->materials.count == un->mesh->materials.count);
			Vector<RawSurfaceBuild> surfs;
			_ufbx_convert_mesh(un->mesh, has_inst_mats ? &un->materials : nullptr,
				base_dir, mat_cache, tex_id_cache, ext_tex_cache, &surfs, nullptr);
			Transform3D gxf = _ufbx_matrix_to_transform(un->geometry_to_world);
			for (int s = 0; s < surfs.size(); s++) {
				RawSurfaceBuild cp = surfs[s];
				cp.blend_targets.clear();
				cp.bone_stride = 0;
				cp.bones.clear();
				cp.weights.clear();
				_transform_raw_surface(cp, gxf);
				_commit_raw_surface(merged, cp);
			}
		}
	}

	ufbx_free_scene(uscene);
	if (merged->get_surface_count() == 0) {
		if (r_error) *r_error = ERR_PARSE_ERROR;
		return Ref<ArrayMesh>();
	}
	if (r_error) *r_error = OK;
	return merged;
}

// ===========================================================================
// 3. Stereolithography STL (.stl Binary & ASCII) Importer
// ===========================================================================

static Ref<ArrayMesh> _stl_load_mesh(const String& p_resolved_path, Error* r_error)
{
	Vector<uint8_t> bytes = FileAccess::get_file_as_bytes(p_resolved_path, r_error);
	if (bytes.size() < 16) {
		if (r_error) *r_error = ERR_FILE_CORRUPT;
		return Ref<ArrayMesh>();
	}

	const uint8_t* ptr = bytes.ptr();
	const size_t len = (size_t)bytes.size();
	bool is_binary = false;
	if (len >= 84) {
		uint32_t tri_cnt = _read_le32(ptr + 80);
		if ((size_t)84 + (size_t)tri_cnt * 50 == len) {
			is_binary = true;
			// Disambiguate rare ASCII STL whose byte length happens to match 84 + N*50
			if (memcmp(ptr, "solid", 5) == 0) {
				bool has_null = false;
				for (size_t i = 0; i < MIN(len, (size_t)512); i++) {
					if (ptr[i] == 0) {
						has_null = true;
						break;
					}
				}
				if (!has_null) {
					is_binary = false;
				}
			}
		}
	}

	struct StlVertKey
	{
		float pos[3];
		float nrm[3];
	};
	LocalVector<StlVertKey> raw_verts;

	if (is_binary) {
		uint32_t tri_cnt = _read_le32(ptr + 80);
		raw_verts.reserve(tri_cnt * 3);
		size_t ofs = 84;
		for (uint32_t t = 0; t < tri_cnt && ofs + 50 <= len; t++, ofs += 50) {
			float f[12];
			memcpy(f, ptr + ofs, sizeof(float) * 12);
			Vector3 fn(f[0], f[1], f[2]);
			Vector3 v0(f[3], f[4], f[5]);
			Vector3 v1(f[6], f[7], f[8]);
			Vector3 v2(f[9], f[10], f[11]);
			if (fn.length_squared() <= 1e-12f) {
				fn = (v1 - v0).cross(v2 - v0);
			}
			if (fn.length_squared() > 1e-12f) {
				fn.normalize();
			} else {
				fn = Vector3(0.0f, 1.0f, 0.0f);
			}
			const Vector3 tri_v[3] = { v0, v1, v2 };
			for (int c = 0; c < 3; c++) {
				StlVertKey vk = { { tri_v[c].x, tri_v[c].y, tri_v[c].z }, { fn.x, fn.y, fn.z } };
				raw_verts.push_back(vk);
			}
		}
	} else {
		String txt = String::utf8(reinterpret_cast<const char*>(ptr), (int)len);
		Vector<String> lines = txt.split("\n");
		Vector3 cur_n(0.0f, 0.0f, 0.0f);
		Vector3 face_v[3];
		int v_in_face = 0;
		for (int i = 0; i < lines.size(); i++) {
			String ln = lines[i].strip_edges();
			if (ln.begins_with("facet normal ")) {
				Vector<String> tok = ln.substr(13).split(" ", false);
				if (tok.size() >= 3) {
					cur_n = Vector3((float)tok[0].to_float(), (float)tok[1].to_float(), (float)tok[2].to_float());
				} else {
					cur_n = Vector3();
				}
				v_in_face = 0;
			} else if (ln.begins_with("vertex ")) {
				Vector<String> tok = ln.substr(7).split(" ", false);
				if (tok.size() >= 3 && v_in_face < 3) {
					face_v[v_in_face++] = Vector3(
						(float)tok[0].to_float(), (float)tok[1].to_float(), (float)tok[2].to_float());
					if (v_in_face == 3) {
						Vector3 fn = cur_n;
						if (fn.length_squared() <= 1e-12f) {
							fn = (face_v[1] - face_v[0]).cross(face_v[2] - face_v[0]);
						}
						if (fn.length_squared() > 1e-12f) fn.normalize();
						else fn = Vector3(0.0f, 1.0f, 0.0f);
						for (int c = 0; c < 3; c++) {
							StlVertKey vk = {
								{ face_v[c].x, face_v[c].y, face_v[c].z },
								{ fn.x, fn.y, fn.z }
							};
							raw_verts.push_back(vk);
						}
						v_in_face = 0;
					}
				}
			}
		}
	}

	if (raw_verts.size() < 3) {
		if (r_error) *r_error = ERR_PARSE_ERROR;
		return Ref<ArrayMesh>();
	}

	LocalVector<uint32_t> indices;
	indices.resize(raw_verts.size());
	ufbx_vertex_stream stream = {};
	stream.data = raw_verts.ptr();
	stream.vertex_count = raw_verts.size();
	stream.vertex_size = sizeof(StlVertKey);
	ufbx_error ierr = {};
	size_t unique_vc = ufbx_generate_indices(&stream, 1, indices.ptr(), indices.size(), nullptr, &ierr);
	if (unique_vc == 0) {
		if (r_error) *r_error = ERR_PARSE_ERROR;
		return Ref<ArrayMesh>();
	}

	RawSurfaceBuild surf;
	surf.name = p_resolved_path.get_file().get_basename();
	surf.primitive = Mesh::PRIMITIVE_TRIANGLES;
	surf.indices = indices;
	surf.positions.resize((uint32_t)unique_vc);
	surf.normals.resize((uint32_t)unique_vc);
	for (uint32_t i = 0; i < unique_vc; i++) {
		surf.positions[i] = Vector3(raw_verts[i].pos[0], raw_verts[i].pos[1], raw_verts[i].pos[2]);
		surf.normals[i] = Vector3(raw_verts[i].nrm[0], raw_verts[i].nrm[1], raw_verts[i].nrm[2]);
	}

	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	mat->set_albedo(Color(0.82f, 0.84f, 0.88f, 1.0f));
	mat->set_roughness(0.45f);
	mat->set_metallic(0.08f);
	surf.material = mat;

	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	mesh->set_name(surf.name);
	_commit_raw_surface(mesh, surf);
	if (r_error) *r_error = OK;
	return mesh;
}

// ===========================================================================
// 4. Stanford PLY (.ply ASCII, binary_little_endian, binary_big_endian)
// ===========================================================================

enum PlyScalarType : uint8_t
{
	PLY_INT8 = 0,
	PLY_UINT8,
	PLY_INT16,
	PLY_UINT16,
	PLY_INT32,
	PLY_UINT32,
	PLY_FLOAT32,
	PLY_FLOAT64,
	PLY_INVALID,
};

static PlyScalarType _ply_parse_type(const String& p_tok)
{
	String t = p_tok.to_lower();
	if (t == "char" || t == "int8") return PLY_INT8;
	if (t == "uchar" || t == "uint8") return PLY_UINT8;
	if (t == "short" || t == "int16") return PLY_INT16;
	if (t == "ushort" || t == "uint16") return PLY_UINT16;
	if (t == "int" || t == "int32") return PLY_INT32;
	if (t == "uint" || t == "uint32") return PLY_UINT32;
	if (t == "float" || t == "float32") return PLY_FLOAT32;
	if (t == "double" || t == "float64") return PLY_FLOAT64;
	return PLY_INVALID;
}

static size_t _ply_type_bytes(PlyScalarType t)
{
	switch (t) {
	case PLY_INT8:
	case PLY_UINT8:
		return 1;
	case PLY_INT16:
	case PLY_UINT16:
		return 2;
	case PLY_INT32:
	case PLY_UINT32:
	case PLY_FLOAT32:
		return 4;
	case PLY_FLOAT64:
		return 8;
	default:
		return 0;
	}
}

static double _ply_read_binary_scalar(const uint8_t* p, PlyScalarType t, bool p_big_endian)
{
	uint8_t buf[8];
	size_t n = _ply_type_bytes(t);
	if (p_big_endian) {
		for (size_t i = 0; i < n; i++) {
			buf[i] = p[n - 1 - i];
		}
		p = buf;
	}
	switch (t) {
	case PLY_INT8: return (double)(int8_t)p[0];
	case PLY_UINT8: return (double)p[0];
	case PLY_INT16: { int16_t v; memcpy(&v, p, 2); return (double)v; }
	case PLY_UINT16: { uint16_t v; memcpy(&v, p, 2); return (double)v; }
	case PLY_INT32: { int32_t v; memcpy(&v, p, 4); return (double)v; }
	case PLY_UINT32: { uint32_t v; memcpy(&v, p, 4); return (double)v; }
	case PLY_FLOAT32: { float v; memcpy(&v, p, 4); return (double)v; }
	case PLY_FLOAT64: { double v; memcpy(&v, p, 8); return v; }
	default: return 0.0;
	}
}

static Ref<ArrayMesh> _ply_load_mesh(const String& p_resolved_path, Error* r_error)
{
	Vector<uint8_t> bytes = FileAccess::get_file_as_bytes(p_resolved_path, r_error);
	if (bytes.size() < 16) {
		if (r_error) *r_error = ERR_FILE_CORRUPT;
		return Ref<ArrayMesh>();
	}

	const uint8_t* ptr = bytes.ptr();
	const size_t total = (size_t)bytes.size();
	if (memcmp(ptr, "ply", 3) != 0) {
		if (r_error) *r_error = ERR_FILE_UNRECOGNIZED;
		return Ref<ArrayMesh>();
	}

	struct PlyProp
	{
		String name;
		bool is_list = false;
		PlyScalarType count_type = PLY_UINT8;
		PlyScalarType val_type = PLY_FLOAT32;
	};
	struct PlyElement
	{
		String name;
		uint32_t count = 0;
		Vector<PlyProp> props;
	};

	enum PlyFmt { FMT_ASCII = 0, FMT_BIN_LE, FMT_BIN_BE };
	PlyFmt fmt = FMT_ASCII;
	Vector<PlyElement> elements;
	size_t pos = 0;
	bool found_end_header = false;

	while (pos < total) {
		size_t line_start = pos;
		while (pos < total && ptr[pos] != '\n') {
			pos++;
		}
		size_t line_len = pos - line_start;
		if (pos < total && ptr[pos] == '\n') {
			pos++;
		}
		if (line_len > 0 && ptr[line_start + line_len - 1] == '\r') {
			line_len--;
		}
		String ln = String::utf8(reinterpret_cast<const char*>(ptr + line_start), (int)line_len).strip_edges();
		if (ln.is_empty() || ln.begins_with("comment") || ln.begins_with("obj_info")) {
			continue;
		}
		if (ln == "end_header") {
			found_end_header = true;
			break;
		}
		Vector<String> tok = ln.split(" ", false);
		if (tok.is_empty()) {
			continue;
		}
		if (tok[0] == "format" && tok.size() >= 2) {
			if (tok[1] == "binary_little_endian") fmt = FMT_BIN_LE;
			else if (tok[1] == "binary_big_endian") fmt = FMT_BIN_BE;
			else fmt = FMT_ASCII;
		} else if (tok[0] == "element" && tok.size() >= 3) {
			PlyElement el;
			el.name = tok[1];
			el.count = (uint32_t)MAX(0, (int)tok[2].to_int());
			elements.push_back(el);
		} else if (tok[0] == "property" && !elements.is_empty()) {
			PlyElement& cur = elements.write[elements.size() - 1];
			if (tok.size() >= 5 && tok[1] == "list") {
				PlyProp pr;
				pr.is_list = true;
				pr.count_type = _ply_parse_type(tok[2]);
				pr.val_type = _ply_parse_type(tok[3]);
				pr.name = tok[4];
				if (pr.count_type != PLY_INVALID && pr.val_type != PLY_INVALID) {
					cur.props.push_back(pr);
				}
			} else if (tok.size() >= 3) {
				PlyProp pr;
				pr.is_list = false;
				pr.val_type = _ply_parse_type(tok[1]);
				pr.name = tok[2];
				if (pr.val_type != PLY_INVALID) {
					cur.props.push_back(pr);
				}
			}
		}
	}

	if (!found_end_header) {
		if (r_error) *r_error = ERR_PARSE_ERROR;
		return Ref<ArrayMesh>();
	}

	RawSurfaceBuild surf;
	surf.name = p_resolved_path.get_file().get_basename();
	surf.primitive = Mesh::PRIMITIVE_TRIANGLES;

	auto next_ascii_token = [&](double& r_val) -> bool {
		while (pos < total && (ptr[pos] == ' ' || ptr[pos] == '\t' || ptr[pos] == '\r' || ptr[pos] == '\n')) {
			pos++;
		}
		if (pos >= total) {
			return false;
		}
		size_t st = pos;
		while (pos < total && ptr[pos] != ' ' && ptr[pos] != '\t' && ptr[pos] != '\r' && ptr[pos] != '\n') {
			pos++;
		}
		size_t tl = pos - st;
		if (tl == 0 || tl >= 127) {
			return false;
		}
		char nbuf[128];
		memcpy(nbuf, ptr + st, tl);
		nbuf[tl] = '\0';
		r_val = strtod(nbuf, nullptr);
		return true;
	};

	const bool big_end = (fmt == FMT_BIN_BE);
	auto read_prop_val = [&](PlyScalarType t, double& r_val) -> bool {
		if (fmt == FMT_ASCII) {
			return next_ascii_token(r_val);
		}
		size_t nb = _ply_type_bytes(t);
		if (pos + nb > total) {
			return false;
		}
		r_val = _ply_read_binary_scalar(ptr + pos, t, big_end);
		pos += nb;
		return true;
	};

	for (int e = 0; e < elements.size(); e++) {
		const PlyElement& el = elements[e];
		if (el.name == "vertex") {
			int ix = -1, iy = -1, iz = -1;
			int inx = -1, iny = -1, inz = -1;
			int iu = -1, iv = -1;
			int ir = -1, ig = -1, ib = -1, ia = -1;
			PlyScalarType col_type = PLY_UINT8;
			for (int p = 0; p < el.props.size(); p++) {
				const String& nm = el.props[p].name;
				if (nm == "x") ix = p;
				else if (nm == "y") iy = p;
				else if (nm == "z") iz = p;
				else if (nm == "nx") inx = p;
				else if (nm == "ny") iny = p;
				else if (nm == "nz") inz = p;
				else if (nm == "s" || nm == "u" || nm == "texture_u") iu = p;
				else if (nm == "t" || nm == "v" || nm == "texture_v") iv = p;
				else if (nm == "red" || nm == "r") { ir = p; col_type = el.props[p].val_type; }
				else if (nm == "green" || nm == "g") ig = p;
				else if (nm == "blue" || nm == "b") ib = p;
				else if (nm == "alpha" || nm == "a") ia = p;
			}

			const bool has_n = (inx >= 0 && iny >= 0 && inz >= 0);
			const bool has_uv = (iu >= 0 && iv >= 0);
			const bool has_c = (ir >= 0 && ig >= 0 && ib >= 0);
			const float col_div =
				(col_type == PLY_UINT8) ? 255.0f : ((col_type == PLY_UINT16) ? 65535.0f : 1.0f);

			surf.positions.resize(el.count);
			if (has_n) surf.normals.resize(el.count);
			if (has_uv) surf.uvs.resize(el.count);
			if (has_c) surf.colors.resize(el.count);

			LocalVector<double> pvals;
			pvals.resize((uint32_t)el.props.size());

			for (uint32_t v = 0; v < el.count; v++) {
				for (int p = 0; p < el.props.size(); p++) {
					const PlyProp& pr = el.props[p];
					if (pr.is_list) {
						double lc = 0;
						if (!read_prop_val(pr.count_type, lc)) break;
						for (int k = 0; k < (int)lc; k++) {
							double dummy = 0;
							read_prop_val(pr.val_type, dummy);
						}
						pvals[p] = 0.0;
					} else {
						if (!read_prop_val(pr.val_type, pvals[p])) {
							pvals[p] = 0.0;
						}
					}
				}
				surf.positions[v] = Vector3(
					ix >= 0 ? (float)pvals[ix] : 0.0f,
					iy >= 0 ? (float)pvals[iy] : 0.0f,
					iz >= 0 ? (float)pvals[iz] : 0.0f);
				if (has_n) {
					surf.normals[v] = Vector3((float)pvals[inx], (float)pvals[iny], (float)pvals[inz]);
				}
				if (has_uv) {
					surf.uvs[v] = Vector2((float)pvals[iu], 1.0f - (float)pvals[iv]);
				}
				if (has_c) {
					surf.colors[v] = Color(
						CLAMP((float)pvals[ir] / col_div, 0.0f, 1.0f),
						CLAMP((float)pvals[ig] / col_div, 0.0f, 1.0f),
						CLAMP((float)pvals[ib] / col_div, 0.0f, 1.0f),
						ia >= 0 ? CLAMP((float)pvals[ia] / col_div, 0.0f, 1.0f) : 1.0f);
				}
			}
		} else if (el.name == "face") {
			LocalVector<uint32_t> poly;
			for (uint32_t f = 0; f < el.count; f++) {
				for (int p = 0; p < el.props.size(); p++) {
					const PlyProp& pr = el.props[p];
					if (pr.is_list) {
						double lc = 0;
						if (!read_prop_val(pr.count_type, lc)) break;
						int cnt = MAX(0, (int)lc);
						const bool is_vidx =
							(pr.name == "vertex_indices" || pr.name == "vertex_index");
						if (is_vidx) {
							poly.clear();
							poly.reserve((uint32_t)cnt);
						}
						for (int k = 0; k < cnt; k++) {
							double iv = 0;
							if (!read_prop_val(pr.val_type, iv)) break;
							if (is_vidx) {
								poly.push_back((uint32_t)MAX(0, (int)iv));
							}
						}
						if (is_vidx && poly.size() >= 3) {
							for (uint32_t k = 1; k + 1 < poly.size(); k++) {
								surf.indices.push_back(poly[0]);
								surf.indices.push_back(poly[k]);
								surf.indices.push_back(poly[k + 1]);
							}
						}
					} else {
						double dummy = 0;
						read_prop_val(pr.val_type, dummy);
					}
				}
			}
		} else {
			for (uint32_t n = 0; n < el.count; n++) {
				for (int p = 0; p < el.props.size(); p++) {
					const PlyProp& pr = el.props[p];
					if (pr.is_list) {
						double lc = 0;
						if (!read_prop_val(pr.count_type, lc)) break;
						for (int k = 0; k < (int)lc; k++) {
							double dummy = 0;
							read_prop_val(pr.val_type, dummy);
						}
					} else {
						double dummy = 0;
						read_prop_val(pr.val_type, dummy);
					}
				}
			}
		}
	}

	if (surf.positions.is_empty()) {
		if (r_error) *r_error = ERR_PARSE_ERROR;
		return Ref<ArrayMesh>();
	}
	if (surf.indices.is_empty()) {
		surf.primitive = Mesh::PRIMITIVE_POINTS;
	}

	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	mat->set_roughness(0.5f);
	mat->set_metallic(0.05f);
	if (!surf.colors.is_empty()) {
		mat->set_flag(StandardMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
		mat->set_flag(StandardMaterial3D::FLAG_SRGB_VERTEX_COLOR, true);
	} else {
		mat->set_albedo(Color(0.84f, 0.86f, 0.90f, 1.0f));
	}
	if (surf.primitive == Mesh::PRIMITIVE_POINTS) {
		mat->set_flag(StandardMaterial3D::FLAG_USE_POINT_SIZE, true);
		mat->set_point_size(3.0f);
		mat->set_shading_mode(StandardMaterial3D::SHADING_MODE_UNSHADED);
	}
	surf.material = mat;

	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	mesh->set_name(surf.name);
	_commit_raw_surface(mesh, surf);
	if (r_error) *r_error = OK;
	return mesh;
}

static void _accumulate_node_summary(Node* p_node, const Transform3D& p_parent_xf,
	ModelSummary& r_sum, HashSet<const Mesh*>& r_seen_meshes,
	HashSet<const Material*>& r_seen_mats, HashSet<const Texture2D*>& r_seen_texs,
	bool& r_has_bounds)
{
	if (!p_node) {
		return;
	}
	r_sum.node_count++;
	Transform3D cur_xf = p_parent_xf;
	if (Node3D* n3 = node_as_node_3d(p_node)) {
		cur_xf = p_parent_xf * n3->get_transform();
	}
	if (Skeleton3D* sk = node_as_skeleton_3d(p_node)) {
		r_sum.bone_count += sk->get_bone_count();
	}
	if (AnimationMixer* ap = node_as_animation_mixer(p_node)) {
		LocalVector<String> anims = ap->get_sorted_animation_list();
		r_sum.animation_count += (int)anims.size();
		for (uint32_t i = 0; i < anims.size(); i++) {
			r_sum.animation_names.push_back(anims[i]);
		}
	}
	if (MeshInstance3D* mi = node_as_mesh_instance_3d(p_node)) {
		Ref<Mesh> m = mi->get_mesh();
		if (m.is_valid()) {
			AABB world_box = cur_xf.xform(m->get_aabb());
			if (!r_has_bounds) {
				r_sum.bounds = world_box;
				r_has_bounds = true;
			} else {
				r_sum.bounds.merge_with(world_box);
			}

			if (!r_seen_meshes.has(m.ptr())) {
				r_seen_meshes.insert(m.ptr());
				r_sum.mesh_count++;
				const int sc = m->get_surface_count();
				r_sum.surface_count += sc;
				for (int s = 0; s < sc; s++) {
					int vlen = MAX(0, m->surface_get_array_len(s));
					int ilen = MAX(0, m->surface_get_array_index_len(s));
					r_sum.vertex_count += vlen;
					if (m->surface_get_primitive_type(s) == Mesh::PRIMITIVE_TRIANGLES) {
						r_sum.triangle_count += (ilen > 0 ? ilen : vlen) / 3;
					}
					Ref<Material> mat = m->surface_get_material(s);
					if (mat.is_valid() && !r_seen_mats.has(mat.ptr())) {
						r_seen_mats.insert(mat.ptr());
						r_sum.material_count++;
						for (int tp = 0; tp < StandardMaterial3D::TEXTURE_MAX; tp++) {
							Ref<Texture2D> t = mat->get_texture((StandardMaterial3D::TextureParam)tp);
							if (t.is_valid() && !r_seen_texs.has(t.ptr())) {
								r_seen_texs.insert(t.ptr());
								r_sum.texture_count++;
							}
						}
					}
				}
			}
		}
	}

	for (int i = 0; i < p_node->get_child_count(); i++) {
		_accumulate_node_summary(p_node->get_child(i), cur_xf, r_sum,
			r_seen_meshes, r_seen_mats, r_seen_texs, r_has_bounds);
	}
}

// ResourceFormatLoader callbacks
static const char* const k_model3d_exts[] = {
	"glb", "gltf", "fbx", "obj", "stl", "ply", nullptr
};

static bool _model3d_handles_type(const String& p_type)
{
	return p_type == "Mesh" || p_type == "ArrayMesh" || p_type == "PackedScene" || p_type == "Resource";
}

static String _model3d_get_resource_type(const String& p_path)
{
	return is_supported_extension(p_path) ? String("ArrayMesh") : String();
}

static Ref<Resource> _model3d_res_load(const String& p_path, const String& p_original_path,
	Error* r_error, bool p_use_sub_threads, float* r_progress,
	ResourceFormatLoader::CacheMode p_cache_mode)
{
	(void)p_use_sub_threads;
	(void)p_cache_mode;
	if (r_progress) {
		*r_progress = 0.0f;
	}
	Ref<ArrayMesh> mesh = load_mesh(p_path, r_error);
	if (mesh.is_valid() && !p_original_path.is_empty()) {
		mesh->set_path_cache(p_original_path);
	}
	if (r_progress) {
		*r_progress = 1.0f;
	}
	return mesh;
}

static Ref<ResourceFormatLoader> s_model3d_format_loader;
static BinaryMutex s_model3d_mesh_cache_mutex;
static HashMap<String, Pair<uint64_t, Ref<ArrayMesh>>> s_model3d_mesh_cache;

} // namespace

bool is_supported_extension(const String& p_ext_or_path)
{
	String ext = _extract_lower_ext(p_ext_or_path);
	return ext == "glb" || ext == "gltf" || ext == "fbx" ||
		   ext == "obj" || ext == "stl" || ext == "ply";
}

String resolve_model_path(const String& p_path)
{
	if (p_path.is_empty()) {
		return String();
	}
	String trimmed = p_path.strip_edges();
	if (trimmed.begins_with("res://") || trimmed.begins_with("user://") || !FileAccess::exists(trimmed)) {
		String global_p = ProjectSettings::globalize_path(trimmed);
		if (FileAccess::exists(global_p)) {
			return global_p;
		}
	}
	return trimmed;
}

Ref<ArrayMesh> load_mesh(const String& p_path, Error* r_error)
{
	String resolved = resolve_model_path(p_path);
	if (resolved.is_empty() || !FileAccess::exists(resolved)) {
		if (r_error) *r_error = ERR_FILE_NOT_FOUND;
		return Ref<ArrayMesh>();
	}

	const uint64_t mtime = FileAccess::get_modified_time(resolved);
	{
		MutexLock lock(s_model3d_mesh_cache_mutex);
		if (const Pair<uint64_t, Ref<ArrayMesh>>* hit = s_model3d_mesh_cache.getptr(resolved)) {
			if (hit->first == mtime && hit->second.is_valid()) {
				if (r_error) *r_error = OK;
				return hit->second;
			}
		}
	}

	Ref<ArrayMesh> loaded;
	String ext = _extract_lower_ext(resolved);
	if (ext == "glb" || ext == "gltf") {
		loaded = _gltf_load_merged_mesh(resolved, r_error);
	} else if (ext == "fbx" || ext == "obj") {
		loaded = _ufbx_load_merged_mesh(resolved, r_error);
	} else if (ext == "stl") {
		loaded = _stl_load_mesh(resolved, r_error);
	} else if (ext == "ply") {
		loaded = _ply_load_mesh(resolved, r_error);
	} else {
		if (r_error) *r_error = ERR_FILE_UNRECOGNIZED;
		return Ref<ArrayMesh>();
	}

	if (loaded.is_valid()) {
		MutexLock lock(s_model3d_mesh_cache_mutex);
		s_model3d_mesh_cache[resolved] = Pair<uint64_t, Ref<ArrayMesh>>(mtime, loaded);
	}
	return loaded;
}

Node3D* instantiate_scene(const String& p_path, Error* r_error)
{
	String resolved = resolve_model_path(p_path);
	if (resolved.is_empty() || !FileAccess::exists(resolved)) {
		if (r_error) *r_error = ERR_FILE_NOT_FOUND;
		return nullptr;
	}
	String ext = _extract_lower_ext(resolved);
	if (ext == "glb" || ext == "gltf") {
		return _gltf_instantiate_scene(resolved, r_error);
	}
	if (ext == "fbx" || ext == "obj") {
		return _ufbx_instantiate_scene(resolved, r_error);
	}
	if (ext == "stl" || ext == "ply") {
		Ref<ArrayMesh> mesh = (ext == "stl") ? _stl_load_mesh(resolved, r_error)
											 : _ply_load_mesh(resolved, r_error);
		if (mesh.is_null()) {
			return nullptr;
		}
		String base_nm = _sanitize_node_name(resolved.get_file().get_basename(), "Model3D");
		Node3D* root = memnew(Node3D);
		root->set_name(base_nm);
		MeshInstance3D* mi = memnew(MeshInstance3D);
		mi->set_name(base_nm + "_Mesh");
		mi->set_mesh(mesh);
		root->add_child(mi);
		return root;
	}
	if (r_error) *r_error = ERR_FILE_UNRECOGNIZED;
	return nullptr;
}

bool inspect_model(const String& p_path, ModelSummary& r_summary, Error* r_error)
{
	r_summary = ModelSummary();
	String resolved = resolve_model_path(p_path);
	if (resolved.is_empty() || !FileAccess::exists(resolved)) {
		if (r_error) *r_error = ERR_FILE_NOT_FOUND;
		return false;
	}
	r_summary.format = _extract_lower_ext(resolved).to_upper();
	Node3D* inst = instantiate_scene(resolved, r_error);
	if (!inst) {
		return false;
	}
	HashSet<const Mesh*> seen_meshes;
	HashSet<const Material*> seen_mats;
	HashSet<const Texture2D*> seen_texs;
	bool has_bounds = false;
	_accumulate_node_summary(inst, Transform3D(), r_summary,
		seen_meshes, seen_mats, seen_texs, has_bounds);
	memdelete(inst);
	return true;
}

void register_format_loader()
{
	if (s_model3d_format_loader.is_valid()) {
		return;
	}
	s_model3d_format_loader = Ref<ResourceFormatLoader>(memnew(ResourceFormatLoader(
		&_model3d_res_load, k_model3d_exts, &_model3d_handles_type, &_model3d_get_resource_type)));
	ResourceLoader::add_resource_format_loader(s_model3d_format_loader);
}

void clear_cache()
{
	MutexLock lock(s_model3d_mesh_cache_mutex);
	s_model3d_mesh_cache.clear();
}

void unregister_format_loader()
{
	clear_cache();
	if (s_model3d_format_loader.is_valid()) {
		ResourceLoader::remove_resource_format_loader(s_model3d_format_loader);
		s_model3d_format_loader.unref();
	}
}

} // namespace ModelImporter3D

#endif // !defined(_3D_DISABLED)

