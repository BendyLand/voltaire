/**************************************************************************/
/*  rendering_scene_cull.hh                                               */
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

#include <cfloat>
#include "servers/rendering/rendering_storage_types.hh"

#ifndef VOLTAIRE_GAME_MODULE
namespace RendererTextureStorage
{

	inline Color (*_fp_get_default_clear_color)() = nullptr;
	/* CANVAS TEXTURE API */
	inline RID (*_fp_canvas_texture_allocate)() = nullptr;
	inline void (*_fp_canvas_texture_initialize)(RID p_rid) = nullptr;
	inline void (*_fp_canvas_texture_free)(RID p_rid) = nullptr;

	inline void (*_fp_canvas_texture_set_channel)(
		RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture) = nullptr;
	inline void (*_fp_canvas_texture_set_shading_parameters)(
		RID p_canvas_texture, const Color& p_base_color, float p_shininess) = nullptr;
	inline void (*_fp_canvas_texture_set_texture_filter)(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter) = nullptr;
	inline void (*_fp_canvas_texture_set_texture_repeat)(
		RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat) = nullptr;
	inline void (*_fp_set_default_clear_color)(const Color& p_color) = nullptr;

	/* TEXTURE 2D / GENERAL API */
	inline RID (*_fp_texture_allocate)() = nullptr;
	inline void (*_fp_texture_free)(RID p_rid) = nullptr;

	inline void (*_fp_texture_2d_initialize)(RID p_texture, const Ref<Image>& p_image) = nullptr;
	inline void (*_fp_texture_2d_update)(RID p_texture, const Ref<Image>& p_image, int p_layer) = nullptr;
	inline Ref<Image> (*_fp_texture_2d_get)(RID p_texture) = nullptr;
	inline Ref<Image> (*_fp_texture_2d_layer_get)(RID p_texture, int p_layer) = nullptr;

	inline void (*_fp_texture_2d_placeholder_initialize)(RID p_texture) = nullptr;

	inline void (*_fp_texture_2d_layered_initialize)(RID p_texture, const Vector<Ref<Image>>& p_layers,
		RSE::TextureLayeredType p_layered_type) = nullptr;
	inline void (*_fp_texture_2d_layered_placeholder_initialize)(
		RID p_texture, RSE::TextureLayeredType p_layered_type) = nullptr;

	inline void (*_fp_texture_3d_initialize)(RID p_texture, Image::Format p_format, int p_width, int p_height,
		int p_depth, bool p_mipmaps, const Vector<Ref<Image>>& p_data) = nullptr;
	inline void (*_fp_texture_3d_update)(RID p_texture, const Vector<Ref<Image>>& p_data) = nullptr;
	inline Vector<Ref<Image>> (*_fp_texture_3d_get)(RID p_texture) = nullptr;
	inline void (*_fp_texture_3d_placeholder_initialize)(RID p_texture) = nullptr;

	inline void (*_fp_texture_proxy_initialize)(RID p_texture, RID p_base) = nullptr;
	inline void (*_fp_texture_proxy_update)(RID p_proxy, RID p_base) = nullptr;

	inline void (*_fp_texture_drawable_initialize)(RID p_texture, int p_width, int p_height,
		RSE::TextureDrawableFormat p_format, const Color& p_color, bool p_has_mipmaps) = nullptr;
	inline void (*_fp_texture_drawable_generate_mipmaps)(RID p_texture) = nullptr;
	inline RID (*_fp_texture_drawable_get_default_material)() = nullptr;

	inline void (*_fp_texture_external_initialize)(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer) = nullptr;
	inline void (*_fp_texture_external_update)(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer) = nullptr;

	inline uint64_t (*_fp_texture_get_native_handle)(RID p_texture, bool p_srgb) = nullptr;

	inline void (*_fp_texture_set_format)(RID p_texture, Image::Format p_format) = nullptr;
	inline Image::Format (*_fp_texture_get_format)(RID p_texture) = nullptr;

	inline void (*_fp_texture_set_path)(RID p_texture, const String& p_path) = nullptr;
	inline String (*_fp_texture_get_path)(RID p_texture) = nullptr;
	inline void (*_fp_texture_set_size_override)(RID p_texture, int p_width, int p_height) = nullptr;

	inline void (*_fp_texture_replace)(RID p_texture, RID p_by_texture) = nullptr;
	inline void (*_fp_texture_set_force_redraw_if_visible)(RID p_texture, bool p_enable) = nullptr;
	inline Size2 (*_fp_texture_size_with_proxy)(RID p_proxy) = nullptr;

	/* DECAL API */
	inline RID (*_fp_decal_allocate)() = nullptr;
	inline void (*_fp_decal_initialize)(RID p_rid) = nullptr;
	inline void (*_fp_decal_free)(RID p_rid) = nullptr;

	inline void (*_fp_decal_set_size)(RID p_decal, const Vector3& p_size) = nullptr;
	inline void (*_fp_decal_set_texture)(RID p_decal, RSE::DecalTexture p_type, RID p_texture) = nullptr;
	inline void (*_fp_decal_set_emission_energy)(RID p_decal, float p_energy) = nullptr;
	inline void (*_fp_decal_set_albedo_mix)(RID p_decal, float p_mix) = nullptr;
	inline void (*_fp_decal_set_modulate)(RID p_decal, const Color& p_modulate) = nullptr;
	inline void (*_fp_decal_set_cull_mask)(RID p_decal, uint32_t p_layers) = nullptr;
	inline void (*_fp_decal_set_distance_fade)(
		RID p_decal, bool p_enabled, float p_begin, float p_length) = nullptr;
	inline void (*_fp_decal_set_fade)(RID p_decal, float p_above, float p_below) = nullptr;
	inline void (*_fp_decal_set_normal_fade)(RID p_decal, float p_fade) = nullptr;

	inline AABB (*_fp_decal_get_aabb)(RID p_decal) = nullptr;
	inline uint32_t (*_fp_decal_get_cull_mask)(RID p_decal) = nullptr;

	inline RID (*_fp_decal_instance_create)(RID p_decal) = nullptr;
	inline void (*_fp_decal_instance_free)(RID p_decal_instance) = nullptr;
	inline void (*_fp_decal_instance_set_transform)(
		RID p_decal_instance, const Transform3D& p_transform) = nullptr;
	inline void (*_fp_decal_instance_set_sorting_offset)(
		RID p_decal_instance, float p_sorting_offset) = nullptr;

	/* RENDER TARGET API */
	inline RID (*_fp_render_target_create)() = nullptr;
	inline void (*_fp_render_target_free)(RID p_render_target) = nullptr;

	inline void (*_fp_render_target_set_position)(RID p_render_target, int p_x, int p_y) = nullptr;
	inline Point2i (*_fp_render_target_get_position)(RID p_render_target) = nullptr;

	inline void (*_fp_render_target_set_size)(
		RID p_render_target, int p_width, int p_height, uint32_t p_view_count) = nullptr;
	inline Size2i (*_fp_render_target_get_size)(RID p_render_target) = nullptr;

	inline void (*_fp_render_target_set_transparent)(RID p_render_target, bool p_is_transparent) = nullptr;
	inline void (*_fp_render_target_set_direct_to_screen)(
		RID p_render_target, bool p_direct_to_screen) = nullptr;

	inline RID (*_fp_render_target_get_texture)(RID p_render_target) = nullptr;

	inline void (*_fp_render_target_set_msaa)(RID p_render_target, RSE::ViewportMSAA p_msaa) = nullptr;
	inline RSE::ViewportMSAA (*_fp_render_target_get_msaa)(RID p_render_target) = nullptr;
	inline bool (*_fp_render_target_get_msaa_needs_resolve)(RID p_render_target) = nullptr;
	inline void (*_fp_render_target_do_msaa_resolve)(RID p_render_target) = nullptr;

	inline void (*_fp_render_target_set_use_hdr)(RID p_render_target, bool p_use_hdr) = nullptr;
	inline bool (*_fp_render_target_is_using_hdr)(RID p_render_target) = nullptr;

	inline void (*_fp_render_target_set_use_debanding)(RID p_render_target, bool p_use_debanding) = nullptr;

	inline void (*_fp_render_target_set_vrs_mode)(RID p_render_target, RSE::ViewportVRSMode p_mode) = nullptr;
	inline void (*_fp_render_target_set_vrs_update_mode)(
		RID p_render_target, RSE::ViewportVRSUpdateMode p_mode) = nullptr;
	inline void (*_fp_render_target_set_vrs_texture)(RID p_render_target, RID p_texture) = nullptr;

	inline void (*_fp_render_target_request_clear)(RID p_render_target, const Color& p_clear_color) = nullptr;
	inline bool (*_fp_render_target_is_clear_requested)(RID p_render_target) = nullptr;
	inline Color (*_fp_render_target_get_clear_request_color)(RID p_render_target) = nullptr;
	inline void (*_fp_render_target_do_clear_request)(RID p_render_target) = nullptr;

	inline void (*_fp_render_target_set_sdf_size_and_scale)(RID p_render_target,
		RSE::ViewportSDFOversize p_size, RSE::ViewportSDFScale p_scale) = nullptr;
	inline Rect2i (*_fp_render_target_get_sdf_rect)(RID p_render_target) = nullptr;
	inline void (*_fp_render_target_mark_sdf_enabled)(RID p_render_target, bool p_enabled) = nullptr;

	inline void (*_fp_render_target_set_override)(RID, RID, RID, RID, RID) = nullptr;

	inline RID (*_fp_render_target_get_override_color)(RID p_render_target) = nullptr;
	inline RID (*_fp_render_target_get_override_depth)(RID p_render_target) = nullptr;
	inline RID (*_fp_render_target_get_override_velocity)(RID p_render_target) = nullptr;
	inline RID (*_fp_render_target_get_override_velocity_depth)(RID p_render_target) = nullptr;

	inline void (*_fp_render_target_set_render_region)(
		RID p_render_target, const Rect2i& p_render_region) = nullptr;
	inline Rect2i (*_fp_render_target_get_render_region)(RID p_render_target) = nullptr;

	inline void (*_fp_render_target_set_velocity_target_size)(
		RID p_render_target, const Size2i& p_target_size) = nullptr;
	inline Size2i (*_fp_render_target_get_velocity_target_size)(RID p_render_target) = nullptr;

	inline bool (*_fp_render_target_was_used)(RID p_render_target) = nullptr;
	inline void (*_fp_render_target_set_as_unused)(RID p_render_target) = nullptr;

	template <typename StorageImpl> inline void bind()
	{
		_fp_set_default_clear_color = &StorageImpl::set_default_clear_color;
		_fp_get_default_clear_color = &StorageImpl::get_default_clear_color;
		/* CANVAS TEXTURE API */
		_fp_canvas_texture_allocate = &StorageImpl::canvas_texture_allocate;
		_fp_canvas_texture_initialize = &StorageImpl::canvas_texture_initialize;
		_fp_canvas_texture_free = &StorageImpl::canvas_texture_free;
		_fp_canvas_texture_set_channel = &StorageImpl::canvas_texture_set_channel;
		_fp_canvas_texture_set_shading_parameters =
			&StorageImpl::canvas_texture_set_shading_parameters;
		_fp_canvas_texture_set_texture_filter = &StorageImpl::canvas_texture_set_texture_filter;
		_fp_canvas_texture_set_texture_repeat = &StorageImpl::canvas_texture_set_texture_repeat;

		/* TEXTURE 2D / GENERAL API */
		_fp_texture_allocate = &StorageImpl::texture_allocate;
		_fp_texture_free = &StorageImpl::texture_free;
		_fp_texture_2d_initialize = &StorageImpl::texture_2d_initialize;
		_fp_texture_2d_update = &StorageImpl::texture_2d_update;
		_fp_texture_2d_get = &StorageImpl::texture_2d_get;
		_fp_texture_2d_layer_get = &StorageImpl::texture_2d_layer_get;
		_fp_texture_2d_placeholder_initialize = &StorageImpl::texture_2d_placeholder_initialize;
		_fp_texture_2d_layered_initialize = &StorageImpl::texture_2d_layered_initialize;
		_fp_texture_2d_layered_placeholder_initialize =
			&StorageImpl::texture_2d_layered_placeholder_initialize;
		_fp_texture_3d_initialize = &StorageImpl::texture_3d_initialize;
		_fp_texture_3d_update = &StorageImpl::texture_3d_update;
		_fp_texture_3d_get = &StorageImpl::texture_3d_get;
		_fp_texture_3d_placeholder_initialize = &StorageImpl::texture_3d_placeholder_initialize;
		_fp_texture_proxy_initialize = &StorageImpl::texture_proxy_initialize;
		_fp_texture_proxy_update = &StorageImpl::texture_proxy_update;
		_fp_texture_drawable_initialize = &StorageImpl::texture_drawable_initialize;
		_fp_texture_drawable_generate_mipmaps = &StorageImpl::texture_drawable_generate_mipmaps;
		_fp_texture_drawable_get_default_material =
			&StorageImpl::texture_drawable_get_default_material;
		_fp_texture_external_initialize = &StorageImpl::texture_external_initialize;
		_fp_texture_external_update = &StorageImpl::texture_external_update;
		_fp_texture_get_native_handle = &StorageImpl::texture_get_native_handle;
		_fp_texture_set_format = &StorageImpl::texture_set_format;
		_fp_texture_get_format = &StorageImpl::texture_get_format;
		_fp_texture_set_path = &StorageImpl::texture_set_path;
		_fp_texture_get_path = &StorageImpl::texture_get_path;
		_fp_texture_set_size_override = &StorageImpl::texture_set_size_override;
		_fp_texture_replace = &StorageImpl::texture_replace;
		_fp_texture_set_force_redraw_if_visible = &StorageImpl::texture_set_force_redraw_if_visible;
		_fp_texture_size_with_proxy = &StorageImpl::texture_size_with_proxy;

		/* DECAL API */
		_fp_decal_allocate = &StorageImpl::decal_allocate;
		_fp_decal_initialize = &StorageImpl::decal_initialize;
		_fp_decal_free = &StorageImpl::decal_free;
		_fp_decal_set_size = &StorageImpl::decal_set_size;
		_fp_decal_set_texture = &StorageImpl::decal_set_texture;
		_fp_decal_set_emission_energy = &StorageImpl::decal_set_emission_energy;
		_fp_decal_set_albedo_mix = &StorageImpl::decal_set_albedo_mix;
		_fp_decal_set_modulate = &StorageImpl::decal_set_modulate;
		_fp_decal_set_cull_mask = &StorageImpl::decal_set_cull_mask;
		_fp_decal_set_distance_fade = &StorageImpl::decal_set_distance_fade;
		_fp_decal_set_fade = &StorageImpl::decal_set_fade;
		_fp_decal_set_normal_fade = &StorageImpl::decal_set_normal_fade;
		_fp_decal_get_aabb = &StorageImpl::decal_get_aabb;
		_fp_decal_get_cull_mask = &StorageImpl::decal_get_cull_mask;
		_fp_decal_instance_create = &StorageImpl::decal_instance_create;
		_fp_decal_instance_free = &StorageImpl::decal_instance_free;
		_fp_decal_instance_set_transform = &StorageImpl::decal_instance_set_transform;
		_fp_decal_instance_set_sorting_offset = &StorageImpl::decal_instance_set_sorting_offset;

		/* RENDER TARGET API */
		_fp_render_target_create = &StorageImpl::render_target_create;
		_fp_render_target_free = &StorageImpl::render_target_free;
		_fp_render_target_set_position = &StorageImpl::render_target_set_position;
		_fp_render_target_get_position = &StorageImpl::render_target_get_position;
		_fp_render_target_set_size = &StorageImpl::render_target_set_size;
		_fp_render_target_get_size = &StorageImpl::render_target_get_size;
		_fp_render_target_set_transparent = &StorageImpl::render_target_set_transparent;
		_fp_render_target_set_direct_to_screen = &StorageImpl::render_target_set_direct_to_screen;
		_fp_render_target_get_texture = &StorageImpl::render_target_get_texture;
		_fp_render_target_set_msaa = &StorageImpl::render_target_set_msaa;
		_fp_render_target_get_msaa = &StorageImpl::render_target_get_msaa;
		_fp_render_target_get_msaa_needs_resolve =
			&StorageImpl::render_target_get_msaa_needs_resolve;
		_fp_render_target_do_msaa_resolve = &StorageImpl::render_target_do_msaa_resolve;
		_fp_render_target_set_use_hdr = &StorageImpl::render_target_set_use_hdr;
		_fp_render_target_is_using_hdr = &StorageImpl::render_target_is_using_hdr;
		_fp_render_target_set_use_debanding = &StorageImpl::render_target_set_use_debanding;
		_fp_render_target_set_vrs_mode = &StorageImpl::render_target_set_vrs_mode;
		_fp_render_target_set_vrs_update_mode = &StorageImpl::render_target_set_vrs_update_mode;
		_fp_render_target_set_vrs_texture = &StorageImpl::render_target_set_vrs_texture;
		_fp_render_target_request_clear = &StorageImpl::render_target_request_clear;
		_fp_render_target_is_clear_requested = &StorageImpl::render_target_is_clear_requested;
		_fp_render_target_get_clear_request_color =
			&StorageImpl::render_target_get_clear_request_color;
		_fp_render_target_do_clear_request = &StorageImpl::render_target_do_clear_request;
		_fp_render_target_set_sdf_size_and_scale =
			&StorageImpl::render_target_set_sdf_size_and_scale;
		_fp_render_target_get_sdf_rect = &StorageImpl::render_target_get_sdf_rect;
		_fp_render_target_mark_sdf_enabled = &StorageImpl::render_target_mark_sdf_enabled;
		_fp_render_target_set_override = &StorageImpl::render_target_set_override;
		_fp_render_target_get_override_color = &StorageImpl::render_target_get_override_color;
		_fp_render_target_get_override_depth = &StorageImpl::render_target_get_override_depth;
		_fp_render_target_get_override_velocity = &StorageImpl::render_target_get_override_velocity;
		_fp_render_target_get_override_velocity_depth =
			&StorageImpl::render_target_get_override_velocity_depth;
		_fp_render_target_set_render_region = &StorageImpl::render_target_set_render_region;
		_fp_render_target_get_render_region = &StorageImpl::render_target_get_render_region;
		_fp_render_target_set_velocity_target_size =
			&StorageImpl::render_target_set_velocity_target_size;
		_fp_render_target_get_velocity_target_size =
			&StorageImpl::render_target_get_velocity_target_size;
		_fp_render_target_was_used = &StorageImpl::render_target_was_used;
		_fp_render_target_set_as_unused = &StorageImpl::render_target_set_as_unused;
	}

	/* CANVAS TEXTURE API */
	_FORCE_INLINE_ RID canvas_texture_allocate() { return _fp_canvas_texture_allocate(); }

	_FORCE_INLINE_ void canvas_texture_initialize(RID p_rid)
	{
		_fp_canvas_texture_initialize(p_rid);
	}

	_FORCE_INLINE_ void canvas_texture_free(RID p_rid) { _fp_canvas_texture_free(p_rid); }

	_FORCE_INLINE_ void canvas_texture_set_channel(
		RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture)
	{
		_fp_canvas_texture_set_channel(p_canvas_texture, p_channel, p_texture);
	}

	_FORCE_INLINE_ void canvas_texture_set_shading_parameters(
		RID p_canvas_texture, const Color& p_base_color, float p_shininess)
	{
		_fp_canvas_texture_set_shading_parameters(p_canvas_texture, p_base_color, p_shininess);
	}

	_FORCE_INLINE_ void canvas_texture_set_texture_filter(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter)
	{
		_fp_canvas_texture_set_texture_filter(p_canvas_texture, p_filter);
	}

	_FORCE_INLINE_ void canvas_texture_set_texture_repeat(
		RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat)
	{
		_fp_canvas_texture_set_texture_repeat(p_canvas_texture, p_repeat);
	}

	/* TEXTURE 2D / GENERAL API */
	_FORCE_INLINE_ RID texture_allocate() { return _fp_texture_allocate(); }

	_FORCE_INLINE_ void texture_free(RID p_rid) { _fp_texture_free(p_rid); }

	_FORCE_INLINE_ void texture_2d_initialize(RID p_texture, const Ref<Image>& p_image)
	{
		_fp_texture_2d_initialize(p_texture, p_image);
	}

	_FORCE_INLINE_ void texture_2d_update(
		RID p_texture, const Ref<Image>& p_image, int p_layer)
	{
		_fp_texture_2d_update(p_texture, p_image, p_layer);
	}

	_FORCE_INLINE_ Ref<Image> texture_2d_get(RID p_texture)
	{
		return _fp_texture_2d_get(p_texture);
	}

	_FORCE_INLINE_ Ref<Image> texture_2d_layer_get(RID p_texture, int p_layer)
	{
		return _fp_texture_2d_layer_get(p_texture, p_layer);
	}

	_FORCE_INLINE_ void texture_2d_placeholder_initialize(RID p_texture)
	{
		_fp_texture_2d_placeholder_initialize(p_texture);
	}

	_FORCE_INLINE_ void texture_2d_layered_initialize(
		RID p_texture, const Vector<Ref<Image>>& p_layers, RSE::TextureLayeredType p_layered_type)
	{
		_fp_texture_2d_layered_initialize(p_texture, p_layers, p_layered_type);
	}

	_FORCE_INLINE_ void texture_2d_layered_placeholder_initialize(
		RID p_texture, RSE::TextureLayeredType p_layered_type)
	{
		_fp_texture_2d_layered_placeholder_initialize(p_texture, p_layered_type);
	}

	_FORCE_INLINE_ void texture_3d_initialize(RID p_texture, Image::Format p_format,
		int p_width, int p_height, int p_depth, bool p_mipmaps, const Vector<Ref<Image>>& p_data)
	{
		_fp_texture_3d_initialize(
			p_texture, p_format, p_width, p_height, p_depth, p_mipmaps, p_data);
	}

	_FORCE_INLINE_ void texture_3d_update(RID p_texture, const Vector<Ref<Image>>& p_data)
	{
		_fp_texture_3d_update(p_texture, p_data);
	}

	_FORCE_INLINE_ Vector<Ref<Image>> texture_3d_get(RID p_texture)
	{
		return _fp_texture_3d_get(p_texture);
	}

	_FORCE_INLINE_ void texture_3d_placeholder_initialize(RID p_texture)
	{
		_fp_texture_3d_placeholder_initialize(p_texture);
	}

	_FORCE_INLINE_ void texture_proxy_initialize(RID p_texture, RID p_base)
	{
		_fp_texture_proxy_initialize(p_texture, p_base);
	}

	_FORCE_INLINE_ void texture_proxy_update(RID p_proxy, RID p_base)
	{
		_fp_texture_proxy_update(p_proxy, p_base);
	}

	_FORCE_INLINE_ void texture_drawable_initialize(RID p_texture, int p_width, int p_height,
		RSE::TextureDrawableFormat p_format, const Color& p_color, bool p_has_mipmaps)
	{
		_fp_texture_drawable_initialize(
			p_texture, p_width, p_height, p_format, p_color, p_has_mipmaps);
	}

	_FORCE_INLINE_ void texture_drawable_generate_mipmaps(RID p_texture)
	{
		_fp_texture_drawable_generate_mipmaps(p_texture);
	}

	_FORCE_INLINE_ RID texture_drawable_get_default_material()
	{
		return _fp_texture_drawable_get_default_material();
	}

	_FORCE_INLINE_ void texture_external_initialize(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
	{
		_fp_texture_external_initialize(p_texture, p_width, p_height, p_external_buffer);
	}

	_FORCE_INLINE_ void texture_external_update(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer)
	{
		_fp_texture_external_update(p_texture, p_width, p_height, p_external_buffer);
	}

	_FORCE_INLINE_ uint64_t texture_get_native_handle(RID p_texture, bool p_srgb)
	{
		return _fp_texture_get_native_handle(p_texture, p_srgb);
	}

	_FORCE_INLINE_ void texture_set_format(RID p_texture, Image::Format p_format)
	{
		_fp_texture_set_format(p_texture, p_format);
	}

	_FORCE_INLINE_ Image::Format texture_get_format(RID p_texture)
	{
		return _fp_texture_get_format(p_texture);
	}

	_FORCE_INLINE_ void texture_set_path(RID p_texture, const String& p_path)
	{
		_fp_texture_set_path(p_texture, p_path);
	}

	_FORCE_INLINE_ String texture_get_path(RID p_texture)
	{
		return _fp_texture_get_path(p_texture);
	}

	_FORCE_INLINE_ void texture_set_size_override(RID p_texture, int p_width, int p_height)
	{
		_fp_texture_set_size_override(p_texture, p_width, p_height);
	}

	_FORCE_INLINE_ void texture_replace(RID p_texture, RID p_by_texture)
	{
		_fp_texture_replace(p_texture, p_by_texture);
	}

	_FORCE_INLINE_ void texture_set_force_redraw_if_visible(RID p_texture, bool p_enable)
	{
		_fp_texture_set_force_redraw_if_visible(p_texture, p_enable);
	}

	_FORCE_INLINE_ Size2 texture_size_with_proxy(RID p_proxy)
	{
		return _fp_texture_size_with_proxy(p_proxy);
	}

	/* DECAL API */
	_FORCE_INLINE_ RID decal_allocate() { return _fp_decal_allocate(); }

	_FORCE_INLINE_ void decal_initialize(RID p_rid) { _fp_decal_initialize(p_rid); }

	_FORCE_INLINE_ void decal_free(RID p_rid) { _fp_decal_free(p_rid); }

	_FORCE_INLINE_ void decal_set_size(RID p_decal, const Vector3& p_size)
	{
		_fp_decal_set_size(p_decal, p_size);
	}

	_FORCE_INLINE_ void decal_set_texture(
		RID p_decal, RSE::DecalTexture p_type, RID p_texture)
	{
		_fp_decal_set_texture(p_decal, p_type, p_texture);
	}

	_FORCE_INLINE_ void decal_set_emission_energy(RID p_decal, float p_energy)
	{
		_fp_decal_set_emission_energy(p_decal, p_energy);
	}

	_FORCE_INLINE_ void decal_set_albedo_mix(RID p_decal, float p_mix)
	{
		_fp_decal_set_albedo_mix(p_decal, p_mix);
	}

	_FORCE_INLINE_ void decal_set_modulate(RID p_decal, const Color& p_modulate)
	{
		_fp_decal_set_modulate(p_decal, p_modulate);
	}

	_FORCE_INLINE_ void decal_set_cull_mask(RID p_decal, uint32_t p_layers)
	{
		_fp_decal_set_cull_mask(p_decal, p_layers);
	}

	_FORCE_INLINE_ void decal_set_distance_fade(
		RID p_decal, bool p_enabled, float p_begin, float p_length)
	{
		_fp_decal_set_distance_fade(p_decal, p_enabled, p_begin, p_length);
	}

	_FORCE_INLINE_ void decal_set_fade(RID p_decal, float p_above, float p_below)
	{
		_fp_decal_set_fade(p_decal, p_above, p_below);
	}

	_FORCE_INLINE_ void decal_set_normal_fade(RID p_decal, float p_fade)
	{
		_fp_decal_set_normal_fade(p_decal, p_fade);
	}

	_FORCE_INLINE_ AABB decal_get_aabb(RID p_decal) { return _fp_decal_get_aabb(p_decal); }

	_FORCE_INLINE_ uint32_t decal_get_cull_mask(RID p_decal)
	{
		return _fp_decal_get_cull_mask(p_decal);
	}

	_FORCE_INLINE_ RID decal_instance_create(RID p_decal)
	{
		return _fp_decal_instance_create(p_decal);
	}

	_FORCE_INLINE_ void decal_instance_free(RID p_decal_instance)
	{
		_fp_decal_instance_free(p_decal_instance);
	}

	_FORCE_INLINE_ void decal_instance_set_transform(
		RID p_decal_instance, const Transform3D& p_transform)
	{
		_fp_decal_instance_set_transform(p_decal_instance, p_transform);
	}

	_FORCE_INLINE_ void decal_instance_set_sorting_offset(
		RID p_decal_instance, float p_sorting_offset)
	{
		_fp_decal_instance_set_sorting_offset(p_decal_instance, p_sorting_offset);
	}

	/* RENDER TARGET API */
	_FORCE_INLINE_ RID render_target_create() { return _fp_render_target_create(); }

	_FORCE_INLINE_ void render_target_free(RID p_render_target)
	{
		_fp_render_target_free(p_render_target);
	}

	_FORCE_INLINE_ void render_target_set_position(RID p_render_target, int p_x, int p_y)
	{
		_fp_render_target_set_position(p_render_target, p_x, p_y);
	}

	_FORCE_INLINE_ Point2i render_target_get_position(RID p_render_target)
	{
		return _fp_render_target_get_position(p_render_target);
	}

	_FORCE_INLINE_ void render_target_set_size(
		RID p_render_target, int p_width, int p_height, uint32_t p_view_count)
	{
		_fp_render_target_set_size(p_render_target, p_width, p_height, p_view_count);
	}

	_FORCE_INLINE_ Size2i render_target_get_size(RID p_render_target)
	{
		return _fp_render_target_get_size(p_render_target);
	}

	_FORCE_INLINE_ void render_target_set_transparent(
		RID p_render_target, bool p_is_transparent)
	{
		_fp_render_target_set_transparent(p_render_target, p_is_transparent);
	}

	_FORCE_INLINE_ void render_target_set_direct_to_screen(
		RID p_render_target, bool p_direct_to_screen)
	{
		_fp_render_target_set_direct_to_screen(p_render_target, p_direct_to_screen);
	}

	_FORCE_INLINE_ RID render_target_get_texture(RID p_render_target)
	{
		return _fp_render_target_get_texture(p_render_target);
	}

	_FORCE_INLINE_ void render_target_set_msaa(RID p_render_target, RSE::ViewportMSAA p_msaa)
	{
		_fp_render_target_set_msaa(p_render_target, p_msaa);
	}

	_FORCE_INLINE_ RSE::ViewportMSAA render_target_get_msaa(RID p_render_target)
	{
		return _fp_render_target_get_msaa(p_render_target);
	}

	_FORCE_INLINE_ bool render_target_get_msaa_needs_resolve(RID p_render_target)
	{
		return _fp_render_target_get_msaa_needs_resolve(p_render_target);
	}

	_FORCE_INLINE_ void render_target_do_msaa_resolve(RID p_render_target)
	{
		_fp_render_target_do_msaa_resolve(p_render_target);
	}

	_FORCE_INLINE_ void render_target_set_use_hdr(RID p_render_target, bool p_use_hdr)
	{
		_fp_render_target_set_use_hdr(p_render_target, p_use_hdr);
	}

	_FORCE_INLINE_ bool render_target_is_using_hdr(RID p_render_target)
	{
		return _fp_render_target_is_using_hdr(p_render_target);
	}

	_FORCE_INLINE_ void render_target_set_use_debanding(
		RID p_render_target, bool p_use_debanding)
	{
		_fp_render_target_set_use_debanding(p_render_target, p_use_debanding);
	}

	_FORCE_INLINE_ void render_target_set_vrs_mode(
		RID p_render_target, RSE::ViewportVRSMode p_mode)
	{
		_fp_render_target_set_vrs_mode(p_render_target, p_mode);
	}

	_FORCE_INLINE_ void render_target_set_vrs_update_mode(
		RID p_render_target, RSE::ViewportVRSUpdateMode p_mode)
	{
		_fp_render_target_set_vrs_update_mode(p_render_target, p_mode);
	}

	_FORCE_INLINE_ void render_target_set_vrs_texture(RID p_render_target, RID p_texture)
	{
		_fp_render_target_set_vrs_texture(p_render_target, p_texture);
	}

	_FORCE_INLINE_ void render_target_request_clear(
		RID p_render_target, const Color& p_clear_color)
	{
		_fp_render_target_request_clear(p_render_target, p_clear_color);
	}

	_FORCE_INLINE_ bool render_target_is_clear_requested(RID p_render_target)
	{
		return _fp_render_target_is_clear_requested(p_render_target);
	}

	_FORCE_INLINE_ Color render_target_get_clear_request_color(RID p_render_target)
	{
		return _fp_render_target_get_clear_request_color(p_render_target);
	}

	_FORCE_INLINE_ void render_target_do_clear_request(RID p_render_target)
	{
		_fp_render_target_do_clear_request(p_render_target);
	}

	_FORCE_INLINE_ void render_target_set_sdf_size_and_scale(
		RID p_render_target, RSE::ViewportSDFOversize p_size, RSE::ViewportSDFScale p_scale)
	{
		_fp_render_target_set_sdf_size_and_scale(p_render_target, p_size, p_scale);
	}

	_FORCE_INLINE_ Rect2i render_target_get_sdf_rect(RID p_render_target)
	{
		return _fp_render_target_get_sdf_rect(p_render_target);
	}

	_FORCE_INLINE_ void render_target_mark_sdf_enabled(RID p_render_target, bool p_enabled)
	{
		_fp_render_target_mark_sdf_enabled(p_render_target, p_enabled);
	}

	_FORCE_INLINE_ void render_target_set_override(RID p_render_target, RID p_color_texture,
		RID p_depth_texture, RID p_velocity = RID(), RID p_velocity_depth = RID())
	{
		if (_fp_render_target_set_override) {
			_fp_render_target_set_override(
				p_render_target, p_color_texture, p_depth_texture, p_velocity, p_velocity_depth);
		}
	}

	_FORCE_INLINE_ RID render_target_get_override_color(RID p_render_target)
	{
		return _fp_render_target_get_override_color(p_render_target);
	}

	_FORCE_INLINE_ RID render_target_get_override_depth(RID p_render_target)
	{
		return _fp_render_target_get_override_depth(p_render_target);
	}

	_FORCE_INLINE_ RID render_target_get_override_velocity(RID p_render_target)
	{
		return _fp_render_target_get_override_velocity(p_render_target);
	}

	_FORCE_INLINE_ RID render_target_get_override_velocity_depth(RID p_render_target)
	{
		return _fp_render_target_get_override_velocity_depth(p_render_target);
	}

	_FORCE_INLINE_ void render_target_set_render_region(
		RID p_render_target, const Rect2i& p_render_region)
	{
		_fp_render_target_set_render_region(p_render_target, p_render_region);
	}

	_FORCE_INLINE_ Rect2i render_target_get_render_region(RID p_render_target)
	{
		return _fp_render_target_get_render_region(p_render_target);
	}

	_FORCE_INLINE_ void render_target_set_velocity_target_size(
		RID p_render_target, const Size2i& p_target_size)
	{
		_fp_render_target_set_velocity_target_size(p_render_target, p_target_size);
	}

	_FORCE_INLINE_ Size2i render_target_get_velocity_target_size(RID p_render_target)
	{
		return _fp_render_target_get_velocity_target_size(p_render_target);
	}

	_FORCE_INLINE_ bool render_target_was_used(RID p_render_target)
	{
		return _fp_render_target_was_used(p_render_target);
	}

	_FORCE_INLINE_ void render_target_set_as_unused(RID p_render_target)
	{
		_fp_render_target_set_as_unused(p_render_target);
	}

	_FORCE_INLINE_ void set_default_clear_color(const Color& p_color)
	{
		if (_fp_set_default_clear_color) {
			_fp_set_default_clear_color(p_color);
		}
	}

	_FORCE_INLINE_ Color get_default_clear_color()
	{
		if (_fp_get_default_clear_color) {
			return _fp_get_default_clear_color();
		}
		return Color();

	}
	inline bool (*_fp_gles3_multiview_supported)() = nullptr;
	inline RID (*_fp_gles3_texture_create_from_native_handle)(RSE::TextureType, Image::Format, uint64_t, int, int, int, int) = nullptr;
	inline void (*_fp_gles3_webxr_free_texture)(RID) = nullptr;
	inline void (*_fp_gles3_render_target_set_reattach_textures)(RID, bool) = nullptr;
} // namespace RendererTextureStorage
#endif // !VOLTAIRE_GAME_MODULE

#ifdef DEBUG_ENABLED
#define ERR_NOT_ON_RENDER_THREAD ERR_FAIL_COND(!Renderer::is_on_render_thread());
#define ERR_NOT_ON_RENDER_THREAD_V(m_ret) ERR_FAIL_COND_V(!Renderer::is_on_render_thread(), m_ret);
#else
#define ERR_NOT_ON_RENDER_THREAD
#define ERR_NOT_ON_RENDER_THREAD_V(m_ret)
#endif
class RendererCanvasCull;
class RendererViewport;
class RenderingMethod;

class Renderer final
{
	static inline BinaryMutex _thread_safe_mutex;

public:
	static inline const Vector2 SMALL_VEC2 = Vector2(CMP_EPSILON, CMP_EPSILON);
	static inline const Vector3 SMALL_VEC3 = Vector3(CMP_EPSILON, CMP_EPSILON, CMP_EPSILON);

private:
	struct Data
	{
		enum
		{
			MAX_INSTANCE_CULL = 8192,
			MAX_INSTANCE_LIGHTS = 4,
			LIGHT_CACHE_DIRTY = -1,
			MAX_LIGHTS_CULLED = 256,
			MAX_ROOM_CULL = 32,
			MAX_EXTERIOR_PORTALS = 128,
			MAX_LIGHT_SAMPLERS = 256,
			INSTANCE_ROOMLESS_MASK = (1 << 20)
		};

		uint64_t backend_frame_profile_frame = 0;
		double backend_frame_setup_time = 0.0;
		bool backend_print_gpu_profile = false;
		HashMap<String, float> backend_print_gpu_profile_task_time;
		uint64_t backend_print_frame_profile_ticks_from = 0;
		uint32_t backend_print_frame_profile_frame_count = 0;
		int backend_changes = 0;
		RID backend_test_cube;

		int mm_policy = 0;
		bool render_loop_enabled = true;

		RID test_texture;
		RID white_texture;
		RID test_material;
	};

	static RID _make_test_cube();
	static void _free_internal_rids();

public:
	static inline Data* data = nullptr;

	/* SUBSYSTEM & STORAGE POINTERS */
	static inline bool threaded = false;

	static inline RendererCanvasRender* canvas_render = nullptr;

	static inline RendererCanvasCull* canvas = nullptr;
	static inline RendererViewport* viewport = nullptr;

	static void fix_surface_compatibility(
		RenderingServerTypes::SurfaceData& p_surface, const String& p_path = String());
	static void set_boot_image(
		const Ref<Image>& p_image, const Color& p_color, bool p_scale, bool p_use_filter);

	/* SERVER LIFECYCLE */

	static void initialize();
	static void finalize();

	static bool is_initialized() { return data != nullptr; }

	/* TEXTURE API */

	static RID texture_2d_create(const Ref<Image>& p_image);
	static RID texture_2d_layered_create(
		const Vector<Ref<Image>>& p_layers, RSE::TextureLayeredType p_layered_type);
	static RID texture_3d_create(Image::Format p_format, int p_width, int p_height, int p_depth,
		bool p_mipmaps, const Vector<Ref<Image>>& p_data);
	static RID texture_external_create(int p_width, int p_height, uint64_t p_external_buffer = 0);
	static RID texture_proxy_create(RID p_base);
	static RID texture_drawable_create(int p_width, int p_height,
		RSE::TextureDrawableFormat p_format, const Color& p_color = Color(1, 1, 1, 1),
		bool p_with_mipmaps = false);

	static RID texture_create_from_native_handle(RSE::TextureType p_type, Image::Format p_format,
		uint64_t p_native_handle, int p_width, int p_height, int p_depth, int p_layers = 1,
		RSE::TextureLayeredType p_layered_type = RSE::TEXTURE_LAYERED_2D_ARRAY);

	static void texture_2d_update(RID p_texture, const Ref<Image>& p_image, int p_layer = 0);
	static void texture_3d_update(RID p_texture, const Vector<Ref<Image>>& p_data);
	static void texture_external_update(
		RID p_texture, int p_width, int p_height, uint64_t p_external_buffer = 0);
	static void texture_proxy_update(RID p_texture, RID p_proxy_to);

	static RID texture_2d_placeholder_create();
	static RID texture_2d_layered_placeholder_create(RSE::TextureLayeredType p_layered_type);
	static RID texture_3d_placeholder_create();

	static Ref<Image> texture_2d_get(RID p_texture);
	static Ref<Image> texture_2d_layer_get(RID p_texture, int p_layer);
	static Vector<Ref<Image>> texture_3d_get(RID p_texture);

	static void texture_replace(RID p_texture, RID p_by_texture);
	static void texture_set_size_override(RID p_texture, int p_width, int p_height);

	static void texture_set_path(RID p_texture, const String& p_path);
	static String texture_get_path(RID p_texture);

	static void texture_drawable_generate_mipmaps(RID p_texture);
	static RID texture_drawable_get_default_material();

	static Image::Format texture_get_format(RID p_texture);

	static void texture_set_detect_3d_callback(
		RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata);
	static void texture_set_detect_normal_callback(
		RID p_texture, RenderingServerTypes::TextureDetectCallback p_callback, void* p_userdata);
	static void texture_set_detect_roughness_callback(RID p_texture,
		RenderingServerTypes::TextureDetectRoughnessCallback p_callback, void* p_userdata);

	static void texture_debug_usage(List<RenderingServerTypes::TextureInfo>* r_info);

	static void texture_set_force_redraw_if_visible(RID p_texture, bool p_enable);

	static RID texture_rd_create(const RID& p_rd_texture,
		const RSE::TextureLayeredType p_layer_type = RSE::TEXTURE_LAYERED_2D_ARRAY);
	static RID texture_get_rd_texture(RID p_texture, bool p_srgb = false);
	static uint64_t texture_get_native_handle(RID p_texture, bool p_srgb = false);

	/* SHADER API */

	static RID shader_create();
	static RID shader_create_from_code(const String& p_code, const String& p_path_hint = String());

	static void shader_set_code(RID p_shader, const String& p_code);
	static void shader_set_path_hint(RID p_shader, const String& p_path);
	static String shader_get_code(RID p_shader);

	static void shader_set_default_texture_parameter(
		RID p_shader, const String& p_name, RID p_texture, int p_index = 0);
	static RID shader_get_default_texture_parameter(
		RID p_shader, const String& p_name, int p_index = 0);

	static RenderingServerTypes::ShaderNativeSourceCode shader_get_native_source_code(RID p_shader);

	/* COMMON MATERIAL API */

	static RID material_create();
	static RID material_create_from_shader(RID p_next_pass, int p_render_priority, RID p_shader);

	static void material_set_shader(RID p_shader_material, RID p_shader);
	static void material_set_param_ubo(RID p_material, const uint8_t* p_data, uint32_t p_size);
	static void material_set_render_priority(RID p_material, int priority);
	static void material_set_next_pass(RID p_material, RID p_next_material);
	static void material_set_use_debanding(bool p_enable);

	/* MESH API */

	static RID mesh_create_from_surfaces(
		const Vector<RenderingServerTypes::SurfaceData>& p_surfaces, int p_blend_shape_count = 0);
	static RID mesh_create();

	static void mesh_set_blend_shape_count(RID p_mesh, int p_blend_shape_count);

	static uint32_t mesh_surface_get_format_offset(
		uint32_t p_format, int p_vertex_len, int p_array_index);
	static uint32_t mesh_surface_get_format_vertex_stride(uint32_t p_format, int p_vertex_len);
	static uint32_t mesh_surface_get_format_normal_tangent_stride(
		uint32_t p_format, int p_vertex_len);
	static uint32_t mesh_surface_get_format_attribute_stride(uint32_t p_format, int p_vertex_len);
	static uint32_t mesh_surface_get_format_skin_stride(uint32_t p_format, int p_vertex_len);
	static uint32_t mesh_surface_get_format_index_stride(uint32_t p_format, int p_vertex_len);

	static void mesh_surface_make_offsets_from_format(uint64_t p_format, int p_vertex_len,
		int p_index_len, uint32_t* r_offsets, uint32_t& r_vertex_element_size,
		uint32_t& r_normal_element_size, uint32_t& r_attrib_element_size,
		uint32_t& r_skin_element_size);

	static void mesh_add_surface(RID p_mesh, const RenderingServerTypes::SurfaceData& p_surface);

	static int mesh_get_blend_shape_count(RID p_mesh);

	static void mesh_set_blend_shape_mode(RID p_mesh, RSE::BlendShapeMode p_mode);
	static RSE::BlendShapeMode mesh_get_blend_shape_mode(RID p_mesh);

	static void mesh_surface_update_vertex_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_attribute_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_skin_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);
	static void mesh_surface_update_index_region(
		RID p_mesh, int p_surface, int p_offset, const Vector<uint8_t>& p_data);

	static void mesh_surface_set_material(RID p_mesh, int p_surface, RID p_material);
	static RID mesh_surface_get_material(RID p_mesh, int p_surface);

	static RenderingServerTypes::SurfaceData mesh_get_surface(RID p_mesh, int p_surface);

	static int mesh_get_surface_count(RID p_mesh);

	static void mesh_set_custom_aabb(RID p_mesh, const AABB& p_aabb);
	static AABB mesh_get_custom_aabb(RID p_mesh);

	static void mesh_set_path(RID p_mesh, const String& p_path);
	static String mesh_get_path(RID p_mesh);

	static void mesh_set_shadow_mesh(RID p_mesh, RID p_shadow_mesh);

	static void mesh_surface_remove(RID p_mesh, int p_surface);
	static void mesh_clear(RID p_mesh);

	static RID mesh_surface_get_vertex_buffer_rd_rid(RID p_mesh, int p_surface);
	static RID mesh_surface_get_attribute_buffer_rd_rid(RID p_mesh, int p_surface);
	static RID mesh_surface_get_skin_buffer_rd_rid(RID p_mesh, int p_surface);
	static RID mesh_surface_get_index_buffer_rd_rid(RID p_mesh, int p_surface);

	static void mesh_debug_usage(List<RenderingServerTypes::MeshInfo>* r_info);

	/* MULTIMESH API */

	static RID multimesh_create();

	static void multimesh_allocate_data(RID p_multimesh, int p_instances,
		RSE::MultimeshTransformFormat p_transform_format, bool p_use_colors = false,
		bool p_use_custom_data = false, bool p_use_indirect = false);
	static int multimesh_get_instance_count(RID p_multimesh);

	static void multimesh_set_mesh(RID p_multimesh, RID p_mesh);
	static void multimesh_instance_set_transform(
		RID p_multimesh, int p_index, const Transform3D& p_transform);
	static void multimesh_instance_set_transform_2d(
		RID p_multimesh, int p_index, const Transform2D& p_transform);
	static void multimesh_instance_set_color(RID p_multimesh, int p_index, const Color& p_color);
	static void multimesh_instance_set_custom_data(
		RID p_multimesh, int p_index, const Color& p_color);

	static RID multimesh_get_mesh(RID p_multimesh);
	static AABB multimesh_get_aabb(RID p_multimesh);

	static void multimesh_set_custom_aabb(RID p_mesh, const AABB& p_aabb);
	static AABB multimesh_get_custom_aabb(RID p_mesh);

	static Transform3D multimesh_instance_get_transform(RID p_multimesh, int p_index);
	static Transform2D multimesh_instance_get_transform_2d(RID p_multimesh, int p_index);
	static Color multimesh_instance_get_color(RID p_multimesh, int p_index);
	static Color multimesh_instance_get_custom_data(RID p_multimesh, int p_index);

	static void multimesh_set_buffer(RID p_multimesh, const Vector<float>& p_buffer);
	static RID multimesh_get_command_buffer_rd_rid(RID p_multimesh);
	static RID multimesh_get_buffer_rd_rid(RID p_multimesh);
	static Vector<float> multimesh_get_buffer(RID p_multimesh);

	static void multimesh_set_buffer_interpolated(
		RID p_multimesh, const Vector<float>& p_buffer_curr, const Vector<float>& p_buffer_prev);
	static void multimesh_set_physics_interpolated(RID p_multimesh, bool p_interpolated);
	static void multimesh_set_physics_interpolation_quality(
		RID p_multimesh, RSE::MultimeshPhysicsInterpolationQuality p_quality);
	static void multimesh_instance_reset_physics_interpolation(RID p_multimesh, int p_index);
	static void multimesh_instances_reset_physics_interpolation(RID p_multimesh);

	static void multimesh_set_visible_instances(RID p_multimesh, int p_visible);
	static int multimesh_get_visible_instances(RID p_multimesh);

	/* SKELETON API */

	static RID skeleton_create();
	static void skeleton_allocate_data(RID p_skeleton, int p_bones, bool p_2d_skeleton = false);
	static int skeleton_get_bone_count(RID p_skeleton);
	static void skeleton_bone_set_transform(
		RID p_skeleton, int p_bone, const Transform3D& p_transform);
	static Transform3D skeleton_bone_get_transform(RID p_skeleton, int p_bone);
	static void skeleton_bone_set_transform_2d(
		RID p_skeleton, int p_bone, const Transform2D& p_transform);
	static Transform2D skeleton_bone_get_transform_2d(RID p_skeleton, int p_bone);
	static void skeleton_set_base_transform_2d(RID p_skeleton, const Transform2D& p_base_transform);

	/* LIGHT API */

	static RID directional_light_create();
	static RID omni_light_create();
	static RID spot_light_create();
	static RID area_light_create();

	static void light_set_color(RID p_light, const Color& p_color);
	static void light_set_param(RID p_light, RSE::LightParam p_param, float p_value);
	static void light_set_shadow(RID p_light, bool p_enabled);
	static void light_set_projector(RID p_light, RID p_texture);
	static void light_set_negative(RID p_light, bool p_enable);
	static void light_set_cull_mask(RID p_light, uint32_t p_mask);
	static void light_set_distance_fade(
		RID p_light, bool p_enabled, float p_begin, float p_shadow, float p_length);
	static void light_set_reverse_cull_face_mode(RID p_light, bool p_enabled);
	static void light_set_shadow_caster_mask(RID p_light, uint32_t p_caster_mask);

	static void light_set_bake_mode(RID p_light, RSE::LightBakeMode p_bake_mode);
	static void light_set_max_sdfgi_cascade(RID p_light, uint32_t p_cascade);

	static void light_omni_set_shadow_mode(RID p_light, RSE::LightOmniShadowMode p_mode);

	static void light_directional_set_shadow_mode(
		RID p_light, RSE::LightDirectionalShadowMode p_mode);
	static void light_directional_set_blend_splits(RID p_light, bool p_enable);
	static void light_directional_set_sky_mode(RID p_light, RSE::LightDirectionalSkyMode p_mode);

	static void light_area_set_size(RID p_light, const Vector2& p_size);
	static void light_area_set_normalize_energy(RID p_light, bool p_enabled);
	static void light_area_set_texture(RID p_light, RID p_texture);

	static RID shadow_atlas_create();
	static void shadow_atlas_set_size(RID p_atlas, int p_size, bool p_use_16_bits = true);
	static void shadow_atlas_set_quadrant_subdivision(
		RID p_atlas, int p_quadrant, int p_subdivision);

	static void directional_shadow_atlas_set_size(int p_size, bool p_16_bits = true);

	static void positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality);
	static void directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_quality);

	static void light_projectors_set_filter(RSE::LightProjectorFilter p_filter);

	/* REFLECTION PROBE API */

	static RID reflection_probe_create();

	static void reflection_probe_set_update_mode(
		RID p_probe, RSE::ReflectionProbeUpdateMode p_mode);
	static void reflection_probe_set_intensity(RID p_probe, float p_intensity);
	static void reflection_probe_set_blend_distance(RID p_probe, float p_blend_distance);

	static void reflection_probe_set_ambient_mode(
		RID p_probe, RSE::ReflectionProbeAmbientMode p_mode);
	static void reflection_probe_set_ambient_color(RID p_probe, const Color& p_color);
	static void reflection_probe_set_ambient_energy(RID p_probe, float p_energy);
	static void reflection_probe_set_max_distance(RID p_probe, float p_distance);
	static void reflection_probe_set_size(RID p_probe, const Vector3& p_size);
	static void reflection_probe_set_origin_offset(RID p_probe, const Vector3& p_offset);
	static void reflection_probe_set_as_interior(RID p_probe, bool p_enable);
	static void reflection_probe_set_enable_box_projection(RID p_probe, bool p_enable);
	static void reflection_probe_set_enable_shadows(RID p_probe, bool p_enable);
	static void reflection_probe_set_cull_mask(RID p_probe, uint32_t p_layers);
	static void reflection_probe_set_reflection_mask(RID p_probe, uint32_t p_layers);
	static void reflection_probe_set_resolution(RID p_probe, int p_resolution);
	static void reflection_probe_set_mesh_lod_threshold(RID p_probe, float p_pixels);

	/* DECAL API */

	static RID decal_create();
	static void decal_set_size(RID p_decal, const Vector3& p_size);
	static void decal_set_texture(RID p_decal, RSE::DecalTexture p_type, RID p_texture);
	static void decal_set_emission_energy(RID p_decal, float p_energy);
	static void decal_set_albedo_mix(RID p_decal, float p_mix);
	static void decal_set_modulate(RID p_decal, const Color& p_modulate);
	static void decal_set_cull_mask(RID p_decal, uint32_t p_layers);
	static void decal_set_distance_fade(RID p_decal, bool p_enabled, float p_begin, float p_length);
	static void decal_set_fade(RID p_decal, float p_above, float p_below);
	static void decal_set_normal_fade(RID p_decal, float p_fade);

	static void decals_set_filter(RSE::DecalFilter p_quality);

	/* VOXEL GI API */

	static RID voxel_gi_create();

	static void voxel_gi_allocate_data(RID p_voxel_gi, const Transform3D& p_to_cell_xform,
		const AABB& p_aabb, const Vector3i& p_octree_size, const Vector<uint8_t>& p_octree_cells,
		const Vector<uint8_t>& p_data_cells, const Vector<uint8_t>& p_distance_field,
		const Vector<int>& p_level_counts);

	static AABB voxel_gi_get_bounds(RID p_voxel_gi);
	static Vector3i voxel_gi_get_octree_size(RID p_voxel_gi);
	static Vector<uint8_t> voxel_gi_get_octree_cells(RID p_voxel_gi);
	static Vector<uint8_t> voxel_gi_get_data_cells(RID p_voxel_gi);
	static Vector<uint8_t> voxel_gi_get_distance_field(RID p_voxel_gi);
	static Vector<int> voxel_gi_get_level_counts(RID p_voxel_gi);
	static Transform3D voxel_gi_get_to_cell_xform(RID p_voxel_gi);

	static void voxel_gi_set_dynamic_range(RID p_voxel_gi, float p_range);
	static void voxel_gi_set_propagation(RID p_voxel_gi, float p_range);
	static void voxel_gi_set_energy(RID p_voxel_gi, float p_energy);
	static void voxel_gi_set_baked_exposure_normalization(RID p_voxel_gi, float p_baked_exposure);
	static void voxel_gi_set_bias(RID p_voxel_gi, float p_bias);
	static void voxel_gi_set_normal_bias(RID p_voxel_gi, float p_range);
	static void voxel_gi_set_interior(RID p_voxel_gi, bool p_enable);
	static void voxel_gi_set_use_two_bounces(RID p_voxel_gi, bool p_enable);

	static void voxel_gi_set_quality(RSE::VoxelGIQuality p_quality);

	static void sdfgi_reset();

	/* LIGHTMAP API */

	static RID lightmap_create();

	static void lightmap_set_textures(RID p_lightmap, RID p_light, bool p_uses_spherical_haromics);
	static void lightmap_set_probe_bounds(RID p_lightmap, const AABB& p_bounds);
	static void lightmap_set_probe_interior(RID p_lightmap, bool p_interior);
	static void lightmap_set_probe_capture_data(RID p_lightmap, const PackedVector3Array& p_points,
		const PackedColorArray& p_point_sh, const PackedInt32Array& p_tetrahedra,
		const PackedInt32Array& p_bsp_tree);
	static void lightmap_set_baked_exposure_normalization(RID p_lightmap, float p_exposure);
	static PackedVector3Array lightmap_get_probe_capture_points(RID p_lightmap);
	static PackedColorArray lightmap_get_probe_capture_sh(RID p_lightmap);
	static PackedInt32Array lightmap_get_probe_capture_tetrahedra(RID p_lightmap);
	static PackedInt32Array lightmap_get_probe_capture_bsp_tree(RID p_lightmap);

	static void lightmap_set_probe_capture_update_speed(float p_speed);
	static void lightmaps_set_bicubic_filter(bool p_enable);

	static void lightmap_set_shadowmask_textures(RID p_lightmap, RID p_shadow);
	static RSE::ShadowmaskMode lightmap_get_shadowmask_mode(RID p_lightmap);
	static void lightmap_set_shadowmask_mode(RID p_lightmap, RSE::ShadowmaskMode p_mode);

	/* PARTICLES API */

	static RID particles_create();
	static void particles_set_mode(RID p_particles, RSE::ParticlesMode p_mode);

	static void particles_set_emitting(RID p_particles, bool p_enable);
	static bool particles_get_emitting(RID p_particles);
	static void particles_set_amount(RID p_particles, int p_amount);
	static void particles_set_amount_ratio(RID p_particles, float p_amount_ratio);
	static void particles_set_lifetime(RID p_particles, double p_lifetime);
	static void particles_set_one_shot(RID p_particles, bool p_one_shot);
	static void particles_set_pre_process_time(RID p_particles, double p_time);
	static void particles_request_process_time(RID p_particles, real_t p_request_process_time,
		real_t p_request_process_time_residual = 0.0);
	static void particles_set_explosiveness_ratio(RID p_particles, float p_ratio);
	static void particles_set_randomness_ratio(RID p_particles, float p_ratio);
	static void particles_set_custom_aabb(RID p_particles, const AABB& p_aabb);
	static void particles_set_speed_scale(RID p_particles, double p_scale);
	static void particles_set_use_local_coordinates(RID p_particles, bool p_enable);
	static void particles_set_process_material(RID p_particles, RID p_material);
	static void particles_set_fixed_fps(RID p_particles, int p_fps);
	static void particles_set_interpolate(RID p_particles, bool p_enable);
	static void particles_set_fractional_delta(RID p_particles, bool p_enable);
	static void particles_set_collision_base_size(RID p_particles, float p_size);
	static void particles_set_seed(RID p_particles, uint32_t p_seed);

	static void particles_set_transform_align(
		RID p_particles, RSE::ParticlesTransformAlign p_transform_align);
	static void particles_set_transform_align_channel_filter(
		RID p_particles, RSE::ParticlesTransformAlignCustomSrc p_transform_align_channel_filter);
	static void particles_set_transform_align_axis(
		RID p_particles, RSE::ParticlesTransformAlignAxis p_rotation_axis);

	static void particles_set_trails(RID p_particles, bool p_enable, float p_length_sec);
	static void particles_set_trail_bind_poses(
		RID p_particles, const Vector<Transform3D>& p_bind_poses);

	static bool particles_is_inactive(RID p_particles);
	static void particles_request_process(RID p_particles);
	static void particles_restart(RID p_particles);

	static void particles_set_subemitter(RID p_particles, RID p_subemitter_particles);

	static void particles_emit(RID p_particles, const Transform3D& p_transform,
		const Vector3& p_velocity, const Color& p_color, const Color& p_custom,
		uint32_t p_emit_flags);

	static void particles_set_draw_order(RID p_particles, RSE::ParticlesDrawOrder p_order);

	static void particles_set_draw_passes(RID p_particles, int p_count);
	static void particles_set_draw_pass_mesh(RID p_particles, int p_pass, RID p_mesh);

	static AABB particles_get_current_aabb(RID p_particles);

	static void particles_set_emission_transform(RID p_particles, const Transform3D& p_transform);
	static void particles_set_emitter_velocity(RID p_particles, const Vector3& p_velocity);
	static void particles_set_interp_to_end(RID p_particles, float p_interp);

	/* PARTICLES COLLISION API */

	static RID particles_collision_create();

	static void particles_collision_set_collision_type(
		RID p_particles_collision, RSE::ParticlesCollisionType p_type);
	static void particles_collision_set_cull_mask(RID p_particles_collision, uint32_t p_cull_mask);
	static void particles_collision_set_sphere_radius(RID p_particles_collision, real_t p_radius);
	static void particles_collision_set_box_extents(
		RID p_particles_collision, const Vector3& p_extents);
	static void particles_collision_set_attractor_strength(
		RID p_particles_collision, real_t p_strength);
	static void particles_collision_set_attractor_directionality(
		RID p_particles_collision, real_t p_directionality);
	static void particles_collision_set_attractor_attenuation(
		RID p_particles_collision, real_t p_curve);
	static void particles_collision_set_field_texture(RID p_particles_collision, RID p_texture);

	static void particles_collision_height_field_update(RID p_particles_collision);

	static void particles_collision_set_height_field_resolution(
		RID p_particles_collision, RSE::ParticlesCollisionHeightfieldResolution p_resolution);
	static void particles_collision_set_height_field_mask(
		RID p_particles_collision, uint32_t p_heightfield_mask);

	/* FOG VOLUME API */

	static RID fog_volume_create();

	static void fog_volume_set_shape(RID p_fog_volume, RSE::FogVolumeShape p_shape);
	static void fog_volume_set_size(RID p_fog_volume, const Vector3& p_size);
	static void fog_volume_set_material(RID p_fog_volume, RID p_material);

	/* VISIBILITY NOTIFIER API */

	static RID visibility_notifier_create();
	static void visibility_notifier_set_aabb(RID p_notifier, const AABB& p_aabb);

	/* OCCLUDER API */

	static RID occluder_create();
	static void occluder_set_mesh(
		RID p_occluder, const PackedVector3Array& p_vertices, const PackedInt32Array& p_indices);

	/* CAMERA API */

	static RID camera_create();
	static void camera_set_perspective(
		RID p_camera, float p_fovy_degrees, float p_z_near, float p_z_far);
	static void camera_set_orthogonal(RID p_camera, float p_size, float p_z_near, float p_z_far);
	static void camera_set_frustum(
		RID p_camera, float p_size, Vector2 p_offset, float p_z_near, float p_z_far);
	static void camera_set_transform(RID p_camera, const Transform3D& p_transform);
	static void camera_set_cull_mask(RID p_camera, uint32_t p_layers);
	static void camera_set_environment(RID p_camera, RID p_env);
	static void camera_set_camera_attributes(RID p_camera, RID p_camera_attributes);
	static void camera_set_compositor(RID p_camera, RID p_compositor);
	static void camera_set_use_vertical_aspect(RID p_camera, bool p_enable);

	/* VIEWPORT API */

	static RID viewport_create();

#ifndef XR_DISABLED
	static void viewport_set_use_xr(RID p_viewport, bool p_use_xr);
#endif // !XR_DISABLED

	static void viewport_set_size(RID p_viewport, int p_width, int p_height, int p_view_count = 1);
	static void viewport_set_active(RID p_viewport, bool p_active);
	static void viewport_set_parent_viewport(RID p_viewport, RID p_parent_viewport);
	static void viewport_set_canvas_cull_mask(RID p_viewport, uint32_t p_canvas_cull_mask);

	static void viewport_attach_to_screen(RID p_viewport, const Rect2& p_rect = Rect2(),
		DisplayServerEnums::WindowID p_screen = DisplayServerEnums::MAIN_WINDOW_ID);
	static void viewport_set_render_direct_to_screen(RID p_viewport, bool p_enable);

	static void viewport_set_scaling_3d_mode(
		RID p_viewport, RSE::ViewportScaling3DMode p_scaling_3d_mode);
	static void viewport_set_scaling_3d_scale(RID p_viewport, float p_scaling_3d_scale);
	static void viewport_set_fsr_sharpness(RID p_viewport, float p_fsr_sharpness);
	static void viewport_set_texture_mipmap_bias(RID p_viewport, float p_texture_mipmap_bias);
	static void viewport_set_anisotropic_filtering_level(
		RID p_viewport, RSE::ViewportAnisotropicFiltering p_anisotropic_filtering_level);

	static void viewport_set_update_mode(RID p_viewport, RSE::ViewportUpdateMode p_mode);
	static RSE::ViewportUpdateMode viewport_get_update_mode(RID p_viewport);

	static void viewport_set_clear_mode(RID p_viewport, RSE::ViewportClearMode p_clear_mode);

	static RID viewport_get_render_target(RID p_viewport);
	static RID viewport_get_texture(RID p_viewport);

	static void viewport_set_environment_mode(RID p_viewport, RSE::ViewportEnvironmentMode p_mode);
	static void viewport_set_disable_3d(RID p_viewport, bool p_disable);
	static void viewport_set_disable_2d(RID p_viewport, bool p_disable);

	static void viewport_attach_camera(RID p_viewport, RID p_camera);
	static void viewport_set_scenario(RID p_viewport, RID p_scenario);
	static void viewport_attach_canvas(RID p_viewport, RID p_canvas);
	static void viewport_remove_canvas(RID p_viewport, RID p_canvas);
	static void viewport_set_canvas_transform(
		RID p_viewport, RID p_canvas, const Transform2D& p_offset);
	static void viewport_set_transparent_background(RID p_viewport, bool p_enabled);
	static void viewport_set_use_hdr_2d(RID p_viewport, bool p_use_hdr);
	static bool viewport_is_using_hdr_2d(RID p_viewport);
	static void viewport_set_snap_2d_transforms_to_pixel(RID p_viewport, bool p_enabled);
	static void viewport_set_snap_2d_vertices_to_pixel(RID p_viewport, bool p_enabled);

	static void viewport_set_default_canvas_item_texture_filter(
		RID p_viewport, RSE::CanvasItemTextureFilter p_filter);
	static void viewport_set_default_canvas_item_texture_repeat(
		RID p_viewport, RSE::CanvasItemTextureRepeat p_repeat);

	static void viewport_set_global_canvas_transform(
		RID p_viewport, const Transform2D& p_transform);
	static void viewport_set_canvas_stacking(
		RID p_viewport, RID p_canvas, int p_layer, int p_sublayer);

	static void viewport_set_sdf_oversize_and_scale(
		RID p_viewport, RSE::ViewportSDFOversize p_oversize, RSE::ViewportSDFScale p_scale);

	static void viewport_set_positional_shadow_atlas_size(
		RID p_viewport, int p_size, bool p_16_bits = true);
	static void viewport_set_positional_shadow_atlas_quadrant_subdivision(
		RID p_viewport, int p_quadrant, int p_subdiv);

	static void viewport_set_msaa_3d(RID p_viewport, RSE::ViewportMSAA p_msaa);
	static void viewport_set_msaa_2d(RID p_viewport, RSE::ViewportMSAA p_msaa);

	static void viewport_set_screen_space_aa(RID p_viewport, RSE::ViewportScreenSpaceAA p_mode);

	static void viewport_set_use_taa(RID p_viewport, bool p_use_taa);
	static void viewport_set_use_debanding(RID p_viewport, bool p_use_debanding);
	static void viewport_set_force_motion_vectors(RID p_viewport, bool p_force_motion_vectors);

	static void viewport_set_mesh_lod_threshold(RID p_viewport, float p_pixels);

	static void viewport_set_use_occlusion_culling(RID p_viewport, bool p_use_occlusion_culling);
	static void viewport_set_occlusion_rays_per_thread(int p_rays_per_thread);

	static void viewport_set_occlusion_culling_build_quality(
		RSE::ViewportOcclusionCullingBuildQuality p_quality);

	static int viewport_get_render_info(
		RID p_viewport, RSE::ViewportRenderInfoType p_type, RSE::ViewportRenderInfo p_info);

	static void viewport_set_debug_draw(RID p_viewport, RSE::ViewportDebugDraw p_draw);

	static void viewport_set_measure_render_time(RID p_viewport, bool p_enable);
	static double viewport_get_measured_render_time_cpu(RID p_viewport);
	static double viewport_get_measured_render_time_gpu(RID p_viewport);

	static RID viewport_find_from_screen_attachment(
		DisplayServerEnums::WindowID p_id = DisplayServerEnums::MAIN_WINDOW_ID);

	static void viewport_set_vrs_mode(RID p_viewport, RSE::ViewportVRSMode p_mode);
	static void viewport_set_vrs_update_mode(RID p_viewport, RSE::ViewportVRSUpdateMode p_mode);
	static void viewport_set_vrs_texture(RID p_viewport, RID p_texture);

	/* SKY API */

	static RID sky_create();
	static void sky_set_radiance_size(RID p_sky, int p_radiance_size);
	static void sky_set_mode(RID p_sky, RSE::SkyMode p_mode);
	static void sky_set_material(RID p_sky, RID p_material);
	static Ref<Image> sky_bake_panorama(
		RID p_sky, float p_energy, bool p_bake_irradiance, const Size2i& p_size);

	/* COMPOSITOR EFFECTS API */

	static RID compositor_effect_create();
	static void compositor_effect_set_enabled(RID p_effect, bool p_enabled);
	static void compositor_effect_set_flag(
		RID p_effect, RSE::CompositorEffectFlags p_flag, bool p_set);

	/* COMPOSITOR API */

	static RID compositor_create();

	/* ENVIRONMENT API */

	static RID environment_create();

	static void environment_set_background(RID p_env, RSE::EnvironmentBG p_bg);
	static void environment_set_sky(RID p_env, RID p_sky);
	static void environment_set_sky_custom_fov(RID p_env, float p_scale);
	static void environment_set_sky_orientation(RID p_env, const Basis& p_orientation);
	static void environment_set_bg_color(RID p_env, const Color& p_color);
	static void environment_set_bg_energy(RID p_env, float p_multiplier, float p_exposure_value);
	static void environment_set_canvas_max_layer(RID p_env, int p_max_layer);
	static void environment_set_ambient_light(RID p_env, const Color& p_color,
		RSE::EnvironmentAmbientSource p_ambient = RSE::ENV_AMBIENT_SOURCE_BG, float p_energy = 1.0,
		float p_sky_contribution = 0.0,
		RSE::EnvironmentReflectionSource p_reflection_source = RSE::ENV_REFLECTION_SOURCE_BG);
	static void environment_set_camera_feed_id(RID p_env, int p_camera_feed_id);

	static void environment_set_glow(RID p_env, bool p_enable, Vector<float> p_levels,
		float p_intensity, float p_strength, float p_mix, float p_bloom_threshold,
		RSE::EnvironmentGlowBlendMode p_blend_mode, float p_hdr_bleed_threshold,
		float p_hdr_bleed_scale, float p_hdr_luminance_cap, float p_glow_map_strength,
		RID p_glow_map);

	static void environment_glow_set_use_bicubic_upscale(bool p_enable);

	static void environment_set_tonemap(
		RID p_env, RSE::EnvironmentToneMapper p_tone_mapper, float p_exposure, float p_white);
	static void environment_set_tonemap_agx_contrast(RID p_env, float p_agx_contrast);
	static void environment_set_adjustment(RID p_env, bool p_enable, float p_brightness,
		float p_contrast, float p_saturation, bool p_use_1d_color_correction,
		RID p_color_correction);

	static void environment_set_ssr(RID p_env, bool p_enable, int p_max_steps, float p_fade_in,
		float p_fade_out, float p_depth_tolerance);

	static void environment_set_ssr_half_size(bool p_half_size);

	static void environment_set_ssr_roughness_quality(
		RSE::EnvironmentSSRRoughnessQuality p_quality);

	static void environment_set_ssao(RID p_env, bool p_enable, float p_radius, float p_intensity,
		float p_power, float p_detail, float p_horizon, float p_sharpness, float p_light_affect,
		float p_ao_channel_affect);

	static void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to);

	static void environment_set_ssil(RID p_env, bool p_enable, float p_radius, float p_intensity,
		float p_sharpness, float p_normal_rejection);

	static void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_quality,
		bool p_half_size, float p_adaptive_target, int p_blur_passes, float p_fadeout_from,
		float p_fadeout_to);

	static void environment_set_sdfgi(RID p_env, bool p_enable, int p_cascades,
		float p_min_cell_size, RSE::EnvironmentSDFGIYScale p_y_scale, bool p_use_occlusion,
		float p_bounce_feedback, bool p_read_sky, float p_energy, float p_normal_bias,
		float p_probe_bias);

	static void environment_set_sdfgi_ray_count(RSE::EnvironmentSDFGIRayCount p_ray_count);

	static void environment_set_sdfgi_frames_to_converge(
		RSE::EnvironmentSDFGIFramesToConverge p_frames);

	static void environment_set_sdfgi_frames_to_update_light(
		RSE::EnvironmentSDFGIFramesToUpdateLight p_update);

	static void environment_set_fog(RID p_env, bool p_enable, const Color& p_light_color,
		float p_light_energy, float p_sun_scatter, float p_density, float p_height,
		float p_height_density, float p_aerial_perspective, float p_sky_affect,
		RSE::EnvironmentFogMode p_mode = RSE::EnvironmentFogMode::ENV_FOG_MODE_EXPONENTIAL);
	static void environment_set_fog_depth(RID p_env, float p_curve, float p_begin, float p_end);

	static void environment_set_volumetric_fog(RID p_env, bool p_enable, float p_density,
		const Color& p_albedo, const Color& p_emission, float p_emission_energy, float p_anisotropy,
		float p_length, float p_detail_spread, float p_gi_inject, bool p_temporal_reprojection,
		float p_temporal_reprojection_amount, float p_ambient_inject, float p_sky_affect);
	static void environment_set_volumetric_fog_volume_size(int p_size, int p_depth);
	static void environment_set_volumetric_fog_filter_active(bool p_enable);

	static Ref<Image> environment_bake_panorama(
		RID p_env, bool p_bake_irradiance, const Size2i& p_size);

	static void screen_space_roughness_limiter_set_active(
		bool p_enable, float p_amount, float p_limit);

	static void sub_surface_scattering_set_quality(RSE::SubSurfaceScatteringQuality p_quality);
	static void sub_surface_scattering_set_scale(float p_scale, float p_depth_scale);

	/* CAMERA ATTRIBUTES API */

	static RID camera_attributes_create();

	static void camera_attributes_set_dof_blur_quality(
		RSE::DOFBlurQuality p_quality, bool p_use_jitter);

	static void camera_attributes_set_dof_blur_bokeh_shape(RSE::DOFBokehShape p_shape);

	static void camera_attributes_set_dof_blur(RID p_camera_attributes, bool p_far_enable,
		float p_far_distance, float p_far_transition, bool p_near_enable, float p_near_distance,
		float p_near_transition, float p_amount);
	static void camera_attributes_set_exposure(
		RID p_camera_attributes, float p_multiplier, float p_exposure_normalization);
	static void camera_attributes_set_auto_exposure(RID p_camera_attributes, bool p_enable,
		float p_min_sensitivity, float p_max_sensitivity, float p_speed, float p_scale);

	/* SCENARIO API */

	static RID scenario_create();

	static void scenario_set_environment(RID p_scenario, RID p_environment);
	static void scenario_set_fallback_environment(RID p_scenario, RID p_environment);
	static void scenario_set_camera_attributes(RID p_scenario, RID p_camera_attributes);
	static void scenario_set_compositor(RID p_scenario, RID p_compositor);

	/* INSTANCING API */

	static RID instance_create2(RID p_base, RID p_scenario);
	static RID instance_create();

	static void instance_set_base(RID p_instance, RID p_base);
	static void instance_set_scenario(RID p_instance, RID p_scenario);
	static void instance_set_layer_mask(RID p_instance, uint32_t p_mask);
	static void instance_set_pivot_data(
		RID p_instance, float p_sorting_offset, bool p_use_aabb_center);
	static void instance_set_transform(RID p_instance, const Transform3D& p_transform);
	static void instance_set_blend_shape_weight(RID p_instance, int p_shape, float p_weight);
	static void instance_set_surface_override_material(
		RID p_instance, int p_surface, RID p_material);
	static void instance_set_visible(RID p_instance, bool p_visible);

	static void instance_teleport(RID p_instance);
	static void instance_set_custom_aabb(RID p_instance, AABB p_aabb);
	static void instance_attach_skeleton(RID p_instance, RID p_skeleton);
	static void instance_set_extra_visibility_margin(RID p_instance, real_t p_margin);
	static void instance_set_visibility_parent(RID p_instance, RID p_parent_instance);
	static void instance_set_ignore_culling(RID p_instance, bool p_enabled);

	static PackedInt64Array _instances_cull_aabb_bind(const AABB& p_aabb, RID p_scenario = RID());
	static PackedInt64Array _instances_cull_ray_bind(
		const Vector3& p_from, const Vector3& p_to, RID p_scenario = RID());

	static void instance_geometry_set_flag(
		RID p_instance, RSE::InstanceFlags p_flags, bool p_enabled);
	static void instance_geometry_set_cast_shadows_setting(
		RID p_instance, RSE::ShadowCastingSetting p_shadow_casting_setting);
	static void instance_geometry_set_material_override(RID p_instance, RID p_material);
	static void instance_geometry_set_material_overlay(RID p_instance, RID p_material);
	static void instance_geometry_set_visibility_range(RID p_instance, float p_min, float p_max,
		float p_min_margin, float p_max_margin, RSE::VisibilityRangeFadeMode p_fade_mode);
	static void instance_geometry_set_lightmap(
		RID p_instance, RID p_lightmap, const Rect2& p_lightmap_uv_scale, int p_lightmap_slice);
	static void instance_geometry_set_lod_bias(RID p_instance, float p_lod_bias);
	static void instance_geometry_set_transparency(RID p_instance, float p_transparency);

	/* CANVAS API (2D) */

	static RID canvas_create();
	static void canvas_set_item_mirroring(RID p_canvas, RID p_item, const Point2& p_mirroring);
	static void canvas_set_item_repeat(RID p_item, const Point2& p_repeat_size, int p_repeat_times);
	static void canvas_set_modulate(RID p_canvas, const Color& p_color);
	static void canvas_set_parent(RID p_canvas, RID p_parent, float p_scale);
	static void canvas_set_disable_scale(bool p_disable);

	/* CANVAS TEXTURE API */

	static RID canvas_texture_create();
	static void canvas_texture_set_channel(
		RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture);
	static void canvas_texture_set_shading_parameters(
		RID p_canvas_texture, const Color& p_base_color, float p_shininess);

	static void canvas_texture_set_texture_filter(
		RID p_canvas_texture, RSE::CanvasItemTextureFilter p_filter);
	static void canvas_texture_set_texture_repeat(
		RID p_canvas_texture, RSE::CanvasItemTextureRepeat p_repeat);

	/* CANVAS ITEM API */

	static RID canvas_item_create();
	static void canvas_item_set_parent(RID p_item, RID p_parent);

	static void canvas_item_set_default_texture_filter(
		RID p_item, RSE::CanvasItemTextureFilter p_filter);
	static void canvas_item_set_default_texture_repeat(
		RID p_item, RSE::CanvasItemTextureRepeat p_repeat);

	static void canvas_item_set_visible(RID p_item, bool p_visible);
	static void canvas_item_set_light_mask(RID p_item, int p_mask);

	static void canvas_item_set_update_when_visible(RID p_item, bool p_update);

	static void canvas_item_set_transform(RID p_item, const Transform2D& p_transform);
	static void canvas_item_set_clip(RID p_item, bool p_clip);
	static void canvas_item_set_distance_field_mode(RID p_item, bool p_enable);
	static void canvas_item_set_custom_rect(
		RID p_item, bool p_custom_rect, const Rect2& p_rect = Rect2());
	static void canvas_item_set_modulate(RID p_item, const Color& p_color);
	static void canvas_item_set_self_modulate(RID p_item, const Color& p_color);
	static void canvas_item_set_visibility_layer(RID p_item, uint32_t p_visibility_layer);

	static void canvas_item_set_draw_behind_parent(RID p_item, bool p_enable);
	static void canvas_item_set_use_identity_transform(RID p_item, bool p_enabled);

	static void canvas_item_add_line(RID p_item, const Point2& p_from, const Point2& p_to,
		const Color& p_color, float p_width = -1.0, bool p_antialiased = false);
	static void canvas_item_add_polyline(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, float p_width = -1.0, bool p_antialiased = false);
	static void canvas_item_add_multiline(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, float p_width = -1.0, bool p_antialiased = false);
	static void canvas_item_add_rect(
		RID p_item, const Rect2& p_rect, const Color& p_color, bool p_antialiased = false);
	static void canvas_item_add_ellipse(RID p_item, const Point2& p_pos, float p_major,
		float p_minor, const Color& p_color, bool p_antialiased = false);
	static void canvas_item_add_circle(RID p_item, const Point2& p_pos, float p_radius,
		const Color& p_color, bool p_antialiased = false);
	static void canvas_item_add_texture_rect(RID p_item, const Rect2& p_rect, RID p_texture,
		bool p_tile = false, const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false);
	static void canvas_item_add_texture_rect_region(RID p_item, const Rect2& p_rect, RID p_texture,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = false);
	static void canvas_item_add_msdf_texture_rect_region(RID p_item, const Rect2& p_rect,
		RID p_texture, const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1),
		int p_outline_size = 0, float p_px_range = 1.0, float p_scale = 1.0);
	static void canvas_item_add_lcd_texture_rect_region(RID p_item, const Rect2& p_rect,
		RID p_texture, const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1));
	static void canvas_item_add_nine_patch(RID p_item, const Rect2& p_rect, const Rect2& p_source,
		RID p_texture, const Vector2& p_topleft, const Vector2& p_bottomright,
		RSE::NinePatchAxisMode p_x_axis_mode = RSE::NINE_PATCH_STRETCH,
		RSE::NinePatchAxisMode p_y_axis_mode = RSE::NINE_PATCH_STRETCH, bool p_draw_center = true,
		const Color& p_modulate = Color(1, 1, 1));
	static void canvas_item_add_primitive(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, const Vector<Point2>& p_uvs, RID p_texture);
	static void canvas_item_add_polygon(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, const Vector<Point2>& p_uvs = Vector<Point2>(),
		RID p_texture = RID());
	static void canvas_item_add_triangle_array(RID p_item, const Vector<int>& p_indices,
		const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		const Vector<Point2>& p_uvs = Vector<Point2>(), const Vector<int>& p_bones = Vector<int>(),
		const Vector<float>& p_weights = Vector<float>(), RID p_texture = RID(), int p_count = -1);
	static void canvas_item_add_mesh(RID p_item, const RID& p_mesh,
		const Transform2D& p_transform = Transform2D(), const Color& p_modulate = Color(1, 1, 1),
		RID p_texture = RID());
	static void canvas_item_add_multimesh(RID p_item, RID p_mesh, RID p_texture = RID());
	static void canvas_item_add_particles(RID p_item, RID p_particles, RID p_texture);
	static void canvas_item_add_set_transform(RID p_item, const Transform2D& p_transform);
	static void canvas_item_add_clip_ignore(RID p_item, bool p_ignore);
	static void canvas_item_add_animation_slice(RID p_item, double p_animation_length,
		double p_slice_begin, double p_slice_end, double p_offset);

	static void canvas_item_set_sort_children_by_y(RID p_item, bool p_enable);
	static void canvas_item_set_z_index(RID p_item, int p_z);
	static void canvas_item_set_z_as_relative_to_parent(RID p_item, bool p_enable);
	static void canvas_item_set_copy_to_backbuffer(RID p_item, bool p_enable, const Rect2& p_rect);

	static void canvas_item_attach_skeleton(RID p_item, RID p_skeleton);

	static void canvas_item_clear(RID p_item);
	static void canvas_item_set_draw_index(RID p_item, int p_index);

	static void canvas_item_set_material(RID p_item, RID p_material);
	static void canvas_item_set_use_parent_material(RID p_item, bool p_enable);

	static void canvas_item_set_canvas_group_mode(RID p_item, RSE::CanvasGroupMode p_mode,
		float p_clear_margin = 5.0, bool p_fit_empty = false, float p_fit_margin = 0.0,
		bool p_blur_mipmaps = false);

	static void canvas_item_set_debug_redraw(bool p_enabled);
	static bool canvas_item_get_debug_redraw();

	static void canvas_item_set_interpolated(RID p_item, bool p_interpolated);
	static void canvas_item_reset_physics_interpolation(RID p_item);
	static void canvas_item_transform_physics_interpolation(
		RID p_item, const Transform2D& p_transform);

	/* CANVAS LIGHT */

	static RID canvas_light_create();
	static void canvas_light_set_mode(RID p_light, RSE::CanvasLightMode p_mode);
	static void canvas_light_attach_to_canvas(RID p_light, RID p_canvas);
	static void canvas_light_set_enabled(RID p_light, bool p_enabled);
	static void canvas_light_set_transform(RID p_light, const Transform2D& p_transform);
	static void canvas_light_set_color(RID p_light, const Color& p_color);
	static void canvas_light_set_height(RID p_light, float p_height);
	static void canvas_light_set_energy(RID p_light, float p_energy);
	static void canvas_light_set_z_range(RID p_light, int p_min_z, int p_max_z);
	static void canvas_light_set_layer_range(RID p_light, int p_min_layer, int p_max_layer);
	static void canvas_light_set_item_cull_mask(RID p_light, int p_mask);
	static void canvas_light_set_item_shadow_cull_mask(RID p_light, int p_mask);

	static void canvas_light_set_directional_distance(RID p_light, float p_distance);

	static void canvas_light_set_texture_scale(RID p_light, float p_scale);
	static void canvas_light_set_texture(RID p_light, RID p_texture);
	static void canvas_light_set_texture_offset(RID p_light, const Vector2& p_offset);

	static void canvas_light_set_blend_mode(RID p_light, RSE::CanvasLightBlendMode p_mode);

	static void canvas_light_set_shadow_enabled(RID p_light, bool p_enabled);
	static void canvas_light_set_shadow_filter(RID p_light, RSE::CanvasLightShadowFilter p_filter);
	static void canvas_light_set_shadow_color(RID p_light, const Color& p_color);
	static void canvas_light_set_shadow_smooth(RID p_light, float p_smooth);

	static void canvas_light_set_interpolated(RID p_light, bool p_interpolated);
	static void canvas_light_reset_physics_interpolation(RID p_light);
	static void canvas_light_transform_physics_interpolation(
		RID p_light, const Transform2D& p_transform);

	/* CANVAS LIGHT OCCLUDER API */

	static RID canvas_light_occluder_create();
	static void canvas_light_occluder_attach_to_canvas(RID p_occluder, RID p_canvas);
	static void canvas_light_occluder_set_enabled(RID p_occluder, bool p_enabled);
	static void canvas_light_occluder_set_polygon(RID p_occluder, RID p_polygon);
	static void canvas_light_occluder_set_as_sdf_collision(RID p_occluder, bool p_enable);
	static void canvas_light_occluder_set_transform(RID p_occluder, const Transform2D& p_xform);
	static void canvas_light_occluder_set_light_mask(RID p_occluder, int p_mask);

	static void canvas_light_occluder_set_interpolated(RID p_occluder, bool p_interpolated);
	static void canvas_light_occluder_reset_physics_interpolation(RID p_occluder);
	static void canvas_light_occluder_transform_physics_interpolation(
		RID p_occluder, const Transform2D& p_transform);

	/* CANVAS OCCLUDER POLYGON API */

	static RID canvas_occluder_polygon_create();
	static void canvas_occluder_polygon_set_shape(
		RID p_occluder_polygon, const Vector<Vector2>& p_shape, bool p_closed);

	static void canvas_occluder_polygon_set_cull_mode(
		RID p_occluder_polygon, RSE::CanvasOccluderPolygonCullMode p_mode);

	static void canvas_set_shadow_texture_size(int p_size);

	static Rect2 debug_canvas_item_get_rect(RID p_item);
	static Rect2 _debug_canvas_item_get_rect(RID p_item);

	/* GLOBAL SHADER PARAMETERS API */

	static void global_shader_parameter_remove(const String& p_name);
	static Vector<String> global_shader_parameter_get_list();

	static RSE::GlobalShaderParameterType global_shader_parameter_get_type(
		const String& p_name);

	static void global_shader_parameters_load_settings(bool p_load_textures);
	static void global_shader_parameters_clear();

	static int global_shader_uniform_type_get_shader_datatype(
		RSE::GlobalShaderParameterType p_type);

	/* FREE */

	static void free_rid(RID p_rid);

	/* INTERPOLATION */

	static void set_physics_interpolation_enabled(bool p_enabled);

	/* EVENT QUEUING */

	static void draw(bool p_swap_buffers = true, double p_frame_step = 0.0);
	static void sync();
	static bool has_changed();
	static void tick();
	static void pre_draw(bool p_will_draw);

	/* STATUS INFORMATION */

	static uint64_t get_rendering_info(RSE::RenderingInfo p_info);
	static String get_video_adapter_name();
	static String get_video_adapter_vendor();
	static RenderingDeviceEnums::DeviceType get_video_adapter_type();
	static String get_video_adapter_api_version();

	static void set_frame_profiling_enabled(bool p_enable);
	static uint64_t get_frame_profile_frame();

	static double get_frame_setup_time_cpu();

	static void gi_set_use_half_resolution(bool p_enable);

	/* TESTING */

	static RID get_test_cube();
	static RID get_test_texture();
	static RID get_white_texture();

	static void sdfgi_set_debug_probe_select(const Vector3& p_position, const Vector3& p_dir);

	static RID make_sphere_mesh(int p_lats, int p_lons, real_t p_radius);

	static void mesh_add_surface_from_mesh_data(
		RID p_mesh, const Geometry3D::MeshData& p_mesh_data);
	static void mesh_add_surface_from_planes(RID p_mesh, const Vector<Plane>& p_planes);

	/* BACKGROUND */

	static void set_boot_image_with_stretch(const Ref<Image>& p_image, const Color& p_color,
		RSE::SplashStretchMode p_stretch_mode, bool p_use_filter = true);

	static Color get_default_clear_color();
	static void set_default_clear_color(const Color& p_color);

	/* MISC */

	static bool has_os_feature(const String& p_feature);

	static void set_debug_generate_wireframes(bool p_generate);

	static void call_set_vsync_mode(
		DisplayServerEnums::VSyncMode p_mode, DisplayServerEnums::WindowID p_window);

	static bool is_low_end();

	static void set_print_gpu_profile(bool p_enable);

	static Size2i get_maximum_viewport_size();

	static bool is_render_loop_enabled();
	static void set_render_loop_enabled(bool p_enabled);

	static bool is_on_render_thread();

	static String get_current_rendering_driver_name();
	static String get_current_rendering_method();

#ifdef TOOLS_ENABLED
	static void get_argument_options(
		const String& p_function, int p_idx, List<String>* r_options);

	typedef void (*SurfaceUpgradeCallback)();
	static void set_surface_upgrade_callback(SurfaceUpgradeCallback p_callback);
	static void set_warn_on_surface_upgrade(bool p_warn);
#endif

	static void redraw_request()
	{
		if (data) {
			data->backend_changes++;
		}
	}

	/* LIFECYCLE DISALLOWANCE */

	Renderer() = delete;
	Renderer(const Renderer&) = delete;
	Renderer& operator=(const Renderer&) = delete;
	~Renderer() = delete;
};

#ifndef VOLTAIRE_GAME_MODULE
enum ShaderStageChunkType
{
	SHADER_STAGE_CHUNK_VERSION_DEFINES,
	SHADER_STAGE_CHUNK_MATERIAL_UNIFORMS,
	SHADER_STAGE_CHUNK_VERTEX_GLOBALS,
	SHADER_STAGE_CHUNK_FRAGMENT_GLOBALS,
	SHADER_STAGE_CHUNK_COMPUTE_GLOBALS,
	SHADER_STAGE_CHUNK_RAYGEN_GLOBALS,
	SHADER_STAGE_CHUNK_ANY_HIT_GLOBALS,
	SHADER_STAGE_CHUNK_CLOSEST_HIT_GLOBALS,
	SHADER_STAGE_CHUNK_MISS_GLOBALS,
	SHADER_STAGE_CHUNK_INTERSECTION_GLOBALS,
	SHADER_STAGE_CHUNK_CODE,
	SHADER_STAGE_CHUNK_TEXT
};

using ShaderStageChunk = FlatTuple<ShaderStageChunkType, String, CharString>;

class ShaderRD
{
public:
	using VariantDefine = FlatTuple<int, CharString, bool>;
	static inline VariantDefine make_variant_define(int p_group = 0, const String& p_text = String(), bool p_default_enabled = true)
	{
		return VariantDefine(p_group, p_text.utf8(), p_default_enabled);
	}

	typedef Pair<ShaderRD*, RID> ShaderVersionPair;
	typedef HashSet<ShaderVersionPair> ShaderVersionPairSet;

	struct StageData
	{
		const char* vertex_code = nullptr;
		const char* fragment_code = nullptr;
		const char* compute_code = nullptr;
		const char* raygen_code = nullptr;
		const char* any_hit_code = nullptr;
		const char* closest_hit_code = nullptr;
		const char* miss_code = nullptr;
		const char* intersection_code = nullptr;
		const char* name = nullptr;
		bool is_raytracing = false;
	};

private:
	// versions
	CharString general_defines;
	Vector<VariantDefine> variant_defines;
	Vector<bool> variants_enabled;
	Vector<uint32_t> variant_to_group;
	HashMap<int, LocalVector<int>> group_to_variant_map;
	Vector<bool> group_enabled;

	Vector<RD::PipelineImmutableSampler> immutable_samplers;
	Vector<uint64_t> dynamic_buffers;

	using Version = FlatTuple<Mutex*, CharString, CharString, CharString, CharString, CharString, CharString, CharString, CharString, CharString, HashMap<String, CharString>, Vector<CharString>, Vector<bool>, Vector<Vector<uint8_t>>, Vector<RID>, bool, bool, bool, bool>;

	using CompileData = Pair<Version*, int>;

	// Vector will have the size of SHADER_STAGE_MAX and unused stages will have empty strings.
	void _compile_variant(uint32_t p_variant, CompileData p_data);

	void _initialize_version(Version* p_version);
	void _clear_version(Version* p_version, bool p_skip_compilation = false);
	void _compile_version_start(Version* p_version, int p_group);
	void _compile_version_end(Version* p_version, int p_group);
	void _compile_ensure_finished(Version* p_version);
	void _allocate_placeholders(Version* p_version, int p_group);

	RID_Owner<Version, true> version_owner;
	Mutex versions_mutex;
	HashMap<RID, Mutex*> version_mutexes;

	using StageTemplate = LocalVector<ShaderStageChunk>;

	RDC::PipelineType pipeline_type = RDC::PIPELINE_TYPE_RASTERIZATION;

	String name;

	CharString base_compute_defines;

	String base_sha256;
	LocalVector<String> group_sha256;

	static inline ShaderVersionPairSet shader_versions_embedded_set;
	static inline Mutex shader_versions_embedded_set_mutex;

	static String shader_cache_user_dir;
	static String shader_cache_res_dir;
	static bool shader_cache_cleanup_on_start;
	static bool shader_cache_save_compressed;
	static bool shader_cache_save_compressed_zstd;
	static bool shader_cache_save_debug;
	bool shader_cache_user_dir_valid = false;
	bool shader_cache_res_dir_valid = false;

	enum StageType
	{
		STAGE_TYPE_VERTEX,
		STAGE_TYPE_FRAGMENT,
		STAGE_TYPE_COMPUTE,
		STAGE_TYPE_RAYGEN,
		STAGE_TYPE_ANY_HIT,
		STAGE_TYPE_CLOSEST_HIT,
		STAGE_TYPE_MISS,
		STAGE_TYPE_INTERSECTION,
		STAGE_TYPE_MAX,
	};

	StageTemplate stage_templates[STAGE_TYPE_MAX];

	void _build_variant_code(StringBuilder& p_builder, uint32_t p_variant, const Version* p_version,
		const StageTemplate& p_template);
	Vector<String> _build_variant_stage_sources(uint32_t p_variant, CompileData p_data);

	void _add_stage(const char* p_code, StageType p_stage_type);

	String _version_get_sha1(Version* p_version) const;
	String _get_cache_file_relative_path(Version* p_version, int p_group, const String& p_api_name);
	String _get_cache_file_path(
		Version* p_version, int p_group, const String& p_api_name, bool p_user_dir);
	void _load_variant_from_cache(uint32_t p_variant, CompileData p_data);
	bool _load_from_cache(Version* p_version, int p_group);
	void _save_to_cache(Version* p_version, int p_group);
	void _initialize_cache();
	void _version_set(Version* p_version, const HashMap<String, String>& p_code,
		const Vector<String>& p_custom_defines);

public:
	ShaderRD();
	explicit ShaderRD(const StageData& p_data);
	void setup(const StageData& p_data);
	void setup(const char* p_vertex_code, const char* p_fragment_code, const char* p_compute_code,
		const char* p_name);
	void setup_raytracing(const char* p_raygen_code, const char* p_any_hit_code,
		const char* p_closest_hit_code, const char* p_miss_code, const char* p_intersection_code,
		const char* p_name);

	_FORCE_INLINE_ RID version_get_shader(RID p_version, int p_variant)
	{
		ERR_FAIL_INDEX_V(p_variant, variant_defines.size(), RID());
		ERR_FAIL_COND_V(!variants_enabled[p_variant], RID());

		Version* version = version_owner.get_or_null(p_version);
		ERR_FAIL_NULL_V(version, RID());

		MutexLock lock(*tuple_get<0>(*version));

		if (tuple_get<16>(*version)) {
			_initialize_version(version);
		}

		if (!tuple_get<15>(*version)) {
			return RID();
		}

		int group = variant_to_group[p_variant];
		if (!group_enabled[group]) {
			if (tuple_get<14>(*version)[p_variant].is_null()) {
				tuple_get<14>(*version).write[p_variant] = RD::shader_create_placeholder();
			}
			return tuple_get<14>(*version)[p_variant];
		}

		if (tuple_get<13>(*version)[p_variant].is_empty()) {
			const LocalVector<int>& group_variants = group_to_variant_map[group];
			for (uint32_t i = 0; i < group_variants.size(); i++) {
				if (group_variants[i] == p_variant) {
					_compile_variant(i, CompileData(version, group));
					break;
				}
			}
			if (tuple_get<14>(*version)[p_variant].is_null()) {
				tuple_get<15>(*version) = false;
				return RID();
			}
		}

		return tuple_get<14>(*version)[p_variant];
	}

	RID version_create(bool p_embedded = true);

	void version_set_code(RID p_version, const HashMap<String, String>& p_code,
		const String& p_uniforms, const String& p_vertex_globals, const String& p_fragment_globals,
		const Vector<String>& p_custom_defines);

	void version_set_compute_code(RID p_version, const HashMap<String, String>& p_code,
		const String& p_uniforms, const String& p_compute_globals,
		const Vector<String>& p_custom_defines);
	void version_set_raytracing_code(RID p_version, const HashMap<String, String>& p_code,
		const String& p_uniforms, const String& p_raygen_globals, const String& p_any_hit_globals,
		const String& p_closest_hit_globals, const String& p_miss_globals,
		const String& p_intersection_globals, const Vector<String>& p_custom_defines);

	bool version_is_valid(RID p_version);

	bool version_free(RID p_version);

	// Enable/disable variants for things that you know won't be used at engine initialization time
	// .
	void set_variant_enabled(int p_variant, bool p_enabled);
	bool is_variant_enabled(int p_variant) const;
	int64_t get_variant_count() const;
	int get_variant_to_group(int p_variant) const;

	// Enable/disable groups for things that might be enabled at run time.
	void enable_group(int p_group);
	bool is_group_enabled(int p_group) const;
	int64_t get_group_count() const;
	const LocalVector<int>& get_group_to_variants(int p_group) const;

	const String& get_name() const;

	const Vector<uint64_t>& get_dynamic_buffers() const;

	static void shaders_embedded_set_lock();
	static const ShaderVersionPairSet& shaders_embedded_set_get();
	static void shaders_embedded_set_unlock();

	static void set_shader_cache_user_dir(const String& p_dir);
	static const String& get_shader_cache_user_dir();
	static void set_shader_cache_res_dir(const String& p_dir);
	static const String& get_shader_cache_res_dir();
	static void set_shader_cache_save_compressed(bool p_enable);
	static void set_shader_cache_save_compressed_zstd(bool p_enable);
	static void set_shader_cache_save_debug(bool p_enable);

	static Vector<RDC::ShaderStageSPIRVData> compile_stages(
		const Vector<String>& p_stage_sources, const Vector<uint64_t>& p_dynamic_buffers);
	static PackedByteArray save_shader_cache_bytes(
		const LocalVector<int>& p_variants, const Vector<Vector<uint8_t>>& p_variant_data);

	Vector<String> version_build_variant_stage_sources(RID p_version, int p_variant);
	RenderingServerTypes::ShaderNativeSourceCode version_get_native_source_code(RID p_version);
	String version_get_cache_file_relative_path(
		RID p_version, int p_group, const String& p_api_name);

	static uint64_t encode_dynamic_buffer(uint32_t p_set_id, uint32_t p_binding)
	{
		return uint64_t(p_set_id) << 32ul | uint64_t(p_binding);
	}

	// Dynamic Buffers specifies Which buffers will be persistent/dynamic when used.
	// See DynamicBuffer::encode. We need this argument because SPIR-V does not distinguish between
	// a uniform buffer and a dynamic uniform buffer. At shader level they're the same thing, but
	// the PSO is created slightly differently and they're bound differently. On D3D12 the Root
	// Layout is also different.
	void initialize(const Vector<String>& p_variant_defines, const String& p_general_defines = "",
		const Vector<RD::PipelineImmutableSampler>& p_immutable_samplers =
			Vector<RD::PipelineImmutableSampler>(),
		const Vector<uint64_t>& p_dynamic_buffers = Vector<uint64_t>());
	void initialize(const Vector<VariantDefine>& p_variant_defines,
		const String& p_general_defines = "",
		const Vector<RD::PipelineImmutableSampler>& p_immutable_samplers =
			Vector<RD::PipelineImmutableSampler>(),
		const Vector<uint64_t>& p_dynamic_buffers = Vector<uint64_t>());

	~ShaderRD();
};



class RendererViewport final
{
public:
	struct Viewport
	{
		RID self;
		RID parent;

		bool use_xr = false;

		Size2i internal_size;
		Size2i size;
		uint32_t view_count = 1;
		RID camera;
		RID scenario;

		RSE::ViewportScaling3DMode scaling_3d_mode = RSE::VIEWPORT_SCALING_3D_MODE_BILINEAR;
		float scaling_3d_scale = 1.0f;
		float fsr_sharpness = 0.2f;
		float texture_mipmap_bias = 0.0f;
		RSE::ViewportAnisotropicFiltering anisotropic_filtering_level = RSE::VIEWPORT_ANISOTROPY_4X;
		bool fsr_enabled = false;
		uint32_t jitter_phase_count = 0;
		RSE::ViewportUpdateMode update_mode = RSE::VIEWPORT_UPDATE_WHEN_VISIBLE;
		RID render_target;
		RID render_target_texture;
		Ref<RenderSceneBuffers> render_buffers;

		RSE::ViewportMSAA msaa_2d = RSE::VIEWPORT_MSAA_DISABLED;
		RSE::ViewportMSAA msaa_3d = RSE::VIEWPORT_MSAA_DISABLED;
		RSE::ViewportScreenSpaceAA screen_space_aa = RSE::VIEWPORT_SCREEN_SPACE_AA_DISABLED;
		bool use_taa = false;
		bool use_debanding = false;
		bool force_motion_vectors = false;

		RendererSceneRender::CameraData prev_camera_data;
		uint64_t prev_camera_data_frame = 0;

		bool use_occlusion_culling = false;
		bool occlusion_buffer_dirty = true;

		DisplayServerEnums::WindowID viewport_to_screen = DisplayServerEnums::INVALID_WINDOW_ID;
		Rect2 viewport_to_screen_rect;
		bool viewport_render_direct_to_screen = false;

		bool disable_2d = false;
		RSE::ViewportEnvironmentMode disable_environment = RSE::VIEWPORT_ENVIRONMENT_INHERIT;
		bool disable_3d = false;
		bool measure_render_time = false;

		bool snap_2d_transforms_to_pixel = false;
		bool snap_2d_vertices_to_pixel = false;

		uint64_t time_cpu_begin = 0;
		uint64_t time_cpu_end = 0;

		uint64_t time_gpu_begin = 0;
		uint64_t time_gpu_end = 0;

		RID shadow_atlas;
		int shadow_atlas_size = 0;
		bool shadow_atlas_16_bits = true;

		bool sdf_active = false;

		float mesh_lod_threshold = 1.0f;

		uint64_t last_pass = 0;

		RSE::ViewportDebugDraw debug_draw = RSE::VIEWPORT_DEBUG_DRAW_DISABLED;
		RSE::ViewportClearMode clear_mode = RSE::VIEWPORT_CLEAR_ALWAYS;

		RSE::CanvasItemTextureFilter texture_filter = RSE::CANVAS_ITEM_TEXTURE_FILTER_LINEAR;
		RSE::CanvasItemTextureRepeat texture_repeat = RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED;

		bool transparent_bg = false;
		bool use_hdr_2d = false;
		float window_output_max_value = 1.0f;

		uint32_t canvas_cull_mask = 0xffffffff;

		struct CanvasKey
		{
			int64_t stacking = 0;
			RID canvas;

			bool operator<(const CanvasKey& p_canvas) const
			{
				if (stacking == p_canvas.stacking) {
					return canvas < p_canvas.canvas;
				}
				return stacking < p_canvas.stacking;
			}

			CanvasKey() = default;

			CanvasKey(const RID& p_canvas, int p_layer, int p_sublayer)
			{
				canvas = p_canvas;
				int64_t sign = p_layer < 0 ? -1 : 1;
				stacking = sign * (((int64_t)Math::abs(p_layer)) << 32) + p_sublayer;
			}

			int get_layer() const { return stacking >> 32; }
		};

		using CanvasData = Pair<Pair<void*, Transform2D>, Pair<int, int>>;

		Transform2D global_transform;
		HashMap<RID, CanvasData> canvas_map;
		RenderingServerTypes::RenderInfo render_info;

		Viewport() = default;
	};


private:
	HashMap<String, RID> timestamp_vp_map;
	uint64_t draw_viewports_pass = 0;

	mutable RID_Owner<Viewport, true> viewport_owner;

	Vector<Viewport*> active_viewports;
	Vector<Viewport*> sorted_active_viewports;
	bool sorted_active_viewports_dirty = false;

	int total_objects_drawn = 0;
	int total_vertices_drawn = 0;
	int total_draw_calls_used = 0;
	int num_viewports_with_motion_vectors = 0;
	int occlusion_rays_per_thread = 512;

	Vector<Viewport*> _sort_active_viewports();
	void _viewport_set_size(Viewport* p_viewport, int p_width, int p_height, uint32_t p_view_count);
	bool _viewport_requires_motion_vectors(Viewport* p_viewport);
	void _viewport_set_force_motion_vectors(Viewport* p_viewport, bool p_force_motion_vectors);
	void _configure_3d_render_buffers(Viewport* p_viewport);
	void _draw_3d(Viewport* p_viewport);
	void _draw_viewport(Viewport* p_viewport);
	DisplayServerEnums::WindowID _get_containing_window(Viewport* p_viewport);
	void _resize_occlusion_culling_buffer(const Size2i& p_size);

public:
	RendererViewport() = default;
	~RendererViewport() = default;

	// Prevent accidental copying; this coordinator owns unique resource tables
	RendererViewport(const RendererViewport&) = delete;
	RendererViewport& operator=(const RendererViewport&) = delete;

	RendererViewport(RendererViewport&&) noexcept = default;
	RendererViewport& operator=(RendererViewport&&) noexcept = default;

	RID viewport_allocate();
	void viewport_initialize(RID p_rid);

#ifndef XR_DISABLED
	void viewport_set_use_xr(RID p_viewport, bool p_use_xr);
#endif

	void viewport_set_size(RID p_viewport, int p_width, int p_height, int p_view_count = 1);
	void viewport_attach_to_screen(RID p_viewport, const Rect2& p_rect = Rect2(),
		DisplayServerEnums::WindowID p_screen = DisplayServerEnums::MAIN_WINDOW_ID);
	void viewport_set_render_direct_to_screen(RID p_viewport, bool p_enable);

	void viewport_set_active(RID p_viewport, bool p_active);
	void viewport_set_parent_viewport(RID p_viewport, RID p_parent_viewport);

	void viewport_set_scaling_3d_mode(RID p_viewport, RSE::ViewportScaling3DMode p_mode);
	void viewport_set_scaling_3d_scale(RID p_viewport, float p_scaling_3d_scale);
	void viewport_set_fsr_sharpness(RID p_viewport, float p_sharpness);
	void viewport_set_texture_mipmap_bias(RID p_viewport, float p_mipmap_bias);
	void viewport_set_anisotropic_filtering_level(
		RID p_viewport, RSE::ViewportAnisotropicFiltering p_anisotropic_filtering_level);

	void viewport_set_update_mode(RID p_viewport, RSE::ViewportUpdateMode p_mode);
	RSE::ViewportUpdateMode viewport_get_update_mode(RID p_viewport) const;
	void viewport_set_vflip(RID p_viewport, bool p_enable);

	void viewport_set_clear_mode(RID p_viewport, RSE::ViewportClearMode p_clear_mode);

	RID viewport_get_render_target(RID p_viewport) const;
	RID viewport_get_texture(RID p_viewport) const;
	RID viewport_get_occluder_debug_texture(RID p_viewport) const;

	void viewport_set_prev_camera_data(
		RID p_viewport, const RendererSceneRender::CameraData* p_camera_data);
	const RendererSceneRender::CameraData* viewport_get_prev_camera_data(RID p_viewport);

	void viewport_set_disable_2d(RID p_viewport, bool p_disable);
	void viewport_set_environment_mode(RID p_viewport, RSE::ViewportEnvironmentMode p_mode);
	void viewport_set_disable_3d(RID p_viewport, bool p_disable);

	bool viewport_is_environment_disabled(Viewport* viewport);

	void viewport_attach_camera(RID p_viewport, RID p_camera);
	void viewport_set_scenario(RID p_viewport, RID p_scenario);
	void viewport_attach_canvas(RID p_viewport, RID p_canvas);
	void viewport_remove_canvas(RID p_viewport, RID p_canvas);
	void viewport_set_canvas_transform(RID p_viewport, RID p_canvas, const Transform2D& p_offset);
	void viewport_set_transparent_background(RID p_viewport, bool p_enabled);
	void viewport_set_use_hdr_2d(RID p_viewport, bool p_use_hdr_2d);

	bool viewport_is_using_hdr_2d(RID p_viewport) const;

	void viewport_set_global_canvas_transform(RID p_viewport, const Transform2D& p_transform);
	void viewport_set_canvas_stacking(RID p_viewport, RID p_canvas, int p_layer, int p_sublayer);

	void viewport_set_canvas_cull_mask(RID p_viewport, uint32_t p_canvas_cull_mask);

	void viewport_set_positional_shadow_atlas_size(
		RID p_viewport, int p_size, bool p_16_bits = true);
	void viewport_set_positional_shadow_atlas_quadrant_subdivision(
		RID p_viewport, int p_quadrant, int p_subdiv);

	void viewport_set_msaa_2d(RID p_viewport, RSE::ViewportMSAA p_msaa);
	void viewport_set_msaa_3d(RID p_viewport, RSE::ViewportMSAA p_msaa);
	void viewport_set_screen_space_aa(RID p_viewport, RSE::ViewportScreenSpaceAA p_mode);
	void viewport_set_use_taa(RID p_viewport, bool p_use_taa);
	void viewport_set_use_debanding(RID p_viewport, bool p_use_debanding);
	void viewport_set_force_motion_vectors(RID p_viewport, bool p_force_motion_vectors);
	void viewport_set_use_occlusion_culling(RID p_viewport, bool p_use_occlusion_culling);
	void viewport_set_occlusion_rays_per_thread(int p_rays_per_thread);
	void viewport_set_occlusion_culling_build_quality(
		RSE::ViewportOcclusionCullingBuildQuality p_quality);
	void viewport_set_mesh_lod_threshold(RID p_viewport, float p_pixels);

	int viewport_get_render_info(
		RID p_viewport, RSE::ViewportRenderInfoType p_type, RSE::ViewportRenderInfo p_info);
	void viewport_set_debug_draw(RID p_viewport, RSE::ViewportDebugDraw p_draw);

	void viewport_set_measure_render_time(RID p_viewport, bool p_enable);
	float viewport_get_measured_render_time_cpu(RID p_viewport) const;
	float viewport_get_measured_render_time_gpu(RID p_viewport) const;

	void viewport_set_snap_2d_transforms_to_pixel(RID p_viewport, bool p_enabled);

	void viewport_set_snap_2d_vertices_to_pixel(RID p_viewport, bool p_enabled);

	void viewport_set_default_canvas_item_texture_filter(
		RID p_viewport, RSE::CanvasItemTextureFilter p_filter);
	void viewport_set_default_canvas_item_texture_repeat(
		RID p_viewport, RSE::CanvasItemTextureRepeat p_repeat);

	void viewport_set_sdf_oversize_and_scale(
		RID p_viewport, RSE::ViewportSDFOversize p_over_size, RSE::ViewportSDFScale p_scale);

	RID viewport_find_from_screen_attachment(
		DisplayServerEnums::WindowID p_id = DisplayServerEnums::MAIN_WINDOW_ID) const;

	void viewport_set_vrs_mode(RID p_viewport, RSE::ViewportVRSMode p_mode);
	void viewport_set_vrs_update_mode(RID p_viewport, RSE::ViewportVRSUpdateMode p_mode);
	void viewport_set_vrs_texture(RID p_viewport, RID p_texture);

	void handle_timestamp(String p_timestamp, uint64_t p_cpu_time, uint64_t p_gpu_time);

	void draw_viewports(bool p_swap_buffers);

	bool free(RID p_rid);

	int get_total_objects_drawn() const;
	int get_total_primitives_drawn() const;
	int get_total_draw_calls_used() const;
	int get_num_viewports_with_motion_vectors() const;

	void call_set_vsync_mode(
		DisplayServerEnums::VSyncMode p_mode, DisplayServerEnums::WindowID p_window);
};
#endif // !VOLTAIRE_GAME_MODULE

#ifndef VOLTAIRE_GAME_MODULE




#include <cfloat> // FLT_MIN, FLT_MAX

namespace RendererSceneOcclusionCull
{
	class HZBuffer
	{
	public:
		static const int TILE_SIZE = 4;
		static const int TILE_RAYS = TILE_SIZE * TILE_SIZE;
		using CameraRayThreadData = FlatTuple<int, float, float, Vector3, Vector3, Vector3, Vector3, Vector3, bool, Size2i>;

	protected:
		LocalVector<float> data;
		LocalVector<Size2i> sizes;
		LocalVector<float *> mips;

		RID debug_texture;
		Ref<Image> debug_image;
		PackedByteArray debug_data;
		float debug_tex_range = 0.0f;

		uint64_t occlusion_frame = 0;
		Size2i occlusion_buffer_size;

		Size2i tile_grid_size;

		void _clear_mips();
		void _resize_mips(const Size2i &p_size);
		void _camera_rays_threaded(uint32_t p_thread, const CameraRayThreadData *p_data);
		void _generate_camera_rays(const CameraRayThreadData *p_data, int p_from, int p_to);

		_FORCE_INLINE_ bool _is_occluded(const real_t p_bounds[6], const Vector3 &p_cam_position, const Transform3D &p_cam_inv_transform, const Projection &p_cam_projection, real_t p_near, bool p_is_orthogonal) const {
			if (is_empty()) {
				return false;
			}

			Vector3 closest_point = p_cam_position.clamp(Vector3(p_bounds[0], p_bounds[1], p_bounds[2]), Vector3(p_bounds[3], p_bounds[4], p_bounds[5]));

			if (closest_point == p_cam_position) {
				return false;
			}

			Vector3 closest_point_view = p_cam_inv_transform.xform(closest_point);
			if (closest_point_view.z > -p_near) {
				return false;
			}

			// Force distance calculation to use double precision to avoid floating-point overflow for distant objects.
			closest_point = closest_point - p_cam_position;
			float min_depth = Math::sqrt((double)closest_point.x * (double)closest_point.x + (double)closest_point.y * (double)closest_point.y + (double)closest_point.z * (double)closest_point.z);

			Vector2 rect_min = Vector2(FLT_MAX, FLT_MAX);
			Vector2 rect_max = Vector2(FLT_MIN, FLT_MIN);

			for (int j = 0; j < 8; j++) {
				// Bitmask to cycle through the corners of the AABB.
				Vector3 corner = Vector3(
						j & 4 ? p_bounds[0] : p_bounds[3],
						j & 2 ? p_bounds[1] : p_bounds[4],
						j & 1 ? p_bounds[2] : p_bounds[5]);
				Vector3 view = p_cam_inv_transform.xform(corner);

				// When using an orthogonal camera, the closest point of an AABB to the camera is guaranteed to be a corner.
				if (p_is_orthogonal) {
					min_depth = MIN(min_depth, -view.z);
				}

				Vector3 projected = p_cam_projection.xform(view);

				if (-view.z < 0.0) {
					rect_min = Vector2(0.0f, 0.0f);
					rect_max = Vector2(1.0f, 1.0f);
					break;
				}

				Vector2 normalized = Vector2(projected.x * 0.5f + 0.5f, projected.y * 0.5f + 0.5f);
				rect_min = rect_min.min(normalized);
				rect_max = rect_max.max(normalized);
			}

			rect_max = rect_max.minf(1);
			rect_min = rect_min.maxf(0);

			int mip_count = mips.size();

			Vector2 screen_diagonal = (rect_max - rect_min) * sizes[0];
			float size = MAX(screen_diagonal.x, screen_diagonal.y);
			float l = Math::ceil(Math::log2(size));
			int lod = CLAMP(l, 0, mip_count - 1);

			const int max_samples = 512;
			int sample_count = 0;
			bool visible = true;

			for (; lod >= 0; lod--) {
				int w = sizes[lod].x;
				int h = sizes[lod].y;

				int minx = CLAMP(rect_min.x * w - 1, 0, w - 1);
				int maxx = CLAMP(rect_max.x * w + 1, 0, w - 1);

				int miny = CLAMP(rect_min.y * h - 1, 0, h - 1);
				int maxy = CLAMP(rect_max.y * h + 1, 0, h - 1);

				sample_count += (maxx - minx + 1) * (maxy - miny + 1);

				if (sample_count > max_samples) {
					return false;
				}

				visible = false;
				for (int y = miny; y <= maxy; y++) {
					for (int x = minx; x <= maxx; x++) {
						float depth = mips[lod][y * w + x];
						if (depth > min_depth) {
							visible = true;
							break;
						}
					}
					if (visible) {
						break;
					}
				}

				if (!visible) {
					return true;
				}
			}

			return !visible;
		}

	public:
		static bool occlusion_jitter_enabled;

		unsigned int camera_rays_tile_count = 0;
		uint8_t *camera_rays_unaligned_buffer = nullptr;
		void *camera_rays = nullptr;
		LocalVector<uint32_t> camera_ray_masks;
		RID scenario_rid;

		_FORCE_INLINE_ bool is_empty() const {
			return sizes.is_empty();
		}

		void clear();
		void resize(const Size2i &p_size);
		void sort_rays(const Vector3 &p_camera_dir, bool p_orthogonal);
		void update_camera_rays(const Transform3D &p_cam_transform, const Vector3 &p_near_bottom_left, const Vector2 &p_near_extents, real_t p_z_far, bool p_cam_orthogonal);

		void update_mips();

		// Thin wrapper around _is_occluded(),
		// allowing occlusion timers to delay the disappearance
		// of objects to prevent flickering when using jittering.
		_FORCE_INLINE_ bool is_occluded(const real_t p_bounds[6], const Vector3 &p_cam_position, const Transform3D &p_cam_inv_transform, const Projection &p_cam_projection, real_t p_near, bool p_is_orthogonal, uint64_t &r_occlusion_timeout) const {
			bool occluded = _is_occluded(p_bounds, p_cam_position, p_cam_inv_transform, p_cam_projection, p_near, p_is_orthogonal);

			// Special case, temporal jitter disabled,
			// so we don't use occlusion timers.
			if (!occlusion_jitter_enabled) {
				return occluded;
			}

			if (!occluded) {
//#define DEBUG_RASTER_OCCLUSION_JITTER
#ifdef DEBUG_RASTER_OCCLUSION_JITTER
				r_occlusion_timeout = occlusion_frame + 1;
#else
				r_occlusion_timeout = occlusion_frame + 9;
#endif
			} else if (r_occlusion_timeout) {
				// Regular timeout, allow occlusion culling
				// to proceed as normal after the delay.
				if (occlusion_frame >= r_occlusion_timeout) {
					r_occlusion_timeout = 0;
				}
			}

			return occluded && !r_occlusion_timeout;
		}

		RID get_debug_texture();
		const Size2i &get_occlusion_buffer_size() const { return occlusion_buffer_size; }

		~HZBuffer();
	};
	inline void _print_warning()
	{
		WARN_PRINT_ONCE("Occlusion culling is disabled at build-time.");
	}

	inline bool _default_is_occluder(RID p_rid) { return false; }
	inline RID _default_occluder_allocate() { return RID(); }
	inline void _default_occluder_initialize(RID p_occluder) {}
	inline void _default_free_occluder(RID p_occluder) { _print_warning(); }
	inline void _default_occluder_set_mesh(
		RID p_occluder, const PackedVector3Array& p_vertices, const PackedInt32Array& p_indices)
	{
		_print_warning();
	}

	inline void _default_add_scenario(RID p_scenario) {}
	inline void _default_remove_scenario(RID p_scenario) {}
	inline void _default_scenario_set_instance(RID p_scenario, RID p_instance, RID p_occluder,
		const Transform3D& p_xform, bool p_enabled)
	{
		_print_warning();
	}
	inline void _default_scenario_remove_instance(RID p_scenario, RID p_instance)
	{
		_print_warning();
	}

	inline void _default_add_buffer(RID p_buffer) { _print_warning(); }
	inline void _default_remove_buffer(RID p_buffer) { _print_warning(); }
	inline HZBuffer* _default_buffer_get_ptr(RID p_buffer) { return nullptr; }
	inline void _default_buffer_set_scenario(RID p_buffer, RID p_scenario) { _print_warning(); }
	inline void _default_buffer_set_size(RID p_buffer, const Vector2i& p_size) { _print_warning(); }
	inline void _default_buffer_update(RID p_buffer, const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, bool p_cam_orthogonal)
	{
	}

	inline RID _default_buffer_get_debug_texture(RID p_buffer)
	{
		_print_warning();
		return RID();
	}

	inline void _default_set_build_quality(RSE::ViewportOcclusionCullingBuildQuality p_quality) {}
	inline bool (*is_occluder)(RID p_rid) = &_default_is_occluder;
	inline RID (*occluder_allocate)() = &_default_occluder_allocate;
	inline void (*occluder_initialize)(RID p_occluder) = &_default_occluder_initialize;
	inline void (*free_occluder)(RID p_occluder) = &_default_free_occluder;
	inline void (*occluder_set_mesh)(RID p_occluder, const PackedVector3Array& p_vertices,
		const PackedInt32Array& p_indices) = &_default_occluder_set_mesh;

	inline void (*add_scenario)(RID p_scenario) = &_default_add_scenario;
	inline void (*remove_scenario)(RID p_scenario) = &_default_remove_scenario;
	inline void (*scenario_set_instance)(RID p_scenario, RID p_instance, RID p_occluder,
		const Transform3D& p_xform, bool p_enabled) = &_default_scenario_set_instance;
	inline void (*scenario_remove_instance)(
		RID p_scenario, RID p_instance) = &_default_scenario_remove_instance;

	inline void (*add_buffer)(RID p_buffer) = &_default_add_buffer;
	inline void (*remove_buffer)(RID p_buffer) = &_default_remove_buffer;
	inline HZBuffer* (*buffer_get_ptr)(RID p_buffer) = &_default_buffer_get_ptr;
	inline void (*buffer_set_scenario)(
		RID p_buffer, RID p_scenario) = &_default_buffer_set_scenario;
	inline void (*buffer_set_size)(
		RID p_buffer, const Vector2i& p_size) = &_default_buffer_set_size;
	inline void (*buffer_update)(RID p_buffer, const Transform3D& p_cam_transform,
		const Projection& p_cam_projection, bool p_cam_orthogonal) = &_default_buffer_update;

	inline RID (*buffer_get_debug_texture)(RID p_buffer) = &_default_buffer_get_debug_texture;

	inline void (*set_build_quality)(
		RSE::ViewportOcclusionCullingBuildQuality p_quality) = &_default_set_build_quality;

	inline void reset()
	{
		is_occluder = &_default_is_occluder;
		occluder_allocate = &_default_occluder_allocate;
		occluder_initialize = &_default_occluder_initialize;
		free_occluder = &_default_free_occluder;
		occluder_set_mesh = &_default_occluder_set_mesh;

		add_scenario = &_default_add_scenario;
		remove_scenario = &_default_remove_scenario;
		scenario_set_instance = &_default_scenario_set_instance;
		scenario_remove_instance = &_default_scenario_remove_instance;

		add_buffer = &_default_add_buffer;
		remove_buffer = &_default_remove_buffer;
		buffer_get_ptr = &_default_buffer_get_ptr;
		buffer_set_scenario = &_default_buffer_set_scenario;
		buffer_set_size = &_default_buffer_set_size;
		buffer_update = &_default_buffer_update;

		buffer_get_debug_texture = &_default_buffer_get_debug_texture;

		set_build_quality = &_default_set_build_quality;
	}
} // namespace RendererSceneOcclusionCull
#endif // !VOLTAIRE_GAME_MODULE

#ifndef VOLTAIRE_GAME_MODULE

class InstanceUniforms final
{
public:
	void free(RID p_self);

	void materials_start();

	inline int32_t location() const { return _location; }

	inline bool is_allocated() const { return _location != -1; }

private:
	using Item = Pair<int32_t, int32_t>;

	int32_t _location = -1;
	HashMap<String, Item> _parameters;


	void _invalidate_items();
};


class RendererCanvasCull
{
	static void _dependency_changed(
		Dependency::DependencyChangedNotification p_notification, DependencyTracker* p_tracker);
	static void _dependency_deleted(const RID& p_dependency, DependencyTracker* p_tracker);

public:
	struct Item : public RCR::Item
	{
		RID parent; // canvas it belongs to
		RID self;
		List<Item*>::Element* E;
		int z_index;
		bool z_relative;
		bool sort_y;
		Color modulate;
		Color self_modulate;
		bool use_parent_material;
		int index;
		bool children_order_dirty;
		int ysort_children_count;
		Color ysort_modulate;
		Transform2D ysort_xform; // Relative to y-sorted subtree's root item (identity for such
								 // root). Its `origin.y` is used for sorting.
		int ysort_index;
		int ysort_parent_abs_z_index; // Absolute Z index of parent. Only populated and used when
									  // y-sorting.
		uint32_t visibility_layer = 0xffffffff;

		Vector<Item*> child_items;

		struct VisibilityNotifierData
		{
			Rect2 area;
			bool just_visible = false;
			uint64_t visible_in_frame = 0;
			SelfList<VisibilityNotifierData> visible_element;

			VisibilityNotifierData() : visible_element(this) {}
		};

		VisibilityNotifierData* visibility_notifier = nullptr;

		DependencyTracker dependency_tracker;
		InstanceUniforms instance_uniforms;
		SelfList<Item> update_item;

		bool update_dependencies = false;

		Item() : update_item(this)
		{
			children_order_dirty = true;
			E = nullptr;
			z_index = 0;
			modulate = Color(1, 1, 1, 1);
			self_modulate = Color(1, 1, 1, 1);
			sort_y = false;
			use_parent_material = false;
			z_relative = true;
			index = 0;
			ysort_children_count = -1;
			ysort_xform = Transform2D();
			ysort_index = 0;
			ysort_parent_abs_z_index = 0;

			dependency_tracker.userdata = this;
			dependency_tracker.changed_callback = &RendererCanvasCull::_dependency_changed;
			dependency_tracker.deleted_callback = &RendererCanvasCull::_dependency_deleted;
		}
	};

	void _item_queue_update(Item* p_item, bool p_update_dependencies);
	SelfList<Item>::List _item_update_list;


	using LightOccluderPolygon = FlatTuple<bool, Rect2, RSE::CanvasOccluderPolygonCullMode, RID, HashSet<RendererCanvasRender::LightOccluderInstance*>>;

	RID_Owner<LightOccluderPolygon, true> canvas_light_occluder_polygon_owner;

	RID_Owner<RendererCanvasRender::LightOccluderInstance, true> canvas_light_occluder_owner;

	struct Canvas
	{
		HashSet<RID> viewports;

		HashSet<RendererCanvasRender::Light*> lights;
		HashSet<RendererCanvasRender::Light*> directional_lights;

		HashSet<RendererCanvasRender::LightOccluderInstance*> occluders;

		bool children_order_dirty;
		Vector<Item*> child_items;
		Color modulate;
		RID parent;
		float parent_scale;

		int find_item(Item* p_item)
		{
			for (int i = 0; i < child_items.size(); i++) {
				if (child_items[i] == p_item) {
					return i;
				}
			}
			return -1;
		}

		void erase_item(Item* p_item)
		{
			int idx = find_item(p_item);
			if (idx >= 0) {
				child_items.remove_at(idx);
			}
		}

		Canvas()
		{
			modulate = Color(1, 1, 1, 1);
			children_order_dirty = true;
			parent_scale = 1.0;
		}
	};

	mutable RID_Owner<Canvas, true> canvas_owner;
	RID_Owner<Item, true> canvas_item_owner{65536, 4194304};
	RID_Owner<RendererCanvasRender::Light, true> canvas_light_owner;

	bool disable_scale;
	bool sdf_used = false;
	bool snapping_2d_transforms_to_pixel = false;

	bool debug_redraw = false;
	double debug_redraw_time = 0;
	Color debug_redraw_color;

	PagedAllocator<Item::VisibilityNotifierData> visibility_notifier_allocator;
	SelfList<Item::VisibilityNotifierData>::List visibility_notifier_list;

	_FORCE_INLINE_ void _attach_canvas_item_for_draw(Item* ci, Item* p_canvas_clip,
		RCR::Item** r_z_list, RCR::Item** r_z_last_list,
		const Transform2D& p_transform, const Rect2& p_clip_rect, Rect2 p_global_rect,
		const Color& modulate, int p_z, RendererCanvasCull::Item* p_material_owner,
		bool p_use_canvas_group, RCR::Item* r_canvas_group_from);

private:
	void _render_canvas_item_tree(RID p_to_render_target, Item** p_child_items,
		int p_child_item_count, const Transform2D& p_transform, const Rect2& p_clip_rect,
		const Color& p_modulate, RendererCanvasRender::Light* p_lights,
		RendererCanvasRender::Light* p_directional_lights,
		RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_vertices_to_pixel,
		uint32_t p_canvas_cull_mask, RenderingServerTypes::RenderInfo* r_render_info = nullptr);
	void _cull_canvas_item(Item* p_canvas_item, const Transform2D& p_parent_xform,
		const Rect2& p_clip_rect, const Color& p_modulate, int p_z,
		RCR::Item** r_z_list, RCR::Item** r_z_last_list,
		Item* p_canvas_clip, Item* p_material_owner, bool p_is_already_y_sorted,
		uint32_t p_canvas_cull_mask, const Point2& p_repeat_size, int p_repeat_times,
		RCR::Item* p_repeat_source_item);

	void _collect_ysort_children(RendererCanvasCull::Item* p_canvas_item,
		RendererCanvasCull::Item* p_material_owner, const Color& p_modulate,
		RendererCanvasCull::Item** r_items, int& r_index, int& r_ysort_children_count, int p_z,
		uint32_t p_canvas_cull_mask);
	int _count_ysort_children(RendererCanvasCull::Item* p_canvas_item);
	void _mark_ysort_dirty(RendererCanvasCull::Item* ysort_owner);

	static constexpr int z_range = RSE::CANVAS_ITEM_Z_MAX - RSE::CANVAS_ITEM_Z_MIN + 1;

	RCR::Item** z_list = nullptr;
	RCR::Item** z_last_list = nullptr;

	Transform2D _current_camera_transform;

public:
	void render_canvas(RID p_render_target, Canvas* p_canvas, const Transform2D& p_transform,
		RendererCanvasRender::Light* p_lights, RendererCanvasRender::Light* p_directional_lights,
		const Rect2& p_clip_rect, RSE::CanvasItemTextureFilter p_default_filter,
		RSE::CanvasItemTextureRepeat p_default_repeat, bool p_snap_2d_transforms_to_pixel,
		bool p_snap_2d_vertices_to_pixel, uint32_t p_canvas_cull_mask,
		RenderingServerTypes::RenderInfo* r_render_info = nullptr);

	bool was_sdf_used();

	RID canvas_allocate();
	void canvas_initialize(RID p_rid);

	void canvas_set_item_mirroring(RID p_canvas, RID p_item, const Point2& p_mirroring);
	void canvas_set_item_repeat(RID p_item, const Point2& p_repeat_size, int p_repeat_times);
	void canvas_set_modulate(RID p_canvas, const Color& p_color);
	void canvas_set_parent(RID p_canvas, RID p_parent, float p_scale);
	void canvas_set_disable_scale(bool p_disable);

	RID canvas_item_allocate();
	void canvas_item_initialize(RID p_rid);

	void canvas_item_set_parent(RID p_item, RID p_parent);

	void canvas_item_set_visible(RID p_item, bool p_visible);
	void canvas_item_set_light_mask(RID p_item, int p_mask);

	void canvas_item_set_visibility_layer(RID p_item, uint32_t p_layer);
	uint32_t canvas_item_get_visibility_layer(RID p_item);

	void canvas_item_set_transform(RID p_item, const Transform2D& p_transform);
	void canvas_item_set_clip(RID p_item, bool p_clip);
	void canvas_item_set_distance_field_mode(RID p_item, bool p_enable);
	void canvas_item_set_custom_rect(RID p_item, bool p_custom_rect, const Rect2& p_rect = Rect2());
	void canvas_item_set_modulate(RID p_item, const Color& p_color);
	void canvas_item_set_self_modulate(RID p_item, const Color& p_color);

	void canvas_item_set_draw_behind_parent(RID p_item, bool p_enable);
	void canvas_item_set_use_identity_transform(RID p_item, bool p_enable);

	void canvas_item_set_update_when_visible(RID p_item, bool p_update);

	float canvas_item_get_compensated_antialiasing_width(float p_width) const;

	void canvas_item_add_line(RID p_item, const Point2& p_from, const Point2& p_to,
		const Color& p_color, float p_width = -1.0, bool p_antialiased = false);
	void canvas_item_add_polyline(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, float p_width = -1.0, bool p_antialiased = false);
	void canvas_item_add_multiline(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, float p_width = -1.0, bool p_antialiased = false);
	void canvas_item_add_rect(
		RID p_item, const Rect2& p_rect, const Color& p_color, bool p_antialiased);
	void canvas_item_add_ellipse(RID p_item, const Point2& p_pos, float p_major, float p_minor,
		const Color& p_color, bool p_antialiased = false);
	void canvas_item_add_circle(
		RID p_item, const Point2& p_pos, float p_radius, const Color& p_color, bool p_antialiased);
	void canvas_item_add_texture_rect(RID p_item, const Rect2& p_rect, RID p_texture,
		bool p_tile = false, const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false);
	void canvas_item_add_texture_rect_region(RID p_item, const Rect2& p_rect, RID p_texture,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1), bool p_transpose = false,
		bool p_clip_uv = false);
	void canvas_item_add_msdf_texture_rect_region(RID p_item, const Rect2& p_rect, RID p_texture,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1), int p_outline_size = 0,
		float p_px_range = 1.0, float p_scale = 1.0);
	void canvas_item_add_lcd_texture_rect_region(RID p_item, const Rect2& p_rect, RID p_texture,
		const Rect2& p_src_rect, const Color& p_modulate = Color(1, 1, 1));
	void canvas_item_add_nine_patch(RID p_item, const Rect2& p_rect, const Rect2& p_source,
		RID p_texture, const Vector2& p_topleft, const Vector2& p_bottomright,
		RSE::NinePatchAxisMode p_x_axis_mode = RSE::NINE_PATCH_STRETCH,
		RSE::NinePatchAxisMode p_y_axis_mode = RSE::NINE_PATCH_STRETCH, bool p_draw_center = true,
		const Color& p_modulate = Color(1, 1, 1));
	void canvas_item_add_primitive(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, const Vector<Point2>& p_uvs, RID p_texture);
	void canvas_item_add_polygon(RID p_item, const Vector<Point2>& p_points,
		const Vector<Color>& p_colors, const Vector<Point2>& p_uvs = Vector<Point2>(),
		RID p_texture = RID());
	void canvas_item_add_triangle_array(RID p_item, const Vector<int>& p_indices,
		const Vector<Point2>& p_points, const Vector<Color>& p_colors,
		const Vector<Point2>& p_uvs = Vector<Point2>(), const Vector<int>& p_bones = Vector<int>(),
		const Vector<float>& p_weights = Vector<float>(), RID p_texture = RID(), int p_count = -1);
	void canvas_item_add_mesh(RID p_item, const RID& p_mesh,
		const Transform2D& p_transform = Transform2D(), const Color& p_modulate = Color(1, 1, 1),
		RID p_texture = RID());
	void canvas_item_add_multimesh(RID p_item, RID p_mesh, RID p_texture = RID());
	void canvas_item_add_particles(RID p_item, RID p_particles, RID p_texture);
	void canvas_item_add_set_transform(RID p_item, const Transform2D& p_transform);
	void canvas_item_add_clip_ignore(RID p_item, bool p_ignore);
	void canvas_item_add_animation_slice(RID p_item, double p_animation_length,
		double p_slice_begin, double p_slice_end, double p_offset);

	void canvas_item_set_sort_children_by_y(RID p_item, bool p_enable);
	void canvas_item_set_z_index(RID p_item, int p_z);
	void canvas_item_set_z_as_relative_to_parent(RID p_item, bool p_enable);
	void canvas_item_set_copy_to_backbuffer(RID p_item, bool p_enable, const Rect2& p_rect);
	void canvas_item_attach_skeleton(RID p_item, RID p_skeleton);

	void canvas_item_clear(RID p_item);
	void canvas_item_set_draw_index(RID p_item, int p_index);

	void canvas_item_set_material(RID p_item, RID p_material);

	void canvas_item_set_use_parent_material(RID p_item, bool p_enable);

	void canvas_item_set_canvas_group_mode(RID p_item, RSE::CanvasGroupMode p_mode,
		float p_clear_margin = 5.0, bool p_fit_empty = false, float p_fit_margin = 0.0,
		bool p_blur_mipmaps = false);

	void canvas_item_set_debug_redraw(bool p_enabled);
	bool canvas_item_get_debug_redraw() const;

	void canvas_item_set_interpolated(RID p_item, bool p_interpolated);
	void canvas_item_reset_physics_interpolation(RID p_item);
	void canvas_item_transform_physics_interpolation(RID p_item, const Transform2D& p_transform);

	RID canvas_light_allocate();
	void canvas_light_initialize(RID p_rid);

	void update();

	void canvas_light_set_mode(RID p_light, RSE::CanvasLightMode p_mode);
	void canvas_light_attach_to_canvas(RID p_light, RID p_canvas);
	void canvas_light_set_enabled(RID p_light, bool p_enabled);
	void canvas_light_set_texture_scale(RID p_light, float p_scale);
	void canvas_light_set_transform(RID p_light, const Transform2D& p_transform);
	void canvas_light_set_texture(RID p_light, RID p_texture);
	void canvas_light_set_texture_offset(RID p_light, const Vector2& p_offset);
	void canvas_light_set_color(RID p_light, const Color& p_color);
	void canvas_light_set_height(RID p_light, float p_height);
	void canvas_light_set_energy(RID p_light, float p_energy);
	void canvas_light_set_z_range(RID p_light, int p_min_z, int p_max_z);
	void canvas_light_set_layer_range(RID p_light, int p_min_layer, int p_max_layer);
	void canvas_light_set_item_cull_mask(RID p_light, int p_mask);
	void canvas_light_set_item_shadow_cull_mask(RID p_light, int p_mask);
	void canvas_light_set_directional_distance(RID p_light, float p_distance);

	void canvas_light_set_blend_mode(RID p_light, RSE::CanvasLightBlendMode p_mode);

	void canvas_light_set_shadow_enabled(RID p_light, bool p_enabled);
	void canvas_light_set_shadow_filter(RID p_light, RSE::CanvasLightShadowFilter p_filter);
	void canvas_light_set_shadow_color(RID p_light, const Color& p_color);
	void canvas_light_set_shadow_smooth(RID p_light, float p_smooth);

	void canvas_light_set_interpolated(RID p_light, bool p_interpolated);
	void canvas_light_reset_physics_interpolation(RID p_light);
	void canvas_light_transform_physics_interpolation(RID p_light, const Transform2D& p_transform);

	RID canvas_light_occluder_allocate();
	void canvas_light_occluder_initialize(RID p_rid);

	void canvas_light_occluder_attach_to_canvas(RID p_occluder, RID p_canvas);
	void canvas_light_occluder_set_enabled(RID p_occluder, bool p_enabled);
	void canvas_light_occluder_set_polygon(RID p_occluder, RID p_polygon);
	void canvas_light_occluder_set_as_sdf_collision(RID p_occluder, bool p_enable);
	void canvas_light_occluder_set_transform(RID p_occluder, const Transform2D& p_xform);
	void canvas_light_occluder_set_light_mask(RID p_occluder, int p_mask);

	void canvas_light_occluder_set_interpolated(RID p_occluder, bool p_interpolated);
	void canvas_light_occluder_reset_physics_interpolation(RID p_occluder);
	void canvas_light_occluder_transform_physics_interpolation(
		RID p_occluder, const Transform2D& p_transform);

	RID canvas_occluder_polygon_allocate();
	void canvas_occluder_polygon_initialize(RID p_rid);

	void canvas_occluder_polygon_set_shape(
		RID p_occluder_polygon, const Vector<Vector2>& p_shape, bool p_closed);

	void canvas_occluder_polygon_set_cull_mode(
		RID p_occluder_polygon, RSE::CanvasOccluderPolygonCullMode p_mode);

	void canvas_set_shadow_texture_size(int p_size);

	RID canvas_texture_allocate();
	void canvas_texture_initialize(RID p_rid);

	void canvas_texture_set_channel(
		RID p_canvas_texture, RSE::CanvasTextureChannel p_channel, RID p_texture);
	void canvas_texture_set_shading_parameters(
		RID p_canvas_texture, const Color& p_base_color, float p_shininess);

	void canvas_texture_set_texture_filter(RID p_item, RSE::CanvasItemTextureFilter p_filter);
	void canvas_texture_set_texture_repeat(RID p_item, RSE::CanvasItemTextureRepeat p_repeat);

	void canvas_item_set_default_texture_filter(RID p_item, RSE::CanvasItemTextureFilter p_filter);
	void canvas_item_set_default_texture_repeat(RID p_item, RSE::CanvasItemTextureRepeat p_repeat);

	void update_visibility_notifiers();

	void _update_dirty_item(Item* p_item);

	Rect2 _debug_canvas_item_get_rect(RID p_item);

	void finalize();

	/* INTERPOLATION */

	void tick();
	void update_interpolation_tick(bool p_process = true);

	void set_physics_interpolation_enabled(bool p_enabled)
	{
		interpolation_enabled = p_enabled;
	}

	void notify_free_canvas_item(RID p_rid, RendererCanvasCull::Item& r_canvas_item);
	void notify_free_canvas_light(RID p_rid, RendererCanvasRender::Light& r_canvas_light);
	void notify_free_canvas_light_occluder(
		RID p_rid, RendererCanvasRender::LightOccluderInstance& r_canvas_light_occluder);

	LocalVector<RID> canvas_item_transform_update_lists[2];
	LocalVector<RID>* canvas_item_transform_update_list_curr =
		&canvas_item_transform_update_lists[0];
	LocalVector<RID>* canvas_item_transform_update_list_prev =
		&canvas_item_transform_update_lists[1];

	LocalVector<RID> canvas_light_transform_update_lists[2];
	LocalVector<RID>* canvas_light_transform_update_list_curr =
		&canvas_light_transform_update_lists[0];
	LocalVector<RID>* canvas_light_transform_update_list_prev =
		&canvas_light_transform_update_lists[1];

	LocalVector<RID> canvas_light_occluder_transform_update_lists[2];
	LocalVector<RID>* canvas_light_occluder_transform_update_list_curr =
		&canvas_light_occluder_transform_update_lists[0];
	LocalVector<RID>* canvas_light_occluder_transform_update_list_prev =
		&canvas_light_occluder_transform_update_lists[1];

	bool interpolation_enabled = false;

	RendererCanvasCull();
	~RendererCanvasCull();
};

class RenderingLightCuller;

namespace RendererSceneCull
{
	enum
	{
		SDFGI_MAX_CASCADES = 8,
		SDFGI_MAX_REGIONS_PER_CASCADE = 3,
		MAX_INSTANCE_PAIRS = 32,
		MAX_UPDATE_SHADOWS = 512
	};

	/* EVENT QUEUING */

	void tick();
	void pre_draw(bool p_will_draw);

	/* CAMERA API */

	enum CameraType
	{
		CAMERA_PERSPECTIVE,
		CAMERA_ORTHOGONAL,
		CAMERA_FRUSTUM
	};

	using Camera = FlatTuple<CameraType, float, float, float, float, Vector2, uint32_t, bool, RID, RID, RID, Transform3D>;
	static inline Camera make_camera()
	{
		return Camera(CAMERA_PERSPECTIVE, 75.0f, 0.05f, 4000.0f, 1.0f, Vector2(), 0xFFFFFFFF, false, RID(), RID(), RID(), Transform3D());
	}

	RID camera_allocate();
	void camera_initialize(RID p_rid);

	void camera_set_perspective(RID p_camera, float p_fovy_degrees, float p_z_near, float p_z_far);
	void camera_set_orthogonal(RID p_camera, float p_size, float p_z_near, float p_z_far);
	void camera_set_frustum(
		RID p_camera, float p_size, Vector2 p_offset, float p_z_near, float p_z_far);
	void camera_set_transform(RID p_camera, const Transform3D& p_transform);
	void camera_set_cull_mask(RID p_camera, uint32_t p_layers);
	void camera_set_environment(RID p_camera, RID p_env);
	void camera_set_camera_attributes(RID p_camera, RID p_attributes);
	void camera_set_compositor(RID p_camera, RID p_compositor);
	void camera_set_use_vertical_aspect(RID p_camera, bool p_enable);
	bool is_camera(RID p_camera);

	/* OCCLUDER API */

	RID occluder_allocate();
	void occluder_initialize(RID p_occluder);
	void occluder_set_mesh(
		RID p_occluder, const PackedVector3Array& p_vertices, const PackedInt32Array& p_indices);

	/* SCENARIO API */

	struct Instance;

	using PlaneSign = Vector3i;

	_ALWAYS_INLINE_ static PlaneSign make_plane_sign(const Plane& p_plane)
	{
		return PlaneSign(
			p_plane.normal.x > 0 ? 0 : 3,
			p_plane.normal.y > 0 ? 1 : 4,
			p_plane.normal.z > 0 ? 2 : 5);
	}

	struct Frustum
	{
		Vector<Plane> planes;
		Vector<PlaneSign> plane_signs;
		const Plane* planes_ptr;
		const PlaneSign* plane_signs_ptr;
		uint32_t plane_count;

		_ALWAYS_INLINE_ Frustum() {}

		_ALWAYS_INLINE_ Frustum(const Frustum& p_frustum)
		{
			planes = p_frustum.planes;
			plane_signs = p_frustum.plane_signs;

			planes_ptr = planes.ptr();
			plane_signs_ptr = plane_signs.ptr();
			plane_count = p_frustum.plane_count;
		}

		_ALWAYS_INLINE_ void operator=(const Frustum& p_frustum)
		{
			planes = p_frustum.planes;
			plane_signs = p_frustum.plane_signs;

			planes_ptr = planes.ptr();
			plane_signs_ptr = plane_signs.ptr();
			plane_count = p_frustum.plane_count;
		}

		_ALWAYS_INLINE_ Frustum(const Vector<Plane>& p_planes)
		{
			planes = p_planes;
			planes_ptr = planes.ptrw();
			plane_count = planes.size();
			for (int i = 0; i < planes.size(); i++) {
				plane_signs.push_back(make_plane_sign(p_planes[i]));
			}

			plane_signs_ptr = plane_signs.ptr();
		}
	};

	struct InstanceBounds
	{
		// Efficiently store instance bounds.
		// Because bounds checking is performed first,
		// keep it separated from data.

		real_t bounds[6];

		_ALWAYS_INLINE_ InstanceBounds() {}

		_ALWAYS_INLINE_ InstanceBounds(const AABB& p_aabb)
		{
			bounds[0] = p_aabb.position.x;
			bounds[1] = p_aabb.position.y;
			bounds[2] = p_aabb.position.z;
			bounds[3] = p_aabb.position.x + p_aabb.size.x;
			bounds[4] = p_aabb.position.y + p_aabb.size.y;
			bounds[5] = p_aabb.position.z + p_aabb.size.z;
		}

		_ALWAYS_INLINE_ bool in_frustum(const Frustum& p_frustum) const
		{
			// This is not a full SAT check and the possibility of false positives exist,
			// but the tradeoff vs performance is still very good.

			for (uint32_t i = 0; i < p_frustum.plane_count; i++) {
				Vector3 min(bounds[p_frustum.plane_signs_ptr[i].x],
					bounds[p_frustum.plane_signs_ptr[i].y],
					bounds[p_frustum.plane_signs_ptr[i].z]);

				if (p_frustum.planes_ptr[i].distance_to(min) >= 0.0) {
					return false;
				}
			}

			return true;
		}

		_ALWAYS_INLINE_ bool in_aabb(const AABB& p_aabb) const
		{
			Vector3 end = p_aabb.position + p_aabb.size;

			if (bounds[0] >= end.x) {
				return false;
			}
			if (bounds[3] <= p_aabb.position.x) {
				return false;
			}
			if (bounds[1] >= end.y) {
				return false;
			}
			if (bounds[4] <= p_aabb.position.y) {
				return false;
			}
			if (bounds[2] >= end.z) {
				return false;
			}
			if (bounds[5] <= p_aabb.position.z) {
				return false;
			}

			return true;
		}
	};

	struct InstanceBaseData;

	struct InstanceData
	{
		// Store instance pointer as well as common instance processing information,
		// to make processing more cache friendly.
		enum Flags : uint32_t
		{
			FLAG_BASE_TYPE_MASK = 0xFF,
			FLAG_CAST_SHADOWS = (1 << 8),
			FLAG_CAST_SHADOWS_ONLY = (1 << 9),
			FLAG_REDRAW_IF_VISIBLE = (1 << 10),
			FLAG_GEOM_LIGHTING_DIRTY = (1 << 11),
			FLAG_GEOM_REFLECTION_DIRTY = (1 << 12),
			FLAG_GEOM_DECAL_DIRTY = (1 << 13),
			FLAG_GEOM_VOXEL_GI_DIRTY = (1 << 14),
			FLAG_LIGHTMAP_CAPTURE = (1 << 15),
			FLAG_USES_BAKED_LIGHT = (1 << 16),
			FLAG_USES_MESH_INSTANCE = (1 << 17),
			FLAG_REFLECTION_PROBE_DIRTY = (1 << 18),
			FLAG_IGNORE_OCCLUSION_CULLING = (1 << 19),
			FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK =
				(3 << 20), // 2 bits, overlaps with the other vis. dependency flags
			FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE = (1 << 20),
			FLAG_VISIBILITY_DEPENDENCY_HIDDEN = (1 << 21),
			FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN = (1 << 22),
			FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY = (1 << 23),
			FLAG_IGNORE_ALL_CULLING = (1 << 24),
		};

		uint32_t flags = 0;
		uint32_t layer_mask = 0; // for fast layer-mask discard
		RID base_rid;

		union
		{
			uint64_t instance_data_rid;
			RenderGeometryInstance* instance_geometry;
			InstanceBaseData* visibility_notifier = nullptr;
		};

		Instance* instance = nullptr;
		int32_t parent_array_index = -1;
		int32_t visibility_index = -1;

		// Each time occlusion culling determines an instance is visible,
		// set this to occlusion_frame plus some delay.
		// Once the timeout is reached, allow the instance to be occlusion culled.
		// This creates a delay for occlusion culling, which prevents flickering
		// when jittering the raster occlusion projection.
		uint64_t occlusion_timeout = 0;
	};

	using InstanceVisibilityData = FlatTuple<uint64_t, int32_t, RSE::VisibilityRangeFadeMode, Vector3, Instance*, float, float, float, float, float>;
	inline InstanceVisibilityData make_instance_visibility_data()
	{
		return InstanceVisibilityData(0, -1, RSE::VISIBILITY_RANGE_FADE_DISABLED, Vector3(), nullptr, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
	}

	void _instance_queue_update(
		Instance* p_instance, bool p_update_aabb, bool p_update_dependencies = false);
	void _unpair_instance(Instance* p_instance);
	void instance_set_base(RID p_instance, RID p_base);
	void instance_set_surface_override_material(RID p_instance, int p_surface, RID p_material);
	void instance_attach_skeleton(RID p_instance, RID p_skeleton);
	void instance_geometry_set_material_override(RID p_instance, RID p_material);
	void instance_geometry_set_material_overlay(RID p_instance, RID p_material);

class _WARN_UNUSED_ VisibilityArray {
	PagedArray<InstanceVisibilityData> array;
	LocalVector<uint64_t> bin_limits;

	// Implement if elements need to keep track of their own index in the array.
	_FORCE_INLINE_ void _update_idx(InstanceVisibilityData &r_element, uint64_t p_idx);

	_FORCE_INLINE_ void _swap(uint64_t p_a, uint64_t p_b) {
		SWAP(array[p_a], array[p_b]);
		_update_idx(array[p_a], p_a);
		_update_idx(array[p_b], p_b);
	}

public:
	uint64_t insert(InstanceVisibilityData &p_element, uint64_t p_bin) {
		array.push_back(p_element);
		uint64_t new_idx = array.size() - 1;
		_update_idx(p_element, new_idx);
		bin_limits[0] = new_idx;
		if (p_bin != 0) {
			new_idx = move(new_idx, p_bin);
		}
		return new_idx;
	}

	uint64_t move(uint64_t p_idx, uint64_t p_bin) {
		ERR_FAIL_UNSIGNED_INDEX_V(p_idx, array.size(), -1);

		uint64_t current_bin = bin_limits.size() - 1;
		while (p_idx > bin_limits[current_bin]) {
			current_bin--;
		}

		if (p_bin == current_bin) {
			return p_idx;
		}

		uint64_t current_idx = p_idx;
		if (p_bin > current_bin) {
			while (p_bin > current_bin) {
				uint64_t swap_idx = 0;

				if (current_bin == bin_limits.size() - 1) {
					bin_limits.push_back(0);
				} else {
					bin_limits[current_bin + 1]++;
					swap_idx = bin_limits[current_bin + 1];
				}

				if (current_idx != swap_idx) {
					_swap(current_idx, swap_idx);
					current_idx = swap_idx;
				}

				current_bin++;
			}
		} else {
			while (p_bin < current_bin) {
				uint64_t swap_idx = bin_limits[current_bin];

				if (current_idx != swap_idx) {
					_swap(current_idx, swap_idx);
				}

				if (current_bin == bin_limits.size() - 1 && bin_limits[current_bin] == 0) {
					bin_limits.resize(bin_limits.size() - 1);
				} else {
					bin_limits[current_bin]--;
				}
				current_idx = swap_idx;
				current_bin--;
			}
		}

		return current_idx;
	}

	void remove_at(uint64_t p_idx) {
		ERR_FAIL_UNSIGNED_INDEX(p_idx, array.size());
		uint64_t new_idx = move(p_idx, 0);
		uint64_t swap_idx = array.size() - 1;

		if (new_idx != swap_idx) {
			_swap(new_idx, swap_idx);
		}

		if (bin_limits[0] > 0) {
			bin_limits[0]--;
		}

		array.pop_back();
	}

	void set_page_pool(PagedArrayPool<InstanceVisibilityData> *p_page_pool) {
		array.set_page_pool(p_page_pool);
	}

	_FORCE_INLINE_ const InstanceVisibilityData &operator[](uint64_t p_index) const {
		return array[p_index];
	}

	_FORCE_INLINE_ InstanceVisibilityData &operator[](uint64_t p_index) {
		return array[p_index];
	}

	int get_bin_count() {
		if (array.size() == 0) {
			return 0;
		}
		return bin_limits.size();
	}

	int get_bin_start(int p_bin) {
		ERR_FAIL_COND_V(p_bin >= get_bin_count(), ~0U);
		if ((unsigned int)p_bin == bin_limits.size() - 1) {
			return 0;
		}
		return bin_limits[p_bin + 1] + 1;
	}

	int get_bin_size(int p_bin) {
		ERR_FAIL_COND_V(p_bin >= get_bin_count(), 0);
		if ((unsigned int)p_bin == bin_limits.size() - 1) {
			return bin_limits[p_bin] + 1;
		}
		return bin_limits[p_bin] - bin_limits[p_bin + 1];
	}

	void reset() {
		array.reset();
		bin_limits.clear();
		bin_limits.push_back(0);
	}

	VisibilityArray() {
		bin_limits.push_back(0);
	}

	virtual ~VisibilityArray() {
		reset();
	}
};

	struct Scenario
	{
		enum IndexerType
		{
			INDEXER_GEOMETRY, // for geometry
			INDEXER_VOLUMES,  // for everything else
			INDEXER_MAX
		};

		DynamicBVH indexers[INDEXER_MAX];

		RID self;

		List<Instance*> directional_lights;
		RID environment;
		RID fallback_environment;
		RID camera_attributes;
		RID compositor;
		RID reflection_probe_shadow_atlas;
		RID reflection_atlas;
		uint64_t used_viewport_visibility_bits;
		HashMap<RID, uint64_t> viewport_visibility_masks;

		SelfList<Instance>::List instances;

		LocalVector<RID> dynamic_lights;

		PagedArray<InstanceBounds> instance_aabbs;
		PagedArray<InstanceData> instance_data;
		VisibilityArray instance_visibility;

		Scenario()
		{
			indexers[INDEXER_GEOMETRY].set_index(INDEXER_GEOMETRY);
			indexers[INDEXER_VOLUMES].set_index(INDEXER_VOLUMES);
			used_viewport_visibility_bits = 0;
		}
	};

	void _instance_pair(Instance* p_A, Instance* p_B);
	void _instance_unpair(Instance* p_A, Instance* p_B);

	void _instance_update_mesh_instance(Instance* p_instance);

	RID scenario_allocate();
	void scenario_initialize(RID p_rid);

	void scenario_set_environment(RID p_scenario, RID p_environment);
	void scenario_set_camera_attributes(RID p_scenario, RID p_attributes);
	void scenario_set_fallback_environment(RID p_scenario, RID p_environment);
	void scenario_set_compositor(RID p_scenario, RID p_compositor);
	void scenario_set_reflection_atlas_size(
		RID p_scenario, int p_reflection_size, int p_reflection_count);
	bool is_scenario(RID p_scenario);
	RID scenario_get_environment(RID p_scenario);
	void scenario_add_viewport_visibility_mask(RID p_scenario, RID p_viewport);
	void scenario_remove_viewport_visibility_mask(RID p_scenario, RID p_viewport);

	/* INSTANCING API */

	struct InstancePair
	{
		Instance* a = nullptr;
		Instance* b = nullptr;
		SelfList<InstancePair> list_a;
		SelfList<InstancePair> list_b;

		InstancePair() : list_a(this), list_b(this) {}
	};

	struct InstanceBaseData
	{
		using LightCache = FlatTuple<RSE::LightType, Transform3D, Color, float, float, float, float, float, float, float, bool, RSE::LightDirectionalSkyMode, Vector2, bool, RID>;

		// Shared fields across instance base types
		Instance* owner = nullptr;
		RID instance;
		uint32_t cull_mask = 0xFFFFFFFF;
		HashSet<Instance*> geometries;
		HashSet<Instance*> lights;

		// Geometry data
		RenderGeometryInstance* geometry_instance = nullptr;
		bool can_cast_shadows = true;
		bool material_is_animated = true;
		uint32_t projector_count = 0;
		uint32_t softshadow_count = 0;
		HashSet<Instance*> decals;
		HashSet<Instance*> reflection_probes;
		HashSet<Instance*> voxel_gi_instances;
		HashSet<Instance*> lightmap_captures;

		// Reflection probe data
		SelfList<InstanceBaseData> update_list;
		int render_step = -1;

		// Fog volume data
		bool is_global = false;

		// Visibility notifier data
		bool just_visible = false;
		uint64_t visible_in_frame = 0;
		RID base;
		SelfList<InstanceBaseData> list_element;

		// Light data
		uint64_t last_version = 0;
		List<Instance*>::Element* D = nullptr; // directional light in scenario
		bool uses_projector = false;
		bool uses_softshadow = false;
		Instance* baked_light = nullptr;
		RSE::LightBakeMode bake_mode = RSE::LIGHT_BAKE_DISABLED;
		uint32_t max_sdfgi_cascade = 2;

		// VoxelGI data
		HashSet<Instance*> dynamic_geometries;
		Vector<LightCache> light_cache;
		Vector<RID> light_instances;
		RID probe_instance;
		bool invalid = true;
		uint32_t base_version = 0;
		SelfList<InstanceBaseData> update_element;

		// Lightmap data
		HashSet<Instance*> users;

	private:
		// Instead of a single dirty flag, we maintain a count
		// so that we can detect lights that are being made dirty
		// each frame, and switch on tighter caster culling.
		int32_t shadow_dirty_count = 1;

		uint32_t light_update_frame_id = UINT32_MAX;
		bool light_intersects_multiple_cameras = false;
		uint32_t light_intersects_multiple_cameras_timeout_frame_id = UINT32_MAX;

	public:
		bool is_shadow_dirty() const { return shadow_dirty_count != 0; }

		void make_shadow_dirty() { shadow_dirty_count = light_intersects_multiple_cameras ? 1 : 2; }

		void detect_light_intersects_multiple_cameras(uint32_t p_frame_id)
		{
			if (p_frame_id == light_update_frame_id) {
				light_intersects_multiple_cameras = true;
				light_intersects_multiple_cameras_timeout_frame_id = p_frame_id + 60;
			}
			else {
				if (light_intersects_multiple_cameras &&
					(p_frame_id >= light_intersects_multiple_cameras_timeout_frame_id)) {
					light_intersects_multiple_cameras = false;
					light_intersects_multiple_cameras_timeout_frame_id = UINT32_MAX;
				}
			}
			light_update_frame_id = p_frame_id;
		}

		void decrement_shadow_dirty()
		{
			shadow_dirty_count--;
			DEV_ASSERT(shadow_dirty_count >= 0);
		}

		// Shadow updates can either full (everything in the shadow volume)
		// or closely culled to the camera frustum.
		bool is_shadow_update_full() const { return shadow_dirty_count == 0; }

		InstanceBaseData() : update_list(this), list_element(this), update_element(this) {}
		~InstanceBaseData() = default;
	};

	struct Instance
	{
		RSE::InstanceType base_type;
		RID base;

		RID skeleton;
		RID material_override;
		RID material_overlay;

		RID mesh_instance; // only used for meshes and when skeleton/blendshapes exist

		Transform3D transform;
		bool teleported = false;

		float lod_bias;

		bool ignore_occlusion_culling;
		bool ignore_all_culling;

		Vector<RID> materials;

		RSE::ShadowCastingSetting cast_shadows;

		uint32_t layer_mask;
		// Fit in 32 bits.
		bool mirror : 1;
		bool receive_shadows : 1;
		bool visible : 1;
		bool baked_light : 1; // This flag is only to know if it actually did use baked light.
		bool dynamic_gi : 1;  // Same as above for dynamic objects.
		bool redraw_if_visible : 1;

		Instance* lightmap = nullptr;
		Rect2 lightmap_uv_scale;
		int lightmap_slice_index;
		uint32_t lightmap_cull_index;
		Vector<Color> lightmap_sh; // spherical harmonic

		AABB aabb;
		AABB transformed_aabb;
		AABB prev_transformed_aabb;

		InstanceUniforms instance_uniforms;

		//

		RID self;
		// scenario stuff
		DynamicBVH::ID indexer_id = nullptr;
		int32_t array_index = -1;
		int32_t visibility_index = -1;
		float visibility_range_begin = 0.0f;
		float visibility_range_end = 0.0f;
		float visibility_range_begin_margin = 0.0f;
		float visibility_range_end_margin = 0.0f;
		RSE::VisibilityRangeFadeMode visibility_range_fade_mode =
			RSE::VISIBILITY_RANGE_FADE_DISABLED;
		Instance* visibility_parent = nullptr;
		HashSet<Instance*> visibility_dependencies;
		uint32_t visibility_dependencies_depth = 0;
		float transparency = 0.0f;
		Scenario* scenario = nullptr;
		SelfList<Instance> scenario_item;

		// aabb stuff
		bool update_aabb;
		bool update_dependencies;

		SelfList<Instance> update_item;

		AABB* custom_aabb = nullptr; // <Zylann> would using aabb directly with a bool be better?
		float extra_margin;

		// sorting
		float sorting_offset = 0.0;
		bool use_aabb_center = true;

		Vector<Color> lightmap_target_sh; // target is used for incrementally changing the SH over
										  // time, this avoids pops in some corner cases and when
										  // going interior <-> exterior

		uint64_t last_frame_pass;

		uint64_t version; // changes to this, and changes to base increase version

		InstanceBaseData* base_data = nullptr;

		SelfList<InstancePair>::List pairs;
		uint64_t pair_check;

		DependencyTracker dependency_tracker;

		static void dependency_changed(
			Dependency::DependencyChangedNotification p_notification, DependencyTracker* tracker)
		{
			Instance* instance = (Instance*)tracker->userdata;
			switch (p_notification) {
			case Dependency::DEPENDENCY_CHANGED_SKELETON_DATA:
			case Dependency::DEPENDENCY_CHANGED_SKELETON_BONES:
			case Dependency::DEPENDENCY_CHANGED_AABB: {
				RendererSceneCull::_instance_queue_update(instance, true, false);

			} break;
			case Dependency::DEPENDENCY_CHANGED_MULTIMESH_VISIBLE_INSTANCES:
			case Dependency::DEPENDENCY_CHANGED_MATERIAL: {
				RendererSceneCull::_instance_queue_update(instance, false, true);
			} break;
			case Dependency::DEPENDENCY_CHANGED_MESH:
			case Dependency::DEPENDENCY_CHANGED_PARTICLES:
			case Dependency::DEPENDENCY_CHANGED_MULTIMESH:
			case Dependency::DEPENDENCY_CHANGED_DECAL:
			case Dependency::DEPENDENCY_CHANGED_LIGHT: {
				RendererSceneCull::_instance_queue_update(instance, true, true);
			} break;
			case Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE:
			case Dependency::DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR:
			case Dependency::DEPENDENCY_CHANGED_CULL_MASK: {
				// requires repairing
				if (instance->indexer_id != nullptr) {
					RendererSceneCull::_unpair_instance(instance);
					RendererSceneCull::_instance_queue_update(instance, true, true);
				}

			} break;
			default: {
				// Ignored notifications.
			} break;
			}
		}

		static void dependency_deleted(const RID& p_dependency, DependencyTracker* tracker)
		{
			Instance* instance = (Instance*)tracker->userdata;

			if (p_dependency == instance->base) {
				RendererSceneCull::instance_set_base(instance->self, RID());
			}
			else if (p_dependency == instance->skeleton) {
				RendererSceneCull::instance_attach_skeleton(instance->self, RID());
			}
			else {
				// It's possible the same material is used in multiple slots,
				// so we check whether we need to clear them all.
				if (p_dependency == instance->material_override) {
					RendererSceneCull::instance_geometry_set_material_override(instance->self, RID());
				}
				if (p_dependency == instance->material_overlay) {
					RendererSceneCull::instance_geometry_set_material_overlay(instance->self, RID());
				}
				for (int i = 0; i < instance->materials.size(); i++) {
					if (p_dependency == instance->materials[i]) {
						RendererSceneCull::instance_set_surface_override_material(instance->self, i, RID());
					}
				}
				if (instance->base_type == RSE::INSTANCE_PARTICLES) {
					RID particle_material =
						RendererParticlesStorage::particles_get_process_material(instance->base);
					if (p_dependency == particle_material) {
						RendererParticlesStorage::particles_set_process_material(
							instance->base, RID());
					}
				}

				// Even if no change is made we still need to call `_instance_queue_update`.
				// This dependency could also be a result of the freed material being used
				// by the mesh this mesh instance uses.
				RendererSceneCull::_instance_queue_update(instance, false, true);
			}
		}

		Instance() : scenario_item(this), update_item(this)
		{
			base_type = RSE::INSTANCE_NONE;
			cast_shadows = RSE::SHADOW_CASTING_SETTING_ON;
			receive_shadows = true;
			visible = true;
			layer_mask = 1;
			baked_light = true;
			dynamic_gi = false;
			redraw_if_visible = false;

			lightmap_slice_index = 0;
			lightmap = nullptr;
			lightmap_cull_index = 0;
			lod_bias = 1.0;
			ignore_occlusion_culling = false;
			ignore_all_culling = false;

			scenario = nullptr;

			update_aabb = false;
			update_dependencies = false;

			extra_margin = 0;

			visible = true;

			visibility_range_begin = 0;
			visibility_range_end = 0;
			visibility_range_begin_margin = 0;
			visibility_range_end_margin = 0;

			last_frame_pass = 0;
			version = 1;
			base_data = nullptr;

			custom_aabb = nullptr;

			pair_check = 0;
			array_index = -1;

			dependency_tracker.userdata = this;
			dependency_tracker.changed_callback = dependency_changed;
			dependency_tracker.deleted_callback = dependency_deleted;
		}

		~Instance()
		{
			if (base_data) {
				memdelete(base_data);
			}
			if (custom_aabb) {
				memdelete(custom_aabb);
			}
		}
	};

	_FORCE_INLINE_ void VisibilityArray::_update_idx(InstanceVisibilityData &r_element, uint64_t p_idx) {
		tuple_get<4>(r_element)->visibility_index = p_idx;
		if (tuple_get<4>(r_element)->scenario && tuple_get<4>(r_element)->array_index != -1) {
			tuple_get<4>(r_element)->scenario->instance_data[tuple_get<4>(r_element)->array_index].visibility_index = p_idx;
		}
	}

	struct InstanceCullResult
	{
		PagedArray<RenderGeometryInstance*> geometry_instances;
		PagedArray<Instance*> lights;
		PagedArray<RID> light_instances;
		PagedArray<RID> lightmaps;
		PagedArray<RID> reflections;
		PagedArray<RID> decals;
		PagedArray<RID> voxel_gi_instances;
		PagedArray<RID> mesh_instances;
		PagedArray<RID> fog_volumes;


		PagedArray<RenderGeometryInstance*>
			sdfgi_region_geometry_instances[SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE];
		PagedArray<RID> sdfgi_cascade_lights[SDFGI_MAX_CASCADES];

		void clear()
		{
			geometry_instances.clear();
			lights.clear();
			light_instances.clear();
			lightmaps.clear();
			reflections.clear();
			decals.clear();
			voxel_gi_instances.clear();
			mesh_instances.clear();
			fog_volumes.clear();

			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].clear();
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].clear();
			}
		}

		void reset()
		{
			geometry_instances.reset();
			lights.reset();
			light_instances.reset();
			lightmaps.reset();
			reflections.reset();
			decals.reset();
			voxel_gi_instances.reset();
			mesh_instances.reset();
			fog_volumes.reset();

			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].reset();
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].reset();
			}
		}

		void append_from(InstanceCullResult& p_cull_result)
		{
			geometry_instances.merge_unordered(p_cull_result.geometry_instances);
			lights.merge_unordered(p_cull_result.lights);
			light_instances.merge_unordered(p_cull_result.light_instances);
			lightmaps.merge_unordered(p_cull_result.lightmaps);
			reflections.merge_unordered(p_cull_result.reflections);
			decals.merge_unordered(p_cull_result.decals);
			voxel_gi_instances.merge_unordered(p_cull_result.voxel_gi_instances);
			mesh_instances.merge_unordered(p_cull_result.mesh_instances);
			fog_volumes.merge_unordered(p_cull_result.fog_volumes);


			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].merge_unordered(
					p_cull_result.sdfgi_region_geometry_instances[i]);
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].merge_unordered(p_cull_result.sdfgi_cascade_lights[i]);
			}
		}

		void init(PagedArrayPool<RID>* p_rid_pool,
			PagedArrayPool<RenderGeometryInstance*>* p_geometry_instance_pool,
			PagedArrayPool<Instance*>* p_instance_pool)
		{
			geometry_instances.set_page_pool(p_geometry_instance_pool);
			light_instances.set_page_pool(p_rid_pool);
			lights.set_page_pool(p_instance_pool);
			lightmaps.set_page_pool(p_rid_pool);
			reflections.set_page_pool(p_rid_pool);
			decals.set_page_pool(p_rid_pool);
			voxel_gi_instances.set_page_pool(p_rid_pool);
			mesh_instances.set_page_pool(p_rid_pool);
			fog_volumes.set_page_pool(p_rid_pool);

			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].set_page_pool(p_geometry_instance_pool);
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].set_page_pool(p_rid_pool);
			}
		}
	};

	RID instance_allocate();
	void instance_initialize(RID p_rid);

	void instance_set_base(RID p_instance, RID p_base);
	void instance_set_scenario(RID p_instance, RID p_scenario);
	void instance_set_layer_mask(RID p_instance, uint32_t p_mask);
	void instance_set_pivot_data(RID p_instance, float p_sorting_offset, bool p_use_aabb_center);
	void instance_set_transform(RID p_instance, const Transform3D& p_transform);
	void instance_set_blend_shape_weight(RID p_instance, int p_shape, float p_weight);
	void instance_set_surface_override_material(RID p_instance, int p_surface, RID p_material);
	void instance_set_visible(RID p_instance, bool p_visible);
	void instance_geometry_set_transparency(RID p_instance, float p_transparency);

	void instance_teleport(RID p_instance);

	void instance_set_custom_aabb(RID p_instance, AABB p_aabb);

	void instance_attach_skeleton(RID p_instance, RID p_skeleton);

	void instance_set_extra_visibility_margin(RID p_instance, real_t p_margin);

	void instance_set_visibility_parent(RID p_instance, RID p_parent_instance);

	void instance_set_ignore_culling(RID p_instance, bool p_enabled);

	bool _update_instance_visibility_depth(Instance* p_instance);
	void _update_instance_visibility_dependencies(Instance* p_instance);

	void instance_geometry_set_flag(RID p_instance, RSE::InstanceFlags p_flags, bool p_enabled);
	void instance_geometry_set_cast_shadows_setting(
		RID p_instance, RSE::ShadowCastingSetting p_shadow_casting_setting);
	void instance_geometry_set_material_override(RID p_instance, RID p_material);
	void instance_geometry_set_material_overlay(RID p_instance, RID p_material);

	void instance_geometry_set_visibility_range(RID p_instance, float p_min, float p_max,
		float p_min_margin, float p_max_margin, RSE::VisibilityRangeFadeMode p_fade_mode);

	void instance_geometry_set_lightmap(
		RID p_instance, RID p_lightmap, const Rect2& p_lightmap_uv_scale, int p_slice_index);
	void instance_geometry_set_lod_bias(RID p_instance, float p_lod_bias);

	void mesh_generate_pipelines(RID p_mesh, bool p_background_compilation);
	uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);

	_FORCE_INLINE_ void _update_instance(Instance* p_instance);
	_FORCE_INLINE_ void _update_instance_aabb(Instance* p_instance);
	_FORCE_INLINE_ void _update_instance_lightmap_captures(Instance* p_instance);
	void _unpair_instance(Instance* p_instance);

	void _light_instance_setup_directional_shadow(int p_shadow_index, Instance* p_instance,
		const Transform3D p_cam_transform, const Projection& p_cam_projection,
		bool p_cam_orthogonal, bool p_cam_vaspect);

	_FORCE_INLINE_ bool _light_instance_update_shadow(Instance* p_instance,
		const Transform3D p_cam_transform, const Projection& p_cam_projection,
		bool p_cam_orthogonal, bool p_cam_vaspect, RID p_shadow_atlas, Scenario* p_scenario,
		float p_screen_mesh_lod_threshold, uint32_t p_visible_layers = 0xFFFFFF);

	RID _render_get_environment(RID p_camera, RID p_scenario);
	RID _render_get_compositor(RID p_camera, RID p_scenario);

	using ShadowCascade = FlatTuple<Frustum, Projection, Transform3D, real_t, real_t, real_t, real_t, real_t, Vector2>;
	using DirectionalShadow = FlatTuple<RID, uint32_t, FixedArray<ShadowCascade, RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES>, uint32_t>;

	template <bool p_fade_check>
	_FORCE_INLINE_ int _visibility_range_check(
		InstanceVisibilityData& r_vis_data, const Vector3& p_camera_pos, uint64_t p_viewport_mask);

	void _scene_particles_set_view_axis(
		RID p_particles, const Vector3& p_axis, const Vector3& p_up_axis);

	bool _render_reflection_probe_step(Instance* p_instance, int p_step);

	void render_empty_scene(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_scenario,
		RID p_shadow_atlas, float p_window_output_max_value);

	void render_camera(const Ref<RenderSceneBuffers>& p_render_buffers, RID p_camera,
		RID p_scenario, RID p_viewport, Size2 p_viewport_size, uint32_t p_jitter_phase_count,
		float p_screen_mesh_lod_threshold, RID p_shadow_atlas, Ref<XRInterface>& p_xr_interface,
		float p_window_output_max_value, RenderingServerTypes::RenderInfo* r_render_info = nullptr);

	void render_particle_colliders();
	void render_probes();

	struct Data
	{
		RendererSceneRender* scene_render = nullptr;
		uint64_t render_pass = 0;

		RID_Owner<Camera, true> camera_owner;

		PagedArrayPool<InstanceBounds> instance_aabb_page_pool;
		PagedArrayPool<InstanceData> instance_data_page_pool;
		PagedArrayPool<InstanceVisibilityData> instance_visibility_data_page_pool;

		int indexer_update_iterations = 0;
		RID_Owner<Scenario, true> scenario_owner;

		PagedAllocator<InstancePair> pair_allocator;
		SelfList<Instance>::List _instance_update_list;
		SelfList<InstanceBaseData>::List reflection_probe_render_list;

		SpinLock visible_notifier_list_lock;
		SelfList<InstanceBaseData>::List visible_notifier_list;
		SelfList<InstanceBaseData>::List voxel_gi_update_list;

		uint64_t pair_pass = 1;
		HashSet<Instance*> heightfield_particle_colliders_update_list;

		PagedArrayPool<Instance*> instance_cull_page_pool;
		PagedArrayPool<RenderGeometryInstance*> geometry_instance_cull_page_pool;
		PagedArrayPool<RID> rid_cull_page_pool;

		PagedArray<Instance*> instance_cull_result;
		PagedArray<Instance*> instance_shadow_cull_result;

		InstanceCullResult scene_cull_result;
		LocalVector<InstanceCullResult> scene_cull_result_threads;

		RendererSceneRender::RenderShadowData render_shadow_data[MAX_UPDATE_SHADOWS];
		uint32_t max_shadows_used = 0;

		RendererSceneRender::RenderSDFGIData
			render_sdfgi_data[SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE];
		RendererSceneRender::RenderSDFGIUpdateData sdfgi_update_data;

		uint32_t thread_cull_threshold = 200;

		RID_Owner<Instance, true> instance_owner{65536, 4194304};

		uint32_t geometry_instance_pair_mask = 0;

		LocalVector<Vector2> camera_jitter_array;
		RenderingLightCuller* light_culler = nullptr;

		DirectionalShadow cull_shadows[RendererSceneRender::MAX_DIRECTIONAL_LIGHTS];
		uint32_t cull_shadow_count = 0;
		SpinLock cull_lock;
		Frustum cull_frustum;
		bool interpolation_enabled = false;
	};

	inline Data* data = nullptr;

	void initialize();
	void finalize();
	_FORCE_INLINE_ bool is_initialized() { return data != nullptr; }
	_FORCE_INLINE_ RendererSceneRender* get_scene_render()
	{
		return data ? data->scene_render : nullptr;
	}

	inline void voxel_gi_set_quality(RSE::VoxelGIQuality p_arg1) { if (data && data->scene_render) { data->scene_render->voxel_gi_set_quality(p_arg1); } }

	/* SKY API */

	inline RID sky_allocate() { ERR_FAIL_COND_V(!data || !data->scene_render, RID()); return data->scene_render->sky_allocate(); }
	inline void sky_initialize(RID p_arg1) { if (data && data->scene_render) { data->scene_render->sky_initialize(p_arg1); } }

	inline void sky_set_radiance_size(RID p_arg1, int p_arg2) { if (data && data->scene_render) { data->scene_render->sky_set_radiance_size(p_arg1, p_arg2); } }
	inline void sky_set_mode(RID p_arg1, RSE::SkyMode p_arg2) { if (data && data->scene_render) { data->scene_render->sky_set_mode(p_arg1, p_arg2); } }
	inline void sky_set_material(RID p_arg1, RID p_arg2) { if (data && data->scene_render) { data->scene_render->sky_set_material(p_arg1, p_arg2); } }
	inline Ref<Image> sky_bake_panorama(RID p_arg1, float p_arg2, bool p_arg3, const Size2i& p_arg4) { ERR_FAIL_COND_V(!data || !data->scene_render, Ref<Image>()); return data->scene_render->sky_bake_panorama(p_arg1, p_arg2, p_arg3, p_arg4); }

	// Compositor effect

	inline RID compositor_effect_allocate() { return RendererSceneRender::compositor_effect_allocate(); }
	inline void compositor_effect_initialize(RID p_arg1) { RendererSceneRender::compositor_effect_initialize(p_arg1); }

	inline bool is_compositor_effect(RID p_arg1) { return RendererSceneRender::is_compositor_effect(p_arg1); }

	inline void compositor_effect_set_enabled(RID p_arg1, bool p_arg2) { RendererSceneRender::compositor_effect_set_enabled(p_arg1, p_arg2); }
	inline void compositor_effect_set_flag(RID p_arg1, RSE::CompositorEffectFlags p_arg2, bool p_arg3) { RendererSceneRender::compositor_effect_set_flag(p_arg1, p_arg2, p_arg3); }

	// Compositor

	inline RID compositor_allocate() { return RendererSceneRender::compositor_allocate(); }
	inline void compositor_initialize(RID p_arg1) { RendererSceneRender::compositor_initialize(p_arg1); }

	inline bool is_compositor(RID p_arg1) { return RendererSceneRender::is_compositor(p_arg1); }

	// Environment

	inline RID environment_allocate() { return RendererSceneRender::environment_allocate(); }
	inline void environment_initialize(RID p_arg1) { RendererSceneRender::environment_initialize(p_arg1); }

	inline bool is_environment(RID p_arg1) { return RendererSceneRender::is_environment(p_arg1); }

	// Background
	inline void environment_set_background(RID p_arg1, RSE::EnvironmentBG p_arg2) { RendererSceneRender::environment_set_background(p_arg1, p_arg2); }
	inline void environment_set_sky(RID p_arg1, RID p_arg2) { RendererSceneRender::environment_set_sky(p_arg1, p_arg2); }
	inline void environment_set_sky_custom_fov(RID p_arg1, float p_arg2) { RendererSceneRender::environment_set_sky_custom_fov(p_arg1, p_arg2); }
	inline void environment_set_sky_orientation(RID p_arg1, const Basis& p_arg2) { RendererSceneRender::environment_set_sky_orientation(p_arg1, p_arg2); }
	inline void environment_set_bg_color(RID p_arg1, const Color& p_arg2) { RendererSceneRender::environment_set_bg_color(p_arg1, p_arg2); }
	inline void environment_set_bg_energy(RID p_arg1, float p_arg2, float p_arg3) { RendererSceneRender::environment_set_bg_energy(p_arg1, p_arg2, p_arg3); }
	inline void environment_set_canvas_max_layer(RID p_arg1, int p_arg2) { RendererSceneRender::environment_set_canvas_max_layer(p_arg1, p_arg2); }
	inline void environment_set_ambient_light(RID p_arg1, const Color& p_arg2, RSE::EnvironmentAmbientSource p_arg3, float p_arg4, float p_arg5, RSE::EnvironmentReflectionSource p_arg6) { RendererSceneRender::environment_set_ambient_light(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6); }
	inline void environment_set_camera_feed_id(RID p_arg1, int p_arg2) { RendererSceneRender::environment_set_camera_feed_id(p_arg1, p_arg2); }

	inline RSE::EnvironmentBG environment_get_background(RID p_arg1) { return RendererSceneRender::environment_get_background(p_arg1); }
	inline RID environment_get_sky(RID p_arg1) { return RendererSceneRender::environment_get_sky(p_arg1); }
	inline float environment_get_sky_custom_fov(RID p_arg1) { return RendererSceneRender::environment_get_sky_custom_fov(p_arg1); }
	inline Basis environment_get_sky_orientation(RID p_arg1) { return RendererSceneRender::environment_get_sky_orientation(p_arg1); }
	inline Color environment_get_bg_color(RID p_arg1) { return RendererSceneRender::environment_get_bg_color(p_arg1); }
	inline float environment_get_bg_energy_multiplier(RID p_arg1) { return RendererSceneRender::environment_get_bg_energy_multiplier(p_arg1); }
	inline float environment_get_bg_intensity(RID p_arg1) { return RendererSceneRender::environment_get_bg_intensity(p_arg1); }
	inline int environment_get_canvas_max_layer(RID p_arg1) { return RendererSceneRender::environment_get_canvas_max_layer(p_arg1); }
	inline RSE::EnvironmentAmbientSource environment_get_ambient_source(RID p_arg1) { return RendererSceneRender::environment_get_ambient_source(p_arg1); }
	inline Color environment_get_ambient_light(RID p_arg1) { return RendererSceneRender::environment_get_ambient_light(p_arg1); }
	inline float environment_get_ambient_light_energy(RID p_arg1) { return RendererSceneRender::environment_get_ambient_light_energy(p_arg1); }
	inline float environment_get_ambient_sky_contribution(RID p_arg1) { return RendererSceneRender::environment_get_ambient_sky_contribution(p_arg1); }
	inline RSE::EnvironmentReflectionSource environment_get_reflection_source(RID p_arg1) { return RendererSceneRender::environment_get_reflection_source(p_arg1); }

	// Tonemap
	inline void environment_set_tonemap(RID p_arg1, RSE::EnvironmentToneMapper p_arg2, float p_arg3, float p_arg4) { RendererSceneRender::environment_set_tonemap(p_arg1, p_arg2, p_arg3, p_arg4); }
	inline void environment_set_tonemap_agx_contrast(RID p_arg1, float p_arg2) { RendererSceneRender::environment_set_tonemap_agx_contrast(p_arg1, p_arg2); }
	inline RSE::EnvironmentToneMapper environment_get_tone_mapper(RID p_arg1) { return RendererSceneRender::environment_get_tone_mapper(p_arg1); }
	inline float environment_get_exposure(RID p_arg1) { return RendererSceneRender::environment_get_exposure(p_arg1); }
	inline float environment_get_white(RID p_arg1, bool p_arg2, float p_arg3) { return RendererSceneRender::environment_get_white(p_arg1, p_arg2, p_arg3); }

	// Fog
	inline void environment_set_fog(RID p_arg1, bool p_arg2, const Color& p_arg3, float p_arg4, float p_arg5, float p_arg6, float p_arg7, float p_arg8, float p_arg9, float p_arg10, RSE::EnvironmentFogMode p_arg11) { RendererSceneRender::environment_set_fog(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7, p_arg8, p_arg9, p_arg10, p_arg11); }

	inline bool environment_get_fog_enabled(RID p_arg1) { return RendererSceneRender::environment_get_fog_enabled(p_arg1); }
	inline Color environment_get_fog_light_color(RID p_arg1) { return RendererSceneRender::environment_get_fog_light_color(p_arg1); }
	inline float environment_get_fog_light_energy(RID p_arg1) { return RendererSceneRender::environment_get_fog_light_energy(p_arg1); }
	inline float environment_get_fog_sun_scatter(RID p_arg1) { return RendererSceneRender::environment_get_fog_sun_scatter(p_arg1); }
	inline float environment_get_fog_density(RID p_arg1) { return RendererSceneRender::environment_get_fog_density(p_arg1); }
	inline float environment_get_fog_sky_affect(RID p_arg1) { return RendererSceneRender::environment_get_fog_sky_affect(p_arg1); }
	inline float environment_get_fog_height(RID p_arg1) { return RendererSceneRender::environment_get_fog_height(p_arg1); }
	inline float environment_get_fog_height_density(RID p_arg1) { return RendererSceneRender::environment_get_fog_height_density(p_arg1); }
	inline float environment_get_fog_aerial_perspective(RID p_arg1) { return RendererSceneRender::environment_get_fog_aerial_perspective(p_arg1); }
	inline RSE::EnvironmentFogMode environment_get_fog_mode(RID p_arg1) { return RendererSceneRender::environment_get_fog_mode(p_arg1); }

	inline void environment_set_volumetric_fog_volume_size(int p_arg1, int p_arg2) { if (data && data->scene_render) { data->scene_render->environment_set_volumetric_fog_volume_size(p_arg1, p_arg2); } }
	inline void environment_set_volumetric_fog_filter_active(bool p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_volumetric_fog_filter_active(p_arg1); } }

	// Depth Fog
	inline void environment_set_fog_depth(RID p_arg1, float p_arg2, float p_arg3, float p_arg4) { RendererSceneRender::environment_set_fog_depth(p_arg1, p_arg2, p_arg3, p_arg4); }
	inline float environment_get_fog_depth_curve(RID p_arg1) { return RendererSceneRender::environment_get_fog_depth_curve(p_arg1); }
	inline float environment_get_fog_depth_begin(RID p_arg1) { return RendererSceneRender::environment_get_fog_depth_begin(p_arg1); }
	inline float environment_get_fog_depth_end(RID p_arg1) { return RendererSceneRender::environment_get_fog_depth_end(p_arg1); }

	// Volumentric Fog
	inline void environment_set_volumetric_fog(RID p_arg1, bool p_arg2, float p_arg3, const Color& p_arg4, const Color& p_arg5, float p_arg6, float p_arg7, float p_arg8, float p_arg9, float p_arg10, bool p_arg11, float p_arg12, float p_arg13, float p_arg14) { RendererSceneRender::environment_set_volumetric_fog(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7, p_arg8, p_arg9, p_arg10, p_arg11, p_arg12, p_arg13, p_arg14); }

	inline bool environment_get_volumetric_fog_enabled(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_enabled(p_arg1); }
	inline float environment_get_volumetric_fog_density(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_density(p_arg1); }
	inline Color environment_get_volumetric_fog_scattering(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_scattering(p_arg1); }
	inline Color environment_get_volumetric_fog_emission(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_emission(p_arg1); }
	inline float environment_get_volumetric_fog_emission_energy(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_emission_energy(p_arg1); }
	inline float environment_get_volumetric_fog_anisotropy(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_anisotropy(p_arg1); }
	inline float environment_get_volumetric_fog_length(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_length(p_arg1); }
	inline float environment_get_volumetric_fog_detail_spread(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_detail_spread(p_arg1); }
	inline float environment_get_volumetric_fog_gi_inject(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_gi_inject(p_arg1); }
	inline float environment_get_volumetric_fog_sky_affect(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_sky_affect(p_arg1); }
	inline bool environment_get_volumetric_fog_temporal_reprojection(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_temporal_reprojection(p_arg1); }
	inline float environment_get_volumetric_fog_temporal_reprojection_amount(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_temporal_reprojection_amount(p_arg1); }
	inline float environment_get_volumetric_fog_ambient_inject(RID p_arg1) { return RendererSceneRender::environment_get_volumetric_fog_ambient_inject(p_arg1); }

	// Glow
	inline void environment_set_glow(RID p_arg1, bool p_arg2, Vector<float> p_arg3, float p_arg4, float p_arg5, float p_arg6, float p_arg7, RSE::EnvironmentGlowBlendMode p_arg8, float p_arg9, float p_arg10, float p_arg11, float p_arg12, RID p_arg13) { RendererSceneRender::environment_set_glow(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7, p_arg8, p_arg9, p_arg10, p_arg11, p_arg12, p_arg13); }

	inline bool environment_get_glow_enabled(RID p_arg1) { return RendererSceneRender::environment_get_glow_enabled(p_arg1); }
	inline Vector<float> environment_get_glow_levels(RID p_arg1) { return RendererSceneRender::environment_get_glow_levels(p_arg1); }
	inline float environment_get_glow_intensity(RID p_arg1) { return RendererSceneRender::environment_get_glow_intensity(p_arg1); }
	inline float environment_get_glow_strength(RID p_arg1) { return RendererSceneRender::environment_get_glow_strength(p_arg1); }
	inline float environment_get_glow_bloom(RID p_arg1) { return RendererSceneRender::environment_get_glow_bloom(p_arg1); }
	inline float environment_get_glow_mix(RID p_arg1) { return RendererSceneRender::environment_get_glow_mix(p_arg1); }
	inline RSE::EnvironmentGlowBlendMode environment_get_glow_blend_mode(RID p_arg1) { return RendererSceneRender::environment_get_glow_blend_mode(p_arg1); }
	inline float environment_get_glow_hdr_bleed_threshold(RID p_arg1) { return RendererSceneRender::environment_get_glow_hdr_bleed_threshold(p_arg1); }
	inline float environment_get_glow_hdr_luminance_cap(RID p_arg1) { return RendererSceneRender::environment_get_glow_hdr_luminance_cap(p_arg1); }
	inline float environment_get_glow_hdr_bleed_scale(RID p_arg1) { return RendererSceneRender::environment_get_glow_hdr_bleed_scale(p_arg1); }
	inline float environment_get_glow_map_strength(RID p_arg1) { return RendererSceneRender::environment_get_glow_map_strength(p_arg1); }
	inline RID environment_get_glow_map(RID p_arg1) { return RendererSceneRender::environment_get_glow_map(p_arg1); }

	inline void environment_glow_set_use_bicubic_upscale(bool p_arg1) { if (data && data->scene_render) { data->scene_render->environment_glow_set_use_bicubic_upscale(p_arg1); } }

	// SSR
	inline void environment_set_ssr(RID p_arg1, bool p_arg2, int p_arg3, float p_arg4, float p_arg5, float p_arg6) { RendererSceneRender::environment_set_ssr(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6); }

	inline bool environment_get_ssr_enabled(RID p_arg1) { return RendererSceneRender::environment_get_ssr_enabled(p_arg1); }
	inline int environment_get_ssr_max_steps(RID p_arg1) { return RendererSceneRender::environment_get_ssr_max_steps(p_arg1); }
	inline float environment_get_ssr_fade_in(RID p_arg1) { return RendererSceneRender::environment_get_ssr_fade_in(p_arg1); }
	inline float environment_get_ssr_fade_out(RID p_arg1) { return RendererSceneRender::environment_get_ssr_fade_out(p_arg1); }
	inline float environment_get_ssr_depth_tolerance(RID p_arg1) { return RendererSceneRender::environment_get_ssr_depth_tolerance(p_arg1); }

	inline void environment_set_ssr_half_size(bool p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_ssr_half_size(p_arg1); } }
	inline void environment_set_ssr_roughness_quality(RSE::EnvironmentSSRRoughnessQuality p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_ssr_roughness_quality(p_arg1); } }

	// SSAO
	inline void environment_set_ssao(RID p_arg1, bool p_arg2, float p_arg3, float p_arg4, float p_arg5, float p_arg6, float p_arg7, float p_arg8, float p_arg9, float p_arg10) { RendererSceneRender::environment_set_ssao(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7, p_arg8, p_arg9, p_arg10); }

	inline bool environment_get_ssao_enabled(RID p_arg1) { return RendererSceneRender::environment_get_ssao_enabled(p_arg1); }
	inline float environment_get_ssao_radius(RID p_arg1) { return RendererSceneRender::environment_get_ssao_radius(p_arg1); }
	inline float environment_get_ssao_intensity(RID p_arg1) { return RendererSceneRender::environment_get_ssao_intensity(p_arg1); }
	inline float environment_get_ssao_power(RID p_arg1) { return RendererSceneRender::environment_get_ssao_power(p_arg1); }
	inline float environment_get_ssao_detail(RID p_arg1) { return RendererSceneRender::environment_get_ssao_detail(p_arg1); }
	inline float environment_get_ssao_horizon(RID p_arg1) { return RendererSceneRender::environment_get_ssao_horizon(p_arg1); }
	inline float environment_get_ssao_sharpness(RID p_arg1) { return RendererSceneRender::environment_get_ssao_sharpness(p_arg1); }
	inline float environment_get_ssao_direct_light_affect(RID p_arg1) { return RendererSceneRender::environment_get_ssao_direct_light_affect(p_arg1); }
	inline float environment_get_ssao_ao_channel_affect(RID p_arg1) { return RendererSceneRender::environment_get_ssao_ao_channel_affect(p_arg1); }

	inline void environment_set_ssao_quality(RSE::EnvironmentSSAOQuality p_arg1, bool p_arg2, float p_arg3, int p_arg4, float p_arg5, float p_arg6) { if (data && data->scene_render) { data->scene_render->environment_set_ssao_quality(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6); } }

	// SSIL
	inline void environment_set_ssil(RID p_arg1, bool p_arg2, float p_arg3, float p_arg4, float p_arg5, float p_arg6) { RendererSceneRender::environment_set_ssil(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6); }

	inline bool environment_get_ssil_enabled(RID p_arg1) { return RendererSceneRender::environment_get_ssil_enabled(p_arg1); }
	inline float environment_get_ssil_radius(RID p_arg1) { return RendererSceneRender::environment_get_ssil_radius(p_arg1); }
	inline float environment_get_ssil_intensity(RID p_arg1) { return RendererSceneRender::environment_get_ssil_intensity(p_arg1); }
	inline float environment_get_ssil_sharpness(RID p_arg1) { return RendererSceneRender::environment_get_ssil_sharpness(p_arg1); }
	inline float environment_get_ssil_normal_rejection(RID p_arg1) { return RendererSceneRender::environment_get_ssil_normal_rejection(p_arg1); }

	inline void environment_set_ssil_quality(RSE::EnvironmentSSILQuality p_arg1, bool p_arg2, float p_arg3, int p_arg4, float p_arg5, float p_arg6) { if (data && data->scene_render) { data->scene_render->environment_set_ssil_quality(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6); } }

	// SDFGI

	inline void environment_set_sdfgi(RID p_arg1, bool p_arg2, int p_arg3, float p_arg4, RSE::EnvironmentSDFGIYScale p_arg5, bool p_arg6, float p_arg7, bool p_arg8, float p_arg9, float p_arg10, float p_arg11) { RendererSceneRender::environment_set_sdfgi(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7, p_arg8, p_arg9, p_arg10, p_arg11); }

	inline bool environment_get_sdfgi_enabled(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_enabled(p_arg1); }
	inline int environment_get_sdfgi_cascades(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_cascades(p_arg1); }
	inline float environment_get_sdfgi_min_cell_size(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_min_cell_size(p_arg1); }
	inline bool environment_get_sdfgi_use_occlusion(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_use_occlusion(p_arg1); }
	inline float environment_get_sdfgi_bounce_feedback(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_bounce_feedback(p_arg1); }
	inline bool environment_get_sdfgi_read_sky_light(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_read_sky_light(p_arg1); }
	inline float environment_get_sdfgi_energy(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_energy(p_arg1); }
	inline float environment_get_sdfgi_normal_bias(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_normal_bias(p_arg1); }
	inline float environment_get_sdfgi_probe_bias(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_probe_bias(p_arg1); }
	inline RSE::EnvironmentSDFGIYScale environment_get_sdfgi_y_scale(RID p_arg1) { return RendererSceneRender::environment_get_sdfgi_y_scale(p_arg1); }

	inline void environment_set_sdfgi_ray_count(RSE::EnvironmentSDFGIRayCount p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_sdfgi_ray_count(p_arg1); } }
	inline void environment_set_sdfgi_frames_to_converge(RSE::EnvironmentSDFGIFramesToConverge p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_sdfgi_frames_to_converge(p_arg1); } }
	inline void environment_set_sdfgi_frames_to_update_light(RSE::EnvironmentSDFGIFramesToUpdateLight p_arg1) { if (data && data->scene_render) { data->scene_render->environment_set_sdfgi_frames_to_update_light(p_arg1); } }

	// Adjustment
	inline void environment_set_adjustment(RID p_arg1, bool p_arg2, float p_arg3, float p_arg4, float p_arg5, bool p_arg6, RID p_arg7) { RendererSceneRender::environment_set_adjustment(p_arg1, p_arg2, p_arg3, p_arg4, p_arg5, p_arg6, p_arg7); }

	inline bool environment_get_adjustments_enabled(RID p_arg1) { return RendererSceneRender::environment_get_adjustments_enabled(p_arg1); }
	inline float environment_get_adjustments_brightness(RID p_arg1) { return RendererSceneRender::environment_get_adjustments_brightness(p_arg1); }

	inline float environment_get_adjustments_contrast(RID p_arg1) { return RendererSceneRender::environment_get_adjustments_contrast(p_arg1); }
	inline float environment_get_adjustments_saturation(RID p_arg1) { return RendererSceneRender::environment_get_adjustments_saturation(p_arg1); }
	inline bool environment_get_use_1d_color_correction(RID p_arg1) { return RendererSceneRender::environment_get_use_1d_color_correction(p_arg1); }
	inline RID environment_get_color_correction(RID p_arg1) { return RendererSceneRender::environment_get_color_correction(p_arg1); }

	inline Ref<Image> environment_bake_panorama(RID p_arg1, bool p_arg2, const Size2i& p_arg3) { ERR_FAIL_COND_V(!data || !data->scene_render, Ref<Image>()); return data->scene_render->environment_bake_panorama(p_arg1, p_arg2, p_arg3); }

	inline void screen_space_roughness_limiter_set_active(bool p_arg1, float p_arg2, float p_arg3) { if (data && data->scene_render) { data->scene_render->screen_space_roughness_limiter_set_active(p_arg1, p_arg2, p_arg3); } }
	inline void sub_surface_scattering_set_quality(RSE::SubSurfaceScatteringQuality p_arg1) { if (data && data->scene_render) { data->scene_render->sub_surface_scattering_set_quality(p_arg1); } }
	inline void sub_surface_scattering_set_scale(float p_arg1, float p_arg2) { if (data && data->scene_render) { data->scene_render->sub_surface_scattering_set_scale(p_arg1, p_arg2); } }

	inline void positional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_arg1) { if (data && data->scene_render) { data->scene_render->positional_soft_shadow_filter_set_quality(p_arg1); } }
	inline void directional_soft_shadow_filter_set_quality(RSE::ShadowQuality p_arg1) { if (data && data->scene_render) { data->scene_render->directional_soft_shadow_filter_set_quality(p_arg1); } }

	inline void sdfgi_set_debug_probe_select(const Vector3& p_arg1, const Vector3& p_arg2) { if (data && data->scene_render) { data->scene_render->sdfgi_set_debug_probe_select(p_arg1, p_arg2); } }

	/* Render Buffers */

	inline Ref<RenderSceneBuffers> render_buffers_create() { ERR_FAIL_COND_V(!data || !data->scene_render, Ref<RenderSceneBuffers>()); return data->scene_render->render_buffers_create(); }
	inline void gi_set_use_half_resolution(bool p_arg1) { if (data && data->scene_render) { data->scene_render->gi_set_use_half_resolution(p_arg1); } }

	/* Misc */
	inline void set_debug_draw_mode(RSE::ViewportDebugDraw p_arg1) { if (data && data->scene_render) { data->scene_render->set_debug_draw_mode(p_arg1); } }

	inline void decals_set_filter(RSE::DecalFilter p_arg1) { if (data && data->scene_render) { data->scene_render->decals_set_filter(p_arg1); } }
	inline void light_projectors_set_filter(RSE::LightProjectorFilter p_arg1) { if (data && data->scene_render) { data->scene_render->light_projectors_set_filter(p_arg1); } }
	inline void lightmaps_set_bicubic_filter(bool p_arg1) { if (data && data->scene_render) { data->scene_render->lightmaps_set_bicubic_filter(p_arg1); } }
	inline void material_set_use_debanding(bool p_arg1) { if (data && data->scene_render) { data->scene_render->material_set_use_debanding(p_arg1); } }

	void update();

	bool free(RID p_rid);

	void set_scene_render(RendererSceneRender* p_scene_render);

	void update_visibility_notifiers();

	/* INTERPOLATION */

	void update_interpolation_tick(bool p_process = true);
	void update_interpolation_frame(bool p_process = true);
	void set_physics_interpolation_enabled(bool p_enabled);
} // namespace RendererSceneCull


// For testing performance improvements from the LightCuller:
// Uncomment LIGHT_CULLER_DEBUG_FLASH and it will turn the culler
// on and off every LIGHT_CULLER_DEBUG_FLASH_FREQUENCY camera prepares.
// Uncomment LIGHT_CULLER_DEBUG_LOGGING to get periodic print of the number of casters culled before / after.
// Uncomment LIGHT_CULLER_DEBUG_DIRECTIONAL_LIGHT to get periodic print of the number of casters culled for the directional light..

// #define LIGHT_CULLER_DEBUG_LOGGING
// #define LIGHT_CULLER_DEBUG_DIRECTIONAL_LIGHT
// #define LIGHT_CULLER_DEBUG_REGULAR_LIGHT
// #define LIGHT_CULLER_DEBUG_FLASH
#define LIGHT_CULLER_DEBUG_FLASH_FREQUENCY 1024
////////////////////////////////////////////////////////////////////////////////////////////////

// The code to generate the lookup table is included but commented out.
// This may be useful for debugging / regenerating the LUT in the future,
// especially if the order of planes changes.
// When this define is set, the generated lookup table will be printed to debug output.
// The generated lookup table can be copy pasted
// straight to LUT_entry_sizes and LUT_entries.
// See the referenced article for explanation.
// #define RENDERING_LIGHT_CULLER_CALCULATE_LUT

////////////////////////////////////////////////////////////////////////////////////////////////
// This define will be set automatically depending on earlier defines, you can leave this as is.
#if defined(LIGHT_CULLER_DEBUG_LOGGING) || defined(RENDERING_LIGHT_CULLER_CALCULATE_LUT)
#define RENDERING_LIGHT_CULLER_DEBUG_STRINGS
#endif

// Culls shadow casters that can't cast shadows into the camera frustum.
class RenderingLightCuller final {
public:
	RenderingLightCuller();

private:
	class LightSource {
	public:
		enum SourceType {
			ST_UNKNOWN,
			ST_DIRECTIONAL,
			ST_SPOTLIGHT,
			ST_OMNI,
			ST_AREA,
		};

		LightSource() {
			type = ST_UNKNOWN;
			angle = 0.0f;
			range = FLT_MAX;
			cascade_count = 0;
			cascade_splits[0] = cascade_splits[1] = cascade_splits[2] = 0;
			blend_splits = false;
		}

		// All in world space, culling done in world space.
		Vector3 pos;
		Vector3 dir;
		SourceType type;

		float angle; // For spotlight.
		float range;
		float width; // For area light.
		float height;
		Vector2 area_size; // For area light.

		int cascade_count;
		float cascade_splits[3]; // Max 4 cascades, which only has 3 splits.
		bool blend_splits;
	};

	// Directional lights have separate cull frustums for each cascade, so this struct is needed to specify which one to use for each cull step.
	using CullFrustumData = Pair<const Plane *, const Vector3 *>;

	// Same order as godot.
	enum PlaneOrder {
		PLANE_NEAR,
		PLANE_FAR,
		PLANE_LEFT,
		PLANE_TOP,
		PLANE_RIGHT,
		PLANE_BOTTOM,
		PLANE_TOTAL,
	};

	// Same order as godot.
	enum PointOrder {
		PT_FAR_LEFT_TOP,
		PT_FAR_LEFT_BOTTOM,
		PT_FAR_RIGHT_TOP,
		PT_FAR_RIGHT_BOTTOM,
		PT_NEAR_LEFT_TOP,
		PT_NEAR_LEFT_BOTTOM,
		PT_NEAR_RIGHT_TOP,
		PT_NEAR_RIGHT_BOTTOM,
	};

	// 6 bits, 6 planes.
	enum {
		NUM_CAM_PLANES = 6,
		NUM_CAM_POINTS = 8,
		MAX_CULL_PLANES = 17,
		LUT_SIZE = 64,
	};

public:
	// Before each pass with a different camera, you must call this so the culler can pre-create
	// the camera frustum planes and corner points in world space which are used for the culling.
	bool prepare_camera(const Transform3D &p_cam_transform, const Projection &p_cam_matrix);

	// REGULAR LIGHTS (SPOT, OMNI).
	// These are prepared then used for culling one by one, single threaded.
	// prepare_regular_light() returns false if the entire light is culled (i.e. there is no intersection between the light and the view frustum).
	bool prepare_regular_light(const RendererSceneCull::Instance &p_instance) { return _prepare_light(p_instance, -1); }

	// Cull according to the regular light planes that were setup in the previous call to prepare_regular_light.
	void cull_regular_light(PagedArray<RendererSceneCull::Instance *> &r_instance_shadow_cull_result);

	// Directional lights are prepared in advance, and can be culled multithreaded chopping and changing between
	// different directional_light_id.
	void prepare_directional_light(const RendererSceneCull::Instance *p_instance, int32_t p_directional_light_id);

	// Return false if the instance is to be culled.
	bool cull_directional_light(const RendererSceneCull::InstanceBounds &p_bound, int32_t p_directional_light_id, int32_t p_cascade);

	// Can turn on and off from the engine if desired.
	void set_caster_culling_active(bool p_active) { caster_culling_active = p_active; }
	void set_light_culling_active(bool p_active) { light_culling_active = p_active; }

private:
	struct LightCullPlanes {
		void add_cull_plane(const Plane &p);
		Plane cull_planes[MAX_CULL_PLANES];
		int num_cull_planes = 0;
#ifdef LIGHT_CULLER_DEBUG_DIRECTIONAL_LIGHT
		uint32_t rejected_count = 0;
#endif
	};

	using DirectionalCullPlanes = FixedArray<LightCullPlanes, 4>;

	bool _prepare_light(const RendererSceneCull::Instance &p_instance, int32_t p_directional_light_id = -1);

	// Avoid adding extra culling planes derived from near colinear triangles.
	// The normals derived from these will be inaccurate, and can lead to false
	// culling of objects that should be within the light volume.
	// See:
	// - issue GH-89702 "Tighter Shadow Caster Culling causes some object shadows to not render for a Frame"
	// - issue GH-89560 "Directional Shadows disappear with large Camera Z Far values at some angles"
	// - issue GH-91976 "SpotLight3D shadows exhibit flickering when moved around."
	// - PR GH-92078 which gave it the current value.
	bool _is_colinear_tri(const Vector3 &p_a, const Vector3 &p_b, const Vector3 &p_c) const {
		// Lengths of sides a, b and c.
		float la = (p_b - p_a).length();
		float lb = (p_c - p_b).length();
		float lc = (p_c - p_a).length();

		// Get longest side into lc.
		if (lb < la) {
			SWAP(la, lb);
		}
		if (lc < lb) {
			SWAP(lb, lc);
		}

		// Prevent divide by zero.
		if (lc > 0.001f) {
			// If the summed length of the smaller two
			// sides is close to the length of the longest side,
			// the points are colinear, and the triangle is near degenerate.
			float ld = ((la + lb) - lc) / lc;

			// ld will be close to zero for colinear tris.

			// Long frustums are made out of significantly stretched-out triangles,
			// so large threshold will produce large amounts of cullable but unculled meshes.
			// For example: 0.001 fails to cull cullable meshes with camera FOV of 70 and ortho shadows at ~50m at certain view angles.
			// 0.0001 fails to cull cullable meshes with camera FOV of 70 and ortho shadows at ~500m at certain view angles.
			// ...These apply less to cascades since they have large near planes in comparison to far planes, unlike ortho lights.
			// If you're reading this and the value for directional lights is still 0.001f,
			// that is fine as is and it only means GH-115176 didn't make it.
			return ld < 0.001f;
		}

		// Don't create planes from tiny triangles,
		// they won't be accurate.
		return true;
	}

	// Internal version uses LightSource.
	bool _add_light_camera_planes(LightCullPlanes &r_cull_planes, const LightSource &p_light_source, const CullFrustumData &p_cull_frustum);

	// Directional light gives parallel culling planes (as opposed to point lights).
	bool add_light_camera_planes_directional(LightCullPlanes &r_cull_planes, const LightSource &p_light_source, const CullFrustumData &p_cull_frustum);

	bool is_caster_culling_active() const { return caster_culling_active; }
	bool is_light_culling_active() const { return light_culling_active; }
	bool create_frustum_points(const Plane *p_frustum_planes, Vector3 *r_result) const;
	bool is_logging() const { return debug_count == 0; }

	Vector<Plane> frustum_planes;
	Vector3 frustum_points[NUM_CAM_POINTS];
	LocalVector<DirectionalCullPlanes> directional_cull_planes;
	Transform3D camera_transform;
	Projection camera_projection;
	LightCullPlanes regular_cull_planes;
#ifdef LIGHT_CULLER_DEBUG_REGULAR_LIGHT
	uint32_t regular_rejected_count = 0;
#endif
	bool out_of_range = false;
#ifdef RENDERING_LIGHT_CULLER_DEBUG_STRINGS
	static String plane_bitfield_to_string(unsigned int BF);
	static const char *string_planes[];
	static const char *string_points[];
#endif
	static uint8_t LUT_entry_sizes[LUT_SIZE];
	static uint8_t LUT_entries[LUT_SIZE][8];
	bool caster_culling_active = true;
	bool light_culling_active = true;
	bool is_active() const { return light_culling_active; }
	int debug_count = -1;

	// This functionality is not required in general use (and is compiled out),
	// as the lookup table can normally be hard coded
	// (provided order of planes etc does not change).
	// It is provided for debugging / future maintenance.
#ifdef RENDERING_LIGHT_CULLER_CALCULATE_LUT
	void get_neighbouring_planes(PlaneOrder p_plane, PlaneOrder r_neigh_planes[4]) const;
	void get_corners_of_planes(PlaneOrder p_plane_a, PlaneOrder p_plane_b, PointOrder r_points[2]) const;
	void create_LUT();
	void compact_LUT_entry(uint32_t p_entry_id);
	void debug_print_LUT();
	void debug_print_LUT_as_table();
	void add_LUT(int p_plane_0, int p_plane_1, PointOrder p_pts[2]);
	void add_LUT_entry(uint32_t p_entry_id, PointOrder p_pts[2]);
	String debug_string_LUT_entry(const LocalVector<uint8_t> &p_entry, bool p_pair = false);
	String string_LUT_entry(const LocalVector<uint8_t> &p_entry);

	// Contains a list of points for each combination of plane facing directions.
	LocalVector<uint8_t> _calculated_LUT[LUT_SIZE];
#endif
};


#endif // !VOLTAIRE_GAME_MODULE



