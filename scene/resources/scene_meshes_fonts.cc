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

void Skin::set_bind_name(int p_index, const String& p_name) {}

#endif // !defined(_3D_DISABLED)

