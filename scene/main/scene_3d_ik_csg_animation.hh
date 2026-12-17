/**************************************************************************/
/*  scene_3d_ik_csg_animation.hh                                          */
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

#pragma once
#ifndef SCENE_MAIN_3D_IK_CSG_ANIMATION_HH
#define SCENE_MAIN_3D_IK_CSG_ANIMATION_HH

#include "scene/main/scene_nodes_3d.hh"


namespace SkeletonModifier3DEnums
{
enum ModifierKind { MODIFIER_BASE, MODIFIER_BONE_CONSTRAINT, MODIFIER_PHYSICAL_BONE_SIMULATOR, MODIFIER_LOOK_AT, MODIFIER_RETARGET, MODIFIER_SPRING_BONE_SIMULATOR, MODIFIER_IK, MODIFIER_XR_BODY };
enum BoneAxis { BONE_AXIS_PLUS_X, BONE_AXIS_MINUS_X, BONE_AXIS_PLUS_Y, BONE_AXIS_MINUS_Y, BONE_AXIS_PLUS_Z, BONE_AXIS_MINUS_Z };
enum BoneDirection { BONE_DIRECTION_PLUS_X, BONE_DIRECTION_MINUS_X, BONE_DIRECTION_PLUS_Y, BONE_DIRECTION_MINUS_Y, BONE_DIRECTION_PLUS_Z, BONE_DIRECTION_MINUS_Z, BONE_DIRECTION_FROM_PARENT };
enum SecondaryDirection { SECONDARY_DIRECTION_NONE, SECONDARY_DIRECTION_PLUS_X, SECONDARY_DIRECTION_MINUS_X, SECONDARY_DIRECTION_PLUS_Y, SECONDARY_DIRECTION_MINUS_Y, SECONDARY_DIRECTION_PLUS_Z, SECONDARY_DIRECTION_MINUS_Z, SECONDARY_DIRECTION_CUSTOM };
enum RotationAxis { ROTATION_AXIS_X, ROTATION_AXIS_Y, ROTATION_AXIS_Z, ROTATION_AXIS_ALL, ROTATION_AXIS_CUSTOM };
enum ConstraintType {
	CONSTRAINT_AIM, CONSTRAINT_CONVERT_TRANSFORM, CONSTRAINT_COPY_TRANSFORM, CONSTRAINT_BONE_TARGET, CONSTRAINT_LIMIT_ANGULAR_VELOCITY, CONSTRAINT_TWIST_DISPERSER,
	TYPE_AIM = CONSTRAINT_AIM, TYPE_CONVERT_TRANSFORM = CONSTRAINT_CONVERT_TRANSFORM, TYPE_COPY_TRANSFORM = CONSTRAINT_COPY_TRANSFORM,
	TYPE_BONE_TARGET = CONSTRAINT_BONE_TARGET, TYPE_LIMIT_ANGULAR_VELOCITY = CONSTRAINT_LIMIT_ANGULAR_VELOCITY, TYPE_TWIST_DISPERSER = CONSTRAINT_TWIST_DISPERSER,
};
enum ReferenceType { REFERENCE_TYPE_BONE, REFERENCE_TYPE_NODE };
enum TransformMode { TRANSFORM_MODE_POSITION, TRANSFORM_MODE_ROTATION, TRANSFORM_MODE_SCALE };
enum TransformFlag { TRANSFORM_FLAG_POSITION = 1, TRANSFORM_FLAG_ROTATION = 2, TRANSFORM_FLAG_SCALE = 4, TRANSFORM_FLAG_ALL = 7 };
enum AxisFlag { AXIS_FLAG_X = 1, AXIS_FLAG_Y = 2, AXIS_FLAG_Z = 4, AXIS_FLAG_ALL = 7 };
enum DisperseMode { DISPERSE_MODE_EVEN, DISPERSE_MODE_WEIGHTED, DISPERSE_MODE_CUSTOM };
enum OriginFrom { ORIGIN_FROM_SELF, ORIGIN_FROM_SPECIFIC_BONE, ORIGIN_FROM_EXTERNAL_NODE };
enum CenterFrom { CENTER_FROM_WORLD_ORIGIN, CENTER_FROM_NODE, CENTER_FROM_BONE };
enum SolverType { SOLVER_TWO_BONE, SOLVER_SPLINE, SOLVER_CCD, SOLVER_FABRIK, SOLVER_JACOBIAN };
enum TargetMode { TARGET_BODY, TARGET_HAND };
enum BodyUpdate { BODY_UPDATE_UPPER_BODY = 1, BODY_UPDATE_LOWER_BODY = 2, BODY_UPDATE_HANDS = 4 };
enum BoneUpdate { BONE_UPDATE_FULL, BONE_UPDATE_ROTATION_ONLY, BONE_UPDATE_MAX };

using BoneJoint = Pair<String, int>;
using DisperseJointSetting = Pair<BoneJoint, Pair<Pair<double, double>, Vector3>>;
using BoneRot = Pair<int, Quaternion>;
using ConstraintSetting = FlatTuple<float, String, int, ReferenceType, String, int, NodePath, bool, bool, BoneAxis, bool, Vector3::Axis, bool, TransformMode, Vector3::Axis, float, float, TransformMode, Vector3::Axis, float, float, uint32_t, uint32_t, uint32_t, BoneJoint, BoneJoint, bool, DisperseMode, bool, Quaternion, LocalVector<DisperseJointSetting>, bool, BoneDirection, float, Ref<Curve>>;
using SpringBone3DJointSetting = FlatTuple<String, int, RotationAxis, Vector3, float, float, float, float, Vector3>;
using SpringBone3DSetting = FlatTuple<bool, String, int, String, int, bool, BoneDirection, float, CenterFrom, NodePath, String, int, bool, float, Ref<Curve>, float, Ref<Curve>, float, Ref<Curve>, float, Ref<Curve>, Vector3, RotationAxis, Vector3, LocalVector<SpringBone3DJointSetting*>, bool, LocalVector<NodePath>, LocalVector<NodePath>, bool, Transform3D, Transform3D>;
using IKModifier3DSolverInfo = FlatTuple<Quaternion, Quaternion, Quaternion, Quaternion, Vector3, Vector3, float>;
using JointSetting = Pair<RotationAxis, Vector3>;
} // namespace SkeletonModifier3DEnums

struct SkeletonModifier3DState
{
	SkeletonModifier3DEnums::ModifierKind kind = SkeletonModifier3DEnums::MODIFIER_BASE;
	bool active = true;
	real_t influence = 1.0;
};

struct BoneConstraint3DState
{
	SkeletonModifier3DEnums::ConstraintType constraint_type = SkeletonModifier3DEnums::CONSTRAINT_COPY_TRANSFORM;
	LocalVector<SkeletonModifier3DEnums::ConstraintSetting> settings;
	String target_bone_name;
	int target_bone = -1;
	bool exclude = false;
	double max_angular_velocity = Math::TAU;
	LocalVector<SkeletonModifier3DEnums::BoneJoint> velocity_joints;
	LocalVector<SkeletonModifier3DEnums::BoneRot> velocity_bones;
	bool velocity_joints_dirty = false;
	bool velocity_init_needed = true;
	bool mutable_bone_axes = true;
};

struct PhysicalBoneSimulator3DState
{
	bool simulating = false;
#ifndef DISABLE_DEPRECATED
	bool is_compat = false;
#endif
};

struct LookAtModifier3DState;
struct RetargetModifier3DState;
struct SpringBoneSimulator3DState;
struct IKChainSetting;
struct IKModifier3DState;
struct XRBodyModifier3DState;

class SkeletonModifier3D : public Node3D
{
	void rebind();

public:
	using ModifierKind = SkeletonModifier3DEnums::ModifierKind;
	static constexpr ModifierKind MODIFIER_BASE = SkeletonModifier3DEnums::MODIFIER_BASE;
	static constexpr ModifierKind MODIFIER_BONE_CONSTRAINT = SkeletonModifier3DEnums::MODIFIER_BONE_CONSTRAINT;
	static constexpr ModifierKind MODIFIER_PHYSICAL_BONE_SIMULATOR = SkeletonModifier3DEnums::MODIFIER_PHYSICAL_BONE_SIMULATOR;
	static constexpr ModifierKind MODIFIER_LOOK_AT = SkeletonModifier3DEnums::MODIFIER_LOOK_AT;
	static constexpr ModifierKind MODIFIER_RETARGET = SkeletonModifier3DEnums::MODIFIER_RETARGET;
	static constexpr ModifierKind MODIFIER_SPRING_BONE_SIMULATOR = SkeletonModifier3DEnums::MODIFIER_SPRING_BONE_SIMULATOR;
	static constexpr ModifierKind MODIFIER_IK = SkeletonModifier3DEnums::MODIFIER_IK;
	static constexpr ModifierKind MODIFIER_XR_BODY = SkeletonModifier3DEnums::MODIFIER_XR_BODY;

	using BoneAxis = SkeletonModifier3DEnums::BoneAxis;
	static constexpr BoneAxis BONE_AXIS_PLUS_X = SkeletonModifier3DEnums::BONE_AXIS_PLUS_X;
	static constexpr BoneAxis BONE_AXIS_MINUS_X = SkeletonModifier3DEnums::BONE_AXIS_MINUS_X;
	static constexpr BoneAxis BONE_AXIS_PLUS_Y = SkeletonModifier3DEnums::BONE_AXIS_PLUS_Y;
	static constexpr BoneAxis BONE_AXIS_MINUS_Y = SkeletonModifier3DEnums::BONE_AXIS_MINUS_Y;
	static constexpr BoneAxis BONE_AXIS_PLUS_Z = SkeletonModifier3DEnums::BONE_AXIS_PLUS_Z;
	static constexpr BoneAxis BONE_AXIS_MINUS_Z = SkeletonModifier3DEnums::BONE_AXIS_MINUS_Z;
	static String get_hint_bone_axis() { return "+X,-X,+Y,-Y,+Z,-Z"; }

	using BoneDirection = SkeletonModifier3DEnums::BoneDirection;
	static constexpr BoneDirection BONE_DIRECTION_PLUS_X = SkeletonModifier3DEnums::BONE_DIRECTION_PLUS_X;
	static constexpr BoneDirection BONE_DIRECTION_MINUS_X = SkeletonModifier3DEnums::BONE_DIRECTION_MINUS_X;
	static constexpr BoneDirection BONE_DIRECTION_PLUS_Y = SkeletonModifier3DEnums::BONE_DIRECTION_PLUS_Y;
	static constexpr BoneDirection BONE_DIRECTION_MINUS_Y = SkeletonModifier3DEnums::BONE_DIRECTION_MINUS_Y;
	static constexpr BoneDirection BONE_DIRECTION_PLUS_Z = SkeletonModifier3DEnums::BONE_DIRECTION_PLUS_Z;
	static constexpr BoneDirection BONE_DIRECTION_MINUS_Z = SkeletonModifier3DEnums::BONE_DIRECTION_MINUS_Z;
	static constexpr BoneDirection BONE_DIRECTION_FROM_PARENT = SkeletonModifier3DEnums::BONE_DIRECTION_FROM_PARENT;
	static String get_hint_bone_direction() { return "+X,-X,+Y,-Y,+Z,-Z,FromParent"; }

	using SecondaryDirection = SkeletonModifier3DEnums::SecondaryDirection;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_NONE = SkeletonModifier3DEnums::SECONDARY_DIRECTION_NONE;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_PLUS_X = SkeletonModifier3DEnums::SECONDARY_DIRECTION_PLUS_X;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_MINUS_X = SkeletonModifier3DEnums::SECONDARY_DIRECTION_MINUS_X;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_PLUS_Y = SkeletonModifier3DEnums::SECONDARY_DIRECTION_PLUS_Y;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_MINUS_Y = SkeletonModifier3DEnums::SECONDARY_DIRECTION_MINUS_Y;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_PLUS_Z = SkeletonModifier3DEnums::SECONDARY_DIRECTION_PLUS_Z;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_MINUS_Z = SkeletonModifier3DEnums::SECONDARY_DIRECTION_MINUS_Z;
	static constexpr SecondaryDirection SECONDARY_DIRECTION_CUSTOM = SkeletonModifier3DEnums::SECONDARY_DIRECTION_CUSTOM;
	static String get_hint_secondary_direction() { return "None,+X,-X,+Y,-Y,+Z,-Z,Custom"; }

	using RotationAxis = SkeletonModifier3DEnums::RotationAxis;
	static constexpr RotationAxis ROTATION_AXIS_X = SkeletonModifier3DEnums::ROTATION_AXIS_X;
	static constexpr RotationAxis ROTATION_AXIS_Y = SkeletonModifier3DEnums::ROTATION_AXIS_Y;
	static constexpr RotationAxis ROTATION_AXIS_Z = SkeletonModifier3DEnums::ROTATION_AXIS_Z;
	static constexpr RotationAxis ROTATION_AXIS_ALL = SkeletonModifier3DEnums::ROTATION_AXIS_ALL;
	static constexpr RotationAxis ROTATION_AXIS_CUSTOM = SkeletonModifier3DEnums::ROTATION_AXIS_CUSTOM;
	static String get_hint_rotation_axis() { return "X,Y,Z,All,Custom"; }

	using ConstraintType = SkeletonModifier3DEnums::ConstraintType;
	static constexpr ConstraintType CONSTRAINT_AIM = SkeletonModifier3DEnums::CONSTRAINT_AIM;
	static constexpr ConstraintType CONSTRAINT_CONVERT_TRANSFORM = SkeletonModifier3DEnums::CONSTRAINT_CONVERT_TRANSFORM;
	static constexpr ConstraintType CONSTRAINT_COPY_TRANSFORM = SkeletonModifier3DEnums::CONSTRAINT_COPY_TRANSFORM;
	static constexpr ConstraintType CONSTRAINT_BONE_TARGET = SkeletonModifier3DEnums::CONSTRAINT_BONE_TARGET;
	static constexpr ConstraintType CONSTRAINT_LIMIT_ANGULAR_VELOCITY = SkeletonModifier3DEnums::CONSTRAINT_LIMIT_ANGULAR_VELOCITY;
	static constexpr ConstraintType CONSTRAINT_TWIST_DISPERSER = SkeletonModifier3DEnums::CONSTRAINT_TWIST_DISPERSER;
	static constexpr ConstraintType TYPE_AIM = CONSTRAINT_AIM;
	static constexpr ConstraintType TYPE_CONVERT_TRANSFORM = CONSTRAINT_CONVERT_TRANSFORM;
	static constexpr ConstraintType TYPE_COPY_TRANSFORM = CONSTRAINT_COPY_TRANSFORM;
	static constexpr ConstraintType TYPE_BONE_TARGET = CONSTRAINT_BONE_TARGET;
	static constexpr ConstraintType TYPE_LIMIT_ANGULAR_VELOCITY = CONSTRAINT_LIMIT_ANGULAR_VELOCITY;
	static constexpr ConstraintType TYPE_TWIST_DISPERSER = CONSTRAINT_TWIST_DISPERSER;

	using ReferenceType = SkeletonModifier3DEnums::ReferenceType;
	static constexpr ReferenceType REFERENCE_TYPE_BONE = SkeletonModifier3DEnums::REFERENCE_TYPE_BONE;
	static constexpr ReferenceType REFERENCE_TYPE_NODE = SkeletonModifier3DEnums::REFERENCE_TYPE_NODE;

	using TransformMode = SkeletonModifier3DEnums::TransformMode;
	static constexpr TransformMode TRANSFORM_MODE_POSITION = SkeletonModifier3DEnums::TRANSFORM_MODE_POSITION;
	static constexpr TransformMode TRANSFORM_MODE_ROTATION = SkeletonModifier3DEnums::TRANSFORM_MODE_ROTATION;
	static constexpr TransformMode TRANSFORM_MODE_SCALE = SkeletonModifier3DEnums::TRANSFORM_MODE_SCALE;

	using TransformFlag = SkeletonModifier3DEnums::TransformFlag;
	static constexpr TransformFlag TRANSFORM_FLAG_POSITION = SkeletonModifier3DEnums::TRANSFORM_FLAG_POSITION;
	static constexpr TransformFlag TRANSFORM_FLAG_ROTATION = SkeletonModifier3DEnums::TRANSFORM_FLAG_ROTATION;
	static constexpr TransformFlag TRANSFORM_FLAG_SCALE = SkeletonModifier3DEnums::TRANSFORM_FLAG_SCALE;
	static constexpr TransformFlag TRANSFORM_FLAG_ALL = SkeletonModifier3DEnums::TRANSFORM_FLAG_ALL;

	using AxisFlag = SkeletonModifier3DEnums::AxisFlag;
	static constexpr AxisFlag AXIS_FLAG_X = SkeletonModifier3DEnums::AXIS_FLAG_X;
	static constexpr AxisFlag AXIS_FLAG_Y = SkeletonModifier3DEnums::AXIS_FLAG_Y;
	static constexpr AxisFlag AXIS_FLAG_Z = SkeletonModifier3DEnums::AXIS_FLAG_Z;
	static constexpr AxisFlag AXIS_FLAG_ALL = SkeletonModifier3DEnums::AXIS_FLAG_ALL;

	using DisperseMode = SkeletonModifier3DEnums::DisperseMode;
	static constexpr DisperseMode DISPERSE_MODE_EVEN = SkeletonModifier3DEnums::DISPERSE_MODE_EVEN;
	static constexpr DisperseMode DISPERSE_MODE_WEIGHTED = SkeletonModifier3DEnums::DISPERSE_MODE_WEIGHTED;
	static constexpr DisperseMode DISPERSE_MODE_CUSTOM = SkeletonModifier3DEnums::DISPERSE_MODE_CUSTOM;

	using OriginFrom = SkeletonModifier3DEnums::OriginFrom;
	static constexpr OriginFrom ORIGIN_FROM_SELF = SkeletonModifier3DEnums::ORIGIN_FROM_SELF;
	static constexpr OriginFrom ORIGIN_FROM_SPECIFIC_BONE = SkeletonModifier3DEnums::ORIGIN_FROM_SPECIFIC_BONE;
	static constexpr OriginFrom ORIGIN_FROM_EXTERNAL_NODE = SkeletonModifier3DEnums::ORIGIN_FROM_EXTERNAL_NODE;

	using CenterFrom = SkeletonModifier3DEnums::CenterFrom;
	static constexpr CenterFrom CENTER_FROM_WORLD_ORIGIN = SkeletonModifier3DEnums::CENTER_FROM_WORLD_ORIGIN;
	static constexpr CenterFrom CENTER_FROM_NODE = SkeletonModifier3DEnums::CENTER_FROM_NODE;
	static constexpr CenterFrom CENTER_FROM_BONE = SkeletonModifier3DEnums::CENTER_FROM_BONE;

	using SolverType = SkeletonModifier3DEnums::SolverType;
	static constexpr SolverType SOLVER_TWO_BONE = SkeletonModifier3DEnums::SOLVER_TWO_BONE;
	static constexpr SolverType SOLVER_SPLINE = SkeletonModifier3DEnums::SOLVER_SPLINE;
	static constexpr SolverType SOLVER_CCD = SkeletonModifier3DEnums::SOLVER_CCD;
	static constexpr SolverType SOLVER_FABRIK = SkeletonModifier3DEnums::SOLVER_FABRIK;
	static constexpr SolverType SOLVER_JACOBIAN = SkeletonModifier3DEnums::SOLVER_JACOBIAN;

	using TargetMode = SkeletonModifier3DEnums::TargetMode;
	static constexpr TargetMode TARGET_BODY = SkeletonModifier3DEnums::TARGET_BODY;
	static constexpr TargetMode TARGET_HAND = SkeletonModifier3DEnums::TARGET_HAND;

	using BodyUpdate = SkeletonModifier3DEnums::BodyUpdate;
	static constexpr BodyUpdate BODY_UPDATE_UPPER_BODY = SkeletonModifier3DEnums::BODY_UPDATE_UPPER_BODY;
	static constexpr BodyUpdate BODY_UPDATE_LOWER_BODY = SkeletonModifier3DEnums::BODY_UPDATE_LOWER_BODY;
	static constexpr BodyUpdate BODY_UPDATE_HANDS = SkeletonModifier3DEnums::BODY_UPDATE_HANDS;

	using BoneUpdate = SkeletonModifier3DEnums::BoneUpdate;
	static constexpr BoneUpdate BONE_UPDATE_FULL = SkeletonModifier3DEnums::BONE_UPDATE_FULL;
	static constexpr BoneUpdate BONE_UPDATE_ROTATION_ONLY = SkeletonModifier3DEnums::BONE_UPDATE_ROTATION_ONLY;
	static constexpr BoneUpdate BONE_UPDATE_MAX = SkeletonModifier3DEnums::BONE_UPDATE_MAX;

	using BoneJoint = SkeletonModifier3DEnums::BoneJoint;
	using DisperseJointSetting = SkeletonModifier3DEnums::DisperseJointSetting;
	using BoneRot = SkeletonModifier3DEnums::BoneRot;
	using ConstraintSetting = SkeletonModifier3DEnums::ConstraintSetting;
	using SpringBone3DJointSetting = SkeletonModifier3DEnums::SpringBone3DJointSetting;
	using SpringBone3DSetting = SkeletonModifier3DEnums::SpringBone3DSetting;
	using IKModifier3DSolverInfo = SkeletonModifier3DEnums::IKModifier3DSolverInfo;
	using JointSetting = SkeletonModifier3DEnums::JointSetting;
	using ChainSetting = IKChainSetting;
	using JointData = Pair<int, int>;

	static inline ConstraintSetting make_constraint_setting() {
		return ConstraintSetting(1.0f, String(), -1, REFERENCE_TYPE_BONE, String(), -1, NodePath(), true, false, BONE_AXIS_PLUS_Y, false, Vector3::AXIS_X, true, TRANSFORM_MODE_POSITION, Vector3::AXIS_X, 0.0f, 0.0f, TRANSFORM_MODE_POSITION, Vector3::AXIS_X, 0.0f, 0.0f, TRANSFORM_FLAG_ALL, AXIS_FLAG_ALL, 0, BoneJoint(String(), -1), BoneJoint(String(), -1), false, DISPERSE_MODE_EVEN, true, Quaternion(), LocalVector<DisperseJointSetting>(), false, BONE_DIRECTION_FROM_PARENT, 0.5f, Ref<Curve>());
	}
	static inline bool _cs_is_relative_effective(const ConstraintSetting &p_s, ConstraintType p_type) {
		if (p_type != CONSTRAINT_AIM && tuple_get<3>(p_s) == REFERENCE_TYPE_NODE) {
			return false;
		}
		return tuple_get<7>(p_s);
	}
	static inline SpringBone3DJointSetting make_joint_setting() {
		return SpringBone3DJointSetting(String(), -1, ROTATION_AXIS_ALL, Vector3(1, 0, 0), 0.1f, 1.0f, 0.0f, 0.0f, Vector3(0, -1, 0));
	}
	static inline Vector3 _joint_get_rotation_axis_vector(const SpringBone3DJointSetting& p_j) {
		switch (tuple_get<2>(p_j)) {
		case ROTATION_AXIS_X: return Vector3(1, 0, 0);
		case ROTATION_AXIS_Y: return Vector3(0, 1, 0);
		case ROTATION_AXIS_Z: return Vector3(0, 0, 1);
		case ROTATION_AXIS_ALL: return Vector3(0, 0, 0);
		case ROTATION_AXIS_CUSTOM: return tuple_get<3>(p_j);
		}
		return Vector3();
	}
	static Vector3 _js_get_rotation_axis_vector(const JointSetting &p_js);
	static Vector3 _js_get_projected_rotation(const JointSetting &p_js, const Quaternion &p_offset, const Vector3 &p_vector);

private:
	SkeletonModifier3DState mod;
	mutable BoneConstraint3DState* bc_state = nullptr;
	mutable PhysicalBoneSimulator3DState* pbs_state = nullptr;
	mutable LookAtModifier3DState* la_state = nullptr;
	mutable RetargetModifier3DState* rt_state = nullptr;
	mutable SpringBoneSimulator3DState* sb_state = nullptr;
	mutable IKModifier3DState* ik_state = nullptr;
	mutable XRBodyModifier3DState* xr_state = nullptr;

	BoneConstraint3DState* _ensure_bone_constraint_state() const;
	PhysicalBoneSimulator3DState* _ensure_physical_bone_state() const;
	LookAtModifier3DState* _ensure_look_at_state() const;
	RetargetModifier3DState* _ensure_retarget_state() const;
	SpringBoneSimulator3DState* _ensure_spring_bone_state() const;
	IKModifier3DState* _ensure_ik_state() const;
	XRBodyModifier3DState* _ensure_xr_body_state() const;
	void _ik_cleanup();
	void _xr_cleanup();

	// Per-kind lifecycle & overlapped dispatch targets
	void _bc_notification(int p_what);
	void _rt_notification(int p_what);
	void _sb_notification(int p_what);
	void _ik_notification(int p_what);
	void _xr_notification(int p_what);

	void _bc_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _pbs_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _rt_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _sb_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _ik_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _xr_skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);

	void _bc_validate_bone_names();
	void _sb_validate_bone_names();
	void _ik_validate_bone_names();

	void _bc_set_active(bool p_active);
	void _pbs_set_active(bool p_active);
	void _rt_set_active(bool p_active);

	void _bc_process_modification(double p_delta);
	void _la_process_modification(double p_delta);
	void _rt_process_modification(double p_delta);
	void _sb_process_modification(double p_delta);
	void _ik_process_modification(double p_delta);
	void _xr_process_modification(double p_delta);

	PackedStringArray _bc_get_configuration_warnings() const;
	PackedStringArray _la_get_configuration_warnings() const;
	PackedStringArray _rt_get_configuration_warnings() const;
	PackedStringArray _ik_get_configuration_warnings() const;
	PackedStringArray _xr_get_configuration_warnings() const;

	// Per-kind overlapped property helpers
	void _bc_set_setting_count(int p_count); int _bc_get_setting_count() const; void _bc_clear_settings();
	void _sb_set_setting_count(int p_count); int _sb_get_setting_count() const; void _sb_clear_settings();
	void _ik_set_setting_count(int p_count); int _ik_get_setting_count() const; void _ik_clear_settings();

	void _bc_set_mutable_bone_axes(bool p_enabled); bool _bc_are_bone_axes_mutable() const;
	void _sb_set_mutable_bone_axes(bool p_enabled); bool _sb_are_bone_axes_mutable() const;
	void _ik_set_mutable_bone_axes(bool p_enabled); bool _ik_are_bone_axes_mutable() const;

	void _bc_set_root_bone_name(int p_index, const String& p_bone_name); String _bc_get_root_bone_name(int p_index) const;
	void _bc_set_root_bone(int p_index, int p_bone); int _bc_get_root_bone(int p_index) const;
	String _sb_get_root_bone_name(int p_index) const; int _sb_get_root_bone(int p_index) const;
	void _ik_set_root_bone_name(int p_index, const String& p_bone_name); String _ik_get_root_bone_name(int p_index) const;
	void _ik_set_root_bone(int p_index, int p_bone); int _ik_get_root_bone(int p_index) const;

	void _bc_set_end_bone_name(int p_index, const String& p_bone_name); String _bc_get_end_bone_name(int p_index) const;
	void _bc_set_end_bone(int p_index, int p_bone); int _bc_get_end_bone(int p_index) const;
	String _sb_get_end_bone_name(int p_index) const; void _sb_set_end_bone(int p_index, int p_bone); int _sb_get_end_bone(int p_index) const;
	void _ik_set_end_bone_name(int p_index, const String& p_bone_name); String _ik_get_end_bone_name(int p_index) const;
	void _ik_set_end_bone(int p_index, int p_bone); int _ik_get_end_bone(int p_index) const;

	void _bc_set_extend_end_bone(int p_index, bool p_enabled); bool _bc_is_end_bone_extended(int p_index) const;
	void _sb_set_extend_end_bone(int p_index, bool p_enabled); bool _sb_is_end_bone_extended(int p_index) const;
	void _ik_set_extend_end_bone(int p_index, bool p_enabled); bool _ik_is_end_bone_extended(int p_index) const;

	void _bc_set_end_bone_direction(int p_index, BoneDirection p_dir); BoneDirection _bc_get_end_bone_direction(int p_index) const;
	void _sb_set_end_bone_direction(int p_index, BoneDirection p_dir); BoneDirection _sb_get_end_bone_direction(int p_index) const;
	void _ik_set_end_bone_direction(int p_index, BoneDirection p_dir); BoneDirection _ik_get_end_bone_direction(int p_index) const;

	void _sb_set_end_bone_length(int p_index, float p_length); float _sb_get_end_bone_length(int p_index) const;
	void _ik_set_end_bone_length(int p_index, float p_length); float _ik_get_end_bone_length(int p_index) const;

	String _bc_get_joint_bone_name(int p_index, int p_joint) const; int _bc_get_joint_bone(int p_index, int p_joint) const;
	void _bc_set_joint_count(int p_index, int p_count); int _bc_get_joint_count(int p_index) const;
	String _sb_get_joint_bone_name(int p_index, int p_joint) const; int _sb_get_joint_bone(int p_index, int p_joint) const;
	int _sb_get_joint_count(int p_index) const;
	String _ik_get_joint_bone_name(int p_index, int p_joint) const; int _ik_get_joint_bone(int p_index, int p_joint) const;
	void _ik_set_joint_count(int p_index, int p_count); int _ik_get_joint_count(int p_index) const;

	void _sb_set_joint_rotation_axis(int p_index, int p_joint, RotationAxis p_axis);
	RotationAxis _sb_get_joint_rotation_axis(int p_index, int p_joint) const;
	Vector3 _sb_get_joint_rotation_axis_vector(int p_index, int p_joint) const;
	void _ik_set_joint_rotation_axis(int p_index, int p_joint, RotationAxis p_axis);
	RotationAxis _ik_get_joint_rotation_axis(int p_index, int p_joint) const;
	Vector3 _ik_get_joint_rotation_axis_vector(int p_index, int p_joint) const;

	String _bc_get_bone_name() const; int _bc_get_bone() const;
	String _la_get_bone_name() const; int _la_get_bone() const;

	// BoneConstraint3D internal helpers
	void _process_aim(int p_index, Skeleton3D *p_skeleton, int p_apply_bone, const Vector3 &p_target, float p_amount);
	void _process_convert(int p_index, Skeleton3D *p_skeleton, int p_apply_bone, const Transform3D &p_destination, float p_amount);
	void _process_copy(int p_index, Skeleton3D *p_skeleton, int p_apply_bone, const Transform3D &p_destination, float p_amount);
	void _process_bone_target(Skeleton3D *p_skeleton);
	void _process_limit_angular_velocity(Skeleton3D *p_skeleton, double p_delta);
	void _process_twist_disperser(Skeleton3D *p_skeleton);
	void _make_velocity_joints_dirty();
	void _update_velocity_joints();
	bool _is_velocity_joint_contained(int p_bone) const;
	void _make_all_twist_joints_dirty();
	void _make_twist_joints_dirty(int p_index);
	void _update_twist_joints(int p_index);
	void _update_twist_curve(int p_index);

	// PhysicalBoneSimulator3D internal helpers
	void _bone_pose_updated(Skeleton3D *skeleton, int p_bone_id);

	// LookAtModifier3D internal helpers
	float remap_damped(float p_from, float p_to, float p_damp_threshold, float p_value) const;
	double get_bspline_y(const Vector2& p_from, const Vector2& p_control, const Vector2& p_to, double p_x) const;
	bool is_intersecting_axis(const Vector3& p_prev, const Vector3& p_current, Vector3::Axis p_flipping_axis, Vector3::Axis p_check_axis, bool p_check_plane = false) const;
	Transform3D look_at_with_axes(const Transform3D& p_rest);
	void init_transition();

	// RetargetModifier3D internal helpers
	void _update_child_skeletons();
	void _reset_child_skeleton_poses();
	void _reset_child_skeletons();
	void _retarget_global_pose();
	void _retarget_pose();
	void _profile_changed(Ref<SkeletonProfile> p_old, Ref<SkeletonProfile> p_new);

	// SpringBoneSimulator3D internal helpers
	void _find_collisions();
	void _process_collisions();
	void _make_collisions_dirty();
	void _init_joints(Skeleton3D* p_skeleton, SpringBone3DSetting* p_setting);
	void _make_joints_dirty(int p_index, bool p_reset = false);

	// IKModifier3D internal helpers
#ifdef TOOLS_ENABLED
	void _sb_make_gizmo_dirty();
	void _ik_make_gizmo_dirty();
	void _make_gizmo_dirty();
	void _update_mutable_info();
#endif
	void _make_all_joints_dirty();
	void _init_joints(Skeleton3D *p_skeleton, int p_index);
	void _update_joints(int p_index);
	void _clear_joints(int p_index);
	void _make_simulation_dirty(int p_index);
	void _update_bone_axis(Skeleton3D *p_skeleton, int p_index);
	void _validate_axes(Skeleton3D *p_skeleton) const;
	void _validate_axis(Skeleton3D *p_skeleton, int p_index, int p_joint) const;
	void _validate_pole_directions(Skeleton3D *p_skeleton) const;
	void _validate_pole_direction(Skeleton3D *p_skeleton, int p_index) const;
	Transform3D _get_two_bone_global_rest(Skeleton3D *p_skeleton, int p_bone, int p_root) const;
	void _process_ik(Skeleton3D *p_skeleton, double p_delta);
	void _process_iterate_joints(double p_delta, Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination);
	void _solve_ccd_iteration(Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination);
	void _solve_fabrik_iteration(Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination);
	void _solve_jacobian_iteration(Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination);
	void _process_spline_joints(double p_delta, Skeleton3D *p_skeleton, ChainSetting *p_setting, Ref<Curve3D> p_curve, const Transform3D &p_curve_space);
	void _process_two_bone_joints(double p_delta, Skeleton3D *p_skeleton, ChainSetting *p_setting, const Vector3 &p_destination, const Vector3 &p_pole_destination);

	// XRBodyModifier3D internal helpers
	void _get_joint_data();
	void _get_body_joint_data();
	void _get_hand_joint_data();
	void _process_body_modification(Skeleton3D *p_skeleton);
	void _process_hand_modification(Skeleton3D *p_skeleton);
	void _tracker_changed(const String &p_tracker_name, int p_tracker_type);

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(SkeletonModifier3D, Node3D)

	void _update_skeleton_path();
	void _skeleton_changed(Skeleton3D* p_old, Skeleton3D* p_new);
	void _validate_bone_names();
	void _set_active(bool p_active);
	void _process_modification(double p_delta);
	bool should_check_node_path();

public:
	ModifierKind get_modifier_kind() const { return mod.kind; }
	virtual PackedStringArray get_configuration_warnings() const override;

	Skeleton3D* get_skeleton() const;
	bool has_process() const;
	bool is_active() const;
	void set_influence(real_t p_influence);
	real_t get_influence() const;
	void process_modification(double p_delta);

	static Vector3 get_vector_from_bone_axis(BoneAxis p_axis);
	static Vector3 get_vector_from_axis(Vector3::Axis p_axis);
	static Vector3::Axis get_axis_from_bone_axis(BoneAxis p_axis);
	static Vector3 limit_length(const Vector3& p_origin, const Vector3& p_destination, float p_length);
	static Quaternion get_local_pose_rotation(Skeleton3D* p_skeleton, int p_bone, const Quaternion& p_global_pose_rotation);
	static Quaternion get_from_to_rotation(const Vector3& p_from, const Vector3& p_to, const Quaternion& p_prev_rot);
	static Quaternion get_from_to_rotation_by_axis(const Vector3& p_from, const Vector3& p_to, const Vector3& p_axis);
	static Quaternion get_swing(const Quaternion& p_rotation, const Vector3& p_axis);
	static Vector3 snap_vector_to_plane(const Vector3& p_plane_normal, const Vector3& p_vector);
	static double symmetrize_angle(double p_angle);
	static double get_roll_angle(const Quaternion& p_rotation, const Vector3& p_roll_axis);
	static Vector3 get_projected_normal(const Vector3& p_a, const Vector3& p_b, const Vector3& p_point);
	static Vector3 get_bone_axis(Skeleton3D *p_skeleton, int p_end_bone, BoneDirection p_direction, bool p_mutable_bone_axes);
	static Vector3::Axis get_secondary_rotation_axis(BoneAxis p_forward_axis, Vector3::Axis p_primary_rotation_axis);
	static Vector3 get_basis_vector_from_bone_axis(const Basis& p_basis, BoneAxis p_axis);
	static Vector2 get_projection_vector(const Vector3& p_vector, Vector3::Axis p_axis);

#ifdef TOOLS_ENABLED
	bool is_processed_on_saving() const;
	static Transform3D get_bone_global_rest_mutable(Skeleton3D *p_skeleton, int p_bone);
	Transform3D get_chain_root_global_rest(int p_index) const;
	Vector3 get_bone_vector(int p_index, int p_joint) const;
#endif

	// Shared / dispatched modifier API
	void set_setting_count(int p_count); int get_setting_count() const; void clear_settings();
	void set_mutable_bone_axes(bool p_enabled); bool are_bone_axes_mutable() const;
	void set_root_bone_name(int p_index, const String &p_bone_name); String get_root_bone_name(int p_index) const;
	void set_root_bone(int p_index, int p_bone); int get_root_bone(int p_index) const;
	void set_end_bone_name(int p_index, const String &p_bone_name); String get_end_bone_name(int p_index) const;
	void set_end_bone(int p_index, int p_bone); int get_end_bone(int p_index) const;
	void set_extend_end_bone(int p_index, bool p_enabled); bool is_end_bone_extended(int p_index) const;
	void set_end_bone_direction(int p_index, BoneDirection p_bone_direction); BoneDirection get_end_bone_direction(int p_index) const;
	void set_end_bone_length(int p_index, float p_length); float get_end_bone_length(int p_index) const;
	String get_joint_bone_name(int p_index, int p_joint) const; int get_joint_bone(int p_index, int p_joint) const;
	void set_joint_count(int p_index, int p_count); int get_joint_count(int p_index) const;
	void set_joint_rotation_axis(int p_index, int p_joint, RotationAxis p_axis); RotationAxis get_joint_rotation_axis(int p_index, int p_joint) const;
	void set_joint_rotation_axis_vector(int p_index, int p_joint, const Vector3 &p_vector); Vector3 get_joint_rotation_axis_vector(int p_index, int p_joint) const;
	void set_bone_name(const String &p_bone_name); String get_bone_name() const;
	void set_bone(int p_bone); int get_bone() const;

	// BoneConstraint3D API
	void set_constraint_type(ConstraintType p_type);
	ConstraintType get_constraint_type() const { return _ensure_bone_constraint_state()->constraint_type; }
	void set_amount(int p_index, float p_amount); float get_amount(int p_index) const;
	void set_apply_bone_name(int p_index, const String &p_name); String get_apply_bone_name(int p_index) const;
	void set_apply_bone(int p_index, int p_bone); int get_apply_bone(int p_index) const;
	void set_reference_type(int p_index, ReferenceType p_type); ReferenceType get_reference_type(int p_index) const;
	void set_reference_bone_name(int p_index, const String &p_name); String get_reference_bone_name(int p_index) const;
	void set_reference_bone(int p_index, int p_bone); int get_reference_bone(int p_index) const;
	void set_reference_node(int p_index, const NodePath &p_node); NodePath get_reference_node(int p_index) const;
	void set_relative(int p_index, bool p_enabled); bool is_relative(int p_index) const;
	void set_additive(int p_index, bool p_enabled); bool is_additive(int p_index) const;
	void set_forward_axis(int p_index, BoneAxis p_axis); BoneAxis get_forward_axis(int p_index) const;
	void set_use_euler(int p_index, bool p_enabled); bool is_using_euler(int p_index) const;
	void set_primary_rotation_axis(int p_index, Vector3::Axis p_axis); Vector3::Axis get_primary_rotation_axis(int p_index) const;
	void set_use_secondary_rotation(int p_index, bool p_enabled); bool is_using_secondary_rotation(int p_index) const;
	void set_apply_transform_mode(int p_index, TransformMode p_transform_mode); TransformMode get_apply_transform_mode(int p_index) const;
	void set_apply_axis(int p_index, Vector3::Axis p_axis); Vector3::Axis get_apply_axis(int p_index) const;
	void set_apply_range_min(int p_index, float p_range_min); float get_apply_range_min(int p_index) const;
	void set_apply_range_max(int p_index, float p_range_max); float get_apply_range_max(int p_index) const;
	void set_reference_transform_mode(int p_index, TransformMode p_transform_mode); TransformMode get_reference_transform_mode(int p_index) const;
	void set_reference_axis(int p_index, Vector3::Axis p_axis); Vector3::Axis get_reference_axis(int p_index) const;
	void set_reference_range_min(int p_index, float p_range_min); float get_reference_range_min(int p_index) const;
	void set_reference_range_max(int p_index, float p_range_max); float get_reference_range_max(int p_index) const;
	void set_copy_flags(int p_index, uint32_t p_copy_flags); uint32_t get_copy_flags(int p_index) const;
	void set_copy_position(int p_index, bool p_enabled); bool is_position_copying(int p_index) const;
	void set_copy_rotation(int p_index, bool p_enabled); bool is_rotation_copying(int p_index) const;
	void set_copy_scale(int p_index, bool p_enabled); bool is_scale_copying(int p_index) const;
	void set_axis_flags(int p_index, uint32_t p_axis_flags); uint32_t get_axis_flags(int p_index) const;
	void set_axis_x_enabled(int p_index, bool p_enabled); bool is_axis_x_enabled(int p_index) const;
	void set_axis_y_enabled(int p_index, bool p_enabled); bool is_axis_y_enabled(int p_index) const;
	void set_axis_z_enabled(int p_index, bool p_enabled); bool is_axis_z_enabled(int p_index) const;
	void set_invert_flags(int p_index, uint32_t p_axis_flags); uint32_t get_invert_flags(int p_index) const;
	void set_axis_x_inverted(int p_index, bool p_enabled); bool is_axis_x_inverted(int p_index) const;
	void set_axis_y_inverted(int p_index, bool p_enabled); bool is_axis_y_inverted(int p_index) const;
	void set_axis_z_inverted(int p_index, bool p_enabled); bool is_axis_z_inverted(int p_index) const;
	void set_chain_count(int p_count); int get_chain_count() const; void clear_chains();
	String get_joint_bone_name(int p_index) const; int get_joint_bone(int p_index) const;
	int get_velocity_joint_count() const;
	void set_max_angular_velocity(double p_angular_velocity); double get_max_angular_velocity() const;
	void set_exclude(bool p_exclude); bool is_exclude() const;
	void reset();
	void set_twist_from_rest(int p_index, bool p_enabled); bool is_twist_from_rest(int p_index) const;
	void set_twist_from(int p_index, const Quaternion &p_from); Quaternion get_twist_from(int p_index) const;
	void set_disperse_mode(int p_index, DisperseMode p_disperse_mode); DisperseMode get_disperse_mode(int p_index) const;
	void set_weight_position(int p_index, float p_position); float get_weight_position(int p_index) const;
	void set_damping_curve(int p_index, const Ref<Curve> &p_damping_curve); Ref<Curve> get_damping_curve(int p_index) const;
	void set_joint_twist_amount(int p_index, int p_joint, float p_amount); float get_joint_twist_amount(int p_index, int p_joint) const;

	// PhysicalBoneSimulator3D API
	bool is_simulating_physics() const;
	int get_bone_count() const;
	Transform3D get_bone_global_pose(int p_bone) const;
	void set_bone_global_pose(int p_bone, const Transform3D &p_pose);
	PhysicsBody3D *get_physical_bone(int p_bone);
	PhysicsBody3D *get_physical_bone_parent(int p_bone);
	void physical_bones_stop_simulation();
	void physical_bones_start_simulation_on(const TypedArray<String> &p_bones);
	void physical_bones_add_collision_exception(RID p_exception);
	void physical_bones_remove_collision_exception(RID p_exception);

	// LookAtModifier3D API
	BoneAxis get_forward_axis() const;
	Vector3::Axis get_primary_rotation_axis() const;
	void set_use_secondary_rotation(bool p_enabled); bool is_using_secondary_rotation() const;
	void set_relative(bool p_enabled); bool is_relative() const;
	void set_origin_from(OriginFrom p_origin_from); OriginFrom get_origin_from() const;
	String get_origin_bone_name() const; int get_origin_bone() const;
	void set_origin_external_node(const NodePath& p_external_node); NodePath get_origin_external_node() const;
	void set_origin_offset(const Vector3& p_offset); Vector3 get_origin_offset() const;
	void set_origin_safe_margin(float p_margin); float get_origin_safe_margin() const;
	void set_target_node(const NodePath& p_target_node); NodePath get_target_node() const;
	void set_duration(float p_duration); float get_duration() const;
	void set_transition_type(Tween::TransitionType p_transition_type); Tween::TransitionType get_transition_type() const;
	void set_ease_type(Tween::EaseType p_ease_type); Tween::EaseType get_ease_type() const;
	void set_use_angle_limitation(bool p_enabled); bool is_using_angle_limitation() const;
	void set_symmetry_limitation(bool p_enabled); bool is_limitation_symmetry() const;
	void set_primary_limit_angle(float p_angle); float get_primary_limit_angle() const;
	void set_primary_damp_threshold(float p_power); float get_primary_damp_threshold() const;
	void set_primary_positive_limit_angle(float p_angle); float get_primary_positive_limit_angle() const;
	void set_primary_positive_damp_threshold(float p_power); float get_primary_positive_damp_threshold() const;
	void set_primary_negative_limit_angle(float p_angle); float get_primary_negative_limit_angle() const;
	void set_primary_negative_damp_threshold(float p_power); float get_primary_negative_damp_threshold() const;
	void set_secondary_limit_angle(float p_angle); float get_secondary_limit_angle() const;
	void set_secondary_damp_threshold(float p_power); float get_secondary_damp_threshold() const;
	void set_secondary_positive_limit_angle(float p_angle); float get_secondary_positive_limit_angle() const;
	void set_secondary_positive_damp_threshold(float p_power); float get_secondary_positive_damp_threshold() const;
	void set_secondary_negative_limit_angle(float p_angle); float get_secondary_negative_limit_angle() const;
	void set_secondary_negative_damp_threshold(float p_power); float get_secondary_negative_damp_threshold() const;
	float get_interpolation_remaining() const;
	bool is_interpolating() const;
	bool is_target_within_limitation() const;

	// RetargetModifier3D API
	void set_use_global_pose(bool p_use_global_pose); bool is_using_global_pose() const;
	void set_enable_flags(uint32_t p_enable_flags); uint32_t get_enable_flags() const;
	void set_position_enabled(bool p_enabled); bool is_position_enabled() const;
	void set_rotation_enabled(bool p_enabled); bool is_rotation_enabled() const;
	void set_scale_enabled(bool p_enabled); bool is_scale_enabled() const;
	void set_profile(Ref<SkeletonProfile> p_profile); Ref<SkeletonProfile> get_profile() const;

	// SpringBoneSimulator3D API
	void set_center_from(int p_index, CenterFrom p_center_from); CenterFrom get_center_from(int p_index) const;
	void set_center_node(int p_index, const NodePath& p_node_path); NodePath get_center_node(int p_index) const;
	String get_center_bone_name(int p_index) const; int get_center_bone(int p_index) const;
	void set_rotation_axis(int p_index, RotationAxis p_axis); RotationAxis get_rotation_axis(int p_index) const;
	void set_rotation_axis_vector(int p_index, const Vector3& p_vector); Vector3 get_rotation_axis_vector(int p_index) const;
	void set_radius(int p_index, float p_radius); float get_radius(int p_index) const;
	void set_radius_damping_curve(int p_index, const Ref<Curve>& p_damping_curve); Ref<Curve> get_radius_damping_curve(int p_index) const;
	void set_stiffness(int p_index, float p_stiffness); float get_stiffness(int p_index) const;
	void set_stiffness_damping_curve(int p_index, const Ref<Curve>& p_damping_curve); Ref<Curve> get_stiffness_damping_curve(int p_index) const;
	void set_drag(int p_index, float p_drag); float get_drag(int p_index) const;
	void set_drag_damping_curve(int p_index, const Ref<Curve>& p_damping_curve); Ref<Curve> get_drag_damping_curve(int p_index) const;
	void set_gravity(int p_index, float p_gravity); float get_gravity(int p_index) const;
	void set_gravity_damping_curve(int p_index, const Ref<Curve>& p_damping_curve); Ref<Curve> get_gravity_damping_curve(int p_index) const;
	void set_gravity_direction(int p_index, const Vector3& p_gravity_direction); Vector3 get_gravity_direction(int p_index) const;
	void set_individual_config(int p_index, bool p_enabled); bool is_config_individual(int p_index) const;
	void set_joint_radius(int p_index, int p_joint, float p_radius); float get_joint_radius(int p_index, int p_joint) const;
	void set_joint_stiffness(int p_index, int p_joint, float p_stiffness); float get_joint_stiffness(int p_index, int p_joint) const;
	void set_joint_drag(int p_index, int p_joint, float p_drag); float get_joint_drag(int p_index, int p_joint) const;
	void set_joint_gravity(int p_index, int p_joint, float p_gravity); float get_joint_gravity(int p_index, int p_joint) const;
	void set_joint_gravity_direction(int p_index, int p_joint, const Vector3& p_gravity_direction); Vector3 get_joint_gravity_direction(int p_index, int p_joint) const;
	void set_enable_all_child_collisions(int p_index, bool p_enabled); bool are_all_child_collisions_enabled(int p_index) const;
	void set_exclude_collision_path(int p_index, int p_collision, const NodePath& p_node_path); NodePath get_exclude_collision_path(int p_index, int p_collision) const;
	void set_exclude_collision_count(int p_index, int p_count); int get_exclude_collision_count(int p_index) const; void clear_exclude_collisions(int p_index);
	void set_collision_path(int p_index, int p_collision, const NodePath& p_node_path); NodePath get_collision_path(int p_index, int p_collision) const;
	void set_collision_count(int p_index, int p_count); int get_collision_count(int p_index) const; void clear_collisions(int p_index);
	void set_external_force(const Vector3& p_force); Vector3 get_external_force() const;

	// IKModifier3D API
	void set_solver_type(SolverType p_solver_type); SolverType get_solver_type() const;
	bool is_iterative_solver() const;
	void set_max_iterations(int p_max_iterations); int get_max_iterations() const;
	void set_min_distance(double p_min_distance); double get_min_distance() const;
	void set_angular_delta_limit(double p_angular_delta_limit); double get_angular_delta_limit() const;
	void set_deterministic(bool p_deterministic); bool is_deterministic() const;
	void set_middle_bone_name(int p_index, const String &p_bone_name); String get_middle_bone_name(int p_index) const;
	void set_middle_bone(int p_index, int p_bone); int get_middle_bone(int p_index) const;
	void set_use_virtual_end(int p_index, bool p_enabled); bool is_using_virtual_end(int p_index) const;
	void set_target_node(int p_index, const NodePath &p_target_node); NodePath get_target_node(int p_index) const;
	void set_pole_node(int p_index, const NodePath &p_pole_node); NodePath get_pole_node(int p_index) const;
	void set_pole_direction(int p_index, SecondaryDirection p_axis); SecondaryDirection get_pole_direction(int p_index) const;
	void set_pole_direction_vector(int p_index, const Vector3 &p_vector); Vector3 get_pole_direction_vector(int p_index) const;
	bool is_valid(int p_index) const;
	void set_path_3d(int p_index, const NodePath &p_path_3d); NodePath get_path_3d(int p_index) const;
	void set_tilt_enabled(int p_index, bool p_enabled); bool is_tilt_enabled(int p_index) const;
	void set_tilt_fade_in(int p_index, int p_size); int get_tilt_fade_in(int p_index) const;
	void set_tilt_fade_out(int p_index, int p_size); int get_tilt_fade_out(int p_index) const;

	// XRBodyModifier3D API
	void set_target_mode(TargetMode p_mode); TargetMode get_target_mode() const;
	void set_tracker_name(const String &p_tracker_name); String get_tracker_name() const;
	void set_body_tracker(const String &p_tracker_name); String get_body_tracker() const;
	void set_hand_tracker(const String &p_tracker_name); String get_hand_tracker() const;
	void set_body_update(uint32_t p_body_update); uint32_t get_body_update() const;
	void set_bone_update(BoneUpdate p_bone_update); BoneUpdate get_bone_update() const;

	SkeletonModifier3D(ModifierKind p_kind = MODIFIER_BASE);
	SkeletonModifier3D(ConstraintType p_type);
	SkeletonModifier3D(SolverType p_solver_type);
	SkeletonModifier3D(TargetMode p_target_mode);
	~SkeletonModifier3D();
};

using BoneConstraint3D = SkeletonModifier3D;
using PhysicalBoneSimulator3D = SkeletonModifier3D;
using LookAtModifier3D = SkeletonModifier3D;
using RetargetModifier3D = SkeletonModifier3D;
using SpringBoneSimulator3D = SkeletonModifier3D;
using IKModifier3D = SkeletonModifier3D;
using XRBodyModifier3D = SkeletonModifier3D;

inline PhysicalBoneSimulator3D* node_as_physical_bone_simulator_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PHYSICAL_BONE_3D)) ? static_cast<PhysicalBoneSimulator3D*>(p_node) : nullptr; }
inline const PhysicalBoneSimulator3D* node_as_physical_bone_simulator_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_PHYSICAL_BONE_3D)) ? static_cast<const PhysicalBoneSimulator3D*>(p_node) : nullptr; }
inline SpringBoneSimulator3D* node_as_spring_bone_simulator_3d(Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_SPRING_BONE_3D)) ? static_cast<SpringBoneSimulator3D*>(p_node) : nullptr; }
inline const SpringBoneSimulator3D* node_as_spring_bone_simulator_3d(const Node* p_node) { return (p_node && (p_node->node_type_flags & Node::NODE_FLAG_SPRING_BONE_3D)) ? static_cast<const SpringBoneSimulator3D*>(p_node) : nullptr; }



namespace AnimationMixerEnums
{
enum AnimationCallbackModeProcess
{
	ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS,
	ANIMATION_CALLBACK_MODE_PROCESS_IDLE,
	ANIMATION_CALLBACK_MODE_PROCESS_MANUAL,
};

enum AnimationCallbackModeMethod
{
	ANIMATION_CALLBACK_MODE_METHOD_DEFERRED,
	ANIMATION_CALLBACK_MODE_METHOD_IMMEDIATE,
};

enum AnimationCallbackModeDiscrete
{
	ANIMATION_CALLBACK_MODE_DISCRETE_DOMINANT,
	ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE,
	ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS,
};
} // namespace AnimationMixerEnums

struct AnimationTrackCache
{
	bool root_motion = false;
	uint64_t setup_pass = 0;
	Animation::TrackType type = Animation::TrackType::TYPE_ANIMATION;
	NodePath path;
	int blend_idx = -1;
	real_t total_weight = 0.0;
	uint64_t animation_instance_weight_applied_at = 0;

	int bone_idx = -1;
	bool loc_used = false;
	bool rot_used = false;
	bool scale_used = false;
	Vector3 init_loc = Vector3(0, 0, 0);
	Quaternion init_rot = Quaternion(0, 0, 0, 1);
	Vector3 init_scale = Vector3(1, 1, 1);
	Vector3 loc;
	Quaternion rot;
	Vector3 scale;

	float init_value = 0.0f;
	float value = 0.0f;
	int shape_index = -1;

	Vector<String> subpath;
	bool is_init = false;
	bool use_continuous = false;
	bool use_discrete = false;
	bool is_using_angle = false;
	bool is_variant_interpolatable = true;

	Ref<AudioStream> audio_stream;
	Ref<AudioStreamPlayback> audio_stream_playback;
	AudioServer::PlaybackType playback_type = {};
	String bus;

	bool playing = false;

	AnimationTrackCache() = default;
	explicit AnimationTrackCache(Animation::TrackType p_type) : type(p_type) {}
	AnimationTrackCache(const AnimationTrackCache&) = default;
	AnimationTrackCache& operator=(const AnimationTrackCache&) = default;
	~AnimationTrackCache() = default;
};

struct AnimationMixerState
{
	using AnimationLibraryData = Pair<String, Ref<AnimationLibrary>>;
	using AnimationData = Pair<Ref<Animation>, String>;
	using PlaybackInfo = FlatTuple<double, double, double, double, bool, bool, Animation::LoopedFlag, real_t, LocalVector<real_t>*>;
	using AnimationInstance = Pair<Ref<Animation>, PlaybackInfo>;

#ifdef TOOLS_ENABLED
	bool editing = false;
	bool dummy = false;
#endif // TOOLS_ENABLED
	bool reset_on_save = true;
	bool is_VLTRVIRTUAL_CALL_post_process_key_value = true;

	LocalVector<AnimationLibraryData> animation_libraries;
	AHashMap<String, AnimationData> animation_set;
	uint64_t animation_set_update_pass = 1;

	AnimationMixerEnums::AnimationCallbackModeProcess callback_mode_process =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_PROCESS_IDLE;
	AnimationMixerEnums::AnimationCallbackModeMethod callback_mode_method =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_METHOD_DEFERRED;
	AnimationMixerEnums::AnimationCallbackModeDiscrete callback_mode_discrete =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE;
	int audio_max_polyphony = 32;
	NodePath root_node;

	bool processing = false;
	bool active = true;

	bool cache_valid = false;
	uint64_t setup_pass = 1;

	AHashMap<Animation::TrackCacheID, AnimationTrackCache*> track_cache;
	AHashMap<Ref<Animation>, LocalVector<AnimationTrackCache*>> animation_track_num_to_track_cache;
	HashSet<AnimationTrackCache*> playing_caches;
	Vector<Node*> playing_audio_stream_players;

	AudioServer::PlaybackType playback_type;

	LocalVector<AnimationInstance> animation_instances;
	uint64_t animation_instance_weight_pass_counter = 0;
	AHashMap<NodePath, int> track_map;
	uint64_t track_map_version = 1;
	int track_count = 0;
	bool deterministic = false;

	NodePath root_motion_track;
	bool root_motion_local = false;
	Vector3 root_motion_position = Vector3(0, 0, 0);
	Quaternion root_motion_rotation = Quaternion(0, 0, 0, 1);
	Vector3 root_motion_scale = Vector3(0, 0, 0);
	Vector3 root_motion_position_accumulator = Vector3(0, 0, 0);
	Quaternion root_motion_rotation_accumulator = Quaternion(0, 0, 0, 1);
	Vector3 root_motion_scale_accumulator = Vector3(1, 1, 1);
};

struct AnimationPlayerState
{
	using BlendKey = Pair<String, String>;

	AHashMap<String, String> animation_next_set;
	String finished_anim;
	float speed_scale = 1.0f;
	double default_blend_time = 0.0;

	bool auto_capture = true;
	double auto_capture_duration = -1.0;
	Tween::TransitionType auto_capture_transition_type = Tween::TRANS_LINEAR;
	Tween::EaseType auto_capture_ease_type = Tween::EASE_IN;

	bool pb_is_enabled = false;
	String pb_animation_name;
	double pb_animation_length = 0.0;
	double pb_pos = 0.0;
	float pb_speed_scale = 1.0f;
	double pb_start_time = 0.0;
	double pb_end_time = 0.0;

	String playback_assigned;
	bool playback_seeked = false;
	bool playback_internal_seeked = false;
	bool playback_started = false;

	HashMap<BlendKey, double> blend_times;
	List<String> playback_queue;
	bool end_reached = false;
	bool end_notify = false;
	String autoplay;
	bool movie_quit_on_finish = false;
	bool clear_cache_on_stop = true;
	bool playing = false;

	double pb_get_start_time() const
	{
		if (pb_is_enabled && (Animation::is_less_approx(pb_start_time, 0) ||
								 Animation::is_greater_approx(pb_start_time, pb_animation_length))) {
			return 0;
		}
		return pb_start_time;
	}

	double pb_get_end_time() const
	{
		if (pb_is_enabled && (Animation::is_less_approx(pb_end_time, 0) ||
								 Animation::is_greater_approx(pb_end_time, pb_animation_length))) {
			return pb_animation_length;
		}
		return pb_end_time;
	}
};

struct AnimationTreeState;
class AnimationNode;
struct AnimationNodeInstance;

class AnimationMixer : public Node
{
	friend class AnimationNode;

public:
	enum MixerKind
	{
		MIXER_BASE,
		MIXER_PLAYER,
		MIXER_TREE,
	};

	using AnimationCallbackModeProcess = AnimationMixerEnums::AnimationCallbackModeProcess;
	static constexpr AnimationCallbackModeProcess ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_PROCESS_PHYSICS;
	static constexpr AnimationCallbackModeProcess ANIMATION_CALLBACK_MODE_PROCESS_IDLE =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_PROCESS_IDLE;
	static constexpr AnimationCallbackModeProcess ANIMATION_CALLBACK_MODE_PROCESS_MANUAL =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_PROCESS_MANUAL;

	using AnimationCallbackModeMethod = AnimationMixerEnums::AnimationCallbackModeMethod;
	static constexpr AnimationCallbackModeMethod ANIMATION_CALLBACK_MODE_METHOD_DEFERRED =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_METHOD_DEFERRED;
	static constexpr AnimationCallbackModeMethod ANIMATION_CALLBACK_MODE_METHOD_IMMEDIATE =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_METHOD_IMMEDIATE;

	using AnimationCallbackModeDiscrete = AnimationMixerEnums::AnimationCallbackModeDiscrete;
	static constexpr AnimationCallbackModeDiscrete ANIMATION_CALLBACK_MODE_DISCRETE_DOMINANT =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_DISCRETE_DOMINANT;
	static constexpr AnimationCallbackModeDiscrete ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_DISCRETE_RECESSIVE;
	static constexpr AnimationCallbackModeDiscrete ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS =
		AnimationMixerEnums::ANIMATION_CALLBACK_MODE_DISCRETE_FORCE_CONTINUOUS;

#ifndef DISABLE_DEPRECATED
	enum AnimationProcessCallback
	{
		ANIMATION_PROCESS_PHYSICS,
		ANIMATION_PROCESS_IDLE,
		ANIMATION_PROCESS_MANUAL,
	};

	enum AnimationMethodCallMode
	{
		ANIMATION_METHOD_CALL_DEFERRED,
		ANIMATION_METHOD_CALL_IMMEDIATE,
	};
#endif // DISABLE_DEPRECATED

	using AnimationLibraryData = AnimationMixerState::AnimationLibraryData;
	using AnimationData = AnimationMixerState::AnimationData;
	using PlaybackInfo = AnimationMixerState::PlaybackInfo;
	using AnimationInstance = AnimationMixerState::AnimationInstance;
	using TrackCache = AnimationTrackCache;
	using BlendKey = AnimationPlayerState::BlendKey;

private:
	MixerKind mixer_kind = MIXER_PLAYER;
	AnimationMixerState mx;
	mutable AnimationPlayerState* player_state = nullptr;
	mutable AnimationTreeState* tree_state = nullptr;

	AnimationPlayerState* _ensure_player_state() const;
	AnimationTreeState* _ensure_tree_state() const;

	Vector<String> _get_animation_list() const
	{
		Vector<String> ret;
		LocalVector<String> animations = get_sorted_animation_list();
		ret.resize(animations.size());
		for (uint32_t i = 0; i < animations.size(); ++i) {
			ret.write[i] = animations[i];
		}
		return ret;
	}

	void _animation_set_cache_update();
	void _animation_added(const String& p_name, const String& p_library);
	void _animation_removed(const String& p_name, const String& p_library);
	void _animation_renamed(
		const String& p_name, const String& p_to_name, const String& p_library);
	void _animation_changed(const String& p_name);
	void _rename_animation(const String& p_from_name, const String& p_to_name);

	void _set_process(bool p_process, bool p_force = false);
	void _clear_caches(bool p_clear_track_cache = true);
	void _clear_audio_streams();
	void _clear_playing_caches();
	bool _update_caches();
	void _create_track_num_to_track_cache_for_animation(const Ref<Animation>& p_animation);

	uint32_t _get_libraries_property_usage() const;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(AnimationMixer, Node)

	void _node_removed(Node* p_node);
	void _set_active(bool p_active);
	void _remove_animation(const String& p_name);

	void _process_animation(double p_delta, bool p_update_only = false);
	bool _blend_pre_process(
		double p_delta, int p_track_count, const AHashMap<NodePath, int>& p_track_map);
	void _blend_capture(double p_delta);
	void _blend_calc_total_weight();
	void _blend_process(double p_delta, bool p_update_only = false);
	void _blend_post_process();
	void blend_capture(double p_delta);

	// Player helpers
	void _play(const String& p_name, double p_custom_blend = -1, float p_custom_scale = 1.0,
		bool p_from_end = false);
	void _capture(const String& p_name, bool p_from_end = false, double p_duration = -1.0,
		Tween::TransitionType p_trans_type = Tween::TRANS_LINEAR,
		Tween::EaseType p_ease_type = Tween::EASE_IN);
	void _process_playback_data(double p_delta, float p_blend, bool p_seeked,
		bool p_internal_seeked, bool p_started);
	void _blend_playback_data(double p_delta, bool p_started);
	void _stop_internal(bool p_reset, bool p_keep_state);
	void _check_immediately_after_start();
	float get_current_blend_amount();

	// Tree helpers
	void _update_properties() const;
	void _update_connections();
	void _add_validation_error(
		const String& p_path, const String& p_error, int p_input_index = -1) const;
	void _update_properties_for_node(
		const String& p_base_path, const Ref<AnimationNode>& p_node) const;
	void _tree_changed();
	void _setup_animation_player();
	void _animation_player_changed();

#ifndef DISABLE_DEPRECATED
	void _set_process_callback_bind_compat_80813(AnimationProcessCallback p_mode);
	AnimationProcessCallback _get_process_callback_bind_compat_80813() const;
	void _set_method_call_mode_bind_compat_80813(AnimationMethodCallMode p_mode);
	AnimationMethodCallMode _get_method_call_mode_bind_compat_80813() const;
	void _set_root_bind_compat_80813(const NodePath& p_root);
	NodePath _get_root_bind_compat_80813() const;
	void _seek_bind_compat_80813(double p_time, bool p_update = false);
	void _play_bind_compat_84906(const String& p_name = String(), double p_custom_blend = -1,
		float p_custom_scale = 1.0, bool p_from_end = false);
	void _play_backwards_bind_compat_84906(
		const String& p_name = String(), double p_custom_blend = -1);
	Vector<String> _get_queue_bind_compat_110767();
	String _get_current_animation_bind_compat_110767() const;
	void _set_current_animation_bind_compat_110767(const String& p_animation);
	String _get_assigned_animation_bind_compat_110767() const;
	void _set_assigned_animation_bind_compat_110767(const String& p_animation);
	String _get_autoplay_bind_compat_110767() const;
	void _set_autoplay_bind_compat_110767(const String& p_name);
	void _set_tree_root_bind_compat_80813(const Ref<AnimationNode>& p_root);
	Ref<AnimationNode> _get_tree_root_bind_compat_80813() const;
	static void _bind_compatibility_methods();
#endif // DISABLE_DEPRECATED

public:
	MixerKind get_mixer_kind() const { return mixer_kind; }

	/* ---- Shared AnimationMixer API ---- */
	void get_animation_library_list(LocalVector<String>* p_animations) const;
	Ref<AnimationLibrary> get_animation_library(const String& p_name) const;
	bool has_animation_library(const String& p_name) const;
	const String& find_animation_library(const Ref<Animation>& p_animation) const;
	void remove_animation_library(const String& p_name);
	void rename_animation_library(const String& p_name, const String& p_new_name);

	LocalVector<String> get_sorted_animation_list() const;
	void get_animation_list(LocalVector<String>* p_animations) const;
	const Ref<Animation>& get_animation(const String& p_name) const;
	const Ref<Animation>& get_animation_or_null(const String& p_name) const;
	bool has_animation(const String& p_name) const;
	String find_animation(const Ref<Animation>& p_animation) const;

	void set_active(bool p_active);
	bool is_active() const;

	void set_deterministic(bool p_deterministic);
	bool is_deterministic() const;

	void set_root_node(const NodePath& p_path);
	NodePath get_root_node() const;

	void set_callback_mode_process(AnimationCallbackModeProcess p_mode);
	AnimationCallbackModeProcess get_callback_mode_process() const;
	AnimationCallbackModeMethod get_callback_mode_method() const;
	void set_callback_mode_discrete(AnimationCallbackModeDiscrete p_mode);
	AnimationCallbackModeDiscrete get_callback_mode_discrete() const;

	void set_audio_max_polyphony(int p_audio_max_polyphony);
	int get_audio_max_polyphony() const;

	void set_root_motion_track(const NodePath& p_track);
	NodePath get_root_motion_track() const;
	void set_root_motion_local(bool p_enabled);
	bool is_root_motion_local() const;

	Vector3 get_root_motion_position() const;
	Quaternion get_root_motion_rotation() const;
	Vector3 get_root_motion_scale() const;
	Vector3 get_root_motion_position_accumulator() const;
	Quaternion get_root_motion_rotation_accumulator() const;
	Vector3 get_root_motion_scale_accumulator() const;

	void make_animation_instance(const String& p_name, const PlaybackInfo& p_playback_info);
	void clear_animation_instances();
	void advance(double p_time);
	void clear_caches();

	void set_reset_on_save_enabled(bool p_enabled);
	bool is_reset_on_save_enabled() const;
	bool can_apply_reset() const;
	void reset();

#ifdef TOOLS_ENABLED
	void set_editing(bool p_editing);
	bool is_editing() const;
	void set_dummy(bool p_dummy);
	bool is_dummy() const;
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif // TOOLS_ENABLED

	PackedStringArray get_configuration_warnings() const override;

	/* ---- AnimationPlayer API ---- */
	void animation_set_next(const String& p_animation, const String& p_next);
	String animation_get_next(const String& p_animation) const;
	void set_blend_time(const String& p_animation1, const String& p_animation2, double p_time);
	double get_blend_time(const String& p_animation1, const String& p_animation2) const;
	void set_default_blend_time(double p_default);
	double get_default_blend_time() const;

	void set_auto_capture(bool p_auto_capture);
	bool is_auto_capture() const;
	void set_auto_capture_duration(double p_auto_capture_duration);
	double get_auto_capture_duration() const;
	void set_auto_capture_transition_type(Tween::TransitionType p_auto_capture_transition_type);
	Tween::TransitionType get_auto_capture_transition_type() const;
	void set_auto_capture_ease_type(Tween::EaseType p_auto_capture_ease_type);
	Tween::EaseType get_auto_capture_ease_type() const;

	void play(const String& p_name = String(), double p_custom_blend = -1,
		float p_custom_scale = 1.0, bool p_from_end = false);
	void play_section_with_markers(const String& p_name = String(),
		const String& p_start_marker = String(), const String& p_end_marker = String(),
		double p_custom_blend = -1, float p_custom_scale = 1.0, bool p_from_end = false);
	void play_section(const String& p_name = String(), double p_start_time = -1,
		double p_end_time = -1, double p_custom_blend = -1, float p_custom_scale = 1.0,
		bool p_from_end = false);
	void play_backwards(const String& p_name = String(), double p_custom_blend = -1);
	void play_section_with_markers_backwards(const String& p_name = String(),
		const String& p_start_marker = String(), const String& p_end_marker = String(),
		double p_custom_blend = -1);
	void play_section_backwards(const String& p_name = String(), double p_start_time = -1,
		double p_end_time = -1, double p_custom_blend = -1);
	void play_with_capture(const String& p_name = String(), double p_duration = -1.0,
		double p_custom_blend = -1, float p_custom_scale = 1.0, bool p_from_end = false,
		Tween::TransitionType p_trans_type = Tween::TRANS_LINEAR,
		Tween::EaseType p_ease_type = Tween::EASE_IN);
	void queue(const String& p_name);
	void clear_queue();
	void pause();
	void stop(bool p_keep_state = false);
	bool is_playing() const;
	String get_current_animation() const;
	void set_current_animation(const String& p_animation);
	String get_assigned_animation() const;
	void set_assigned_animation(const String& p_animation);
	bool is_valid() const;

	void set_speed_scale(float p_speed);
	float get_speed_scale() const;
	float get_playing_speed() const;

	void set_autoplay(const String& p_name);
	String get_autoplay() const;

	void set_movie_quit_on_finish_enabled(bool p_enabled);
	bool is_movie_quit_on_finish_enabled() const;

	void set_clear_cache_on_stop_enabled(bool p_enabled);
	bool is_clear_cache_on_stop_enabled() const;

	void seek_internal(double p_time, bool p_update = false, bool p_update_only = false,
		bool p_is_internal_seek = false);
	void seek(double p_time, bool p_update = false, bool p_update_only = false);

	double get_current_animation_position() const;
	double get_current_animation_length() const;

	void set_section_with_markers(
		const String& p_start_marker = String(), const String& p_end_marker = String());
	void set_section(double p_start_time = -1, double p_end_time = -1);
	void reset_section();

	double get_section_start_time() const;
	double get_section_end_time() const;
	bool has_section() const;

	/* ---- AnimationTree API ---- */
	AnimationNodeInstance& get_node_instance_by_path(const String& p_path);
	AnimationNodeInstance* get_node_instance_by_path_or_null(const String& p_path) const;
#if TOOLS_ENABLED
	Ref<AnimationNode> get_animation_node_by_path(const String& p_path) const;
#endif
	void set_animation_player(const NodePath& p_path);
	NodePath get_animation_player() const;
	void set_root_animation_node(const Ref<AnimationNode>& p_animation_node);
	Ref<AnimationNode> get_root_animation_node() const;
	void set_tree_root(const Ref<AnimationNode>& p_animation_node)
	{
		set_root_animation_node(p_animation_node);
	}
	Ref<AnimationNode> get_tree_root() const { return get_root_animation_node(); }
	void set_advance_expression_base_node(const NodePath& p_path);
	NodePath get_advance_expression_base_node() const;
	bool is_state_invalid() const;
	const AHashMap<String, Pair<LocalVector<String>, LocalVector<Pair<int, String>>>>& get_invalid_instances() const;
	real_t get_connection_activity(const String& p_path, int p_connection) const;
#ifdef TOOLS_ENABLED
	String get_editor_error_message() const;
#endif

	AnimationMixer(MixerKind p_kind = MIXER_PLAYER);
	~AnimationMixer();
};

using AnimationPlayer = AnimationMixer;
using AnimationTree = AnimationMixer;
/**
 * 31540000 seconds mean 1 year... is it too long? It must be longer than any Animation
 * length and Transition xfade time to prevent time inversion for AnimationNodeStateMachine.
 */
#define HUGE_LENGTH 31540000

#ifdef TOOLS_ENABLED
#define ENABLE_ACTIVITY_TRACKING
#endif

struct AnimationNodeInstance;
class AnimationNodeStateMachineTransition;
class AnimationNodeStateMachinePlayback;

class AnimationNode final : public Resource
{
public:
	friend class AnimationMixer;
	friend class AnimationNodeStateMachinePlayback;

	enum Kind
	{
		KIND_BASE = 0,
		KIND_BLEND_NODE,
		KIND_BLEND_TREE,
		KIND_BLEND_SPACE_1D,
		KIND_BLEND_SPACE_2D,
		KIND_STATE_MACHINE,
	};

	enum FilterAction
	{
		FILTER_IGNORE,
		FILTER_PASS,
		FILTER_STOP,
		FILTER_BLEND
	};

	enum StateEndpoint
	{
		ENDPOINT_NONE,
		ENDPOINT_START,
		ENDPOINT_END,
	};

	enum NodeType
	{
		NODE_ANIMATION,
		NODE_ONESHOT,
		NODE_ADD,
		NODE_BLEND,
		NODE_SUB,
		NODE_TIME_SCALE,
		NODE_TIME_SEEK,
		NODE_TRANSITION,
		NODE_OUTPUT,
	};

	enum PlayMode
	{
		PLAY_MODE_FORWARD,
		PLAY_MODE_BACKWARD,
	};

	enum OneShotRequest
	{
		ONE_SHOT_REQUEST_NONE,
		ONE_SHOT_REQUEST_FIRE,
		ONE_SHOT_REQUEST_ABORT,
		ONE_SHOT_REQUEST_FADE_OUT,
	};

	enum MixMode
	{
		MIX_MODE_BLEND,
		MIX_MODE_ADD,
	};

	enum InputFlag : uint8_t { INPUT_AUTO_ADVANCE = 1, INPUT_BREAK_LOOP = 2, INPUT_RESET = 4 };

	enum ConnectionError
	{
		CONNECTION_OK,
		CONNECTION_ERROR_NO_INPUT,
		CONNECTION_ERROR_NO_INPUT_INDEX,
		CONNECTION_ERROR_NO_OUTPUT,
		CONNECTION_ERROR_SAME_NODE,
		CONNECTION_ERROR_CONNECTION_EXISTS,
	};

	enum Dimension
	{
		DIMENSION_1D,
		DIMENSION_2D,
	};

	enum BlendMode
	{
		BLEND_MODE_INTERPOLATED,
		BLEND_MODE_DISCRETE,
		BLEND_MODE_DISCRETE_CARRY,
	};

	enum SyncMode
	{
		SYNC_MODE_NONE,
		SYNC_MODE_INDEPENDENT,
		SYNC_MODE_CYCLIC_MUTABLE,
		SYNC_MODE_CYCLIC_CONSTANT,
	};

	enum StateMachineType
	{
		STATE_MACHINE_TYPE_ROOT,
		STATE_MACHINE_TYPE_NESTED,
		STATE_MACHINE_TYPE_GROUPED,
	};

	enum
	{
		MAX_BLEND_POINTS = 64
	};

	// Leaf and operator blend node state (KIND_BLEND_NODE).
	struct BlendNodeData
	{
		NodeType node_type = NODE_ANIMATION;
		String backward = "backward";
		String animation;
		mutable uint32_t animation_version = 1;
		PlayMode play_mode = PLAY_MODE_FORWARD;
		bool advance_on_start = false;
		bool use_custom_timeline = false;
		double timeline_length = 1.0;
		Animation::LoopMode loop_mode = Animation::LOOP_NONE;
		bool stretch_time_scale = true;
		double start_offset = 0.0;

		double fade_in = 0.0;
		Ref<Curve> fade_in_curve;
		double fade_out = 0.0;
		Ref<Curve> fade_out_curve;
		bool auto_restart = false;
		double auto_restart_delay = 1.0;
		double auto_restart_random_delay = 0.0;
		MixMode mix = MIX_MODE_BLEND;
		bool break_loop_at_end = false;
		bool abort_on_reset = false;
		String request = PNAME("request");
		String active = PNAME("active");
		String internal_active = PNAME("internal_active");
		String fade_in_remaining = "fade_in_remaining";
		String fade_out_remaining = "fade_out_remaining";
		String time_to_restart = "time_to_restart";

		String add_amount = PNAME("add_amount");
		String blend_amount = PNAME("blend_amount");
		String sub_amount = PNAME("sub_amount");
		bool three_way = false;

		String scale = PNAME("scale");
		String seek_request = PNAME("seek_request");
		bool explicit_elapse = true;

		LocalVector<uint8_t> input_data;
		String prev_xfading = "prev_xfading";
		String prev_index = "prev_index";
		String current_index = PNAME("current_index");
		String current_state = PNAME("current_state");
		String transition_request = PNAME("transition_request");
		double xfade_time = 0.0;
		Ref<Curve> xfade_curve;
		bool allow_transition_to_self = false;
		bool pending_update = false;
	};

	// Blend tree graph state (KIND_BLEND_TREE).
	struct BlendTreeData
	{
		struct TreeNodeEntry
		{
			Ref<AnimationNode> node;
			Vector2 position;
			LocalVector<String> connections;
		};

		AHashMap<String, TreeNodeEntry> nodes;
		Vector2 graph_offset;
	};

	// 1D and 2D blend space state (KIND_BLEND_SPACE_1D, KIND_BLEND_SPACE_2D).
	struct BlendSpaceData
	{
		struct BlendPoint
		{
			String name;
			Ref<AnimationNode> node;
			Vector2 position;
		};

		BlendPoint blend_points[MAX_BLEND_POINTS];
		int blend_points_used = 0;
		Vector<Vector3i> triangles;
		String blend_position = "blend_position";
		String closest = "closest";
		Vector2 max_space = Vector2(1, 1);
		Vector2 min_space = Vector2(-1, -1);
		Vector2 snap = Vector2(0.1f, 0.1f);
		String value_label = "value";
		String x_label = "x";
		String y_label = "y";
		BlendMode blend_mode = BLEND_MODE_INTERPOLATED;
		bool auto_triangles = true;
		bool triangles_dirty = false;
		SyncMode sync_mode = SYNC_MODE_NONE;
		double cyclic_length = 0.0;
		double inverted_cycle_length = 0.0;
		LocalVector<double> cached_lengths;
		bool lengths_dirty = true;
		bool is_contain_invalid_point = false;
	};

	// Animation state machine graph and transition state (KIND_STATE_MACHINE).
	struct StateMachineData
	{
		struct StateEntry
		{
			Ref<AnimationNode> node;
			Vector2 position;
		};

		StateMachineType state_machine_type = STATE_MACHINE_TYPE_ROOT;
		HashMap<String, StateEntry> states;
		bool allow_transition_to_self = false;
		bool reset_ends = false;
		String playback = "playback";
		Vector2 graph_offset;
	};

	static LocalVector<String> (*get_editable_animation_list)();

	bool closable = false;
	LocalVector<String> inputs;
	HashSet<NodePath> filter;
	bool filter_enabled = false;

	using NodeTimeInfo = FlatTuple<double, double, double, Animation::LoopMode, bool, bool>;
	static _FORCE_INLINE_ bool _nti_is_looping(const NodeTimeInfo& p_nti)
	{
		return tuple_get<3>(p_nti) != Animation::LOOP_NONE;
	}
	static _FORCE_INLINE_ double _nti_get_remain(const NodeTimeInfo& p_nti, bool p_break_loop = false)
	{
		if ((_nti_is_looping(p_nti) && !p_break_loop) || tuple_get<5>(p_nti)) {
			return HUGE_LENGTH;
		}
		if (_nti_is_looping(p_nti) && p_break_loop && tuple_get<4>(p_nti)) {
			return 0;
		}
		double remain = tuple_get<0>(p_nti) - tuple_get<1>(p_nti);
		if (Math::is_zero_approx(remain)) {
			return 0;
		}
		return remain;
	}

	using InputError = Pair<int, String>;
	using InvalidInstance = Pair<LocalVector<String>, LocalVector<InputError>>;
	using ProcessState = FlatTuple<AnimationTree*, const AHashMap<NodePath, int>*, bool, bool, bool, AHashMap<String, InvalidInstance>, uint64_t>;

	static thread_local ProcessState* tls_process_state;
	static thread_local AnimationNodeInstance* current_instance;

	void _update_filter_cache(
		const ProcessState& p_process_state, const AnimationNodeInstance& p_instance);

	void validate_node(const AnimationTree* p_tree, const String& p_path) const;

	NodeTimeInfo _blend_node(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		AnimationNodeInstance& p_other, AnimationMixer::PlaybackInfo p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false,
		real_t* r_activity = nullptr);
	NodeTimeInfo _pre_process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false);

private:
	Kind kind = KIND_BASE;
	BlendNodeData* blend_data = nullptr;
	BlendTreeData* tree_data = nullptr;
	BlendSpaceData* space_data = nullptr;
	StateMachineData* sm_data = nullptr;

	bool root_node = false;
	bool sync = false;
	StateEndpoint endpoint_type = ENDPOINT_NONE;
	mutable uint32_t filters_version = 1;

	String current_length = "current_length";
	String current_position = "current_position";
	String current_delta = "current_delta";

	void _mark_filters_dirty();
	void _add_node(const Ref<AnimationNode>& p_node);
	void _remove_node(const Ref<AnimationNode>& p_node);
	void _tree_changed();

	// KIND_BLEND_NODE helpers
	void _init_blend_node_inputs();
	void _update_animation_cache(AnimationTree* p_tree, AnimationNodeInstance& p_instance) const;

	// KIND_BLEND_TREE helpers
	void _child_node_changed(const String& p_node);
	void _initialize_node_tree();

	// KIND_BLEND_SPACE_1D / KIND_BLEND_SPACE_2D helpers
	void _set_triangles(const Vector<int>& p_triangles);
	Vector<int> _get_triangles() const;
#ifndef DISABLE_DEPRECATED
	void _retry_set_triangles(const Vector<int>& p_triangles);
	void _add_blend_point_bind_compat_110369(
		const Ref<AnimationNode>& p_node, float p_position, int p_at_index = -1);
	void _add_blend_point_bind_compat_110369(
		const Ref<AnimationNode>& p_node, const Vector2& p_position, int p_at_index = -1);
	static void _bind_compatibility_methods();
#endif
	void _blend_triangle(
		const Vector2& p_pos, const LocalVector<Vector2>& p_points, LocalVector<float>& r_weights);
	void _update_triangles();
	void _queue_auto_triangles();
	void _check_can_sync();

	// KIND_STATE_MACHINE helpers
	bool _can_connect(const String& p_name);
	bool _check_advance_condition(const Ref<AnimationNode> p_state_machine,
		const Ref<AnimationNodeStateMachineTransition> p_transition) const;

public:
	Kind get_kind() const { return kind; }

	_FORCE_INLINE_ double get_process_delta(AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info) const
	{
		return tuple_get<1>(p_playback_info);
	}

	NodeTimeInfo _process(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const AnimationMixer::PlaybackInfo& p_playback_info, bool p_test_only = false);

	void blend_animation(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		const String& p_animation, AnimationMixer::PlaybackInfo& p_playback_info);
	NodeTimeInfo blend_node(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		AnimationNodeInstance* p_other, const AnimationMixer::PlaybackInfo& p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);
	NodeTimeInfo blend_input(ProcessState& p_process_state, AnimationNodeInstance& p_instance,
		int p_input, const AnimationMixer::PlaybackInfo& p_playback_info,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);

	void blend_animation_ex(const String& p_animation, double p_time, double p_delta,
		bool p_seeked, bool p_is_external_seeking, real_t p_blend,
		Animation::LoopedFlag p_looped_flag = Animation::LOOPED_FLAG_NONE);
	double blend_node_ex(const String& p_sub_path, const Ref<AnimationNode>& p_node,
		double p_time, bool p_seek, bool p_is_external_seeking, real_t p_blend,
		FilterAction p_filter = FILTER_IGNORE, bool p_sync = true, bool p_test_only = false);
	double blend_input_ex(int p_input, double p_time, bool p_seek, bool p_is_external_seeking,
		real_t p_blend, FilterAction p_filter = FILTER_IGNORE, bool p_sync = true,
		bool p_test_only = false);

	void add_validation_error(const AnimationTree* p_tree, const String& p_path,
		const String& p_error, int p_input_index = -1) const;
	void make_invalid(
		ProcessState& p_process_state, AnimationNodeInstance& p_instance, const String& p_reason);

	void reset_state() override;
	bool is_parameter_read_only(const String& p_parameter) const;

	using ChildNode = Pair<String, Ref<AnimationNode>>;
	void get_child_nodes(LocalVector<ChildNode>* r_child_nodes);
	String get_caption() const;

	bool add_input(const String& p_name);
	void remove_input(int p_index);
	bool set_input_name(int p_input, const String& p_name);
	String get_input_name(int p_input) const;
	int get_input_count() const;
	int find_input(const String& p_name) const;

	void set_filter_path(const NodePath& p_path, bool p_enable);
	bool is_path_filtered(const NodePath& p_path) const;
	void set_filter_enabled(bool p_enable);
	bool is_filter_enabled() const;
	void set_deletable(bool p_closable);
	bool is_deletable() const;
	bool is_process_testing() const;
	bool has_filter() const;

#ifdef TOOLS_ENABLED
	void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options) const;
#endif

	bool is_root_node() const { return root_node; }
	void set_use_sync(bool p_sync);
	bool is_using_sync() const;

	void set_endpoint_type(StateEndpoint p_endpoint)
	{
		endpoint_type = p_endpoint;
		if (p_endpoint != ENDPOINT_NONE) {
			root_node = true;
		}
	}
	StateEndpoint get_endpoint_type() const { return endpoint_type; }

	Ref<AnimationNode> get_child_by_name(const String& p_name) const;
	Ref<AnimationNode> find_node_by_path(const String& p_name) const;

	// KIND_BLEND_NODE API
	NodeType get_node_type() const { return blend_data ? blend_data->node_type : NODE_ANIMATION; }
	bool is_three_way() const { return blend_data ? blend_data->three_way : false; }

	void set_animation(const String& p_name);
	String get_animation() const;
	void set_play_mode(PlayMode p_play_mode);
	PlayMode get_play_mode() const;
	void set_backward(
		AnimationNodeInstance& p_instance, ProcessState& p_process_state, bool p_backward);
	bool is_backward(AnimationNodeInstance& p_instance, ProcessState& p_process_state) const;
	void set_advance_on_start(bool p_advance_on_start);
	bool is_advance_on_start() const;
	void set_use_custom_timeline(bool p_use_custom_timeline);
	bool is_using_custom_timeline() const;
	void set_timeline_length(double p_length);
	double get_timeline_length() const;
	void set_stretch_time_scale(bool p_stretch_time_scale);
	bool is_stretching_time_scale() const;
	void set_start_offset(double p_offset);
	double get_start_offset() const;
	void set_loop_mode(Animation::LoopMode p_loop_mode);
	Animation::LoopMode get_loop_mode() const;

	void set_fade_in_time(double p_time);
	double get_fade_in_time() const;
	void set_fade_in_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_fade_in_curve() const;
	void set_fade_out_time(double p_time);
	double get_fade_out_time() const;
	void set_fade_out_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_fade_out_curve() const;
	void set_auto_restart_enabled(bool p_enabled);
	void set_auto_restart_delay(double p_time);
	void set_auto_restart_random_delay(double p_time);
	bool is_auto_restart_enabled() const;
	double get_auto_restart_delay() const;
	double get_auto_restart_random_delay() const;
	void set_mix_mode(MixMode p_mix);
	MixMode get_mix_mode() const;
	void set_break_loop_at_end(bool p_enable);
	bool is_loop_broken_at_end() const;
	void set_abort_on_reset(bool p_enable);
	bool is_aborted_on_reset() const;
	void set_explicit_elapse(bool p_enable);
	bool is_explicit_elapse() const;

	void set_input_count(int p_inputs);
	void set_input_as_auto_advance(int p_input, bool p_enable);
	bool is_input_set_as_auto_advance(int p_input) const;
	void set_input_break_loop_at_end(int p_input, bool p_enable);
	bool is_input_loop_broken_at_end(int p_input) const;
	void set_input_reset(int p_input, bool p_enable);
	bool is_input_reset(int p_input) const;
	void set_xfade_time(double p_fade);
	double get_xfade_time() const;
	void set_xfade_curve(const Ref<Curve>& p_curve);
	Ref<Curve> get_xfade_curve() const;

	// Shared KIND_BLEND_NODE (NODE_TRANSITION) & KIND_STATE_MACHINE API
	void set_allow_transition_to_self(bool p_enable);
	bool is_allow_transition_to_self() const;

	// Shared KIND_BLEND_TREE & KIND_STATE_MACHINE graph API
	void add_node(const String& p_name, const Ref<AnimationNode>& p_node,
		const Vector2& p_position = Vector2());
	void replace_node(const String& p_name, Ref<AnimationNode> p_node);
	Ref<AnimationNode> get_node(const String& p_name) const;
	void remove_node(const String& p_name);
	void rename_node(const String& p_name, const String& p_new_name);
	bool has_node(const String& p_name) const;
	String get_node_name(const Ref<AnimationNode>& p_node) const;
	LocalVector<String> get_node_list() const;
	void set_node_position(const String& p_name, const Vector2& p_position);
	Vector2 get_node_position(const String& p_name) const;
	void set_graph_offset(const Vector2& p_graph_offset);
	Vector2 get_graph_offset() const;

	// KIND_BLEND_TREE API
	const LocalVector<String>* get_node_connection_array(const String& p_name) const;
	void connect_node(
		const String& p_input_node, int p_input_index, const String& p_output_node);
	void disconnect_node(const String& p_node, int p_input_index);
	ConnectionError can_connect_node(
		const String& p_input_node, int p_input_index, const String& p_output_node) const;

	// KIND_BLEND_SPACE_1D / KIND_BLEND_SPACE_2D API
	Dimension get_dimension() const { return kind == KIND_BLEND_SPACE_2D ? DIMENSION_2D : DIMENSION_1D; }
	void add_blend_point(const Ref<AnimationNode>& p_node, float p_position,
		int p_at_index = -1, const String& p_name = String());
	void add_blend_point(const Ref<AnimationNode>& p_node, const Vector2& p_position,
		int p_at_index = -1, const String& p_name = String());
	void set_blend_point_position(int p_point, float p_position);
	void set_blend_point_position(int p_point, const Vector2& p_position);
	Vector2 get_blend_point_position(int p_point) const;
	float get_blend_point_position_1d(int p_point) const;
	void set_blend_point_node(int p_point, const Ref<AnimationNode>& p_node);
	Ref<AnimationNode> get_blend_point_node(int p_point) const;
	void set_blend_point_name(int p_point, const String& p_name);
	const String& get_blend_point_name(int p_point) const;
	int find_blend_point_by_name(const String& p_name) const;
	void remove_blend_point(int p_point);
	int get_blend_point_count() const;
	void reorder_blend_point(int p_from_index, int p_to_index);

	bool has_triangle(int p_x, int p_y, int p_z) const;
	void add_triangle(int p_x, int p_y, int p_z, int p_at_index = -1);
	int get_triangle_point(int p_triangle, int p_point);
	void remove_triangle(int p_triangle);
	int get_triangle_count() const;
	Vector2 get_closest_point(const Vector2& p_point);
	void set_auto_triangles(bool p_enable);
	bool get_auto_triangles() const;

	void set_min_space(float p_min);
	void set_min_space(const Vector2& p_min);
	Vector2 get_min_space() const;
	float get_min_space_1d() const;
	void set_max_space(float p_max);
	void set_max_space(const Vector2& p_max);
	Vector2 get_max_space() const;
	float get_max_space_1d() const;
	void set_snap(float p_snap);
	void set_snap(const Vector2& p_snap);
	Vector2 get_snap() const;
	float get_snap_1d() const;

	void set_value_label(const String& p_label);
	String get_value_label() const;
	void set_x_label(const String& p_label);
	String get_x_label() const;
	void set_y_label(const String& p_label);
	String get_y_label() const;
	void set_blend_mode(BlendMode p_blend_mode);
	BlendMode get_blend_mode() const;
	void set_cyclic_length(double p_length);
	double get_cyclic_length() const;
	void set_sync_mode(SyncMode p_sync_mode);
	SyncMode get_sync_mode() const;

	// KIND_STATE_MACHINE API
	bool has_transition(const String& p_from, const String& p_to) const;
	bool has_transition_from(const String& p_from) const;
	bool has_transition_to(const String& p_to) const;
	int find_transition(const String& p_from, const String& p_to) const;
	Vector<int> find_transition_from(const String& p_from) const;
	Vector<int> find_transition_to(const String& p_to) const;
	Ref<AnimationNodeStateMachineTransition> get_transition(int p_transition) const;
	String get_transition_from(int p_transition) const;
	String get_transition_to(int p_transition) const;
	int get_transition_count() const;
	bool is_transition_across_group(int p_transition) const;
	void remove_transition_by_index(const int p_transition);
	void remove_transition(const String& p_from, const String& p_to);
	void set_state_machine_type(StateMachineType p_state_machine_type);
	StateMachineType get_state_machine_type() const;
	void set_reset_ends(bool p_enable);
	bool are_ends_reset() const;
	bool can_edit_node(const String& p_name) const;
	Vector<String> get_nodes_with_transitions_from(const String& p_node) const;
	Vector<String> get_nodes_with_transitions_to(const String& p_node) const;

	AnimationNode(Kind p_kind = KIND_BASE);
	AnimationNode(NodeType p_type, bool p_three_way = false);
	explicit AnimationNode(Dimension p_dimension);
	~AnimationNode();
};

using AnimationNodeBlendNode = AnimationNode;
using AnimationNodeBlendTree = AnimationNode;
using AnimationNodeBlendSpace = AnimationNode;
using AnimationNodeStateMachine = AnimationNode;

// Per instance data, for a node.
// These get created/destroyed when the root AnimationNode is updated, so you cannot use it to store
// persistent data.
struct AnimationNodeInstance
{
	// This makes it faster to access the most commonly used parameters, since we just index an
	// array instead of doing a hash lookup. But unfortunately, these are still Variants, which are
	// quite slow, They are also pointers, which cause a level of indirection.
	//
	// In an ideal world, get_parameter and set_parameter are removed, and everything is made
	// strongly typed (without variant). But that is a ton of work, and this is a good enough
	// optimization for now.
	mutable LocalVector<AnimationNodeInstance*>
		connection_instances; // AnimationNodeInstance* | nullptr
	mutable LocalVector<real_t> track_weights;
	mutable bool blended = false;
	mutable LocalVector<int> filtered_track_indices_cache;
	mutable uint32_t filters_version = 0;
	mutable AHashMap<String, AnimationNodeInstance*>
		child_instances; // Child Name -> AnimationNodeInstance*

	// Multiple AnimationNodeInstances can share the same resource btw.
	Ref<AnimationNode> resource;

	// TODO: these fields are only used during initialization, editor, or slow paths;
	// consider moving them out of this struct.
	String path; // e.g. "parameters/node_name/sub_node_name/"

#ifdef ENABLE_ACTIVITY_TRACKING
	using Activity = Pair<uint64_t, real_t>;
	LocalVector<Activity> input_activity;
#endif

	// Cache for AnimationNodeAnimation
	Ref<Animation> cached_animation;
	uint32_t cached_animation_version = 0;

	// Macro to define all slots.
	// slot index, enum name, member name, variant type, native type
	// you can reuse slot index for different nodes if they don't overlap.
	// Just make sure you update SLOT_MAX accordingly.
#define ANIM_SLOT_LIST(X)                                                                          \
	/* Core parameters. */                                                                         \
	X(0, CURRENT_LENGTH, current_length, Variant::FLOAT, double)                                   \
	X(1, CURRENT_POSITION, current_position, Variant::FLOAT, double)                               \
	X(2, CURRENT_DELTA, current_delta, Variant::FLOAT, double)                                     \
	/* AnimationNodeTimeScale. */                                                                  \
	X(3, TIME_SCALE, scale, Variant::FLOAT, double)                                                \
	/* AnimationNodeTimeSeek. */                                                                   \
	X(3, SEEK_REQUEST, seek_request, Variant::FLOAT, double)                                       \
	/* AnimationNodeAdd2, AnimationNodeAdd3. */                                                    \
	X(3, ADD_AMOUNT, add_amount, Variant::FLOAT, double)                                           \
	/* AnimationNodeBlend2, AnimationNodeBlend3. */                                                \
	X(3, BLEND_AMOUNT, blend_amount, Variant::FLOAT, double)                                       \
	/* AnimationNodeSub2. */                                                                       \
	X(3, SUB_AMOUNT, sub_amount, Variant::FLOAT, double)                                           \
	/* AnimationNodeOneShot. */                                                                    \
	X(3, ONESHOT_TIME_TO_RESTART, time_to_restart, Variant::FLOAT, double)                         \
	X(4, ONESHOT_FADE_IN_REMAINING, fade_in_remaining, Variant::FLOAT, double)                     \
	X(5, ONESHOT_FADE_OUT_REMAINING, fade_out_remaining, Variant::FLOAT, double)                   \
	X(6, ONESHOT_ACTIVE, active, Variant::BOOL, bool)                                              \
	X(7, ONESHOT_INTERNAL_ACTIVE, internal_active, Variant::BOOL, bool)                            \
	X(8, ONESHOT_REQUEST, request, Variant::INT, int)                                              \
	/* AnimationNodeAnimation */                                                                   \
	X(3, ANIMATION_BACKWARD, backward, Variant::BOOL, bool)                                        \
	/* AnimationNodeTransition TODO: Make ref & */                                                 \
	X(3, TRANSITION_REQUEST, transition_request, Variant::STRING, String)                          \
	X(4, CURRENT_INDEX, current_index, Variant::INT, int)                                          \
	X(5, PREV_INDEX, prev_index, Variant::INT, int)                                                \
	X(6, PREV_XFADING, prev_xfading, Variant::FLOAT, double)                                       \
	X(7, CURRENT_STATE, current_state, Variant::STRING, String)                                    \
	/* AnimationNodeBlendSpace1D and AnimationNodeBlendSpace2D,                                    \
	We currently cannot do blend_position, due to type same name but different type */             \
	X(3, CLOSEST, closest, Variant::INT, int)

	enum Slot : uint8_t
	{

#define SLOT_ENUM(index, e, _member, _variant_type, _native_type) SLOT_##e = index,
		ANIM_SLOT_LIST(SLOT_ENUM)
#undef SLOT_ENUM
			SLOT_MAX = 9
	};

#define DEFINE_SET_PARAMETER_METHOD(_index, e, member, _variant_type, native_type)                 \
	_FORCE_INLINE_ void set_parameter_##member(const native_type p_value, bool p_test_only)        \
	{                                                                                              \
		if (p_test_only) {                                                                         \
			return;                                                                                \
		}                                                                                          \
		Variant& prop = *parameter_ptrs_by_slot[SLOT_##e];                                         \
		prop = p_value;                                                                            \
	}
#undef DEFINE_SET_PARAMETER_METHOD

#define DEFINE_GET_PARAMETER_METHOD(_index, e, member, _variant_type, native_type)                 \
	_FORCE_INLINE_ native_type get_parameter_##member() const                                      \
	{                                                                                              \
		return *parameter_ptrs_by_slot[SLOT_##e];                                                  \
	}
#undef DEFINE_GET_PARAMETER_METHOD

	_FORCE_INLINE_ AnimationNodeInstance* get_child_instance_by_path_or_null(
		const String& p_path)
	{
		AnimationNodeInstance** instance_ptr = child_instances.getptr(p_path);
		if (!instance_ptr) {
			return nullptr;
		}
		AnimationNodeInstance* instance = *instance_ptr;
		return instance;
	}

	_FORCE_INLINE_ AnimationNodeInstance& get_child_instance_by_path(const String& p_path)
	{
		AnimationNodeInstance** instance_ptr = child_instances.getptr(p_path);
		CRASH_COND_MSG(
			!instance_ptr, "No child instance found for path: \"" + String(p_path) + "\".");
		AnimationNodeInstance* instance = *instance_ptr;
		CRASH_COND_MSG(
			!instance, "Child instance pointer is null for path: \"" + String(p_path) + "\".");
		return *instance;
	}

	_FORCE_INLINE_ bool is_blended() const { return blended; }
};

struct AnimationTreeState
{
	Ref<AnimationNode> root_animation_node;
	NodePath advance_expression_base_node = NodePath(String("."));
	AnimationNode::ProcessState process_state;
	uint64_t process_pass = 1;
	uint64_t last_track_map_version = 0;
	bool started = true;
	mutable AHashMap<String, AnimationNodeInstance> instance_map;
	mutable bool properties_dirty = true;
	mutable bool validation_dirty = true;
	NodePath animation_player;
};

inline AnimationNodeInstance& AnimationMixer::get_node_instance_by_path(const String& p_path)
{
	AnimationNodeInstance* instance = _ensure_tree_state()->instance_map.getptr(p_path);
	CRASH_COND_MSG(
		instance == nullptr, vformat(R"(No instance found for path "%s".)", String(p_path)));
	return *instance;
}

inline AnimationNodeInstance* AnimationMixer::get_node_instance_by_path_or_null(const String& p_path) const
{
	return _ensure_tree_state()->instance_map.getptr(p_path);
}

#if TOOLS_ENABLED
inline Ref<AnimationNode> AnimationMixer::get_animation_node_by_path(const String& p_path) const
{
	Ref<AnimationNode> current = _ensure_tree_state()->root_animation_node;
	int name_count = String(p_path).substr(0, String(p_path).length() - 1).count("/");
	for (int i = 0; i < name_count; i++) {
		if (current.is_null()) {
			return Ref<AnimationNode>();
		}
		String child_name = String(String(p_path).get_slicec('/', i + 1));
		current = current->get_child_by_name(child_name);
	}
	return current;
}
#endif



using CSGBrushFace = FlatTuple<FixedArray<Vector3, 3>, FixedArray<Vector2, 3>, AABB, bool, bool, int>;
using CSGBrush = Pair<Vector<CSGBrushFace>, Vector<Ref<Material>>>;
inline void csg_brush_regen_face_aabbs(CSGBrush& r_b)
{
	for (int i = 0; i < r_b.first.size(); i++) {
		tuple_get<2>(r_b.first.write[i]) = AABB();
		tuple_get<2>(r_b.first.write[i]).position = tuple_get<0>(r_b.first[i])[0];
		tuple_get<2>(r_b.first.write[i]).expand_to(tuple_get<0>(r_b.first[i])[1]);
		tuple_get<2>(r_b.first.write[i]).expand_to(tuple_get<0>(r_b.first[i])[2]);
	}
}
void csg_brush_build_from_faces(CSGBrush& r_b, const Vector<Vector3>& p_vertices, const Vector<Vector2>& p_uvs,
	const Vector<bool>& p_smooth, const Vector<Ref<Material>>& p_materials,
	const Vector<bool>& p_invert_faces);
void csg_brush_copy_from(CSGBrush& r_b, const CSGBrush& p_brush, const Transform3D& p_xform);

#ifndef PHYSICS_3D_DISABLED

#endif // PHYSICS_3D_DISABLED

class NavigationMesh;
class NavigationMeshSourceGeometryData3D;

class CSGShape3D : public Node3D
{
public:
	enum ShapeType
	{
		SHAPE_COMBINER,
		SHAPE_BOX,
		SHAPE_SPHERE,
		SHAPE_CYLINDER,
		SHAPE_TORUS,
		SHAPE_MESH,
		SHAPE_POLYGON,
	};

	enum Operation
	{
		OPERATION_UNION,
		OPERATION_INTERSECTION,
		OPERATION_SUBTRACTION,
	};

	enum PolygonMode
	{
		POLYGON_MODE_DEPTH,
		POLYGON_MODE_SPIN,
		POLYGON_MODE_PATH,
	};

	enum PathIntervalType
	{
		PATH_INTERVAL_DISTANCE,
		PATH_INTERVAL_SUBDIVIDE,
	};

	enum PathRotation
	{
		PATH_ROTATION_POLYGON,
		PATH_ROTATION_PATH,
		PATH_ROTATION_PATH_FOLLOW,
	};

	RenderInstance3D render_instance;

private:
	ShapeType shape_type = SHAPE_BOX;
	Operation operation = OPERATION_UNION;
	CSGShape3D* parent_shape = nullptr;

	CSGBrush* brush = nullptr;
	AABB node_aabb;

	bool dirty = false;
	bool last_visible = false;
	float snap = 0.001f;

	bool autosmooth = false;
	float smoothing_angle = 50.0f;

#ifndef PHYSICS_3D_DISABLED
	bool use_collision = false;
	uint32_t collision_layer = 1;
	uint32_t collision_mask = 1;
	real_t collision_priority = 1.0;
	Ref<Shape3D> root_collision_shape;
	RID root_collision_body;
	RID root_collision_debug_instance;
	Transform3D debug_shape_old_transform;
#endif // PHYSICS_3D_DISABLED

	bool calculate_tangents = true;
	Ref<ArrayMesh> root_mesh;

	// Shared primitive fields
	bool flip_faces = false;
	bool smooth_faces = true;
	Ref<Material> material;

	// Box / Cylinder / Sphere / Torus parameters
	Vector3 size = Vector3(1, 1, 1);
	float radius = 0.5f;
	float height = 2.0f;
	float inner_radius = 0.5f;
	float outer_radius = 1.0f;
	int radial_segments = 12;
	int rings = 6;
	int sides = 8;
	int ring_sides = 6;
	bool cone = false;

	// Mesh parameters
	Ref<Mesh> mesh;

	// Polygon parameters
	Vector<Vector2> polygon;
	PolygonMode polygon_mode = POLYGON_MODE_DEPTH;
	float depth = 1.0f;
	float spin_degrees = 360.0f;
	int spin_sides = 8;
	NodePath path_node;
	PathIntervalType path_interval_type = PATH_INTERVAL_DISTANCE;
	float path_interval = 1.0f;
	float path_simplify_angle = 0.0f;
	PathRotation path_rotation = PATH_ROTATION_PATH_FOLLOW;
	bool path_rotation_accurate = false;
	bool path_local = false;
	Path3D* path = nullptr;
	bool path_continuous_u = true;
	real_t path_u_distance = 1.0;
	bool path_joined = false;

#ifndef PHYSICS_3D_DISABLED
	void _update_collision_faces();
	bool _is_debug_collision_shape_visible();
	void _update_debug_collision_shape();
	void _clear_debug_collision_shape();
	void _on_transform_changed();
	Vector<Vector3> _get_brush_collision_faces();
#endif // PHYSICS_3D_DISABLED

	CSGBrush* _create_brush_from_arrays(const Vector<Vector3>& p_vertices,
		const Vector<Vector2>& p_uv, const Vector<bool>& p_smooth,
		const Vector<Ref<Material>>& p_materials);
	CSGBrush* _build_brush();
	CSGBrush* _build_box_brush();
	CSGBrush* _build_sphere_brush();
	CSGBrush* _build_cylinder_brush();
	CSGBrush* _build_torus_brush();
	CSGBrush* _build_mesh_brush();
	CSGBrush* _build_polygon_brush();
	CSGBrush* _get_brush();

	void _make_dirty(bool p_parent_removing = false);
	void _path_exited();
	bool _is_editable_3d_polygon() const;
	bool _has_editable_3d_polygon_no_depth() const;

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(CSGShape3D, Node3D)
	virtual void fti_update_servers_xform() override;
	PackedStringArray get_configuration_warnings() const override;

public:
	virtual bool has_render_instance() const override { return true; }
	RID get_instance() const { return render_instance.get_instance(); }
	void set_base(const RID& p_base) { render_instance.set_base(p_base); }
	RID get_base() const { return render_instance.get_base(); }

	void set_shape_type(ShapeType p_type);
	ShapeType get_shape_type() const { return shape_type; }

	void update_shape();

	void set_operation(Operation p_operation);
	Operation get_operation() const;

	Vector<Vector3> get_brush_faces();
	AABB get_aabb() const;

#ifndef PHYSICS_3D_DISABLED
	void set_use_collision(bool p_enable);
	bool is_using_collision() const;

	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_layer_value(int p_layer_number, bool p_value);
	bool get_collision_layer_value(int p_layer_number) const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	RID _get_root_collision_instance() const;

	void set_collision_priority(real_t p_priority);
	real_t get_collision_priority() const;

	void set_autosmooth(bool p_smooth);
	bool is_autosmooth() const;

	void set_smoothing_angle(const float p_angle);
	float get_smoothing_angle() const;
#endif // PHYSICS_3D_DISABLED

#ifndef DISABLE_DEPRECATED
	void set_snap(float p_snap);
	float get_snap() const;
#endif // DISABLE_DEPRECATED

	void set_calculate_tangents(bool p_calculate_tangents);
	bool is_calculating_tangents() const;

	bool is_root_shape() const;

	Ref<ArrayMesh> bake_static_mesh();
#ifndef PHYSICS_3D_DISABLED
	Ref<Shape3D> bake_collision_shape();
#endif // PHYSICS_3D_DISABLED

	Ref<TriangleMesh> generate_triangle_mesh() const;

	// Primitive / Shape parameters
	void set_flip_faces(bool p_invert);
	bool get_flip_faces() const;

	void set_smooth_faces(bool p_smooth_faces);
	bool get_smooth_faces() const;

	void set_material(const Ref<Material>& p_material);
	Ref<Material> get_material() const;

	void set_size(const Vector3& p_size);
	Vector3 get_size() const { return size; }

	void set_radius(float p_radius);
	float get_radius() const { return radius; }

	void set_height(float p_height);
	float get_height() const { return height; }

	void set_inner_radius(float p_radius);
	float get_inner_radius() const { return inner_radius; }

	void set_outer_radius(float p_radius);
	float get_outer_radius() const { return outer_radius; }

	void set_radial_segments(int p_segments);
	int get_radial_segments() const { return radial_segments; }

	void set_rings(int p_rings);
	int get_rings() const { return rings; }

	void set_sides(int p_sides);
	int get_sides() const { return sides; }

	void set_ring_sides(int p_ring_sides);
	int get_ring_sides() const { return ring_sides; }

	void set_cone(bool p_cone);
	bool is_cone() const { return cone; }

	void set_mesh(const Ref<Mesh>& p_mesh);
	Ref<Mesh> get_mesh() const { return mesh; }

	void set_polygon(const Vector<Vector2>& p_polygon);
	Vector<Vector2> get_polygon() const { return polygon; }

	void set_polygon_mode(PolygonMode p_mode);
	PolygonMode get_polygon_mode() const { return polygon_mode; }

	void set_depth(float p_depth);
	float get_depth() const { return depth; }

	void set_spin_degrees(float p_degrees);
	float get_spin_degrees() const { return spin_degrees; }

	void set_spin_sides(int p_sides);
	int get_spin_sides() const { return spin_sides; }

	void set_path_node(const NodePath& p_path);
	NodePath get_path_node() const { return path_node; }

	void set_path_interval_type(PathIntervalType p_type);
	PathIntervalType get_path_interval_type() const { return path_interval_type; }

	void set_path_interval(float p_interval);
	float get_path_interval() const { return path_interval; }

	void set_path_simplify_angle(float p_angle);
	float get_path_simplify_angle() const { return path_simplify_angle; }

	void set_path_rotation(PathRotation p_rotation);
	PathRotation get_path_rotation() const { return path_rotation; }

	void set_path_rotation_accurate(bool p_accurate);
	bool get_path_rotation_accurate() const { return path_rotation_accurate; }

	void set_path_local(bool p_local);
	bool is_path_local() const { return path_local; }

	void set_path_continuous_u(bool p_enable);
	bool is_path_continuous_u() const { return path_continuous_u; }

	void set_path_u_distance(real_t p_distance);
	real_t get_path_u_distance() const { return path_u_distance; }

	void set_path_joined(bool p_joined);
	bool is_path_joined() const { return path_joined; }

#ifndef NAVIGATION_3D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;

public:
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationMesh>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData3D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_3D_DISABLED

	CSGShape3D(ShapeType p_type = SHAPE_BOX);
	~CSGShape3D();
};

class NavigationMesh;
class NavigationMeshSourceGeometryData3D;
#ifndef PHYSICS_3D_DISABLED
class PhysicsMaterial;
#endif // PHYSICS_3D_DISABLED

class GridMap : public Node3D
{
	enum DebugVisibilityMode
	{
		DEBUG_VISIBILITY_MODE_DEFAULT,
		DEBUG_VISIBILITY_MODE_FORCE_SHOW,
		DEBUG_VISIBILITY_MODE_FORCE_HIDE,
	};

	enum
	{
		MAP_DIRTY_TRANSFORMS = 1,
		MAP_DIRTY_INSTANCES = 2,
	};

	union IndexKey
	{
		int16_t coords[3];
		uint64_t key = 0;

		static uint32_t hash(const IndexKey& p_key) { return hash_one_uint64(p_key.key); }

		_FORCE_INLINE_ bool operator<(const IndexKey& p_key) const { return key < p_key.key; }

		_FORCE_INLINE_ bool operator==(const IndexKey& p_key) const { return key == p_key.key; }

		_FORCE_INLINE_ operator Vector3i() const { return Vector3i(coords[0], coords[1], coords[2]); }

		uint32_t hash() const { return operator Vector3i().hash(); }

		IndexKey(Vector3i p_vector)
		{
			coords[0] = (int16_t)p_vector.x;
			coords[1] = (int16_t)p_vector.y;
			coords[2] = (int16_t)p_vector.z;
		}

		IndexKey() {}
	};

	using Cell = uint32_t;
	using Octant = FlatTuple<HashSet<IndexKey>, RID, RID, RID, Ref<ArrayMesh>, bool, RID>;

	union OctantKey
	{
		int16_t coords[4];
		uint64_t key = 0;

		static uint32_t hash(const OctantKey& p_key) { return hash_one_uint64(p_key.key); }

		_FORCE_INLINE_ bool operator==(const OctantKey& p_key) const { return key == p_key.key; }

		OctantKey() {}
	};

	OctantKey get_octant_key_from_index_key(const IndexKey& p_index_key) const;
	OctantKey get_octant_key_from_cell_coords(const Vector3i& p_cell_coords) const;

#ifndef PHYSICS_3D_DISABLED
	uint32_t collision_layer = 1;
	uint32_t collision_mask = 1;
	real_t collision_priority = 1.0;
	DebugVisibilityMode collision_visibility_mode = DEBUG_VISIBILITY_MODE_DEFAULT;
	Ref<PhysicsMaterial> physics_material;
#endif // PHYSICS_3D_DISABLED
	bool bake_navigation = false;
	RID map_override;

	Transform3D last_transform;

	bool _in_tree = false;
	Vector3 cell_size = Vector3(2, 2, 2);
	int octant_size = 8;
	bool center_x = true;
	bool center_y = true;
	bool center_z = true;
	float cell_scale = 1.0;

	bool recreating_octants = false;

	Ref<MeshLibrary> mesh_library;

	HashMap<OctantKey, Octant*, OctantKey> octant_map;
	HashMap<IndexKey, Cell, IndexKey> cell_map;

	void _recreate_octant_data();


	_FORCE_INLINE_ Vector3 _octant_get_offset(const OctantKey& p_key) const
	{
		return Vector3(p_key.coords[0], p_key.coords[1], p_key.coords[2]) * cell_size * octant_size;
	}

#ifndef PHYSICS_3D_DISABLED
	void _update_physics_bodies_collision_properties();
	void _update_physics_bodies_characteristics();
#endif // PHYSICS_3D_DISABLED
	void _octant_enter_world(const OctantKey& p_key);
	void _octant_exit_world(const OctantKey& p_key);
	bool _octant_update(const OctantKey& p_key);
	void _octant_clean_up(const OctantKey& p_key);
	void _octant_transform(const OctantKey& p_key);
#if defined(DEBUG_ENABLED) && !defined(NAVIGATION_3D_DISABLED)
	void _update_octant_navigation_debug_edge_connections_mesh(const OctantKey& p_key);
	void _navigation_map_changed(RID p_map);
	void _update_navigation_debug_edge_connections();
#endif // defined(DEBUG_ENABLED) && !defined(NAVIGATION_3D_DISABLED)
	bool awaiting_update = false;

	void _queue_octants_dirty();
	void _update_octants_callback();

#ifndef DISABLE_DEPRECATED
	void resource_changed(const Ref<Resource>& p_res);
#endif

	void _clear_internal();

	Vector3 _get_offset() const;

	Vector<RID> baked_meshes;

	bool debug_show_octants = false;
	Color debug_octant_color = Color(1.0, 1.0, 1.0, 1.0);
#ifdef DEBUG_ENABLED
	bool debug_dirty = false;
	Ref<StandardMaterial3D> debug_octant_line_material;

	void _debug_update();
	void _debug_update_octants();
	void _debug_clear_octants();

	RID debug_octant_line_mesh_rid;

	using OctantDebug = Pair<RID, RID>;

	HashMap<OctantKey, OctantDebug*, OctantKey> debug_octant_map;

#endif // DEBUG_ENABLED

protected:
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(GridMap, Node3D)
	void _update_visibility();

public:
	enum
	{
		INVALID_CELL_ITEM = -1
	};

#ifndef PHYSICS_3D_DISABLED
	void set_collision_layer(uint32_t p_layer);
	uint32_t get_collision_layer() const;

	void set_collision_mask(uint32_t p_mask);
	uint32_t get_collision_mask() const;

	void set_collision_layer_value(int p_layer_number, bool p_value);
	bool get_collision_layer_value(int p_layer_number) const;

	void set_collision_mask_value(int p_layer_number, bool p_value);
	bool get_collision_mask_value(int p_layer_number) const;

	void set_collision_priority(real_t p_priority);
	real_t get_collision_priority() const;

	void set_collision_visibility_mode(DebugVisibilityMode p_visibility_mode);
	DebugVisibilityMode get_collision_visibility_mode() const;

	void set_physics_material(Ref<PhysicsMaterial> p_material);
	Ref<PhysicsMaterial> get_physics_material() const;

#endif // PHYSICS_3D_DISABLED

	void set_bake_navigation(bool p_bake_navigation);
	bool is_baking_navigation();

#ifndef NAVIGATION_3D_DISABLED
	void set_navigation_map(RID p_navigation_map);
	RID get_navigation_map() const;
#endif // NAVIGATION_3D_DISABLED

	void set_mesh_library(const Ref<MeshLibrary>& p_mesh_library);
	Ref<MeshLibrary> get_mesh_library() const;

	void set_cell_size(const Vector3& p_size);
	Vector3 get_cell_size() const;

	void set_octant_size(int p_size);
	int get_octant_size() const;

	void set_center_x(bool p_enable);
	bool get_center_x() const;
	void set_center_y(bool p_enable);
	bool get_center_y() const;
	void set_center_z(bool p_enable);
	bool get_center_z() const;

	void set_cell_item(const Vector3i& p_position, int p_item, int p_rot = 0);
	int get_cell_item(const Vector3i& p_position) const;
	int get_cell_item_orientation(const Vector3i& p_position) const;
	Basis get_cell_item_basis(const Vector3i& p_position) const;
	Basis get_basis_with_orthogonal_index(int p_index) const;
	int get_orthogonal_index_from_basis(const Basis& p_basis) const;

	Vector3i local_to_map(const Vector3& p_local_position) const;
	Vector3 map_to_local(const Vector3i& p_map_position) const;

	void set_cell_scale(float p_scale);
	float get_cell_scale() const;

	TypedArray<Vector3i> get_used_cells() const;
	TypedArray<Vector3i> get_used_cells_by_item(int p_item) const;

	TypedArray<Vector3i> get_used_octants() const;
	TypedArray<Vector3i> get_used_octants_by_item(int p_item) const;

	TypedArray<Vector3i> get_used_cells_in_octant(const Vector3i& p_octant_coords) const;
	TypedArray<Vector3i> get_used_cells_in_octant_by_item(
		const Vector3i& p_octant_coords, int p_item) const;

	// Fastpath functions for native modules that do not use Variant/TypedArray.
	LocalVector<IndexKey> get_index_keys_in_bounds(
		const AABB& p_bounds, bool p_used_only = true) const;
	LocalVector<OctantKey> get_octant_keys_in_bounds(
		const AABB& p_bounds, bool p_used_only = true) const;

	TypedArray<Vector3i> get_octants_in_bounds(const AABB& p_bounds) const;
	TypedArray<Vector3i> get_used_octants_in_bounds(const AABB& p_bounds) const;

	Vector3i get_octant_coords_from_cell_coords(const Vector3i& p_cell_coords) const;

#ifndef PHYSICS_3D_DISABLED
	RID get_physics_body_from_octant_coord(const Vector3i& p_octant_coords) const;
#endif

	void clear_baked_meshes();
	void make_baked_meshes(bool p_gen_lightmap_uv = false, float p_lightmap_uv_texel_size = 0.1);

	void clear();

	RID get_bake_mesh_instance(int p_idx);

	void set_debug_show_octants(bool p_enable);
	bool get_debug_show_octants() const;

	void set_debug_octant_color(const Color& p_color);
	Color get_debug_octant_color() const;

#ifndef NAVIGATION_3D_DISABLED
private:
	static RID _navmesh_source_geometry_parser;
#endif // NAVIGATION_3D_DISABLED

public:
#ifndef NAVIGATION_3D_DISABLED
	static void navmesh_parse_init();
	static void navmesh_parse_source_geometry(const Ref<NavigationMesh>& p_navigation_mesh,
		Ref<NavigationMeshSourceGeometryData3D> p_source_geometry_data, Node* p_node);
#endif // NAVIGATION_3D_DISABLED

	GridMap();
	~GridMap();
};


#endif // SCENE_MAIN_3D_IK_CSG_ANIMATION_HH
