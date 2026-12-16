/**************************************************************************/
/*  rendering_forward_rd.cc                                               */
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
#define VOLTAIRE_BACKEND_DRIVERS 1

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
// RenderSceneBuffersRD & RenderSceneDataRD
// ---------------------------------------------------------------------------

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
void RenderSceneBuffersRD::ensure_mfx(RendererRD::SpatialUpscaler* p_effect)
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

	RendererRD::SpatialUpscaler::CreateParams params(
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


// ---------------------------------------------------------------------------
// RendererRD::Utilities
// ---------------------------------------------------------------------------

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


// ---------------------------------------------------------------------------
// RenderForwardClustered
// ---------------------------------------------------------------------------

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
		draw_list, tuple_get<8>(*p_params), RENDER_PASS_UNIFORM_SET);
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
		push_constant.uv_offset = Math::make_half_float(tuple_get<10>(*p_params).y) << 16;
		push_constant.uv_offset |= Math::make_half_float(tuple_get<10>(*p_params).x);
	}
	else {
		push_constant.uv_offset = 0;
	}

	bool should_request_redraw = false;

	for (uint32_t i = p_from_element; i < p_to_element; i++) {
		const GeometryInstanceSurfaceDataCache* surf = tuple_get<0>(*p_params)[i];
		const RenderElementInfo& element_info = tuple_get<1>(*p_params)[i];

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

		push_constant.base_index = i + tuple_get<14>(*p_params);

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
				if (tuple_get<3>(*p_params)) {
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
			tuple_get<16>(*p_params);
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
				tuple_get<15>(*p_params));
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
				tuple_get<7>(*p_params) > 1
					? SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_MULTIVIEW
					: SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS;
		} break;
		case PASS_MODE_SHADOW_DP: {
			ERR_FAIL_COND_MSG(
				tuple_get<7>(*p_params) > 1, "Multiview not supported for shadow DP pass");
			pipeline_key.version = SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_DP;
		} break;
		case PASS_MODE_DEPTH_NORMAL_ROUGHNESS: {
			pipeline_key.version =
				tuple_get<7>(*p_params) > 1
					? SceneShaderForwardClustered::
						  PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_MULTIVIEW
					: SceneShaderForwardClustered::
						  PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS;
		} break;
		case PASS_MODE_DEPTH_NORMAL_ROUGHNESS_VOXEL_GI: {
			pipeline_key.version =
				tuple_get<7>(*p_params) > 1
					? SceneShaderForwardClustered::
						  PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI_MULTIVIEW
					: SceneShaderForwardClustered::
						  PIPELINE_VERSION_DEPTH_PASS_WITH_NORMAL_AND_ROUGHNESS_AND_VOXEL_GI;
		} break;
		case PASS_MODE_DEPTH_MATERIAL: {
			ERR_FAIL_COND_MSG(
				tuple_get<7>(*p_params) > 1, "Multiview not supported for material pass");
			pipeline_key.version =
				SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_WITH_MATERIAL;
		} break;
		case PASS_MODE_SDF: {
			// Note, SDF is prepared in world space, this shouldn't be a multiview buffer even when
			// stereoscopic rendering is used.
			ERR_FAIL_COND_MSG(tuple_get<7>(*p_params) > 1, "Multiview not supported for SDF pass");
			pipeline_key.version =
				SceneShaderForwardClustered::PIPELINE_VERSION_DEPTH_PASS_WITH_SDF;
		} break;
		}

		pipeline_key.framebuffer_format_id = framebuffer_format;
		pipeline_key.wireframe = tuple_get<9>(*p_params);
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

			uint32_t instance_count = (surf->owner->base_flags & INSTANCE_DATA_FLAG_MULTIMESH)
				? surf->owner->instance_count
				: (surf->owner->instance_count > 1 ? surf->owner->instance_count : uint32_t(element_info >> 32));
			if (surf->flags & GeometryInstanceSurfaceDataCache::FLAG_USES_PARTICLE_TRAILS) {
				instance_count /= surf->owner->trail_steps;
			}

			bool indirect = bool(surf->owner->base_flags & INSTANCE_DATA_FLAG_MULTIMESH_INDIRECT);

			if (emulate_point_size) {
				if (indirect) {
					WARN_PRINT("Indirect draws are not supported when emulating point size.");
				}
				if (instance_count > 0) {
					RD::draw_list_draw(draw_list, false,
						RendererRD::MeshStorage::mesh_surface_get_vertex_count(mesh_surface), instance_count * 6);
				}
			}
			else if (indirect) {
				RD::draw_list_draw_indirect(draw_list, index_array_rd.is_valid(),
					RendererRD::MeshStorage::_multimesh_get_command_buffer_rd_rid(surf->owner->data->base),
					surf->surface_index * sizeof(uint32_t) *
						RendererRD::MeshStorage::INDIRECT_MULTIMESH_COMMAND_STRIDE,
					1, 0);
			}
			else if (instance_count > 0) {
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

	switch (tuple_get<4>(*p_params)) {
#define VALID_FLAG_COMBINATION(f)                                                                  \
	case f: {                                                                                      \
		_render_list_template<PASS_MODE_COLOR, f>(                                                 \
			p_draw_list, p_framebuffer_Format, p_params, p_from_element, p_to_element);            \
	} break;

	case PASS_MODE_COLOR: {
		switch (tuple_get<5>(*p_params)) {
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
			ERR_FAIL_MSG("Invalid color pass flag combination " + itos(tuple_get<5>(*p_params)));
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
		if (tuple_get<0>(*(p_render_data->sdfgi_update_data))) {
			sdfgi->render_static_lights(p_render_data, rb,
				tuple_get<1>(*(p_render_data->sdfgi_update_data)),
				tuple_get<2>(*(p_render_data->sdfgi_update_data)),
				tuple_get<3>(*(p_render_data->sdfgi_update_data)));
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
		tuple_get<0>(settings) = size;
		tuple_get<1>(settings) = RendererSceneRenderRD::data->time;
		tuple_get<2>(settings) =
			RendererSceneRenderRD::is_using_radiance_octmap_array();
		tuple_get<3>(settings) =
			RendererRD::LightStorage::get_max_cluster_elements();
		tuple_get<4>(settings) =
			RendererSceneRenderRD::get_volumetric_fog_filter_active();

		tuple_get<5>(settings) = data->shadow_sampler;
		tuple_get<7>(settings) =
			RendererRD::LightStorage::owns_shadow_atlas(p_shadow_atlas)
				? RendererRD::LightStorage::shadow_atlas_get_texture(
					  p_shadow_atlas)
				: RID();
		tuple_get<6>(settings) = rbgi->get_voxel_gi_buffer();
		tuple_get<8>(settings) =
			RendererRD::LightStorage::get_omni_light_buffer();
		tuple_get<9>(settings) =
			RendererRD::LightStorage::get_spot_light_buffer();
		tuple_get<10>(settings) =
			RendererRD::LightStorage::get_area_light_buffer();
		tuple_get<11>(settings) =
			RendererRD::TextureStorage::area_light_atlas_get_texture();
		tuple_get<12>(settings) =
			RendererRD::LightStorage::directional_shadow_get_texture();
		tuple_get<13>(settings) =
			RendererRD::LightStorage::get_directional_light_buffer();

		tuple_get<14>(settings) = fog;
		tuple_get<15>(settings) = rb_data->cluster_builder;
		tuple_get<17>(settings) = rbgi;
		tuple_get<16>(settings) = sdfgi;
		tuple_get<18>(settings) = p_environment;
		tuple_get<19>(settings) = &RendererSceneRenderRD::data->sky;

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
				tuple_get<0>(params) = rb_data->get_fsr2_context();
				tuple_get<1>(params) = rb->get_internal_size();
				tuple_get<13>(params) = CLAMP(1.0f - (rb->get_fsr_sharpness() / 2.0f), 0.0f, 1.0f);
				tuple_get<2>(params) = rb->get_internal_texture(v);
				tuple_get<3>(params) = rb->get_depth_texture(v);
				tuple_get<4>(params) = rb->get_velocity_buffer(false, v);
				tuple_get<5>(params) = rb->get_internal_texture_reactive(v);
				tuple_get<6>(params) = exposure;
				tuple_get<7>(params) = rb->get_upscaled_texture(v);
				tuple_get<8>(params) = p_render_data->scene_data->z_near;
				tuple_get<9>(params) = p_render_data->scene_data->z_far;
				tuple_get<10>(params) = fovy;
				tuple_get<11>(params) = jitter;
				tuple_get<12>(params) = float(RendererSceneRenderRD::data->time_step);
				tuple_get<14>(params) =
					false; // FIXME: The engine does not provide a way to reset the accumulation.

				Projection correction;
				correction.set_depth_correction(true, true, false);

				const Projection& prev_proj = p_render_data->scene_data->prev_cam_projection;
				const Projection& cur_proj = p_render_data->scene_data->cam_projection;
				const Transform3D& prev_transform = p_render_data->scene_data->prev_cam_transform;
				const Transform3D& cur_transform = p_render_data->scene_data->cam_transform;
				tuple_get<15>(params) = (correction * prev_proj) * prev_transform.affine_inverse() *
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
				tuple_get<0>(params) = rb->get_internal_texture(v);
				tuple_get<1>(params) = rb->get_depth_texture(v);
				tuple_get<2>(params) = rb->get_velocity_buffer(false, v);
				tuple_get<3>(params) = exposure;
				tuple_get<4>(params) = rb->get_upscaled_texture(v);
				tuple_get<5>(params) = jitter;
				tuple_get<6>(params) = reset;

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

#undef VALID_FLAG_COMBINATION
#undef FADE_ALPHA_PASS_THRESHOLD
#undef PRELOAD_PIPELINES_ON_SURFACE_CACHE_CONSTRUCTION
