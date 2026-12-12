/**************************************************************************/
/*  rendering_forward_rd.cpp                                              */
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
#include "servers/display/display_server.h"

using namespace RendererRD;

void ParticlesStorage::finalize()
{
	for (int i = 0; i <= PARTICLES_MAX_USERDATAS; i++) {
		for (int j = 0; j < PARTICLES_COPY_MODE_MAX; j++) {
			particles_shader_copy_pipelines[i][j].free();
		}
	}

	if (particles_shader_copy_shader_version.is_valid()) {
		particles_shader_copy_shader.version_free(particles_shader_copy_shader_version);
		particles_shader_copy_shader_version = RID();
	}

	if (particles_shader_default_material.is_valid()) {
		MaterialStorage::material_free(particles_shader_default_material);
		particles_shader_default_material = RID();
	}
	if (particles_shader_default_shader.is_valid()) {
		MaterialStorage::shader_free(particles_shader_default_shader);
		particles_shader_default_shader = RID();
	}

}

bool ParticlesStorage::free(RID p_rid)
{
	if (owns_particles(p_rid)) {
		particles_free(p_rid);
		return true;
	}
	else if (owns_particles_collision(p_rid)) {
		particles_collision_free(p_rid);
		return true;
	}
	else if (owns_particles_collision_instance(p_rid)) {
		particles_collision_instance_free(p_rid);
		return true;
	}

	return false;
}

/* PARTICLES */

RID ParticlesStorage::particles_allocate() { return particles_owner.allocate_rid(); }

void ParticlesStorage::particles_initialize(RID p_rid) { particles_owner.initialize_rid(p_rid); }

void ParticlesStorage::particles_free(RID p_rid)
{
	Particles* particles = particles_owner.get_or_null(p_rid);

	particles->dependency.deleted_notify(p_rid);
	particles->update_list.remove_from_list();

	_particles_free_data(particles);
	particles_owner.free(p_rid);
}

void ParticlesStorage::particles_set_mode(RID p_particles, RSE::ParticlesMode p_mode)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	if (particles->mode == p_mode) {
		return;
	}

	_particles_free_data(particles);

	particles->mode = p_mode;
}

void ParticlesStorage::particles_set_emitting(RID p_particles, bool p_emitting)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->emitting = p_emitting;
}

bool ParticlesStorage::particles_get_emitting(RID p_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, false);

	return particles->emitting;
}

void ParticlesStorage::_particles_free_data(Particles* particles)
{
	if (particles->particle_buffer.is_valid()) {
		RD::free_rid(particles->particle_buffer);
		particles->particle_buffer = RID();
		RD::free_rid(particles->particle_instance_buffer);
		particles->particle_instance_buffer = RID();
	}

	particles->userdata_count = 0;

	if (particles->frame_params_buffer.is_valid()) {
		RD::free_rid(particles->frame_params_buffer);
		particles->frame_params_buffer = RID();
	}
	particles->particles_transforms_buffer_uniform_set = RID();

	if (RD::uniform_set_is_valid(particles->trail_bind_pose_uniform_set)) {
		RD::free_rid(particles->trail_bind_pose_uniform_set);
	}
	particles->trail_bind_pose_uniform_set = RID();

	if (particles->trail_bind_pose_buffer.is_valid()) {
		RD::free_rid(particles->trail_bind_pose_buffer);
		particles->trail_bind_pose_buffer = RID();
	}
	if (RD::uniform_set_is_valid(particles->collision_textures_uniform_set)) {
		RD::free_rid(particles->collision_textures_uniform_set);
	}
	particles->collision_textures_uniform_set = RID();

	if (particles->particles_sort_buffer.is_valid()) {
		RD::free_rid(particles->particles_sort_buffer);
		particles->particles_sort_buffer = RID();
		particles->particles_sort_uniform_set = RID();
	}

	if (particles->emission_buffer != nullptr) {
		particles->emission_buffer = nullptr;
		particles->emission_buffer_data.clear();
		RD::free_rid(particles->emission_storage_buffer);
		particles->emission_storage_buffer = RID();
	}

	if (particles->unused_emission_storage_buffer.is_valid()) {
		RD::free_rid(particles->unused_emission_storage_buffer);
		particles->unused_emission_storage_buffer = RID();
	}

	if (particles->unused_trail_storage_buffer.is_valid()) {
		RD::free_rid(particles->unused_trail_storage_buffer);
		particles->unused_trail_storage_buffer = RID();
	}

	if (RD::uniform_set_is_valid(particles->particles_material_uniform_set)) {
		// will need to be re-created
		RD::free_rid(particles->particles_material_uniform_set);
	}
	particles->particles_material_uniform_set = RID();
}

void ParticlesStorage::particles_set_amount(RID p_particles, int p_amount)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	if (particles->amount == p_amount) {
		return;
	}

	_particles_free_data(particles);

	particles->amount = p_amount;

	particles->prev_ticks = 0;
	particles->phase = 0;
	particles->prev_phase = 0;
	particles->clear = true;

	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_PARTICLES);
}

void ParticlesStorage::particles_set_amount_ratio(RID p_particles, float p_amount_ratio)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->amount_ratio = p_amount_ratio;
}

void ParticlesStorage::particles_set_lifetime(RID p_particles, double p_lifetime)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->lifetime = p_lifetime;
}

void ParticlesStorage::particles_set_one_shot(RID p_particles, bool p_one_shot)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->one_shot = p_one_shot;
}

void ParticlesStorage::particles_set_pre_process_time(RID p_particles, double p_time)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->pre_process_time = p_time;
}

void ParticlesStorage::particles_request_process_time(
	RID p_particles, real_t p_request_process_time, real_t p_request_process_time_residual)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->request_process_time = p_request_process_time;
	particles->request_process_time_residual = p_request_process_time_residual;
}

void ParticlesStorage::particles_set_explosiveness_ratio(RID p_particles, real_t p_ratio)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->explosiveness = p_ratio;
}

void ParticlesStorage::particles_set_randomness_ratio(RID p_particles, real_t p_ratio)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->randomness = p_ratio;
}

void ParticlesStorage::particles_set_custom_aabb(RID p_particles, const AABB& p_aabb)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->custom_aabb = p_aabb;
	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void ParticlesStorage::particles_set_speed_scale(RID p_particles, double p_scale)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->speed_scale = p_scale;
}

void ParticlesStorage::particles_set_use_local_coordinates(RID p_particles, bool p_enable)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->use_local_coords = p_enable;
	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_PARTICLES);
}

void ParticlesStorage::particles_set_fixed_fps(RID p_particles, int p_fps)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->fixed_fps = p_fps;

	_particles_free_data(particles);

	particles->prev_ticks = 0;
	particles->phase = 0;
	particles->prev_phase = 0;
	particles->clear = true;

	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_PARTICLES);
}

void ParticlesStorage::particles_set_interpolate(RID p_particles, bool p_enable)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->interpolate = p_enable;
}

void ParticlesStorage::particles_set_fractional_delta(RID p_particles, bool p_enable)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->fractional_delta = p_enable;
}

void ParticlesStorage::particles_set_trails(RID p_particles, bool p_enable, double p_length)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	ERR_FAIL_COND(p_length < 0.01 - CMP_EPSILON);
	p_length = MIN(10.0, p_length);

	particles->trails_enabled = p_enable;
	particles->trail_lifetime = p_length;

	_particles_free_data(particles);

	particles->prev_ticks = 0;
	particles->phase = 0;
	particles->prev_phase = 0;
	particles->clear = true;

	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_PARTICLES);
}

void ParticlesStorage::particles_set_trail_bind_poses(
	RID p_particles, const Vector<Transform3D>& p_bind_poses)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	if (particles->trail_bind_pose_buffer.is_valid() &&
		particles->trail_bind_poses.size() != p_bind_poses.size()) {
		_particles_free_data(particles);

		particles->prev_ticks = 0;
		particles->phase = 0;
		particles->prev_phase = 0;
		particles->clear = true;
	}
	particles->trail_bind_poses = p_bind_poses;
	particles->trail_bind_poses_dirty = true;

	particles->dependency.changed_notify(Dependency::DEPENDENCY_CHANGED_PARTICLES);
}

void ParticlesStorage::particles_set_collision_base_size(RID p_particles, real_t p_size)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->collision_base_size = p_size;
}

void ParticlesStorage::particles_set_transform_align(
	RID p_particles, RSE::ParticlesTransformAlign p_transform_align)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->transform_align = p_transform_align;
}

void ParticlesStorage::particles_set_transform_align_channel_filter(
	RID p_particles, RSE::ParticlesTransformAlignCustomSrc p_transform_align_channel_filter)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->transform_align_src = p_transform_align_channel_filter;
}

void ParticlesStorage::particles_set_transform_align_axis(
	RID p_particles, RSE::ParticlesTransformAlignAxis p_rotation_axis)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->transform_align_axis = p_rotation_axis;
}

void ParticlesStorage::particles_set_process_material(RID p_particles, RID p_material)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->process_material = p_material;
	particles->dependency.changed_notify(
		Dependency::DEPENDENCY_CHANGED_PARTICLES); // the instance buffer may have changed
}

RID ParticlesStorage::particles_get_process_material(RID p_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, RID());

	return particles->process_material;
}

void ParticlesStorage::particles_set_draw_order(RID p_particles, RSE::ParticlesDrawOrder p_order)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->draw_order = p_order;
}

void ParticlesStorage::particles_set_draw_passes(RID p_particles, int p_passes)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->draw_passes.resize(p_passes);
}

void ParticlesStorage::particles_set_draw_pass_mesh(RID p_particles, int p_pass, RID p_mesh)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	ERR_FAIL_INDEX(p_pass, particles->draw_passes.size());
	particles->draw_passes.write[p_pass] = p_mesh;
}

void ParticlesStorage::particles_restart(RID p_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->restart_request = true;
}

void ParticlesStorage::particles_set_seed(RID p_particles, uint32_t p_seed)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->random_seed = p_seed;
}

void ParticlesStorage::_particles_allocate_emission_buffer(Particles* particles)
{
	ERR_FAIL_COND(particles->emission_buffer != nullptr);

	particles->emission_buffer_data.resize(
		sizeof(ParticleEmissionBuffer::Data) * particles->amount + sizeof(uint32_t) * 4);
	memset(particles->emission_buffer_data.ptrw(), 0, particles->emission_buffer_data.size());
	particles->emission_buffer =
		reinterpret_cast<ParticleEmissionBuffer*>(particles->emission_buffer_data.ptrw());
	particles->emission_buffer->particle_max = particles->amount;

	particles->emission_storage_buffer = RD::storage_buffer_create(
		particles->emission_buffer_data.size(), particles->emission_buffer_data);

	if (RD::uniform_set_is_valid(particles->particles_material_uniform_set)) {
		// will need to be re-created
		RD::free_rid(particles->particles_material_uniform_set);
		particles->particles_material_uniform_set = RID();
	}
}

void ParticlesStorage::_particles_ensure_unused_emission_buffer(Particles* particles)
{
	if (particles->unused_emission_storage_buffer.is_null()) {
		// For rendering devices that do not support empty arrays (like C++),
		// we need to size the buffer with at least 1 element.
		particles->unused_emission_storage_buffer =
			RD::storage_buffer_create(sizeof(ParticleEmissionBuffer));
	}
}

void ParticlesStorage::_particles_ensure_unused_trail_buffer(Particles* particles)
{
	if (particles->unused_trail_storage_buffer.is_null()) {
		particles->unused_trail_storage_buffer =
			RD::storage_buffer_create(16 * sizeof(float)); // Size of mat4.
	}
}

void ParticlesStorage::particles_set_subemitter(RID p_particles, RID p_subemitter_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	ERR_FAIL_COND(p_particles == p_subemitter_particles);

	particles->sub_emitter = p_subemitter_particles;

	if (RD::uniform_set_is_valid(particles->particles_material_uniform_set)) {
		RD::free_rid(particles->particles_material_uniform_set);
		particles->particles_material_uniform_set =
			RID(); // clear and force to re create sub emitting
	}
}

void ParticlesStorage::particles_emit(RID p_particles, const Transform3D& p_transform,
	const Vector3& p_velocity, const Color& p_color, const Color& p_custom, uint32_t p_emit_flags)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	ERR_FAIL_COND(particles->amount == 0);

	if (particles->emitting) {
		particles->clear = true;
		particles->emitting = false;
	}

	if (particles->emission_buffer == nullptr) {
		_particles_allocate_emission_buffer(particles);
	}

	particles->inactive = false;
	particles->inactive_time = 0;

	int32_t idx = particles->emission_buffer->particle_count;
	if (idx < particles->emission_buffer->particle_max) {
		RendererRD::MaterialStorage::store_transform(
			p_transform, particles->emission_buffer->data[idx].xform);

		particles->emission_buffer->data[idx].velocity[0] = p_velocity.x;
		particles->emission_buffer->data[idx].velocity[1] = p_velocity.y;
		particles->emission_buffer->data[idx].velocity[2] = p_velocity.z;

		particles->emission_buffer->data[idx].custom[0] = p_custom.r;
		particles->emission_buffer->data[idx].custom[1] = p_custom.g;
		particles->emission_buffer->data[idx].custom[2] = p_custom.b;
		particles->emission_buffer->data[idx].custom[3] = p_custom.a;

		particles->emission_buffer->data[idx].color[0] = p_color.r;
		particles->emission_buffer->data[idx].color[1] = p_color.g;
		particles->emission_buffer->data[idx].color[2] = p_color.b;
		particles->emission_buffer->data[idx].color[3] = p_color.a;

		particles->emission_buffer->data[idx].flags = p_emit_flags;
		particles->emission_buffer->particle_count++;
	}
}

void ParticlesStorage::particles_request_process(RID p_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	if (!particles->dirty) {
		particles->dirty = true;

		if (!particles->update_list.in_list()) {
			particle_update_list.add(&particles->update_list);
		}
	}
}

AABB ParticlesStorage::particles_get_current_aabb(RID p_particles)
{
	const Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, AABB());

	int total_amount = particles->amount;
	if (particles->trails_enabled && particles->trail_bind_poses.size() > 1) {
		total_amount *= particles->trail_bind_poses.size();
	}

	uint32_t particle_data_size =
		sizeof(ParticleData) + sizeof(float) * 4 * particles->userdata_count;
	Vector<uint8_t> buffer = RD::buffer_get_data(particles->particle_buffer);
	ERR_FAIL_COND_V(buffer.size() != (int)(total_amount * particle_data_size), AABB());

	Transform3D inv = particles->emission_transform.affine_inverse();

	AABB aabb;
	if (buffer.size()) {
		bool first = true;

		const uint8_t* data_ptr = (const uint8_t*)buffer.ptr();

		for (int i = 0; i < total_amount; i++) {
			const ParticleData& particle_data =
				*(const ParticleData*)&data_ptr[particle_data_size * i];
			if (particle_data.active) {
				Vector3 pos = Vector3(
					particle_data.xform[12], particle_data.xform[13], particle_data.xform[14]);
				if (!particles->use_local_coords) {
					pos = inv.xform(pos);
				}
				if (first) {
					aabb.position = pos;
					first = false;
				}
				else {
					aabb.expand_to(pos);
				}
			}
		}
	}

	float longest_axis_size = 0;
	for (int i = 0; i < particles->draw_passes.size(); i++) {
		if (particles->draw_passes[i].is_valid()) {
			AABB maabb =
				MeshStorage::mesh_get_aabb(particles->draw_passes[i], RID());
			longest_axis_size = MAX(maabb.get_longest_axis_size(), longest_axis_size);
		}
	}

	aabb.grow_by(longest_axis_size);

	return aabb;
}

AABB ParticlesStorage::particles_get_aabb(RID p_particles)
{
	const Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, AABB());

	return particles->custom_aabb;
}

void ParticlesStorage::particles_set_emission_transform(
	RID p_particles, const Transform3D& p_transform)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->emission_transform = p_transform;
}

void ParticlesStorage::particles_set_emitter_velocity(RID p_particles, const Vector3& p_velocity)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->emitter_velocity = p_velocity;
}

void ParticlesStorage::particles_set_interp_to_end(RID p_particles, float p_interp)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);

	particles->interp_to_end = p_interp;
}

int ParticlesStorage::particles_get_draw_passes(RID p_particles)
{
	const Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, 0);

	return particles->draw_passes.size();
}

RID ParticlesStorage::particles_get_draw_pass_mesh(RID p_particles, int p_pass)
{
	const Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, RID());
	ERR_FAIL_INDEX_V(p_pass, particles->draw_passes.size(), RID());

	return particles->draw_passes[p_pass];
}

void ParticlesStorage::particles_update_dependency(RID p_particles, DependencyTracker* p_instance)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	p_instance->update_dependency(&particles->dependency);
}

void ParticlesStorage::particles_get_instance_buffer_motion_vectors_offsets(
	RID p_particles, uint32_t& r_current_offset, uint32_t& r_prev_offset)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	r_current_offset = particles->instance_motion_vectors_current_offset;
	r_prev_offset = particles->instance_motion_vectors_previous_offset;
}

void ParticlesStorage::particles_add_collision(RID p_particles, RID p_particles_collision_instance)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->collisions.insert(p_particles_collision_instance);
}

void ParticlesStorage::particles_remove_collision(
	RID p_particles, RID p_particles_collision_instance)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->collisions.erase(p_particles_collision_instance);
}

void ParticlesStorage::particles_set_canvas_sdf_collision(RID p_particles, bool p_enable,
	const Transform2D& p_xform, const Rect2& p_to_screen, RID p_texture)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL(particles);
	particles->has_sdf_collision = p_enable;
	particles->sdf_collision_transform = p_xform;
	particles->sdf_collision_to_screen = p_to_screen;
	particles->sdf_collision_texture = p_texture;
}

void ParticlesStorage::_particles_process(Particles* p_particles, double p_delta)
{
	if (p_particles->particles_material_uniform_set.is_null() ||
		!RD::uniform_set_is_valid(p_particles->particles_material_uniform_set)) {
		thread_local LocalVector<RD::Uniform> uniforms;
		uniforms.clear();

		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 0;
			u.append_id(p_particles->frame_params_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 1;
			u.append_id(p_particles->particle_buffer);
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 2;
			if (p_particles->emission_storage_buffer.is_valid()) {
				u.append_id(p_particles->emission_storage_buffer);
			}
			else {
				_particles_ensure_unused_emission_buffer(p_particles);
				u.append_id(p_particles->unused_emission_storage_buffer);
			}
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 3;
			Particles* sub_emitter = particles_owner.get_or_null(p_particles->sub_emitter);
			if (sub_emitter) {
				if (sub_emitter->emission_buffer ==
					nullptr) { // no emission buffer, allocate emission buffer
					_particles_allocate_emission_buffer(sub_emitter);
				}
				u.append_id(sub_emitter->emission_storage_buffer);
			}
			else {
				_particles_ensure_unused_emission_buffer(p_particles);
				u.append_id(p_particles->unused_emission_storage_buffer);
			}
			uniforms.push_back(u);
		}

		p_particles->particles_material_uniform_set =
			RD::uniform_set_create(uniforms, particles_shader_default_shader_rd, 1);
	}

	double new_phase =
		Math::fmod((double)(p_particles->phase + (p_delta / p_particles->lifetime)), 1.0);

	// move back history (if there is any)
	for (uint32_t i = p_particles->frame_history.size() - 1; i > 0; i--) {
		p_particles->frame_history[i] = p_particles->frame_history[i - 1];
	}
	// update current frame
	ParticlesFrameParams& frame_params = p_particles->frame_history[0];

	if (p_particles->clear) {
		p_particles->cycle_number = 0;
	}
	else if (new_phase < p_particles->phase) {
		if (p_particles->one_shot) {
			p_particles->emitting = false;
		}
		p_particles->cycle_number++;
	}

	frame_params.emitting = p_particles->emitting;
	frame_params.system_phase = new_phase;
	frame_params.prev_system_phase = p_particles->phase;

	p_particles->phase = new_phase;

	frame_params.time = RendererCompositorRD::get_total_time();
	frame_params.delta = p_delta;
	frame_params.random_seed = p_particles->random_seed;
	frame_params.explosiveness = p_particles->explosiveness;
	frame_params.randomness = p_particles->randomness;

	if (p_particles->use_local_coords) {
		RendererRD::MaterialStorage::store_transform(
			Transform3D(), frame_params.emission_transform);
	}
	else {
		RendererRD::MaterialStorage::store_transform(
			p_particles->emission_transform, frame_params.emission_transform);
	}

	frame_params.cycle = p_particles->cycle_number;
	frame_params.frame = p_particles->frame_counter++;
	frame_params.amount_ratio = p_particles->amount_ratio;
	frame_params.pad1 = 0;
	frame_params.pad2 = 0;
	frame_params.emitter_velocity[0] = p_particles->emitter_velocity.x;
	frame_params.emitter_velocity[1] = p_particles->emitter_velocity.y;
	frame_params.emitter_velocity[2] = p_particles->emitter_velocity.z;
	frame_params.interp_to_end = p_particles->interp_to_end;

	{ // collision and attractors

		frame_params.collider_count = 0;
		frame_params.attractor_count = 0;
		frame_params.particle_size = p_particles->collision_base_size;

		RID collision_3d_textures[ParticlesFrameParams::MAX_3D_TEXTURES];
		RID collision_heightmap_texture;

		Transform3D to_particles;
		if (p_particles->use_local_coords) {
			to_particles = p_particles->emission_transform.affine_inverse();
		}

		if (p_particles->has_sdf_collision &&
			RD::texture_is_valid(p_particles->sdf_collision_texture)) {
			// 2D collision

			Transform2D xform =
				p_particles
					->sdf_collision_transform; // will use dotproduct manually so invert beforehand

			if (!p_particles->use_local_coords) {
				Transform2D emission;
				emission.columns[0] = Vector2(p_particles->emission_transform.basis.get_column(0).x,
					p_particles->emission_transform.basis.get_column(0).y);
				emission.columns[1] = Vector2(p_particles->emission_transform.basis.get_column(1).x,
					p_particles->emission_transform.basis.get_column(1).y);
				emission.set_origin(Vector2(p_particles->emission_transform.origin.x,
					p_particles->emission_transform.origin.y));
				xform = xform * emission.affine_inverse();
			}

			Transform2D revert = xform.affine_inverse();
			frame_params.collider_count = 1;
			frame_params.colliders[0].transform[0] = xform.columns[0][0];
			frame_params.colliders[0].transform[1] = xform.columns[0][1];
			frame_params.colliders[0].transform[2] = 0;
			frame_params.colliders[0].transform[3] = xform.columns[2][0];

			frame_params.colliders[0].transform[4] = xform.columns[1][0];
			frame_params.colliders[0].transform[5] = xform.columns[1][1];
			frame_params.colliders[0].transform[6] = 0;
			frame_params.colliders[0].transform[7] = xform.columns[2][1];

			frame_params.colliders[0].transform[8] = revert.columns[0][0];
			frame_params.colliders[0].transform[9] = revert.columns[0][1];
			frame_params.colliders[0].transform[10] = 0;
			frame_params.colliders[0].transform[11] = revert.columns[2][0];

			frame_params.colliders[0].transform[12] = revert.columns[1][0];
			frame_params.colliders[0].transform[13] = revert.columns[1][1];
			frame_params.colliders[0].transform[14] = 0;
			frame_params.colliders[0].transform[15] = revert.columns[2][1];

			frame_params.colliders[0].extents[0] = p_particles->sdf_collision_to_screen.size.x;
			frame_params.colliders[0].extents[1] = p_particles->sdf_collision_to_screen.size.y;
			frame_params.colliders[0].extents[2] = p_particles->sdf_collision_to_screen.position.x;
			frame_params.colliders[0].scale = p_particles->sdf_collision_to_screen.position.y;
			frame_params.colliders[0].texture_index = 0;
			frame_params.colliders[0].type = ParticlesFrameParams::COLLISION_TYPE_2D_SDF;

			collision_heightmap_texture = p_particles->sdf_collision_texture;

			// replace in all other history frames where used because parameters are no longer valid
			// if screen moves
			for (ParticlesFrameParams& params : p_particles->frame_history) {
				if (params.collider_count > 0 &&
					params.colliders[0].type == ParticlesFrameParams::COLLISION_TYPE_2D_SDF) {
					params.colliders[0] = frame_params.colliders[0];
				}
			}
		}

		uint32_t collision_3d_textures_used = 0;
		for (const RID& E : p_particles->collisions) {
			ParticlesCollisionInstance* pci = particles_collision_instance_owner.get_or_null(E);
			if (!pci || !pci->second) {
				continue;
			}
			ParticlesCollision* pc = particles_collision_owner.get_or_null(pci->first.first);
			ERR_CONTINUE(!pc);

			Transform3D to_collider = pci->first.second;
			if (p_particles->use_local_coords) {
				to_collider = to_particles * to_collider;
			}
			Vector3 scale = to_collider.basis.get_scale();
			to_collider.basis.orthonormalize();

			if (std::get<0>(*pc) <= RSE::PARTICLES_COLLISION_TYPE_VECTOR_FIELD_ATTRACT) {
				// attractor
				if (frame_params.attractor_count >= ParticlesFrameParams::MAX_ATTRACTORS) {
					continue;
				}

				ParticlesFrameParams::Attractor& attr =
					frame_params.attractors[frame_params.attractor_count];

				RendererRD::MaterialStorage::store_transform(to_collider, attr.transform);
				attr.strength = std::get<4>(*pc);
				attr.attenuation = std::get<5>(*pc);
				attr.directionality = std::get<6>(*pc);

				switch (std::get<0>(*pc)) {
				case RSE::PARTICLES_COLLISION_TYPE_SPHERE_ATTRACT: {
					attr.type = ParticlesFrameParams::ATTRACTOR_TYPE_SPHERE;
					float radius = std::get<2>(*pc);
					radius *= (scale.x + scale.y + scale.z) / 3.0;
					attr.extents[0] = radius;
					attr.extents[1] = radius;
					attr.extents[2] = radius;
				} break;
				case RSE::PARTICLES_COLLISION_TYPE_BOX_ATTRACT: {
					attr.type = ParticlesFrameParams::ATTRACTOR_TYPE_BOX;
					Vector3 extents = std::get<3>(*pc) * scale;
					attr.extents[0] = extents.x;
					attr.extents[1] = extents.y;
					attr.extents[2] = extents.z;
				} break;
				case RSE::PARTICLES_COLLISION_TYPE_VECTOR_FIELD_ATTRACT: {
					if (collision_3d_textures_used >= ParticlesFrameParams::MAX_3D_TEXTURES) {
						continue;
					}
					attr.type = ParticlesFrameParams::ATTRACTOR_TYPE_VECTOR_FIELD;
					Vector3 extents = std::get<3>(*pc) * scale;
					attr.extents[0] = extents.x;
					attr.extents[1] = extents.y;
					attr.extents[2] = extents.z;
					attr.texture_index = collision_3d_textures_used;

					collision_3d_textures[collision_3d_textures_used] = std::get<7>(*pc);
					collision_3d_textures_used++;
				} break;
				default: {
				}
				}

				frame_params.attractor_count++;
			}
			else {
				// collider
				if (frame_params.collider_count >= ParticlesFrameParams::MAX_COLLIDERS) {
					continue;
				}

				ParticlesFrameParams::Collider& col =
					frame_params.colliders[frame_params.collider_count];

				RendererRD::MaterialStorage::store_transform(to_collider, col.transform);
				switch (std::get<0>(*pc)) {
				case RSE::PARTICLES_COLLISION_TYPE_SPHERE_COLLIDE: {
					col.type = ParticlesFrameParams::COLLISION_TYPE_SPHERE;
					float radius = std::get<2>(*pc);
					radius *= (scale.x + scale.y + scale.z) / 3.0;
					col.extents[0] = radius;
					col.extents[1] = radius;
					col.extents[2] = radius;
				} break;
				case RSE::PARTICLES_COLLISION_TYPE_BOX_COLLIDE: {
					col.type = ParticlesFrameParams::COLLISION_TYPE_BOX;
					Vector3 extents = std::get<3>(*pc) * scale;
					col.extents[0] = extents.x;
					col.extents[1] = extents.y;
					col.extents[2] = extents.z;
				} break;
				case RSE::PARTICLES_COLLISION_TYPE_SDF_COLLIDE: {
					if (collision_3d_textures_used >= ParticlesFrameParams::MAX_3D_TEXTURES) {
						continue;
					}
					col.type = ParticlesFrameParams::COLLISION_TYPE_SDF;
					Vector3 extents = std::get<3>(*pc) * scale;
					col.extents[0] = extents.x;
					col.extents[1] = extents.y;
					col.extents[2] = extents.z;
					col.texture_index = collision_3d_textures_used;
					col.scale = (scale.x + scale.y + scale.z) *
								0.333333333333; // non uniform scale non supported

					collision_3d_textures[collision_3d_textures_used] = std::get<7>(*pc);
					collision_3d_textures_used++;
				} break;
				case RSE::PARTICLES_COLLISION_TYPE_HEIGHTFIELD_COLLIDE: {
					if (collision_heightmap_texture != RID()) { // already taken
						continue;
					}

					col.type = ParticlesFrameParams::COLLISION_TYPE_HEIGHT_FIELD;
					Vector3 extents = std::get<3>(*pc) * scale;
					col.extents[0] = extents.x;
					col.extents[1] = extents.y;
					col.extents[2] = extents.z;
					collision_heightmap_texture = std::get<8>(*pc);
				} break;
				default: {
				}
				}

				frame_params.collider_count++;
			}
		}

		bool different = false;
		if (collision_3d_textures_used == p_particles->collision_3d_textures_used) {
			for (int i = 0; i < ParticlesFrameParams::MAX_3D_TEXTURES; i++) {
				if (p_particles->collision_3d_textures[i] != collision_3d_textures[i]) {
					different = true;
					break;
				}
			}
		}

		if (collision_heightmap_texture != p_particles->collision_heightmap_texture) {
			different = true;
		}

		bool uniform_set_valid =
			RD::uniform_set_is_valid(p_particles->collision_textures_uniform_set);

		if (different || !uniform_set_valid) {
			if (uniform_set_valid) {
				RD::free_rid(p_particles->collision_textures_uniform_set);
			}

			thread_local LocalVector<RD::Uniform> uniforms;
			uniforms.clear();

			{
				RD::Uniform u;
				u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
				u.binding = 0;
				for (uint32_t i = 0; i < ParticlesFrameParams::MAX_3D_TEXTURES; i++) {
					RID rd_tex;
					if (i < collision_3d_textures_used) {
						if (TextureStorage::texture_get_type(
								collision_3d_textures[i]) == TextureStorage::TYPE_3D) {
							rd_tex = TextureStorage::texture_get_rd_texture(
								collision_3d_textures[i]);
						}
					}

					if (rd_tex == RID()) {
						rd_tex = RendererRD::TextureStorage::texture_rd_get_default(
							TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
					}
					u.append_id(rd_tex);
				}
				uniforms.push_back(u);
			}
			{
				RD::Uniform u;
				u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
				u.binding = 1;
				if (collision_heightmap_texture.is_valid()) {
					u.append_id(collision_heightmap_texture);
				}
				else {
					u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
						TextureStorage::DEFAULT_RD_TEXTURE_BLACK));
				}
				uniforms.push_back(u);
			}
			p_particles->collision_textures_uniform_set =
				RD::uniform_set_create(uniforms, particles_shader_default_shader_rd, 2);
			p_particles->collision_heightmap_texture = collision_heightmap_texture;
		}
	}

	ParticlesShaderPushConstant push_constant;

	int process_amount = p_particles->amount;

	if (p_particles->trails_enabled && p_particles->trail_bind_poses.size() > 1) {
		process_amount *= p_particles->trail_bind_poses.size();
	}
	push_constant.clear = p_particles->clear;
	push_constant.total_particles = p_particles->amount;
	push_constant.lifetime = p_particles->lifetime;
	push_constant.trail_size = p_particles->trail_params.size();
	push_constant.use_fractional_delta = p_particles->fractional_delta;
	push_constant.sub_emitter_mode =
		!p_particles->emitting && p_particles->emission_buffer &&
		(p_particles->emission_buffer->particle_count > 0 || p_particles->force_sub_emit);
	push_constant.trail_pass = false;

	p_particles->force_sub_emit = false; // reset

	Particles* sub_emitter = particles_owner.get_or_null(p_particles->sub_emitter);

	if (sub_emitter && sub_emitter->emission_storage_buffer.is_valid()) {
		//	print_line("updating subemitter buffer");
		int32_t zero[4] = {0, sub_emitter->amount, 0, 0};
		push_constant.can_emit = true;

		if (sub_emitter->emitting) {
			sub_emitter->emitting = false;
			sub_emitter->clear = true; // will need to clear if it was emitting, sorry
		}
		// make sure the sub emitter processes particles too
		sub_emitter->inactive = false;
		sub_emitter->inactive_time = 0;

		sub_emitter->force_sub_emit = true;

	}
	else {
		push_constant.can_emit = false;
	}

	if (p_particles->emission_buffer && p_particles->emission_buffer->particle_count) {
		p_particles->emission_buffer->particle_count = 0;
	}

	p_particles->clear = false;

	if (p_particles->trail_params.size() > 1) {
		// fill the trail params
		for (uint32_t i = 0; i < p_particles->trail_params.size(); i++) {
			uint32_t src_idx =
				i * p_particles->frame_history.size() / p_particles->trail_params.size();
			if (p_particles->speed_scale <= 0.0) {
				// Stop trails.
				src_idx = 0;
			}
			p_particles->trail_params[i] = p_particles->frame_history[src_idx];
		}
	}
	else {
		p_particles->trail_params[0] = p_particles->frame_history[0];
	}

	ParticleProcessMaterialData* m =
		static_cast<ParticleProcessMaterialData*>(MaterialStorage::material_get_data(
			p_particles->process_material, MaterialStorage::SHADER_TYPE_PARTICLES));
	if (!m) {
		m = static_cast<ParticleProcessMaterialData*>(MaterialStorage::material_get_data(
			particles_shader_default_material, MaterialStorage::SHADER_TYPE_PARTICLES));
	}

	ERR_FAIL_NULL(m);

	p_particles->has_collision_cache = m->shader_data->uses_collision;

	// todo should maybe compute all particle systems together?
	RD::ComputeListID compute_list = RD::compute_list_begin();
	RD::compute_list_bind_uniform_set(
		compute_list, particles_shader_base_uniform_set, BASE_UNIFORM_SET);
	RD::compute_list_bind_uniform_set(
		compute_list, p_particles->particles_material_uniform_set, MATERIAL_UNIFORM_SET);
	RD::compute_list_bind_uniform_set(
		compute_list, p_particles->collision_textures_uniform_set, COLLISION_TEXTURTES_UNIFORM_SET);

	if (m->uniform_set.is_valid() && RD::uniform_set_is_valid(m->uniform_set)) {
		RD::compute_list_bind_uniform_set(compute_list, m->uniform_set, 3);
		m->set_as_used();
	}

	RD::compute_list_set_push_constant(
		compute_list, &push_constant, sizeof(ParticlesShaderPushConstant));

	if (p_particles->trails_enabled && p_particles->trail_bind_poses.size() > 1) {
		// trails requires two passes in order to catch particle starts
		RD::compute_list_dispatch_threads(
			compute_list, process_amount / p_particles->trail_bind_poses.size(), 1, 1);

		RD::compute_list_add_barrier(compute_list);

		push_constant.trail_pass = true;
		RD::compute_list_set_push_constant(
			compute_list, &push_constant, sizeof(ParticlesShaderPushConstant));
		RD::compute_list_dispatch_threads(compute_list, process_amount - p_particles->amount, 1, 1);
	}
	else {
		RD::compute_list_dispatch_threads(compute_list, process_amount, 1, 1);
	}

	RD::compute_list_end();
}

Dependency* ParticlesStorage::particles_get_dependency(RID p_particles)
{
	Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, nullptr);

	return &particles->dependency;
}

bool ParticlesStorage::particles_is_inactive(RID p_particles)
{
	const Particles* particles = particles_owner.get_or_null(p_particles);
	ERR_FAIL_NULL_V(particles, false);
	return !particles->emitting && particles->inactive;
}

/* Particles SHADER */

RendererRD::MaterialStorage::ShaderData* ParticlesStorage::_create_particles_shader_func()
{
	return memnew(MaterialStorage::ShaderData(MaterialStorage::SHADER_TYPE_PARTICLES));
}

RendererRD::MaterialStorage::MaterialData* ParticlesStorage::_create_particles_material_func(
	ParticlesShaderData* p_shader)
{
	ParticleProcessMaterialData* material_data = memnew(ParticleProcessMaterialData);
	material_data->shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

/* PARTICLES COLLISION API */

RID ParticlesStorage::particles_collision_allocate()
{
	return particles_collision_owner.allocate_rid();
}

void ParticlesStorage::particles_collision_initialize(RID p_rid)
{
	particles_collision_owner.initialize_rid(p_rid, make_renderer_particles_collision<RID>());
}

void ParticlesStorage::particles_collision_free(RID p_rid)
{
	ParticlesCollision* particles_collision = particles_collision_owner.get_or_null(p_rid);

	if (std::get<8>(*particles_collision).is_valid()) {
		RD::free_rid(std::get<8>(*particles_collision));
	}
	std::get<13>(*particles_collision).deleted_notify(p_rid);
	particles_collision_owner.free(p_rid);
}

RID ParticlesStorage::particles_collision_get_heightfield_framebuffer(
	RID p_particles_collision)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, RID());
	ERR_FAIL_COND_V(
		std::get<0>(*particles_collision) != RSE::PARTICLES_COLLISION_TYPE_HEIGHTFIELD_COLLIDE, RID());

	if (std::get<8>(*particles_collision) == RID()) {
		// create
		const int resolutions[RSE::PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_MAX] = {
			256, 512, 1024, 2048, 4096, 8192};
		Size2i size;
		if (std::get<3>(*particles_collision).x > std::get<3>(*particles_collision).z) {
			size.x = resolutions[std::get<12>(*particles_collision)];
			size.y =
				int32_t(std::get<3>(*particles_collision).z / std::get<3>(*particles_collision).x * size.x);
		}
		else {
			size.y = resolutions[std::get<12>(*particles_collision)];
			size.x =
				int32_t(std::get<3>(*particles_collision).x / std::get<3>(*particles_collision).z * size.y);
		}

		RDC::TextureFormat tf;
		tf.format = RDC::DATA_FORMAT_D32_SFLOAT;
		tf.width = size.x;
		tf.height = size.y;
		tf.texture_type = RDC::TEXTURE_TYPE_2D;
		tf.usage_bits =
			RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;

		std::get<8>(*particles_collision) = RD::texture_create(tf, RDD::TextureView());

		Vector<RID> fb_tex;
		fb_tex.push_back(std::get<8>(*particles_collision));
		std::get<9>(*particles_collision) = RD::framebuffer_create(fb_tex);
		std::get<10>(*particles_collision) = size;
	}

	return std::get<9>(*particles_collision);
}

void ParticlesStorage::particles_collision_set_collision_type(
	RID p_particles_collision, RSE::ParticlesCollisionType p_type)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	if (p_type == std::get<0>(*particles_collision)) {
		return;
	}

	if (std::get<8>(*particles_collision).is_valid()) {
		RD::free_rid(std::get<8>(*particles_collision));
		std::get<8>(*particles_collision) = RID();
	}
	std::get<0>(*particles_collision) = p_type;
	std::get<13>(*particles_collision).changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void ParticlesStorage::particles_collision_set_cull_mask(
	RID p_particles_collision, uint32_t p_cull_mask)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);
	std::get<1>(*particles_collision) = p_cull_mask;
	std::get<13>(*particles_collision).changed_notify(Dependency::DEPENDENCY_CHANGED_CULL_MASK);
}

uint32_t ParticlesStorage::particles_collision_get_cull_mask(RID p_particles_collision)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, 0);
	return std::get<1>(*particles_collision);
}

uint32_t ParticlesStorage::particles_collision_get_height_field_mask(
	RID p_particles_collision)
{
	const ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, false);
	return std::get<11>(*particles_collision);
}

void ParticlesStorage::particles_collision_set_height_field_mask(
	RID p_particles_collision, uint32_t p_heightfield_mask)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);
	std::get<11>(*particles_collision) = p_heightfield_mask;
}

void ParticlesStorage::particles_collision_set_sphere_radius(
	RID p_particles_collision, real_t p_radius)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	std::get<2>(*particles_collision) = p_radius;
	std::get<13>(*particles_collision).changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void ParticlesStorage::particles_collision_set_box_extents(
	RID p_particles_collision, const Vector3& p_extents)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	std::get<3>(*particles_collision) = p_extents;
	std::get<13>(*particles_collision).changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void ParticlesStorage::particles_collision_set_attractor_strength(
	RID p_particles_collision, real_t p_strength)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	std::get<4>(*particles_collision) = p_strength;
}

void ParticlesStorage::particles_collision_set_attractor_directionality(
	RID p_particles_collision, real_t p_directionality)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	std::get<6>(*particles_collision) = p_directionality;
}

void ParticlesStorage::particles_collision_set_attractor_attenuation(
	RID p_particles_collision, real_t p_curve)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	std::get<5>(*particles_collision) = p_curve;
}

void ParticlesStorage::particles_collision_set_field_texture(
	RID p_particles_collision, RID p_texture)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);

	std::get<7>(*particles_collision) = p_texture;
}

void ParticlesStorage::particles_collision_height_field_update(RID p_particles_collision)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);
	std::get<13>(*particles_collision).changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

void ParticlesStorage::particles_collision_set_height_field_resolution(
	RID p_particles_collision, RSE::ParticlesCollisionHeightfieldResolution p_resolution)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL(particles_collision);
	ERR_FAIL_INDEX(p_resolution, RSE::PARTICLES_COLLISION_HEIGHTFIELD_RESOLUTION_MAX);

	if (std::get<12>(*particles_collision) == p_resolution) {
		return;
	}

	std::get<12>(*particles_collision) = p_resolution;

	if (std::get<8>(*particles_collision).is_valid()) {
		RD::free_rid(std::get<8>(*particles_collision));
		std::get<8>(*particles_collision) = RID();
	}
}

AABB ParticlesStorage::particles_collision_get_aabb(RID p_particles_collision)
{
	ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, AABB());

	switch (std::get<0>(*particles_collision)) {
	case RSE::PARTICLES_COLLISION_TYPE_SPHERE_ATTRACT:
	case RSE::PARTICLES_COLLISION_TYPE_SPHERE_COLLIDE: {
		AABB aabb;
		aabb.position = -Vector3(1, 1, 1) * std::get<2>(*particles_collision);
		aabb.size = Vector3(2, 2, 2) * std::get<2>(*particles_collision);
		return aabb;
	}
	default: {
		AABB aabb;
		aabb.position = -std::get<3>(*particles_collision);
		aabb.size = std::get<3>(*particles_collision) * 2;
		return aabb;
	}
	}
}

Vector3 ParticlesStorage::particles_collision_get_extents(RID p_particles_collision)
{
	const ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, Vector3());
	return std::get<3>(*particles_collision);
}

bool ParticlesStorage::particles_collision_is_heightfield(RID p_particles_collision)
{
	const ParticlesCollision* particles_collision =
		particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(particles_collision, false);
	return std::get<0>(*particles_collision) == RSE::PARTICLES_COLLISION_TYPE_HEIGHTFIELD_COLLIDE;
}

Dependency* ParticlesStorage::particles_collision_get_dependency(RID p_particles_collision)
{
	ParticlesCollision* pc = particles_collision_owner.get_or_null(p_particles_collision);
	ERR_FAIL_NULL_V(pc, nullptr);

	return &std::get<13>(*pc);
}

/* Particles collision instance */

RID ParticlesStorage::particles_collision_instance_create(RID p_collision)
{
	ParticlesCollisionInstance pci;
	pci.first.first = p_collision;
	return particles_collision_instance_owner.make_rid(pci);
}

void ParticlesStorage::particles_collision_instance_free(RID p_rid)
{
	particles_collision_instance_owner.free(p_rid);
}

void ParticlesStorage::particles_collision_instance_set_transform(
	RID p_collision_instance, const Transform3D& p_transform)
{
	ParticlesCollisionInstance* pci =
		particles_collision_instance_owner.get_or_null(p_collision_instance);
	ERR_FAIL_NULL(pci);
	pci->first.second = p_transform;
}

void ParticlesStorage::particles_collision_instance_set_active(
	RID p_collision_instance, bool p_active)
{
	ParticlesCollisionInstance* pci =
		particles_collision_instance_owner.get_or_null(p_collision_instance);
	ERR_FAIL_NULL(pci);
	pci->second = p_active;
}

void RendererRD::ParticlesStorage::_particles_update_buffers(
	RendererRD::ParticlesStorage::Particles* p_particles)
{
}

void RendererRD::ParticlesStorage::particles_set_view_axis(
	RID p_particles, const Vector3& p_axis, const Vector3& p_up_axis)
{
}

void RendererRD::ParticlesStorage::update_particles() {}


#include "servers/display/display_server.h"
#include "servers/display/display_server.h" // IWYU pragma: keep // Needed to bind RSE enums.
#include "servers/display/display_server.h"

RenderSceneBuffersRD::RenderSceneBuffersRD() {}

RenderSceneBuffersRD::~RenderSceneBuffersRD()
{
	cleanup();

	data_buffers.clear();

	RendererRD::MaterialStorage::samplers_rd_free(samplers);
}

void RenderSceneBuffersRD::update_sizes(NamedTexture& p_named_texture)
{
	ERR_FAIL_COND(p_named_texture.second.first.is_null());

	p_named_texture.second.second.second.resize(p_named_texture.first.first.mipmaps);

	Size2i mipmap_size = Size2i(p_named_texture.first.first.width, p_named_texture.first.first.height);
	for (uint32_t mipmap = 0; mipmap < p_named_texture.first.first.mipmaps; mipmap++) {
		p_named_texture.second.second.second.ptrw()[mipmap] = mipmap_size;

		mipmap_size = Size2i(mipmap_size.width >> 1, mipmap_size.height >> 1).maxi(1);
	}
}

void RenderSceneBuffersRD::free_named_texture(NamedTexture& p_named_texture)
{
	if (p_named_texture.second.first.is_valid()) {
		RD::free_rid(p_named_texture.second.first);
	}
	p_named_texture.second.first = RID();
	p_named_texture.second.second.first.clear(); // slices should be freed automatically as dependents...
}

void RenderSceneBuffersRD::update_samplers()
{
	float computed_mipmap_bias = texture_mipmap_bias;

	if (use_taa ||
		(RSE::scaling_3d_mode_type(scaling_3d_mode) == RSE::VIEWPORT_SCALING_3D_TYPE_TEMPORAL)) {
		// Use negative mipmap LOD bias when TAA or FSR2 is enabled to compensate for loss of
		// sharpness. This restores sharpness in still images to be roughly at the same level as
		// without TAA, but moving scenes will still be blurrier.
		computed_mipmap_bias -= 0.5;
	}

	if (screen_space_aa == RSE::VIEWPORT_SCREEN_SPACE_AA_FXAA) {
		// Use negative mipmap LOD bias when FXAA is enabled to compensate for loss of sharpness.
		// If both TAA and FXAA are enabled, combine their negative LOD biases together.
		computed_mipmap_bias -= 0.25;
	}

	RendererRD::MaterialStorage::samplers_rd_free(samplers);
	samplers =
		RendererRD::MaterialStorage::samplers_rd_allocate(computed_mipmap_bias, anisotropic_filtering_level);
}

void RenderSceneBuffersRD::cleanup()
{
	// Free our data buffers (but don't destroy them)
	for (KeyValue<String, CustomDataEntry>& E : data_buffers) {
		E.value.second.second(E.value.first.ptr());
	}

	// Clear our named textures
	for (KeyValue<NTKey, NamedTexture>& E : named_textures) {
		free_named_texture(E.value);
	}
	named_textures.clear();

	// Clear weight_buffer / blur textures.
	for (WeightBuffers& weight_buffer : weight_buffers) {
		if (weight_buffer.first.is_valid()) {
			RD::free_rid(weight_buffer.first);
			weight_buffer.first = RID();
		}
	}

#ifdef METAL_ENABLED
	if (mfx_spatial_context) {
		mfx_spatial_context->release();
		mfx_spatial_context = nullptr;
	}
#endif
}

void RenderSceneBuffersRD::configure(const RenderSceneBuffersConfiguration* p_config)
{
	render_target = p_config->get_render_target();
	force_hdr = RendererRD::TextureStorage::render_target_is_using_hdr(render_target);

	target_size = p_config->get_target_size();
	internal_size = p_config->get_internal_size();
	view_count = p_config->get_view_count();

	scaling_3d_mode = p_config->get_scaling_3d_mode();
	msaa_3d = p_config->get_msaa_3d();
	screen_space_aa = p_config->get_screen_space_aa();

	fsr_sharpness = p_config->get_fsr_sharpness();
	texture_mipmap_bias = p_config->get_texture_mipmap_bias();
	anisotropic_filtering_level = p_config->get_anisotropic_filtering_level();
	use_taa = p_config->get_use_taa();
	use_debanding = p_config->get_use_debanding();

	ERR_FAIL_COND_MSG(view_count == 0, "Must have at least 1 view");

	vrs_mode = RendererRD::TextureStorage::render_target_get_vrs_mode(render_target);

	update_samplers();

	// cleanout any old buffers we had.
	cleanup();

	// Create our color buffer.
	const bool resolve_target = msaa_3d != RSE::VIEWPORT_MSAA_DISABLED;
	create_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR, get_base_data_format(),
		get_color_usage_bits(resolve_target, false, can_be_storage));

	// TODO: Detect when it is safe to use RD::TEXTURE_USAGE_TRANSIENT_BIT for RB_TEX_DEPTH,
	// RB_TEX_COLOR_MSAA and/or RB_TEX_DEPTH_MSAA. (it means we cannot sample from it, we cannot
	// copy from/to it) to save VRAM (and maybe performance too).

	// Create our depth buffer.
	create_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH,
		get_depth_format(resolve_target, false, can_be_storage),
		get_depth_usage_bits(resolve_target, false, can_be_storage));

	// Create our MSAA buffers.
	if (msaa_3d == RSE::VIEWPORT_MSAA_DISABLED) {
		texture_samples = RDC::TEXTURE_SAMPLES_1;
	}
	else {
		texture_samples = msaa_to_samples(msaa_3d);
		create_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA, get_base_data_format(),
			get_color_usage_bits(false, true, can_be_storage), texture_samples, Size2i(), 0, 1,
			true, true);
		create_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA,
			get_depth_format(false, true, can_be_storage),
			get_depth_usage_bits(false, true, can_be_storage), texture_samples, Size2i(), 0, 1,
			true, true);
	}

	// VRS (note, our vrs object will only be set if VRS is supported)
	RID vrs_texture;
	if (vrs && vrs_mode != RSE::VIEWPORT_VRS_DISABLED) {
		vrs_texture = create_texture(RB_SCOPE_VRS, RB_TEXTURE, get_vrs_format(),
			get_vrs_usage_bits(), RDC::TEXTURE_SAMPLES_1, vrs->get_vrs_texture_size(internal_size));
	}

	// (re-)configure any named buffers
	for (KeyValue<String, CustomDataEntry>& E : data_buffers) {
		E.value.second.first(E.value.first.ptr(), this);
	}
}

void RenderSceneBuffersRD::configure_for_reflections(const Size2i p_reflection_size)
{
	// For now our render buffers for reflections are only used for effects/environment
	// (Sky/Fog/Etc) Possibly at some point move our entire reflection atlas buffer management into
	// this class

	target_size = p_reflection_size;
	internal_size = p_reflection_size;
	render_target = RID();
	scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_OFF;
	fsr_sharpness = 0.0;
	msaa_3d = RSE::VIEWPORT_MSAA_DISABLED;
	screen_space_aa = RSE::VIEWPORT_SCREEN_SPACE_AA_DISABLED;
	use_taa = false;
	use_debanding = false;
	view_count = 1;

	// cleanout any old buffers we had.
	cleanup();

	// (re-)configure any named buffers
	for (KeyValue<String, CustomDataEntry>& E : data_buffers) {
		E.value.second.first(E.value.first.ptr(), this);
	}
}

void RenderSceneBuffersRD::set_fsr_sharpness(float p_fsr_sharpness)
{
	fsr_sharpness = p_fsr_sharpness;
}

void RenderSceneBuffersRD::set_texture_mipmap_bias(float p_texture_mipmap_bias)
{
	texture_mipmap_bias = p_texture_mipmap_bias;

	update_samplers();
}

void RenderSceneBuffersRD::set_anisotropic_filtering_level(
	RSE::ViewportAnisotropicFiltering p_anisotropic_filtering_level)
{
	anisotropic_filtering_level = p_anisotropic_filtering_level;

	update_samplers();
}

void RenderSceneBuffersRD::set_use_debanding(bool p_use_debanding)
{
	use_debanding = p_use_debanding;
}

#ifdef METAL_ENABLED
void RenderSceneBuffersRD::ensure_mfx(RendererRD::MFXSpatialEffect* p_effect)
{
	if (mfx_spatial_context) {
		return;
	}

	ERR_FAIL_COND(!RendererRD::TextureStorage::is_initialized());
	ERR_FAIL_NULL(RD::data);

	// Determine the output format of the render target.
	RID dest = RendererRD::TextureStorage::render_target_get_rd_texture(render_target);
	RD::TextureFormat tf = RD::texture_get_format(dest);
	RD::DataFormat output_format = tf.format;

	RendererRD::MFXSpatialEffect::CreateParams params(
		{internal_size, target_size}, {get_base_data_format(), output_format});

	mfx_spatial_context = p_effect->create_context(params);
}
#endif

bool RenderSceneBuffersRD::has_texture(
	const String& p_context, const String& p_texture_name) const
{
	NTKey key(p_context, p_texture_name);

	return named_textures.has(key);
}

RID RenderSceneBuffersRD::create_texture(const String& p_context,
	const String& p_texture_name, const RDC::DataFormat p_data_format,
	const uint32_t p_usage_bits, const RDC::TextureSamples p_texture_samples, const Size2i p_size,
	const uint32_t p_layers, const uint32_t p_mipmaps, bool p_unique, bool p_discardable)
{
	// Keep some useful data, we use default values when these are 0.
	Size2i size = p_size == Size2i(0, 0) ? internal_size : p_size;
	uint32_t layers = p_layers == 0 ? view_count : p_layers;
	uint32_t mipmaps = p_mipmaps == 0 ? 1 : p_mipmaps;

	// Create our texture
	RDC::TextureFormat tf;
	tf.format = p_data_format;
	if (layers > 1) {
		tf.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;
	}

	tf.width = size.x;
	tf.height = size.y;
	tf.depth = 1;
	tf.array_layers = layers;
	tf.mipmaps = mipmaps;
	tf.usage_bits = p_usage_bits;
	tf.samples = p_texture_samples;
	tf.is_discardable = p_discardable;

	return create_texture_from_format(p_context, p_texture_name, tf, RD::TextureView(), p_unique);
}

RID RenderSceneBuffersRD::get_texture(
	const String& p_context, const String& p_texture_name) const
{
	NTKey key(p_context, p_texture_name);

	ERR_FAIL_COND_V(!named_textures.has(key), RID());

	return named_textures[key].second.first;
}

const RDC::TextureFormat RenderSceneBuffersRD::get_texture_format(
	const String& p_context, const String& p_texture_name) const
{
	NTKey key(p_context, p_texture_name);

	ERR_FAIL_COND_V(!named_textures.has(key), RDC::TextureFormat());

	return named_textures[key].first.first;
}

RID RenderSceneBuffersRD::get_texture_slice_view(const String& p_context,
	const String& p_texture_name, const uint32_t p_layer, const uint32_t p_mipmap,
	const uint32_t p_layers, const uint32_t p_mipmaps, RD::TextureView p_view)
{
	NTKey key(p_context, p_texture_name);
	ERR_FAIL_COND_V(!named_textures.has(key), RID());
	NamedTexture& named_texture = named_textures[key];
	ERR_FAIL_COND_V(named_texture.second.first.is_null(), RID());

	ERR_FAIL_UNSIGNED_INDEX_V(p_layer, named_texture.first.first.array_layers, RID());
	ERR_FAIL_COND_V(p_layers == 0, RID());
	ERR_FAIL_COND_V(p_layer + p_layers > named_texture.first.first.array_layers, RID());
	ERR_FAIL_UNSIGNED_INDEX_V(p_mipmap, named_texture.first.first.mipmaps, RID());
	ERR_FAIL_COND_V(p_mipmaps == 0, RID());
	ERR_FAIL_COND_V(p_mipmap + p_mipmaps > named_texture.first.first.mipmaps, RID());

	RD::TextureView default_view = RD::TextureView();
	if (p_layer == 0 && p_mipmap == 0 && named_texture.first.first.array_layers == p_layers &&
		named_texture.first.first.mipmaps == p_mipmaps && p_view == default_view) {
		return named_texture.second.first;
	}

	NTSliceKey slice_key(p_layer, p_layers, p_mipmap, p_mipmaps, p_view);
	if (named_texture.second.second.first.has(slice_key)) {
		return named_texture.second.second.first[slice_key];
	}

	RID& slice = named_texture.second.second.first[slice_key];
	slice = RD::texture_create_shared_from_slice(p_view, named_texture.second.first, p_layer,
		p_mipmap, p_mipmaps,
		p_layers > 1 ? RDC::TEXTURE_SLICE_2D_ARRAY : RDC::TEXTURE_SLICE_2D, p_layers);
	return slice;
}

RID RenderSceneBuffersRD::get_texture_slice(const String& p_context,
	const String& p_texture_name, const uint32_t p_layer, const uint32_t p_mipmap,
	const uint32_t p_layers, const uint32_t p_mipmaps)
{
	return get_texture_slice_view(
		p_context, p_texture_name, p_layer, p_mipmap, p_layers, p_mipmaps, RD::TextureView());
}

Size2i RenderSceneBuffersRD::get_texture_slice_size(
	const String& p_context, const String& p_texture_name, const uint32_t p_mipmap)
{
	NTKey key(p_context, p_texture_name);

	// check if this is a known texture
	ERR_FAIL_COND_V(!named_textures.has(key), Size2i());
	NamedTexture& named_texture = named_textures[key];
	ERR_FAIL_COND_V(named_texture.second.first.is_null(), Size2i());

	// check if we're in bounds
	ERR_FAIL_UNSIGNED_INDEX_V(p_mipmap, named_texture.first.first.mipmaps, Size2i());

	// return our size
	return named_texture.second.second.second[p_mipmap];
}

void RenderSceneBuffersRD::clear_context(const String& p_context)
{
	Vector<NTKey> to_free; // free these

	// Find all entries for our context, we don't want to free them yet or our loop fails.
	for (KeyValue<NTKey, NamedTexture>& E : named_textures) {
		if (E.key.first == p_context) {
			to_free.push_back(E.key);
		}
	}

	// Now free these and remove them from our textures
	for (NTKey& key : to_free) {
		free_named_texture(named_textures[key]);
		named_textures.erase(key);
	}
}

void RenderSceneBuffersRD::allocate_blur_textures()
{
	if (has_texture(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0)) {
		// already allocated...
		return;
	}

	Size2i blur_size = internal_size;
	if (RSE::scaling_3d_mode_type(scaling_3d_mode) == RSE::VIEWPORT_SCALING_3D_TYPE_TEMPORAL) {
		// The blur texture should be as big as the target size when using an upscaler.
		blur_size = target_size;
	}

	uint32_t mipmaps_required =
		Image::get_image_required_mipmaps(blur_size.x, blur_size.y, Image::FORMAT_RGBAH);

	uint32_t usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT;
	if (can_be_storage) {
		usage_bits += RDC::TEXTURE_USAGE_STORAGE_BIT;
	}
	else {
		usage_bits += RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
	}

	create_texture(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, get_base_data_format(), usage_bits,
		RDC::TEXTURE_SAMPLES_1, blur_size, view_count, mipmaps_required);
	create_texture(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, get_base_data_format(), usage_bits,
		RDC::TEXTURE_SAMPLES_1, Size2i(blur_size.x >> 1, blur_size.y >> 1), view_count,
		mipmaps_required - 1);

	// TODO redo this:
	if (!can_be_storage) {
		// create 4 weight textures, 2 full size, 2 half size

		RDC::TextureFormat tf;
		tf.format = RDC::DATA_FORMAT_R16_SFLOAT; // We could probably use DATA_FORMAT_R8_SNORM if we
												 // don't pre-multiply by blur_size but that depends
												 // on whether we can remove DEPTH_GAP
		tf.width = blur_size.x;
		tf.height = blur_size.y;
		tf.texture_type = RDC::TEXTURE_TYPE_2D;
		tf.array_layers = 1; // Our DOF effect handles one eye per turn
		tf.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT |
						RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
		tf.mipmaps = 1;
		for (uint32_t i = 0; i < 4; i++) {
			// associated blur texture
			RID texture;
			if (i == 1) {
				texture = get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, 0, 0);
			}
			else if (i == 2) {
				texture = get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_1, 0, 0);
			}
			else if (i == 3) {
				texture = get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_BLUR_0, 0, 1);
			}

			// create weight texture
			weight_buffers[i].first = RD::texture_create(tf, RDD::TextureView());

			// create frame buffer
			Vector<RID> fb;
			if (i != 0) {
				fb.push_back(texture);
			}
			fb.push_back(weight_buffers[i].first);
			weight_buffers[i].second = RD::framebuffer_create(fb);

			if (i == 1) {
				// next 2 are half size
				tf.width = MAX(1u, tf.width >> 1);
				tf.height = MAX(1u, tf.height >> 1);
			}
		}
	}
}

bool RenderSceneBuffersRD::has_custom_data(const String& p_name) const
{
	return data_buffers.has(p_name);
}

Ref<RefCounted> RenderSceneBuffersRD::get_custom_data(const String& p_name) const
{
	ERR_FAIL_COND_V(!data_buffers.has(p_name), Ref<RefCounted>());

	return data_buffers[p_name].first;
}

bool RenderSceneBuffersRD::has_depth_texture()
{
	if (render_target.is_null()) {
		// not applicable when there is no render target (likely this is for a reflection probe)
		return false;
	}

	RID depth = RendererRD::TextureStorage::render_target_get_override_depth(render_target);
	if (depth.is_valid()) {
		return true;
	}
	else {
		return has_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH);
	}
}

RID RenderSceneBuffersRD::get_depth_texture()
{
	if (render_target.is_null()) {
		// not applicable when there is no render target (likely this is for a reflection probe)
		return RID();
	}

	RID depth = RendererRD::TextureStorage::render_target_get_override_depth(render_target);
	if (depth.is_valid()) {
		return depth;
	}
	else {
		return get_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH);
	}
}

RID RenderSceneBuffersRD::get_depth_texture(const uint32_t p_layer)
{
	RID depth_slice =
		RendererRD::TextureStorage::render_target_get_override_depth_slice(render_target, p_layer);
	if (depth_slice.is_valid()) {
		return depth_slice;
	}
	else {
		return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_DEPTH, p_layer, 0);
	}
}

RID RenderSceneBuffersRD::get_color_subsampled()
{
	const bool use_msaa = (msaa_3d != RSE::VIEWPORT_MSAA_DISABLED);

	RDC::TextureFormat tf;
	tf.format = get_base_data_format();
	if (view_count > 1) {
		tf.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;
	}
	tf.width = internal_size.x;
	tf.height = internal_size.y;
	tf.array_layers = view_count;
	tf.usage_bits = get_color_usage_bits(use_msaa, false, can_be_storage);
	tf.is_subsampled = true;

	return create_texture_from_format(RB_SCOPE_BUFFERS, RB_TEX_COLOR_SUBSAMPLED, tf);
}

RID RenderSceneBuffersRD::get_color_msaa_subsampled()
{
	ERR_FAIL_COND_V(msaa_3d == RSE::VIEWPORT_MSAA_DISABLED, RID());

	RDC::TextureFormat tf;
	tf.format = get_base_data_format();
	if (view_count > 1) {
		tf.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;
	}
	tf.width = internal_size.x;
	tf.height = internal_size.y;
	tf.array_layers = view_count;
	tf.samples = msaa_to_samples(msaa_3d);
	tf.usage_bits = get_color_usage_bits(false, true, can_be_storage);
	tf.is_discardable = true;
	tf.is_subsampled = true;

	return create_texture_from_format(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA_SUBSAMPLED, tf);
}

RID RenderSceneBuffersRD::get_depth_subsampled()
{
	const bool use_msaa = (msaa_3d != RSE::VIEWPORT_MSAA_DISABLED);

	RDC::TextureFormat tf;
	tf.format = get_depth_format(use_msaa, false, can_be_storage);
	if (view_count > 1) {
		tf.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;
	}
	tf.width = internal_size.x;
	tf.height = internal_size.y;
	tf.array_layers = view_count;
	tf.usage_bits = get_depth_usage_bits(use_msaa, false, can_be_storage);
	tf.is_subsampled = true;

	return create_texture_from_format(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_SUBSAMPLED, tf);
}

RID RenderSceneBuffersRD::get_depth_msaa_subsampled()
{
	ERR_FAIL_COND_V(msaa_3d == RSE::VIEWPORT_MSAA_DISABLED, RID());

	RDC::TextureFormat tf;
	tf.format = get_depth_format(false, true, can_be_storage);
	if (view_count > 1) {
		tf.texture_type = RDC::TEXTURE_TYPE_2D_ARRAY;
	}
	tf.width = internal_size.x;
	tf.height = internal_size.y;
	tf.array_layers = view_count;
	tf.samples = msaa_to_samples(msaa_3d);
	tf.usage_bits = get_depth_usage_bits(false, true, can_be_storage);
	tf.is_discardable = true;
	tf.is_subsampled = true;

	return create_texture_from_format(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA_SUBSAMPLED, tf);
}

void RenderSceneBuffersRD::ensure_upscaled()
{
	if (!has_upscaled_texture()) {
		uint32_t usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT |
							  (can_be_storage ? RDC::TEXTURE_USAGE_STORAGE_BIT : 0) |
							  RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT;
		usage_bits |= RDC::TEXTURE_USAGE_INPUT_ATTACHMENT_BIT;
		create_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_UPSCALED, get_base_data_format(), usage_bits,
			RDC::TEXTURE_SAMPLES_1, target_size);
	}
}

void RenderSceneBuffersRD::ensure_velocity()
{
	if (!has_texture(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY)) {
		const bool msaa = msaa_3d != RSE::VIEWPORT_MSAA_DISABLED;
		create_texture(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY, get_velocity_format(),
			get_velocity_usage_bits(msaa, false, can_be_storage));

		if (msaa) {
			create_texture(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY_MSAA, get_velocity_format(),
				get_velocity_usage_bits(false, msaa, can_be_storage), texture_samples, Size2i(), 0,
				1, true, true);
		}
	}
}

bool RenderSceneBuffersRD::has_velocity_buffer(bool p_has_msaa)
{
	if (p_has_msaa) {
		return has_texture(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY_MSAA);
	}
	else {
		RID velocity = RendererRD::TextureStorage::render_target_get_override_velocity(render_target);
		if (velocity.is_valid()) {
			return true;
		}
		else {
			return has_texture(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY);
		}
	}
}

RID RenderSceneBuffersRD::get_velocity_buffer(bool p_get_msaa)
{
	if (p_get_msaa) {
		if (!has_texture(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY_MSAA)) {
			return RID();
		}
		else {
			return get_texture(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY_MSAA);
		}
	}
	else {
		RID velocity = RendererRD::TextureStorage::render_target_get_override_velocity(render_target);
		if (velocity.is_valid()) {
			return velocity;
		}
		else if (!has_texture(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY)) {
			return RID();
		}
		else {
			return get_texture(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY);
		}
	}
}

RID RenderSceneBuffersRD::get_velocity_buffer(bool p_get_msaa, uint32_t p_layer)
{
	if (p_get_msaa) {
		return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY_MSAA, p_layer, 0);
	}
	else {
		RID velocity_slice =
			RendererRD::TextureStorage::render_target_get_override_velocity_slice(render_target, p_layer);
		if (velocity_slice.is_valid()) {
			return velocity_slice;
		}
		else {
			return get_texture_slice(RB_SCOPE_BUFFERS, RB_TEX_VELOCITY, p_layer, 0);
		}
	}
}

RID RenderSceneBuffersRD::get_velocity_depth_buffer()
{
	RID velocity_depth = RendererRD::TextureStorage::render_target_get_override_velocity_depth(render_target);
	return velocity_depth;
}

uint32_t RenderSceneBuffersRD::get_color_usage_bits(bool p_resolve, bool p_msaa, bool p_storage)
{
	DEV_ASSERT((!p_resolve && !p_msaa) || (p_resolve != p_msaa));

	uint32_t usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT |
						  RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT |
						  RDC::TEXTURE_USAGE_INPUT_ATTACHMENT_BIT;
	if (p_msaa) {
		usage_bits |= RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT;
	}
	else if (p_resolve) {
		usage_bits |=
			RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT | (p_storage ? RDC::TEXTURE_USAGE_STORAGE_BIT : 0);
	}
	else {
		usage_bits |= (p_storage ? RDC::TEXTURE_USAGE_STORAGE_BIT : 0);
	}

	return usage_bits;
}

RDC::DataFormat RenderSceneBuffersRD::get_depth_format(bool p_resolve, bool p_msaa, bool p_storage)
{
	if (p_resolve &&
		(p_storage || !RenderingDevice::has_feature(RDC::SUPPORTS_FRAMEBUFFER_DEPTH_RESOLVE))) {
		// Use R32 for resolve on Forward+ (p_storage == true), or if we don't support depth
		// resolve.
		return RDC::DATA_FORMAT_R32_SFLOAT;
	}
	else {
		const RenderingDeviceCommons::DataFormat preferred_formats[2] = {
			p_storage ? RDC::DATA_FORMAT_D32_SFLOAT_S8_UINT : RDC::DATA_FORMAT_D24_UNORM_S8_UINT,
			p_storage ? RDC::DATA_FORMAT_D24_UNORM_S8_UINT : RDC::DATA_FORMAT_D32_SFLOAT_S8_UINT};

		return RD::texture_is_format_supported_for_usage(
				   preferred_formats[0], get_depth_usage_bits(p_resolve, p_msaa, p_storage))
				   ? preferred_formats[0]
				   : preferred_formats[1];
	}
}

uint32_t RenderSceneBuffersRD::get_depth_usage_bits(bool p_resolve, bool p_msaa, bool p_storage)
{
	DEV_ASSERT((!p_resolve && !p_msaa) || (p_resolve != p_msaa));

	uint32_t usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT;
	if (p_msaa) {
		usage_bits |=
			RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_CAN_COPY_FROM_BIT;
	}
	else if (p_resolve) {
		usage_bits |= RDC::TEXTURE_USAGE_CAN_COPY_TO_BIT;
		if (p_storage) {
			usage_bits |= RDC::TEXTURE_USAGE_STORAGE_BIT;
		}
		else if (RenderingDevice::has_feature(RDC::SUPPORTS_FRAMEBUFFER_DEPTH_RESOLVE)) {
			// We're able to resolve depth in (sub)passes and we make use of this in our mobile
			// renderer.
			usage_bits |= RDC::TEXTURE_USAGE_DEPTH_RESOLVE_ATTACHMENT_BIT;
		}
	}
	else {
		usage_bits |= RDC::TEXTURE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
	}

	return usage_bits;
}

RDC::DataFormat RenderSceneBuffersRD::get_velocity_format()
{
	return RDC::DATA_FORMAT_R16G16_SFLOAT;
}

uint32_t RenderSceneBuffersRD::get_velocity_usage_bits(bool p_resolve, bool p_msaa, bool p_storage)
{
	return get_color_usage_bits(p_resolve, p_msaa, p_storage);
}

RDC::DataFormat RenderSceneBuffersRD::get_vrs_format() { return RD::vrs_get_format(); }

uint32_t RenderSceneBuffersRD::get_vrs_usage_bits()
{
	return RDC::TEXTURE_USAGE_COLOR_ATTACHMENT_BIT | RDC::TEXTURE_USAGE_SAMPLING_BIT |
		   RDC::TEXTURE_USAGE_STORAGE_BIT | RDC::TEXTURE_USAGE_VRS_ATTACHMENT_BIT;
}

float RenderSceneBuffersRD::get_luminance_multiplier() const
{
	// On mobile renderer when not using HDR2D we need to scale HDR values by two
	// to fit 0-2 range color values into a UNORM buffer.
	return (force_hdr || can_be_storage) ? 1.0 : 2.0;
}

RID RenderSceneBuffersRD::create_texture_from_format(const String& p_context,
	const String& p_texture_name, const RDC::TextureFormat& p_texture_format,
	RD::TextureView p_view, bool p_unique)
{
	NTKey key(p_context, p_texture_name);
	if (named_textures.has(key)) {
		return named_textures[key].second.first;
	}

	NamedTexture& named_texture = named_textures[key];
	named_texture.first.first = p_texture_format;
	named_texture.first.second = p_unique;
	named_texture.second.first = RD::texture_create(p_texture_format, p_view);
	update_sizes(named_texture);
	return named_texture.second.first;
}

RID RenderSceneBuffersRD::create_texture_view(const String& p_context,
	const String& p_texture_name, const String& p_view_name, RenderingDevice::TextureView p_view)
{
	NTKey view_key(p_context, p_view_name);
	if (named_textures.has(view_key)) {
		return named_textures[view_key].second.first;
	}

	NTKey key(p_context, p_texture_name);
	ERR_FAIL_COND_V(!named_textures.has(key), RID());

	NamedTexture& named_texture = named_textures[key];
	NamedTexture& view_texture = named_textures[view_key];
	view_texture.first.first = named_texture.first.first;
	view_texture.first.second = named_texture.first.second;
	view_texture.second.first = RD::texture_create_shared(p_view, named_texture.second.first);
	update_sizes(view_texture);
	return view_texture.second.first;
}

Transform3D RenderSceneDataRD::get_cam_transform() const { return cam_transform; }

Projection RenderSceneDataRD::get_cam_projection() const
{
	Projection correction;
	correction.set_depth_correction(flip_y);
	correction.add_jitter_offset(taa_jitter);

	return correction * cam_projection;
}

uint32_t RenderSceneDataRD::get_view_count() const { return view_count; }

Vector3 RenderSceneDataRD::get_view_eye_offset(uint32_t p_view) const
{
	ERR_FAIL_UNSIGNED_INDEX_V(p_view, view_count, Vector3());

	return view_eye_offset[p_view];
}

Projection RenderSceneDataRD::get_view_projection(uint32_t p_view) const
{
	ERR_FAIL_UNSIGNED_INDEX_V(p_view, view_count, Projection());

	Projection correction;
	correction.set_depth_correction(flip_y);
	correction.add_jitter_offset(taa_jitter);

	return correction * view_projection[p_view];
}

void RenderSceneDataRD::update_ubo(RID p_uniform_buffer, RSE::ViewportDebugDraw p_debug_mode,
	RID p_env, RID p_reflection_probe_instance, RID p_camera_attributes, bool p_pancake_shadows,
	const Size2i& p_screen_size, const Size2& p_viewport_size, const Color& p_default_bg_color,
	float p_luminance_multiplier, bool p_opaque_render_buffers, bool p_apply_alpha_multiplier)
{
	UBODATA ubo_data;
	memset(&ubo_data, 0, sizeof(UBODATA));

	// just for easy access..
	UBO& ubo = ubo_data.first;
	UBO& prev_ubo = ubo_data.second;

	Projection correction;
	correction.set_depth_correction(flip_y);
	correction.add_jitter_offset(taa_jitter);
	Projection projection = correction * cam_projection;

	// store camera into ubo
	RendererRD::MaterialStorage::store_camera(projection, ubo.projection_matrix);
	RendererRD::MaterialStorage::store_camera(projection.inverse(), ubo.inv_projection_matrix);
	RendererRD::MaterialStorage::store_transform_transposed_3x4(cam_transform, ubo.inv_view_matrix);
	RendererRD::MaterialStorage::store_transform_transposed_3x4(
		cam_transform.affine_inverse(), ubo.view_matrix);

#ifdef REAL_T_IS_DOUBLE
	RendererRD::MaterialStorage::split_double(
		-cam_transform.origin.x, &ubo.inv_view_matrix[3], &ubo.inv_view_precision[0]);
	RendererRD::MaterialStorage::split_double(
		-cam_transform.origin.y, &ubo.inv_view_matrix[7], &ubo.inv_view_precision[1]);
	RendererRD::MaterialStorage::split_double(
		-cam_transform.origin.z, &ubo.inv_view_matrix[11], &ubo.inv_view_precision[2]);
#endif

	for (uint32_t v = 0; v < view_count; v++) {
		projection = correction * view_projection[v];
		RendererRD::MaterialStorage::store_camera(projection, ubo.projection_matrix_view[v]);
		RendererRD::MaterialStorage::store_camera(
			projection.inverse(), ubo.inv_projection_matrix_view[v]);

		ubo.eye_offset[v][0] = view_eye_offset[v].x;
		ubo.eye_offset[v][1] = view_eye_offset[v].y;
		ubo.eye_offset[v][2] = view_eye_offset[v].z;
		ubo.eye_offset[v][3] = 0.0;
	}

	RendererRD::MaterialStorage::store_transform(main_cam_transform, ubo.main_cam_inv_view_matrix);

	ubo.taa_jitter[0] = taa_jitter.x;
	ubo.taa_jitter[1] = taa_jitter.y;
	ubo.taa_frame_count = taa_frame_count;

	ubo.z_far = z_far;
	ubo.z_near = z_near;

	ubo.flags = 0;

	ubo.flags |= p_pancake_shadows ? SCENE_DATA_FLAGS_USE_PANCAKE_SHADOWS : 0;

	RendererRD::MaterialStorage::store_soft_shadow_kernel(
		RendererSceneRenderRD::directional_penumbra_shadow_kernel_get(),
		ubo.directional_penumbra_shadow_kernel);
	RendererRD::MaterialStorage::store_soft_shadow_kernel(
		RendererSceneRenderRD::directional_soft_shadow_kernel_get(),
		ubo.directional_soft_shadow_kernel);
	RendererRD::MaterialStorage::store_soft_shadow_kernel(
		RendererSceneRenderRD::penumbra_shadow_kernel_get(), ubo.penumbra_shadow_kernel);
	RendererRD::MaterialStorage::store_soft_shadow_kernel(
		RendererSceneRenderRD::soft_shadow_kernel_get(), ubo.soft_shadow_kernel);
	ubo.camera_visible_layers = camera_visible_layers;
	ubo.pass_alpha_multiplier = p_opaque_render_buffers && p_apply_alpha_multiplier ? 0.0f : 1.0f;

	ubo.viewport_size[0] = p_viewport_size.x;
	ubo.viewport_size[1] = p_viewport_size.y;

	Size2 screen_pixel_size = Vector2(1.0, 1.0) / Size2(p_screen_size);
	ubo.screen_pixel_size[0] = screen_pixel_size.x;
	ubo.screen_pixel_size[1] = screen_pixel_size.y;

	ubo.shadow_atlas_pixel_size[0] = shadow_atlas_pixel_size.x;
	ubo.shadow_atlas_pixel_size[1] = shadow_atlas_pixel_size.y;

	ubo.directional_shadow_pixel_size[0] = directional_shadow_pixel_size.x;
	ubo.directional_shadow_pixel_size[1] = directional_shadow_pixel_size.y;

	ubo.radiance_pixel_size = radiance_pixel_size;
	ubo.radiance_border_size = radiance_border_size;

	ubo.reflection_atlas_border_size[0] = reflection_atlas_border_size.x;
	ubo.reflection_atlas_border_size[1] = reflection_atlas_border_size.y;

	ubo.time = time;

	ubo.directional_light_count = directional_light_count;
	ubo.dual_paraboloid_side = dual_paraboloid_side;
	ubo.opaque_prepass_threshold = opaque_prepass_threshold;
	ubo.flags |= material_uv2_mode ? SCENE_DATA_FLAGS_USE_UV2_MATERIAL : 0;
	ubo.flags |= shadow_pass ? SCENE_DATA_FLAGS_IN_SHADOW_PASS : 0;

	if (p_debug_mode == RSE::VIEWPORT_DEBUG_DRAW_UNSHADED) {
		ubo.flags |= SCENE_DATA_FLAGS_USE_AMBIENT_LIGHT;
		ubo.ambient_light_color_energy[0] = 1;
		ubo.ambient_light_color_energy[1] = 1;
		ubo.ambient_light_color_energy[2] = 1;
		ubo.ambient_light_color_energy[3] = 1.0;
	}
	else if (p_env.is_valid()) {
		RSE::EnvironmentBG env_bg = RendererSceneRender::environment_get_background(p_env);
		RSE::EnvironmentAmbientSource ambient_src =
			RendererSceneRender::environment_get_ambient_source(p_env);

		float bg_energy_multiplier =
			RendererSceneRender::environment_get_bg_energy_multiplier(p_env);

		ubo.ambient_light_color_energy[3] = bg_energy_multiplier;

		ubo.ambient_color_sky_mix =
			RendererSceneRender::environment_get_ambient_sky_contribution(p_env);

		// ambient
		if (ambient_src == RSE::ENV_AMBIENT_SOURCE_BG &&
			(env_bg == RSE::ENV_BG_CLEAR_COLOR || env_bg == RSE::ENV_BG_COLOR)) {
			Color color = env_bg == RSE::ENV_BG_CLEAR_COLOR
							  ? p_default_bg_color
							  : RendererSceneRender::environment_get_bg_color(p_env);
			color = color.srgb_to_linear();

			ubo.ambient_light_color_energy[0] = color.r * bg_energy_multiplier;
			ubo.ambient_light_color_energy[1] = color.g * bg_energy_multiplier;
			ubo.ambient_light_color_energy[2] = color.b * bg_energy_multiplier;
			ubo.flags |= SCENE_DATA_FLAGS_USE_AMBIENT_LIGHT;
		}
		else {
			float energy = RendererSceneRender::environment_get_ambient_light_energy(p_env);
			Color color = RendererSceneRender::environment_get_ambient_light(p_env);
			color = color.srgb_to_linear();
			ubo.ambient_light_color_energy[0] = color.r * energy;
			ubo.ambient_light_color_energy[1] = color.g * energy;
			ubo.ambient_light_color_energy[2] = color.b * energy;

			bool use_ambient_cubemap =
				(ambient_src == RSE::ENV_AMBIENT_SOURCE_BG && env_bg == RSE::ENV_BG_SKY) ||
				ambient_src == RSE::ENV_AMBIENT_SOURCE_SKY;
			bool use_ambient_light =
				use_ambient_cubemap || ambient_src == RSE::ENV_AMBIENT_SOURCE_COLOR;
			ubo.flags |= use_ambient_cubemap ? SCENE_DATA_FLAGS_USE_AMBIENT_CUBEMAP : 0;
			ubo.flags |= use_ambient_light ? SCENE_DATA_FLAGS_USE_AMBIENT_LIGHT : 0;
		}

		// specular
		RSE::EnvironmentReflectionSource ref_src =
			RendererSceneRender::environment_get_reflection_source(p_env);
		if ((ref_src == RSE::ENV_REFLECTION_SOURCE_BG && env_bg == RSE::ENV_BG_SKY) ||
			ref_src == RSE::ENV_REFLECTION_SOURCE_SKY) {
			ubo.flags |= SCENE_DATA_FLAGS_USE_REFLECTION_CUBEMAP;
		}

		if ((ubo.flags & SCENE_DATA_FLAGS_USE_AMBIENT_CUBEMAP) ||
			(ubo.flags & SCENE_DATA_FLAGS_USE_REFLECTION_CUBEMAP)) {
			Basis sky_transform = RendererSceneRender::environment_get_sky_orientation(p_env);
			sky_transform = sky_transform.inverse() * cam_transform.basis;
			RendererRD::MaterialStorage::store_transform_3x3(
				sky_transform, ubo.radiance_inverse_xform);
		}

		ubo.flags |=
			RendererSceneRender::environment_get_fog_enabled(p_env) ? SCENE_DATA_FLAGS_USE_FOG : 0;
		ubo.fog_density = RendererSceneRender::environment_get_fog_density(p_env);
		ubo.fog_height = RendererSceneRender::environment_get_fog_height(p_env);
		ubo.fog_height_density = RendererSceneRender::environment_get_fog_height_density(p_env);
		ubo.fog_aerial_perspective =
			RendererSceneRender::environment_get_fog_aerial_perspective(p_env);

		ubo.fog_depth_curve = RendererSceneRender::environment_get_fog_depth_curve(p_env);
		ubo.fog_depth_end = RendererSceneRender::environment_get_fog_depth_end(p_env) > 0.0
								? RendererSceneRender::environment_get_fog_depth_end(p_env)
								: ubo.z_far;
		ubo.fog_depth_begin = MIN(
			RendererSceneRender::environment_get_fog_depth_begin(p_env), ubo.fog_depth_end - 0.001);

		Color fog_color =
			RendererSceneRender::environment_get_fog_light_color(p_env).srgb_to_linear();
		float fog_energy = RendererSceneRender::environment_get_fog_light_energy(p_env);

		ubo.fog_light_color[0] = fog_color.r * fog_energy;
		ubo.fog_light_color[1] = fog_color.g * fog_energy;
		ubo.fog_light_color[2] = fog_color.b * fog_energy;

		ubo.fog_sun_scatter = RendererSceneRender::environment_get_fog_sun_scatter(p_env);
	}
	else {
		if (!(p_reflection_probe_instance.is_valid() &&
				RendererRD::LightStorage::reflection_probe_is_interior(
					p_reflection_probe_instance))) {
			ubo.flags |= SCENE_DATA_FLAGS_USE_AMBIENT_LIGHT;
			Color clear_color = p_default_bg_color;
			clear_color = clear_color.srgb_to_linear();
			ubo.ambient_light_color_energy[0] = clear_color.r;
			ubo.ambient_light_color_energy[1] = clear_color.g;
			ubo.ambient_light_color_energy[2] = clear_color.b;
			ubo.ambient_light_color_energy[3] = 1.0;
		}
	}

	if (p_camera_attributes.is_valid()) {
		ubo.emissive_exposure_normalization =
			RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
				p_camera_attributes);
		ubo.IBL_exposure_normalization = 1.0;
		if (p_env.is_valid()) {
			RID sky_rid = RendererSceneRender::environment_get_sky(p_env);
			if (sky_rid.is_valid()) {
				float current_exposure =
					RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
						p_camera_attributes) *
					RendererSceneRender::environment_get_bg_intensity(p_env) /
					p_luminance_multiplier;
				ubo.IBL_exposure_normalization =
					current_exposure /
					MAX(0.001, RendererSceneRenderRD::get_sky()->sky_get_baked_exposure(sky_rid));
			}
		}
	}
	else if (emissive_exposure_normalization > 0.0) {
		// This branch is triggered when using render_material().
		// Emissive is set outside the function.
		ubo.emissive_exposure_normalization = emissive_exposure_normalization;
		// IBL isn't used don't set it.
	}
	else {
		ubo.emissive_exposure_normalization = 1.0;
		ubo.IBL_exposure_normalization = 1.0;
	}

	bool roughness_limiter_enabled =
		p_opaque_render_buffers && RendererSceneRender::screen_space_roughness_limiter_is_active();
	ubo.flags |= roughness_limiter_enabled ? SCENE_DATA_FLAGS_USE_ROUGHNESS_LIMITER : 0;
	ubo.roughness_limiter_amount = RendererSceneRenderRD::screen_space_roughness_limiter_get_amount();
	ubo.roughness_limiter_limit = RendererSceneRenderRD::screen_space_roughness_limiter_get_limit();

	if (calculate_motion_vectors) {
		// Q : Should we make a complete copy or should we define a separate UBO with just the
		// components we need?
		memcpy(&prev_ubo, &ubo, sizeof(UBO));

		Projection prev_correction;
		prev_correction.set_depth_correction(true);
		prev_correction.add_jitter_offset(prev_taa_jitter);
		Projection prev_projection = prev_correction * prev_cam_projection;

		// store camera into ubo
		RendererRD::MaterialStorage::store_camera(prev_projection, prev_ubo.projection_matrix);
		RendererRD::MaterialStorage::store_camera(
			prev_projection.inverse(), prev_ubo.inv_projection_matrix);
		RendererRD::MaterialStorage::store_transform_transposed_3x4(
			prev_cam_transform, prev_ubo.inv_view_matrix);
		RendererRD::MaterialStorage::store_transform_transposed_3x4(
			prev_cam_transform.affine_inverse(), prev_ubo.view_matrix);

#ifdef REAL_T_IS_DOUBLE
		RendererRD::MaterialStorage::split_double(-prev_cam_transform.origin.x,
			&prev_ubo.inv_view_matrix[3], &prev_ubo.inv_view_precision[0]);
		RendererRD::MaterialStorage::split_double(-prev_cam_transform.origin.y,
			&prev_ubo.inv_view_matrix[7], &prev_ubo.inv_view_precision[1]);
		RendererRD::MaterialStorage::split_double(-prev_cam_transform.origin.z,
			&prev_ubo.inv_view_matrix[11], &prev_ubo.inv_view_precision[2]);
#endif

		for (uint32_t v = 0; v < view_count; v++) {
			prev_projection = prev_correction * view_projection[v];
			RendererRD::MaterialStorage::store_camera(
				prev_projection, prev_ubo.projection_matrix_view[v]);
			RendererRD::MaterialStorage::store_camera(
				prev_projection.inverse(), prev_ubo.inv_projection_matrix_view[v]);
		}
		prev_ubo.taa_jitter[0] = prev_taa_jitter.x;
		prev_ubo.taa_jitter[1] = prev_taa_jitter.y;
		prev_ubo.time -= time_step;
	}
	uniform_buffer = p_uniform_buffer;
	if (uniform_buffer.is_valid()) {
		RD::buffer_update(uniform_buffer, 0, sizeof(UBODATA), &ubo_data);
	}
}

RID RenderSceneDataRD::create_uniform_buffer()
{
	return RD::uniform_buffer_create(sizeof(UBODATA));
}

RID RenderSceneDataRD::get_uniform_buffer() const { return uniform_buffer; }

using namespace RendererRD;

RSE::InstanceType Utilities::get_base_type(RID p_rid)
{
	if (RendererRD::MeshStorage::owns_mesh(p_rid)) {
		return RSE::INSTANCE_MESH;
	}
	if (RendererRD::MeshStorage::owns_multimesh(p_rid)) {
		return RSE::INSTANCE_MULTIMESH;
	}
	if (RendererRD::LightStorage::owns_reflection_probe(p_rid)) {
		return RSE::INSTANCE_REFLECTION_PROBE;
	}
	if (RendererRD::TextureStorage::owns_decal(p_rid)) {
		return RSE::INSTANCE_DECAL;
	}
	if (RendererRD::GI::owns_voxel_gi(p_rid)) {
		return RSE::INSTANCE_VOXEL_GI;
	}
	if (RendererRD::LightStorage::owns_light(p_rid)) {
		return RSE::INSTANCE_LIGHT;
	}
	if (RendererRD::LightStorage::owns_lightmap(p_rid)) {
		return RSE::INSTANCE_LIGHTMAP;
	}
	if (RendererRD::ParticlesStorage::owns_particles(p_rid)) {
		return RSE::INSTANCE_PARTICLES;
	}
	if (RendererRD::ParticlesStorage::owns_particles_collision(p_rid)) {
		return RSE::INSTANCE_PARTICLES_COLLISION;
	}
	if (RendererRD::Fog::owns_fog_volume(p_rid)) {
		return RSE::INSTANCE_FOG_VOLUME;
	}
	if (owns_visibility_notifier(p_rid)) {
		return RSE::INSTANCE_VISIBLITY_NOTIFIER;
	}

	return RSE::INSTANCE_NONE;
}

bool Utilities::free(RID p_rid)
{
	if (ParticlesStorage::is_initialized() && ParticlesStorage::owns_particles(p_rid)) {
		ParticlesStorage::free(p_rid);
		return true;
	}
	if (ParticlesStorage::is_initialized() && ParticlesStorage::owns_particles_collision(p_rid)) {
		ParticlesStorage::particles_collision_free(p_rid);
		return true;
	}
	if (ParticlesStorage::is_initialized() && ParticlesStorage::owns_particles_collision_instance(p_rid)) {
		ParticlesStorage::particles_collision_instance_free(p_rid);
		return true;
	}
	if (RendererRD::LightStorage::free(p_rid)) {
		return true;
	}
	else if (RendererRD::MaterialStorage::free(p_rid)) {
		return true;
	}
	else if (RendererRD::MeshStorage::free(p_rid)) {
		return true;
	}
	else if (RendererRD::ParticlesStorage::free(p_rid)) {
		return true;
	}
	else if (RendererRD::TextureStorage::free(p_rid)) {
		return true;
	}
	else if (RendererRD::GI::owns_voxel_gi(p_rid)) {
		RendererRD::GI::voxel_gi_free(p_rid);
		return true;
	}
	else if (RendererRD::Fog::owns_fog_volume(p_rid)) {
		RendererRD::Fog::fog_volume_free(p_rid);
		return true;
	}
	else if (owns_visibility_notifier(p_rid)) {
		visibility_notifier_free(p_rid);
		return true;
	}
	else {
		return false;
	}
}

void Utilities::base_update_dependency(RID p_base, DependencyTracker* p_instance)
{
	if (MeshStorage::owns_mesh(p_base)) {
		Dependency* dependency = MeshStorage::mesh_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (MeshStorage::owns_multimesh(p_base)) {
		Dependency* dependency = MeshStorage::multimesh_get_dependency(p_base);
		p_instance->update_dependency(dependency);

		RID mesh = MeshStorage::_multimesh_get_mesh(p_base);
		if (mesh.is_valid()) {
			base_update_dependency(mesh, p_instance);
		}
	}
	else if (LightStorage::owns_reflection_probe(p_base)) {
		Dependency* dependency = LightStorage::reflection_probe_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (TextureStorage::owns_decal(p_base)) {
		Dependency* dependency = TextureStorage::decal_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (GI::owns_voxel_gi(p_base)) {
		Dependency* dependency = GI::voxel_gi_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (LightStorage::owns_lightmap(p_base)) {
		Dependency* dependency = LightStorage::lightmap_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (LightStorage::owns_light(p_base)) {
		Dependency* dependency = LightStorage::light_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (ParticlesStorage::owns_particles(p_base)) {
		Dependency* dependency =
			ParticlesStorage::particles_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (ParticlesStorage::owns_particles_collision(p_base)) {
		Dependency* dependency =
			ParticlesStorage::particles_collision_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (Fog::owns_fog_volume(p_base)) {
		Dependency* dependency = Fog::fog_volume_get_dependency(p_base);
		p_instance->update_dependency(dependency);
	}
	else if (owns_visibility_notifier(p_base)) {
		VisibilityNotifier* vn = get_visibility_notifier(p_base);
		p_instance->update_dependency(&vn->second);
	}
}

RID Utilities::visibility_notifier_allocate() { return visibility_notifier_owner.allocate_rid(); }

void Utilities::visibility_notifier_initialize(RID p_notifier)
{
	visibility_notifier_owner.initialize_rid(p_notifier, VisibilityNotifier());
}

void Utilities::visibility_notifier_free(RID p_notifier)
{
	VisibilityNotifier* vn = visibility_notifier_owner.get_or_null(p_notifier);
	vn->second.deleted_notify(p_notifier);
	visibility_notifier_owner.free(p_notifier);
}

void Utilities::visibility_notifier_set_aabb(RID p_notifier, const AABB& p_aabb)
{
	VisibilityNotifier* vn = visibility_notifier_owner.get_or_null(p_notifier);
	ERR_FAIL_NULL(vn);
	vn->first = p_aabb;
	vn->second.changed_notify(Dependency::DEPENDENCY_CHANGED_AABB);
}

AABB Utilities::visibility_notifier_get_aabb(RID p_notifier)
{
	const VisibilityNotifier* vn = visibility_notifier_owner.get_or_null(p_notifier);
	ERR_FAIL_NULL_V(vn, AABB());
	return vn->first;
}

void Utilities::capture_timestamps_begin() { RD::capture_timestamp("Frame Begin"); }

void Utilities::capture_timestamp(const String& p_name) { RD::capture_timestamp(p_name); }

uint32_t Utilities::get_captured_timestamps_count() { return RD::get_captured_timestamps_count(); }

uint64_t Utilities::get_captured_timestamps_frame() { return RD::get_captured_timestamps_frame(); }

uint64_t Utilities::get_captured_timestamp_gpu_time(uint32_t p_index)
{
	return RD::get_captured_timestamp_gpu_time(p_index);
}

uint64_t Utilities::get_captured_timestamp_cpu_time(uint32_t p_index)
{
	return RD::get_captured_timestamp_cpu_time(p_index);
}

String Utilities::get_captured_timestamp_name(uint32_t p_index)
{
	return RD::get_captured_timestamp_name(p_index);
}

void Utilities::update_dirty_resources()
{
	MaterialStorage::_update_global_shader_uniforms(); // must do before materials, so it can queue
													   // them for update
	MaterialStorage::_update_queued_materials();
	MeshStorage::_update_dirty_multimeshes();
	MeshStorage::_update_dirty_skeletons();
	TextureStorage::update_decal_atlas();
	TextureStorage::update_area_light_atlas();
}

bool Utilities::has_os_feature(const String& p_feature)
{
	if (!RD::data) {
		return false;
	}

	if (p_feature == "rgtc" &&
		RD::texture_is_format_supported_for_usage(
			RDC::DATA_FORMAT_BC5_UNORM_BLOCK, RDC::TEXTURE_USAGE_SAMPLING_BIT)) {
		return true;
	}

#if !defined(ANDROID_ENABLED) && !defined(APPLE_EMBEDDED_ENABLED)
	// Some Android devices report support for S3TC but we don't expect that and don't export the
	// textures. This could be fixed but so few devices support it that it doesn't seem useful (and
	// makes bigger APKs). For good measure we do the same hack for iOS, just in case.
	if (p_feature == "s3tc" &&
		RD::texture_is_format_supported_for_usage(
			RDC::DATA_FORMAT_BC1_RGB_UNORM_BLOCK, RDC::TEXTURE_USAGE_SAMPLING_BIT)) {
		return true;
	}
#endif

	if (p_feature == "bptc" &&
		RD::texture_is_format_supported_for_usage(
			RDC::DATA_FORMAT_BC7_UNORM_BLOCK, RDC::TEXTURE_USAGE_SAMPLING_BIT)) {
		return true;
	}

	if (p_feature == "etc2" &&
		RD::texture_is_format_supported_for_usage(
			RDC::DATA_FORMAT_ETC2_R8G8B8_UNORM_BLOCK, RDC::TEXTURE_USAGE_SAMPLING_BIT)) {
		return true;
	}

	if (p_feature == "astc" &&
		RD::texture_is_format_supported_for_usage(
			RDC::DATA_FORMAT_ASTC_4x4_UNORM_BLOCK, RDC::TEXTURE_USAGE_SAMPLING_BIT)) {
		return true;
	}

	if (p_feature == "astc_hdr" &&
		RD::texture_is_format_supported_for_usage(
			RDC::DATA_FORMAT_ASTC_4x4_SFLOAT_BLOCK, RDC::TEXTURE_USAGE_SAMPLING_BIT)) {
		return true;
	}

	return false;
}

void Utilities::update_memory_info()
{
	texture_mem_cache = RenderingDevice::get_memory_usage(RenderingDevice::MEMORY_TEXTURES);
	buffer_mem_cache = RenderingDevice::get_memory_usage(RenderingDevice::MEMORY_BUFFERS);
	total_mem_cache = RenderingDevice::get_memory_usage(RenderingDevice::MEMORY_TOTAL);
}

uint64_t Utilities::get_rendering_info(RSE::RenderingInfo p_info)
{
	if (p_info == RSE::RENDERING_INFO_TEXTURE_MEM_USED) {
		return texture_mem_cache;
	}
	else if (p_info == RSE::RENDERING_INFO_BUFFER_MEM_USED) {
		return buffer_mem_cache;
	}
	else if (p_info == RSE::RENDERING_INFO_VIDEO_MEM_USED) {
		return total_mem_cache;
	}
	return 0;
}

String Utilities::get_video_adapter_name() { return RenderingDevice::get_device_name(); }

String Utilities::get_video_adapter_vendor() { return RenderingDevice::get_device_vendor_name(); }

RenderingDeviceEnums::DeviceType Utilities::get_video_adapter_type()
{
	return RenderingDevice::get_device_type();
}

String Utilities::get_video_adapter_api_version()
{
	return RenderingDevice::get_device_api_version();
}

Size2i Utilities::get_maximum_viewport_size()
{
	int max_x = RenderingDevice::limit_get(RDC::LIMIT_MAX_VIEWPORT_DIMENSIONS_X);
	int max_y = RenderingDevice::limit_get(RDC::LIMIT_MAX_VIEWPORT_DIMENSIONS_Y);
	return Size2i(max_x, max_y);
}

uint32_t Utilities::get_maximum_shader_varyings()
{
	return RenderingDevice::limit_get(RDC::LIMIT_MAX_SHADER_VARYINGS);
}

uint64_t Utilities::get_maximum_uniform_buffer_size()
{
	return RenderingDevice::limit_get(RDC::LIMIT_MAX_UNIFORM_BUFFER_SIZE);
}

void RendererRD::Utilities::visibility_notifier_call(
	RID p_notifier, bool p_enter_call, bool p_deferred)
{
}

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"
#include "main/splash.gen.h"
#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

using namespace RendererSceneRenderImplementation;

#define PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION 1

#define FADE_ALPHA_PASS_THRESHOLD 0.999

void RenderForwardClustered::RenderBufferDataForwardClustered::ensure_specular()
{
	ERR_FAIL_NULL(render_buffers);

	if (!render_buffers->has_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR)) {
		bool msaa = render_buffers->get_msaa_3d() != RSE::VIEWPORT_MSAA_DISABLED;
		render_buffers->create_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR,
			get_specular_format(),
			get_specular_usage_bits(msaa, false, render_buffers->get_can_be_storage()));
		if (msaa) {
			render_buffers->create_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_SPECULAR_MSAA,
				get_specular_format(),
				get_specular_usage_bits(false, msaa, render_buffers->get_can_be_storage()),
				render_buffers->get_texture_samples());
		}
	}
}

void RenderForwardClustered::RenderBufferDataForwardClustered::ensure_normal_roughness_texture()
{
	ERR_FAIL_NULL(render_buffers);

	if (!render_buffers->has_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS)) {
		bool msaa = render_buffers->get_msaa_3d() != RSE::VIEWPORT_MSAA_DISABLED;
		render_buffers->create_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS,
			get_normal_roughness_format(),
			get_normal_roughness_usage_bits(msaa, false, render_buffers->get_can_be_storage()));
		if (msaa) {
			render_buffers->create_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_NORMAL_ROUGHNESS_MSAA,
				get_normal_roughness_format(),
				get_normal_roughness_usage_bits(false, msaa, render_buffers->get_can_be_storage()),
				render_buffers->get_texture_samples());
		}
	}
}

void RenderForwardClustered::RenderBufferDataForwardClustered::ensure_voxelgi()
{
	ERR_FAIL_NULL(render_buffers);

	if (!render_buffers->has_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI)) {
		bool msaa = render_buffers->get_msaa_3d() != RSE::VIEWPORT_MSAA_DISABLED;
		render_buffers->create_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI,
			get_voxelgi_format(),
			get_voxelgi_usage_bits(msaa, false, render_buffers->get_can_be_storage()));
		if (msaa) {
			render_buffers->create_texture(RB_SCOPE_FORWARD_CLUSTERED, RB_TEX_VOXEL_GI_MSAA,
				get_voxelgi_format(),
				get_voxelgi_usage_bits(false, msaa, render_buffers->get_can_be_storage()),
				render_buffers->get_texture_samples());
		}
	}
}

void RenderForwardClustered::RenderBufferDataForwardClustered::ensure_fsr2(
	RendererRD::FSR2Effect* p_effect)
{
	if (fsr2_context == nullptr) {
		fsr2_context = p_effect->create_context(
			render_buffers->get_internal_size(), render_buffers->get_target_size());
	}
}

#ifdef METAL_MFXTEMPORAL_ENABLED
bool RenderForwardClustered::RenderBufferDataForwardClustered::ensure_mfx_temporal(
	RendererRD::MFXTemporalEffect* p_effect)
{
	if (mfx_temporal_context == nullptr) {
		RendererRD::MFXTemporalEffect::CreateParams params(
			{{render_buffers->get_internal_size(), render_buffers->get_target_size()}, render_buffers->get_internal_size()},
			{render_buffers->get_base_data_format(),
				render_buffers->get_depth_format(false, false, render_buffers->get_can_be_storage()),
				render_buffers->get_velocity_format(),
				render_buffers->get_base_data_format(),
				render_buffers->get_base_data_format()});
		mfx_temporal_context = p_effect->create_context(params);
		return true;
	}
	return false;
}
#endif

void RenderForwardClustered::RenderBufferDataForwardClustered::free_data()
{
	// JIC, should already have been cleared
	if (render_buffers) {
		render_buffers->clear_context(RB_SCOPE_FORWARD_CLUSTERED);
		render_buffers->clear_context(RB_SCOPE_SSDS);
		render_buffers->clear_context(RB_SCOPE_SSIL);
		render_buffers->clear_context(RB_SCOPE_SSAO);
		render_buffers->clear_context(RB_SCOPE_SSR);
	}

	if (cluster_builder) {
		memdelete(cluster_builder);
		cluster_builder = nullptr;
	}

	if (fsr2_context) {
		memdelete(fsr2_context);
		fsr2_context = nullptr;
	}

#ifdef METAL_MFXTEMPORAL_ENABLED
	if (mfx_temporal_context) {
		mfx_temporal_context->release();
		mfx_temporal_context = nullptr;
	}
#endif

	if (!render_sdfgi_uniform_set.is_null() && RD::uniform_set_is_valid(render_sdfgi_uniform_set)) {
		RD::free_rid(render_sdfgi_uniform_set);
	}
}

void RenderForwardClustered::RenderBufferDataForwardClustered::configure(
	RenderSceneBuffersRD* p_render_buffers)
{
	if (render_buffers) {
		// JIC
		free_data();
	}

	render_buffers = p_render_buffers;
	ERR_FAIL_NULL(render_buffers);

	if (cluster_builder == nullptr) {
		cluster_builder = memnew(ClusterBuilderRD);
	}
	cluster_builder->set_shared(
		RenderForwardClustered::get_cluster_builder_shared());

	RID sampler = RendererRD::MaterialStorage::sampler_rd_get_default(
		RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
	// Note: Color and depth buffer is only used for our debug mode, we don't support stereo
	// rendering for this.
	cluster_builder->setup(p_render_buffers->get_internal_size(),
		p_render_buffers->get_max_cluster_elements(), p_render_buffers->get_depth_texture(0),
		sampler, p_render_buffers->get_internal_texture(0));
}

RID RenderForwardClustered::RenderBufferDataForwardClustered::get_color_only_fb()
{
	ERR_FAIL_NULL_V(render_buffers, RID());

	bool use_msaa = render_buffers->get_msaa_3d() != RSE::VIEWPORT_MSAA_DISABLED;

	RID color = use_msaa ? render_buffers->get_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA)
						 : render_buffers->get_internal_texture();
	RID depth = use_msaa ? render_buffers->get_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA)
						 : render_buffers->get_depth_texture();

	if (render_buffers->has_texture(RB_SCOPE_VRS, RB_TEXTURE)) {
		RID vrs_texture = render_buffers->get_texture(RB_SCOPE_VRS, RB_TEXTURE);
		return FramebufferCacheRD::get_cache_multiview(
			render_buffers->get_view_count(), color, depth, vrs_texture);
	}
	else {
		return FramebufferCacheRD::get_cache_multiview(
			render_buffers->get_view_count(), color, depth);
	}
}

RID RenderForwardClustered::RenderBufferDataForwardClustered::get_color_pass_fb(
	uint32_t p_color_pass_flags)
{
	ERR_FAIL_NULL_V(render_buffers, RID());
	bool use_msaa = render_buffers->get_msaa_3d() != RSE::VIEWPORT_MSAA_DISABLED;

	int v_count =
		(p_color_pass_flags & COLOR_PASS_FLAG_MULTIVIEW) ? render_buffers->get_view_count() : 1;
	RID color = use_msaa ? render_buffers->get_texture(RB_SCOPE_BUFFERS, RB_TEX_COLOR_MSAA)
						 : render_buffers->get_internal_texture();

	RID specular;
	if (p_color_pass_flags & COLOR_PASS_FLAG_SEPARATE_SPECULAR) {
		ensure_specular();
		specular = render_buffers->get_texture(
			RB_SCOPE_FORWARD_CLUSTERED, use_msaa ? RB_TEX_SPECULAR_MSAA : RB_TEX_SPECULAR);
	}

	RID velocity_buffer;
	if (p_color_pass_flags & COLOR_PASS_FLAG_MOTION_VECTORS) {
		render_buffers->ensure_velocity();
		velocity_buffer = render_buffers->get_velocity_buffer(use_msaa);
	}

	RID depth = use_msaa ? render_buffers->get_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA)
						 : render_buffers->get_depth_texture();

	if (render_buffers->has_texture(RB_SCOPE_VRS, RB_TEXTURE)) {
		RID vrs_texture = render_buffers->get_texture(RB_SCOPE_VRS, RB_TEXTURE);
		return FramebufferCacheRD::get_cache_multiview(
			v_count, color, specular, velocity_buffer, depth, vrs_texture);
	}
	else {
		return FramebufferCacheRD::get_cache_multiview(
			v_count, color, specular, velocity_buffer, depth);
	}
}

RID RenderForwardClustered::RenderBufferDataForwardClustered::get_depth_fb(
	DepthFrameBufferType p_type)
{
	ERR_FAIL_NULL_V(render_buffers, RID());
	bool use_msaa = render_buffers->get_msaa_3d() != RSE::VIEWPORT_MSAA_DISABLED;

	RID depth = use_msaa ? render_buffers->get_texture(RB_SCOPE_BUFFERS, RB_TEX_DEPTH_MSAA)
						 : render_buffers->get_depth_texture();

	switch (p_type) {
	case DEPTH_FB: {
		return FramebufferCacheRD::get_cache_multiview(render_buffers->get_view_count(), depth);
	} break;
	case DEPTH_FB_ROUGHNESS: {
		ensure_normal_roughness_texture();

		RID normal_roughness_buffer = render_buffers->get_texture(RB_SCOPE_FORWARD_CLUSTERED,
			use_msaa ? RB_TEX_NORMAL_ROUGHNESS_MSAA : RB_TEX_NORMAL_ROUGHNESS);

		return FramebufferCacheRD::get_cache_multiview(
			render_buffers->get_view_count(), depth, normal_roughness_buffer);
	} break;
	case DEPTH_FB_ROUGHNESS_VOXELGI: {
		ensure_normal_roughness_texture();
		ensure_voxelgi();

		RID normal_roughness_buffer = render_buffers->get_texture(RB_SCOPE_FORWARD_CLUSTERED,
			use_msaa ? RB_TEX_NORMAL_ROUGHNESS_MSAA : RB_TEX_NORMAL_ROUGHNESS);
		RID voxelgi_buffer = render_buffers->get_texture(
			RB_SCOPE_FORWARD_CLUSTERED, use_msaa ? RB_TEX_VOXEL_GI_MSAA : RB_TEX_VOXEL_GI);

		return FramebufferCacheRD::get_cache_multiview(
			render_buffers->get_view_count(), depth, normal_roughness_buffer, voxelgi_buffer);
	} break;
	default: {
		ERR_FAIL_V(RID());
	} break;
	}
}

RID RenderForwardClustered::RenderBufferDataForwardClustered::get_specular_only_fb()
{
	bool use_msaa = render_buffers->get_msaa_3d() != RSE::VIEWPORT_MSAA_DISABLED;

	RID specular = render_buffers->get_texture(
		RB_SCOPE_FORWARD_CLUSTERED, use_msaa ? RB_TEX_SPECULAR_MSAA : RB_TEX_SPECULAR);

	return FramebufferCacheRD::get_cache_multiview(render_buffers->get_view_count(), specular);
}

RID RenderForwardClustered::RenderBufferDataForwardClustered::get_velocity_only_fb()
{
	bool use_msaa = render_buffers->get_msaa_3d() != RSE::VIEWPORT_MSAA_DISABLED;

	RID velocity = render_buffers->get_texture(
		RB_SCOPE_BUFFERS, use_msaa ? RB_TEX_VELOCITY_MSAA : RB_TEX_VELOCITY);

	return FramebufferCacheRD::get_cache_multiview(render_buffers->get_view_count(), velocity);
}

RDC::DataFormat RenderForwardClustered::RenderBufferDataForwardClustered::get_specular_format()
{
	return RDC::DATA_FORMAT_R16G16B16A16_SFLOAT;
}

uint32_t RenderForwardClustered::RenderBufferDataForwardClustered::get_specular_usage_bits(
	bool p_resolve, bool p_msaa, bool p_storage)
{
	return RenderSceneBuffersRD::get_color_usage_bits(p_resolve, p_msaa, p_storage);
}

RDC::DataFormat
RenderForwardClustered::RenderBufferDataForwardClustered::get_normal_roughness_format()
{
	return RDC::DATA_FORMAT_R8G8B8A8_UNORM;
}

uint32_t RenderForwardClustered::RenderBufferDataForwardClustered::get_normal_roughness_usage_bits(
	bool p_resolve, bool p_msaa, bool p_storage)
{
	return RenderSceneBuffersRD::get_color_usage_bits(p_resolve, p_msaa, p_storage);
}

RDC::DataFormat RenderForwardClustered::RenderBufferDataForwardClustered::get_voxelgi_format()
{
	return RDC::DATA_FORMAT_R8G8_UINT;
}

uint32_t RenderForwardClustered::RenderBufferDataForwardClustered::get_voxelgi_usage_bits(
	bool p_resolve, bool p_msaa, bool p_storage)
{
	return RenderSceneBuffersRD::get_color_usage_bits(p_resolve, p_msaa, p_storage);
}

void RenderForwardClustered::setup_render_buffer_data(Ref<RenderSceneBuffersRD> p_render_buffers)
{
	Ref<RenderBufferDataForwardClustered> rb_data;
	rb_data.instantiate();
	p_render_buffers->set_custom_data(RB_SCOPE_FORWARD_CLUSTERED, rb_data);

	Ref<RendererRD::GI::RenderBuffersGI> rbgi;
	rbgi.instantiate();
	p_render_buffers->set_custom_data(RB_SCOPE_GI, rbgi);
}

bool RenderForwardClustered::free(RID p_rid)
{
	if (RendererSceneRenderRD::free(p_rid)) {
		return true;
	}
	return false;
}

void RenderForwardClustered::update()
{
	RendererSceneRenderRD::update();
	_update_global_pipeline_data_requirements_from_project();
	_update_global_pipeline_data_requirements_from_light_storage();
}

/// RENDERING ///

template <RenderForwardClustered::PassMode p_pass_mode, uint32_t p_color_pass_flags>
void RenderForwardClustered::_render_list_template(RenderingDevice::DrawListID p_draw_list,
	RenderingDevice::FramebufferFormatID p_framebuffer_Format, RenderListParameters* p_params,
	uint32_t p_from_element, uint32_t p_to_element)
{
	RD::DrawListID draw_list = p_draw_list;
	RD::FramebufferFormatID framebuffer_format = p_framebuffer_Format;

	// global scope bindings
	RD::draw_list_bind_uniform_set(draw_list, data->render_base_uniform_set, SCENE_UNIFORM_SET);
	RD::draw_list_bind_uniform_set(
		draw_list, std::get<8>(*p_params), RENDER_PASS_UNIFORM_SET);
	RD::draw_list_bind_uniform_set(
		draw_list, SceneShaderForwardClustered::data->default_vec4_xform_uniform_set, TRANSFORMS_UNIFORM_SET);

	RID prev_material_uniform_set;

	RID prev_vertex_array_rd;
	RID prev_index_array_rd;
	RID prev_xforms_uniform_set;

	SceneShaderForwardClustered::ShaderData* shader = nullptr;
	SceneShaderForwardClustered::ShaderData* prev_shader = nullptr;
	SceneShaderForwardClustered::ShaderData::PipelineKey pipeline_key;
	uint32_t pipeline_hash = 0;
	uint32_t prev_pipeline_hash = 0;

	bool shadow_pass = (p_pass_mode == PASS_MODE_SHADOW) || (p_pass_mode == PASS_MODE_SHADOW_DP);

	SceneState::PushConstant push_constant;

	if constexpr (p_pass_mode == PASS_MODE_DEPTH_MATERIAL) {
		push_constant.uv_offset = Math::make_half_float(std::get<10>(*p_params).y) << 16;
		push_constant.uv_offset |= Math::make_half_float(std::get<10>(*p_params).x);
	}
	else {
		push_constant.uv_offset = 0;
	}

	bool should_request_redraw = false;

	for (uint32_t i = p_from_element; i < p_to_element; i++) {
		const GeometryInstanceSurfaceDataCache* surf = std::get<0>(*p_params)[i];
		const RenderElementInfo& element_info = std::get<1>(*p_params)[i];

		if (p_pass_mode == PASS_MODE_COLOR && surf->color_pass_inclusion_mask &&
			(p_color_pass_flags & surf->color_pass_inclusion_mask) == 0) {
			// Some surfaces can be repeated in multiple render lists. We exclude them from being
			// rendered on the color pass based on the features supported by the pass compared to
			// the exclusion mask.
			continue;
		}

		if (surf->owner->instance_count == 0) {
			continue;
		}

		push_constant.base_index = i + std::get<14>(*p_params);

		RID material_uniform_set;
		void* mesh_surface;

		if (shadow_pass || p_pass_mode == PASS_MODE_DEPTH) { // regular depth pass can use these too
			material_uniform_set = surf->material_uniform_set_shadow;
			shader = surf->shader_shadow;
			mesh_surface = surf->surface_shadow;

		}
		else {
#ifdef DEBUG_ENABLED
			if (unlikely(RendererSceneRenderRD::get_debug_draw_mode() ==
						 RSE::VIEWPORT_DEBUG_DRAW_LIGHTING)) {
				material_uniform_set = SceneShaderForwardClustered::data->default_material_uniform_set;
				shader = SceneShaderForwardClustered::data->default_material_shader_ptr;
			}
			else if (unlikely(RendererSceneRenderRD::get_debug_draw_mode() ==
								RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW)) {
				material_uniform_set = SceneShaderForwardClustered::data->overdraw_material_uniform_set;
				shader = SceneShaderForwardClustered::data->overdraw_material_shader_ptr;
			}
			else if (unlikely(RendererSceneRenderRD::get_debug_draw_mode() ==
								RSE::VIEWPORT_DEBUG_DRAW_PSSM_SPLITS)) {
				material_uniform_set = SceneShaderForwardClustered::data->debug_shadow_splits_material_uniform_set;
				shader = SceneShaderForwardClustered::data->debug_shadow_splits_material_shader_ptr;
			}
			else {
#endif
				material_uniform_set = surf->material_uniform_set;
				shader = surf->shader;
				surf->material->set_as_used();
#ifdef DEBUG_ENABLED
			}
#endif
			mesh_surface = surf->surface;
		}

		if (!mesh_surface) {
			continue;
		}

		// request a redraw if one of the shaders uses TIME
		if (shader->uses_time) {
			should_request_redraw = true;
		}

		// Determine the cull variant.
		SceneShaderForwardClustered::ShaderData::CullVariant cull_variant =
			SceneShaderForwardClustered::ShaderData::CULL_VARIANT_MAX;
		if constexpr (p_pass_mode == PASS_MODE_DEPTH_MATERIAL || p_pass_mode == PASS_MODE_SDF) {
			cull_variant = SceneShaderForwardClustered::ShaderData::CULL_VARIANT_DOUBLE_SIDED;
		}
		else {
			if constexpr (p_pass_mode == PASS_MODE_SHADOW || p_pass_mode == PASS_MODE_SHADOW_DP) {
				if (surf->flags &
					GeometryInstanceSurfaceDataCache::FLAG_USES_DOUBLE_SIDED_SHADOWS) {
					cull_variant =
						SceneShaderForwardClustered::ShaderData::CULL_VARIANT_DOUBLE_SIDED;
				}
			}

			if (cull_variant == SceneShaderForwardClustered::ShaderData::CULL_VARIANT_MAX) {
				bool mirror = surf->owner->mirror;
				if (std::get<3>(*p_params)) {
					mirror = !mirror;
				}

				cull_variant = mirror
								   ? SceneShaderForwardClustered::ShaderData::CULL_VARIANT_REVERSED
								   : SceneShaderForwardClustered::ShaderData::CULL_VARIANT_NORMAL;
			}
		}

		pipeline_key.primitive_type = surf->primitive;

		RID xforms_uniform_set = surf->owner->transforms_uniform_set;

		SceneShaderForwardClustered::ShaderSpecialization pipeline_specialization =
			std::get<16>(*p_params);
		pipeline_specialization.set_multimesh(
			bool(surf->owner->base_flags & INSTANCE_DATA_FLAG_MULTIMESH));
		pipeline_specialization.set_multimesh_format_2d(
			bool(surf->owner->base_flags & INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D));
		pipeline_specialization.set_multimesh_has_color(
			bool(surf->owner->base_flags & INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR));
		pipeline_specialization.set_multimesh_has_custom_data(
			bool(surf->owner->base_flags & INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA));

		if constexpr (p_pass_mode == PASS_MODE_COLOR) {
			pipeline_specialization.set_use_light_soft_shadows(uint32_t((element_info >> 8) & 1u));
			pipeline_specialization.set_use_light_projector(uint32_t((element_info >> 9) & 1u));
			pipeline_specialization.set_use_directional_soft_shadows(
				std::get<15>(*p_params));
		}

		pipeline_key.color_pass_flags = 0;

		switch (p_pass_mode) {
		case PASS_MODE_COLOR: {
			if (element_info & (1ULL << 11)) {
				pipeline_key.color_pass_flags |=
					SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_LIGHTMAP;
			}
			else {
				pipeline_specialization.set_use_forward_gi(uint32_t((element_info >> 10) & 1u));
			}

			if constexpr ((p_color_pass_flags & COLOR_PASS_FLAG_SEPARATE_SPECULAR) != 0) {
				pipeline_key.color_pass_flags |=
					SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_SEPARATE_SPECULAR;
			}

			if constexpr ((p_color_pass_flags & COLOR_PASS_FLAG_MOTION_VECTORS) != 0) {
				pipeline_key.color_pass_flags |=
					SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS;
			}

			if constexpr ((p_color_pass_flags & COLOR_PASS_FLAG_TRANSPARENT) != 0) {
				pipeline_key.color_pass_flags |=
					SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_TRANSPARENT;
			}

			if constexpr ((p_color_pass_flags & COLOR_PASS_FLAG_MULTIVIEW) != 0) {
				pipeline_key.color_pass_flags |=
					SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_MULTIVIEW;
			}

			pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_COLOR_PASS;
		} break;
		case PASS_MODE_SHADOW:
		case PASS_MODE_DEPTH: {
			pipeline_key.version =
				std::get<7>(*p_params) > 1
					? SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_MULTIVIEW
					: SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS;
		} break;
		case PASS_MODE_SHADOW_DP: {
			ERR_FAIL_COND_MSG(
				std::get<7>(*p_params) > 1, "Multiview not supported for shadow DP pass");
			pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_DP;
		} break;
		case PASS_MODE_DEPTH_NORMAL_ROUGHNESS: {
			pipeline_key.version =
				std::get<7>(*p_params) > 1
					? SceneShaderForwardClustered::
						  PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW
					: SceneShaderForwardClustered::
						  PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS;
		} break;
		case PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI: {
			pipeline_key.version =
				std::get<7>(*p_params) > 1
					? SceneShaderForwardClustered::
						  PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW
					: SceneShaderForwardClustered::
						  PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI;
		} break;
		case PASS_MODE_DEPTH_MATERIAL: {
			ERR_FAIL_COND_MSG(
				std::get<7>(*p_params) > 1, "Multiview not supported for material pass");
			pipeline_key.version =
				SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_WITH_MATERIAL;
		} break;
		case PASS_MODE_SDF: {
			// Note, SDF is prepared in world space, this shouldn't be a multiview buffer even when
			// stereoscopic rendering is used.
			ERR_FAIL_COND_MSG(std::get<7>(*p_params) > 1, "Multiview not supported for SDF pass");
			pipeline_key.version =
				SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_WITH_SDF;
		} break;
		}

		pipeline_key.framebuffer_format_id = framebuffer_format;
		pipeline_key.wireframe = std::get<9>(*p_params);
		pipeline_key.ubershader = 0;

		bool emulate_point_size = shader->uses_point_size && SceneShaderForwardClustered::data->emulate_point_size;

		const RDC::PolygonCullMode cull_mode = shader->get_cull_mode_from_cull_variant(cull_variant);
		RID vertex_array_rd;
		RID index_array_rd;
		RID pipeline_rd;
		const uint32_t ubershader_iterations = 2;
		bool pipeline_valid = false;
		for (uint32_t ubershader_idx = 0; ubershader_idx < ubershader_iterations; ubershader_idx++) {
			pipeline_key.ubershader = ubershader_idx;
			// Skeleton and blend shape.
			RD::VertexFormatID vertex_format = -1;
			bool pipeline_motion_vectors =
				pipeline_key.color_pass_flags &
				SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS;
			uint64_t input_mask = shader->get_vertex_input_mask(
				pipeline_key.version, pipeline_key.color_pass_flags, pipeline_key.ubershader);
			if (surf->owner->mesh_instance.is_valid()) {
				RendererRD::MeshStorage::mesh_instance_surface_get_vertex_arrays_and_format(
					surf->owner->mesh_instance, surf->surface_index, input_mask,
					pipeline_motion_vectors, emulate_point_size, vertex_array_rd, vertex_format);
			}
			else {
				RendererRD::MeshStorage::mesh_surface_get_vertex_arrays_and_format(mesh_surface, input_mask,
					pipeline_motion_vectors, emulate_point_size, vertex_array_rd, vertex_format);
			}

			pipeline_key.vertex_format_id = vertex_format;

			if (pipeline_key.ubershader) {
				pipeline_key.shader_specialization = {};
				pipeline_key.cull_mode = RDC::POLYGON_CULL_DISABLED;
			}
			else {
				pipeline_key.shader_specialization = pipeline_specialization;
				pipeline_key.cull_mode = cull_mode;
			}

			pipeline_hash = pipeline_key.hash();

			if (shader != prev_shader || pipeline_hash != prev_pipeline_hash) {
				RSE::PipelineSource pipeline_source = pipeline_key.ubershader
					? RSE::PIPELINE_SOURCE_DRAW
					: RSE::PIPELINE_SOURCE_SPECIALIZATION;
				pipeline_rd = shader->pipeline_hash_map.get_pipeline(
					pipeline_key, pipeline_hash, true, pipeline_source);

				if (pipeline_rd.is_valid()) {
					pipeline_valid = true;
					prev_shader = shader;
					prev_pipeline_hash = pipeline_hash;
					break;
				}
			}
			else {
				// The same pipeline is bound already.
				pipeline_valid = true;
				break;
			}
		}

		if (pipeline_valid) {
			if (!emulate_point_size) {
				index_array_rd = RendererRD::MeshStorage::mesh_surface_get_index_array(
					mesh_surface, uint32_t(element_info & 0xFFu));
			}
			else {
				index_array_rd = RID();
			}

			if (prev_vertex_array_rd != vertex_array_rd) {
				RD::draw_list_bind_vertex_array(draw_list, vertex_array_rd);
				prev_vertex_array_rd = vertex_array_rd;
			}

			if (prev_index_array_rd != index_array_rd) {
				if (index_array_rd.is_valid()) {
					RD::draw_list_bind_index_array(draw_list, index_array_rd);
				}
				prev_index_array_rd = index_array_rd;
			}

			if (!pipeline_rd.is_null()) {
				RD::draw_list_bind_render_pipeline(draw_list, pipeline_rd);
			}

			if (xforms_uniform_set.is_valid() && prev_xforms_uniform_set != xforms_uniform_set) {
				RD::draw_list_bind_uniform_set(
					draw_list, xforms_uniform_set, TRANSFORMS_UNIFORM_SET);
				prev_xforms_uniform_set = xforms_uniform_set;
			}

			if (material_uniform_set != prev_material_uniform_set) {
				// Update uniform set.
				if (material_uniform_set.is_valid() &&
					RD::uniform_set_is_valid(
						material_uniform_set)) { // Material may not have a uniform set.
					RD::draw_list_bind_uniform_set(
						draw_list, material_uniform_set, MATERIAL_UNIFORM_SET);
				}

				prev_material_uniform_set = material_uniform_set;
			}

			if (surf->owner->base_flags & INSTANCE_DATA_FLAG_PARTICLES) {
				RendererRD::ParticlesStorage::particles_get_instance_buffer_motion_vectors_offsets(
					surf->owner->data->base, push_constant.multimesh_motion_vectors_current_offset,
					push_constant.multimesh_motion_vectors_previous_offset);
			}
			else if (surf->owner->base_flags & INSTANCE_DATA_FLAG_MULTIMESH) {
				RendererRD::MeshStorage::_multimesh_get_motion_vectors_offsets(surf->owner->data->base,
					push_constant.multimesh_motion_vectors_current_offset,
					push_constant.multimesh_motion_vectors_previous_offset);
			}
			else {
				push_constant.multimesh_motion_vectors_current_offset = 0;
				push_constant.multimesh_motion_vectors_previous_offset = 0;
			}

			size_t push_constant_size = 0;
			if (pipeline_key.ubershader) {
				push_constant_size = sizeof(SceneState::PushConstant);
				push_constant.ubershader.first = pipeline_specialization;
				push_constant.ubershader.second = uint32_t(cull_mode) & 0x3u;
			}
			else {
				push_constant_size =
					sizeof(SceneState::PushConstant) - sizeof(SceneState::PushConstantUbershader);
			}

			RD::draw_list_set_push_constant(draw_list, &push_constant, push_constant_size);

			uint32_t instance_count =
				surf->owner->instance_count > 1 ? surf->owner->instance_count : uint32_t(element_info >> 32);
			if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_PARTICLE_TRAILS) {
				instance_count /= surf->owner->trail_steps;
			}

			bool indirect = bool(surf->owner->base_flags & INSTANCE_DATA_FLAG_MULTIMESH_INDIRECT);

			if (emulate_point_size) {
				if (indirect) {
					WARN_PRINT("Indirect draws are not supported when emulating point size.");
				}
				RD::draw_list_draw(draw_list, false,
					RendererRD::MeshStorage::mesh_surface_get_vertex_count(mesh_surface), instance_count * 6);
			}
			else if (indirect) {
				RD::draw_list_draw_indirect(draw_list, index_array_rd.is_valid(),
					RendererRD::MeshStorage::_multimesh_get_command_buffer_rd_rid(surf->owner->data->base),
					surf->surface_index * sizeof(uint32_t) *
						RendererRD::MeshStorage::INDIRECT_MULTIMESH_COMMAND_STRIDE,
					1, 0);
			}
			else {
				RD::draw_list_draw(draw_list, index_array_rd.is_valid(), instance_count);
			}
		}

		i += uint32_t(element_info >> 32) - 1; // skip equal elements
	}

	// Make the actual redraw request
	if (should_request_redraw) {
		Renderer::redraw_request();
	}
}

void RenderForwardClustered::_render_list(RenderingDevice::DrawListID p_draw_list,
	RenderingDevice::FramebufferFormatID p_framebuffer_Format, RenderListParameters* p_params,
	uint32_t p_from_element, uint32_t p_to_element)
{
	// use template for faster performance (pass mode comparisons are inlined)

	switch (std::get<4>(*p_params)) {
#define VALID_FLAG_COMBINATION(f)                                                                  \
	case f: {                                                                                      \
		_render_list_template<PASS_MODE_COLOR, f>(                                                 \
			p_draw_list, p_framebuffer_Format, p_params, p_from_element, p_to_element);            \
	} break;

	case PASS_MODE_COLOR: {
		switch (std::get<5>(*p_params)) {
			VALID_FLAG_COMBINATION(0);
			VALID_FLAG_COMBINATION(COLOR_PASS_FLAG_TRANSPARENT);
			VALID_FLAG_COMBINATION(COLOR_PASS_FLAG_TRANSPARENT | COLOR_PASS_FLAG_MULTIVIEW);
			VALID_FLAG_COMBINATION(COLOR_PASS_FLAG_TRANSPARENT | COLOR_PASS_FLAG_MOTION_VECTORS);
			VALID_FLAG_COMBINATION(COLOR_PASS_FLAG_SEPARATE_SPECULAR);
			VALID_FLAG_COMBINATION(COLOR_PASS_FLAG_SEPARATE_SPECULAR | COLOR_PASS_FLAG_MULTIVIEW);
			VALID_FLAG_COMBINATION(
				COLOR_PASS_FLAG_SEPARATE_SPECULAR | COLOR_PASS_FLAG_MOTION_VECTORS);
			VALID_FLAG_COMBINATION(COLOR_PASS_FLAG_MULTIVIEW);
			VALID_FLAG_COMBINATION(COLOR_PASS_FLAG_MULTIVIEW | COLOR_PASS_FLAG_MOTION_VECTORS);
			VALID_FLAG_COMBINATION(COLOR_PASS_FLAG_MOTION_VECTORS);
			VALID_FLAG_COMBINATION(COLOR_PASS_FLAG_SEPARATE_SPECULAR | COLOR_PASS_FLAG_MULTIVIEW |
								   COLOR_PASS_FLAG_MOTION_VECTORS);
			VALID_FLAG_COMBINATION(COLOR_PASS_FLAG_TRANSPARENT | COLOR_PASS_FLAG_MULTIVIEW |
								   COLOR_PASS_FLAG_MOTION_VECTORS);
		default: {
			ERR_FAIL_MSG("Invalid color pass flag combination " + itos(std::get<5>(*p_params)));
		}
		}

	} break;
	case PASS_MODE_SHADOW: {
		_render_list_template<PASS_MODE_SHADOW>(
			p_draw_list, p_framebuffer_Format, p_params, p_from_element, p_to_element);
	} break;
	case PASS_MODE_SHADOW_DP: {
		_render_list_template<PASS_MODE_SHADOW_DP>(
			p_draw_list, p_framebuffer_Format, p_params, p_from_element, p_to_element);
	} break;
	case PASS_MODE_DEPTH: {
		_render_list_template<PASS_MODE_DEPTH>(
			p_draw_list, p_framebuffer_Format, p_params, p_from_element, p_to_element);
	} break;
	case PASS_MODE_DEPTH_NORMAL_ROUGHNESS: {
		_render_list_template<PASS_MODE_DEPTH_NORMAL_ROUGHNESS>(
			p_draw_list, p_framebuffer_Format, p_params, p_from_element, p_to_element);
	} break;
	case PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI: {
		_render_list_template<PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI>(
			p_draw_list, p_framebuffer_Format, p_params, p_from_element, p_to_element);
	} break;
	case PASS_MODE_DEPTH_MATERIAL: {
		_render_list_template<PASS_MODE_DEPTH_MATERIAL>(
			p_draw_list, p_framebuffer_Format, p_params, p_from_element, p_to_element);
	} break;
	case PASS_MODE_SDF: {
		_render_list_template<PASS_MODE_SDF>(
			p_draw_list, p_framebuffer_Format, p_params, p_from_element, p_to_element);
	} break;
	default: {
		// Unknown pass mode.
	} break;
	}
}

void RenderForwardClustered::SceneState::grow_instance_buffer(
	RenderListType p_render_list, uint32_t p_req_element_count, bool p_append)
{
	if (p_req_element_count > 0) {
		if (instance_buffer[p_render_list].get_size(0u) <
			p_req_element_count * sizeof(SceneState::InstanceData)) {
			instance_buffer[p_render_list].uninit();
			uint32_t new_size = Math::nearest_power_of_2_templated(
				MAX(uint64_t(INSTANCE_DATA_BUFFER_MIN_SIZE), p_req_element_count));
			instance_buffer[p_render_list].set_storage_size(
				0u, new_size * sizeof(SceneState::InstanceData));
			curr_gpu_ptr[p_render_list] = nullptr;
		}

		const bool must_remap = instance_buffer[p_render_list].prepare_for_map(p_append);
		if (must_remap) {
			curr_gpu_ptr[p_render_list] = nullptr;
		}
	}
}

void RenderForwardClustered::_fill_instance_data(RenderListType p_render_list, int* p_render_info,
	uint32_t p_offset, int32_t p_max_elements, bool p_update_buffer)
{
	RenderList* rl = &data->render_list[p_render_list];
	uint32_t element_total = p_max_elements >= 0 ? uint32_t(p_max_elements) : rl->elements.size();

	rl->element_info.resize(p_offset + element_total);

	// If p_offset == 0, grow_instance_buffer resets and increment the buffer.
	// If this behavior ever changes, _render_shadow_begin may need to change.
	data->scene_state.grow_instance_buffer(p_render_list, p_offset + element_total, p_offset != 0u);
	if (!data->scene_state.curr_gpu_ptr[p_render_list] && element_total > 0u) {
		// The old buffer was replaced for another larger one. We must start copying from scratch.
		element_total += p_offset;
		p_offset = 0u;
		data->scene_state.curr_gpu_ptr[p_render_list] = reinterpret_cast<SceneState::InstanceData*>(
			data->scene_state.instance_buffer[p_render_list].map_raw_for_upload(0u));
	}

	if (p_render_info) {
		p_render_info[RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME] += element_total;
	}

	uint32_t repeats = 0;
	GeometryInstanceSurfaceDataCache* prev_surface = nullptr;
	for (uint32_t i = 0; i < element_total; i++) {
		GeometryInstanceSurfaceDataCache* surface = rl->elements[i + p_offset];
		GeometryInstanceForwardClustered* inst = surface->owner;

		SceneState::InstanceData instance_data;

		if (likely(inst->store_transform_cache)) {
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				inst->transform, instance_data.transform);
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				inst->prev_transform, instance_data.prev_transform);

#ifdef REAL_T_IS_DOUBLE
			// Split the origin into two components, the float approximation and the missing
			// precision. In the shader we will combine these back together to restore the lost
			// precision.
			RendererRD::MaterialStorage::split_double(inst->transform.origin.x,
				&instance_data.transform[3], &instance_data.model_precision[0]);
			RendererRD::MaterialStorage::split_double(inst->transform.origin.y,
				&instance_data.transform[7], &instance_data.model_precision[1]);
			RendererRD::MaterialStorage::split_double(inst->transform.origin.z,
				&instance_data.transform[11], &instance_data.model_precision[2]);
			RendererRD::MaterialStorage::split_double(inst->prev_transform.origin.x,
				&instance_data.prev_transform[3], &instance_data.prev_model_precision[0]);
			RendererRD::MaterialStorage::split_double(inst->prev_transform.origin.y,
				&instance_data.prev_transform[7], &instance_data.prev_model_precision[1]);
			RendererRD::MaterialStorage::split_double(inst->prev_transform.origin.z,
				&instance_data.prev_transform[11], &instance_data.prev_model_precision[2]);
#endif
		}
		else {
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				Transform3D(), instance_data.transform);
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				Transform3D(), instance_data.prev_transform);
#ifdef REAL_T_IS_DOUBLE
			memset(instance_data.model_precision, 0, sizeof(instance_data.model_precision));
			memset(
				instance_data.prev_model_precision, 0, sizeof(instance_data.prev_model_precision));
#endif
		}

		instance_data.flags = inst->flags_cache;
		instance_data.gi_offset = inst->gi_offset_cache;
		instance_data.layer_mask = inst->layer_mask;
		instance_data.instance_uniforms_ofs = uint32_t(inst->shader_uniforms_offset);
		instance_data.set_lightmap_uv_scale(inst->lightmap_uv_scale);

		AABB surface_aabb = AABB(Vector3(0.0, 0.0, 0.0), Vector3(1.0, 1.0, 1.0));
		uint64_t format =
			RendererRD::MeshStorage::mesh_surface_get_format(surface->surface);
		Vector4 uv_scale = Vector4(0.0, 0.0, 0.0, 0.0);

		if (format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) {
			surface_aabb =
				RendererRD::MeshStorage::mesh_surface_get_aabb(surface->surface);
			uv_scale = RendererRD::MeshStorage::mesh_surface_get_uv_scale(
				surface->surface);
		}

		instance_data.set_compressed_aabb(surface_aabb);
		instance_data.set_uv_scale(uv_scale);

		data->scene_state.curr_gpu_ptr[p_render_list][i + p_offset] = instance_data;

		const bool cant_repeat =
			instance_data.flags & INSTANCE_DATA_FLAG_MULTIMESH || inst->mesh_instance.is_valid();

		if (prev_surface != nullptr && !cant_repeat &&
			prev_surface->sort_keys[0] == surface->sort_keys[0] &&
			prev_surface->sort_keys[1] == surface->sort_keys[1] &&
			inst->mirror == prev_surface->owner->mirror &&
			repeats < MAX_ELEMENT_REPEATS) {
			// this element is the same as the previous one, count repeats to draw it using
			// instancing
			repeats++;
		}
		else {
			if (repeats > 0) {
				for (uint32_t j = 1; j <= repeats; j++) {
					rl->element_info[p_offset + i - j] = (rl->element_info[p_offset + i - j] & 0xFFFFFFFFULL) | (uint64_t(j) << 32);
				}
			}
			repeats = 1;
			if (p_render_info) {
				p_render_info[RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME]++;
			}
		}

		RenderElementInfo& element_info = rl->element_info[p_offset + i];

		element_info = (element_info & 0xFFFFFFFF00000000ULL) | uint64_t(uint32_t(surface->sort_keys[0] & 0xFFF));

		if (cant_repeat) {
			prev_surface = nullptr;
		}
		else {
			prev_surface = surface;
		}
	}

	if (repeats > 0) {
		for (uint32_t j = 1; j <= repeats; j++) {
			rl->element_info[p_offset + element_total - j] = (rl->element_info[p_offset + element_total - j] & 0xFFFFFFFFULL) | (uint64_t(j) << 32);
		}
	}

	if (p_update_buffer && element_total > 0u) {
		RenderingDevice::buffer_flush(data->scene_state.instance_buffer[p_render_list]._get(0u));
	}
}

_FORCE_INLINE_ static uint32_t _indices_to_primitives_srv(
	RSE::PrimitiveType p_primitive, uint32_t p_indices)
{
	static const uint32_t divisor[RSE::PRIMITIVE_MAX] = {1, 2, 1, 3, 1};
	static const uint32_t subtractor[RSE::PRIMITIVE_MAX] = {0, 0, 1, 0, 2};
	return (p_indices - subtractor[p_primitive]) / divisor[p_primitive];
}

void RenderForwardClustered::_fill_render_list(RenderListType p_render_list,
	const RenderDataRD* p_render_data, PassMode p_pass_mode, bool p_using_sdfgi,
	bool p_using_opaque_gi, bool p_using_motion_pass, bool p_append)
{
	uint64_t frame = RendererCompositor::get_frame_number();

	if (p_render_list == RENDER_LIST_OPAQUE) {
		data->scene_state.used_sss = false;
		data->scene_state.used_screen_texture = false;
		data->scene_state.used_normal_texture = false;
		data->scene_state.used_depth_texture = false;
		data->scene_state.used_lightmap = false;
		data->scene_state.used_opaque_stencil = false;
	}
	uint32_t lightmap_captures_used = 0;

	Plane near_plane =
		Plane(-p_render_data->scene_data->cam_transform.basis.get_column(Vector3::AXIS_Z),
			p_render_data->scene_data->cam_transform.origin);
	near_plane.d += p_render_data->scene_data->cam_projection.get_z_near();
	float z_max = p_render_data->scene_data->cam_projection.get_z_far() -
				  p_render_data->scene_data->cam_projection.get_z_near();

	RenderList* rl = &data->render_list[p_render_list];
	_update_dirty_geometry_instances();

	if (!p_append) {
		rl->clear();
		if (p_render_list == RENDER_LIST_OPAQUE) {
			// Opaque fills motion and alpha lists.
			data->render_list[RENDER_LIST_MOTION].clear();
			data->render_list[RENDER_LIST_ALPHA].clear();
		}
	}

	// fill list

	for (int i = 0; i < (int)p_render_data->instances->size(); i++) {
		GeometryInstanceForwardClustered* inst =
			static_cast<GeometryInstanceForwardClustered*>((*p_render_data->instances)[i]);

		Vector3 center = inst->transform.origin;
		if (p_render_data->scene_data->cam_orthogonal) {
			if (inst->use_aabb_center) {
				center = inst->transformed_aabb.get_support(-near_plane.normal);
			}
			inst->depth = near_plane.distance_to(center) - inst->sorting_offset;
		}
		else {
			if (inst->use_aabb_center) {
				center = inst->transformed_aabb.position + (inst->transformed_aabb.size * 0.5);
			}
			inst->depth = p_render_data->scene_data->cam_transform.origin.distance_to(center) -
						  inst->sorting_offset;
		}
		uint32_t depth_layer = CLAMP(int(inst->depth * 16 / z_max), 0, 15);

		uint32_t flags = inst->base_flags; // fill flags if appropriate

		if (inst->non_uniform_scale) {
			flags |= INSTANCE_DATA_FLAGS_NON_UNIFORM_SCALE;
		}
		bool uses_lightmap = false;
		bool uses_gi = false;
		bool uses_motion = false;
		float fade_alpha = 1.0;

		if (inst->fade_near || inst->fade_far) {
			float fade_dist = inst->transformed_aabb.get_center().distance_to(
				p_render_data->scene_data->cam_transform.origin);
			// Use `smoothstep()` to make opacity changes more gradual and less noticeable to the
			// player.
			if (inst->fade_far && fade_dist > inst->fade_far_begin) {
				fade_alpha = Math::smoothstep(0.0f, 1.0f,
					1.0f - (fade_dist - inst->fade_far_begin) /
							   (inst->fade_far_end - inst->fade_far_begin));
			}
			else if (inst->fade_near && fade_dist < inst->fade_near_end) {
				fade_alpha = Math::smoothstep(0.0f, 1.0f,
					(fade_dist - inst->fade_near_begin) /
						(inst->fade_near_end - inst->fade_near_begin));
			}
		}

		fade_alpha *= inst->force_alpha * inst->parent_fade_alpha;

		flags = (flags & ~INSTANCE_DATA_FLAGS_FADE_MASK) |
				(uint32_t(fade_alpha * 255.0) << INSTANCE_DATA_FLAGS_FADE_SHIFT);

		if (p_render_list == RENDER_LIST_OPAQUE) {
			// Setup GI
			if (inst->lightmap_instance.is_valid()) {
				// find index of the lightmap_instance of the instance being rendered
				int32_t lightmap_cull_index = -1;
				for (uint32_t j = 0; j < data->scene_state.lightmaps_used; j++) {
					if (data->scene_state.lightmap_ids[j] == inst->lightmap_instance) {
						lightmap_cull_index = j;
						break;
					}
				}
				if (lightmap_cull_index >= 0) {
					inst->gi_offset_cache = inst->lightmap_slice_index << 16;
					inst->gi_offset_cache |= lightmap_cull_index;
					flags |= INSTANCE_DATA_FLAG_USE_LIGHTMAP;
					if (data->scene_state.lightmap_has_sh[lightmap_cull_index]) {
						flags |= INSTANCE_DATA_FLAG_USE_SH_LIGHTMAP;
					}
					uses_lightmap = true;
				}
				else {
					inst->gi_offset_cache = 0xFFFFFFFF;
				}

			}
			else if (inst->lightmap_sh) {
				if (lightmap_captures_used < data->scene_state.max_lightmap_captures) {
					const Color* src_capture = inst->lightmap_sh->data();
					LightmapCaptureData& lcd =
						data->scene_state.lightmap_captures[lightmap_captures_used];
					for (int j = 0; j < 9; j++) {
						lcd[j * 4 + 0] = src_capture[j].r;
						lcd[j * 4 + 1] = src_capture[j].g;
						lcd[j * 4 + 2] = src_capture[j].b;
						lcd[j * 4 + 3] = src_capture[j].a;
					}
					flags |= INSTANCE_DATA_FLAG_USE_LIGHTMAP_CAPTURE;
					inst->gi_offset_cache = lightmap_captures_used;
					lightmap_captures_used++;
					uses_lightmap = true;
				}

			}
			else {
				if (p_using_opaque_gi) {
					flags |= INSTANCE_DATA_FLAG_USE_GI_BUFFERS;
				}

				if (inst->voxel_gi_instances[0].is_valid()) {
					uint32_t probe0_index = 0xFFFF;
					uint32_t probe1_index = 0xFFFF;

					for (uint32_t j = 0; j < data->scene_state.voxelgis_used; j++) {
						if (data->scene_state.voxelgi_ids[j] == inst->voxel_gi_instances[0]) {
							probe0_index = j;
						}
						else if (data->scene_state.voxelgi_ids[j] == inst->voxel_gi_instances[1]) {
							probe1_index = j;
						}
					}

					if (probe0_index == 0xFFFF && probe1_index != 0xFFFF) {
						// 0 must always exist if a probe exists
						SWAP(probe0_index, probe1_index);
					}

					inst->gi_offset_cache = probe0_index | (probe1_index << 16);
					flags |= INSTANCE_DATA_FLAG_USE_VOXEL_GI;
					uses_gi = true;
				}
				else {
					if (p_using_sdfgi && inst->can_sdfgi) {
						flags |= INSTANCE_DATA_FLAG_USE_SDFGI;
						uses_gi = true;
					}
					inst->gi_offset_cache = 0xFFFFFFFF;
				}
			}
			if (p_pass_mode == PASS_MODE_DEPTH_NORMAL_ROUGHNESS ||
				p_pass_mode == PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI ||
				p_pass_mode == PASS_MODE_COLOR) {
				bool transform_changed = inst->transform_status ==
										 GeometryInstanceForwardClustered::TransformStatus::MOVED;
				bool has_mesh_instance = inst->mesh_instance.is_valid();
				bool uses_particles = inst->base_flags & INSTANCE_DATA_FLAG_PARTICLES;
				bool is_multimesh_with_motion =
					!uses_particles && (inst->base_flags & INSTANCE_DATA_FLAG_MULTIMESH) &&
					RendererRD::MeshStorage::_multimesh_uses_motion_vectors_offsets(inst->data->base);
				bool is_dynamic = transform_changed || has_mesh_instance || uses_particles ||
								  is_multimesh_with_motion;
				if (p_pass_mode == PASS_MODE_COLOR && p_using_motion_pass) {
					uses_motion = is_dynamic;
				}
				else if (is_dynamic) {
					flags |= INSTANCE_DATA_FLAGS_DYNAMIC;
				}
			}
		}
		inst->flags_cache = flags;

		GeometryInstanceSurfaceDataCache* surf = inst->surface_caches;

		float lod_distance = 0.0;

		if (p_render_data->scene_data->cam_orthogonal) {
			lod_distance = 1.0;
		}
		else {
			Vector3 aabb_min = inst->transformed_aabb.position;
			Vector3 aabb_max = inst->transformed_aabb.position + inst->transformed_aabb.size;
			Vector3 camera_position = p_render_data->scene_data->main_cam_transform.origin;
			Vector3 surface_distance = Vector3(0.0, 0.0, 0.0)
										   .max(aabb_min - camera_position)
										   .max(camera_position - aabb_max);

			lod_distance = surface_distance.length();
		}

		if (unlikely(
				inst->transform_status != GeometryInstanceForwardClustered::TransformStatus::NONE &&
				frame > inst->prev_transform_change_frame && inst->prev_transform_change_frame)) {
			inst->prev_transform = inst->transform;
			inst->transform_status = GeometryInstanceForwardClustered::TransformStatus::NONE;
		}

		while (surf) {
			surf->set_sort_uses_forward_gi(0);
			surf->set_sort_uses_lightmap(0);

			// LOD
			if (p_render_data->scene_data->screen_mesh_lod_threshold > 0.0 &&
				RendererRD::MeshStorage::mesh_surface_has_lod(surf->surface)) {
				uint32_t indices = 0;
				surf->set_sort_lod_index(RendererRD::MeshStorage::mesh_surface_get_lod(surf->surface,
					inst->lod_model_scale * inst->lod_bias,
					lod_distance * p_render_data->scene_data->lod_distance_multiplier,
					p_render_data->scene_data->screen_mesh_lod_threshold, indices));
				if (p_render_data->render_info) {
					indices = _indices_to_primitives_srv(surf->primitive, indices);
					if (p_render_list == RENDER_LIST_OPAQUE) { // opaque
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += indices;
					}
					else if (p_render_list == RENDER_LIST_SECONDARY) { // shadow
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += indices;
					}
				}
			}
			else {
				surf->set_sort_lod_index(0);
				if (p_render_data->render_info) {
					// This does not include primitives rendered via indirect draw calls.
					uint32_t to_draw =
						RendererRD::MeshStorage::mesh_surface_get_vertices_drawn_count(surf->surface);
					to_draw = _indices_to_primitives_srv(surf->primitive, to_draw);
					to_draw *= inst->instance_count;
					if (p_render_list == RENDER_LIST_OPAQUE) { // opaque
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += to_draw;
					}
					else if (p_render_list == RENDER_LIST_SECONDARY) { // shadow
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += to_draw;
					}
				}
			}

			// ADD Element
			if (p_pass_mode == PASS_MODE_COLOR) {
#ifdef DEBUG_ENABLED
				bool force_alpha = unlikely(RendererSceneRenderRD::get_debug_draw_mode() ==
											RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW);
#else
				bool force_alpha = false;
#endif

				if (fade_alpha < FADE_ALPHA_PASS_THRESHOLD) {
					force_alpha = true;
				}

				if (!force_alpha &&
					(surf->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									   GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE))) {
					rl->add_element(surf);
				}

				if (force_alpha ||
					(surf->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA)) {
					surf->color_pass_inclusion_mask = COLOR_PASS_FLAG_TRANSPARENT;
					data->render_list[RENDER_LIST_ALPHA].add_element(surf);
					if (uses_gi) {
						surf->set_sort_uses_forward_gi(1);
					}
				}
				else if (p_using_motion_pass &&
						   (uses_motion ||
							   (surf->flags &
								   GeometryInstanceSurfaceDataCache::FLAG_USES_MOTION_VECTOR))) {
					surf->color_pass_inclusion_mask = COLOR_PASS_FLAG_MOTION_VECTORS;
					data->render_list[RENDER_LIST_MOTION].add_element(surf);
				}
				else {
					surf->color_pass_inclusion_mask = 0;
				}

				if (uses_lightmap) {
					surf->set_sort_uses_lightmap(1);
					data->scene_state.used_lightmap = true;
				}

				if (surf->flags &
					GeometryInstanceSurfaceDataCache::FLAG_USES_SUBSURFACE_SCATTERING) {
					data->scene_state.used_sss = true;
				}
				if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_SCREEN_TEXTURE) {
					data->scene_state.used_screen_texture = true;
				}
				if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_NORMAL_TEXTURE) {
					data->scene_state.used_normal_texture = true;
				}
				if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_DEPTH_TEXTURE) {
					data->scene_state.used_depth_texture = true;
				}
				if ((surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_STENCIL) &&
					!force_alpha &&
					(surf->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									   GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE))) {
					data->scene_state.used_opaque_stencil = true;
				}
			}
			else if (p_pass_mode == PASS_MODE_SHADOW || p_pass_mode == PASS_MODE_SHADOW_DP) {
				if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW) {
					rl->add_element(surf);
				}
			}
			else if (p_pass_mode == PASS_MODE_DEPTH_MATERIAL) {
				if (surf->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA)) {
					rl->add_element(surf);
				}
			}
			else {
				if (surf->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE)) {
					rl->add_element(surf);
				}
			}

			surf->set_sort_depth_layer(depth_layer);

			surf = surf->next;
		}
	}
}

void RenderForwardClustered::_setup_voxelgis(const PagedArray<RID>& p_voxelgis)
{
	data->scene_state.voxelgis_used = MIN(p_voxelgis.size(), uint32_t(MAX_VOXEL_GI_INSTANCESS));
	for (uint32_t i = 0; i < data->scene_state.voxelgis_used; i++) {
		data->scene_state.voxelgi_ids[i] = p_voxelgis[i];
	}
}

void RenderForwardClustered::_setup_lightmaps(const RenderDataRD* p_render_data,
	const PagedArray<RID>& p_lightmaps, const Transform3D& p_cam_transform)
{
	data->scene_state.lightmaps_used = 0;
	for (int i = 0; i < (int)p_lightmaps.size(); i++) {
		if (i >= (int)data->scene_state.max_lightmaps) {
			break;
		}

		RID lightmap = RendererRD::LightStorage::lightmap_instance_get_lightmap(p_lightmaps[i]);

		// Transform (for directional lightmaps).
		Basis to_lm =
			RendererRD::LightStorage::lightmap_instance_get_transform(p_lightmaps[i]).basis.inverse() *
			p_cam_transform.basis;
		to_lm = to_lm.inverse().transposed(); // will transform normals
		RendererRD::MaterialStorage::store_transform_3x3(
			to_lm, data->scene_state.lightmaps[i].normal_xform);

		// Light texture size.
		Vector2i lightmap_size = RendererRD::LightStorage::lightmap_get_light_texture_size(lightmap);
		data->scene_state.lightmaps[i].texture_size[0] = lightmap_size[0];
		data->scene_state.lightmaps[i].texture_size[1] = lightmap_size[1];

		// Exposure.
		data->scene_state.lightmaps[i].exposure_normalization = 1.0;
		data->scene_state.lightmaps[i].flags = RendererRD::LightStorage::lightmap_get_shadowmask_mode(lightmap);
		if (p_render_data->camera_attributes.is_valid()) {
			float baked_exposure =
				RendererRD::LightStorage::lightmap_get_baked_exposure_normalization(lightmap);
			float enf = RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
				p_render_data->camera_attributes);
			data->scene_state.lightmaps[i].exposure_normalization = enf / baked_exposure;
		}

		data->scene_state.lightmap_ids[i] = p_lightmaps[i];
		data->scene_state.lightmap_has_sh[i] = RendererRD::LightStorage::lightmap_uses_spherical_harmonics(lightmap);

		data->scene_state.lightmaps_used++;
	}
	if (data->scene_state.lightmaps_used > 0 && data->scene_state.lightmap_buffer.is_valid()) {
		RD::buffer_update(data->scene_state.lightmap_buffer, 0,
			sizeof(LightmapData) * data->scene_state.lightmaps_used, data->scene_state.lightmaps);
	}
}

/* SDFGI */

void RenderForwardClustered::_update_sdfgi(RenderDataRD* p_render_data)
{
	if (p_render_data->sdfgi_update_data == nullptr) {
		return;
	}

	Ref<RenderSceneBuffersRD> rb;
	if (p_render_data && p_render_data->render_buffers.is_valid()) {
		rb = p_render_data->render_buffers;
	}

	if (rb.is_valid() && rb->has_custom_data(RB_SCOPE_SDFGI)) {
		RENDER_TIMESTAMP("Render SDFGI");
		Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
		float exposure_normalization = 1.0;

		if (p_render_data->camera_attributes.is_valid()) {
			exposure_normalization =
				RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
					p_render_data->camera_attributes);
		}
		for (int i = 0; i < p_render_data->render_sdfgi_region_count; i++) {
			sdfgi->render_region(rb, p_render_data->render_sdfgi_regions[i].first,
				p_render_data->render_sdfgi_regions[i].second, exposure_normalization);
		}
		if (std::get<0>(*(p_render_data->sdfgi_update_data))) {
			sdfgi->render_static_lights(p_render_data, rb,
				std::get<1>(*(p_render_data->sdfgi_update_data)),
				std::get<2>(*(p_render_data->sdfgi_update_data)),
				std::get<3>(*(p_render_data->sdfgi_update_data)));
		}
	}
}

/* Debug */

void RenderForwardClustered::_debug_draw_cluster(Ref<RenderSceneBuffersRD> p_render_buffers)
{
	if (p_render_buffers.is_valid() && data->current_cluster_builder != nullptr) {
		RSE::ViewportDebugDraw dd = RendererSceneRenderRD::get_debug_draw_mode();

		if (dd == RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_OMNI_LIGHTS ||
			dd == RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_SPOT_LIGHTS ||
			dd == RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_AREA_LIGHTS ||
			dd == RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_DECALS ||
			dd == RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_REFLECTION_PROBES) {
			ClusterBuilderRD::ElementType elem_type = ClusterBuilderRD::ELEMENT_TYPE_MAX;
			switch (dd) {
			case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_OMNI_LIGHTS:
				elem_type = ClusterBuilderRD::ELEMENT_TYPE_OMNI_LIGHT;
				break;
			case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_SPOT_LIGHTS:
				elem_type = ClusterBuilderRD::ELEMENT_TYPE_SPOT_LIGHT;
				break;
			case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_AREA_LIGHTS:
				elem_type = ClusterBuilderRD::ELEMENT_TYPE_AREA_LIGHT;
				break;
			case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_DECALS:
				elem_type = ClusterBuilderRD::ELEMENT_TYPE_DECAL;
				break;
			case RSE::VIEWPORT_DEBUG_DRAW_CLUSTER_REFLECTION_PROBES:
				elem_type = ClusterBuilderRD::ELEMENT_TYPE_REFLECTION_PROBE;
				break;
			default: {
			}
			}
			data->current_cluster_builder->debug(elem_type);
		}
	}
}

////////////////////////////////////////////////////////////////////////////////
// FOG SHADER

void RenderForwardClustered::_update_volumetric_fog(Ref<RenderSceneBuffersRD> p_render_buffers,
	RID p_environment, const Projection& p_cam_projection, const Transform3D& p_cam_transform,
	const Transform3D& p_prev_cam_inv_transform, RID p_shadow_atlas, int p_directional_light_count,
	bool p_use_directional_shadows, int p_positional_light_count, int p_voxel_gi_count,
	const PagedArray<RID>& p_fog_volumes)
{
	ERR_FAIL_COND(p_render_buffers.is_null());

	Ref<RenderBufferDataForwardClustered> rb_data =
		p_render_buffers->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);
	ERR_FAIL_COND(rb_data.is_null());

	ERR_FAIL_COND(!p_render_buffers->has_custom_data(RB_SCOPE_GI));
	Ref<RendererRD::GI::RenderBuffersGI> rbgi = p_render_buffers->get_custom_data(RB_SCOPE_GI);

	Ref<RendererRD::GI::SDFGI> sdfgi;
	if (p_render_buffers->has_custom_data(RB_SCOPE_SDFGI)) {
		sdfgi = p_render_buffers->get_custom_data(RB_SCOPE_SDFGI);
	}

	Size2i size = p_render_buffers->get_internal_size();
	float ratio = float(size.x) / float((size.x + size.y) / 2);
	uint32_t target_width =
		uint32_t(float(RendererSceneRenderRD::get_volumetric_fog_size()) * ratio);
	uint32_t target_height =
		uint32_t(float(RendererSceneRenderRD::get_volumetric_fog_size()) / ratio);

	if (p_render_buffers->has_custom_data(RB_SCOPE_FOG)) {
		Ref<RendererRD::Fog::VolumetricFog> fog = p_render_buffers->get_custom_data(RB_SCOPE_FOG);
		// validate
		if (p_environment.is_null() ||
			!RendererSceneRender::environment_get_volumetric_fog_enabled(p_environment) ||
			fog->width != target_width || fog->height != target_height ||
			fog->depth != RendererSceneRenderRD::get_volumetric_fog_depth()) {
			p_render_buffers->set_custom_data(RB_SCOPE_FOG, Ref<RendererRD::Fog::VolumetricFog>());
		}
	}

	if (p_environment.is_null() ||
		!RendererSceneRender::environment_get_volumetric_fog_enabled(p_environment)) {
		// no reason to enable or update, bye
		return;
	}

	if (p_environment.is_valid() &&
		RendererSceneRender::environment_get_volumetric_fog_enabled(p_environment) &&
		!p_render_buffers->has_custom_data(RB_SCOPE_FOG)) {
		// required volumetric fog but not existing, create
		Ref<RendererRD::Fog::VolumetricFog> fog;

		fog.instantiate();
		fog->init(Vector3i(target_width, target_height,
					  RendererSceneRenderRD::get_volumetric_fog_depth()),
			RendererSceneRenderRD::data->sky.sky_shader_default_shader_rd);

		p_render_buffers->set_custom_data(RB_SCOPE_FOG, fog);
	}

	if (p_render_buffers->has_custom_data(RB_SCOPE_FOG)) {
		Ref<RendererRD::Fog::VolumetricFog> fog = p_render_buffers->get_custom_data(RB_SCOPE_FOG);

		RendererRD::Fog::VolumetricFogSettings settings;
		std::get<0>(settings) = size;
		std::get<1>(settings) = RendererSceneRenderRD::data->time;
		std::get<2>(settings) =
			RendererSceneRenderRD::is_using_radiance_octmap_array();
		std::get<3>(settings) =
			RendererRD::LightStorage::get_max_cluster_elements();
		std::get<4>(settings) =
			RendererSceneRenderRD::get_volumetric_fog_filter_active();

		std::get<5>(settings) = data->shadow_sampler;
		std::get<7>(settings) =
			RendererRD::LightStorage::owns_shadow_atlas(p_shadow_atlas)
				? RendererRD::LightStorage::shadow_atlas_get_texture(
					  p_shadow_atlas)
				: RID();
		std::get<6>(settings) = rbgi->get_voxel_gi_buffer();
		std::get<8>(settings) =
			RendererRD::LightStorage::get_omni_light_buffer();
		std::get<9>(settings) =
			RendererRD::LightStorage::get_spot_light_buffer();
		std::get<10>(settings) =
			RendererRD::LightStorage::get_area_light_buffer();
		std::get<11>(settings) =
			RendererRD::TextureStorage::area_light_atlas_get_texture();
		std::get<12>(settings) =
			RendererRD::LightStorage::directional_shadow_get_texture();
		std::get<13>(settings) =
			RendererRD::LightStorage::get_directional_light_buffer();

		std::get<14>(settings) = fog;
		std::get<15>(settings) = rb_data->cluster_builder;
		std::get<17>(settings) = rbgi;
		std::get<16>(settings) = sdfgi;
		std::get<18>(settings) = p_environment;
		std::get<19>(settings) = &RendererSceneRenderRD::data->sky;

		RendererRD::Fog::volumetric_fog_update(settings, p_cam_projection,
			p_cam_transform, p_prev_cam_inv_transform, p_shadow_atlas, p_directional_light_count,
			p_use_directional_shadows, p_positional_light_count, p_voxel_gi_count, p_fog_volumes);
	}
}

/* Lighting */

void RenderForwardClustered::setup_added_reflection_probe(
	const Transform3D& p_transform, const Vector3& p_half_size)
{
	if (data->current_cluster_builder != nullptr) {
		data->current_cluster_builder->add_box(
			ClusterBuilderRD::BOX_TYPE_REFLECTION_PROBE, p_transform, p_half_size);
	}
}

void RenderForwardClustered::setup_added_light(const RSE::LightType p_type,
	const Transform3D& p_transform, float p_radius, float p_spot_aperture,
	const Vector2& p_area_size)
{
	if (data->current_cluster_builder != nullptr) {
		ClusterBuilderRD::LightType type;
		if (p_type == RSE::LIGHT_SPOT) {
			type = ClusterBuilderRD::LIGHT_TYPE_SPOT;
		}
		else if (p_type == RSE::LIGHT_OMNI) {
			type = ClusterBuilderRD::LIGHT_TYPE_OMNI;
		}
		else {
			type = ClusterBuilderRD::LIGHT_TYPE_AREA;
		}

		data->current_cluster_builder->add_light(
			type, p_transform, p_radius, p_spot_aperture, p_area_size);
	}
}

void RenderForwardClustered::setup_added_decal(
	const Transform3D& p_transform, const Vector3& p_half_size)
{
	if (data->current_cluster_builder != nullptr) {
		data->current_cluster_builder->add_box(
			ClusterBuilderRD::BOX_TYPE_DECAL, p_transform, p_half_size);
	}
}

/* Render scene */

void RenderForwardClustered::_process_ssao(Ref<RenderSceneBuffersRD> p_render_buffers,
	RID p_environment, const RID* p_normal_buffers, const Projection* p_projections)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	ERR_FAIL_COND(p_render_buffers.is_null());
	ERR_FAIL_COND(p_environment.is_null());

	Ref<RenderBufferDataForwardClustered> rb_data =
		p_render_buffers->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);
	ERR_FAIL_COND(rb_data.is_null());

	RENDER_TIMESTAMP("Process SSAO");

	RendererRD::SSEffects::ssao_allocate_buffers(p_render_buffers, rb_data->ss_effects_data_ssao, p_render_buffers->get_internal_size());

	for (uint32_t v = 0; v < p_render_buffers->get_view_count(); v++) {
		RendererRD::SSEffects::generate_ssao(p_render_buffers, rb_data->ss_effects_data_ssao, v,
			p_normal_buffers[v], p_projections[v]);
	}
}

void RenderForwardClustered::_process_ssil(Ref<RenderSceneBuffersRD> p_render_buffers,
	RID p_environment, const RID* p_normal_buffers, const Projection* p_projections,
	const Transform3D& p_transform)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	ERR_FAIL_COND(p_render_buffers.is_null());
	ERR_FAIL_COND(p_environment.is_null());

	Ref<RenderBufferDataForwardClustered> rb_data =
		p_render_buffers->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);
	ERR_FAIL_COND(rb_data.is_null());

	RENDER_TIMESTAMP("Process SSIL");

	RendererRD::SSEffects::ssil_allocate_buffers(p_render_buffers, rb_data->ss_effects_data_ssil, p_render_buffers->get_internal_size());

	Transform3D transform = p_transform;
	transform.set_origin(Vector3(0.0, 0.0, 0.0));

	for (uint32_t v = 0; v < p_render_buffers->get_view_count(); v++) {
		Projection correction;
		correction.set_depth_correction(true);
		Projection projection = correction * p_projections[v];
		Projection last_frame_projection =
			rb_data->ss_effects_data_ssil_last_frame_projections[v] *
			Projection(rb_data->ss_effects_data_ssil_last_frame_transform.affine_inverse()) *
			Projection(transform) * projection.inverse();

		RendererRD::SSEffects::screen_space_indirect_lighting(p_render_buffers, rb_data->ss_effects_data_ssil,
			v, p_normal_buffers[v], p_projections[v], last_frame_projection);

		rb_data->ss_effects_data_ssil_last_frame_projections[v] = projection;
	}
	rb_data->ss_effects_data_ssil_last_frame_transform = transform;
}

void RenderForwardClustered::_process_ssr(Ref<RenderSceneBuffersRD> p_render_buffers,
	RID p_environment, const RID* p_normal_slices, const Projection* p_projections,
	const Vector3* p_eye_offsets, const Transform3D& p_transform)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	ERR_FAIL_COND(p_render_buffers.is_null());

	Ref<RenderBufferDataForwardClustered> rb_data =
		p_render_buffers->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);
	ERR_FAIL_COND(rb_data.is_null());

	RENDER_TIMESTAMP("Process SSR");

	RendererRD::SSEffects::ssr_allocate_buffers(
		p_render_buffers, rb_data->ss_effects_data_ssr, p_render_buffers->get_base_data_format());

	Projection reprojections[RendererSceneRender::MAX_RENDER_VIEWS];

	for (uint32_t v = 0; v < p_render_buffers->get_view_count(); v++) {
		Projection correction;
		correction.set_depth_correction(true);

		Projection projection = correction * p_projections[v];
		reprojections[v] =
			rb_data->ss_effects_data_ssr_last_frame_projections[v] *
			Projection(rb_data->ss_effects_data_ssr_last_frame_transform.affine_inverse()) *
			Projection(p_transform) * projection.inverse();

		rb_data->ss_effects_data_ssr_last_frame_projections[v] = projection;
	}
	rb_data->ss_effects_data_ssr_last_frame_transform = p_transform;

	RendererRD::SSEffects::screen_space_reflection(p_render_buffers, rb_data->ss_effects_data_ssr,
		p_normal_slices, RendererSceneRender::environment_get_ssr_max_steps(p_environment),
		RendererSceneRender::environment_get_ssr_fade_in(p_environment),
		RendererSceneRender::environment_get_ssr_fade_out(p_environment),
		RendererSceneRender::environment_get_ssr_depth_tolerance(p_environment), p_projections,
		reprojections, p_eye_offsets);
}

void RenderForwardClustered::_copy_framebuffer_to_ss_effects(
	Ref<RenderSceneBuffersRD> p_render_buffers, bool p_use_ssil, bool p_use_ssr)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	ERR_FAIL_COND(p_render_buffers.is_null());

	RendererRD::SSEffects::copy_internal_texture_to_last_frame(p_render_buffers);
}

void RenderForwardClustered::_pre_opaque_render(RenderDataRD* p_render_data, bool p_use_ssao,
	bool p_use_ssil, bool p_use_ssr, bool p_use_gi, const RID* p_normal_roughness_slices,
	RID p_voxel_gi_buffer)
{
	// Render shadows while GI is rendering, due to how barriers are handled, this should happen at
	// the same time
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	Ref<RenderBufferDataForwardClustered> rb_data;
	if (rb.is_valid() && rb->has_custom_data(RB_SCOPE_FORWARD_CLUSTERED)) {
		// Our forward clustered custom data buffer will only be available when we're rendering our
		// normal view. This will not be available when rendering reflection probes.
		rb_data = rb->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);
	}

	RENDER_TIMESTAMP("Setup Shadows");

	if (rb.is_valid() && p_use_gi && rb->has_custom_data(RB_SCOPE_SDFGI)) {
		Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
		sdfgi->store_probes();
	}

	Size2i viewport_size = Size2i(1, 1);
	if (rb.is_valid()) {
		viewport_size = rb->get_internal_size();
	}

	p_render_data->cube_shadows.clear();
	p_render_data->shadows.clear();
	p_render_data->directional_shadows.clear();

	float lod_distance_multiplier = p_render_data->scene_data->cam_projection.get_lod_multiplier();
	{
		for (int i = 0; i < p_render_data->render_shadow_count; i++) {
			RID li = p_render_data->render_shadows[i].first.first;
			RID base = RendererRD::LightStorage::light_instance_get_base_light(li);

			if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_DIRECTIONAL) {
				p_render_data->directional_shadows.push_back(i);
			}
			else if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_OMNI &&
					   RendererRD::LightStorage::light_omni_get_shadow_mode(base) ==
						   RSE::LIGHT_OMNI_SHADOW_CUBE) {
				p_render_data->cube_shadows.push_back(i);
			}
			else {
				p_render_data->shadows.push_back(i);
			}
		}

		if (p_render_data->cube_shadows.size()) {
			RENDER_TIMESTAMP("Render OmniLight Shadows");
			// Cube shadows are rendered in their own way.
			for (const int& index : p_render_data->cube_shadows) {
				_render_shadow_pass(p_render_data->render_shadows[index].first.first,
					p_render_data->shadow_atlas, p_render_data->render_shadows[index].first.second,
					p_render_data->render_shadows[index].second, lod_distance_multiplier,
					p_render_data->scene_data->screen_mesh_lod_threshold, true, true, true,
					p_render_data->render_info, viewport_size,
					p_render_data->scene_data->cam_transform);
			}
		}
	}

	// Render GI

	bool render_shadows =
		p_render_data->directional_shadows.size() || p_render_data->shadows.size();
	bool render_gi = rb.is_valid() && p_use_gi;

	if (render_shadows && render_gi) {
		RENDER_TIMESTAMP("Render GI + Render Directional/SpotLight Shadows (Parallel)");
	}
	else if (render_shadows) {
		RENDER_TIMESTAMP("Render Directional/SpotLight Shadows");
	}
	else if (render_gi) {
		RENDER_TIMESTAMP("Render GI");
	}

	// prepare shadow rendering
	if (render_shadows) {
		_render_shadow_begin();

		// render directional shadows
		if (p_render_data->directional_shadows.size()) {
			RendererRD::LightStorage::update_directional_shadow_atlas();
		}
		for (uint32_t i = 0; i < p_render_data->directional_shadows.size(); i++) {
			_render_shadow_pass(
				p_render_data->render_shadows[p_render_data->directional_shadows[i]].first.first,
				p_render_data->shadow_atlas,
				p_render_data->render_shadows[p_render_data->directional_shadows[i]].first.second,
				p_render_data->render_shadows[p_render_data->directional_shadows[i]].second,
				lod_distance_multiplier, p_render_data->scene_data->screen_mesh_lod_threshold,
				i == 0, i == p_render_data->directional_shadows.size() - 1, true,
				p_render_data->render_info, viewport_size,
				p_render_data->scene_data->cam_transform);
		}
		// render positional shadows
		for (uint32_t i = 0; i < p_render_data->shadows.size(); i++) {
			_render_shadow_pass(p_render_data->render_shadows[p_render_data->shadows[i]].first.first,
				p_render_data->shadow_atlas,
				p_render_data->render_shadows[p_render_data->shadows[i]].first.second,
				p_render_data->render_shadows[p_render_data->shadows[i]].second,
				lod_distance_multiplier, p_render_data->scene_data->screen_mesh_lod_threshold,
				i == 0, i == p_render_data->shadows.size() - 1, true, p_render_data->render_info,
				viewport_size, p_render_data->scene_data->cam_transform);
		}

		_render_shadow_process();
	}

	if (render_gi) {
		RendererRD::GI::process_gi(rb, p_normal_roughness_slices, p_voxel_gi_buffer, p_render_data->environment,
			p_render_data->scene_data->view_count, p_render_data->scene_data->view_projection,
			p_render_data->scene_data->view_eye_offset, p_render_data->scene_data->cam_transform,
			*p_render_data->voxel_gi_instances);
	}

	if (render_shadows) {
		_render_shadow_end();
	}

	if (rb_data.is_valid() && RendererRD::SSEffects::is_initialized()) {
		// Note, in multiview we're allocating buffers for each eye/view we're rendering.
		// This should allow most of the processing to happen in parallel even if we're doing
		// drawcalls per eye/view. It will all sync up at the barrier.

		if (p_use_ssil || p_use_ssr) {
			RendererRD::SSEffects::allocate_last_frame_buffer(rb, p_use_ssil, p_use_ssr);
		}

		if (p_use_ssao || p_use_ssil) {
			RENDER_TIMESTAMP("Prepare Depth for SSAO/SSIL");
			// Convert our depth buffer data to linear data in
			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				RendererRD::SSEffects::downsample_depth(rb, v, p_render_data->scene_data->view_projection[v]);
			}

			if (p_use_ssao) {
				_process_ssao(rb, p_render_data->environment, p_normal_roughness_slices,
					p_render_data->scene_data->view_projection);
			}

			if (p_use_ssil) {
				_process_ssil(rb, p_render_data->environment, p_normal_roughness_slices,
					p_render_data->scene_data->view_projection,
					p_render_data->scene_data->cam_transform);
			}
		}

		if (p_use_ssr) {
			_process_ssr(rb, p_render_data->environment, p_normal_roughness_slices,
				p_render_data->scene_data->view_projection,
				p_render_data->scene_data->view_eye_offset,
				p_render_data->scene_data->cam_transform);
		}
	}

	RENDER_TIMESTAMP("Pre Opaque Render");

	if (data->current_cluster_builder) {
		// Note: when rendering stereoscopic (multiview) we are using our combined frustum
		// projection to create our cluster data. We use reprojection in the shader to adjust for
		// our left/right eye. This only works as we don't filter our cluster by depth buffer. If we
		// ever make this optimization we should make it optional and only use it in mono. What we
		// win by filtering out a few lights, we loose by having to do the work double for stereo.
		data->current_cluster_builder->begin(p_render_data->scene_data->cam_transform,
			p_render_data->scene_data->cam_projection, !p_render_data->reflection_probe.is_valid());
	}

	bool using_shadows = true;

	if (p_render_data->reflection_probe.is_valid()) {
		if (!RendererLightStorage::reflection_probe_renders_shadows(
				RendererRD::LightStorage::reflection_probe_instance_get_probe(
					p_render_data->reflection_probe))) {
			using_shadows = false;
		}
	}
	else {
		// do not render reflections when rendering a reflection probe
		RendererRD::LightStorage::update_reflection_probe_buffer(p_render_data,
			*p_render_data->reflection_probes,
			p_render_data->scene_data->cam_transform.affine_inverse(), p_render_data->environment);
	}

	uint32_t directional_light_count = 0;
	uint32_t positional_light_count = 0;
	RendererRD::LightStorage::update_light_buffers(p_render_data, *p_render_data->lights,
		p_render_data->scene_data->cam_transform, p_render_data->shadow_atlas, using_shadows,
		directional_light_count, positional_light_count,
		p_render_data->directional_light_soft_shadows);
	RendererRD::TextureStorage::update_decal_buffer(
		*p_render_data->decals, p_render_data->scene_data->cam_transform);

	p_render_data->directional_light_count = directional_light_count;

	if (data->current_cluster_builder) {
		data->current_cluster_builder->bake_cluster();
	}

	if (rb_data.is_valid()) {
		RENDER_TIMESTAMP("Update Volumetric Fog");
		bool directional_shadows =
			RendererRD::LightStorage::has_directional_shadows(
				directional_light_count);
		_update_volumetric_fog(rb, p_render_data->environment,
			p_render_data->scene_data->cam_projection, p_render_data->scene_data->cam_transform,
			p_render_data->scene_data->prev_cam_transform.affine_inverse(),
			p_render_data->shadow_atlas, directional_light_count, directional_shadows,
			positional_light_count, p_render_data->voxel_gi_count, *p_render_data->fog_volumes);
	}
}

void RenderForwardClustered::_process_sss(
	Ref<RenderSceneBuffersRD> p_render_buffers, const Projection& p_camera)
{
	ERR_FAIL_COND(p_render_buffers.is_null());

	Size2i internal_size = p_render_buffers->get_internal_size();
	bool can_use_effects = internal_size.x >= 8 && internal_size.y >= 8;

	if (!can_use_effects) {
		// just copy
		return;
	}

	p_render_buffers->allocate_blur_textures();

	for (uint32_t v = 0; v < p_render_buffers->get_view_count(); v++) {
		RID internal_texture = p_render_buffers->get_internal_texture(v);
		RID depth_texture = p_render_buffers->get_depth_texture(v);
		RendererRD::SSEffects::sub_surface_scattering(
			p_render_buffers, internal_texture, depth_texture, p_camera, internal_size);
	}
}

void RenderForwardClustered::_render_scene(
	RenderDataRD* p_render_data, const Color& p_default_bg_color)
{
	data->scene_state.used_uniform_buffer_count = 0;

	ERR_FAIL_NULL(p_render_data);

	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());
	Ref<RenderBufferDataForwardClustered> rb_data;
	if (rb->has_custom_data(RB_SCOPE_FORWARD_CLUSTERED)) {
		// Our forward clustered custom data buffer will only be available when we're rendering our
		// normal view. This will not be available when rendering reflection probes.
		rb_data = rb->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);
	}
	bool is_reflection_probe = p_render_data->reflection_probe.is_valid();
	bool is_multiview = rb->get_view_count() > 1;

	static const int texture_multisamples[RSE::VIEWPORT_MSAA_MAX] = {1, 2, 4, 8};

	// first of all, make a new render pass
	// fill up ubo

	RENDER_TIMESTAMP("Prepare 3D Scene");

	// get info about our rendering effects
	bool ce_needs_motion_vectors = RendererSceneRenderRD::_compositor_effects_has_flag(
		p_render_data, RSE::COMPOSITOR_EFFECT_FLAG_NEEDS_MOTION_VECTORS);
	bool ce_needs_normal_roughness =
		RendererSceneRenderRD::_compositor_effects_has_flag(p_render_data, RSE::COMPOSITOR_EFFECT_FLAG_NEEDS_ROUGHNESS);
	bool ce_needs_separate_specular = RendererSceneRenderRD::_compositor_effects_has_flag(
		p_render_data, RSE::COMPOSITOR_EFFECT_FLAG_NEEDS_SEPARATE_SPECULAR);

	// sdfgi first
	_update_sdfgi(p_render_data);

	// assign render indices to voxel_gi_instances
	for (uint32_t i = 0; i < (uint32_t)p_render_data->voxel_gi_instances->size(); i++) {
		RID voxel_gi_instance = (*p_render_data->voxel_gi_instances)[i];
		RendererRD::GI::voxel_gi_instance_set_render_index(voxel_gi_instance, i);
	}

	// obtain cluster builder
	if (RendererRD::LightStorage::owns_reflection_probe_instance(p_render_data->reflection_probe)) {
		data->current_cluster_builder = RendererRD::LightStorage::reflection_probe_instance_get_cluster_builder(
			p_render_data->reflection_probe, &data->cluster_builder_shared);

		if (p_render_data->camera_attributes.is_valid()) {
			RendererRD::LightStorage::reflection_probe_set_baked_exposure(
				RendererRD::LightStorage::reflection_probe_instance_get_probe(p_render_data->reflection_probe),
				RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
					p_render_data->camera_attributes));
		}
	}
	else if (rb_data.is_valid()) {
		data->current_cluster_builder = rb_data->cluster_builder;

		p_render_data->voxel_gi_count = 0;

		if (rb->has_custom_data(RB_SCOPE_SDFGI)) {
			Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
			if (sdfgi.is_valid()) {
				sdfgi->update_cascades();
				sdfgi->pre_process_gi(p_render_data->scene_data->cam_transform, p_render_data);
				sdfgi->update_light();
			}
		}

		RendererRD::GI::setup_voxel_gi_instances(p_render_data, p_render_data->render_buffers,
			p_render_data->scene_data->cam_transform, *p_render_data->voxel_gi_instances,
			p_render_data->voxel_gi_count);
	}
	else {
		ERR_PRINT("No render buffer nor reflection atlas, bug"); // Should never happen!
		data->current_cluster_builder = nullptr;
		return; // No point in continuing, we'll just crash.
	}

	ERR_FAIL_NULL(data->current_cluster_builder);

	p_render_data->cluster_buffer = data->current_cluster_builder->get_cluster_buffer();
	p_render_data->cluster_size = data->current_cluster_builder->get_cluster_size();
	p_render_data->cluster_max_elements = data->current_cluster_builder->get_max_cluster_elements();

	RendererSceneRenderRD::_update_vrs(rb);

	RENDER_TIMESTAMP("Setup 3D Scene");

	bool using_debug_mvs =
		RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_MOTION_VECTORS;
	bool using_taa = rb->get_use_taa();

	enum
	{
		SCALE_NONE,
		SCALE_FSR2,
		SCALE_MFX,
	} scale_type = SCALE_NONE;

	switch (rb->get_scaling_3d_mode()) {
	case RSE::VIEWPORT_SCALING_3D_MODE_FSR2:
		scale_type = SCALE_FSR2;
		break;
	case RSE::VIEWPORT_SCALING_3D_MODE_METALFX_TEMPORAL:
#ifdef METAL_MFXTEMPORAL_ENABLED
		scale_type = SCALE_MFX;
#else
		scale_type = SCALE_NONE;
#endif
		break;
	default:
		break;
	}

	bool using_upscaling = scale_type != SCALE_NONE;

	// check if we need motion vectors
	bool motion_vectors_required;
	if (using_debug_mvs) {
		motion_vectors_required = true;
	}
	else if (ce_needs_motion_vectors) {
		motion_vectors_required = true;
	}
	else if (!is_reflection_probe && using_taa) {
		motion_vectors_required = true;
	}
	else if (!is_reflection_probe && using_upscaling) {
		motion_vectors_required = true;
	}
	else {
		motion_vectors_required = false;
	}

	// p_render_data->scene_data->subsurface_scatter_width = subsurface_scatter_size;
	p_render_data->scene_data->calculate_motion_vectors = motion_vectors_required;
	p_render_data->scene_data->directional_light_count = 0;
	p_render_data->scene_data->opaque_prepass_threshold = 0.99f;

	Size2i screen_size;
	RID color_framebuffer;
	RID color_only_framebuffer;
	RID depth_framebuffer;
	RendererRD::Samplers samplers;

	PassMode depth_pass_mode = PASS_MODE_DEPTH;
	uint32_t color_pass_flags = 0;
	Vector<Color> depth_pass_clear;
	bool using_separate_specular = false;
	bool using_ssr = false;
	bool using_sdfgi = false;
	bool using_voxelgi = false;
	bool reverse_cull = p_render_data->scene_data->cam_transform.basis.determinant() < 0;
	bool using_ssil = !is_reflection_probe && p_render_data->environment.is_valid() &&
					  RendererSceneRender::environment_get_ssil_enabled(p_render_data->environment);
	bool using_motion_pass = rb_data.is_valid() && using_upscaling;

	if (is_reflection_probe) {
		uint32_t resolution = RendererRD::LightStorage::reflection_probe_instance_get_resolution(
			p_render_data->reflection_probe);
		screen_size.x = resolution;
		screen_size.y = resolution;

		color_framebuffer = RendererRD::LightStorage::reflection_probe_instance_get_framebuffer(
			p_render_data->reflection_probe, p_render_data->reflection_probe_pass);
		color_only_framebuffer = color_framebuffer;
		depth_framebuffer = RendererRD::LightStorage::reflection_probe_instance_get_depth_framebuffer(
			p_render_data->reflection_probe, p_render_data->reflection_probe_pass);

		if (RendererRD::LightStorage::reflection_probe_is_interior(
				RendererRD::LightStorage::reflection_probe_instance_get_probe(
					p_render_data->reflection_probe))) {
			p_render_data->environment = RID(); // no environment on interiors
		}

		reverse_cull = true; // for some reason our views are inverted
		samplers = RendererRD::MaterialStorage::samplers_rd_get_default();

		// Indicate pipelines for reflection probes are required.
		data->global_pipeline_data_required |= GPD_USE_REFLECTION_PROBES;
	}
	else {
		screen_size = rb->get_internal_size();

		if (p_render_data->scene_data->calculate_motion_vectors) {
			color_pass_flags |= COLOR_PASS_FLAG_MOTION_VECTORS;
			SceneShaderForwardClustered::enable_advanced_shader_group();

			// Indicate pipelines for motion vectors are required.
			data->global_pipeline_data_required |= GPD_USE_MOTION_VECTORS;
		}

		if (p_render_data->voxel_gi_instances->size() > 0) {
			using_voxelgi = true;
		}

		if (p_render_data->environment.is_valid()) {
			if (RendererSceneRender::environment_get_sdfgi_enabled(p_render_data->environment) &&
				RendererSceneRenderRD::get_debug_draw_mode() != RSE::VIEWPORT_DEBUG_DRAW_UNSHADED) {
				using_sdfgi = true;
			}
			if (RendererSceneRender::environment_get_ssr_enabled(p_render_data->environment)) {
				if (!p_render_data->transparent_bg) {
					using_ssr = true;
				}
				else {
					WARN_PRINT_ONCE(
						"Screen-space reflections are not supported in viewports with a "
						"transparent background. Disabling SSR in transparent viewport.");
				}
			}
		}

		if (p_render_data->scene_data->view_count > 1) {
			color_pass_flags |= COLOR_PASS_FLAG_MULTIVIEW;
			// Try enabling here in case is_xr_enabled() returns false.
			SceneShaderForwardClustered::data->shader.enable_group(SceneShaderForwardClustered::SHADER_GROUP_MULTIVIEW);

			// Indicate pipelines for multiview are required.
			data->global_pipeline_data_required |= GPD_USE_MULTIVIEW;
		}

		color_framebuffer = rb_data->get_color_pass_fb(color_pass_flags);
		color_only_framebuffer = rb_data->get_color_only_fb();
		samplers = rb->get_samplers();
	}

	p_render_data->scene_data->emissive_exposure_normalization = -1.0;

	RD::draw_command_begin_label("Render Setup");

	_setup_lightmaps(
		p_render_data, *p_render_data->lightmaps, p_render_data->scene_data->cam_transform);
	_setup_voxelgis(*p_render_data->voxel_gi_instances);
	uint32_t depth_prepass_uniform_buffer_index = _setup_environment(
		p_render_data, is_reflection_probe, screen_size, screen_size, p_default_bg_color, false);

	// May have changed due to the above (light buffer enlarged, as an example).
	_update_render_base_uniform_set();

	_fill_render_list(RENDER_LIST_OPAQUE, p_render_data, PASS_MODE_COLOR, using_sdfgi,
		using_sdfgi || using_voxelgi, using_motion_pass);
	data->render_list[RENDER_LIST_OPAQUE].sort_by_key();
	data->render_list[RENDER_LIST_MOTION].sort_by_key();
	data->render_list[RENDER_LIST_ALPHA].sort_by_reverse_depth_and_priority();

	int* render_info =
		p_render_data->render_info
			? (*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
			: (int*)nullptr;
	_fill_instance_data(RENDER_LIST_OPAQUE, render_info);
	_fill_instance_data(RENDER_LIST_MOTION, render_info);
	_fill_instance_data(RENDER_LIST_ALPHA, render_info);

	RD::draw_command_end_label();

	if (!is_reflection_probe) {
		if (using_voxelgi) {
			depth_pass_mode = PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI;
		}
		else if (p_render_data->environment.is_valid()) {
			if (using_ssr || using_sdfgi ||
				RendererSceneRender::environment_get_ssao_enabled(p_render_data->environment) || using_ssil ||
				ce_needs_normal_roughness ||
				RendererSceneRenderRD::get_debug_draw_mode() ==
					RSE::VIEWPORT_DEBUG_DRAW_NORMAL_BUFFER ||
				data->scene_state.used_normal_texture) {
				depth_pass_mode = PASS_MODE_DEPTH_NORMAL_ROUGHNESS;
			}
		}
		else if (RendererSceneRenderRD::get_debug_draw_mode() ==
					   RSE::VIEWPORT_DEBUG_DRAW_NORMAL_BUFFER ||
				   data->scene_state.used_normal_texture) {
			depth_pass_mode = PASS_MODE_DEPTH_NORMAL_ROUGHNESS;
		}

		switch (depth_pass_mode) {
		case PASS_MODE_DEPTH: {
			depth_framebuffer = rb_data->get_depth_fb();
		} break;
		case PASS_MODE_DEPTH_NORMAL_ROUGHNESS: {
			depth_framebuffer =
				rb_data->get_depth_fb(RenderBufferDataForwardClustered::DEPTH_FB_ROUGHNESS);
			depth_pass_clear.push_back(Color(0, 0, 0, 0));
		} break;
		case PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI: {
			depth_framebuffer =
				rb_data->get_depth_fb(RenderBufferDataForwardClustered::DEPTH_FB_ROUGHNESS_VOXELGI);
			depth_pass_clear.push_back(Color(0, 0, 0, 0));
			depth_pass_clear.push_back(Color(0, 0, 0, 0));
		} break;
		default: {
		};
		}
	}

	bool using_sss = rb_data.is_valid() && !is_reflection_probe && data->scene_state.used_sss &&
					 RendererRD::SSEffects::sss_get_quality() != RSE::SUB_SURFACE_SCATTERING_QUALITY_DISABLED;

	if (using_sss && p_render_data->transparent_bg) {
		WARN_PRINT_ONCE("Sub-surface scattering is not supported in viewports with a transparent "
						"background. Disabling SSS in transparent viewport.");
		using_sss = false;
	}

	if ((using_sss || ce_needs_separate_specular) && !using_separate_specular) {
		using_separate_specular = true;
		color_pass_flags |= COLOR_PASS_FLAG_SEPARATE_SPECULAR;
		color_framebuffer = rb_data->get_color_pass_fb(color_pass_flags);
	}

	// Ensure this is allocated so we don't get a stutter the first time an object with SSS appears
	// on screen.
	if (data->global_surface_sss_used && !is_reflection_probe) {
		rb_data->ensure_specular();
	}

	if (data->global_surface_normal_texture_used && !is_reflection_probe) {
		rb_data->ensure_normal_roughness_texture();
	}

	if (using_sss || using_separate_specular || data->scene_state.used_lightmap || using_voxelgi ||
		data->global_surface_sss_used) {
		SceneShaderForwardClustered::enable_advanced_shader_group(p_render_data->scene_data->view_count > 1);
	}

	// Update the global pipeline requirements with all the features found to be in use in this
	// scene.
	if (depth_pass_mode == PASS_MODE_DEPTH_NORMAL_ROUGHNESS ||
		data->global_surface_normal_texture_used) {
		data->global_pipeline_data_required |= GPD_USE_NORMAL_AND_ROUGHNESS;
	}

	if (data->scene_state.used_lightmap || data->scene_state.lightmaps_used > 0) {
		data->global_pipeline_data_required |= GPD_USE_LIGHTMAPS;
	}

	if (using_voxelgi) {
		data->global_pipeline_data_required |= GPD_USE_VOXELGI;
	}

	if (using_separate_specular || data->global_surface_sss_used) {
		data->global_pipeline_data_required |= GPD_USE_SEPARATE_SPECULAR;
	}

	// Update the compiled pipelines if any of the requirements have changed.
	_update_dirty_geometry_pipelines();

	RID radiance_texture;
	bool draw_sky = false;
	bool draw_sky_fog_only = false;
	// We invert luminance_multiplier for sky so that we can combine it with exposure value.
	float sky_luminance_multiplier = 1.0 / rb->get_luminance_multiplier();
	float sky_brightness_multiplier = 1.0;

	Color clear_color;
	bool load_color = false;

	if (RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW) {
		clear_color = Color(0, 0, 0, 1); // in overdraw mode, BG should always be black
	}
	else if (RendererSceneRender::is_environment(p_render_data->environment)) {
		RSE::EnvironmentBG bg_mode = RendererSceneRender::environment_get_background(p_render_data->environment);
		float bg_energy_multiplier =
			RendererSceneRender::environment_get_bg_energy_multiplier(p_render_data->environment);
		bg_energy_multiplier *= RendererSceneRender::environment_get_bg_intensity(p_render_data->environment);
		RSE::EnvironmentReflectionSource reflection_source =
			RendererSceneRender::environment_get_reflection_source(p_render_data->environment);

		if (p_render_data->camera_attributes.is_valid()) {
			bg_energy_multiplier *=
				RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
					p_render_data->camera_attributes);
		}

		switch (bg_mode) {
		case RSE::ENV_BG_CLEAR_COLOR:
		case RSE::ENV_BG_COLOR: {
			clear_color = bg_mode == RSE::ENV_BG_CLEAR_COLOR
				? p_default_bg_color
				: RendererSceneRender::environment_get_bg_color(p_render_data->environment);
			clear_color = clear_color.srgb_to_linear();
			clear_color.r *= bg_energy_multiplier;
			clear_color.g *= bg_energy_multiplier;
			clear_color.b *= bg_energy_multiplier;
		} break;
		case RSE::ENV_BG_SKY: {
			draw_sky = !p_render_data->transparent_bg;
		} break;
		case RSE::ENV_BG_CANVAS: {
			if (!is_reflection_probe) {
				RID texture =
					RendererRD::TextureStorage::render_target_get_rd_texture(
						rb->get_render_target());
				bool convert_to_linear =
					!RendererRD::TextureStorage::render_target_is_using_hdr(
						rb->get_render_target());
				RendererRD::CopyEffects::copy_to_fb_rect(texture, color_only_framebuffer, Rect2i(), false,
					false, false, false, RID(), false, false, convert_to_linear);
			}
			load_color = true;
		} break;
		case RSE::ENV_BG_KEEP: {
			load_color = true;
		} break;
		case RSE::ENV_BG_CAMERA_FEED: {
		} break;
		default: {
		}
		}

		// setup sky if used for ambient, reflections, or background
		if (draw_sky || draw_sky_fog_only ||
			(reflection_source == RSE::ENV_REFLECTION_SOURCE_BG && bg_mode == RSE::ENV_BG_SKY) ||
			reflection_source == RSE::ENV_REFLECTION_SOURCE_SKY ||
			RendererSceneRender::environment_get_ambient_source(p_render_data->environment) ==
				RSE::ENV_AMBIENT_SOURCE_SKY) {
			RENDER_TIMESTAMP("Setup Sky");
			RD::draw_command_begin_label("Setup Sky");

			// Setup our sky render information for this frame/viewport
			RendererSceneRenderRD::data->sky.setup_sky(p_render_data, screen_size);

			sky_brightness_multiplier *= bg_energy_multiplier;

			RID sky_rid = RendererSceneRender::environment_get_sky(p_render_data->environment);
			if (sky_rid.is_valid()) {
				RendererSceneRenderRD::data->sky.update_radiance_buffers(rb, p_render_data->environment,
					p_render_data->scene_data->cam_transform.origin, RendererSceneRenderRD::data->time, sky_luminance_multiplier,
					sky_brightness_multiplier);
				radiance_texture = RendererSceneRenderRD::data->sky.sky_get_radiance_texture_rd(sky_rid);
			}
			else {
				// do not try to draw sky if invalid
				draw_sky = false;
			}

			if (draw_sky || draw_sky_fog_only) {
				// update sky half/quarter res buffers (if required)
				RendererSceneRenderRD::data->sky.update_res_buffers(rb, p_render_data->environment, RendererSceneRenderRD::data->time,
					sky_luminance_multiplier, sky_brightness_multiplier);
			}

			RD::draw_command_end_label();
		}

		if (bg_mode != RSE::ENV_BG_CLEAR_COLOR && bg_mode != RSE::ENV_BG_COLOR) {
			clear_color = clear_color.srgb_to_linear();
		}
	}
	else {
		clear_color = p_default_bg_color.srgb_to_linear();
	}

	// After this point clear_color has linear encoding.

	RSE::ViewportMSAA msaa = rb->get_msaa_3d();
	bool use_msaa = msaa != RSE::VIEWPORT_MSAA_DISABLED;

	bool ce_pre_opaque_resolved_color =
		use_msaa && RendererSceneRenderRD::_compositor_effects_has_flag(p_render_data,
						RSE::COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_COLOR,
						RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_PRE_OPAQUE);
	bool ce_post_opaque_resolved_color =
		use_msaa && RendererSceneRenderRD::_compositor_effects_has_flag(p_render_data,
						RSE::COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_COLOR,
						RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_OPAQUE);
	bool ce_pre_transparent_resolved_color =
		use_msaa && RendererSceneRenderRD::_compositor_effects_has_flag(p_render_data,
						RSE::COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_COLOR,
						RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_PRE_TRANSPARENT);

	bool ce_pre_opaque_resolved_depth =
		use_msaa && RendererSceneRenderRD::_compositor_effects_has_flag(p_render_data,
						RSE::COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_DEPTH,
						RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_PRE_OPAQUE);
	bool ce_post_opaque_resolved_depth =
		use_msaa && RendererSceneRenderRD::_compositor_effects_has_flag(p_render_data,
						RSE::COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_DEPTH,
						RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_OPAQUE);
	bool ce_pre_transparent_resolved_depth =
		use_msaa && RendererSceneRenderRD::_compositor_effects_has_flag(p_render_data,
						RSE::COMPOSITOR_EFFECT_FLAG_ACCESS_RESOLVED_DEPTH,
						RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_PRE_TRANSPARENT);

	bool debug_voxelgis =
		RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_VOXEL_GI_ALBEDO ||
		RendererSceneRenderRD::get_debug_draw_mode() ==
			RSE::VIEWPORT_DEBUG_DRAW_VOXEL_GI_LIGHTING ||
		RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_VOXEL_GI_EMISSION;
	bool debug_sdfgi_probes =
		RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_SDFGI_PROBES;
	bool force_depth_pre_pass = data->scene_state.used_opaque_stencil;
	bool depth_pre_pass = (force_depth_pre_pass || bool(GLOBAL_GET_CACHED(bool,
													   "rendering/driver/depth_prepass/enable"))) &&
						  depth_framebuffer.is_valid();

	SceneShaderForwardClustered::ShaderSpecialization base_specialization =
		SceneShaderForwardClustered::data->default_specialization;
	base_specialization.set_use_depth_fog(p_render_data->environment.is_valid() &&
										RendererSceneRender::environment_get_fog_mode(p_render_data->environment) ==
											RSE::EnvironmentFogMode::ENV_FOG_MODE_DEPTH);

	bool using_ssao = depth_pre_pass && !is_reflection_probe &&
					  p_render_data->environment.is_valid() &&
					  RendererSceneRender::environment_get_ssao_enabled(p_render_data->environment);

	if (depth_pre_pass) { // depth pre pass
		bool needs_pre_resolve =
			RendererSceneRenderRD::_needs_post_prepass_render(p_render_data, using_sdfgi || using_voxelgi);
		if (needs_pre_resolve) {
			RENDER_TIMESTAMP("GI + Render Depth Pre-Pass (Parallel)");
		}
		else {
			RENDER_TIMESTAMP("Render Depth Pre-Pass");
		}

		RD::draw_command_begin_label("Render Depth Pre-Pass");

		RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_OPAQUE, nullptr,
			is_multiview, RID(), samplers, depth_prepass_uniform_buffer_index);

		bool finish_depth = using_ssao || using_ssil || using_sdfgi || using_voxelgi ||
							ce_pre_opaque_resolved_depth || ce_post_opaque_resolved_depth;
		RenderListParameters render_list_params = make_render_list_params(data->render_list[RENDER_LIST_OPAQUE].elements.ptr(),
			data->render_list[RENDER_LIST_OPAQUE].element_info.ptr(),
			data->render_list[RENDER_LIST_OPAQUE].elements.size(), reverse_cull, depth_pass_mode, 0,
			rb_data.is_null(), p_render_data->directional_light_soft_shadows, rp_uniform_set,
			RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_WIREFRAME,
			Vector2(), p_render_data->scene_data->lod_distance_multiplier,
			p_render_data->scene_data->screen_mesh_lod_threshold,
			p_render_data->scene_data->view_count, 0, base_specialization);
		_render_list_with_draw_list(&render_list_params, depth_framebuffer,
			RD::DrawFlags(needs_pre_resolve ? RD::DRAW_DEFAULT_ALL : RD::DRAW_CLEAR_ALL),
			depth_pass_clear, 0.0f, 0u, p_render_data->render_region);

		RD::draw_command_end_label();

		if (use_msaa) {
			RENDER_TIMESTAMP("Resolve Depth Pre-Pass (MSAA)");
			RD::draw_command_begin_label("Resolve Depth Pre-Pass (MSAA)");
			if (depth_pass_mode == PASS_MODE_DEPTH_NORMAL_ROUGHNESS ||
				depth_pass_mode == PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI) {
				for (uint32_t v = 0; v < rb->get_view_count(); v++) {
					RendererSceneRenderRD::data->resolve_effects->resolve_gi(rb->get_depth_msaa(v),
						rb_data->get_normal_roughness_msaa(v),
						using_voxelgi ? rb_data->get_voxelgi_msaa(v) : RID(),
						rb->get_depth_texture(v), rb_data->get_normal_roughness(v),
						using_voxelgi ? rb_data->get_voxelgi(v) : RID(), rb->get_internal_size(),
						texture_multisamples[msaa]);
				}
			}
			else if (finish_depth) {
				for (uint32_t v = 0; v < rb->get_view_count(); v++) {
					RendererSceneRenderRD::data->resolve_effects->resolve_depth(rb->get_depth_msaa(v), rb->get_depth_texture(v),
						rb->get_internal_size(), texture_multisamples[msaa]);
				}
			}
			RD::draw_command_end_label();
		}
	}

	{
		if (ce_pre_opaque_resolved_color) {
			// We haven't rendered color data yet so...
			WARN_PRINT_ONCE("Pre opaque rendering effects can't access resolved color buffers.");
		}

		if (ce_pre_opaque_resolved_depth && !depth_pre_pass) {
			// We haven't rendered depth data yet so...
			WARN_PRINT_ONCE("Pre opaque rendering effects can't access resolved depth buffers.");
		}

		RENDER_TIMESTAMP("Process Pre Opaque Compositor Effects");
		RendererSceneRenderRD::_process_compositor_effects(RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_PRE_OPAQUE, p_render_data);
	}

	RID normal_roughness_views[RendererSceneRender::MAX_RENDER_VIEWS];
	if (rb_data.is_valid() && rb_data->has_normal_roughness()) {
		for (uint32_t v = 0; v < rb->get_view_count(); v++) {
			normal_roughness_views[v] = rb_data->get_normal_roughness(v);
		}
	}
	_pre_opaque_render(p_render_data, using_ssao, using_ssil, using_ssr,
		using_sdfgi || using_voxelgi, normal_roughness_views,
		rb_data.is_valid() && rb_data->has_voxelgi() ? rb_data->get_voxelgi() : RID());

	if (data->current_cluster_builder) {
		base_specialization.set_cluster_has_area_light(
			data->current_cluster_builder->get_cluster_count_by_type(
				ClusterBuilderRD::ELEMENT_TYPE_AREA_LIGHT) != 0);
	}

	RENDER_TIMESTAMP("Render Opaque Pass");

	RD::draw_command_begin_label("Render Opaque Pass");

	p_render_data->scene_data->directional_light_count = p_render_data->directional_light_count;
	p_render_data->scene_data->opaque_prepass_threshold = 0.0f;

	// Shadow pass can change the base uniform set samplers.
	_update_render_base_uniform_set();

	uint32_t opaque_pass_uniform_buffer_index = _setup_environment(p_render_data,
		is_reflection_probe, screen_size, screen_size, p_default_bg_color, true, using_motion_pass);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_OPAQUE, p_render_data,
		is_multiview, radiance_texture, samplers, opaque_pass_uniform_buffer_index, true);

	{
		bool render_motion_pass = !data->render_list[RENDER_LIST_MOTION].elements.is_empty();

		{
			Vector<Color> c;
			if (!load_color) {
				if (using_separate_specular || rb_data.is_valid()) {
					// Effects that rely on separate specular, like subsurface scattering, must
					// clear the alpha to zero.
					clear_color.a = 0;
				}
				c.push_back(clear_color);

				if (rb_data.is_valid()) {
					c.push_back(Color(0, 0, 0, 0)); // Separate specular.
					c.push_back(Color(0, 0, 0, 0)); // Motion vector. Pushed to the clear color
													// vector even if the framebuffer isn't bound.
				}
			}

			uint32_t opaque_color_pass_flags =
				using_motion_pass ? (color_pass_flags & ~uint32_t(COLOR_PASS_FLAG_MOTION_VECTORS))
								  : color_pass_flags;
			RID opaque_framebuffer = using_motion_pass
										 ? rb_data->get_color_pass_fb(opaque_color_pass_flags)
										 : color_framebuffer;
			RenderListParameters render_list_params = make_render_list_params(data->render_list[RENDER_LIST_OPAQUE].elements.ptr(),
				data->render_list[RENDER_LIST_OPAQUE].element_info.ptr(),
				data->render_list[RENDER_LIST_OPAQUE].elements.size(), reverse_cull, PASS_MODE_COLOR,
				opaque_color_pass_flags, rb_data.is_null(),
				p_render_data->directional_light_soft_shadows, rp_uniform_set,
				RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_WIREFRAME,
				Vector2(), p_render_data->scene_data->lod_distance_multiplier,
				p_render_data->scene_data->screen_mesh_lod_threshold,
				p_render_data->scene_data->view_count, 0, base_specialization);
			_render_list_with_draw_list(&render_list_params, opaque_framebuffer,
				RD::DrawFlags(load_color ? RD::DRAW_DEFAULT_ALL : RD::DRAW_CLEAR_COLOR_ALL) |
					(depth_pre_pass ? RD::DRAW_DEFAULT_ALL : RD::DRAW_CLEAR_DEPTH),
				c, 0.0f, 0u, p_render_data->render_region);
		}

		RD::draw_command_end_label();

		if (using_motion_pass) {
			if (scale_type == SCALE_MFX) {
				data->motion_vectors_store->process(rb, p_render_data->scene_data->cam_projection,
					p_render_data->scene_data->cam_transform,
					p_render_data->scene_data->prev_cam_projection,
					p_render_data->scene_data->prev_cam_transform);
			}
		}

		if (render_motion_pass) {
			RD::draw_command_begin_label("Render Motion Pass");

			RENDER_TIMESTAMP("Render Motion Pass");

			rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_MOTION, p_render_data,
				is_multiview, radiance_texture, samplers, opaque_pass_uniform_buffer_index, true);

			RenderListParameters render_list_params = make_render_list_params(data->render_list[RENDER_LIST_MOTION].elements.ptr(),
				data->render_list[RENDER_LIST_MOTION].element_info.ptr(),
				data->render_list[RENDER_LIST_MOTION].elements.size(), reverse_cull, PASS_MODE_COLOR,
				color_pass_flags, rb_data.is_null(), p_render_data->directional_light_soft_shadows,
				rp_uniform_set,
				RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_WIREFRAME,
				Vector2(), p_render_data->scene_data->lod_distance_multiplier,
				p_render_data->scene_data->screen_mesh_lod_threshold,
				p_render_data->scene_data->view_count, 0, base_specialization);
			_render_list_with_draw_list(&render_list_params, color_framebuffer);

			RD::draw_command_end_label();
		}
	}

	{
		if (ce_post_opaque_resolved_color) {
			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				RD::texture_resolve_multisample(rb->get_color_msaa(v), rb->get_internal_texture(v));
			}
		}

		if (ce_post_opaque_resolved_depth) {
			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				RendererSceneRenderRD::data->resolve_effects->resolve_depth(rb->get_depth_msaa(v), rb->get_depth_texture(v),
					rb->get_internal_size(), texture_multisamples[msaa]);
			}
		}

		RENDER_TIMESTAMP("Process Post Opaque Compositor Effects");
		RendererSceneRenderRD::_process_compositor_effects(
			RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_OPAQUE, p_render_data);
	}

	if (debug_sdfgi_probes) {
		Projection dc;
		dc.set_depth_correction(true);
		Projection cms[RendererSceneRender::MAX_RENDER_VIEWS];
		for (uint32_t v = 0; v < p_render_data->scene_data->view_count; v++) {
			cms[v] = (dc * p_render_data->scene_data->view_projection[v]) *
					 Projection(p_render_data->scene_data->cam_transform.affine_inverse());
		}
		RendererSceneRenderRD::_debug_sdfgi_probes(rb, color_only_framebuffer, p_render_data->scene_data->view_count, cms);
	}

	if (use_msaa) {
		RENDER_TIMESTAMP("Resolve MSAA");

		if (data->scene_state.used_screen_texture || using_separate_specular ||
			ce_pre_transparent_resolved_color) {
			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				RD::texture_resolve_multisample(rb->get_color_msaa(v), rb->get_internal_texture(v));
			}
			if (using_separate_specular) {
				for (uint32_t v = 0; v < rb->get_view_count(); v++) {
					RD::texture_resolve_multisample(
						rb_data->get_specular_msaa(v), rb_data->get_specular(v));
				}
			}
		}

		if (data->scene_state.used_depth_texture || data->scene_state.used_normal_texture ||
			using_separate_specular || ce_needs_normal_roughness ||
			ce_pre_transparent_resolved_depth) {
			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				RendererSceneRenderRD::data->resolve_effects->resolve_depth(rb->get_depth_msaa(v), rb->get_depth_texture(v),
					rb->get_internal_size(), texture_multisamples[msaa]);
			}
		}
	}

	{
		RENDER_TIMESTAMP("Process Post Sky Compositor Effects");
		// Don't need to check for depth or color resolve here, we've already triggered it.
		RendererSceneRenderRD::_process_compositor_effects(RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_SKY, p_render_data);
	}

	if (using_separate_specular) {
		if (using_sss) {
			RENDER_TIMESTAMP("Sub-Surface Scattering");
			RD::draw_command_begin_label("Process Sub-Surface Scattering");
			_process_sss(rb, p_render_data->scene_data->cam_projection);
			RD::draw_command_end_label();
		}

		{
			// just mix specular back
			RENDER_TIMESTAMP("Merge Specular");
			RendererRD::CopyEffects::merge_specular(color_only_framebuffer, rb_data->get_specular(),
				!use_msaa ? RID() : rb->get_internal_texture(), RID(),
				p_render_data->scene_data->view_count);
		}
	}

	if (rb_data.is_valid() && using_upscaling) {
		// Make sure the upscaled texture is initialized, but not necessarily filled, before running
		// screen copies so it properly detect if a dedicated copy texture should be used.
		rb->ensure_upscaled();
	}

	if (data->scene_state.used_screen_texture || data->global_surface_screen_texture_used) {
		RENDER_TIMESTAMP("Copy Screen Texture");

		RendererSceneRenderRD::_render_buffers_ensure_screen_texture(p_render_data);

		if (data->scene_state.used_screen_texture) {
			// Copy screen texture to backbuffer so we can read from it
			RendererSceneRenderRD::_render_buffers_copy_screen_texture(p_render_data);
		}
	}

	if (data->scene_state.used_depth_texture || data->global_surface_depth_texture_used) {
		RENDER_TIMESTAMP("Copy Depth Texture");

		RendererSceneRenderRD::_render_buffers_ensure_depth_texture(p_render_data);

		if (data->scene_state.used_depth_texture) {
			// Copy depth texture to backbuffer so we can read from it
			RendererSceneRenderRD::_render_buffers_copy_depth_texture(p_render_data);
		}
	}

	{
		if (using_separate_specular) {
			// Our specular will be combined back in (and effects, subsurface scattering and/or ssr
			// applied), so if we've requested this, we need another copy. Fairly unlikely scenario
			// though.

			if (ce_pre_transparent_resolved_color) {
				for (uint32_t v = 0; v < rb->get_view_count(); v++) {
					RD::texture_resolve_multisample(
						rb->get_color_msaa(v), rb->get_internal_texture(v));
				}
			}

			if (ce_pre_transparent_resolved_depth) {
				for (uint32_t v = 0; v < rb->get_view_count(); v++) {
					RendererSceneRenderRD::data->resolve_effects->resolve_depth(rb->get_depth_msaa(v), rb->get_depth_texture(v),
						rb->get_internal_size(), texture_multisamples[msaa]);
				}
			}
		}

		RENDER_TIMESTAMP("Process Pre Transparent Compositor Effects");
		RendererSceneRenderRD::_process_compositor_effects(
			RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_PRE_TRANSPARENT, p_render_data);
	}

	RENDER_TIMESTAMP("Render 3D Transparent Pass");

	RD::draw_command_begin_label("Render 3D Transparent Pass");

	uint32_t transparent_pass_uniform_buffer_index = _setup_environment(
		p_render_data, is_reflection_probe, screen_size, screen_size, p_default_bg_color, false);

	rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_ALPHA, p_render_data, is_multiview,
		radiance_texture, samplers, transparent_pass_uniform_buffer_index, true);

	{
		uint32_t transparent_color_pass_flags =
			(color_pass_flags | uint32_t(COLOR_PASS_FLAG_TRANSPARENT)) &
			~uint32_t(COLOR_PASS_FLAG_SEPARATE_SPECULAR);
		// Motion vectors should not be overwritten by transparent objects.
		transparent_color_pass_flags &= ~uint32_t(COLOR_PASS_FLAG_MOTION_VECTORS);

		RID alpha_framebuffer = rb_data.is_valid()
									? rb_data->get_color_pass_fb(transparent_color_pass_flags)
									: color_only_framebuffer;
		RenderListParameters render_list_params = make_render_list_params(data->render_list[RENDER_LIST_ALPHA].elements.ptr(),
			data->render_list[RENDER_LIST_ALPHA].element_info.ptr(),
			data->render_list[RENDER_LIST_ALPHA].elements.size(), reverse_cull, PASS_MODE_COLOR,
			transparent_color_pass_flags, rb_data.is_null(),
			p_render_data->directional_light_soft_shadows, rp_uniform_set,
			RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_WIREFRAME,
			Vector2(), p_render_data->scene_data->lod_distance_multiplier,
			p_render_data->scene_data->screen_mesh_lod_threshold,
			p_render_data->scene_data->view_count, 0, base_specialization);
		_render_list_with_draw_list(&render_list_params, alpha_framebuffer, RD::DRAW_DEFAULT_ALL,
			Vector<Color>(), 0.0f, 0u, p_render_data->render_region);
	}

	RD::draw_command_end_label();

	RENDER_TIMESTAMP("Resolve");

	RD::draw_command_begin_label("Resolve");

	if (rb_data.is_valid() && use_msaa) {
		bool resolve_velocity_buffer = (using_taa || using_upscaling || ce_needs_motion_vectors) &&
									   rb->has_velocity_buffer(true);
		for (uint32_t v = 0; v < rb->get_view_count(); v++) {
			RD::texture_resolve_multisample(rb->get_color_msaa(v), rb->get_internal_texture(v));
			RendererSceneRenderRD::data->resolve_effects->resolve_depth(rb->get_depth_msaa(v), rb->get_depth_texture(v),
				rb->get_internal_size(), texture_multisamples[msaa]);

			if (resolve_velocity_buffer) {
				RD::texture_resolve_multisample(
					rb->get_velocity_buffer(true, v), rb->get_velocity_buffer(false, v));
			}
		}
	}

	RD::draw_command_end_label();

	RD::draw_command_begin_label("Copy Framebuffer for SSIL/SSR");
	if (using_ssil || using_ssr) {
		RENDER_TIMESTAMP("Copy Final Framebuffer (SSIL/SSR)");
		_copy_framebuffer_to_ss_effects(rb, using_ssil, using_ssr);
	}
	RD::draw_command_end_label();

	{
		RENDER_TIMESTAMP("Process Post Transparent Compositor Effects");
		RendererSceneRenderRD::_process_compositor_effects(
			RSE::COMPOSITOR_EFFECT_CALLBACK_TYPE_POST_TRANSPARENT, p_render_data);
	}

	if (rb_data.is_valid() && (using_upscaling || using_taa)) {
		if (scale_type == SCALE_FSR2) {
			rb_data->ensure_fsr2(data->fsr2_effect);

			RID exposure;
			if (RendererCameraAttributes::camera_attributes_uses_auto_exposure(
					p_render_data->camera_attributes)) {
				exposure = RendererSceneRenderRD::data->luminance->get_current_luminance_buffer(rb);
			}

			RD::draw_command_begin_label("FSR2");
			RENDER_TIMESTAMP("FSR2");

			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				real_t fov = p_render_data->scene_data->cam_projection.get_fov();
				real_t aspect = p_render_data->scene_data->cam_projection.get_aspect();
				real_t fovy = p_render_data->scene_data->cam_projection.get_fovy(fov, 1.0 / aspect);
				Vector2 jitter =
					p_render_data->scene_data->taa_jitter * Vector2(rb->get_internal_size()) * 0.5f;
				RendererRD::FSR2Effect::Parameters params;
				std::get<0>(params) = rb_data->get_fsr2_context();
				std::get<1>(params) = rb->get_internal_size();
				std::get<13>(params) = CLAMP(1.0f - (rb->get_fsr_sharpness() / 2.0f), 0.0f, 1.0f);
				std::get<2>(params) = rb->get_internal_texture(v);
				std::get<3>(params) = rb->get_depth_texture(v);
				std::get<4>(params) = rb->get_velocity_buffer(false, v);
				std::get<5>(params) = rb->get_internal_texture_reactive(v);
				std::get<6>(params) = exposure;
				std::get<7>(params) = rb->get_upscaled_texture(v);
				std::get<8>(params) = p_render_data->scene_data->z_near;
				std::get<9>(params) = p_render_data->scene_data->z_far;
				std::get<10>(params) = fovy;
				std::get<11>(params) = jitter;
				std::get<12>(params) = float(RendererSceneRenderRD::data->time_step);
				std::get<14>(params) =
					false; // FIXME: The engine does not provide a way to reset the accumulation.

				Projection correction;
				correction.set_depth_correction(true, true, false);

				const Projection& prev_proj = p_render_data->scene_data->prev_cam_projection;
				const Projection& cur_proj = p_render_data->scene_data->cam_projection;
				const Transform3D& prev_transform = p_render_data->scene_data->prev_cam_transform;
				const Transform3D& cur_transform = p_render_data->scene_data->cam_transform;
				std::get<15>(params) = (correction * prev_proj) * prev_transform.affine_inverse() *
									  cur_transform * (correction * cur_proj).inverse();

				data->fsr2_effect->upscale(params);
			}

			RD::draw_command_end_label();
		}
		else if (scale_type == SCALE_MFX) {
#ifdef METAL_MFXTEMPORAL_ENABLED
			bool reset = rb_data->ensure_mfx_temporal(data->mfx_temporal_effect);

			RID exposure;
			if (RendererCameraAttributes::camera_attributes_uses_auto_exposure(
					p_render_data->camera_attributes)) {
				exposure = luminance->get_current_luminance_buffer(rb);
			}

			RD::draw_command_begin_label("MetalFX Temporal");
			// Scale to ±0.5.
			Vector2 jitter = p_render_data->scene_data->taa_jitter * 0.5f;
			jitter *= Vector2(1.0, -1.0); // Flip y-axis as bottom left is origin.

			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				RendererRD::MFXTemporalEffect::Params params;
				std::get<0>(params) = rb->get_internal_texture(v);
				std::get<1>(params) = rb->get_depth_texture(v);
				std::get<2>(params) = rb->get_velocity_buffer(false, v);
				std::get<3>(params) = exposure;
				std::get<4>(params) = rb->get_upscaled_texture(v);
				std::get<5>(params) = jitter;
				std::get<6>(params) = reset;

				data->mfx_temporal_effect->process(rb_data->get_mfx_temporal_context(), params);
			}

			RD::draw_command_end_label();
#endif
		}
		else if (using_taa) {
			RD::draw_command_begin_label("TAA");
			RENDER_TIMESTAMP("TAA");
			data->taa->process(rb, rb->get_base_data_format(), p_render_data->scene_data->z_near,
				p_render_data->scene_data->z_far);
			RD::draw_command_end_label();
		}
	}

	if (rb_data.is_valid()) {
		_debug_draw_cluster(rb);

		RENDER_TIMESTAMP("Tonemap");

		RendererSceneRenderRD::_render_buffers_post_process_and_tonemap(p_render_data);
	}

	if (rb_data.is_valid()) {
		_render_buffers_debug_draw(p_render_data);

		if (RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_SDFGI &&
			rb->has_custom_data(RB_SCOPE_SDFGI)) {
			Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
			Vector<RID> view_rids;

			// SDFGI renders at internal resolution, need to check if our debug correctly supports
			// outputting upscaled.
			Size2i size = rb->get_internal_size();
			RID source_texture = rb->get_internal_texture();
			for (uint32_t v = 0; v < rb->get_view_count(); v++) {
				view_rids.push_back(rb->get_internal_texture(v));
			}

			sdfgi->debug_draw(p_render_data->scene_data->view_count,
				p_render_data->scene_data->view_projection,
				p_render_data->scene_data->cam_transform, size.x, size.y, rb->get_render_target(),
				source_texture, view_rids);
		}
	}
}

void RenderForwardClustered::_render_buffers_debug_draw(const RenderDataRD* p_render_data)
{
	Ref<RenderSceneBuffersRD> rb = p_render_data->render_buffers;
	ERR_FAIL_COND(rb.is_null());

	Ref<RenderBufferDataForwardClustered> rb_data = rb->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);
	ERR_FAIL_COND(rb_data.is_null());

	RendererSceneRenderRD::_render_buffers_debug_draw(p_render_data);

	RID render_target = rb->get_render_target();

	if (RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_SSAO &&
		rb->has_texture(RB_SCOPE_SSAO, RB_FINAL)) {
		RID final = rb->get_texture_slice(RB_SCOPE_SSAO, RB_FINAL, 0, 0);
		Size2i rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);
		RendererRD::CopyEffects::copy_to_fb_rect(final,
			RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target),
			Rect2(Vector2(), rtsize), false, true);
	}

	if (RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_SSIL &&
		rb->has_texture(RB_SCOPE_SSIL, RB_FINAL)) {
		RID final = rb->get_texture_slice(RB_SCOPE_SSIL, RB_FINAL, 0, 0);
		Size2i rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);
		RendererRD::CopyEffects::copy_to_fb_rect(final,
			RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target),
			Rect2(Vector2(), rtsize), false, false);
	}

	if (RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_GI_BUFFER &&
		rb->has_texture(RB_SCOPE_GI, RB_TEX_AMBIENT)) {
		Size2i rtsize = RendererRD::TextureStorage::render_target_get_size(render_target);
		RID ambient_texture = rb->get_texture(RB_SCOPE_GI, RB_TEX_AMBIENT);
		RID reflection_texture = rb->get_texture(RB_SCOPE_GI, RB_TEX_REFLECTION);
		RendererRD::CopyEffects::copy_to_fb_rect(ambient_texture,
			RendererRD::TextureStorage::render_target_get_rd_framebuffer(render_target),
			Rect2(Vector2(), rtsize), false, false, false, true, reflection_texture,
			rb->get_view_count() > 1);
	}
}

void RenderForwardClustered::_render_shadow_pass(RID p_light, RID p_shadow_atlas, int p_pass,
	const PagedArray<RenderGeometryInstance*>& p_instances, float p_lod_distance_multiplier,
	float p_screen_mesh_lod_threshold, bool p_open_pass, bool p_close_pass, bool p_clear_region,
	RenderingServerTypes::RenderInfo* p_render_info, const Size2i& p_viewport_size,
	const Transform3D& p_main_cam_transform)
{
	ERR_FAIL_COND(!RendererRD::LightStorage::owns_light_instance(p_light));

	RID base = RendererRD::LightStorage::light_instance_get_base_light(p_light);

	Rect2i atlas_rect;
	uint32_t atlas_size = 1;
	RID atlas_fb;

	bool reverse_cull_face = RendererRD::LightStorage::light_get_reverse_cull_face_mode(base);
	bool using_dual_paraboloid = false;
	bool using_dual_paraboloid_flip = false;
	Vector2i dual_paraboloid_offset;
	RID render_fb;
	RID render_texture;
	float zfar;

	bool use_pancake = false;
	bool render_cubemap = false;
	bool finalize_cubemap = false;

	bool flip_y = false;

	Projection light_projection;
	Transform3D light_transform;

	if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_DIRECTIONAL) {
		// set pssm stuff
		uint64_t last_scene_shadow_pass = RendererRD::LightStorage::light_instance_get_shadow_pass(p_light);
		if (last_scene_shadow_pass != RendererSceneRenderRD::get_scene_pass()) {
			RendererRD::LightStorage::light_instance_set_directional_rect(
				p_light, RendererRD::LightStorage::get_directional_shadow_rect());
			RendererRD::LightStorage::directional_shadow_increase_current_light();
			RendererRD::LightStorage::light_instance_set_shadow_pass(p_light, RendererSceneRenderRD::get_scene_pass());
		}

		use_pancake =
			RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE) > 0;
		light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, p_pass);
		light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, p_pass);

		atlas_rect = RendererRD::LightStorage::light_instance_get_directional_rect(p_light);

		if (RendererRD::LightStorage::light_directional_get_shadow_mode(base) ==
			RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS) {
			atlas_rect.size.width /= 2;
			atlas_rect.size.height /= 2;

			if (p_pass == 1) {
				atlas_rect.position.x += atlas_rect.size.width;
			}
			else if (p_pass == 2) {
				atlas_rect.position.y += atlas_rect.size.height;
			}
			else if (p_pass == 3) {
				atlas_rect.position += atlas_rect.size;
			}
		}
		else if (RendererRD::LightStorage::light_directional_get_shadow_mode(base) ==
				   RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS) {
			atlas_rect.size.height /= 2;

			if (p_pass == 0) {
			}
			else {
				atlas_rect.position.y += atlas_rect.size.height;
			}
		}

		float directional_shadow_size = RendererRD::LightStorage::directional_shadow_get_size();
		Rect2 atlas_rect_norm = atlas_rect;
		atlas_rect_norm.position /= directional_shadow_size;
		atlas_rect_norm.size /= directional_shadow_size;
		RendererRD::LightStorage::light_instance_set_directional_shadow_atlas_rect(
			p_light, p_pass, atlas_rect_norm);

		zfar = RendererLightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE);

		render_fb = RendererRD::LightStorage::direction_shadow_get_fb();
		render_texture = RID();
		flip_y = true;

	}
	else {
		// set from shadow atlas

		ERR_FAIL_COND(!RendererRD::LightStorage::owns_shadow_atlas(p_shadow_atlas));
		ERR_FAIL_COND(!RendererRD::LightStorage::shadow_atlas_owns_light_instance(p_shadow_atlas, p_light));

		RendererLightStorage::shadow_atlas_update(p_shadow_atlas);

		uint32_t key = RendererRD::LightStorage::shadow_atlas_get_light_instance_key(p_shadow_atlas, p_light);

		uint32_t quadrant = (key >> RendererRD::LightStorage::QUADRANT_SHIFT) & 0x3;
		uint32_t shadow = key & RendererRD::LightStorage::SHADOW_INDEX_MASK;
		uint32_t subdivision =
			RendererRD::LightStorage::shadow_atlas_get_quadrant_subdivision(p_shadow_atlas, quadrant);

		ERR_FAIL_INDEX((int)shadow,
			RendererRD::LightStorage::shadow_atlas_get_quadrant_shadow_size(p_shadow_atlas, quadrant));

		uint32_t shadow_atlas_size = RendererRD::LightStorage::shadow_atlas_get_size(p_shadow_atlas);
		uint32_t quadrant_size = shadow_atlas_size >> 1;

		atlas_rect.position.x = (quadrant & 1) * quadrant_size;
		atlas_rect.position.y = (quadrant >> 1) * quadrant_size;

		uint32_t shadow_size = (quadrant_size / subdivision);
		atlas_rect.position.x += (shadow % subdivision) * shadow_size;
		atlas_rect.position.y += (shadow / subdivision) * shadow_size;

		atlas_rect.size.width = shadow_size;
		atlas_rect.size.height = shadow_size;

		zfar = RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE);

		if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_OMNI) {
			bool wrap = (shadow + 1) % subdivision == 0;
			dual_paraboloid_offset = wrap ? Vector2i(1 - subdivision, 1) : Vector2i(1, 0);

			if (RendererRD::LightStorage::light_omni_get_shadow_mode(base) == RSE::LIGHT_OMNI_SHADOW_CUBE) {
				render_texture = RendererRD::LightStorage::get_cubemap(shadow_size / 2);
				render_fb = RendererRD::LightStorage::get_cubemap_fb(shadow_size / 2, p_pass);

				light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, p_pass);
				light_transform =
					RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, p_pass);
				render_cubemap = true;
				finalize_cubemap = p_pass == 5;
				atlas_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);

				atlas_size = shadow_atlas_size;

				if (p_pass == 0) {
					_render_shadow_begin();
				}

			}
			else {
				atlas_rect.position.x += 1;
				atlas_rect.position.y += 1;
				atlas_rect.size.x -= 2;
				atlas_rect.size.y -= 2;

				atlas_rect.position += p_pass * atlas_rect.size * dual_paraboloid_offset;

				light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, 0);
				light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, 0);

				using_dual_paraboloid = true;
				using_dual_paraboloid_flip = p_pass == 1;
				render_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);
				flip_y = true;
			}

		}
		else if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_SPOT) {
			light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, 0);
			light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, 0);

			render_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);

			flip_y = true;
		}
		else if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_AREA) {
			Vector2 area_size = RendererRD::LightStorage::light_area_get_size(base);

			zfar = RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE) +
				   area_size.length() / 2.0;

			light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, 0);

			light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, 0);

			render_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);

			flip_y = true;

			using_dual_paraboloid = true;
		}
	}

	if (render_cubemap) {
		// rendering to cubemap
		_render_shadow_append(render_fb, p_instances, light_projection, light_transform, zfar, 0, 0,
			reverse_cull_face, false, false, use_pancake, p_lod_distance_multiplier,
			p_screen_mesh_lod_threshold, Rect2(), false, true, true, true, p_render_info,
			p_viewport_size, p_main_cam_transform);
		if (finalize_cubemap) {
			_render_shadow_process();
			_render_shadow_end();
			// reblit
			Rect2 atlas_rect_norm = atlas_rect;
			atlas_rect_norm.position /= float(atlas_size);
			atlas_rect_norm.size /= float(atlas_size);
			RendererRD::CopyEffects::copy_cubemap_to_dp(render_texture, atlas_fb, atlas_rect_norm,
				atlas_rect.size, light_projection.get_z_near(), zfar, false);
			atlas_rect_norm.position += Vector2(dual_paraboloid_offset) * atlas_rect_norm.size;
			RendererRD::CopyEffects::copy_cubemap_to_dp(render_texture, atlas_fb, atlas_rect_norm,
				atlas_rect.size, light_projection.get_z_near(), zfar, true);

			// restore transform so it can be properly used
			RendererRD::LightStorage::light_instance_set_shadow_transform(p_light, Projection(),
				RendererRD::LightStorage::light_instance_get_base_transform(p_light), zfar, 0, 0, 0);
		}

	}
	else {
		// render shadow
		_render_shadow_append(render_fb, p_instances, light_projection, light_transform, zfar, 0, 0,
			reverse_cull_face, using_dual_paraboloid, using_dual_paraboloid_flip, use_pancake,
			p_lod_distance_multiplier, p_screen_mesh_lod_threshold, atlas_rect, flip_y,
			p_clear_region, p_open_pass, p_close_pass, p_render_info, p_viewport_size,
			p_main_cam_transform);
	}
}

void RenderForwardClustered::_render_shadow_begin()
{
	data->scene_state.shadow_passes.clear();
	RD::draw_command_begin_label("Shadow Setup");
	_update_render_base_uniform_set();

	data->render_list[RENDER_LIST_SECONDARY].clear();
	// No need to reset scene_state.curr_gpu_ptr or
	// scene_state.instance_buffer[RENDER_LIST_SECONDARY] because _fill_instance_data will do that
	// if it detects p_offset == 0u.
}

void RenderForwardClustered::_render_shadow_append(RID p_framebuffer,
	const PagedArray<RenderGeometryInstance*>& p_instances, const Projection& p_projection,
	const Transform3D& p_transform, float p_zfar, float p_bias, float p_normal_bias,
	bool p_reverse_cull_face, bool p_use_dp, bool p_use_dp_flip, bool p_use_pancake,
	float p_lod_distance_multiplier, float p_screen_mesh_lod_threshold, const Rect2i& p_rect,
	bool p_flip_y, bool p_clear_region, bool p_begin, bool p_end,
	RenderingServerTypes::RenderInfo* p_render_info, const Size2i& p_viewport_size,
	const Transform3D& p_main_cam_transform)
{
	SceneState::ShadowPass shadow_pass;

	RenderSceneDataRD scene_data;
	scene_data.flip_y = !p_flip_y; // Q: Why is this inverted? Do we assume flip in shadow logic?
	scene_data.cam_projection = p_projection;
	scene_data.cam_transform = p_transform;
	scene_data.view_projection[0] = p_projection;
	scene_data.z_far = p_zfar;
	scene_data.z_near = 0.0;
	scene_data.lod_distance_multiplier = p_lod_distance_multiplier;
	scene_data.dual_paraboloid_side = p_use_dp_flip ? -1 : 1;
	scene_data.opaque_prepass_threshold = 0.1f;
	scene_data.time = RendererSceneRenderRD::data->time;
	scene_data.time_step = RendererSceneRenderRD::data->time_step;
	scene_data.main_cam_transform = p_main_cam_transform;
	scene_data.shadow_pass = true;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.cluster_size = 1;
	render_data.cluster_max_elements = 32;
	render_data.instances = &p_instances;
	render_data.render_info = p_render_info;

	Size2i screen_size = RD::framebuffer_get_size(p_framebuffer);
	Size2i viewport_size = p_rect.size;
	if (viewport_size == Size2()) {
		viewport_size = screen_size;
	}
	uint32_t uniform_buffer_index = _setup_environment(
		&render_data, true, screen_size, viewport_size, Color(), false, false, p_use_pancake);

	if (RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_DISABLE_LOD) {
		scene_data.screen_mesh_lod_threshold = 0.0;
	}
	else {
		scene_data.screen_mesh_lod_threshold = p_screen_mesh_lod_threshold;
	}

	PassMode pass_mode = p_use_dp ? PASS_MODE_SHADOW_DP : PASS_MODE_SHADOW;

	uint32_t render_list_from = data->render_list[RENDER_LIST_SECONDARY].elements.size();
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode, false, false, false, true);
	uint32_t render_list_size =
		data->render_list[RENDER_LIST_SECONDARY].elements.size() - render_list_from;
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key_range(render_list_from, render_list_size);
	_fill_instance_data(RENDER_LIST_SECONDARY,
		p_render_info ? (*p_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW] : (int*)nullptr,
		render_list_from, render_list_size, false);

	{
		// regular forward for now
		bool flip_cull = p_use_dp_flip;
		if (p_flip_y) {
			flip_cull = !flip_cull;
		}

		if (p_reverse_cull_face) {
			flip_cull = !flip_cull;
		}

		std::get<0>(shadow_pass) = render_list_from;
		std::get<1>(shadow_pass) = render_list_size;
		std::get<9>(shadow_pass) = flip_cull;
		std::get<2>(shadow_pass) = pass_mode;

		std::get<3>(shadow_pass) = RID(); // will be filled later when instance buffer is complete
		std::get<5>(shadow_pass) = scene_data.screen_mesh_lod_threshold;
		std::get<4>(shadow_pass) = scene_data.lod_distance_multiplier;

		std::get<6>(shadow_pass) = p_framebuffer;
		std::get<8>(shadow_pass) = p_begin || p_clear_region;
		std::get<7>(shadow_pass) = p_rect;

		std::get<10>(shadow_pass) = uniform_buffer_index;

		data->scene_state.shadow_passes.push_back(shadow_pass);
	}
}

void RenderForwardClustered::_render_shadow_process()
{
	if (data->scene_state.instance_buffer[RENDER_LIST_SECONDARY].get_size(0u) > 0u) {
		RD::buffer_flush(data->scene_state.instance_buffer[RENDER_LIST_SECONDARY]._get(0u));
	}

	// render shadows one after the other, so this can be done un-barriered and the driver can
	// optimize (as well as allow us to run compute at the same time)

	for (uint32_t i = 0; i < data->scene_state.shadow_passes.size(); i++) {
		// render passes need to be configured after instance buffer is done, since they need the
		// latest version
		SceneState::ShadowPass& shadow_pass = data->scene_state.shadow_passes[i];
		std::get<3>(shadow_pass) = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr,
			false, RID(), RendererRD::MaterialStorage::samplers_rd_get_default(),
			std::get<10>(shadow_pass), false);
	}

	RD::draw_command_end_label();
}

void RenderForwardClustered::_render_shadow_end()
{
	RD::draw_command_begin_label("Shadow Render");

	for (SceneState::ShadowPass& shadow_pass : data->scene_state.shadow_passes) {
		RenderListParameters render_list_parameters = make_render_list_params(
			data->render_list[RENDER_LIST_SECONDARY].elements.ptr() + std::get<0>(shadow_pass),
			data->render_list[RENDER_LIST_SECONDARY].element_info.ptr() + std::get<0>(shadow_pass),
			std::get<1>(shadow_pass), std::get<9>(shadow_pass), std::get<2>(shadow_pass), 0, true, false,
			std::get<3>(shadow_pass), false, Vector2(), std::get<4>(shadow_pass),
			std::get<5>(shadow_pass), 1, std::get<0>(shadow_pass));
		_render_list_with_draw_list(&render_list_parameters, std::get<6>(shadow_pass),
			std::get<8>(shadow_pass) ? RD::DRAW_CLEAR_DEPTH : RD::DRAW_DEFAULT_ALL, Vector<Color>(),
			0.0f, 0, std::get<7>(shadow_pass));
	}

	RD::draw_command_end_label();
}

void RenderForwardClustered::_render_particle_collider_heightfield(RID p_fb,
	const Transform3D& p_cam_transform, const Projection& p_cam_projection,
	const PagedArray<RenderGeometryInstance*>& p_instances)
{
	RENDER_TIMESTAMP("Setup GPUParticlesCollisionHeightField3D");

	RD::draw_command_begin_label("Render Collider Heightfield");

	RenderSceneDataRD scene_data;
	scene_data.flip_y = true;
	scene_data.cam_projection = p_cam_projection;
	scene_data.cam_transform = p_cam_transform;
	scene_data.view_projection[0] = p_cam_projection;
	scene_data.z_near = 0.0;
	scene_data.z_far = p_cam_projection.get_z_far();
	scene_data.dual_paraboloid_side = 0;
	scene_data.opaque_prepass_threshold = 0.0;
	scene_data.time = RendererSceneRenderRD::data->time;
	scene_data.time_step = RendererSceneRenderRD::data->time_step;
	scene_data.main_cam_transform = p_cam_transform;
	scene_data.shadow_pass = true; // Not a shadow pass, but should be treated like one.

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.cluster_size = 1;
	render_data.cluster_max_elements = 32;
	render_data.instances = &p_instances;

	_update_render_base_uniform_set();

	Size2i screen_size = RD::framebuffer_get_size(p_fb);
	uint32_t uniform_buffer_index = _setup_environment(
		&render_data, true, screen_size, screen_size, Color(), false, false, false);

	PassMode pass_mode = PASS_MODE_SHADOW;

	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr, false,
		RID(), RendererRD::MaterialStorage::samplers_rd_get_default(),
		uniform_buffer_index);

	RENDER_TIMESTAMP("Render Collider Heightfield");

	{
		// regular forward for now
		RenderListParameters render_list_params = make_render_list_params(data->render_list[RENDER_LIST_SECONDARY].elements.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].element_info.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].elements.size(), false, pass_mode, 0, true, false,
			rp_uniform_set);
		_render_list_with_draw_list(&render_list_params, p_fb, RD::DRAW_CLEAR_ALL);
	}
	RD::draw_command_end_label();
}

void RenderForwardClustered::_render_material(const Transform3D& p_cam_transform,
	const Projection& p_cam_projection, bool p_cam_orthogonal,
	const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
	const Rect2i& p_region, float p_exposure_normalization)
{
	RENDER_TIMESTAMP("Setup Rendering 3D Material");

	RD::draw_command_begin_label("Render 3D Material");

	RenderSceneDataRD scene_data;
	scene_data.cam_projection = p_cam_projection;
	scene_data.cam_transform = p_cam_transform;
	scene_data.view_projection[0] = p_cam_projection;
	scene_data.dual_paraboloid_side = 0;
	scene_data.material_uv2_mode = false;
	scene_data.opaque_prepass_threshold = 0.0f;
	scene_data.emissive_exposure_normalization = p_exposure_normalization;
	scene_data.time = RendererSceneRenderRD::data->time;
	scene_data.time_step = RendererSceneRenderRD::data->time_step;
	scene_data.main_cam_transform = p_cam_transform;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.cluster_size = 1;
	render_data.cluster_max_elements = 32;
	render_data.instances = &p_instances;

	SceneShaderForwardClustered::enable_advanced_shader_group();

	_update_render_base_uniform_set();

	Size2i screen_size = RD::framebuffer_get_size(p_framebuffer);
	Size2i viewport_size = p_region.size;
	if (viewport_size == Size2()) {
		viewport_size = screen_size;
	}
	uint32_t uniform_buffer_index =
		_setup_environment(&render_data, true, screen_size, viewport_size, Color());

	PassMode pass_mode = PASS_MODE_DEPTH_MATERIAL;
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr, false,
		RID(), RendererRD::MaterialStorage::samplers_rd_get_default(),
		uniform_buffer_index);

	RENDER_TIMESTAMP("Render 3D Material");

	RD::draw_command_end_label();
}

void RenderForwardClustered::_render_uv2(const PagedArray<RenderGeometryInstance*>& p_instances,
	RID p_framebuffer, const Rect2i& p_region)
{
	RENDER_TIMESTAMP("Setup Rendering UV2");

	RD::draw_command_begin_label("Render UV2");

	RenderSceneDataRD scene_data;
	scene_data.dual_paraboloid_side = 0;
	scene_data.material_uv2_mode = true;
	scene_data.opaque_prepass_threshold = 0.0;
	scene_data.emissive_exposure_normalization = -1.0;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.cluster_size = 1;
	render_data.cluster_max_elements = 32;
	render_data.instances = &p_instances;

	SceneShaderForwardClustered::enable_advanced_shader_group();

	_update_render_base_uniform_set();

	Size2i screen_size = RD::framebuffer_get_size(p_framebuffer);
	Size2i viewport_size = p_region.size;
	if (viewport_size == Size2()) {
		viewport_size = screen_size;
	}
	uint32_t uniform_buffer_index =
		_setup_environment(&render_data, true, screen_size, viewport_size, Color());

	PassMode pass_mode = PASS_MODE_DEPTH_MATERIAL;
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr, false,
		RID(), RendererRD::MaterialStorage::samplers_rd_get_default(),
		uniform_buffer_index);

	RENDER_TIMESTAMP("Render 3D Material");

	RD::draw_command_end_label();
}

void RenderForwardClustered::_render_sdfgi(Ref<RenderSceneBuffersRD> p_render_buffers,
	const Vector3i& p_from, const Vector3i& p_size, const AABB& p_bounds,
	const PagedArray<RenderGeometryInstance*>& p_instances, const RID& p_albedo_texture,
	const RID& p_emission_texture, const RID& p_emission_aniso_texture,
	const RID& p_geom_facing_texture, float p_exposure_normalization)
{
	RENDER_TIMESTAMP("Render SDFGI");

	RD::draw_command_begin_label("Render SDFGI Voxel");

	RenderSceneDataRD scene_data;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.cluster_size = 1;
	render_data.cluster_max_elements = 32;
	render_data.instances = &p_instances;

	_update_render_base_uniform_set();

	// Indicate pipelines for SDFGI are required.
	data->global_pipeline_data_required |= GPD_USE_SDFGI;

	PassMode pass_mode = PASS_MODE_SDF;
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	Vector3 half_size = p_bounds.size * 0.5;
	Vector3 center = p_bounds.position + half_size;

	// print_line("re-render " + p_from + " - " + p_size + " bounds " + p_bounds);
	for (int i = 0; i < 3; i++) {
		data->scene_state.ubo.sdf_offset[i] = p_from[i];
		data->scene_state.ubo.sdf_size[i] = p_size[i];
	}

	for (int i = 0; i < 3; i++) {
		Vector3 axis;
		axis[i] = 1.0;
		Vector3 up, right;
		int right_axis = (i + 1) % 3;
		int up_axis = (i + 2) % 3;
		up[up_axis] = 1.0;
		right[right_axis] = 1.0;

		Size2i fb_size;
		fb_size.x = p_size[right_axis];
		fb_size.y = p_size[up_axis];

		scene_data.cam_transform.origin = center + axis * half_size;
		scene_data.cam_transform.basis.set_column(0, right);
		scene_data.cam_transform.basis.set_column(1, up);
		scene_data.cam_transform.basis.set_column(2, axis);

		// print_line("pass: " + itos(i) + " xform " + scene_data.cam_transform);

		float h_size = half_size[right_axis];
		float v_size = half_size[up_axis];
		float d_size = half_size[i] * 2.0;
		scene_data.cam_projection.set_orthogonal(-h_size, h_size, -v_size, v_size, 0, d_size);
		// print_line("pass: " + itos(i) + " cam hsize: " + rtos(h_size) + " vsize: " + rtos(v_size)
		// + " dsize " + rtos(d_size));

		Transform3D to_bounds;
		to_bounds.origin = p_bounds.position;
		to_bounds.basis.scale(p_bounds.size);

		RendererRD::MaterialStorage::store_transform(
			to_bounds.affine_inverse() * scene_data.cam_transform, data->scene_state.ubo.sdf_to_bounds);

		scene_data.emissive_exposure_normalization = p_exposure_normalization;
		uint32_t uniform_buffer_index =
			_setup_environment(&render_data, true, fb_size, fb_size, Color());

		RID rp_uniform_set = _setup_sdfgi_render_pass_uniform_set(p_albedo_texture,
			p_emission_texture, p_emission_aniso_texture, p_geom_facing_texture,
			RendererRD::MaterialStorage::samplers_rd_get_default(),
			uniform_buffer_index);

		HashMap<Size2i, RID>::Iterator E = data->sdfgi_framebuffer_size_cache.find(fb_size);
		if (!E) {
			RID fb = RD::framebuffer_create_empty(fb_size);
			E = data->sdfgi_framebuffer_size_cache.insert(fb_size, fb);
		}

		RenderListParameters render_list_params = make_render_list_params(data->render_list[RENDER_LIST_SECONDARY].elements.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].element_info.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].elements.size(), true, pass_mode, 0, true, false,
			rp_uniform_set, false);
		_render_list_with_draw_list(&render_list_params, E->value);
	}

	RD::draw_command_end_label();
}

void RenderForwardClustered::base_uniforms_changed()
{
	if (!data->render_base_uniform_set.is_null() && RD::uniform_set_is_valid(data->render_base_uniform_set)) {
		RD::free_rid(data->render_base_uniform_set);
	}
	data->render_base_uniform_set = RID();
}

void RenderForwardClustered::_update_render_base_uniform_set()
{
	if (data->render_base_uniform_set.is_null() || !RD::uniform_set_is_valid(data->render_base_uniform_set) ||
		(data->lightmap_texture_array_version != RendererRD::LightStorage::lightmap_array_get_version())) {
		if (data->render_base_uniform_set.is_valid() &&
			RD::uniform_set_is_valid(data->render_base_uniform_set)) {
			RD::free_rid(data->render_base_uniform_set);
		}

		data->lightmap_texture_array_version = RendererRD::LightStorage::lightmap_array_get_version();

		Vector<RD::Uniform> uniforms;

		{
			RD::Uniform u;
			u.binding = 2;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
			u.append_id(SceneShaderForwardClustered::data->shadow_sampler);
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 3;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_omni_light_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 4;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_spot_light_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 5;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_area_light_buffer());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 6;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_reflection_probe_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 7;
			u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
			u.append_id(RendererRD::LightStorage::get_directional_light_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 8;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(data->scene_state.lightmap_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 9;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(data->scene_state.lightmap_capture_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 10;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			RID decal_atlas =
				RendererRD::TextureStorage::decal_atlas_get_texture();
			u.append_id(decal_atlas);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 11;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			RID decal_atlas =
				RendererRD::TextureStorage::decal_atlas_get_texture_srgb();
			u.append_id(decal_atlas);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 12;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::TextureStorage::get_decal_buffer());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 13;
			u.append_id(RendererRD::MaterialStorage::global_shader_uniforms_get_storage_buffer());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
			u.binding = 14;
			u.append_id(sdfgi_get_ubo());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 15;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CanvasItemTextureFilter::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CanvasItemTextureRepeat::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 16;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			u.append_id(data->best_fit_normal_texture);
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 17;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			u.append_id(data->dfg_lut_texture);
			uniforms.push_back(u);
		}

		{ // Lookup-table for Area Lights - Linearly transformed cosines (LTC)
			if (data->ltc.first.is_null() || data->ltc.second.is_null()) {
				Ref<Image> lut1_image;
				int dimensions = LTC_LUT_DIMENSIONS;
				int lut1_bytes = 4 * dimensions * dimensions;
				size_t lut1_size = lut1_bytes * 4; // float

				Vector<uint8_t> lut1_data;
				lut1_data.resize(lut1_size);

				memcpy(lut1_data.ptrw(), LTC_LUT1, lut1_size);
				lut1_image = Image::create_from_data(
					dimensions, dimensions, false, Image::FORMAT_RGBAF, lut1_data);

				data->ltc.first = Renderer::texture_2d_create(lut1_image);

				int lut2_bytes = 4 * dimensions * dimensions;
				size_t lut2_size = lut2_bytes * 4;

				Ref<Image> lut2_image;
				Vector<uint8_t> lut2_data;
				lut2_data.resize(lut2_size);

				memcpy(lut2_data.ptrw(), LTC_LUT2, lut2_size);
				lut2_image = Image::create_from_data(
					dimensions, dimensions, false, Image::FORMAT_RGBAF, lut2_data);

				data->ltc.second = Renderer::texture_2d_create(lut2_image);
			}
		}

		{
			RD::Uniform u;
			u.binding = 18;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			u.append_id(RendererRD::TextureStorage::texture_get_rd_texture(
				data->ltc.first));
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 19;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			u.append_id(RendererRD::TextureStorage::texture_get_rd_texture(
				data->ltc.second));
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 20;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			RID area_light_atlas =
				RendererRD::TextureStorage::area_light_atlas_get_texture();
			u.append_id(area_light_atlas);
			uniforms.push_back(u);
		}

		data->render_base_uniform_set =
			RD::uniform_set_create(uniforms, SceneShaderForwardClustered::data->default_shader_rd, SCENE_UNIFORM_SET);
	}
}

RID RenderForwardClustered::_setup_render_pass_uniform_set(RenderListType p_render_list,
	const RenderDataRD* p_render_data, bool p_is_multiview, RID p_radiance_texture,
	const RendererRD::Samplers& p_samplers, uint32_t p_uniform_buffer_index,
	bool p_use_directional_shadow_atlas)
{
	bool is_multiview = p_is_multiview;

	Ref<RenderSceneBuffersRD>
		rb; // handy for not having to fully type out p_render_data->render_buffers all the time...
	Ref<RenderBufferDataForwardClustered> rb_data;
	if (p_render_data && p_render_data->render_buffers.is_valid()) {
		rb = p_render_data->render_buffers;
		if (rb->has_custom_data(RB_SCOPE_FORWARD_CLUSTERED)) {
			// Our forward clustered custom data buffer will only be available when we're rendering
			// our normal view. This will not be available when rendering reflection probes.
			rb_data = rb->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);
		}
	}

	// default render buffer and scene state uniform set

	thread_local LocalVector<RD::Uniform> uniforms;
	uniforms.clear();

	{
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		u.append_id(data->scene_state.uniform_buffers[p_uniform_buffer_index]);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 1;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		u.append_id(data->scene_state.implementation_uniform_buffers[p_uniform_buffer_index]);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 2;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC;
		if (data->scene_state.instance_buffer[p_render_list].get_size(0u) == 0u) {
			// Any buffer will do since it's not used, so just create one.
			// We can't use scene_shader.default_vec4_xform_buffer because it's not dynamic.
			data->scene_state.instance_buffer[p_render_list].set_storage_size(
				0u, INSTANCE_DATA_BUFFER_MIN_SIZE * sizeof(SceneState::InstanceData));
			data->scene_state.instance_buffer[p_render_list].prepare_for_upload();
		}
		RID instance_buffer = data->scene_state.instance_buffer[p_render_list]._get(0u);
		u.append_id(instance_buffer);
		uniforms.push_back(u);
	}
	{
		RID radiance_texture;
		if (p_radiance_texture.is_valid()) {
			radiance_texture = p_radiance_texture;
		}
		else {
			radiance_texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererSceneRenderRD::is_using_radiance_octmap_array()
					? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
					: RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		}
		RD::Uniform u;
		u.binding = 3;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.append_id(radiance_texture);
		uniforms.push_back(u);
	}
	{
		RID ref_texture =
			(p_render_data && p_render_data->reflection_atlas.is_valid())
				? RendererRD::LightStorage::reflection_atlas_get_texture(p_render_data->reflection_atlas)
				: RID();
		RD::Uniform u;
		u.binding = 4;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		if (ref_texture.is_valid()) {
			u.append_id(ref_texture);
		}
		else {
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK));
		}
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 5;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture;
		if (p_render_data && p_render_data->shadow_atlas.is_valid()) {
			texture = RendererRD::LightStorage::shadow_atlas_get_texture(
				p_render_data->shadow_atlas);
		}
		if (!texture.is_valid()) {
			texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		}
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 6;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		if (p_use_directional_shadow_atlas && RendererRD::LightStorage::directional_shadow_get_texture()
												  .is_valid()) {
			u.append_id(
				RendererRD::LightStorage::directional_shadow_get_texture());
		}
		else {
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH));
		}
		uniforms.push_back(u);
	}
	{
		Vector<RID> textures;
		textures.resize(data->scene_state.max_lightmaps * 2);

		RID default_tex = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
		for (uint32_t i = 0; i < data->scene_state.max_lightmaps * 2; i++) {
			uint32_t current_lightmap_index =
				i < data->scene_state.max_lightmaps ? i : i - data->scene_state.max_lightmaps;

			if (p_render_data && current_lightmap_index < p_render_data->lightmaps->size()) {
				RID base = RendererRD::LightStorage::lightmap_instance_get_lightmap(
					(*p_render_data->lightmaps)[current_lightmap_index]);
				RID texture;

				if (i < data->scene_state.max_lightmaps) {
					// Lightmap
					texture = RendererRD::LightStorage::lightmap_get_texture(base);
				}
				else {
					// Shadowmask
					texture = RendererRD::LightStorage::shadowmask_get_texture(base);
				}

				if (texture.is_valid()) {
					RID rd_texture = RendererRD::TextureStorage::texture_get_rd_texture(texture);
					textures.write[i] = rd_texture;
					continue;
				}
			}

			textures.write[i] = default_tex;
		}
		RD::Uniform u(RDC::UNIFORM_TYPE_TEXTURE, 7, textures);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 8;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID default_tex = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		for (int i = 0; i < MAX_VOXEL_GI_INSTANCESS; i++) {
			if (p_render_data && i < (int)p_render_data->voxel_gi_instances->size()) {
				RID tex = RendererRD::GI::voxel_gi_instance_get_texture((*p_render_data->voxel_gi_instances)[i]);
				if (!tex.is_valid()) {
					tex = default_tex;
				}
				u.append_id(tex);
			}
			else {
				u.append_id(default_tex);
			}
		}

		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 9;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		RID cb = (p_render_data && p_render_data->cluster_buffer.is_valid())
					 ? p_render_data->cluster_buffer
					 : SceneShaderForwardClustered::data->default_vec4_xform_buffer;
		u.append_id(cb);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 10;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		RID sampler;
		switch (RendererSceneRenderRD::decals_get_filter()) {
		case RSE::DECAL_FILTER_NEAREST: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_NEAREST_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_NEAREST_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		}

		u.append_id(sampler);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 11;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		RID sampler;
		switch (RendererSceneRenderRD::light_projectors_get_filter()) {
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		}

		u.append_id(sampler);
		uniforms.push_back(u);
	}

	p_samplers.append_uniforms(uniforms, 12);

	{
		RD::Uniform u;
		u.binding = 24;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture;
		if (rb.is_valid() && rb->has_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH)) {
			texture = rb->get_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH);
		}
		else {
			texture = RendererRD::TextureStorage::texture_rd_get_default(
				is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_DEPTH
							 : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		}
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 25;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID bbt = rb_data.is_valid() ? rb->get_back_buffer_texture() : RID();
		RID texture =
			bbt.is_valid()
				? bbt
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 26;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture =
			rb_data.is_valid() && rb_data->has_normal_roughness()
				? rb_data->get_normal_roughness()
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_NORMAL
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_NORMAL);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 27;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID aot = rb.is_valid() && rb->has_texture(RB_SCOPE_SSAO, RB_FINAL)
					  ? rb->get_texture(RB_SCOPE_SSAO, RB_FINAL)
					  : RID();
		RID texture =
			aot.is_valid()
				? aot
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 28;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture =
			rb_data.is_valid() && rb->has_texture(RB_SCOPE_GI, RB_TEX_AMBIENT)
				? rb->get_texture(RB_SCOPE_GI, RB_TEX_AMBIENT)
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 29;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture =
			rb_data.is_valid() && rb->has_texture(RB_SCOPE_GI, RB_TEX_REFLECTION)
				? rb->get_texture(RB_SCOPE_GI, RB_TEX_REFLECTION)
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 30;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID t;
		if (rb.is_valid() && rb->has_custom_data(RB_SCOPE_SDFGI)) {
			Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
			t = sdfgi->lightprobe_texture;
		}
		if (t.is_null()) {
			t = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
		}
		u.append_id(t);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 31;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID t;
		if (rb.is_valid() && rb->has_custom_data(RB_SCOPE_SDFGI)) {
			Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
			t = sdfgi->occlusion_texture;
		}
		if (t.is_null()) {
			t = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		}
		u.append_id(t);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 32;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		RID voxel_gi;
		if (rb.is_valid() && rb->has_custom_data(RB_SCOPE_GI)) {
			Ref<RendererRD::GI::RenderBuffersGI> rbgi = rb->get_custom_data(RB_SCOPE_GI);
			voxel_gi = rbgi->get_voxel_gi_buffer();
		}
		u.append_id(voxel_gi.is_valid() ? voxel_gi : RendererSceneRenderRD::render_buffers_get_default_voxel_gi_buffer());
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 33;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID vfog;
		if (rb_data.is_valid() && rb->has_custom_data(RB_SCOPE_FOG)) {
			Ref<RendererRD::Fog::VolumetricFog> fog = rb->get_custom_data(RB_SCOPE_FOG);
			vfog = fog->fog_map;
			if (vfog.is_null()) {
				vfog = RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
			}
		}
		else {
			vfog = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		}
		u.append_id(vfog);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 34;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID ssil = rb.is_valid() && rb->has_texture(RB_SCOPE_SSIL, RB_FINAL)
					   ? rb->get_texture(RB_SCOPE_SSIL, RB_FINAL)
					   : RID();
		RID texture =
			ssil.is_valid()
				? ssil
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 35;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;

		RID ssr;
		if (rb_data.is_valid()) {
			if (rb_data->ss_effects_data_ssr.second.second) {
				if (rb->has_texture(RB_SCOPE_SSR, RB_FINAL)) {
					ssr = rb->get_texture(RB_SCOPE_SSR, RB_FINAL);
				}
			}
			else {
				if (rb->has_texture(RB_SCOPE_SSR, RB_SSR)) {
					ssr = rb->get_texture(RB_SCOPE_SSR, RB_SSR);
				}
			}
		}

		RID texture =
			ssr.is_valid()
				? ssr
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 36;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;

		RID ssr_mip_level = (rb_data.is_valid() && !rb_data->ss_effects_data_ssr.second.second &&
								rb->has_texture(RB_SCOPE_SSR, RB_MIP_LEVEL))
								? rb->get_texture(RB_SCOPE_SSR, RB_MIP_LEVEL)
								: RID();
		RID texture =
			ssr_mip_level.is_valid()
				? ssr_mip_level
				: RendererRD::TextureStorage::texture_rd_get_default(
					  is_multiview ? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
								   : RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	return UniformSetCacheRD::get_cache_vec(
		SceneShaderForwardClustered::get_default_shader_rd(is_multiview), RENDER_PASS_UNIFORM_SET, uniforms);
}

RID RenderForwardClustered::_setup_sdfgi_render_pass_uniform_set(RID p_albedo_texture,
	RID p_emission_texture, RID p_emission_aniso_texture, RID p_geom_facing_texture,
	const RendererRD::Samplers& p_samplers, uint32_t p_uniform_buffer_index)
{
	thread_local LocalVector<RD::Uniform> uniforms;
	uniforms.clear();

	{
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		u.append_id(data->scene_state.uniform_buffers[p_uniform_buffer_index]);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 1;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
		u.append_id(data->scene_state.implementation_uniform_buffers[p_uniform_buffer_index]);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 2;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC;
		if (data->scene_state.instance_buffer[RENDER_LIST_SECONDARY].get_size(0u) == 0u) {
			// Any buffer will do since it's not used, so just create one.
			// We can't use scene_shader.default_vec4_xform_buffer because it's not dynamic.
			data->scene_state.instance_buffer[RENDER_LIST_SECONDARY].set_storage_size(
				0u, INSTANCE_DATA_BUFFER_MIN_SIZE * sizeof(SceneState::InstanceData));
			data->scene_state.instance_buffer[RENDER_LIST_SECONDARY].prepare_for_upload();
		}
		RID instance_buffer = data->scene_state.instance_buffer[RENDER_LIST_SECONDARY]._get(0u);
		u.append_id(instance_buffer);
		uniforms.push_back(u);
	}
	{
		// No radiance texture.
		RID radiance_texture = RendererRD::TextureStorage::texture_rd_get_default(
			RendererSceneRenderRD::is_using_radiance_octmap_array()
				? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
				: RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		RD::Uniform u;
		u.binding = 3;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.append_id(radiance_texture);
		uniforms.push_back(u);
	}

	{
		// No reflection atlas.
		RID ref_texture = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK);
		RD::Uniform u;
		u.binding = 4;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.append_id(ref_texture);
		uniforms.push_back(u);
	}

	{
		// No shadow atlas.
		RD::Uniform u;
		u.binding = 5;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		// No directional shadow atlas.
		RD::Uniform u;
		u.binding = 6;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		// No Lightmaps
		RD::Uniform u;
		u.binding = 7;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;

		RID default_tex = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
		for (uint32_t i = 0; i < data->scene_state.max_lightmaps * 2; i++) {
			u.append_id(default_tex);
		}

		uniforms.push_back(u);
	}

	{
		// No VoxelGIs
		RD::Uniform u;
		u.binding = 8;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;

		RID default_tex = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		for (int i = 0; i < MAX_VOXEL_GI_INSTANCESS; i++) {
			u.append_id(default_tex);
		}

		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 9;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		RID cb = SceneShaderForwardClustered::data->default_vec4_xform_buffer;
		u.append_id(cb);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 10;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		RID sampler;
		switch (RendererSceneRenderRD::decals_get_filter()) {
		case RSE::DECAL_FILTER_NEAREST: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_NEAREST_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_NEAREST_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		}

		u.append_id(sampler);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 11;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		RID sampler;
		switch (RendererSceneRenderRD::light_projectors_get_filter()) {
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		}

		u.append_id(sampler);
		uniforms.push_back(u);
	}

	p_samplers.append_uniforms(uniforms, 12);

	// actual sdfgi stuff

	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 24;
		u.append_id(p_albedo_texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 25;
		u.append_id(p_emission_texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 26;
		u.append_id(p_emission_aniso_texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.binding = 27;
		u.append_id(p_geom_facing_texture);
		uniforms.push_back(u);
	}

	if (SceneShaderForwardClustered::data->default_shader_sdfgi_rd.is_null()) {
		// The variant for SDF from the default material should only be retrieved when SDFGI is
		// required.
		ERR_FAIL_NULL_V(SceneShaderForwardClustered::data->default_material_shader_ptr, RID());
		SceneShaderForwardClustered::enable_advanced_shader_group();
		SceneShaderForwardClustered::data->default_shader_sdfgi_rd =
			SceneShaderForwardClustered::data->default_material_shader_ptr->get_shader_variant(
				SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_WITH_SDF, 0, true);
		ERR_FAIL_COND_V(SceneShaderForwardClustered::data->default_shader_sdfgi_rd.is_null(), RID());
	}

	return UniformSetCacheRD::get_cache_vec(
		SceneShaderForwardClustered::data->default_shader_sdfgi_rd, RENDER_PASS_UNIFORM_SET, uniforms);
}

RID RenderForwardClustered::_render_buffers_get_normal_texture(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	Ref<RenderBufferDataForwardClustered> rb_data =
		p_render_buffers->get_custom_data(RB_SCOPE_FORWARD_CLUSTERED);

	return rb_data->get_normal_roughness();
}

RID RenderForwardClustered::_render_buffers_get_velocity_texture(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	return p_render_buffers->get_velocity_buffer(false);
}

void RenderForwardClustered::environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality,
	bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
	float p_fadeout_to)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	ERR_FAIL_COND(p_quality < RSE::EnvironmentSSAOQuality::ENV_SSAO_QUALITY_VERY_LOW ||
				  p_quality > RSE::EnvironmentSSAOQuality::ENV_SSAO_QUALITY_ULTRA);
	RendererRD::SSEffects::ssao_set_quality(
		p_quality, p_half_size, p_adaptive_target, p_blur_passes, p_fadeout_from, p_fadeout_to);
}

void RenderForwardClustered::environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality,
	bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
	float p_fadeout_to)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	ERR_FAIL_COND(p_quality < RSE::EnvironmentSSILQuality::ENV_SSIL_QUALITY_VERY_LOW ||
				  p_quality > RSE::EnvironmentSSILQuality::ENV_SSIL_QUALITY_ULTRA);
	RendererRD::SSEffects::ssil_set_quality(
		p_quality, p_half_size, p_adaptive_target, p_blur_passes, p_fadeout_from, p_fadeout_to);
}

void RenderForwardClustered::environment_set_ssr_half_size(bool p_half_size)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	RendererRD::SSEffects::ssr_set_half_size(p_half_size);
}

void RenderForwardClustered::environment_set_ssr_roughness_quality(
	RSE::EnvironmentSSRRoughnessQuality p_quality)
{
	WARN_PRINT_ONCE(
		"environment_set_ssr_roughness_quality has been deprecated and no longer does anything.");
}

void RenderForwardClustered::sub_surface_scattering_set_quality(
	RSE::SubSurfaceScatteringQuality p_quality)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	ERR_FAIL_COND(
		p_quality < RSE::SubSurfaceScatteringQuality::SUB_SURFACE_SCATTERING_QUALITY_DISABLED ||
		p_quality > RSE::SubSurfaceScatteringQuality::SUB_SURFACE_SCATTERING_QUALITY_HIGH);
	RendererRD::SSEffects::sss_set_quality(p_quality);
}

void RenderForwardClustered::sub_surface_scattering_set_scale(float p_scale, float p_depth_scale)
{
	ERR_FAIL_COND(!RendererRD::SSEffects::is_initialized());
	RendererRD::SSEffects::sss_set_scale(p_scale, p_depth_scale);
}

void RenderForwardClustered::sdfgi_update(const Ref<RenderSceneBuffers>& p_render_buffers,
	RID p_environment, const Vector3& p_world_position)
{
	Ref<RenderSceneBuffersRD> rb = p_render_buffers;
	ERR_FAIL_COND(rb.is_null());
	Ref<RendererRD::GI::SDFGI> sdfgi;
	if (rb->has_custom_data(RB_SCOPE_SDFGI)) {
		sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
	}

	bool needs_sdfgi = p_environment.is_valid() && RendererSceneRender::environment_get_sdfgi_enabled(p_environment);
	bool needs_reset = sdfgi.is_valid() ? sdfgi->version != RendererRD::GI::sdfgi_current_version : false;

	if (!needs_sdfgi || needs_reset) {
		if (sdfgi.is_valid()) {
			// delete it
			sdfgi.unref();
			rb->set_custom_data(RB_SCOPE_SDFGI, sdfgi);
		}

		if (!needs_sdfgi) {
			return;
		}
	}

	// Ensure advanced shaders are available if SDFGI is used.
	// Call here as this is the first entry point for SDFGI.
	SceneShaderForwardClustered::enable_advanced_shader_group();

	static const uint32_t history_frames_to_converge[RSE::ENV_SDFGI_CONVERGE_MAX] = {
		5, 10, 15, 20, 25, 30};
	uint32_t requested_history_size = history_frames_to_converge[RendererRD::GI::sdfgi_frames_to_converge];

	if (sdfgi.is_valid() &&
		(sdfgi->num_cascades != RendererSceneRender::environment_get_sdfgi_cascades(p_environment) ||
			sdfgi->min_cell_size != RendererSceneRender::environment_get_sdfgi_min_cell_size(p_environment) ||
			requested_history_size != sdfgi->history_size ||
			sdfgi->uses_occlusion != RendererSceneRender::environment_get_sdfgi_use_occlusion(p_environment) ||
			sdfgi->y_scale_mode != RendererSceneRender::environment_get_sdfgi_y_scale(p_environment))) {
		// configuration changed, erase
		sdfgi.unref();
		rb->set_custom_data(RB_SCOPE_SDFGI, sdfgi);
	}

	if (sdfgi.is_null()) {
		// re-create
		sdfgi = RendererRD::GI::create_sdfgi(p_environment, p_world_position, requested_history_size);
		rb->set_custom_data(RB_SCOPE_SDFGI, sdfgi);
	}
	else {
		// check for updates
		sdfgi->update(p_environment, p_world_position);
	}
}

int RenderForwardClustered::sdfgi_get_pending_region_count(
	const Ref<RenderSceneBuffers>& p_render_buffers)
{
	Ref<RenderSceneBuffersRD> rb = p_render_buffers;
	ERR_FAIL_COND_V(rb.is_null(), 0);

	if (!rb->has_custom_data(RB_SCOPE_SDFGI)) {
		return 0;
	}
	Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);

	int dirty_count = 0;
	for (const RendererRD::GI::SDFGI::Cascade& c : sdfgi->cascades) {
		if (c.dirty_regions == RendererRD::GI::SDFGI::Cascade::DIRTY_ALL) {
			dirty_count++;
		}
		else {
			for (int j = 0; j < 3; j++) {
				if (c.dirty_regions[j] != 0) {
					dirty_count++;
				}
			}
		}
	}

	return dirty_count;
}

AABB RenderForwardClustered::sdfgi_get_pending_region_bounds(
	const Ref<RenderSceneBuffers>& p_render_buffers, int p_region)
{
	AABB bounds;
	Vector3i from;
	Vector3i size;

	Ref<RenderSceneBuffersRD> rb = p_render_buffers;
	ERR_FAIL_COND_V(rb.is_null(), AABB());
	Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
	ERR_FAIL_COND_V(sdfgi.is_null(), AABB());

	int c = sdfgi->get_pending_region_data(p_region, from, size, bounds);
	ERR_FAIL_COND_V(c == -1, AABB());
	return bounds;
}

uint32_t RenderForwardClustered::sdfgi_get_pending_region_cascade(
	const Ref<RenderSceneBuffers>& p_render_buffers, int p_region)
{
	AABB bounds;
	Vector3i from;
	Vector3i size;

	Ref<RenderSceneBuffersRD> rb = p_render_buffers;
	ERR_FAIL_COND_V(rb.is_null(), -1);
	Ref<RendererRD::GI::SDFGI> sdfgi = rb->get_custom_data(RB_SCOPE_SDFGI);
	ERR_FAIL_COND_V(sdfgi.is_null(), -1);

	return sdfgi->get_pending_region_data(p_region, from, size, bounds);
}

void RenderForwardClustered::GeometryInstanceForwardClustered::_mark_dirty()
{
	if (dirty_list_element.in_list()) {
		return;
	}

	// clear surface caches
	GeometryInstanceSurfaceDataCache* surf = surface_caches;

	while (surf) {
		GeometryInstanceSurfaceDataCache* next = surf->next;
		RenderForwardClustered::data->geometry_instance_surface_alloc.free(surf);
		surf = next;
	}

	surface_caches = nullptr;

	RenderForwardClustered::data->geometry_instance_dirty_list.add(&dirty_list_element);
}

void RenderForwardClustered::_update_global_pipeline_data_requirements_from_project()
{
	const int msaa_3d_mode = GLOBAL_GET_CACHED(int, "rendering/anti_aliasing/quality/msaa_3d");
	const bool directional_shadow_16_bits =
		GLOBAL_GET_CACHED(bool, "rendering/lights_and_shadows/directional_shadow/16_bits");
	const bool positional_shadow_16_bits =
		GLOBAL_GET_CACHED(bool, "rendering/lights_and_shadows/positional_shadow/atlas_16_bits");
	_gpd_set(data->global_pipeline_data_required, GPD_USE_16_BIT_SHADOWS, directional_shadow_16_bits || positional_shadow_16_bits);
	_gpd_set(data->global_pipeline_data_required, GPD_USE_32_BIT_SHADOWS, !directional_shadow_16_bits || !positional_shadow_16_bits);
	data->global_pipeline_data_required = (data->global_pipeline_data_required & ~GPD_TEXTURE_SAMPLES_MASK) | (uint32_t(RenderSceneBuffersRD::msaa_to_samples(RSE::ViewportMSAA(msaa_3d_mode))) & GPD_TEXTURE_SAMPLES_MASK);
}

void RenderForwardClustered::_update_global_pipeline_data_requirements_from_light_storage()
{
	_gpd_set(data->global_pipeline_data_required, GPD_USE_SHADOW_CUBEMAPS, RendererRD::LightStorage::get_shadow_cubemaps_used());
	_gpd_set(data->global_pipeline_data_required, GPD_USE_SHADOW_DUAL_PARABOLOID, RendererRD::LightStorage::get_shadow_dual_paraboloid_used());
}

void RenderForwardClustered::_geometry_instance_add_surface_with_material(
	GeometryInstanceForwardClustered* ginstance, uint32_t p_surface,
	SceneShaderForwardClustered::MaterialData* p_material, uint32_t p_material_id,
	uint32_t p_shader_id, RID p_mesh)
{
	uint32_t flags = 0;

	if (p_material->shader_data->uses_sss) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SUBSURFACE_SCATTERING;
		data->global_surface_sss_used = true;
	}

	if (p_material->shader_data->uses_screen_texture) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SCREEN_TEXTURE;
		data->global_surface_screen_texture_used = true;
	}

	if (p_material->shader_data->uses_depth_texture) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_DEPTH_TEXTURE;
		data->global_surface_depth_texture_used = true;
	}

	if (p_material->shader_data->uses_normal_texture) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_NORMAL_TEXTURE;
		data->global_surface_normal_texture_used = true;
	}

	if (ginstance->data->cast_double_sided_shadows) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_DOUBLE_SIDED_SHADOWS;
	}

	if (p_material->shader_data->stencil_enabled) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_STENCIL;
	}

	if (p_material->shader_data->uses_alpha_pass()) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA;
		if (p_material->shader_data->uses_depth_in_alpha_pass()) {
			flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH;
			flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW;
		}
	}
	else {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE;
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH;
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW;
	}

	if (p_material->shader_data->uses_particle_trails) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_PARTICLE_TRAILS;
	}

	if (p_material->shader_data->is_animated()) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_MOTION_VECTOR;
	}

	if (p_material->shader_data->stencil_enabled) {
		if (p_material->shader_data->stencil_flags &
			SceneShaderForwardClustered::ShaderData::STENCIL_FLAG_READ) {
			// Stencil materials which read from the stencil buffer must be in the alpha pass.
			// This is critical to preserve compatibility once we'll have the compositor.
			if (!(flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA)) {
				String shader_path = p_material->shader_data->path.is_empty()
										 ? ""
										 : "(" + p_material->shader_data->path + ")";
				ERR_PRINT_ED(vformat("Attempting to use a shader %s that reads stencil but is not "
									 "in the alpha queue. Ensure the material uses alpha blending "
									 "or has depth_draw disabled or depth_test disabled.",
					shader_path));
			}
		}
	}

	SceneShaderForwardClustered::MaterialData* material_shadow = nullptr;
	void* surface_shadow = nullptr;
	if (p_material->shader_data->uses_shared_shadow_material()) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SHARED_SHADOW_MATERIAL;
		material_shadow = static_cast<SceneShaderForwardClustered::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				SceneShaderForwardClustered::data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));

		RID shadow_mesh = RendererRD::MeshStorage::mesh_get_shadow_mesh(p_mesh);
		if (shadow_mesh.is_valid()) {
			surface_shadow = RendererRD::MeshStorage::mesh_get_surface(shadow_mesh, p_surface);
		}
	}
	else {
		material_shadow = p_material;
	}

	GeometryInstanceSurfaceDataCache* sdcache = data->geometry_instance_surface_alloc.alloc();

	sdcache->flags = flags;

	sdcache->shader = p_material->shader_data;
	sdcache->material = p_material;
	sdcache->material_uniform_set = p_material->uniform_set;
	sdcache->surface = RendererRD::MeshStorage::mesh_get_surface(p_mesh, p_surface);
	sdcache->primitive = RendererRD::MeshStorage::mesh_surface_get_primitive(sdcache->surface);
	sdcache->surface_index = p_surface;

	if (ginstance->data->dirty_dependencies) {
		RendererUtilities::base_update_dependency(p_mesh, &ginstance->data->dependency_tracker);
	}

	// shadow
	sdcache->shader_shadow = material_shadow->shader_data;
	sdcache->material_uniform_set_shadow = material_shadow->uniform_set;

	sdcache->surface_shadow = surface_shadow ? surface_shadow : sdcache->surface;

	sdcache->owner = ginstance;

	sdcache->next = ginstance->surface_caches;
	ginstance->surface_caches = sdcache;

	// sortkey

	sdcache->sort_keys[0] = 0;
	sdcache->sort_keys[1] = 0;

	sdcache->set_sort_surface_index(p_surface);
	sdcache->set_sort_material_id_hi((p_material_id & 0xFF000000) >> 24);
	sdcache->set_sort_material_id_lo(p_material_id & 0x00FFFFFF);
	sdcache->set_sort_shader_id(p_shader_id);
	sdcache->set_sort_geometry_id(p_mesh.get_local_index());
	sdcache->set_sort_uses_forward_gi(ginstance->can_sdfgi);
	sdcache->set_sort_priority(p_material->priority);
	sdcache->set_sort_uses_projector(ginstance->using_projectors);
	sdcache->set_sort_uses_softshadow(ginstance->using_softshadows);

	uint64_t format =
		RendererRD::MeshStorage::mesh_surface_get_format(sdcache->surface);
	if (p_material->shader_data->uses_tangent && !p_material->shader_data->writes_tangent &&
		!(format & RSE::ARRAY_FORMAT_TANGENT)) {
		String shader_path = p_material->shader_data->path.is_empty()
								 ? ""
								 : "(" + p_material->shader_data->path + ")";
		String mesh_path = RendererRD::MeshStorage::mesh_get_path(p_mesh).is_empty()
							   ? ""
							   : "(" + RendererRD::MeshStorage::mesh_get_path(p_mesh) + ")";
		WARN_PRINT_ED(vformat(
			"Attempting to use a shader %s that requires tangents with a mesh %s that doesn't "
			"contain tangents. Ensure that meshes are imported with the 'ensure_tangents' option. "
			"If creating your own meshes, add an `ARRAY_TANGENT` array (when using ArrayMesh) or "
			"call `generate_tangents()` (when using SurfaceTool).",
			shader_path, mesh_path));
	}

#if PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION
	if (!sdcache->compilation_dirty_element.in_list()) {
		data->geometry_surface_compilation_dirty_list.add(&sdcache->compilation_dirty_element);
	}

	if (!sdcache->compilation_all_element.in_list()) {
		data->geometry_surface_compilation_all_list.add(&sdcache->compilation_all_element);
	}
#endif
}

void RenderForwardClustered::_geometry_instance_add_surface_with_material_chain(
	GeometryInstanceForwardClustered* ginstance, uint32_t p_surface,
	SceneShaderForwardClustered::MaterialData* p_material, RID p_mat_src, RID p_mesh)
{
	SceneShaderForwardClustered::MaterialData* material = p_material;
	_geometry_instance_add_surface_with_material(ginstance, p_surface, material,
		p_mat_src.get_local_index(), RendererRD::MaterialStorage::material_get_shader_id(p_mat_src), p_mesh);

	while (material->next_pass.is_valid()) {
		RID next_pass = material->next_pass;
		material = static_cast<SceneShaderForwardClustered::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				next_pass, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (!material || !material->shader_data->is_valid()) {
			break;
		}
		if (ginstance->data->dirty_dependencies) {
			RendererRD::MaterialStorage::material_update_dependency(
				next_pass, &ginstance->data->dependency_tracker);
		}
		_geometry_instance_add_surface_with_material(ginstance, p_surface, material,
			next_pass.get_local_index(), RendererRD::MaterialStorage::material_get_shader_id(next_pass),
			p_mesh);
	}
}

void RenderForwardClustered::_geometry_instance_add_surface(
	GeometryInstanceForwardClustered* ginstance, uint32_t p_surface, RID p_material, RID p_mesh)
{
	RID m_src;

	m_src = ginstance->data->material_override.is_valid() ? ginstance->data->material_override
														  : p_material;

	SceneShaderForwardClustered::MaterialData* material = nullptr;

	if (m_src.is_valid()) {
		material = static_cast<SceneShaderForwardClustered::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				m_src, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (!material || !material->shader_data->is_valid()) {
			material = nullptr;
		}
	}

	if (material) {
		if (ginstance->data->dirty_dependencies) {
			RendererRD::MaterialStorage::material_update_dependency(
				m_src, &ginstance->data->dependency_tracker);
		}
	}
	else {
		material = static_cast<SceneShaderForwardClustered::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				SceneShaderForwardClustered::data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		m_src = SceneShaderForwardClustered::data->default_material;
	}

	ERR_FAIL_NULL(material);

	_geometry_instance_add_surface_with_material_chain(
		ginstance, p_surface, material, m_src, p_mesh);

	if (ginstance->data->material_overlay.is_valid()) {
		m_src = ginstance->data->material_overlay;

		material = static_cast<SceneShaderForwardClustered::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				m_src, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (material && material->shader_data->is_valid()) {
			if (ginstance->data->dirty_dependencies) {
				RendererRD::MaterialStorage::material_update_dependency(
					m_src, &ginstance->data->dependency_tracker);
			}

			_geometry_instance_add_surface_with_material_chain(
				ginstance, p_surface, material, m_src, p_mesh);
		}
	}
}

void RenderForwardClustered::_geometry_instance_update(RenderGeometryInstance* p_geometry_instance)
{
	GeometryInstanceForwardClustered* ginstance =
		static_cast<GeometryInstanceForwardClustered*>(p_geometry_instance);

	if (ginstance->data->dirty_dependencies) {
		ginstance->data->dependency_tracker.update_begin();
	}

	// add geometry for drawing
	switch (ginstance->data->base_type) {
	case RSE::INSTANCE_MESH: {
		const RID* materials = nullptr;
		uint32_t surface_count;
		RID mesh = ginstance->data->base;

		materials = RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
		if (materials) {
			// if no materials, no surfaces.
			const RID* inst_materials = ginstance->data->surface_materials.ptr();
			uint32_t surf_mat_count = ginstance->data->surface_materials.size();

			for (uint32_t j = 0; j < surface_count; j++) {
				RID material = (j < surf_mat_count && inst_materials[j].is_valid())
								   ? inst_materials[j]
								   : materials[j];
				_geometry_instance_add_surface(ginstance, j, material, mesh);
			}
		}

		ginstance->instance_count = 1;

	} break;

	case RSE::INSTANCE_MULTIMESH: {
		RID mesh = RendererRD::MeshStorage::_multimesh_get_mesh(ginstance->data->base);
		if (mesh.is_valid()) {
			const RID* materials = nullptr;
			uint32_t surface_count;

			materials = RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
			if (materials) {
				for (uint32_t j = 0; j < surface_count; j++) {
					_geometry_instance_add_surface(ginstance, j, materials[j], mesh);
				}
			}

			ginstance->instance_count =
				RendererRD::MeshStorage::multimesh_get_instances_to_draw(ginstance->data->base);
		}

	} break;
#if 0
		case RSE::INSTANCE_IMMEDIATE: {
			RasterizerStorageGLES3::Immediate *immediate = storage->immediate_owner.get_or_null(inst->base);
			ERR_CONTINUE(!immediate);

			_add_geometry(immediate, inst, nullptr, -1, p_depth_pass, p_shadow_pass);

		} break;
#endif
	case RSE::INSTANCE_PARTICLES: {
		int draw_passes = RendererRD::ParticlesStorage::particles_get_draw_passes(ginstance->data->base);

		for (int j = 0; j < draw_passes; j++) {
			RID mesh = RendererRD::ParticlesStorage::particles_get_draw_pass_mesh(ginstance->data->base, j);
			if (!mesh.is_valid()) {
				continue;
			}

			const RID* materials = nullptr;
			uint32_t surface_count;

			materials = RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
			if (materials) {
				for (uint32_t k = 0; k < surface_count; k++) {
					_geometry_instance_add_surface(ginstance, k, materials[k], mesh);
				}
			}
		}

		ginstance->instance_count =
			RendererRD::ParticlesStorage::particles_get_amount(ginstance->data->base, ginstance->trail_steps);

	} break;

	default: {
	}
	}

	// Fill push constant

	ginstance->base_flags = 0;

	bool store_transform = true;
	if (ginstance->data->base_type == RSE::INSTANCE_MULTIMESH) {
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH;

		if (RendererRD::MeshStorage::multimesh_get_transform_format(ginstance->data->base) ==
			RSE::MULTIMESH_TRANSFORM_2D) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D;
		}
		if (RendererRD::MeshStorage::multimesh_uses_colors(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR;
		}
		if (RendererRD::MeshStorage::multimesh_uses_custom_data(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA;
		}
		if (RendererRD::MeshStorage::multimesh_uses_indirect(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_INDIRECT;
		}

		ginstance->transforms_uniform_set = RendererRD::MeshStorage::multimesh_get_3d_uniform_set(
			ginstance->data->base, SceneShaderForwardClustered::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);

	}
	else if (ginstance->data->base_type == RSE::INSTANCE_PARTICLES) {
		ginstance->base_flags |= INSTANCE_DATA_FLAG_PARTICLES;
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH;

		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR;
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA;

		// for particles, stride is the trail size
		ginstance->base_flags |=
			(ginstance->trail_steps << INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_SHIFT);

		if (!RendererRD::ParticlesStorage::particles_is_using_local_coords(ginstance->data->base)) {
			store_transform = false;
		}
		ginstance->transforms_uniform_set =
			RendererRD::ParticlesStorage::particles_get_instance_buffer_uniform_set(
				ginstance->data->base, SceneShaderForwardClustered::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);

		if (RendererRD::ParticlesStorage::particles_get_frame_counter(ginstance->data->base) == 0) {
			// Particles haven't been cleared or updated, update once now to ensure they are ready
			// to render.
			RendererRD::ParticlesStorage::update_particles();
		}

		if (ginstance->data->dirty_dependencies) {
			RendererRD::ParticlesStorage::particles_update_dependency(
				ginstance->data->base, &ginstance->data->dependency_tracker);
		}
	}
	else if (ginstance->data->base_type == RSE::INSTANCE_MESH) {
		if (RendererRD::MeshStorage::skeleton_is_valid(ginstance->data->skeleton)) {
			ginstance->transforms_uniform_set = RendererRD::MeshStorage::skeleton_get_3d_uniform_set(
				ginstance->data->skeleton, SceneShaderForwardClustered::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);
			if (ginstance->data->dirty_dependencies) {
				RendererRD::MeshStorage::skeleton_update_dependency(
					ginstance->data->skeleton, &ginstance->data->dependency_tracker);
			}
		}
		else {
			ginstance->transforms_uniform_set = RID();
		}
	}

	ginstance->store_transform_cache = store_transform;
	ginstance->can_sdfgi = false;

	if (!RendererRD::LightStorage::lightmap_instance_is_valid(
			ginstance->lightmap_instance)) {
		if (ginstance->voxel_gi_instances[0].is_null() &&
			(ginstance->data->use_baked_light || ginstance->data->use_dynamic_gi)) {
			ginstance->can_sdfgi = true;
		}
	}

	if (ginstance->data->dirty_dependencies) {
		ginstance->data->dependency_tracker.update_end();
		ginstance->data->dirty_dependencies = false;
	}

	ginstance->dirty_list_element.remove_from_list();
}

static RD::FramebufferFormatID _get_color_framebuffer_format_for_pipeline(
	RDC::DataFormat p_color_format, bool p_can_be_storage, RDC::TextureSamples p_samples,
	bool p_specular, bool p_velocity, uint32_t p_view_count)
{
	const bool multisampling = p_samples > RDC::TEXTURE_SAMPLES_1;
	RD::AttachmentFormat attachment;
	attachment.samples = p_samples;

	RD::AttachmentFormat unused_attachment;
	unused_attachment.usage_flags = RD::AttachmentFormat::UNUSED_ATTACHMENT;

	thread_local Vector<RD::AttachmentFormat> attachments;
	attachments.clear();

	// Color attachment.
	attachment.format = p_color_format;
	attachment.usage_flags =
		RenderSceneBuffersRD::get_color_usage_bits(false, multisampling, p_can_be_storage);
	attachments.push_back(attachment);

	if (p_specular) {
		attachment.format =
			RenderForwardClustered::RenderBufferDataForwardClustered::get_specular_format();
		attachment.usage_flags =
			RenderForwardClustered::RenderBufferDataForwardClustered::get_specular_usage_bits(
				false, multisampling, p_can_be_storage);
		attachments.push_back(attachment);
	}
	else {
		attachments.push_back(unused_attachment);
	}

	if (p_velocity) {
		attachment.format = RenderSceneBuffersRD::get_velocity_format();
		attachment.usage_flags =
			RenderSceneBuffersRD::get_velocity_usage_bits(false, multisampling, p_can_be_storage);
		attachments.push_back(attachment);
	}
	else {
		attachments.push_back(unused_attachment);
	}

	// Depth attachment.
	attachment.format =
		RenderSceneBuffersRD::get_depth_format(false, multisampling, p_can_be_storage);
	attachment.usage_flags =
		RenderSceneBuffersRD::get_depth_usage_bits(false, multisampling, p_can_be_storage);
	attachments.push_back(attachment);

	thread_local Vector<RD::FramebufferPass> passes;
	passes.resize(1);
	passes.ptrw()[0].color_attachments.resize(attachments.size() - 1);

	int* color_attachments = passes.ptrw()[0].color_attachments.ptrw();
	for (int64_t i = 0; i < attachments.size() - 1; i++) {
		color_attachments[i] =
			(attachments[i].usage_flags == RD::AttachmentFormat::UNUSED_ATTACHMENT)
				? RDC::ATTACHMENT_UNUSED
				: i;
	}

	passes.ptrw()[0].depth_attachment = attachments.size() - 1;

	return RD::framebuffer_format_create_multipass(attachments, passes, p_view_count);
}

static RD::FramebufferFormatID _get_reflection_probe_color_framebuffer_format_for_pipeline(
	bool p_storage)
{
	RD::AttachmentFormat attachment;
	thread_local Vector<RD::AttachmentFormat> attachments;
	attachments.clear();

	attachment.format = RendererRD::LightStorage::get_reflection_probe_color_format();
	attachment.usage_flags =
		RendererRD::LightStorage::get_reflection_probe_color_usage_bits(p_storage);
	attachments.push_back(attachment);

	attachment.format = RendererRD::LightStorage::get_reflection_probe_depth_format();
	attachment.usage_flags = RendererRD::LightStorage::get_reflection_probe_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(attachments);
}

static RD::FramebufferFormatID _get_depth_framebuffer_format_for_pipeline(
	bool p_can_be_storage, RDC::TextureSamples p_samples, bool p_normal_roughness, bool p_voxelgi)
{
	const bool multisampling = p_samples > RDC::TEXTURE_SAMPLES_1;
	RD::AttachmentFormat attachment;
	attachment.samples = p_samples;

	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	attachment.format =
		RenderSceneBuffersRD::get_depth_format(false, multisampling, p_can_be_storage);
	attachment.usage_flags =
		RenderSceneBuffersRD::get_depth_usage_bits(false, multisampling, p_can_be_storage);
	attachments.push_back(attachment);

	if (p_normal_roughness) {
		attachment.format =
			RenderForwardClustered::RenderBufferDataForwardClustered::get_normal_roughness_format();
		attachment.usage_flags = RenderForwardClustered::RenderBufferDataForwardClustered::
			get_normal_roughness_usage_bits(false, multisampling, p_can_be_storage);
		attachments.push_back(attachment);
	}

	if (p_voxelgi) {
		attachment.format =
			RenderForwardClustered::RenderBufferDataForwardClustered::get_voxelgi_format();
		attachment.usage_flags =
			RenderForwardClustered::RenderBufferDataForwardClustered::get_voxelgi_usage_bits(
				false, multisampling, p_can_be_storage);
		attachments.push_back(attachment);
	}

	thread_local Vector<RD::FramebufferPass> passes;
	passes.resize(1);
	passes.ptrw()[0].color_attachments.resize(attachments.size() - 1);

	int* color_attachments = passes.ptrw()[0].color_attachments.ptrw();
	for (int64_t i = 1; i < attachments.size(); i++) {
		color_attachments[i - 1] =
			(attachments[i].usage_flags == RD::AttachmentFormat::UNUSED_ATTACHMENT)
				? RDC::ATTACHMENT_UNUSED
				: i;
	}

	passes.ptrw()[0].depth_attachment = 0;

	return RD::framebuffer_format_create_multipass(
		Vector<RD::AttachmentFormat>(attachments), passes);
}

static RD::FramebufferFormatID _get_shadow_cubemap_framebuffer_format_for_pipeline()
{
	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	RD::AttachmentFormat attachment;
	attachment.format = RendererRD::LightStorage::get_cubemap_depth_format();
	attachment.usage_flags = RendererRD::LightStorage::get_cubemap_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(Vector<RD::AttachmentFormat>(attachments));
}

static RD::FramebufferFormatID _get_shadow_atlas_framebuffer_format_for_pipeline(bool p_use_16_bits)
{
	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	RD::AttachmentFormat attachment;
	attachment.format = RendererRD::LightStorage::get_shadow_atlas_depth_format(p_use_16_bits);
	attachment.usage_flags = RendererRD::LightStorage::get_shadow_atlas_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(Vector<RD::AttachmentFormat>(attachments));
}

static RD::FramebufferFormatID _get_reflection_probe_depth_framebuffer_format_for_pipeline()
{
	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	RD::AttachmentFormat attachment;
	attachment.format = RendererRD::LightStorage::get_reflection_probe_depth_format();
	attachment.usage_flags = RendererRD::LightStorage::get_reflection_probe_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(Vector<RD::AttachmentFormat>(attachments));
}

void RenderForwardClustered::_mesh_compile_pipeline_for_surface(
	SceneShaderForwardClustered::ShaderData* p_shader, void* p_mesh_surface, bool p_ubershader,
	bool p_instanced_surface, RSE::PipelineSource p_source,
	SceneShaderForwardClustered::ShaderData::PipelineKey& r_pipeline_key,
	Vector<ShaderPipelinePair>* r_pipeline_pairs)
{
	uint64_t input_mask = p_shader->get_vertex_input_mask(
		r_pipeline_key.version, r_pipeline_key.color_pass_flags, p_ubershader);
	bool pipeline_motion_vectors =
		r_pipeline_key.color_pass_flags &
		SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS;
	bool emulate_point_size = p_shader->uses_point_size && SceneShaderForwardClustered::data->emulate_point_size;
	r_pipeline_key.vertex_format_id = RendererRD::MeshStorage::mesh_surface_get_vertex_format(p_mesh_surface,
		input_mask, p_instanced_surface, pipeline_motion_vectors, emulate_point_size);
	r_pipeline_key.ubershader = p_ubershader;

	p_shader->pipeline_hash_map.compile_pipeline(
		r_pipeline_key, r_pipeline_key.hash(), p_source, p_ubershader);

	if (r_pipeline_pairs != nullptr) {
		r_pipeline_pairs->push_back({p_shader, r_pipeline_key});
	}
}

void RenderForwardClustered::_mesh_compile_pipelines_for_surface(
	const SurfacePipelineData& p_surface, const GlobalPipelineData& p_global,
	RSE::PipelineSource p_source, Vector<ShaderPipelinePair>* r_pipeline_pairs)
{
	bool octmap_use_storage = !((RendererRD::CopyEffects::get_raster_effects() &
									RendererRD::CopyEffects::RASTER_EFFECT_OCTMAP) != 0);

	// Retrieve from the scene shader which groups are currently enabled.
	const bool multiview_enabled =
		bool(p_global & GPD_USE_MULTIVIEW) && SceneShaderForwardClustered::is_multiview_shader_group_enabled();
	const RDC::DataFormat buffers_color_format = RendererSceneRenderRD::_render_buffers_get_preferred_color_format();
	const bool buffers_can_be_storage = RendererSceneRenderRD::_render_buffers_can_be_storage();

	// Set the attributes common to all pipelines.
	SceneShaderForwardClustered::ShaderData::PipelineKey pipeline_key;
	pipeline_key.cull_mode = RDC::POLYGON_CULL_DISABLED;
	pipeline_key.primitive_type = RendererRD::MeshStorage::mesh_surface_get_primitive(std::get<0>(p_surface));
	pipeline_key.wireframe = false;

	// Grab the shader and surface used for most passes.
	const uint32_t multiview_iterations = multiview_enabled ? 2 : 1;
	const uint32_t lightmap_iterations =
		bool(p_global & GPD_USE_LIGHTMAPS) && std::get<8>(p_surface) ? 2 : 1;
	const uint32_t alpha_iterations = std::get<6>(p_surface) ? 2 : 1;
	for (uint32_t multiview = 0; multiview < multiview_iterations; multiview++) {
		for (uint32_t lightmap = 0; lightmap < lightmap_iterations; lightmap++) {
			for (uint32_t alpha = std::get<5>(p_surface) ? 0 : 1; alpha < alpha_iterations;
				 alpha++) {
				// Generate all the possible variants used during the color pass.
				pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_COLOR_PASS;
				pipeline_key.color_pass_flags = 0;

				if (lightmap) {
					pipeline_key.color_pass_flags |=
						SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_LIGHTMAP;
				}

				if (alpha) {
					pipeline_key.color_pass_flags |=
						SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_TRANSPARENT;
				}

				if (multiview) {
					pipeline_key.color_pass_flags |=
						SceneShaderForwardClustered::PIPELINE_COLOR_PASS_FLAG_MULTIVIEW;
				}
				else if (bool(p_global & GPD_USE_REFLECTION_PROBES)) {
					// Reflection probe can't be rendered in multiview.
					pipeline_key.framebuffer_format_id =
						_get_reflection_probe_color_framebuffer_format_for_pipeline(
							octmap_use_storage);
					_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface),
						true, std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
				}

				// View count is assumed to be 2 as the configuration is dependent on the viewport.
				// It's likely a safe assumption for stereo rendering.
				uint32_t view_count = multiview ? 2 : 1;
				pipeline_key.framebuffer_format_id = _get_color_framebuffer_format_for_pipeline(
					buffers_color_format, buffers_can_be_storage,
					RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), false, false, view_count);
				_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface), true,
					std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

				// Generate all the possible variants used during the advanced color passes.
				const uint32_t separate_specular_iterations =
					bool(p_global & GPD_USE_SEPARATE_SPECULAR) ? 2 : 1;
				const uint32_t motion_vectors_iterations = bool(p_global & GPD_USE_MOTION_VECTORS) ? 2 : 1;
				uint32_t base_color_pass_flags = pipeline_key.color_pass_flags;
				for (uint32_t separate_specular = 0;
					 separate_specular < separate_specular_iterations; separate_specular++) {
					for (uint32_t motion_vectors = 0; motion_vectors < motion_vectors_iterations;
						 motion_vectors++) {
						if (!separate_specular && !motion_vectors) {
							// This case was already generated.
							continue;
						}

						pipeline_key.color_pass_flags = base_color_pass_flags;

						if (separate_specular) {
							pipeline_key.color_pass_flags |= SceneShaderForwardClustered::
								PIPELINE_COLOR_PASS_FLAG_SEPARATE_SPECULAR;
						}

						if (motion_vectors) {
							pipeline_key.color_pass_flags |= SceneShaderForwardClustered::
								PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS;
						}

						pipeline_key.framebuffer_format_id =
							_get_color_framebuffer_format_for_pipeline(buffers_color_format,
								buffers_can_be_storage,
								RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), separate_specular,
								motion_vectors, view_count);
						_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface),
							true, std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
					}
				}
			}
		}
	}

	if (!std::get<7>(p_surface)) {
		return;
	}

	// Generate the depth pipelines if the material supports depth or it must be part of the shadow
	// pass.
	pipeline_key.color_pass_flags = 0;

	if (bool(p_global & GPD_USE_NORMAL_AND_ROUGHNESS)) {
		// A lot of different effects rely on normal and roughness being written to during the depth
		// pass.
		pipeline_key.version =
			SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS;
		pipeline_key.framebuffer_format_id = _get_depth_framebuffer_format_for_pipeline(
			buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), true, false);
		_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface), true,
			std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	if (bool(p_global & GPD_USE_VOXELGI)) {
		// Depth pass with VoxelGI support.
		pipeline_key.version = SceneShaderForwardClustered::
			PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI;
		pipeline_key.framebuffer_format_id = _get_depth_framebuffer_format_for_pipeline(
			buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), true, true);
		_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface), true,
			std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	if (bool(p_global & GPD_USE_SDFGI)) {
		// Depth pass with SDFGI support.
		pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_WITH_SDF;
		pipeline_key.framebuffer_format_id = _get_depth_framebuffer_format_for_pipeline(
			buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), false, false);
		_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface), true,
			std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

		// Depth pass with SDFGI support for an empty framebuffer.
		pipeline_key.framebuffer_format_id = RD::framebuffer_format_create_empty();
		_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface), true,
			std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	// The dedicated depth passes use a different version of the surface and the shader.
	pipeline_key.primitive_type =
		RendererRD::MeshStorage::mesh_surface_get_primitive(std::get<1>(p_surface));
	pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS;
	pipeline_key.framebuffer_format_id = _get_depth_framebuffer_format_for_pipeline(
		buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)), false, false);
	_mesh_compile_pipeline_for_surface(std::get<3>(p_surface), std::get<1>(p_surface), true,
		std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

	if (bool(p_global & GPD_USE_SHADOW_DUAL_PARABOLOID)) {
		pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_DP;
		_mesh_compile_pipeline_for_surface(std::get<3>(p_surface), std::get<1>(p_surface),
			true, std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	if (bool(p_global & GPD_USE_SHADOW_CUBEMAPS)) {
		pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS;
		pipeline_key.framebuffer_format_id = _get_shadow_cubemap_framebuffer_format_for_pipeline();
		_mesh_compile_pipeline_for_surface(std::get<3>(p_surface), std::get<1>(p_surface),
			true, std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	// Atlas shadowmaps (omni lights) can be in both 16-bit and 32-bit versions.
	const uint32_t use_16_bits_start = bool(p_global & GPD_USE_32_BIT_SHADOWS) ? 0 : 1;
	const uint32_t use_16_bits_iterations = bool(p_global & GPD_USE_16_BIT_SHADOWS) ? 2 : 1;
	for (uint32_t use_16_bits = use_16_bits_start; use_16_bits < use_16_bits_iterations;
		 use_16_bits++) {
		pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS;
		pipeline_key.framebuffer_format_id =
			_get_shadow_atlas_framebuffer_format_for_pipeline(use_16_bits);
		_mesh_compile_pipeline_for_surface(std::get<3>(p_surface), std::get<1>(p_surface),
			true, std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

		if (bool(p_global & GPD_USE_SHADOW_DUAL_PARABOLOID)) {
			pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_DP;
			_mesh_compile_pipeline_for_surface(std::get<3>(p_surface),
				std::get<1>(p_surface), true, std::get<4>(p_surface), p_source, pipeline_key,
				r_pipeline_pairs);
		}
	}

	if (bool(p_global & GPD_USE_REFLECTION_PROBES)) {
		// Depth pass for reflection probes. Normally this will be redundant as the format is the
		// exact same as the shadow cubemap.
		pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS;
		pipeline_key.framebuffer_format_id =
			_get_reflection_probe_depth_framebuffer_format_for_pipeline();
		_mesh_compile_pipeline_for_surface(std::get<3>(p_surface), std::get<1>(p_surface),
			true, std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}
}

void RenderForwardClustered::_mesh_generate_all_pipelines_for_surface_cache(
	GeometryInstanceSurfaceDataCache* p_surface_cache, const GlobalPipelineData& p_global)
{
	bool uses_alpha_pass =
		(p_surface_cache->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA) != 0;
	float multiplied_fade_alpha =
		p_surface_cache->owner->force_alpha * p_surface_cache->owner->parent_fade_alpha;
	bool uses_fade = (multiplied_fade_alpha < FADE_ALPHA_PASS_THRESHOLD) ||
					 p_surface_cache->owner->fade_near || p_surface_cache->owner->fade_far;
	SurfacePipelineData surface;
	std::get<0>(surface) = p_surface_cache->surface;
	std::get<1>(surface) = p_surface_cache->surface_shadow;
	std::get<2>(surface) = p_surface_cache->shader;
	std::get<3>(surface) = p_surface_cache->shader_shadow;
	std::get<4>(surface) = p_surface_cache->owner->mesh_instance.is_valid();
	std::get<5>(surface) = !uses_alpha_pass;
	std::get<6>(surface) = uses_alpha_pass || uses_fade;
	std::get<7>(surface) =
		(p_surface_cache->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW)) != 0;
	std::get<8>(surface) =
		p_surface_cache->owner->lightmap_instance.is_valid() || p_surface_cache->owner->lightmap_sh;
	_mesh_compile_pipelines_for_surface(surface, p_global, RSE::PIPELINE_SOURCE_SURFACE);
}

void RenderForwardClustered::_update_dirty_geometry_instances()
{
	while (data->geometry_instance_dirty_list.first()) {
		_geometry_instance_update(data->geometry_instance_dirty_list.first()->self());
	}

	_update_dirty_geometry_pipelines();
}

void RenderForwardClustered::_update_dirty_geometry_pipelines()
{
	// Pipelines are compiled synchronously on demand for drawn passes in _render_list_template;
	// drain the dirty queue without speculative pre-warming of unused passes on the main thread.
	while (data->geometry_surface_compilation_dirty_list.first() != nullptr) {
		data->geometry_surface_compilation_dirty_list.first()->self()
			->compilation_dirty_element.remove_from_list();
	}
	data->global_pipeline_data_compiled = data->global_pipeline_data_required;
}

void RenderForwardClustered::_geometry_instance_dependency_changed(
	Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker)
{
	switch (p_notification) {
	case Dependency::DEPENDENCY_CHANGED_MATERIAL:
	case Dependency::DEPENDENCY_CHANGED_MESH:
	case Dependency::DEPENDENCY_CHANGED_PARTICLES:
	case Dependency::DEPENDENCY_CHANGED_PARTICLES_INSTANCES:
	case Dependency::DEPENDENCY_CHANGED_MULTIMESH:
	case Dependency::DEPENDENCY_CHANGED_SKELETON_DATA: {
		static_cast<RenderGeometryInstance*>(p_tracker->userdata)->_mark_dirty();
		static_cast<GeometryInstanceForwardClustered*>(p_tracker->userdata)
			->data->dirty_dependencies = true;
	} break;
	case Dependency::DEPENDENCY_CHANGED_MULTIMESH_VISIBLE_INSTANCES: {
		GeometryInstanceForwardClustered* ginstance =
			static_cast<GeometryInstanceForwardClustered*>(p_tracker->userdata);
		if (ginstance->data->base_type == RSE::INSTANCE_MULTIMESH) {
			ginstance->instance_count =
				RendererRD::MeshStorage::multimesh_get_instances_to_draw(
					ginstance->data->base);
		}
	} break;
	default: {
		// rest of notifications of no interest
	} break;
	}
}

void RenderForwardClustered::_geometry_instance_dependency_deleted(
	const RID& p_dependency, DependencyTracker* p_tracker)
{
	static_cast<RenderGeometryInstance*>(p_tracker->userdata)->_mark_dirty();
	static_cast<GeometryInstanceForwardClustered*>(p_tracker->userdata)->data->dirty_dependencies =
		true;
}

RenderGeometryInstance* RenderForwardClustered::geometry_instance_create(RID p_base)
{
	RSE::InstanceType type = RendererUtilities::get_base_type(p_base);
	ERR_FAIL_COND_V(!((1 << type) & RSE::INSTANCE_GEOMETRY_MASK), nullptr);

	GeometryInstanceForwardClustered* ginstance = data->geometry_instance_alloc.alloc();
	ginstance->data = memnew(GeometryInstanceForwardClustered::Data);

	ginstance->data->base = p_base;
	ginstance->data->base_type = type;
	ginstance->data->dependency_tracker.userdata = ginstance;
	ginstance->data->dependency_tracker.changed_callback = _geometry_instance_dependency_changed;
	ginstance->data->dependency_tracker.deleted_callback = _geometry_instance_dependency_deleted;

	ginstance->_mark_dirty();

	return ginstance;
}

void RenderForwardClustered::GeometryInstanceForwardClustered::set_transform(
	const Transform3D& p_transform, const AABB& p_aabb, const AABB& p_transformed_aabb)
{
	uint64_t frame = RendererCompositor::get_frame_number();
	if (frame != prev_transform_change_frame) {
		prev_transform = transform;
		prev_transform_change_frame = frame;
		transform_status = TransformStatus::MOVED;
	}
	else if (unlikely(transform_status == TransformStatus::TELEPORTED)) {
		prev_transform = transform;
	}

	RenderGeometryInstance::set_transform(p_transform, p_aabb, p_transformed_aabb);
}

void RenderForwardClustered::GeometryInstanceForwardClustered::reset_motion_vectors()
{
	prev_transform = transform;
	transform_status = TransformStatus::TELEPORTED;
}

void RenderForwardClustered::GeometryInstanceForwardClustered::set_use_lightmap(
	RID p_lightmap_instance, const Rect2& p_lightmap_uv_scale, int p_lightmap_slice_index)
{
	lightmap_instance = p_lightmap_instance;
	lightmap_uv_scale = p_lightmap_uv_scale;
	lightmap_slice_index = p_lightmap_slice_index;

	_mark_dirty();
}

void RenderForwardClustered::GeometryInstanceForwardClustered::set_lightmap_capture(
	const Color* p_sh9)
{
	if (p_sh9) {
		if (lightmap_sh == nullptr) {
			lightmap_sh =
				RenderForwardClustered::data->geometry_instance_lightmap_sh.alloc();
		}

		memcpy(lightmap_sh->data(), p_sh9, sizeof(Color) * 9);
	}
	else {
		if (lightmap_sh != nullptr) {
			RenderForwardClustered::data->geometry_instance_lightmap_sh.free(
				lightmap_sh);
			lightmap_sh = nullptr;
		}
	}
	_mark_dirty();
}

void RenderForwardClustered::geometry_instance_free(RenderGeometryInstance* p_geometry_instance)
{
	GeometryInstanceForwardClustered* ginstance =
		static_cast<GeometryInstanceForwardClustered*>(p_geometry_instance);
	ERR_FAIL_NULL(ginstance);
	if (ginstance->lightmap_sh != nullptr) {
		data->geometry_instance_lightmap_sh.free(ginstance->lightmap_sh);
	}
	GeometryInstanceSurfaceDataCache* surf = ginstance->surface_caches;
	while (surf) {
		GeometryInstanceSurfaceDataCache* next = surf->next;
		data->geometry_instance_surface_alloc.free(surf);
		surf = next;
	}
	memdelete(ginstance->data);
	data->geometry_instance_alloc.free(ginstance);
}

uint32_t RenderForwardClustered::geometry_instance_get_pair_mask()
{
	return (1 << RSE::INSTANCE_VOXEL_GI);
}

void RenderForwardClustered::mesh_generate_pipelines(RID p_mesh, bool p_background_compilation)
{
	RID shadow_mesh = RendererRD::MeshStorage::mesh_get_shadow_mesh(p_mesh);
	uint32_t surface_count = 0;
	const RID* materials =
		RendererRD::MeshStorage::mesh_get_surface_count_and_materials(p_mesh, surface_count);
	Vector<ShaderPipelinePair> pipeline_pairs;
	for (uint32_t i = 0; i < surface_count; i++) {
		if (materials[i].is_null()) {
			continue;
		}

		void* mesh_surface = RendererRD::MeshStorage::mesh_get_surface(p_mesh, i);
		void* mesh_surface_shadow = mesh_surface;
		SceneShaderForwardClustered::MaterialData* material =
			static_cast<SceneShaderForwardClustered::MaterialData*>(
				RendererRD::MaterialStorage::material_get_data(
					materials[i], RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (material == nullptr || !material->shader_data->is_valid()) {
			continue;
		}

		SceneShaderForwardClustered::ShaderData* shader = material->shader_data;
		SceneShaderForwardClustered::ShaderData* shader_shadow = shader;
		if (material->shader_data->uses_shared_shadow_material()) {
			SceneShaderForwardClustered::MaterialData* material_shadow =
				static_cast<SceneShaderForwardClustered::MaterialData*>(
					RendererRD::MaterialStorage::material_get_data(SceneShaderForwardClustered::data->default_material,
						RendererRD::MaterialStorage::SHADER_TYPE_3D));
			if (material_shadow != nullptr) {
				shader_shadow = material_shadow->shader_data;
				if (shadow_mesh.is_valid()) {
					mesh_surface_shadow = RendererRD::MeshStorage::mesh_get_surface(shadow_mesh, i);
				}
			}
		}

		if (!shader->is_valid()) {
			continue;
		}

		SurfacePipelineData surface;
		std::get<0>(surface) = mesh_surface;
		std::get<1>(surface) = mesh_surface_shadow;
		std::get<2>(surface) = shader;
		std::get<3>(surface) = shader_shadow;
		std::get<4>(surface) = RendererRD::MeshStorage::mesh_needs_instance(p_mesh, true);
		std::get<5>(surface) = !material->shader_data->uses_alpha_pass();
		std::get<6>(surface) = material->shader_data->uses_alpha_pass();
		std::get<7>(surface) =
			std::get<5>(surface) ||
			(std::get<6>(surface) && material->shader_data->uses_depth_in_alpha_pass());
		std::get<8>(surface) =
			RendererRD::MeshStorage::mesh_surface_get_format(mesh_surface) & RSE::ARRAY_FORMAT_TEX_UV2;
		_mesh_compile_pipelines_for_surface(
			surface, data->global_pipeline_data_required, RSE::PIPELINE_SOURCE_MESH, &pipeline_pairs);
	}
}

uint32_t RenderForwardClustered::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	return SceneShaderForwardClustered::get_pipeline_compilations(p_source);
}

void RenderForwardClustered::enable_features(uint32_t p_feature_bits)
{
	if ((p_feature_bits & RendererSceneRenderRD::FEATURE_MULTIVIEW_BIT) != 0) {
		SceneShaderForwardClustered::enable_multiview_shader_group();
	}

	if ((p_feature_bits & RendererSceneRenderRD::FEATURE_ADVANCED_BIT) != 0) {
		SceneShaderForwardClustered::enable_advanced_shader_group((p_feature_bits & RendererSceneRenderRD::FEATURE_MULTIVIEW_BIT) != 0);
	}

	if ((p_feature_bits & RendererSceneRenderRD::FEATURE_VRS_BIT) != 0) {
		RendererRD::GI::enable_vrs_shader_group();
	}
}

String RenderForwardClustered::get_name() { return "forward_clustered"; }

void RenderForwardClustered::GeometryInstanceForwardClustered::pair_voxel_gi_instances(
	const RID* p_voxel_gi_instances, uint32_t p_voxel_gi_instance_count)
{
	if (p_voxel_gi_instance_count > 0) {
		voxel_gi_instances[0] = p_voxel_gi_instances[0];
	}
	else {
		voxel_gi_instances[0] = RID();
	}

	if (p_voxel_gi_instance_count > 1) {
		voxel_gi_instances[1] = p_voxel_gi_instances[1];
	}
	else {
		voxel_gi_instances[1] = RID();
	}
}

void RenderForwardClustered::GeometryInstanceForwardClustered::set_softshadow_projector_pairing(
	bool p_softshadow, bool p_projector)
{
	using_projectors = p_projector;
	using_softshadows = p_softshadow;
	_mark_dirty();
}

void RenderForwardClustered::_update_shader_quality_settings()
{
	SceneShaderForwardClustered::ShaderSpecialization specialization = {};
	specialization.set_decal_use_mipmaps(
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_NEAREST_MIPMAPS ||
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_LINEAR_MIPMAPS ||
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_NEAREST_MIPMAPS_ANISOTROPIC ||
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_LINEAR_MIPMAPS_ANISOTROPIC);
	specialization.set_projector_use_mipmaps(
		RendererSceneRenderRD::light_projectors_get_filter() == RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS ||
		RendererSceneRenderRD::light_projectors_get_filter() == RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS ||
		RendererSceneRenderRD::light_projectors_get_filter() == RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC ||
		RendererSceneRenderRD::light_projectors_get_filter() == RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC);

	specialization.set_soft_shadow_samples(RendererSceneRenderRD::soft_shadow_samples_get());
	specialization.set_penumbra_shadow_samples(RendererSceneRenderRD::penumbra_shadow_samples_get());
	specialization.set_directional_soft_shadow_samples(RendererSceneRenderRD::directional_soft_shadow_samples_get());
	specialization.set_directional_penumbra_shadow_samples(RendererSceneRenderRD::directional_penumbra_shadow_samples_get());
	specialization.set_use_lightmap_bicubic_filter(RendererSceneRenderRD::lightmap_filter_bicubic_get());
	specialization.set_fog_use_legacy_blending(RendererSceneRenderRD::fog_use_legacy_blending_get());
	SceneShaderForwardClustered::set_default_specialization(specialization);

	base_uniforms_changed(); // also need this
}

void RenderForwardClustered::initialize()
{
	if (data) {
		return;
	}
	data = memnew(Data);

	{
		String defines;
		defines += "\n#define SHADER_IS_SRGB false\n";
		defines += "\n#define SHADER_SPACE_FAR 0.0\n";
		defines += "\n#define MAX_ROUGHNESS_LOD " + itos(RendererSceneRenderRD::get_roughness_layers() - 1) + ".0\n";
		if (RendererSceneRenderRD::is_using_radiance_octmap_array()) {
			defines += "\n#define USE_RADIANCE_OCTMAP_ARRAY \n";
		}
		defines += "\n#define SDFGI_OCT_SIZE " + itos(RendererRD::GI::sdfgi_get_lightprobe_octahedron_size()) + "\n";
		defines += "\n#define MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS " + itos(RendererSceneRender::MAX_DIRECTIONAL_LIGHTS) + "\n";

		data->scene_state.max_lightmaps = MAX_LIGHTMAPS;
		defines += "\n#define MAX_LIGHTMAP_TEXTURES " + itos(data->scene_state.max_lightmaps) + "\n";
		defines += "\n#define MAX_LIGHTMAPS " + itos(data->scene_state.max_lightmaps) + "\n";
		data->scene_state.lightmap_buffer =
			RD::storage_buffer_create(sizeof(LightmapData) * data->scene_state.max_lightmaps);

		data->scene_state.max_lightmap_captures = 2048;
		data->scene_state.lightmap_captures =
			memnew_arr(LightmapCaptureData, data->scene_state.max_lightmap_captures);
		data->scene_state.lightmap_capture_buffer =
			RD::storage_buffer_create(sizeof(LightmapCaptureData) * data->scene_state.max_lightmap_captures);

		defines += "\n#define MATERIAL_UNIFORM_SET " + itos(MATERIAL_UNIFORM_SET) + "\n";
#ifdef REAL_T_IS_DOUBLE
		defines += "\n#define USE_DOUBLE_PRECISION \n";
#endif
		SceneShaderForwardClustered::initialize(defines);
	}

	{
		RDC::SamplerState sampler;
		sampler.mag_filter = RDC::SAMPLER_FILTER_NEAREST;
		sampler.min_filter = RDC::SAMPLER_FILTER_NEAREST;
		sampler.enable_compare = true;
		sampler.compare_op = RDC::COMPARE_OP_GREATER;
		data->shadow_sampler = RD::sampler_create(sampler);
	}

	{
		Vector<String> modes;
		modes.push_back("\n");
		data->best_fit_normal_shader.initialize(modes);
		data->best_fit_normal_shader_version = data->best_fit_normal_shader.version_create();
		RID shader = data->best_fit_normal_shader.version_get_shader(data->best_fit_normal_shader_version, 0);
		ERR_FAIL_COND(shader.is_null());
		data->best_fit_normal_pipeline = RD::compute_pipeline_create(shader);

		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R8_UNORM;
		tformat.width = 1024;
		tformat.height = 1024;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D;
		data->best_fit_normal_texture = RD::texture_create(tformat, RD::TextureView());

		Vector<RD::Uniform> uniforms;
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.append_id(data->best_fit_normal_texture);
		uniforms.push_back(u);
		RID uniform_set = RD::uniform_set_create(uniforms, shader, 0);

		RD::ComputeListID compute_list = RD::compute_list_begin();
		RD::compute_list_bind_compute_pipeline(compute_list, data->best_fit_normal_pipeline);
		RD::compute_list_bind_uniform_set(compute_list, uniform_set, 0);
		RD::compute_list_dispatch_threads(compute_list, tformat.width, tformat.height, 1);
		RD::compute_list_end();
	}

	{
		Vector<String> modes;
		modes.push_back("\n");
		data->dfg_lut_shader.initialize(modes);
		data->dfg_lut_shader_version = data->dfg_lut_shader.version_create();
		RID shader = data->dfg_lut_shader.version_get_shader(data->dfg_lut_shader_version, 0);
		ERR_FAIL_COND(shader.is_null());
		data->dfg_lut_pipeline = RD::compute_pipeline_create(shader);

		RDC::TextureFormat tformat;
		tformat.format = RDC::DATA_FORMAT_R16G16_SFLOAT;
		tformat.width = 128;
		tformat.height = 128;
		tformat.usage_bits = RDC::TEXTURE_USAGE_SAMPLING_BIT | RDC::TEXTURE_USAGE_STORAGE_BIT;
		tformat.texture_type = RDC::TEXTURE_TYPE_2D;
		data->dfg_lut_texture = RD::texture_create(tformat, RD::TextureView());

		Vector<RD::Uniform> uniforms;
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_IMAGE;
		u.append_id(data->dfg_lut_texture);
		uniforms.push_back(u);
		RID uniform_set = RD::uniform_set_create(uniforms, shader, 0);

		RD::ComputeListID compute_list = RD::compute_list_begin();
		RD::compute_list_bind_compute_pipeline(compute_list, data->dfg_lut_pipeline);
		RD::compute_list_bind_uniform_set(compute_list, uniform_set, 0);
		RD::compute_list_dispatch_threads(compute_list, tformat.width, tformat.height, 1);
		RD::compute_list_end();
	}

	_update_shader_quality_settings();
	_update_global_pipeline_data_requirements_from_project();

	data->taa = memnew(RendererRD::TAA);
	data->fsr2_effect = memnew(RendererRD::FSR2Effect);
#ifdef METAL_MFXTEMPORAL_ENABLED
	data->motion_vectors_store = memnew(RendererRD::MotionVectorsStore);
	data->mfx_temporal_effect = memnew(RendererRD::MFXTemporalEffect);
#endif
}

void RenderForwardClustered::finalize()
{
	if (!data) {
		return;
	}
	if (data->taa != nullptr) {
		memdelete(data->taa);
		data->taa = nullptr;
	}

	if (data->fsr2_effect) {
		memdelete(data->fsr2_effect);
		data->fsr2_effect = nullptr;
	}

#ifdef METAL_MFXTEMPORAL_ENABLED
	if (data->mfx_temporal_effect) {
		memdelete(data->mfx_temporal_effect);
		data->mfx_temporal_effect = nullptr;
	}

	if (data->motion_vectors_store) {
		memdelete(data->motion_vectors_store);
		data->motion_vectors_store = nullptr;
	}
#endif

	RD::free_rid(data->shadow_sampler);
	RendererLightStorage::directional_shadow_atlas_set_size(0);

	RD::free_rid(data->best_fit_normal_pipeline);
	RD::free_rid(data->best_fit_normal_texture);
	data->best_fit_normal_shader.version_free(data->best_fit_normal_shader_version);

	RD::free_rid(data->dfg_lut_pipeline);
	RD::free_rid(data->dfg_lut_texture);
	data->dfg_lut_shader.version_free(data->dfg_lut_shader_version);

	if (data->ltc.first.is_valid()) {
		Renderer::free_rid(data->ltc.first);
	}
	if (data->ltc.second.is_valid()) {
		Renderer::free_rid(data->ltc.second);
	}

	{
		for (const RID& rid : data->scene_state.uniform_buffers) {
			RD::free_rid(rid);
		}
		for (const RID& rid : data->scene_state.implementation_uniform_buffers) {
			RD::free_rid(rid);
		}
		RD::free_rid(data->scene_state.lightmap_buffer);
		RD::free_rid(data->scene_state.lightmap_capture_buffer);
		for (uint32_t i = 0; i < RENDER_LIST_MAX; i++) {
			data->scene_state.instance_buffer[i].uninit();
		}
		memdelete_arr(data->scene_state.lightmap_captures);
	}

	while (data->sdfgi_framebuffer_size_cache.begin()) {
		RD::free_rid(data->sdfgi_framebuffer_size_cache.begin()->value);
		data->sdfgi_framebuffer_size_cache.remove(data->sdfgi_framebuffer_size_cache.begin());
	}

	SceneShaderForwardClustered::finalize();
	memdelete(data);
	data = nullptr;
}

uint32_t RendererSceneRenderImplementation::RenderForwardClustered::_setup_environment(
	const RenderDataRD* p_render_data, bool p_no_fog, const Size2i& p_screen_size,
	const Size2& p_viewport_size, const Color& p_default_bg_color, bool p_opaque_render_buffers,
	bool p_apply_alpha_multiplier, bool p_pancake_shadows)
{
	Ref<RenderSceneBuffersRD> rd = p_render_data->render_buffers;
	RID env = RendererSceneRender::is_environment(p_render_data->environment)
				  ? p_render_data->environment
				  : RID();
	RID reflection_probe_instance =
		p_render_data->reflection_probe.is_valid()
			? RendererRD::LightStorage::reflection_probe_instance_get_probe(p_render_data->reflection_probe)
			: RID();

	uint32_t uniform_buffer_index = data->scene_state.used_uniform_buffer_count;
	++data->scene_state.used_uniform_buffer_count;

	if (uniform_buffer_index >= data->scene_state.uniform_buffers.size()) {
		uint32_t from = data->scene_state.uniform_buffers.size();
		data->scene_state.uniform_buffers.resize(uniform_buffer_index + 1);
		for (uint32_t i = from; i < data->scene_state.uniform_buffers.size(); i++) {
			data->scene_state.uniform_buffers[i] = p_render_data->scene_data->create_uniform_buffer();
		}
	}

	float luminance_multiplier = rd.is_valid() ? rd->get_luminance_multiplier() : 1.0f;

	p_render_data->scene_data->update_ubo(
		data->scene_state.uniform_buffers[uniform_buffer_index],
		RendererSceneRenderRD::get_debug_draw_mode(), env, reflection_probe_instance,
		p_render_data->camera_attributes, p_pancake_shadows, p_screen_size, p_viewport_size,
		p_default_bg_color, luminance_multiplier, p_opaque_render_buffers, p_apply_alpha_multiplier);

	uint32_t cluster_size = p_render_data->cluster_size > 0 ? p_render_data->cluster_size : 32;
	uint32_t cluster_max_elem = p_render_data->cluster_max_elements > 0 ? p_render_data->cluster_max_elements : 512;
	data->scene_state.ubo.cluster_shift = Math::get_shift_from_power_of_2(cluster_size);
	data->scene_state.ubo.max_cluster_element_count_div_32 = cluster_max_elem / 32;
	{
		uint32_t cluster_screen_width = Math::division_round_up((uint32_t)MAX(1, p_screen_size.width), cluster_size);
		uint32_t cluster_screen_height = Math::division_round_up((uint32_t)MAX(1, p_screen_size.height), cluster_size);
		data->scene_state.ubo.cluster_type_size =
			cluster_screen_width * cluster_screen_height * (data->scene_state.ubo.max_cluster_element_count_div_32 + 32);
		data->scene_state.ubo.cluster_width = cluster_screen_width;
	}

	data->scene_state.ubo.gi_upscale_for_msaa = false;
	data->scene_state.ubo.volumetric_fog_enabled = false;
	data->scene_state.ubo.ss_effects_flags = 0;

	if (rd.is_valid()) {
		if (rd->get_msaa_3d() != RSE::VIEWPORT_MSAA_DISABLED) {
			data->scene_state.ubo.gi_upscale_for_msaa = true;
		}
		if (!p_no_fog && rd->has_custom_data(RB_SCOPE_FOG)) {
			Ref<RendererRD::Fog::VolumetricFog> fog = rd->get_custom_data(RB_SCOPE_FOG);
			data->scene_state.ubo.volumetric_fog_enabled = true;
			data->scene_state.ubo.volumetric_fog_inv_length = (fog->length > 0.0f) ? (1.0f / fog->length) : 1.0f;
			data->scene_state.ubo.volumetric_fog_detail_spread = (fog->spread > 0.0f) ? (1.0f / fog->spread) : 1.0f;
		}
	}

	if (RendererSceneRenderRD::get_debug_draw_mode() != RSE::VIEWPORT_DEBUG_DRAW_UNSHADED &&
		p_render_data->reflection_probe.is_null() && env.is_valid()) {
		data->scene_state.ubo.ssao_ao_affect = RendererSceneRender::environment_get_ssao_ao_channel_affect(env);
		data->scene_state.ubo.ssao_light_affect = RendererSceneRender::environment_get_ssao_direct_light_affect(env);
		uint32_t ss_flags = 0;
		if (p_opaque_render_buffers) {
			ss_flags |= RendererSceneRender::environment_get_ssao_enabled(env) ? (1 << 0) : 0;
			ss_flags |= RendererSceneRender::environment_get_ssil_enabled(env) ? (1 << 1) : 0;
			ss_flags |= RendererSceneRender::environment_get_ssr_enabled(env) ? (1 << 2) : 0;
		}
		data->scene_state.ubo.ss_effects_flags = ss_flags;
	}

	if (uniform_buffer_index >= data->scene_state.implementation_uniform_buffers.size()) {
		uint32_t from = data->scene_state.implementation_uniform_buffers.size();
		data->scene_state.implementation_uniform_buffers.resize(uniform_buffer_index + 1);
		for (uint32_t i = from; i < data->scene_state.implementation_uniform_buffers.size(); i++) {
			data->scene_state.implementation_uniform_buffers[i] = RD::uniform_buffer_create(sizeof(SceneState::UBO));
		}
	}

	RD::buffer_update(
		data->scene_state.implementation_uniform_buffers[uniform_buffer_index],
		0, sizeof(SceneState::UBO), &data->scene_state.ubo);

	return uniform_buffer_index;
}

void RendererSceneRenderImplementation::RenderForwardClustered::_render_list_with_draw_list(
	RenderListParameters* p_params, RID p_framebuffer, uint32_t p_draw_flags,
	const Vector<Color>& p_clear_color_values, float p_clear_depth_value,
	uint32_t p_clear_stencil_value, const Rect2& p_region)
{
	RD::FramebufferFormatID fb_format = RD::framebuffer_get_format(p_framebuffer);
	std::get<13>(*p_params) = fb_format;

	RD::DrawListID draw_list = RD::draw_list_begin(p_framebuffer, RD::DrawFlags(p_draw_flags),
		p_clear_color_values, p_clear_depth_value, p_clear_stencil_value, p_region);
	_render_list(draw_list, fb_format, p_params, 0, std::get<2>(*p_params));
	RD::draw_list_end();
}

void RendererRD::GI::SDFGI::store_probes() {}

void RendererRD::GI::SDFGI::debug_probes(
	RID p_framebuffer, unsigned int p_flags, const Projection* p_projection)
{
}

void RendererRD::GI::SDFGI::update_probes(RID p_env, RendererRD::SkyRD::Sky* p_sky) {}

void RendererRD::GI::SDFGI::update_light() {}

void RendererRD::GI::SDFGI::render_static_lights(RenderDataRD* p_render_data,
	Ref<RenderSceneBuffersRD> p_render_buffers, unsigned int p_light_count,
	const unsigned int* p_lights, const PagedArray<RID>* p_shadow_atlases)
{
}

void RendererRD::GI::SDFGI::render_region(Ref<RenderSceneBuffersRD> p_render_buffers, int p_region,
	const PagedArray<RenderGeometryInstance*>& p_geometry_instances, float p_exposure)
{
}

void RendererRD::GI::SDFGI::debug_draw(unsigned int p_mode, const Projection* p_projection,
	const Transform3D& p_transform, int p_width, int p_height, RID p_dest_framebuffer, RID p_color,
	const Vector<RID>& p_lights)
{
}

void RendererRD::GI::SDFGI::create(RID p_env, const Vector3& p_world_position,
	unsigned int p_requested_history_size)
{
}
#undef VALID_FLAG_COMBINATION
#undef FADE_ALPHA_PASS_THRESHOLD
#undef PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION

using namespace RendererSceneRenderImplementation;

bool SceneShaderForwardClustered::ShaderData::is_animated() const
{
	return (uses_fragment_time && uses_discard) || (uses_vertex_time && uses_vertex);
}

bool SceneShaderForwardClustered::ShaderData::casts_shadows() const
{
	bool has_read_screen_alpha = uses_screen_texture || uses_depth_texture || uses_normal_texture;
	bool has_base_alpha =
		(uses_alpha && (!uses_alpha_clip || uses_alpha_antialiasing)) || has_read_screen_alpha;
	bool has_alpha = has_base_alpha || uses_blend_alpha;

	return !has_alpha || (uses_depth_prepass_alpha && !(depth_draw == DEPTH_DRAW_DISABLED ||
														  depth_test != DEPTH_TEST_ENABLED));
}

RenderingServerTypes::ShaderNativeSourceCode
SceneShaderForwardClustered::ShaderData::get_native_source_code() const
{
	if (version.is_valid()) {
		return SceneShaderForwardClustered::data->shader.version_get_native_source_code(
			version);
	}
	else {
		return RenderingServerTypes::ShaderNativeSourceCode();
	}
}

Pair<ShaderRD*, RID> SceneShaderForwardClustered::ShaderData::get_native_shader_and_version() const
{
	if (version.is_valid()) {
		return {&SceneShaderForwardClustered::data->shader, version};
	}
	else {
		return {};
	}
}

uint16_t SceneShaderForwardClustered::ShaderData::_get_shader_version(
	PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader) const
{
	uint32_t ubershader_base = p_ubershader ? ShaderVersion::SHADER_VERSION_COLOR_PASS : 0;
	switch (p_pipeline_version) {
	case PIPELINE_VERSION_DEPTH_PASS:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS + ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_DP:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_DP + ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS + ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI +
			   ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_MULTIVIEW:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_MULTIVIEW + ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW +
			   ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW:
		return ShaderVersion::
				   SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW +
			   ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_MATERIAL:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL + ubershader_base;
	case PIPELINE_VERSION_DEPTH_PASS_WITH_SDF:
		return ShaderVersion::SHADER_VERSION_DEPTH_PASS_WITH_SDF + ubershader_base;
	case PIPELINE_VERSION_COLOR_PASS: {
		int shader_flags = 0;

		if (p_ubershader) {
			shader_flags |= SHADER_COLOR_PASS_FLAG_UBERSHADER;
		}

		if (p_color_pass_flags & PIPELINE_COLOR_PASS_FLAG_SEPARATE_SPECULAR) {
			shader_flags |= SHADER_COLOR_PASS_FLAG_SEPARATE_SPECULAR;
		}

		if (p_color_pass_flags & PIPELINE_COLOR_PASS_FLAG_MOTION_VECTORS) {
			shader_flags |= SHADER_COLOR_PASS_FLAG_MOTION_VECTORS;
		}

		if (p_color_pass_flags & PIPELINE_COLOR_PASS_FLAG_LIGHTMAP) {
			shader_flags |= SHADER_COLOR_PASS_FLAG_LIGHTMAP;
		}

		if (p_color_pass_flags & PIPELINE_COLOR_PASS_FLAG_MULTIVIEW) {
			shader_flags |= SHADER_COLOR_PASS_FLAG_MULTIVIEW;
		}

		return ShaderVersion::SHADER_VERSION_COLOR_PASS * 2 + shader_flags;
	} break;
	default: {
		DEV_ASSERT(false && "Unknown pipeline version.");
		return 0;
	} break;
	}
}

void SceneShaderForwardClustered::ShaderData::_create_pipeline(PipelineKey p_pipeline_key)
{
#if PRINT_PIPELINE_COMPILATION_KEYS
	print_line("HASH:", p_pipeline_key.hash(), "VERSION:", version,
		"VERTEX:", p_pipeline_key.vertex_format_id,
		"FRAMEBUFFER:", p_pipeline_key.framebuffer_format_id, "CULL:", p_pipeline_key.cull_mode,
		"PRIMITIVE:", p_pipeline_key.primitive_type, "VERSION:", p_pipeline_key.version,
		"PASS FLAGS:", p_pipeline_key.color_pass_flags,
		"SPEC PACKED #0:", p_pipeline_key.shader_specialization.packed_0,
		"WIREFRAME:", p_pipeline_key.wireframe);
#endif

	// Color pass -> attachment 0: Color/Diffuse, attachment 1: Separate Specular, attachment 2:
	// Motion Vectors
	RDC::PipelineColorBlendState::Attachment blend_attachment =
		blend_mode_to_blend_attachment(BlendMode(blend_mode));
	RDC::PipelineColorBlendState blend_state_color_blend;
	blend_state_color_blend.attachments = {blend_attachment,
		RDC::PipelineColorBlendState::Attachment(), RDC::PipelineColorBlendState::Attachment()};
	RDC::PipelineColorBlendState blend_state_color_opaque =
		RDC::PipelineColorBlendState::create_disabled(3);
	RDC::PipelineColorBlendState blend_state_depth_normal_roughness =
		RDC::PipelineColorBlendState::create_disabled(1);
	RDC::PipelineColorBlendState blend_state_depth_normal_roughness_giprobe =
		RDC::PipelineColorBlendState::create_disabled(2);

	RDC::PipelineDepthStencilState depth_stencil_state;

	if (depth_test != DEPTH_TEST_DISABLED) {
		depth_stencil_state.enable_depth_test = true;
		depth_stencil_state.enable_depth_write = depth_draw != DEPTH_DRAW_DISABLED ? true : false;
		depth_stencil_state.depth_compare_operator = RDC::COMPARE_OP_GREATER_OR_EQUAL;

		if (depth_test == DEPTH_TEST_ENABLED_INVERTED) {
			depth_stencil_state.depth_compare_operator = RDC::COMPARE_OP_LESS;
		}
	}

	bool use_stencil = stencil_enabled && p_pipeline_key.version == PIPELINE_VERSION_COLOR_PASS;
	depth_stencil_state.enable_stencil = use_stencil;
	if (use_stencil) {
		static const RDC::CompareOperator stencil_compare_rd_table[STENCIL_COMPARE_MAX] = {
			RDC::COMPARE_OP_LESS,
			RDC::COMPARE_OP_EQUAL,
			RDC::COMPARE_OP_LESS_OR_EQUAL,
			RDC::COMPARE_OP_GREATER,
			RDC::COMPARE_OP_NOT_EQUAL,
			RDC::COMPARE_OP_GREATER_OR_EQUAL,
			RDC::COMPARE_OP_ALWAYS,
		};

		uint32_t stencil_mask = 255;

		RDC::PipelineDepthStencilState::StencilOperationState op = RDC::PipelineDepthStencilState::make_stencil_op_state();
		std::get<0>(op) = RDC::STENCIL_OP_KEEP;
		std::get<1>(op) = RDC::STENCIL_OP_KEEP;
		std::get<2>(op) = RDC::STENCIL_OP_KEEP;
		std::get<3>(op) = stencil_compare_rd_table[stencil_compare];
		std::get<4>(op) = 0;
		std::get<5>(op) = 0;
		std::get<6>(op) = stencil_reference;

		if (stencil_flags & STENCIL_FLAG_READ) {
			std::get<4>(op) = stencil_mask;
		}

		if (stencil_flags & STENCIL_FLAG_WRITE) {
			std::get<1>(op) = RDC::STENCIL_OP_REPLACE;
			std::get<5>(op) = stencil_mask;
		}

		if (stencil_flags & STENCIL_FLAG_WRITE_DEPTH_FAIL) {
			std::get<2>(op) = RDC::STENCIL_OP_REPLACE;
			std::get<5>(op) = stencil_mask;
		}

		depth_stencil_state.front_op = op;
		depth_stencil_state.back_op = op;
	}

	bool depth_pre_pass_enabled =
		bool(GLOBAL_GET_CACHED(bool, "rendering/driver/depth_prepass/enable"));

	RDC::RenderPrimitive primitive_rd_table[RSE::PRIMITIVE_MAX] = {
		RDC::RENDER_PRIMITIVE_POINTS,
		RDC::RENDER_PRIMITIVE_LINES,
		RDC::RENDER_PRIMITIVE_LINESTRIPS,
		RDC::RENDER_PRIMITIVE_TRIANGLES,
		RDC::RENDER_PRIMITIVE_TRIANGLE_STRIPS,
	};

	bool emulate_point_size_flag =
		uses_point_size && SceneShaderForwardClustered::data->emulate_point_size;

	RDC::RenderPrimitive primitive_rd;
	if (uses_point_size) {
		primitive_rd =
			emulate_point_size_flag ? RDC::RENDER_PRIMITIVE_TRIANGLES : RDC::RENDER_PRIMITIVE_POINTS;
	}
	else {
		primitive_rd = primitive_rd_table[p_pipeline_key.primitive_type];
	}

	RDC::PipelineRasterizationState raster_state;
	raster_state.cull_mode = p_pipeline_key.cull_mode;
	raster_state.wireframe = wireframe || p_pipeline_key.wireframe;

	RDC::PipelineMultisampleState multisample_state;
	std::get<0>(multisample_state) = RD::framebuffer_format_get_texture_samples(
		p_pipeline_key.framebuffer_format_id, 0);

	RDC::PipelineColorBlendState blend_state;
	if (p_pipeline_key.version == PIPELINE_VERSION_COLOR_PASS) {
		if (p_pipeline_key.color_pass_flags & PIPELINE_COLOR_PASS_FLAG_TRANSPARENT) {
			if (alpha_antialiasing_mode == ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE) {
				std::get<4>(multisample_state) = true;
			}
			else if (alpha_antialiasing_mode == ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE) {
				std::get<4>(multisample_state) = true;
				std::get<5>(multisample_state) = true;
			}

			blend_state = blend_state_color_blend;

			if (depth_draw == DEPTH_DRAW_OPAQUE) {
				depth_stencil_state.enable_depth_write = false; // alpha does not draw depth
			}
		}
		else {
			blend_state = blend_state_color_opaque;

			if (depth_pre_pass_enabled) {
				// We already have a depth from the depth pre-pass, there is no need to write it
				// again. In addition we can use COMPARE_OP_EQUAL instead of
				// COMPARE_OP_LESS_OR_EQUAL. This way we can use the early depth test to discard
				// transparent fragments before the fragment shader even starts.
				depth_stencil_state.depth_compare_operator = RDC::COMPARE_OP_EQUAL;
				depth_stencil_state.enable_depth_write = false;
			}
		}
	}
	else {
		switch (p_pipeline_key.version) {
		case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS:
		case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW:
			blend_state = blend_state_depth_normal_roughness;
			break;
		case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI:
		case PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW:
			blend_state = blend_state_depth_normal_roughness_giprobe;
			break;
		case PIPELINE_VERSION_DEPTH_PASS_WITH_MATERIAL:
			// Writes to normal and roughness in opaque way.
			blend_state = RDC::PipelineColorBlendState::create_disabled(5);
			break;
		case PIPELINE_VERSION_DEPTH_PASS:
		case PIPELINE_VERSION_DEPTH_PASS_DP:
		case PIPELINE_VERSION_DEPTH_PASS_MULTIVIEW:
		case PIPELINE_VERSION_DEPTH_PASS_WITH_SDF:
		default:
			break;
		}
	}

	// Convert the specialization from the key to pipeline specialization constants.
	Vector<RDC::PipelineSpecializationConstant> specialization_constants;
	RDC::PipelineSpecializationConstant sc;
	sc.constant_id = 0;
	sc.int_value = p_pipeline_key.shader_specialization.packed_0;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT;
	specialization_constants.push_back(sc);

	sc.constant_id = 1;
	sc.int_value = p_pipeline_key.shader_specialization.packed_1;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT;
	specialization_constants.push_back(sc);

	sc = {}; // Sanitize value bits. "bool_value" only assigns 8 bits and keeps the remaining bits
			 // intact.
	sc.constant_id = 2;
	sc.bool_value = emulate_point_size_flag;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_BOOL;
	specialization_constants.push_back(sc);

	RID shader_rid = get_shader_variant(
		p_pipeline_key.version, p_pipeline_key.color_pass_flags, p_pipeline_key.ubershader);
	ERR_FAIL_COND(shader_rid.is_null());

	RID pipeline = RD::render_pipeline_create(shader_rid,
		p_pipeline_key.framebuffer_format_id, p_pipeline_key.vertex_format_id, primitive_rd,
		raster_state, multisample_state, depth_stencil_state, blend_state, 0, 0,
		specialization_constants);
	ERR_FAIL_COND(pipeline.is_null());

	pipeline_hash_map.add_compiled_pipeline(p_pipeline_key.hash(), pipeline);
}

RDC::PolygonCullMode SceneShaderForwardClustered::ShaderData::get_cull_mode_from_cull_variant(
	CullVariant p_cull_variant)
{
	const RDC::PolygonCullMode cull_mode_rd_table[CULL_VARIANT_MAX][3] = {
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_FRONT, RDC::POLYGON_CULL_BACK},
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_BACK, RDC::POLYGON_CULL_FRONT},
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_DISABLED}};

	return cull_mode_rd_table[p_cull_variant][cull_mode];
}

void SceneShaderForwardClustered::ShaderData::_clear_vertex_input_mask_cache()
{
	for (uint32_t i = 0; i < VERTEX_INPUT_MASKS_SIZE; i++) {
		vertex_input_masks[i].store(0);
	}
}

RID SceneShaderForwardClustered::ShaderData::get_shader_variant(
	PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader) const
{
	return _get_shader_variant(
		_get_shader_version(p_pipeline_version, p_color_pass_flags, p_ubershader));
}

uint64_t SceneShaderForwardClustered::ShaderData::get_vertex_input_mask(
	PipelineVersion p_pipeline_version, uint32_t p_color_pass_flags, bool p_ubershader)
{
	// Vertex input masks require knowledge of the shader. Since querying the shader can be
	// expensive due to high contention and the necessary mutex, we cache the result instead.
	uint16_t shader_version =
		_get_shader_version(p_pipeline_version, p_color_pass_flags, p_ubershader);
	uint64_t input_mask = vertex_input_masks[shader_version].load(std::memory_order_relaxed);
	if (input_mask == 0) {
		RID shader_rid = _get_shader_variant(shader_version);
		ERR_FAIL_COND_V(shader_rid.is_null(), 0);

		input_mask = RD::shader_get_vertex_input_attribute_mask(shader_rid);
		vertex_input_masks[shader_version].store(input_mask, std::memory_order_relaxed);
	}

	return input_mask;
}

bool SceneShaderForwardClustered::ShaderData::is_valid() const
{
	if (version.is_valid()) {
		ERR_FAIL_NULL_V(SceneShaderForwardClustered::data, false);
		return SceneShaderForwardClustered::data->shader.version_is_valid(version);
	}
	else {
		return false;
	}
}

SceneShaderForwardClustered::ShaderData::ShaderData() : shader_list_element(this)
{
	pipeline_hash_map.set_creation_object_and_function(this, &ShaderData::_create_pipeline);
	pipeline_hash_map.set_compilations(
		SceneShaderForwardClustered::data->pipeline_compilations,
		&SceneShaderForwardClustered::shader_mutex);
}

RendererRD::MaterialStorage::ShaderData* SceneShaderForwardClustered::_create_shader_func()
{
	MutexLock lock(SceneShaderForwardClustered::shader_mutex);
	ShaderData* shader_data = memnew(ShaderData);
	data->shader_list.add(&shader_data->shader_list_element);
	return shader_data;
}

RendererRD::MaterialStorage::MaterialData* SceneShaderForwardClustered::_create_material_func(
	ShaderData* p_shader)
{
	MaterialData* material_data = memnew(MaterialData);
	material_data->shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

void SceneShaderForwardClustered::initialize(const String& p_defines)
{
	if (!data) {
		data = memnew(Data);
	}
	if (!p_defines.is_empty()) {
		init(p_defines);
	}
}

void SceneShaderForwardClustered::finalize()
{
	if (!data) {
		return;
	}
	RD::free_rid(data->default_vec4_xform_buffer);
	RD::free_rid(data->shadow_sampler);

	RendererRD::MaterialStorage::shader_free(data->overdraw_material_shader);
	RendererRD::MaterialStorage::shader_free(data->default_shader);
	RendererRD::MaterialStorage::shader_free(data->debug_shadow_splits_material_shader);

	RendererRD::MaterialStorage::material_free(data->overdraw_material);
	RendererRD::MaterialStorage::material_free(data->default_material);
	RendererRD::MaterialStorage::material_free(data->debug_shadow_splits_material);

	memdelete(data);
	data = nullptr;
}

void SceneShaderForwardClustered::init(const String p_defines)
{
	if (!data) {
		data = memnew(Data);
	}
	data->emulate_point_size = !RD::has_feature(RDC::SUPPORTS_POINT_SIZE);

	{
		Vector<ShaderRD::VariantDefine> shader_versions;
		for (uint32_t ubershader = 0; ubershader < 2; ubershader++) {
			const String base_define = ubershader ? "\n#define UBERSHADER\n" : "";
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_BASE,
				base_define + "\n#define MODE_RENDER_DEPTH\n", true)); // SHADER_VERSION_DEPTH_PASS
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_BASE,
				base_define + "\n#define MODE_RENDER_DEPTH\n#define MODE_DUAL_PARABOLOID\n",
				true)); // SHADER_VERSION_DEPTH_PASS_DP
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_BASE,
				base_define + "\n#define MODE_RENDER_DEPTH\n#define MODE_RENDER_NORMAL_ROUGHNESS\n",
				true)); // SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_ADVANCED,
				base_define + "\n#define MODE_RENDER_DEPTH\n#define "
							  "MODE_RENDER_NORMAL_ROUGHNESS\n#define MODE_RENDER_VOXEL_GI\n",
				false)); // SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_MULTIVIEW,
				base_define + "\n#define USE_MULTIVIEW\n#define MODE_RENDER_DEPTH\n",
				false)); // SHADER_VERSION_DEPTH_PASS_MULTIVIEW
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_MULTIVIEW,
				base_define + "\n#define USE_MULTIVIEW\n#define MODE_RENDER_DEPTH\n#define "
							  "MODE_RENDER_NORMAL_ROUGHNESS\n",
				false)); // SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_ADVANCED_MULTIVIEW,
				base_define + "\n#define USE_MULTIVIEW\n#define MODE_RENDER_DEPTH\n#define "
							  "MODE_RENDER_NORMAL_ROUGHNESS\n#define MODE_RENDER_VOXEL_GI\n",
				false)); // SHADER_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_ADVANCED,
				base_define + "\n#define MODE_RENDER_DEPTH\n#define MODE_RENDER_MATERIAL\n",
				false)); // SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL
			shader_versions.push_back(ShaderRD::make_variant_define(SHADER_GROUP_ADVANCED,
				base_define + "\n#define MODE_RENDER_DEPTH\n#define MODE_RENDER_SDF\n",
				false)); // SHADER_VERSION_DEPTH_PASS_WITH_SDF
		}

		Vector<String> color_pass_flags = {
			"\n#define UBERSHADER\n",			  // SHADER_COLOR_PASS_FLAG_UBERSHADER
			"\n#define MODE_SEPARATE_SPECULAR\n", // SHADER_COLOR_PASS_FLAG_SEPARATE_SPECULAR
			"\n#define USE_LIGHTMAP\n",			  // SHADER_COLOR_PASS_FLAG_LIGHTMAP
			"\n#define USE_MULTIVIEW\n",		  // SHADER_COLOR_PASS_FLAG_MULTIVIEW
			"\n#define MOTION_VECTORS\n",		  // SHADER_COLOR_PASS_FLAG_MOTION_VECTORS
		};

		for (int i = 0; i < SHADER_COLOR_PASS_FLAG_COUNT; i++) {
			String version = "";
			for (int j = 0; (1 << j) < SHADER_COLOR_PASS_FLAG_COUNT; j += 1) {
				if ((1 << j) & i) {
					version += color_pass_flags[j];
				}
			}

			// Assign a group based on what features this pass contains.
			ShaderGroup group = SHADER_GROUP_BASE;
			bool advanced_group = (i & SHADER_COLOR_PASS_FLAG_SEPARATE_SPECULAR) ||
								  (i & SHADER_COLOR_PASS_FLAG_LIGHTMAP) ||
								  (i & SHADER_COLOR_PASS_FLAG_MOTION_VECTORS);
			bool multiview_group = i & SHADER_COLOR_PASS_FLAG_MULTIVIEW;
			if (advanced_group && multiview_group) {
				group = SHADER_GROUP_ADVANCED_MULTIVIEW;
			}
			else if (advanced_group) {
				group = SHADER_GROUP_ADVANCED;
			}
			else if (multiview_group) {
				group = SHADER_GROUP_MULTIVIEW;
			}

			shader_versions.push_back(ShaderRD::make_variant_define(group, version, false));
		}

		Vector<uint64_t> dynamic_buffers;
		dynamic_buffers.push_back(
			ShaderRD::encode_dynamic_buffer(RenderForwardClustered::RENDER_PASS_UNIFORM_SET, 2));
		data->shader.initialize(
			shader_versions, p_defines, Vector<RD::PipelineImmutableSampler>(), dynamic_buffers);

		if (RendererCompositorRD::is_xr_enabled()) {
			data->shader.enable_group(SHADER_GROUP_MULTIVIEW);
		}
	}

	RendererRD::MaterialStorage::shader_set_data_request_function(
		RendererRD::MaterialStorage::SHADER_TYPE_3D, _create_shader_funcs);
	RendererRD::MaterialStorage::material_set_data_request_function(
		RendererRD::MaterialStorage::SHADER_TYPE_3D, _create_material_funcs);

	{
		// shader compiler
		ShaderCompiler::DefaultIdentifierActions actions = ShaderCompiler::make_default_identifier_actions();

		std::get<0>(actions)["MODEL_MATRIX"] = "read_model_matrix";
		std::get<0>(actions)["MODEL_NORMAL_MATRIX"] = "model_normal_matrix";
		std::get<0>(actions)["VIEW_MATRIX"] = "read_view_matrix";
		std::get<0>(actions)["INV_VIEW_MATRIX"] = "inv_view_matrix";
		std::get<0>(actions)["PROJECTION_MATRIX"] = "projection_matrix";
		std::get<0>(actions)["INV_PROJECTION_MATRIX"] = "inv_projection_matrix";
		std::get<0>(actions)["MODELVIEW_MATRIX"] = "modelview";
		std::get<0>(actions)["MODELVIEW_NORMAL_MATRIX"] = "modelview_normal";
		std::get<0>(actions)["MAIN_CAM_INV_VIEW_MATRIX"] = "scene_data.main_cam_inv_view_matrix";

		std::get<0>(actions)["VERTEX"] = "vertex";
		std::get<0>(actions)["NORMAL"] = "normal_highp";
		std::get<0>(actions)["TANGENT"] = "tangent";
		std::get<0>(actions)["BINORMAL"] = "binormal";
		std::get<0>(actions)["POSITION"] = "position";
		std::get<0>(actions)["UV"] = "uv_interp";
		std::get<0>(actions)["UV2"] = "uv2_interp";
		std::get<0>(actions)["COLOR"] = "color_interp";
		std::get<0>(actions)["POINT_SIZE"] = "point_size";
		std::get<0>(actions)["INSTANCE_ID"] = "INSTANCE_INDEX";
		std::get<0>(actions)["VERTEX_ID"] = "VERTEX_INDEX";
		std::get<0>(actions)["Z_CLIP_SCALE"] = "z_clip_scale";

		std::get<0>(actions)["ALPHA_SCISSOR_THRESHOLD"] = "alpha_scissor_threshold";
		std::get<0>(actions)["ALPHA_HASH_SCALE"] = "alpha_hash_scale";
		std::get<0>(actions)["ALPHA_ANTIALIASING_EDGE"] = "alpha_antialiasing_edge";
		std::get<0>(actions)["ALPHA_TEXTURE_COORDINATE"] = "alpha_texture_coordinate";

		// builtins

		std::get<0>(actions)["TIME"] = "global_time";
		std::get<0>(actions)["EXPOSURE"] =
			"(1.0 / scene_data_block.data.emissive_exposure_normalization)";
		std::get<0>(actions)["PI"] = String::num(Math::PI);
		std::get<0>(actions)["TAU"] = String::num(Math::TAU);
		std::get<0>(actions)["E"] = String::num(Math::E);
		std::get<0>(actions)["OUTPUT_IS_SRGB"] = "SHADER_IS_SRGB";
		std::get<0>(actions)["CLIP_SPACE_FAR"] = "SHADER_SPACE_FAR";
		std::get<0>(actions)["IN_SHADOW_PASS"] =
			"bool(scene_data_block.data.flags & SCENE_DATA_FLAGS_IN_SHADOW_PASS)";
		std::get<0>(actions)["VIEWPORT_SIZE"] = "read_viewport_size";

		std::get<0>(actions)["FRAGCOORD"] = "gl_FragCoord";
		std::get<0>(actions)["FRONT_FACING"] = "gl_FrontFacing";
		std::get<0>(actions)["NORMAL_MAP"] = "normal_map";
		std::get<0>(actions)["NORMAL_MAP_DEPTH"] = "normal_map_depth";
		std::get<0>(actions)["BENT_NORMAL_MAP"] = "bent_normal_map";
		std::get<0>(actions)["ALBEDO"] = "albedo_highp";
		std::get<0>(actions)["ALPHA"] = "alpha_highp";
		std::get<0>(actions)["PREMUL_ALPHA_FACTOR"] = "premul_alpha";
		std::get<0>(actions)["METALLIC"] = "metallic_highp";
		std::get<0>(actions)["SPECULAR"] = "specular";
		std::get<0>(actions)["ROUGHNESS"] = "roughness_highp";
		std::get<0>(actions)["RIM"] = "rim";
		std::get<0>(actions)["RIM_TINT"] = "rim_tint";
		std::get<0>(actions)["CLEARCOAT"] = "clearcoat";
		std::get<0>(actions)["CLEARCOAT_ROUGHNESS"] = "clearcoat_roughness";
		std::get<0>(actions)["ANISOTROPY"] = "anisotropy";
		std::get<0>(actions)["ANISOTROPY_FLOW"] = "anisotropy_flow";
		std::get<0>(actions)["SSS_STRENGTH"] = "sss_strength";
		std::get<0>(actions)["SSS_TRANSMITTANCE_COLOR"] = "transmittance_color";
		std::get<0>(actions)["SSS_TRANSMITTANCE_DEPTH"] = "transmittance_depth";
		std::get<0>(actions)["SSS_TRANSMITTANCE_BOOST"] = "transmittance_boost";
		std::get<0>(actions)["BACKLIGHT"] = "backlight";
		std::get<0>(actions)["AO"] = "ao";
		std::get<0>(actions)["AO_LIGHT_AFFECT"] = "ao_light_affect";
		std::get<0>(actions)["EMISSION"] = "emission";
		std::get<0>(actions)["POINT_COORD"] = "point_coord";
		std::get<0>(actions)["INSTANCE_CUSTOM"] = "instance_custom";
		std::get<0>(actions)["SCREEN_UV"] = "screen_uv";
		std::get<0>(actions)["DEPTH"] = "gl_FragDepth";
		std::get<0>(actions)["FOG"] = "fog";
		std::get<0>(actions)["RADIANCE"] = "custom_radiance";
		std::get<0>(actions)["IRRADIANCE"] = "custom_irradiance";
		std::get<0>(actions)["BONE_INDICES"] = "bone_attrib";
		std::get<0>(actions)["BONE_WEIGHTS"] = "weight_attrib";
		std::get<0>(actions)["CUSTOM0"] = "custom0_attrib";
		std::get<0>(actions)["CUSTOM1"] = "custom1_attrib";
		std::get<0>(actions)["CUSTOM2"] = "custom2_attrib";
		std::get<0>(actions)["CUSTOM3"] = "custom3_attrib";
		std::get<0>(actions)["LIGHT_VERTEX"] = "light_vertex";

		std::get<0>(actions)["NODE_POSITION_WORLD"] = "read_model_matrix[3].xyz";
		std::get<0>(actions)["CAMERA_POSITION_WORLD"] = "inv_view_matrix[3].xyz";
		std::get<0>(actions)["CAMERA_DIRECTION_WORLD"] = "inv_view_matrix[2].xyz";
		std::get<0>(actions)["CAMERA_VISIBLE_LAYERS"] = "scene_data.camera_visible_layers";
		std::get<0>(actions)["NODE_POSITION_VIEW"] = "(read_view_matrix * read_model_matrix)[3].xyz";

		std::get<0>(actions)["IS_MULTIVIEW"] = "OUTPUT_IS_MULTIVIEW";
		std::get<0>(actions)["VIEW_INDEX"] = "ViewIndex";
		std::get<0>(actions)["VIEW_MONO_LEFT"] = "0";
		std::get<0>(actions)["VIEW_RIGHT"] = "1";
		std::get<0>(actions)["EYE_OFFSET"] = "eye_offset";

		// for light
		std::get<0>(actions)["VIEW"] = "view_highp";
		std::get<0>(actions)["SPECULAR_AMOUNT"] = "specular_amount_highp";
		std::get<0>(actions)["LIGHT_COLOR"] = "light_color_highp";
		std::get<0>(actions)["LIGHT_IS_DIRECTIONAL"] = "is_directional";
		std::get<0>(actions)["LIGHT_IS_AREA"] = "is_area";
		std::get<0>(actions)["LIGHT_AREA_DIFFUSE_MULTIPLIER"] = "area_diffuse";
		std::get<0>(actions)["LIGHT_AREA_SPECULAR_MULTIPLIER"] = "area_specular";
		std::get<0>(actions)["LIGHT"] = "light_highp";
		std::get<0>(actions)["ATTENUATION"] = "attenuation_highp";
		std::get<0>(actions)["DIFFUSE_LIGHT"] = "diffuse_light_highp";
		std::get<0>(actions)["SPECULAR_LIGHT"] = "specular_light_highp";

		std::get<2>(actions)["NORMAL"] = "#define NORMAL_USED\n";
		std::get<2>(actions)["TANGENT"] = "#define TANGENT_USED\n";
		std::get<2>(actions)["BINORMAL"] = "@TANGENT";
		std::get<2>(actions)["RIM"] = "#define LIGHT_RIM_USED\n";
		std::get<2>(actions)["RIM_TINT"] = "@RIM";
		std::get<2>(actions)["CLEARCOAT"] = "#define LIGHT_CLEARCOAT_USED\n";
		std::get<2>(actions)["CLEARCOAT_ROUGHNESS"] = "@CLEARCOAT";
		std::get<2>(actions)["ANISOTROPY"] = "#define LIGHT_ANISOTROPY_USED\n";
		std::get<2>(actions)["ANISOTROPY_FLOW"] = "@ANISOTROPY";
		std::get<2>(actions)["AO"] = "#define AO_USED\n";
		std::get<2>(actions)["AO_LIGHT_AFFECT"] = "#define AO_USED\n";
		std::get<2>(actions)["UV"] = "#define UV_USED\n";
		std::get<2>(actions)["UV2"] = "#define UV2_USED\n";
		std::get<2>(actions)["BONE_INDICES"] = "#define BONES_USED\n";
		std::get<2>(actions)["BONE_WEIGHTS"] = "#define WEIGHTS_USED\n";
		std::get<2>(actions)["CUSTOM0"] = "#define CUSTOM0_USED\n";
		std::get<2>(actions)["CUSTOM1"] = "#define CUSTOM1_USED\n";
		std::get<2>(actions)["CUSTOM2"] = "#define CUSTOM2_USED\n";
		std::get<2>(actions)["CUSTOM3"] = "#define CUSTOM3_USED\n";
		std::get<2>(actions)["NORMAL_MAP"] = "#define NORMAL_MAP_USED\n";
		std::get<2>(actions)["NORMAL_MAP_DEPTH"] = "@NORMAL_MAP";
		std::get<2>(actions)["BENT_NORMAL_MAP"] = "#define BENT_NORMAL_MAP_USED\n";
		std::get<2>(actions)["COLOR"] = "#define COLOR_USED\n";
		std::get<2>(actions)["INSTANCE_CUSTOM"] = "#define ENABLE_INSTANCE_CUSTOM\n";
		std::get<2>(actions)["POSITION"] = "#define OVERRIDE_POSITION\n";
		std::get<2>(actions)["LIGHT_VERTEX"] = "#define LIGHT_VERTEX_USED\n";
		std::get<2>(actions)["Z_CLIP_SCALE"] = "#define Z_CLIP_SCALE_USED\n";
		std::get<2>(actions)["LIGHT_AREA_DIFFUSE_MULTIPLIER"] = "#define AREA_LIGHT_CODE_USED\n";
		std::get<2>(actions)["LIGHT_AREA_SPECULAR_MULTIPLIER"] = "@LIGHT_AREA_DIFFUSE_MULTIPLIER";
		std::get<2>(actions)["LIGHT_IS_AREA"] = "@LIGHT_AREA_DIFFUSE_MULTIPLIER";

		std::get<2>(actions)["ALPHA_SCISSOR_THRESHOLD"] = "#define ALPHA_SCISSOR_USED\n";
		std::get<2>(actions)["ALPHA_HASH_SCALE"] = "#define ALPHA_HASH_USED\n";
		std::get<2>(actions)["ALPHA_ANTIALIASING_EDGE"] = "#define ALPHA_ANTIALIASING_EDGE_USED\n";
		std::get<2>(actions)["ALPHA_TEXTURE_COORDINATE"] = "@ALPHA_ANTIALIASING_EDGE";
		std::get<2>(actions)["PREMUL_ALPHA_FACTOR"] = "#define PREMUL_ALPHA_USED\n";

		std::get<2>(actions)["SSS_STRENGTH"] = "#define ENABLE_SSS\n";
		std::get<2>(actions)["SSS_TRANSMITTANCE_DEPTH"] = "#define ENABLE_TRANSMITTANCE\n";
		std::get<2>(actions)["BACKLIGHT"] = "#define LIGHT_BACKLIGHT_USED\n";
		std::get<2>(actions)["SCREEN_UV"] = "#define SCREEN_UV_USED\n";

		std::get<2>(actions)["FOG"] = "#define CUSTOM_FOG_USED\n";
		std::get<2>(actions)["RADIANCE"] = "#define CUSTOM_RADIANCE_USED\n";
		std::get<2>(actions)["IRRADIANCE"] = "#define CUSTOM_IRRADIANCE_USED\n";

		std::get<2>(actions)["MODEL_MATRIX"] = "#define MODEL_MATRIX_USED\n";

		std::get<2>(actions)["POINT_SIZE"] = "#define POINT_SIZE_USED\n";
		std::get<2>(actions)["POINT_COORD"] = "#define POINT_COORD_USED\n";

		std::get<1>(actions)["skip_vertex_transform"] = "#define SKIP_TRANSFORM_USED\n";
		std::get<1>(actions)["world_vertex_coords"] = "#define VERTEX_WORLD_COORDS_USED\n";
		std::get<1>(actions)["ensure_correct_normals"] = "#define ENSURE_CORRECT_NORMALS\n";
		std::get<1>(actions)["cull_front"] = "#define DO_SIDE_CHECK\n";
		std::get<1>(actions)["cull_disabled"] = "#define DO_SIDE_CHECK\n";
		std::get<1>(actions)["particle_trails"] = "#define USE_PARTICLE_TRAILS\n";
		std::get<1>(actions)["depth_prepass_alpha"] = "#define USE_OPAQUE_PREPASS\n";

		std::get<1>(actions)["diffuse_lambert_wrap"] = "#define DIFFUSE_LAMBERT_WRAP\n";
		std::get<1>(actions)["diffuse_toon"] = "#define DIFFUSE_TOON\n";

		std::get<1>(actions)["sss_mode_skin"] = "#define SSS_MODE_SKIN\n";

		std::get<1>(actions)["specular_schlick_ggx"] = "#define SPECULAR_SCHLICK_GGX\n";

		std::get<1>(actions)["specular_toon"] = "#define SPECULAR_TOON\n";
		std::get<1>(actions)["specular_disabled"] = "#define SPECULAR_DISABLED\n";
		std::get<1>(actions)["shadows_disabled"] = "#define SHADOWS_DISABLED\n";
		std::get<1>(actions)["ambient_light_disabled"] = "#define AMBIENT_LIGHT_DISABLED\n";
		std::get<1>(actions)["shadow_to_opacity"] = "#define USE_SHADOW_TO_OPACITY\n";
		std::get<1>(actions)["unshaded"] = "#define MODE_UNSHADED\n";

		std::get<1>(actions)["debug_shadow_splits"] = "#define DEBUG_DRAW_PSSM_SPLITS\n";
		std::get<1>(actions)["fog_disabled"] = "#define FOG_DISABLED\n";

		std::get<1>(actions)["specular_occlusion_disabled"] =
			"#define SPECULAR_OCCLUSION_DISABLED\n";

		std::get<6>(actions) = 1;
		std::get<7>(actions) = RenderForwardClustered::MATERIAL_UNIFORM_SET;
		std::get<8>(actions) = "material.";
		std::get<11>(actions) = 15;

		std::get<4>(actions) = ShaderLanguage::FILTER_LINEAR_MIPMAP;
		std::get<5>(actions) = ShaderLanguage::REPEAT_ENABLE;
		std::get<9>(actions) = "global_shader_uniforms.data";
		std::get<10>(actions) =
			"instances.data[instance_index_interp].instance_uniforms_ofs";

		std::get<13>(actions) = true;

		data->compiler.initialize(actions);
	}

	{
		// default material and shader
		data->default_shader = RendererRD::MaterialStorage::shader_allocate();
		RendererRD::MaterialStorage::shader_initialize(data->default_shader);
		RendererRD::MaterialStorage::shader_set_code(data->default_shader, R"(
// Default 3D material shader (Forward+).

shader_type spatial;

void vertex() {
	ROUGHNESS = 0.8;
}

void fragment() {
	ALBEDO = vec3(0.6);
	ROUGHNESS = 0.8;
	METALLIC = 0.2;
}
)");
		data->default_material = RendererRD::MaterialStorage::material_allocate();
		RendererRD::MaterialStorage::material_initialize(data->default_material);
		RendererRD::MaterialStorage::material_set_shader(data->default_material, data->default_shader);

		MaterialData* md = static_cast<MaterialData*>(RendererRD::MaterialStorage::material_get_data(
			data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		data->default_shader_rd =
			md->shader_data->get_shader_variant(PIPELINE_VERSION_COLOR_PASS, 0, false);

		data->default_material_shader_ptr = md->shader_data;
		data->default_material_uniform_set = md->uniform_set;
	}

	{
		data->overdraw_material_shader = RendererRD::MaterialStorage::shader_allocate();
		RendererRD::MaterialStorage::shader_initialize(data->overdraw_material_shader);
		// Use relatively low opacity so that more "layers" of overlapping objects can be
		// distinguished.
		RendererRD::MaterialStorage::shader_set_code(data->overdraw_material_shader, R"(
// 3D editor Overdraw debug draw mode shader (Forward+).

shader_type spatial;

render_mode blend_add, unshaded, fog_disabled;

void fragment() {
	ALBEDO = vec3(0.4, 0.8, 0.8);
	ALPHA = 0.1;
}
)");
		data->overdraw_material = RendererRD::MaterialStorage::material_allocate();
		RendererRD::MaterialStorage::material_initialize(data->overdraw_material);
		RendererRD::MaterialStorage::material_set_shader(data->overdraw_material, data->overdraw_material_shader);

		MaterialData* md = static_cast<MaterialData*>(RendererRD::MaterialStorage::material_get_data(
			data->overdraw_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		data->overdraw_material_shader_ptr = md->shader_data;
		data->overdraw_material_uniform_set = md->uniform_set;
	}

	{
		data->debug_shadow_splits_material_shader = RendererRD::MaterialStorage::shader_allocate();
		RendererRD::MaterialStorage::shader_initialize(data->debug_shadow_splits_material_shader);
		RendererRD::MaterialStorage::shader_set_code(data->debug_shadow_splits_material_shader, R"(
// 3D debug shadow splits mode shader (Forward+).

shader_type spatial;

render_mode debug_shadow_splits, fog_disabled;

void fragment() {
	ALBEDO = vec3(1.0, 1.0, 1.0);
}
)");
		data->debug_shadow_splits_material = RendererRD::MaterialStorage::material_allocate();
		RendererRD::MaterialStorage::material_initialize(data->debug_shadow_splits_material);
		RendererRD::MaterialStorage::material_set_shader(
			data->debug_shadow_splits_material, data->debug_shadow_splits_material_shader);

		MaterialData* md = static_cast<MaterialData*>(RendererRD::MaterialStorage::material_get_data(
			data->debug_shadow_splits_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		data->debug_shadow_splits_material_shader_ptr = md->shader_data;
		data->debug_shadow_splits_material_uniform_set = md->uniform_set;
	}

	{
		data->default_vec4_xform_buffer = RD::storage_buffer_create(256);
		Vector<RD::Uniform> uniforms;
		RD::Uniform u;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
		u.append_id(data->default_vec4_xform_buffer);
		u.binding = 0;
		uniforms.push_back(u);

		data->default_vec4_xform_uniform_set = RD::uniform_set_create(
			uniforms, data->default_shader_rd, RenderForwardClustered::TRANSFORMS_UNIFORM_SET);
	}

	{
		RDC::SamplerState sampler;
		sampler.mag_filter = RDC::SAMPLER_FILTER_LINEAR;
		sampler.min_filter = RDC::SAMPLER_FILTER_LINEAR;
		sampler.enable_compare = true;
		sampler.compare_op = RDC::COMPARE_OP_GREATER;
		data->shadow_sampler = RD::sampler_create(sampler);
	}
}

void SceneShaderForwardClustered::enable_multiview_shader_group()
{
	data->shader.enable_group(SHADER_GROUP_MULTIVIEW);
}

void SceneShaderForwardClustered::enable_advanced_shader_group(bool p_needs_multiview)
{
	if (p_needs_multiview || RendererCompositorRD::is_xr_enabled()) {
		data->shader.enable_group(SHADER_GROUP_ADVANCED_MULTIVIEW);
	}
	data->shader.enable_group(SHADER_GROUP_ADVANCED);
}

bool SceneShaderForwardClustered::is_multiview_shader_group_enabled()
{
	return data->shader.is_group_enabled(SHADER_GROUP_MULTIVIEW);
}

bool SceneShaderForwardClustered::is_advanced_shader_group_enabled(bool p_multiview)
{
	if (p_multiview) {
		return data->shader.is_group_enabled(SHADER_GROUP_ADVANCED_MULTIVIEW);
	}
	else {
		return data->shader.is_group_enabled(SHADER_GROUP_ADVANCED);
	}
}

uint32_t SceneShaderForwardClustered::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	MutexLock lock(SceneShaderForwardClustered::shader_mutex);
	return data->pipeline_compilations[p_source];
}

RID SceneShaderForwardClustered::get_default_shader_rd(bool p_is_multiview)
{
	RID& shader_rd = p_is_multiview ? data->default_multiview_shader_rd : data->default_shader_rd;

	if (shader_rd.is_null()) {
		ERR_FAIL_COND_V(!data->default_material.is_valid(), RID());

		uint32_t flags = 0;
		if (p_is_multiview) {
			flags |= SHADER_COLOR_PASS_FLAG_MULTIVIEW;
		}

		MaterialData* md = static_cast<MaterialData*>(RendererRD::MaterialStorage::material_get_data(
			data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		shader_rd = md->shader_data->get_shader_variant(PIPELINE_VERSION_COLOR_PASS, flags, false);
	}

	return shader_rd;
}

RID RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData::_get_shader_variant(
	uint16_t p_shader_version) const
{
	if (version.is_valid() && SceneShaderForwardClustered::data) {
		ERR_FAIL_NULL_V(SceneShaderForwardClustered::data, RID());
		return SceneShaderForwardClustered::data->shader.version_get_shader(version, p_shader_version);
	}
	return RID();
}

void RendererSceneRenderImplementation::SceneShaderForwardClustered::set_default_specialization(
	const RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderSpecialization&
		p_specialization)
{
	if (!data) {
		return;
	}
	data->default_specialization = p_specialization;
	for (SelfList<ShaderData>* E = data->shader_list.first(); E; E = E->next()) {
		E->self()->pipeline_hash_map.clear_pipelines();
	}
}

void RendererSceneRenderImplementation::SceneShaderForwardClustered::ShaderData::set_code(
	const String& p_code)
{
	code = p_code;
	valid = false;
	ubo_size = 0;
	uniforms.clear();
	_clear_vertex_input_mask_cache();

	if (code.is_empty()) {
		pipeline_hash_map.clear_pipelines();
		return;
	}

	ShaderCompiler::GeneratedCode gen_code;

	int depth_drawi = DEPTH_DRAW_OPAQUE;
	int cull_modei = RSE::CULL_MODE_BACK;

	blend_mode = BLEND_MODE_MIX;
	depth_test_disabledi = 0;
	depth_test_invertedi = 0;
	alpha_antialiasing_mode = ALPHA_ANTIALIASING_OFF;

	uses_point_size = false;
	uses_alpha = false;
	uses_blend_alpha = false;
	uses_alpha_clip = false;
	uses_alpha_antialiasing = false;
	uses_depth_prepass_alpha = false;
	uses_discard = false;
	uses_roughness = false;
	uses_normal = false;
	uses_tangent = false;
	writes_tangent = false;
	uses_particle_trails = false;
	uses_normal_map = false;
	uses_bent_normal_map = false;
	wireframe = false;

	unshaded = false;
	uses_vertex = false;
	uses_position = false;
	uses_sss = false;
	uses_transmittance = false;
	uses_screen_texture = false;
	uses_depth_texture = false;
	uses_normal_texture = false;
	uses_time = false;
	uses_vertex_time = false;
	uses_fragment_time = false;
	writes_modelview_or_projection = false;
	uses_world_coordinates = false;
	uses_screen_texture_mipmaps = false;
	uses_z_clip_scale = false;

	stencil_enabled = false;
	stencil_flags = 0;
	stencil_compare = STENCIL_COMPARE_LESS;
	stencil_reference = 0;

	int stencil_flagsi = 0;
	int stencil_comparei = STENCIL_COMPARE_LESS;
	int stencil_referencei = -1;

	ShaderCompiler::IdentifierActions actions;
	std::get<6>(actions) = &stencil_referencei;

	std::get<0>(actions)["vertex"] = ShaderCompiler::STAGE_VERTEX;
	std::get<0>(actions)["fragment"] = ShaderCompiler::STAGE_FRAGMENT;
	std::get<0>(actions)["light"] = ShaderCompiler::STAGE_FRAGMENT;

	std::get<1>(actions)["blend_add"] = Pair<int*, int>(&blend_mode, BLEND_MODE_ADD);
	std::get<1>(actions)["blend_mix"] = Pair<int*, int>(&blend_mode, BLEND_MODE_MIX);
	std::get<1>(actions)["blend_sub"] = Pair<int*, int>(&blend_mode, BLEND_MODE_SUB);
	std::get<1>(actions)["blend_mul"] = Pair<int*, int>(&blend_mode, BLEND_MODE_MUL);
	std::get<1>(actions)["blend_premul_alpha"] = Pair<int*, int>(&blend_mode, BLEND_MODE_PREMULTIPLIED_ALPHA);

	std::get<1>(actions)["alpha_to_coverage"] = Pair<int*, int>(&alpha_antialiasing_mode, ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE);
	std::get<1>(actions)["alpha_to_coverage_and_one"] = Pair<int*, int>(&alpha_antialiasing_mode, ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE);

	std::get<1>(actions)["depth_draw_never"] = Pair<int*, int>(&depth_drawi, DEPTH_DRAW_DISABLED);
	std::get<1>(actions)["depth_draw_opaque"] = Pair<int*, int>(&depth_drawi, DEPTH_DRAW_OPAQUE);
	std::get<1>(actions)["depth_draw_always"] = Pair<int*, int>(&depth_drawi, DEPTH_DRAW_ALWAYS);

	std::get<1>(actions)["depth_test_disabled"] = Pair<int*, int>(&depth_test_disabledi, 1);
	std::get<1>(actions)["depth_test_inverted"] = Pair<int*, int>(&depth_test_invertedi, 1);

	std::get<1>(actions)["cull_disabled"] = Pair<int*, int>(&cull_modei, RSE::CULL_MODE_DISABLED);
	std::get<1>(actions)["cull_front"] = Pair<int*, int>(&cull_modei, RSE::CULL_MODE_FRONT);
	std::get<1>(actions)["cull_back"] = Pair<int*, int>(&cull_modei, RSE::CULL_MODE_BACK);

	std::get<2>(actions)["unshaded"] = &unshaded;
	std::get<2>(actions)["wireframe"] = &wireframe;
	std::get<2>(actions)["particle_trails"] = &uses_particle_trails;
	std::get<2>(actions)["world_vertex_coords"] = &uses_world_coordinates;
	std::get<2>(actions)["depth_prepass_alpha"] = &uses_depth_prepass_alpha;

	std::get<3>(actions)["ALPHA"] = &uses_alpha;
	std::get<3>(actions)["ALPHA_SCISSOR_THRESHOLD"] = &uses_alpha_clip;
	std::get<3>(actions)["ALPHA_HASH_SCALE"] = &uses_alpha_clip;
	std::get<3>(actions)["ALPHA_ANTIALIASING_EDGE"] = &uses_alpha_antialiasing;
	std::get<3>(actions)["ALPHA_TEXTURE_COORDINATE"] = &uses_alpha_antialiasing;
	std::get<3>(actions)["ROUGHNESS"] = &uses_roughness;
	std::get<3>(actions)["SSS_STRENGTH"] = &uses_sss;
	std::get<3>(actions)["SSS_TRANSMITTANCE_DEPTH"] = &uses_transmittance;
	std::get<3>(actions)["POINT_SIZE"] = &uses_point_size;
	std::get<3>(actions)["TIME"] = &uses_time;
	std::get<3>(actions)["NORMAL"] = &uses_normal;
	std::get<3>(actions)["NORMAL_MAP"] = &uses_normal_map;
	std::get<3>(actions)["BENT_NORMAL_MAP"] = &uses_bent_normal_map;
	std::get<3>(actions)["TANGENT"] = &uses_tangent;
	std::get<3>(actions)["BINORMAL"] = &uses_tangent;
	std::get<3>(actions)["ANISOTROPY"] = &uses_tangent;
	std::get<3>(actions)["ANISOTROPY_FLOW"] = &uses_tangent;

	std::get<4>(actions)["MODELVIEW_MATRIX"] = &writes_modelview_or_projection;
	std::get<4>(actions)["PROJECTION_MATRIX"] = &writes_modelview_or_projection;
	std::get<4>(actions)["VERTEX"] = &uses_vertex;
	std::get<4>(actions)["POSITION"] = &uses_position;
	std::get<4>(actions)["TANGENT"] = &writes_tangent;
	std::get<4>(actions)["BINORMAL"] = &writes_tangent;
	std::get<4>(actions)["Z_CLIP_SCALE"] = &uses_z_clip_scale;

	std::get<5>(actions)["read"] = Pair<int*, int>(&stencil_flagsi, STENCIL_FLAG_READ);
	std::get<5>(actions)["write"] = Pair<int*, int>(&stencil_flagsi, STENCIL_FLAG_WRITE);
	std::get<5>(actions)["write_depth_fail"] = Pair<int*, int>(&stencil_flagsi, STENCIL_FLAG_WRITE | STENCIL_FLAG_WRITE_DEPTH_FAIL);
	std::get<5>(actions)["compare_less"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_LESS);
	std::get<5>(actions)["compare_equal"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_EQUAL);
	std::get<5>(actions)["compare_less_or_equal"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_LESS_OR_EQUAL);
	std::get<5>(actions)["compare_greater"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_GREATER);
	std::get<5>(actions)["compare_not_equal"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_NOT_EQUAL);
	std::get<5>(actions)["compare_greater_or_equal"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_GREATER_OR_EQUAL);
	std::get<5>(actions)["compare_always"] = Pair<int*, int>(&stencil_comparei, STENCIL_COMPARE_ALWAYS);

	std::get<7>(actions) = &uniforms;

	ERR_FAIL_NULL(SceneShaderForwardClustered::data);
	MutexLock lock(SceneShaderForwardClustered::shader_mutex);

	Error err = SceneShaderForwardClustered::data->compiler.compile(
		RSE::SHADER_SPATIAL, code, &actions, path, gen_code);
	if (err != OK) {
		if (version.is_valid()) {
			SceneShaderForwardClustered::data->shader.version_free(version);
			version = RID();
		}
		ERR_FAIL_MSG("Spatial shader compilation failed.");
	}

	if (version.is_null()) {
		version = SceneShaderForwardClustered::data->shader.version_create(false);
	}

	depth_draw = DepthDraw(depth_drawi);
	if (depth_test_disabledi) {
		depth_test = DEPTH_TEST_DISABLED;
	}
	else if (depth_test_invertedi) {
		depth_test = DEPTH_TEST_ENABLED_INVERTED;
	}
	else {
		depth_test = DEPTH_TEST_ENABLED;
	}
	cull_mode = RSE::CullMode(cull_modei);
	uses_vertex_time = std::get<9>(gen_code);
	uses_fragment_time = std::get<8>(gen_code);
	uses_screen_texture_mipmaps = std::get<10>(gen_code);
	uses_screen_texture = std::get<11>(gen_code);
	uses_depth_texture = std::get<12>(gen_code);
	uses_normal_texture = std::get<13>(gen_code);
	uses_discard = std::get<7>(gen_code);
	uses_blend_alpha = (blend_mode != BLEND_MODE_MIX && blend_mode != BLEND_MODE_DISABLED);
	uses_normal |= uses_normal_map;
	uses_normal |= uses_bent_normal_map;
	uses_tangent |= uses_normal_map;
	uses_tangent |= uses_bent_normal_map;

	if (stencil_referencei != -1) {
		stencil_enabled = true;
		stencil_flags = stencil_flagsi;
		stencil_compare = StencilCompare(stencil_comparei);
		stencil_reference = stencil_referencei;
	}

	pipeline_hash_map.clear_pipelines();

	SceneShaderForwardClustered::data->shader.version_set_code(
		version, std::get<6>(gen_code), std::get<4>(gen_code),
		std::get<5>(gen_code)[ShaderCompiler::STAGE_VERTEX],
		std::get<5>(gen_code)[ShaderCompiler::STAGE_FRAGMENT], std::get<0>(gen_code));

	ubo_size = std::get<3>(gen_code);
	ubo_offsets = std::get<2>(gen_code);
	texture_uniforms = std::get<1>(gen_code);
	valid = true;
}
#ifdef PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION
#undef PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION
#endif

#include "servers/display/display_server.h"
#include "servers/display/display_server.h"

#ifndef XR_DISABLED
#include "servers/display/display_server.h"
#endif
#include "servers/display/display_server.h"

#define PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION 1

using namespace RendererSceneRenderImplementation;

namespace RendererRD::ForwardIDStorage
{
void initialize()
{
	if (!allocators) {
		allocators = memnew_arr(ForwardIDAllocator, FORWARD_ID_MAX);
	}
}

void reset()
{
	if (allocators) {
		memdelete_arr(allocators);
		allocators = nullptr;
	}
}

ForwardID allocate_forward_id(ForwardIDType p_type)
{
	if (!allocators) {
		return -1;
	}
	int32_t index = -1;
	for (uint32_t i = 0; i < allocators[p_type].first.size(); i++) {
		if (allocators[p_type].first[i] == false) {
			index = i;
			break;
		}
	}
	if (index == -1) {
		index = allocators[p_type].first.size();
		allocators[p_type].first.push_back(true);
		allocators[p_type].second.first.push_back(0xFF);
		allocators[p_type].second.second.push_back(0);
	}
	else {
		allocators[p_type].first[index] = true;
	}
	return index;
}

void free_forward_id(ForwardIDType p_type, ForwardID p_id)
{
	if (!allocators) {
		return;
	}
	ERR_FAIL_INDEX(p_id, (ForwardID)allocators[p_type].first.size());
	allocators[p_type].first[p_id] = false;
}

void map_forward_id(ForwardIDType p_type, ForwardID p_id, uint32_t p_index, uint64_t p_last_pass)
{
	if (!allocators) {
		return;
	}
	allocators[p_type].second.first[p_id] = p_index;
	allocators[p_type].second.second[p_id] = p_last_pass;
}
} // namespace RendererRD::ForwardIDStorage

void RenderForwardMobile::fill_push_constant_instance_indices(
	SceneState::InstanceData* p_instance_data, const GeometryInstanceForwardMobile* p_instance)
{
	RendererRD::ForwardIDStorage::ForwardIDAllocator* allocators =
		RendererRD::ForwardIDStorage::allocators;
	ERR_FAIL_NULL(allocators);

	uint64_t current_frame = RendererCompositor::get_frame_number();

	p_instance_data->omni_lights[0] = 0xFFFFFFFF;
	p_instance_data->omni_lights[1] = 0xFFFFFFFF;

	uint32_t idx = 0;
	for (uint32_t i = 0; i < p_instance->omni_light_count; i++) {
		uint32_t ofs = idx < 4 ? 0 : 1;
		uint32_t shift = (idx & 0x3) << 3;
		uint32_t mask = ~(0xFF << shift);

		if (allocators[RendererRD::FORWARD_ID_TYPE_OMNI_LIGHT].second.second[p_instance->omni_lights[i]] == current_frame) {
			p_instance_data->omni_lights[ofs] &= mask;
			p_instance_data->omni_lights[ofs] |=
				uint32_t(allocators[RendererRD::FORWARD_ID_TYPE_OMNI_LIGHT].second.first[p_instance->omni_lights[i]])
				<< shift;
			idx++;
		}
	}

	p_instance_data->spot_lights[0] = 0xFFFFFFFF;
	p_instance_data->spot_lights[1] = 0xFFFFFFFF;

	idx = 0;
	for (uint32_t i = 0; i < p_instance->spot_light_count; i++) {
		uint32_t ofs = idx < 4 ? 0 : 1;
		uint32_t shift = (idx & 0x3) << 3;
		uint32_t mask = ~(0xFF << shift);
		if (allocators[RendererRD::FORWARD_ID_TYPE_SPOT_LIGHT].second.second[p_instance->spot_lights[i]] == current_frame) {
			p_instance_data->spot_lights[ofs] &= mask;
			p_instance_data->spot_lights[ofs] |=
				uint32_t(allocators[RendererRD::FORWARD_ID_TYPE_SPOT_LIGHT].second.first[p_instance->spot_lights[i]])
				<< shift;
			idx++;
		}
	}

	p_instance_data->area_lights[0] = 0xFFFFFFFF;
	p_instance_data->area_lights[1] = 0xFFFFFFFF;

	idx = 0;
	for (uint32_t i = 0; i < p_instance->area_light_count; i++) {
		uint32_t ofs = idx < 4 ? 0 : 1;
		uint32_t shift = (idx & 0x3) << 3;
		uint32_t mask = ~(0xFF << shift);
		if (allocators[RendererRD::FORWARD_ID_TYPE_AREA_LIGHT].second.second[p_instance->area_lights[i]] == current_frame) {
			p_instance_data->area_lights[ofs] &= mask;
			p_instance_data->area_lights[ofs] |=
				uint32_t(allocators[RendererRD::FORWARD_ID_TYPE_AREA_LIGHT].second.first[p_instance->area_lights[i]])
				<< shift;
			idx++;
		}
	}

	p_instance_data->decals[0] = 0xFFFFFFFF;
	p_instance_data->decals[1] = 0xFFFFFFFF;

	idx = 0;
	for (uint32_t i = 0; i < p_instance->decals_count; i++) {
		uint32_t ofs = idx < 4 ? 0 : 1;
		uint32_t shift = (idx & 0x3) << 3;
		uint32_t mask = ~(0xFF << shift);
		if (allocators[RendererRD::FORWARD_ID_TYPE_DECAL].second.second[p_instance->decals[i]] ==
			current_frame) {
			p_instance_data->decals[ofs] &= mask;
			p_instance_data->decals[ofs] |=
				uint32_t(allocators[RendererRD::FORWARD_ID_TYPE_DECAL].second.first[p_instance->decals[i]])
				<< shift;
			idx++;
		}
	}

	p_instance_data->reflection_probes[0] = 0xFFFFFFFF;
	p_instance_data->reflection_probes[1] = 0xFFFFFFFF;

	using ForwardIDByMap = Pair<uint8_t, RendererRD::ForwardID>;
	ForwardIDByMap sorted_reflection_probes[MAX_RDL_CULL];
	for (uint32_t i = 0; i < p_instance->reflection_probe_count; i++) {
		sorted_reflection_probes[i].second = p_instance->reflection_probes[i];
		sorted_reflection_probes[i].first = allocators[RendererRD::FORWARD_ID_TYPE_REFLECTION_PROBE].second.first[p_instance->reflection_probes[i]];
	}

	auto map_desc = [](const ForwardIDByMap& a, const ForwardIDByMap& b) { return a.first > b.first; };
	SortArray<ForwardIDByMap, decltype(map_desc)> sort_array{ map_desc };
	sort_array.sort(sorted_reflection_probes, p_instance->reflection_probe_count);

	idx = 0;
	for (uint32_t i = 0; i < p_instance->reflection_probe_count; i++) {
		uint32_t ofs = idx < 4 ? 0 : 1;
		uint32_t shift = (idx & 0x3) << 3;
		uint32_t mask = ~(0xFF << shift);
		if (allocators[RendererRD::FORWARD_ID_TYPE_REFLECTION_PROBE].second.second[sorted_reflection_probes[i].second] == current_frame) {
			p_instance_data->reflection_probes[ofs] &= mask;
			p_instance_data->reflection_probes[ofs] |=
				uint32_t(allocators[RendererRD::FORWARD_ID_TYPE_REFLECTION_PROBE].second.first[sorted_reflection_probes[i].second])
				<< shift;
			idx++;
		}
	}
}

void RenderForwardMobile::RenderBufferDataForwardMobile::free_data()
{
	// this should already be done but JIC..
	if (render_buffers) {
		render_buffers->clear_context(RB_SCOPE_MOBILE);
	}
}

void RenderForwardMobile::RenderBufferDataForwardMobile::configure(
	RenderSceneBuffersRD* p_render_buffers)
{
	if (render_buffers) {
		// JIC
		free_data();
	}

	render_buffers = p_render_buffers;
	ERR_FAIL_NULL(render_buffers); // Huh? really?
}

RID RendererSceneRenderImplementation::RenderForwardMobile::RenderBufferDataForwardMobile::
	get_motion_vectors_fb()
{
	ERR_FAIL_NULL_V(render_buffers, RID());

	RID velocity = render_buffers->get_velocity_buffer(false);
	RID velocity_depth = render_buffers->get_velocity_depth_buffer();

	if (velocity.is_valid() && velocity_depth.is_valid()) {
		Vector<RID> textures;
		textures.push_back(velocity);
		textures.push_back(velocity_depth);

		Vector<RD::FramebufferPass> passes;
		RD::FramebufferPass pass;
		pass.color_attachments.push_back(0);
		pass.depth_attachment = 1;
		passes.push_back(pass);

		uint32_t view_count = render_buffers->get_view_count();

		return FramebufferCacheRD::get_cache_multipass(textures, passes, view_count);
	}

	return RID();
}

RID RenderForwardMobile::RenderBufferDataForwardMobile::get_color_fbs(
	FramebufferConfigType p_config_type, bool p_resolve_depth)
{
	ERR_FAIL_NULL_V(render_buffers, RID());

	// We use our framebuffer cache here instead of building these in
	// RenderBufferDataForwardMobile::configure This approach ensures we only build the framebuffers
	// we actually need for this viewport. In the (near) future this means that if we cycle through
	// a texture chain for our render target, we'll also support this.

	RSE::ViewportMSAA msaa_3d = render_buffers->get_msaa_3d();
	bool use_msaa = msaa_3d != RSE::VIEWPORT_MSAA_DISABLED;

	uint32_t view_count = render_buffers->get_view_count();

	RID vrs_texture;
#ifndef XR_DISABLED
	if (render_buffers->get_vrs_mode() == RSE::VIEWPORT_VRS_XR) {
		Ref<XRInterface> interface = XRServer::get_primary_interface();
		if (interface.is_valid() && RD::vrs_get_method() == RD::VRS_METHOD_FRAGMENT_DENSITY_MAP &&
			interface->get_vrs_texture_format() ==
				XRInterface::XR_VRS_TEXTURE_FORMAT_FRAGMENT_DENSITY_MAP) {
			vrs_texture = interface->get_vrs_texture();
		}
	}
#endif // XR_DISABLED
	if (vrs_texture.is_null() && render_buffers->has_texture(RB_SCOPE_VRS, RB_TEXTURE)) {
		vrs_texture = render_buffers->get_texture(RB_SCOPE_VRS, RB_TEXTURE);
	}

	Vector<RID> textures;
	int color_buffer_id = 0;
	int depth_buffer_id = 1;
	if (p_config_type == FB_CONFIG_RENDER_AND_POST_PASS && vrs_texture.is_valid() &&
		RendererRD::TextureStorage::render_target_is_subsampled_enabled(render_buffers->get_render_target())) {
		textures.push_back(use_msaa ? render_buffers->get_color_msaa_subsampled()
									: render_buffers->get_color_subsampled()); // 0 - color buffer.
		textures.push_back(use_msaa ? render_buffers->get_depth_msaa_subsampled()
									: render_buffers->get_depth_subsampled()); // 1 - depth buffer.
	}
	else {
		textures.push_back(use_msaa ? render_buffers->get_color_msaa()
									: render_buffers->get_internal_texture()); // 0 - color buffer.
		textures.push_back(use_msaa ? render_buffers->get_depth_msaa()
									: render_buffers->get_depth_texture()); // 1 - depth buffer.
	}
	if (vrs_texture.is_valid()) {
		textures.push_back(vrs_texture); // 2 - vrs texture.
	}
	if (use_msaa) {
		color_buffer_id = textures.size();
		textures.push_back(render_buffers->get_internal_texture()); // Color buffer for resolve.
	}
	if (use_msaa && p_resolve_depth) {
		depth_buffer_id = textures.size();
		textures.push_back(render_buffers->get_depth_texture()); // Depth buffer for resolve.
	}

	// Now define our subpasses.
	Vector<RD::FramebufferPass> passes;

	switch (p_config_type) {
	case FB_CONFIG_RENDER_PASS: {
		RD::FramebufferPass pass;
		pass.color_attachments.push_back(0);
		pass.depth_attachment = 1;

		if (use_msaa) {
			// Add color resolve.
			pass.resolve_attachments.push_back(color_buffer_id);

			if (p_resolve_depth) {
				// Add depth resolve.
				pass.depth_resolve_attachment = depth_buffer_id;
			}
		}
		passes.push_back(pass);

		return FramebufferCacheRD::get_cache_multipass(textures, passes, view_count);
	} break;

	case FB_CONFIG_RENDER_AND_POST_PASS: {
		Size2i target_size = render_buffers->get_target_size();
		Size2i internal_size = render_buffers->get_internal_size();

		// Can't do our blit pass if resolutions don't match, this should already have been checked.
		ERR_FAIL_COND_V(target_size != internal_size, RID());

		RD::FramebufferPass pass;
		pass.color_attachments.push_back(0);
		pass.depth_attachment = 1;

		if (use_msaa) {
			// Add color resolve.
			pass.resolve_attachments.push_back(color_buffer_id);

			if (p_resolve_depth) {
				// Add depth resolve.
				pass.depth_resolve_attachment = depth_buffer_id;
			}
		}

		passes.push_back(pass);

		// Add blit to 2D pass.
		RID render_target = render_buffers->get_render_target();
		ERR_FAIL_COND_V(render_target.is_null(), RID());
		RID target_buffer;
		if (view_count > 1 ||
			RendererRD::TextureStorage::render_target_get_msaa(render_target) == RSE::VIEWPORT_MSAA_DISABLED) {
			target_buffer = RendererRD::TextureStorage::render_target_get_rd_texture(render_target);
		}
		else {
			target_buffer = RendererRD::TextureStorage::render_target_get_rd_texture_msaa(render_target);
			RendererRD::TextureStorage::render_target_set_msaa_needs_resolve(
				render_target, true); // Make sure this gets resolved.
		}
		ERR_FAIL_COND_V(target_buffer.is_null(), RID());

		int target_buffer_id = textures.size();
		textures.push_back(target_buffer); // Target buffer.

		RD::FramebufferPass blit_pass;
		blit_pass.input_attachments.push_back(
			color_buffer_id); // Read from our (resolved) color buffer.
		blit_pass.color_attachments.push_back(target_buffer_id); // Write into our target buffer.
		// This doesn't need VRS or depth.
		passes.push_back(blit_pass);

		return FramebufferCacheRD::get_cache_multipass(textures, passes, view_count);
	} break;
	default:
		break;
	};

	return RID();
}

RID RenderForwardMobile::reflection_probe_create_framebuffer(RID p_color, RID p_depth)
{
	// Our attachments
	Vector<RID> attachments;
	attachments.push_back(p_color); // 0
	attachments.push_back(p_depth); // 1

	return RD::framebuffer_create(attachments);
}

void RenderForwardMobile::setup_render_buffer_data(Ref<RenderSceneBuffersRD> p_render_buffers)
{
	Ref<RenderBufferDataForwardMobile> rb_data;
	rb_data.instantiate();

	p_render_buffers->set_custom_data(RB_SCOPE_MOBILE, rb_data);
}

uint32_t RenderForwardMobile::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	return SceneShaderForwardMobile::get_pipeline_compilations(p_source);
}

String RenderForwardMobile::get_name() { return "forward_mobile"; }

bool RenderForwardMobile::free(RID p_rid)
{
	if (RendererSceneRenderRD::free(p_rid)) {
		return true;
	}
	return false;
}

void RenderForwardMobile::update()
{
	RendererSceneRenderRD::update();
	_update_global_pipeline_data_requirements_from_project();
	_update_global_pipeline_data_requirements_from_light_storage();
}

RDC::DataFormat RenderForwardMobile::_render_buffers_get_preferred_color_format()
{
	// Using 32bit buffers enables AFBC on mobile devices which should have a definite performance
	// improvement (MALI G710 and newer support this on 64bit RTs)
	return RDC::DATA_FORMAT_A2B10G10R10_UNORM_PACK32;
}

bool RenderForwardMobile::_render_buffers_can_be_storage()
{
	// Doesn't support storage
	return false;
}

RID RenderForwardMobile::_setup_render_pass_uniform_set(RenderListType p_render_list,
	const RenderDataRD* p_render_data, bool p_is_multiview, RID p_radiance_texture,
	const RendererRD::Samplers& p_samplers, bool p_use_directional_shadow_atlas,
	uint32_t p_pass_offset)
{
	bool is_multiview = p_is_multiview;

	Ref<RenderBufferDataForwardMobile> rb_data;
	Ref<RenderSceneBuffersRD> rb;
	if (p_render_data && p_render_data->render_buffers.is_valid()) {
		rb = p_render_data->render_buffers;
		if (rb->has_custom_data(RB_SCOPE_MOBILE)) {
			// Our forward mobile custom data buffer will only be available when we're rendering our
			// normal view. This will not be available when rendering reflection probes.
			rb_data = rb->get_custom_data(RB_SCOPE_MOBILE);
		}
	}

	// default render buffer and scene state uniform set
	// loaded into set 1

	thread_local LocalVector<RD::Uniform> uniforms;
	uniforms.clear();

	{
		RD::Uniform u;
		u.binding = 0;
		u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER_DYNAMIC;
		// Negative on purpose. We've created multiple uniform_buffers by calling
		// prepare_for_upload() many times in a row, now we must reference those. We use 0u -
		// p_pass_offset instead of -p_pass_offset to make MSVC warnings shut up. See the "Tricks"
		// section of MultiUmaBuffer documentation.
		u.append_id(data->scene_state.uniform_buffers._get(uint32_t(0u - p_pass_offset)));
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 1;
		u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER_DYNAMIC;
		if (data->scene_state.instance_buffer[p_render_list].get_size(0u) == 0u) {
			// Any buffer will do since it's not used, so just create one.
			// We can't use scene_shader.default_vec4_xform_buffer because it's not dynamic.
			data->scene_state.instance_buffer[p_render_list].set_storage_size(
				0u, INSTANCE_DATA_BUFFER_MIN_SIZE * sizeof(SceneState::InstanceData));
			data->scene_state.instance_buffer[p_render_list].prepare_for_upload();
		}
		RID instance_buffer = data->scene_state.instance_buffer[p_render_list]._get(0u);
		u.append_id(instance_buffer);
		uniforms.push_back(u);
	}

	{
		RID radiance_texture;
		if (p_radiance_texture.is_valid()) {
			radiance_texture = p_radiance_texture;
		}
		else {
			radiance_texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererSceneRenderRD::is_using_radiance_octmap_array()
					? RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK
					: RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
		}
		RD::Uniform u;
		u.binding = 2;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		u.append_id(radiance_texture);
		uniforms.push_back(u);
	}

	{
		RID ref_texture =
			(p_render_data && p_render_data->reflection_atlas.is_valid())
				? RendererRD::LightStorage::reflection_atlas_get_texture(p_render_data->reflection_atlas)
				: RID();
		RD::Uniform u;
		u.binding = 3;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		if (ref_texture.is_valid()) {
			u.append_id(ref_texture);
		}
		else {
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_BLACK));
		}
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 4;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture;
		if (p_render_data && p_render_data->shadow_atlas.is_valid()) {
			texture = RendererRD::LightStorage::shadow_atlas_get_texture(p_render_data->shadow_atlas);
		}
		if (!texture.is_valid()) {
			texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		}
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 5;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		if (p_use_directional_shadow_atlas &&
			RendererRD::LightStorage::directional_shadow_get_texture().is_valid()) {
			u.append_id(RendererRD::LightStorage::directional_shadow_get_texture());
		}
		else {
			u.append_id(RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH));
		}
		uniforms.push_back(u);
	}

	/* we have limited ability to keep textures like this so we're moving this to a set we change
	 * before drawing geometry and just pushing the needed texture in */
	{
		Vector<RID> textures;
		textures.resize(data->scene_state.max_lightmaps * 2);

		RID default_tex = RendererRD::TextureStorage::texture_rd_get_default(
			RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_WHITE);
		for (uint32_t i = 0; i < data->scene_state.max_lightmaps * 2; i++) {
			uint32_t current_lightmap_index =
				i < data->scene_state.max_lightmaps ? i : i - data->scene_state.max_lightmaps;

			if (p_render_data && current_lightmap_index < p_render_data->lightmaps->size()) {
				RID base = RendererRD::LightStorage::lightmap_instance_get_lightmap(
					(*p_render_data->lightmaps)[current_lightmap_index]);
				RID texture;

				if (i < data->scene_state.max_lightmaps) {
					// Lightmap
					texture = RendererRD::LightStorage::lightmap_get_texture(base);
				}
				else {
					// Shadowmask
					texture = RendererRD::LightStorage::shadowmask_get_texture(base);
				}

				if (texture.is_valid()) {
					RID rd_texture = RendererRD::TextureStorage::texture_get_rd_texture(texture);
					textures.write[i] = rd_texture;
					continue;
				}
			}

			textures.write[i] = default_tex;
		}
		RD::Uniform u(RDC::UNIFORM_TYPE_TEXTURE, 6, textures);
		uniforms.push_back(u);
	}

	/*
	{
		RD::Uniform u;
		u.binding = 7;
		u.uniform_type = RD::UNIFORM_TYPE_TEXTURE;
		u.ids.resize(MAX_VOXEL_GI_INSTANCESS);
		RID default_tex =
	texture_storage->texture_rd_get_default(RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_3D_WHITE);
		for (int i = 0; i < MAX_VOXEL_GI_INSTANCESS; i++) {
			if (i < (int)p_voxel_gi_instances.size()) {
				RID tex = gi.voxel_gi_instance_get_texture(p_voxel_gi_instances[i]);
				if (!tex.is_valid()) {
					tex = default_tex;
				}
				u.ids.write[i] = tex;
			}
			else {
				u.ids.write[i] = default_tex;
			}
		}

		uniforms.push_back(u);
	}
	*/

	{
		RD::Uniform u;
		u.binding = 9;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture;
		if (rb.is_valid() && rb->has_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH)) {
			texture = rb->get_texture(RB_SCOPE_BUFFERS, RB_TEX_BACK_DEPTH);
		}
		else if (is_multiview) {
			texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_DEPTH);
		}
		else {
			texture = RendererRD::TextureStorage::texture_rd_get_default(
				RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_DEPTH);
		}
		u.append_id(texture);
		uniforms.push_back(u);
	}
	{
		RD::Uniform u;
		u.binding = 10;
		u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
		RID texture = rb_data.is_valid() ? rb->get_back_buffer_texture() : RID();
		if (texture.is_null()) {
			if (is_multiview) {
				texture = RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_2D_ARRAY_DEPTH);
			}
			else {
				texture = RendererRD::TextureStorage::texture_rd_get_default(
					RendererRD::TextureStorage::DEFAULT_RD_TEXTURE_BLACK);
			}
		}
		u.append_id(texture);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 11;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		RID sampler;
		switch (RendererSceneRenderRD::decals_get_filter()) {
		case RSE::DECAL_FILTER_NEAREST: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_NEAREST_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_NEAREST_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::DECAL_FILTER_LINEAR_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		}

		u.append_id(sampler);
		uniforms.push_back(u);
	}

	{
		RD::Uniform u;
		u.binding = 12;
		u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
		RID sampler;
		switch (RendererSceneRenderRD::light_projectors_get_filter()) {
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS: {
			sampler = p_samplers.get_sampler(RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		case RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC: {
			sampler = p_samplers.get_sampler(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC,
				RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);
		} break;
		}

		u.append_id(sampler);
		uniforms.push_back(u);
	}

	p_samplers.append_uniforms(uniforms, 13);

	return UniformSetCacheRD::get_cache_vec(
		SceneShaderForwardMobile::get_default_shader_rd(is_multiview), RENDER_PASS_UNIFORM_SET, uniforms);
}

void RenderForwardMobile::_setup_lightmaps(const RenderDataRD* p_render_data,
	const PagedArray<RID>& p_lightmaps, const Transform3D& p_cam_transform)
{
	// This probably needs to change...
	data->scene_state.lightmaps_used = 0;
	for (int i = 0; i < (int)p_lightmaps.size(); i++) {
		if (i >= (int)data->scene_state.max_lightmaps) {
			break;
		}

		RID lightmap = RendererRD::LightStorage::lightmap_instance_get_lightmap(p_lightmaps[i]);

		// Transform (for directional lightmaps).
		Basis to_lm =
			RendererRD::LightStorage::lightmap_instance_get_transform(p_lightmaps[i]).basis.inverse() *
			p_cam_transform.basis;
		to_lm = to_lm.inverse().transposed(); // will transform normals
		RendererRD::MaterialStorage::store_transform_3x3(
			to_lm, data->scene_state.lightmaps[i].normal_xform);

		// Light texture size.
		Vector2i lightmap_size = RendererRD::LightStorage::lightmap_get_light_texture_size(lightmap);
		data->scene_state.lightmaps[i].texture_size[0] = lightmap_size[0];
		data->scene_state.lightmaps[i].texture_size[1] = lightmap_size[1];

		// Exposure.
		data->scene_state.lightmaps[i].exposure_normalization = 1.0;
		data->scene_state.lightmaps[i].flags = RendererRD::LightStorage::lightmap_get_shadowmask_mode(lightmap);
		if (p_render_data->camera_attributes.is_valid()) {
			float baked_exposure =
				RendererRD::LightStorage::lightmap_get_baked_exposure_normalization(lightmap);
			float enf = RendererCameraAttributes::camera_attributes_get_exposure_normalization_factor(
				p_render_data->camera_attributes);
			data->scene_state.lightmaps[i].exposure_normalization = enf / baked_exposure;
		}

		data->scene_state.lightmap_ids[i] = p_lightmaps[i];
		data->scene_state.lightmap_has_sh[i] = RendererRD::LightStorage::lightmap_uses_spherical_harmonics(lightmap);

		data->scene_state.lightmaps_used++;
	}
	if (data->scene_state.lightmaps_used > 0 && data->scene_state.lightmap_buffer.is_valid()) {
		RD::buffer_update(data->scene_state.lightmap_buffer, 0,
			sizeof(LightmapData) * data->scene_state.lightmaps_used, data->scene_state.lightmaps);
	}
}

void RenderForwardMobile::_pre_opaque_render(RenderDataRD* p_render_data)
{
	p_render_data->shadows.clear();
	p_render_data->directional_shadows.clear();

	float lod_distance_multiplier = p_render_data->scene_data->cam_projection.get_lod_multiplier();
	{
		for (int i = 0; i < p_render_data->render_shadow_count; i++) {
			RID li = p_render_data->render_shadows[i].first.first;
			RID base = RendererRD::LightStorage::light_instance_get_base_light(li);

			if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_DIRECTIONAL) {
				p_render_data->directional_shadows.push_back(i);
			}
			else if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_OMNI &&
					   RendererRD::LightStorage::light_omni_get_shadow_mode(base) ==
						   RSE::LIGHT_OMNI_SHADOW_CUBE) {
				p_render_data->cube_shadows.push_back(i);
			}
			else {
				p_render_data->shadows.push_back(i);
			}
		}

		// cube shadows are rendered in their own way
		for (const int& index : p_render_data->cube_shadows) {
			_render_shadow_pass(p_render_data->render_shadows[index].first.first,
				p_render_data->shadow_atlas, p_render_data->render_shadows[index].first.second,
				p_render_data->render_shadows[index].second, lod_distance_multiplier,
				p_render_data->scene_data->screen_mesh_lod_threshold, true, true, true,
				p_render_data->render_info, p_render_data->scene_data->cam_transform);
		}

		if (p_render_data->directional_shadows.size()) {
			RendererRD::LightStorage::update_directional_shadow_atlas();
		}
	}

	bool render_shadows =
		p_render_data->directional_shadows.size() || p_render_data->shadows.size();

	// prepare shadow rendering
	if (render_shadows) {
		RENDER_TIMESTAMP("Render Shadows");

		_render_shadow_begin();

		// render directional shadows
		for (uint32_t i = 0; i < p_render_data->directional_shadows.size(); i++) {
			_render_shadow_pass(
				p_render_data->render_shadows[p_render_data->directional_shadows[i]].first.first,
				p_render_data->shadow_atlas,
				p_render_data->render_shadows[p_render_data->directional_shadows[i]].first.second,
				p_render_data->render_shadows[p_render_data->directional_shadows[i]].second,
				lod_distance_multiplier, p_render_data->scene_data->screen_mesh_lod_threshold,
				i == 0, i == p_render_data->directional_shadows.size() - 1, true,
				p_render_data->render_info, p_render_data->scene_data->cam_transform);
		}
		// render positional shadows
		for (uint32_t i = 0; i < p_render_data->shadows.size(); i++) {
			_render_shadow_pass(p_render_data->render_shadows[p_render_data->shadows[i]].first.first,
				p_render_data->shadow_atlas,
				p_render_data->render_shadows[p_render_data->shadows[i]].first.second,
				p_render_data->render_shadows[p_render_data->shadows[i]].second,
				lod_distance_multiplier, p_render_data->scene_data->screen_mesh_lod_threshold,
				i == 0, i == p_render_data->shadows.size() - 1, true, p_render_data->render_info,
				p_render_data->scene_data->cam_transform);
		}

		_render_shadow_process();

		_render_shadow_end();
	}
}

void RenderForwardMobile::_render_shadow_pass(RID p_light, RID p_shadow_atlas, int p_pass,
	const PagedArray<RenderGeometryInstance*>& p_instances, float p_lod_distance_multiplier,
	float p_screen_mesh_lod_threshold, bool p_open_pass, bool p_close_pass, bool p_clear_region,
	RenderingServerTypes::RenderInfo* p_render_info, const Transform3D& p_main_cam_transform)
{
	ERR_FAIL_COND(!RendererRD::LightStorage::owns_light_instance(p_light));

	RID base = RendererRD::LightStorage::light_instance_get_base_light(p_light);

	Rect2i atlas_rect;
	uint32_t atlas_size = 1;
	RID atlas_fb;

	bool using_dual_paraboloid = false;
	bool using_dual_paraboloid_flip = false;
	Vector2i dual_paraboloid_offset;
	RID render_fb;
	RID render_texture;
	float zfar;

	bool use_pancake = false;
	bool render_cubemap = false;
	bool finalize_cubemap = false;

	bool flip_y = false;

	Projection light_projection;
	Transform3D light_transform;

	if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_DIRECTIONAL) {
		// set pssm stuff
		uint64_t last_scene_shadow_pass = RendererRD::LightStorage::light_instance_get_shadow_pass(p_light);
		if (last_scene_shadow_pass != RendererSceneRenderRD::get_scene_pass()) {
			RendererRD::LightStorage::light_instance_set_directional_rect(
				p_light, RendererRD::LightStorage::get_directional_shadow_rect());
			RendererRD::LightStorage::directional_shadow_increase_current_light();
			RendererRD::LightStorage::light_instance_set_shadow_pass(
				p_light, RendererSceneRenderRD::get_scene_pass());
		}

		use_pancake =
			RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE) > 0;
		light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, p_pass);
		light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, p_pass);

		atlas_rect = RendererRD::LightStorage::light_instance_get_directional_rect(p_light);

		if (RendererRD::LightStorage::light_directional_get_shadow_mode(base) ==
			RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS) {
			atlas_rect.size.width /= 2;
			atlas_rect.size.height /= 2;

			if (p_pass == 1) {
				atlas_rect.position.x += atlas_rect.size.width;
			}
			else if (p_pass == 2) {
				atlas_rect.position.y += atlas_rect.size.height;
			}
			else if (p_pass == 3) {
				atlas_rect.position += atlas_rect.size;
			}
		}
		else if (RendererRD::LightStorage::light_directional_get_shadow_mode(base) ==
				   RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS) {
			atlas_rect.size.height /= 2;

			if (p_pass == 0) {
			}
			else {
				atlas_rect.position.y += atlas_rect.size.height;
			}
		}

		float directional_shadow_size = RendererRD::LightStorage::directional_shadow_get_size();
		Rect2 atlas_rect_norm = atlas_rect;
		atlas_rect_norm.position /= directional_shadow_size;
		atlas_rect_norm.size /= directional_shadow_size;
		RendererRD::LightStorage::light_instance_set_directional_shadow_atlas_rect(
			p_light, p_pass, atlas_rect_norm);

		zfar = RendererLightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE);

		render_fb = RendererRD::LightStorage::direction_shadow_get_fb();
		render_texture = RID();
		flip_y = true;

	}
	else {
		// set from shadow atlas

		ERR_FAIL_COND(!RendererRD::LightStorage::owns_shadow_atlas(p_shadow_atlas));
		ERR_FAIL_COND(!RendererRD::LightStorage::shadow_atlas_owns_light_instance(p_shadow_atlas, p_light));

		RendererLightStorage::shadow_atlas_update(p_shadow_atlas);

		uint32_t key = RendererRD::LightStorage::shadow_atlas_get_light_instance_key(p_shadow_atlas, p_light);

		uint32_t quadrant = (key >> RendererRD::LightStorage::QUADRANT_SHIFT) & 0x3;
		uint32_t shadow = key & RendererRD::LightStorage::SHADOW_INDEX_MASK;
		uint32_t subdivision =
			RendererRD::LightStorage::shadow_atlas_get_quadrant_subdivision(p_shadow_atlas, quadrant);

		ERR_FAIL_INDEX((int)shadow,
			RendererRD::LightStorage::shadow_atlas_get_quadrant_shadow_size(p_shadow_atlas, quadrant));

		uint32_t shadow_atlas_size = RendererRD::LightStorage::shadow_atlas_get_size(p_shadow_atlas);
		uint32_t quadrant_size = shadow_atlas_size >> 1;

		atlas_rect.position.x = (quadrant & 1) * quadrant_size;
		atlas_rect.position.y = (quadrant >> 1) * quadrant_size;

		uint32_t shadow_size = (quadrant_size / subdivision);
		atlas_rect.position.x += (shadow % subdivision) * shadow_size;
		atlas_rect.position.y += (shadow / subdivision) * shadow_size;

		atlas_rect.size.width = shadow_size;
		atlas_rect.size.height = shadow_size;

		zfar = RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE);

		if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_OMNI) {
			bool wrap = (shadow + 1) % subdivision == 0;
			dual_paraboloid_offset = wrap ? Vector2i(1 - subdivision, 1) : Vector2i(1, 0);

			if (RendererRD::LightStorage::light_omni_get_shadow_mode(base) == RSE::LIGHT_OMNI_SHADOW_CUBE) {
				render_texture = RendererRD::LightStorage::get_cubemap(shadow_size / 2);
				render_fb = RendererRD::LightStorage::get_cubemap_fb(shadow_size / 2, p_pass);

				light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, p_pass);
				light_transform =
					RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, p_pass);
				render_cubemap = true;
				finalize_cubemap = p_pass == 5;
				atlas_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);

				atlas_size = shadow_atlas_size;

				if (p_pass == 0) {
					_render_shadow_begin();
				}

			}
			else {
				atlas_rect.position.x += 1;
				atlas_rect.position.y += 1;
				atlas_rect.size.x -= 2;
				atlas_rect.size.y -= 2;

				atlas_rect.position += p_pass * atlas_rect.size * dual_paraboloid_offset;

				light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, 0);
				light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, 0);

				using_dual_paraboloid = true;
				using_dual_paraboloid_flip = p_pass == 1;
				render_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);
				flip_y = true;
			}

		}
		else if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_SPOT) {
			light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, 0);
			light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, 0);

			render_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);

			flip_y = true;
		}
		else if (RendererRD::LightStorage::light_get_type(base) == RSE::LIGHT_AREA) {
			Vector2 area_size = RendererRD::LightStorage::light_area_get_size(base);
			zfar = RendererRD::LightStorage::light_get_param(base, RSE::LIGHT_PARAM_RANGE) +
				   area_size.length() / 2.0;

			light_transform = RendererRD::LightStorage::light_instance_get_shadow_transform(p_light, 0);
			light_projection = RendererRD::LightStorage::light_instance_get_shadow_camera(p_light, 0);

			render_fb = RendererRD::LightStorage::shadow_atlas_get_fb(p_shadow_atlas);
			flip_y = true;
			using_dual_paraboloid = true;
		}
	}

	if (render_cubemap) {
		// rendering to cubemap
		_render_shadow_append(render_fb, p_instances, light_projection, light_transform, zfar, 0, 0,
			false, false, use_pancake, p_lod_distance_multiplier, p_screen_mesh_lod_threshold,
			Rect2(), false, true, true, true, p_render_info, p_main_cam_transform);
		if (finalize_cubemap) {
			_render_shadow_process();
			_render_shadow_end();

			// reblit
			Rect2 atlas_rect_norm = atlas_rect;
			atlas_rect_norm.position /= float(atlas_size);
			atlas_rect_norm.size /= float(atlas_size);
			RendererRD::CopyEffects::copy_cubemap_to_dp(render_texture, atlas_fb,
				atlas_rect_norm, atlas_rect.size, light_projection.get_z_near(), zfar, false);
			atlas_rect_norm.position += Vector2(dual_paraboloid_offset) * atlas_rect_norm.size;
			RendererRD::CopyEffects::copy_cubemap_to_dp(render_texture, atlas_fb,
				atlas_rect_norm, atlas_rect.size, light_projection.get_z_near(), zfar, true);

			// restore transform so it can be properly used
			RendererRD::LightStorage::light_instance_set_shadow_transform(p_light, Projection(),
				RendererRD::LightStorage::light_instance_get_base_transform(p_light), zfar, 0, 0, 0);
		}

	}
	else {
		// render shadow
		_render_shadow_append(render_fb, p_instances, light_projection, light_transform, zfar, 0, 0,
			using_dual_paraboloid, using_dual_paraboloid_flip, use_pancake,
			p_lod_distance_multiplier, p_screen_mesh_lod_threshold, atlas_rect, flip_y,
			p_clear_region, p_open_pass, p_close_pass, p_render_info, p_main_cam_transform);
	}
}

void RenderForwardMobile::_render_shadow_begin()
{
	data->scene_state.shadow_passes.clear();
	RD::draw_command_begin_label("Shadow Setup");
	_update_render_base_uniform_set();

	data->render_list[RENDER_LIST_SECONDARY].clear();
}

void RenderForwardMobile::_render_shadow_append(RID p_framebuffer,
	const PagedArray<RenderGeometryInstance*>& p_instances, const Projection& p_projection,
	const Transform3D& p_transform, float p_zfar, float p_bias, float p_normal_bias, bool p_use_dp,
	bool p_use_dp_flip, bool p_use_pancake, float p_lod_distance_multiplier,
	float p_screen_mesh_lod_threshold, const Rect2i& p_rect, bool p_flip_y, bool p_clear_region,
	bool p_begin, bool p_end, RenderingServerTypes::RenderInfo* p_render_info,
	const Transform3D& p_main_cam_transform)
{
	SceneState::ShadowPass shadow_pass;

	if (p_render_info) {
		(*p_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
						   [RSE::VIEWPORT_RENDER_INFO_DRAW_CALLS_IN_FRAME] = p_instances.size();
		(*p_render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
						   [RSE::VIEWPORT_RENDER_INFO_OBJECTS_IN_FRAME] = p_instances.size();
	}

	RenderSceneDataRD scene_data;
	scene_data.flip_y = !p_flip_y; // Q: Why is this inverted? Do we assume flip in shadow logic?
	scene_data.cam_projection = p_projection;
	scene_data.cam_transform = p_transform;
	scene_data.view_projection[0] = p_projection;
	scene_data.z_near = 0.0;
	scene_data.z_far = p_zfar;
	scene_data.lod_distance_multiplier = p_lod_distance_multiplier;
	scene_data.dual_paraboloid_side = p_use_dp_flip ? -1 : 1;
	scene_data.opaque_prepass_threshold = 0.1;
	scene_data.time = RendererSceneRenderRD::data->time;
	scene_data.time_step = RendererSceneRenderRD::data->time_step;
	scene_data.main_cam_transform = p_main_cam_transform;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.instances = &p_instances;
	render_data.render_info = p_render_info;

	Size2i screen_size = RD::framebuffer_get_size(p_framebuffer);
	Size2i viewport_size = p_rect.size;
	if (viewport_size == Size2()) {
		viewport_size = screen_size;
	}
	_setup_environment(
		&render_data, true, screen_size, viewport_size, Color(), false, p_use_pancake);

	if (RendererSceneRenderRD::get_debug_draw_mode() == RSE::VIEWPORT_DEBUG_DRAW_DISABLE_LOD) {
		scene_data.screen_mesh_lod_threshold = 0.0;
	}
	else {
		scene_data.screen_mesh_lod_threshold = p_screen_mesh_lod_threshold;
	}

	PassMode pass_mode = p_use_dp ? PASS_MODE_SHADOW_DP : PASS_MODE_SHADOW;

	uint32_t render_list_from = data->render_list[RENDER_LIST_SECONDARY].elements.size();
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode, true);
	uint32_t render_list_size =
		data->render_list[RENDER_LIST_SECONDARY].elements.size() - render_list_from;
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key_range(render_list_from, render_list_size);
	_fill_instance_data(RENDER_LIST_SECONDARY, render_list_from, render_list_size, false);

	{
		// regular forward for now
		bool flip_cull = p_use_dp_flip;
		if (p_flip_y) {
			flip_cull = !flip_cull;
		}

		std::get<0>(shadow_pass) = render_list_from;
		std::get<1>(shadow_pass) = render_list_size;
		std::get<9>(shadow_pass) = flip_cull;
		std::get<2>(shadow_pass) = pass_mode;

		std::get<3>(shadow_pass) = RID(); // will be filled later when instance buffer is complete
		std::get<5>(shadow_pass) = scene_data.screen_mesh_lod_threshold;
		std::get<4>(shadow_pass) = scene_data.lod_distance_multiplier;

		std::get<6>(shadow_pass) = p_framebuffer;
		std::get<8>(shadow_pass) = p_begin || p_clear_region;
		std::get<7>(shadow_pass) = p_rect;

		data->scene_state.shadow_passes.push_back(shadow_pass);
	}
}

void RenderForwardMobile::_render_shadow_process()
{
	if (data->scene_state.instance_buffer[RENDER_LIST_SECONDARY].get_size(0u) > 0u) {
		RD::buffer_flush(data->scene_state.instance_buffer[RENDER_LIST_SECONDARY]._get(0u));
	}

	// render shadows one after the other, so this can be done un-barriered and the driver can
	// optimize (as well as allow us to run compute at the same time)

	for (uint32_t i = 0; i < data->scene_state.shadow_passes.size(); i++) {
		// render passes need to be configured after instance buffer is done, since they need the
		// latest version
		SceneState::ShadowPass& shadow_pass = data->scene_state.shadow_passes[i];
		std::get<3>(shadow_pass) = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr,
			false, RID(), RendererRD::MaterialStorage::samplers_rd_get_default(),
			false, data->scene_state.shadow_passes.size() - 1u - i);
	}

	RD::draw_command_end_label();
}

void RenderForwardMobile::_render_shadow_end()
{
	RD::draw_command_begin_label("Shadow Render");

	for (SceneState::ShadowPass& shadow_pass : data->scene_state.shadow_passes) {
		RenderListParameters render_list_parameters = make_render_list_params(
			data->render_list[RENDER_LIST_SECONDARY].elements.ptr() + std::get<0>(shadow_pass),
			data->render_list[RENDER_LIST_SECONDARY].element_info.ptr() + std::get<0>(shadow_pass),
			std::get<1>(shadow_pass), std::get<9>(shadow_pass), std::get<2>(shadow_pass),
			std::get<3>(shadow_pass), SceneShaderForwardMobile::data->default_specialization, false, Vector2(),
			std::get<4>(shadow_pass), std::get<5>(shadow_pass), 1,
			std::get<0>(shadow_pass));
		_render_list_with_draw_list(&render_list_parameters, std::get<6>(shadow_pass),
			std::get<8>(shadow_pass) ? RD::DRAW_CLEAR_DEPTH : RD::DRAW_DEFAULT_ALL, Vector<Color>(),
			0.0f, 0, std::get<7>(shadow_pass));
	}

	RD::draw_command_end_label();
}

void RenderForwardMobile::_render_material(const Transform3D& p_cam_transform,
	const Projection& p_cam_projection, bool p_cam_orthogonal,
	const PagedArray<RenderGeometryInstance*>& p_instances, RID p_framebuffer,
	const Rect2i& p_region, float p_exposure_normalization)
{
	RENDER_TIMESTAMP("Setup Rendering 3D Material");

	RD::draw_command_begin_label("Render 3D Material");

	_update_render_base_uniform_set();

	RenderSceneDataRD scene_data;
	scene_data.cam_projection = p_cam_projection;
	scene_data.cam_transform = p_cam_transform;
	scene_data.view_projection[0] = p_cam_projection;
	scene_data.dual_paraboloid_side = 0;
	scene_data.material_uv2_mode = false;
	scene_data.opaque_prepass_threshold = 0.0f;
	scene_data.emissive_exposure_normalization = p_exposure_normalization;
	scene_data.time = RendererSceneRenderRD::data->time;
	scene_data.time_step = RendererSceneRenderRD::data->time_step;
	scene_data.main_cam_transform = p_cam_transform;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.instances = &p_instances;

	Size2i screen_size = RD::framebuffer_get_size(p_framebuffer);
	Size2i viewport_size = p_region.size;
	if (viewport_size == Size2()) {
		viewport_size = screen_size;
	}
	_setup_environment(&render_data, true, screen_size, viewport_size, Color());

	PassMode pass_mode = PASS_MODE_DEPTH_MATERIAL;
	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr, false,
		RID(), RendererRD::MaterialStorage::samplers_rd_get_default());

	RENDER_TIMESTAMP("Render 3D Material");

	RD::draw_command_end_label();
}

void RenderForwardMobile::_render_sdfgi(Ref<RenderSceneBuffersRD> p_render_buffers,
	const Vector3i& p_from, const Vector3i& p_size, const AABB& p_bounds,
	const PagedArray<RenderGeometryInstance*>& p_instances, const RID& p_albedo_texture,
	const RID& p_emission_texture, const RID& p_emission_aniso_texture,
	const RID& p_geom_facing_texture, float p_exposure_normalization)
{
	// we don't do SDFGI in low end..
}

void RenderForwardMobile::_render_particle_collider_heightfield(RID p_fb,
	const Transform3D& p_cam_transform, const Projection& p_cam_projection,
	const PagedArray<RenderGeometryInstance*>& p_instances)
{
	RENDER_TIMESTAMP("Setup GPUParticlesCollisionHeightField3D");

	RD::draw_command_begin_label("Render Collider Heightfield");

	_update_render_base_uniform_set();

	RenderSceneDataRD scene_data;
	scene_data.flip_y = true;
	scene_data.cam_projection = p_cam_projection;
	scene_data.cam_transform = p_cam_transform;
	scene_data.view_projection[0] = p_cam_projection;
	scene_data.z_near = 0.0;
	scene_data.z_far = p_cam_projection.get_z_far();
	scene_data.dual_paraboloid_side = 0;
	scene_data.opaque_prepass_threshold = 0.0;
	scene_data.time = RendererSceneRenderRD::data->time;
	scene_data.time_step = RendererSceneRenderRD::data->time_step;
	scene_data.main_cam_transform = p_cam_transform;

	RenderDataRD render_data;
	render_data.scene_data = &scene_data;
	render_data.instances = &p_instances;

	Size2i screen_size = RD::framebuffer_get_size(p_fb);
	_setup_environment(&render_data, true, screen_size, screen_size, Color(), false, false);

	PassMode pass_mode = PASS_MODE_SHADOW;

	_fill_render_list(RENDER_LIST_SECONDARY, &render_data, pass_mode);
	data->render_list[RENDER_LIST_SECONDARY].sort_by_key();
	_fill_instance_data(RENDER_LIST_SECONDARY);

	RID rp_uniform_set = _setup_render_pass_uniform_set(RENDER_LIST_SECONDARY, nullptr, false,
		RID(), RendererRD::MaterialStorage::samplers_rd_get_default());

	RENDER_TIMESTAMP("Render Collider Heightfield");

	{
		// regular forward for now
		RenderListParameters render_list_params = make_render_list_params(data->render_list[RENDER_LIST_SECONDARY].elements.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].element_info.ptr(),
			data->render_list[RENDER_LIST_SECONDARY].elements.size(), false, pass_mode, rp_uniform_set,
			SceneShaderForwardMobile::data->default_specialization);
		_render_list_with_draw_list(&render_list_params, p_fb);
	}
	RD::draw_command_end_label();
}

void RenderForwardMobile::base_uniforms_changed()
{
	if (!data->render_base_uniform_set.is_null() && RD::uniform_set_is_valid(data->render_base_uniform_set)) {
		RD::free_rid(data->render_base_uniform_set);
	}
	data->render_base_uniform_set = RID();
}

void RenderForwardMobile::_update_render_base_uniform_set()
{
	if (data->render_base_uniform_set.is_null() || !RD::uniform_set_is_valid(data->render_base_uniform_set) ||
		(data->lightmap_texture_array_version != RendererRD::LightStorage::lightmap_array_get_version())) {
		if (data->render_base_uniform_set.is_valid() &&
			RD::uniform_set_is_valid(data->render_base_uniform_set)) {
			RD::free_rid(data->render_base_uniform_set);
		}

		data->lightmap_texture_array_version = RendererRD::LightStorage::lightmap_array_get_version();

		thread_local LocalVector<RD::Uniform> uniforms;
		uniforms.clear();

		{
			RD::Uniform u;
			u.binding = 2;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
			u.append_id(SceneShaderForwardMobile::data->shadow_sampler);
			u.immutable_sampler = true;
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 3;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_omni_light_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 4;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_spot_light_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 5;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_area_light_buffer());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 6;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::LightStorage::get_reflection_probe_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 7;
			u.uniform_type = RDC::UNIFORM_TYPE_UNIFORM_BUFFER;
			u.append_id(RendererRD::LightStorage::get_directional_light_buffer());
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 8;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(data->scene_state.lightmap_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 9;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(data->scene_state.lightmap_capture_buffer);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 10;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			RID decal_atlas =
				RendererRD::TextureStorage::decal_atlas_get_texture();
			u.append_id(decal_atlas);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 11;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			RID decal_atlas =
				RendererRD::TextureStorage::decal_atlas_get_texture_srgb();
			u.append_id(decal_atlas);
			uniforms.push_back(u);
		}
		{
			RD::Uniform u;
			u.binding = 12;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.append_id(RendererRD::TextureStorage::get_decal_buffer());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.uniform_type = RDC::UNIFORM_TYPE_STORAGE_BUFFER;
			u.binding = 13;
			u.append_id(RendererRD::MaterialStorage::global_shader_uniforms_get_storage_buffer());
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 14;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CanvasItemTextureFilter::CANVAS_ITEM_TEXTURE_FILTER_LINEAR_WITH_MIPMAPS,
				RSE::CanvasItemTextureRepeat::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			uniforms.push_back(u);
		}

		{ // Lookup-table for Area Lights - Linearly transformed cosines (LTC)
			if (data->ltc.first.is_null() || data->ltc.second.is_null()) {
				Ref<Image> lut1_image;
				int dimensions = LTC_LUT_DIMENSIONS;
				int lut1_bytes = 4 * dimensions * dimensions;
				size_t lut1_size = lut1_bytes * 4; // float

				Vector<uint8_t> lut1_data;
				lut1_data.resize(lut1_size);

				memcpy(lut1_data.ptrw(), LTC_LUT1, lut1_size);
				lut1_image = Image::create_from_data(
					dimensions, dimensions, false, Image::FORMAT_RGBAF, lut1_data);

				data->ltc.first = Renderer::texture_2d_create(lut1_image);

				int lut2_bytes = 4 * dimensions * dimensions;
				size_t lut2_size = lut2_bytes * 4;

				Ref<Image> lut2_image;
				Vector<uint8_t> lut2_data;
				lut2_data.resize(lut2_size);

				memcpy(lut2_data.ptrw(), LTC_LUT2, lut2_size);
				lut2_image = Image::create_from_data(
					dimensions, dimensions, false, Image::FORMAT_RGBAF, lut2_data);

				data->ltc.second = Renderer::texture_2d_create(lut2_image);
			}
		}

		{
			RD::Uniform u;
			u.binding = 15;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			u.append_id(RendererRD::TextureStorage::texture_get_rd_texture(
				data->ltc.first));
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 16;
			u.uniform_type = RDC::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE;
			u.append_id(RendererRD::MaterialStorage::sampler_rd_get_default(
				RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED));
			u.append_id(RendererRD::TextureStorage::texture_get_rd_texture(
				data->ltc.second));
			uniforms.push_back(u);
		}

		{
			RD::Uniform u;
			u.binding = 17;
			u.uniform_type = RDC::UNIFORM_TYPE_TEXTURE;
			RID decal_atlas =
				RendererRD::TextureStorage::area_light_atlas_get_texture();
			u.append_id(decal_atlas);
			uniforms.push_back(u);
		}

		data->render_base_uniform_set = UniformSetCacheRD::get_cache_vec(
			SceneShaderForwardMobile::data->default_shader_rd, SCENE_UNIFORM_SET, uniforms);
	}
}

RID RenderForwardMobile::_render_buffers_get_normal_texture(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	return RID();
}

RID RenderForwardMobile::_render_buffers_get_velocity_texture(
	Ref<RenderSceneBuffersRD> p_render_buffers)
{
	return RID();
}

void RenderForwardMobile::SceneState::grow_instance_buffer(
	RenderListType p_render_list, uint32_t p_req_element_count, bool p_append)
{
	if (p_req_element_count > 0) {
		if (instance_buffer[p_render_list].get_size(0u) <
			p_req_element_count * sizeof(SceneState::InstanceData)) {
			instance_buffer[p_render_list].uninit();
			uint32_t new_size = Math::nearest_power_of_2_templated(
				MAX(uint64_t(INSTANCE_DATA_BUFFER_MIN_SIZE), p_req_element_count));
			instance_buffer[p_render_list].set_storage_size(
				0u, new_size * sizeof(SceneState::InstanceData));
			curr_gpu_ptr[p_render_list] = nullptr;
		}

		const bool must_remap = instance_buffer[p_render_list].prepare_for_map(p_append);
		if (must_remap) {
			curr_gpu_ptr[p_render_list] = nullptr;
		}
	}
}

void RenderForwardMobile::_fill_instance_data(
	RenderListType p_render_list, uint32_t p_offset, int32_t p_max_elements, bool p_update_buffer)
{
	RenderList* rl = &data->render_list[p_render_list];
	uint32_t element_total = p_max_elements >= 0 ? uint32_t(p_max_elements) : rl->elements.size();

	rl->element_info.resize(p_offset + element_total);

	uint64_t frame = RendererCompositor::get_frame_number();

	data->scene_state.grow_instance_buffer(p_render_list, p_offset + element_total, p_offset != 0u);
	if (!data->scene_state.curr_gpu_ptr[p_render_list] && element_total > 0u) {
		// The old buffer was replaced for another larger one. We must start copying from scratch.
		element_total += p_offset;
		p_offset = 0u;
		data->scene_state.curr_gpu_ptr[p_render_list] = reinterpret_cast<SceneState::InstanceData*>(
			data->scene_state.instance_buffer[p_render_list].map_raw_for_upload(0u));
	}
	for (uint32_t i = 0; i < element_total; i++) {
		GeometryInstanceSurfaceDataCache* surface = rl->elements[i + p_offset];
		GeometryInstanceForwardMobile* inst = surface->owner;

		SceneState::InstanceData instance_data;

		if (inst->prev_transform_dirty && frame > inst->prev_transform_change_frame &&
			inst->prev_transform_change_frame) {
			inst->prev_transform = inst->transform;
			inst->prev_transform_dirty = false;
		}

		if (inst->store_transform_cache) {
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				inst->transform, instance_data.transform);
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				inst->prev_transform, instance_data.prev_transform);

#ifdef REAL_T_IS_DOUBLE
			// Split the origin into two components, the float approximation and the missing
			// precision. In the shader we will combine these back together to restore the lost
			// precision.
			RendererRD::MaterialStorage::split_double(inst->transform.origin.x,
				&instance_data.transform[3], &instance_data.model_precision[0]);
			RendererRD::MaterialStorage::split_double(inst->transform.origin.y,
				&instance_data.transform[7], &instance_data.model_precision[1]);
			RendererRD::MaterialStorage::split_double(inst->transform.origin.z,
				&instance_data.transform[11], &instance_data.model_precision[2]);
			RendererRD::MaterialStorage::split_double(inst->prev_transform.origin.x,
				&instance_data.prev_transform[3], &instance_data.prev_model_precision[0]);
			RendererRD::MaterialStorage::split_double(inst->prev_transform.origin.y,
				&instance_data.prev_transform[7], &instance_data.prev_model_precision[1]);
			RendererRD::MaterialStorage::split_double(inst->prev_transform.origin.z,
				&instance_data.prev_transform[11], &instance_data.prev_model_precision[2]);
#endif
		}
		else {
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				Transform3D(), instance_data.transform);
			RendererRD::MaterialStorage::store_transform_transposed_3x4(
				Transform3D(), instance_data.prev_transform);
#ifdef REAL_T_IS_DOUBLE
			memset(instance_data.model_precision, 0, sizeof(instance_data.model_precision));
			memset(
				instance_data.prev_model_precision, 0, sizeof(instance_data.prev_model_precision));
#endif
		}

		instance_data.flags = inst->flags_cache;
		instance_data.gi_offset = inst->gi_offset_cache;
		instance_data.layer_mask = inst->layer_mask;
		instance_data.instance_uniforms_ofs = uint32_t(inst->shader_uniforms_offset);
		instance_data.set_lightmap_uv_scale(inst->lightmap_uv_scale);

		AABB surface_aabb = AABB(Vector3(0.0, 0.0, 0.0), Vector3(1.0, 1.0, 1.0));
		uint64_t format = RendererRD::MeshStorage::mesh_surface_get_format(surface->surface);
		Vector4 uv_scale = Vector4(0.0, 0.0, 0.0, 0.0);

		if (format & RSE::ARRAY_FLAG_COMPRESS_ATTRIBUTES) {
			surface_aabb = RendererRD::MeshStorage::mesh_surface_get_aabb(surface->surface);
			uv_scale = RendererRD::MeshStorage::mesh_surface_get_uv_scale(surface->surface);
		}

		fill_push_constant_instance_indices(&instance_data, inst);

		instance_data.set_compressed_aabb(surface_aabb);
		instance_data.set_uv_scale(uv_scale);

		data->scene_state.curr_gpu_ptr[p_render_list][i + p_offset] = instance_data;

		RenderElementInfo& element_info = rl->element_info[p_offset + i];

		// Sets lod_index and uses_lightmap at once.
		element_info = uint32_t(surface->sort_keys[0] & 0x1FF);
	}

	if (p_update_buffer && element_total > 0u) {
		RenderingDevice::buffer_flush(data->scene_state.instance_buffer[p_render_list]._get(0u));
	}
}

void RenderForwardMobile::_fill_render_list(RenderListType p_render_list,
	const RenderDataRD* p_render_data, PassMode p_pass_mode, bool p_append)
{
	if (p_render_list == RENDER_LIST_OPAQUE) {
		data->scene_state.used_screen_texture = false;
		data->scene_state.used_depth_texture = false;
		data->scene_state.used_lightmap = false;
	}
	uint32_t lightmap_captures_used = 0;

	Plane near_plane(-p_render_data->scene_data->cam_transform.basis.get_column(Vector3::AXIS_Z),
		p_render_data->scene_data->cam_transform.origin);
	near_plane.d += p_render_data->scene_data->cam_projection.get_z_near();
	float z_max = p_render_data->scene_data->cam_projection.get_z_far() -
				  p_render_data->scene_data->cam_projection.get_z_near();

	RenderList* rl = &data->render_list[p_render_list];

	// Parse any updates on our geometry, updates surface caches and such
	_update_dirty_geometry_instances();

	if (!p_append) {
		rl->clear();
		if (p_render_list == RENDER_LIST_OPAQUE) {
			data->render_list[RENDER_LIST_ALPHA].clear(); // opaque fills alpha too
		}
	}

	// fill list

	for (int i = 0; i < (int)p_render_data->instances->size(); i++) {
		GeometryInstanceForwardMobile* inst =
			static_cast<GeometryInstanceForwardMobile*>((*p_render_data->instances)[i]);

		Vector3 center = inst->transform.origin;
		if (p_render_data->scene_data->cam_orthogonal) {
			if (inst->use_aabb_center) {
				center = inst->transformed_aabb.get_support(-near_plane.normal);
			}
			inst->depth = near_plane.distance_to(center) - inst->sorting_offset;
		}
		else {
			if (inst->use_aabb_center) {
				center = inst->transformed_aabb.position + (inst->transformed_aabb.size * 0.5);
			}
			inst->depth = p_render_data->scene_data->cam_transform.origin.distance_to(center) -
						  inst->sorting_offset;
		}
		uint32_t depth_layer = CLAMP(int(inst->depth * 16 / z_max), 0, 15);

		uint32_t flags = inst->base_flags; // fill flags if appropriate

		if (inst->non_uniform_scale) {
			flags |= INSTANCE_DATA_FLAGS_NON_UNIFORM_SCALE;
		}

		bool uses_lightmap = false;
		// bool uses_gi = false;

		if (p_render_list == RENDER_LIST_OPAQUE) {
			if (inst->lightmap_instance.is_valid()) {
				int32_t lightmap_cull_index = -1;
				for (uint32_t j = 0; j < data->scene_state.lightmaps_used; j++) {
					if (data->scene_state.lightmap_ids[j] == inst->lightmap_instance) {
						lightmap_cull_index = j;
						break;
					}
				}
				if (lightmap_cull_index >= 0) {
					inst->gi_offset_cache = inst->lightmap_slice_index << 16;
					inst->gi_offset_cache |= lightmap_cull_index;
					flags |= INSTANCE_DATA_FLAG_USE_LIGHTMAP;
					if (data->scene_state.lightmap_has_sh[lightmap_cull_index]) {
						flags |= INSTANCE_DATA_FLAG_USE_SH_LIGHTMAP;
					}
					uses_lightmap = true;
				}
				else {
					inst->gi_offset_cache = 0xFFFFFFFF;
				}

			}
			else if (inst->lightmap_sh) {
				if (lightmap_captures_used < data->scene_state.max_lightmap_captures) {
					const Color* src_capture = inst->lightmap_sh->data();
					LightmapCaptureData& lcd =
						data->scene_state.lightmap_captures[lightmap_captures_used];
					for (int j = 0; j < 9; j++) {
						lcd[j * 4 + 0] = src_capture[j].r;
						lcd[j * 4 + 1] = src_capture[j].g;
						lcd[j * 4 + 2] = src_capture[j].b;
						lcd[j * 4 + 3] = src_capture[j].a;
					}
					flags |= INSTANCE_DATA_FLAG_USE_LIGHTMAP_CAPTURE;
					inst->gi_offset_cache = lightmap_captures_used;
					lightmap_captures_used++;
					uses_lightmap = true;
				}
			}
		}
		inst->flags_cache = flags;

		GeometryInstanceSurfaceDataCache* surf = inst->surface_caches;

		float lod_distance = 0.0;

		if (p_render_data->scene_data->cam_orthogonal) {
			lod_distance = 1.0;
		}
		else {
			Vector3 aabb_min = inst->transformed_aabb.position;
			Vector3 aabb_max = inst->transformed_aabb.position + inst->transformed_aabb.size;
			Vector3 camera_position = p_render_data->scene_data->main_cam_transform.origin;
			Vector3 surface_distance = Vector3(0.0, 0.0, 0.0)
										   .max(aabb_min - camera_position)
										   .max(camera_position - aabb_max);

			lod_distance = surface_distance.length();
		}

		while (surf) {
			surf->set_sort_uses_lightmap(0);

			// LOD

			if (p_render_data->scene_data->screen_mesh_lod_threshold > 0.0 &&
				RendererRD::MeshStorage::mesh_surface_has_lod(surf->surface)) {
				uint32_t indices = 0;
				surf->set_sort_lod_index(RendererRD::MeshStorage::mesh_surface_get_lod(surf->surface,
					inst->lod_model_scale * inst->lod_bias,
					lod_distance * p_render_data->scene_data->lod_distance_multiplier,
					p_render_data->scene_data->screen_mesh_lod_threshold, indices));
				if (p_render_data->render_info) {
					indices = _indices_to_primitives_srv(surf->primitive, indices);
					if (p_render_list == RENDER_LIST_OPAQUE) { // opaque
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += indices;
					}
					else if (p_render_list == RENDER_LIST_SECONDARY) { // shadow
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += indices;
					}
				}
			}
			else {
				surf->set_sort_lod_index(0);
				if (p_render_data->render_info) {
					uint32_t to_draw =
						RendererRD::MeshStorage::mesh_surface_get_vertices_drawn_count(
							surf->surface);
					to_draw = _indices_to_primitives_srv(surf->primitive, to_draw);
					to_draw *= inst->instance_count;
					if (p_render_list == RENDER_LIST_OPAQUE) { // opaque
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_VISIBLE]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += to_draw;
					}
					else if (p_render_list == RENDER_LIST_SECONDARY) { // shadow
						(*p_render_data->render_info)[RSE::VIEWPORT_RENDER_INFO_TYPE_SHADOW]
								  [RSE::VIEWPORT_RENDER_INFO_PRIMITIVES_IN_FRAME] += to_draw;
					}
				}
			}

			// ADD Element
			if (p_pass_mode == PASS_MODE_COLOR || p_pass_mode == PASS_MODE_COLOR_TRANSPARENT ||
				p_pass_mode == PASS_MODE_MOTION_VECTORS) {
#ifdef DEBUG_ENABLED
				bool force_alpha = unlikely(RendererSceneRenderRD::get_debug_draw_mode() ==
											RSE::VIEWPORT_DEBUG_DRAW_OVERDRAW);
#else
				bool force_alpha = false;
#endif
				if (!force_alpha &&
					(surf->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE)) {
					rl->add_element(surf);
				}
				if (force_alpha ||
					(surf->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA)) {
					data->render_list[RENDER_LIST_ALPHA].add_element(surf);
				}

				if (uses_lightmap) {
					surf->set_sort_uses_lightmap(1); // This needs to become our lightmap index but
												  // we'll do that in a separate PR.
					data->scene_state.used_lightmap = true;
				}

				if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_SCREEN_TEXTURE) {
					data->scene_state.used_screen_texture = true;
				}
				if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_DEPTH_TEXTURE) {
					data->scene_state.used_depth_texture = true;
				}
				if ((surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_STENCIL) &&
					!force_alpha &&
					(surf->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									   GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE))) {
					data->scene_state.used_opaque_stencil = true;
				}

			}
			else if (p_pass_mode == PASS_MODE_SHADOW || p_pass_mode == PASS_MODE_SHADOW_DP) {
				if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW) {
					rl->add_element(surf);
				}
			}
			else if (p_pass_mode == PASS_MODE_DEPTH_MATERIAL) {
				if (surf->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA)) {
					rl->add_element(surf);
				}
			}
			else {
				if (surf->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE)) {
					rl->add_element(surf);
				}
			}

			surf->set_sort_depth_layer(depth_layer);

			surf = surf->next;
		}
	}
}

void RenderForwardMobile::_setup_environment(const RenderDataRD* p_render_data, bool p_no_fog,
	const Size2i& p_screen_size, const Size2& p_viewport_size, const Color& p_default_bg_color,
	bool p_opaque_render_buffers, bool p_pancake_shadows)
{
	RID env = RendererSceneRender::is_environment(p_render_data->environment)
				  ? p_render_data->environment
				  : RID();
	RID reflection_probe_instance =
		p_render_data->reflection_probe.is_valid()
			? RendererRD::LightStorage::reflection_probe_instance_get_probe(
				  p_render_data->reflection_probe)
			: RID();

	// May do this earlier in RenderSceneRenderRD::render_scene
	if (data->scene_state.uniform_buffers.get_size(0u) == 0u) {
		data->scene_state.uniform_buffers.set_uniform_size(
			0u, p_render_data->scene_data->get_uniform_buffer_size_bytes());
	}

	float luminance_multiplier = p_render_data->render_buffers.is_valid()
									 ? p_render_data->render_buffers->get_luminance_multiplier()
									 : 1.0;

	// Start a new setup.
	data->scene_state.uniform_buffers.prepare_for_upload();
	p_render_data->scene_data->update_ubo(data->scene_state.uniform_buffers.get_for_upload(0u),
		RendererSceneRenderRD::get_debug_draw_mode(), env, reflection_probe_instance,
		p_render_data->camera_attributes, p_pancake_shadows, p_screen_size, p_viewport_size,
		p_default_bg_color, luminance_multiplier, p_opaque_render_buffers, false);
}

RenderGeometryInstance* RenderForwardMobile::geometry_instance_create(RID p_base)
{
	RSE::InstanceType type = RendererUtilities::get_base_type(p_base);
	ERR_FAIL_COND_V(!((1 << type) & RSE::INSTANCE_GEOMETRY_MASK), nullptr);

	GeometryInstanceForwardMobile* ginstance = data->geometry_instance_alloc.alloc();
	ginstance->data = memnew(GeometryInstanceForwardMobile::Data);

	ginstance->data->base = p_base;
	ginstance->data->base_type = type;
	ginstance->data->dependency_tracker.userdata = ginstance;
	ginstance->data->dependency_tracker.changed_callback = _geometry_instance_dependency_changed;
	ginstance->data->dependency_tracker.deleted_callback = _geometry_instance_dependency_deleted;

	ginstance->_mark_dirty();

	return ginstance;
}

void RendererSceneRenderImplementation::RenderForwardMobile::GeometryInstanceForwardMobile::
	set_transform(
		const Transform3D& p_transform, const AABB& p_aabb, const AABB& p_transformed_aabb)
{
	uint64_t frame = RendererCompositor::get_frame_number();
	if (frame != prev_transform_change_frame) {
		prev_transform = transform;
		prev_transform_change_frame = frame;
		prev_transform_dirty = true;
	}

	RenderGeometryInstance::set_transform(p_transform, p_aabb, p_transformed_aabb);
}

void RenderForwardMobile::GeometryInstanceForwardMobile::set_use_lightmap(
	RID p_lightmap_instance, const Rect2& p_lightmap_uv_scale, int p_lightmap_slice_index)
{
	lightmap_instance = p_lightmap_instance;
	lightmap_uv_scale = p_lightmap_uv_scale;
	lightmap_slice_index = p_lightmap_slice_index;

	_mark_dirty();
}

void RenderForwardMobile::GeometryInstanceForwardMobile::set_lightmap_capture(const Color* p_sh9)
{
	if (p_sh9) {
		if (lightmap_sh == nullptr) {
			lightmap_sh =
				RenderForwardMobile::data->geometry_instance_lightmap_sh.alloc();
		}

		memcpy(lightmap_sh->data(), p_sh9, sizeof(Color) * 9);
	}
	else {
		if (lightmap_sh != nullptr) {
			RenderForwardMobile::data->geometry_instance_lightmap_sh.free(lightmap_sh);
			lightmap_sh = nullptr;
		}
	}
	_mark_dirty();
}

void RenderForwardMobile::geometry_instance_free(RenderGeometryInstance* p_geometry_instance)
{
	GeometryInstanceForwardMobile* ginstance =
		static_cast<GeometryInstanceForwardMobile*>(p_geometry_instance);
	ERR_FAIL_NULL(ginstance);
	if (ginstance->lightmap_sh != nullptr) {
		data->geometry_instance_lightmap_sh.free(ginstance->lightmap_sh);
	}
	GeometryInstanceSurfaceDataCache* surf = ginstance->surface_caches;
	while (surf) {
		GeometryInstanceSurfaceDataCache* next = surf->next;
		data->geometry_instance_surface_alloc.free(surf);
		surf = next;
	}
	memdelete(ginstance->data);
	data->geometry_instance_alloc.free(ginstance);
}

uint32_t RenderForwardMobile::geometry_instance_get_pair_mask()
{
	return ((1 << RSE::INSTANCE_LIGHT) + (1 << RSE::INSTANCE_REFLECTION_PROBE) +
			(1 << RSE::INSTANCE_DECAL));
}

uint32_t RenderForwardMobile::get_max_lights_total()
{
	return (uint32_t)RenderForwardMobile::get_max_elements();
}

uint32_t RenderForwardMobile::get_max_lights_per_mesh() { return (uint32_t)MAX_RDL_CULL; }

void RenderForwardMobile::GeometryInstanceForwardMobile::clear_light_instances()
{
	omni_light_count = 0;
	spot_light_count = 0;
	area_light_count = 0;
}

void RenderForwardMobile::GeometryInstanceForwardMobile::pair_light_instance(
	const RID p_light_instance, RSE::LightType light_type, uint32_t placement_idx)
{
	if (placement_idx < (uint32_t)MAX_RDL_CULL) {
		RendererRD::ForwardID light_id =
			RendererRD::LightStorage::light_instance_get_forward_id(
				p_light_instance);
		switch (light_type) {
		case RSE::LIGHT_OMNI: {
			omni_lights[placement_idx] = light_id;
			if (placement_idx >= omni_light_count) {
				omni_light_count = placement_idx + 1;
			}
		} break;
		case RSE::LIGHT_SPOT: {
			spot_lights[placement_idx] = light_id;
			if (placement_idx >= spot_light_count) {
				spot_light_count = placement_idx + 1;
			}
		} break;
		case RSE::LIGHT_AREA: {
			area_lights[placement_idx] = light_id;
			if (placement_idx >= area_light_count) {
				area_light_count = placement_idx + 1;
			}
		} break;
		default:
			break;
		}
	}
}

void RenderForwardMobile::GeometryInstanceForwardMobile::pair_reflection_probe_instances(
	const RID* p_reflection_probe_instances, uint32_t p_reflection_probe_instance_count)
{
	reflection_probe_count = p_reflection_probe_instance_count < (uint32_t)MAX_RDL_CULL
								 ? p_reflection_probe_instance_count
								 : (uint32_t)MAX_RDL_CULL;
	for (uint32_t i = 0; i < reflection_probe_count; i++) {
		reflection_probes[i] =
			RendererRD::LightStorage::reflection_probe_instance_get_forward_id(
				p_reflection_probe_instances[i]);
	}
}

void RenderForwardMobile::GeometryInstanceForwardMobile::pair_decal_instances(
	const RID* p_decal_instances, uint32_t p_decal_instance_count)
{
	decals_count = p_decal_instance_count < (uint32_t)MAX_RDL_CULL ? p_decal_instance_count
																   : (uint32_t)MAX_RDL_CULL;
	for (uint32_t i = 0; i < decals_count; i++) {
		decals[i] = RendererRD::TextureStorage::decal_instance_get_forward_id(
			p_decal_instances[i]);
	}
}

void RenderForwardMobile::GeometryInstanceForwardMobile::set_softshadow_projector_pairing(
	bool p_softshadow, bool p_projector)
{
	use_projector = p_projector;
	use_soft_shadow = p_softshadow;
}

void RenderForwardMobile::GeometryInstanceForwardMobile::_mark_dirty()
{
	if (dirty_list_element.in_list()) {
		return;
	}

	// clear surface caches
	GeometryInstanceSurfaceDataCache* surf = surface_caches;

	while (surf) {
		GeometryInstanceSurfaceDataCache* next = surf->next;
		RenderForwardMobile::data->geometry_instance_surface_alloc.free(surf);
		surf = next;
	}

	surface_caches = nullptr;

	RenderForwardMobile::data->geometry_instance_dirty_list.add(&dirty_list_element);
}

void RenderForwardMobile::_update_global_pipeline_data_requirements_from_light_storage()
{
	_gpd_set(data->global_pipeline_data_required, GPD_USE_SHADOW_CUBEMAPS, RendererRD::LightStorage::get_shadow_cubemaps_used());
	_gpd_set(data->global_pipeline_data_required, GPD_USE_SHADOW_DUAL_PARABOLOID, RendererRD::LightStorage::get_shadow_dual_paraboloid_used());
}

void RenderForwardMobile::_geometry_instance_add_surface_with_material(
	GeometryInstanceForwardMobile* ginstance, uint32_t p_surface,
	SceneShaderForwardMobile::MaterialData* p_material, uint32_t p_material_id,
	uint32_t p_shader_id, RID p_mesh)
{
	uint32_t flags = 0;

	if (p_material->shader_data->uses_sss) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SUBSURFACE_SCATTERING;
	}

	if (p_material->shader_data->uses_screen_texture) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SCREEN_TEXTURE;
		data->global_surface_screen_texture_used = true;
	}

	if (p_material->shader_data->uses_depth_texture) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_DEPTH_TEXTURE;
		data->global_surface_depth_texture_used = true;
	}

	if (p_material->shader_data->uses_normal_texture) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_NORMAL_TEXTURE;
	}

	if (ginstance->data->cast_double_sided_shadows) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_DOUBLE_SIDED_SHADOWS;
	}

	if (p_material->shader_data->stencil_enabled) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_STENCIL;
	}

	if (p_material->shader_data->uses_alpha_pass()) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA;
		if (p_material->shader_data->uses_depth_in_alpha_pass()) {
			flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH;
			flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW;
		}
	}
	else {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE;
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH;
		flags |= GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW;
	}

	if (p_material->shader_data->uses_particle_trails) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_PARTICLE_TRAILS;
	}

	if (p_material->shader_data->stencil_enabled) {
		if (p_material->shader_data->stencil_flags &
			SceneShaderForwardMobile::ShaderData::STENCIL_FLAG_READ) {
			// Stencil materials which read from the stencil buffer must be in the alpha pass.
			// This is critical to preserve compatibility once we'll have the compositor.
			if (!(flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA)) {
				String shader_path = p_material->shader_data->path.is_empty()
										 ? ""
										 : "(" + p_material->shader_data->path + ")";
				ERR_PRINT_ED(vformat("Attempting to use a shader %s that reads stencil but is not "
									 "in the alpha queue. Ensure the material uses alpha blending "
									 "or has depth_draw disabled or depth_test disabled.",
					shader_path));
			}
		}
	}

	SceneShaderForwardMobile::MaterialData* material_shadow = nullptr;
	void* surface_shadow = nullptr;
	if (p_material->shader_data->uses_shared_shadow_material()) {
		flags |= GeometryInstanceSurfaceDataCache::FLAG_USES_SHARED_SHADOW_MATERIAL;
		material_shadow = static_cast<SceneShaderForwardMobile::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				SceneShaderForwardMobile::data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));

		RID shadow_mesh = RendererRD::MeshStorage::mesh_get_shadow_mesh(p_mesh);

		if (shadow_mesh.is_valid()) {
			surface_shadow = RendererRD::MeshStorage::mesh_get_surface(shadow_mesh, p_surface);
		}

	}
	else {
		material_shadow = p_material;
	}

	GeometryInstanceSurfaceDataCache* sdcache = data->geometry_instance_surface_alloc.alloc();

	sdcache->flags = flags;

	sdcache->shader = p_material->shader_data;
	sdcache->material = p_material;
	sdcache->material_uniform_set = p_material->uniform_set;
	sdcache->surface = RendererRD::MeshStorage::mesh_get_surface(p_mesh, p_surface);
	sdcache->primitive = RendererRD::MeshStorage::mesh_surface_get_primitive(sdcache->surface);
	sdcache->surface_index = p_surface;

	if (ginstance->data->dirty_dependencies) {
		RendererUtilities::base_update_dependency(p_mesh, &ginstance->data->dependency_tracker);
	}

	// shadow
	sdcache->shader_shadow = material_shadow->shader_data;
	sdcache->material_uniform_set_shadow = material_shadow->uniform_set;

	sdcache->surface_shadow = surface_shadow ? surface_shadow : sdcache->surface;

	sdcache->owner = ginstance;

	sdcache->next = ginstance->surface_caches;
	ginstance->surface_caches = sdcache;

	// sortkey

	sdcache->sort_keys[0] = 0;
	sdcache->sort_keys[1] = 0;

	sdcache->set_sort_surface_index(p_surface);
	sdcache->set_sort_material_id_hi((p_material_id & 0xFF000000) >> 24);
	sdcache->set_sort_material_id_lo(p_material_id & 0x00FFFFFF);
	sdcache->set_sort_shader_id(p_shader_id);
	sdcache->set_sort_geometry_id(p_mesh.get_local_index());
	sdcache->set_sort_priority(p_material->priority);

	uint64_t format = RendererRD::MeshStorage::mesh_surface_get_format(sdcache->surface);
	if (p_material->shader_data->uses_tangent && !p_material->shader_data->writes_tangent &&
		!(format & RSE::ARRAY_FORMAT_TANGENT)) {
		String shader_path = p_material->shader_data->path.is_empty()
								 ? ""
								 : "(" + p_material->shader_data->path + ")";
		String mesh_path = RendererRD::MeshStorage::mesh_get_path(p_mesh).is_empty()
							   ? ""
							   : "(" + RendererRD::MeshStorage::mesh_get_path(p_mesh) + ")";
		WARN_PRINT_ED(vformat(
			"Attempting to use a shader %s that requires tangents with a mesh %s that doesn't "
			"contain tangents. Ensure that meshes are imported with the 'ensure_tangents' option. "
			"If creating your own meshes, add an `ARRAY_TANGENT` array (when using ArrayMesh) or "
			"call `generate_tangents()` (when using SurfaceTool).",
			shader_path, mesh_path));
	}

#if PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION
	if (!sdcache->compilation_dirty_element.in_list()) {
		data->geometry_surface_compilation_dirty_list.add(&sdcache->compilation_dirty_element);
	}

	if (!sdcache->compilation_all_element.in_list()) {
		data->geometry_surface_compilation_all_list.add(&sdcache->compilation_all_element);
	}
#endif
}

void RenderForwardMobile::_geometry_instance_add_surface_with_material_chain(
	GeometryInstanceForwardMobile* ginstance, uint32_t p_surface,
	SceneShaderForwardMobile::MaterialData* p_material, RID p_mat_src, RID p_mesh)
{
	SceneShaderForwardMobile::MaterialData* material = p_material;

	_geometry_instance_add_surface_with_material(ginstance, p_surface, material,
		p_mat_src.get_local_index(), RendererRD::MaterialStorage::material_get_shader_id(p_mat_src), p_mesh);

	while (material->next_pass.is_valid()) {
		RID next_pass = material->next_pass;
		material = static_cast<SceneShaderForwardMobile::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				next_pass, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (!material || !material->shader_data->is_valid()) {
			break;
		}
		if (ginstance->data->dirty_dependencies) {
			RendererRD::MaterialStorage::material_update_dependency(
				next_pass, &ginstance->data->dependency_tracker);
		}
		_geometry_instance_add_surface_with_material(ginstance, p_surface, material,
			next_pass.get_local_index(), RendererRD::MaterialStorage::material_get_shader_id(next_pass),
			p_mesh);
	}
}

void RenderForwardMobile::_geometry_instance_add_surface(
	GeometryInstanceForwardMobile* ginstance, uint32_t p_surface, RID p_material, RID p_mesh)
{
	RID m_src;

	m_src = ginstance->data->material_override.is_valid() ? ginstance->data->material_override
														  : p_material;

	SceneShaderForwardMobile::MaterialData* material = nullptr;

	if (m_src.is_valid()) {
		material = static_cast<SceneShaderForwardMobile::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				m_src, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (!material || !material->shader_data->is_valid()) {
			material = nullptr;
		}
	}

	if (material) {
		if (ginstance->data->dirty_dependencies) {
			RendererRD::MaterialStorage::material_update_dependency(
				m_src, &ginstance->data->dependency_tracker);
		}
	}
	else {
		material = static_cast<SceneShaderForwardMobile::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				SceneShaderForwardMobile::data->default_material, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		m_src = SceneShaderForwardMobile::data->default_material;
	}

	ERR_FAIL_NULL(material);

	_geometry_instance_add_surface_with_material_chain(
		ginstance, p_surface, material, m_src, p_mesh);

	if (ginstance->data->material_overlay.is_valid()) {
		m_src = ginstance->data->material_overlay;

		material = static_cast<SceneShaderForwardMobile::MaterialData*>(
			RendererRD::MaterialStorage::material_get_data(
				m_src, RendererRD::MaterialStorage::SHADER_TYPE_3D));
		if (material && material->shader_data->is_valid()) {
			if (ginstance->data->dirty_dependencies) {
				RendererRD::MaterialStorage::material_update_dependency(
					m_src, &ginstance->data->dependency_tracker);
			}

			_geometry_instance_add_surface_with_material_chain(
				ginstance, p_surface, material, m_src, p_mesh);
		}
	}
}

void RenderForwardMobile::_geometry_instance_update(RenderGeometryInstance* p_geometry_instance)
{
	GeometryInstanceForwardMobile* ginstance =
		static_cast<GeometryInstanceForwardMobile*>(p_geometry_instance);

	if (ginstance->data->dirty_dependencies) {
		ginstance->data->dependency_tracker.update_begin();
	}

	// add geometry for drawing
	switch (ginstance->data->base_type) {
	case RSE::INSTANCE_MESH: {
		const RID* materials = nullptr;
		uint32_t surface_count;
		RID mesh = ginstance->data->base;

		materials =
			RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
		if (materials) {
			// if no materials, no surfaces.
			const RID* inst_materials = ginstance->data->surface_materials.ptr();
			uint32_t surf_mat_count = ginstance->data->surface_materials.size();

			for (uint32_t j = 0; j < surface_count; j++) {
				RID material = (j < surf_mat_count && inst_materials[j].is_valid())
								   ? inst_materials[j]
								   : materials[j];
				_geometry_instance_add_surface(ginstance, j, material, mesh);
			}
		}

		ginstance->instance_count = 1;

	} break;

	case RSE::INSTANCE_MULTIMESH: {
		RID mesh = RendererRD::MeshStorage::_multimesh_get_mesh(ginstance->data->base);
		if (mesh.is_valid()) {
			const RID* materials = nullptr;
			uint32_t surface_count;

			materials =
				RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
			if (materials) {
				for (uint32_t j = 0; j < surface_count; j++) {
					_geometry_instance_add_surface(ginstance, j, materials[j], mesh);
				}
			}

			ginstance->instance_count =
				RendererRD::MeshStorage::multimesh_get_instances_to_draw(ginstance->data->base);
		}

	} break;
#if 0
		case RSE::INSTANCE_IMMEDIATE: {
			RasterizerStorageGLES3::Immediate *immediate = storage->immediate_owner.get_or_null(inst->base);
			ERR_CONTINUE(!immediate);

			_add_geometry(immediate, inst, nullptr, -1, p_depth_pass, p_shadow_pass);

		} break;
#endif
	case RSE::INSTANCE_PARTICLES: {
		int draw_passes = RendererRD::ParticlesStorage::particles_get_draw_passes(ginstance->data->base);

		for (int j = 0; j < draw_passes; j++) {
			RID mesh = RendererRD::ParticlesStorage::particles_get_draw_pass_mesh(ginstance->data->base, j);
			if (!mesh.is_valid()) {
				continue;
			}

			const RID* materials = nullptr;
			uint32_t surface_count;

			materials =
				RendererRD::MeshStorage::mesh_get_surface_count_and_materials(mesh, surface_count);
			if (materials) {
				for (uint32_t k = 0; k < surface_count; k++) {
					_geometry_instance_add_surface(ginstance, k, materials[k], mesh);
				}
			}
		}

		ginstance->instance_count =
			RendererRD::ParticlesStorage::particles_get_amount(ginstance->data->base, ginstance->trail_steps);

	} break;

	default: {
	}
	}

	// Fill push constant

	bool store_transform = true;
	ginstance->base_flags = 0;

	if (ginstance->data->base_type == RSE::INSTANCE_MULTIMESH) {
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH;

		if (RendererRD::MeshStorage::multimesh_get_transform_format(ginstance->data->base) ==
			RSE::MULTIMESH_TRANSFORM_2D) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D;
		}
		if (RendererRD::MeshStorage::multimesh_uses_colors(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR;
		}
		if (RendererRD::MeshStorage::multimesh_uses_custom_data(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA;
		}
		if (RendererRD::MeshStorage::multimesh_uses_indirect(ginstance->data->base)) {
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_INDIRECT;
		}

		ginstance->transforms_uniform_set = RendererRD::MeshStorage::multimesh_get_3d_uniform_set(
			ginstance->data->base, SceneShaderForwardMobile::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);

	}
	else if (ginstance->data->base_type == RSE::INSTANCE_PARTICLES) {
		ginstance->base_flags |= INSTANCE_DATA_FLAG_PARTICLES;
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH;
		if (false) { // 2D particles
			ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_FORMAT_2D;
		}

		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_COLOR;
		ginstance->base_flags |= INSTANCE_DATA_FLAG_MULTIMESH_HAS_CUSTOM_DATA;

		// for particles, stride is the trail size
		ginstance->base_flags |=
			(ginstance->trail_steps << INSTANCE_DATA_FLAGS_PARTICLE_TRAIL_SHIFT);

		if (!RendererRD::ParticlesStorage::particles_is_using_local_coords(ginstance->data->base)) {
			store_transform = false;
		}
		ginstance->transforms_uniform_set =
			RendererRD::ParticlesStorage::particles_get_instance_buffer_uniform_set(
				ginstance->data->base, SceneShaderForwardMobile::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);

		if (RendererRD::ParticlesStorage::particles_get_frame_counter(ginstance->data->base) == 0) {
			// Particles haven't been cleared or updated, update once now to ensure they are ready
			// to render.
			RendererRD::ParticlesStorage::update_particles();
		}

		if (ginstance->data->dirty_dependencies) {
			RendererRD::ParticlesStorage::particles_update_dependency(
				ginstance->data->base, &ginstance->data->dependency_tracker);
		}
	}
	else if (ginstance->data->base_type == RSE::INSTANCE_MESH) {
		if (RendererRD::MeshStorage::skeleton_is_valid(ginstance->data->skeleton)) {
			ginstance->transforms_uniform_set =
				RendererRD::MeshStorage::skeleton_get_3d_uniform_set(ginstance->data->skeleton,
					SceneShaderForwardMobile::data->default_shader_rd, TRANSFORMS_UNIFORM_SET);
			if (ginstance->data->dirty_dependencies) {
				RendererRD::MeshStorage::skeleton_update_dependency(
					ginstance->data->skeleton, &ginstance->data->dependency_tracker);
			}
		}
		else {
			ginstance->transforms_uniform_set = RID();
		}
	}

	ginstance->store_transform_cache = store_transform;

	if (ginstance->data->dirty_dependencies) {
		ginstance->data->dependency_tracker.update_end();
		ginstance->data->dirty_dependencies = false;
	}

	ginstance->dirty_list_element.remove_from_list();
}

static RD::FramebufferFormatID _get_color_framebuffer_format_for_pipeline_mobile(
	RDC::DataFormat p_color_format, bool p_can_be_storage, RDC::TextureSamples p_samples,
	RDC::TextureSamples p_target_samples, bool p_vrs, bool p_post_pass, bool p_hdr,
	uint32_t p_view_count)
{
	const bool multisampling = p_samples > RDC::TEXTURE_SAMPLES_1;
	RD::AttachmentFormat attachment;

	RD::AttachmentFormat unused_attachment;
	unused_attachment.usage_flags = RD::AttachmentFormat::UNUSED_ATTACHMENT;

	thread_local Vector<RD::AttachmentFormat> attachments;
	attachments.clear();

	// Color attachment.
	attachment.samples = p_samples;
	attachment.format = p_color_format;
	attachment.usage_flags =
		RenderSceneBuffersRD::get_color_usage_bits(false, multisampling, p_can_be_storage);
	attachments.push_back(attachment);

	// Depth attachment.
	attachment.samples = p_samples;
	attachment.format =
		RenderSceneBuffersRD::get_depth_format(false, multisampling, p_can_be_storage);
	attachment.usage_flags =
		RenderSceneBuffersRD::get_depth_usage_bits(false, multisampling, p_can_be_storage);
	attachments.push_back(attachment);

	if (p_vrs) {
		// VRS attachment.
		attachment.samples = RDC::TEXTURE_SAMPLES_1;
		attachment.format = RenderSceneBuffersRD::get_vrs_format();
		attachment.usage_flags = RenderSceneBuffersRD::get_vrs_usage_bits();
		attachments.push_back(attachment);
	}

	if (multisampling) {
		// Resolve attachment.
		attachment.samples = RDC::TEXTURE_SAMPLES_1;
		attachment.format = p_color_format;
		attachment.usage_flags =
			RenderSceneBuffersRD::get_color_usage_bits(true, false, p_can_be_storage);
		attachments.push_back(attachment);
	}

	RD::FramebufferPass pass;
	thread_local Vector<RD::FramebufferPass> passes;
	passes.clear();
	pass.color_attachments.clear();
	pass.color_attachments.push_back(0);
	pass.depth_attachment = 1;

	if (multisampling) {
		pass.resolve_attachments.push_back(attachments.size() - 1);
	}

	passes.push_back(pass);

	if (p_post_pass) {
		attachment.format =
			RendererRD::TextureStorage::render_target_get_color_format(p_hdr, false);

		if (p_view_count > 1 || p_target_samples == RDC::TEXTURE_SAMPLES_1) {
			attachment.samples = RDC::TEXTURE_SAMPLES_1;
			attachment.usage_flags =
				RendererRD::TextureStorage::render_target_get_color_usage_bits(false);
		}
		else {
			attachment.samples = p_target_samples;
			attachment.usage_flags =
				RendererRD::TextureStorage::render_target_get_color_usage_bits(true);
		}

		attachments.push_back(attachment);

		RD::FramebufferPass blit_pass;
		blit_pass.input_attachments.push_back(multisampling ? (attachments.size() - 2) : 0);
		blit_pass.color_attachments.push_back(attachments.size() - 1);
		passes.push_back(blit_pass);
	}

	int32_t vrs_attachment = p_vrs ? 2 : -1;
	return RD::framebuffer_format_create_multipass(
		attachments, passes, p_view_count, vrs_attachment);
}

static RD::FramebufferFormatID _get_reflection_probe_color_framebuffer_format_for_pipeline_mobile(
	bool p_storage)
{
	RD::AttachmentFormat attachment;
	thread_local Vector<RD::AttachmentFormat> attachments;
	attachments.clear();

	attachment.format = RendererRD::LightStorage::get_reflection_probe_color_format();
	attachment.usage_flags =
		RendererRD::LightStorage::get_reflection_probe_color_usage_bits(p_storage);
	attachments.push_back(attachment);

	attachment.format = RendererRD::LightStorage::get_reflection_probe_depth_format();
	attachment.usage_flags = RendererRD::LightStorage::get_reflection_probe_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(attachments);
}

static RD::FramebufferFormatID _get_shadow_cubemap_framebuffer_format_for_pipeline_mobile()
{
	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	RD::AttachmentFormat attachment;
	attachment.format = RendererRD::LightStorage::get_cubemap_depth_format();
	attachment.usage_flags = RendererRD::LightStorage::get_cubemap_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(Vector<RD::AttachmentFormat>(attachments));
}

static RD::FramebufferFormatID _get_shadow_atlas_framebuffer_format_for_pipeline_mobile(bool p_use_16_bits)
{
	thread_local LocalVector<RD::AttachmentFormat> attachments;
	attachments.clear();

	RD::AttachmentFormat attachment;
	attachment.format = RendererRD::LightStorage::get_shadow_atlas_depth_format(p_use_16_bits);
	attachment.usage_flags = RendererRD::LightStorage::get_shadow_atlas_depth_usage_bits();
	attachments.push_back(attachment);

	return RD::framebuffer_format_create(Vector<RD::AttachmentFormat>(attachments));
}

void RenderForwardMobile::_mesh_compile_pipeline_for_surface(
	SceneShaderForwardMobile::ShaderData* p_shader, void* p_mesh_surface, bool p_instanced_surface,
	RSE::PipelineSource p_source, SceneShaderForwardMobile::ShaderData::PipelineKey& r_pipeline_key,
	Vector<ShaderPipelinePair>* r_pipeline_pairs)
{
	if (data->disable_ubershaders) {
		return;
	}

	uint64_t input_mask = p_shader->get_vertex_input_mask(r_pipeline_key.version, true);
	bool emulate_point_size = p_shader->uses_point_size && SceneShaderForwardMobile::data->emulate_point_size;
	r_pipeline_key.vertex_format_id = RendererRD::MeshStorage::mesh_surface_get_vertex_format(
		p_mesh_surface, input_mask, p_instanced_surface, false, emulate_point_size);
	r_pipeline_key.ubershader = true;
	p_shader->pipeline_hash_map.compile_pipeline(
		r_pipeline_key, r_pipeline_key.hash(), p_source, r_pipeline_key.ubershader);

	if (r_pipeline_pairs != nullptr) {
		r_pipeline_pairs->push_back({p_shader, r_pipeline_key});
	}
}

void RenderForwardMobile::_mesh_compile_pipelines_for_surface(const SurfacePipelineData& p_surface,
	const GlobalPipelineData& p_global, RSE::PipelineSource p_source,
	Vector<ShaderPipelinePair>* r_pipeline_pairs)
{
	bool octmap_use_storage = !((RendererRD::CopyEffects::get_raster_effects() &
									RendererRD::CopyEffects::RASTER_EFFECT_OCTMAP) != 0);

	// Set the attributes common to all pipelines.
	SceneShaderForwardMobile::ShaderData::PipelineKey pipeline_key;
	pipeline_key.cull_mode = RDC::POLYGON_CULL_DISABLED;
	pipeline_key.primitive_type =
		RendererRD::MeshStorage::mesh_surface_get_primitive(std::get<0>(p_surface));
	pipeline_key.wireframe = false;

	const bool multiview_enabled =
		bool(p_global & GPD_USE_MULTIVIEW) && SceneShaderForwardMobile::is_multiview_shader_group_enabled();
	const bool buffers_can_be_storage = _render_buffers_can_be_storage();
	const uint32_t vrs_iterations = bool(p_global & GPD_USE_VRS) ? 2 : 1;

	const uint32_t post_pass_start = bool(p_global & GPD_USE_SEPARATE_POST_PASS) ? 0 : 1;
	const uint32_t post_pass_iterations =
		bool(p_global & GPD_USE_SUBPASS_POST_PASS) ? 2 : (post_pass_start + 1);

	const uint32_t hdr_start = bool(p_global & GPD_USE_LDR_RENDER_TARGET) ? 0 : 1;
	const uint32_t hdr_target_iterations = bool(p_global & GPD_USE_HDR_RENDER_TARGET) ? 2 : 1;

	for (uint32_t use_vrs = 0; use_vrs < vrs_iterations; use_vrs++) {
		for (uint32_t use_post_pass = post_pass_start; use_post_pass < post_pass_iterations;
			 use_post_pass++) {
			const uint32_t hdr_iterations = use_post_pass ? hdr_target_iterations : (hdr_start + 1);
			for (uint32_t use_hdr = hdr_start; use_hdr < hdr_iterations; use_hdr++) {
				const RDC::DataFormat buffers_color_format =
					use_hdr ? RDC::DATA_FORMAT_R16G16B16A16_SFLOAT
							: _render_buffers_get_preferred_color_format();
				pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_COLOR_PASS;
				pipeline_key.framebuffer_format_id =
					_get_color_framebuffer_format_for_pipeline_mobile(buffers_color_format,
						buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)),
						RDC::TextureSamples(((p_global & GPD_TARGET_SAMPLES_MASK) >> GPD_TARGET_SAMPLES_SHIFT)), use_vrs, use_post_pass,
						use_hdr, 1);
				_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface),
					std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

				if (bool(p_global & GPD_USE_LIGHTMAPS) && std::get<8>(p_surface)) {
					pipeline_key.version =
						SceneShaderForwardMobile::SHADER_VERSION_LIGHTMAP_COLOR_PASS;
					_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface),
						std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
				}

				if (multiview_enabled) {
					// View count is assumed to be 2 as the configuration is dependent on the
					// viewport. It's likely a safe assumption for stereo rendering.
					const uint32_t view_count = 2;
					pipeline_key.version =
						SceneShaderForwardMobile::SHADER_VERSION_COLOR_PASS_MULTIVIEW;
					pipeline_key.framebuffer_format_id =
						_get_color_framebuffer_format_for_pipeline_mobile(buffers_color_format,
							buffers_can_be_storage, RDC::TextureSamples((p_global & GPD_TEXTURE_SAMPLES_MASK)),
							RDC::TextureSamples(((p_global & GPD_TARGET_SAMPLES_MASK) >> GPD_TARGET_SAMPLES_SHIFT)), use_vrs, use_post_pass,
							use_hdr, view_count);
					_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface),
						std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

					if (bool(p_global & GPD_USE_LIGHTMAPS) && std::get<8>(p_surface)) {
						pipeline_key.version =
							SceneShaderForwardMobile::SHADER_VERSION_LIGHTMAP_COLOR_PASS_MULTIVIEW;
						_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface),
							std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
					}
				}
			}
		}
	}

	if (bool(p_global & GPD_USE_REFLECTION_PROBES)) {
		pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_COLOR_PASS;
		pipeline_key.framebuffer_format_id =
			_get_reflection_probe_color_framebuffer_format_for_pipeline_mobile(octmap_use_storage);
		_mesh_compile_pipeline_for_surface(std::get<2>(p_surface), std::get<0>(p_surface),
			std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	if (!std::get<7>(p_surface)) {
		return;
	}

	if (bool(p_global & GPD_USE_SHADOW_CUBEMAPS)) {
		pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_SHADOW_PASS;
		pipeline_key.framebuffer_format_id = _get_shadow_cubemap_framebuffer_format_for_pipeline_mobile();
		_mesh_compile_pipeline_for_surface(std::get<3>(p_surface), std::get<1>(p_surface),
			std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);
	}

	const uint32_t use_16_bits_start = bool(p_global & GPD_USE_32_BIT_SHADOWS) ? 0 : 1;
	const uint32_t use_16_bits_iterations = bool(p_global & GPD_USE_16_BIT_SHADOWS) ? 2 : 1;
	for (uint32_t use_16_bits = use_16_bits_start; use_16_bits < use_16_bits_iterations;
		 use_16_bits++) {
		pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_SHADOW_PASS;
		pipeline_key.framebuffer_format_id =
			_get_shadow_atlas_framebuffer_format_for_pipeline_mobile(use_16_bits);
		_mesh_compile_pipeline_for_surface(std::get<3>(p_surface), std::get<1>(p_surface),
			std::get<4>(p_surface), p_source, pipeline_key, r_pipeline_pairs);

		if (bool(p_global & GPD_USE_SHADOW_DUAL_PARABOLOID)) {
			pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_SHADOW_PASS_DP;
			_mesh_compile_pipeline_for_surface(std::get<3>(p_surface),
				std::get<1>(p_surface), std::get<4>(p_surface), p_source, pipeline_key,
				r_pipeline_pairs);
		}

		if (multiview_enabled) {
			pipeline_key.version = SceneShaderForwardMobile::SHADER_VERSION_SHADOW_PASS_MULTIVIEW;
			_mesh_compile_pipeline_for_surface(std::get<3>(p_surface),
				std::get<1>(p_surface), std::get<4>(p_surface), p_source, pipeline_key,
				r_pipeline_pairs);
		}
	}
}

void RenderForwardMobile::_mesh_generate_all_pipelines_for_surface_cache(
	GeometryInstanceSurfaceDataCache* p_surface_cache, const GlobalPipelineData& p_global)
{
	bool uses_alpha_pass =
		(p_surface_cache->flags & GeometryInstanceSurfaceDataCache::FLAG_PASS_ALPHA) != 0;
	SurfacePipelineData surface;
	std::get<0>(surface) = p_surface_cache->surface;
	std::get<1>(surface) = p_surface_cache->surface_shadow;
	std::get<2>(surface) = p_surface_cache->shader;
	std::get<3>(surface) = p_surface_cache->shader_shadow;
	std::get<4>(surface) = p_surface_cache->owner->mesh_instance.is_valid();
	std::get<5>(surface) = !uses_alpha_pass;
	std::get<6>(surface) = uses_alpha_pass;
	std::get<7>(surface) =
		(p_surface_cache->flags & (GeometryInstanceSurfaceDataCache::FLAG_PASS_DEPTH |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_OPAQUE |
									  GeometryInstanceSurfaceDataCache::FLAG_PASS_SHADOW)) != 0;
	std::get<8>(surface) =
		p_surface_cache->owner->lightmap_instance.is_valid() || p_surface_cache->owner->lightmap_sh;
	_mesh_compile_pipelines_for_surface(surface, p_global, RSE::PIPELINE_SOURCE_SURFACE);
}

void RenderForwardMobile::_update_dirty_geometry_instances()
{
	while (data->geometry_instance_dirty_list.first()) {
		_geometry_instance_update(data->geometry_instance_dirty_list.first()->self());
	}

	_update_dirty_geometry_pipelines();
}

void RenderForwardMobile::_update_dirty_geometry_pipelines()
{
	if (data->global_pipeline_data_required != data->global_pipeline_data_compiled) {
		// Go through the entire list of surfaces and compile pipelines for everything again.
		SelfList<GeometryInstanceSurfaceDataCache>* list =
			data->geometry_surface_compilation_all_list.first();
		while (list != nullptr) {
			GeometryInstanceSurfaceDataCache* surface_cache = list->self();
			_mesh_generate_all_pipelines_for_surface_cache(
				surface_cache, data->global_pipeline_data_required);

			if (surface_cache->compilation_dirty_element.in_list()) {
				// Remove any elements from the dirty list as they don't need to be processed again.
				data->geometry_surface_compilation_dirty_list.remove(
					&surface_cache->compilation_dirty_element);
			}

			list = list->next();
		}

		data->global_pipeline_data_compiled = data->global_pipeline_data_required;
	}
	else {
		// Compile pipelines only for the dirty list.
		if (!data->geometry_surface_compilation_dirty_list.first()) {
			return;
		}

		while (data->geometry_surface_compilation_dirty_list.first() != nullptr) {
			GeometryInstanceSurfaceDataCache* surface_cache =
				data->geometry_surface_compilation_dirty_list.first()->self();
			_mesh_generate_all_pipelines_for_surface_cache(
				surface_cache, data->global_pipeline_data_compiled);
			surface_cache->compilation_dirty_element.remove_from_list();
		}
	}
}

void RenderForwardMobile::_geometry_instance_dependency_changed(
	Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker)
{
	switch (p_notification) {
	case Dependency::DEPENDENCY_CHANGED_MATERIAL:
	case Dependency::DEPENDENCY_CHANGED_MESH:
	case Dependency::DEPENDENCY_CHANGED_PARTICLES:
	case Dependency::DEPENDENCY_CHANGED_MULTIMESH:
	case Dependency::DEPENDENCY_CHANGED_SKELETON_DATA: {
		static_cast<RenderGeometryInstance*>(p_tracker->userdata)->_mark_dirty();
		static_cast<GeometryInstanceForwardMobile*>(p_tracker->userdata)->data->dirty_dependencies =
			true;
	} break;
	case Dependency::DEPENDENCY_CHANGED_MULTIMESH_VISIBLE_INSTANCES: {
		GeometryInstanceForwardMobile* ginstance =
			static_cast<GeometryInstanceForwardMobile*>(p_tracker->userdata);
		if (ginstance->data->base_type == RSE::INSTANCE_MULTIMESH) {
			ginstance->instance_count =
				RendererRD::MeshStorage::multimesh_get_instances_to_draw(ginstance->data->base);
		}
	} break;
	default: {
		// rest of notifications of no interest
	} break;
	}
}

void RenderForwardMobile::_geometry_instance_dependency_deleted(
	const RID& p_dependency, DependencyTracker* p_tracker)
{
	static_cast<RenderGeometryInstance*>(p_tracker->userdata)->_mark_dirty();
	static_cast<GeometryInstanceForwardMobile*>(p_tracker->userdata)->data->dirty_dependencies =
		true;
}

bool RenderForwardMobile::is_dynamic_gi_supported() { return false; }

bool RenderForwardMobile::is_volumetric_supported() { return false; }

uint32_t RenderForwardMobile::get_max_elements() { return 256; }

void RenderForwardMobile::_update_shader_quality_settings()
{
	SceneShaderForwardMobile::ShaderSpecialization specialization = {};
	specialization.set_soft_shadow_samples(RendererSceneRenderRD::soft_shadow_samples_get());
	specialization.set_penumbra_shadow_samples(RendererSceneRenderRD::penumbra_shadow_samples_get());
	specialization.set_directional_soft_shadow_samples(
		RendererSceneRenderRD::directional_soft_shadow_samples_get());
	specialization.set_directional_penumbra_shadow_samples(
		RendererSceneRenderRD::directional_penumbra_shadow_samples_get());
	specialization.set_decal_use_mipmaps(
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_NEAREST_MIPMAPS ||
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_LINEAR_MIPMAPS ||
		RendererSceneRenderRD::decals_get_filter() ==
			RSE::DECAL_FILTER_NEAREST_MIPMAPS_ANISOTROPIC ||
		RendererSceneRenderRD::decals_get_filter() == RSE::DECAL_FILTER_LINEAR_MIPMAPS_ANISOTROPIC);

	specialization.set_projector_use_mipmaps(
		RendererSceneRenderRD::light_projectors_get_filter() ==
			RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS ||
		RendererSceneRenderRD::light_projectors_get_filter() ==
			RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS ||
		RendererSceneRenderRD::light_projectors_get_filter() ==
			RSE::LIGHT_PROJECTOR_FILTER_NEAREST_MIPMAPS_ANISOTROPIC ||
		RendererSceneRenderRD::light_projectors_get_filter() ==
			RSE::LIGHT_PROJECTOR_FILTER_LINEAR_MIPMAPS_ANISOTROPIC);

	specialization.set_use_lightmap_bicubic_filter(
		RendererSceneRenderRD::lightmap_filter_bicubic_get());
	specialization.set_use_material_debanding(RendererSceneRenderRD::material_use_debanding_get());
	specialization.luminance_multiplier = 2.0f;
	SceneShaderForwardMobile::set_default_specialization(specialization);

	base_uniforms_changed(); // also need this
}

void RenderForwardMobile::initialize()
{
	if (data) {
		return;
	}
	data = memnew(Data);
	RendererRD::ForwardIDStorage::initialize();
	SceneShaderForwardMobile::initialize();
}

void RenderForwardMobile::finalize()
{
	if (!data) {
		return;
	}
	RendererRD::ForwardIDStorage::reset();
	RendererLightStorage::directional_shadow_atlas_set_size(0);

	if (data->ltc.first.is_valid()) {
		Renderer::free_rid(data->ltc.first);
	}
	if (data->ltc.second.is_valid()) {
		Renderer::free_rid(data->ltc.second);
	}

	{
		data->scene_state.uniform_buffers.uninit();
		for (uint32_t i = 0; i < RENDER_LIST_MAX; i++) {
			data->scene_state.instance_buffer[i].uninit();
		}
		RD::free_rid(data->scene_state.lightmap_buffer);
		RD::free_rid(data->scene_state.lightmap_capture_buffer);
		memdelete_arr(data->scene_state.lightmap_captures);
	}

	SceneShaderForwardMobile::finalize();
	memdelete(data);
	data = nullptr;
}

void RendererSceneRenderImplementation::RenderForwardMobile::_render_list_with_draw_list(
	RendererSceneRenderImplementation::RenderForwardMobile::RenderListParameters* p_params,
	RID p_draw_list, unsigned int p_flags, const Vector<Color>& p_clear_colors, float p_clear_depth,
	unsigned int p_clear_stencil, const Rect2& p_region)
{
}

void RendererSceneRenderImplementation::RenderForwardMobile::
	_update_global_pipeline_data_requirements_from_project()
{
}

void RendererSceneRenderImplementation::RenderForwardMobile::mesh_generate_pipelines(
	RID p_mesh, bool p_background_compilation)
{
}

void RendererSceneRenderImplementation::RenderForwardMobile::_render_scene(
	RenderDataRD* p_render_data, const Color& p_default_bg_color)
{
}

void RendererSceneRenderImplementation::RenderForwardMobile::_render_uv2(
	const PagedArray<RenderGeometryInstance*>& p_instances, RID p_albedo_array,
	const Rect2i& p_rect)
{
}

void RendererSceneRenderImplementation::RenderForwardMobile::enable_features(
	unsigned int p_features)
{
}
#undef PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION

using namespace RendererSceneRenderImplementation;

bool SceneShaderForwardMobile::ShaderData::is_animated() const
{
	return (uses_fragment_time && uses_discard) || (uses_vertex_time && uses_vertex);
}

bool SceneShaderForwardMobile::ShaderData::casts_shadows() const
{
	bool has_read_screen_alpha = uses_screen_texture || uses_depth_texture || uses_normal_texture;
	bool has_base_alpha =
		(uses_alpha && (!uses_alpha_clip || uses_alpha_antialiasing)) || has_read_screen_alpha;
	bool has_alpha = has_base_alpha || uses_blend_alpha;

	return !has_alpha || (uses_depth_prepass_alpha && !(depth_draw == DEPTH_DRAW_DISABLED ||
														  depth_test != DEPTH_TEST_ENABLED));
}

RenderingServerTypes::ShaderNativeSourceCode
SceneShaderForwardMobile::ShaderData::get_native_source_code() const
{
	if (version.is_valid()) {
		MutexLock lock(SceneShaderForwardMobile::shader_mutex);
		return SceneShaderForwardMobile::data->shader.version_get_native_source_code(version);
	}
	else {
		return RenderingServerTypes::ShaderNativeSourceCode();
	}
}

Pair<ShaderRD*, RID> SceneShaderForwardMobile::ShaderData::get_native_shader_and_version() const
{
	if (version.is_valid()) {
		MutexLock lock(SceneShaderForwardMobile::shader_mutex);
		return {&SceneShaderForwardMobile::data->shader, version};
	}
	else {
		return {};
	}
}

void SceneShaderForwardMobile::ShaderData::_create_pipeline(PipelineKey p_pipeline_key)
{
#if PRINT_PIPELINE_COMPILATION_KEYS
	print_line("HASH:", p_pipeline_key.hash(), "VERSION:", version,
		"VERTEX:", p_pipeline_key.vertex_format_id,
		"FRAMEBUFFER:", p_pipeline_key.framebuffer_format_id, "CULL:", p_pipeline_key.cull_mode,
		"PRIMITIVE:", p_pipeline_key.primitive_type, "VERSION:", p_pipeline_key.version,
		"SPEC PACKED #0:", p_pipeline_key.shader_specialization.packed_0,
		"SPEC PACKED #1:", p_pipeline_key.shader_specialization.packed_1,
		"SPEC PACKED #2:", p_pipeline_key.shader_specialization.packed_2,
		"RENDER PASS:", p_pipeline_key.render_pass, "WIREFRAME:", p_pipeline_key.wireframe);
#endif

	RDC::PipelineColorBlendState::Attachment blend_attachment =
		blend_mode_to_blend_attachment(BlendMode(blend_mode));
	RDC::PipelineColorBlendState blend_state_blend;
	blend_state_blend.attachments.push_back(blend_attachment);
	RDC::PipelineColorBlendState blend_state_opaque =
		RDC::PipelineColorBlendState::create_disabled(1);
	RDC::PipelineColorBlendState blend_state_opaque_specular =
		RDC::PipelineColorBlendState::create_disabled(2);
	RDC::PipelineColorBlendState blend_state_depth_normal_roughness =
		RDC::PipelineColorBlendState::create_disabled(1);
	RDC::PipelineColorBlendState blend_state_depth_normal_roughness_giprobe =
		RDC::PipelineColorBlendState::create_disabled(2);

	// update pipelines

	RDC::PipelineDepthStencilState depth_stencil_state;

	if (depth_test != DEPTH_TEST_DISABLED) {
		depth_stencil_state.enable_depth_test = true;
		depth_stencil_state.enable_depth_write = depth_draw != DEPTH_DRAW_DISABLED ? true : false;
		depth_stencil_state.depth_compare_operator = RDC::COMPARE_OP_GREATER_OR_EQUAL;

		if (depth_test == DEPTH_TEST_ENABLED_INVERTED) {
			depth_stencil_state.depth_compare_operator = RDC::COMPARE_OP_LESS;
		}
	}

	RDC::RenderPrimitive primitive_rd_table[RSE::PRIMITIVE_MAX] = {
		RDC::RENDER_PRIMITIVE_POINTS,
		RDC::RENDER_PRIMITIVE_LINES,
		RDC::RENDER_PRIMITIVE_LINESTRIPS,
		RDC::RENDER_PRIMITIVE_TRIANGLES,
		RDC::RENDER_PRIMITIVE_TRIANGLE_STRIPS,
	};

	depth_stencil_state.enable_stencil = stencil_enabled;
	if (stencil_enabled) {
		static const RDC::CompareOperator stencil_compare_rd_table[STENCIL_COMPARE_MAX] = {
			RDC::COMPARE_OP_LESS,
			RDC::COMPARE_OP_EQUAL,
			RDC::COMPARE_OP_LESS_OR_EQUAL,
			RDC::COMPARE_OP_GREATER,
			RDC::COMPARE_OP_NOT_EQUAL,
			RDC::COMPARE_OP_GREATER_OR_EQUAL,
			RDC::COMPARE_OP_ALWAYS,
		};

		uint32_t stencil_mask = 255;

		RDC::PipelineDepthStencilState::StencilOperationState op = RDC::PipelineDepthStencilState::make_stencil_op_state();
		std::get<0>(op) = RDC::STENCIL_OP_KEEP;
		std::get<1>(op) = RDC::STENCIL_OP_KEEP;
		std::get<2>(op) = RDC::STENCIL_OP_KEEP;
		std::get<3>(op) = stencil_compare_rd_table[stencil_compare];
		std::get<4>(op) = 0;
		std::get<5>(op) = 0;
		std::get<6>(op) = stencil_reference;

		if (stencil_flags & STENCIL_FLAG_READ) {
			std::get<4>(op) = stencil_mask;
		}

		if (stencil_flags & STENCIL_FLAG_WRITE) {
			std::get<1>(op) = RDC::STENCIL_OP_REPLACE;
			std::get<5>(op) = stencil_mask;
		}

		if (stencil_flags & STENCIL_FLAG_WRITE_DEPTH_FAIL) {
			std::get<2>(op) = RDC::STENCIL_OP_REPLACE;
			std::get<5>(op) = stencil_mask;
		}

		depth_stencil_state.front_op = op;
		depth_stencil_state.back_op = op;
	}

	bool emulate_point_size_flag =
		uses_point_size && SceneShaderForwardMobile::data->emulate_point_size;

	RDC::RenderPrimitive primitive_rd;
	if (uses_point_size) {
		primitive_rd =
			emulate_point_size_flag ? RDC::RENDER_PRIMITIVE_TRIANGLES : RDC::RENDER_PRIMITIVE_POINTS;
	}
	else {
		primitive_rd = primitive_rd_table[p_pipeline_key.primitive_type];
	}

	RDC::PipelineRasterizationState raster_state;
	raster_state.cull_mode = p_pipeline_key.cull_mode;
	raster_state.wireframe = wireframe || p_pipeline_key.wireframe;

	RDC::PipelineMultisampleState multisample_state;
	std::get<0>(multisample_state) =
		RD::framebuffer_format_get_texture_samples(p_pipeline_key.framebuffer_format_id, 0);

	RDC::PipelineColorBlendState blend_state;
	if (uses_alpha || uses_blend_alpha) {
		// These flags should only go through if we have some form of MSAA.
		if (alpha_antialiasing_mode == ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE) {
			std::get<4>(multisample_state) = true;
		}
		else if (alpha_antialiasing_mode == ALPHA_ANTIALIASING_ALPHA_TO_COVERAGE_AND_TO_ONE) {
			std::get<4>(multisample_state) = true;
			std::get<5>(multisample_state) = true;
		}

		if (p_pipeline_key.version == SHADER_VERSION_COLOR_PASS ||
			p_pipeline_key.version == SHADER_VERSION_COLOR_PASS_MULTIVIEW ||
			p_pipeline_key.version == SHADER_VERSION_LIGHTMAP_COLOR_PASS ||
			p_pipeline_key.version == SHADER_VERSION_LIGHTMAP_COLOR_PASS_MULTIVIEW ||
			p_pipeline_key.version == SHADER_VERSION_MOTION_VECTORS_MULTIVIEW) {
			blend_state = blend_state_blend;
			if (depth_draw == DEPTH_DRAW_OPAQUE && !uses_alpha_clip) {
				// Alpha does not write to depth.
				depth_stencil_state.enable_depth_write = false;
			}
		}
		else if (p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS ||
				   p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS_MULTIVIEW ||
				   p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS_DP) {
			// Contains nothing.
		}
		else if (p_pipeline_key.version == SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL) {
			// Writes to normal and roughness in opaque way.
			blend_state = RDC::PipelineColorBlendState::create_disabled(5);
		}
		else {
			// Do not use this version (error case).
		}
	}
	else {
		if (p_pipeline_key.version == SHADER_VERSION_COLOR_PASS ||
			p_pipeline_key.version == SHADER_VERSION_COLOR_PASS_MULTIVIEW ||
			p_pipeline_key.version == SHADER_VERSION_LIGHTMAP_COLOR_PASS ||
			p_pipeline_key.version == SHADER_VERSION_LIGHTMAP_COLOR_PASS_MULTIVIEW ||
			p_pipeline_key.version == SHADER_VERSION_MOTION_VECTORS_MULTIVIEW) {
			blend_state = blend_state_opaque;
		}
		else if (p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS ||
				   p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS_MULTIVIEW ||
				   p_pipeline_key.version == SHADER_VERSION_SHADOW_PASS_DP) {
			// Contains nothing.
		}
		else if (p_pipeline_key.version == SHADER_VERSION_DEPTH_PASS_WITH_MATERIAL) {
			// Writes to normal and roughness in opaque way.
			blend_state = RDC::PipelineColorBlendState::create_disabled(5);
		}
		else {
			// Unknown pipeline version.
		}
	}

	// Convert the specialization from the key to pipeline specialization constants.
	Vector<RDC::PipelineSpecializationConstant> specialization_constants;
	RDC::PipelineSpecializationConstant sc;
	sc.constant_id = 0;
	sc.int_value = p_pipeline_key.shader_specialization.packed_0;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT;
	specialization_constants.push_back(sc);

	sc.constant_id = 1;
	sc.int_value = p_pipeline_key.shader_specialization.packed_1;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_INT;
	specialization_constants.push_back(sc);

	sc.constant_id = 2;
	sc.float_value = p_pipeline_key.shader_specialization.packed_2;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_FLOAT;
	specialization_constants.push_back(sc);

	sc = {}; // Sanitize value bits. "bool_value" only assigns 8 bits and keeps the remaining bits
			 // intact.
	sc.constant_id = 3;
	sc.bool_value = emulate_point_size_flag;
	sc.type = RDC::PIPELINE_SPECIALIZATION_CONSTANT_TYPE_BOOL;
	specialization_constants.push_back(sc);

	RID shader_rid = get_shader_variant(p_pipeline_key.version, p_pipeline_key.ubershader);
	ERR_FAIL_COND(shader_rid.is_null());

	RID pipeline = RD::render_pipeline_create(shader_rid, p_pipeline_key.framebuffer_format_id,
		p_pipeline_key.vertex_format_id, primitive_rd, raster_state, multisample_state,
		depth_stencil_state, blend_state, 0, p_pipeline_key.render_pass, specialization_constants);

	// Don't print error when it's expected.
	if (unlikely(pipeline.is_null() &&
				 RD::get_driver_workarounds()[1])) {
		return;
	}

	ERR_FAIL_COND(pipeline.is_null());

	pipeline_hash_map.add_compiled_pipeline(p_pipeline_key.hash(), pipeline);
}

RDC::PolygonCullMode SceneShaderForwardMobile::ShaderData::get_cull_mode_from_cull_variant(
	CullVariant p_cull_variant)
{
	const RDC::PolygonCullMode cull_mode_rd_table[CULL_VARIANT_MAX][3] = {
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_FRONT, RDC::POLYGON_CULL_BACK},
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_BACK, RDC::POLYGON_CULL_FRONT},
		{RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_DISABLED, RDC::POLYGON_CULL_DISABLED}};

	return cull_mode_rd_table[p_cull_variant][cull_mode];
}

void SceneShaderForwardMobile::ShaderData::_clear_vertex_input_mask_cache()
{
	for (uint32_t i = 0; i < VERTEX_INPUT_MASKS_SIZE; i++) {
		vertex_input_masks[i].store(0);
	}
}

uint64_t SceneShaderForwardMobile::ShaderData::get_vertex_input_mask(
	ShaderVersion p_shader_version, bool p_ubershader)
{
	// Vertex input masks require knowledge of the shader. Since querying the shader can be
	// expensive due to high contention and the necessary mutex, we cache the result instead. It is
	// intentional for the range of the input masks to be different than the versions available in
	// the shaders as it'll only ever use the regular variants or the FP16 ones.
	uint32_t input_mask_index = p_shader_version + (p_ubershader ? SHADER_VERSION_MAX : 0);
	uint64_t input_mask = vertex_input_masks[input_mask_index].load(std::memory_order_relaxed);
	if (input_mask == 0) {
		RID shader_rid = get_shader_variant(p_shader_version, p_ubershader);
		ERR_FAIL_COND_V(shader_rid.is_null(), 0);

		input_mask = RD::shader_get_vertex_input_attribute_mask(shader_rid);
		vertex_input_masks[input_mask_index].store(input_mask, std::memory_order_relaxed);
	}

	return input_mask;
}

bool SceneShaderForwardMobile::ShaderData::is_valid() const
{
	if (version.is_valid()) {
		MutexLock lock(SceneShaderForwardMobile::shader_mutex);
		ERR_FAIL_NULL_V(SceneShaderForwardMobile::data, false);
		return SceneShaderForwardMobile::data->shader.version_is_valid(version);
	}
	else {
		return false;
	}
}

SceneShaderForwardMobile::ShaderData::ShaderData() : shader_list_element(this)
{
	pipeline_hash_map.set_creation_object_and_function(this, &ShaderData::_create_pipeline);
	pipeline_hash_map.set_compilations(SceneShaderForwardMobile::data->pipeline_compilations,
		&SceneShaderForwardMobile::shader_mutex);
}

RendererRD::MaterialStorage::ShaderData* SceneShaderForwardMobile::_create_shader_func()
{
	MutexLock lock(SceneShaderForwardMobile::shader_mutex);
	ShaderData* shader_data = memnew(ShaderData);
	data->shader_list.add(&shader_data->shader_list_element);
	return shader_data;
}

RendererRD::MaterialStorage::MaterialData* SceneShaderForwardMobile::_create_material_func(
	ShaderData* p_shader)
{
	MaterialData* material_data = memnew(MaterialData);
	material_data->shader_data = p_shader;
	// update will happen later anyway so do nothing.
	return material_data;
}

/* Scene Shader */

void SceneShaderForwardMobile::initialize(const String& p_defines)
{
	if (!data) {
		data = memnew(Data);
	}
	if (!p_defines.is_empty()) {
		init(p_defines);
	}
}

uint32_t SceneShaderForwardMobile::get_pipeline_compilations(RSE::PipelineSource p_source)
{
	MutexLock lock(SceneShaderForwardMobile::shader_mutex);
	return data->pipeline_compilations[p_source];
}

void SceneShaderForwardMobile::enable_fp32_shader_group()
{
	data->shader.enable_group(SHADER_GROUP_FP32);

	if (is_multiview_shader_group_enabled()) {
		enable_multiview_shader_group();
	}
}

void SceneShaderForwardMobile::enable_fp16_shader_group()
{
	data->shader.enable_group(SHADER_GROUP_FP16);

	if (is_multiview_shader_group_enabled()) {
		enable_multiview_shader_group();
	}
}

void SceneShaderForwardMobile::enable_multiview_shader_group()
{
	if (data->shader.is_group_enabled(SHADER_GROUP_FP32)) {
		data->shader.enable_group(SHADER_GROUP_FP32_MULTIVIEW);
	}

	if (data->shader.is_group_enabled(SHADER_GROUP_FP16)) {
		data->shader.enable_group(SHADER_GROUP_FP16_MULTIVIEW);
	}
}

bool SceneShaderForwardMobile::is_multiview_shader_group_enabled()
{
	return data->shader.is_group_enabled(SHADER_GROUP_FP32_MULTIVIEW) ||
		   data->shader.is_group_enabled(SHADER_GROUP_FP16_MULTIVIEW);
}

void SceneShaderForwardMobile::finalize()
{
	if (!data) {
		return;
	}
	RD::free_rid(data->default_vec4_xform_buffer);
	RD::free_rid(data->shadow_sampler);

	RendererRD::MaterialStorage::shader_free(data->overdraw_material_shader);
	RendererRD::MaterialStorage::shader_free(data->default_shader);
	RendererRD::MaterialStorage::shader_free(data->debug_shadow_splits_material_shader);

	RendererRD::MaterialStorage::material_free(data->overdraw_material);
	RendererRD::MaterialStorage::material_free(data->default_material);
	RendererRD::MaterialStorage::material_free(data->debug_shadow_splits_material);

	memdelete(data);
	data = nullptr;
}

RID RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData::get_shader_variant(
	RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderVersion p_version,
	bool p_is_wireframe) const
{
	return RID();
}

void RendererSceneRenderImplementation::SceneShaderForwardMobile::set_default_specialization(
	const RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderSpecialization&
		p_specialization)
{
}

RID RendererSceneRenderImplementation::SceneShaderForwardMobile::get_default_shader_rd(
	bool p_wireframe)
{
	return RID();
}

void RendererSceneRenderImplementation::SceneShaderForwardMobile::init(const String p_defines)
{
}

void RendererSceneRenderImplementation::SceneShaderForwardMobile::ShaderData::set_code(
	const String& p_code)
{
}

