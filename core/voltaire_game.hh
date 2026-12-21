/**************************************************************************/
/*  voltaire_game.hh                                                      */
/**************************************************************************/
/*                         This file is part of:                          */
/*                            VOLTAIRE ENGINE                             */
/*                https://github.com/BendyLand/Voltaire                   */
/**************************************************************************/

#ifndef VOLTAIRE_GAME_H
#define VOLTAIRE_GAME_H

// Enables slim game-module compilation: excludes internal rendering/physics/OS
// backend drivers that are already compiled into the Voltaire host executable.
#ifndef VOLTAIRE_GAME_MODULE
#define VOLTAIRE_GAME_MODULE 1
#endif

// Always expose the pure C99 Gameplay ABI & Primitive Toolkit
// (usable from C, C++, Odin, Zig, Rust, Nim, C3).
#include "core/voltaire_c.h"

#ifdef __cplusplus

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "core/primitives.hh"
#include "core/typedefs.hh"
#include "core/os/memory.hh"
#include "core/os/time.hh"
#include "core/os/os.hh"
#include "core/io/file_access.hh"
#include "core/math/vector2.hh"
#include "core/string/ustring.hh"
#include "servers/display/display_server.hh"
#include "scene/main/scene_tree.hh"

#define VOLTAIRE_GAME_EXPORT VLTR_GAME_EXPORT

extern "C" {
VOLTAIRE_GAME_EXPORT void voltaire_game_init(Window* p_root);
VOLTAIRE_GAME_EXPORT void voltaire_game_process(double p_delta);
VOLTAIRE_GAME_EXPORT void voltaire_game_physics_process(double p_delta);
VOLTAIRE_GAME_EXPORT void voltaire_game_shutdown();
}

// Inline C++ SceneTree primitive builders for single-header game modules.
namespace vltr
{

inline Ref<StandardMaterial3D> make_material_3d(const Color& p_albedo,
	float p_roughness = 0.48f, float p_metallic = 0.12f,
	const Color& p_emission = Color(0.0f, 0.0f, 0.0f, 1.0f), float p_emission_energy = 1.0f)
{
	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	mat->set_albedo(p_albedo);
	mat->set_roughness(CLAMP(p_roughness, 0.0f, 1.0f));
	mat->set_metallic(CLAMP(p_metallic, 0.0f, 1.0f));
	if (p_albedo.a < 0.999f) {
		mat->set_transparency(StandardMaterial3D::TRANSPARENCY_ALPHA);
	}
	if (p_emission.r > 0.0f || p_emission.g > 0.0f || p_emission.b > 0.0f) {
		mat->set_feature(StandardMaterial3D::FEATURE_EMISSION, true);
		mat->set_emission(p_emission);
		mat->set_emission_energy_multiplier(p_emission_energy);
	}
	return mat;
}

inline MeshInstance3D* attach_mesh_3d(Node* p_parent, const char* p_name,
	const Ref<Mesh>& p_mesh, const Ref<StandardMaterial3D>& p_mat,
	const Vector3& p_pos = Vector3())
{
	MeshInstance3D* mi = memnew(MeshInstance3D);
	if (p_name && p_name[0] != '\0') {
		mi->set_name(p_name);
	}
	mi->set_position(p_pos);
	mi->set_mesh(p_mesh);
	if (p_mat.is_valid()) {
		mi->set_material_override(p_mat);
	}
	if (p_parent) {
		p_parent->add_child(mi);
	}
	return mi;
}

inline MeshInstance3D* spawn_box_3d(Node* p_parent, const char* p_name, const Vector3& p_size,
	const Ref<StandardMaterial3D>& p_mat, const Vector3& p_pos = Vector3())
{
	Ref<PrimitiveMesh> m = memnew(PrimitiveMesh(PrimitiveMesh::MESH_BOX));
	m->set_size(p_size);
	return attach_mesh_3d(p_parent, p_name, m, p_mat, p_pos);
}

inline MeshInstance3D* spawn_sphere_3d(Node* p_parent, const char* p_name, float p_radius,
	const Ref<StandardMaterial3D>& p_mat, const Vector3& p_pos = Vector3())
{
	Ref<PrimitiveMesh> m = memnew(PrimitiveMesh(PrimitiveMesh::MESH_SPHERE));
	float r = MAX(0.005f, p_radius);
	m->set_radius(r);
	m->set_height(r * 2.0f);
	return attach_mesh_3d(p_parent, p_name, m, p_mat, p_pos);
}

inline MeshInstance3D* spawn_capsule_3d(Node* p_parent, const char* p_name,
	float p_radius, float p_height, const Ref<StandardMaterial3D>& p_mat,
	const Vector3& p_pos = Vector3())
{
	Ref<PrimitiveMesh> m = memnew(PrimitiveMesh(PrimitiveMesh::MESH_CAPSULE));
	float r = MAX(0.005f, p_radius);
	m->set_radius(r);
	m->set_height(MAX(r * 2.0f, p_height));
	return attach_mesh_3d(p_parent, p_name, m, p_mat, p_pos);
}

inline MeshInstance3D* spawn_cylinder_3d(Node* p_parent, const char* p_name,
	float p_top_radius, float p_bottom_radius, float p_height,
	const Ref<StandardMaterial3D>& p_mat, const Vector3& p_pos = Vector3(), int p_segments = 24)
{
	Ref<PrimitiveMesh> m = memnew(PrimitiveMesh(PrimitiveMesh::MESH_CYLINDER));
	m->set_top_radius(MAX(0.0f, p_top_radius));
	m->set_bottom_radius(MAX(0.0f, p_bottom_radius));
	m->set_height(MAX(0.005f, p_height));
	m->set_radial_segments(CLAMP(p_segments, 3, 128));
	return attach_mesh_3d(p_parent, p_name, m, p_mat, p_pos);
}

inline MeshInstance3D* spawn_cone_3d(Node* p_parent, const char* p_name,
	float p_radius, float p_height, const Ref<StandardMaterial3D>& p_mat,
	const Vector3& p_pos = Vector3(), int p_segments = 24)
{
	return spawn_cylinder_3d(p_parent, p_name, 0.0f, p_radius, p_height, p_mat, p_pos, p_segments);
}

inline MeshInstance3D* spawn_prism_3d(Node* p_parent, const char* p_name,
	const Vector3& p_size, const Ref<StandardMaterial3D>& p_mat,
	const Vector3& p_pos = Vector3(), float p_left_to_right = 0.5f)
{
	Ref<PrimitiveMesh> m = memnew(PrimitiveMesh(PrimitiveMesh::MESH_PRISM));
	m->set_left_to_right(CLAMP(p_left_to_right, 0.0f, 1.0f));
	m->set_size(p_size);
	return attach_mesh_3d(p_parent, p_name, m, p_mat, p_pos);
}

inline MeshInstance3D* spawn_torus_3d(Node* p_parent, const char* p_name,
	float p_inner_radius, float p_outer_radius, const Ref<StandardMaterial3D>& p_mat,
	const Vector3& p_pos = Vector3(), int p_rings = 32, int p_ring_segments = 16)
{
	Ref<PrimitiveMesh> m = memnew(PrimitiveMesh(PrimitiveMesh::MESH_TORUS));
	float inner = MAX(0.005f, MIN(p_inner_radius, p_outer_radius - 0.005f));
	float outer = MAX(inner + 0.005f, p_outer_radius);
	m->set_inner_radius(inner);
	m->set_outer_radius(outer);
	m->set_rings(CLAMP(p_rings, 3, 128));
	m->set_ring_segments(CLAMP(p_ring_segments, 3, 64));
	return attach_mesh_3d(p_parent, p_name, m, p_mat, p_pos);
}

inline MeshInstance3D* spawn_plane_3d(Node* p_parent, const char* p_name,
	const Size2& p_size, const Ref<StandardMaterial3D>& p_mat,
	const Vector3& p_pos = Vector3(), int p_subdiv_w = 0, int p_subdiv_d = 0)
{
	Ref<PrimitiveMesh> m = memnew(PrimitiveMesh(PrimitiveMesh::MESH_PLANE));
	m->set_plane_size(p_size);
	m->set_subdivide_width(MAX(0, p_subdiv_w));
	m->set_subdivide_depth(MAX(0, p_subdiv_d));
	return attach_mesh_3d(p_parent, p_name, m, p_mat, p_pos);
}

inline Light3D* spawn_spot_light_3d(Node* p_parent, const char* p_name,
	const Vector3& p_pos, const Vector3& p_target, const Color& p_color,
	float p_energy = 2.0f, float p_range = 18.0f, float p_spot_angle_deg = 38.0f,
	bool p_shadows = false)
{
	Light3D* spot = memnew(Light3D(RSE::LIGHT_SPOT));
	if (p_name && p_name[0] != '\0') {
		spot->set_name(p_name);
	}
	spot->set_color(p_color);
	spot->set_param(Light3D::PARAM_ENERGY, p_energy);
	spot->set_param(Light3D::PARAM_RANGE, MAX(0.1f, p_range));
	spot->set_param(Light3D::PARAM_SPOT_ANGLE, CLAMP(p_spot_angle_deg, 1.0f, 89.0f));
	spot->set_shadow(p_shadows);
	if (!p_pos.is_equal_approx(p_target)) {
		spot->look_at_from_position(p_pos, p_target);
	} else {
		spot->set_position(p_pos);
	}
	if (p_parent) {
		p_parent->add_child(spot);
	}
	return spot;
}

// One-line Color convenience overloads matching the in-editor Add Primitive snippets
inline MeshInstance3D* spawn_box_3d(Node* p_parent, const char* p_name,
	const Vector3& p_pos, const Vector3& p_size, const Color& p_albedo)
{
	return spawn_box_3d(p_parent, p_name, p_size, make_material_3d(p_albedo), p_pos);
}

inline MeshInstance3D* spawn_sphere_3d(Node* p_parent, const char* p_name,
	const Vector3& p_pos, float p_radius, const Color& p_albedo)
{
	return spawn_sphere_3d(p_parent, p_name, p_radius, make_material_3d(p_albedo), p_pos);
}

inline MeshInstance3D* spawn_capsule_3d(Node* p_parent, const char* p_name,
	const Vector3& p_pos, float p_radius, float p_height, const Color& p_albedo)
{
	return spawn_capsule_3d(p_parent, p_name, p_radius, p_height, make_material_3d(p_albedo), p_pos);
}

inline MeshInstance3D* spawn_cylinder_3d(Node* p_parent, const char* p_name,
	const Vector3& p_pos, float p_top_r, float p_bot_r, float p_height, const Color& p_albedo, int p_segments = 24)
{
	return spawn_cylinder_3d(p_parent, p_name, p_top_r, p_bot_r, p_height, make_material_3d(p_albedo), p_pos, p_segments);
}

inline MeshInstance3D* spawn_cone_3d(Node* p_parent, const char* p_name,
	const Vector3& p_pos, float p_radius, float p_height, const Color& p_albedo, int p_segments = 24)
{
	return spawn_cone_3d(p_parent, p_name, p_radius, p_height, make_material_3d(p_albedo), p_pos, p_segments);
}

inline MeshInstance3D* spawn_prism_3d(Node* p_parent, const char* p_name,
	const Vector3& p_pos, const Vector3& p_size, float p_left_to_right, const Color& p_albedo)
{
	return spawn_prism_3d(p_parent, p_name, p_size, make_material_3d(p_albedo), p_pos, p_left_to_right);
}

inline MeshInstance3D* spawn_torus_3d(Node* p_parent, const char* p_name,
	const Vector3& p_pos, float p_inner_r, float p_outer_r, const Color& p_albedo)
{
	return spawn_torus_3d(p_parent, p_name, p_inner_r, p_outer_r, make_material_3d(p_albedo), p_pos);
}

inline MeshInstance3D* spawn_plane_3d(Node* p_parent, const char* p_name,
	const Vector3& p_pos, const Size2& p_size, const Color& p_albedo)
{
	return spawn_plane_3d(p_parent, p_name, p_size, make_material_3d(p_albedo), p_pos);
}

} // namespace vltr

#endif // __cplusplus

#endif // VOLTAIRE_GAME_H
