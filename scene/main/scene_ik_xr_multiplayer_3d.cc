/**************************************************************************/
/*  scene_ik_xr_multiplayer_3d.cc                                         */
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

#ifndef _3D_DISABLED
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#if !defined(DISABLE_DEPRECATED) && !defined(PHYSICS_3D_DISABLED)
#include "servers/display/display_server.hh"
#endif // _DISABLE_DEPRECATED && PHYSICS_3D_DISABLED
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// IKModifier3D
// ---------------------------------------------------------------------------

class Curve3D;

struct IKChainSetting {
	using BoneJoint = SkeletonModifier3DEnums::BoneJoint;
	using BoneDirection = SkeletonModifier3DEnums::BoneDirection;
	using SecondaryDirection = SkeletonModifier3DEnums::SecondaryDirection;
	using RotationAxis = SkeletonModifier3DEnums::RotationAxis;
	using JointSetting = SkeletonModifier3DEnums::JointSetting;
	using IKModifier3DSolverInfo = SkeletonModifier3DEnums::IKModifier3DSolverInfo;

	static constexpr BoneDirection BONE_DIRECTION_FROM_PARENT = SkeletonModifier3DEnums::BONE_DIRECTION_FROM_PARENT;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_NONE = SkeletonModifier3DEnums::SECONDARY_DIRECTION_NONE;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_PLUS_X = SkeletonModifier3DEnums::SECONDARY_DIRECTION_PLUS_X;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_MINUS_X = SkeletonModifier3DEnums::SECONDARY_DIRECTION_MINUS_X;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_PLUS_Y = SkeletonModifier3DEnums::SECONDARY_DIRECTION_PLUS_Y;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_MINUS_Y = SkeletonModifier3DEnums::SECONDARY_DIRECTION_MINUS_Y;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_PLUS_Z = SkeletonModifier3DEnums::SECONDARY_DIRECTION_PLUS_Z;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_MINUS_Z = SkeletonModifier3DEnums::SECONDARY_DIRECTION_MINUS_Z;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_CUSTOM = SkeletonModifier3DEnums::SECONDARY_DIRECTION_CUSTOM;
	static constexpr RotationAxis ROTATION_AXIS_ALL = SkeletonModifier3DEnums::ROTATION_AXIS_ALL;

	static Quaternion get_swing(const Quaternion &p_rot, const Vector3 &p_axis) { return SkeletonModifier3D::get_swing(p_rot, p_axis); }
	static Quaternion get_from_to_rotation_by_axis(const Vector3 &p_from, const Vector3 &p_to, const Vector3 &p_axis) { return SkeletonModifier3D::get_from_to_rotation_by_axis(p_from, p_to, p_axis); }
	static Vector3 snap_vector_to_plane(const Vector3 &p_normal, const Vector3 &p_vec) { return SkeletonModifier3D::snap_vector_to_plane(p_normal, p_vec); }
	static Vector3 get_projected_normal(const Vector3 &p_a, const Vector3 &p_b, const Vector3 &p_point) { return SkeletonModifier3D::get_projected_normal(p_a, p_b, p_point); }

	bool simulation_dirty = true;
	bool joints_dirty = false;
	bool simulated = false;

#ifdef TOOLS_ENABLED
	Transform3D root_global_rest;
#endif // TOOLS_ENABLED

	BoneJoint root_bone = {String(), -1};
	BoneJoint middle_bone = {String(), -1};
	BoneJoint end_bone = {String(), -1};

	bool use_virtual_end = false;
	bool extend_end_bone = false;
	BoneDirection end_bone_direction = BONE_DIRECTION_FROM_PARENT;
	float end_bone_length = 0.0f;

	NodePath target_node;
	NodePath pole_node;
	SecondaryDirection pole_direction = SECONDARY_DIRECTION_NONE;
	Vector3 pole_direction_vector;

	NodePath path_3d;
	bool tilt_enabled = true;
	int tilt_fade_in = 1;
	int tilt_fade_out = 1;
	LocalVector<double> chain_length_accum;
	LocalVector<double> twists;

	LocalVector<BoneJoint> joints;
	LocalVector<JointSetting> joint_settings;
	LocalVector<IKModifier3DSolverInfo *> solver_info_list;
	LocalVector<Vector3> chain;

	IKModifier3DSolverInfo *root_joint_solver_info = nullptr;
	IKModifier3DSolverInfo *mid_joint_solver_info = nullptr;
	Vector3 root_pos;
	Vector3 mid_pos;
	Vector3 end_pos;
	double cached_length_sq = 0.0;

	bool is_two_bone_valid() const { return root_joint_solver_info && mid_joint_solver_info; }
	bool is_two_bone_end_valid() const {
		return (!use_virtual_end && end_bone.second != -1) || (use_virtual_end && !Math::is_zero_approx(end_bone_length));
	}
	int get_two_bone_end_bone() const { return use_virtual_end ? middle_bone.second : end_bone.second; }
	Vector3 get_pole_direction_vector() const;

	void clear_solver_info();

	void update_chain_coordinate(Skeleton3D *p_skeleton, int p_index, const Vector3 &p_position);
	void update_chain_coordinate_bw(Skeleton3D *p_skeleton, int p_index, const Vector3 &p_position);
	void update_chain_coordinate_fw(Skeleton3D *p_skeleton, int p_index, const Vector3 &p_position);
	void cache_current_vector(Skeleton3D *p_skeleton, int p_index);
	void cache_current_vectors(Skeleton3D *p_skeleton);
	void init_current_joint_rotations(Skeleton3D *p_skeleton);

	void cache_iterate_joint_rotations(Skeleton3D *p_skeleton, double p_angular_delta_limit = Math::PI);
	void init_iterate_joints(Skeleton3D *p_skeleton, bool p_mutable_bone_axes);

	int32_t find_nearest_point(const Vector3 &p_origin, double p_length_sq, const PackedVector3Array &p_points, bool p_is_path_closed, uint32_t p_first, double *r_ret) const;
	void cache_spline_joint_rotations(Skeleton3D *p_skeleton, bool p_use_tilt = false);

	void cache_two_bone_vectors(Skeleton3D *p_skeleton);
	void init_two_bone_joint_rotations(Skeleton3D *p_skeleton);
	void cache_two_bone_joint_rotations(Skeleton3D *p_skeleton, const Vector3 &p_pole_destination);

	~IKChainSetting() { clear_solver_info(); }
};

struct IKModifier3DState {
#ifdef TOOLS_ENABLED
	bool saving = false;
	bool gizmo_dirty = false;
#endif // TOOLS_ENABLED
	SkeletonModifier3DEnums::SolverType solver_type = SkeletonModifier3DEnums::SOLVER_FABRIK;
	bool mutable_bone_axes = true;
	Transform3D cached_space;
	bool joints_dirty = false;
	int max_iterations = 4;
	double min_distance = 0.001;
	double min_distance_squared = 0.001 * 0.001;
	double angular_delta_limit = Math::deg_to_rad(2.0);
	bool deterministic = false;
	LocalVector<IKChainSetting *> settings;
};

#include "servers/display/display_server.hh"

// JointSetting.
Vector3 SkeletonModifier3D::_js_get_rotation_axis_vector(const JointSetting &p_js) {
	switch (p_js.first) {
		case ROTATION_AXIS_X:
			return Vector3(1, 0, 0);
		case ROTATION_AXIS_Y:
			return Vector3(0, 1, 0);
		case ROTATION_AXIS_Z:
			return Vector3(0, 0, 1);
		case ROTATION_AXIS_ALL:
			return Vector3(0, 0, 0);
		case ROTATION_AXIS_CUSTOM:
			return p_js.second;
	}
	return Vector3(0, 0, 0);
}

Vector3 SkeletonModifier3D::_js_get_projected_rotation(const JointSetting &p_js, const Quaternion &p_offset, const Vector3 &p_vector) {
	ERR_FAIL_COND_V(p_js.first == ROTATION_AXIS_ALL, p_vector);
	const double ALMOST_ONE = 1.0 - CMP_EPSILON;
	Vector3 axis = _js_get_rotation_axis_vector(p_js).normalized();
	Vector3 local_vector = p_offset.xform_inv(p_vector);
	double length = local_vector.length();
	Vector3 projected = snap_vector_to_plane(axis, local_vector.normalized());
	if (!Math::is_zero_approx(length)) {
		projected = projected.normalized() * length;
	}
	if (Math::abs(local_vector.normalized().dot(axis)) > ALMOST_ONE) {
		return p_vector;
	}
	return p_offset.xform(projected);
}

// ChainSetting.
Vector3 IKChainSetting::get_pole_direction_vector() const {
	switch (pole_direction) {
		case SECONDARY_DIRECTION_NONE:
			return Vector3(0, 0, 0);
		case SECONDARY_DIRECTION_PLUS_X:
			return Vector3(1, 0, 0);
		case SECONDARY_DIRECTION_MINUS_X:
			return Vector3(-1, 0, 0);
		case SECONDARY_DIRECTION_PLUS_Y:
			return Vector3(0, 1, 0);
		case SECONDARY_DIRECTION_MINUS_Y:
			return Vector3(0, -1, 0);
		case SECONDARY_DIRECTION_PLUS_Z:
			return Vector3(0, 0, 1);
		case SECONDARY_DIRECTION_MINUS_Z:
			return Vector3(0, 0, -1);
		case SECONDARY_DIRECTION_CUSTOM:
			return pole_direction_vector;
	}
	return Vector3(0, 0, 0);
}

void IKChainSetting::clear_solver_info() {
	for (uint32_t i = 0; i < solver_info_list.size(); i++) {
		if (solver_info_list[i]) {
			memdelete(solver_info_list[i]);
			solver_info_list[i] = nullptr;
		}
	}
	solver_info_list.clear();
	if (root_joint_solver_info) {
		memdelete(root_joint_solver_info);
		root_joint_solver_info = nullptr;
	}
	if (mid_joint_solver_info) {
		memdelete(mid_joint_solver_info);
		mid_joint_solver_info = nullptr;
	}
}

void IKChainSetting::update_chain_coordinate(Skeleton3D *p_skeleton, int p_index, const Vector3 &p_position) {
	if (Math::is_zero_approx(chain[p_index].distance_to(p_position))) {
		return;
	}
	chain[p_index] = p_position;
	cache_current_vector(p_skeleton, p_index);
}

void IKChainSetting::update_chain_coordinate_bw(Skeleton3D *p_skeleton, int p_index, const Vector3 &p_position) {
	if (Math::is_zero_approx(chain[p_index].distance_to(p_position))) {
		return;
	}
	Vector3 result = p_position;
	int HEAD = p_index - 1;
	int TAIL = p_index;
	if (HEAD >= 0 && HEAD < (int)solver_info_list.size()) {
		IKModifier3DSolverInfo *solver_info = solver_info_list[HEAD];
		if (solver_info) {
			Vector3 old_head_to_tail = tuple_get<4>(*(solver_info));
			Vector3 new_head_to_tail = (result - chain[HEAD]).normalized();
			if (Math::is_equal_approx((double)old_head_to_tail.dot(new_head_to_tail), -1.0)) {
				chain[TAIL] = chain[HEAD] + old_head_to_tail * tuple_get<6>(*(solver_info));
				return;
			}
		}
	}
	chain[p_index] = result;
	cache_current_vector(p_skeleton, p_index);
}

void IKChainSetting::update_chain_coordinate_fw(Skeleton3D *p_skeleton, int p_index, const Vector3 &p_position) {
	if (Math::is_zero_approx(chain[p_index].distance_to(p_position))) {
		return;
	}
	Vector3 result = p_position;
	int HEAD = p_index;
	int TAIL = p_index + 1;
	if (TAIL >= 0 && TAIL < (int)solver_info_list.size()) {
		IKModifier3DSolverInfo *solver_info = solver_info_list[HEAD];
		if (solver_info) {
			Vector3 old_head_to_tail = tuple_get<4>(*(solver_info));
			Vector3 new_head_to_tail = (chain[TAIL] - result).normalized();
			if (Math::is_equal_approx((double)old_head_to_tail.dot(new_head_to_tail), -1.0)) {
				chain[HEAD] = chain[TAIL] - old_head_to_tail * tuple_get<6>(*(solver_info));
				return;
			}
		}
	}
	chain[p_index] = result;
	cache_current_vector(p_skeleton, p_index);
}

void IKChainSetting::cache_current_vector(Skeleton3D *p_skeleton, int p_index) {
	int cur_head = p_index - 1;
	int cur_tail = p_index;
	if (cur_head >= 0 && cur_head < (int)solver_info_list.size()) {
		IKModifier3DSolverInfo *solver_info = solver_info_list[cur_head];
		if (solver_info) {
			tuple_get<4>(*(solver_info)) = (chain[cur_tail] - chain[cur_head]).normalized();
		}
	}
	cur_head = p_index;
	cur_tail = p_index + 1;
	if (cur_tail < (int)chain.size() && cur_head < (int)solver_info_list.size()) {
		IKModifier3DSolverInfo *solver_info = solver_info_list[cur_head];
		if (solver_info) {
			tuple_get<4>(*(solver_info)) = (chain[cur_tail] - chain[cur_head]).normalized();
		}
	}
}

void IKChainSetting::cache_current_vectors(Skeleton3D *p_skeleton) {
	for (uint32_t i = 0; i < joints.size(); i++) {
		int HEAD = i;
		int TAIL = i + 1;
		if (HEAD >= (int)solver_info_list.size() || TAIL >= (int)chain.size()) {
			break;
		}
		IKModifier3DSolverInfo *solver_info = solver_info_list[HEAD];
		if (!solver_info) {
			continue;
		}
		tuple_get<4>(*(solver_info)) = (chain[TAIL] - chain[HEAD]).normalized();
	}
}

void IKChainSetting::init_current_joint_rotations(Skeleton3D *p_skeleton) {
	if (root_bone.second < 0) {
		return;
	}
	Quaternion parent_gpose;
	int parent = p_skeleton->get_bone_parent(root_bone.second);
	if (parent >= 0) {
		parent_gpose = p_skeleton->get_bone_global_pose(parent).basis.get_rotation_quaternion();
	}
	for (uint32_t i = 0; i < joints.size(); i++) {
		IKModifier3DSolverInfo *solver_info = solver_info_list[i];
		if (!solver_info) {
			continue;
		}
		tuple_get<1>(*(solver_info)) = p_skeleton->get_bone_pose(joints[i].second).basis.get_rotation_quaternion();
		tuple_get<3>(*(solver_info)) = parent_gpose * tuple_get<1>(*(solver_info));
		tuple_get<3>(*(solver_info)).normalize();
		tuple_get<0>(*(solver_info)) = tuple_get<1>(*(solver_info));
		tuple_get<2>(*(solver_info)) = tuple_get<3>(*(solver_info));
		parent_gpose = tuple_get<2>(*(solver_info));
	}
	cache_current_vectors(p_skeleton);
}

void IKChainSetting::cache_iterate_joint_rotations(Skeleton3D *p_skeleton, double p_angular_delta_limit) {
	Transform3D parent_gpose_tr;
	int parent = p_skeleton->get_bone_parent(root_bone.second);
	if (parent >= 0) {
		parent_gpose_tr = p_skeleton->get_bone_global_pose(parent);
	}
	Quaternion parent_gpose = parent_gpose_tr.basis.get_rotation_quaternion();

	for (uint32_t i = 0; i < joints.size(); i++) {
		int HEAD = i;
		IKModifier3DSolverInfo *solver_info = solver_info_list[HEAD];
		if (!solver_info) {
			continue;
		}
		tuple_get<1>(*(solver_info)) = p_skeleton->get_bone_pose(joints[HEAD].second).basis.get_rotation_quaternion();
		tuple_get<3>(*(solver_info)) = parent_gpose * tuple_get<1>(*(solver_info));
		tuple_get<3>(*(solver_info)).normalize();
		Vector3 from = tuple_get<5>(*(solver_info));
		Vector3 to = tuple_get<3>(*(solver_info)).xform_inv(tuple_get<4>(*(solver_info))).normalized();
		Quaternion prev = tuple_get<0>(*(solver_info));
		if (joint_settings[HEAD].first == ROTATION_AXIS_ALL) {
			tuple_get<0>(*(solver_info)) = tuple_get<1>(*(solver_info)) * get_swing(Quaternion(from, to), from);
		} else {
			tuple_get<0>(*(solver_info)) = tuple_get<1>(*(solver_info)) * get_from_to_rotation_by_axis(from, to, SkeletonModifier3D::_js_get_rotation_axis_vector(joint_settings[HEAD]).normalized());
		}
		double diff = prev.angle_to(tuple_get<0>(*(solver_info)));
		if (!Math::is_zero_approx(diff)) {
			tuple_get<0>(*(solver_info)) = prev.slerp(tuple_get<0>(*(solver_info)), MIN(1.0, p_angular_delta_limit / diff));
		}
		tuple_get<2>(*(solver_info)) = parent_gpose * tuple_get<0>(*(solver_info));
		tuple_get<2>(*(solver_info)).normalize();
		parent_gpose = tuple_get<2>(*(solver_info));
	}

	if (chain.is_empty()) {
		return;
	}
	chain[0] = p_skeleton->get_bone_global_pose(root_bone.second).origin;
	for (uint32_t i = 0; i < solver_info_list.size(); i++) {
		int HEAD = i;
		int TAIL = i + 1;
		IKModifier3DSolverInfo *solver_info = solver_info_list[HEAD];
		if (!solver_info || TAIL >= (int)chain.size()) {
			continue;
		}
		chain[TAIL] = chain[HEAD] + tuple_get<2>(*(solver_info)).xform(tuple_get<5>(*(solver_info))) * tuple_get<6>(*(solver_info));
	}
	cache_current_vectors(p_skeleton);
}

void IKChainSetting::init_iterate_joints(Skeleton3D *p_skeleton, bool p_mutable_bone_axes) {
	chain.clear();
	bool extends_end = extend_end_bone && end_bone_length > 0;
	for (uint32_t i = 0; i < joints.size(); i++) {
		chain.push_back(p_skeleton->get_bone_global_pose(joints[i].second).origin);
		bool last = i == joints.size() - 1;
		if (last && extends_end) {
			Vector3 axis = SkeletonModifier3D::get_bone_axis(p_skeleton, end_bone.second, end_bone_direction, p_mutable_bone_axes);
			if (axis.is_zero_approx()) {
				continue;
			}
			if (!solver_info_list[i]) {
				solver_info_list[i] = memnew(IKModifier3DSolverInfo);
			}
			tuple_get<5>(*(solver_info_list[i])) = snap_vector_to_plane(SkeletonModifier3D::_js_get_rotation_axis_vector(joint_settings[i]), axis.normalized());
			tuple_get<6>(*(solver_info_list[i])) = end_bone_length;
			chain.push_back(p_skeleton->get_bone_global_pose(joints[i].second).xform(axis * end_bone_length));
		} else if (!last) {
			Vector3 axis = p_skeleton->get_bone_rest(joints[i + 1].second).origin;
			if (axis.is_zero_approx()) {
				continue;
			}
			if (!solver_info_list[i]) {
				solver_info_list[i] = memnew(IKModifier3DSolverInfo);
			}
			tuple_get<5>(*(solver_info_list[i])) = snap_vector_to_plane(SkeletonModifier3D::_js_get_rotation_axis_vector(joint_settings[i]), axis.normalized());
			tuple_get<6>(*(solver_info_list[i])) = axis.length();
		}
	}
	init_current_joint_rotations(p_skeleton);
}

int32_t IKChainSetting::find_nearest_point(const Vector3 &p_origin, double p_length_sq, const PackedVector3Array &p_points, bool p_is_path_closed, uint32_t p_first, double *r_ret) const {
	ERR_FAIL_COND_V(p_first >= p_points.size(), p_points.size() - 1);
	uint32_t i = p_first;
	if (p_is_path_closed) {
		while (true) {
			if (p_origin.distance_squared_to(p_points[i]) >= p_length_sq) {
				break;
			}
			i++;
			i = Math::posmod(i, p_points.size());
			if (i == p_first) {
				i = p_points.size();
				break;
			}
		}
	} else {
		while (i < p_points.size()) {
			if (p_origin.distance_squared_to(p_points[i]) >= p_length_sq) {
				break;
			}
			i++;
		}
	}
	if (i == 0) {
		*r_ret = 0.0;
		return p_first;
	} else if (i >= p_points.size()) {
		*r_ret = 1.0;
		return i;
	}
	*r_ret = Math::inverse_lerp((double)p_origin.distance_squared_to(p_points[i - 1]), (double)p_origin.distance_squared_to(p_points[i]), p_length_sq);
	return i - 1;
}

void IKChainSetting::cache_spline_joint_rotations(Skeleton3D *p_skeleton, bool p_use_tilt) {
	Transform3D parent_gpose_tr;
	int parent = p_skeleton->get_bone_parent(root_bone.second);
	if (parent >= 0) {
		parent_gpose_tr = p_skeleton->get_bone_global_pose(parent);
	}
	Quaternion parent_gpose = parent_gpose_tr.basis.get_rotation_quaternion();

	if (p_use_tilt) {
		double parent_twist = 0.0;
		for (uint32_t i = 0; i < joints.size(); i++) {
			int HEAD = i;
			IKModifier3DSolverInfo *solver_info = solver_info_list[HEAD];
			if (!solver_info) {
				continue;
			}
			tuple_get<1>(*(solver_info)) = p_skeleton->get_bone_pose(joints[HEAD].second).basis.get_rotation_quaternion();
			tuple_get<3>(*(solver_info)) = parent_gpose * tuple_get<1>(*(solver_info));
			tuple_get<3>(*(solver_info)).normalize();
			Vector3 from = tuple_get<5>(*(solver_info));
			Vector3 to = tuple_get<3>(*(solver_info)).xform_inv(tuple_get<4>(*(solver_info))).normalized();

			Basis b = get_swing(Quaternion(from, to), from);
			b.rotate_local(from, twists[HEAD] - parent_twist);
			parent_twist = twists[HEAD];
			tuple_get<0>(*(solver_info)) = tuple_get<1>(*(solver_info)) * b.get_rotation_quaternion();

			tuple_get<2>(*(solver_info)) = parent_gpose * tuple_get<0>(*(solver_info));
			tuple_get<2>(*(solver_info)).normalize();
			parent_gpose = tuple_get<2>(*(solver_info));
		}
	} else {
		for (uint32_t i = 0; i < joints.size(); i++) {
			int HEAD = i;
			IKModifier3DSolverInfo *solver_info = solver_info_list[HEAD];
			if (!solver_info) {
				continue;
			}
			tuple_get<1>(*(solver_info)) = p_skeleton->get_bone_pose(joints[HEAD].second).basis.get_rotation_quaternion();
			tuple_get<3>(*(solver_info)) = parent_gpose * tuple_get<1>(*(solver_info));
			tuple_get<3>(*(solver_info)).normalize();
			Vector3 from = tuple_get<5>(*(solver_info));
			Vector3 to = tuple_get<3>(*(solver_info)).xform_inv(tuple_get<4>(*(solver_info))).normalized();

			tuple_get<0>(*(solver_info)) = tuple_get<1>(*(solver_info)) * get_swing(Quaternion(from, to), from);

			tuple_get<2>(*(solver_info)) = parent_gpose * tuple_get<0>(*(solver_info));
			tuple_get<2>(*(solver_info)).normalize();
			parent_gpose = tuple_get<2>(*(solver_info));
		}
	}
	cache_current_vectors(p_skeleton);
}

void IKChainSetting::cache_two_bone_vectors(Skeleton3D *p_skeleton) {
	if (!is_two_bone_valid()) {
		return;
	}
	tuple_get<4>(*(root_joint_solver_info)) = (mid_pos - root_pos).normalized();
	tuple_get<4>(*(mid_joint_solver_info)) = (end_pos - mid_pos).normalized();
}

void IKChainSetting::init_two_bone_joint_rotations(Skeleton3D *p_skeleton) {
	if (!is_two_bone_valid()) {
		return;
	}

	Quaternion parent_gpose;
	int parent = p_skeleton->get_bone_parent(root_bone.second);
	if (parent >= 0) {
		parent_gpose = p_skeleton->get_bone_global_pose(parent).basis.get_rotation_quaternion();
	}
	tuple_get<1>(*(root_joint_solver_info)) = p_skeleton->get_bone_pose(root_bone.second).basis.get_rotation_quaternion();
	tuple_get<3>(*(root_joint_solver_info)) = parent_gpose * tuple_get<1>(*(root_joint_solver_info));
	tuple_get<3>(*(root_joint_solver_info)).normalize();
	tuple_get<0>(*(root_joint_solver_info)) = tuple_get<1>(*(root_joint_solver_info));
	tuple_get<2>(*(root_joint_solver_info)) = tuple_get<3>(*(root_joint_solver_info));
	parent_gpose = tuple_get<2>(*(root_joint_solver_info));

	tuple_get<1>(*(mid_joint_solver_info)) = p_skeleton->get_bone_global_pose(root_bone.second).basis.get_rotation_quaternion().inverse() *
			p_skeleton->get_bone_global_pose(middle_bone.second).basis.get_rotation_quaternion();
	tuple_get<3>(*(mid_joint_solver_info)) = parent_gpose * tuple_get<1>(*(mid_joint_solver_info));
	tuple_get<3>(*(mid_joint_solver_info)).normalize();
	tuple_get<0>(*(mid_joint_solver_info)) = tuple_get<1>(*(mid_joint_solver_info));
	tuple_get<2>(*(mid_joint_solver_info)) = tuple_get<3>(*(mid_joint_solver_info));

	cache_two_bone_vectors(p_skeleton);
}

void IKChainSetting::cache_two_bone_joint_rotations(Skeleton3D *p_skeleton, const Vector3 &p_pole_destination) {
	if (!is_two_bone_valid()) {
		return;
	}

	Quaternion parent_gpose;
	int parent = p_skeleton->get_bone_parent(root_bone.second);
	if (parent >= 0) {
		parent_gpose = p_skeleton->get_bone_global_pose(parent).basis.get_rotation_quaternion();
	}

	tuple_get<1>(*(root_joint_solver_info)) = p_skeleton->get_bone_pose(root_bone.second).basis.get_rotation_quaternion();
	tuple_get<3>(*(root_joint_solver_info)) = parent_gpose * tuple_get<1>(*(root_joint_solver_info));
	tuple_get<3>(*(root_joint_solver_info)).normalize();

	Vector3 from = tuple_get<5>(*(root_joint_solver_info));
	Vector3 to = tuple_get<3>(*(root_joint_solver_info)).xform_inv(tuple_get<4>(*(root_joint_solver_info))).normalized();
	tuple_get<0>(*(root_joint_solver_info)) = tuple_get<1>(*(root_joint_solver_info)) * get_swing(Quaternion(from, to), from);

	tuple_get<2>(*(root_joint_solver_info)) = parent_gpose * tuple_get<0>(*(root_joint_solver_info));
	tuple_get<2>(*(root_joint_solver_info)).normalize();
	Quaternion root_gpose = tuple_get<2>(*(root_joint_solver_info));

	tuple_get<1>(*(mid_joint_solver_info)) = p_skeleton->get_bone_global_pose(root_bone.second).basis.get_rotation_quaternion().inverse() *
			p_skeleton->get_bone_global_pose(middle_bone.second).basis.get_rotation_quaternion();
	tuple_get<3>(*(mid_joint_solver_info)) = root_gpose * tuple_get<1>(*(mid_joint_solver_info));
	tuple_get<3>(*(mid_joint_solver_info)).normalize();

	from = tuple_get<5>(*(mid_joint_solver_info));
	to = tuple_get<3>(*(mid_joint_solver_info)).xform_inv(tuple_get<4>(*(mid_joint_solver_info))).normalized();
	tuple_get<0>(*(mid_joint_solver_info)) = tuple_get<1>(*(mid_joint_solver_info)) * get_swing(Quaternion(from, to), from);

	tuple_get<2>(*(mid_joint_solver_info)) = root_gpose * tuple_get<0>(*(mid_joint_solver_info));
	tuple_get<2>(*(mid_joint_solver_info)).normalize();

	bool is_pole_defined = pole_direction != SECONDARY_DIRECTION_NONE &&
			(pole_direction != SECONDARY_DIRECTION_CUSTOM || !pole_direction_vector.is_zero_approx());
	if (is_pole_defined) {
		Vector3 pole_dir = get_projected_normal(root_pos, end_pos, p_pole_destination);
		if (pole_dir.is_zero_approx()) {
			return;
		}
		Vector3 a = tuple_get<4>(*(mid_joint_solver_info)).normalized();
		Vector3 k = tuple_get<2>(*(mid_joint_solver_info)).xform(get_pole_direction_vector()).normalized();
		Vector3 n = pole_dir.cross((mid_pos - root_pos).normalized()).normalized();

		if (a.is_zero_approx() || k.is_zero_approx() || n.is_zero_approx() || Math::is_zero_approx(n.dot(k))) {
			return;
		}
		double c0 = n.dot(k - a * k.dot(a));
		double c1 = n.dot(a.cross(k));
		double c2 = n.dot(a) * k.dot(a);
		double r = Math::sqrt(c0 * c0 + c1 * c1);
		double cos_arg = CLAMP(-c2 / r, -1.0, 1.0);
		double phi = Math::atan2(c1, c0);
		double acosv = Math::acos(cos_arg);

		double t1 = phi + acosv;
		double t2 = phi - acosv;
		Quaternion q1(a, t1);
		Quaternion q2(a, t2);

		Vector3 pole_proj = snap_vector_to_plane(n, pole_dir).normalized();
		Vector3 k1p = snap_vector_to_plane(n, q1.xform(k)).normalized();
		Vector3 k2p = snap_vector_to_plane(n, q2.xform(k)).normalized();
		double s1 = pole_proj.is_zero_approx() ? Math::abs(t1) : k1p.dot(pole_proj);
		double s2 = pole_proj.is_zero_approx() ? Math::abs(t2) : k2p.dot(pole_proj);

		double t = s1 >= s2 ? t1 : t2;
		Quaternion root_roll_rot(tuple_get<5>(*(root_joint_solver_info)), t);
		Quaternion mid_roll_rot(tuple_get<5>(*(mid_joint_solver_info)), t);

		tuple_get<0>(*(root_joint_solver_info)) = tuple_get<0>(*(root_joint_solver_info)) * root_roll_rot;
		tuple_get<2>(*(root_joint_solver_info)) = parent_gpose * tuple_get<0>(*(root_joint_solver_info));
		tuple_get<2>(*(root_joint_solver_info)).normalize();
		root_gpose = tuple_get<2>(*(root_joint_solver_info));

		tuple_get<0>(*(mid_joint_solver_info)) = root_roll_rot.inverse() * tuple_get<0>(*(mid_joint_solver_info)) * mid_roll_rot;
		tuple_get<2>(*(mid_joint_solver_info)) = root_gpose * tuple_get<0>(*(mid_joint_solver_info));
		tuple_get<2>(*(mid_joint_solver_info)).normalize();
	}
}

// IKModifier3D (flattened into SkeletonModifier3D).
IKModifier3DState *SkeletonModifier3D::_ensure_ik_state() const {
	if (!ik_state) {
		ik_state = memnew(IKModifier3DState);
	}
	return ik_state;
}

void SkeletonModifier3D::_ik_cleanup() {
	if (!ik_state) {
		return;
	}
	_ik_clear_settings();
	memdelete(ik_state);
	ik_state = nullptr;
}

SkeletonModifier3D::SkeletonModifier3D(SolverType p_solver_type) {
	mod.kind = MODIFIER_IK;
	_ensure_ik_state()->solver_type = p_solver_type;
}

SkeletonModifier3D::SolverType SkeletonModifier3D::get_solver_type() const {
	return _ensure_ik_state()->solver_type;
}

bool SkeletonModifier3D::is_iterative_solver() const {
	SolverType st = _ensure_ik_state()->solver_type;
	return st == SOLVER_CCD || st == SOLVER_FABRIK || st == SOLVER_JACOBIAN;
}

void SkeletonModifier3D::set_solver_type(SolverType p_solver_type) {
	if (_ensure_ik_state()->solver_type == p_solver_type) {
		return;
	}
	_ensure_ik_state()->solver_type = p_solver_type;
	for (uint32_t i = 0; i < _ensure_ik_state()->settings.size(); i++) {
		_make_simulation_dirty(i);
	}
	update_configuration_warnings();
}

#ifdef TOOLS_ENABLED
void SkeletonModifier3D::_ik_make_gizmo_dirty() {
	_ensure_ik_state()->gizmo_dirty = true;
}

void SkeletonModifier3D::_update_mutable_info() {}
#endif // TOOLS_ENABLED

void SkeletonModifier3D::_ik_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
#ifdef TOOLS_ENABLED
			if (Engine::is_editor_hint()) {
				set_notify_local_transform(true);
			}
			_update_mutable_info();
			_ik_make_gizmo_dirty();
#endif // TOOLS_ENABLED
			_make_all_joints_dirty();
		} break;
#ifdef TOOLS_ENABLED
		case NOTIFICATION_LOCAL_TRANSFORM_CHANGED: {
			_ik_make_gizmo_dirty();
		} break;
#endif // TOOLS_ENABLED
	}
}

PackedStringArray SkeletonModifier3D::_ik_get_configuration_warnings() const {
	PackedStringArray warnings;
	if (_ensure_ik_state()->solver_type == SOLVER_SPLINE) {
		for (uint32_t i = 0; i < _ensure_ik_state()->settings.size(); i++) {
			if (_ensure_ik_state()->settings[i]->path_3d.is_empty()) {
				warnings.push_back(RTR("Detecting settings with no Path3D set! Spline IK must have a Path3D to work."));
				break;
			}
		}
	} else {
		for (uint32_t i = 0; i < _ensure_ik_state()->settings.size(); i++) {
			if (_ensure_ik_state()->settings[i]->target_node.is_empty()) {
				warnings.push_back(RTR("Detecting settings with no target set! IKModifier3D must have a target to work."));
				break;
			}
		}
		if (_ensure_ik_state()->solver_type == SOLVER_TWO_BONE) {
			for (uint32_t i = 0; i < _ensure_ik_state()->settings.size(); i++) {
				if (_ensure_ik_state()->settings[i]->pole_node.is_empty()) {
					warnings.push_back(RTR("Detecting settings with no pole target set! Two-Bone IK must have a pole target to work."));
					break;
				}
			}
		}
	}
	return warnings;
}

int SkeletonModifier3D::_ik_get_setting_count() const {
	return _ensure_ik_state()->settings.size();
}

void SkeletonModifier3D::_ik_set_setting_count(int p_count) {
	ERR_FAIL_COND(p_count < 0);
	int delta = p_count - (int)_ensure_ik_state()->settings.size();
	if (delta < 0) {
		for (int i = delta; i < 0; i++) {
			memdelete(_ensure_ik_state()->settings[_ensure_ik_state()->settings.size() + i]);
			_ensure_ik_state()->settings[_ensure_ik_state()->settings.size() + i] = nullptr;
		}
	}
	_ensure_ik_state()->settings.resize(p_count);
	if (delta > 0) {
		for (int i = 1; i <= delta; i++) {
			_ensure_ik_state()->settings[p_count - i] = memnew(ChainSetting);
		}
	}
}

void SkeletonModifier3D::_ik_clear_settings() {
	_ik_set_setting_count(0);
}

void SkeletonModifier3D::_ik_set_mutable_bone_axes(bool p_enabled) {
	_ensure_ik_state()->mutable_bone_axes = p_enabled;
	for (uint32_t i = 0; i < _ensure_ik_state()->settings.size(); i++) {
		_make_simulation_dirty(i);
	}
#ifdef TOOLS_ENABLED
	_update_mutable_info();
#endif // TOOLS_ENABLED
}

bool SkeletonModifier3D::_ik_are_bone_axes_mutable() const {
	return _ensure_ik_state()->mutable_bone_axes;
}

void SkeletonModifier3D::set_max_iterations(int p_max_iterations) {
	_ensure_ik_state()->max_iterations = p_max_iterations;
}

int SkeletonModifier3D::get_max_iterations() const {
	return _ensure_ik_state()->max_iterations;
}

void SkeletonModifier3D::set_min_distance(double p_min_distance) {
	_ensure_ik_state()->min_distance = p_min_distance;
	_ensure_ik_state()->min_distance_squared = _ensure_ik_state()->min_distance * _ensure_ik_state()->min_distance;
}

double SkeletonModifier3D::get_min_distance() const {
	return _ensure_ik_state()->min_distance;
}

void SkeletonModifier3D::set_angular_delta_limit(double p_angular_delta_limit) {
	_ensure_ik_state()->angular_delta_limit = p_angular_delta_limit;
}

double SkeletonModifier3D::get_angular_delta_limit() const {
	return _ensure_ik_state()->angular_delta_limit;
}

void SkeletonModifier3D::set_deterministic(bool p_deterministic) {
	_ensure_ik_state()->deterministic = p_deterministic;
}

bool SkeletonModifier3D::is_deterministic() const {
	return _ensure_ik_state()->deterministic;
}

// Bone getters & setters.

void SkeletonModifier3D::_ik_set_root_bone_name(int p_index, const String &p_bone_name) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->root_bone.first = p_bone_name;
	Skeleton3D *sk = get_skeleton();
	if (sk) {
		_ik_set_root_bone(p_index, sk->find_bone(p_bone_name));
	}
}

String SkeletonModifier3D::_ik_get_root_bone_name(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), String());
	return _ensure_ik_state()->settings[p_index]->root_bone.first;
}

void SkeletonModifier3D::_ik_set_root_bone(int p_index, int p_bone) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->root_bone.second = p_bone;
	Skeleton3D *sk = get_skeleton();
	if (sk && p_bone >= 0 && p_bone < sk->get_bone_count()) {
		_ensure_ik_state()->settings[p_index]->root_bone.first = sk->get_bone_name(p_bone);
	}
	_update_joints(p_index);
}

int SkeletonModifier3D::_ik_get_root_bone(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), -1);
	return _ensure_ik_state()->settings[p_index]->root_bone.second;
}

void SkeletonModifier3D::set_middle_bone_name(int p_index, const String &p_bone_name) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->middle_bone.first = p_bone_name;
	Skeleton3D *sk = get_skeleton();
	if (sk) {
		set_middle_bone(p_index, sk->find_bone(p_bone_name));
	}
}

String SkeletonModifier3D::get_middle_bone_name(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), String());
	return _ensure_ik_state()->settings[p_index]->middle_bone.first;
}

void SkeletonModifier3D::set_middle_bone(int p_index, int p_bone) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->middle_bone.second = p_bone;
	Skeleton3D *sk = get_skeleton();
	if (sk && p_bone >= 0 && p_bone < sk->get_bone_count()) {
		_ensure_ik_state()->settings[p_index]->middle_bone.first = sk->get_bone_name(p_bone);
	}
	_make_simulation_dirty(p_index);
}

int SkeletonModifier3D::get_middle_bone(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), -1);
	return _ensure_ik_state()->settings[p_index]->middle_bone.second;
}

void SkeletonModifier3D::_ik_set_end_bone_name(int p_index, const String &p_bone_name) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->end_bone.first = p_bone_name;
	Skeleton3D *sk = get_skeleton();
	if (sk) {
		_ik_set_end_bone(p_index, sk->find_bone(p_bone_name));
	}
}

String SkeletonModifier3D::_ik_get_end_bone_name(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), String());
	return _ensure_ik_state()->settings[p_index]->end_bone.first;
}

void SkeletonModifier3D::_ik_set_end_bone(int p_index, int p_bone) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->end_bone.second = p_bone;
	Skeleton3D *sk = get_skeleton();
	if (sk && p_bone >= 0 && p_bone < sk->get_bone_count()) {
		_ensure_ik_state()->settings[p_index]->end_bone.first = sk->get_bone_name(p_bone);
	}
	_update_joints(p_index);
}

int SkeletonModifier3D::_ik_get_end_bone(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), -1);
	if (_ensure_ik_state()->solver_type == SOLVER_TWO_BONE) {
		return _ensure_ik_state()->settings[p_index]->get_two_bone_end_bone();
	}
	return _ensure_ik_state()->settings[p_index]->end_bone.second;
}

void SkeletonModifier3D::set_use_virtual_end(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->use_virtual_end = p_enabled;
	_make_simulation_dirty(p_index);
}

bool SkeletonModifier3D::is_using_virtual_end(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), false);
	return _ensure_ik_state()->settings[p_index]->use_virtual_end;
}

void SkeletonModifier3D::_ik_set_extend_end_bone(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->extend_end_bone = p_enabled;
	_make_simulation_dirty(p_index);
}

bool SkeletonModifier3D::_ik_is_end_bone_extended(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), false);
	return _ensure_ik_state()->settings[p_index]->extend_end_bone;
}

void SkeletonModifier3D::_ik_set_end_bone_direction(int p_index, BoneDirection p_direction) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->end_bone_direction = p_direction;
	_make_simulation_dirty(p_index);
}

SkeletonModifier3D::BoneDirection SkeletonModifier3D::_ik_get_end_bone_direction(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), BONE_DIRECTION_FROM_PARENT);
	return _ensure_ik_state()->settings[p_index]->end_bone_direction;
}

void SkeletonModifier3D::_ik_set_end_bone_length(int p_index, float p_length) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	float old = _ensure_ik_state()->settings[p_index]->end_bone_length;
	_ensure_ik_state()->settings[p_index]->end_bone_length = p_length;
#ifdef TOOLS_ENABLED
	_ik_make_gizmo_dirty();
#endif // TOOLS_ENABLED
	if (_ensure_ik_state()->mutable_bone_axes && Math::is_zero_approx(old) == Math::is_zero_approx(p_length)) {
		return;
	}
	_make_simulation_dirty(p_index);
}

float SkeletonModifier3D::_ik_get_end_bone_length(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), 0.0f);
	return _ensure_ik_state()->settings[p_index]->end_bone_length;
}

void SkeletonModifier3D::set_target_node(int p_index, const NodePath &p_target_node) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->target_node = p_target_node;
	update_configuration_warnings();
}

NodePath SkeletonModifier3D::get_target_node(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), NodePath());
	return _ensure_ik_state()->settings[p_index]->target_node;
}

void SkeletonModifier3D::set_pole_node(int p_index, const NodePath &p_pole_node) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->pole_node = p_pole_node;
	update_configuration_warnings();
}

NodePath SkeletonModifier3D::get_pole_node(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), NodePath());
	return _ensure_ik_state()->settings[p_index]->pole_node;
}

void SkeletonModifier3D::set_pole_direction(int p_index, SecondaryDirection p_axis) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->pole_direction = p_axis;
}

SkeletonModifier3D::SecondaryDirection SkeletonModifier3D::get_pole_direction(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), SECONDARY_DIRECTION_NONE);
	return _ensure_ik_state()->settings[p_index]->pole_direction;
}

void SkeletonModifier3D::set_pole_direction_vector(int p_index, const Vector3 &p_vector) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->pole_direction_vector = p_vector;
}

Vector3 SkeletonModifier3D::get_pole_direction_vector(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), Vector3());
	return _ensure_ik_state()->settings[p_index]->get_pole_direction_vector();
}

bool SkeletonModifier3D::is_valid(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), false);
	if (_ensure_ik_state()->solver_type == SOLVER_TWO_BONE) {
		return _ensure_ik_state()->settings[p_index]->root_bone.second != -1 &&
				_ensure_ik_state()->settings[p_index]->middle_bone.second != -1 &&
				_ensure_ik_state()->settings[p_index]->is_two_bone_end_valid();
	}
	return _ensure_ik_state()->settings[p_index]->root_bone.second != -1 && _ensure_ik_state()->settings[p_index]->end_bone.second != -1;
}

void SkeletonModifier3D::set_path_3d(int p_index, const NodePath &p_path_3d) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->path_3d = p_path_3d;
	update_configuration_warnings();
}

NodePath SkeletonModifier3D::get_path_3d(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), NodePath());
	return _ensure_ik_state()->settings[p_index]->path_3d;
}

void SkeletonModifier3D::set_tilt_enabled(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->tilt_enabled = p_enabled;
}

bool SkeletonModifier3D::is_tilt_enabled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), false);
	return _ensure_ik_state()->settings[p_index]->tilt_enabled;
}

void SkeletonModifier3D::set_tilt_fade_in(int p_index, int p_size) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->tilt_fade_in = p_size;
}

int SkeletonModifier3D::get_tilt_fade_in(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), -1);
	return _ensure_ik_state()->settings[p_index]->tilt_fade_in;
}

void SkeletonModifier3D::set_tilt_fade_out(int p_index, int p_size) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	_ensure_ik_state()->settings[p_index]->tilt_fade_out = p_size;
}

int SkeletonModifier3D::get_tilt_fade_out(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), -1);
	return _ensure_ik_state()->settings[p_index]->tilt_fade_out;
}

// Individual joints.

String SkeletonModifier3D::_ik_get_joint_bone_name(int p_index, int p_joint) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), String());
	const LocalVector<BoneJoint> &joints = _ensure_ik_state()->settings[p_index]->joints;
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), String());
	return joints[p_joint].first;
}

int SkeletonModifier3D::_ik_get_joint_bone(int p_index, int p_joint) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), -1);
	const LocalVector<BoneJoint> &joints = _ensure_ik_state()->settings[p_index]->joints;
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), -1);
	return joints[p_joint].second;
}

void SkeletonModifier3D::_ik_set_joint_count(int p_index, int p_count) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	ERR_FAIL_COND(p_count < 0);
	uint32_t old_size = _ensure_ik_state()->settings[p_index]->joints.size();
	_ensure_ik_state()->settings[p_index]->joints.resize(p_count);
	_ensure_ik_state()->settings[p_index]->joint_settings.resize(p_count);
	for (uint32_t i = old_size; i < (uint32_t)p_count; i++) {
		_ensure_ik_state()->settings[p_index]->joints[i].second = -1;
		_ensure_ik_state()->settings[p_index]->joint_settings[i] = JointSetting(ROTATION_AXIS_ALL, Vector3(1, 0, 0));
	}
	_ensure_ik_state()->settings[p_index]->twists.resize(p_count);
	_ensure_ik_state()->settings[p_index]->chain_length_accum.resize(p_count);
	_make_simulation_dirty(p_index);
}

int SkeletonModifier3D::_ik_get_joint_count(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), 0);
	return _ensure_ik_state()->settings[p_index]->joints.size();
}

void SkeletonModifier3D::_ik_set_joint_rotation_axis(int p_index, int p_joint, RotationAxis p_axis) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	ERR_FAIL_INDEX(p_joint, (int)_ensure_ik_state()->settings[p_index]->joint_settings.size());
	_ensure_ik_state()->settings[p_index]->joint_settings[p_joint].first = p_axis;
	_make_simulation_dirty(p_index);
}

SkeletonModifier3D::RotationAxis SkeletonModifier3D::_ik_get_joint_rotation_axis(int p_index, int p_joint) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), ROTATION_AXIS_ALL);
	const LocalVector<JointSetting> &js = _ensure_ik_state()->settings[p_index]->joint_settings;
	ERR_FAIL_INDEX_V(p_joint, (int)js.size(), ROTATION_AXIS_ALL);
	return js[p_joint].first;
}

void SkeletonModifier3D::set_joint_rotation_axis_vector(int p_index, int p_joint, const Vector3 &p_vector) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	ERR_FAIL_INDEX(p_joint, (int)_ensure_ik_state()->settings[p_index]->joint_settings.size());
	_ensure_ik_state()->settings[p_index]->joint_settings[p_joint].second = p_vector;
	_make_simulation_dirty(p_index);
}

Vector3 SkeletonModifier3D::_ik_get_joint_rotation_axis_vector(int p_index, int p_joint) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), Vector3());
	const LocalVector<JointSetting> &js = _ensure_ik_state()->settings[p_index]->joint_settings;
	ERR_FAIL_INDEX_V(p_joint, (int)js.size(), Vector3());
	return _js_get_rotation_axis_vector(js[p_joint]);
}

Vector3 SkeletonModifier3D::get_bone_axis(Skeleton3D *p_skeleton, int p_end_bone, BoneDirection p_direction, bool p_mutable_bone_axes) {
	if (!p_skeleton || !p_skeleton->is_inside_tree()) {
		return Vector3();
	}
	Vector3 axis;
	if (p_direction == BONE_DIRECTION_FROM_PARENT) {
		axis = p_skeleton->get_bone_rest(p_end_bone).basis.xform_inv(p_mutable_bone_axes ? p_skeleton->get_bone_pose(p_end_bone).origin : p_skeleton->get_bone_rest(p_end_bone).origin);
		axis.normalize();
	} else {
		axis = get_vector_from_bone_axis(static_cast<BoneAxis>((int)p_direction));
	}
	return axis;
}

#ifdef TOOLS_ENABLED
Transform3D SkeletonModifier3D::get_bone_global_rest_mutable(Skeleton3D *p_skeleton, int p_bone) {
	int current = p_bone;
	Transform3D accum;
	int parent = p_skeleton->get_bone_parent(current);
	if (parent >= 0) {
		accum = p_skeleton->get_bone_global_rest(parent);
	}
	Transform3D tr = p_skeleton->get_bone_rest(current);
	tr.origin = p_skeleton->get_bone_pose_position(current);
	accum *= tr;
	return accum;
}

Transform3D SkeletonModifier3D::get_chain_root_global_rest(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), Transform3D());
	return _ensure_ik_state()->settings[p_index]->root_global_rest;
}

Vector3 SkeletonModifier3D::get_bone_vector(int p_index, int p_joint) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_ik_state()->settings.size(), Vector3());
	const LocalVector<IKModifier3DSolverInfo *> &infos = _ensure_ik_state()->settings[p_index]->solver_info_list;
	ERR_FAIL_INDEX_V(p_joint, (int)infos.size(), Vector3());
	if (!infos[p_joint]) {
		return Vector3();
	}
	return tuple_get<5>(*(infos[p_joint])) * tuple_get<6>(*(infos[p_joint]));
}
#endif // TOOLS_ENABLED

// Internal lifecycle & validation.

void SkeletonModifier3D::_ik_skeleton_changed(Skeleton3D *p_old, Skeleton3D *p_new) {
	(void)p_old;
	(void)p_new;
	_make_all_joints_dirty();
}

void SkeletonModifier3D::_ik_validate_bone_names() {
	Skeleton3D *sk = get_skeleton();
	if (!sk) {
		return;
	}
	for (uint32_t i = 0; i < _ensure_ik_state()->settings.size(); i++) {
		ChainSetting *s = _ensure_ik_state()->settings[i];
		if (!s->root_bone.first.is_empty()) {
			s->root_bone.second = sk->find_bone(s->root_bone.first);
		}
		if (!s->middle_bone.first.is_empty()) {
			s->middle_bone.second = sk->find_bone(s->middle_bone.first);
		}
		if (!s->end_bone.first.is_empty()) {
			s->end_bone.second = sk->find_bone(s->end_bone.first);
		}
		_update_joints(i);
	}
}

void SkeletonModifier3D::_make_all_joints_dirty() {
	for (uint32_t i = 0; i < _ensure_ik_state()->settings.size(); i++) {
		_update_joints(i);
	}
}

void SkeletonModifier3D::_update_joints(int p_index) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_ik_state()->settings.size());
	ChainSetting *s = _ensure_ik_state()->settings[p_index];
	Skeleton3D *sk = get_skeleton();
	if (!sk || s->root_bone.second < 0 || s->end_bone.second < 0) {
		_make_simulation_dirty(p_index);
		return;
	}
	if (_ensure_ik_state()->solver_type != SOLVER_TWO_BONE) {
		LocalVector<int> chain_bones;
		int cur = s->end_bone.second;
		while (cur >= 0) {
			chain_bones.push_back(cur);
			if (cur == s->root_bone.second) {
				break;
			}
			cur = sk->get_bone_parent(cur);
		}
		if (chain_bones.is_empty() || chain_bones[chain_bones.size() - 1] != s->root_bone.second) {
			set_joint_count(p_index, 0);
			return;
		}
		chain_bones.reverse();
		set_joint_count(p_index, chain_bones.size());
		for (uint32_t j = 0; j < chain_bones.size(); j++) {
			s->joints[j].second = chain_bones[j];
			s->joints[j].first = sk->get_bone_name(chain_bones[j]);
		}
	}
	_make_simulation_dirty(p_index);
}

void SkeletonModifier3D::_clear_joints(int p_index) {
	ChainSetting *setting = _ensure_ik_state()->settings[p_index];
	if (!setting) {
		return;
	}
	setting->clear_solver_info();
	setting->root_pos = Vector3();
	setting->mid_pos = Vector3();
	setting->end_pos = Vector3();
	if (_ensure_ik_state()->solver_type != SOLVER_TWO_BONE) {
		setting->solver_info_list.resize_initialized(setting->joints.size());
	}
}

void SkeletonModifier3D::_make_simulation_dirty(int p_index) {
	ChainSetting *setting = _ensure_ik_state()->settings[p_index];
	if (!setting) {
		return;
	}
	setting->simulation_dirty = true;
#ifdef TOOLS_ENABLED
	if (!_ensure_ik_state()->mutable_bone_axes) {
		_make_gizmo_dirty();
	}
#endif // TOOLS_ENABLED
}

void SkeletonModifier3D::_validate_axes(Skeleton3D *p_skeleton) const {
	for (uint32_t i = 0; i < _ensure_ik_state()->settings.size(); i++) {
		for (uint32_t j = 0; j < _ensure_ik_state()->settings[i]->joints.size(); j++) {
			_validate_axis(p_skeleton, i, j);
		}
	}
}

void SkeletonModifier3D::_validate_axis(Skeleton3D *p_skeleton, int p_index, int p_joint) const {
	RotationAxis axis = _ensure_ik_state()->settings[p_index]->joint_settings[p_joint].first;
	if (axis == ROTATION_AXIS_ALL) {
		return;
	}
	Vector3 rot = get_joint_rotation_axis_vector(p_index, p_joint).normalized();
	Vector3 fwd;
	if (p_joint < (int)_ensure_ik_state()->settings[p_index]->joints.size() - 1) {
		fwd = p_skeleton->get_bone_rest(_ensure_ik_state()->settings[p_index]->joints[p_joint + 1].second).origin;
	} else if (_ensure_ik_state()->settings[p_index]->extend_end_bone) {
		fwd = SkeletonModifier3D::get_bone_axis(p_skeleton, _ensure_ik_state()->settings[p_index]->end_bone.second, _ensure_ik_state()->settings[p_index]->end_bone_direction, _ensure_ik_state()->mutable_bone_axes);
		if (fwd.is_zero_approx()) {
			return;
		}
	}
	fwd.normalize();
	if (Math::is_equal_approx(Math::abs(rot.dot(fwd)), 1)) {
		WARN_PRINT_ED("Setting: " + itos(p_index) + " Joint: " + itos(p_joint) + ": Rotation axis and forward vector are colinear.");
	}
}

void SkeletonModifier3D::_validate_pole_directions(Skeleton3D *p_skeleton) const {
	for (uint32_t i = 0; i < _ensure_ik_state()->settings.size(); i++) {
		_validate_pole_direction(p_skeleton, i);
	}
}

void SkeletonModifier3D::_validate_pole_direction(Skeleton3D *p_skeleton, int p_index) const {
	ChainSetting *setting = _ensure_ik_state()->settings[p_index];
	SecondaryDirection dir = setting->pole_direction;
	if (!is_valid(p_index) || dir == SECONDARY_DIRECTION_NONE) {
		return;
	}
	Vector3 kv = get_pole_direction_vector(p_index).normalized();
	int valid_end_bone = setting->get_two_bone_end_bone();
	Vector3 axis = SkeletonModifier3D::get_bone_axis(p_skeleton, valid_end_bone, setting->end_bone_direction, _ensure_ik_state()->mutable_bone_axes);
	Vector3 global_rest_origin;
	if (setting->extend_end_bone && setting->end_bone_length > 0 && !axis.is_zero_approx()) {
		global_rest_origin = p_skeleton->get_bone_global_rest(valid_end_bone).xform(axis * setting->end_bone_length);
	} else {
		global_rest_origin = p_skeleton->get_bone_global_rest(valid_end_bone).origin;
	}
	axis = global_rest_origin - p_skeleton->get_bone_global_rest(setting->middle_bone.second).origin;
	if (axis.is_zero_approx()) {
		return;
	}
	Vector3 fwd = p_skeleton->get_bone_global_rest(setting->middle_bone.second).basis.get_rotation_quaternion().xform_inv(axis).normalized();
	if (Math::is_equal_approx(Math::abs(kv.dot(fwd)), 1)) {
		WARN_PRINT_ED("Setting: " + itos(p_index) + ": Pole direction and forward vector are colinear.");
	}
}

Transform3D SkeletonModifier3D::_get_two_bone_global_rest(Skeleton3D *p_skeleton, int p_bone, int p_root) const {
	if (!_ensure_ik_state()->mutable_bone_axes) {
		return p_skeleton->get_bone_global_rest(p_bone);
	}
	Transform3D tr = p_skeleton->get_bone_global_rest(p_root);
	tr.origin = tr.origin - p_skeleton->get_bone_rest(p_root).origin + p_skeleton->get_bone_pose(p_root).origin;
	LocalVector<int> path;
	for (int bone = p_bone; bone != p_root && bone != -1; bone = p_skeleton->get_bone_parent(bone)) {
		path.push_back(bone);
	}
	path.reverse();
	for (int bone : path) {
		tr = tr * Transform3D(p_skeleton->get_bone_rest(bone).basis, p_skeleton->get_bone_pose(bone).origin);
	}
	return tr;
}

void SkeletonModifier3D::_init_joints(Skeleton3D *p_skeleton, int p_index) {
	ChainSetting *setting = _ensure_ik_state()->settings[p_index];
	if (!setting) {
		return;
	}
	_ensure_ik_state()->cached_space = p_skeleton->get_global_transform_interpolated();

	if (_ensure_ik_state()->solver_type == SOLVER_TWO_BONE) {
		if (!setting->simulation_dirty) {
			if (_ensure_ik_state()->mutable_bone_axes) {
				_update_bone_axis(p_skeleton, p_index);
			}
			return;
		}
		_clear_joints(p_index);
		if (setting->root_bone.second == -1 || setting->middle_bone.second == -1 || !setting->is_two_bone_end_valid()) {
			return;
		}
		_update_bone_axis(p_skeleton, p_index);
		setting->simulation_dirty = false;
		return;
	}

	if (_ensure_ik_state()->solver_type == SOLVER_SPLINE) {
		if (!setting->simulation_dirty) {
			if (_ensure_ik_state()->mutable_bone_axes) {
				_update_bone_axis(p_skeleton, p_index);
			}
			return;
		}
		_clear_joints(p_index);
		setting->chain.clear();
		bool extends_end = setting->extend_end_bone && setting->end_bone_length > 0;
		double accum = 0.0;
		for (uint32_t i = 0; i < setting->joints.size(); i++) {
			setting->chain.push_back(p_skeleton->get_bone_global_pose(setting->joints[i].second).origin);
			bool last = i == setting->joints.size() - 1;
			if (last && extends_end) {
				Vector3 axis = SkeletonModifier3D::get_bone_axis(p_skeleton, setting->end_bone.second, setting->end_bone_direction, _ensure_ik_state()->mutable_bone_axes);
				if (axis.is_zero_approx()) {
					setting->chain_length_accum[i] = accum;
					continue;
				}
				setting->solver_info_list[i] = memnew(IKModifier3DSolverInfo);
				tuple_get<5>(*(setting->solver_info_list[i])) = axis.normalized();
				tuple_get<6>(*(setting->solver_info_list[i])) = setting->end_bone_length;
				setting->chain.push_back(p_skeleton->get_bone_global_pose(setting->joints[i].second).xform(axis * setting->end_bone_length));
			} else if (!last) {
				Vector3 axis = p_skeleton->get_bone_rest(setting->joints[i + 1].second).origin;
				if (axis.is_zero_approx()) {
					setting->chain_length_accum[i] = accum;
					continue;
				}
				setting->solver_info_list[i] = memnew(IKModifier3DSolverInfo);
				tuple_get<5>(*(setting->solver_info_list[i])) = axis.normalized();
				tuple_get<6>(*(setting->solver_info_list[i])) = axis.length();
			}
			if (setting->solver_info_list[i]) {
				accum += tuple_get<6>(*(setting->solver_info_list[i]));
			}
			setting->chain_length_accum[i] = accum;
		}
		if (_ensure_ik_state()->mutable_bone_axes) {
			_update_bone_axis(p_skeleton, p_index);
#ifdef TOOLS_ENABLED
		} else {
			_make_gizmo_dirty();
#endif // TOOLS_ENABLED
		}
		setting->init_current_joint_rotations(p_skeleton);
		setting->simulation_dirty = false;
		return;
	}

	// Iterative solvers (CCD, FABRIK, Jacobian).
	if (setting->simulation_dirty) {
		_clear_joints(p_index);
		setting->init_iterate_joints(p_skeleton, _ensure_ik_state()->mutable_bone_axes);
		setting->simulation_dirty = false;
	} else if (_ensure_ik_state()->deterministic) {
		setting->init_iterate_joints(p_skeleton, _ensure_ik_state()->mutable_bone_axes);
	}

	if (_ensure_ik_state()->mutable_bone_axes) {
#ifdef TOOLS_ENABLED
		_update_mutable_info();
#endif // TOOLS_ENABLED
		_update_bone_axis(p_skeleton, p_index);
	}
	setting->simulated = false;
}

void SkeletonModifier3D::_update_bone_axis(Skeleton3D *p_skeleton, int p_index) {
	ChainSetting *setting = _ensure_ik_state()->settings[p_index];
	if (!setting) {
		return;
	}

	if (_ensure_ik_state()->solver_type == SOLVER_TWO_BONE) {
		if (!setting->mid_joint_solver_info) {
			setting->mid_joint_solver_info = memnew(IKModifier3DSolverInfo);
		}
		if (!setting->root_joint_solver_info) {
			setting->root_joint_solver_info = memnew(IKModifier3DSolverInfo);
		}
		int valid_end_bone = setting->get_two_bone_end_bone();
		Vector3 axis = SkeletonModifier3D::get_bone_axis(p_skeleton, valid_end_bone, setting->end_bone_direction, _ensure_ik_state()->mutable_bone_axes);
		Vector3 global_rest_origin;
		if (setting->extend_end_bone && setting->end_bone_length > 0 && !axis.is_zero_approx()) {
			setting->end_pos = p_skeleton->get_bone_global_pose(valid_end_bone).xform(axis * setting->end_bone_length);
			global_rest_origin = _get_two_bone_global_rest(p_skeleton, valid_end_bone, setting->root_bone.second).xform(axis * setting->end_bone_length);
		} else {
			setting->end_pos = p_skeleton->get_bone_global_pose(valid_end_bone).origin;
			global_rest_origin = _get_two_bone_global_rest(p_skeleton, valid_end_bone, setting->root_bone.second).origin;
		}

		Vector3 orig = _get_two_bone_global_rest(p_skeleton, setting->middle_bone.second, setting->root_bone.second).origin;
		axis = global_rest_origin - orig;
		global_rest_origin = orig;
		if (!axis.is_zero_approx()) {
			setting->mid_pos = p_skeleton->get_bone_global_pose(setting->middle_bone.second).origin;
			tuple_get<5>(*(setting->mid_joint_solver_info)) = p_skeleton->get_bone_global_rest(setting->middle_bone.second).basis.get_rotation_quaternion().xform_inv(axis).normalized();
			tuple_get<6>(*(setting->mid_joint_solver_info)) = axis.length();
		} else {
			_clear_joints(p_index);
			return;
		}

		orig = _get_two_bone_global_rest(p_skeleton, setting->root_bone.second, setting->root_bone.second).origin;
		axis = global_rest_origin - orig;
		if (!axis.is_zero_approx()) {
			setting->root_pos = p_skeleton->get_bone_global_pose(setting->root_bone.second).origin;
			tuple_get<5>(*(setting->root_joint_solver_info)) = p_skeleton->get_bone_global_rest(setting->root_bone.second).basis.get_rotation_quaternion().xform_inv(axis).normalized();
			tuple_get<6>(*(setting->root_joint_solver_info)) = axis.length();
		} else {
			_clear_joints(p_index);
			return;
		}

		setting->init_two_bone_joint_rotations(p_skeleton);
		double total_length = tuple_get<6>(*(setting->root_joint_solver_info)) + tuple_get<6>(*(setting->mid_joint_solver_info));
		setting->cached_length_sq = total_length * total_length;
		return;
	}

	const LocalVector<BoneJoint> &joints = setting->joints;
	const LocalVector<IKModifier3DSolverInfo *> &solver_info_list = setting->solver_info_list;
	int len = (int)solver_info_list.size() - 1;
	bool use_rot_axis = is_iterative_solver();

	for (int j = 0; j < len; j++) {
		if (!solver_info_list[j]) {
			continue;
		}
		Vector3 axis = p_skeleton->get_bone_pose(joints[j + 1].second).origin;
		if (axis.is_zero_approx()) {
			continue;
		}
		if (use_rot_axis) {
			tuple_get<5>(*(solver_info_list[j])) = snap_vector_to_plane(SkeletonModifier3D::_js_get_rotation_axis_vector(setting->joint_settings[j]), axis.normalized());
		} else {
			tuple_get<5>(*(solver_info_list[j])) = axis.normalized();
		}
		tuple_get<6>(*(solver_info_list[j])) = axis.length();
	}
	if (setting->extend_end_bone && len >= 0 && solver_info_list[len]) {
		Vector3 axis = SkeletonModifier3D::get_bone_axis(p_skeleton, setting->end_bone.second, setting->end_bone_direction, _ensure_ik_state()->mutable_bone_axes);
		if (!axis.is_zero_approx()) {
			if (use_rot_axis) {
				tuple_get<5>(*(solver_info_list[len])) = snap_vector_to_plane(SkeletonModifier3D::_js_get_rotation_axis_vector(setting->joint_settings[len]), axis.normalized());
			} else {
				tuple_get<5>(*(solver_info_list[len])) = axis.normalized();
			}
			tuple_get<6>(*(solver_info_list[len])) = setting->end_bone_length;
		}
	}
}

void SkeletonModifier3D::_ik_process_modification(double p_delta) {
	Skeleton3D *sk = get_skeleton();
	if (!sk) {
		return;
	}
	_process_ik(sk, p_delta);
}

void SkeletonModifier3D::_process_ik(Skeleton3D *p_skeleton, double p_delta) {
	Transform3D skel_inv = p_skeleton->get_global_transform_interpolated().affine_inverse();
	for (uint32_t i = 0; i < _ensure_ik_state()->settings.size(); i++) {
		ChainSetting *setting = _ensure_ik_state()->settings[i];
		if (!setting) {
			continue;
		}
		_init_joints(p_skeleton, i);

		if (_ensure_ik_state()->solver_type == SOLVER_TWO_BONE) {
			if (!setting->is_two_bone_valid()) {
				continue;
			}
			Node3D *target = node_as_node_3d(get_node_or_null(setting->target_node));
			if (!target) {
				continue;
			}
			Vector3 dest = skel_inv.xform(target->get_global_transform_interpolated().origin);
			Vector3 pole_dest;
			Node3D *pole = node_as_node_3d(get_node_or_null(setting->pole_node));
			if (pole) {
				pole_dest = skel_inv.xform(pole->get_global_transform_interpolated().origin);
			}
			_process_two_bone_joints(p_delta, p_skeleton, setting, dest, pole_dest);
		} else if (_ensure_ik_state()->solver_type == SOLVER_SPLINE) {
			Path3D *path = node_as_path_3d(get_node_or_null(setting->path_3d));
			if (!path || path->get_curve().is_null() || path->get_curve()->get_point_count() == 0) {
				continue;
			}
			Transform3D curve_space = skel_inv * path->get_global_transform_interpolated();
			_process_spline_joints(p_delta, p_skeleton, setting, path->get_curve(), curve_space);
		} else {
			if (setting->chain.is_empty()) {
				continue;
			}
			Node3D *target = node_as_node_3d(get_node_or_null(setting->target_node));
			if (!target) {
				continue;
			}
			Vector3 dest = skel_inv.xform(target->get_global_transform_interpolated().origin);
			_process_iterate_joints(p_delta, p_skeleton, setting, dest);
		}
	}
}

void SkeletonModifier3D::_process_iterate_joints(double p_delta, Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination) {
	double distance_to_target_sq = INFINITY;
	int iteration_count = 0;

	if (p_setting->simulated) {
		distance_to_target_sq = p_setting->chain[p_setting->chain.size() - 1].distance_squared_to(p_destination);
	}

	while (distance_to_target_sq > _ensure_ik_state()->min_distance_squared && iteration_count < _ensure_ik_state()->max_iterations) {
		switch (_ensure_ik_state()->solver_type) {
			case SOLVER_CCD:
				_solve_ccd_iteration(p_skeleton, p_setting, p_destination);
				break;
			case SOLVER_FABRIK:
				_solve_fabrik_iteration(p_skeleton, p_setting, p_destination);
				break;
			case SOLVER_JACOBIAN:
				_solve_jacobian_iteration(p_skeleton, p_setting, p_destination);
				break;
			default:
				break;
		}
		p_setting->cache_iterate_joint_rotations(p_skeleton, _ensure_ik_state()->angular_delta_limit);
		distance_to_target_sq = p_setting->chain[p_setting->chain.size() - 1].distance_squared_to(p_destination);
		iteration_count++;
	}

	for (uint32_t i = 0; i < p_setting->solver_info_list.size(); i++) {
		IKModifier3DSolverInfo *solver_info = p_setting->solver_info_list[i];
		if (!solver_info || Math::is_zero_approx(tuple_get<6>(*(solver_info)))) {
			continue;
		}
		p_skeleton->set_bone_pose_rotation(p_setting->joints[i].second, tuple_get<0>(*(solver_info)));
	}

	p_setting->simulated = true;
}

void SkeletonModifier3D::_solve_ccd_iteration(Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination) {
	int joint_size = (int)p_setting->joints.size();
	int chain_size = (int)p_setting->chain.size();

	for (int ancestor = joint_size - 1; ancestor >= 0; ancestor--) {
		for (int i = ancestor; i < joint_size; i++) {
			IKModifier3DSolverInfo *solver_info = p_setting->solver_info_list[i];
			if (!solver_info || Math::is_zero_approx(tuple_get<6>(*(solver_info)))) {
				continue;
			}
			int HEAD = i;
			int TAIL = i + 1;

			Vector3 current_head = p_setting->chain[HEAD];
			Vector3 current_effector = p_setting->chain[chain_size - 1];
			Vector3 head_to_effector = current_effector - current_head;
			Vector3 head_to_destination = p_destination - current_head;

			if (Math::is_zero_approx(head_to_destination.length_squared() * head_to_effector.length_squared())) {
				continue;
			}

			Quaternion to_rot = Quaternion(head_to_effector.normalized(), head_to_destination.normalized());
			Vector3 to_tail = p_setting->chain[TAIL] - current_head;

			p_setting->update_chain_coordinate_fw(p_skeleton, TAIL, current_head + to_rot.xform(to_tail));

			if (p_setting->joint_settings[HEAD].first != ROTATION_AXIS_ALL) {
				p_setting->update_chain_coordinate_fw(p_skeleton, TAIL, p_setting->chain[HEAD] + SkeletonModifier3D::_js_get_projected_rotation(p_setting->joint_settings[HEAD], tuple_get<3>(*(solver_info)), p_setting->chain[TAIL] - p_setting->chain[HEAD]));
			}
		}
	}
}

void SkeletonModifier3D::_solve_fabrik_iteration(Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination) {
	int joint_size = (int)p_setting->joints.size();

	// Backwards.
	bool first = true;
	for (int i = joint_size - 1; i >= 0; i--) {
		IKModifier3DSolverInfo *solver_info = p_setting->solver_info_list[i];
		if (!solver_info || Math::is_zero_approx(tuple_get<6>(*(solver_info)))) {
			continue;
		}
		int HEAD = i;
		int TAIL = i + 1;

		if (first) {
			p_setting->update_chain_coordinate_bw(p_skeleton, TAIL, p_destination);
			first = false;
		}

		p_setting->update_chain_coordinate_bw(p_skeleton, HEAD, limit_length(p_setting->chain[TAIL], p_setting->chain[HEAD], tuple_get<6>(*(solver_info))));

		if (p_setting->joint_settings[HEAD].first != ROTATION_AXIS_ALL) {
			p_setting->update_chain_coordinate_bw(p_skeleton, HEAD, p_setting->chain[TAIL] + SkeletonModifier3D::_js_get_projected_rotation(p_setting->joint_settings[HEAD], tuple_get<3>(*(solver_info)), p_setting->chain[HEAD] - p_setting->chain[TAIL]));
		}
	}

	// Forwards.
	first = true;
	for (int i = 0; i < joint_size; i++) {
		IKModifier3DSolverInfo *solver_info = p_setting->solver_info_list[i];
		if (!solver_info || Math::is_zero_approx(tuple_get<6>(*(solver_info)))) {
			continue;
		}
		int HEAD = i;
		int TAIL = i + 1;

		if (first) {
			p_setting->update_chain_coordinate_fw(p_skeleton, HEAD, p_skeleton->get_bone_global_pose(p_setting->joints[HEAD].second).origin);
			first = false;
		}

		p_setting->update_chain_coordinate_fw(p_skeleton, TAIL, limit_length(p_setting->chain[HEAD], p_setting->chain[TAIL], tuple_get<6>(*(solver_info))));

		if (p_setting->joint_settings[HEAD].first != ROTATION_AXIS_ALL) {
			p_setting->update_chain_coordinate_fw(p_skeleton, TAIL, p_setting->chain[HEAD] + SkeletonModifier3D::_js_get_projected_rotation(p_setting->joint_settings[HEAD], tuple_get<3>(*(solver_info)), p_setting->chain[TAIL] - p_setting->chain[HEAD]));
		}
	}
}

void SkeletonModifier3D::_solve_jacobian_iteration(Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination) {
	int joint_size = (int)p_setting->joints.size();
	int chain_size = (int)p_setting->chain.size();

	for (int i = 0; i < joint_size; i++) {
		IKModifier3DSolverInfo *solver_info = p_setting->solver_info_list[i];
		if (!solver_info || Math::is_zero_approx(tuple_get<6>(*(solver_info)))) {
			continue;
		}
		int HEAD = i;
		int TAIL = i + 1;

		Vector3 current_head = p_setting->chain[HEAD];
		Vector3 current_effector = p_setting->chain[chain_size - 1];
		Vector3 head_to_effector = current_effector - current_head;
		Vector3 effector_to_destination = p_destination - current_effector;
		Vector3 axis = head_to_effector.cross(effector_to_destination);

		if (Math::is_zero_approx(axis.length_squared())) {
			continue;
		}

		Quaternion to_rot = Quaternion(axis.normalized(), MIN(axis.length() / MAX(CMP_EPSILON, head_to_effector.length_squared()), _ensure_ik_state()->angular_delta_limit));

		for (int j = TAIL; j < chain_size; j++) {
			Vector3 to_tail = p_setting->chain[j] - current_head;
			p_setting->update_chain_coordinate_fw(p_skeleton, j, current_head + to_rot.xform(to_tail));

			int k = j - 1;
			if (p_setting->joint_settings[k].first != ROTATION_AXIS_ALL) {
				p_setting->update_chain_coordinate_fw(p_skeleton, j, p_setting->chain[k] + SkeletonModifier3D::_js_get_projected_rotation(p_setting->joint_settings[k], tuple_get<3>(*(solver_info)), p_setting->chain[j] - p_setting->chain[k]));
			}
		}
	}
}

void SkeletonModifier3D::_process_spline_joints(double p_delta, Skeleton3D *p_skeleton, ChainSetting *p_setting, Ref<Curve3D> p_curve, const Transform3D &p_curve_space) {
	if (p_setting->solver_info_list.is_empty()) {
		return;
	}
	uint32_t joint_count = p_setting->joints.size();
	uint32_t joint_last = joint_count - 1;

	double path_length = p_curve->get_baked_length();
	PackedVector3Array points = p_curve->get_baked_points();
	Vector<real_t> tilts = p_curve->get_baked_tilts();
	Vector<real_t> dists = p_curve->get_baked_dist_cache();
	uint32_t point_count = points.size();
	if (point_count == 0) {
		return;
	}
	uint32_t point_last = point_count - 1;

	Vector3 start_point = p_curve_space.xform(points[0]);
	Vector3 start_vector = start_point - p_skeleton->get_bone_global_pose(p_setting->joints[0].second).origin;
	double start_dist = start_vector.length();

	uint32_t chain_path_start = 0;
	while (chain_path_start < joint_count) {
		if (p_setting->chain_length_accum[chain_path_start] >= start_dist) {
			break;
		}
		chain_path_start++;
	}
	chain_path_start = (uint32_t)CLAMP((int)chain_path_start, 0, (int)joint_last);

	double fade_in_denom = 0.0;
	int denom_start = p_setting->tilt_fade_in > 0 ? CLAMP(p_setting->tilt_fade_in - 1, (int)chain_path_start, (int)joint_count) : -1;
	int denom_start_to = denom_start - p_setting->tilt_fade_in;
	if (denom_start >= 0) {
		for (int i = denom_start; i > denom_start_to; i--) {
			if (i < 0) {
				break;
			}
			IKModifier3DSolverInfo *solver_info = p_setting->solver_info_list[i];
			if (!solver_info || Math::is_zero_approx(tuple_get<6>(*(solver_info)))) {
				continue;
			}
			fade_in_denom += tuple_get<6>(*(solver_info));
		}
	}

	uint32_t ended = 0;
	Vector3 end_point = p_curve_space.xform(points[point_last]);
	Vector3 end_vector;
	double end_to_end_length = 0.0;
	double fade_out_denom = 0.0;

	uint32_t last_nearest = 0;
	uint32_t last_nearest_next = 0;
	double last_interpolate = 0.0;

	for (uint32_t i = 0; i < p_setting->solver_info_list.size(); i++) {
		IKModifier3DSolverInfo *solver_info = p_setting->solver_info_list[i];
		if (!solver_info || Math::is_zero_approx(tuple_get<6>(*(solver_info)))) {
			continue;
		}
		uint32_t HEAD = i;
		uint32_t TAIL = i + 1;
		bool is_fitting_first = HEAD == chain_path_start;

		if (ended > 0) {
			p_setting->update_chain_coordinate(p_skeleton, TAIL, limit_length(p_setting->chain[HEAD], p_setting->chain[HEAD] + end_vector, tuple_get<6>(*(solver_info))));
			if (p_setting->tilt_enabled) {
				if (p_setting->tilt_fade_out < 0) {
					p_setting->twists[HEAD] = 0.0;
				} else if (p_setting->tilt_fade_out == 0) {
					p_setting->twists[HEAD] = tilts[point_last];
				} else {
					if (ended == 1) {
						end_to_end_length = p_setting->chain[TAIL].distance_to(end_point);
					} else {
						end_to_end_length += tuple_get<6>(*(solver_info));
					}
					double fade_out_dumping = CLAMP(end_to_end_length / fade_out_denom, 0.0, 1.0);
					p_setting->twists[HEAD] = Math::lerp(ended == 1 ? Math::lerp((double)tilts[last_nearest], (double)tilts[last_nearest_next], last_interpolate) : (double)tilts[point_last], 0.0, fade_out_dumping);
					ended = 2;
				}
			}
			continue;
		} else if (point_count == 1 || HEAD <= chain_path_start) {
			bool update_coordinate = !is_fitting_first || point_count == 1;
			if (update_coordinate) {
				p_setting->update_chain_coordinate(p_skeleton, TAIL, limit_length(p_setting->chain[HEAD], p_setting->chain[HEAD] + start_vector, tuple_get<6>(*(solver_info))));
			}
			if (p_setting->tilt_enabled) {
				if (p_setting->tilt_fade_in < 0) {
					p_setting->twists[HEAD] = 0.0;
				} else if (p_setting->tilt_fade_in == 0) {
					p_setting->twists[HEAD] = tilts[0];
				} else {
					double fade_in_dumping = CLAMP((double)(p_setting->chain[HEAD].distance_to(start_point) / fade_in_denom), 0.0, 1.0);
					p_setting->twists[HEAD] = Math::lerp((double)tilts[0], 0.0, fade_in_dumping);
				}
			}
			if (update_coordinate) {
				continue;
			}
		}

		double lsq = tuple_get<6>(*(solver_info)) * tuple_get<6>(*(solver_info));
		Vector3 head_in_chain_space = p_curve_space.xform_inv(p_setting->chain[HEAD]);
		double interpolate = 0.0;
		uint32_t nearest = p_setting->find_nearest_point(head_in_chain_space, lsq, points, p_curve->is_closed(), last_nearest, &interpolate);
		if (nearest >= point_count) {
			if (HEAD == 0) {
				nearest = point_count - 2;
				interpolate = 1.0;
			} else {
				Vector3 chain_end = (p_setting->chain[HEAD] - p_setting->chain[HEAD - 1]).normalized();
				Vector3 path_end = (p_curve_space.xform(points[point_last]) - p_setting->chain[HEAD]).normalized();
				double rest_path_length = path_length - Math::lerp((double)dists[last_nearest], (double)dists[last_nearest_next], last_interpolate);
				interpolate = CLAMP(rest_path_length / tuple_get<6>(*(solver_info)), 0.0, 1.0);
				end_vector = chain_end.lerp(path_end, interpolate);

				int denom_end = p_setting->tilt_fade_out > 0 ? CLAMP((int)joint_last - p_setting->tilt_fade_out, 0, (int)last_nearest) : -1;
				int denom_end_to = denom_end + p_setting->tilt_fade_out;
				if (denom_end >= 0) {
					for (int e = denom_end; e < denom_end_to; e++) {
						if (e >= (int)joint_count) {
							break;
						}
						IKModifier3DSolverInfo *end_solver_info = p_setting->solver_info_list[e];
						if (!end_solver_info || Math::is_zero_approx(tuple_get<6>(*(end_solver_info)))) {
							continue;
						}
						fade_out_denom += tuple_get<6>(*(end_solver_info));
					}
				}
				ended = 1;
				i--;
				continue;
			}
		}
		uint32_t nearest_next = p_curve->is_closed() ? Math::posmod(nearest + 1, point_count) : CLAMP(nearest, (uint32_t)0, point_last);
		p_setting->update_chain_coordinate(p_skeleton, TAIL, limit_length(p_setting->chain[HEAD], p_curve_space.xform(points[nearest].lerp(points[nearest_next], interpolate)), tuple_get<6>(*(solver_info))));
		if (!is_fitting_first) {
			p_setting->twists[HEAD] = Math::lerp((double)tilts[last_nearest], (double)tilts[last_nearest_next], last_interpolate);
		}
		last_nearest = nearest;
		last_nearest_next = nearest_next;
		last_interpolate = interpolate;
	}

	p_setting->cache_spline_joint_rotations(p_skeleton, p_setting->tilt_enabled);

	for (uint32_t i = 0; i < p_setting->solver_info_list.size(); i++) {
		IKModifier3DSolverInfo *solver_info = p_setting->solver_info_list[i];
		if (!solver_info || Math::is_zero_approx(tuple_get<6>(*(solver_info)))) {
			continue;
		}
		p_skeleton->set_bone_pose_rotation(p_setting->joints[i].second, tuple_get<0>(*(solver_info)));
	}
}

void SkeletonModifier3D::_process_two_bone_joints(double p_delta, Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination, const Vector3 &p_pole_destination) {
	Vector3 destination = p_destination;
	p_setting->root_pos = p_skeleton->get_bone_global_pose(p_setting->root_bone.second).origin;
	Vector3 root_to_destination = destination - p_setting->root_pos;
	if (root_to_destination.is_zero_approx()) {
		return;
	}

	double rd_len_sq = root_to_destination.length_squared();
	if (rd_len_sq >= p_setting->cached_length_sq) {
		Vector3 rd_nrm = root_to_destination.normalized();
		p_setting->mid_pos = p_setting->root_pos + rd_nrm * tuple_get<6>(*(p_setting->root_joint_solver_info));
		p_setting->end_pos = p_setting->mid_pos + rd_nrm * tuple_get<6>(*(p_setting->mid_joint_solver_info));
	} else {
		double sub = tuple_get<6>(*(p_setting->root_joint_solver_info)) - tuple_get<6>(*(p_setting->mid_joint_solver_info));
		if (rd_len_sq < sub * sub) {
			Vector3 push_nrm = (destination - p_setting->root_pos).normalized();
			destination = p_setting->root_pos + push_nrm * Math::abs(sub);
			root_to_destination = destination - p_setting->root_pos;
		}
		p_setting->end_pos = destination;

		double l_chain = root_to_destination.length();
		Vector3 u = root_to_destination.normalized();
		Vector3 pole_vec = get_projected_normal(p_setting->root_pos, p_setting->end_pos, p_pole_destination);

		double r_root = tuple_get<6>(*(p_setting->root_joint_solver_info));
		double r_mid = tuple_get<6>(*(p_setting->mid_joint_solver_info));

		double a = (l_chain * l_chain + r_root * r_root - r_mid * r_mid) / (2.0 * l_chain);
		double h2 = MAX(0.0, r_root * r_root - a * a);
		double h = Math::sqrt(h2);

		Vector3 det_plus = (p_setting->root_pos + u * a) + pole_vec * h;
		Vector3 det_minus = (p_setting->root_pos + u * a) - pole_vec * h;

		p_setting->mid_pos = p_pole_destination.distance_squared_to(det_plus) < p_pole_destination.distance_squared_to(det_minus) ? det_plus : det_minus;
	}

	p_setting->cache_two_bone_vectors(p_skeleton);
	p_setting->cache_two_bone_joint_rotations(p_skeleton, p_pole_destination);

	p_skeleton->set_bone_pose_rotation(p_setting->root_bone.second, tuple_get<0>(*(p_setting->root_joint_solver_info)));
	p_skeleton->set_bone_pose_rotation(p_setting->middle_bone.second, get_local_pose_rotation(p_skeleton, p_setting->middle_bone.second, tuple_get<2>(*(p_setting->mid_joint_solver_info))));
}


#endif // _3D_DISABLED

#include "core/version_generated.gen.h"

#if defined(MODULE_MULTIPLAYER_ENABLED)
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// SceneReplicationConfig
// ---------------------------------------------------------------------------

void SceneReplicationConfig::reset_state()
{
	dirty = false;
	properties.clear();
	sync_props.clear();
	spawn_props.clear();
	watch_props.clear();
}

void SceneReplicationConfig::add_property(const NodePath& p_path, int p_index)
{
	ERR_FAIL_COND(_find_prop(p_path));
	ERR_FAIL_COND(p_path == NodePath());

	const ReplicationProperty prop = {p_path, {true, REPLICATION_MODE_ALWAYS}};
	if (p_index < 0 || p_index == properties.size()) {
		properties.push_back(prop);
		dirty = true;
		return;
	}

	ERR_FAIL_INDEX(p_index, properties.size());

	List<ReplicationProperty>::Element* I = properties.front();
	int c = 0;
	while (c < p_index) {
		I = I->next();
		c++;
	}
	properties.insert_before(I, prop);
	dirty = true;
}

void SceneReplicationConfig::remove_property(const NodePath& p_path)
{
	if (List<ReplicationProperty>::Element* E = _find_prop(p_path)) {
		properties.erase(E);
	}
	dirty = true;
}

bool SceneReplicationConfig::has_property(const NodePath& p_path) const
{
	for (const ReplicationProperty& property : properties) {
		if (property.first == p_path) {
			return true;
		}
	}
	return false;
}

int SceneReplicationConfig::property_get_index(const NodePath& p_path) const
{
	int i = 0;
	for (List<ReplicationProperty>::ConstIterator itr = properties.begin(); itr != properties.end();
		 ++itr, ++i) {
		if (itr->first == p_path) {
			return i;
		}
	}
	ERR_FAIL_V(-1);
}

bool SceneReplicationConfig::property_get_spawn(const NodePath& p_path)
{
	List<ReplicationProperty>::Element* E = _find_prop(p_path);
	ERR_FAIL_COND_V(!E, false);
	return E->get().second.first;
}

void SceneReplicationConfig::property_set_spawn(const NodePath& p_path, bool p_enabled)
{
	List<ReplicationProperty>::Element* E = _find_prop(p_path);
	ERR_FAIL_COND(!E);
	if (E->get().second.first == p_enabled) {
		return;
	}
	E->get().second.first = p_enabled;
	dirty = true;
}

bool SceneReplicationConfig::property_get_sync(const NodePath& p_path)
{
	List<ReplicationProperty>::Element* E = _find_prop(p_path);
	ERR_FAIL_COND_V(!E, false);
	return E->get().second.second == REPLICATION_MODE_ALWAYS;
}

void SceneReplicationConfig::property_set_sync(const NodePath& p_path, bool p_enabled)
{
	if (p_enabled) {
		property_set_replication_mode(p_path, REPLICATION_MODE_ALWAYS);
	}
	else if (property_get_replication_mode(p_path) == REPLICATION_MODE_ALWAYS) {
		property_set_replication_mode(p_path, REPLICATION_MODE_NEVER);
	}
}

bool SceneReplicationConfig::property_get_watch(const NodePath& p_path)
{
	List<ReplicationProperty>::Element* E = _find_prop(p_path);
	ERR_FAIL_COND_V(!E, false);
	return E->get().second.second == REPLICATION_MODE_ON_CHANGE;
}

void SceneReplicationConfig::property_set_watch(const NodePath& p_path, bool p_enabled)
{
	if (p_enabled) {
		property_set_replication_mode(p_path, REPLICATION_MODE_ON_CHANGE);
	}
	else if (property_get_replication_mode(p_path) == REPLICATION_MODE_ON_CHANGE) {
		property_set_replication_mode(p_path, REPLICATION_MODE_NEVER);
	}
}

SceneReplicationConfig::ReplicationMode SceneReplicationConfig::property_get_replication_mode(
	const NodePath& p_path)
{
	List<ReplicationProperty>::Element* E = _find_prop(p_path);
	ERR_FAIL_COND_V(!E, REPLICATION_MODE_NEVER);
	return E->get().second.second;
}

void SceneReplicationConfig::property_set_replication_mode(
	const NodePath& p_path, ReplicationMode p_mode)
{
	List<ReplicationProperty>::Element* E = _find_prop(p_path);
	ERR_FAIL_COND(!E);
	if (E->get().second.second == p_mode) {
		return;
	}
	E->get().second.second = p_mode;
	dirty = true;
}

void SceneReplicationConfig::_update()
{
	if (!dirty) {
		return;
	}
	dirty = false;
	sync_props.clear();
	spawn_props.clear();
	watch_props.clear();
	for (const ReplicationProperty& prop : properties) {
		if (prop.second.first) {
			spawn_props.push_back(prop.first);
		}
		switch (prop.second.second) {
		case REPLICATION_MODE_ALWAYS:
			sync_props.push_back(prop.first);
			break;
		case REPLICATION_MODE_ON_CHANGE:
			watch_props.push_back(prop.first);
			break;
		default:
			break;
		}
	}
}

const List<NodePath>& SceneReplicationConfig::get_spawn_properties()
{
	if (dirty) {
		_update();
	}
	return spawn_props;
}

const List<NodePath>& SceneReplicationConfig::get_sync_properties()
{
	if (dirty) {
		_update();
	}
	return sync_props;
}

const List<NodePath>& SceneReplicationConfig::get_watch_properties()
{
	if (dirty) {
		_update();
	}
	return watch_props;
}

// ---------------------------------------------------------------------------
// MultiplayerAPI
// ---------------------------------------------------------------------------

void MultiplayerAPI::set_root_path(const NodePath& p_path)
{
	ERR_FAIL_COND_MSG(!p_path.is_absolute() && !p_path.is_empty(),
		"MultiplayerAPI root path must be absolute.");
	root_path = p_path;
}

NodePath MultiplayerAPI::get_root_path() const { return root_path; }

Ref<PacketPeer> MultiplayerAPI::get_multiplayer_peer() { return multiplayer_peer; }

int MultiplayerAPI::get_remote_sender_id() const
{
	return remote_sender_override ? remote_sender_override
											  : remote_sender_id;
}

HashSet<int> MultiplayerAPI::get_connected_peers() const
{
	return HashSet<int>(connected_peers);
}

void MultiplayerAPI::set_remote_sender_override(int p_id)
{
	remote_sender_override = p_id;
}

Error MultiplayerAPI::_send(const uint8_t* p_packet, int p_packet_len)
{
	return multiplayer_peer->put_packet(p_packet, p_packet_len);
}

Error MultiplayerAPI::send_command(int p_to, const uint8_t* p_packet, int p_packet_len)
{
	if (server_relay && get_unique_id() != 1 && p_to != 1 &&
		multiplayer_peer->is_server_relay_supported()) {
		// Send relay packet.
		relay_buffer->seek(0);
		relay_buffer->put_u8(NETWORK_COMMAND_SYS);
		relay_buffer->put_u8(SYS_COMMAND_RELAY);
		relay_buffer->put_32(p_to); // Set the destination.
		relay_buffer->put_data(p_packet, p_packet_len);
		multiplayer_peer->set_target_peer(1);
		const Vector<uint8_t> data = relay_buffer->get_data_array();
		return _send(data.ptr(), relay_buffer->get_position());
	}
	if (p_to > 0) {
		ERR_FAIL_COND_V(!connected_peers.has(p_to), ERR_BUG);
		multiplayer_peer->set_target_peer(p_to);
		return _send(p_packet, p_packet_len);
	}
	else {
		for (const int& pid : connected_peers) {
			if (p_to && pid == -p_to) {
				continue;
			}
			multiplayer_peer->set_target_peer(pid);
			_send(p_packet, p_packet_len);
		}
		return OK;
	}
}

void MultiplayerAPI::_process_sys(int p_from, const uint8_t* p_packet, int p_packet_len,
	PacketPeer::TransferMode p_mode, int p_channel)
{
	ERR_FAIL_COND_MSG(p_packet_len < SYS_CMD_SIZE, "Invalid packet received. Size too small.");
	uint8_t sys_cmd_type = p_packet[1];
	int32_t peer = int32_t(decode_uint32(&p_packet[2]));
	switch (sys_cmd_type) {
	case SYS_COMMAND_ADD_PEER: {
		ERR_FAIL_COND(!server_relay ||
					  !multiplayer_peer->is_server_relay_supported() ||
					  get_unique_id() == 1 || p_from != 1);
		_admit_peer(peer); // Relayed peers are automatically accepted.
	} break;
	case SYS_COMMAND_DEL_PEER: {
		ERR_FAIL_COND(!server_relay ||
					  !multiplayer_peer->is_server_relay_supported() ||
					  get_unique_id() == 1 || p_from != 1);
		_del_peer(peer);
	} break;
	case SYS_COMMAND_RELAY: {
		ERR_FAIL_COND(!server_relay ||
					  !multiplayer_peer->is_server_relay_supported());
		ERR_FAIL_COND(p_packet_len < SYS_CMD_SIZE + 1);
		const uint8_t* packet = p_packet + SYS_CMD_SIZE;
		int len = p_packet_len - SYS_CMD_SIZE;
		bool should_process = false;
		if (get_unique_id() == 1) { // I am the server.
			if (unlikely(peer > 0 && !connected_peers.has(peer))) {
				return;
			}
			// Send relay packet.
			relay_buffer->seek(0);
			relay_buffer->put_u8(NETWORK_COMMAND_SYS);
			relay_buffer->put_u8(SYS_COMMAND_RELAY);
			relay_buffer->put_32(p_from); // Set the source.
			relay_buffer->put_data(packet, len);
			const Vector<uint8_t> data = relay_buffer->get_data_array();
			multiplayer_peer->set_transfer_mode(p_mode);
			multiplayer_peer->set_transfer_channel(p_channel);
			if (peer > 0) {
				multiplayer_peer->set_target_peer(peer);
				_send(data.ptr(), relay_buffer->get_position());
			}
			else {
				for (const int& P : connected_peers) {
					if (P == p_from || P == -peer) {
						continue;
					}
					multiplayer_peer->set_target_peer(P);
					_send(data.ptr(), relay_buffer->get_position());
				}
				if (peer != -1) {
					should_process = true;
					peer = p_from;
				}
			}
		}
		else {
			ERR_FAIL_COND(p_from != 1); // Bug.
			should_process = true;
		}
		if (should_process) {
			remote_sender_id = peer;
			_process_packet(peer, packet, len);
			remote_sender_id = 0;
		}
	} break;
	default: {
		ERR_FAIL();
	}
	}
}

Error MultiplayerAPI::send_bytes(
	Vector<uint8_t> p_data, int p_to, PacketPeer::TransferMode p_mode, int p_channel)
{
	ERR_FAIL_COND_V_MSG(p_data.is_empty(), ERR_INVALID_DATA, "Trying to send an empty raw packet.");
	ERR_FAIL_COND_V_MSG(multiplayer_peer.is_null(), ERR_UNCONFIGURED,
		"Trying to send a raw packet while no multiplayer peer is active.");
	ERR_FAIL_COND_V_MSG(
		multiplayer_peer->get_connection_status() != PacketPeer::CONNECTION_CONNECTED,
		ERR_UNCONFIGURED,
		"Trying to send a raw packet via a multiplayer peer which is not connected.");

	if (packet_cache.size() < p_data.size() + 1) {
		packet_cache.resize(p_data.size() + 1);
	}

	const uint8_t* r = p_data.ptr();
	packet_cache.write[0] = NETWORK_COMMAND_RAW;
	memcpy(&packet_cache.write[1], &r[0], p_data.size());

	multiplayer_peer->set_transfer_channel(p_channel);
	multiplayer_peer->set_transfer_mode(p_mode);
	return send_command(p_to, packet_cache.ptr(), p_data.size() + 1);
}

Error MultiplayerAPI::send_auth(int p_to, Vector<uint8_t> p_data)
{
	ERR_FAIL_COND_V(multiplayer_peer.is_null() ||
						multiplayer_peer->get_connection_status() !=
							PacketPeer::CONNECTION_CONNECTED,
		ERR_UNCONFIGURED);
	return ERR_INVALID_PARAMETER;
}

Error MultiplayerAPI::complete_auth(int p_peer)
{
	ERR_FAIL_COND_V(multiplayer_peer.is_null() ||
						multiplayer_peer->get_connection_status() !=
							PacketPeer::CONNECTION_CONNECTED,
		ERR_UNCONFIGURED);
	return ERR_INVALID_PARAMETER;
}

void MultiplayerAPI::set_auth_timeout(double p_timeout)
{
	ERR_FAIL_COND_MSG(
		p_timeout < 0, "Timeout must be greater or equal to 0 (where 0 means no timeout)");
	auth_timeout = uint64_t(p_timeout * 1000);
}

double MultiplayerAPI::get_auth_timeout() const { return double(auth_timeout) / 1000.0; }

int MultiplayerAPI::get_unique_id()
{
	ERR_FAIL_COND_V_MSG(multiplayer_peer.is_null(), 0,
		"No multiplayer peer is assigned. Unable to get unique ID.");
	return multiplayer_peer->get_unique_id();
}

void MultiplayerAPI::disconnect_peer(int p_id)
{
	ERR_FAIL_COND_MSG(multiplayer_peer.is_null() ||
						  multiplayer_peer->get_connection_status() !=
							  PacketPeer::CONNECTION_CONNECTED,
		"MultiplayerPeer is not connected.");
	if (connected_peers.has(p_id)) {
		_del_peer(p_id);
	}
	multiplayer_peer->disconnect_peer(p_id);
}

void MultiplayerAPI::set_refuse_new_connections(bool p_refuse)
{
	ERR_FAIL_COND_MSG(multiplayer_peer.is_null(),
		"No multiplayer peer is assigned. Unable to set 'refuse_new_connections'.");
	multiplayer_peer->set_refuse_new_connections(p_refuse);
}

bool MultiplayerAPI::is_refusing_new_connections() const
{
	ERR_FAIL_COND_V_MSG(multiplayer_peer.is_null(), false,
		"No multiplayer peer is assigned. Unable to get 'refuse_new_connections'.");
	return multiplayer_peer->is_refusing_new_connections();
}

Vector<int> MultiplayerAPI::get_peer_ids()
{
	ERR_FAIL_COND_V_MSG(multiplayer_peer.is_null(), Vector<int>(),
		"No multiplayer peer is assigned. Assume no peers are connected.");

	Vector<int> ret;
	for (const int& E : connected_peers) {
		ret.push_back(E);
	}

	return ret;
}

Vector<int> MultiplayerAPI::get_authenticating_peer_ids() { return Vector<int>(); }

void MultiplayerAPI::set_allow_object_decoding(bool p_enable)
{
	allow_object_decoding = p_enable;
}

bool MultiplayerAPI::is_object_decoding_allowed() const
{
	return allow_object_decoding;
}

void MultiplayerAPI::set_server_relay_enabled(bool p_enabled)
{
	server_relay = p_enabled;
}

bool MultiplayerAPI::is_server_relay_enabled() const { return server_relay; }

void MultiplayerAPI::set_max_sync_packet_size(int p_size)
{
	ERR_FAIL_COND_MSG(p_size < 128, "Sync maximum packet size must be at least 128 bytes.");
	sync_mtu = p_size;
}

int MultiplayerAPI::get_max_sync_packet_size() const { return sync_mtu; }

void MultiplayerAPI::set_max_delta_packet_size(int p_size)
{
	ERR_FAIL_COND_MSG(p_size < 128, "Sync maximum packet size must be at least 128 bytes.");
	delta_mtu = p_size;
}

int MultiplayerAPI::get_max_delta_packet_size() const { return delta_mtu; }

void MultiplayerAPI::set_multiplayer_peer(const Ref<PacketPeer>& p_peer)
{
	if (p_peer == multiplayer_peer) {
		return;
	}
	ERR_FAIL_COND_MSG(p_peer.is_valid() && p_peer->get_connection_status() ==
											   PacketPeer::CONNECTION_DISCONNECTED,
		"Supplied MultiplayerPeer must be connecting or connected.");
	clear();
	multiplayer_peer = p_peer;
}

MultiplayerAPI::MultiplayerAPI()
{
	relay_buffer.instantiate(StreamPeer::KIND_BUFFER);
	set_multiplayer_peer(Ref<PacketPeer>(memnew(PacketPeer(PacketPeer::KIND_MULTIPLAYER_OFFLINE))));
}

MultiplayerAPI::~MultiplayerAPI()
{
	clear();
}

void MultiplayerAPI::_add_peer(int) {}

void MultiplayerAPI::_admit_peer(int) {}

void MultiplayerAPI::_process_packet(int, unsigned char const*, int) {}

void MultiplayerAPI::_process_raw(int, unsigned char const*, int) {}

void MultiplayerAPI::_del_peer(int) {}

void MultiplayerAPI::_update_status() {}

void MultiplayerAPI::clear()
{
	connected_peers.clear();
	packet_cache.clear();
	relay_buffer->clear();
}

Error MultiplayerAPI::poll() { return OK; }

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

void initialize_multiplayer_module(ModuleInitializationLevel p_level)
{
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		MultiplayerAPI::set_default_interface("MultiplayerAPI");
	}
}

void uninitialize_multiplayer_module(ModuleInitializationLevel p_level)
{
}

#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// MultiplayerSynchronizer
// ---------------------------------------------------------------------------

void MultiplayerSynchronizer::reset()
{
	net_id = 0;
	last_sync_usec = 0;
	last_inbound_sync = 0;
	last_watch_usec = 0;
	sync_started = false;
}

uint32_t MultiplayerSynchronizer::get_net_id() const { return net_id; }

void MultiplayerSynchronizer::set_net_id(uint32_t p_net_id) { net_id = p_net_id; }

bool MultiplayerSynchronizer::update_outbound_sync_time(uint64_t p_usec)
{
	if (last_sync_usec == p_usec) {
		// last_sync_usec has been updated in this frame.
		return true;
	}
	if (p_usec < last_sync_usec + sync_interval_usec) {
		// Too soon, should skip this synchronization frame.
		return false;
	}
	last_sync_usec = p_usec;
	return true;
}

bool MultiplayerSynchronizer::update_inbound_sync_time(uint16_t p_network_time)
{
	if (!sync_started) {
		sync_started = true;
	}
	else if (p_network_time <= last_inbound_sync && last_inbound_sync - p_network_time < 32767) {
		return false;
	}
	last_inbound_sync = p_network_time;
	return true;
}

PackedStringArray MultiplayerSynchronizer::get_configuration_warnings() const
{
	PackedStringArray warnings = Node::get_configuration_warnings();

	if (mode == MODE_SPAWNER) {
		if (spawn_path.is_empty() || !has_node(spawn_path)) {
			warnings.push_back(RTR("A valid NodePath must be set in the \"Spawn Path\" property in "
								   "order for MultiplayerSpawner to be able to spawn Nodes."));
		}
	}
	else {
		if (root_path.is_empty() || !has_node(root_path)) {
			warnings.push_back(
				RTR("A valid NodePath must be set in the \"Root Path\" property in order for "
					"MultiplayerSynchronizer to be able to synchronize properties."));
		}
	}

	return warnings;
}

bool MultiplayerSynchronizer::is_visibility_public() const { return peer_visibility.has(0); }

void MultiplayerSynchronizer::set_visibility_public(bool p_visible)
{
	set_visibility_for(0, p_visible);
}

void MultiplayerSynchronizer::set_visibility_for(int p_peer, bool p_visible)
{
	if (peer_visibility.has(p_peer) == p_visible) {
		return;
	}
	if (p_visible) {
		peer_visibility.insert(p_peer);
	}
	else {
		peer_visibility.erase(p_peer);
	}
	update_visibility(p_peer);
}

bool MultiplayerSynchronizer::get_visibility_for(int p_peer) const
{
	return peer_visibility.has(p_peer);
}

void MultiplayerSynchronizer::set_visibility_update_mode(VisibilityUpdateMode p_mode)
{
	visibility_update_mode = p_mode;
	_update_process();
}

MultiplayerSynchronizer::VisibilityUpdateMode
MultiplayerSynchronizer::get_visibility_update_mode() const
{
	return visibility_update_mode;
}

void MultiplayerSynchronizer::_notification(int p_what)
{
#ifdef TOOLS_ENABLED
	if (Engine::is_editor_hint()) {
		return;
	}
#endif
	if (mode == MODE_SPAWNER || root_path.is_empty()) {
		return;
	}

	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_start();
	} break;

	case NOTIFICATION_EXIT_TREE: {
		_stop();
	} break;

	case NOTIFICATION_INTERNAL_PROCESS:
	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		update_visibility(0);
	} break;
	}
}

void MultiplayerSynchronizer::set_replication_interval(double p_interval)
{
	ERR_FAIL_COND_MSG(
		p_interval < 0, "Interval must be greater or equal to 0 (where 0 means default)");
	sync_interval_usec = uint64_t(p_interval * 1000 * 1000);
}

double MultiplayerSynchronizer::get_replication_interval() const
{
	return double(sync_interval_usec) / 1000.0 / 1000.0;
}

void MultiplayerSynchronizer::set_delta_interval(double p_interval)
{
	ERR_FAIL_COND_MSG(
		p_interval < 0, "Interval must be greater or equal to 0 (where 0 means default)");
	delta_interval_usec = uint64_t(p_interval * 1000 * 1000);
}

double MultiplayerSynchronizer::get_delta_interval() const
{
	return double(delta_interval_usec) / 1000.0 / 1000.0;
}

void MultiplayerSynchronizer::set_replication_config(Ref<SceneReplicationConfig> p_config)
{
	replication_config = p_config;
}

Ref<SceneReplicationConfig> MultiplayerSynchronizer::get_replication_config()
{
	return replication_config;
}

NodePath MultiplayerSynchronizer::get_root_path() const { return root_path; }

void MultiplayerSynchronizer::set_multiplayer_authority(int p_peer_id, bool p_recursive)
{
	if (get_multiplayer_authority() == p_peer_id) {
		return;
	}
	_stop();
	Node::set_multiplayer_authority(p_peer_id, p_recursive);
	_start();
}

List<NodePath> MultiplayerSynchronizer::get_delta_properties(uint64_t p_indexes)
{
	List<NodePath> out;
	ERR_FAIL_COND_V(replication_config.is_null(), out);
	const List<NodePath> watch_props(replication_config->get_watch_properties());
	int idx = 0;
	for (const NodePath& prop : watch_props) {
		if ((p_indexes & (1ULL << idx++)) == 0) {
			continue;
		}
		out.push_back(prop);
	}
	return out;
}

SceneReplicationConfig* MultiplayerSynchronizer::get_replication_config_ptr() const
{
	return replication_config.ptr();
}

int MultiplayerSynchronizer::get_spawnable_scene_count() const { return spawnable_scenes.size(); }

String MultiplayerSynchronizer::get_spawnable_scene(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, (int)spawnable_scenes.size(), "");
	return spawnable_scenes[p_idx];
}

Vector<String> MultiplayerSynchronizer::_get_spawnable_scenes() const
{
	Vector<String> ss;
	ss.resize(spawnable_scenes.size());
	for (int i = 0; i < ss.size(); i++) {
		ss.write[i] = ResourceUID::path_to_uid(spawnable_scenes[i]);
	}
	return ss;
}

void MultiplayerSynchronizer::_set_spawnable_scenes(const Vector<String>& p_scenes)
{
	clear_spawnable_scenes();
	for (int i = 0; i < p_scenes.size(); i++) {
		add_spawnable_scene(p_scenes[i]);
	}
}

NodePath MultiplayerSynchronizer::get_spawn_path() const { return spawn_path; }

int MultiplayerSynchronizer::find_spawnable_scene_index_from_path(const String& p_scene) const
{
	for (uint32_t i = 0; i < spawnable_scenes.size(); i++) {
		if (spawnable_scenes[i] == p_scene) {
			return i;
		}
	}
	return INVALID_ID;
}

void MultiplayerSynchronizer::clear_spawnable_scenes() {}

void MultiplayerSynchronizer::add_spawnable_scene(const String&) {}

MultiplayerSynchronizer::MultiplayerSynchronizer()
{
	// Publicly visible by default.
	peer_visibility.insert(0);
}

void MultiplayerSynchronizer::update_visibility(int) {}

void MultiplayerSynchronizer::_stop() {}

void MultiplayerSynchronizer::_start() {}

void MultiplayerSynchronizer::_update_process() {}
#endif // defined(MODULE_MULTIPLAYER_ENABLED)

#if !defined(_3D_DISABLED) && !defined(XR_DISABLED)
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// XRNode3D
// ---------------------------------------------------------------------------

// XRNode3D is a node that has its transform updated by an XRTracker.
// Note that trackers are only available at runtime and only after an XRInterface registers one.
// So we bind by name and as long as a tracker isn't available, our node remains inactive.

void XRNode3D::set_mode(Mode p_mode)
{
	if (mode == p_mode) {
		return;
	}
	mode = p_mode;
	update_configuration_warnings();
}

void XRNode3D::set_tracker(const String& p_tracker_name)
{
	if (tracker.is_valid() && tracker->get_tracker_name() == p_tracker_name) {
		return;
	}

	_unbind_tracker();

	tracker_name = p_tracker_name;
	pose_name = SceneString(default_);

	_bind_tracker();

	update_configuration_warnings();
}

String XRNode3D::get_tracker() const { return tracker_name; }

void XRNode3D::set_pose_name(const String& p_pose_name)
{
	pose_name = p_pose_name;

	// Update pose if we are bound to a tracker with a valid pose
	Ref<XRPose> pose = get_pose();
	if (pose.is_valid()) {
		set_transform(pose->get_adjusted_transform());
	}
}

String XRNode3D::get_pose_name() const { return pose_name; }

void XRNode3D::set_show_when_tracked(bool p_show)
{
	show_when_tracked = p_show;

	_update_visibility();
}

bool XRNode3D::get_show_when_tracked() const { return show_when_tracked; }

bool XRNode3D::get_is_active() const
{
	if (tracker.is_null()) {
		return false;
	}
	else if (!tracker->has_pose(pose_name)) {
		return false;
	}
	else {
		return true;
	}
}

bool XRNode3D::get_has_tracking_data() const { return has_tracking_data; }

void XRNode3D::trigger_haptic_pulse(const String& p_action_name, double p_frequency,
	double p_amplitude, double p_duration_sec, double p_delay_sec)
{
	// TODO need to link trackers to the interface that registered them so we can call this on the
	// correct interface. For now this works fine as in 99% of the cases we only have our primary
	// interface active
	if (XRServer::is_initialized()) {
		Ref<XRInterface> xr_interface = XRServer::get_primary_interface();
		if (xr_interface.is_valid()) {
			xr_interface->trigger_haptic_pulse(
				p_action_name, tracker_name, p_frequency, p_amplitude, p_duration_sec, p_delay_sec);
		}
	}
}

Ref<XRPose> XRNode3D::get_pose()
{
	if (tracker.is_valid()) {
		return tracker->get_pose(pose_name);
	}
	else {
		return Ref<XRPose>();
	}
}

void XRNode3D::_bind_tracker()
{
	ERR_FAIL_COND(tracker.is_valid());

	if (XRServer::is_initialized()) {
		tracker = XRServer::get_tracker(tracker_name);
		if (tracker.is_null()) {
			return;
		}

		Ref<XRPose> pose = get_pose();
		if (pose.is_valid()) {
			set_transform(pose->get_adjusted_transform());
			_set_has_tracking_data(pose->get_has_tracking_data());
		}
		else {
			_set_has_tracking_data(false);
		}
	}
}

void XRNode3D::_unbind_tracker()
{
	if (tracker.is_valid()) {
		tracker.unref();
		_set_has_tracking_data(false);
	}
}

void XRNode3D::_changed_tracker(const String& p_tracker_name, int p_tracker_type)
{
	if (tracker_name == p_tracker_name) {
		// just in case unref our current tracker
		_unbind_tracker();

		// get our new tracker
		_bind_tracker();
	}
}

void XRNode3D::_removed_tracker(const String& p_tracker_name, int p_tracker_type)
{
	if (tracker_name == p_tracker_name) {
		// unref our tracker, it's no longer available
		_unbind_tracker();
	}
}

void XRNode3D::_pose_changed(const Ref<XRPose>& p_pose)
{
	if (p_pose.is_valid() && p_pose->get_name() == pose_name) {
		set_transform(p_pose->get_adjusted_transform());
		_set_has_tracking_data(p_pose->get_has_tracking_data());
	}
}

void XRNode3D::_pose_lost_tracking(const Ref<XRPose>& p_pose)
{
	if (p_pose.is_valid() && p_pose->get_name() == pose_name) {
		_set_has_tracking_data(false);
	}
}

void XRNode3D::_set_has_tracking_data(bool p_has_tracking_data)
{
	if (has_tracking_data != p_has_tracking_data) {
		has_tracking_data = p_has_tracking_data;
		_update_visibility();
	}
}

void XRNode3D::_update_visibility()
{
	// If configured, show or hide the node based on tracking data.
	if (show_when_tracked) {
		// Only react to this if we have a primary interface.
		if (XRServer::is_initialized()) {
			Ref<XRInterface> xr_interface = XRServer::get_primary_interface();
			if (xr_interface.is_valid()) {
				set_visible(has_tracking_data);
			}
		}
	}
}

void XRNode3D::_button_pressed(const String& p_name) {}

void XRNode3D::_button_released(const String& p_name) {}

void XRNode3D::_input_float_changed(const String& p_name, float p_value) {}

void XRNode3D::_input_vector2_changed(const String& p_name, Vector2 p_value) {}

void XRNode3D::_profile_changed(const String& p_role) {}

bool XRNode3D::is_button_pressed(const String& p_name) const
{
	if (tracker.is_null()) {
		return false;
	}
	return tracker->is_button_pressed(p_name);
}

XRTracker::InputValue XRNode3D::get_input(const String& p_name) const
{
	if (tracker.is_null()) {
		return XRTracker::InputValue();
	}
	return tracker->get_input(p_name);
}

float XRNode3D::get_float(const String& p_name) const
{
	if (tracker.is_null()) {
		return 0.0f;
	}
	return tracker->get_input_float(p_name);
}

Vector2 XRNode3D::get_vector2(const String& p_name) const
{
	if (tracker.is_null()) {
		return Vector2();
	}
	return tracker->get_input_vector2(p_name);
}

XRTracker::TrackerHand XRNode3D::get_tracker_hand() const
{
	if (tracker.is_null()) {
		return XRTracker::TRACKER_HAND_UNKNOWN;
	}

	return tracker->get_tracker_hand();
}

Vector3 XRNode3D::get_size() const { return size; }

Plane XRNode3D::get_plane() const
{
	Vector3 location = get_position();
	Basis orientation = get_transform().basis;

	Plane plane(orientation.get_column(1).normalized(), location);

	return plane;
}

PackedStringArray XRNode3D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node3D::get_configuration_warnings();

	if (is_visible() && is_inside_tree()) {
		const XROrigin3D* origin = node_as_xr_origin_3d(get_parent());
		if (origin == nullptr) {
			warnings.push_back(RTR("XRNode3D may not function as expected without an XROrigin3D node as its parent."));
		}
		if (tracker_name.is_empty()) {
			warnings.push_back(RTR("No tracker name is set."));
		}
		if (mode != MODE_ANCHOR && pose_name.is_empty()) {
			warnings.push_back(RTR("No pose is set."));
		}
	}

	if (get_physics_interpolation_mode() != Node::PHYSICS_INTERPOLATION_MODE_OFF) {
		warnings.push_back(RTR("XRNode3D should have physics_interpolation_mode set to OFF in order to avoid jitter."));
	}

	return warnings;
}

XRNode3D::XRNode3D(Mode p_mode) : mode(p_mode) {}

XRNode3D::~XRNode3D() { _unbind_tracker(); }

// ---------------------------------------------------------------------------
// XROrigin3D
// ---------------------------------------------------------------------------

Vector<XROrigin3D*> XROrigin3D::origin_nodes;

real_t XROrigin3D::get_world_scale() const
{
	ERR_FAIL_COND_V(!XRServer::is_initialized(), 1.0);

	return XRServer::get_world_scale();
}

void XROrigin3D::set_world_scale(real_t p_world_scale)
{
	ERR_FAIL_COND(!XRServer::is_initialized());

	XRServer::set_world_scale(p_world_scale);
}

void XROrigin3D::_set_current(bool p_enabled, bool p_update_others)
{
	// We run this logic even if current already equals p_enabled as we may have set this previously
	// before we entered our tree. This is then called a second time on NOTIFICATION_ENTER_TREE
	// where we actually process activating this origin node.
	current = p_enabled;

	if (!is_inside_tree() || Engine::is_editor_hint()) {
		return;
	}

	// Notify us of any transform changes
	set_notify_local_transform(current);
	set_notify_transform(current);

	// update XRServer with our current position
	if (current) {
		ERR_FAIL_COND(!XRServer::is_initialized());

		XRServer::set_world_origin(get_global_transform());

		if (is_physics_interpolated()) {
			set_process_internal(true);
		}
	}
	else if (is_physics_interpolated()) {
		set_process_internal(false);
	}

	// Check if we need to update our other origin nodes accordingly
	if (p_update_others) {
		if (current) {
			for (int i = 0; i < origin_nodes.size(); i++) {
				if (origin_nodes[i] != this && origin_nodes[i]->current) {
					origin_nodes[i]->_set_current(false, false);
				}
			}
		}
		else {
			// We no longer have a current origin so find the first one we can make current
			for (int i = 0; i < origin_nodes.size(); i++) {
				if (origin_nodes[i] != this) {
					origin_nodes[i]->_set_current(true, false);
					return; // we are done.
				}
			}
		}
	}
}

void XROrigin3D::set_current(bool p_enabled) { _set_current(p_enabled, true); }

bool XROrigin3D::is_current() const
{
	if (Engine::is_editor_hint()) {
		return current;
	}
	else {
		return current && is_inside_tree();
	}
}

void XROrigin3D::_physics_interpolated_changed()
{
	if (current && !Engine::is_editor_hint()) {
		set_process_internal(is_physics_interpolated());
	}
}

PackedStringArray XROrigin3D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (is_visible() && is_inside_tree()) {
		bool has_xr_camera = false;
		for (int i = 0; i < get_child_count(); i++) {
			const Camera3D* camera = node_as_camera_3d(get_child(i));
			if (camera && camera->is_xr_enabled()) {
				has_xr_camera = true;
				break;
			}
		}
		if (!has_xr_camera) {
			warnings.push_back(RTR("XROrigin3D requires an XR-enabled Camera3D child node."));
		}
	}
	return warnings;
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// XRBodyModifier3D
// ---------------------------------------------------------------------------

class Skeleton3D;

/**
	The XRBodyModifier3D node drives a body or hand skeleton using tracking
	data from an XRTracker instance.
 */

struct XRBodyModifier3DState {
	using JointData = Pair<int, int>;

	SkeletonModifier3DEnums::TargetMode target_mode = SkeletonModifier3DEnums::TARGET_BODY;
	String tracker_name = "/user/body_tracker";
	uint32_t body_update = SkeletonModifier3DEnums::BODY_UPDATE_UPPER_BODY | SkeletonModifier3DEnums::BODY_UPDATE_LOWER_BODY | SkeletonModifier3DEnums::BODY_UPDATE_HANDS;
	SkeletonModifier3DEnums::BoneUpdate bone_update = SkeletonModifier3DEnums::BONE_UPDATE_FULL;
	JointData body_joints[XRTracker::JOINT_MAX];
	JointData hand_joints[XRTracker::HAND_JOINT_MAX];

	bool has_stored_previous_transforms = false;
	Vector<Transform3D> previous_relative_transforms;
};

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

XRBodyModifier3DState *SkeletonModifier3D::_ensure_xr_body_state() const {
	if (!xr_state) {
		xr_state = memnew(XRBodyModifier3DState);
	}
	return xr_state;
}

void SkeletonModifier3D::_xr_cleanup() {
	if (xr_state) {
		memdelete(xr_state);
		xr_state = nullptr;
	}
}

SkeletonModifier3D::SkeletonModifier3D(TargetMode p_mode) {
	mod.kind = MODIFIER_XR_BODY;
	XRBodyModifier3DState *xs = _ensure_xr_body_state();
	xs->target_mode = p_mode;
	for (int i = 0; i < XRTracker::JOINT_MAX; i++) {
		xs->body_joints[i] = JointData(-1, -1);
	}
	for (int i = 0; i < XRTracker::HAND_JOINT_MAX; i++) {
		xs->hand_joints[i] = JointData(-1, -1);
	}
	if (p_mode == TARGET_HAND) {
		xs->tracker_name = "/user/hand_tracker/left";
	} else {
		xs->tracker_name = "/user/body_tracker";
	}
}

SkeletonModifier3D::TargetMode SkeletonModifier3D::get_target_mode() const {
	return _ensure_xr_body_state()->target_mode;
}

void SkeletonModifier3D::set_target_mode(TargetMode p_mode) {
	if (_ensure_xr_body_state()->target_mode == p_mode) {
		return;
	}
	_ensure_xr_body_state()->target_mode = p_mode;
	if (_ensure_xr_body_state()->target_mode == TARGET_HAND && _ensure_xr_body_state()->tracker_name == "/user/body_tracker") {
		_ensure_xr_body_state()->tracker_name = "/user/hand_tracker/left";
	} else if (_ensure_xr_body_state()->target_mode == TARGET_BODY && _ensure_xr_body_state()->tracker_name.begins_with("/user/hand_tracker")) {
		_ensure_xr_body_state()->tracker_name = "/user/body_tracker";
	}
	_ensure_xr_body_state()->has_stored_previous_transforms = false;
	_ensure_xr_body_state()->previous_relative_transforms.clear();
	if (is_inside_tree()) {
		_get_joint_data();
	}
	update_configuration_warnings();
}

void SkeletonModifier3D::set_tracker_name(const String &p_tracker_name) {
	_ensure_xr_body_state()->tracker_name = p_tracker_name;
	if (is_inside_tree()) {
		_get_joint_data();
	}
}

String SkeletonModifier3D::get_tracker_name() const {
	return _ensure_xr_body_state()->tracker_name;
}

void SkeletonModifier3D::set_body_tracker(const String &p_tracker_name) {
	set_tracker_name(p_tracker_name);
}

String SkeletonModifier3D::get_body_tracker() const {
	return _ensure_xr_body_state()->tracker_name;
}

void SkeletonModifier3D::set_hand_tracker(const String &p_tracker_name) {
	set_tracker_name(p_tracker_name);
}

String SkeletonModifier3D::get_hand_tracker() const {
	return _ensure_xr_body_state()->tracker_name;
}

void SkeletonModifier3D::set_body_update(uint32_t p_body_update) {
	_ensure_xr_body_state()->body_update = p_body_update;
	if (is_inside_tree()) {
		_get_joint_data();
	}
}

uint32_t SkeletonModifier3D::get_body_update() const {
	return _ensure_xr_body_state()->body_update;
}

void SkeletonModifier3D::set_bone_update(BoneUpdate p_bone_update) {
	ERR_FAIL_INDEX(p_bone_update, BONE_UPDATE_MAX);
	_ensure_xr_body_state()->bone_update = p_bone_update;
}

SkeletonModifier3D::BoneUpdate SkeletonModifier3D::get_bone_update() const {
	return _ensure_xr_body_state()->bone_update;
}

PackedStringArray SkeletonModifier3D::_xr_get_configuration_warnings() const {
	PackedStringArray warnings;
	if (_ensure_xr_body_state()->tracker_name.is_empty()) {
		warnings.push_back(RTR("No XR tracker name specified."));
	}
	return warnings;
}

void SkeletonModifier3D::_xr_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			_get_joint_data();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			for (int i = 0; i < XRTracker::JOINT_MAX; i++) {
				_ensure_xr_body_state()->body_joints[i].first = -1;
				_ensure_xr_body_state()->body_joints[i].second = -1;
			}
			for (int i = 0; i < XRTracker::HAND_JOINT_MAX; i++) {
				_ensure_xr_body_state()->hand_joints[i].first = -1;
				_ensure_xr_body_state()->hand_joints[i].second = -1;
			}
			_ensure_xr_body_state()->has_stored_previous_transforms = false;
			_ensure_xr_body_state()->previous_relative_transforms.clear();
		} break;
		default:
			break;
	}
}

void SkeletonModifier3D::_tracker_changed(const String &p_tracker_name, int p_tracker_type) {
	(void)p_tracker_type;
	if (_ensure_xr_body_state()->tracker_name == p_tracker_name) {
		_get_joint_data();
	}
}

void SkeletonModifier3D::_xr_skeleton_changed(Skeleton3D *p_old, Skeleton3D *p_new) {
	(void)p_old;
	(void)p_new;
	_ensure_xr_body_state()->has_stored_previous_transforms = false;
	_ensure_xr_body_state()->previous_relative_transforms.clear();
	_get_joint_data();
}

void SkeletonModifier3D::_get_joint_data() {
	if (_ensure_xr_body_state()->target_mode == TARGET_HAND) {
		_get_hand_joint_data();
	} else {
		_get_body_joint_data();
	}
}

void SkeletonModifier3D::_get_body_joint_data() {
	for (int i = 0; i < XRTracker::JOINT_MAX; i++) {
		_ensure_xr_body_state()->body_joints[i].first = -1;
		_ensure_xr_body_state()->body_joints[i].second = -1;
	}

	const Skeleton3D *skeleton = get_skeleton();
	if (!skeleton) {
		return;
	}

	static const char *const bone_names[XRTracker::JOINT_MAX] = {
		"Root",
		// Upper body.
		"Hips",
		"Spine",
		"Chest",
		"UpperChest",
		"Neck",
		"Head",
		"HeadTip",
		"LeftShoulder",
		"LeftUpperArm",
		"LeftLowerArm",
		"RightShoulder",
		"RightUpperArm",
		"RightLowerArm",
		// Lower body.
		"LeftUpperLeg",
		"LeftLowerLeg",
		"LeftFoot",
		"LeftToes",
		"RightUpperLeg",
		"RightLowerLeg",
		"RightFoot",
		"RightToes",
		// Left hand.
		"LeftHand",
		"LeftPalm",
		"LeftWrist",
		"LeftThumbMetacarpal",
		"LeftThumbProximal",
		"LeftThumbDistal",
		"LeftThumbTip",
		"LeftIndexMetacarpal",
		"LeftIndexProximal",
		"LeftIndexIntermediate",
		"LeftIndexDistal",
		"LeftIndexTip",
		"LeftMiddleMetacarpal",
		"LeftMiddleProximal",
		"LeftMiddleIntermediate",
		"LeftMiddleDistal",
		"LeftMiddleTip",
		"LeftRingMetacarpal",
		"LeftRingProximal",
		"LeftRingIntermediate",
		"LeftRingDistal",
		"LeftRingTip",
		"LeftLittleMetacarpal",
		"LeftLittleProximal",
		"LeftLittleIntermediate",
		"LeftLittleDistal",
		"LeftLittleTip",
		// Right hand.
		"RightHand",
		"RightPalm",
		"RightWrist",
		"RightThumbMetacarpal",
		"RightThumbProximal",
		"RightThumbDistal",
		"RightThumbTip",
		"RightIndexMetacarpal",
		"RightIndexProximal",
		"RightIndexIntermediate",
		"RightIndexDistal",
		"RightIndexTip",
		"RightMiddleMetacarpal",
		"RightMiddleProximal",
		"RightMiddleIntermediate",
		"RightMiddleDistal",
		"RightMiddleTip",
		"RightRingMetacarpal",
		"RightRingProximal",
		"RightRingIntermediate",
		"RightRingDistal",
		"RightRingTip",
		"RightLittleMetacarpal",
		"RightLittleProximal",
		"RightLittleIntermediate",
		"RightLittleDistal",
		"RightLittleTip",
		// Extra joints.
		"LowerChest",
		"LeftScapula",
		"LeftWristTwist",
		"RightScapula",
		"RightWristTwist",
		"LeftFootTwist",
		"LeftHeel",
		"LeftMiddleFoot",
		"RightFootTwist",
		"RightHeel",
		"RightMiddleFoot",
	};

	int bones[XRTracker::JOINT_MAX];
	for (int i = 0; i < XRTracker::JOINT_MAX; i++) {
		bones[i] = -1;
	}

	bones[XRTracker::JOINT_ROOT] = skeleton->find_bone(bone_names[XRTracker::JOINT_ROOT]);

	if (_ensure_xr_body_state()->body_update & BODY_UPDATE_UPPER_BODY) {
		for (int i = XRTracker::JOINT_HIPS; i <= XRTracker::JOINT_RIGHT_LOWER_ARM; i++) {
			bones[i] = skeleton->find_bone(bone_names[i]);
		}
		bones[XRTracker::JOINT_LOWER_CHEST] = skeleton->find_bone(bone_names[XRTracker::JOINT_LOWER_CHEST]);
		bones[XRTracker::JOINT_LEFT_SCAPULA] = skeleton->find_bone(bone_names[XRTracker::JOINT_LEFT_SCAPULA]);
		bones[XRTracker::JOINT_LEFT_WRIST_TWIST] = skeleton->find_bone(bone_names[XRTracker::JOINT_LEFT_WRIST_TWIST]);
		bones[XRTracker::JOINT_RIGHT_SCAPULA] = skeleton->find_bone(bone_names[XRTracker::JOINT_RIGHT_SCAPULA]);
		bones[XRTracker::JOINT_RIGHT_WRIST_TWIST] = skeleton->find_bone(bone_names[XRTracker::JOINT_RIGHT_WRIST_TWIST]);
	}

	if (_ensure_xr_body_state()->body_update & BODY_UPDATE_LOWER_BODY) {
		for (int i = XRTracker::JOINT_LEFT_UPPER_LEG; i <= XRTracker::JOINT_RIGHT_TOES; i++) {
			bones[i] = skeleton->find_bone(bone_names[i]);
		}
		bones[XRTracker::JOINT_LEFT_FOOT_TWIST] = skeleton->find_bone(bone_names[XRTracker::JOINT_LEFT_FOOT_TWIST]);
		bones[XRTracker::JOINT_LEFT_HEEL] = skeleton->find_bone(bone_names[XRTracker::JOINT_LEFT_HEEL]);
		bones[XRTracker::JOINT_LEFT_MIDDLE_FOOT] = skeleton->find_bone(bone_names[XRTracker::JOINT_LEFT_MIDDLE_FOOT]);
		bones[XRTracker::JOINT_RIGHT_FOOT_TWIST] = skeleton->find_bone(bone_names[XRTracker::JOINT_RIGHT_FOOT_TWIST]);
		bones[XRTracker::JOINT_RIGHT_HEEL] = skeleton->find_bone(bone_names[XRTracker::JOINT_RIGHT_HEEL]);
		bones[XRTracker::JOINT_RIGHT_MIDDLE_FOOT] = skeleton->find_bone(bone_names[XRTracker::JOINT_RIGHT_MIDDLE_FOOT]);
	}

	if (_ensure_xr_body_state()->body_update & BODY_UPDATE_HANDS) {
		for (int i = XRTracker::JOINT_LEFT_HAND; i <= XRTracker::JOINT_RIGHT_PINKY_FINGER_TIP; i++) {
			bones[i] = skeleton->find_bone(bone_names[i]);
		}
	}

	for (int i = 0; i < XRTracker::JOINT_MAX; i++) {
		const int b = bones[i];
		if (b == -1) {
			continue;
		}
		_ensure_xr_body_state()->body_joints[i].first = b;
		int parent_bone = skeleton->get_bone_parent(b);
		while (parent_bone != -1) {
			bool found = false;
			for (int j = 0; j < XRTracker::JOINT_MAX; j++) {
				if (bones[j] == parent_bone) {
					_ensure_xr_body_state()->body_joints[i].second = j;
					found = true;
					break;
				}
			}
			if (found) {
				break;
			}
			parent_bone = skeleton->get_bone_parent(parent_bone);
		}
	}
}

void SkeletonModifier3D::_get_hand_joint_data() {
	for (int i = 0; i < XRTracker::HAND_JOINT_MAX; i++) {
		_ensure_xr_body_state()->hand_joints[i].first = -1;
		_ensure_xr_body_state()->hand_joints[i].second = -1;
	}

	const Skeleton3D *skeleton = get_skeleton();
	if (!skeleton) {
		return;
	}

	static const char *const left_hand_names[XRTracker::HAND_JOINT_MAX] = {
		"LeftPalm",
		"LeftHand",
		"LeftThumbMetacarpal",
		"LeftThumbProximal",
		"LeftThumbDistal",
		"LeftThumbTip",
		"LeftIndexMetacarpal",
		"LeftIndexProximal",
		"LeftIndexIntermediate",
		"LeftIndexDistal",
		"LeftIndexTip",
		"LeftMiddleMetacarpal",
		"LeftMiddleProximal",
		"LeftMiddleIntermediate",
		"LeftMiddleDistal",
		"LeftMiddleTip",
		"LeftRingMetacarpal",
		"LeftRingProximal",
		"LeftRingIntermediate",
		"LeftRingDistal",
		"LeftRingTip",
		"LeftLittleMetacarpal",
		"LeftLittleProximal",
		"LeftLittleIntermediate",
		"LeftLittleDistal",
		"LeftLittleTip",
	};

	static const char *const right_hand_names[XRTracker::HAND_JOINT_MAX] = {
		"RightPalm",
		"RightHand",
		"RightThumbMetacarpal",
		"RightThumbProximal",
		"RightThumbDistal",
		"RightThumbTip",
		"RightIndexMetacarpal",
		"RightIndexProximal",
		"RightIndexIntermediate",
		"RightIndexDistal",
		"RightIndexTip",
		"RightMiddleMetacarpal",
		"RightMiddleProximal",
		"RightMiddleIntermediate",
		"RightMiddleDistal",
		"RightMiddleTip",
		"RightRingMetacarpal",
		"RightRingProximal",
		"RightRingIntermediate",
		"RightRingDistal",
		"RightRingTip",
		"RightLittleMetacarpal",
		"RightLittleProximal",
		"RightLittleIntermediate",
		"RightLittleDistal",
		"RightLittleTip",
	};

	const bool is_right = _ensure_xr_body_state()->tracker_name.contains("right");
	const char *const *names = is_right ? right_hand_names : left_hand_names;

	int bones[XRTracker::HAND_JOINT_MAX];
	for (int i = 0; i < XRTracker::HAND_JOINT_MAX; i++) {
		bones[i] = skeleton->find_bone(names[i]);
	}

	for (int i = 0; i < XRTracker::HAND_JOINT_MAX; i++) {
		const int b = bones[i];
		if (b == -1) {
			continue;
		}
		_ensure_xr_body_state()->hand_joints[i].first = b;
		int parent_bone = skeleton->get_bone_parent(b);
		while (parent_bone != -1) {
			bool found = false;
			for (int j = 0; j < XRTracker::HAND_JOINT_MAX; j++) {
				if (bones[j] == parent_bone) {
					_ensure_xr_body_state()->hand_joints[i].second = j;
					found = true;
					break;
				}
			}
			if (found) {
				break;
			}
			parent_bone = skeleton->get_bone_parent(parent_bone);
		}
	}
}

void SkeletonModifier3D::_xr_process_modification(double p_delta) {
	(void)p_delta;
	Skeleton3D *skeleton = get_skeleton();
	if (!skeleton || !XRServer::is_initialized()) {
		return;
	}

	if (_ensure_xr_body_state()->target_mode == TARGET_HAND) {
		_process_hand_modification(skeleton);
	} else {
		_process_body_modification(skeleton);
	}
}

void SkeletonModifier3D::_process_body_modification(Skeleton3D *p_skeleton) {
	const Ref<XRTracker> tracker = XRServer::get_tracker(_ensure_xr_body_state()->tracker_name);
	if (tracker.is_null() || tracker->get_tracker_type() != XRServer::TRACKER_BODY || !tracker->get_has_tracking_data()) {
		return;
	}

	const float ss = p_skeleton->get_motion_scale();
	Transform3D transforms[XRTracker::JOINT_MAX];
	Transform3D inv_transforms[XRTracker::JOINT_MAX];
	bool valid[XRTracker::JOINT_MAX] = {};

	for (int joint = 0; joint < XRTracker::JOINT_MAX; joint++) {
		uint32_t flags = tracker->get_joint_flags(static_cast<XRTracker::Joint>(joint));
		if ((flags & XRTracker::JOINT_FLAG_ORIENTATION_VALID) && (flags & XRTracker::JOINT_FLAG_POSITION_VALID)) {
			valid[joint] = true;
			transforms[joint] = tracker->get_joint_transform(static_cast<XRTracker::Joint>(joint));
			transforms[joint].origin *= ss;
			inv_transforms[joint] = transforms[joint].inverse();
		}
	}

	if (!valid[XRTracker::JOINT_ROOT]) {
		return;
	}

	for (int joint = 0; joint < XRTracker::JOINT_MAX; joint++) {
		const int b = _ensure_xr_body_state()->body_joints[joint].first;
		if (b == -1 || !valid[joint]) {
			continue;
		}
		const int parent_joint = _ensure_xr_body_state()->body_joints[joint].second;
		Transform3D rel_transform;
		if (parent_joint != -1 && valid[parent_joint]) {
			rel_transform = inv_transforms[parent_joint] * transforms[joint];
		} else {
			rel_transform = transforms[joint];
		}

		p_skeleton->set_bone_pose_rotation(b, Quaternion(rel_transform.basis));
		if (_ensure_xr_body_state()->bone_update == BONE_UPDATE_FULL) {
			p_skeleton->set_bone_pose_position(b, rel_transform.origin);
		}
	}
}

void SkeletonModifier3D::_process_hand_modification(Skeleton3D *p_skeleton) {
	const Ref<XRTracker> tracker = XRServer::get_tracker(_ensure_xr_body_state()->tracker_name);
	if (tracker.is_null() || tracker->get_tracker_type() != XRServer::TRACKER_HAND) {
		return;
	}

	if (!tracker->get_has_tracking_data()) {
		if (!_ensure_xr_body_state()->has_stored_previous_transforms) {
			return;
		}
		for (int joint = 0; joint < XRTracker::HAND_JOINT_MAX; joint++) {
			const int b = _ensure_xr_body_state()->hand_joints[joint].first;
			if (b == -1) {
				continue;
			}
			p_skeleton->set_bone_pose_rotation(b, Quaternion(_ensure_xr_body_state()->previous_relative_transforms[joint].basis));
			if (_ensure_xr_body_state()->bone_update == BONE_UPDATE_FULL) {
				p_skeleton->set_bone_pose_position(b, _ensure_xr_body_state()->previous_relative_transforms[joint].origin);
			}
		}
		return;
	}

	const float ss = p_skeleton->get_motion_scale();
	Transform3D transforms[XRTracker::HAND_JOINT_MAX];
	Transform3D inv_transforms[XRTracker::HAND_JOINT_MAX];
	bool valid[XRTracker::HAND_JOINT_MAX] = {};

	_ensure_xr_body_state()->previous_relative_transforms.resize(XRTracker::HAND_JOINT_MAX);

	for (int joint = 0; joint < XRTracker::HAND_JOINT_MAX; joint++) {
		uint32_t flags = tracker->get_hand_joint_flags(static_cast<XRTracker::HandJoint>(joint));
		if (flags & XRTracker::HAND_JOINT_FLAG_ORIENTATION_VALID) {
			valid[joint] = true;
			transforms[joint] = tracker->get_hand_joint_transform(static_cast<XRTracker::HandJoint>(joint));
			transforms[joint].origin *= ss;
			inv_transforms[joint] = transforms[joint].inverse();
		}
	}

	if (!valid[XRTracker::HAND_JOINT_WRIST]) {
		return;
	}

	const Transform3D skel_inv = p_skeleton->get_global_transform_interpolated().affine_inverse();

	for (int joint = 0; joint < XRTracker::HAND_JOINT_MAX; joint++) {
		const int b = _ensure_xr_body_state()->hand_joints[joint].first;
		if (b == -1 || !valid[joint]) {
			continue;
		}
		const int parent_joint = _ensure_xr_body_state()->hand_joints[joint].second;
		Transform3D rel_transform;
		if (parent_joint != -1 && valid[parent_joint]) {
			rel_transform = inv_transforms[parent_joint] * transforms[joint];
		} else {
			rel_transform = skel_inv * transforms[joint];
		}

		_ensure_xr_body_state()->previous_relative_transforms.write[joint] = rel_transform;
		p_skeleton->set_bone_pose_rotation(b, Quaternion(rel_transform.basis));
		if (_ensure_xr_body_state()->bone_update == BONE_UPDATE_FULL) {
			p_skeleton->set_bone_pose_position(b, rel_transform.origin);
		}
	}

	_ensure_xr_body_state()->has_stored_previous_transforms = true;
}

#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

// ---------------------------------------------------------------------------
// XRFaceModifier3D
// ---------------------------------------------------------------------------

/**
	The XRFaceModifier3D node drives the blend shapes of a MeshInstance3D
	with facial expressions from an XRFaceTracking instance.

	The blend shapes provided by the mesh are interrogated, and used to
	deduce an optimal mapping from the Unified Expressions blend shapes
	provided by the	XRFaceTracking instance to drive the face.
 */

class XRFaceModifier3D final : public Node3D {

private:
	String tracker_name = "/user/face_tracker";
	NodePath target;

	// Map from XRFaceTracker blend shape index to mesh blend shape index.
	RBMap<int, int> blend_mapping;

	MeshInstance3D *get_mesh_instance() const;
	void _get_blend_data();
	void _update_face_blends() const;

protected:

public:
	void set_face_tracker(const String &p_tracker_name);
	String get_face_tracker() const;

	void set_target(const NodePath &p_target);
	NodePath get_target() const;

	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(XRFaceModifier3D, Node3D)
};

// This method takes the name of a mesh blend shape and returns the
// corresponding XRFaceTracker blend shape. If no match is
// found then the function returns -1.
static int find_face_blend_shape(const String& p_name)
{
	// Entry for blend shape name table.
	using blend_map_entry = Pair<int, FixedArray<const char*, 4>>;

	// Table of blend shape names.
	//
	// This table consists of the XRFaceTracker blend shape and
	// the corresponding names (lowercase and no underscore) of:
	// - The Unified Expression blend shape name.
	// - The ARKit blend shape name (if present and different).
	// - The SRanipal blend shape name (if present and different).
	// - The Meta blend shape name (if present and different).
	static constexpr blend_map_entry blend_map[] = {
		{XRTracker::FT_EYE_LOOK_OUT_RIGHT,
			{"eyelookoutright", "eyerightright", "eyeslookoutr"}},
		{XRTracker::FT_EYE_LOOK_IN_RIGHT, {"eyelookinright", "eyerightleft", "eyeslookinr"}},
		{XRTracker::FT_EYE_LOOK_UP_RIGHT, {"eyelookupright", "eyerightlookup", "eyeslookupr"}},
		{XRTracker::FT_EYE_LOOK_DOWN_RIGHT,
			{"eyelookdownright", "eyerightlookdown", "eyeslookdownr"}},
		{XRTracker::FT_EYE_LOOK_OUT_LEFT, {"eyelookoutleft", "eyeleftleft", "eyeslookoutl"}},
		{XRTracker::FT_EYE_LOOK_IN_LEFT, {"eyelookinleft", "eyeleftright", "eyeslookinl"}},
		{XRTracker::FT_EYE_LOOK_UP_LEFT, {"eyelookupleft", "eyeleftlookup", "eyeslookupl"}},
		{XRTracker::FT_EYE_LOOK_DOWN_LEFT,
			{"eyelookdownleft", "eyeleftlookdown", "eyeslookdownl"}},
		{XRTracker::FT_EYE_CLOSED_RIGHT,
			{"eyeclosedright", "eyeblinkright", "eyerightblink", "eyesclosedr"}},
		{XRTracker::FT_EYE_CLOSED_LEFT,
			{"eyeclosedleft", "eyeblinkleft", "eyeleftblink", "eyesclosedl"}},
		{XRTracker::FT_EYE_SQUINT_RIGHT, {"eyesquintright", "eyessquintr"}},
		{XRTracker::FT_EYE_SQUINT_LEFT, {"eyesquintleft", "eyessquintl"}},
		{XRTracker::FT_EYE_WIDE_RIGHT, {"eyewideright", "eyerightwide", "eyeswidenr"}},
		{XRTracker::FT_EYE_WIDE_LEFT, {"eyewideleft", "eyeleftwide", "eyeswidenl"}},
		{XRTracker::FT_EYE_DILATION_RIGHT, {"eyedilationright", "eyerightdilation"}},
		{XRTracker::FT_EYE_DILATION_LEFT, {"eyedilationleft", "eyeleftdilation"}},
		{XRTracker::FT_EYE_CONSTRICT_RIGHT, {"eyeconstrictright", "eyerightconstrict"}},
		{XRTracker::FT_EYE_CONSTRICT_LEFT, {"eyeconstrictleft", "eyeleftconstrict"}},
		{XRTracker::FT_BROW_PINCH_RIGHT, {"browpinchright"}},
		{XRTracker::FT_BROW_PINCH_LEFT, {"browpinchleft"}},
		{XRTracker::FT_BROW_LOWERER_RIGHT, {"browlowererright"}},
		{XRTracker::FT_BROW_LOWERER_LEFT, {"browlowererleft"}},
		{XRTracker::FT_BROW_INNER_UP_RIGHT, {"browinnerupright", "innerbrowraiserr"}},
		{XRTracker::FT_BROW_INNER_UP_LEFT, {"browinnerupleft", "innerbrowraiserl"}},
		{XRTracker::FT_BROW_OUTER_UP_RIGHT, {"browouterupright", "outerbrowraiserr"}},
		{XRTracker::FT_BROW_OUTER_UP_LEFT, {"browouterupleft", "outerbrowraiserl"}},
		{XRTracker::FT_NOSE_SNEER_RIGHT, {"nosesneerright", "nosewrinklerr"}},
		{XRTracker::FT_NOSE_SNEER_LEFT, {"nosesneerleft", "nosewrinklerl"}},
		{XRTracker::FT_NASAL_DILATION_RIGHT, {"nasaldilationright"}},
		{XRTracker::FT_NASAL_DILATION_LEFT, {"nasaldilationleft"}},
		{XRTracker::FT_NASAL_CONSTRICT_RIGHT, {"nasalconstrictright"}},
		{XRTracker::FT_NASAL_CONSTRICT_LEFT, {"nasalconstrictleft"}},
		{XRTracker::FT_CHEEK_SQUINT_RIGHT, {"cheeksquintright", "cheekraiserr"}},
		{XRTracker::FT_CHEEK_SQUINT_LEFT, {"cheeksquintleft", "cheekraiserl"}},
		{XRTracker::FT_CHEEK_PUFF_RIGHT, {"cheekpuffright", "cheekpuffr"}},
		{XRTracker::FT_CHEEK_PUFF_LEFT, {"cheekpuffleft", "cheekpuffl"}},
		{XRTracker::FT_CHEEK_SUCK_RIGHT, {"cheeksuckright", "cheeksuckr"}},
		{XRTracker::FT_CHEEK_SUCK_LEFT, {"cheeksuckleft", "cheeksuckl"}},
		{XRTracker::FT_JAW_OPEN, {"jawopen", "jawdrop"}},
		{XRTracker::FT_MOUTH_CLOSED,
			{"mouthclosed", "mouthclose", "mouthapeshape", "lipstoward"}},
		{XRTracker::FT_JAW_RIGHT, {"jawright", "jawsidewaysright"}},
		{XRTracker::FT_JAW_LEFT, {"jawleft", "jawsidewaysleft"}},
		{XRTracker::FT_JAW_FORWARD, {"jawforward", "jawthrust"}},
		{XRTracker::FT_JAW_BACKWARD, {"jawbackward"}},
		{XRTracker::FT_JAW_CLENCH, {"jawclench"}},
		{XRTracker::FT_JAW_MANDIBLE_RAISE, {"jawmandibleraise"}},
		{XRTracker::FT_LIP_SUCK_UPPER_RIGHT, {"lipsuckupperright", "lipsuckrt"}},
		{XRTracker::FT_LIP_SUCK_UPPER_LEFT, {"lipsuckupperleft", "lipsucklt"}},
		{XRTracker::FT_LIP_SUCK_LOWER_RIGHT, {"lipsucklowerright", "lipsuckrb"}},
		{XRTracker::FT_LIP_SUCK_LOWER_LEFT, {"lipsucklowerleft", "lipsucklb"}},
		{XRTracker::FT_LIP_SUCK_CORNER_RIGHT, {"lipsuckcornerright"}},
		{XRTracker::FT_LIP_SUCK_CORNER_LEFT, {"lipsuckcornerleft"}},
		{XRTracker::FT_LIP_FUNNEL_UPPER_RIGHT, {"lipfunnelupperright", "lipfunnelerrt"}},
		{XRTracker::FT_LIP_FUNNEL_UPPER_LEFT, {"lipfunnelupperleft", "lipfunnelerlt"}},
		{XRTracker::FT_LIP_FUNNEL_LOWER_RIGHT, {"lipfunnellowerright", "lipsuckrb"}},
		{XRTracker::FT_LIP_FUNNEL_LOWER_LEFT, {"lipfunnellowerleft", "lipsucklb"}},
		{XRTracker::FT_LIP_PUCKER_UPPER_RIGHT, {"lippuckerupperright"}},
		{XRTracker::FT_LIP_PUCKER_UPPER_LEFT, {"lippuckerupperleft"}},
		{XRTracker::FT_LIP_PUCKER_LOWER_RIGHT, {"lippuckerlowerright"}},
		{XRTracker::FT_LIP_PUCKER_LOWER_LEFT, {"lippuckerlowerleft"}},
		{XRTracker::FT_MOUTH_UPPER_UP_RIGHT, {"mouthupperupright", "upperlipraiserr"}},
		{XRTracker::FT_MOUTH_UPPER_UP_LEFT, {"mouthupperupleft", "upperlipraiserl"}},
		{XRTracker::FT_MOUTH_LOWER_DOWN_RIGHT,
			{"mouthlowerdownright", "mouthlowerupright", "lowerlipdepressorr"}},
		{XRTracker::FT_MOUTH_LOWER_DOWN_LEFT,
			{"mouthlowerdownleft", "mouthlowerupleft", "lowerlipdepressorl"}},
		{XRTracker::FT_MOUTH_UPPER_DEEPEN_RIGHT, {"mouthupperdeepenright"}},
		{XRTracker::FT_MOUTH_UPPER_DEEPEN_LEFT, {"mouthupperdeepenleft"}},
		{XRTracker::FT_MOUTH_UPPER_RIGHT, {"mouthupperright"}},
		{XRTracker::FT_MOUTH_UPPER_LEFT, {"mouthupperleft"}},
		{XRTracker::FT_MOUTH_LOWER_RIGHT, {"mouthlowerright"}},
		{XRTracker::FT_MOUTH_LOWER_LEFT, {"mouthlowerleft"}},
		{XRTracker::FT_MOUTH_CORNER_PULL_RIGHT, {"mouthcornerpullright"}},
		{XRTracker::FT_MOUTH_CORNER_PULL_LEFT, {"mouthcornerpullleft"}},
		{XRTracker::FT_MOUTH_CORNER_SLANT_RIGHT, {"mouthcornerslantright"}},
		{XRTracker::FT_MOUTH_CORNER_SLANT_LEFT, {"mouthcornerslantleft"}},
		{XRTracker::FT_MOUTH_FROWN_RIGHT, {"mouthfrownright", "lipcornerdepressorr"}},
		{XRTracker::FT_MOUTH_FROWN_LEFT, {"mouthfrownleft", "lipcornerdepressorl"}},
		{XRTracker::FT_MOUTH_STRETCH_RIGHT, {"mouthstretchright", "lipstretcherr"}},
		{XRTracker::FT_MOUTH_STRETCH_LEFT, {"mouthstretchleft", "lipstretcherl"}},
		{XRTracker::FT_MOUTH_DIMPLE_RIGHT,
			{"mouthdimplerright", "mouthdimpleright", "dimplerr"}},
		{XRTracker::FT_MOUTH_DIMPLE_LEFT, {"mouthdimplerleft", "mouthdimpleleft", "dimplerl"}},
		{XRTracker::FT_MOUTH_RAISER_UPPER,
			{"mouthraiserupper", "mouthshrugupper", "chinraisert"}},
		{XRTracker::FT_MOUTH_RAISER_LOWER,
			{"mouthraiserlower", "mouthshruglower", "mouthloweroverlay", "chinraiserb"}},
		{XRTracker::FT_MOUTH_PRESS_RIGHT, {"mouthpressright", "lippressorr"}},
		{XRTracker::FT_MOUTH_PRESS_LEFT, {"mouthpressleft", "lippressorl"}},
		{XRTracker::FT_MOUTH_TIGHTENER_RIGHT, {"mouthtightenerright", "liptightenerr"}},
		{XRTracker::FT_MOUTH_TIGHTENER_LEFT, {"mouthtightenerleft", "liptightenerl"}},
		{XRTracker::FT_TONGUE_OUT, {"tongueout", "tonguelongstep2"}},
		{XRTracker::FT_TONGUE_UP, {"tongueup"}},
		{XRTracker::FT_TONGUE_DOWN, {"tonguedown"}},
		{XRTracker::FT_TONGUE_RIGHT, {"tongueright"}},
		{XRTracker::FT_TONGUE_LEFT, {"tongueleft"}},
		{XRTracker::FT_TONGUE_ROLL, {"tongueroll"}},
		{XRTracker::FT_TONGUE_BLEND_DOWN, {"tongueblenddown"}},
		{XRTracker::FT_TONGUE_CURL_UP, {"tonguecurlup"}},
		{XRTracker::FT_TONGUE_SQUISH, {"tonguesquish"}},
		{XRTracker::FT_TONGUE_FLAT, {"tongueflat"}},
		{XRTracker::FT_TONGUE_TWIST_RIGHT, {"tonguetwistright"}},
		{XRTracker::FT_TONGUE_TWIST_LEFT, {"tonguetwistleft"}},
		{XRTracker::FT_SOFT_PALATE_CLOSE, {"softpalateclose"}},
		{XRTracker::FT_THROAT_SWALLOW, {"throatswallow"}},
		{XRTracker::FT_NECK_FLEX_RIGHT, {"neckflexright"}},
		{XRTracker::FT_NECK_FLEX_LEFT, {"neckflexleft"}},
		{XRTracker::FT_EYE_CLOSED, {"eyeclosed"}}, {XRTracker::FT_EYE_WIDE, {"eyewide"}},
		{XRTracker::FT_EYE_SQUINT, {"eyesquint"}},
		{XRTracker::FT_EYE_DILATION, {"eyedilation"}},
		{XRTracker::FT_EYE_CONSTRICT, {"eyeconstrict"}},
		{XRTracker::FT_BROW_DOWN_RIGHT, {"browdownright", "browlowererr"}},
		{XRTracker::FT_BROW_DOWN_LEFT, {"browdownleft", "browlowererl"}},
		{XRTracker::FT_BROW_DOWN, {"browdown"}},
		{XRTracker::FT_BROW_UP_RIGHT, {"browupright"}},
		{XRTracker::FT_BROW_UP_LEFT, {"browupleft"}}, {XRTracker::FT_BROW_UP, {"browup"}},
		{XRTracker::FT_NOSE_SNEER, {"nosesneer"}},
		{XRTracker::FT_NASAL_DILATION, {"nasaldilation"}},
		{XRTracker::FT_NASAL_CONSTRICT, {"nasalconstrict"}},
		{XRTracker::FT_CHEEK_PUFF, {"cheekpuff"}},
		{XRTracker::FT_CHEEK_SUCK, {"cheeksuck"}},
		{XRTracker::FT_CHEEK_SQUINT, {"cheeksquint"}},
		{XRTracker::FT_LIP_SUCK_UPPER, {"lipsuckupper", "mouthrollupper", "mouthupperinside"}},
		{XRTracker::FT_LIP_SUCK_LOWER, {"lipsucklower", "mouthrolllower", "mouthlowerinside"}},
		{XRTracker::FT_LIP_SUCK, {"lipsuck"}},
		{XRTracker::FT_LIP_FUNNEL_UPPER, {"lipfunnelupper", "mouthupperoverturn"}},
		{XRTracker::FT_LIP_FUNNEL_LOWER, {"lipfunnellower", "mouthloweroverturn"}},
		{XRTracker::FT_LIP_FUNNEL, {"lipfunnel", "mouthfunnel"}},
		{XRTracker::FT_LIP_PUCKER_UPPER, {"lippuckerupper"}},
		{XRTracker::FT_LIP_PUCKER_LOWER, {"lippuckerlower"}},
		{XRTracker::FT_LIP_PUCKER, {"lippucker", "mouthpucker", "mouthpout"}},
		{XRTracker::FT_MOUTH_UPPER_UP, {"mouthupperup"}},
		{XRTracker::FT_MOUTH_LOWER_DOWN, {"mouthlowerdown"}},
		{XRTracker::FT_MOUTH_OPEN, {"mouthopen"}},
		{XRTracker::FT_MOUTH_RIGHT, {"mouthright"}},
		{XRTracker::FT_MOUTH_LEFT, {"mouthleft"}},
		{XRTracker::FT_MOUTH_SMILE_RIGHT, {"mouthsmileright", "lipcornerpullerr"}},
		{XRTracker::FT_MOUTH_SMILE_LEFT, {"mouthsmileleft", "lipcornerpullerl"}},
		{XRTracker::FT_MOUTH_SMILE, {"mouthsmile"}},
		{XRTracker::FT_MOUTH_SAD_RIGHT, {"mouthsadright"}},
		{XRTracker::FT_MOUTH_SAD_LEFT, {"mouthsadleft"}},
		{XRTracker::FT_MOUTH_SAD, {"mouthsad"}},
		{XRTracker::FT_MOUTH_STRETCH, {"mouthstretch"}},
		{XRTracker::FT_MOUTH_DIMPLE, {"mouthdimple"}},
		{XRTracker::FT_MOUTH_TIGHTENER, {"mouthtightener"}},
		{XRTracker::FT_MOUTH_PRESS, {"mouthpress"}}};

	// Convert the name to lower-case and strip non-alphanumeric characters.
	const String name = String(p_name).to_lower().remove_char('_');

	// Iterate through the blend map.
	for (const blend_map_entry& entry : blend_map) {
		for (const char* n : entry.second) {
			if (n == nullptr) {
				break;
			}

			if (name == n) {
				return entry.first;
			}
		}
	}

	// Blend shape not found.
	return -1;
}

// This method adds all the identified XRFaceTracker blend shapes of
// the mesh to the p_blend_mapping map. The map is indexed by the
// XRFaceTracker blend shape, and the value is the index of the mesh
// blend shape.
static void identify_face_blend_shapes(RBMap<int, int>& p_blend_mapping, const Ref<Mesh>& mesh)
{
	// Find all blend shapes.
	const int count = mesh->get_blend_shape_count();
	for (int i = 0; i < count; i++) {
		const int blend = find_face_blend_shape(mesh->get_blend_shape_name(i));
		if (blend >= 0) {
			p_blend_mapping[blend] = i;
		}
	}
}

// This method removes any unified blend shapes from the p_blend_mapping map
// if all the individual blend shapes are found and going to be driven.
static void remove_driven_unified_blend_shapes(RBMap<int, int>& p_blend_mapping)
{
	// Entry for unified blend table.
	using unified_blend_entry = Pair<int, FixedArray<int, 4>>;

	// Table of unified blend shapes.
	//
	// This table consists of:
	// - The XRFaceTracker unified blend shape.
	// - The individual blend shapes that make up the unified blend shape.
	static constexpr unified_blend_entry unified_blends[] = {
		{XRTracker::FT_EYE_CLOSED,
			{XRTracker::FT_EYE_CLOSED_RIGHT, XRTracker::FT_EYE_CLOSED_LEFT, -1, -1}},
		{XRTracker::FT_EYE_WIDE,
			{XRTracker::FT_EYE_WIDE_RIGHT, XRTracker::FT_EYE_WIDE_LEFT, -1, -1}},
		{XRTracker::FT_EYE_SQUINT,
			{XRTracker::FT_EYE_SQUINT_RIGHT, XRTracker::FT_EYE_SQUINT_LEFT, -1, -1}},
		{XRTracker::FT_EYE_DILATION,
			{XRTracker::FT_EYE_DILATION_RIGHT, XRTracker::FT_EYE_DILATION_LEFT, -1, -1}},
		{XRTracker::FT_EYE_CONSTRICT,
			{XRTracker::FT_EYE_CONSTRICT_RIGHT, XRTracker::FT_EYE_CONSTRICT_LEFT, -1, -1}},
		{XRTracker::FT_BROW_DOWN_RIGHT,
			{XRTracker::FT_BROW_LOWERER_RIGHT, XRTracker::FT_BROW_PINCH_RIGHT, -1, -1}},
		{XRTracker::FT_BROW_DOWN_LEFT,
			{XRTracker::FT_BROW_LOWERER_LEFT, XRTracker::FT_BROW_PINCH_LEFT, -1, -1}},
		{XRTracker::FT_BROW_DOWN,
			{XRTracker::FT_BROW_LOWERER_RIGHT, XRTracker::FT_BROW_PINCH_RIGHT,
				XRTracker::FT_BROW_LOWERER_LEFT, XRTracker::FT_BROW_PINCH_LEFT}},
		{XRTracker::FT_BROW_UP_RIGHT,
			{XRTracker::FT_BROW_INNER_UP_RIGHT, XRTracker::FT_BROW_OUTER_UP_RIGHT, -1, -1}},
		{XRTracker::FT_BROW_UP_LEFT,
			{XRTracker::FT_BROW_INNER_UP_LEFT, XRTracker::FT_BROW_OUTER_UP_LEFT, -1, -1}},
		{XRTracker::FT_BROW_UP,
			{XRTracker::FT_BROW_INNER_UP_RIGHT, XRTracker::FT_BROW_OUTER_UP_RIGHT,
				XRTracker::FT_BROW_INNER_UP_LEFT, XRTracker::FT_BROW_OUTER_UP_LEFT}},
		{XRTracker::FT_NOSE_SNEER,
			{XRTracker::FT_NOSE_SNEER_RIGHT, XRTracker::FT_NOSE_SNEER_LEFT, -1, -1}},
		{XRTracker::FT_NASAL_DILATION, {XRTracker::FT_NASAL_DILATION_RIGHT,
											   XRTracker::FT_NASAL_DILATION_LEFT, -1, -1}},
		{XRTracker::FT_NASAL_CONSTRICT, {XRTracker::FT_NASAL_CONSTRICT_RIGHT,
												XRTracker::FT_NASAL_CONSTRICT_LEFT, -1, -1}},
		{XRTracker::FT_CHEEK_PUFF,
			{XRTracker::FT_CHEEK_PUFF_RIGHT, XRTracker::FT_CHEEK_PUFF_LEFT, -1, -1}},
		{XRTracker::FT_CHEEK_SUCK,
			{XRTracker::FT_CHEEK_SUCK_RIGHT, XRTracker::FT_CHEEK_SUCK_LEFT, -1, -1}},
		{XRTracker::FT_CHEEK_SQUINT,
			{XRTracker::FT_CHEEK_SQUINT_RIGHT, XRTracker::FT_CHEEK_SQUINT_LEFT, -1, -1}},
		{XRTracker::FT_LIP_SUCK_UPPER, {XRTracker::FT_LIP_SUCK_UPPER_RIGHT,
											   XRTracker::FT_LIP_SUCK_UPPER_LEFT, -1, -1}},
		{XRTracker::FT_LIP_SUCK_LOWER, {XRTracker::FT_LIP_SUCK_LOWER_RIGHT,
											   XRTracker::FT_LIP_SUCK_LOWER_LEFT, -1, -1}},
		{XRTracker::FT_LIP_SUCK,
			{XRTracker::FT_LIP_SUCK_UPPER_RIGHT, XRTracker::FT_LIP_SUCK_UPPER_LEFT,
				XRTracker::FT_LIP_SUCK_LOWER_RIGHT, XRTracker::FT_LIP_SUCK_LOWER_LEFT}},
		{XRTracker::FT_LIP_FUNNEL_UPPER, {XRTracker::FT_LIP_FUNNEL_UPPER_RIGHT,
												 XRTracker::FT_LIP_FUNNEL_UPPER_LEFT, -1, -1}},
		{XRTracker::FT_LIP_FUNNEL_LOWER, {XRTracker::FT_LIP_FUNNEL_LOWER_RIGHT,
												 XRTracker::FT_LIP_FUNNEL_LOWER_LEFT, -1, -1}},
		{XRTracker::FT_LIP_FUNNEL,
			{XRTracker::FT_LIP_FUNNEL_UPPER_RIGHT, XRTracker::FT_LIP_FUNNEL_UPPER_LEFT,
				XRTracker::FT_LIP_FUNNEL_LOWER_RIGHT, XRTracker::FT_LIP_FUNNEL_LOWER_LEFT}},
		{XRTracker::FT_LIP_PUCKER_UPPER, {XRTracker::FT_LIP_PUCKER_UPPER_RIGHT,
												 XRTracker::FT_LIP_PUCKER_UPPER_LEFT, -1, -1}},
		{XRTracker::FT_LIP_PUCKER_LOWER, {XRTracker::FT_LIP_PUCKER_LOWER_RIGHT,
												 XRTracker::FT_LIP_PUCKER_LOWER_LEFT, -1, -1}},
		{XRTracker::FT_LIP_PUCKER,
			{XRTracker::FT_LIP_PUCKER_UPPER_RIGHT, XRTracker::FT_LIP_PUCKER_UPPER_LEFT,
				XRTracker::FT_LIP_PUCKER_LOWER_RIGHT, XRTracker::FT_LIP_PUCKER_LOWER_LEFT}},
		{XRTracker::FT_MOUTH_UPPER_UP, {XRTracker::FT_MOUTH_UPPER_UP_RIGHT,
											   XRTracker::FT_MOUTH_UPPER_UP_LEFT, -1, -1}},
		{XRTracker::FT_MOUTH_LOWER_DOWN, {XRTracker::FT_MOUTH_LOWER_DOWN_RIGHT,
												 XRTracker::FT_MOUTH_LOWER_DOWN_LEFT, -1, -1}},
		{XRTracker::FT_MOUTH_OPEN,
			{XRTracker::FT_MOUTH_UPPER_UP_RIGHT, XRTracker::FT_MOUTH_UPPER_UP_LEFT,
				XRTracker::FT_MOUTH_LOWER_DOWN_RIGHT, XRTracker::FT_MOUTH_LOWER_DOWN_LEFT}},
		{XRTracker::FT_MOUTH_RIGHT,
			{XRTracker::FT_MOUTH_UPPER_RIGHT, XRTracker::FT_MOUTH_LOWER_RIGHT, -1, -1}},
		{XRTracker::FT_MOUTH_LEFT,
			{XRTracker::FT_MOUTH_UPPER_LEFT, XRTracker::FT_MOUTH_LOWER_LEFT, -1, -1}},
		{XRTracker::FT_MOUTH_SMILE_RIGHT,
			{XRTracker::FT_MOUTH_CORNER_PULL_RIGHT, XRTracker::FT_MOUTH_CORNER_SLANT_RIGHT,
				-1, -1}},
		{XRTracker::FT_MOUTH_SMILE_LEFT,
			{XRTracker::FT_MOUTH_CORNER_PULL_LEFT, XRTracker::FT_MOUTH_CORNER_SLANT_LEFT,
				-1, -1}},
		{XRTracker::FT_MOUTH_SMILE,
			{XRTracker::FT_MOUTH_CORNER_PULL_RIGHT, XRTracker::FT_MOUTH_CORNER_SLANT_RIGHT,
				XRTracker::FT_MOUTH_CORNER_PULL_LEFT,
				XRTracker::FT_MOUTH_CORNER_SLANT_LEFT}},
		{XRTracker::FT_MOUTH_SAD_RIGHT,
			{XRTracker::FT_MOUTH_FROWN_RIGHT, XRTracker::FT_MOUTH_STRETCH_RIGHT, -1, -1}},
		{XRTracker::FT_MOUTH_SAD_LEFT,
			{XRTracker::FT_MOUTH_FROWN_LEFT, XRTracker::FT_MOUTH_STRETCH_LEFT, -1, -1}},
		{XRTracker::FT_MOUTH_SAD,
			{XRTracker::FT_MOUTH_FROWN_RIGHT, XRTracker::FT_MOUTH_STRETCH_RIGHT,
				XRTracker::FT_MOUTH_FROWN_LEFT, XRTracker::FT_MOUTH_STRETCH_LEFT}},
		{XRTracker::FT_MOUTH_STRETCH,
			{XRTracker::FT_MOUTH_STRETCH_RIGHT, XRTracker::FT_MOUTH_STRETCH_LEFT, -1, -1}},
		{XRTracker::FT_MOUTH_DIMPLE,
			{XRTracker::FT_MOUTH_DIMPLE_RIGHT, XRTracker::FT_MOUTH_DIMPLE_LEFT, -1, -1}},
		{XRTracker::FT_MOUTH_TIGHTENER, {XRTracker::FT_MOUTH_TIGHTENER_RIGHT,
												XRTracker::FT_MOUTH_TIGHTENER_LEFT, -1, -1}},
		{XRTracker::FT_MOUTH_PRESS,
			{XRTracker::FT_MOUTH_PRESS_RIGHT, XRTracker::FT_MOUTH_PRESS_LEFT, -1, -1}}};

	// Remove unified blend shapes if individual blend shapes are found.
	for (const unified_blend_entry& entry : unified_blends) {
		// Check if all individual blend shapes are found.
		bool found = true;
		for (const int i : entry.second) {
			if (i >= 0 && !p_blend_mapping.find(i)) {
				found = false;
				break;
			}
		}

		// If all individual blend shapes are found then remove the unified blend shape.
		if (found) {
			p_blend_mapping.erase(entry.first);
		}
	}
}

void XRFaceModifier3D::set_face_tracker(const String& p_tracker_name)
{
	tracker_name = p_tracker_name;
	if (is_inside_tree()) {
		_get_blend_data();
	}
}

String XRFaceModifier3D::get_face_tracker() const { return tracker_name; }

void XRFaceModifier3D::set_target(const NodePath& p_target)
{
	target = p_target;

	if (is_inside_tree()) {
		_get_blend_data();
	}
}

NodePath XRFaceModifier3D::get_target() const { return target; }

void XRFaceModifier3D::_get_blend_data()
{
	// This method constructs the blend mapping from the XRFaceTracker
	// blend shapes to the available blend shapes of the target mesh. It does this
	// by:
	//
	// 1. Identifying the blend shapes of the target mesh and identifying what
	//    XRFaceTracker blend shape they correspond to. The results are
	//    placed in the blend_mapping map.
	// 2. Prevent over-driving facial blend-shapes by removing any unified blend
	//    shapes from the map if all the individual blend shapes are already
	//    found and going to be driven.

	blend_mapping.clear();

	const MeshInstance3D* mesh_instance = get_mesh_instance();
	if (!mesh_instance) {
		return;
	}

	const Ref<Mesh> mesh = mesh_instance->get_mesh();
	if (mesh.is_null()) {
		return;
	}

	identify_face_blend_shapes(blend_mapping, mesh);

	remove_driven_unified_blend_shapes(blend_mapping);
}

void XRFaceModifier3D::_update_face_blends() const
{
	if (!XRServer::is_initialized()) {
		return;
	}

	const Ref<XRTracker> tracker = XRServer::get_tracker(tracker_name);
	if (tracker.is_null() || tracker->get_tracker_type() != XRServer::TRACKER_FACE) {
		return;
	}

	MeshInstance3D* mesh_instance = get_mesh_instance();
	if (!mesh_instance) {
		return;
	}

	const PackedFloat32Array weights = tracker->get_blend_shapes();

	for (const KeyValue<int, int>& it : blend_mapping) {
		mesh_instance->set_blend_shape_value(it.value, weights[it.key]);
	}
}

void XRFaceModifier3D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_get_blend_data();
		set_process_internal(true);
	} break;
	case NOTIFICATION_EXIT_TREE: {
		set_process_internal(false);
		blend_mapping.clear();
	} break;
	case NOTIFICATION_INTERNAL_PROCESS: {
		_update_face_blends();
	} break;
	default: {
	} break;
	}
}

MeshInstance3D* XRFaceModifier3D::get_mesh_instance() const { return nullptr; }
#endif // !defined(_3D_DISABLED) && !defined(XR_DISABLED)
// 3D Scene Modules (GLTF, FBX, CSG, GridMap, MeshOptimizer)
// ---------------------------------------------------------------------------

#ifndef _3D_DISABLED
#include "core/version_generated.gen.h"


#include "core/version_generated.gen.h"

#if defined(MODULE_CSG_ENABLED)
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.hh" // Only used for debug collision shapes.
#endif											// PHYSICS_3D_DISABLED

#ifdef DEV_ENABLED
#endif // DEV_ENABLED

#ifndef NAVIGATION_3D_DISABLED
#include "servers/display/display_server.hh"
#endif // NAVIGATION_3D_DISABLED

#include <cfloat> // FLT_EPSILON
#include <manifold/manifold.h>

#ifndef NAVIGATION_3D_DISABLED
RID CSGShape3D::_navmesh_source_geometry_parser;

#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_3D_DISABLED

bool CSGShape3D::is_using_collision() const { return use_collision; }

void CSGShape3D::set_collision_layer(uint32_t p_layer)
{
	collision_layer = p_layer;
	if (root_collision_body.is_valid()) {
		PhysicsServer3D::body_set_collision_layer(root_collision_body, p_layer);
	}
}

uint32_t CSGShape3D::get_collision_layer() const { return collision_layer; }

void CSGShape3D::set_collision_mask(uint32_t p_mask)
{
	collision_mask = p_mask;
	if (root_collision_body.is_valid()) {
		PhysicsServer3D::body_set_collision_mask(root_collision_body, p_mask);
	}
}

uint32_t CSGShape3D::get_collision_mask() const { return collision_mask; }

void CSGShape3D::set_collision_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t layer = get_collision_layer();
	if (p_value) {
		layer |= 1 << (p_layer_number - 1);
	}
	else {
		layer &= ~(1 << (p_layer_number - 1));
	}
	set_collision_layer(layer);
}

bool CSGShape3D::get_collision_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_layer() & (1 << (p_layer_number - 1));
}

void CSGShape3D::set_collision_mask_value(int p_layer_number, bool p_value)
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

bool CSGShape3D::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

RID CSGShape3D::_get_root_collision_instance() const
{
	if (root_collision_body.is_valid()) {
		return root_collision_body;
	}
	else if (parent_shape) {
		return parent_shape->_get_root_collision_instance();
	}

	return RID();
}

void CSGShape3D::set_collision_priority(real_t p_priority)
{
	collision_priority = p_priority;
	if (root_collision_body.is_valid()) {
		PhysicsServer3D::body_set_collision_priority(
			root_collision_body, p_priority);
	}
}

real_t CSGShape3D::get_collision_priority() const { return collision_priority; }
#endif // PHYSICS_3D_DISABLED

bool CSGShape3D::is_autosmooth() const { return autosmooth; }

void CSGShape3D::set_smoothing_angle(const float p_angle)
{
	smoothing_angle = p_angle;
	_make_dirty();
}

float CSGShape3D::get_smoothing_angle() const { return smoothing_angle; }

bool CSGShape3D::is_root_shape() const { return !parent_shape; }

#ifndef DISABLE_DEPRECATED
void CSGShape3D::set_snap(float p_snap)
{
	if (snap == p_snap) {
		return;
	}

	snap = p_snap;
	_make_dirty();
}

float CSGShape3D::get_snap() const { return snap; }
#endif // DISABLE_DEPRECATED

enum ManifoldProperty
{
	MANIFOLD_PROPERTY_POSITION_X = 0,
	MANIFOLD_PROPERTY_POSITION_Y,
	MANIFOLD_PROPERTY_POSITION_Z,
	MANIFOLD_PROPERTY_INVERT,
	MANIFOLD_PROPERTY_SMOOTH_GROUP,
	MANIFOLD_PROPERTY_UV_X_0,
	MANIFOLD_PROPERTY_UV_Y_0,
	MANIFOLD_PROPERTY_MAX
};

static void _unpack_manifold(const manifold::Manifold& p_manifold,
	const HashMap<int32_t, Ref<Material>>& p_mesh_materials, CSGBrush* r_mesh_merge)
{
	manifold::MeshGL64 mesh = p_manifold.GetMeshGL64();

	constexpr int32_t order[3] = {0, 2, 1};

	for (size_t run_i = 0; run_i < mesh.runIndex.size() - 1; run_i++) {
		uint32_t original_id = -1;
		if (run_i < mesh.runOriginalID.size()) {
			original_id = mesh.runOriginalID[run_i];
		}

		Ref<Material> material;
		if (p_mesh_materials.has(original_id)) {
			material = p_mesh_materials[original_id];
		}
		// Find or reserve a material ID in the brush.
		int32_t material_id = r_mesh_merge->second.find(material);
		if (material_id == -1) {
			material_id = r_mesh_merge->second.size();
			r_mesh_merge->second.push_back(material);
		}

		size_t begin = mesh.runIndex[run_i];
		size_t end = mesh.runIndex[run_i + 1];
		for (size_t vert_i = begin; vert_i < end; vert_i += 3) {
			CSGBrushFace face;
			tuple_get<5>(face) = material_id;
			int32_t first_property_index = mesh.triVerts[vert_i + order[0]];
			tuple_get<3>(face) = mesh.vertProperties[first_property_index * mesh.numProp +
											  MANIFOLD_PROPERTY_SMOOTH_GROUP] > 0.5f;
			tuple_get<4>(face) = mesh.vertProperties[first_property_index * mesh.numProp +
											  MANIFOLD_PROPERTY_INVERT] > 0.5f;

			for (int32_t tri_order_i = 0; tri_order_i < 3; tri_order_i++) {
				int32_t property_i = mesh.triVerts[vert_i + order[tri_order_i]];
				ERR_FAIL_COND_MSG(property_i * mesh.numProp >= mesh.vertProperties.size(),
					"Invalid index into vertex properties");
				tuple_get<0>(face)[tri_order_i] = Vector3(
					mesh.vertProperties[property_i * mesh.numProp + MANIFOLD_PROPERTY_POSITION_X],
					mesh.vertProperties[property_i * mesh.numProp + MANIFOLD_PROPERTY_POSITION_Y],
					mesh.vertProperties[property_i * mesh.numProp + MANIFOLD_PROPERTY_POSITION_Z]);
				tuple_get<1>(face)[tri_order_i] = Vector2(
					mesh.vertProperties[property_i * mesh.numProp + MANIFOLD_PROPERTY_UV_X_0],
					mesh.vertProperties[property_i * mesh.numProp + MANIFOLD_PROPERTY_UV_Y_0]);
			}
			r_mesh_merge->first.push_back(face);
		}
	}

	csg_brush_regen_face_aabbs(*r_mesh_merge);
}

#ifdef DEV_ENABLED
static String _export_meshgl_as_json(const manifold::MeshGL64& p_mesh)
{
	Dictionary mesh_dict;
	mesh_dict["numProp"] = p_mesh.numProp;

	Array vert_properties;
	for (const double& val : p_mesh.vertProperties) {
		vert_properties.append(val);
	}
	mesh_dict["vertProperties"] = vert_properties;

	Array tri_verts;
	for (const uint64_t& val : p_mesh.triVerts) {
		tri_verts.append(val);
	}
	mesh_dict["triVerts"] = tri_verts;

	Array merge_from_vert;
	for (const uint64_t& val : p_mesh.mergeFromVert) {
		merge_from_vert.append(val);
	}
	mesh_dict["mergeFromVert"] = merge_from_vert;

	Array merge_to_vert;
	for (const uint64_t& val : p_mesh.mergeToVert) {
		merge_to_vert.append(val);
	}
	mesh_dict["mergeToVert"] = merge_to_vert;

	Array run_index;
	for (const uint64_t& val : p_mesh.runIndex) {
		run_index.append(val);
	}
	mesh_dict["runIndex"] = run_index;

	Array run_original_id;
	for (const uint32_t& val : p_mesh.runOriginalID) {
		run_original_id.append(val);
	}
	mesh_dict["runOriginalID"] = run_original_id;

	Array run_transform;
	for (const double& val : p_mesh.runTransform) {
		run_transform.append(val);
	}
	mesh_dict["runTransform"] = run_transform;

	Array face_id;
	for (const uint64_t& val : p_mesh.faceID) {
		face_id.append(val);
	}
	mesh_dict["faceID"] = face_id;

	Array halfedge_tangent;
	for (const double& val : p_mesh.halfedgeTangent) {
		halfedge_tangent.append(val);
	}
	mesh_dict["halfedgeTangent"] = halfedge_tangent;

	mesh_dict["tolerance"] = p_mesh.tolerance;

	String json_string = JSON::stringify(mesh_dict);
	return json_string;
}
#endif // DEV_ENABLED

static void _pack_manifold(const CSGBrush* const p_mesh_merge, manifold::Manifold& r_manifold,
	HashMap<int32_t, Ref<Material>>& p_mesh_materials, CSGShape3D* p_csg_shape)
{
	ERR_FAIL_NULL_MSG(p_mesh_merge, "p_mesh_merge is null");
	ERR_FAIL_NULL_MSG(p_csg_shape, "p_shape is null");
	HashMap<uint32_t, Vector<CSGBrushFace>> faces_by_material;
	for (int face_i = 0; face_i < p_mesh_merge->first.size(); face_i++) {
		const CSGBrushFace& face = p_mesh_merge->first[face_i];
		faces_by_material[tuple_get<5>(face)].push_back(face);
	}

	manifold::MeshGL64 mesh;
	mesh.numProp = MANIFOLD_PROPERTY_MAX;
	mesh.runOriginalID.reserve(faces_by_material.size());
	mesh.runIndex.reserve(faces_by_material.size() + 1);
	mesh.vertProperties.reserve(p_mesh_merge->first.size() * 3 * MANIFOLD_PROPERTY_MAX);

	// Make a run of triangles for each material.
	for (const KeyValue<uint32_t, Vector<CSGBrushFace>>& E : faces_by_material) {
		const uint32_t material_id = E.key;
		const Vector<CSGBrushFace>& faces = E.value;
		mesh.runIndex.push_back(mesh.triVerts.size());

		// Associate the material with an ID.
		uint32_t reserved_id = r_manifold.ReserveIDs(1);
		mesh.runOriginalID.push_back(reserved_id);
		Ref<Material> material;
		if (material_id < p_mesh_merge->second.size()) {
			material = p_mesh_merge->second[material_id];
		}

		p_mesh_materials.insert(reserved_id, material);
		for (const CSGBrushFace& face : faces) {
			for (int32_t tri_order_i = 0; tri_order_i < 3; tri_order_i++) {
				constexpr int32_t order[3] = {0, 2, 1};
				int i = order[tri_order_i];

				mesh.triVerts.push_back(mesh.vertProperties.size() / MANIFOLD_PROPERTY_MAX);

				size_t begin = mesh.vertProperties.size();
				mesh.vertProperties.resize(mesh.vertProperties.size() + MANIFOLD_PROPERTY_MAX);
				// Add the vertex properties.
				// Use CSGBrush constants rather than push_back for clarity.
				double* vert = &mesh.vertProperties[begin];
				vert[MANIFOLD_PROPERTY_POSITION_X] = tuple_get<0>(face)[i].x;
				vert[MANIFOLD_PROPERTY_POSITION_Y] = tuple_get<0>(face)[i].y;
				vert[MANIFOLD_PROPERTY_POSITION_Z] = tuple_get<0>(face)[i].z;
				vert[MANIFOLD_PROPERTY_UV_X_0] = tuple_get<1>(face)[i].x;
				vert[MANIFOLD_PROPERTY_UV_Y_0] = tuple_get<1>(face)[i].y;
				vert[MANIFOLD_PROPERTY_SMOOTH_GROUP] = tuple_get<3>(face) ? 1.0f : 0.0f;
				vert[MANIFOLD_PROPERTY_INVERT] = tuple_get<4>(face) ? 1.0f : 0.0f;
			}
		}
	}
	// runIndex needs an explicit end value.
	mesh.runIndex.push_back(mesh.triVerts.size());
	mesh.tolerance = 2 * FLT_EPSILON;
	ERR_FAIL_COND_MSG(
		mesh.vertProperties.size() % mesh.numProp != 0, "Invalid vertex properties size.");
	mesh.Merge();
#ifdef DEV_ENABLED
	print_verbose(_export_meshgl_as_json(mesh));
#endif // DEV_ENABLED
	r_manifold = manifold::Manifold(mesh);
}


static void _generate_tangents_unindexed(float* p_tangents, size_t p_count,
	const Vector3* p_positions, const Vector3* p_normals, const Vector2* p_uvs)
{
	ERR_FAIL_COND_MSG(
		!SurfaceTool::generate_tangents_func, "Meshoptimizer library is not initialized.");
	ERR_FAIL_COND(p_count % 3 != 0);

	if (p_count == 0) {
		return;
	}


	// We can't operate on input arrays directly because in double-precision builds, vectors use
	// double components So we convert the inputs to single precision floats before generating
	// tangents.
	using TangentVertex = SurfaceTool::TangentVertex;
	LocalVector<TangentVertex> tangent_vertices;
	tangent_vertices.resize(p_count);

	for (size_t i = 0; i < p_count; i++) {
		TangentVertex& tangent_vertex = tangent_vertices[i];

		tangent_vertex.position[0] = p_positions[i].x;
		tangent_vertex.position[1] = p_positions[i].y;
		tangent_vertex.position[2] = p_positions[i].z;
		tangent_vertex.normal[0] = p_normals[i].x;
		tangent_vertex.normal[1] = p_normals[i].y;
		tangent_vertex.normal[2] = p_normals[i].z;
		tangent_vertex.uv[0] = p_uvs[i].x;
		tangent_vertex.uv[1] = p_uvs[i].y;
	}

	SurfaceTool::generate_tangents_func(p_tangents, nullptr, p_count,
		tangent_vertices.ptr()->position, p_count, sizeof(TangentVertex),
		tangent_vertices.ptr()->normal, sizeof(TangentVertex), tangent_vertices.ptr()->uv,
		sizeof(TangentVertex), 0);
}

Ref<ArrayMesh> CSGShape3D::bake_static_mesh()
{
	Ref<ArrayMesh> baked_mesh;
	if (is_root_shape() && root_mesh.is_valid()) {
		baked_mesh = root_mesh;
	}
	return baked_mesh;
}

#ifndef PHYSICS_3D_DISABLED
Vector<Vector3> CSGShape3D::_get_brush_collision_faces()
{
	Vector<Vector3> collision_faces;
	CSGBrush* n = _get_brush();
	ERR_FAIL_NULL_V_MSG(n, collision_faces, "Cannot get CSGBrush.");
	collision_faces.resize(n->first.size() * 3);
	Vector3* collision_faces_ptrw = collision_faces.ptrw();

	for (int i = 0; i < n->first.size(); i++) {
		int order[3] = {0, 1, 2};

		if (tuple_get<4>(n->first[i])) {
			SWAP(order[1], order[2]);
		}

		collision_faces_ptrw[i * 3 + 0] = tuple_get<0>(n->first[i])[order[0]];
		collision_faces_ptrw[i * 3 + 1] = tuple_get<0>(n->first[i])[order[1]];
		collision_faces_ptrw[i * 3 + 2] = tuple_get<0>(n->first[i])[order[2]];
	}

	return collision_faces;
}

void CSGShape3D::_update_collision_faces()
{
	if (use_collision && is_root_shape() && root_collision_shape.is_valid()) {
		root_collision_shape->set_faces(_get_brush_collision_faces());

		if (_is_debug_collision_shape_visible()) {
			_update_debug_collision_shape();
		}
	}
}

Ref<Shape3D> CSGShape3D::bake_collision_shape()
{
	Ref<Shape3D> baked_collision_shape;
	if (is_root_shape() && root_collision_shape.is_valid()) {
		baked_collision_shape = memnew(Shape3D(Shape3D::SHAPE_CONCAVE_POLYGON));
		baked_collision_shape->set_faces(root_collision_shape->get_faces());
	}
	else if (is_root_shape()) {
		baked_collision_shape = memnew(Shape3D(Shape3D::SHAPE_CONCAVE_POLYGON));
		baked_collision_shape->set_faces(_get_brush_collision_faces());
	}
	return baked_collision_shape;
}

bool CSGShape3D::_is_debug_collision_shape_visible()
{
	return !Engine::is_editor_hint() && is_inside_tree() &&
		   SceneTree::is_debugging_collisions_hint();
}

void CSGShape3D::_update_debug_collision_shape()
{
	if (!use_collision || !is_root_shape() || root_collision_shape.is_null() ||
		!_is_debug_collision_shape_visible()) {
		return;
	}

	ERR_FAIL_NULL(Renderer::data);

	if (root_collision_debug_instance.is_null()) {
		root_collision_debug_instance = Renderer::instance_create();
	}

	Ref<Mesh> debug_mesh = root_collision_shape->get_debug_mesh();
	Renderer::instance_set_scenario(
		root_collision_debug_instance, get_world_3d()->get_scenario());
	Renderer::instance_set_base(root_collision_debug_instance, debug_mesh->get_rid());
	Renderer::instance_set_transform(
		root_collision_debug_instance, get_global_transform());
}

void CSGShape3D::_clear_debug_collision_shape()
{
	if (root_collision_debug_instance.is_valid()) {
		Renderer::free_rid(root_collision_debug_instance);
		root_collision_debug_instance = RID();
	}
}

void CSGShape3D::_on_transform_changed()
{
	if (root_collision_debug_instance.is_valid() &&
		!debug_shape_old_transform.is_equal_approx(get_global_transform())) {
		debug_shape_old_transform = get_global_transform();
		Renderer::instance_set_transform(
			root_collision_debug_instance, debug_shape_old_transform);
	}
}
#endif // PHYSICS_3D_DISABLED

AABB CSGShape3D::get_aabb() const { return node_aabb; }

Vector<Vector3> CSGShape3D::get_brush_faces()
{
	ERR_FAIL_COND_V(!is_inside_tree(), Vector<Vector3>());
	CSGBrush* b = _get_brush();
	if (!b) {
		return Vector<Vector3>();
	}

	Vector<Vector3> faces;
	int fc = b->first.size();
	faces.resize(fc * 3);
	{
		Vector3* w = faces.ptrw();
		for (int i = 0; i < fc; i++) {
			w[i * 3 + 0] = tuple_get<0>(b->first[i])[0];
			w[i * 3 + 1] = tuple_get<0>(b->first[i])[1];
			w[i * 3 + 2] = tuple_get<0>(b->first[i])[2];
		}
	}

	return faces;
}

void CSGShape3D::set_shape_type(ShapeType p_type)
{
	if (shape_type == p_type) {
		return;
	}
	shape_type = p_type;
	_make_dirty();
}

void CSGShape3D::set_operation(Operation p_operation)
{
	if (operation == p_operation) {
		return;
	}
	operation = p_operation;
	_make_dirty();
}

CSGShape3D::Operation CSGShape3D::get_operation() const { return operation; }

void CSGShape3D::set_calculate_tangents(bool p_calculate_tangents)
{
	calculate_tangents = p_calculate_tangents;
	_make_dirty();
}

bool CSGShape3D::is_calculating_tangents() const { return calculate_tangents; }

PackedStringArray CSGShape3D::get_configuration_warnings() const
{
	PackedStringArray warnings = Node::get_configuration_warnings();
	const CSGShape3D* current_shape = this;
	while (current_shape) {
		if (!current_shape->brush || current_shape->brush->first.is_empty()) {
			warnings.push_back(RTR(
				"The CSGShape3D has an empty shape.\nCSGShape3D empty shapes typically occur "
				"because the mesh is not manifold.\nA manifold mesh forms a solid object without "
				"gaps, holes, or loose edges.\nEach edge must be a member of exactly two faces."));
			break;
		}
		current_shape = current_shape->parent_shape;
	}
	return warnings;
}

Ref<TriangleMesh> CSGShape3D::generate_triangle_mesh() const
{
	if (root_mesh.is_valid()) {
		return root_mesh->generate_triangle_mesh();
	}
	return Ref<TriangleMesh>();
}

void CSGShape3D::_notification(int p_what)
{
	render_instance.notification(this, p_what);
}

void CSGShape3D::fti_update_servers_xform()
{
	render_instance.fti_update_servers_xform(this);
}

CSGShape3D::CSGShape3D(ShapeType p_type) : shape_type(p_type)
{
	set_notify_local_transform(true);
	if (shape_type == SHAPE_POLYGON) {
		smooth_faces = false;
	}
	polygon.push_back(Vector2(0, 0));
	polygon.push_back(Vector2(0, 1));
	polygon.push_back(Vector2(1, 1));
	polygon.push_back(Vector2(1, 0));
}

CSGShape3D::~CSGShape3D()
{
	if (brush) {
		memdelete(brush);
		brush = nullptr;
	}
}

CSGBrush* CSGShape3D::_build_brush()
{
	switch (shape_type) {
	case SHAPE_COMBINER:
		return memnew(CSGBrush);
	case SHAPE_BOX:
		return _build_box_brush();
	case SHAPE_SPHERE:
		return _build_sphere_brush();
	case SHAPE_CYLINDER:
		return _build_cylinder_brush();
	case SHAPE_TORUS:
		return _build_torus_brush();
	case SHAPE_MESH:
		return _build_mesh_brush();
	case SHAPE_POLYGON:
		return _build_polygon_brush();
	}
	return memnew(CSGBrush);
}

CSGBrush* CSGShape3D::_create_brush_from_arrays(const Vector<Vector3>& p_vertices,
	const Vector<Vector2>& p_uv, const Vector<bool>& p_smooth,
	const Vector<Ref<Material>>& p_materials)
{
	CSGBrush* new_brush = memnew(CSGBrush);

	Vector<bool> invert;
	invert.resize(p_vertices.size() / 3);
	{
		int ic = invert.size();
		bool* w = invert.ptrw();
		for (int i = 0; i < ic; i++) {
			w[i] = flip_faces;
		}
	}
	csg_brush_build_from_faces(*new_brush, p_vertices, p_uv, p_smooth, p_materials, invert);

	return new_brush;
}

void CSGShape3D::set_flip_faces(bool p_invert)
{
	if (flip_faces == p_invert) {
		return;
	}
	flip_faces = p_invert;
	_make_dirty();
}

bool CSGShape3D::get_flip_faces() const { return flip_faces; }

void CSGShape3D::set_smooth_faces(bool p_smooth_faces)
{
	if (smooth_faces == p_smooth_faces) {
		return;
	}
	smooth_faces = p_smooth_faces;
	_make_dirty();
}

bool CSGShape3D::get_smooth_faces() const { return smooth_faces; }

void CSGShape3D::set_material(const Ref<Material>& p_material)
{
	if (material == p_material) {
		return;
	}
	material = p_material;
	_make_dirty();
}

Ref<Material> CSGShape3D::get_material() const { return material; }

void CSGShape3D::set_mesh(const Ref<Mesh>& p_mesh)
{
	if (mesh == p_mesh) {
		return;
	}
	mesh = p_mesh;
	_make_dirty();
}

CSGBrush* CSGShape3D::_build_mesh_brush()
{
	if (mesh.is_null()) {
		return memnew(CSGBrush);
	}
	Vector<Face3> faces = mesh->get_faces();
	int face_count = faces.size();
	if (face_count == 0) {
		return memnew(CSGBrush);
	}
	Vector<Vector3> vertices;
	vertices.resize(face_count * 3);
	for (int i = 0; i < face_count; i++) {
		vertices.write[i * 3 + 0] = faces[i].vertex[0];
		vertices.write[i * 3 + 1] = faces[i].vertex[1];
		vertices.write[i * 3 + 2] = faces[i].vertex[2];
	}
	Vector<Vector2> uvs;
	uvs.resize(vertices.size());
	Vector<bool> smooth;
	smooth.resize(face_count);
	Vector<Ref<Material>> materials;
	materials.resize(face_count);
	for (int i = 0; i < face_count; i++) {
		smooth.write[i] = false;
		materials.write[i] = material;
	}
	return _create_brush_from_arrays(vertices, uvs, smooth, materials);
}

CSGBrush* CSGShape3D::_build_sphere_brush()
{
	// set our bounding box

	CSGBrush* new_brush = memnew(CSGBrush);

	int face_count = rings * radial_segments * 2 - radial_segments * 2;

	bool invert_val = get_flip_faces();
	Ref<Material> base_material = get_material();

	Vector<Vector3> faces;
	Vector<Vector2> uvs;
	Vector<bool> smooth;
	Vector<Ref<Material>> materials;
	Vector<bool> invert;

	faces.resize(face_count * 3);
	uvs.resize(face_count * 3);

	smooth.resize(face_count);
	materials.resize(face_count);
	invert.resize(face_count);

	{
		Vector3* facesw = faces.ptrw();
		Vector2* uvsw = uvs.ptrw();
		bool* smoothw = smooth.ptrw();
		Ref<Material>* materialsw = materials.ptrw();
		bool* invertw = invert.ptrw();

		// We want to follow an order that's convenient for UVs.
		// For latitude step we start at the top and move down like in an image.
		const double latitude_step = -Math::PI / rings;
		const double longitude_step = Math::TAU / radial_segments;
		int face = 0;
		for (int i = 0; i < rings; i++) {
			double cos0 = 0;
			double sin0 = 1;
			if (i > 0) {
				double latitude0 = latitude_step * i + Math::TAU / 4;
				cos0 = Math::cos(latitude0);
				sin0 = Math::sin(latitude0);
			}
			double v0 = double(i) / rings;

			double cos1 = 0;
			double sin1 = -1;
			if (i < rings - 1) {
				double latitude1 = latitude_step * (i + 1) + Math::TAU / 4;
				cos1 = Math::cos(latitude1);
				sin1 = Math::sin(latitude1);
			}
			double v1 = double(i + 1) / rings;

			for (int j = 0; j < radial_segments; j++) {
				double longitude0 = longitude_step * j;
				// We give sin to X and cos to Z on purpose.
				// This allows UVs to be CCW on +X so it maps to images well.
				double x0 = Math::sin(longitude0);
				double z0 = Math::cos(longitude0);
				double u0 = double(j) / radial_segments;

				double longitude1 = longitude_step * (j + 1);
				if (j == radial_segments - 1) {
					longitude1 = 0;
				}

				double x1 = Math::sin(longitude1);
				double z1 = Math::cos(longitude1);
				double u1 = double(j + 1) / radial_segments;

				Vector3 v[4] = {
					Vector3(x0 * cos0, sin0, z0 * cos0) * radius,
					Vector3(x1 * cos0, sin0, z1 * cos0) * radius,
					Vector3(x1 * cos1, sin1, z1 * cos1) * radius,
					Vector3(x0 * cos1, sin1, z0 * cos1) * radius,
				};

				Vector2 u[4] = {
					Vector2(u0, v0),
					Vector2(u1, v0),
					Vector2(u1, v1),
					Vector2(u0, v1),
				};

				// Draw the first face, but skip this at the north pole (i == 0).
				if (i > 0) {
					facesw[face * 3 + 0] = v[0];
					facesw[face * 3 + 1] = v[1];
					facesw[face * 3 + 2] = v[2];

					uvsw[face * 3 + 0] = u[0];
					uvsw[face * 3 + 1] = u[1];
					uvsw[face * 3 + 2] = u[2];

					smoothw[face] = smooth_faces;
					invertw[face] = invert_val;
					materialsw[face] = base_material;

					face++;
				}

				// Draw the second face, but skip this at the south pole (i == rings - 1).
				if (i < rings - 1) {
					facesw[face * 3 + 0] = v[2];
					facesw[face * 3 + 1] = v[3];
					facesw[face * 3 + 2] = v[0];

					uvsw[face * 3 + 0] = u[2];
					uvsw[face * 3 + 1] = u[3];
					uvsw[face * 3 + 2] = u[0];

					smoothw[face] = smooth_faces;
					invertw[face] = invert_val;
					materialsw[face] = base_material;

					face++;
				}
			}
		}

		if (face != face_count) {
			ERR_PRINT("Face mismatch bug! fix code");
		}
	}

	csg_brush_build_from_faces(*new_brush, faces, uvs, smooth, materials, invert);

	return new_brush;
}

CSGBrush* CSGShape3D::_build_box_brush()
{
	// set our bounding box

	CSGBrush* new_brush = memnew(CSGBrush);

	int face_count = 12; // it's a cube..

	bool invert_val = get_flip_faces();
	Ref<Material> base_material = get_material();

	Vector<Vector3> faces;
	Vector<Vector2> uvs;
	Vector<bool> smooth;
	Vector<Ref<Material>> materials;
	Vector<bool> invert;

	faces.resize(face_count * 3);
	uvs.resize(face_count * 3);

	smooth.resize(face_count);
	materials.resize(face_count);
	invert.resize(face_count);

	{
		Vector3* facesw = faces.ptrw();
		Vector2* uvsw = uvs.ptrw();
		bool* smoothw = smooth.ptrw();
		Ref<Material>* materialsw = materials.ptrw();
		bool* invertw = invert.ptrw();

		int face = 0;

		Vector3 vertex_mul = size / 2;

		{
			for (int i = 0; i < 6; i++) {
				Vector3 face_points[4];
				float uv_points[8] = {0, 0, 0, 1, 1, 1, 1, 0};

				for (int j = 0; j < 4; j++) {
					float v[3];
					v[0] = 1.0;
					v[1] = 1 - 2 * ((j >> 1) & 1);
					v[2] = v[1] * (1 - 2 * (j & 1));

					for (int k = 0; k < 3; k++) {
						if (i < 3) {
							face_points[j][(i + k) % 3] = v[k];
						}
						else {
							face_points[3 - j][(i + k) % 3] = -v[k];
						}
					}
				}

				Vector2 u[4];
				for (int j = 0; j < 4; j++) {
					u[j] = Vector2(uv_points[j * 2 + 0], uv_points[j * 2 + 1]);
				}

				// face 1
				facesw[face * 3 + 0] = face_points[0] * vertex_mul;
				facesw[face * 3 + 1] = face_points[1] * vertex_mul;
				facesw[face * 3 + 2] = face_points[2] * vertex_mul;

				uvsw[face * 3 + 0] = u[0];
				uvsw[face * 3 + 1] = u[1];
				uvsw[face * 3 + 2] = u[2];

				smoothw[face] = false;
				invertw[face] = invert_val;
				materialsw[face] = base_material;

				face++;
				// face 2
				facesw[face * 3 + 0] = face_points[2] * vertex_mul;
				facesw[face * 3 + 1] = face_points[3] * vertex_mul;
				facesw[face * 3 + 2] = face_points[0] * vertex_mul;

				uvsw[face * 3 + 0] = u[2];
				uvsw[face * 3 + 1] = u[3];
				uvsw[face * 3 + 2] = u[0];

				smoothw[face] = false;
				invertw[face] = invert_val;
				materialsw[face] = base_material;

				face++;
			}
		}

		if (face != face_count) {
			ERR_PRINT("Face mismatch bug! fix code");
		}
	}

	csg_brush_build_from_faces(*new_brush, faces, uvs, smooth, materials, invert);

	return new_brush;
}

CSGBrush* CSGShape3D::_build_cylinder_brush()
{
	// set our bounding box

	CSGBrush* new_brush = memnew(CSGBrush);

	int face_count = sides * (cone ? 1 : 2) + sides + (cone ? 0 : sides);

	bool invert_val = get_flip_faces();
	Ref<Material> base_material = get_material();

	Vector<Vector3> faces;
	Vector<Vector2> uvs;
	Vector<bool> smooth;
	Vector<Ref<Material>> materials;
	Vector<bool> invert;

	faces.resize(face_count * 3);
	uvs.resize(face_count * 3);

	smooth.resize(face_count);
	materials.resize(face_count);
	invert.resize(face_count);

	{
		Vector3* facesw = faces.ptrw();
		Vector2* uvsw = uvs.ptrw();
		bool* smoothw = smooth.ptrw();
		Ref<Material>* materialsw = materials.ptrw();
		bool* invertw = invert.ptrw();

		int face = 0;

		Vector3 vertex_mul(radius, height * 0.5, radius);

		{
			for (int i = 0; i < sides; i++) {
				float inc = float(i) / sides;
				float inc_n = float((i + 1)) / sides;
				if (i == sides - 1) {
					inc_n = 0;
				}

				float ang = inc * Math::TAU;
				float ang_n = inc_n * Math::TAU;

				Vector3 face_base(Math::cos(ang), 0, Math::sin(ang));
				Vector3 face_base_n(Math::cos(ang_n), 0, Math::sin(ang_n));

				Vector3 face_points[4] = {
					face_base + Vector3(0, -1, 0),
					face_base_n + Vector3(0, -1, 0),
					face_base_n * (cone ? 0.0 : 1.0) + Vector3(0, 1, 0),
					face_base * (cone ? 0.0 : 1.0) + Vector3(0, 1, 0),
				};

				Vector2 u[4] = {
					Vector2(inc, 0),
					Vector2(inc_n, 0),
					Vector2(inc_n, 1),
					Vector2(inc, 1),
				};

				// side face 1
				facesw[face * 3 + 0] = face_points[0] * vertex_mul;
				facesw[face * 3 + 1] = face_points[1] * vertex_mul;
				facesw[face * 3 + 2] = face_points[2] * vertex_mul;

				uvsw[face * 3 + 0] = u[0];
				uvsw[face * 3 + 1] = u[1];
				uvsw[face * 3 + 2] = u[2];

				smoothw[face] = smooth_faces;
				invertw[face] = invert_val;
				materialsw[face] = base_material;

				face++;

				if (!cone) {
					// side face 2
					facesw[face * 3 + 0] = face_points[2] * vertex_mul;
					facesw[face * 3 + 1] = face_points[3] * vertex_mul;
					facesw[face * 3 + 2] = face_points[0] * vertex_mul;

					uvsw[face * 3 + 0] = u[2];
					uvsw[face * 3 + 1] = u[3];
					uvsw[face * 3 + 2] = u[0];

					smoothw[face] = smooth_faces;
					invertw[face] = invert_val;
					materialsw[face] = base_material;
					face++;
				}

				// bottom face 1
				facesw[face * 3 + 0] = face_points[1] * vertex_mul;
				facesw[face * 3 + 1] = face_points[0] * vertex_mul;
				facesw[face * 3 + 2] = Vector3(0, -1, 0) * vertex_mul;

				uvsw[face * 3 + 0] =
					Vector2(face_points[1].x, face_points[1].y) * 0.5 + Vector2(0.5, 0.5);
				uvsw[face * 3 + 1] =
					Vector2(face_points[0].x, face_points[0].y) * 0.5 + Vector2(0.5, 0.5);
				uvsw[face * 3 + 2] = Vector2(0.5, 0.5);

				smoothw[face] = false;
				invertw[face] = invert_val;
				materialsw[face] = base_material;
				face++;

				if (!cone) {
					// top face 1
					facesw[face * 3 + 0] = face_points[3] * vertex_mul;
					facesw[face * 3 + 1] = face_points[2] * vertex_mul;
					facesw[face * 3 + 2] = Vector3(0, 1, 0) * vertex_mul;

					uvsw[face * 3 + 0] =
						Vector2(face_points[1].x, face_points[1].y) * 0.5 + Vector2(0.5, 0.5);
					uvsw[face * 3 + 1] =
						Vector2(face_points[0].x, face_points[0].y) * 0.5 + Vector2(0.5, 0.5);
					uvsw[face * 3 + 2] = Vector2(0.5, 0.5);

					smoothw[face] = false;
					invertw[face] = invert_val;
					materialsw[face] = base_material;
					face++;
				}
			}
		}

		if (face != face_count) {
			ERR_PRINT("Face mismatch bug! fix code");
		}
	}

	csg_brush_build_from_faces(*new_brush, faces, uvs, smooth, materials, invert);

	return new_brush;
}

CSGBrush* CSGShape3D::_build_torus_brush()
{
	// set our bounding box
	float min_radius = inner_radius;
	float max_radius = outer_radius;

	if (min_radius == max_radius) {
		return memnew(CSGBrush); // sorry, can't
	}

	if (min_radius > max_radius) {
		SWAP(min_radius, max_radius);
	}

	float radius = (max_radius - min_radius) * 0.5;

	CSGBrush* new_brush = memnew(CSGBrush);

	int face_count = ring_sides * sides * 2;

	bool invert_val = get_flip_faces();
	Ref<Material> base_material = get_material();

	Vector<Vector3> faces;
	Vector<Vector2> uvs;
	Vector<bool> smooth;
	Vector<Ref<Material>> materials;
	Vector<bool> invert;

	faces.resize(face_count * 3);
	uvs.resize(face_count * 3);

	smooth.resize(face_count);
	materials.resize(face_count);
	invert.resize(face_count);

	{
		Vector3* facesw = faces.ptrw();
		Vector2* uvsw = uvs.ptrw();
		bool* smoothw = smooth.ptrw();
		Ref<Material>* materialsw = materials.ptrw();
		bool* invertw = invert.ptrw();

		int face = 0;

		{
			for (int i = 0; i < sides; i++) {
				float inci = float(i) / sides;
				float inci_n = float((i + 1)) / sides;
				if (i == sides - 1) {
					inci_n = 0;
				}

				float angi = inci * Math::TAU;
				float angi_n = inci_n * Math::TAU;

				Vector3 normali = Vector3(Math::cos(angi), 0, Math::sin(angi));
				Vector3 normali_n = Vector3(Math::cos(angi_n), 0, Math::sin(angi_n));

				for (int j = 0; j < ring_sides; j++) {
					float incj = float(j) / ring_sides;
					float incj_n = float((j + 1)) / ring_sides;
					if (j == ring_sides - 1) {
						incj_n = 0;
					}

					float angj = incj * Math::TAU;
					float angj_n = incj_n * Math::TAU;

					Vector2 normalj = Vector2(Math::cos(angj), Math::sin(angj)) * radius +
									  Vector2(min_radius + radius, 0);
					Vector2 normalj_n = Vector2(Math::cos(angj_n), Math::sin(angj_n)) * radius +
										Vector2(min_radius + radius, 0);

					Vector3 face_points[4] = {
						Vector3(normali.x * normalj.x, normalj.y, normali.z * normalj.x),
						Vector3(normali.x * normalj_n.x, normalj_n.y, normali.z * normalj_n.x),
						Vector3(normali_n.x * normalj_n.x, normalj_n.y, normali_n.z * normalj_n.x),
						Vector3(normali_n.x * normalj.x, normalj.y, normali_n.z * normalj.x)};

					Vector2 u[4] = {
						Vector2(inci, incj),
						Vector2(inci, incj_n),
						Vector2(inci_n, incj_n),
						Vector2(inci_n, incj),
					};

					// face 1
					facesw[face * 3 + 0] = face_points[0];
					facesw[face * 3 + 1] = face_points[2];
					facesw[face * 3 + 2] = face_points[1];

					uvsw[face * 3 + 0] = u[0];
					uvsw[face * 3 + 1] = u[2];
					uvsw[face * 3 + 2] = u[1];

					smoothw[face] = smooth_faces;
					invertw[face] = invert_val;
					materialsw[face] = base_material;

					face++;

					// face 2
					facesw[face * 3 + 0] = face_points[3];
					facesw[face * 3 + 1] = face_points[2];
					facesw[face * 3 + 2] = face_points[0];

					uvsw[face * 3 + 0] = u[3];
					uvsw[face * 3 + 1] = u[2];
					uvsw[face * 3 + 2] = u[0];

					smoothw[face] = smooth_faces;
					invertw[face] = invert_val;
					materialsw[face] = base_material;
					face++;
				}
			}
		}

		if (face != face_count) {
			ERR_PRINT("Face mismatch bug! fix code");
		}
	}

	csg_brush_build_from_faces(*new_brush, faces, uvs, smooth, materials, invert);

	return new_brush;
}

void CSGShape3D::set_size(const Vector3& p_size)
{
	size = p_size;
	_make_dirty();
}

void CSGShape3D::set_radius(float p_radius)
{
	radius = p_radius;
	_make_dirty();
}

void CSGShape3D::set_height(float p_height)
{
	height = p_height;
	_make_dirty();
}

void CSGShape3D::set_inner_radius(float p_radius)
{
	inner_radius = p_radius;
	_make_dirty();
}

void CSGShape3D::set_outer_radius(float p_radius)
{
	outer_radius = p_radius;
	_make_dirty();
}

void CSGShape3D::set_radial_segments(int p_segments)
{
	radial_segments = MAX(4, p_segments);
	_make_dirty();
}

void CSGShape3D::set_rings(int p_rings)
{
	rings = MAX(1, p_rings);
	_make_dirty();
}

void CSGShape3D::set_sides(int p_sides)
{
	sides = MAX(3, p_sides);
	_make_dirty();
}

void CSGShape3D::set_ring_sides(int p_ring_sides)
{
	ring_sides = MAX(3, p_ring_sides);
	_make_dirty();
}

void CSGShape3D::set_cone(bool p_cone)
{
	cone = p_cone;
	_make_dirty();
}

void CSGShape3D::set_polygon(const Vector<Vector2>& p_polygon)
{
	polygon = p_polygon;
	_make_dirty();
}

void CSGShape3D::set_polygon_mode(PolygonMode p_mode)
{
	polygon_mode = p_mode;
	_make_dirty();
}

void CSGShape3D::set_depth(float p_depth)
{
	depth = p_depth;
	_make_dirty();
}

void CSGShape3D::set_spin_degrees(float p_degrees)
{
	spin_degrees = p_degrees;
	_make_dirty();
}

void CSGShape3D::set_spin_sides(int p_sides)
{
	spin_sides = p_sides;
	_make_dirty();
}

void CSGShape3D::set_path_node(const NodePath& p_path)
{
	path_node = p_path;
	_make_dirty();
}

void CSGShape3D::set_path_interval_type(PathIntervalType p_type)
{
	path_interval_type = p_type;
	_make_dirty();
}

void CSGShape3D::set_path_interval(float p_interval)
{
	path_interval = p_interval;
	_make_dirty();
}

void CSGShape3D::set_path_simplify_angle(float p_angle)
{
	path_simplify_angle = p_angle;
	_make_dirty();
}

void CSGShape3D::set_path_rotation(PathRotation p_rotation)
{
	path_rotation = p_rotation;
	_make_dirty();
}

void CSGShape3D::set_path_rotation_accurate(bool p_accurate)
{
	path_rotation_accurate = p_accurate;
	_make_dirty();
}

void CSGShape3D::set_path_local(bool p_local)
{
	path_local = p_local;
	_make_dirty();
}

void CSGShape3D::set_path_continuous_u(bool p_enable)
{
	path_continuous_u = p_enable;
	_make_dirty();
}

void CSGShape3D::set_path_u_distance(real_t p_distance)
{
	path_u_distance = p_distance;
	_make_dirty();
}

void CSGShape3D::set_path_joined(bool p_joined)
{
	path_joined = p_joined;
	_make_dirty();
}

void CSGShape3D::_path_exited() { path = nullptr; }

bool CSGShape3D::_is_editable_3d_polygon() const { return shape_type == SHAPE_POLYGON; }

bool CSGShape3D::_has_editable_3d_polygon_no_depth() const { return shape_type == SHAPE_POLYGON; }

void CSGShape3D::_make_dirty(bool p_parent_removing)
{
	(void)p_parent_removing;
	if (brush) {
		memdelete(brush);
		brush = nullptr;
	}
	dirty = true;
}

CSGBrush* CSGShape3D::_get_brush()
{
	if (!brush) {
		brush = _build_brush();
	}
	return brush;
}

void CSGShape3D::navmesh_parse_init() {}

CSGBrush* CSGShape3D::_build_polygon_brush()
{
	return memnew(CSGBrush);
}

// CSGBrush

void csg_brush_build_from_faces(CSGBrush &r_b, const Vector<Vector3> &p_vertices, const Vector<Vector2> &p_uvs, const Vector<bool> &p_smooth, const Vector<Ref<Material>> &p_materials, const Vector<bool> &p_flip_faces) {
	r_b.first.clear();

	int vc = p_vertices.size();

	ERR_FAIL_COND((vc % 3) != 0);

	const Vector3 *rv = p_vertices.ptr();
	int uvc = p_uvs.size();
	const Vector2 *ruv = p_uvs.ptr();
	int sc = p_smooth.size();
	const bool *rs = p_smooth.ptr();
	int mc = p_materials.size();
	const Ref<Material> *rm = p_materials.ptr();
	int ic = p_flip_faces.size();
	const bool *ri = p_flip_faces.ptr();

	HashMap<Ref<Material>, int> material_map;

	r_b.first.resize(p_vertices.size() / 3);

	for (int i = 0; i < r_b.first.size(); i++) {
		CSGBrushFace &f = r_b.first.write[i];
		tuple_get<0>(f)[0] = rv[i * 3 + 0];
		tuple_get<0>(f)[1] = rv[i * 3 + 1];
		tuple_get<0>(f)[2] = rv[i * 3 + 2];

		if (uvc == vc) {
			tuple_get<1>(f)[0] = ruv[i * 3 + 0];
			tuple_get<1>(f)[1] = ruv[i * 3 + 1];
			tuple_get<1>(f)[2] = ruv[i * 3 + 2];
		}

		if (sc == vc / 3) {
			tuple_get<3>(f) = rs[i];
		} else {
			tuple_get<3>(f) = false;
		}

		if (ic == vc / 3) {
			tuple_get<4>(f) = ri[i];
		} else {
			tuple_get<4>(f) = false;
		}

		if (mc == vc / 3) {
			Ref<Material> mat = rm[i];
			if (mat.is_valid()) {
				HashMap<Ref<Material>, int>::ConstIterator E = material_map.find(mat);

				if (E) {
					tuple_get<5>(f) = E->value;
				} else {
					tuple_get<5>(f) = material_map.size();
					material_map[mat] = tuple_get<5>(f);
				}

			} else {
				tuple_get<5>(f) = -1;
			}
		}
	}

	r_b.second.resize(material_map.size());
	for (const KeyValue<Ref<Material>, int> &E : material_map) {
		r_b.second.write[E.value] = E.key;
	}

	csg_brush_regen_face_aabbs(r_b);
}

void csg_brush_copy_from(CSGBrush &r_b, const CSGBrush &p_brush, const Transform3D &p_xform) {
	r_b.first = p_brush.first;
	r_b.second = p_brush.second;

	for (int i = 0; i < r_b.first.size(); i++) {
		for (int j = 0; j < 3; j++) {
			tuple_get<0>(r_b.first.write[i])[j] = p_xform.xform(tuple_get<0>(p_brush.first[i])[j]);
		}
	}

	csg_brush_regen_face_aabbs(r_b);
}

void initialize_csg_module(ModuleInitializationLevel p_level)
{
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
#ifndef NAVIGATION_3D_DISABLED
		CSGShape3D::navmesh_parse_init();
#endif // NAVIGATION_3D_DISABLED
	}
}

void uninitialize_csg_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_CSG_ENABLED)

#if defined(MODULE_GRIDMAP_ENABLED)
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"

#ifndef PHYSICS_3D_DISABLED
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#include "servers/display/display_server.hh"
#endif // PHYSICS_3D_DISABLED

#ifndef NAVIGATION_3D_DISABLED
#include "servers/display/display_server.hh"

RID GridMap::_navmesh_source_geometry_parser;
#endif // NAVIGATION_3D_DISABLED

#ifndef PHYSICS_3D_DISABLED
void GridMap::set_collision_layer(uint32_t p_layer)
{
	collision_layer = p_layer;
	_update_physics_bodies_collision_properties();
}

uint32_t GridMap::get_collision_layer() const { return collision_layer; }

void GridMap::set_collision_mask(uint32_t p_mask)
{
	collision_mask = p_mask;
	_update_physics_bodies_collision_properties();
}

uint32_t GridMap::get_collision_mask() const { return collision_mask; }

void GridMap::set_collision_layer_value(int p_layer_number, bool p_value)
{
	ERR_FAIL_COND_MSG(
		p_layer_number < 1, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_MSG(
		p_layer_number > 32, "Collision layer number must be between 1 and 32 inclusive.");
	uint32_t collision_layer_new = get_collision_layer();
	if (p_value) {
		collision_layer_new |= 1 << (p_layer_number - 1);
	}
	else {
		collision_layer_new &= ~(1 << (p_layer_number - 1));
	}
	set_collision_layer(collision_layer_new);
}

bool GridMap::get_collision_layer_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_layer() & (1 << (p_layer_number - 1));
}

void GridMap::set_collision_mask_value(int p_layer_number, bool p_value)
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

void GridMap::set_collision_priority(real_t p_priority)
{
	collision_priority = p_priority;
	_update_physics_bodies_collision_properties();
}

real_t GridMap::get_collision_priority() const { return collision_priority; }

void GridMap::set_collision_visibility_mode(DebugVisibilityMode p_visibility_mode)
{
	if (collision_visibility_mode == p_visibility_mode) {
		return;
	}
	collision_visibility_mode = p_visibility_mode;
	_recreate_octant_data();
}

GridMap::DebugVisibilityMode GridMap::get_collision_visibility_mode() const
{
	return collision_visibility_mode;
}

void GridMap::set_physics_material(Ref<PhysicsMaterial> p_material)
{
	physics_material = p_material;
	_update_physics_bodies_characteristics();
}

Ref<PhysicsMaterial> GridMap::get_physics_material() const { return physics_material; }

bool GridMap::get_collision_mask_value(int p_layer_number) const
{
	ERR_FAIL_COND_V_MSG(
		p_layer_number < 1, false, "Collision layer number must be between 1 and 32 inclusive.");
	ERR_FAIL_COND_V_MSG(
		p_layer_number > 32, false, "Collision layer number must be between 1 and 32 inclusive.");
	return get_collision_mask() & (1 << (p_layer_number - 1));
}

RID GridMap::get_physics_body_from_octant_coord(const Vector3i& p_octant_coords) const
{
	OctantKey octantkey;
	octantkey.coords[0] = p_octant_coords.x;
	octantkey.coords[1] = p_octant_coords.y;
	octantkey.coords[2] = p_octant_coords.z;

	const HashMap<OctantKey, Octant*, OctantKey>::ConstIterator octant_kv =
		octant_map.find(octantkey);

	if (!octant_kv) {
		return RID();
	}

	Octant* g = octant_kv->value;
	RID body_rid = tuple_get<6>(*g);

	return body_rid;
}
#endif // PHYSICS_3D_DISABLED

void GridMap::set_bake_navigation(bool p_bake_navigation)
{
	bake_navigation = p_bake_navigation;
	_recreate_octant_data();
}

bool GridMap::is_baking_navigation() { return bake_navigation; }

#ifndef NAVIGATION_3D_DISABLED
void GridMap::set_navigation_map(RID p_navigation_map)
{
	map_override = p_navigation_map;
}

RID GridMap::get_navigation_map() const
{
	if (map_override.is_valid()) {
		return map_override;
	}
	else if (is_inside_tree()) {
		return get_world_3d()->get_navigation_map();
	}
	return RID();
}
#endif // NAVIGATION_3D_DISABLED

Ref<MeshLibrary> GridMap::get_mesh_library() const { return mesh_library; }

Vector3 GridMap::get_cell_size() const { return cell_size; }

void GridMap::set_octant_size(int p_size)
{
	ERR_FAIL_COND(p_size == 0);
	octant_size = p_size;
	_recreate_octant_data();
}

int GridMap::get_octant_size() const { return octant_size; }

void GridMap::set_center_x(bool p_enable)
{
	center_x = p_enable;
	_recreate_octant_data();
}

bool GridMap::get_center_x() const { return center_x; }

void GridMap::set_center_y(bool p_enable)
{
	center_y = p_enable;
	_recreate_octant_data();
}

bool GridMap::get_center_y() const { return center_y; }

void GridMap::set_center_z(bool p_enable)
{
	center_z = p_enable;
	_recreate_octant_data();
}

bool GridMap::get_center_z() const { return center_z; }

void GridMap::set_debug_octant_color(const Color& p_color)
{
#ifdef DEBUG_ENABLED
	if (debug_octant_color == p_color) {
		return;
	}

	debug_octant_color = p_color;
#endif
}

Color GridMap::get_debug_octant_color() const { return debug_octant_color; }

#ifdef DEBUG_ENABLED

void GridMap::_debug_clear_octants()
{
	for (const KeyValue<OctantKey, Octant*>& ele : octant_map) {
		OctantKey octant_key = ele.key;
		HashMap<OctantKey, OctantDebug*, OctantKey>::Iterator E = debug_octant_map.find(octant_key);
		if (E) {
			OctantDebug& octant_debug = *E->value;

			if (octant_debug.first.is_valid()) {
				Renderer::free_rid(octant_debug.first);
				octant_debug.first = RID();
			}
			if (octant_debug.second.is_valid()) {
				Renderer::free_rid(octant_debug.second);
				octant_debug.second = RID();
			}

			memdelete(&octant_debug);
		}
	}

	debug_octant_map.clear();
}

#endif // DEBUG_ENABLED

int GridMap::get_cell_item(const Vector3i& p_position) const
{
	ERR_FAIL_INDEX_V(Math::abs(p_position.x), 1 << 20, INVALID_CELL_ITEM);
	ERR_FAIL_INDEX_V(Math::abs(p_position.y), 1 << 20, INVALID_CELL_ITEM);
	ERR_FAIL_INDEX_V(Math::abs(p_position.z), 1 << 20, INVALID_CELL_ITEM);

	IndexKey key;
	key.coords[0] = p_position.x;
	key.coords[1] = p_position.y;
	key.coords[2] = p_position.z;

	if (!cell_map.has(key)) {
		return INVALID_CELL_ITEM;
	}
	return int(cell_map[key] & 0xFFFFu);
}

int GridMap::get_cell_item_orientation(const Vector3i& p_position) const
{
	ERR_FAIL_INDEX_V(Math::abs(p_position.x), 1 << 20, -1);
	ERR_FAIL_INDEX_V(Math::abs(p_position.y), 1 << 20, -1);
	ERR_FAIL_INDEX_V(Math::abs(p_position.z), 1 << 20, -1);

	IndexKey key;
	key.coords[0] = p_position.x;
	key.coords[1] = p_position.y;
	key.coords[2] = p_position.z;

	if (!cell_map.has(key)) {
		return -1;
	}
	return int((cell_map[key] >> 16) & 0x1Fu);
}

static const Basis _ortho_bases[24] = {Basis(1, 0, 0, 0, 1, 0, 0, 0, 1),
	Basis(0, -1, 0, 1, 0, 0, 0, 0, 1), Basis(-1, 0, 0, 0, -1, 0, 0, 0, 1),
	Basis(0, 1, 0, -1, 0, 0, 0, 0, 1), Basis(1, 0, 0, 0, 0, -1, 0, 1, 0),
	Basis(0, 0, 1, 1, 0, 0, 0, 1, 0), Basis(-1, 0, 0, 0, 0, 1, 0, 1, 0),
	Basis(0, 0, -1, -1, 0, 0, 0, 1, 0), Basis(1, 0, 0, 0, -1, 0, 0, 0, -1),
	Basis(0, 1, 0, 1, 0, 0, 0, 0, -1), Basis(-1, 0, 0, 0, 1, 0, 0, 0, -1),
	Basis(0, -1, 0, -1, 0, 0, 0, 0, -1), Basis(1, 0, 0, 0, 0, 1, 0, -1, 0),
	Basis(0, 0, -1, 1, 0, 0, 0, -1, 0), Basis(-1, 0, 0, 0, 0, -1, 0, -1, 0),
	Basis(0, 0, 1, -1, 0, 0, 0, -1, 0), Basis(0, 0, 1, 0, 1, 0, -1, 0, 0),
	Basis(0, -1, 0, 0, 0, 1, -1, 0, 0), Basis(0, 0, -1, 0, -1, 0, -1, 0, 0),
	Basis(0, 1, 0, 0, 0, -1, -1, 0, 0), Basis(0, 0, 1, 0, -1, 0, 1, 0, 0),
	Basis(0, 1, 0, 0, 0, 1, 1, 0, 0), Basis(0, 0, -1, 0, 1, 0, 1, 0, 0),
	Basis(0, -1, 0, 0, 0, -1, 1, 0, 0)};

Basis GridMap::get_cell_item_basis(const Vector3i& p_position) const
{
	int orientation = get_cell_item_orientation(p_position);

	if (orientation == -1) {
		return Basis();
	}

	return get_basis_with_orthogonal_index(orientation);
}

Basis GridMap::get_basis_with_orthogonal_index(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, 24, Basis());

	return _ortho_bases[p_index];
}

int GridMap::get_orthogonal_index_from_basis(const Basis& p_basis) const
{
	Basis orth = p_basis;
	for (int i = 0; i < 3; i++) {
		for (int j = 0; j < 3; j++) {
			real_t v = orth[i][j];
			if (v > 0.5) {
				v = 1.0;
			}
			else if (v < -0.5) {
				v = -1.0;
			}
			else {
				v = 0;
			}

			orth[i][j] = v;
		}
	}

	for (int i = 0; i < 24; i++) {
		if (_ortho_bases[i] == orth) {
			return i;
		}
	}

	return 0;
}

GridMap::OctantKey GridMap::get_octant_key_from_index_key(const IndexKey& p_index_key) const
{
	const int x = p_index_key.coords[0] > 0 ? p_index_key.coords[0] / octant_size
									: (p_index_key.coords[0] - (octant_size - 1)) / octant_size;
	const int y = p_index_key.coords[1] > 0 ? p_index_key.coords[1] / octant_size
									: (p_index_key.coords[1] - (octant_size - 1)) / octant_size;
	const int z = p_index_key.coords[2] > 0 ? p_index_key.coords[2] / octant_size
									: (p_index_key.coords[2] - (octant_size - 1)) / octant_size;

	OctantKey ok;
	ok.key = 0;
	ok.coords[0] = x;
	ok.coords[1] = y;
	ok.coords[2] = z;
	return ok;
}

GridMap::OctantKey GridMap::get_octant_key_from_cell_coords(const Vector3i& p_cell_coords) const
{
	const int x = p_cell_coords.x > 0 ? p_cell_coords.x / octant_size
									  : (p_cell_coords.x - (octant_size - 1)) / octant_size;
	const int y = p_cell_coords.y > 0 ? p_cell_coords.y / octant_size
									  : (p_cell_coords.y - (octant_size - 1)) / octant_size;
	const int z = p_cell_coords.z > 0 ? p_cell_coords.z / octant_size
									  : (p_cell_coords.z - (octant_size - 1)) / octant_size;

	OctantKey ok;
	ok.key = 0;
	ok.coords[0] = x;
	ok.coords[1] = y;
	ok.coords[2] = z;
	return ok;
}

Vector3i GridMap::local_to_map(const Vector3& p_world_position) const
{
	Vector3 map_position = (p_world_position / cell_size).floor();
	return Vector3i(map_position);
}

Vector3 GridMap::map_to_local(const Vector3i& p_map_position) const
{
	Vector3 offset = _get_offset();
	Vector3 local_position(p_map_position.x * cell_size.x + offset.x,
		p_map_position.y * cell_size.y + offset.y, p_map_position.z * cell_size.z + offset.z);
	return local_position;
}

#ifndef PHYSICS_3D_DISABLED
void GridMap::_update_physics_bodies_collision_properties()
{
	for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
		PhysicsServer3D::body_set_collision_layer(
			tuple_get<6>(*E.value), collision_layer);
		PhysicsServer3D::body_set_collision_mask(
			tuple_get<6>(*E.value), collision_mask);
		PhysicsServer3D::body_set_collision_priority(
			tuple_get<6>(*E.value), collision_priority);
	}
}

#endif // PHYSICS_3D_DISABLED

void GridMap::_octant_clean_up(const OctantKey& p_key)
{
	ERR_FAIL_NULL(Renderer::data);
#ifndef PHYSICS_3D_DISABLED
	ERR_FAIL_COND(!PhysicsServer3D::is_initialized());
#endif // PHYSICS_3D_DISABLED
#ifndef NAVIGATION_3D_DISABLED
	ERR_FAIL_COND(!NavigationServer3D::is_initialized());
#endif // NAVIGATION_3D_DISABLED

	ERR_FAIL_COND(!octant_map.has(p_key));
	Octant& g = *octant_map[p_key];

#ifndef PHYSICS_3D_DISABLED
	if (tuple_get<1>(g).is_valid()) {
		Renderer::free_rid(tuple_get<1>(g));
	}
	if (tuple_get<2>(g).is_valid()) {
		Renderer::free_rid(tuple_get<2>(g));
	}

	PhysicsServer3D::free_rid(tuple_get<6>(g));
#endif // PHYSICS_3D_DISABLED

#ifdef DEBUG_ENABLED
	if (bake_navigation) {
		if (tuple_get<3>(g).is_valid()) {
			Renderer::free_rid(
				tuple_get<3>(g));
			tuple_get<3>(g) = RID();
		}
		if (tuple_get<4>(g).is_valid()) {
			tuple_get<4>(g).unref();
		}
	}

	_debug_clear_octants();
#endif // DEBUG_ENABLED


}

void GridMap::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_WORLD: {
		last_transform = get_global_transform();

		for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
			_octant_enter_world(E.key);
		}

		for (int i = 0; i < baked_meshes.size(); i++) {
			Renderer::instance_set_scenario(
				baked_meshes[i], get_world_3d()->get_scenario());
			Renderer::instance_set_transform(
				baked_meshes[i], get_global_transform());
		}
	} break;

	case NOTIFICATION_ENTER_TREE: {
#ifdef DEBUG_ENABLED
		_debug_update();

#ifndef NAVIGATION_3D_DISABLED
		if (bake_navigation &&
			NavigationServer3D::get_debug_navigation_enabled()) {
			_update_navigation_debug_edge_connections();
		}
#endif // NAVIGATION_3D_DISABLED

#endif // DEBUG_ENABLED

		_update_visibility();
	} break;

#ifdef DEBUG_ENABLED
	case NOTIFICATION_EXIT_TREE: {
		_debug_clear_octants();
	} break;
#endif

	case NOTIFICATION_TRANSFORM_CHANGED: {
		Transform3D new_xform = get_global_transform();
		if (new_xform == last_transform) {
			break;
		}

		for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
			_octant_transform(E.key);
		}

		last_transform = new_xform;

		for (int i = 0; i < baked_meshes.size(); i++) {
			Renderer::instance_set_transform(
				baked_meshes[i], get_global_transform());
		}

#ifdef DEBUG_ENABLED
		for (const KeyValue<OctantKey, OctantDebug*>& E : debug_octant_map) {
			OctantKey octant_key = E.key;
			OctantDebug& octant_debug = *E.value;
			if (octant_debug.second.is_valid()) {
				const Transform3D octant_transform =
					new_xform *
					(Transform3D(Basis(), Vector3(octant_key.coords[0], octant_key.coords[1], octant_key.coords[2]) *
											  octant_size * cell_size));
				Renderer::instance_set_transform(
					octant_debug.second, octant_transform);
			}
		}
#endif
	} break;

	case NOTIFICATION_EXIT_WORLD: {
		for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
			_octant_exit_world(E.key);
		}

		for (int i = 0; i < baked_meshes.size(); i++) {
			Renderer::instance_set_scenario(baked_meshes[i], RID());
		}
	} break;

	case NOTIFICATION_VISIBILITY_CHANGED: {
		_update_visibility();
	} break;
	}
}

void GridMap::_update_visibility()
{
	if (!is_inside_tree()) {
		return;
	}



	for (int i = 0; i < baked_meshes.size(); i++) {
		Renderer::instance_set_visible(baked_meshes[i], is_visible_in_tree());
	}

#ifdef DEBUG_ENABLED
	for (const KeyValue<OctantKey, OctantDebug*>& E : debug_octant_map) {
		OctantDebug& octant_debug = *E.value;
		if (octant_debug.second.is_valid()) {
			Renderer::instance_set_visible(
				octant_debug.second, is_visible_in_tree());
		}
	}
#endif
}

void GridMap::_recreate_octant_data()
{
	recreating_octants = true;

	HashMap<IndexKey, Cell, IndexKey> cell_copy(cell_map);
	_clear_internal();
	for (const KeyValue<IndexKey, Cell>& E : cell_copy) {
		set_cell_item(Vector3i(E.key), int(E.value & 0xFFFFu), int((E.value >> 16) & 0x1Fu));
	}

	recreating_octants = false;
#ifdef DEBUG_ENABLED
	_debug_update();
#endif
}

void GridMap::_clear_internal()
{
	for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
		if (is_inside_world()) {
			_octant_exit_world(E.key);
		}

		_octant_clean_up(E.key);
		memdelete(E.value);
	}

	octant_map.clear();
	cell_map.clear();
#ifdef DEBUG_ENABLED
	_debug_clear_octants();
	_debug_update();
#endif
}

void GridMap::clear()
{
	_clear_internal();
	clear_baked_meshes();
}

#ifndef DISABLE_DEPRECATED
void GridMap::resource_changed(const Ref<Resource>& p_res) {}
#endif

void GridMap::_update_octants_callback()
{
	if (!awaiting_update) {
		return;
	}

	LocalVector<OctantKey> to_delete;
	to_delete.reserve(octant_map.size());
	for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
		if (_octant_update(E.key)) {
			to_delete.push_back(E.key);
		}
	}

	while (!to_delete.is_empty()) {
		const OctantKey& octantkey = to_delete[0];
		memdelete(octant_map[octantkey]);
		octant_map.erase(octantkey);
		to_delete.remove_at_unordered(0);
	}

	_update_visibility();
	awaiting_update = false;

#ifdef DEBUG_ENABLED
	_debug_update_octants();
#endif
}

void GridMap::set_cell_scale(float p_scale)
{
	cell_scale = p_scale;
	_recreate_octant_data();
}

float GridMap::get_cell_scale() const { return cell_scale; }

Vector3i GridMap::get_octant_coords_from_cell_coords(const Vector3i& p_cell_coords) const
{
	return Vector3i(p_cell_coords.x > 0 ? p_cell_coords.x / octant_size
										: (p_cell_coords.x - (octant_size - 1)) / octant_size,
		p_cell_coords.y > 0 ? p_cell_coords.y / octant_size
							: (p_cell_coords.y - (octant_size - 1)) / octant_size,
		p_cell_coords.z > 0 ? p_cell_coords.z / octant_size
							: (p_cell_coords.z - (octant_size - 1)) / octant_size);
}

LocalVector<GridMap::IndexKey> GridMap::get_index_keys_in_bounds(
	const AABB& p_bounds, bool p_used_only) const
{
	LocalVector<IndexKey> index_keys;
	if (!p_bounds.has_volume()) {
		return index_keys;
	}

	Vector3i cell_coords_start = (p_bounds.position / cell_size).floor();
	// -CMP_EPSILON because we don't want the octants that are just starting at the edge of the
	// bounds.
	Vector3i cell_coords_end =
		((p_bounds.get_end() - Vector3(CMP_EPSILON, CMP_EPSILON, CMP_EPSILON)) / cell_size).floor();

	for (int z = cell_coords_start.z; z < cell_coords_end.z + 1; z++) {
		for (int y = cell_coords_start.y; y < cell_coords_end.y + 1; y++) {
			for (int x = cell_coords_start.x; x < cell_coords_end.x + 1; x++) {
				IndexKey index_key;
				index_key.coords[0] = x;
				index_key.coords[1] = y;
				index_key.coords[2] = z;

				if (p_used_only) {
					const HashMap<IndexKey, Cell, IndexKey>::ConstIterator index_key_kv =
						cell_map.find(index_key);

					if (index_key_kv) {
						index_keys.push_back(index_key);
					}
				}
				else {
					index_keys.push_back(index_key);
				}
			}
		}
	}

	return index_keys;
}

LocalVector<GridMap::OctantKey> GridMap::get_octant_keys_in_bounds(
	const AABB& p_bounds, bool p_used_only) const
{
	LocalVector<OctantKey> octant_keys;
	if (!p_bounds.has_volume()) {
		return octant_keys;
	}

	Vector3i cell_coords_start = (p_bounds.position / cell_size).floor();
	// -CMP_EPSILON because we don't want the octants that are just starting at the edge of the
	// bounds.
	Vector3i cell_coords_end =
		((p_bounds.get_end() - Vector3(CMP_EPSILON, CMP_EPSILON, CMP_EPSILON)) / cell_size).floor();

	OctantKey octant_coords_start = get_octant_key_from_cell_coords(cell_coords_start);
	OctantKey octant_coords_end = get_octant_key_from_cell_coords(cell_coords_end);

	for (int z = octant_coords_start.coords[2]; z < octant_coords_end.coords[2] + 1; z++) {
		for (int y = octant_coords_start.coords[1]; y < octant_coords_end.coords[1] + 1; y++) {
			for (int x = octant_coords_start.coords[0]; x < octant_coords_end.coords[0] + 1; x++) {
				OctantKey octant_key;
				octant_key.coords[0] = x;
				octant_key.coords[1] = y;
				octant_key.coords[2] = z;

				if (p_used_only) {
					const HashMap<OctantKey, Octant*, OctantKey>::ConstIterator octant_kv =
						octant_map.find(octant_key);

					if (octant_kv) {
						Vector3i octant_coord(x, y, z);
						octant_keys.push_back(octant_key);
					}
				}
				else {
					octant_keys.push_back(octant_key);
				}
			}
		}
	}

	return octant_keys;
}

Vector3 GridMap::_get_offset() const
{
	return Vector3(cell_size.x * 0.5 * int(center_x), cell_size.y * 0.5 * int(center_y),
		cell_size.z * 0.5 * int(center_z));
}

void GridMap::clear_baked_meshes()
{
	ERR_FAIL_NULL(Renderer::data);
	for (int i = 0; i < baked_meshes.size(); i++) {
		Renderer::free_rid(baked_meshes[i]);
	}
	baked_meshes.clear();

	_recreate_octant_data();
}

RID GridMap::get_bake_mesh_instance(int p_idx)
{
	ERR_FAIL_INDEX_V(p_idx, baked_meshes.size(), RID());
	return baked_meshes[p_idx];
}

void GridMap::set_debug_show_octants(bool p_enable)
{
#ifdef DEBUG_ENABLED
	if (debug_show_octants == p_enable) {
		return;
	}

	debug_show_octants = p_enable;
	_debug_update();
#endif
}

bool GridMap::get_debug_show_octants() const { return debug_show_octants; }

#if defined(DEBUG_ENABLED) && !defined(NAVIGATION_3D_DISABLED)
void GridMap::_update_navigation_debug_edge_connections()
{
	if (bake_navigation) {
		for (const KeyValue<OctantKey, Octant*>& E : octant_map) {
			_update_octant_navigation_debug_edge_connections_mesh(E.key);
		}
	}
}

void GridMap::_navigation_map_changed(RID p_map)
{
	if (bake_navigation && is_inside_tree() && p_map == get_world_3d()->get_navigation_map()) {
		_update_navigation_debug_edge_connections();
	}
}
#endif // defined(DEBUG_ENABLED) && !defined(NAVIGATION_3D_DISABLED)

void GridMap::_debug_update() {}

void GridMap::_update_octant_navigation_debug_edge_connections_mesh(GridMap::OctantKey const&) {}

void GridMap::set_cell_item(Vector3i const&, int, int) {}

void GridMap::_octant_exit_world(GridMap::OctantKey const&) {}

void GridMap::_update_physics_bodies_characteristics() {}

bool GridMap::_octant_update(GridMap::OctantKey const&) { return true; }

void GridMap::_octant_transform(GridMap::OctantKey const&) {}

void GridMap::_octant_enter_world(GridMap::OctantKey const&) {}

void GridMap::navmesh_parse_init() {}

void GridMap::_debug_update_octants() {}

#ifndef _3D_DISABLED

void initialize_gridmap_module(ModuleInitializationLevel p_level)
{
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
#ifndef NAVIGATION_3D_DISABLED
		GridMap::navmesh_parse_init();
#endif // NAVIGATION_3D_DISABLED
	}
}

void uninitialize_gridmap_module(ModuleInitializationLevel p_level)
{
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}

#endif // _3D_DISABLED
#endif // defined(MODULE_GRIDMAP_ENABLED)

#if defined(MODULE_MESHOPTIMIZER_ENABLED)
#include "servers/display/display_server.hh"

#include "servers/display/display_server.hh"

#include <thirdparty/meshoptimizer/meshoptimizer.h>

void initialize_meshoptimizer_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	SurfaceTool::optimize_vertex_cache_func = meshopt_optimizeVertexCache;
	SurfaceTool::optimize_vertex_fetch_remap_func = meshopt_optimizeVertexFetchRemap;
	SurfaceTool::simplify_func = meshopt_simplify;
	SurfaceTool::simplify_with_attrib_func = meshopt_simplifyWithAttributes;
	SurfaceTool::simplify_scale_func = meshopt_simplifyScale;
	SurfaceTool::generate_remap_func = meshopt_generateVertexRemap;
	SurfaceTool::remap_vertex_func = meshopt_remapVertexBuffer;
	SurfaceTool::remap_index_func = meshopt_remapIndexBuffer;
	SurfaceTool::generate_tangents_func = meshopt_generateTangents;
}

void uninitialize_meshoptimizer_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	SurfaceTool::optimize_vertex_cache_func = nullptr;
	SurfaceTool::optimize_vertex_fetch_remap_func = nullptr;
	SurfaceTool::simplify_func = nullptr;
	SurfaceTool::simplify_scale_func = nullptr;
	SurfaceTool::generate_remap_func = nullptr;
	SurfaceTool::remap_vertex_func = nullptr;
	SurfaceTool::remap_index_func = nullptr;
	SurfaceTool::generate_tangents_func = nullptr;
}
#endif // defined(MODULE_MESHOPTIMIZER_ENABLED)

#endif // _3D_DISABLED

