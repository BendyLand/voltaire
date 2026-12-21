/**************************************************************************/
/*  scene_nodes_2d_3d.cc                                                  */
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

#ifndef _3D_DISABLED
#if !defined(DISABLE_DEPRECATED) && !defined(PHYSICS_3D_DISABLED)
#endif // _DISABLE_DEPRECATED && PHYSICS_3D_DISABLED

// ---------------------------------------------------------------------------
// SkinReference
// ---------------------------------------------------------------------------

void SkinReference::_skin_changed()
{
	if (skeleton_node) {
		skeleton_node->_make_dirty();
	}
	skeleton_version = 0;
}

RID SkinReference::get_skeleton() const { return skeleton; }

Ref<Skin> SkinReference::get_skin() const { return skin; }

SkinReference::~SkinReference()
{
	ERR_FAIL_NULL(Renderer::data);
	if (skeleton_node) {
		skeleton_node->skin_bindings.erase(this);
	}
	Renderer::free_rid(skeleton);
}

// ---------------------------------------------------------------------------
// Skeleton3D
// ---------------------------------------------------------------------------


void Skeleton3D::_make_dirty()
{
	if (dirty) {
		return;
	}
	dirty = true;
	_update_deferred(UPDATE_FLAG_POSE);
}

void Skeleton3D::_update_bone_names() const
{
	String names;
	for (uint32_t i = 0; i < bones.size(); i++) {
		if (i > 0) {
			names += ",";
		}
		names += bones[i].name;
	}
	concatenated_bone_names = String(names);
}

String Skeleton3D::get_concatenated_bone_names() const
{
	if (concatenated_bone_names == String()) {
		_update_bone_names();
	}
	return concatenated_bone_names;
}

void Skeleton3D::set_modifier_callback_mode_process(Skeleton3D::ModifierCallbackModeProcess p_mode)
{
	if (modifier_callback_mode_process == p_mode) {
		return;
	}
	modifier_callback_mode_process = p_mode;
	_process_changed();
}

Skeleton3D::ModifierCallbackModeProcess Skeleton3D::get_modifier_callback_mode_process() const
{
	return modifier_callback_mode_process;
}

void Skeleton3D::_process_changed()
{
	if (modifier_callback_mode_process == MODIFIER_CALLBACK_MODE_PROCESS_IDLE) {
		set_process_internal(true);
		set_physics_process_internal(false);
	}
	else if (modifier_callback_mode_process == MODIFIER_CALLBACK_MODE_PROCESS_PHYSICS) {
		set_process_internal(false);
		set_physics_process_internal(true);
	}
	else {
		set_process_internal(false);
		set_physics_process_internal(false);
	}
}

void Skeleton3D::_make_modifiers_dirty()
{
	modifiers_dirty = true;
	_update_deferred(UPDATE_FLAG_MODIFIER);
}

void Skeleton3D::_update_bones_nested_set() const
{
	nested_set_offset_to_bone_index.resize(bones.size());
	bone_global_pose_dirty.resize(bones.size());
	_make_bone_global_poses_dirty();

	int offset = 0;
	for (int bone : parentless_bones) {
		offset += _update_bone_nested_set(bone, offset);
	}
}

int Skeleton3D::_update_bone_nested_set(int p_bone, int p_offset) const
{
	Bone& bone = bones[p_bone];
	int offset = p_offset + 1;
	int span = 1;

	for (int child_bone : bone.child_bones) {
		int subspan = _update_bone_nested_set(child_bone, offset);
		offset += subspan;
		span += subspan;
	}

	nested_set_offset_to_bone_index[p_offset] = p_bone;
	bone.nested_set_offset = p_offset;
	bone.nested_set_span = span;

	return span;
}

void Skeleton3D::_make_bone_global_poses_dirty() const
{
	for (uint32_t i = 0; i < bone_global_pose_dirty.size(); i++) {
		bone_global_pose_dirty[i] = true;
	}
}

void Skeleton3D::_make_bone_global_pose_subtree_dirty(int p_bone) const
{
	if (process_order_dirty) {
		return;
	}

	const Bone& bone = bones[p_bone];
	int span_offset = bone.nested_set_offset;
	// No need to make subtree dirty when bone is already dirty.
	if (bone_global_pose_dirty[span_offset]) {
		return;
	}

	// Make global poses of subtree dirty.
	int span_end = span_offset + bone.nested_set_span;
	for (int i = span_offset; i < span_end; i++) {
		bone_global_pose_dirty[i] = true;
	}
}

void Skeleton3D::_update_bone_global_pose(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);

	_update_process_order();

	// Global pose is already calculated.
	int nested_set_offset = bones[p_bone].nested_set_offset;
	if (!bone_global_pose_dirty[nested_set_offset]) {
		return;
	}

	thread_local LocalVector<int> bone_list;
	bone_list.clear();
	Transform3D global_pose;

	// Create list of parent bones for which the global pose needs to be recalculated.
	for (int bone = p_bone; bone >= 0; bone = bones[bone].parent) {
		int offset = bones[bone].nested_set_offset;
		// Stop searching when global pose is not dirty.
		if (!bone_global_pose_dirty[offset]) {
			global_pose = bones[bone].global_pose;
			break;
		}

		bone_list.push_back(bone);
	}

	// Calculate global poses for all parent bones and the current bone.
	for (int i = bone_list.size() - 1; i >= 0; i--) {
		int bone_idx = bone_list[i];
		Bone& bone = bones[bone_idx];
		bool bone_enabled = bone.enabled && !show_rest_only;
		Transform3D bone_pose = bone_enabled ? get_bone_pose(bone_idx) : get_bone_rest(bone_idx);

		global_pose *= bone_pose;
#ifndef DISABLE_DEPRECATED
		if (bone.global_pose_override_amount >= CMP_EPSILON) {
			global_pose = global_pose.interpolate_with(
				bone.global_pose_override, bone.global_pose_override_amount);
		}
#endif // _DISABLE_DEPRECATED

		bone.global_pose = global_pose;
		bone_global_pose_dirty[bone.nested_set_offset] = false;
	}
}

Transform3D Skeleton3D::get_bone_global_pose(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, Transform3D());
	_update_bone_global_pose(p_bone);
	return bones[p_bone].global_pose;
}

void Skeleton3D::set_bone_global_pose(int p_bone, const Transform3D& p_pose)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);

	Transform3D pt;
	if (bones[p_bone].parent >= 0) {
		pt = get_bone_global_pose(bones[p_bone].parent);
	}
	Transform3D t = pt.affine_inverse() * p_pose;
	set_bone_pose(p_bone, t);
}

void Skeleton3D::set_motion_scale(float p_motion_scale)
{
	if (p_motion_scale <= 0) {
		motion_scale = 1;
		ERR_FAIL_MSG("Motion scale must be larger than 0.");
	}
	motion_scale = p_motion_scale;
}

float Skeleton3D::get_motion_scale() const
{
	ERR_FAIL_COND_V(motion_scale <= 0, 1);
	return motion_scale;
}

// Skeleton creation api

uint64_t Skeleton3D::get_version() const { return version; }

int Skeleton3D::find_bone(const String& p_name) const
{
	const int* bone_index_ptr = name_to_bone_index.getptr(p_name);
	return bone_index_ptr != nullptr ? *bone_index_ptr : -1;
}

String Skeleton3D::get_bone_name(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, "");
	return bones[p_bone].name;
}

void Skeleton3D::set_bone_name(int p_bone, const String& p_name)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);

	const int* bone_index_ptr = name_to_bone_index.getptr(p_name);
	if (bone_index_ptr != nullptr) {
		ERR_FAIL_COND_MSG(*bone_index_ptr != p_bone,
			"Skeleton3D: '" + get_name() + "', bone name:  '" + p_name + "' already exists.");
		return; // No need to rename, the bone already has the given name.
	}

	name_to_bone_index.erase(bones[p_bone].name);
	bones[p_bone].name = p_name;
	name_to_bone_index.insert(p_name, p_bone);

	version++;
}

bool Skeleton3D::is_bone_parent_of(int p_bone, int p_parent_bone_id) const
{
	int parent_of_bone = get_bone_parent(p_bone);

	if (-1 == parent_of_bone) {
		return false;
	}

	if (parent_of_bone == p_parent_bone_id) {
		return true;
	}

	return is_bone_parent_of(parent_of_bone, p_parent_bone_id);
}

int Skeleton3D::get_bone_count() const { return bones.size(); }

void Skeleton3D::set_bone_parent(int p_bone, int p_parent)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);
	ERR_FAIL_COND(p_parent != -1 && (p_parent < 0));
	ERR_FAIL_COND(p_bone == p_parent);

	bones[p_bone].parent = p_parent;
	process_order_dirty = true;
	rest_dirty = true;
	_make_dirty();
}

void Skeleton3D::unparent_bone_and_rest(int p_bone)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);

	_update_process_order();

	int parent = bones[p_bone].parent;
	while (parent >= 0) {
		bones[p_bone].rest = bones[parent].rest * bones[p_bone].rest;
		parent = bones[parent].parent;
	}

	bones[p_bone].parent = -1;
	process_order_dirty = true;

	rest_dirty = true;
	_make_dirty();
}

int Skeleton3D::get_bone_parent(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, -1);
	if (process_order_dirty) {
		_update_process_order();
	}
	return bones[p_bone].parent;
}

Vector<int> Skeleton3D::get_bone_children(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, Vector<int>());
	if (process_order_dirty) {
		_update_process_order();
	}
	return bones[p_bone].child_bones;
}

Vector<int> Skeleton3D::get_parentless_bones() const
{
	if (process_order_dirty) {
		_update_process_order();
	}
	return parentless_bones;
}

void Skeleton3D::set_bone_rest(int p_bone, const Transform3D& p_rest)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);

	bones[p_bone].rest = p_rest;
	rest_dirty = true;
	_make_dirty();
	_make_bone_global_pose_subtree_dirty(p_bone);
}

Transform3D Skeleton3D::get_bone_rest(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, Transform3D());

	return bones[p_bone].rest;
}

Transform3D Skeleton3D::get_bone_global_rest(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, Transform3D());
	if (rest_dirty) {
		_force_update_all_bone_transforms();
	}
	return bones[p_bone].global_rest;
}

bool Skeleton3D::is_bone_enabled(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, false);
	return bones[p_bone].enabled;
}

bool Skeleton3D::is_show_rest_only() const { return show_rest_only; }

void Skeleton3D::clear_bones()
{
	bones.clear();
	name_to_bone_index.clear();

	// All these structures contain references to now invalid bone indices.
	skin_bindings.clear();
	bone_global_pose_dirty.clear();
	parentless_bones.clear();
	nested_set_offset_to_bone_index.clear();

	process_order_dirty = true;
	version++;
	_make_dirty();
}

// Posing api

void Skeleton3D::set_bone_pose(int p_bone, const Transform3D& p_pose)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);
	if (modifier_updating) {
		bones[p_bone].make_bone_modified();
	}
	bones[p_bone].pose_position = p_pose.origin;
	bones[p_bone].pose_rotation = p_pose.basis.get_rotation_quaternion();
	bones[p_bone].pose_scale = p_pose.basis.get_scale();
	bones[p_bone].pose_cache_dirty = true;
	if (is_inside_tree()) {
		_make_dirty();
		_make_bone_global_pose_subtree_dirty(p_bone);
	}
}

void Skeleton3D::set_bone_pose_position(int p_bone, const Vector3& p_position)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);
	if (modifier_updating) {
		bones[p_bone].make_bone_modified();
	}
	bones[p_bone].pose_position = p_position;
	bones[p_bone].pose_cache_dirty = true;
	if (is_inside_tree()) {
		_make_dirty();
		_make_bone_global_pose_subtree_dirty(p_bone);
	}
}

void Skeleton3D::set_bone_pose_rotation(int p_bone, const Quaternion& p_rotation)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);
	if (modifier_updating) {
		bones[p_bone].make_bone_modified();
	}
	bones[p_bone].pose_rotation = p_rotation;
	bones[p_bone].pose_cache_dirty = true;
	if (is_inside_tree()) {
		_make_dirty();
		_make_bone_global_pose_subtree_dirty(p_bone);
	}
}

void Skeleton3D::set_bone_pose_scale(int p_bone, const Vector3& p_scale)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);
	if (modifier_updating) {
		bones[p_bone].make_bone_modified();
	}
	bones[p_bone].pose_scale = p_scale;
	bones[p_bone].pose_cache_dirty = true;
	if (is_inside_tree()) {
		_make_dirty();
		_make_bone_global_pose_subtree_dirty(p_bone);
	}
}

Vector3 Skeleton3D::get_bone_pose_position(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, Vector3());
	return bones[p_bone].pose_position;
}

Quaternion Skeleton3D::get_bone_pose_rotation(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, Quaternion());
	return bones[p_bone].pose_rotation;
}

Vector3 Skeleton3D::get_bone_pose_scale(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, Vector3());
	return bones[p_bone].pose_scale;
}

void Skeleton3D::reset_bone_pose(int p_bone)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);
	set_bone_pose_position(p_bone, bones[p_bone].rest.origin);
	set_bone_pose_rotation(p_bone, bones[p_bone].rest.basis.get_rotation_quaternion());
	set_bone_pose_scale(p_bone, bones[p_bone].rest.basis.get_scale());
}

void Skeleton3D::reset_bone_poses()
{
	for (uint32_t i = 0; i < bones.size(); i++) {
		reset_bone_pose(i);
	}
}

Transform3D Skeleton3D::get_bone_pose(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, Transform3D());
	bones[p_bone].update_pose_cache();
	return bones[p_bone].pose_cache;
}

void Skeleton3D::_update_deferred(UpdateFlag p_update_flag)
{
	if (is_inside_tree()) {
#ifdef TOOLS_ENABLED
		if (saving) {
			update_flags |= p_update_flag;
			_notification(NOTIFICATION_UPDATE_SKELETON);
			return;
		}
#endif // TOOLS_ENABLED
		if (update_flags == UPDATE_FLAG_NONE && !updating) {
			notify_deferred_thread_group(
				NOTIFICATION_UPDATE_SKELETON); // It must never be called more than once in a single
											   // frame.
		}
		update_flags |= p_update_flag;
	}
}

void Skeleton3D::localize_rests()
{
	Vector<int> bones_to_process = get_parentless_bones();
	while (bones_to_process.size() > 0) {
		int current_bone_idx = bones_to_process[0];
		bones_to_process.erase(current_bone_idx);

		if (bones[current_bone_idx].parent >= 0) {
			set_bone_rest(
				current_bone_idx, bones[bones[current_bone_idx].parent].rest.affine_inverse() *
									  bones[current_bone_idx].rest);
		}

		// Add the bone's children to the list of bones to be processed.
		int child_bone_size = bones[current_bone_idx].child_bones.size();
		for (int i = 0; i < child_bone_size; i++) {
			bones_to_process.push_back(bones[current_bone_idx].child_bones[i]);
		}
	}
}

void Skeleton3D::_skin_changed() { _make_dirty(); }

Ref<Skin> Skeleton3D::create_skin_from_rest_transforms()
{
	Ref<Skin> skin;

	skin.instantiate();
	skin->set_bind_count(bones.size());

	// Pose changed, rebuild cache of inverses.
	const Bone* bonesptr = bones.ptr();
	uint32_t len = bones.size();

	// Calculate global rests and invert them.
	LocalVector<int> bones_to_process;
	bones_to_process = get_parentless_bones();
	while (bones_to_process.size() > 0) {
		int current_bone_idx = bones_to_process[0];
		const Bone& b = bonesptr[current_bone_idx];
		bones_to_process.erase(current_bone_idx);
		LocalVector<int> child_bones_vector;
		child_bones_vector = get_bone_children(current_bone_idx);
		int child_bones_size = child_bones_vector.size();
		if (b.parent < 0) {
			skin->set_bind_pose(current_bone_idx, b.rest);
		}
		for (int i = 0; i < child_bones_size; i++) {
			int child_bone_idx = child_bones_vector[i];
			const Bone& cb = bonesptr[child_bone_idx];
			skin->set_bind_pose(child_bone_idx, skin->get_bind_pose(current_bone_idx) * cb.rest);
			// Add the bone's children to the list of bones to be processed.
			bones_to_process.push_back(child_bones_vector[i]);
		}
	}

	for (uint32_t i = 0; i < len; i++) {
		// The inverse is what is actually required.
		skin->set_bind_bone(i, i);
		skin->set_bind_pose(i, skin->get_bind_pose(i).affine_inverse());
	}

	return skin;
}

void Skeleton3D::force_update_deferred() { _make_dirty(); }

void Skeleton3D::force_update_all_dirty_bones() { _force_update_all_dirty_bones(); }

void Skeleton3D::_force_update_all_dirty_bones() const
{
	if (!dirty) {
		return;
	}
	_force_update_all_bone_transforms();
}

void Skeleton3D::force_update_all_bone_transforms() { _force_update_all_bone_transforms(); }

void Skeleton3D::force_update_bone_children_transforms(int p_bone_idx)
{
	_force_update_bone_children_transforms(p_bone_idx);
}

void Skeleton3D::_force_update_bone_children_transforms(int p_bone_idx) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone_idx, bone_size);

	_update_process_order();

	Bone* bonesptr = bones.ptr();

	// Loop through nested set.
	for (int offset = 0; offset < bone_size; offset++) {
		if (rest_dirty) {
			int current_bone_idx = nested_set_offset_to_bone_index[offset];
			Bone& b = bonesptr[current_bone_idx];
			b.global_rest = b.parent >= 0 ? bonesptr[b.parent].global_rest * b.rest
										  : b.rest; // Rest needs update apert from pose.
		}

		if (!bone_global_pose_dirty[offset]) {
			continue;
		}

		int current_bone_idx = nested_set_offset_to_bone_index[offset];
		Bone& b = bonesptr[current_bone_idx];
		bool bone_enabled = b.enabled && !show_rest_only;

		if (bone_enabled) {
			b.update_pose_cache();
			Transform3D pose = b.pose_cache;

			if (b.parent >= 0) {
				b.global_pose = bonesptr[b.parent].global_pose * pose;
			}
			else {
				b.global_pose = pose;
			}
		}
		else {
			if (b.parent >= 0) {
				b.global_pose = bonesptr[b.parent].global_pose * b.rest;
			}
			else {
				b.global_pose = b.rest;
			}
		}

#ifndef DISABLE_DEPRECATED
		if (bone_enabled) {
			Transform3D pose = b.pose_cache;
			if (b.parent >= 0) {
				b.pose_global_no_override = bonesptr[b.parent].pose_global_no_override * pose;
			}
			else {
				b.pose_global_no_override = pose;
			}
		}
		else {
			if (b.parent >= 0) {
				b.pose_global_no_override = bonesptr[b.parent].pose_global_no_override * b.rest;
			}
			else {
				b.pose_global_no_override = b.rest;
			}
		}
		if (b.global_pose_override_amount >= CMP_EPSILON) {
			b.global_pose = b.global_pose.interpolate_with(
				b.global_pose_override, b.global_pose_override_amount);
		}
		if (b.global_pose_override_reset) {
			b.global_pose_override_amount = 0.0;
		}
#endif // _DISABLE_DEPRECATED

		bone_global_pose_dirty[offset] = false;
	}
}

#ifndef DISABLE_DEPRECATED
void Skeleton3D::clear_bones_global_pose_override()
{
	for (uint32_t i = 0; i < bones.size(); i += 1) {
		bones[i].global_pose_override_amount = 0;
		bones[i].global_pose_override_reset = true;
	}
	_make_dirty();
	_make_bone_global_poses_dirty();
}

void Skeleton3D::set_bone_global_pose_override(
	int p_bone, const Transform3D& p_pose, real_t p_amount, bool p_persistent)
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX(p_bone, bone_size);
	bones[p_bone].global_pose_override_amount = p_amount;
	bones[p_bone].global_pose_override = p_pose;
	bones[p_bone].global_pose_override_reset = !p_persistent;
	_make_dirty();
	_make_bone_global_pose_subtree_dirty(p_bone);
}

Transform3D Skeleton3D::get_bone_global_pose_override(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, Transform3D());
	return bones[p_bone].global_pose_override;
}

Transform3D Skeleton3D::get_bone_global_pose_no_override(int p_bone) const
{
	const int bone_size = bones.size();
	ERR_FAIL_INDEX_V(p_bone, bone_size, Transform3D());
	_force_update_all_dirty_bones();
	return bones[p_bone].pose_global_no_override;
}

#ifndef PHYSICS_3D_DISABLED
Node* Skeleton3D::get_simulator() { return simulator; }

bool Skeleton3D::get_animate_physical_bones() const { return animate_physical_bones; }

#endif // PHYSICS_3D_DISABLED
#endif // _DISABLE_DEPRECATED

Skeleton3D::Skeleton3D() { node_type_flags |= NODE_FLAG_SKELETON_3D; }

Skeleton3D::~Skeleton3D()
{
	// Some skins may remain bound.
	for (SkinReference* E : skin_bindings) {
		E->skeleton_node = nullptr;
	}
}

void Skeleton3D::_update_process_order() const
{
	if (!process_order_dirty) {
		return;
	}

	Bone* bonesptr = bones.ptr();
	int len = (int)bones.size();

	parentless_bones.clear();
	for (int i = 0; i < len; i++) {
		bonesptr[i].child_bones.clear();
	}
	for (int i = 0; i < len; i++) {
		if (bonesptr[i].parent >= len) {
			bonesptr[i].parent = -1;
		}
		if (bonesptr[i].parent != -1) {
			int parent_bone_idx = bonesptr[i].parent;
			if (bonesptr[parent_bone_idx].child_bones.find(i) < 0) {
				bonesptr[parent_bone_idx].child_bones.push_back(i);
			}
		} else {
			parentless_bones.push_back(i);
		}
	}

	concatenated_bone_names = String();
	_update_bones_nested_set();
	process_order_dirty = false;
	const_cast<Skeleton3D*>(this)->version++;
}

void Skeleton3D::_force_update_all_bone_transforms() const
{
	_update_process_order();
	const int bone_size = (int)bones.size();
	if (bone_size == 0) {
		dirty = false;
		rest_dirty = false;
		return;
	}

	for (int i = 0; i < parentless_bones.size(); i++) {
		_force_update_bone_children_transforms(parentless_bones[i]);
	}
	rest_dirty = false;
	dirty = false;

	if (!Renderer::data) {
		return;
	}

	Bone* bonesptr = bones.ptr();
	for (SkinReference* sr : skin_bindings) {
		if (!sr || sr->skin.is_null() || !sr->skeleton.is_valid()) {
			continue;
		}
		const Ref<Skin>& skin = sr->skin;
		uint32_t bind_count = (uint32_t)MAX(0, skin->get_bind_count());
		if (sr->bind_count != bind_count) {
			Renderer::skeleton_allocate_data(sr->skeleton, (int)bind_count);
			sr->bind_count = bind_count;
			sr->skin_bone_indices.resize((int)bind_count);
			sr->skin_bone_indices_ptrs = sr->skin_bone_indices.ptrw();
			sr->skeleton_version = 0;
		}
		if (sr->skeleton_version != version) {
			for (uint32_t i = 0; i < bind_count; i++) {
				String bind_name = skin->get_bind_name((int)i);
				if (!bind_name.is_empty()) {
					int bidx = find_bone(bind_name);
					sr->skin_bone_indices_ptrs[i] = (bidx >= 0) ? (uint32_t)bidx : 0xFFFFFFFFu;
				} else {
					int bidx = skin->get_bind_bone((int)i);
					sr->skin_bone_indices_ptrs[i] =
						(bidx >= 0 && bidx < bone_size) ? (uint32_t)bidx : 0xFFFFFFFFu;
				}
			}
			sr->skeleton_version = version;
		}

		for (uint32_t i = 0; i < bind_count; i++) {
			uint32_t bone_index = sr->skin_bone_indices_ptrs[i];
			if (bone_index < (uint32_t)bone_size) {
				Renderer::skeleton_bone_set_transform(sr->skeleton, (int)i,
					bonesptr[bone_index].global_pose * skin->get_bind_pose((int)i));
			} else {
				Renderer::skeleton_bone_set_transform(sr->skeleton, (int)i, Transform3D());
			}
		}
	}
}

void Skeleton3D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_process_changed();
		_make_dirty();
		_make_bone_global_poses_dirty();
		_force_update_all_bone_transforms();
	} break;
	case NOTIFICATION_INTERNAL_PROCESS:
	case NOTIFICATION_INTERNAL_PHYSICS_PROCESS: {
		if (dirty) {
			_force_update_all_bone_transforms();
		}
	} break;
	case NOTIFICATION_UPDATE_SKELETON: {
		updating = true;
		if (dirty || (update_flags & UPDATE_FLAG_POSE)) {
			_make_bone_global_poses_dirty();
			_force_update_all_bone_transforms();
		}
		update_flags = UPDATE_FLAG_NONE;
		updating = false;
	} break;
	}
}

int Skeleton3D::add_bone(const String& p_name)
{
	ERR_FAIL_COND_V_MSG(
		p_name.is_empty() || p_name.contains(":") || p_name.contains("/"), -1,
		vformat("Bone name \"%s\" cannot be empty or contain ':' or '/'.", p_name));
	if (name_to_bone_index.has(p_name)) {
		return name_to_bone_index[p_name];
	}

	int new_idx = (int)bones.size();
	Bone b;
	b.name = p_name;
	bones.push_back(b);
	name_to_bone_index.insert(p_name, new_idx);
	process_order_dirty = true;
	rest_dirty = true;
	version++;
	_make_dirty();
	return new_idx;
}

Ref<SkinReference> Skeleton3D::register_skin(const Ref<Skin>& p_skin)
{
	for (SkinReference* E : skin_bindings) {
		if (E && E->skin == p_skin) {
			return Ref<SkinReference>(E);
		}
	}

	Ref<Skin> skin = p_skin;
	if (skin.is_null()) {
		skin = create_skin_from_rest_transforms();
	}

	Ref<SkinReference> sr = memnew(SkinReference);
	sr->skeleton_node = this;
	sr->skin = skin;
	if (Renderer::data) {
		sr->skeleton = Renderer::skeleton_create();
	}
	skin_bindings.insert(sr.ptr());
	dirty = true;
	_make_bone_global_poses_dirty();
	_force_update_all_bone_transforms();
	return sr;
}

void Skeleton3D::add_child_notify(Node* p_child) {}

void Skeleton3D::remove_child_notify(Node* p_child) {}

void Skeleton3D::move_child_notify(Node* p_child) {}


// ---------------------------------------------------------------------------
// SkeletonModifier3D
// ---------------------------------------------------------------------------

bool SkeletonModifier3D::should_check_node_path()
{
	return (bool)GLOBAL_GET_CACHED(
			   bool, "animation/warnings/check_invalid_skeleton_modifier_node_paths") &&
		   is_inside_tree();
}

bool SkeletonModifier3D::is_active() const { return mod.active; }

void SkeletonModifier3D::set_influence(real_t p_influence) { mod.influence = p_influence; }

Skeleton3D* SkeletonModifier3D::get_skeleton() const
{
	Skeleton3D s = Skeleton3D();
	return &s;
}

real_t SkeletonModifier3D::get_influence() const { return mod.influence; }

Vector3 SkeletonModifier3D::get_vector_from_bone_axis(BoneAxis p_axis)
{
	Vector3 ret;
	switch (p_axis) {
	case BONE_AXIS_PLUS_X: {
		ret = Vector3(1, 0, 0);
	} break;
	case BONE_AXIS_MINUS_X: {
		ret = Vector3(-1, 0, 0);
	} break;
	case BONE_AXIS_PLUS_Y: {
		ret = Vector3(0, 1, 0);
	} break;
	case BONE_AXIS_MINUS_Y: {
		ret = Vector3(0, -1, 0);
	} break;
	case BONE_AXIS_PLUS_Z: {
		ret = Vector3(0, 0, 1);
	} break;
	case BONE_AXIS_MINUS_Z: {
		ret = Vector3(0, 0, -1);
	} break;
	}
	return ret;
}

Vector3 SkeletonModifier3D::get_vector_from_axis(Vector3::Axis p_axis)
{
	Vector3 ret;
	switch (p_axis) {
	case Vector3::AXIS_X: {
		ret = Vector3(1, 0, 0);
	} break;
	case Vector3::AXIS_Y: {
		ret = Vector3(0, 1, 0);
	} break;
	case Vector3::AXIS_Z: {
		ret = Vector3(0, 0, 1);
	} break;
	}
	return ret;
}

Vector3::Axis SkeletonModifier3D::get_axis_from_bone_axis(BoneAxis p_axis)
{
	Vector3::Axis ret = Vector3::AXIS_X;
	switch (p_axis) {
	case BONE_AXIS_PLUS_X:
	case BONE_AXIS_MINUS_X: {
		ret = Vector3::AXIS_X;
	} break;
	case BONE_AXIS_PLUS_Y:
	case BONE_AXIS_MINUS_Y: {
		ret = Vector3::AXIS_Y;
	} break;
	case BONE_AXIS_PLUS_Z:
	case BONE_AXIS_MINUS_Z: {
		ret = Vector3::AXIS_Z;
	} break;
	}
	return ret;
}

Vector3 SkeletonModifier3D::limit_length(
	const Vector3& p_origin, const Vector3& p_destination, float p_length)
{
	return p_origin + (p_destination - p_origin).normalized() * p_length;
}

Quaternion SkeletonModifier3D::get_local_pose_rotation(
	Skeleton3D* p_skeleton, int p_bone, const Quaternion& p_global_pose_rotation)
{
	int parent = p_skeleton->get_bone_parent(p_bone);
	if (parent < 0) {
		return p_global_pose_rotation;
	}
	return (p_skeleton->get_bone_global_pose(parent).basis.get_rotation_quaternion().inverse() *
			p_global_pose_rotation)
		.normalized();
}

Quaternion SkeletonModifier3D::get_from_to_rotation(
	const Vector3& p_from, const Vector3& p_to, const Quaternion& p_prev_rot)
{
	if (Math::is_equal_approx((float)p_from.dot(p_to), -1.0f)) {
		return p_prev_rot; // For preventing to glitch, checking dot for detecting flip is more
						   // accurate than checking cross.
	}
	Vector3 axis = p_from.cross(p_to);
	if (axis.is_zero_approx()) {
		return p_prev_rot;
	}
	float angle = p_from.angle_to(p_to);
	if (Math::is_zero_approx(angle)) {
		angle = 0.0;
	}
	return Quaternion(axis.normalized(), angle);
}

Quaternion SkeletonModifier3D::get_from_to_rotation_by_axis(
	const Vector3& p_from, const Vector3& p_to, const Vector3& p_axis)
{
	const double ALMOST_ONE = 1.0 - CMP_EPSILON;
	double dot = p_from.dot(p_to);
	if (dot > ALMOST_ONE) {
		return Quaternion();
	}
	if (dot < -ALMOST_ONE) {
		return Quaternion(p_axis, Math::PI);
	}
	double angle = p_from.angle_to(p_to);
	Vector3 cross = p_from.cross(p_to);
	if (std::signbit(cross.dot(p_axis))) {
		angle = -angle;
	}
	return Quaternion(p_axis, angle);
}

Quaternion SkeletonModifier3D::get_swing(const Quaternion& p_rotation, const Vector3& p_axis)
{
	if (p_axis.is_zero_approx()) {
		return p_rotation;
	}
	Quaternion rot = p_rotation;
	if (!rot.is_normalized()) {
		rot.normalize();
	}
	Vector3 axis = p_axis.normalized();
	const Vector3 v(rot.x, rot.y, rot.z);
	const real_t proj_len = v.dot(axis);
	const Vector3 twist_vec = axis * proj_len;
	Quaternion twist(twist_vec.x, twist_vec.y, twist_vec.z, rot.w);
	if (!twist.is_normalized()) {
		if (Math::is_zero_approx(twist.length_squared())) {
			return rot;
		}
		twist.normalize();
	}
	Quaternion swing = rot * twist.inverse();
	swing.normalize();
	return swing;
}

Vector3 SkeletonModifier3D::snap_vector_to_plane(
	const Vector3& p_plane_normal, const Vector3& p_vector)
{
	if (Math::is_zero_approx(p_plane_normal.length_squared())) {
		return p_vector;
	}
	double length = p_vector.length();
	Vector3 normalized_vec = p_vector.normalized();
	Vector3 normal = p_plane_normal.normalized();
	return normalized_vec.slide(normal) * length;
}

double SkeletonModifier3D::symmetrize_angle(double p_angle)
{
	double angle = Math::fposmod(p_angle, Math::TAU);
	return angle > Math::PI ? angle - Math::TAU : angle;
}

double SkeletonModifier3D::get_roll_angle(const Quaternion& p_rotation, const Vector3& p_roll_axis)
{
	// Ensure roll axis is normalized.
	Vector3 roll_axis = p_roll_axis.normalized();

	// Project the quaternion rotation onto the roll axis.
	// This gives us the component of rotation around that axis.
	double dot =
		p_rotation.x * roll_axis.x + p_rotation.y * roll_axis.y + p_rotation.z * roll_axis.z;

	// Create a quaternion representing just the roll component.
	Quaternion roll_component;
	roll_component.x = roll_axis.x * dot;
	roll_component.y = roll_axis.y * dot;
	roll_component.z = roll_axis.z * dot;
	roll_component.w = p_rotation.w;

	// Normalize this component.
	double length = roll_component.length();
	if (length > CMP_EPSILON) {
		roll_component = roll_component / length;
	}
	else {
		return 0.0;
	}

	// Extract the angle.
	double angle = 2.0 * Math::acos(CLAMP(roll_component.w, -1.0, 1.0));

	// Determine the sign.
	double direction = (roll_component.x * roll_axis.x + roll_component.y * roll_axis.y +
							   roll_component.z * roll_axis.z >
						   0)
						   ? 1.0
						   : -1.0;

	return symmetrize_angle(angle * direction);
}

Vector3 SkeletonModifier3D::get_projected_normal(
	const Vector3& p_a, const Vector3& p_b, const Vector3& p_point)
{
	// Get nearest normal vector to p_point from the infinite line p_a to p_b.
	const Vector3 dir = p_b - p_a;
	const real_t denom = dir.length_squared();
	if (Math::is_zero_approx(denom)) {
		return Vector3();
	}
	const Vector3 w = p_point - p_a;
	const real_t t = w.dot(dir) / denom;
	const Vector3 h = p_a + dir * t;
	return (p_point - h).normalized();
}

BoneConstraint3DState* SkeletonModifier3D::_ensure_bone_constraint_state() const
{
	if (!bc_state) {
		bc_state = memnew(BoneConstraint3DState);
	}
	return bc_state;
}

PhysicalBoneSimulator3DState* SkeletonModifier3D::_ensure_physical_bone_state() const
{
	if (!pbs_state) {
		pbs_state = memnew(PhysicalBoneSimulator3DState);
	}
	return pbs_state;
}

SkeletonModifier3D::SkeletonModifier3D(ModifierKind p_kind)
{
	mod.kind = p_kind;
	if (p_kind == MODIFIER_PHYSICAL_BONE_SIMULATOR) {
		node_type_flags |= NODE_FLAG_PHYSICAL_BONE_3D;
		_ensure_physical_bone_state();
	}
	else if (p_kind == MODIFIER_SPRING_BONE_SIMULATOR) {
		node_type_flags |= NODE_FLAG_SPRING_BONE_3D;
		_ensure_spring_bone_state();
	}
	else if (p_kind == MODIFIER_BONE_CONSTRAINT) {
		_ensure_bone_constraint_state();
	}
	else if (p_kind == MODIFIER_LOOK_AT) {
		_ensure_look_at_state();
	}
	else if (p_kind == MODIFIER_RETARGET) {
		_ensure_retarget_state();
	}
	else if (p_kind == MODIFIER_IK) {
		_ensure_ik_state();
	}
	else if (p_kind == MODIFIER_XR_BODY) {
		_ensure_xr_body_state();
	}
}

SkeletonModifier3D::SkeletonModifier3D(ConstraintType p_type)
{
	mod.kind = MODIFIER_BONE_CONSTRAINT;
	_ensure_bone_constraint_state()->constraint_type = p_type;
}

SkeletonModifier3D::~SkeletonModifier3D()
{
	if (bc_state) {
		_bc_clear_settings();
		memdelete(bc_state);
		bc_state = nullptr;
	}
	if (pbs_state) {
		memdelete(pbs_state);
		pbs_state = nullptr;
	}
	if (la_state) {
		memdelete(la_state);
		la_state = nullptr;
	}
	if (rt_state) {
		memdelete(rt_state);
		rt_state = nullptr;
	}
	if (sb_state) {
		_sb_clear_settings();
		memdelete(sb_state);
		sb_state = nullptr;
	}
	_ik_cleanup();
	_xr_cleanup();
}

bool SkeletonModifier3D::has_process() const
{
	return mod.kind == MODIFIER_BONE_CONSTRAINT &&
		   _ensure_bone_constraint_state()->constraint_type == CONSTRAINT_LIMIT_ANGULAR_VELOCITY;
}

#ifdef TOOLS_ENABLED
bool SkeletonModifier3D::is_processed_on_saving() const
{
	if (mod.kind == MODIFIER_RETARGET || mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) {
		return true;
	}
	if (mod.kind == MODIFIER_BONE_CONSTRAINT) {
		return _ensure_bone_constraint_state()->constraint_type == CONSTRAINT_BONE_TARGET;
	}
	return false;
}

void SkeletonModifier3D::_make_gizmo_dirty()
{
	if (mod.kind == MODIFIER_IK) {
		_ik_make_gizmo_dirty();
	}
	else if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) {
		_sb_make_gizmo_dirty();
	}
}
#endif

void SkeletonModifier3D::_notification(int p_what)
{
	switch (mod.kind) {
	case MODIFIER_BONE_CONSTRAINT:
		_bc_notification(p_what);
		break;
	case MODIFIER_RETARGET:
		_rt_notification(p_what);
		break;
	case MODIFIER_SPRING_BONE_SIMULATOR:
		_sb_notification(p_what);
		break;
	case MODIFIER_IK:
		_ik_notification(p_what);
		break;
	case MODIFIER_XR_BODY:
		_xr_notification(p_what);
		break;
	default:
		break;
	}
}

void SkeletonModifier3D::_skeleton_changed(Skeleton3D* p_old_skeleton, Skeleton3D* p_new_skeleton)
{
	switch (mod.kind) {
	case MODIFIER_BONE_CONSTRAINT:
		_bc_skeleton_changed(p_old_skeleton, p_new_skeleton);
		break;
	case MODIFIER_PHYSICAL_BONE_SIMULATOR:
		_pbs_skeleton_changed(p_old_skeleton, p_new_skeleton);
		break;
	case MODIFIER_RETARGET:
		_rt_skeleton_changed(p_old_skeleton, p_new_skeleton);
		break;
	case MODIFIER_SPRING_BONE_SIMULATOR:
		_sb_skeleton_changed(p_old_skeleton, p_new_skeleton);
		break;
	case MODIFIER_IK:
		_ik_skeleton_changed(p_old_skeleton, p_new_skeleton);
		break;
	case MODIFIER_XR_BODY:
		_xr_skeleton_changed(p_old_skeleton, p_new_skeleton);
		break;
	default:
		break;
	}
}

void SkeletonModifier3D::_validate_bone_names()
{
	switch (mod.kind) {
	case MODIFIER_BONE_CONSTRAINT:
		_bc_validate_bone_names();
		break;
	case MODIFIER_SPRING_BONE_SIMULATOR:
		_sb_validate_bone_names();
		break;
	case MODIFIER_IK:
		_ik_validate_bone_names();
		break;
	default:
		break;
	}
}

void SkeletonModifier3D::_set_active(bool p_active)
{
	switch (mod.kind) {
	case MODIFIER_BONE_CONSTRAINT:
		_bc_set_active(p_active);
		break;
	case MODIFIER_PHYSICAL_BONE_SIMULATOR:
		_pbs_set_active(p_active);
		break;
	case MODIFIER_RETARGET:
		_rt_set_active(p_active);
		break;
	default:
		break;
	}
}

void SkeletonModifier3D::_process_modification(double p_delta)
{
	switch (mod.kind) {
	case MODIFIER_BONE_CONSTRAINT:
		_bc_process_modification(p_delta);
		break;
	case MODIFIER_LOOK_AT:
		_la_process_modification(p_delta);
		break;
	case MODIFIER_RETARGET:
		_rt_process_modification(p_delta);
		break;
	case MODIFIER_SPRING_BONE_SIMULATOR:
		_sb_process_modification(p_delta);
		break;
	case MODIFIER_IK:
		_ik_process_modification(p_delta);
		break;
	case MODIFIER_XR_BODY:
		_xr_process_modification(p_delta);
		break;
	default:
		break;
	}
}

PackedStringArray SkeletonModifier3D::get_configuration_warnings() const
{
	switch (mod.kind) {
	case MODIFIER_BONE_CONSTRAINT:
		return _bc_get_configuration_warnings();
	case MODIFIER_LOOK_AT:
		return _la_get_configuration_warnings();
	case MODIFIER_RETARGET:
		return _rt_get_configuration_warnings();
	case MODIFIER_IK:
		return _ik_get_configuration_warnings();
	case MODIFIER_XR_BODY:
		return _xr_get_configuration_warnings();
	default:
		return PackedStringArray();
	}
}

void SkeletonModifier3D::process_modification(double) {}

void SkeletonModifier3D::set_setting_count(int p_count)
{
	if (mod.kind == MODIFIER_IK) _ik_set_setting_count(p_count);
	else if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) _sb_set_setting_count(p_count);
	else _bc_set_setting_count(p_count);
}
int SkeletonModifier3D::get_setting_count() const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_setting_count();
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_get_setting_count();
	return _bc_get_setting_count();
}
void SkeletonModifier3D::clear_settings()
{
	if (mod.kind == MODIFIER_IK) _ik_clear_settings();
	else if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) _sb_clear_settings();
	else _bc_clear_settings();
}
void SkeletonModifier3D::set_mutable_bone_axes(bool p_enabled)
{
	if (mod.kind == MODIFIER_IK) _ik_set_mutable_bone_axes(p_enabled);
	else if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) _sb_set_mutable_bone_axes(p_enabled);
	else _bc_set_mutable_bone_axes(p_enabled);
}
bool SkeletonModifier3D::are_bone_axes_mutable() const
{
	if (mod.kind == MODIFIER_IK) return _ik_are_bone_axes_mutable();
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_are_bone_axes_mutable();
	return _bc_are_bone_axes_mutable();
}
void SkeletonModifier3D::set_root_bone_name(int p_index, const String& p_bone_name)
{
	if (mod.kind == MODIFIER_IK) _ik_set_root_bone_name(p_index, p_bone_name);
	else _bc_set_root_bone_name(p_index, p_bone_name);
}
String SkeletonModifier3D::get_root_bone_name(int p_index) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_root_bone_name(p_index);
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_get_root_bone_name(p_index);
	return _bc_get_root_bone_name(p_index);
}
void SkeletonModifier3D::set_root_bone(int p_index, int p_bone)
{
	if (mod.kind == MODIFIER_IK) _ik_set_root_bone(p_index, p_bone);
	else _bc_set_root_bone(p_index, p_bone);
}
int SkeletonModifier3D::get_root_bone(int p_index) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_root_bone(p_index);
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_get_root_bone(p_index);
	return _bc_get_root_bone(p_index);
}
void SkeletonModifier3D::set_end_bone_name(int p_index, const String& p_bone_name)
{
	if (mod.kind == MODIFIER_IK) _ik_set_end_bone_name(p_index, p_bone_name);
	else _bc_set_end_bone_name(p_index, p_bone_name);
}
String SkeletonModifier3D::get_end_bone_name(int p_index) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_end_bone_name(p_index);
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_get_end_bone_name(p_index);
	return _bc_get_end_bone_name(p_index);
}
void SkeletonModifier3D::set_end_bone(int p_index, int p_bone)
{
	if (mod.kind == MODIFIER_IK) _ik_set_end_bone(p_index, p_bone);
	else _bc_set_end_bone(p_index, p_bone);
}
int SkeletonModifier3D::get_end_bone(int p_index) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_end_bone(p_index);
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_get_end_bone(p_index);
	return _bc_get_end_bone(p_index);
}
void SkeletonModifier3D::set_extend_end_bone(int p_index, bool p_enabled)
{
	if (mod.kind == MODIFIER_IK) _ik_set_extend_end_bone(p_index, p_enabled);
	else _bc_set_extend_end_bone(p_index, p_enabled);
}
bool SkeletonModifier3D::is_end_bone_extended(int p_index) const
{
	if (mod.kind == MODIFIER_IK) return _ik_is_end_bone_extended(p_index);
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_is_end_bone_extended(p_index);
	return _bc_is_end_bone_extended(p_index);
}
void SkeletonModifier3D::set_end_bone_direction(int p_index, BoneDirection p_bone_direction)
{
	if (mod.kind == MODIFIER_IK) _ik_set_end_bone_direction(p_index, p_bone_direction);
	else if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) _sb_set_end_bone_direction(p_index, p_bone_direction);
	else _bc_set_end_bone_direction(p_index, p_bone_direction);
}
SkeletonModifier3D::BoneDirection SkeletonModifier3D::get_end_bone_direction(int p_index) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_end_bone_direction(p_index);
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_get_end_bone_direction(p_index);
	return _bc_get_end_bone_direction(p_index);
}
void SkeletonModifier3D::set_end_bone_length(int p_index, float p_length)
{
	if (mod.kind == MODIFIER_IK) _ik_set_end_bone_length(p_index, p_length);
	else _sb_set_end_bone_length(p_index, p_length);
}
float SkeletonModifier3D::get_end_bone_length(int p_index) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_end_bone_length(p_index);
	return _sb_get_end_bone_length(p_index);
}
String SkeletonModifier3D::get_joint_bone_name(int p_index, int p_joint) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_joint_bone_name(p_index, p_joint);
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_get_joint_bone_name(p_index, p_joint);
	return _bc_get_joint_bone_name(p_index, p_joint);
}
int SkeletonModifier3D::get_joint_bone(int p_index, int p_joint) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_joint_bone(p_index, p_joint);
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_get_joint_bone(p_index, p_joint);
	return _bc_get_joint_bone(p_index, p_joint);
}
void SkeletonModifier3D::set_joint_count(int p_index, int p_count)
{
	if (mod.kind == MODIFIER_IK) _ik_set_joint_count(p_index, p_count);
	else _bc_set_joint_count(p_index, p_count);
}
int SkeletonModifier3D::get_joint_count(int p_index) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_joint_count(p_index);
	if (mod.kind == MODIFIER_SPRING_BONE_SIMULATOR) return _sb_get_joint_count(p_index);
	return _bc_get_joint_count(p_index);
}
void SkeletonModifier3D::set_joint_rotation_axis(int p_index, int p_joint, RotationAxis p_axis)
{
	if (mod.kind == MODIFIER_IK) _ik_set_joint_rotation_axis(p_index, p_joint, p_axis);
	else _sb_set_joint_rotation_axis(p_index, p_joint, p_axis);
}
SkeletonModifier3D::RotationAxis SkeletonModifier3D::get_joint_rotation_axis(int p_index, int p_joint) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_joint_rotation_axis(p_index, p_joint);
	return _sb_get_joint_rotation_axis(p_index, p_joint);
}
Vector3 SkeletonModifier3D::get_joint_rotation_axis_vector(int p_index, int p_joint) const
{
	if (mod.kind == MODIFIER_IK) return _ik_get_joint_rotation_axis_vector(p_index, p_joint);
	return _sb_get_joint_rotation_axis_vector(p_index, p_joint);
}
String SkeletonModifier3D::get_bone_name() const
{
	if (mod.kind == MODIFIER_LOOK_AT) return _la_get_bone_name();
	return _bc_get_bone_name();
}
int SkeletonModifier3D::get_bone() const
{
	if (mod.kind == MODIFIER_LOOK_AT) return _la_get_bone();
	return _bc_get_bone();
}

// ---------------------------------------------------------------------------
// BoneAttachment3D
// ---------------------------------------------------------------------------


void BoneAttachment3D::_transform_changed()
{
	if (!is_inside_tree()) {
		return;
	}

	if (override_pose && !overriding) {
		Skeleton3D* sk = get_skeleton();

		ERR_FAIL_NULL_MSG(sk, "Cannot override pose: Skeleton not found!");
		ERR_FAIL_INDEX_MSG(
			bone_idx, sk->get_bone_count(), "Cannot override pose: Bone index is out of range!");

		Transform3D our_trans = get_transform();
		if (use_external_skeleton) {
			if (!sk->is_inside_tree()) {
				return;
			}
			our_trans = sk->get_global_transform().affine_inverse() * get_global_transform();
		}

		overriding = true;
		sk->set_bone_global_pose(bone_idx, our_trans);
		sk->force_update_all_dirty_bones();
	}
	overriding = false;
}

void BoneAttachment3D::set_bone_name(const String& p_name)
{
	bone_name = p_name;
	Skeleton3D* sk = get_skeleton();
	if (sk) {
		set_bone_idx(sk->find_bone(bone_name));
	}
}

String BoneAttachment3D::get_bone_name() const { return bone_name; }

int BoneAttachment3D::get_bone_idx() const { return bone_idx; }

bool BoneAttachment3D::get_override_pose() const { return override_pose; }

bool BoneAttachment3D::get_use_external_skeleton() const { return use_external_skeleton; }

NodePath BoneAttachment3D::get_external_skeleton() const { return external_skeleton_node; }

void BoneAttachment3D::_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		if (use_external_skeleton) {
			_update_external_skeleton_cache();
		}
		_check_bind();
	} break;

	case NOTIFICATION_EXIT_TREE: {
		_check_unbind();
	} break;

	case NOTIFICATION_TRANSFORM_CHANGED: {
		_transform_changed();
	} break;

	case NOTIFICATION_INTERNAL_PROCESS: {
		if (_override_dirty) {
			_override_dirty = false;
		}
	} break;
	}
}

void BoneAttachment3D::on_skeleton_update()
{
	if (updating) {
		return;
	}
	updating = true;
	if (bone_idx >= 0) {
		Skeleton3D* sk = get_skeleton();
		if (sk) {
			if (!override_pose) {
				if (use_external_skeleton) {
					if (sk->is_inside_tree()) {
						set_global_transform(
							sk->get_global_transform() * sk->get_bone_global_pose(bone_idx));
						// Else, do nothing, the transform will be set when the skeleton enters the
						// tree: Skeleton3D::_notification(NOTIFICATION_ENTER_TREE) -> calls
						// Skeleton3D::_notification(NOTIFICATION_UPDATE_SKELETON)
						// -> emits skeleton_updated signal -> connected to
						// BoneAttachment3D::on_skeleton_update()
					}
				}
				else {
					set_transform(sk->get_bone_global_pose(bone_idx));
				}
			}
			else {
				if (!_override_dirty) {
					_transform_changed();
					_override_dirty = true;
				}
			}
		}
	}
	updating = false;
}

#ifdef TOOLS_ENABLED

void BoneAttachment3D::notify_rebind_required()
{
	// Ensures bindings are properly updated after a scene reload.
	_check_unbind();
	if (use_external_skeleton) {
		_update_external_skeleton_cache();
	}
	bone_idx = -1;
	_check_bind();
}
#endif // TOOLS_ENABLED

Skeleton3D* BoneAttachment3D::get_skeleton() {}

void BoneAttachment3D::_check_bind() {}

void BoneAttachment3D::_update_external_skeleton_cache() {}

void BoneAttachment3D::_check_unbind() {}

void BoneAttachment3D::set_bone_idx(int const&) {}

PackedStringArray BoneAttachment3D::get_configuration_warnings() const
{
	return PackedStringArray();
}


// ---------------------------------------------------------------------------
// LookAtModifier3D
// ---------------------------------------------------------------------------

struct LookAtModifier3DState
{
	String bone_name;
	int bone = -1;

	Vector3 forward_vector;
	Vector3 forward_vector_nrm;
	SkeletonModifier3DEnums::BoneAxis forward_axis = SkeletonModifier3DEnums::BONE_AXIS_PLUS_Z;
	Vector3::Axis primary_rotation_axis = Vector3::AXIS_Y;
	Vector3::Axis secondary_rotation_axis = Vector3::AXIS_X;
	bool use_secondary_rotation = true;
	bool relative = false;

	SkeletonModifier3DEnums::OriginFrom origin_from = SkeletonModifier3DEnums::ORIGIN_FROM_SELF;
	String origin_bone_name;
	int origin_bone = -1;
	NodePath origin_external_node;

	Vector3 origin_offset;
	float origin_safe_margin = 0.1f;

	NodePath target_node;

	float duration = 0;
	Tween::TransitionType transition_type = Tween::TRANS_LINEAR;
	Tween::EaseType ease_type = Tween::EASE_IN;

	bool use_angle_limitation = false;
	bool symmetry_limitation = true;

	float primary_limit_angle = Math::TAU;
	float primary_damp_threshold = 1.0f;
	float primary_positive_limit_angle = Math::PI;
	float primary_positive_damp_threshold = 1.0f;
	float primary_negative_limit_angle = Math::PI;
	float primary_negative_damp_threshold = 1.0f;

	float secondary_limit_angle = Math::TAU;
	float secondary_damp_threshold = 1.0f;
	float secondary_positive_limit_angle = Math::PI;
	float secondary_positive_damp_threshold = 1.0f;
	float secondary_negative_limit_angle = Math::PI;
	float secondary_negative_damp_threshold = 1.0f;

	bool is_within_limitations = false;

	Quaternion from_q;
	Quaternion prev_q;

	float remaining = 0;
	float time_step = 1.0f;
};


LookAtModifier3DState* SkeletonModifier3D::_ensure_look_at_state() const
{
	if (!la_state) {
		la_state = memnew(LookAtModifier3DState);
	}
	return la_state;
}

PackedStringArray SkeletonModifier3D::_la_get_configuration_warnings() const
{
	PackedStringArray warnings;
	if (get_axis_from_bone_axis(_ensure_look_at_state()->forward_axis) == _ensure_look_at_state()->primary_rotation_axis) {
		warnings.push_back(RTR("Forward axis and primary rotation axis must not be parallel."));
	}
	return warnings;
}

String SkeletonModifier3D::_la_get_bone_name() const { return _ensure_look_at_state()->bone_name; }

int SkeletonModifier3D::_la_get_bone() const { return _ensure_look_at_state()->bone; }

SkeletonModifier3D::BoneAxis SkeletonModifier3D::get_forward_axis() const { return _ensure_look_at_state()->forward_axis; }

Vector3::Axis SkeletonModifier3D::get_primary_rotation_axis() const { return _ensure_look_at_state()->primary_rotation_axis; }

bool SkeletonModifier3D::is_using_secondary_rotation() const { return _ensure_look_at_state()->use_secondary_rotation; }

void SkeletonModifier3D::set_relative(bool p_enabled) { _ensure_look_at_state()->relative = p_enabled; }

bool SkeletonModifier3D::is_relative() const { return _ensure_look_at_state()->relative; }

NodePath SkeletonModifier3D::get_target_node() const { return _ensure_look_at_state()->target_node; }

SkeletonModifier3D::OriginFrom SkeletonModifier3D::get_origin_from() const { return _ensure_look_at_state()->origin_from; }

String SkeletonModifier3D::get_origin_bone_name() const { return _ensure_look_at_state()->origin_bone_name; }

int SkeletonModifier3D::get_origin_bone() const { return _ensure_look_at_state()->origin_bone; }

NodePath SkeletonModifier3D::get_origin_external_node() const { return _ensure_look_at_state()->origin_external_node; }

void SkeletonModifier3D::set_origin_offset(const Vector3& p_offset) { _ensure_look_at_state()->origin_offset = p_offset; }

Vector3 SkeletonModifier3D::get_origin_offset() const { return _ensure_look_at_state()->origin_offset; }

void SkeletonModifier3D::set_origin_safe_margin(float p_margin) { _ensure_look_at_state()->origin_safe_margin = p_margin; }

float SkeletonModifier3D::get_origin_safe_margin() const { return _ensure_look_at_state()->origin_safe_margin; }

void SkeletonModifier3D::set_duration(float p_duration)
{
	_ensure_look_at_state()->duration = p_duration;
	if (Math::is_zero_approx(p_duration)) {
		_ensure_look_at_state()->time_step = 0;
		_ensure_look_at_state()->remaining = 0;
	}
	else {
		_ensure_look_at_state()->time_step = 1.0 / p_duration; // Cache to avoid division.
	}
}

float SkeletonModifier3D::get_duration() const { return _ensure_look_at_state()->duration; }

void SkeletonModifier3D::set_transition_type(Tween::TransitionType p_transition_type)
{
	_ensure_look_at_state()->transition_type = p_transition_type;
}

Tween::TransitionType SkeletonModifier3D::get_transition_type() const { return _ensure_look_at_state()->transition_type; }

void SkeletonModifier3D::set_ease_type(Tween::EaseType p_ease_type) { _ensure_look_at_state()->ease_type = p_ease_type; }

Tween::EaseType SkeletonModifier3D::get_ease_type() const { return _ensure_look_at_state()->ease_type; }

bool SkeletonModifier3D::is_using_angle_limitation() const { return _ensure_look_at_state()->use_angle_limitation; }

bool SkeletonModifier3D::is_limitation_symmetry() const { return _ensure_look_at_state()->symmetry_limitation; }

void SkeletonModifier3D::set_primary_limit_angle(float p_angle) { _ensure_look_at_state()->primary_limit_angle = p_angle; }

float SkeletonModifier3D::get_primary_limit_angle() const { return _ensure_look_at_state()->primary_limit_angle; }

void SkeletonModifier3D::set_primary_damp_threshold(float p_power)
{
	_ensure_look_at_state()->primary_damp_threshold = p_power;
}

float SkeletonModifier3D::get_primary_damp_threshold() const { return _ensure_look_at_state()->primary_damp_threshold; }

void SkeletonModifier3D::set_primary_positive_limit_angle(float p_angle)
{
	_ensure_look_at_state()->primary_positive_limit_angle = p_angle;
}

float SkeletonModifier3D::get_primary_positive_limit_angle() const
{
	return _ensure_look_at_state()->primary_positive_limit_angle;
}

void SkeletonModifier3D::set_primary_positive_damp_threshold(float p_power)
{
	_ensure_look_at_state()->primary_positive_damp_threshold = p_power;
}

float SkeletonModifier3D::get_primary_positive_damp_threshold() const
{
	return _ensure_look_at_state()->primary_positive_damp_threshold;
}

void SkeletonModifier3D::set_primary_negative_limit_angle(float p_angle)
{
	_ensure_look_at_state()->primary_negative_limit_angle = p_angle;
}

float SkeletonModifier3D::get_primary_negative_limit_angle() const
{
	return _ensure_look_at_state()->primary_negative_limit_angle;
}

void SkeletonModifier3D::set_primary_negative_damp_threshold(float p_power)
{
	_ensure_look_at_state()->primary_negative_damp_threshold = p_power;
}

float SkeletonModifier3D::get_primary_negative_damp_threshold() const
{
	return _ensure_look_at_state()->primary_negative_damp_threshold;
}

void SkeletonModifier3D::set_secondary_limit_angle(float p_angle) { _ensure_look_at_state()->secondary_limit_angle = p_angle; }

float SkeletonModifier3D::get_secondary_limit_angle() const { return _ensure_look_at_state()->secondary_limit_angle; }

void SkeletonModifier3D::set_secondary_damp_threshold(float p_power)
{
	_ensure_look_at_state()->secondary_damp_threshold = p_power;
}

float SkeletonModifier3D::get_secondary_damp_threshold() const { return _ensure_look_at_state()->secondary_damp_threshold; }

void SkeletonModifier3D::set_secondary_positive_limit_angle(float p_angle)
{
	_ensure_look_at_state()->secondary_positive_limit_angle = p_angle;
}

float SkeletonModifier3D::get_secondary_positive_limit_angle() const
{
	return _ensure_look_at_state()->secondary_positive_limit_angle;
}

void SkeletonModifier3D::set_secondary_positive_damp_threshold(float p_power)
{
	_ensure_look_at_state()->secondary_positive_damp_threshold = p_power;
}

float SkeletonModifier3D::get_secondary_positive_damp_threshold() const
{
	return _ensure_look_at_state()->secondary_positive_damp_threshold;
}

void SkeletonModifier3D::set_secondary_negative_limit_angle(float p_angle)
{
	_ensure_look_at_state()->secondary_negative_limit_angle = p_angle;
}

float SkeletonModifier3D::get_secondary_negative_limit_angle() const
{
	return _ensure_look_at_state()->secondary_negative_limit_angle;
}

void SkeletonModifier3D::set_secondary_negative_damp_threshold(float p_power)
{
	_ensure_look_at_state()->secondary_negative_damp_threshold = p_power;
}

float SkeletonModifier3D::get_secondary_negative_damp_threshold() const
{
	return _ensure_look_at_state()->secondary_negative_damp_threshold;
}

bool SkeletonModifier3D::is_target_within_limitation() const { return _ensure_look_at_state()->is_within_limitations; }

float SkeletonModifier3D::get_interpolation_remaining() const { return _ensure_look_at_state()->remaining * _ensure_look_at_state()->duration; }

bool SkeletonModifier3D::is_interpolating() const { return Math::is_zero_approx(_ensure_look_at_state()->remaining); }

bool SkeletonModifier3D::is_intersecting_axis(const Vector3& p_prev, const Vector3& p_current,
	Vector3::Axis p_flipping_axis, Vector3::Axis p_check_axis, bool p_check_plane) const
{
	// Prevent that the angular velocity does not become too large.
	// Check that is p_flipping_axis flipped nearby p_check_axis (close than origin_safe_margin) or
	// not. If p_check_plane is true, check two axes of crossed plane.
	if (p_check_plane) {
		if (get_projection_vector(p_prev, p_check_axis).length() > _ensure_look_at_state()->origin_safe_margin &&
			get_projection_vector(p_current, p_check_axis).length() > _ensure_look_at_state()->origin_safe_margin) {
			return false;
		}
	}
	else if (Math::abs(p_prev[p_check_axis]) > _ensure_look_at_state()->origin_safe_margin &&
			   Math::abs(p_current[p_check_axis]) > _ensure_look_at_state()->origin_safe_margin) {
		return false;
	}

	return std::signbit(p_prev[p_flipping_axis]) != std::signbit(p_current[p_flipping_axis]);
}

Vector3 SkeletonModifier3D::get_basis_vector_from_bone_axis(const Basis& p_basis, BoneAxis p_axis)
{
	Vector3 ret;
	switch (p_axis) {
	case BONE_AXIS_PLUS_X: {
		ret = p_basis.get_column(0);
	} break;
	case BONE_AXIS_MINUS_X: {
		ret = -p_basis.get_column(0);
	} break;
	case BONE_AXIS_PLUS_Y: {
		ret = p_basis.get_column(1);
	} break;
	case BONE_AXIS_MINUS_Y: {
		ret = -p_basis.get_column(1);
	} break;
	case BONE_AXIS_PLUS_Z: {
		ret = p_basis.get_column(2);
	} break;
	case BONE_AXIS_MINUS_Z: {
		ret = -p_basis.get_column(2);
	} break;
	}
	return ret;
}

Vector3::Axis SkeletonModifier3D::get_secondary_rotation_axis(
	BoneAxis p_forward_axis, Vector3::Axis p_primary_rotation_axis)
{
	Vector3 secondary_plane =
		get_vector_from_bone_axis(p_forward_axis) + get_vector_from_axis(p_primary_rotation_axis);
	return Math::is_zero_approx(secondary_plane.x)
			   ? Vector3::AXIS_X
			   : (Math::is_zero_approx(secondary_plane.y) ? Vector3::AXIS_Y : Vector3::AXIS_Z);
}

Vector2 SkeletonModifier3D::get_projection_vector(const Vector3& p_vector, Vector3::Axis p_axis)
{
	// NOTE: axis is swapped between 2D and 3D.
	Vector2 ret;
	switch (p_axis) {
	case Vector3::AXIS_X: {
		ret = Vector2(p_vector.z, p_vector.y);
	} break;
	case Vector3::AXIS_Y: {
		ret = Vector2(p_vector.x, p_vector.z);
	} break;
	case Vector3::AXIS_Z: {
		ret = Vector2(p_vector.y, p_vector.x);
	} break;
	}
	return ret;
}

float SkeletonModifier3D::remap_damped(
	float p_from, float p_to, float p_damp_threshold, float p_value) const
{
	float sign = std::signbit(p_value) ? -1.0f : 1.0f;
	float abs_value = Math::abs(p_value);

	if (Math::is_equal_approx(p_damp_threshold, 1.0f) || Math::is_zero_approx(p_to)) {
		return sign * CLAMP(abs_value, p_from, p_to); // Avoid division by zero.
	}

	float value = Math::inverse_lerp(p_from, p_to, abs_value);

	if (value <= p_damp_threshold) {
		return sign * CLAMP(abs_value, p_from, p_to);
	}

	double limit = Math::PI;
	double inv_to = 1.0 / p_to;
	double end_x = limit * inv_to;
	double position = abs_value * inv_to;
	Vector2 start = Vector2(p_damp_threshold, p_damp_threshold);
	Vector2 mid = Vector2(1.0, 1.0);
	Vector2 end = Vector2(end_x, 1.0);
	value = get_bspline_y(start, mid, end, position);

	return sign * Math::lerp(p_from, p_to, value);
}

double SkeletonModifier3D::get_bspline_y(
	const Vector2& p_from, const Vector2& p_control, const Vector2& p_to, double p_x) const
{
	double a = p_from.x - 2.0 * p_control.x + p_to.x;
	double b = -2.0 * p_from.x + 2.0 * p_control.x;
	double c = p_from.x - p_x;
	double t = 0.0;
	if (Math::is_zero_approx(a)) {
		t = -c / b; // Almost linear.
	}
	else {
		double discriminant = b * b - 4.0 * a * c;
		double sqrt_discriminant = Math::sqrt(discriminant);
		double e = 1.0 / (2.0 * a);
		double t1 = (-b + sqrt_discriminant) * e;
		t = (0.0 <= t1 && t1 <= 1.0) ? t1 : (-b - sqrt_discriminant) * e;
	}
	double u = 1.0 - t;
	double y = u * u * p_from.y + 2.0 * u * t * p_control.y + t * t * p_to.y;
	return y;
}

Transform3D SkeletonModifier3D::look_at_with_axes(const Transform3D& p_rest)
{
	// Primary rotation by projection to 2D plane by xform_inv and picking elements.
	Vector3 current_vector =
		get_basis_vector_from_bone_axis(p_rest.basis, _ensure_look_at_state()->forward_axis).normalized();
	Vector2 src_vec2 =
		get_projection_vector(p_rest.basis.xform_inv(_ensure_look_at_state()->forward_vector_nrm), _ensure_look_at_state()->primary_rotation_axis)
			.normalized();
	Vector2 dst_vec2 =
		get_projection_vector(p_rest.basis.xform_inv(current_vector), _ensure_look_at_state()->primary_rotation_axis)
			.normalized();
	real_t calculated_angle = src_vec2.angle_to(dst_vec2);
	Transform3D primary_result
=
		p_rest.rotated_local(get_vector_from_axis(_ensure_look_at_state()->primary_rotation_axis), calculated_angle);
	Transform3D current_result =
		primary_result; // primary_result will be used by calculation of secondary rotation,
						// current_result is rotated by that.
	float limit_angle = 0.0;
	float damp_threshold = 0.0;

	if (_ensure_look_at_state()->use_angle_limitation) {
		if (_ensure_look_at_state()->symmetry_limitation) {
			limit_angle = _ensure_look_at_state()->primary_limit_angle * 0.5f;
			damp_threshold = _ensure_look_at_state()->primary_damp_threshold;
		}
		else {
			if (std::signbit(calculated_angle)) {
				limit_angle = _ensure_look_at_state()->primary_negative_limit_angle;
				damp_threshold = _ensure_look_at_state()->primary_negative_damp_threshold;
			}
			else {
				limit_angle = _ensure_look_at_state()->primary_positive_limit_angle;
				damp_threshold = _ensure_look_at_state()->primary_positive_damp_threshold;
			}
		}
		if (Math::abs(calculated_angle) > limit_angle) {
			_ensure_look_at_state()->is_within_limitations = false;
		}
		calculated_angle = remap_damped(0, limit_angle, damp_threshold, calculated_angle);
		current_result =
			p_rest.rotated_local(get_vector_from_axis(_ensure_look_at_state()->primary_rotation_axis), calculated_angle);
	}

	// Needs for detecting flipping even if use_secondary_rotation is false.
	_ensure_look_at_state()->secondary_rotation_axis = get_secondary_rotation_axis(_ensure_look_at_state()->forward_axis, _ensure_look_at_state()->primary_rotation_axis);

	if (!_ensure_look_at_state()->use_secondary_rotation) {
		return current_result;
	}

	// Secondary rotation by projection to 2D plane by xform_inv and picking elements.
	current_vector =
		get_basis_vector_from_bone_axis(primary_result.basis, _ensure_look_at_state()->forward_axis).normalized();
	src_vec2 = get_projection_vector(
		primary_result.basis.xform_inv(_ensure_look_at_state()->forward_vector_nrm), _ensure_look_at_state()->secondary_rotation_axis)
				   .normalized();
	dst_vec2 = get_projection_vector(
		primary_result.basis.xform_inv(current_vector), _ensure_look_at_state()->secondary_rotation_axis)
				   .normalized();
	calculated_angle = src_vec2.angle_to(dst_vec2);

	if (_ensure_look_at_state()->use_angle_limitation) {
		if (_ensure_look_at_state()->symmetry_limitation) {
			limit_angle = _ensure_look_at_state()->secondary_limit_angle * 0.5f;
			damp_threshold = _ensure_look_at_state()->secondary_damp_threshold;
		}
		else {
			if (std::signbit(calculated_angle)) {
				limit_angle = _ensure_look_at_state()->secondary_negative_limit_angle;
				damp_threshold = _ensure_look_at_state()->secondary_negative_damp_threshold;
			}
			else {
				limit_angle = _ensure_look_at_state()->secondary_positive_limit_angle;
				damp_threshold = _ensure_look_at_state()->secondary_positive_damp_threshold;
			}
		}
		if (Math::abs(calculated_angle) > limit_angle) {
			_ensure_look_at_state()->is_within_limitations = false;
		}
		calculated_angle = remap_damped(0, limit_angle, damp_threshold, calculated_angle);
	}
	current_result = current_result.rotated_local(
		get_vector_from_axis(_ensure_look_at_state()->secondary_rotation_axis), calculated_angle);

	return current_result;
}

void SkeletonModifier3D::init_transition()
{
	if (Math::is_zero_approx(_ensure_look_at_state()->duration)) {
		return;
	}
	_ensure_look_at_state()->from_q = _ensure_look_at_state()->prev_q;
	_ensure_look_at_state()->remaining = 1.0;
}

void SkeletonModifier3D::_la_process_modification(double p_delta) { (void)p_delta; }


// ---------------------------------------------------------------------------
// RetargetModifier3D (flattened into SkeletonModifier3D)
// ---------------------------------------------------------------------------

struct RetargetModifier3DState
{
	Ref<SkeletonProfile> profile;
	bool use_global_pose = false;
	uint32_t enable_flags = SkeletonModifier3DEnums::TRANSFORM_FLAG_ALL;
};

RetargetModifier3DState* SkeletonModifier3D::_ensure_retarget_state() const
{
	if (!rt_state) {
		rt_state = memnew(RetargetModifier3DState);
	}
	return rt_state;
}

PackedStringArray SkeletonModifier3D::_rt_get_configuration_warnings() const
{
	PackedStringArray warnings;
	warnings.push_back(RTR("There is no child Skeleton3D!"));
	return warnings;
}

void SkeletonModifier3D::_reset_child_skeletons()
{
	_reset_child_skeleton_poses();
}

void SkeletonModifier3D::_rt_set_active(bool p_active)
{
	if (!p_active) {
		_reset_child_skeleton_poses();
	}
}

void SkeletonModifier3D::_rt_process_modification(double p_delta)
{
	(void)p_delta;
	if (_ensure_retarget_state()->use_global_pose) {
		_retarget_global_pose();
	}
	else {
		_retarget_pose();
	}
}

void SkeletonModifier3D::set_profile(Ref<SkeletonProfile> p_profile)
{
	if (_ensure_retarget_state()->profile == p_profile) {
		return;
	}
	_profile_changed(_ensure_retarget_state()->profile, p_profile);
}

Ref<SkeletonProfile> SkeletonModifier3D::get_profile() const { return _ensure_retarget_state()->profile; }

bool SkeletonModifier3D::is_using_global_pose() const { return _ensure_retarget_state()->use_global_pose; }

void SkeletonModifier3D::set_enable_flags(uint32_t p_enable_flag)
{
	if (_ensure_retarget_state()->enable_flags != p_enable_flag) {
		_reset_child_skeleton_poses();
	}
	_ensure_retarget_state()->enable_flags = p_enable_flag;
}

uint32_t SkeletonModifier3D::get_enable_flags() const { return _ensure_retarget_state()->enable_flags; }

void SkeletonModifier3D::_reset_child_skeleton_poses() {}

void SkeletonModifier3D::_rt_notification(int p_what)
{
	switch (p_what) {
	case NOTIFICATION_ENTER_TREE: {
		_update_child_skeletons();
	} break;
	case NOTIFICATION_EXIT_TREE: {
		_reset_child_skeletons();
	} break;
	}
}

void SkeletonModifier3D::_update_child_skeletons() {}

void SkeletonModifier3D::_retarget_pose() {}

void SkeletonModifier3D::_retarget_global_pose() {}

void SkeletonModifier3D::_profile_changed(Ref<SkeletonProfile>, Ref<SkeletonProfile>) {}

void SkeletonModifier3D::_rt_skeleton_changed(Skeleton3D* p_old_skeleton, Skeleton3D* p_new_skeleton)
{
	(void)p_old_skeleton;
	(void)p_new_skeleton;
}


// ---------------------------------------------------------------------------
// SpringBoneSimulator3D (flattened into SkeletonModifier3D)
// ---------------------------------------------------------------------------

struct SpringBoneSimulator3DState
{
#ifdef TOOLS_ENABLED
	bool saving = false;
	bool gizmo_dirty = false;
#endif
	bool joints_dirty = false;
	bool collisions_dirty = false;
	LocalVector<SkeletonModifier3DEnums::SpringBone3DSetting*> settings;
	Vector3 external_force;
	bool mutable_bone_axes = true;
};

SpringBoneSimulator3DState* SkeletonModifier3D::_ensure_spring_bone_state() const
{
	if (!sb_state) {
		sb_state = memnew(SpringBoneSimulator3DState);
	}
	return sb_state;
}

// Original VRM Spring Bone movement logic was distributed by (c) VRM Consortium. Licensed under the
// MIT license.

void SkeletonModifier3D::_sb_notification(int p_what)
{
	switch (p_what) {
#ifdef TOOLS_ENABLED
	case NOTIFICATION_LOCAL_TRANSFORM_CHANGED: {
		_sb_make_gizmo_dirty();
	} break;
	case NOTIFICATION_EDITOR_PRE_SAVE: {
		_ensure_spring_bone_state()->saving = true;
	} break;
	case NOTIFICATION_EDITOR_POST_SAVE: {
		_ensure_spring_bone_state()->saving = false;
	} break;
#endif // TOOLS_ENABLED
	}
}

String SkeletonModifier3D::_sb_get_root_bone_name(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), String());
	return tuple_get<1>(*(_ensure_spring_bone_state()->settings[p_index]));
}

int SkeletonModifier3D::_sb_get_root_bone(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), -1);
	return tuple_get<2>(*(_ensure_spring_bone_state()->settings[p_index]));
}

String SkeletonModifier3D::_sb_get_end_bone_name(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), String());
	return tuple_get<3>(*(_ensure_spring_bone_state()->settings[p_index]));
}

int SkeletonModifier3D::_sb_get_end_bone(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), -1);
	return tuple_get<4>(*(_ensure_spring_bone_state()->settings[p_index]));
}

bool SkeletonModifier3D::_sb_is_end_bone_extended(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), false);
	return tuple_get<5>(*(_ensure_spring_bone_state()->settings[p_index]));
}

void SkeletonModifier3D::_sb_set_end_bone_direction(int p_index, BoneDirection p_bone_direction)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	tuple_get<6>(*(_ensure_spring_bone_state()->settings[p_index])) = p_bone_direction;
#ifdef TOOLS_ENABLED
	_sb_make_gizmo_dirty();
#endif // TOOLS_ENABLED
	if (_ensure_spring_bone_state()->mutable_bone_axes) {
		return; // Chain dir will be recaluclated in _update_bone_axis().
	}
	_make_joints_dirty(p_index, true);
}

SkeletonModifier3D::BoneDirection SkeletonModifier3D::_sb_get_end_bone_direction(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), BONE_DIRECTION_FROM_PARENT);
	return tuple_get<6>(*(_ensure_spring_bone_state()->settings[p_index]));
}

void SkeletonModifier3D::_sb_set_end_bone_length(int p_index, float p_length)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	float old = tuple_get<7>(*(_ensure_spring_bone_state()->settings[p_index]));
	tuple_get<7>(*(_ensure_spring_bone_state()->settings[p_index])) = p_length;
#ifdef TOOLS_ENABLED
	_sb_make_gizmo_dirty();
#endif // TOOLS_ENABLED
	if (_ensure_spring_bone_state()->mutable_bone_axes && Math::is_zero_approx(old) == Math::is_zero_approx(p_length)) {
		return; // If chain size is not changed, length will be recaluclated in _update_bone_axis().
	}
	_make_joints_dirty(p_index, true);
}

float SkeletonModifier3D::_sb_get_end_bone_length(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	return tuple_get<7>(*(_ensure_spring_bone_state()->settings[p_index]));
}

SkeletonModifier3D::CenterFrom SkeletonModifier3D::get_center_from(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), CENTER_FROM_WORLD_ORIGIN);
	return tuple_get<8>(*(_ensure_spring_bone_state()->settings[p_index]));
}

NodePath SkeletonModifier3D::get_center_node(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), NodePath());
	return tuple_get<9>(*(_ensure_spring_bone_state()->settings[p_index]));
}

String SkeletonModifier3D::get_center_bone_name(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), String());
	return tuple_get<10>(*(_ensure_spring_bone_state()->settings[p_index]));
}

int SkeletonModifier3D::get_center_bone(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), -1);
	return tuple_get<11>(*(_ensure_spring_bone_state()->settings[p_index]));
}

void SkeletonModifier3D::set_radius(int p_index, float p_radius)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (is_config_individual(p_index)) {
		return; // Joint config is individual mode.
	}
	tuple_get<13>(*(_ensure_spring_bone_state()->settings[p_index])) = p_radius;
	_make_joints_dirty(p_index);
}

float SkeletonModifier3D::get_radius(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	return tuple_get<13>(*(_ensure_spring_bone_state()->settings[p_index]));
}

Ref<Curve> SkeletonModifier3D::get_radius_damping_curve(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), Ref<Curve>());
	return tuple_get<14>(*(_ensure_spring_bone_state()->settings[p_index]));
}

void SkeletonModifier3D::set_stiffness(int p_index, float p_stiffness)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (is_config_individual(p_index)) {
		return; // Joint config is individual mode.
	}
	tuple_get<15>(*(_ensure_spring_bone_state()->settings[p_index])) = p_stiffness;
	_make_joints_dirty(p_index);
}

float SkeletonModifier3D::get_stiffness(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	return tuple_get<15>(*(_ensure_spring_bone_state()->settings[p_index]));
}

Ref<Curve> SkeletonModifier3D::get_stiffness_damping_curve(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), Ref<Curve>());
	return tuple_get<16>(*(_ensure_spring_bone_state()->settings[p_index]));
}

void SkeletonModifier3D::set_drag(int p_index, float p_drag)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (is_config_individual(p_index)) {
		return; // Joint config is individual mode.
	}
	tuple_get<17>(*(_ensure_spring_bone_state()->settings[p_index])) = p_drag;
	_make_joints_dirty(p_index);
}

float SkeletonModifier3D::get_drag(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	return tuple_get<17>(*(_ensure_spring_bone_state()->settings[p_index]));
}

Ref<Curve> SkeletonModifier3D::get_drag_damping_curve(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), Ref<Curve>());
	return tuple_get<18>(*(_ensure_spring_bone_state()->settings[p_index]));
}

void SkeletonModifier3D::set_gravity(int p_index, float p_gravity)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (is_config_individual(p_index)) {
		return; // Joint config is individual mode.
	}
	tuple_get<19>(*(_ensure_spring_bone_state()->settings[p_index])) = p_gravity;
	_make_joints_dirty(p_index);
}

float SkeletonModifier3D::get_gravity(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	return tuple_get<19>(*(_ensure_spring_bone_state()->settings[p_index]));
}

Ref<Curve> SkeletonModifier3D::get_gravity_damping_curve(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), Ref<Curve>());
	return tuple_get<20>(*(_ensure_spring_bone_state()->settings[p_index]));
}

void SkeletonModifier3D::set_gravity_direction(int p_index, const Vector3& p_gravity_direction)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	ERR_FAIL_COND(p_gravity_direction.is_zero_approx());
	if (is_config_individual(p_index)) {
		return; // Joint config is individual mode.
	}
	tuple_get<21>(*(_ensure_spring_bone_state()->settings[p_index])) = p_gravity_direction;
	_make_joints_dirty(p_index);
}

Vector3 SkeletonModifier3D::get_gravity_direction(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), Vector3(0, -1, 0));
	return tuple_get<21>(*(_ensure_spring_bone_state()->settings[p_index]));
}

SkeletonModifier3D::RotationAxis SkeletonModifier3D::get_rotation_axis(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), ROTATION_AXIS_ALL);
	return tuple_get<22>(*(_ensure_spring_bone_state()->settings[p_index]));
}

void SkeletonModifier3D::set_rotation_axis_vector(int p_index, const Vector3& p_vector)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (is_config_individual(p_index) || tuple_get<22>(*(_ensure_spring_bone_state()->settings[p_index])) != ROTATION_AXIS_CUSTOM) {
		return; // Joint config is individual mode.
	}
	tuple_get<23>(*(_ensure_spring_bone_state()->settings[p_index])) = p_vector;
	_make_joints_dirty(p_index);
}

Vector3 SkeletonModifier3D::get_rotation_axis_vector(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), Vector3());
	Vector3 ret;
	switch (tuple_get<22>(*(_ensure_spring_bone_state()->settings[p_index]))) {
	case ROTATION_AXIS_X:
		ret = Vector3(1, 0, 0);
		break;
	case ROTATION_AXIS_Y:
		ret = Vector3(0, 1, 0);
		break;
	case ROTATION_AXIS_Z:
		ret = Vector3(0, 0, 1);
		break;
	case ROTATION_AXIS_ALL:
		ret = Vector3(0, 0, 0);
		break;
	case ROTATION_AXIS_CUSTOM:
		ret = tuple_get<23>(*(_ensure_spring_bone_state()->settings[p_index]));
		break;
	}
	return ret;
}

int SkeletonModifier3D::_sb_get_setting_count() const { return _ensure_spring_bone_state()->settings.size(); }

void SkeletonModifier3D::_sb_clear_settings()
{
	for (SpringBone3DSetting* s : _ensure_spring_bone_state()->settings) {
		if (s) {
			for (SpringBone3DJointSetting* js : tuple_get<24>(*s)) {
				if (js) {
					memdelete(js);
				}
			}
			memdelete(s);
		}
	}
	_ensure_spring_bone_state()->settings.clear();
}

// Individual joints.

bool SkeletonModifier3D::is_config_individual(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), false);
	return tuple_get<12>(*(_ensure_spring_bone_state()->settings[p_index]));
}

String SkeletonModifier3D::_sb_get_joint_bone_name(int p_index, int p_joint) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), String());
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), String());
	return tuple_get<0>(*(joints[p_joint]));
}

int SkeletonModifier3D::_sb_get_joint_bone(int p_index, int p_joint) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), -1);
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), -1);
	return tuple_get<1>(*(joints[p_joint]));
}

void SkeletonModifier3D::set_joint_radius(int p_index, int p_joint, float p_radius)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (!is_config_individual(p_index)) {
		return; // Joints are read-only.
	}
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX(p_joint, (int)joints.size());
	tuple_get<4>(*(joints[p_joint])) = p_radius;
#ifdef TOOLS_ENABLED
	_make_gizmo_dirty();
#endif // TOOLS_ENABLED
}

float SkeletonModifier3D::get_joint_radius(int p_index, int p_joint) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), 0);
	return tuple_get<4>(*(joints[p_joint]));
}

void SkeletonModifier3D::set_joint_stiffness(int p_index, int p_joint, float p_stiffness)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (!is_config_individual(p_index)) {
		return; // Joints are read-only.
	}
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX(p_joint, (int)joints.size());
	tuple_get<5>(*(joints[p_joint])) = p_stiffness;
}

float SkeletonModifier3D::get_joint_stiffness(int p_index, int p_joint) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), 0);
	return tuple_get<5>(*(joints[p_joint]));
}

void SkeletonModifier3D::set_joint_drag(int p_index, int p_joint, float p_drag)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (!is_config_individual(p_index)) {
		return; // Joints are read-only.
	}
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX(p_joint, (int)joints.size());
	tuple_get<6>(*(joints[p_joint])) = p_drag;
}

float SkeletonModifier3D::get_joint_drag(int p_index, int p_joint) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), 0);
	return tuple_get<6>(*(joints[p_joint]));
}

void SkeletonModifier3D::set_joint_gravity(int p_index, int p_joint, float p_gravity)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (!is_config_individual(p_index)) {
		return; // Joints are read-only.
	}
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX(p_joint, (int)joints.size());
	tuple_get<7>(*(joints[p_joint])) = p_gravity;
}

float SkeletonModifier3D::get_joint_gravity(int p_index, int p_joint) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), 0);
	return tuple_get<7>(*(joints[p_joint]));
}

void SkeletonModifier3D::set_joint_gravity_direction(
	int p_index, int p_joint, const Vector3& p_gravity_direction)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	ERR_FAIL_COND(p_gravity_direction.is_zero_approx());
	if (!is_config_individual(p_index)) {
		return; // Joints are read-only.
	}
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX(p_joint, (int)joints.size());
	tuple_get<8>(*(joints[p_joint])) = p_gravity_direction;
}

Vector3 SkeletonModifier3D::get_joint_gravity_direction(int p_index, int p_joint) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), Vector3(0, -1, 0));
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), Vector3(0, -1, 0));
	return tuple_get<8>(*(joints[p_joint]));
}

SkeletonModifier3D::RotationAxis SkeletonModifier3D::_sb_get_joint_rotation_axis(
	int p_index, int p_joint) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), ROTATION_AXIS_ALL);
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), ROTATION_AXIS_ALL);
	return tuple_get<2>(*(joints[p_joint]));
}

Vector3 SkeletonModifier3D::_sb_get_joint_rotation_axis_vector(int p_index, int p_joint) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), Vector3());
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), Vector3());
	return _joint_get_rotation_axis_vector(*joints[p_joint]);
}

int SkeletonModifier3D::_sb_get_joint_count(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	const LocalVector<SpringBone3DJointSetting*>& joints = tuple_get<24>(*(_ensure_spring_bone_state()->settings[p_index]));
	return joints.size();
}

bool SkeletonModifier3D::are_all_child_collisions_enabled(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), false);
	return tuple_get<25>(*(_ensure_spring_bone_state()->settings[p_index]));
}

void SkeletonModifier3D::set_exclude_collision_path(
	int p_index, int p_collision, const NodePath& p_node_path)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (!are_all_child_collisions_enabled(p_index)) {
		return; // Exclude collision list is disabled.
	}
	LocalVector<NodePath>& setting_exclude_collisions = tuple_get<27>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX(p_collision, (int)setting_exclude_collisions.size());
	setting_exclude_collisions[p_collision] = NodePath(); // Reset first.
	if (is_inside_tree()) {
		Node* node = get_node_or_null(p_node_path);
		if (!node) {
			_make_collisions_dirty();
			return;
		}
		node = node->get_parent();
		if (!node || node != this) {
			_make_collisions_dirty();
			ERR_FAIL_EDMSG("Collision must be child of current SpringBoneSimulator3D.");
		}
	}
	setting_exclude_collisions[p_collision] = p_node_path;
	_make_collisions_dirty();
}

NodePath SkeletonModifier3D::get_exclude_collision_path(int p_index, int p_collision) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), NodePath());
	const LocalVector<NodePath>& setting_exclude_collisions = tuple_get<27>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_collision, (int)setting_exclude_collisions.size(), NodePath());
	return setting_exclude_collisions[p_collision];
}

int SkeletonModifier3D::get_exclude_collision_count(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	const LocalVector<NodePath>& setting_exclude_collisions = tuple_get<27>(*(_ensure_spring_bone_state()->settings[p_index]));
	return setting_exclude_collisions.size();
}

void SkeletonModifier3D::clear_exclude_collisions(int p_index)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (!are_all_child_collisions_enabled(p_index)) {
		return; // Exclude collision list is disabled.
	}
	set_exclude_collision_count(p_index, 0);
}

void SkeletonModifier3D::set_collision_path(
	int p_index, int p_collision, const NodePath& p_node_path)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (are_all_child_collisions_enabled(p_index)) {
		return; // Collision list is disabled.
	}
	LocalVector<NodePath>& setting_collisions = tuple_get<26>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX(p_collision, (int)setting_collisions.size());
	setting_collisions[p_collision] = NodePath(); // Reset first.
	if (is_inside_tree()) {
		Node* node = get_node_or_null(p_node_path);
		if (!node) {
			_make_collisions_dirty();
			return;
		}
		node = node->get_parent();
		if (!node || node != this) {
			_make_collisions_dirty();
			ERR_FAIL_EDMSG("Collision must be child of current SpringBoneSimulator3D.");
		}
	}
	setting_collisions[p_collision] = p_node_path;
	_make_collisions_dirty();
}

NodePath SkeletonModifier3D::get_collision_path(int p_index, int p_collision) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), NodePath());
	const LocalVector<NodePath>& setting_collisions = tuple_get<26>(*(_ensure_spring_bone_state()->settings[p_index]));
	ERR_FAIL_INDEX_V(p_collision, (int)setting_collisions.size(), NodePath());
	return setting_collisions[p_collision];
}

int SkeletonModifier3D::get_collision_count(int p_index) const
{
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_spring_bone_state()->settings.size(), 0);
	const LocalVector<NodePath>& setting_collisions = tuple_get<26>(*(_ensure_spring_bone_state()->settings[p_index]));
	return setting_collisions.size();
}

void SkeletonModifier3D::clear_collisions(int p_index)
{
	ERR_FAIL_INDEX(p_index, (int)_ensure_spring_bone_state()->settings.size());
	if (are_all_child_collisions_enabled(p_index)) {
		return; // Collision list is disabled.
	}
	set_collision_count(p_index, 0);
}

void SkeletonModifier3D::set_external_force(const Vector3& p_force) { _ensure_spring_bone_state()->external_force = p_force; }

Vector3 SkeletonModifier3D::get_external_force() const { return _ensure_spring_bone_state()->external_force; }

void SkeletonModifier3D::_sb_set_mutable_bone_axes(bool p_enabled)
{
	_ensure_spring_bone_state()->mutable_bone_axes = p_enabled;
	for (SpringBone3DSetting* setting : _ensure_spring_bone_state()->settings) {
		tuple_get<28>(*(setting)) = true;
	}
}

bool SkeletonModifier3D::_sb_are_bone_axes_mutable() const { return _ensure_spring_bone_state()->mutable_bone_axes; }

void SkeletonModifier3D::_make_collisions_dirty() { _ensure_spring_bone_state()->collisions_dirty = true; }

void SkeletonModifier3D::_sb_validate_bone_names() {}

void SkeletonModifier3D::_make_joints_dirty(int p_index, bool p_reset) { (void)p_index; (void)p_reset; }

#ifdef TOOLS_ENABLED
void SkeletonModifier3D::_sb_make_gizmo_dirty() {}
#endif

void SkeletonModifier3D::_sb_set_setting_count(int) {}

void SkeletonModifier3D::set_rotation_axis(int, SkeletonModifier3D::RotationAxis) {}

void SkeletonModifier3D::_sb_set_joint_rotation_axis(int, int, SkeletonModifier3D::RotationAxis) {}

void SkeletonModifier3D::set_exclude_collision_count(int, int) {}

void SkeletonModifier3D::set_collision_count(int, int) {}

void SkeletonModifier3D::_sb_skeleton_changed(
	Skeleton3D* p_old_skeleton, Skeleton3D* p_new_skeleton)
{
	(void)p_old_skeleton;
	(void)p_new_skeleton;
}

void SkeletonModifier3D::_sb_process_modification(double p_delta) { (void)p_delta; }


// ---------------------------------------------------------------------------
// SpringBoneCollision3D
// ---------------------------------------------------------------------------

class SpringBoneCollision3D : public Node3D {
public:
	enum ShapeType {
		SHAPE_SPHERE,
		SHAPE_CAPSULE,
		SHAPE_PLANE,
	};

private:
	ShapeType shape_type = SHAPE_SPHERE;
	float radius = 0.1f;
	float height = 0.5f;
	bool inside = false;

	String bone_name;
	int bone = -1;

	Vector3 position_offset;
	Quaternion rotation_offset;

	void _validate_bone_name();

	static Vector3 _collide_sphere(const Vector3 &p_origin, float p_radius, bool p_inside, float p_bone_radius, float p_bone_length, const Vector3 &p_current);

protected:
	PackedStringArray get_configuration_warnings() const override;
	void _notification(int p_what);
	VOLTAIRE_NOTIFICATION(SpringBoneCollision3D, Node3D)

public:
	SpringBoneCollision3D(ShapeType p_shape_type = SHAPE_SPHERE);

	void set_shape_type(ShapeType p_shape_type);
	ShapeType get_shape_type() const { return shape_type; }

	void set_radius(float p_radius);
	float get_radius() const { return radius; }

	void set_height(float p_height);
	float get_height() const { return height; }
	void set_mid_height(real_t p_mid_height);
	real_t get_mid_height() const { return height - radius * 2.0f; }

	void set_inside(bool p_enabled);
	bool is_inside() const { return inside; }

	Pair<Vector3, Vector3> get_head_and_tail(const Transform3D &p_center) const;

	Skeleton3D *get_skeleton() const;

	void set_bone_name(const String &p_name);
	String get_bone_name() const;
	void set_bone(int p_bone);
	int get_bone() const;

	void set_position_offset(const Vector3 &p_offset);
	Vector3 get_position_offset() const;
	void set_rotation_offset(const Quaternion &p_offset);
	Quaternion get_rotation_offset() const;

	void sync_pose();
	Transform3D get_transform_from_skeleton(const Transform3D &p_center) const;

	Vector3 collide(const Transform3D &p_center, float p_bone_radius, float p_bone_length, const Vector3 &p_current) const;
};

SpringBoneCollision3D::SpringBoneCollision3D(ShapeType p_shape_type) :
		shape_type(p_shape_type) {
}

void SpringBoneCollision3D::set_shape_type(ShapeType p_shape_type) {
	shape_type = p_shape_type;
}

void SpringBoneCollision3D::set_radius(float p_radius) {
	radius = p_radius;
	if (shape_type == SHAPE_CAPSULE && radius > height * 0.5f) {
		height = radius * 2.0f;
	}
}

void SpringBoneCollision3D::set_height(float p_height) {
	height = p_height;
	if (shape_type == SHAPE_CAPSULE && radius > height * 0.5f) {
		radius = height * 0.5f;
	}
}

void SpringBoneCollision3D::set_mid_height(real_t p_mid_height) {
	ERR_FAIL_COND_MSG(p_mid_height < 0.0f, "SpringBoneCollision3D capsule mid-height cannot be negative.");
	height = p_mid_height + radius * 2.0f;
}

void SpringBoneCollision3D::set_inside(bool p_enabled) {
	inside = p_enabled;
}

Pair<Vector3, Vector3> SpringBoneCollision3D::get_head_and_tail(const Transform3D &p_center) const {
	Transform3D tr = get_transform_from_skeleton(p_center);
	return Pair<Vector3, Vector3>(
			tr.origin + tr.basis.xform(Vector3::UP * (height * 0.5f - radius)),
			tr.origin + tr.basis.xform(Vector3::DOWN * (height * 0.5f - radius)));
}

void SpringBoneCollision3D::_validate_bone_name() {
	if (!bone_name.is_empty()) {
		set_bone_name(bone_name);
	} else if (bone != -1) {
		set_bone(bone);
	}
}

Skeleton3D *SpringBoneCollision3D::get_skeleton() const {
	SpringBoneSimulator3D *sim = node_as_spring_bone_simulator_3d(get_parent());
	if (sim) {
		return sim->get_skeleton();
	}
	return nullptr;
}

void SpringBoneCollision3D::set_bone_name(const String &p_name) {
	bone_name = p_name;
	Skeleton3D *sk = get_skeleton();
	if (sk) {
		set_bone(sk->find_bone(bone_name));
	}
}

String SpringBoneCollision3D::get_bone_name() const {
	return bone_name;
}

void SpringBoneCollision3D::set_bone(int p_bone) {
	bone = p_bone;
	Skeleton3D *sk = get_skeleton();
	if (sk && bone >= 0 && bone < sk->get_bone_count()) {
		bone_name = sk->get_bone_name(bone);
	}
	sync_pose();
}

int SpringBoneCollision3D::get_bone() const {
	return bone;
}

void SpringBoneCollision3D::set_position_offset(const Vector3 &p_offset) {
	if (position_offset == p_offset) {
		return;
	}
	position_offset = p_offset;
	sync_pose();
}

Vector3 SpringBoneCollision3D::get_position_offset() const {
	return position_offset;
}

void SpringBoneCollision3D::set_rotation_offset(const Quaternion &p_offset) {
	if (rotation_offset == p_offset) {
		return;
	}
	rotation_offset = p_offset;
	sync_pose();
}

Quaternion SpringBoneCollision3D::get_rotation_offset() const {
	return rotation_offset;
}

void SpringBoneCollision3D::sync_pose() {
	if (bone >= 0) {
		Skeleton3D *sk = get_skeleton();
		if (sk) {
			Transform3D tr = sk->get_global_transform() * sk->get_bone_global_pose(bone);
			tr.origin += tr.basis.get_rotation_quaternion().xform(position_offset);
			tr.basis *= Basis(rotation_offset);
			set_global_transform(tr);
		}
	}
}

Transform3D SpringBoneCollision3D::get_transform_from_skeleton(const Transform3D &p_center) const {
	Transform3D gtr = get_global_transform();
	Skeleton3D *sk = get_skeleton();
	if (sk) {
		Transform3D tr = sk->get_global_transform();
		gtr = tr.affine_inverse() * p_center * gtr;
	}
	return gtr;
}

void SpringBoneCollision3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
		case NOTIFICATION_PARENTED: {
			_validate_bone_name();
		} break;
	}
}

Vector3 SpringBoneCollision3D::_collide_sphere(const Vector3 &p_origin, float p_radius, bool p_inside, float p_bone_radius, float p_bone_length, const Vector3 &p_current) {
	Vector3 diff = p_current - p_origin;
	float length = diff.length();
	float r = p_inside ? p_radius - p_bone_radius : p_bone_radius + p_radius;
	float distance = p_inside ? r - length : length - r;
	if (distance > 0) {
		return p_current;
	}
	return p_origin + diff.normalized() * r;
}

Vector3 SpringBoneCollision3D::collide(const Transform3D &p_center, float p_bone_radius, float p_bone_length, const Vector3 &p_current) const {
	switch (shape_type) {
		case SHAPE_SPHERE: {
			return _collide_sphere(get_transform_from_skeleton(p_center).origin, radius, inside, p_bone_radius, p_bone_length, p_current);
		}
		case SHAPE_CAPSULE: {
			Pair<Vector3, Vector3> head_tail = get_head_and_tail(p_center);
			Vector3 head = head_tail.first;
			Vector3 tail = head_tail.second;
			Vector3 p = tail - head;
			Vector3 q = p_current - head;
			float dot = p.dot(q);
			if (dot <= 0) {
				return _collide_sphere(head, radius, inside, p_bone_radius, p_bone_length, p_current);
			}
			float pls = p.length_squared();
			if (Math::is_zero_approx(pls)) {
				return p_current;
			}
			if (pls <= dot) {
				return _collide_sphere(head + p, radius, inside, p_bone_radius, p_bone_length, p_current);
			}
			return _collide_sphere(head + p * (dot / pls), radius, inside, p_bone_radius, p_bone_length, p_current);
		}
		case SHAPE_PLANE: {
			Transform3D tr = get_transform_from_skeleton(p_center);
			Vector3 pos = tr.origin;
			Vector3 normal = tr.basis.get_rotation_quaternion().xform(Vector3::UP);
			Vector3 to_vec = p_current - pos;
			float distance = to_vec.dot(normal) - p_bone_radius;
			if (distance > 0) {
				return p_current;
			}
			return p_current + normal * -distance;
		}
	}
	return p_current;
}

PackedStringArray SpringBoneCollision3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (!node_as_spring_bone_simulator_3d(get_parent())) {
		warnings.push_back(RTR("SpringBoneCollision3D must be a child of SpringBoneSimulator3D."));
	}
	return warnings;
}


// ---------------------------------------------------------------------------
// BoneConstraint3D
// ---------------------------------------------------------------------------

void SkeletonModifier3D::_bc_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			_make_velocity_joints_dirty();
			_make_all_twist_joints_dirty();
		} break;
		default:
			break;
	}
}

void SkeletonModifier3D::_bc_set_active(bool p_active) {
	if (p_active) {
		reset();
		_make_all_twist_joints_dirty();
	}
}

void SkeletonModifier3D::_bc_skeleton_changed(Skeleton3D *p_old, Skeleton3D *p_new) {
	(void)p_old;
	(void)p_new;
	_make_velocity_joints_dirty();
	_make_all_twist_joints_dirty();
}

void SkeletonModifier3D::set_constraint_type(ConstraintType p_type) {
	if (_ensure_bone_constraint_state()->constraint_type == p_type) {
		return;
	}
	_ensure_bone_constraint_state()->constraint_type = p_type;
	reset();
	_make_velocity_joints_dirty();
	_make_all_twist_joints_dirty();
	update_configuration_warnings();
}

PackedStringArray SkeletonModifier3D::_bc_get_configuration_warnings() const {
	PackedStringArray warnings;
	if (_ensure_bone_constraint_state()->constraint_type == CONSTRAINT_AIM) {
		for (uint32_t i = 0; i < _ensure_bone_constraint_state()->settings.size(); i++) {
			if (tuple_get<10>(_ensure_bone_constraint_state()->settings[i]) && get_axis_from_bone_axis(tuple_get<9>(_ensure_bone_constraint_state()->settings[i])) == tuple_get<11>(_ensure_bone_constraint_state()->settings[i])) {
				warnings.push_back(vformat(RTR("Forward axis and primary rotation axis must not be parallel in setting %s."), itos(i)));
			}
		}
	}
	return warnings;
}

void SkeletonModifier3D::_bc_set_setting_count(int p_count) {
	ERR_FAIL_COND(p_count < 0);
	uint32_t old_size = _ensure_bone_constraint_state()->settings.size();
	_ensure_bone_constraint_state()->settings.resize(p_count);
	for (uint32_t i = old_size; i < (uint32_t)p_count; i++) {
		_ensure_bone_constraint_state()->settings[i] = make_constraint_setting();
	}
	_make_velocity_joints_dirty();
	_make_all_twist_joints_dirty();
}

int SkeletonModifier3D::_bc_get_setting_count() const {
	return (int)_ensure_bone_constraint_state()->settings.size();
}

void SkeletonModifier3D::_bc_clear_settings() {
	_ensure_bone_constraint_state()->settings.clear();
	_ensure_bone_constraint_state()->velocity_joints.clear();
	_ensure_bone_constraint_state()->velocity_bones.clear();
}

void SkeletonModifier3D::_bc_validate_bone_names() {
	Skeleton3D *sk = get_skeleton();
	if (!sk) {
		return;
	}
	if (!_ensure_bone_constraint_state()->target_bone_name.is_empty()) {
		_ensure_bone_constraint_state()->target_bone = sk->find_bone(_ensure_bone_constraint_state()->target_bone_name);
	}
	for (uint32_t i = 0; i < _ensure_bone_constraint_state()->settings.size(); i++) {
		if (!tuple_get<1>(_ensure_bone_constraint_state()->settings[i]).is_empty()) {
			tuple_get<2>(_ensure_bone_constraint_state()->settings[i]) = sk->find_bone(tuple_get<1>(_ensure_bone_constraint_state()->settings[i]));
		}
		if (!tuple_get<4>(_ensure_bone_constraint_state()->settings[i]).is_empty()) {
			tuple_get<5>(_ensure_bone_constraint_state()->settings[i]) = sk->find_bone(tuple_get<4>(_ensure_bone_constraint_state()->settings[i]));
		}
		if (!tuple_get<24>(_ensure_bone_constraint_state()->settings[i]).first.is_empty()) {
			tuple_get<24>(_ensure_bone_constraint_state()->settings[i]).second = sk->find_bone(tuple_get<24>(_ensure_bone_constraint_state()->settings[i]).first);
		}
		if (!tuple_get<25>(_ensure_bone_constraint_state()->settings[i]).first.is_empty()) {
			tuple_get<25>(_ensure_bone_constraint_state()->settings[i]).second = sk->find_bone(tuple_get<25>(_ensure_bone_constraint_state()->settings[i]).first);
		}
	}
	_make_velocity_joints_dirty();
	_make_all_twist_joints_dirty();
}

void SkeletonModifier3D::set_amount(int p_index, float p_amount) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<0>(_ensure_bone_constraint_state()->settings[p_index]) = p_amount;
}

float SkeletonModifier3D::get_amount(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0.0f);
	return tuple_get<0>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_apply_bone_name(int p_index, const String &p_name) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<1>(_ensure_bone_constraint_state()->settings[p_index]) = p_name;
	Skeleton3D *sk = get_skeleton();
	if (sk) {
		tuple_get<2>(_ensure_bone_constraint_state()->settings[p_index]) = sk->find_bone(p_name);
	}
}

String SkeletonModifier3D::get_apply_bone_name(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), String());
	return tuple_get<1>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_apply_bone(int p_index, int p_bone) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<2>(_ensure_bone_constraint_state()->settings[p_index]) = p_bone;
	Skeleton3D *sk = get_skeleton();
	if (sk && p_bone >= 0 && p_bone < sk->get_bone_count()) {
		tuple_get<1>(_ensure_bone_constraint_state()->settings[p_index]) = sk->get_bone_name(p_bone);
	}
}

int SkeletonModifier3D::get_apply_bone(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), -1);
	return tuple_get<2>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_reference_type(int p_index, ReferenceType p_type) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<3>(_ensure_bone_constraint_state()->settings[p_index]) = p_type;
}

SkeletonModifier3D::ReferenceType SkeletonModifier3D::get_reference_type(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), REFERENCE_TYPE_BONE);
	return tuple_get<3>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_reference_bone_name(int p_index, const String &p_name) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<4>(_ensure_bone_constraint_state()->settings[p_index]) = p_name;
	Skeleton3D *sk = get_skeleton();
	if (sk) {
		tuple_get<5>(_ensure_bone_constraint_state()->settings[p_index]) = sk->find_bone(p_name);
	}
}

String SkeletonModifier3D::get_reference_bone_name(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), String());
	return tuple_get<4>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_reference_bone(int p_index, int p_bone) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<5>(_ensure_bone_constraint_state()->settings[p_index]) = p_bone;
	Skeleton3D *sk = get_skeleton();
	if (sk && p_bone >= 0 && p_bone < sk->get_bone_count()) {
		tuple_get<4>(_ensure_bone_constraint_state()->settings[p_index]) = sk->get_bone_name(p_bone);
	}
}

int SkeletonModifier3D::get_reference_bone(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), -1);
	return tuple_get<5>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_reference_node(int p_index, const NodePath &p_node) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<6>(_ensure_bone_constraint_state()->settings[p_index]) = p_node;
}

NodePath SkeletonModifier3D::get_reference_node(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), NodePath());
	return tuple_get<6>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_relative(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<7>(_ensure_bone_constraint_state()->settings[p_index]) = p_enabled;
}

bool SkeletonModifier3D::is_relative(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return _cs_is_relative_effective(_ensure_bone_constraint_state()->settings[p_index], _ensure_bone_constraint_state()->constraint_type);
}

void SkeletonModifier3D::set_additive(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<8>(_ensure_bone_constraint_state()->settings[p_index]) = p_enabled;
}

bool SkeletonModifier3D::is_additive(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return tuple_get<8>(_ensure_bone_constraint_state()->settings[p_index]);
}

// Aim properties.

void SkeletonModifier3D::set_forward_axis(int p_index, BoneAxis p_axis) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<9>(_ensure_bone_constraint_state()->settings[p_index]) = p_axis;
	update_configuration_warnings();
}

SkeletonModifier3D::BoneAxis SkeletonModifier3D::get_forward_axis(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), BONE_AXIS_PLUS_Y);
	return tuple_get<9>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_use_euler(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<10>(_ensure_bone_constraint_state()->settings[p_index]) = p_enabled;
	update_configuration_warnings();
}

bool SkeletonModifier3D::is_using_euler(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return tuple_get<10>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_primary_rotation_axis(int p_index, Vector3::Axis p_axis) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<11>(_ensure_bone_constraint_state()->settings[p_index]) = p_axis;
	update_configuration_warnings();
}

Vector3::Axis SkeletonModifier3D::get_primary_rotation_axis(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), Vector3::AXIS_X);
	return tuple_get<11>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_use_secondary_rotation(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<12>(_ensure_bone_constraint_state()->settings[p_index]) = p_enabled;
}

bool SkeletonModifier3D::is_using_secondary_rotation(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return tuple_get<12>(_ensure_bone_constraint_state()->settings[p_index]);
}

// Convert Transform properties.

void SkeletonModifier3D::set_apply_transform_mode(int p_index, TransformMode p_transform_mode) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<13>(_ensure_bone_constraint_state()->settings[p_index]) = p_transform_mode;
}

SkeletonModifier3D::TransformMode SkeletonModifier3D::get_apply_transform_mode(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), TRANSFORM_MODE_POSITION);
	return tuple_get<13>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_apply_axis(int p_index, Vector3::Axis p_axis) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<14>(_ensure_bone_constraint_state()->settings[p_index]) = p_axis;
}

Vector3::Axis SkeletonModifier3D::get_apply_axis(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), Vector3::AXIS_X);
	return tuple_get<14>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_apply_range_min(int p_index, float p_range_min) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<15>(_ensure_bone_constraint_state()->settings[p_index]) = p_range_min;
}

float SkeletonModifier3D::get_apply_range_min(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0.0f);
	return tuple_get<15>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_apply_range_max(int p_index, float p_range_max) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<16>(_ensure_bone_constraint_state()->settings[p_index]) = p_range_max;
}

float SkeletonModifier3D::get_apply_range_max(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0.0f);
	return tuple_get<16>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_reference_transform_mode(int p_index, TransformMode p_transform_mode) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<17>(_ensure_bone_constraint_state()->settings[p_index]) = p_transform_mode;
}

SkeletonModifier3D::TransformMode SkeletonModifier3D::get_reference_transform_mode(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), TRANSFORM_MODE_POSITION);
	return tuple_get<17>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_reference_axis(int p_index, Vector3::Axis p_axis) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<18>(_ensure_bone_constraint_state()->settings[p_index]) = p_axis;
}

Vector3::Axis SkeletonModifier3D::get_reference_axis(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), Vector3::AXIS_X);
	return tuple_get<18>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_reference_range_min(int p_index, float p_range_min) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<19>(_ensure_bone_constraint_state()->settings[p_index]) = p_range_min;
}

float SkeletonModifier3D::get_reference_range_min(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0.0f);
	return tuple_get<19>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_reference_range_max(int p_index, float p_range_max) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<20>(_ensure_bone_constraint_state()->settings[p_index]) = p_range_max;
}

float SkeletonModifier3D::get_reference_range_max(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0.0f);
	return tuple_get<20>(_ensure_bone_constraint_state()->settings[p_index]);
}

// Copy Transform properties.

void SkeletonModifier3D::set_copy_flags(int p_index, uint32_t p_copy_flags) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]) = p_copy_flags;
}

uint32_t SkeletonModifier3D::get_copy_flags(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0);
	return tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_copy_position(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	if (p_enabled) {
		tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]) |= TRANSFORM_FLAG_POSITION;
	} else {
		tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]) &= ~TRANSFORM_FLAG_POSITION;
	}
}

bool SkeletonModifier3D::is_position_copying(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return (tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]) & TRANSFORM_FLAG_POSITION) != 0;
}

void SkeletonModifier3D::set_copy_rotation(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	if (p_enabled) {
		tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]) |= TRANSFORM_FLAG_ROTATION;
	} else {
		tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]) &= ~TRANSFORM_FLAG_ROTATION;
	}
}

bool SkeletonModifier3D::is_rotation_copying(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return (tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]) & TRANSFORM_FLAG_ROTATION) != 0;
}

void SkeletonModifier3D::set_copy_scale(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	if (p_enabled) {
		tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]) |= TRANSFORM_FLAG_SCALE;
	} else {
		tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]) &= ~TRANSFORM_FLAG_SCALE;
	}
}

bool SkeletonModifier3D::is_scale_copying(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return (tuple_get<21>(_ensure_bone_constraint_state()->settings[p_index]) & TRANSFORM_FLAG_SCALE) != 0;
}

void SkeletonModifier3D::set_axis_flags(int p_index, uint32_t p_axis_flags) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]) = p_axis_flags;
}

uint32_t SkeletonModifier3D::get_axis_flags(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0);
	return tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_axis_x_enabled(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	if (p_enabled) {
		tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]) |= AXIS_FLAG_X;
	} else {
		tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]) &= ~AXIS_FLAG_X;
	}
}

bool SkeletonModifier3D::is_axis_x_enabled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return (tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]) & AXIS_FLAG_X) != 0;
}

void SkeletonModifier3D::set_axis_y_enabled(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	if (p_enabled) {
		tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]) |= AXIS_FLAG_Y;
	} else {
		tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]) &= ~AXIS_FLAG_Y;
	}
}

bool SkeletonModifier3D::is_axis_y_enabled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return (tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]) & AXIS_FLAG_Y) != 0;
}

void SkeletonModifier3D::set_axis_z_enabled(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	if (p_enabled) {
		tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]) |= AXIS_FLAG_Z;
	} else {
		tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]) &= ~AXIS_FLAG_Z;
	}
}

bool SkeletonModifier3D::is_axis_z_enabled(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return (tuple_get<22>(_ensure_bone_constraint_state()->settings[p_index]) & AXIS_FLAG_Z) != 0;
}

void SkeletonModifier3D::set_invert_flags(int p_index, uint32_t p_axis_flags) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]) = p_axis_flags;
}

uint32_t SkeletonModifier3D::get_invert_flags(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0);
	return tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_axis_x_inverted(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	if (p_enabled) {
		tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]) |= AXIS_FLAG_X;
	} else {
		tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]) &= ~AXIS_FLAG_X;
	}
}

bool SkeletonModifier3D::is_axis_x_inverted(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return (tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]) & AXIS_FLAG_X) != 0;
}

void SkeletonModifier3D::set_axis_y_inverted(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	if (p_enabled) {
		tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]) |= AXIS_FLAG_Y;
	} else {
		tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]) &= ~AXIS_FLAG_Y;
	}
}

bool SkeletonModifier3D::is_axis_y_inverted(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return (tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]) & AXIS_FLAG_Y) != 0;
}

void SkeletonModifier3D::set_axis_z_inverted(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	if (p_enabled) {
		tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]) |= AXIS_FLAG_Z;
	} else {
		tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]) &= ~AXIS_FLAG_Z;
	}
}

bool SkeletonModifier3D::is_axis_z_inverted(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return (tuple_get<23>(_ensure_bone_constraint_state()->settings[p_index]) & AXIS_FLAG_Z) != 0;
}

// BoneTarget properties.
void SkeletonModifier3D::set_bone_name(const String &p_bone_name) {
	_ensure_bone_constraint_state()->target_bone_name = p_bone_name;
	Skeleton3D *sk = get_skeleton();
	if (sk) {
		_ensure_bone_constraint_state()->target_bone = sk->find_bone(_ensure_bone_constraint_state()->target_bone_name);
	}
}

String SkeletonModifier3D::_bc_get_bone_name() const {
	return _ensure_bone_constraint_state()->target_bone_name;
}

void SkeletonModifier3D::set_bone(int p_bone) {
	_ensure_bone_constraint_state()->target_bone = p_bone;
	Skeleton3D *sk = get_skeleton();
	if (sk && p_bone >= 0 && p_bone < sk->get_bone_count()) {
		_ensure_bone_constraint_state()->target_bone_name = sk->get_bone_name(p_bone);
	}
}

int SkeletonModifier3D::_bc_get_bone() const {
	return _ensure_bone_constraint_state()->target_bone;
}

// Chain root/end properties (LimitAngularVelocity & TwistDisperser).
void SkeletonModifier3D::_bc_set_root_bone_name(int p_index, const String &p_bone_name) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<24>(_ensure_bone_constraint_state()->settings[p_index]).first = p_bone_name;
	Skeleton3D *sk = get_skeleton();
	if (sk) {
		tuple_get<24>(_ensure_bone_constraint_state()->settings[p_index]).second = sk->find_bone(p_bone_name);
	}
	_make_velocity_joints_dirty();
	_make_twist_joints_dirty(p_index);
}

String SkeletonModifier3D::_bc_get_root_bone_name(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), String());
	return tuple_get<24>(_ensure_bone_constraint_state()->settings[p_index]).first;
}

void SkeletonModifier3D::_bc_set_root_bone(int p_index, int p_bone) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<24>(_ensure_bone_constraint_state()->settings[p_index]).second = p_bone;
	Skeleton3D *sk = get_skeleton();
	if (sk && p_bone >= 0 && p_bone < sk->get_bone_count()) {
		tuple_get<24>(_ensure_bone_constraint_state()->settings[p_index]).first = sk->get_bone_name(p_bone);
	}
	_make_velocity_joints_dirty();
	_make_twist_joints_dirty(p_index);
}

int SkeletonModifier3D::_bc_get_root_bone(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), -1);
	return tuple_get<24>(_ensure_bone_constraint_state()->settings[p_index]).second;
}

void SkeletonModifier3D::_bc_set_end_bone_name(int p_index, const String &p_bone_name) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<25>(_ensure_bone_constraint_state()->settings[p_index]).first = p_bone_name;
	Skeleton3D *sk = get_skeleton();
	if (sk) {
		tuple_get<25>(_ensure_bone_constraint_state()->settings[p_index]).second = sk->find_bone(p_bone_name);
	}
	_make_velocity_joints_dirty();
	_make_twist_joints_dirty(p_index);
}

String SkeletonModifier3D::_bc_get_end_bone_name(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), String());
	return tuple_get<25>(_ensure_bone_constraint_state()->settings[p_index]).first;
}

void SkeletonModifier3D::_bc_set_end_bone(int p_index, int p_bone) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<25>(_ensure_bone_constraint_state()->settings[p_index]).second = p_bone;
	Skeleton3D *sk = get_skeleton();
	if (sk && p_bone >= 0 && p_bone < sk->get_bone_count()) {
		tuple_get<25>(_ensure_bone_constraint_state()->settings[p_index]).first = sk->get_bone_name(p_bone);
	}
	_make_velocity_joints_dirty();
	_make_twist_joints_dirty(p_index);
}

int SkeletonModifier3D::_bc_get_end_bone(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), -1);
	return tuple_get<25>(_ensure_bone_constraint_state()->settings[p_index]).second;
}

// LimitAngularVelocity properties & helpers.
void SkeletonModifier3D::set_chain_count(int p_count) {
	set_setting_count(p_count);
}

int SkeletonModifier3D::get_chain_count() const {
	return get_setting_count();
}

void SkeletonModifier3D::clear_chains() {
	set_chain_count(0);
}

String SkeletonModifier3D::get_joint_bone_name(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->velocity_joints.size(), String());
	return _ensure_bone_constraint_state()->velocity_joints[p_index].first;
}

int SkeletonModifier3D::get_joint_bone(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->velocity_joints.size(), -1);
	return _ensure_bone_constraint_state()->velocity_joints[p_index].second;
}

int SkeletonModifier3D::get_velocity_joint_count() const {
	return (int)_ensure_bone_constraint_state()->velocity_joints.size();
}

void SkeletonModifier3D::set_max_angular_velocity(double p_angular_velocity) {
	_ensure_bone_constraint_state()->max_angular_velocity = p_angular_velocity;
}

double SkeletonModifier3D::get_max_angular_velocity() const {
	return _ensure_bone_constraint_state()->max_angular_velocity;
}

void SkeletonModifier3D::set_exclude(bool p_exclude) {
	_ensure_bone_constraint_state()->exclude = p_exclude;
	reset();
}

bool SkeletonModifier3D::is_exclude() const {
	return _ensure_bone_constraint_state()->exclude;
}

void SkeletonModifier3D::reset() {
	_ensure_bone_constraint_state()->velocity_init_needed = true;
}

void SkeletonModifier3D::_make_velocity_joints_dirty() {
	_ensure_bone_constraint_state()->velocity_joints_dirty = true;
	_ensure_bone_constraint_state()->velocity_init_needed = true;
}

bool SkeletonModifier3D::_is_velocity_joint_contained(int p_bone) const {
	for (const BoneJoint &joint : _ensure_bone_constraint_state()->velocity_joints) {
		if (joint.second == p_bone) {
			return true;
		}
	}
	return false;
}

void SkeletonModifier3D::_update_velocity_joints() {
	_ensure_bone_constraint_state()->velocity_joints.clear();
	Skeleton3D *sk = get_skeleton();
	if (!sk) {
		_ensure_bone_constraint_state()->velocity_joints_dirty = false;
		return;
	}

	for (uint32_t i = 0; i < _ensure_bone_constraint_state()->settings.size(); i++) {
		int root = tuple_get<24>(_ensure_bone_constraint_state()->settings[i]).second;
		int end = tuple_get<25>(_ensure_bone_constraint_state()->settings[i]).second;
		if (root < 0 || end < 0 || root >= sk->get_bone_count() || end >= sk->get_bone_count()) {
			continue;
		}
		if (root != end && !sk->is_bone_parent_of(end, root)) {
			continue;
		}
		Vector<int> chain_bones;
		int cur = end;
		while (cur != -1) {
			chain_bones.push_back(cur);
			if (cur == root) {
				break;
			}
			cur = sk->get_bone_parent(cur);
		}
		for (int j = chain_bones.size() - 1; j >= 0; j--) {
			int b = chain_bones[j];
			if (!_is_velocity_joint_contained(b)) {
				BoneJoint bj;
				bj.second = b;
				bj.first = sk->get_bone_name(b);
				_ensure_bone_constraint_state()->velocity_joints.push_back(bj);
			}
		}
	}

	_ensure_bone_constraint_state()->velocity_bones.clear();
	if (_ensure_bone_constraint_state()->exclude) {
		for (int b = 0; b < sk->get_bone_count(); b++) {
			if (!_is_velocity_joint_contained(b)) {
				_ensure_bone_constraint_state()->velocity_bones.push_back(BoneRot(b, Quaternion()));
			}
		}
	} else {
		for (const BoneJoint &joint : _ensure_bone_constraint_state()->velocity_joints) {
			_ensure_bone_constraint_state()->velocity_bones.push_back(BoneRot(joint.second, Quaternion()));
		}
	}

	_ensure_bone_constraint_state()->velocity_joints_dirty = false;
	_ensure_bone_constraint_state()->velocity_init_needed = true;
}

// TwistDisperser properties & helpers.
void SkeletonModifier3D::_bc_set_mutable_bone_axes(bool p_enabled) {
	_ensure_bone_constraint_state()->mutable_bone_axes = p_enabled;
	_make_all_twist_joints_dirty();
}

bool SkeletonModifier3D::_bc_are_bone_axes_mutable() const {
	return _ensure_bone_constraint_state()->mutable_bone_axes;
}

void SkeletonModifier3D::_bc_set_extend_end_bone(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<31>(_ensure_bone_constraint_state()->settings[p_index]) = p_enabled;
	_make_twist_joints_dirty(p_index);
}

bool SkeletonModifier3D::_bc_is_end_bone_extended(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), false);
	return tuple_get<31>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::_bc_set_end_bone_direction(int p_index, BoneDirection p_bone_direction) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<32>(_ensure_bone_constraint_state()->settings[p_index]) = p_bone_direction;
	_make_twist_joints_dirty(p_index);
}

SkeletonModifier3D::BoneDirection SkeletonModifier3D::_bc_get_end_bone_direction(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), BONE_DIRECTION_FROM_PARENT);
	return tuple_get<32>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_twist_from_rest(int p_index, bool p_enabled) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<28>(_ensure_bone_constraint_state()->settings[p_index]) = p_enabled;
}

bool SkeletonModifier3D::is_twist_from_rest(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), true);
	return tuple_get<28>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_twist_from(int p_index, const Quaternion &p_from) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<29>(_ensure_bone_constraint_state()->settings[p_index]) = p_from;
}

Quaternion SkeletonModifier3D::get_twist_from(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), Quaternion());
	return tuple_get<29>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_disperse_mode(int p_index, DisperseMode p_disperse_mode) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<27>(_ensure_bone_constraint_state()->settings[p_index]) = p_disperse_mode;
	_make_twist_joints_dirty(p_index);
}

SkeletonModifier3D::DisperseMode SkeletonModifier3D::get_disperse_mode(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), DISPERSE_MODE_EVEN);
	return tuple_get<27>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_weight_position(int p_index, float p_position) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<33>(_ensure_bone_constraint_state()->settings[p_index]) = p_position;
	_make_twist_joints_dirty(p_index);
}

float SkeletonModifier3D::get_weight_position(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0.0f);
	return tuple_get<33>(_ensure_bone_constraint_state()->settings[p_index]);
}

void SkeletonModifier3D::set_damping_curve(int p_index, const Ref<Curve> &p_damping_curve) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	tuple_get<34>(_ensure_bone_constraint_state()->settings[p_index]) = p_damping_curve;
	_update_twist_curve(p_index);
}

Ref<Curve> SkeletonModifier3D::get_damping_curve(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), Ref<Curve>());
	return tuple_get<34>(_ensure_bone_constraint_state()->settings[p_index]);
}

String SkeletonModifier3D::_bc_get_joint_bone_name(int p_index, int p_joint) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), String());
	const LocalVector<DisperseJointSetting> &joints = tuple_get<30>(_ensure_bone_constraint_state()->settings[p_index]);
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), String());
	return joints[p_joint].first.first;
}

int SkeletonModifier3D::_bc_get_joint_bone(int p_index, int p_joint) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), -1);
	const LocalVector<DisperseJointSetting> &joints = tuple_get<30>(_ensure_bone_constraint_state()->settings[p_index]);
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), -1);
	return joints[p_joint].first.second;
}

void SkeletonModifier3D::set_joint_twist_amount(int p_index, int p_joint, float p_amount) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	LocalVector<DisperseJointSetting> &joints = tuple_get<30>(_ensure_bone_constraint_state()->settings[p_index]);
	ERR_FAIL_INDEX(p_joint, (int)joints.size());
	joints[p_joint].second.first.first = p_amount;
}

float SkeletonModifier3D::get_joint_twist_amount(int p_index, int p_joint) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0.0f);
	const LocalVector<DisperseJointSetting> &joints = tuple_get<30>(_ensure_bone_constraint_state()->settings[p_index]);
	ERR_FAIL_INDEX_V(p_joint, (int)joints.size(), 0.0f);
	return (float)joints[p_joint].second.first.first;
}

void SkeletonModifier3D::_bc_set_joint_count(int p_index, int p_count) {
	ERR_FAIL_INDEX(p_index, (int)_ensure_bone_constraint_state()->settings.size());
	ERR_FAIL_COND(p_count < 0);
	uint32_t old_size = tuple_get<30>(_ensure_bone_constraint_state()->settings[p_index]).size();
	tuple_get<30>(_ensure_bone_constraint_state()->settings[p_index]).resize(p_count);
	for (uint32_t i = old_size; i < (uint32_t)p_count; i++) {
		tuple_get<30>(_ensure_bone_constraint_state()->settings[p_index])[i].first.second = -1;
		tuple_get<30>(_ensure_bone_constraint_state()->settings[p_index])[i].second.first = {1.0, 1.0};
	}
}

int SkeletonModifier3D::_bc_get_joint_count(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, (int)_ensure_bone_constraint_state()->settings.size(), 0);
	return (int)tuple_get<30>(_ensure_bone_constraint_state()->settings[p_index]).size();
}

void SkeletonModifier3D::_make_all_twist_joints_dirty() {
	for (uint32_t i = 0; i < _ensure_bone_constraint_state()->settings.size(); i++) {
		_make_twist_joints_dirty((int)i);
	}
}

void SkeletonModifier3D::_make_twist_joints_dirty(int p_index) {
	if (p_index >= 0 && p_index < (int)_ensure_bone_constraint_state()->settings.size()) {
		tuple_get<26>(_ensure_bone_constraint_state()->settings[p_index]) = true;
	}
}

void SkeletonModifier3D::_update_twist_curve(int p_index) {
	Ref<Curve> curve = tuple_get<34>(_ensure_bone_constraint_state()->settings[p_index]);
	if (curve.is_null()) {
		return;
	}
	LocalVector<DisperseJointSetting> &joints = tuple_get<30>(_ensure_bone_constraint_state()->settings[p_index]);
	float unit = (int)joints.size() > 1 ? (1.0f / float((int)joints.size() - 1)) : 0.0f;
	for (uint32_t i = 0; i < joints.size(); i++) {
		joints[i].second.first.first = curve->sample(i * unit);
	}
}

void SkeletonModifier3D::_update_twist_joints(int p_index) {
	ConstraintSetting &s = _ensure_bone_constraint_state()->settings[p_index];
	tuple_get<26>(s) = false;

	Skeleton3D *sk = get_skeleton();
	if (!sk) {
		return;
	}

	int root = tuple_get<24>(s).second;
	int end = tuple_get<25>(s).second;
	if (root < 0 || end < 0 || root >= sk->get_bone_count() || end >= sk->get_bone_count()) {
		tuple_get<30>(s).clear();
		return;
	}
	if (root != end && !sk->is_bone_parent_of(end, root)) {
		tuple_get<30>(s).clear();
		return;
	}

	Vector<int> chain_bones;
	int cur = end;
	while (cur != -1) {
		chain_bones.push_back(cur);
		if (cur == root) {
			break;
		}
		cur = sk->get_bone_parent(cur);
	}

	// If not extending end bone, the end bone itself is the reference bone and not twisted as an intermediate joint.
	int ref_bone = end;
	if (tuple_get<31>(s)) {
		Vector<int> children = sk->get_bone_children(end);
		if (children.size() == 1) {
			ref_bone = children[0];
		}
	} else if (chain_bones.size() > 1) {
		chain_bones.remove_at(0);
	}

	tuple_get<5>(s) = ref_bone;
	tuple_get<4>(s) = (ref_bone >= 0 && ref_bone < sk->get_bone_count()) ? sk->get_bone_name(ref_bone) : String();

	LocalVector<DisperseJointSetting> old_joints = std::move(tuple_get<30>(s));
	tuple_get<30>(s).resize(chain_bones.size());

	for (int i = 0; i < chain_bones.size(); i++) {
		int b = chain_bones[chain_bones.size() - 1 - i];
		tuple_get<30>(s)[i].first.second = b;
		tuple_get<30>(s)[i].first.first = sk->get_bone_name(b);
		if ((uint32_t)i < old_joints.size()) {
			tuple_get<30>(s)[i].second.first.first = old_joints[i].second.first.first;
		} else {
			tuple_get<30>(s)[i].second.first.first = float(i + 1) / float(chain_bones.size());
		}
	}

	const uint32_t j_count = tuple_get<30>(s).size();
	if (j_count == 0) {
		return;
	}

	if (tuple_get<27>(s) == DISPERSE_MODE_EVEN) {
		for (uint32_t i = 0; i < j_count; i++) {
			tuple_get<30>(s)[i].second.first.second = double(i + 1) / double(j_count + (tuple_get<31>(s) ? 0 : 1));
		}
	} else if (tuple_get<27>(s) == DISPERSE_MODE_WEIGHTED) {
		double total_len = 0.0;
		LocalVector<double> accum;
		accum.resize(j_count);
		for (uint32_t i = 0; i < j_count; i++) {
			double seg = (i + 1 < j_count) ? (double)sk->get_bone_rest(tuple_get<30>(s)[i + 1].first.second).origin.length() : (double)sk->get_bone_rest(ref_bone).origin.length();
			accum[i] = total_len + seg * tuple_get<33>(s);
			total_len += seg;
		}
		for (uint32_t i = 0; i < j_count; i++) {
			tuple_get<30>(s)[i].second.first.second = total_len > CMP_EPSILON ? CLAMP(accum[i] / total_len, 0.0, 1.0) : double(i + 1) / double(j_count);
		}
	} else {
		_update_twist_curve(p_index);
		for (uint32_t i = 0; i < j_count; i++) {
			tuple_get<30>(s)[i].second.first.second = tuple_get<30>(s)[i].second.first.first;
		}
	}
}

// Processing.
void SkeletonModifier3D::_bc_process_modification(double p_delta) {
	Skeleton3D *sk = get_skeleton();
	if (!sk) {
		return;
	}

	if (_ensure_bone_constraint_state()->constraint_type == CONSTRAINT_BONE_TARGET) {
		_process_bone_target(sk);
		return;
	}
	if (_ensure_bone_constraint_state()->constraint_type == CONSTRAINT_LIMIT_ANGULAR_VELOCITY) {
		_process_limit_angular_velocity(sk, p_delta);
		return;
	}
	if (_ensure_bone_constraint_state()->constraint_type == CONSTRAINT_TWIST_DISPERSER) {
		_process_twist_disperser(sk);
		return;
	}

	Transform3D skel_inv = sk->get_global_transform_interpolated().affine_inverse();

	for (uint32_t i = 0; i < _ensure_bone_constraint_state()->settings.size(); i++) {
		const ConstraintSetting &s = _ensure_bone_constraint_state()->settings[i];
		if (tuple_get<2>(s) < 0 || tuple_get<2>(s) >= sk->get_bone_count() || Math::is_zero_approx(tuple_get<0>(s))) {
			continue;
		}

		if (tuple_get<3>(s) == REFERENCE_TYPE_BONE) {
			if (tuple_get<5>(s) < 0 || tuple_get<5>(s) >= sk->get_bone_count()) {
				continue;
			}
			if (_ensure_bone_constraint_state()->constraint_type == CONSTRAINT_AIM) {
				if (tuple_get<2>(s) == tuple_get<5>(s)) {
					continue;
				}
				Vector3 ref_origin = sk->get_bone_global_pose(tuple_get<5>(s)).origin;
				_process_aim(i, sk, tuple_get<2>(s), ref_origin, tuple_get<0>(s));
			} else {
				Transform3D dest = sk->get_bone_pose(tuple_get<5>(s));
				if (_cs_is_relative_effective(s, _ensure_bone_constraint_state()->constraint_type)) {
					Vector3 scl_rel = dest.basis.get_scale() / sk->get_bone_rest(tuple_get<5>(s)).basis.get_scale();
					dest.basis = sk->get_bone_rest(tuple_get<5>(s)).basis.get_rotation_quaternion().inverse() * dest.basis.get_rotation_quaternion();
					dest.basis.scale_local(scl_rel);
					dest.origin = dest.origin - sk->get_bone_rest(tuple_get<5>(s)).origin;
				}
				if (_ensure_bone_constraint_state()->constraint_type == CONSTRAINT_CONVERT_TRANSFORM) {
					_process_convert(i, sk, tuple_get<2>(s), dest, tuple_get<0>(s));
				} else {
					_process_copy(i, sk, tuple_get<2>(s), dest, tuple_get<0>(s));
				}
			}
		} else {
			Node3D *ref_node = node_as_node_3d(get_node_or_null(tuple_get<6>(s)));
			if (!ref_node) {
				continue;
			}
			Transform3D ref_local = skel_inv * ref_node->get_global_transform_interpolated();
			if (_ensure_bone_constraint_state()->constraint_type == CONSTRAINT_AIM) {
				_process_aim(i, sk, tuple_get<2>(s), ref_local.origin, tuple_get<0>(s));
			} else if (_ensure_bone_constraint_state()->constraint_type == CONSTRAINT_CONVERT_TRANSFORM) {
				_process_convert(i, sk, tuple_get<2>(s), ref_local, tuple_get<0>(s));
			} else {
				_process_copy(i, sk, tuple_get<2>(s), ref_local, tuple_get<0>(s));
			}
		}
	}
}

void SkeletonModifier3D::_process_bone_target(Skeleton3D *p_skeleton) {
	if (_ensure_bone_constraint_state()->target_bone < 0 || _ensure_bone_constraint_state()->target_bone >= p_skeleton->get_bone_count()) {
		return;
	}
	set_global_transform(p_skeleton->get_global_transform_interpolated() * p_skeleton->get_bone_global_pose(_ensure_bone_constraint_state()->target_bone));
}

void SkeletonModifier3D::_process_limit_angular_velocity(Skeleton3D *p_skeleton, double p_delta) {
	if (_ensure_bone_constraint_state()->velocity_joints_dirty) {
		_update_velocity_joints();
	}
	if (_ensure_bone_constraint_state()->velocity_bones.is_empty()) {
		return;
	}
	if (_ensure_bone_constraint_state()->velocity_init_needed || p_delta <= 0.0) {
		for (uint32_t i = 0; i < _ensure_bone_constraint_state()->velocity_bones.size(); i++) {
			int b = _ensure_bone_constraint_state()->velocity_bones[i].first;
			if (b >= 0 && b < p_skeleton->get_bone_count()) {
				_ensure_bone_constraint_state()->velocity_bones[i].second = p_skeleton->get_bone_pose_rotation(b);
			}
		}
		_ensure_bone_constraint_state()->velocity_init_needed = false;
		return;
	}

	double limit_angle = _ensure_bone_constraint_state()->max_angular_velocity * p_delta;
	for (uint32_t i = 0; i < _ensure_bone_constraint_state()->velocity_bones.size(); i++) {
		int b = _ensure_bone_constraint_state()->velocity_bones[i].first;
		if (b < 0 || b >= p_skeleton->get_bone_count()) {
			continue;
		}
		Quaternion prev_rot = _ensure_bone_constraint_state()->velocity_bones[i].second;
		Quaternion curr_rot = p_skeleton->get_bone_pose_rotation(b);
		double angle_diff = prev_rot.angle_to(curr_rot);
		if (angle_diff > limit_angle && angle_diff > CMP_EPSILON) {
			curr_rot = prev_rot.slerp(curr_rot, real_t(limit_angle / angle_diff));
			p_skeleton->set_bone_pose_rotation(b, curr_rot);
		}
		_ensure_bone_constraint_state()->velocity_bones[i].second = curr_rot;
	}
}

static Vector3 _bone_constraint_get_bone_axis(Skeleton3D *p_skeleton, int p_end_bone, SkeletonModifier3D::BoneDirection p_direction, bool p_mutable_bone_axes) {
	if (!p_skeleton || !p_skeleton->is_inside_tree()) {
		return Vector3();
	}
	Vector3 axis;
	if (p_direction == SkeletonModifier3D::BONE_DIRECTION_FROM_PARENT) {
		axis = p_skeleton->get_bone_rest(p_end_bone).basis.xform_inv(p_mutable_bone_axes ? p_skeleton->get_bone_pose(p_end_bone).origin : p_skeleton->get_bone_rest(p_end_bone).origin);
		axis.normalize();
	} else {
		axis = SkeletonModifier3D::get_vector_from_bone_axis(static_cast<SkeletonModifier3D::BoneAxis>((int)p_direction));
	}
	return axis;
}

void SkeletonModifier3D::_process_twist_disperser(Skeleton3D *p_skeleton) {
	for (uint32_t i = 0; i < _ensure_bone_constraint_state()->settings.size(); i++) {
		if (tuple_get<26>(_ensure_bone_constraint_state()->settings[i])) {
			_update_twist_joints((int)i);
		}
		ConstraintSetting &s = _ensure_bone_constraint_state()->settings[i];
		if (tuple_get<30>(s).is_empty() || tuple_get<5>(s) < 0 || tuple_get<5>(s) >= p_skeleton->get_bone_count()) {
			continue;
		}

		Vector3 ref_axis = _bone_constraint_get_bone_axis(p_skeleton, tuple_get<25>(s).second, tuple_get<32>(s), _ensure_bone_constraint_state()->mutable_bone_axes);
		if (ref_axis.is_zero_approx()) {
			continue;
		}
		ref_axis.normalize();

		Quaternion base_rot = tuple_get<28>(s) ? p_skeleton->get_bone_rest(tuple_get<5>(s)).basis.get_rotation_quaternion() : tuple_get<29>(s);
		Quaternion ref_delta = base_rot.inverse() * p_skeleton->get_bone_pose_rotation(tuple_get<5>(s));
		double total_twist = get_roll_angle(ref_delta, ref_axis);

		for (uint32_t j = 0; j < tuple_get<30>(s).size(); j++) {
			int b = tuple_get<30>(s)[j].first.second;
			if (b < 0 || b >= p_skeleton->get_bone_count()) {
				continue;
			}
			int next_b = (j + 1 < tuple_get<30>(s).size()) ? tuple_get<30>(s)[j + 1].first.second : tuple_get<5>(s);
			Vector3 joint_axis = (next_b != b) ? (_ensure_bone_constraint_state()->mutable_bone_axes ? p_skeleton->get_bone_pose_position(next_b) : p_skeleton->get_bone_rest(next_b).origin) : ref_axis;
			if (joint_axis.is_zero_approx()) {
				joint_axis = ref_axis;
			} else {
				joint_axis.normalize();
			}
			tuple_get<30>(s)[j].second.second = joint_axis;

			double prev_amount = j > 0 ? tuple_get<30>(s)[j - 1].second.first.second : 0.0;
			double delta_twist = total_twist * ((tuple_get<27>(s) == DISPERSE_MODE_CUSTOM ? tuple_get<30>(s)[j].second.first.first : tuple_get<30>(s)[j].second.first.second) - prev_amount);
			Quaternion swing = get_swing(p_skeleton->get_bone_pose_rotation(b), joint_axis);
			Quaternion twist_rot(joint_axis, real_t(delta_twist));
			p_skeleton->set_bone_pose_rotation(b, swing * twist_rot);
		}

		if (!tuple_get<31>(s) && tuple_get<5>(s) == tuple_get<25>(s).second) {
			double last_amount = tuple_get<27>(s) == DISPERSE_MODE_CUSTOM ? tuple_get<30>(s)[tuple_get<30>(s).size() - 1].second.first.first : tuple_get<30>(s)[tuple_get<30>(s).size() - 1].second.first.second;
			double remaining_twist = total_twist * (1.0 - last_amount);
			Quaternion end_swing = get_swing(p_skeleton->get_bone_pose_rotation(tuple_get<25>(s).second), ref_axis);
			p_skeleton->set_bone_pose_rotation(tuple_get<25>(s).second, end_swing * Quaternion(ref_axis, real_t(remaining_twist)));
		}
	}
}

void SkeletonModifier3D::_process_aim(int p_index, Skeleton3D *p_skeleton, int p_apply_bone, const Vector3 &p_target, float p_amount) {
	const ConstraintSetting &setting = _ensure_bone_constraint_state()->settings[p_index];

	Transform3D src_bone_rest = tuple_get<7>(setting) ? p_skeleton->get_bone_pose(p_apply_bone) : p_skeleton->get_bone_rest(p_apply_bone);
	Transform3D bone_rest_space;
	int parent_bone = p_skeleton->get_bone_parent(p_apply_bone);
	if (parent_bone < 0) {
		bone_rest_space.translate_local(src_bone_rest.origin);
	} else {
		bone_rest_space = p_skeleton->get_bone_global_pose(parent_bone);
		bone_rest_space.translate_local(src_bone_rest.origin);
	}
	Vector3 forward_vector = bone_rest_space.basis.get_rotation_quaternion().xform_inv(p_target - bone_rest_space.origin);
	if (forward_vector.is_zero_approx()) {
		return;
	}
	forward_vector.normalize();

	Quaternion destination;
	if (tuple_get<10>(setting)) {
		Vector3 current_vector = SkeletonModifier3D::get_basis_vector_from_bone_axis(src_bone_rest.basis, tuple_get<9>(setting)).normalized();
		Vector2 src_vec2 = SkeletonModifier3D::get_projection_vector(src_bone_rest.basis.xform_inv(forward_vector), tuple_get<11>(setting)).normalized();
		Vector2 dst_vec2 = SkeletonModifier3D::get_projection_vector(src_bone_rest.basis.xform_inv(current_vector), tuple_get<11>(setting)).normalized();
		real_t calculated_angle = src_vec2.angle_to(dst_vec2);
		Transform3D primary_result = src_bone_rest.rotated_local(get_vector_from_axis(tuple_get<11>(setting)), calculated_angle);
		Transform3D current_result = primary_result;
		if (tuple_get<12>(setting)) {
			Vector3::Axis secondary_rotation_axis = SkeletonModifier3D::get_secondary_rotation_axis(tuple_get<9>(setting), tuple_get<11>(setting));
			current_vector = SkeletonModifier3D::get_basis_vector_from_bone_axis(primary_result.basis, tuple_get<9>(setting)).normalized();
			src_vec2 = SkeletonModifier3D::get_projection_vector(primary_result.basis.xform_inv(forward_vector), secondary_rotation_axis).normalized();
			dst_vec2 = SkeletonModifier3D::get_projection_vector(primary_result.basis.xform_inv(current_vector), secondary_rotation_axis).normalized();
			calculated_angle = src_vec2.angle_to(dst_vec2);
			current_result = primary_result.rotated_local(get_vector_from_axis(secondary_rotation_axis), calculated_angle);
		}
		destination = current_result.basis.get_rotation_quaternion();
	} else {
		Vector3 current_vector = SkeletonModifier3D::get_basis_vector_from_bone_axis(src_bone_rest.basis, tuple_get<9>(setting)).normalized();
		destination = Quaternion(current_vector, forward_vector) * src_bone_rest.basis.get_rotation_quaternion();
	}

	p_skeleton->set_bone_pose_rotation(p_apply_bone, p_skeleton->get_bone_pose_rotation(p_apply_bone).slerp(destination, p_amount));
}

void SkeletonModifier3D::_process_convert(int p_index, Skeleton3D *p_skeleton, int p_apply_bone, const Transform3D &p_destination, float p_amount) {
	const ConstraintSetting &setting = _ensure_bone_constraint_state()->settings[p_index];
	bool rel = _cs_is_relative_effective(setting, _ensure_bone_constraint_state()->constraint_type);

	Transform3D destination = p_destination;
	double point = 0.0;
	int axis = (int)tuple_get<18>(setting);
	switch (tuple_get<17>(setting)) {
		case TRANSFORM_MODE_POSITION: {
			point = destination.origin[axis];
		} break;
		case TRANSFORM_MODE_ROTATION: {
			Quaternion tgt_rot = destination.basis.get_rotation_quaternion();
			point = get_roll_angle(tgt_rot, get_vector_from_axis(tuple_get<18>(setting)));
		} break;
		case TRANSFORM_MODE_SCALE: {
			point = destination.basis.get_scale()[axis];
		} break;
	}

	destination = p_skeleton->get_bone_pose(p_apply_bone);
	if (Math::is_equal_approx(tuple_get<19>(setting), tuple_get<20>(setting))) {
		point = point <= (double)tuple_get<19>(setting) ? 0 : 1;
	} else {
		point = Math::inverse_lerp((double)tuple_get<19>(setting), (double)tuple_get<20>(setting), point);
	}
	point = Math::lerp((double)tuple_get<15>(setting), (double)tuple_get<16>(setting), CLAMP(point, 0, 1));
	axis = (int)tuple_get<14>(setting);

	switch (tuple_get<13>(setting)) {
		case TRANSFORM_MODE_POSITION: {
			if (tuple_get<8>(setting)) {
				point = p_skeleton->get_bone_pose(p_apply_bone).origin[axis] + point;
			} else if (rel) {
				point = p_skeleton->get_bone_rest(p_apply_bone).origin[axis] + point;
			}
			destination.origin[axis] = point;
		} break;
		case TRANSFORM_MODE_ROTATION: {
			Vector3 rot_axis = get_vector_from_axis(tuple_get<14>(setting));
			Vector3 dest_scl = destination.basis.get_scale();
			if (mod.influence < 1.0 || p_amount < 1.0) {
				point = CLAMP(point, CMP_EPSILON - Math::PI, Math::PI - CMP_EPSILON);
			}
			Quaternion rot(rot_axis, point);
			if (tuple_get<8>(setting)) {
				destination.basis = p_skeleton->get_bone_pose(p_apply_bone).basis.get_rotation_quaternion() * rot;
			} else if (rel) {
				destination.basis = p_skeleton->get_bone_rest(p_apply_bone).basis.get_rotation_quaternion() * rot;
			} else {
				destination.basis = rot;
			}
			destination.basis.scale_local(dest_scl);
		} break;
		case TRANSFORM_MODE_SCALE: {
			Vector3 dest_scl = p_skeleton->get_bone_pose(p_apply_bone).basis.get_scale();
			if (tuple_get<8>(setting)) {
				dest_scl[axis] = dest_scl[axis] * point;
			} else if (rel) {
				dest_scl = p_skeleton->get_bone_rest(p_apply_bone).basis.get_scale();
				dest_scl[axis] = dest_scl[axis] * point;
			} else {
				dest_scl[axis] = point;
			}
			destination.basis = destination.basis.orthonormalized().scaled_local(dest_scl);
		} break;
	}

	destination = p_skeleton->get_bone_pose(p_apply_bone).interpolate_with(destination, p_amount);
	switch (tuple_get<13>(setting)) {
		case TRANSFORM_MODE_POSITION:
			p_skeleton->set_bone_pose_position(p_apply_bone, destination.origin);
			break;
		case TRANSFORM_MODE_ROTATION:
			p_skeleton->set_bone_pose_rotation(p_apply_bone, destination.basis.get_rotation_quaternion());
			break;
		case TRANSFORM_MODE_SCALE:
			p_skeleton->set_bone_pose_scale(p_apply_bone, destination.basis.get_scale());
			break;
	}
}

void SkeletonModifier3D::_process_copy(int p_index, Skeleton3D *p_skeleton, int p_apply_bone, const Transform3D &p_destination, float p_amount) {
	const ConstraintSetting &setting = _ensure_bone_constraint_state()->settings[p_index];
	bool rel = _cs_is_relative_effective(setting, _ensure_bone_constraint_state()->constraint_type);
	Transform3D cur_pose = p_skeleton->get_bone_pose(p_apply_bone);
	Transform3D rest_pose = p_skeleton->get_bone_rest(p_apply_bone);
	Transform3D target = cur_pose;

	if (tuple_get<21>(setting) & TRANSFORM_FLAG_POSITION) {
		Vector3 pos = p_destination.origin;
		for (int a = 0; a < 3; a++) {
			if (!(tuple_get<22>(setting) & (1 << a))) {
				pos[a] = 0.0f;
				continue;
			}
			if (tuple_get<23>(setting) & (1 << a)) {
				pos[a] = -pos[a];
			}
			if (tuple_get<8>(setting)) {
				target.origin[a] = cur_pose.origin[a] + pos[a];
			} else if (rel) {
				target.origin[a] = rest_pose.origin[a] + pos[a];
			} else {
				target.origin[a] = pos[a];
			}
		}
		p_skeleton->set_bone_pose_position(p_apply_bone, cur_pose.origin.lerp(target.origin, p_amount));
	}

	if (tuple_get<21>(setting) & TRANSFORM_FLAG_ROTATION) {
		Vector3 euler = p_destination.basis.get_euler();
		for (int a = 0; a < 3; a++) {
			if (!(tuple_get<22>(setting) & (1 << a))) {
				euler[a] = 0.0f;
			} else if (tuple_get<23>(setting) & (1 << a)) {
				euler[a] = -euler[a];
			}
		}
		Quaternion rot = Quaternion::from_euler(euler);
		Quaternion base_rot = cur_pose.basis.get_rotation_quaternion();
		Quaternion dst_rot = rot;
		if (tuple_get<8>(setting)) {
			dst_rot = base_rot * rot;
		} else if (rel) {
			dst_rot = rest_pose.basis.get_rotation_quaternion() * rot;
		}
		p_skeleton->set_bone_pose_rotation(p_apply_bone, base_rot.slerp(dst_rot, p_amount));
	}

	if (tuple_get<21>(setting) & TRANSFORM_FLAG_SCALE) {
		Vector3 scl = p_destination.basis.get_scale();
		Vector3 cur_scl = cur_pose.basis.get_scale();
		Vector3 rest_scl = rest_pose.basis.get_scale();
		Vector3 dst_scl = cur_scl;
		for (int a = 0; a < 3; a++) {
			if (!(tuple_get<22>(setting) & (1 << a))) {
				continue;
			}
			real_t v = scl[a];
			if ((tuple_get<23>(setting) & (1 << a)) && !Math::is_zero_approx(v)) {
				v = 1.0f / v;
			}
			if (tuple_get<8>(setting)) {
				dst_scl[a] = cur_scl[a] * v;
			} else if (rel) {
				dst_scl[a] = rest_scl[a] * v;
			} else {
				dst_scl[a] = v;
			}
		}
		p_skeleton->set_bone_pose_scale(p_apply_bone, cur_scl.lerp(dst_scl, p_amount));
	}
}

#endif // _3D_DISABLED
