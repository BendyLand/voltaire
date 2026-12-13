/**************************************************************************/
/*  core_image_string.cpp                                                 */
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

#ifndef DISABLE_DEPRECATED

static Image::CompressProfile _astc_format_to_compress_profile(Image::ASTCFormat p_format)
{
	switch (p_format) {
	case Image::ASTC_FORMAT_4x4:
		return Image::COMPRESS_PROFILE_MAX_QUALITY;
	case Image::ASTC_FORMAT_8x8:
		return Image::COMPRESS_PROFILE_MAX_COMPRESSION;
	default:
		return Image::COMPRESS_PROFILE_AUTOMATIC;
	}
}

Error Image::_compress_bind_compat_115003(
	CompressMode p_mode, CompressSource p_source, ASTCFormat p_format)
{
	return compress(p_mode, p_source, _astc_format_to_compress_profile(p_format));
}

Error Image::_compress_from_channels_bind_compat_115003(
	CompressMode p_mode, UsedChannels p_channels, ASTCFormat p_format)
{
	return compress_from_channels(p_mode, p_channels, _astc_format_to_compress_profile(p_format));
}

Vector<uint8_t> Image::_save_exr_to_buffer_bind_compat_117800(bool p_grayscale) const
{
	return save_exr_to_buffer(p_grayscale);
}

Error Image::_save_exr_bind_compat_117800(const String& p_path, bool p_grayscale) const
{
	return save_exr(p_path, p_grayscale);
}

void Image::_bind_compatibility_methods() {}

#endif // DISABLE_DEPRECATED

const char* Image::format_names[Image::FORMAT_MAX] = {
	"Lum8",
	"LumAlpha8",
	"Red8",
	"RedGreen",
	"RGB8",
	"RGBA8",
	"RGBA4444",
	"RGBA5551", // Actually RGB565, kept as RGBA5551 for compatibility.
	"RFloat",
	"RGFloat",
	"RGBFloat",
	"RGBAFloat",
	"RHalf",
	"RGHalf",
	"RGBHalf",
	"RGBAHalf",
	"RGBE9995",
	"DXT1 RGB8",
	"DXT3 RGBA8",
	"DXT5 RGBA8",
	"RGTC Red8",
	"RGTC RedGreen8",
	"BPTC_RGBA",
	"BPTC_RGBF",
	"BPTC_RGBFU",
	"ETC",
	"ETC2_R11",
	"ETC2_R11S",
	"ETC2_RG11",
	"ETC2_RG11S",
	"ETC2_RGB8",
	"ETC2_RGBA8",
	"ETC2_RGB8A1",
	"ETC2_RA_AS_RG",
	"FORMAT_DXT5_RA_AS_RG",
	"ASTC_4x4",
	"ASTC_4x4_HDR",
	"ASTC_8x8",
	"ASTC_8x8_HDR",
	"R16",
	"RG16",
	"RGB16",
	"RGBA16",
	"R16Int",
	"RG16Int",
	"RGB16Int",
	"RGBA16Int",
	"ASTC_6x6",
	"ASTC_6x6_HDR",
};

// External VRAM compression function pointers.

void (*Image::_image_compress_bc_func)(Image*, Image::UsedChannels) = nullptr;
void (*Image::_image_compress_bptc_func)(Image*, Image::UsedChannels, Image::BPTCFormat) = nullptr;
void (*Image::_image_compress_etc1_func)(Image*) = nullptr;
void (*Image::_image_compress_etc2_func)(Image*, Image::UsedChannels) = nullptr;
void (*Image::_image_compress_astc_func)(
	Image*, Image::UsedChannels, Image::CompressProfile) = nullptr;

Error (*Image::_image_compress_bptc_rd_func)(
	Image*, Image::UsedChannels, Image::BPTCFormat) = nullptr;
Error (*Image::_image_compress_bc_rd_func)(Image*, Image::UsedChannels) = nullptr;

// External VRAM decompression function pointers.

void (*Image::_image_decompress_bc)(Image*) = nullptr;
void (*Image::_image_decompress_bptc)(Image*) = nullptr;
void (*Image::_image_decompress_etc1)(Image*) = nullptr;
void (*Image::_image_decompress_etc2)(Image*) = nullptr;
void (*Image::_image_decompress_astc)(Image*) = nullptr;

// External packer function pointers.

Vector<uint8_t> (*Image::webp_lossy_packer)(const Ref<Image>&, float) = nullptr;
Vector<uint8_t> (*Image::webp_lossless_packer)(const Ref<Image>&) = nullptr;
Vector<uint8_t> (*Image::png_packer)(const Ref<Image>&) = nullptr;
Vector<uint8_t> (*Image::basis_universal_packer)(
	const Ref<Image>&, Image::UsedChannels, const BasisUniversalPackerParams&) = nullptr;

Ref<Image> (*Image::webp_unpacker)(const Vector<uint8_t>&) = nullptr;
Ref<Image> (*Image::png_unpacker)(const Vector<uint8_t>&) = nullptr;
Ref<Image> (*Image::basis_universal_unpacker)(const Vector<uint8_t>&) = nullptr;
Ref<Image> (*Image::basis_universal_unpacker_ptr)(const uint8_t*, int) = nullptr;

void Image::_put_pixelb(
	int p_x, int p_y, uint32_t p_pixel_size, uint8_t* p_data, const uint8_t* p_pixel)
{
	uint32_t ofs = (p_y * width + p_x) * p_pixel_size;
	memcpy(p_data + ofs, p_pixel, p_pixel_size);
}

void Image::_get_pixelb(
	int p_x, int p_y, uint32_t p_pixel_size, const uint8_t* p_data, uint8_t* p_pixel)
{
	uint32_t ofs = (p_y * width + p_x) * p_pixel_size;
	memcpy(p_pixel, p_data + ofs, p_pixel_size);
}

int Image::get_format_pixel_size(Format p_format)
{
	switch (p_format) {
	case FORMAT_L8:
		return 1;
	case FORMAT_LA8:
		return 2;
	case FORMAT_R8:
		return 1;
	case FORMAT_RG8:
		return 2;
	case FORMAT_RGB8:
		return 3;
	case FORMAT_RGBA8:
		return 4;
	case FORMAT_RGBA4444:
		return 2;
	case FORMAT_RGB565:
		return 2;
	case FORMAT_RF:
		return 4;
	case FORMAT_RGF:
		return 8;
	case FORMAT_RGBF:
		return 12;
	case FORMAT_RGBAF:
		return 16;
	case FORMAT_RH:
		return 2;
	case FORMAT_RGH:
		return 4;
	case FORMAT_RGBH:
		return 6;
	case FORMAT_RGBAH:
		return 8;
	case FORMAT_RGBE9995:
		return 4;
	case FORMAT_DXT1:
		return 1;
	case FORMAT_DXT3:
		return 1;
	case FORMAT_DXT5:
		return 1;
	case FORMAT_RGTC_R:
		return 1;
	case FORMAT_RGTC_RG:
		return 1;
	case FORMAT_BPTC_RGBA:
		return 1;
	case FORMAT_BPTC_RGBF:
		return 1;
	case FORMAT_BPTC_RGBFU:
		return 1;
	case FORMAT_ETC:
		return 1;
	case FORMAT_ETC2_R11:
		return 1;
	case FORMAT_ETC2_R11S:
		return 1;
	case FORMAT_ETC2_RG11:
		return 1;
	case FORMAT_ETC2_RG11S:
		return 1;
	case FORMAT_ETC2_RGB8:
		return 1;
	case FORMAT_ETC2_RGBA8:
		return 1;
	case FORMAT_ETC2_RGB8A1:
		return 1;
	case FORMAT_ETC2_RA_AS_RG:
		return 1;
	case FORMAT_DXT5_RA_AS_RG:
		return 1;
	case FORMAT_ASTC_4x4:
		return 1;
	case FORMAT_ASTC_4x4_HDR:
		return 1;
	case FORMAT_ASTC_6x6:
		return 1;
	case FORMAT_ASTC_6x6_HDR:
		return 1;
	case FORMAT_ASTC_8x8:
		return 1;
	case FORMAT_ASTC_8x8_HDR:
		return 1;
	case FORMAT_R16:
		return 2;
	case FORMAT_RG16:
		return 4;
	case FORMAT_RGB16:
		return 6;
	case FORMAT_RGBA16:
		return 8;
	case FORMAT_R16I:
		return 2;
	case FORMAT_RG16I:
		return 4;
	case FORMAT_RGB16I:
		return 6;
	case FORMAT_RGBA16I:
		return 8;
	case FORMAT_MAX: {
	}
	}
	return 0;
}

uint64_t Image::get_format_pixels_shifted(Format p_format, uint64_t p_pixels)
{
	switch (p_format) {
	case FORMAT_ASTC_8x8:
	case FORMAT_ASTC_8x8_HDR:
		return p_pixels >> 2;
	case FORMAT_ASTC_6x6:
	case FORMAT_ASTC_6x6_HDR:
		return (p_pixels * 4) / 9;
	case FORMAT_DXT1:
	case FORMAT_RGTC_R:
	case FORMAT_ETC:
	case FORMAT_ETC2_R11:
	case FORMAT_ETC2_R11S:
	case FORMAT_ETC2_RGB8:
	case FORMAT_ETC2_RGB8A1:
		return p_pixels >> 1;
	default:
		return p_pixels;
	}
}

void Image::get_format_min_pixel_size(Format p_format, int& r_w, int& r_h)
{
	switch (p_format) {
	case FORMAT_DXT1:
	case FORMAT_DXT3:
	case FORMAT_DXT5:
	case FORMAT_RGTC_R:
	case FORMAT_RGTC_RG: {
		r_w = 4;
		r_h = 4;
	} break;
	case FORMAT_ETC: {
		r_w = 4;
		r_h = 4;
	} break;
	case FORMAT_BPTC_RGBA:
	case FORMAT_BPTC_RGBF:
	case FORMAT_BPTC_RGBFU: {
		r_w = 4;
		r_h = 4;
	} break;
	case FORMAT_ETC2_R11:
	case FORMAT_ETC2_R11S:
	case FORMAT_ETC2_RG11:
	case FORMAT_ETC2_RG11S:
	case FORMAT_ETC2_RGB8:
	case FORMAT_ETC2_RGBA8:
	case FORMAT_ETC2_RGB8A1:
	case FORMAT_ETC2_RA_AS_RG:
	case FORMAT_DXT5_RA_AS_RG: {
		r_w = 4;
		r_h = 4;
	} break;
	case FORMAT_ASTC_4x4:
	case FORMAT_ASTC_4x4_HDR: {
		r_w = 4;
		r_h = 4;
	} break;
	case FORMAT_ASTC_6x6:
	case FORMAT_ASTC_6x6_HDR: {
		r_w = 6;
		r_h = 6;
	} break;
	case FORMAT_ASTC_8x8:
	case FORMAT_ASTC_8x8_HDR: {
		r_w = 8;
		r_h = 8;
	} break;
	default: {
		r_w = 1;
		r_h = 1;
	} break;
	}
}

int Image::get_format_block_size(Format p_format)
{
	switch (p_format) {
	case FORMAT_DXT1:
	case FORMAT_DXT3:
	case FORMAT_DXT5:
	case FORMAT_RGTC_R:
	case FORMAT_RGTC_RG: {
		return 4;
	}
	case FORMAT_ETC: {
		return 4;
	}
	case FORMAT_BPTC_RGBA:
	case FORMAT_BPTC_RGBF:
	case FORMAT_BPTC_RGBFU: {
		return 4;
	}
	case FORMAT_ETC2_R11:
	case FORMAT_ETC2_R11S:
	case FORMAT_ETC2_RG11:
	case FORMAT_ETC2_RG11S:
	case FORMAT_ETC2_RGB8:
	case FORMAT_ETC2_RGBA8:
	case FORMAT_ETC2_RGB8A1:
	case FORMAT_ETC2_RA_AS_RG:
	case FORMAT_DXT5_RA_AS_RG: {
		return 4;
	}
	case FORMAT_ASTC_4x4:
	case FORMAT_ASTC_4x4_HDR: {
		return 4;
	}
	case FORMAT_ASTC_6x6:
	case FORMAT_ASTC_6x6_HDR: {
		return 6;
	}
	case FORMAT_ASTC_8x8:
	case FORMAT_ASTC_8x8_HDR: {
		return 8;
	}
	default: {
	}
	}

	return 1;
}

void Image::_get_mipmap_offset_and_size(
	int p_mipmap, int64_t& r_offset, int& r_width, int& r_height) const
{
	int w = width;
	int h = height;
	int64_t ofs = 0;

	int pixel_size = get_format_pixel_size(format);
	int block = get_format_block_size(format);
	int minw, minh;
	get_format_min_pixel_size(format, minw, minh);

	for (int i = 0; i < p_mipmap; i++) {
		int bw = w % block != 0 ? w + (block - w % block) : w;
		int bh = h % block != 0 ? h + (block - h % block) : h;

		int64_t s = bw * bh;

		s *= pixel_size;
		s = get_format_pixels_shifted(format, s);
		ofs += s;
		w = MAX(minw, w >> 1);
		h = MAX(minh, h >> 1);
	}

	r_offset = ofs;
	r_width = w;
	r_height = h;
}

int64_t Image::get_mipmap_offset(int p_mipmap) const
{
	ERR_FAIL_INDEX_V(p_mipmap, get_mipmap_count() + 1, -1);

	int64_t ofs;
	int w, h;
	_get_mipmap_offset_and_size(p_mipmap, ofs, w, h);
	return ofs;
}

void Image::get_mipmap_offset_and_size(int p_mipmap, int64_t& r_ofs, int64_t& r_size) const
{
	int64_t ofs;
	int w, h;
	_get_mipmap_offset_and_size(p_mipmap, ofs, w, h);
	int64_t ofs2;
	_get_mipmap_offset_and_size(p_mipmap + 1, ofs2, w, h);
	r_ofs = ofs;
	r_size = ofs2 - ofs;
}

void Image::get_mipmap_offset_size_and_dimensions(
	int p_mipmap, int64_t& r_ofs, int64_t& r_size, int& p_w, int& p_h) const
{
	int64_t ofs;
	_get_mipmap_offset_and_size(p_mipmap, ofs, p_w, p_h);
	int64_t ofs2;
	int w2, h2;
	_get_mipmap_offset_and_size(p_mipmap + 1, ofs2, w2, h2);
	r_ofs = ofs;
	r_size = ofs2 - ofs;
}

Image::Image3DValidateError Image::validate_3d_image(Image::Format p_format, int p_width,
	int p_height, int p_depth, bool p_mipmaps, const Vector<Ref<Image>>& p_images)
{
	int w = p_width;
	int h = p_height;
	int d = p_depth;

	int arr_ofs = 0;

	while (true) {
		for (int i = 0; i < d; i++) {
			int idx = i + arr_ofs;
			if (idx >= p_images.size()) {
				return VALIDATE_3D_ERR_MISSING_IMAGES;
			}
			if (p_images[idx].is_null() || p_images[idx]->is_empty()) {
				return VALIDATE_3D_ERR_IMAGE_EMPTY;
			}
			if (p_images[idx]->get_format() != p_format) {
				return VALIDATE_3D_ERR_IMAGE_FORMAT_MISMATCH;
			}
			if (p_images[idx]->get_width() != w || p_images[idx]->get_height() != h) {
				return VALIDATE_3D_ERR_IMAGE_SIZE_MISMATCH;
			}
			if (p_images[idx]->has_mipmaps()) {
				return VALIDATE_3D_ERR_IMAGE_HAS_MIPMAPS;
			}
		}

		arr_ofs += d;

		if (!p_mipmaps) {
			break;
		}

		if (w == 1 && h == 1 && d == 1) {
			break;
		}

		w = MAX(1, w >> 1);
		h = MAX(1, h >> 1);
		d = MAX(1, d >> 1);
	}

	if (arr_ofs != p_images.size()) {
		return VALIDATE_3D_ERR_EXTRA_IMAGES;
	}

	return VALIDATE_3D_OK;
}

String Image::get_3d_image_validation_error_text(Image3DValidateError p_error)
{
	switch (p_error) {
	case VALIDATE_3D_OK: {
		return "Ok";
	} break;
	case VALIDATE_3D_ERR_IMAGE_EMPTY: {
		return "Empty Image found";
	} break;
	case VALIDATE_3D_ERR_MISSING_IMAGES: {
		return "Missing Images";
	} break;
	case VALIDATE_3D_ERR_EXTRA_IMAGES: {
		return "Too many Images";
	} break;
	case VALIDATE_3D_ERR_IMAGE_SIZE_MISMATCH: {
		return "Image size mismatch";
	} break;
	case VALIDATE_3D_ERR_IMAGE_FORMAT_MISMATCH: {
		return "Image format mismatch";
	} break;
	case VALIDATE_3D_ERR_IMAGE_HAS_MIPMAPS: {
		return "Image has included mipmaps";
	} break;
	}
	return String();
}

int Image::get_width() const { return width; }

int Image::get_height() const { return height; }

Size2i Image::get_size() const { return Size2i(width, height); }

bool Image::has_mipmaps() const { return mipmaps; }

int Image::get_mipmap_count() const
{
	if (mipmaps) {
		return get_image_required_mipmaps(width, height, format);
	}
	else {
		return 0;
	}
}

// Using template generates perfectly optimized code due to constant expression reduction and unused
// variable removal present in all compilers.
template <uint32_t read_bytes, bool read_alpha, uint32_t write_bytes, bool write_alpha,
	bool read_gray, bool write_gray>
static void _convert(int p_width, int p_height, const uint8_t* p_src, uint8_t* p_dst)
{
	constexpr uint32_t max_bytes = MAX(read_bytes, write_bytes);

	for (int y = 0; y < p_height; y++) {
		for (int x = 0; x < p_width; x++) {
			const uint8_t* rofs = &p_src[((y * p_width) + x) * (read_bytes + (read_alpha ? 1 : 0))];
			uint8_t* wofs = &p_dst[((y * p_width) + x) * (write_bytes + (write_alpha ? 1 : 0))];

			uint8_t rgba[4] = {0, 0, 0, 255};

			if constexpr (read_gray) {
				rgba[0] = rofs[0];
				rgba[1] = rofs[0];
				rgba[2] = rofs[0];
			}
			else {
				for (uint32_t i = 0; i < max_bytes; i++) {
					rgba[i] = (i < read_bytes) ? rofs[i] : 0;
				}
			}

			if constexpr (read_alpha || write_alpha) {
				rgba[3] = read_alpha ? rofs[read_bytes] : 255;
			}

			if constexpr (write_gray) {
				// REC.709
				const uint8_t luminance =
					(13938U * rgba[0] + 46869U * rgba[1] + 4729U * rgba[2] + 32768U) >> 16U;
				wofs[0] = luminance;
			}
			else {
				for (uint32_t i = 0; i < write_bytes; i++) {
					wofs[i] = rgba[i];
				}
			}

			if constexpr (write_alpha) {
				wofs[write_bytes] = rgba[3];
			}
		}
	}
}

template <typename T, uint32_t read_channels, uint32_t write_channels, T def_zero, T def_one>
static void _convert_fast(int p_width, int p_height, const T* p_src, T* p_dst)
{
	uint32_t dst_count = 0;
	uint32_t src_count = 0;

	const int resolution = p_width * p_height;

	for (int i = 0; i < resolution; i++) {
		memcpy(
			p_dst + dst_count, p_src + src_count, MIN(read_channels, write_channels) * sizeof(T));

		if constexpr (write_channels > read_channels) {
			const T def_value[4] = {def_zero, def_zero, def_zero, def_one};
			memcpy(p_dst + dst_count + read_channels, &def_value[read_channels],
				(write_channels - read_channels) * sizeof(T));
		}

		dst_count += write_channels;
		src_count += read_channels;
	}
}

static bool _are_formats_compatible(Image::Format p_format0, Image::Format p_format1)
{
	if (p_format0 <= Image::FORMAT_RGBA8 && p_format1 <= Image::FORMAT_RGBA8) {
		return true;
	}
	else if (p_format0 <= Image::FORMAT_RGBAH && p_format0 >= Image::FORMAT_RH &&
			   p_format1 <= Image::FORMAT_RGBAH && p_format1 >= Image::FORMAT_RH) {
		return true;
	}
	else if (p_format0 <= Image::FORMAT_RGBAF && p_format0 >= Image::FORMAT_RF &&
			   p_format1 <= Image::FORMAT_RGBAF && p_format1 >= Image::FORMAT_RF) {
		return true;
	}

	return false;
}

void Image::convert(Format p_new_format)
{
	ERR_FAIL_INDEX_MSG(p_new_format, FORMAT_MAX,
		vformat("The Image format specified (%d) is out of range. See Image's Format enum.",
			p_new_format));
	ERR_FAIL_COND_MSG(
		Image::is_format_compressed(format) || Image::is_format_compressed(p_new_format),
		"Cannot convert to (or from) compressed formats. Use compress() and decompress() instead.");

	if (data.is_empty() || p_new_format == format) {
		return;
	}

	// Includes the main image.
	const int mipmap_count = get_mipmap_count() + 1;

	if (!_are_formats_compatible(format, p_new_format)) {
		// Use put/set pixel which is slower but works with non-byte formats.
		Image new_img(width, height, mipmaps, p_new_format);

		for (int mip = 0; mip < mipmap_count; mip++) {
			int64_t src_mip_ofs, dst_mip_ofs;
			int w, h;
			_get_mipmap_offset_and_size(mip, src_mip_ofs, w, h);
			new_img._get_mipmap_offset_and_size(mip, dst_mip_ofs, w, h);

			uint8_t* dst_mip_ptr = new_img.ptrw() + dst_mip_ofs;
			const uint8_t* src_mip_ptr = ptr() + src_mip_ofs;

			for (int y = 0; y < h; y++) {
				for (int x = 0; x < w; x++) {
					uint32_t mip_ofs = y * w + x;
					new_img._set_color_at_ofs(
						dst_mip_ptr, mip_ofs, _get_color_at_ofs(src_mip_ptr, mip_ofs));
				}
			}
		}

		_copy_internals_from(new_img);
		return;
	}

	// Convert the formats in an optimized way by removing/adding color channels if necessary.
	Image new_img(width, height, mipmaps, p_new_format);

	const int conversion_type = format | p_new_format << 8;

	for (int mip = 0; mip < mipmap_count; mip++) {
		int64_t mip_offset = 0;
		int64_t mip_size = 0;
		int mip_width = 0;
		int mip_height = 0;
		get_mipmap_offset_size_and_dimensions(mip, mip_offset, mip_size, mip_width, mip_height);

		const uint8_t* rptr = data.ptr() + mip_offset;
		uint8_t* wptr = new_img.data.ptrw() + new_img.get_mipmap_offset(mip);

		switch (conversion_type) {
		case FORMAT_L8 | (FORMAT_LA8 << 8):
			_convert<1, false, 1, true, true, true>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_L8 | (FORMAT_R8 << 8):
			_convert<1, false, 1, false, true, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_L8 | (FORMAT_RG8 << 8):
			_convert<1, false, 2, false, true, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_L8 | (FORMAT_RGB8 << 8):
			_convert<1, false, 3, false, true, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_L8 | (FORMAT_RGBA8 << 8):
			_convert<1, false, 3, true, true, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_LA8 | (FORMAT_L8 << 8):
			_convert<1, true, 1, false, true, true>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_LA8 | (FORMAT_R8 << 8):
			_convert<1, true, 1, false, true, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_LA8 | (FORMAT_RG8 << 8):
			_convert<1, true, 2, false, true, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_LA8 | (FORMAT_RGB8 << 8):
			_convert<1, true, 3, false, true, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_LA8 | (FORMAT_RGBA8 << 8):
			_convert<1, true, 3, true, true, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_R8 | (FORMAT_L8 << 8):
			_convert<1, false, 1, false, false, true>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_R8 | (FORMAT_LA8 << 8):
			_convert<1, false, 1, true, false, true>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_R8 | (FORMAT_RG8 << 8):
			_convert<1, false, 2, false, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_R8 | (FORMAT_RGB8 << 8):
			_convert<1, false, 3, false, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_R8 | (FORMAT_RGBA8 << 8):
			_convert<1, false, 3, true, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RG8 | (FORMAT_L8 << 8):
			_convert<2, false, 1, false, false, true>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RG8 | (FORMAT_LA8 << 8):
			_convert<2, false, 1, true, false, true>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RG8 | (FORMAT_R8 << 8):
			_convert<2, false, 1, false, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RG8 | (FORMAT_RGB8 << 8):
			_convert<2, false, 3, false, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RG8 | (FORMAT_RGBA8 << 8):
			_convert<2, false, 3, true, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RGB8 | (FORMAT_L8 << 8):
			_convert<3, false, 1, false, false, true>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RGB8 | (FORMAT_LA8 << 8):
			_convert<3, false, 1, true, false, true>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RGB8 | (FORMAT_R8 << 8):
			_convert<3, false, 1, false, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RGB8 | (FORMAT_RG8 << 8):
			_convert<3, false, 2, false, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RGB8 | (FORMAT_RGBA8 << 8):
			_convert<3, false, 3, true, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RGBA8 | (FORMAT_L8 << 8):
			_convert<3, true, 1, false, false, true>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RGBA8 | (FORMAT_LA8 << 8):
			_convert<3, true, 1, true, false, true>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RGBA8 | (FORMAT_R8 << 8):
			_convert<3, true, 1, false, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RGBA8 | (FORMAT_RG8 << 8):
			_convert<3, true, 2, false, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RGBA8 | (FORMAT_RGB8 << 8):
			_convert<3, true, 3, false, false, false>(mip_width, mip_height, rptr, wptr);
			break;
		case FORMAT_RH | (FORMAT_RGH << 8):
			_convert_fast<uint16_t, 1, 2, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RH | (FORMAT_RGBH << 8):
			_convert_fast<uint16_t, 1, 3, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RH | (FORMAT_RGBAH << 8):
			_convert_fast<uint16_t, 1, 4, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGH | (FORMAT_RH << 8):
			_convert_fast<uint16_t, 2, 1, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGH | (FORMAT_RGBH << 8):
			_convert_fast<uint16_t, 2, 3, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGH | (FORMAT_RGBAH << 8):
			_convert_fast<uint16_t, 2, 4, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBH | (FORMAT_RH << 8):
			_convert_fast<uint16_t, 3, 1, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBH | (FORMAT_RGH << 8):
			_convert_fast<uint16_t, 3, 2, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBH | (FORMAT_RGBAH << 8):
			_convert_fast<uint16_t, 3, 4, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBAH | (FORMAT_RH << 8):
			_convert_fast<uint16_t, 4, 1, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBAH | (FORMAT_RGH << 8):
			_convert_fast<uint16_t, 4, 2, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBAH | (FORMAT_RGBH << 8):
			_convert_fast<uint16_t, 4, 3, 0x0000, 0x3C00>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RF | (FORMAT_RGF << 8):
			_convert_fast<uint32_t, 1, 2, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RF | (FORMAT_RGBF << 8):
			_convert_fast<uint32_t, 1, 3, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RF | (FORMAT_RGBAF << 8):
			_convert_fast<uint32_t, 1, 4, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RGF | (FORMAT_RF << 8):
			_convert_fast<uint32_t, 2, 1, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RGF | (FORMAT_RGBF << 8):
			_convert_fast<uint32_t, 2, 3, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RGF | (FORMAT_RGBAF << 8):
			_convert_fast<uint32_t, 2, 4, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RGBF | (FORMAT_RF << 8):
			_convert_fast<uint32_t, 3, 1, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RGBF | (FORMAT_RGF << 8):
			_convert_fast<uint32_t, 3, 2, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RGBF | (FORMAT_RGBAF << 8):
			_convert_fast<uint32_t, 3, 4, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RGBAF | (FORMAT_RF << 8):
			_convert_fast<uint32_t, 4, 1, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RGBAF | (FORMAT_RGF << 8):
			_convert_fast<uint32_t, 4, 2, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_RGBAF | (FORMAT_RGBF << 8):
			_convert_fast<uint32_t, 4, 3, 0x00000000, 0x3F800000>(
				mip_width, mip_height, (const uint32_t*)rptr, (uint32_t*)wptr);
			break;
		case FORMAT_R16 | (FORMAT_RG16 << 8):
			_convert_fast<uint16_t, 1, 2, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_R16 | (FORMAT_RGB16 << 8):
			_convert_fast<uint16_t, 1, 3, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_R16 | (FORMAT_RGBA16 << 8):
			_convert_fast<uint16_t, 1, 4, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RG16 | (FORMAT_R16 << 8):
			_convert_fast<uint16_t, 2, 1, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RG16 | (FORMAT_RGB16 << 8):
			_convert_fast<uint16_t, 2, 3, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RG16 | (FORMAT_RGBA16 << 8):
			_convert_fast<uint16_t, 2, 4, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGB16 | (FORMAT_R16 << 8):
			_convert_fast<uint16_t, 3, 1, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGB16 | (FORMAT_RG16 << 8):
			_convert_fast<uint16_t, 3, 2, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGB16 | (FORMAT_RGBA16 << 8):
			_convert_fast<uint16_t, 3, 4, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBA16 | (FORMAT_R16 << 8):
			_convert_fast<uint16_t, 4, 1, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBA16 | (FORMAT_RG16 << 8):
			_convert_fast<uint16_t, 4, 2, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBA16 | (FORMAT_RGB16 << 8):
			_convert_fast<uint16_t, 4, 3, 0x0000, 0xFFFF>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_R16I | (FORMAT_RG16I << 8):
			_convert_fast<uint16_t, 1, 2, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_R16I | (FORMAT_RGB16I << 8):
			_convert_fast<uint16_t, 1, 3, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_R16I | (FORMAT_RGBA16I << 8):
			_convert_fast<uint16_t, 1, 4, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RG16I | (FORMAT_R16I << 8):
			_convert_fast<uint16_t, 2, 1, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RG16I | (FORMAT_RGB16I << 8):
			_convert_fast<uint16_t, 2, 3, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RG16I | (FORMAT_RGBA16I << 8):
			_convert_fast<uint16_t, 2, 4, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGB16I | (FORMAT_R16I << 8):
			_convert_fast<uint16_t, 3, 1, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGB16I | (FORMAT_RG16I << 8):
			_convert_fast<uint16_t, 3, 2, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGB16I | (FORMAT_RGBA16I << 8):
			_convert_fast<uint16_t, 3, 4, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBA16I | (FORMAT_R16I << 8):
			_convert_fast<uint16_t, 4, 1, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBA16I | (FORMAT_RG16I << 8):
			_convert_fast<uint16_t, 4, 2, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		case FORMAT_RGBA16I | (FORMAT_RGB16I << 8):
			_convert_fast<uint16_t, 4, 3, 0x0000, 0x0001>(
				mip_width, mip_height, (const uint16_t*)rptr, (uint16_t*)wptr);
			break;
		}
	}

	_copy_internals_from(new_img);
}

Image::Format Image::get_format() const { return format; }

enum ImageScaleType
{
	IMAGE_SCALING_INT,
	IMAGE_SCALING_FLOAT,
};

static double _bicubic_interp_kernel(double p_x)
{
	p_x = Math::abs(p_x);

	double bc = 0;

	if (p_x <= 1) {
		bc = (1.5 * p_x - 2.5) * p_x * p_x + 1;
	}
	else if (p_x < 2) {
		bc = ((-0.5 * p_x + 2.5) * p_x - 4) * p_x + 2;
	}

	return bc;
}

template <int CC, typename T, ImageScaleType TYPE>
static void _scale_cubic(const uint8_t* __restrict p_src, uint8_t* __restrict p_dst,
	uint32_t p_src_width, uint32_t p_src_height, uint32_t p_dst_width, uint32_t p_dst_height)
{
	// get source image size
	int width = p_src_width;
	int height = p_src_height;
	double xfac = (double)width / p_dst_width;
	double yfac = (double)height / p_dst_height;
	// coordinates of source points and coefficients
	double ox, oy, dx, dy;
	int ox1, oy1, ox2, oy2;
	// destination pixel values
	// width and height decreased by 1
	int ymax = height - 1;
	int xmax = width - 1;
	// temporary pointer

	for (uint32_t y = 0; y < p_dst_height; y++) {
		// Y coordinates
		oy = (double)(y + 0.5) * yfac - 0.5;
		oy1 = (int)oy;
		dy = oy - (double)oy1;

		for (uint32_t x = 0; x < p_dst_width; x++) {
			// X coordinates
			ox = (double)(x + 0.5) * xfac - 0.5;
			ox1 = (int)ox;
			dx = ox - (double)ox1;

			// initial pixel value

			T* __restrict dst = ((T*)p_dst) + (y * p_dst_width + x) * CC;

			double color[CC] = {};

			for (int n = -1; n < 3; n++) {
				// get Y coefficient
				[[maybe_unused]] double k1 = _bicubic_interp_kernel(dy - (double)n);

				oy2 = oy1 + n;
				if (oy2 < 0) {
					oy2 = 0;
				}
				if (oy2 > ymax) {
					oy2 = ymax;
				}

				for (int m = -1; m < 3; m++) {
					// get X coefficient
					[[maybe_unused]] double k2 = k1 * _bicubic_interp_kernel((double)m - dx);

					ox2 = ox1 + m;
					if (ox2 < 0) {
						ox2 = 0;
					}
					if (ox2 > xmax) {
						ox2 = xmax;
					}

					// get pixel of original image
					const T* __restrict p = ((T*)p_src) + (oy2 * p_src_width + ox2) * CC;

					for (int i = 0; i < CC; i++) {
						if constexpr (sizeof(T) == 2 && TYPE == IMAGE_SCALING_FLOAT) { // half float
							color[i] = Math::half_to_float(p[i]);
						}
						else {
							color[i] += p[i] * k2;
						}
					}
				}
			}

			for (int i = 0; i < CC; i++) {
				if constexpr (sizeof(T) == 1) { // byte
					dst[i] = CLAMP(Math::fast_ftoi(color[i]), 0, 255);
				}
				else if constexpr (sizeof(T) == 2) {
					if constexpr (TYPE == IMAGE_SCALING_FLOAT) {
						dst[i] = Math::make_half_float(color[i]); // half float
					}
					else {
						dst[i] = CLAMP(Math::fast_ftoi(color[i]), 0, 65535); // uint16
					}
				}
				else {
					dst[i] = color[i];
				}
			}
		}
	}
}

template <int CC, typename T, ImageScaleType TYPE>
static void _scale_bilinear(const uint8_t* __restrict p_src, uint8_t* __restrict p_dst,
	uint32_t p_src_width, uint32_t p_src_height, uint32_t p_dst_width, uint32_t p_dst_height)
{
	constexpr uint32_t FRAC_BITS = 8;
	constexpr uint32_t FRAC_LEN = (1 << FRAC_BITS);
	constexpr uint32_t FRAC_HALF = (FRAC_LEN >> 1);
	constexpr uint32_t FRAC_MASK = FRAC_LEN - 1;

	for (uint32_t i = 0; i < p_dst_height; i++) {
		// Add 0.5 in order to interpolate based on pixel center
		uint32_t src_yofs_up_fp = (i + 0.5) * p_src_height * FRAC_LEN / p_dst_height;
		// Calculate nearest src pixel center above current, and truncate to get y index
		uint32_t src_yofs_up =
			src_yofs_up_fp >= FRAC_HALF ? (src_yofs_up_fp - FRAC_HALF) >> FRAC_BITS : 0;
		uint32_t src_yofs_down = (src_yofs_up_fp + FRAC_HALF) >> FRAC_BITS;
		if (src_yofs_down >= p_src_height) {
			src_yofs_down = p_src_height - 1;
		}
		// Calculate distance to pixel center of src_yofs_up
		uint32_t src_yofs_frac = src_yofs_up_fp & FRAC_MASK;
		src_yofs_frac =
			src_yofs_frac >= FRAC_HALF ? src_yofs_frac - FRAC_HALF : src_yofs_frac + FRAC_HALF;

		uint32_t y_ofs_up = src_yofs_up * p_src_width * CC;
		uint32_t y_ofs_down = src_yofs_down * p_src_width * CC;

		for (uint32_t j = 0; j < p_dst_width; j++) {
			uint32_t src_xofs_left_fp = (j + 0.5) * p_src_width * FRAC_LEN / p_dst_width;
			uint32_t src_xofs_left =
				src_xofs_left_fp >= FRAC_HALF ? (src_xofs_left_fp - FRAC_HALF) >> FRAC_BITS : 0;
			uint32_t src_xofs_right = (src_xofs_left_fp + FRAC_HALF) >> FRAC_BITS;
			if (src_xofs_right >= p_src_width) {
				src_xofs_right = p_src_width - 1;
			}
			uint32_t src_xofs_frac = src_xofs_left_fp & FRAC_MASK;
			src_xofs_frac =
				src_xofs_frac >= FRAC_HALF ? src_xofs_frac - FRAC_HALF : src_xofs_frac + FRAC_HALF;

			src_xofs_left *= CC;
			src_xofs_right *= CC;

			for (uint32_t l = 0; l < CC; l++) {
				if constexpr (sizeof(T) == 1) { // uint8
					uint32_t p00 = p_src[y_ofs_up + src_xofs_left + l] << FRAC_BITS;
					uint32_t p10 = p_src[y_ofs_up + src_xofs_right + l] << FRAC_BITS;
					uint32_t p01 = p_src[y_ofs_down + src_xofs_left + l] << FRAC_BITS;
					uint32_t p11 = p_src[y_ofs_down + src_xofs_right + l] << FRAC_BITS;

					uint32_t interp_up = p00 + (((p10 - p00) * src_xofs_frac) >> FRAC_BITS);
					uint32_t interp_down = p01 + (((p11 - p01) * src_xofs_frac) >> FRAC_BITS);
					uint32_t interp =
						interp_up + (((interp_down - interp_up) * src_yofs_frac) >> FRAC_BITS);
					interp >>= FRAC_BITS;
					p_dst[i * p_dst_width * CC + j * CC + l] = uint8_t(interp);
				}
				else if constexpr (sizeof(T) == 2) {
					if constexpr (TYPE == IMAGE_SCALING_FLOAT) { // half float
						float xofs_frac = float(src_xofs_frac) / (1 << FRAC_BITS);
						float yofs_frac = float(src_yofs_frac) / (1 << FRAC_BITS);
						const T* src = ((const T*)p_src);
						T* dst = ((T*)p_dst);

						float p00 = Math::half_to_float(src[y_ofs_up + src_xofs_left + l]);
						float p10 = Math::half_to_float(src[y_ofs_up + src_xofs_right + l]);
						float p01 = Math::half_to_float(src[y_ofs_down + src_xofs_left + l]);
						float p11 = Math::half_to_float(src[y_ofs_down + src_xofs_right + l]);

						float interp_up = p00 + (p10 - p00) * xofs_frac;
						float interp_down = p01 + (p11 - p01) * xofs_frac;
						float interp = interp_up + ((interp_down - interp_up) * yofs_frac);

						dst[i * p_dst_width * CC + j * CC + l] = Math::make_half_float(interp);
					}
					else { // uint16
						float xofs_frac = float(src_xofs_frac) / (1 << FRAC_BITS);
						float yofs_frac = float(src_yofs_frac) / (1 << FRAC_BITS);
						const T* src = ((const T*)p_src);
						T* dst = ((T*)p_dst);

						float p00 = src[y_ofs_up + src_xofs_left + l];
						float p10 = src[y_ofs_up + src_xofs_right + l];
						float p01 = src[y_ofs_down + src_xofs_left + l];
						float p11 = src[y_ofs_down + src_xofs_right + l];

						float interp_up = p00 + (p10 - p00) * xofs_frac;
						float interp_down = p01 + (p11 - p01) * xofs_frac;
						float interp = interp_up + ((interp_down - interp_up) * yofs_frac);

						dst[i * p_dst_width * CC + j * CC + l] = uint16_t(interp);
					}
				}
				else if constexpr (sizeof(T) == 4) { // float

					float xofs_frac = float(src_xofs_frac) / (1 << FRAC_BITS);
					float yofs_frac = float(src_yofs_frac) / (1 << FRAC_BITS);
					const T* src = ((const T*)p_src);
					T* dst = ((T*)p_dst);

					float p00 = src[y_ofs_up + src_xofs_left + l];
					float p10 = src[y_ofs_up + src_xofs_right + l];
					float p01 = src[y_ofs_down + src_xofs_left + l];
					float p11 = src[y_ofs_down + src_xofs_right + l];

					float interp_up = p00 + (p10 - p00) * xofs_frac;
					float interp_down = p01 + (p11 - p01) * xofs_frac;
					float interp = interp_up + ((interp_down - interp_up) * yofs_frac);

					dst[i * p_dst_width * CC + j * CC + l] = interp;
				}
			}
		}
	}
}

template <int CC, typename T>
static void _scale_nearest(const uint8_t* __restrict p_src, uint8_t* __restrict p_dst,
	uint32_t p_src_width, uint32_t p_src_height, uint32_t p_dst_width, uint32_t p_dst_height)
{
	for (uint32_t i = 0; i < p_dst_height; i++) {
		uint32_t src_yofs = (i + 0.5) * p_src_height / p_dst_height;
		uint32_t y_ofs = src_yofs * p_src_width * CC;

		for (uint32_t j = 0; j < p_dst_width; j++) {
			uint32_t src_xofs = (j + 0.5) * p_src_width / p_dst_width;
			src_xofs *= CC;

			for (uint32_t l = 0; l < CC; l++) {
				const T* src = ((const T*)p_src);
				T* dst = ((T*)p_dst);

				T p = src[y_ofs + src_xofs + l];
				dst[i * p_dst_width * CC + j * CC + l] = p;
			}
		}
	}
}

#define LANCZOS_TYPE 3

static float _lanczos(float p_x)
{
	return Math::abs(p_x) >= LANCZOS_TYPE ? 0 : Math::sincn(p_x) * Math::sincn(p_x / LANCZOS_TYPE);
}

template <int CC, typename T, ImageScaleType TYPE>
static void _scale_lanczos(const uint8_t* __restrict p_src, uint8_t* __restrict p_dst,
	uint32_t p_src_width, uint32_t p_src_height, uint32_t p_dst_width, uint32_t p_dst_height)
{
	int32_t src_width = p_src_width;
	int32_t src_height = p_src_height;
	int32_t dst_height = p_dst_height;
	int32_t dst_width = p_dst_width;

	uint32_t buffer_size = src_height * dst_width * CC;
	float* buffer = memnew_arr(float, buffer_size); // Store the first pass in a buffer

	{ // FIRST PASS (horizontal)

		float x_scale = float(src_width) / float(dst_width);

		float scale_factor = MAX(x_scale, 1); // A larger kernel is required only when downscaling
		int32_t half_kernel = LANCZOS_TYPE * scale_factor;

		float* kernel = memnew_arr(float, half_kernel * 2);

		for (int32_t buffer_x = 0; buffer_x < dst_width; buffer_x++) {
			// The corresponding point on the source image
			float src_x =
				(buffer_x + 0.5f) * x_scale; // Offset by 0.5 so it uses the pixel's center
			int32_t start_x = MAX(0, int32_t(src_x) - half_kernel + 1);
			int32_t end_x = MIN(src_width - 1, int32_t(src_x) + half_kernel);

			// Create the kernel used by all the pixels of the column
			for (int32_t target_x = start_x; target_x <= end_x; target_x++) {
				kernel[target_x - start_x] = _lanczos((target_x + 0.5f - src_x) / scale_factor);
			}

			for (int32_t buffer_y = 0; buffer_y < src_height; buffer_y++) {
				float pixel[CC] = {0};
				float weight = 0;

				for (int32_t target_x = start_x; target_x <= end_x; target_x++) {
					float lanczos_val = kernel[target_x - start_x];
					weight += lanczos_val;

					const T* __restrict src_data =
						((const T*)p_src) + (buffer_y * src_width + target_x) * CC;

					for (uint32_t i = 0; i < CC; i++) {
						if constexpr (sizeof(T) == 2 && TYPE == IMAGE_SCALING_FLOAT) { // half float
							pixel[i] += Math::half_to_float(src_data[i]) * lanczos_val;
						}
						else {
							pixel[i] += src_data[i] * lanczos_val;
						}
					}
				}

				float* dst_data = ((float*)buffer) + (buffer_y * dst_width + buffer_x) * CC;

				for (uint32_t i = 0; i < CC; i++) {
					dst_data[i] = pixel[i] / weight; // Normalize the sum of all the samples
				}
			}
		}

		memdelete_arr(kernel);
	} // End of first pass

	{ // SECOND PASS (vertical + result)

		float y_scale = float(src_height) / float(dst_height);

		float scale_factor = MAX(y_scale, 1);
		int32_t half_kernel = LANCZOS_TYPE * scale_factor;

		float* kernel = memnew_arr(float, half_kernel * 2);

		for (int32_t dst_y = 0; dst_y < dst_height; dst_y++) {
			float buffer_y = (dst_y + 0.5f) * y_scale;
			int32_t start_y = MAX(0, int32_t(buffer_y) - half_kernel + 1);
			int32_t end_y = MIN(src_height - 1, int32_t(buffer_y) + half_kernel);

			for (int32_t target_y = start_y; target_y <= end_y; target_y++) {
				kernel[target_y - start_y] = _lanczos((target_y + 0.5f - buffer_y) / scale_factor);
			}

			for (int32_t dst_x = 0; dst_x < dst_width; dst_x++) {
				float pixel[CC] = {0};
				float weight = 0;

				for (int32_t target_y = start_y; target_y <= end_y; target_y++) {
					float lanczos_val = kernel[target_y - start_y];
					weight += lanczos_val;

					float* buffer_data = ((float*)buffer) + (target_y * dst_width + dst_x) * CC;

					for (uint32_t i = 0; i < CC; i++) {
						pixel[i] += buffer_data[i] * lanczos_val;
					}
				}

				T* dst_data = ((T*)p_dst) + (dst_y * dst_width + dst_x) * CC;

				for (uint32_t i = 0; i < CC; i++) {
					pixel[i] /= weight;

					if constexpr (sizeof(T) == 1) { // byte
						dst_data[i] = CLAMP(Math::fast_ftoi(pixel[i]), 0, 255);
					}
					else if constexpr (sizeof(T) == 2) {
						if constexpr (TYPE == IMAGE_SCALING_FLOAT) { // half float
							dst_data[i] = Math::make_half_float(pixel[i]);
						}
						else { // uint16
							dst_data[i] = CLAMP(Math::fast_ftoi(pixel[i]), 0, 65535);
						}

					}
					else { // float
						dst_data[i] = pixel[i];
					}
				}
			}
		}

		memdelete_arr(kernel);
	} // End of second pass

	memdelete_arr(buffer);
}

static void _overlay(const uint8_t* __restrict p_src, uint8_t* __restrict p_dst, float p_alpha,
	uint32_t p_width, uint32_t p_height, uint32_t p_pixel_size)
{
	uint16_t alpha = MIN((uint16_t)(p_alpha * 256.0f), 256);

	for (uint32_t i = 0; i < p_width * p_height * p_pixel_size; i++) {
		p_dst[i] = (p_dst[i] * (256 - alpha) + p_src[i] * alpha) >> 8;
	}
}

bool Image::is_size_po2() const
{
	return Math::is_power_of_2(width) && Math::is_power_of_2(height);
}

void Image::resize_to_po2(bool p_square, Interpolation p_interpolation)
{
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot resize in compressed image formats.");

	int w = Math::next_power_of_2((uint32_t)width);
	int h = Math::next_power_of_2((uint32_t)height);
	if (p_square) {
		w = h = MAX(w, h);
	}

	if (w == width && h == height) {
		if (!p_square || w == h) {
			return; // nothing to do
		}
	}

	resize(w, h, p_interpolation);
}

void Image::resize(int p_width, int p_height, Interpolation p_interpolation)
{
	ERR_FAIL_COND_MSG(
		data.is_empty(), "Cannot resize image before creating it, use set_data() first.");
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot resize in compressed image formats.");
	ERR_FAIL_COND_MSG(p_width <= 0, "Image width must be greater than 0.");
	ERR_FAIL_COND_MSG(p_height <= 0, "Image height must be greater than 0.");
	ERR_FAIL_COND_MSG(
		p_width > MAX_WIDTH, vformat("Image width cannot be greater than %d pixels.", MAX_WIDTH));
	ERR_FAIL_COND_MSG(p_height > MAX_HEIGHT,
		vformat("Image height cannot be greater than %d pixels.", MAX_HEIGHT));
	ERR_FAIL_COND_MSG(p_width * p_height > MAX_PIXELS,
		vformat("Too many pixels for image, maximum is %d pixels.", MAX_PIXELS));

	if (p_width == width && p_height == height) {
		return;
	}

	// Convert the image to 'standard' RGB(A) formats that may be resized.
	Format original_format = format;
	if (original_format == FORMAT_RGB565 || original_format == FORMAT_RGBA4444) {
		convert(FORMAT_RGBA8);
	}
	else if (original_format == FORMAT_RGBE9995) {
		convert(FORMAT_RGBH);
	}

	Image dst(p_width, p_height, false, format);

	// Setup mipmap-aware scaling
	bool mipmap_aware =
		p_interpolation == INTERPOLATE_TRILINEAR /* || p_interpolation == INTERPOLATE_TRICUBIC */;

	Image dst2;
	int mip1 = 0;
	int mip2 = 0;
	float mip1_weight = 0;
	if (mipmap_aware) {
		float avg_scale = ((float)p_width / width + (float)p_height / height) * 0.5f;
		if (avg_scale >= 1.0f) {
			mipmap_aware = false;
		}
		else {
			float level = Math::log(1.0f / avg_scale) / Math::log(2.0f);
			mip1 = CLAMP((int)Math::floor(level), 0, get_mipmap_count());
			mip2 = CLAMP((int)Math::ceil(level), 0, get_mipmap_count());
			mip1_weight = 1.0f - (level - mip1);
		}
	}
	bool interpolate_mipmaps = mipmap_aware && mip1 != mip2;
	if (interpolate_mipmaps) {
		dst2.initialize_data(p_width, p_height, false, format);
	}

	bool had_mipmaps = mipmaps;
	if (interpolate_mipmaps && !had_mipmaps) {
		generate_mipmaps();
	}
	// --

	const uint8_t* r = data.ptr();
	const unsigned char* r_ptr = r;

	uint8_t* w = dst.data.ptrw();
	unsigned char* w_ptr = w;

	switch (p_interpolation) {
	case INTERPOLATE_NEAREST: {
		if (format >= FORMAT_L8 && format <= FORMAT_RGBA8) {
			switch (get_format_pixel_size(format)) {
			case 1:
				_scale_nearest<1, uint8_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 2:
				_scale_nearest<2, uint8_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 3:
				_scale_nearest<3, uint8_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 4:
				_scale_nearest<4, uint8_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}
		else if (format >= FORMAT_RF && format <= FORMAT_RGBAF) {
			switch (get_format_pixel_size(format)) {
			case 4:
				_scale_nearest<1, float>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 8:
				_scale_nearest<2, float>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 12:
				_scale_nearest<3, float>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 16:
				_scale_nearest<4, float>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}

		}
		else if (format >= FORMAT_RH && format <= FORMAT_RGBAH) {
			switch (get_format_pixel_size(format)) {
			case 2:
				_scale_nearest<1, uint16_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 4:
				_scale_nearest<2, uint16_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 6:
				_scale_nearest<3, uint16_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 8:
				_scale_nearest<4, uint16_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}
		else if (format >= FORMAT_R16 && format <= FORMAT_RGBA16I) {
			switch (get_format_pixel_size(format)) {
			case 2:
				_scale_nearest<1, uint16_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 4:
				_scale_nearest<2, uint16_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 6:
				_scale_nearest<3, uint16_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 8:
				_scale_nearest<4, uint16_t>(r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}

	} break;
	case INTERPOLATE_BILINEAR:
	case INTERPOLATE_TRILINEAR: {
		for (int i = 0; i < 2; ++i) {
			int src_width;
			int src_height;
			const unsigned char* src_ptr;

			if (!mipmap_aware) {
				if (i == 0) {
					// Standard behavior
					src_width = width;
					src_height = height;
					src_ptr = r_ptr;
				}
				else {
					// No need for a second iteration
					break;
				}
			}
			else {
				if (i == 0) {
					// Read from the first mipmap that will be interpolated
					// (if both levels are the same, we will not interpolate, but at least we'll
					// sample from the right level)
					int64_t offs;
					_get_mipmap_offset_and_size(mip1, offs, src_width, src_height);
					src_ptr = r_ptr + offs;
				}
				else if (!interpolate_mipmaps) {
					// No need generate a second image
					break;
				}
				else {
					// Switch to read from the second mipmap that will be interpolated
					int64_t offs;
					_get_mipmap_offset_and_size(mip2, offs, src_width, src_height);
					src_ptr = r_ptr + offs;
					// Switch to write to the second destination image
					w = dst2.data.ptrw();
					w_ptr = w;
				}
			}

			if (format >= FORMAT_L8 && format <= FORMAT_RGBA8) {
				switch (get_format_pixel_size(format)) {
				case 1:
					_scale_bilinear<1, uint8_t, IMAGE_SCALING_INT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 2:
					_scale_bilinear<2, uint8_t, IMAGE_SCALING_INT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 3:
					_scale_bilinear<3, uint8_t, IMAGE_SCALING_INT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 4:
					_scale_bilinear<4, uint8_t, IMAGE_SCALING_INT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				}
			}
			else if (format >= FORMAT_RF && format <= FORMAT_RGBAF) {
				switch (get_format_pixel_size(format)) {
				case 4:
					_scale_bilinear<1, float, IMAGE_SCALING_FLOAT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 8:
					_scale_bilinear<2, float, IMAGE_SCALING_FLOAT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 12:
					_scale_bilinear<3, float, IMAGE_SCALING_FLOAT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 16:
					_scale_bilinear<4, float, IMAGE_SCALING_FLOAT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				}
			}
			else if (format >= FORMAT_RH && format <= FORMAT_RGBAH) {
				switch (get_format_pixel_size(format)) {
				case 2:
					_scale_bilinear<1, uint16_t, IMAGE_SCALING_FLOAT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 4:
					_scale_bilinear<2, uint16_t, IMAGE_SCALING_FLOAT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 6:
					_scale_bilinear<3, uint16_t, IMAGE_SCALING_FLOAT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 8:
					_scale_bilinear<4, uint16_t, IMAGE_SCALING_FLOAT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				}
			}
			else if (format >= FORMAT_R16 && format <= FORMAT_RGBA16I) {
				switch (get_format_pixel_size(format)) {
				case 2:
					_scale_bilinear<1, uint16_t, IMAGE_SCALING_INT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 4:
					_scale_bilinear<2, uint16_t, IMAGE_SCALING_INT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 6:
					_scale_bilinear<3, uint16_t, IMAGE_SCALING_INT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				case 8:
					_scale_bilinear<4, uint16_t, IMAGE_SCALING_INT>(
						src_ptr, w_ptr, src_width, src_height, p_width, p_height);
					break;
				}
			}
		}

		if (interpolate_mipmaps) {
			// Switch to read again from the first scaled mipmap to overlay it over the second
			r = dst.data.ptr();
			_overlay(r, w, mip1_weight, p_width, p_height, get_format_pixel_size(format));
		}

	} break;
	case INTERPOLATE_CUBIC: {
		if (format >= FORMAT_L8 && format <= FORMAT_RGBA8) {
			switch (get_format_pixel_size(format)) {
			case 1:
				_scale_cubic<1, uint8_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 2:
				_scale_cubic<2, uint8_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 3:
				_scale_cubic<3, uint8_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 4:
				_scale_cubic<4, uint8_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}
		else if (format >= FORMAT_RF && format <= FORMAT_RGBAF) {
			switch (get_format_pixel_size(format)) {
			case 4:
				_scale_cubic<1, float, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 8:
				_scale_cubic<2, float, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 12:
				_scale_cubic<3, float, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 16:
				_scale_cubic<4, float, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}
		else if (format >= FORMAT_RH && format <= FORMAT_RGBAH) {
			switch (get_format_pixel_size(format)) {
			case 2:
				_scale_cubic<1, uint16_t, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 4:
				_scale_cubic<2, uint16_t, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 6:
				_scale_cubic<3, uint16_t, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 8:
				_scale_cubic<4, uint16_t, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}
		else if (format >= FORMAT_R16 && format <= FORMAT_RGBA16I) {
			switch (get_format_pixel_size(format)) {
			case 2:
				_scale_cubic<1, uint16_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 4:
				_scale_cubic<2, uint16_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 6:
				_scale_cubic<3, uint16_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 8:
				_scale_cubic<4, uint16_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}
	} break;
	case INTERPOLATE_LANCZOS: {
		if (format >= FORMAT_L8 && format <= FORMAT_RGBA8) {
			switch (get_format_pixel_size(format)) {
			case 1:
				_scale_lanczos<1, uint8_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 2:
				_scale_lanczos<2, uint8_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 3:
				_scale_lanczos<3, uint8_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 4:
				_scale_lanczos<4, uint8_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}
		else if (format >= FORMAT_RF && format <= FORMAT_RGBAF) {
			switch (get_format_pixel_size(format)) {
			case 4:
				_scale_lanczos<1, float, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 8:
				_scale_lanczos<2, float, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 12:
				_scale_lanczos<3, float, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 16:
				_scale_lanczos<4, float, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}
		else if (format >= FORMAT_RH && format <= FORMAT_RGBAH) {
			switch (get_format_pixel_size(format)) {
			case 2:
				_scale_lanczos<1, uint16_t, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 4:
				_scale_lanczos<2, uint16_t, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 6:
				_scale_lanczos<3, uint16_t, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 8:
				_scale_lanczos<4, uint16_t, IMAGE_SCALING_FLOAT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}
		else if (format >= FORMAT_R16 && format <= FORMAT_RGBA16I) {
			switch (get_format_pixel_size(format)) {
			case 2:
				_scale_lanczos<1, uint16_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 4:
				_scale_lanczos<2, uint16_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 6:
				_scale_lanczos<3, uint16_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			case 8:
				_scale_lanczos<4, uint16_t, IMAGE_SCALING_INT>(
					r_ptr, w_ptr, width, height, p_width, p_height);
				break;
			}
		}
	} break;
	}

	if (interpolate_mipmaps) {
		dst._copy_internals_from(dst2);
	}

	if (had_mipmaps) {
		dst.generate_mipmaps();
	}

	_copy_internals_from(dst);

	// Reconvert the image to its original format.
	if (original_format != format) {
		convert(original_format);
	}
}

void Image::crop_from_point(int p_x, int p_y, int p_width, int p_height)
{
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot crop in compressed image formats.");
	ERR_FAIL_COND_MSG(p_x < 0, "Start x position cannot be smaller than 0.");
	ERR_FAIL_COND_MSG(p_y < 0, "Start y position cannot be smaller than 0.");
	ERR_FAIL_COND_MSG(p_width <= 0, "Width of image must be greater than 0.");
	ERR_FAIL_COND_MSG(p_height <= 0, "Height of image must be greater than 0.");
	ERR_FAIL_COND_MSG(
		p_x + p_width > MAX_WIDTH, vformat("End x position cannot be greater than %d.", MAX_WIDTH));
	ERR_FAIL_COND_MSG(p_y + p_height > MAX_HEIGHT,
		vformat("End y position cannot be greater than %d.", MAX_HEIGHT));

	/* to save memory, cropping should be done in-place, however, since this function
	   will most likely either not be used much, or in critical areas, for now it won't, because
	   it's a waste of time. */

	if (p_width == width && p_height == height && p_x == 0 && p_y == 0) {
		return;
	}

	uint8_t pdata[16]; // largest is 16
	uint32_t pixel_size = get_format_pixel_size(format);

	Image dst(p_width, p_height, false, format);

	{
		const uint8_t* r = data.ptr();
		uint8_t* w = dst.data.ptrw();

		int m_h = p_y + p_height;
		int m_w = p_x + p_width;
		for (int y = p_y; y < m_h; y++) {
			for (int x = p_x; x < m_w; x++) {
				if ((x >= width || y >= height)) {
					for (uint32_t i = 0; i < pixel_size; i++) {
						pdata[i] = 0;
					}
				}
				else {
					_get_pixelb(x, y, pixel_size, r, pdata);
				}

				dst._put_pixelb(x - p_x, y - p_y, pixel_size, w, pdata);
			}
		}
	}

	if (has_mipmaps()) {
		dst.generate_mipmaps();
	}
	_copy_internals_from(dst);
}

void Image::crop(int p_width, int p_height) { crop_from_point(0, 0, p_width, p_height); }

void Image::rotate_90(ClockDirection p_direction)
{
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot rotate in compressed image formats.");
	ERR_FAIL_COND_MSG(width <= 0,
		vformat("The Image width specified (%d pixels) must be greater than 0 pixels.", width));
	ERR_FAIL_COND_MSG(height <= 0,
		vformat("The Image height specified (%d pixels) must be greater than 0 pixels.", height));

	bool used_mipmaps = has_mipmaps();
	if (used_mipmaps) {
		clear_mipmaps();
	}

	// In-place 90 degrees rotation by following the permutation cycles.
	{
		// Explanation by example (clockwise):
		//
		//  abc      da
		//  def  ->  eb
		//           fc
		//
		// In memory:
		//  012345    012345
		//  abcdef -> daebfc
		//
		// Permutation cycles:
		//  (0  --a-->  1  --b-->  3  --d-->  0)
		//  (2  --c-->  5  --f-->  4  --e-->  2)
		//
		// Applying cycles (backwards):
		//  0->s  s=a (store)
		//  3->0  abcdef -> dbcdef
		//  1->3  dbcdef -> dbcbef
		//  s->1  dbcbef -> dacbef
		//
		//  2->s  s=c
		//  4->2  dacbef -> daebef
		//  5->4  daebef -> daebff
		//  s->5  daebff -> daebfc

		const int w = width;
		const int h = height;
		const int size = w * h;

		uint8_t* data_ptr = data.ptrw();
		uint32_t pixel_size = get_format_pixel_size(format);

		uint8_t single_pixel_buffer[16];

#define PREV_INDEX_IN_CYCLE(index)                                                                 \
	(p_direction == CLOCKWISE) ? ((h - 1 - (index % h)) * w + (index / h))                         \
							   : ((index % h) * w + (w - 1 - (index / h)))

		if (w == h) { // Square case, 4-length cycles only (plus irrelevant thus skipped 1-length
					  // cycle in the middle for odd-sized squares).
			for (int y = 0; y < h / 2; y++) {
				for (int x = 0; x < (w + 1) / 2; x++) {
					int current = y * w + x;
					memcpy(single_pixel_buffer, data_ptr + current * pixel_size, pixel_size);
					for (int i = 0; i < 3; i++) {
						int prev = PREV_INDEX_IN_CYCLE(current);
						memcpy(data_ptr + current * pixel_size, data_ptr + prev * pixel_size,
							pixel_size);
						current = prev;
					}
					memcpy(data_ptr + current * pixel_size, single_pixel_buffer, pixel_size);
				}
			}
		}
		else { // Rectangular case (w != h), kinda unpredictable cycles.
			int permuted_pixels_count = 0;

			for (int i = 0; i < size; i++) {
				int prev = PREV_INDEX_IN_CYCLE(i);
				if (prev == i) {
					// 1-length cycle, pixel remains at the same index.
					permuted_pixels_count++;
					continue;
				}

				// Check whether we already processed this cycle.
				// We iterate over it and if we'll find an index smaller than `i` then we already
				// processed this cycle because we always start at the smallest index in the cycle.
				// TODO: Improve this naive approach, can be done better.
				while (prev > i) {
					prev = PREV_INDEX_IN_CYCLE(prev);
				}
				if (prev < i) {
					continue;
				}

				// Save the in-cycle pixel with the smallest index (`i`).
				memcpy(single_pixel_buffer, data_ptr + i * pixel_size, pixel_size);

				// Overwrite pixels one by one by the preceding pixel in the cycle.
				int current = i;
				prev = PREV_INDEX_IN_CYCLE(current);
				while (prev != i) {
					memcpy(
						data_ptr + current * pixel_size, data_ptr + prev * pixel_size, pixel_size);
					permuted_pixels_count++;

					current = prev;
					prev = PREV_INDEX_IN_CYCLE(current);
				};

				// Overwrite the remaining pixel in the cycle by the saved pixel with the smallest
				// index.
				memcpy(data_ptr + current * pixel_size, single_pixel_buffer, pixel_size);
				permuted_pixels_count++;

				if (permuted_pixels_count == size) {
					break;
				}
			}

			width = h;
			height = w;
		}

#undef PREV_INDEX_IN_CYCLE
	}

	if (used_mipmaps) {
		generate_mipmaps();
	}
}

void Image::rotate_180()
{
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot rotate in compressed image formats.");
	ERR_FAIL_COND_MSG(width <= 0,
		vformat("The Image width specified (%d pixels) must be greater than 0 pixels.", width));
	ERR_FAIL_COND_MSG(height <= 0,
		vformat("The Image height specified (%d pixels) must be greater than 0 pixels.", height));

	bool used_mipmaps = has_mipmaps();
	if (used_mipmaps) {
		clear_mipmaps();
	}

	{
		uint8_t* data_ptr = data.ptrw();
		uint32_t pixel_size = get_format_pixel_size(format);

		uint8_t single_pixel_buffer[16];

		uint8_t* from_begin_ptr = data_ptr;
		uint8_t* from_end_ptr = data_ptr + (width * height - 1) * pixel_size;

		while (from_begin_ptr < from_end_ptr) {
			memcpy(single_pixel_buffer, from_begin_ptr, pixel_size);
			memcpy(from_begin_ptr, from_end_ptr, pixel_size);
			memcpy(from_end_ptr, single_pixel_buffer, pixel_size);

			from_begin_ptr += pixel_size;
			from_end_ptr -= pixel_size;
		}
	}

	if (used_mipmaps) {
		generate_mipmaps();
	}
}

void Image::flip_y()
{
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot flip_y in compressed image formats.");

	bool used_mipmaps = has_mipmaps();
	if (used_mipmaps) {
		clear_mipmaps();
	}

	{
		uint8_t* w = data.ptrw();
		uint8_t up[16];
		uint8_t down[16];
		uint32_t pixel_size = get_format_pixel_size(format);

		for (int y = 0; y < height / 2; y++) {
			for (int x = 0; x < width; x++) {
				_get_pixelb(x, y, pixel_size, w, up);
				_get_pixelb(x, height - y - 1, pixel_size, w, down);

				_put_pixelb(x, height - y - 1, pixel_size, w, up);
				_put_pixelb(x, y, pixel_size, w, down);
			}
		}
	}

	if (used_mipmaps) {
		generate_mipmaps();
	}
}

void Image::flip_x()
{
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot flip_x in compressed image formats.");

	bool used_mipmaps = has_mipmaps();
	if (used_mipmaps) {
		clear_mipmaps();
	}

	{
		uint8_t* w = data.ptrw();
		uint8_t up[16];
		uint8_t down[16];
		uint32_t pixel_size = get_format_pixel_size(format);

		for (int y = 0; y < height; y++) {
			for (int x = 0; x < width / 2; x++) {
				_get_pixelb(x, y, pixel_size, w, up);
				_get_pixelb(width - x - 1, y, pixel_size, w, down);

				_put_pixelb(width - x - 1, y, pixel_size, w, up);
				_put_pixelb(x, y, pixel_size, w, down);
			}
		}
	}

	if (used_mipmaps) {
		generate_mipmaps();
	}
}

// Get mipmap size and offset.
int64_t Image::_get_dst_image_size(int p_width, int p_height, Format p_format, int& r_mipmaps,
	int p_mipmaps, int* r_mm_width, int* r_mm_height)
{
	// Data offset in mipmaps (including the original texture).
	int64_t size = 0;

	int w = p_width;
	int h = p_height;

	// Current mipmap index in the loop below. p_mipmaps is the target mipmap index.
	// In this function, mipmap 0 represents the first mipmap instead of the original texture.
	int mm = 0;

	int pixsize = get_format_pixel_size(p_format);
	int block = get_format_block_size(p_format);

	// Technically, you can still compress up to 1 px no matter the format, so commenting this.
	// int minw, minh;
	// get_format_min_pixel_size(p_format, minw, minh);
	int minw = 1, minh = 1;

	while (true) {
		int bw = w % block != 0 ? w + (block - w % block) : w;
		int bh = h % block != 0 ? h + (block - h % block
) : h;

		int64_t s = bw * bh;

		s *= pixsize;
		s = get_format_pixels_shifted(p_format, s);

		size += s;

		if (p_mipmaps >= 0) {
			w = MAX(minw, w >> 1);
			h = MAX(minh, h >> 1);
		}
		else {
			if (w == minw && h == minh) {
				break;
			}
			w = MAX(minw, w >> 1);
			h = MAX(minh, h >> 1);
		}

		// Set mipmap size.
		if (r_mm_width) {
			*r_mm_width = w;
		}
		if (r_mm_height) {
			*r_mm_height = h;
		}

		// Reach target mipmap.
		if (p_mipmaps >= 0 && mm == p_mipmaps) {
			break;
		}

		mm++;
	}

	r_mipmaps = mm;
	return size;
}

template <typename Component, int CC, bool renormalize,
	void (*average_func)(
		Component&, const Component&, const Component&, const Component&, const Component&),
	void (*renormalize_func)(Component*)>
static void _generate_po2_mipmap(
	const Component* p_src, Component* p_dst, uint32_t p_width, uint32_t p_height)
{
	// Fast power of 2 mipmap generation.
	uint32_t dst_w = MAX(p_width >> 1, 1u);
	uint32_t dst_h = MAX(p_height >> 1, 1u);

	int right_step = (p_width == 1) ? 0 : CC;
	int down_step = (p_height == 1) ? 0 : (p_width * CC);

	for (uint32_t i = 0; i < dst_h; i++) {
		const Component* rup_ptr = &p_src[i * 2 * down_step];
		const Component* rdown_ptr = rup_ptr + down_step;
		Component* dst_ptr = &p_dst[i * dst_w * CC];
		uint32_t count = dst_w;

		while (count) {
			count--;
			for (int j = 0; j < CC; j++) {
				average_func(dst_ptr[j], rup_ptr[j], rup_ptr[j + right_step], rdown_ptr[j],
					rdown_ptr[j + right_step]);
			}

			if constexpr (renormalize) {
				renormalize_func(dst_ptr);
			}

			dst_ptr += CC;
			rup_ptr += right_step * 2;
			rdown_ptr += right_step * 2;
		}
	}
}

void Image::_generate_mipmap_from_format(Image::Format p_format, const uint8_t* p_src,
	uint8_t* p_dst, uint32_t p_width, uint32_t p_height, bool p_renormalize)
{
	const float* src_float = reinterpret_cast<const float*>(p_src);
	float* dst_float = reinterpret_cast<float*>(p_dst);

	const uint16_t* src_u16 = reinterpret_cast<const uint16_t*>(p_src);
	uint16_t* dst_u16 = reinterpret_cast<uint16_t*>(p_dst);

	const uint32_t* src_u32 = reinterpret_cast<const uint32_t*>(p_src);
	uint32_t* dst_u32 = reinterpret_cast<uint32_t*>(p_dst);

	switch (p_format) {
	case Image::FORMAT_L8:
	case Image::FORMAT_R8:
		_generate_po2_mipmap<uint8_t, 1, false, Image::average_4_uint8, Image::renormalize_uint8>(
			p_src, p_dst, p_width, p_height);
		break;
	case Image::FORMAT_LA8:
		_generate_po2_mipmap<uint8_t, 2, false, Image::average_4_uint8, Image::renormalize_uint8>(
			p_src, p_dst, p_width, p_height);
		break;
	case Image::FORMAT_RG8:
		_generate_po2_mipmap<uint8_t, 2, false, Image::average_4_uint8, Image::renormalize_uint8>(
			p_src, p_dst, p_width, p_height);
		break;
	case Image::FORMAT_RGB8: {
		if (p_renormalize) {
			_generate_po2_mipmap<uint8_t, 3, true, Image::average_4_uint8,
				Image::renormalize_uint8>(p_src, p_dst, p_width, p_height);
		}
		else {
			_generate_po2_mipmap<uint8_t, 3, false, Image::average_4_uint8,
				Image::renormalize_uint8>(p_src, p_dst, p_width, p_height);
		}
	} break;
	case Image::FORMAT_RGBA8: {
		if (p_renormalize) {
			_generate_po2_mipmap<uint8_t, 4, true, Image::average_4_uint8,
				Image::renormalize_uint8>(p_src, p_dst, p_width, p_height);
		}
		else {
			_generate_po2_mipmap<uint8_t, 4, false, Image::average_4_uint8,
				Image::renormalize_uint8>(p_src, p_dst, p_width, p_height);
		}
	} break;
	case Image::FORMAT_RGBA4444: {
		_generate_po2_mipmap<uint16_t, 1, false, Image::average_4_rgba4444, nullptr>(
			src_u16, dst_u16, p_width, p_height);
	} break;
	case Image::FORMAT_RGB565: {
		_generate_po2_mipmap<uint16_t, 1, false, Image::average_4_rgb565, nullptr>(
			src_u16, dst_u16, p_width, p_height);
	} break;
	case Image::FORMAT_RF:
		_generate_po2_mipmap<float, 1, false, Image::average_4_float, Image::renormalize_float>(
			src_float, dst_float, p_width, p_height);
		break;
	case Image::FORMAT_RGF:
		_generate_po2_mipmap<float, 2, false, Image::average_4_float, Image::renormalize_float>(
			src_float, dst_float, p_width, p_height);
		break;
	case Image::FORMAT_RGBF: {
		if (p_renormalize) {
			_generate_po2_mipmap<float, 3, true, Image::average_4_float, Image::renormalize_float>(
				src_float, dst_float, p_width, p_height);
		}
		else {
			_generate_po2_mipmap<float, 3, false, Image::average_4_float, Image::renormalize_float>(
				src_float, dst_float, p_width, p_height);
		}
	} break;
	case Image::FORMAT_RGBAF: {
		if (p_renormalize) {
			_generate_po2_mipmap<float, 4, true, Image::average_4_float, Image::renormalize_float>(
				src_float, dst_float, p_width, p_height);
		}
		else {
			_generate_po2_mipmap<float, 4, false, Image::average_4_float, Image::renormalize_float>(
				src_float, dst_float, p_width, p_height);
		}
	} break;
	case Image::FORMAT_RH:
		_generate_po2_mipmap<uint16_t, 1, false, Image::average_4_half, Image::renormalize_half>(
			src_u16, dst_u16, p_width, p_height);
		break;
	case Image::FORMAT_RGH:
		_generate_po2_mipmap<uint16_t, 2, false, Image::average_4_half, Image::renormalize_half>(
			src_u16, dst_u16, p_width, p_height);
		break;
	case Image::FORMAT_RGBH: {
		if (p_renormalize) {
			_generate_po2_mipmap<uint16_t, 3, true, Image::average_4_half, Image::renormalize_half>(
				src_u16, dst_u16, p_width, p_height);
		}
		else {
			_generate_po2_mipmap<uint16_t, 3, false, Image::average_4_half,
				Image::renormalize_half>(src_u16, dst_u16, p_width, p_height);
		}
	} break;
	case Image::FORMAT_RGBAH: {
		if (p_renormalize) {
			_generate_po2_mipmap<uint16_t, 4, true, Image::average_4_half, Image::renormalize_half>(
				src_u16, dst_u16, p_width, p_height);
		}
		else {
			_generate_po2_mipmap<uint16_t, 4, false, Image::average_4_half,
				Image::renormalize_half>(src_u16, dst_u16, p_width, p_height);
		}
	} break;
	case Image::FORMAT_RGBE9995:
		_generate_po2_mipmap<uint32_t, 1, false, Image::average_4_rgbe9995, nullptr>(
			src_u32, dst_u32, p_width, p_height);
		break;
	case Image::FORMAT_R16:
	case Image::FORMAT_R16I:
		_generate_po2_mipmap<uint16_t, 1, false, Image::average_4_uint16,
			Image::renormalize_uint16>(src_u16, dst_u16, p_width, p_height);
		break;
	case Image::FORMAT_RG16:
	case Image::FORMAT_RG16I:
		_generate_po2_mipmap<uint16_t, 2, false, Image::average_4_uint16,
			Image::renormalize_uint16>(src_u16, dst_u16, p_width, p_height);
		break;
	case Image::FORMAT_RGB16:
	case Image::FORMAT_RGB16I: {
		if (p_renormalize) {
			_generate_po2_mipmap<uint16_t, 3, true, Image::average_4_uint16,
				Image::renormalize_uint16>(src_u16, dst_u16, p_width, p_height);
		}
		else {
			_generate_po2_mipmap<uint16_t, 3, false, Image::average_4_uint16,
				Image::renormalize_uint16>(src_u16, dst_u16, p_width, p_height);
		}
	} break;
	case Image::FORMAT_RGBA16:
	case Image::FORMAT_RGBA16I: {
		if (p_renormalize) {
			_generate_po2_mipmap<uint16_t, 4, true, Image::average_4_uint16,
				Image::renormalize_uint16>(src_u16, dst_u16, p_width, p_height);
		}
		else {
			_generate_po2_mipmap<uint16_t, 4, false, Image::average_4_uint16,
				Image::renormalize_uint16>(src_u16, dst_u16, p_width, p_height);
		}
	} break;

	default:
		return;
	}
}

void Image::shrink_x2()
{
	ERR_FAIL_COND(data.is_empty());
	Vector<uint8_t> new_data;

	if (mipmaps) {
		// Just use the lower mipmap as base and copy all.
		int64_t ofs = get_mipmap_offset(1);
		int64_t new_size = data.size() - ofs;

		new_data.resize(new_size);
		ERR_FAIL_COND(new_data.is_empty());

		memcpy(new_data.ptrw(), data.ptr() + ofs, new_size);
	}
	else {
		// Generate a mipmap and replace the original.
		ERR_FAIL_COND(is_compressed());

		new_data.resize((width / 2) * (height / 2) * get_format_pixel_size(format));
		ERR_FAIL_COND(data.is_empty() || new_data.is_empty());

		_generate_mipmap_from_format(format, data.ptr(), new_data.ptrw(), width, height, false);
	}

	width = MAX(width / 2, 1);
	height = MAX(height / 2, 1);
	data = new_data;
}

void Image::normalize()
{
	bool used_mipmaps = has_mipmaps();
	if (used_mipmaps) {
		clear_mipmaps();
	}

	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			Color c = get_pixel(x, y);
			Vector3 v(c.r * 2.0 - 1.0, c.g * 2.0 - 1.0, c.b * 2.0 - 1.0);
			v.normalize();
			c.r = v.x * 0.5 + 0.5;
			c.g = v.y * 0.5 + 0.5;
			c.b = v.z * 0.5 + 0.5;
			set_pixel(x, y, c);
		}
	}

	if (used_mipmaps) {
		generate_mipmaps(true);
	}
}

Error Image::generate_mipmaps(bool p_renormalize)
{
	ERR_FAIL_COND_V_MSG(
		is_compressed(), ERR_UNAVAILABLE, "Cannot generate mipmaps from compressed image formats.");
	ERR_FAIL_COND_V_MSG(width == 0 || height == 0, ERR_UNCONFIGURED,
		"Cannot generate mipmaps with width or height equal to 0.");

	int gen_mipmap_count;

	int64_t size = _get_dst_image_size(width, height, format, gen_mipmap_count);
	data.resize(size);
	uint8_t* wp = data.ptrw();

	int prev_ofs = 0;
	int prev_h = height;
	int prev_w = width;

	for (int i = 1; i <= gen_mipmap_count; i++) {
		int64_t ofs;
		int w, h;
		_get_mipmap_offset_and_size(i, ofs, w, h);

		_generate_mipmap_from_format(
			format, wp + prev_ofs, wp + ofs, prev_w, prev_h, p_renormalize);

		prev_ofs = ofs;
		prev_w = w;
		prev_h = h;
	}

	mipmaps = true;

	return OK;
}

void Image::clear_mipmaps()
{
	if (!mipmaps) {
		return;
	}

	if (is_empty()) {
		return;
	}

	int64_t ofs;
	int w, h;
	_get_mipmap_offset_and_size(1, ofs, w, h);
	data.resize(ofs);

	mipmaps = false;
}

bool Image::is_empty() const { return (data.is_empty()); }

const Vector<uint8_t>& Image::get_data() const { return data; }

Ref<Image> Image::create_empty(int p_width, int p_height, bool p_use_mipmaps, Format p_format)
{
	Ref<Image> image;
	image.instantiate();
	image->initialize_data(p_width, p_height, p_use_mipmaps, p_format);
	return image;
}

Ref<Image> Image::create_from_data(
	int p_width, int p_height, bool p_use_mipmaps, Format p_format, const Vector<uint8_t>& p_data)
{
	Ref<Image> image;
	image.instantiate();
	image->initialize_data(p_width, p_height, p_use_mipmaps, p_format, p_data);
	return image;
}

void Image::set_data(
	int p_width, int p_height, bool p_use_mipmaps, Format p_format, const Vector<uint8_t>& p_data)
{
	initialize_data(p_width, p_height, p_use_mipmaps, p_format, p_data);
}

void Image::initialize_data(int p_width, int p_height, bool p_use_mipmaps, Format p_format)
{
	ERR_FAIL_COND_MSG(p_width <= 0,
		vformat("The Image width specified (%d pixels) must be greater than 0 pixels.", p_width));
	ERR_FAIL_COND_MSG(p_height <= 0,
		vformat("The Image height specified (%d pixels) must be greater than 0 pixels.", p_height));
	ERR_FAIL_COND_MSG(p_width > MAX_WIDTH,
		vformat("The Image width specified (%d pixels) cannot be greater than %d pixels.", p_width,
			MAX_WIDTH));
	ERR_FAIL_COND_MSG(p_height > MAX_HEIGHT,
		vformat("The Image height specified (%d pixels) cannot be greater than %d pixels.",
			p_height, MAX_HEIGHT));
	ERR_FAIL_COND_MSG(p_width * p_height > MAX_PIXELS,
		vformat("Too many pixels for Image. Maximum is %dx%d = %d pixels.", MAX_WIDTH, MAX_HEIGHT,
			MAX_PIXELS));
	ERR_FAIL_INDEX_MSG(p_format, FORMAT_MAX,
		vformat(
			"The Image format specified (%d) is out of range. See Image's Format enum.", p_format));

	int mm = 0;
	int64_t size = _get_dst_image_size(p_width, p_height, p_format, mm, p_use_mipmaps ? -1 : 0);
	data.resize(size);

	{
		uint8_t* w = data.ptrw();
		memset(w, 0, size);
	}

	width = p_width;
	height = p_height;
	mipmaps = p_use_mipmaps;
	format = p_format;
}

void Image::initialize_data(
	int p_width, int p_height, bool p_use_mipmaps, Format p_format, const Vector<uint8_t>& p_data)
{
	ERR_FAIL_COND_MSG(p_width <= 0,
		vformat("The Image width specified (%d pixels) must be greater than 0 pixels.", p_width));
	ERR_FAIL_COND_MSG(p_height <= 0,
		vformat("The Image height specified (%d pixels) must be greater than 0 pixels.", p_height));
	ERR_FAIL_COND_MSG(p_width > MAX_WIDTH,
		vformat("The Image width specified (%d pixels) cannot be greater than %d pixels.", p_width,
			MAX_WIDTH));
	ERR_FAIL_COND_MSG(p_height > MAX_HEIGHT,
		vformat("The Image height specified (%d pixels) cannot be greater than %d pixels.",
			p_height, MAX_HEIGHT));
	ERR_FAIL_COND_MSG(p_width * p_height > MAX_PIXELS,
		vformat("Too many pixels for Image. Maximum is %dx%d = %d pixels.", MAX_WIDTH, MAX_HEIGHT,
			MAX_PIXELS));
	ERR_FAIL_INDEX_MSG(p_format, FORMAT_MAX,
		vformat(
			"The Image format specified (%d) is out of range. See Image's Format enum.", p_format));

	int mm;
	int64_t size = _get_dst_image_size(p_width, p_height, p_format, mm, p_use_mipmaps ? -1 : 0);

	if (unlikely(p_data.size() != size)) {
		String description_mipmaps = get_format_name(p_format) + " ";
		if (p_use_mipmaps) {
			const int num_mipmaps = get_image_required_mipmaps(p_width, p_height, p_format);
			if (num_mipmaps != 1) {
				description_mipmaps += vformat("with %d mipmaps", num_mipmaps);
			}
			else {
				description_mipmaps += "with 1 mipmap";
			}
		}
		else {
			description_mipmaps += "without mipmaps";
		}
		const String description = vformat("%dx%dx%d (%s)", p_width, p_height,
			get_format_pixel_size(p_format), description_mipmaps);
		ERR_FAIL_MSG(vformat("Expected Image data size of %s = %d bytes, got %d bytes instead.",
			description, size, p_data.size()));
	}

	height = p_height;
	width = p_width;
	format = p_format;
	data = p_data;

	mipmaps = p_use_mipmaps;
}

void Image::initialize_data(const char** p_xpm)
{
	int size_width = 0;
	int size_height = 0;
	int pixelchars = 0;
	mipmaps = false;
	bool has_alpha = false;

	enum Status
	{
		READING_HEADER,
		READING_COLORS,
		READING_PIXELS,
		DONE
	};

	Status status = READING_HEADER;
	int line = 0;

	HashMap<String, Color> colormap;
	int colormap_size = 0;
	uint32_t pixel_size = 0;
	uint8_t* data_write = nullptr;

	while (status != DONE) {
		const char* line_ptr = p_xpm[line];

		switch (status) {
		case READING_HEADER: {
			String line_str = line_ptr;
			line_str = line_str.replace_char('\t', ' ');

			size_width = line_str.get_slicec(' ', 0).to_int();
			size_height = line_str.get_slicec(' ', 1).to_int();
			colormap_size = line_str.get_slicec(' ', 2).to_int();
			pixelchars = line_str.get_slicec(' ', 3).to_int();
			ERR_FAIL_COND(colormap_size > 32766);
			ERR_FAIL_COND(pixelchars > 5);
			ERR_FAIL_COND(size_width > 32767);
			ERR_FAIL_COND(size_height > 32767);
			status = READING_COLORS;
		} break;
		case READING_COLORS: {
			String colorstring;
			for (int i = 0; i < pixelchars; i++) {
				colorstring += *line_ptr;
				line_ptr++;
			}
			// skip spaces
			while (*line_ptr == ' ' || *line_ptr == '\t' || *line_ptr == 0) {
				if (*line_ptr == 0) {
					break;
				}
				line_ptr++;
			}
			if (*line_ptr == 'c') {
				line_ptr++;
				while (*line_ptr == ' ' || *line_ptr == '\t' || *line_ptr == 0) {
					if (*line_ptr == 0) {
						break;
					}
					line_ptr++;
				}

				if (*line_ptr == '#') {
					line_ptr++;
					uint8_t col_r = 0;
					uint8_t col_g = 0;
					uint8_t col_b = 0;
					// uint8_t col_a=255;

					for (int i = 0; i < 6; i++) {
						char v = line_ptr[i];

						if (is_digit(v)) {
							v -= '0';
						}
						else if (v >= 'A' && v <= 'F') {
							v = (v - 'A') + 10;
						}
						else if (v >= 'a' && v <= 'f') {
							v = (v - 'a') + 10;
						}
						else {
							break;
						}

						switch (i) {
						case 0:
							col_r = v << 4;
							break;
						case 1:
							col_r |= v;
							break;
						case 2:
							col_g = v << 4;
							break;
						case 3:
							col_g |= v;
							break;
						case 4:
							col_b = v << 4;
							break;
						case 5:
							col_b |= v;
							break;
						}
					}

					// magenta mask
					if (col_r == 255 && col_g == 0 && col_b == 255) {
						colormap[colorstring] = Color(0, 0, 0, 0);
						has_alpha = true;
					}
					else {
						colormap[colorstring] =
							Color(col_r / 255.0, col_g / 255.0, col_b / 255.0, 1.0);
					}
				}
			}
			if (line == colormap_size) {
				status = READING_PIXELS;
				initialize_data(
					size_width, size_height, false, has_alpha ? FORMAT_RGBA8 : FORMAT_RGB8);
				data_write = data.ptrw();
				pixel_size = has_alpha ? 4 : 3;
			}
		} break;
		case READING_PIXELS: {
			int y = line - colormap_size - 1;
			for (int x = 0; x < size_width; x++) {
				char pixelstr[6] = {0, 0, 0, 0, 0, 0};
				for (int i = 0; i < pixelchars; i++) {
					pixelstr[i] = line_ptr[x * pixelchars + i];
				}

				Color* colorptr = colormap.getptr(pixelstr);
				ERR_FAIL_NULL(colorptr);
				uint8_t pixel[4];
				for (uint32_t i = 0; i < pixel_size; i++) {
					pixel[i] = CLAMP((*colorptr)[i] * 255, 0, 255);
				}
				_put_pixelb(x, y, pixel_size, data_write, pixel);
			}

			if (y == (size_height - 1)) {
				status = DONE;
			}
		} break;
		default: {
		}
		}

		line++;
	}
}

#define DETECT_ALPHA_MAX_THRESHOLD 254
#define DETECT_ALPHA_MIN_THRESHOLD 2

#define DETECT_ALPHA(m_value)                                                                      \
	{                                                                                              \
		uint8_t value = m_value;                                                                   \
		if (value < DETECT_ALPHA_MIN_THRESHOLD)                                                    \
			bit = true;                                                                            \
		else if (value < DETECT_ALPHA_MAX_THRESHOLD) {                                             \
			detected = true;                                                                       \
			break;                                                                                 \
		}                                                                                          \
	}

#define DETECT_NON_ALPHA(m_value)                                                                  \
	{                                                                                              \
		uint8_t value = m_value;                                                                   \
		if (value > 0) {                                                                           \
			detected = true;                                                                       \
			break;                                                                                 \
		}                                                                                          \
	}

bool Image::is_invisible() const
{
	int w, h;
	int64_t len;
	_get_mipmap_offset_and_size(1, len, w, h);

	if (len == 0) {
		return true;
	}

	switch (format) {
	case FORMAT_LA8: {
		const int pixel_count = len / 2;
		const uint16_t* pixeldata = reinterpret_cast<const uint16_t*>(data.ptr());

		for (int i = 0; i < pixel_count; i++) {
			if ((pixeldata[i] & 0xFF00) != 0) {
				return false;
			}
		}
	} break;
	case FORMAT_RGBA8: {
		const int pixel_count = len / 4;
		const uint32_t* pixeldata = reinterpret_cast<const uint32_t*>(data.ptr());

		for (int i = 0; i < pixel_count; i++) {
			if ((pixeldata[i] & 0xFF000000) != 0) {
				return false;
			}
		}
	} break;
	case FORMAT_RGBA4444: {
		const int pixel_count = len / 2;
		const uint16_t* pixeldata = reinterpret_cast<const uint16_t*>(data.ptr());

		for (int i = 0; i < pixel_count; i++) {
			if ((pixeldata[i] & 0x000F) != 0) {
				return false;
			}
		}
	} break;
	case FORMAT_RGBAH: {
		// The alpha mask accounts for the sign bit.
		const int pixel_count = len / 8;
		const uint16_t* pixeldata = reinterpret_cast<const uint16_t*>(data.ptr());

		for (int i = 0; i < pixel_count; i++) {
			if ((pixeldata[i * 4 + 3] & 0x7FFF) != 0) {
				return false;
			}
		}
	} break;
	case FORMAT_RGBAF: {
		// The alpha mask accounts for the sign bit.
		const int pixel_count = len / 16;
		const uint32_t* pixeldata = reinterpret_cast<const uint32_t*>(data.ptr());

		for (int i = 0; i < pixel_count; i++) {
			if ((pixeldata[i * 4 + 3] & 0x7FFFFFFF) != 0) {
				return false;
			}
		}
	} break;
	case FORMAT_RGBA16:
	case FORMAT_RGBA16I: {
		const int pixel_count = len / 8;
		const uint16_t* pixeldata = reinterpret_cast<const uint16_t*>(data.ptr());

		for (int i = 0; i < pixel_count; i++) {
			if (pixeldata[i * 4 + 3] != 0) {
				return false;
			}
		}
	} break;
	default: {
		// Formats that are compressed or don't support alpha channels are presumed to be visible.
		return false;
	}
	}

	// Every pixel has been checked, the image is invisible.
	return true;
}

Image::AlphaMode Image::detect_alpha() const
{
	int64_t len = data.size();

	if (len == 0) {
		return ALPHA_NONE;
	}

	int w, h;
	_get_mipmap_offset_and_size(1, len, w, h);

	const uint8_t* r = data.ptr();
	const unsigned char* data_ptr = r;

	bool bit = false;
	bool detected = false;

	switch (format) {
	case FORMAT_LA8: {
		for (int i = 0; i < (len >> 1); i++) {
			DETECT_ALPHA(data_ptr[(i << 1) + 1]);
		}

	} break;
	case FORMAT_RGBA8: {
		for (int i = 0; i < (len >> 2); i++) {
			DETECT_ALPHA(data_ptr[(i << 2) + 3])
		}

	} break;
	case FORMAT_DXT3:
	case FORMAT_DXT5: {
		detected = true;
	} break;
	default: {
	}
	}

	if (detected) {
		return ALPHA_BLEND;
	}
	else if (bit) {
		return ALPHA_BIT;
	}
	else {
		return ALPHA_NONE;
	}
}

Error Image::load(const String& p_path)
{
	String path = ResourceUID::ensure_path(p_path);
#ifdef DEBUG_ENABLED
	if (path.begins_with("res://") && ResourceLoader::exists(path)) {
		WARN_PRINT(vformat(
			"Loaded resource as image file, this will not work on export: '%s'. Instead, import "
			"the image file as an Image resource and load it normally as a resource.",
			path));
	}
#endif
	return ImageLoader::load_image(path, this);
}

Ref<Image> Image::load_from_file(const String& p_path)
{
	String path = ResourceUID::ensure_path(p_path);
#ifdef DEBUG_ENABLED
	if (path.begins_with("res://") && ResourceLoader::exists(path)) {
		WARN_PRINT(vformat(
			"Loaded resource as image file, this will not work on export: '%s'. Instead, import "
			"the image file as an Image resource and load it normally as a resource.",
			path));
	}
#endif
	Ref<Image> image;
	image.instantiate();
	Error err = ImageLoader::load_image(path, image);
	if (err != OK) {
		ERR_FAIL_V_MSG(Ref<Image>(), vformat("Failed to load image. Error %d", err));
	}
	return image;
}

Error Image::save_png(const String& p_path) const
{
	if (save_png_func == nullptr) {
		return ERR_UNAVAILABLE;
	}

	return save_png_func(p_path, Ref<Image>((Image*)this));
}

Error Image::save_jpg(const String& p_path, float p_quality) const
{
	if (save_jpg_func == nullptr) {
		return ERR_UNAVAILABLE;
	}

	return save_jpg_func(p_path, Ref<Image>((Image*)this), p_quality);
}

Vector<uint8_t> Image::save_png_to_buffer() const
{
	if (save_png_buffer_func == nullptr) {
		return Vector<uint8_t>();
	}

	return save_png_buffer_func(Ref<Image>((Image*)this));
}

Vector<uint8_t> Image::save_jpg_to_buffer(float p_quality) const
{
	if (save_jpg_buffer_func == nullptr) {
		return Vector<uint8_t>();
	}

	return save_jpg_buffer_func(Ref<Image>((Image*)this), p_quality);
}

Error Image::save_exr(
	const String& p_path, bool p_grayscale, bool p_color_image, float p_max_value) const
{
	if (save_exr_func == nullptr) {
		return ERR_UNAVAILABLE;
	}
	return save_exr_func(p_path, Ref<Image>((Image*)this), p_grayscale, p_color_image, p_max_value);
}

Vector<uint8_t> Image::save_exr_to_buffer(
	bool p_grayscale, bool p_color_image, float p_max_value) const
{
	if (save_exr_buffer_func == nullptr) {
		return Vector<uint8_t>();
	}
	return save_exr_buffer_func(Ref<Image>((Image*)this), p_grayscale, p_color_image, p_max_value);
}

Error Image::save_dds(const String& p_path) const
{
	if (save_dds_func == nullptr) {
		return ERR_UNAVAILABLE;
	}

	return save_dds_func(p_path, Ref<Image>((Image*)this));
}

Vector<uint8_t> Image::save_dds_to_buffer() const
{
	if (save_dds_buffer_func == nullptr) {
		return Vector<uint8_t>();
	}
	return save_dds_buffer_func(Ref<Image>((Image*)this));
}

Error Image::save_webp(const String& p_path, const bool p_lossy, const float p_quality) const
{
	if (save_webp_func == nullptr) {
		return ERR_UNAVAILABLE;
	}
	ERR_FAIL_COND_V_MSG(p_lossy && !(0.0f <= p_quality && p_quality <= 1.0f), ERR_INVALID_PARAMETER,
		vformat("The WebP lossy quality was set to %f, which is not valid. WebP lossy quality must "
				"be between 0.0 and 1.0 (inclusive).",
			p_quality));

	return save_webp_func(p_path, Ref<Image>((Image*)this), p_lossy, p_quality);
}

Vector<uint8_t> Image::save_webp_to_buffer(const bool p_lossy, const float p_quality) const
{
	if (save_webp_buffer_func == nullptr) {
		return Vector<uint8_t>();
	}
	ERR_FAIL_COND_V_MSG(p_lossy && !(0.0f <= p_quality && p_quality <= 1.0f), Vector<uint8_t>(),
		vformat("The WebP lossy quality was set to %f, which is not valid. WebP lossy quality must "
				"be between 0.0 and 1.0 (inclusive).",
			p_quality));

	return save_webp_buffer_func(Ref<Image>((Image*)this), p_lossy, p_quality);
}

int64_t Image::get_image_data_size(int p_width, int p_height, Format p_format, bool p_mipmaps)
{
	int mm;
	return _get_dst_image_size(p_width, p_height, p_format, mm, p_mipmaps ? -1 : 0);
}

int Image::get_image_required_mipmaps(int p_width, int p_height, Format p_format)
{
	int mm;
	_get_dst_image_size(p_width, p_height, p_format, mm, -1);
	return mm;
}

Size2i Image::get_image_mipmap_size(int p_width, int p_height, Format p_format, int p_mipmap)
{
	int mm;
	Size2i ret;
	_get_dst_image_size(p_width, p_height, p_format, mm, p_mipmap, &ret.x, &ret.y);
	return ret;
}

int64_t Image::get_image_mipmap_offset(int p_width, int p_height, Format p_format, int p_mipmap)
{
	if (p_mipmap <= 0) {
		return 0;
	}
	int mm;
	return _get_dst_image_size(p_width, p_height, p_format, mm, p_mipmap - 1);
}

int64_t Image::get_image_mipmap_offset_and_dimensions(
	int p_width, int p_height, Format p_format, int p_mipmap, int& r_w, int& r_h)
{
	if (p_mipmap <= 0) {
		r_w = p_width;
		r_h = p_height;
		return 0;
	}
	int mm;
	return _get_dst_image_size(p_width, p_height, p_format, mm, p_mipmap - 1, &r_w, &r_h);
}

bool Image::is_compressed() const { return is_format_compressed(format); }

bool Image::is_format_compressed(Format p_format)
{
	return (p_format >= FORMAT_DXT1 && p_format <= FORMAT_ASTC_8x8_HDR) ||
		   (p_format >= FORMAT_ASTC_6x6 && p_format <= FORMAT_ASTC_6x6_HDR);
}

Error Image::decompress()
{
	if (((format >= FORMAT_DXT1 && format <= FORMAT_RGTC_RG) || (format == FORMAT_DXT5_RA_AS_RG)) &&
		_image_decompress_bc) {
		_image_decompress_bc(this);
	}
	else if (format >= FORMAT_BPTC_RGBA && format <= FORMAT_BPTC_RGBFU &&
			   _image_decompress_bptc) {
		_image_decompress_bptc(this);
	}
	else if (format == FORMAT_ETC && _image_decompress_etc1) {
		_image_decompress_etc1(this);
	}
	else if (format >= FORMAT_ETC2_R11 && format <= FORMAT_ETC2_RA_AS_RG &&
			   _image_decompress_etc2) {
		_image_decompress_etc2(this);
	}
	else if (((format >= FORMAT_ASTC_4x4 && format <= FORMAT_ASTC_8x8_HDR) ||
				   (format >= FORMAT_ASTC_6x6 && format <= FORMAT_ASTC_6x6_HDR)) &&
			   _image_decompress_astc) {
		_image_decompress_astc(this);
	}
	else {
		return ERR_UNAVAILABLE;
	}
	return OK;
}

bool Image::can_decompress(const String& p_format_tag)
{
	if (p_format_tag == "astc") {
		return _image_decompress_astc != nullptr;
	}
	else if (p_format_tag == "bptc") {
		return _image_decompress_bptc != nullptr;
	}
	else if (p_format_tag == "etc2") {
		return _image_decompress_etc2 != nullptr;
	}
	else if (p_format_tag == "s3tc") {
		return _image_decompress_bc != nullptr;
	}
	return false;
}

Error Image::compress(CompressMode p_mode, CompressSource p_source, CompressProfile p_profile)
{
	ERR_FAIL_INDEX_V_MSG(p_mode, COMPRESS_MAX, ERR_INVALID_PARAMETER, "Invalid compress mode.");
	ERR_FAIL_INDEX_V_MSG(
		p_source, COMPRESS_SOURCE_MAX, ERR_INVALID_PARAMETER, "Invalid compress source.");
	return compress_from_channels(p_mode, detect_used_channels(p_source), p_profile);
}

Error Image::compress_from_channels(
	CompressMode p_mode, UsedChannels p_channels, CompressProfile p_profile)
{
	return _compress_from_channels(p_mode, p_channels, p_profile, BPTC_DETECT);
}

Error Image::_compress_from_channels(CompressMode p_mode, UsedChannels p_channels,
	CompressProfile p_profile, BPTCFormat p_bptc_format)
{
	ERR_FAIL_COND_V(data.is_empty(), ERR_INVALID_DATA);

	// RenderingDevice only.
	switch (p_mode) {
	case COMPRESS_S3TC: {
		ERR_FAIL_NULL_V(_image_compress_bc_func, ERR_UNAVAILABLE);
		_image_compress_bc_func(this, p_channels);
	} break;
	case COMPRESS_ETC: {
		ERR_FAIL_NULL_V(_image_compress_etc1_func, ERR_UNAVAILABLE);
		_image_compress_etc1_func(this);
	} break;
	case COMPRESS_ETC2: {
		ERR_FAIL_NULL_V(_image_compress_etc2_func, ERR_UNAVAILABLE);
		_image_compress_etc2_func(this, p_channels);
	} break;
	case COMPRESS_BPTC: {
		ERR_FAIL_NULL_V(_image_compress_bptc_func, ERR_UNAVAILABLE);
		_image_compress_bptc_func(this, p_channels, p_bptc_format);
	} break;
	case COMPRESS_ASTC: {
		ERR_FAIL_NULL_V(_image_compress_astc_func, ERR_UNAVAILABLE);
		_image_compress_astc_func(this, p_channels, p_profile);
	} break;
	case COMPRESS_MAX: {
		ERR_FAIL_V(ERR_INVALID_PARAMETER);
	} break;
	}

	return OK;
}

Image::Image(const char** p_xpm)
{
	width = 0;
	height = 0;
	mipmaps = false;
	format = FORMAT_L8;

	initialize_data(p_xpm);
}

Image::Image(int p_width, int p_height, bool p_use_mipmaps, Format p_format)
{
	width = 0;
	height = 0;
	mipmaps = p_use_mipmaps;
	format = FORMAT_L8;

	initialize_data(p_width, p_height, p_use_mipmaps, p_format);
}

Image::Image(
	int p_width, int p_height, bool p_mipmaps, Format p_format, const Vector<uint8_t>& p_data)
{
	width = 0;
	height = 0;
	mipmaps = p_mipmaps;
	format = FORMAT_L8;

	initialize_data(p_width, p_height, p_mipmaps, p_format, p_data);
}

Rect2i Image::get_used_rect() const
{
	if (format != FORMAT_LA8 && format != FORMAT_RGBA8 && format != FORMAT_RGBAF &&
		format != FORMAT_RGBAH && format != FORMAT_RGBA4444 && format != FORMAT_RGB565) {
		return Rect2i(0, 0, width, height);
	}

	int len = data.size();

	if (len == 0) {
		return Rect2i();
	}

	int minx = 0xFFFFFF, miny = 0xFFFFFFF;
	int maxx = -1, maxy = -1;
	for (int j = 0; j < height; j++) {
		for (int i = 0; i < width; i++) {
			if (!(get_pixel(i, j).a > 0)) {
				continue;
			}
			if (i > maxx) {
				maxx = i;
			}
			if (j > maxy) {
				maxy = j;
			}
			if (i < minx) {
				minx = i;
			}
			if (j < miny) {
				miny = j;
			}
		}
	}

	if (maxx == -1) {
		return Rect2i();
	}
	else {
		return Rect2i(minx, miny, maxx - minx + 1, maxy - miny + 1);
	}
}

Ref<Image> Image::get_region(const Rect2i& p_region) const
{
	Ref<Image> img = memnew(Image(p_region.size.x, p_region.size.y, mipmaps, format));
	img->blit_rect(Ref<Image>((Image*)this), p_region, Point2i(0, 0));
	return img;
}

void Image::_get_clipped_src_and_dest_rects(const Ref<Image>& p_src, const Rect2i& p_src_rect,
	const Point2i& p_dest, Rect2i& r_clipped_src_rect, Rect2i& r_clipped_dest_rect) const
{
	r_clipped_dest_rect.position = p_dest;
	r_clipped_src_rect = p_src_rect;

	if (r_clipped_src_rect.position.x < 0) {
		r_clipped_dest_rect.position.x -= r_clipped_src_rect.position.x;
		r_clipped_src_rect.size.x += r_clipped_src_rect.position.x;
		r_clipped_src_rect.position.x = 0;
	}
	if (r_clipped_src_rect.position.y < 0) {
		r_clipped_dest_rect.position.y -= r_clipped_src_rect.position.y;
		r_clipped_src_rect.size.y += r_clipped_src_rect.position.y;
		r_clipped_src_rect.position.y = 0;
	}

	if (r_clipped_dest_rect.position.x < 0) {
		r_clipped_src_rect.position.x -= r_clipped_dest_rect.position.x;
		r_clipped_src_rect.size.x += r_clipped_dest_rect.position.x;
		r_clipped_dest_rect.position.x = 0;
	}
	if (r_clipped_dest_rect.position.y < 0) {
		r_clipped_src_rect.position.y -= r_clipped_dest_rect.position.y;
		r_clipped_src_rect.size.y += r_clipped_dest_rect.position.y;
		r_clipped_dest_rect.position.y = 0;
	}

	r_clipped_src_rect.size.x =
		MAX(0, MIN(r_clipped_src_rect.size.x, MIN(p_src->width - r_clipped_src_rect.position.x,
												  width - r_clipped_dest_rect.position.x)));
	r_clipped_src_rect.size.y =
		MAX(0, MIN(r_clipped_src_rect.size.y, MIN(p_src->height - r_clipped_src_rect.position.y,
												  height - r_clipped_dest_rect.position.y)));

	r_clipped_dest_rect.size.x = r_clipped_src_rect.size.x;
	r_clipped_dest_rect.size.y = r_clipped_src_rect.size.y;
}

void Image::blit_rect(const Ref<Image>& p_src, const Rect2i& p_src_rect, const Point2i& p_dest)
{
	ERR_FAIL_COND_MSG(p_src.is_null(), "Cannot blit_rect an image: invalid source Image object.");
	int dsize = data.size();
	int srcdsize = p_src->data.size();
	ERR_FAIL_COND(dsize == 0);
	ERR_FAIL_COND(srcdsize == 0);
	ERR_FAIL_COND(format != p_src->format);
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot blit_rect in compressed image formats.");

	Rect2i src_rect;
	Rect2i dest_rect;
	_get_clipped_src_and_dest_rects(p_src, p_src_rect, p_dest, src_rect, dest_rect);
	if (!src_rect.has_area() || !dest_rect.has_area()) {
		return;
	}

	uint8_t* wp = data.ptrw();
	uint8_t* dst_data_ptr = wp;

	const uint8_t* rp = p_src->data.ptr();
	const uint8_t* src_data_ptr = rp;

	int pixel_size = get_format_pixel_size(format);

	// If the rect width is equivalent for both src and dst and the x offset is 0, we can blit in a
	// single memcpy. Else, we do a per-line copy.
	if ((dest_rect.size.x == p_src->width) && (p_src->width == width) &&
		(dest_rect.position.x == 0) && (src_rect.position.x == 0)) {
		const uint8_t* src = &src_data_ptr[(src_rect.position.y * p_src->width) * pixel_size];
		uint8_t* dst = &dst_data_ptr[(dest_rect.position.y * width) * pixel_size];
		memcpy(dst, src, width * dest_rect.size.y * pixel_size);
	}
	else {
		for (int i = 0; i < dest_rect.size.y; i++) {
			const uint8_t* src =
				&src_data_ptr[((src_rect.position.y + i) * p_src->width + src_rect.position.x) *
							  pixel_size];
			uint8_t* dst =
				&dst_data_ptr[((dest_rect.position.y + i) * width + dest_rect.position.x) *
							  pixel_size];
			memcpy(dst, src, pixel_size * dest_rect.size.x);
		}
	}
}

void Image::blit_rect_mask(const Ref<Image>& p_src, const Ref<Image>& p_mask,
	const Rect2i& p_src_rect, const Point2i& p_dest)
{
	ERR_FAIL_COND_MSG(
		p_src.is_null(), "Cannot blit_rect_mask an image: invalid source Image object.");
	ERR_FAIL_COND_MSG(
		p_mask.is_null(), "Cannot blit_rect_mask an image: invalid mask Image object.");
	int dsize = data.size();
	int srcdsize = p_src->data.size();
	int maskdsize = p_mask->data.size();
	ERR_FAIL_COND(dsize == 0);
	ERR_FAIL_COND(srcdsize == 0);
	ERR_FAIL_COND(maskdsize == 0);
	ERR_FAIL_COND_MSG(
		p_src->width != p_mask->width, "Source image width is different from mask width.");
	ERR_FAIL_COND_MSG(
		p_src->height != p_mask->height, "Source image height is different from mask height.");
	ERR_FAIL_COND(format != p_src->format);

	Rect2i src_rect;
	Rect2i dest_rect;
	_get_clipped_src_and_dest_rects(p_src, p_src_rect, p_dest, src_rect, dest_rect);
	if (!src_rect.has_area() || !dest_rect.has_area()) {
		return;
	}

	uint8_t* wp = data.ptrw();
	uint8_t* dst_data_ptr = wp;

	const uint8_t* rp = p_src->data.ptr();
	const uint8_t* src_data_ptr = rp;

	int pixel_size = get_format_pixel_size(format);

	Ref<Image> msk = p_mask;

	for (int i = 0; i < dest_rect.size.y; i++) {
		for (int j = 0; j < dest_rect.size.x; j++) {
			int src_x = src_rect.position.x + j;
			int src_y = src_rect.position.y + i;

			if (msk->get_pixel(src_x, src_y).a != 0) {
				int dst_x = dest_rect.position.x + j;
				int dst_y = dest_rect.position.y + i;

				const uint8_t* src = &src_data_ptr[(src_y * p_src->width + src_x) * pixel_size];
				uint8_t* dst = &dst_data_ptr[(dst_y * width + dst_x) * pixel_size];

				for (int k = 0; k < pixel_size; k++) {
					dst[k] = src[k];
				}
			}
		}
	}
}

void Image::blend_rect(const Ref<Image>& p_src, const Rect2i& p_src_rect, const Point2i& p_dest)
{
	ERR_FAIL_COND_MSG(p_src.is_null(), "Cannot blend_rect an image: invalid source Image object.");
	int dsize = data.size();
	int srcdsize = p_src->data.size();
	ERR_FAIL_COND(dsize == 0);
	ERR_FAIL_COND(srcdsize == 0);
	ERR_FAIL_COND(format != p_src->format);

	Rect2i src_rect;
	Rect2i dest_rect;
	_get_clipped_src_and_dest_rects(p_src, p_src_rect, p_dest, src_rect, dest_rect);
	if (!src_rect.has_area() || !dest_rect.has_area()) {
		return;
	}

	Ref<Image> img = p_src;

	for (int i = 0; i < dest_rect.size.y; i++) {
		for (int j = 0; j < dest_rect.size.x; j++) {
			int src_x = src_rect.position.x + j;
			int src_y = src_rect.position.y + i;

			int dst_x = dest_rect.position.x + j;
			int dst_y = dest_rect.position.y + i;

			Color sc = img->get_pixel(src_x, src_y);
			if (sc.a != 0) {
				Color dc = get_pixel(dst_x, dst_y);
				dc = dc.blend(sc);
				set_pixel(dst_x, dst_y, dc);
			}
		}
	}
}

void Image::blend_rect_mask(const Ref<Image>& p_src, const Ref<Image>& p_mask,
	const Rect2i& p_src_rect, const Point2i& p_dest)
{
	ERR_FAIL_COND_MSG(
		p_src.is_null(), "Cannot blend_rect_mask an image: invalid source Image object.");
	ERR_FAIL_COND_MSG(
		p_mask.is_null(), "Cannot blend_rect_mask an image: invalid mask Image object.");
	int dsize = data.size();
	int srcdsize = p_src->data.size();
	int maskdsize = p_mask->data.size();
	ERR_FAIL_COND(dsize == 0);
	ERR_FAIL_COND(srcdsize == 0);
	ERR_FAIL_COND(maskdsize == 0);
	ERR_FAIL_COND_MSG(
		p_src->width != p_mask->width, "Source image width is different from mask width.");
	ERR_FAIL_COND_MSG(
		p_src->height != p_mask->height, "Source image height is different from mask height.");
	ERR_FAIL_COND(format != p_src->format);

	Rect2i src_rect;
	Rect2i dest_rect;
	_get_clipped_src_and_dest_rects(p_src, p_src_rect, p_dest, src_rect, dest_rect);
	if (!src_rect.has_area() || !dest_rect.has_area()) {
		return;
	}

	Ref<Image> img = p_src;
	Ref<Image> msk = p_mask;

	for (int i = 0; i < dest_rect.size.y; i++) {
		for (int j = 0; j < dest_rect.size.x; j++) {
			int src_x = src_rect.position.x + j;
			int src_y = src_rect.position.y + i;

			// If the mask's pixel is transparent then we skip it
			// Color c = msk->get_pixel(src_x, src_y);
			// if (c.a == 0) continue;
			if (msk->get_pixel(src_x, src_y).a != 0) {
				int dst_x = dest_rect.position.x + j;
				int dst_y = dest_rect.position.y + i;

				Color sc = img->get_pixel(src_x, src_y);
				if (sc.a != 0) {
					Color dc = get_pixel(dst_x, dst_y);
					dc = dc.blend(sc);
					set_pixel(dst_x, dst_y, dc);
				}
			}
		}
	}
}

// Repeats `p_pixel` `p_count` times in consecutive memory.
// Results in the original pixel and `p_count - 1` subsequent copies of it.
void Image::_repeat_pixel_over_subsequent_memory(uint8_t* p_pixel, int p_pixel_size, int p_count)
{
	int offset = 1;
	for (int stride = 1; offset + stride <= p_count; stride *= 2) {
		memcpy(p_pixel + offset * p_pixel_size, p_pixel, stride * p_pixel_size);
		offset += stride;
	}
	if (offset < p_count) {
		memcpy(p_pixel + offset * p_pixel_size, p_pixel, (p_count - offset) * p_pixel_size);
	}
}

void Image::fill(const Color& p_color)
{
	if (data.is_empty()) {
		return;
	}
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot fill in compressed image formats.");

	uint8_t* dst_data_ptr = data.ptrw();
	int pixel_size = get_format_pixel_size(format);
	int64_t pixel_count = data.size() / pixel_size;

	// Put first pixel with the format-aware API.
	_set_color_at_ofs(dst_data_ptr, 0, p_color);

	_repeat_pixel_over_subsequent_memory(dst_data_ptr, pixel_size, pixel_count);
}

void Image::fill_rect(const Rect2i& p_rect, const Color& p_color)
{
	if (data.is_empty()) {
		return;
	}
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot fill rect in compressed image formats.");

	Rect2i r = Rect2i(0, 0, width, height).intersection(p_rect.abs());
	if (!r.has_area()) {
		return;
	}

	uint8_t* dst_data_ptr = data.ptrw();

	int pixel_size = get_format_pixel_size(format);

	// Put first pixel with the format-aware API.
	uint8_t* rect_first_pixel_ptr =
		&dst_data_ptr[(r.position.y * width + r.position.x) * pixel_size];
	_set_color_at_ofs(rect_first_pixel_ptr, 0, p_color);

	if (r.size.x == width) {
		// No need to fill rows separately.
		_repeat_pixel_over_subsequent_memory(rect_first_pixel_ptr, pixel_size, width * r.size.y);
	}
	else {
		_repeat_pixel_over_subsequent_memory(rect_first_pixel_ptr, pixel_size, r.size.x);
		for (int y = 1; y < r.size.y; y++) {
			memcpy(rect_first_pixel_ptr + y * width * pixel_size, rect_first_pixel_ptr,
				r.size.x * pixel_size);
		}
	}
}

Color Image::get_pixelv(const Point2i& p_point) const { return get_pixel(p_point.x, p_point.y); }

void Image::_copy_internals_from(const Image& p_image)
{
	format = p_image.format;
	width = p_image.width;
	height = p_image.height;
	mipmaps = p_image.mipmaps;
	data = p_image.data;
}

_FORCE_INLINE_ Color color_from_rgba4444(uint16_t p_col)
{
	float r = ((p_col >> 12) & 0xF) / 15.0;
	float g = ((p_col >> 8) & 0xF) / 15.0;
	float b = ((p_col >> 4) & 0xF) / 15.0;
	float a = (p_col & 0xF) / 15.0;
	return Color(r, g, b, a);
}

_FORCE_INLINE_ uint16_t color_to_rgba4444(Color p_col)
{
	uint16_t rgba = 0;

	rgba = uint16_t(CLAMP(p_col.r * 15.0, 0, 15)) << 12;
	rgba |= uint16_t(CLAMP(p_col.g * 15.0, 0, 15)) << 8;
	rgba |= uint16_t(CLAMP(p_col.b * 15.0, 0, 15)) << 4;
	rgba |= uint16_t(CLAMP(p_col.a * 15.0, 0, 15));

	return rgba;
}

_FORCE_INLINE_ Color color_from_rgb565(uint16_t p_col)
{
	float r = ((p_col >> 11) & 0x1F) / 31.0;
	float g = ((p_col >> 5) & 0x3F) / 63.0;
	float b = (p_col & 0x1F) / 31.0;
	return Color(r, g, b, 1.0);
}

_FORCE_INLINE_ uint16_t color_to_rgb565(Color p_col)
{
	uint16_t rgba = 0;

	rgba = uint16_t(CLAMP(p_col.r * 31.0, 0, 31)) << 11;
	rgba |= uint16_t(CLAMP(p_col.g * 63.0, 0, 63)) << 5;
	rgba |= uint16_t(CLAMP(p_col.b * 31.0, 0, 31));

	return rgba;
}

Color Image::_get_color_at_ofs(const uint8_t* p_ptr, uint32_t p_ofs) const
{
	switch (format) {
	case FORMAT_L8: {
		float l = p_ptr[p_ofs] / 255.0;
		return Color(l, l, l, 1);
	}
	case FORMAT_LA8: {
		float l = p_ptr[p_ofs * 2 + 0] / 255.0;
		float a = p_ptr[p_ofs * 2 + 1] / 255.0;
		return Color(l, l, l, a);
	}
	case FORMAT_R8: {
		float r = p_ptr[p_ofs] / 255.0;
		return Color(r, 0, 0, 1);
	}
	case FORMAT_RG8: {
		float r = p_ptr[p_ofs * 2 + 0] / 255.0;
		float g = p_ptr[p_ofs * 2 + 1] / 255.0;
		return Color(r, g, 0, 1);
	}
	case FORMAT_RGB8: {
		float r = p_ptr[p_ofs * 3 + 0] / 255.0;
		float g = p_ptr[p_ofs * 3 + 1] / 255.0;
		float b = p_ptr[p_ofs * 3 + 2] / 255.0;
		return Color(r, g, b, 1);
	}
	case FORMAT_RGBA8: {
		float r = p_ptr[p_ofs * 4 + 0] / 255.0;
		float g = p_ptr[p_ofs * 4 + 1] / 255.0;
		float b = p_ptr[p_ofs * 4 + 2] / 255.0;
		float a = p_ptr[p_ofs * 4 + 3] / 255.0;
		return Color(r, g, b, a);
	}
	case FORMAT_RGBA4444: {
		return color_from_rgba4444(((uint16_t*)p_ptr)[p_ofs]);
	}
	case FORMAT_RGB565: {
		return color_from_rgb565(((uint16_t*)p_ptr)[p_ofs]);
	}
	case FORMAT_RF: {
		float r = ((float*)p_ptr)[p_ofs];
		return Color(r, 0, 0, 1);
	}
	case FORMAT_RGF: {
		float r = ((float*)p_ptr)[p_ofs * 2 + 0];
		float g = ((float*)p_ptr)[p_ofs * 2 + 1];
		return Color(r, g, 0, 1);
	}
	case FORMAT_RGBF: {
		float r = ((float*)p_ptr)[p_ofs * 3 + 0];
		float g = ((float*)p_ptr)[p_ofs * 3 + 1];
		float b = ((float*)p_ptr)[p_ofs * 3 + 2];
		return Color(r, g, b, 1);
	}
	case FORMAT_RGBAF: {
		float r = ((float*)p_ptr)[p_ofs * 4 + 0];
		float g = ((float*)p_ptr)[p_ofs * 4 + 1];
		float b = ((float*)p_ptr)[p_ofs * 4 + 2];
		float a = ((float*)p_ptr)[p_ofs * 4 + 3];
		return Color(r, g, b, a);
	}
	case FORMAT_RH: {
		uint16_t r = ((uint16_t*)p_ptr)[p_ofs];
		return Color(Math::half_to_float(r), 0, 0, 1);
	}
	case FORMAT_RGH: {
		uint16_t r = ((uint16_t*)p_ptr)[p_ofs * 2 + 0];
		uint16_t g = ((uint16_t*)p_ptr)[p_ofs * 2 + 1];
		return Color(Math::half_to_float(r), Math::half_to_float(g), 0, 1);
	}
	case FORMAT_RGBH: {
		uint16_t r = ((uint16_t*)p_ptr)[p_ofs * 3 + 0];
		uint16_t g = ((uint16_t*)p_ptr)[p_ofs * 3 + 1];
		uint16_t b = ((uint16_t*)p_ptr)[p_ofs * 3 + 2];
		return Color(Math::half_to_float(r), Math::half_to_float(g), Math::half_to_float(b), 1);
	}
	case FORMAT_RGBAH: {
		uint16_t r = ((uint16_t*)p_ptr)[p_ofs * 4 + 0];
		uint16_t g = ((uint16_t*)p_ptr)[p_ofs * 4 + 1];
		uint16_t b = ((uint16_t*)p_ptr)[p_ofs * 4 + 2];
		uint16_t a = ((uint16_t*)p_ptr)[p_ofs * 4 + 3];
		return Color(Math::half_to_float(r), Math::half_to_float(g), Math::half_to_float(b),
			Math::half_to_float(a));
	}
	case FORMAT_RGBE9995: {
		return Color::from_rgbe9995(((uint32_t*)p_ptr)[p_ofs]);
	}
	case FORMAT_R16: {
		float r = ((uint16_t*)p_ptr)[p_ofs] / 65535.0f;
		return Color(r, 0, 0, 1);
	}
	case FORMAT_RG16: {
		float r = ((uint16_t*)p_ptr)[p_ofs * 2 + 0] / 65535.0f;
		float g = ((uint16_t*)p_ptr)[p_ofs * 2 + 1] / 65535.0f;
		return Color(r, g, 0, 1);
	}
	case FORMAT_RGB16: {
		float r = ((uint16_t*)p_ptr)[p_ofs * 3 + 0] / 65535.0f;
		float g = ((uint16_t*)p_ptr)[p_ofs * 3 + 1] / 65535.0f;
		float b = ((uint16_t*)p_ptr)[p_ofs * 3 + 2] / 65535.0f;
		return Color(r, g, b, 1);
	}
	case FORMAT_RGBA16: {
		float r = ((uint16_t*)p_ptr)[p_ofs * 4 + 0] / 65535.0f;
		float g = ((uint16_t*)p_ptr)[p_ofs * 4 + 1] / 65535.0f;
		float b = ((uint16_t*)p_ptr)[p_ofs * 4 + 2] / 65535.0f;
		float a = ((uint16_t*)p_ptr)[p_ofs * 4 + 3] / 65535.0f;
		return Color(r, g, b, a);
	}
	case FORMAT_R16I: {
		uint16_t r = ((uint16_t*)p_ptr)[p_ofs];
		return Color(r, 0, 0, 1);
	}
	case FORMAT_RG16I: {
		uint16_t r = ((uint16_t*)p_ptr)[p_ofs * 2 + 0];
		uint16_t g = ((uint16_t*)p_ptr)[p_ofs * 2 + 1];
		return Color(r, g, 0, 1);
	}
	case FORMAT_RGB16I: {
		uint16_t r = ((uint16_t*)p_ptr)[p_ofs * 3 + 0];
		uint16_t g = ((uint16_t*)p_ptr)[p_ofs * 3 + 1];
		uint16_t b = ((uint16_t*)p_ptr)[p_ofs * 3 + 2];
		return Color(r, g, b, 1);
	}
	case FORMAT_RGBA16I: {
		uint16_t r = ((uint16_t*)p_ptr)[p_ofs * 4 + 0];
		uint16_t g = ((uint16_t*)p_ptr)[p_ofs * 4 + 1];
		uint16_t b = ((uint16_t*)p_ptr)[p_ofs * 4 + 2];
		uint16_t a = ((uint16_t*)p_ptr)[p_ofs * 4 + 3];
		return Color(r, g, b, a);
	}

	default: {
		ERR_FAIL_V_MSG(Color(), "Can't get_pixel() on compressed image, sorry.");
	}
	}
}

void Image::_set_color_at_ofs(uint8_t* r_ptr, uint32_t p_ofs, const Color& p_color)
{
	switch (format) {
	case FORMAT_L8: {
		r_ptr[p_ofs] = uint8_t(CLAMP(p_color.get_v() * 255.0, 0, 255));
	} break;
	case FORMAT_LA8: {
		r_ptr[p_ofs * 2 + 0] = uint8_t(CLAMP(p_color.get_v() * 255.0, 0, 255));
		r_ptr[p_ofs * 2 + 1] = uint8_t(CLAMP(p_color.a * 255.0, 0, 255));
	} break;
	case FORMAT_R8: {
		r_ptr[p_ofs] = uint8_t(CLAMP(p_color.r * 255.0, 0, 255));
	} break;
	case FORMAT_RG8: {
		r_ptr[p_ofs * 2 + 0] = uint8_t(CLAMP(p_color.r * 255.0, 0, 255));
		r_ptr[p_ofs * 2 + 1] = uint8_t(CLAMP(p_color.g * 255.0, 0, 255));
	} break;
	case FORMAT_RGB8: {
		r_ptr[p_ofs * 3 + 0] = uint8_t(CLAMP(p_color.r * 255.0, 0, 255));
		r_ptr[p_ofs * 3 + 1] = uint8_t(CLAMP(p_color.g * 255.0, 0, 255));
		r_ptr[p_ofs * 3 + 2] = uint8_t(CLAMP(p_color.b * 255.0, 0, 255));
	} break;
	case FORMAT_RGBA8: {
		r_ptr[p_ofs * 4 + 0] = uint8_t(CLAMP(p_color.r * 255.0, 0, 255));
		r_ptr[p_ofs * 4 + 1] = uint8_t(CLAMP(p_color.g * 255.0, 0, 255));
		r_ptr[p_ofs * 4 + 2] = uint8_t(CLAMP(p_color.b * 255.0, 0, 255));
		r_ptr[p_ofs * 4 + 3] = uint8_t(CLAMP(p_color.a * 255.0, 0, 255));
	} break;
	case FORMAT_RGBA4444: {
		((uint16_t*)r_ptr)[p_ofs] = color_to_rgba4444(p_color);
	} break;
	case FORMAT_RGB565: {
		((uint16_t*)r_ptr)[p_ofs] = color_to_rgb565(p_color);
	} break;
	case FORMAT_RF: {
		((float*)r_ptr)[p_ofs] = p_color.r;
	} break;
	case FORMAT_RGF: {
		((float*)r_ptr)[p_ofs * 2 + 0] = p_color.r;
		((float*)r_ptr)[p_ofs * 2 + 1] = p_color.g;
	} break;
	case FORMAT_RGBF: {
		((float*)r_ptr)[p_ofs * 3 + 0] = p_color.r;
		((float*)r_ptr)[p_ofs * 3 + 1] = p_color.g;
		((float*)r_ptr)[p_ofs * 3 + 2] = p_color.b;
	} break;
	case FORMAT_RGBAF: {
		((float*)r_ptr)[p_ofs * 4 + 0] = p_color.r;
		((float*)r_ptr)[p_ofs * 4 + 1] = p_color.g;
		((float*)r_ptr)[p_ofs * 4 + 2] = p_color.b;
		((float*)r_ptr)[p_ofs * 4 + 3] = p_color.a;
	} break;
	case FORMAT_RH: {
		((uint16_t*)r_ptr)[p_ofs] = Math::make_half_float(p_color.r);
	} break;
	case FORMAT_RGH: {
		((uint16_t*)r_ptr)[p_ofs * 2 + 0] = Math::make_half_float(p_color.r);
		((uint16_t*)r_ptr)[p_ofs * 2 + 1] = Math::make_half_float(p_color.g);
	} break;
	case FORMAT_RGBH: {
		((uint16_t*)r_ptr)[p_ofs * 3 + 0] = Math::make_half_float(p_color.r);
		((uint16_t*)r_ptr)[p_ofs * 3 + 1] = Math::make_half_float(p_color.g);
		((uint16_t*)r_ptr)[p_ofs * 3 + 2] = Math::make_half_float(p_color.b);
	} break;
	case FORMAT_RGBAH: {
		((uint16_t*)r_ptr)[p_ofs * 4 + 0] = Math::make_half_float(p_color.r);
		((uint16_t*)r_ptr)[p_ofs * 4 + 1] = Math::make_half_float(p_color.g);
		((uint16_t*)r_ptr)[p_ofs * 4 + 2] = Math::make_half_float(p_color.b);
		((uint16_t*)r_ptr)[p_ofs * 4 + 3] = Math::make_half_float(p_color.a);
	} break;
	case FORMAT_RGBE9995: {
		((uint32_t*)r_ptr)[p_ofs] = p_color.to_rgbe9995();
	} break;
	case FORMAT_R16: {
		((uint16_t*)r_ptr)[p_ofs] = uint16_t(CLAMP(p_color.r * 65535.0, 0, 65535));
	} break;
	case FORMAT_RG16: {
		((uint16_t*)r_ptr)[p_ofs * 2 + 0] = uint16_t(CLAMP(p_color.r * 65535.0, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 2 + 1] = uint16_t(CLAMP(p_color.g * 65535.0, 0, 65535));
	} break;
	case FORMAT_RGB16: {
		((uint16_t*)r_ptr)[p_ofs * 3 + 0] = uint16_t(CLAMP(p_color.r * 65535.0, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 3 + 1] = uint16_t(CLAMP(p_color.g * 65535.0, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 3 + 2] = uint16_t(CLAMP(p_color.b * 65535.0, 0, 65535));
	} break;
	case FORMAT_RGBA16: {
		((uint16_t*)r_ptr)[p_ofs * 4 + 0] = uint16_t(CLAMP(p_color.r * 65535.0, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 4 + 1] = uint16_t(CLAMP(p_color.g * 65535.0, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 4 + 2] = uint16_t(CLAMP(p_color.b * 65535.0, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 4 + 3] = uint16_t(CLAMP(p_color.a * 65535.0, 0, 65535));
	} break;
	case FORMAT_R16I: {
		((uint16_t*)r_ptr)[p_ofs] = uint16_t(CLAMP(p_color.r, 0, 65535));
	} break;
	case FORMAT_RG16I: {
		((uint16_t*)r_ptr)[p_ofs * 2 + 0] = uint16_t(CLAMP(p_color.r, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 2 + 1] = uint16_t(CLAMP(p_color.g, 0, 65535));
	} break;
	case FORMAT_RGB16I: {
		((uint16_t*)r_ptr)[p_ofs * 3 + 0] = uint16_t(CLAMP(p_color.r, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 3 + 1] = uint16_t(CLAMP(p_color.g, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 3 + 2] = uint16_t(CLAMP(p_color.b, 0, 65535));
	} break;
	case FORMAT_RGBA16I: {
		((uint16_t*)r_ptr)[p_ofs * 4 + 0] = uint16_t(CLAMP(p_color.r, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 4 + 1] = uint16_t(CLAMP(p_color.g, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 4 + 2] = uint16_t(CLAMP(p_color.b, 0, 65535));
		((uint16_t*)r_ptr)[p_ofs * 4 + 3] = uint16_t(CLAMP(p_color.a, 0, 65535));
	} break;

	default: {
		ERR_FAIL_MSG("Can't set_pixel() on compressed image, sorry.");
	}
	}
}

Color Image::get_pixel(int p_x, int p_y) const
{
#ifdef DEBUG_ENABLED
	ERR_FAIL_INDEX_V(p_x, width, Color());
	ERR_FAIL_INDEX_V(p_y, height, Color());
#endif

	uint32_t ofs = p_y * width + p_x;
	return _get_color_at_ofs(data.ptr(), ofs);
}

void Image::set_pixelv(const Point2i& p_point, const Color& p_color)
{
	set_pixel(p_point.x, p_point.y, p_color);
}

void Image::set_pixel(int p_x, int p_y, const Color& p_color)
{
#ifdef DEBUG_ENABLED
	ERR_FAIL_INDEX(p_x, width);
	ERR_FAIL_INDEX(p_y, height);
#endif

	uint32_t ofs = p_y * width + p_x;
	_set_color_at_ofs(data.ptrw(), ofs, p_color);
}

const uint8_t* Image::ptr() const { return data.ptr(); }

uint8_t* Image::ptrw() { return data.ptrw(); }

int64_t Image::get_data_size() const { return data.size(); }

void Image::adjust_bcs(float p_brightness, float p_contrast, float p_saturation)
{
	ERR_FAIL_COND_MSG(is_compressed(), "Cannot adjust_bcs in compressed image formats.");

	uint8_t* w = data.ptrw();
	uint32_t pixel_size = get_format_pixel_size(format);
	uint32_t pixel_count = data.size() / pixel_size;

	for (uint32_t i = 0; i < pixel_count; i++) {
		Color c = _get_color_at_ofs(w, i);
		Vector3 rgb(c.r, c.g, c.b);

		rgb *= p_brightness;
		rgb = Vector3(0.5, 0.5, 0.5).lerp(rgb, p_contrast);
		float center = (rgb.x + rgb.y + rgb.z) / 3.0;
		rgb = Vector3(center, center, center).lerp(rgb, p_saturation);
		c.r = rgb.x;
		c.g = rgb.y;
		c.b = rgb.z;
		_set_color_at_ofs(w, i, c);
	}
}

Image::UsedChannels Image::detect_used_channels(CompressSource p_source) const
{
	ERR_FAIL_COND_V(data.is_empty(), USED_CHANNELS_RGBA);
	ERR_FAIL_COND_V(is_compressed(), USED_CHANNELS_RGBA);

	if (p_source == COMPRESS_SOURCE_NORMAL) {
		return USED_CHANNELS_RG; // Normal maps only use RG channels.
	}

	if (format == FORMAT_L8) {
		return USED_CHANNELS_L; // Grayscale only cannot have any channel less.
	}
	else if (format == FORMAT_R8 || format == FORMAT_RH || format == FORMAT_RF ||
			   format == FORMAT_R16 || format == FORMAT_R16I) {
		return USED_CHANNELS_R; // Red only cannot have any channel less.
	}

	const bool supports_alpha = format == FORMAT_RGBA8 || format == FORMAT_RGBA4444 ||
								format == FORMAT_RGBAH || format == FORMAT_RGBAF ||
								format == FORMAT_RGBA16 || format == FORMAT_RGBA16I;
	bool r = false, g = false, b = false, a = false, c = false;

	const uint8_t* data_ptr = data.ptr();
	const uint32_t data_total = width * height;

	for (uint32_t i = 0; i < data_total; i++) {
		Color col = _get_color_at_ofs(data_ptr, i);

		if (!r && col.r > 0.001) {
			r = true;
		}
		if (!g && col.g > 0.001) {
			g = true;
		}
		if (!b && col.b > 0.001) {
			b = true;
		}
		if (!a && col.a < 0.999) {
			a = true;
		}

		if (col.r != col.b || col.r != col.g || col.b != col.g) {
			c = true; // The image is not grayscale.
		}

		if (r && g && b && c) {
			// All channels are used, no need to continue.
			if (!supports_alpha) {
				break;
			}
			else if (a) {
				break;
			}
		}
	}

	UsedChannels used_channels;

	if (!c) {
		// Uniform RGB (grayscale).
		if (a) {
			used_channels = USED_CHANNELS_LA;
		}
		else {
			used_channels = USED_CHANNELS_L;
		}
	}
	else {
		// Colored image.
		if (a) {
			used_channels = USED_CHANNELS_RGBA;
		}
		else if (b) {
			used_channels = USED_CHANNELS_RGB;
		}
		else if (g) {
			used_channels = USED_CHANNELS_RG;
		}
		else {
			used_channels = USED_CHANNELS_R;
		}
	}

	if (p_source == COMPRESS_SOURCE_SRGB &&
		(used_channels == USED_CHANNELS_R || used_channels == USED_CHANNELS_RG)) {
		used_channels = USED_CHANNELS_RGB; // R and RG do not support SRGB.
	}

	return used_channels;
}

void Image::optimize_channels()
{
	switch (detect_used_channels()) {
	case USED_CHANNELS_L:
		convert(FORMAT_L8);
		break;
	case USED_CHANNELS_LA:
		convert(FORMAT_LA8);
		break;
	case USED_CHANNELS_R:
		convert(FORMAT_R8);
		break;
	case USED_CHANNELS_RG:
		convert(FORMAT_RG8);
		break;
	case USED_CHANNELS_RGB:
		convert(FORMAT_RGB8);
		break;
	case USED_CHANNELS_RGBA:
		convert(FORMAT_RGBA8);
		break;
	}
}

void Image::normal_map_to_xy()
{
	convert(Image::FORMAT_RGBA8);

	{
		int len = data.size() / 4;
		uint8_t* data_ptr = data.ptrw();

		for (int i = 0; i < len; i++) {
			data_ptr[(i << 2) + 3] = data_ptr[(i << 2) + 0]; // x to w
			data_ptr[(i << 2) + 0] = data_ptr[(i << 2) + 1]; // y to xz
			data_ptr[(i << 2) + 2] = data_ptr[(i << 2) + 1];
		}
	}

	convert(Image::FORMAT_LA8);
}

Ref<Image> Image::rgbe_to_srgb()
{
	if (data.is_empty()) {
		return Ref<Image>();
	}

	ERR_FAIL_COND_V(format != FORMAT_RGBE9995, Ref<Image>());

	Ref<Image> new_image = create_empty(width, height, false, Image::FORMAT_RGB8);

	for (int row = 0; row < height; row++) {
		for (int col = 0; col < width; col++) {
			new_image->set_pixel(col, row, get_pixel(col, row).linear_to_srgb());
		}
	}

	if (has_mipmaps()) {
		new_image->generate_mipmaps();
	}

	return new_image;
}

Ref<Image> Image::get_image_from_mipmap(int p_mipmap) const
{
	int64_t ofs, size;
	int w, h;
	get_mipmap_offset_size_and_dimensions(p_mipmap, ofs, size, w, h);

	Vector<uint8_t> new_data;
	new_data.resize(size);

	{
		uint8_t* wr = new_data.ptrw();
		const uint8_t* rd = data.ptr();
		memcpy(wr, rd + ofs, size);
	}

	Ref<Image> image;
	image.instantiate();
	image->width = w;
	image->height = h;
	image->format = format;
	image->data = new_data;

	image->mipmaps = false;
	return image;
}

void Image::bump_map_to_normal_map(float p_bump_scale)
{
	ERR_FAIL_COND(is_compressed());
	clear_mipmaps();
	convert(Image::FORMAT_RF);

	Vector<uint8_t> result_image; // rgba output
	result_image.resize(width * height * 4);

	{
		const uint8_t* rp = data.ptr();
		uint8_t* wp = result_image.ptrw();

		ERR_FAIL_NULL(rp);

		unsigned char* write_ptr = wp;
		float* read_ptr = (float*)rp;

		for (int ty = 0; ty < height; ty++) {
			int py = ty + 1;
			if (py >= height) {
				py -= height;
			}

			for (int tx = 0; tx < width; tx++) {
				int px = tx + 1;
				if (px >= width) {
					px -= width;
				}
				float here = read_ptr[ty * width + tx];
				float to_right = read_ptr[ty * width + px];
				float above = read_ptr[py * width + tx];
				Vector3 up = Vector3(0, 1, (here - above) * p_bump_scale);
				Vector3 across = Vector3(1, 0, (to_right - here) * p_bump_scale);

				Vector3 normal = across.cross(up);
				normal.normalize();

				write_ptr[((ty * width + tx) << 2) + 0] = (127.5 + normal.x * 127.5);
				write_ptr[((ty * width + tx) << 2) + 1] = (127.5 + normal.y * 127.5);
				write_ptr[((ty * width + tx) << 2) + 2] = (127.5 + normal.z * 127.5);
				write_ptr[((ty * width + tx) << 2) + 3] = 255;
			}
		}
	}
	format = FORMAT_RGBA8;
	data = result_image;
}

bool Image::detect_signed(bool p_include_mips) const
{
	ERR_FAIL_COND_V(is_compressed(), false);

	if (format >= Image::FORMAT_RH && format <= Image::FORMAT_RGBAH) {
		const uint16_t* img_data = reinterpret_cast<const uint16_t*>(data.ptr());
		const uint64_t img_size = p_include_mips
									  ? (data.size() / 2)
									  : (width * height * get_format_pixel_size(format) / 2);

		for (uint64_t i = 0; i < img_size; i++) {
			if ((img_data[i] & 0x8000) != 0 && (img_data[i] & 0x7fff) != 0) {
				return true;
			}
		}

	}
	else if (format >= Image::FORMAT_RF && format <= Image::FORMAT_RGBAF) {
		const uint32_t* img_data = reinterpret_cast<const uint32_t*>(data.ptr());
		const uint64_t img_size = p_include_mips
									  ? (data.size() / 4)
									  : (width * height * get_format_pixel_size(format) / 4);

		for (uint64_t i = 0; i < img_size; i++) {
			if ((img_data[i] & 0x80000000) != 0 && (img_data[i] & 0x7fffffff) != 0) {
				return true;
			}
		}
	}

	return false;
}

void Image::srgb_to_linear()
{
	if (data.is_empty()) {
		return;
	}

	static const uint8_t srgb2lin[256] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1,
		1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 5, 5, 5, 5, 6, 6, 6, 6, 7, 7, 7,
		8, 8, 8, 9, 9, 9, 10, 10, 10, 11, 11, 11, 12, 12, 13, 13, 13, 14, 14, 15, 15, 16, 16, 16,
		17, 17, 18, 18, 19, 19, 20, 20, 21, 22, 22, 23, 23, 24, 24, 25, 26, 26, 27, 27, 28, 29, 29,
		30, 31, 31, 32, 33, 33, 34, 35, 36, 36, 37, 38, 38, 39, 40, 41, 42, 42, 43, 44, 45, 46, 47,
		47, 48, 49, 50, 51, 52, 53, 54, 55, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68,
		70, 71, 72, 73, 74, 75, 76, 77, 78, 80, 81, 82, 83, 84, 85, 87, 88, 89, 90, 92, 93, 94, 95,
		97, 98, 99, 101, 102, 103, 105, 106, 107, 109, 110, 112, 113, 114, 116, 117, 119, 120, 122,
		123, 125, 126, 128, 129, 131, 132, 134, 135, 137, 139, 140, 142, 144, 145, 147, 148, 150,
		152, 153, 155, 157, 159, 160, 162, 164, 166, 167, 169, 171, 173, 175, 176, 178, 180, 182,
		184, 186, 188, 190, 192, 193, 195, 197, 199, 201, 203, 205, 207, 209, 211, 213, 215, 218,
		220, 222, 224, 226, 228, 230, 232, 235, 237, 239, 241, 243, 245, 248, 250, 252, 255};

	ERR_FAIL_COND(format != FORMAT_RGB8 && format != FORMAT_RGBA8);

	if (format == FORMAT_RGBA8) {
		int len = data.size() / 4;
		uint8_t* data_ptr = data.ptrw();

		for (int i = 0; i < len; i++) {
			data_ptr[(i << 2) + 0] = srgb2lin[data_ptr[(i << 2) + 0]];
			data_ptr[(i << 2) + 1] = srgb2lin[data_ptr[(i << 2) + 1]];
			data_ptr[(i << 2) + 2] = srgb2lin[data_ptr[(i << 2) + 2]];
		}

	}
	else if (format == FORMAT_RGB8) {
		int len = data.size() / 3;
		uint8_t* data_ptr = data.ptrw();

		for (int i = 0; i < len; i++) {
			data_ptr[(i * 3) + 0] = srgb2lin[data_ptr[(i * 3) + 0]];
			data_ptr[(i * 3) + 1] = srgb2lin[data_ptr[(i * 3) + 1]];
			data_ptr[(i * 3) + 2] = srgb2lin[data_ptr[(i * 3) + 2]];
		}
	}
}

void Image::linear_to_srgb()
{
	if (data.is_empty()) {
		return;
	}

	static const uint8_t lin2srgb[256] = {0, 12, 21, 28, 33, 38, 42, 46, 49, 52, 55, 58, 61, 63, 66,
		68, 70, 73, 75, 77, 79, 81, 82, 84, 86, 88, 89, 91, 93, 94, 96, 97, 99, 100, 102, 103, 104,
		106, 107, 109, 110, 111, 112, 114, 115, 116, 117, 118, 120, 121, 122, 123, 124, 125, 126,
		127, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 142, 143, 144,
		145, 146, 147, 148, 149, 150, 151, 151, 152, 153, 154, 155, 156, 157, 157, 158, 159, 160,
		161, 161, 162, 163, 164, 165, 165, 166, 167, 168, 168, 169, 170, 171, 171, 172, 173, 174,
		174, 175, 176, 176, 177, 178, 179, 179, 180, 181, 181, 182, 183, 183, 184, 185, 185, 186,
		187, 187, 188, 189, 189, 190, 191, 191, 192, 193, 193, 194, 194, 195, 196, 196, 197, 197,
		198, 199, 199, 200, 201, 201, 202, 202, 203, 204, 204, 205, 205, 206, 206, 207, 208,
 208,
		209, 209, 210, 210, 211, 212, 212, 213, 213, 214, 214, 215, 215, 216, 217, 217, 218, 218,
		219, 219, 220, 220, 221, 221, 222, 222, 223, 223, 224, 224, 225, 226, 226, 227, 227, 228,
		228, 229, 229, 230, 230, 231, 231, 232, 232, 233, 233, 234, 234, 235, 235, 236, 236, 237,
		237, 237, 238, 238, 239, 239, 240, 240, 241, 241, 242, 242, 243, 243, 244, 244, 245, 245,
		245, 246, 246, 247, 247, 248, 248, 249, 249, 250, 250, 251, 251, 251, 252, 252, 253, 253,
		254, 254, 255};

	ERR_FAIL_COND(format != FORMAT_RGB8 && format != FORMAT_RGBA8);

	if (format == FORMAT_RGBA8) {
		int len = data.size() / 4;
		uint8_t* data_ptr = data.ptrw();

		for (int i = 0; i < len; i++) {
			data_ptr[(i << 2) + 0] = lin2srgb[data_ptr[(i << 2) + 0]];
			data_ptr[(i << 2) + 1] = lin2srgb[data_ptr[(i << 2) + 1]];
			data_ptr[(i << 2) + 2] = lin2srgb[data_ptr[(i << 2) + 2]];
		}

	}
	else if (format == FORMAT_RGB8) {
		int len = data.size() / 3;
		uint8_t* data_ptr = data.ptrw();

		for (int i = 0; i < len; i++) {
			data_ptr[(i * 3) + 0] = lin2srgb[data_ptr[(i * 3) + 0]];
			data_ptr[(i * 3) + 1] = lin2srgb[data_ptr[(i * 3) + 1]];
			data_ptr[(i * 3) + 2] = lin2srgb[data_ptr[(i * 3) + 2]];
		}
	}
}

void Image::premultiply_alpha()
{
	if (data.is_empty()) {
		return;
	}

	if (format != FORMAT_RGBA8) {
		return; // not needed
	}

	uint8_t* data_ptr = data.ptrw();

	for (int i = 0; i < height; i++) {
		for (int j = 0; j < width; j++) {
			uint8_t* ptr = &data_ptr[(i * width + j) * 4];

			ptr[0] = (uint16_t(ptr[0]) * uint16_t(ptr[3]) + 255U) >> 8;
			ptr[1] = (uint16_t(ptr[1]) * uint16_t(ptr[3]) + 255U) >> 8;
			ptr[2] = (uint16_t(ptr[2]) * uint16_t(ptr[3]) + 255U) >> 8;
		}
	}
}

void Image::fix_alpha_edges()
{
	if (data.is_empty()) {
		return;
	}

	if (format != FORMAT_RGBA8) {
		return; // not needed
	}

	Vector<uint8_t> dcopy = data;
	const uint8_t* srcptr = dcopy.ptr();

	uint8_t* data_ptr = data.ptrw();

	const int max_radius = 4;
	const int alpha_threshold = 20;
	const int max_dist = 0x7FFFFFFF;

	for (int i = 0; i < height; i++) {
		for (int j = 0; j < width; j++) {
			const uint8_t* rptr = &srcptr[(i * width + j) * 4];
			uint8_t* wptr = &data_ptr[(i * width + j) * 4];

			if (rptr[3] >= alpha_threshold) {
				continue;
			}

			int closest_dist = max_dist;
			uint8_t closest_color[3] = {0};

			int from_x = MAX(0, j - max_radius);
			int to_x = MIN(width - 1, j + max_radius);
			int from_y = MAX(0, i - max_radius);
			int to_y = MIN(height - 1, i + max_radius);

			for (int k = from_y; k <= to_y; k++) {
				for (int l = from_x; l <= to_x; l++) {
					int dy = i - k;
					int dx = j - l;
					int dist = dy * dy + dx * dx;
					if (dist >= closest_dist) {
						continue;
					}

					const uint8_t* rp2 = &srcptr[(k * width + l) << 2];

					if (rp2[3] < alpha_threshold) {
						continue;
					}

					closest_dist = dist;
					closest_color[0] = rp2[0];
					closest_color[1] = rp2[1];
					closest_color[2] = rp2[2];
				}
			}

			if (closest_dist != max_dist) {
				wptr[0] = closest_color[0];
				wptr[1] = closest_color[1];
				wptr[2] = closest_color[2];
			}
		}
	}
}

String Image::get_format_name(Format p_format)
{
	ERR_FAIL_INDEX_V(p_format, FORMAT_MAX, String());
	return format_names[p_format];
}

uint32_t Image::get_format_component_mask(Format p_format)
{
	const uint32_t r = 1;
	const uint32_t rg = 3;
	const uint32_t rgb = 7;
	const uint32_t rgba = 15;

	switch (p_format) {
	case FORMAT_L8:
		return rgb;
	case FORMAT_LA8:
		return rgba;
	case FORMAT_R8:
		return r;
	case FORMAT_RG8:
		return rg;
	case FORMAT_RGB8:
		return rgb;
	case FORMAT_RGBA8:
		return rgba;
	case FORMAT_RGBA4444:
		return rgba;
	case FORMAT_RGB565:
		return rgb;
	case FORMAT_RF:
		return r;
	case FORMAT_RGF:
		return rg;
	case FORMAT_RGBF:
		return rgb;
	case FORMAT_RGBAF:
		return rgba;
	case FORMAT_RH:
		return r;
	case FORMAT_RGH:
		return rg;
	case FORMAT_RGBH:
		return rgb;
	case FORMAT_RGBAH:
		return rgba;
	case FORMAT_RGBE9995:
		return rgb;
	case FORMAT_DXT1:
		return rgb;
	case FORMAT_DXT3:
		return rgba;
	case FORMAT_DXT5:
		return rgba;
	case FORMAT_RGTC_R:
		return r;
	case FORMAT_RGTC_RG:
		return rg;
	case FORMAT_BPTC_RGBA:
		return rgba;
	case FORMAT_BPTC_RGBF:
		return rgb;
	case FORMAT_BPTC_RGBFU:
		return rgb;
	case FORMAT_ETC:
		return rgb;
	case FORMAT_ETC2_R11:
		return r;
	case FORMAT_ETC2_R11S:
		return r;
	case FORMAT_ETC2_RG11:
		return rg;
	case FORMAT_ETC2_RG11S:
		return rg;
	case FORMAT_ETC2_RGB8:
		return rgb;
	case FORMAT_ETC2_RGBA8:
		return rgba;
	case FORMAT_ETC2_RGB8A1:
		return rgba;
	case FORMAT_ETC2_RA_AS_RG:
		return rg;
	case FORMAT_DXT5_RA_AS_RG:
		return rg;
	case FORMAT_ASTC_4x4:
		return rgba;
	case FORMAT_ASTC_4x4_HDR:
		return rgba;
	case FORMAT_ASTC_6x6:
		return rgba;
	case FORMAT_ASTC_6x6_HDR:
		return rgba;
	case FORMAT_ASTC_8x8:
		return rgba;
	case FORMAT_ASTC_8x8_HDR:
		return rgba;
	case FORMAT_R16:
		return r;
	case FORMAT_RG16:
		return rg;
	case FORMAT_RGB16:
		return rgb;
	case FORMAT_RGBA16:
		return rgba;
	case FORMAT_R16I:
		return r;
	case FORMAT_RG16I:
		return rg;
	case FORMAT_RGB16I:
		return rgb;
	case FORMAT_RGBA16I:
		return rgba;
	default:
		ERR_PRINT("Unhandled format.");
		return rgba;
	}
}

Error Image::load_png_from_buffer(const Vector<uint8_t>& p_array)
{
	return _load_from_buffer(p_array, _png_mem_loader_func);
}

Error Image::load_jpg_from_buffer(const Vector<uint8_t>& p_array)
{
	return _load_from_buffer(p_array, _jpg_mem_loader_func);
}

Error Image::load_exr_from_buffer(const Vector<uint8_t>& p_array)
{
	ERR_FAIL_NULL_V_MSG(_exr_mem_loader_func, ERR_UNAVAILABLE,
		"The TinyEXR module isn't enabled. Recompile the Godot editor or export template binary "
		"with the `tinyexr_export_templates=yes` SCons option.");
	return _load_from_buffer(p_array, _exr_mem_loader_func);
}

Error Image::load_webp_from_buffer(const Vector<uint8_t>& p_array)
{
	return _load_from_buffer(p_array, _webp_mem_loader_func);
}

Error Image::load_tga_from_buffer(const Vector<uint8_t>& p_array)
{
	ERR_FAIL_NULL_V_MSG(_tga_mem_loader_func, ERR_UNAVAILABLE,
		"The TGA module isn't enabled. Recompile the Godot editor or export template binary with "
		"the `module_tga_enabled=yes` SCons option.");
	return _load_from_buffer(p_array, _tga_mem_loader_func);
}

Error Image::load_bmp_from_buffer(const Vector<uint8_t>& p_array)
{
	ERR_FAIL_NULL_V_MSG(_bmp_mem_loader_func, ERR_UNAVAILABLE,
		"The BMP module isn't enabled. Recompile the Godot editor or export template binary with "
		"the `module_bmp_enabled=yes` SCons option.");
	return _load_from_buffer(p_array, _bmp_mem_loader_func);
}

Error Image::load_dds_from_buffer(const Vector<uint8_t>& p_array)
{
	ERR_FAIL_NULL_V_MSG(_dds_mem_loader_func, ERR_UNAVAILABLE,
		"The DDS module isn't enabled. Recompile the Godot editor or export template binary with "
		"the `module_dds_enabled=yes` SCons option.");
	return _load_from_buffer(p_array, _dds_mem_loader_func);
}

Error Image::load_svg_from_buffer(const Vector<uint8_t>& p_array, float p_scale)
{
	ERR_FAIL_NULL_V_MSG(_svg_scalable_mem_loader_func, ERR_UNAVAILABLE,
		"The SVG module isn't enabled. Recompile the Godot editor or export template binary with "
		"the `module_svg_enabled=yes` SCons option.");

	int buffer_size = p_array.size();

	ERR_FAIL_COND_V(buffer_size == 0, ERR_INVALID_PARAMETER);

	Ref<Image> image = _svg_scalable_mem_loader_func(p_array.ptr(), buffer_size, p_scale);
	ERR_FAIL_COND_V(image.is_null(), ERR_PARSE_ERROR);

	copy_internals_from(image);

	return OK;
}

Error Image::load_svg_from_string(const String& p_svg_str, float p_scale)
{
	return load_svg_from_buffer(p_svg_str.to_utf8_buffer(), p_scale);
}

Error Image::load_ktx_from_buffer(const Vector<uint8_t>& p_array)
{
	ERR_FAIL_NULL_V_MSG(_ktx_mem_loader_func, ERR_UNAVAILABLE,
		"The KTX module isn't enabled. Recompile the Godot editor or export template binary with "
		"the `module_ktx_enabled=yes` SCons option.");
	return _load_from_buffer(p_array, _ktx_mem_loader_func);
}

void Image::convert_rg_to_ra_rgba8()
{
	ERR_FAIL_COND(format != FORMAT_RGBA8);
	ERR_FAIL_COND(data.is_empty());

	int s = data.size();
	uint8_t* w = data.ptrw();
	for (int i = 0; i < s; i += 4) {
		w[i + 3] = w[i + 1];
		w[i + 1] = 0;
		w[i + 2] = 0;
	}
}

void Image::convert_ra_rgba8_to_rg()
{
	ERR_FAIL_COND(format != FORMAT_RGBA8);
	ERR_FAIL_COND(data.is_empty());

	int s = data.size();
	uint8_t* w = data.ptrw();
	for (int i = 0; i < s; i += 4) {
		w[i + 1] = w[i + 3];
		w[i + 2] = 0;
		w[i + 3] = 255;
	}
}

void Image::convert_rgba8_to_bgra8()
{
	ERR_FAIL_COND(format != FORMAT_RGBA8);
	ERR_FAIL_COND(data.is_empty());

	int s = data.size();
	uint8_t* w = data.ptrw();
	for (int i = 0; i < s; i += 4) {
		uint8_t r = w[i];
		w[i] = w[i + 2]; // Swap R to B
		w[i + 2] = r;	 // Swap B to R
	}
}

Error Image::_load_from_buffer(const Vector<uint8_t>& p_array, ImageMemLoadFunc p_loader)
{
	int buffer_size = p_array.size();

	ERR_FAIL_COND_V(buffer_size == 0, ERR_INVALID_PARAMETER);
	ERR_FAIL_NULL_V(p_loader, ERR_INVALID_PARAMETER);

	const uint8_t* r = p_array.ptr();

	Ref<Image> image = p_loader(r, buffer_size);
	ERR_FAIL_COND_V(image.is_null(), ERR_PARSE_ERROR);

	copy_internals_from(image);

	return OK;
}

void Image::average_4_uint8(
	uint8_t& p_out, const uint8_t& p_a, const uint8_t& p_b, const uint8_t& p_c, const uint8_t& p_d)
{
	p_out = static_cast<uint8_t>((p_a + p_b + p_c + p_d + 2) >> 2);
}

void Image::average_4_float(
	float& p_out, const float& p_a, const float& p_b, const float& p_c, const float& p_d)
{
	p_out = (p_a + p_b + p_c + p_d) * 0.25f;
}

void Image::average_4_half(uint16_t& p_out, const uint16_t& p_a, const uint16_t& p_b,
	const uint16_t& p_c, const uint16_t& p_d)
{
	p_out = Math::make_half_float((Math::half_to_float(p_a) + Math::half_to_float(p_b) +
									  Math::half_to_float(p_c) + Math::half_to_float(p_d)) *
								  0.25f);
}

void Image::average_4_rgbe9995(uint32_t& p_out, const uint32_t& p_a, const uint32_t& p_b,
	const uint32_t& p_c, const uint32_t& p_d)
{
	p_out = ((Color::from_rgbe9995(p_a) + Color::from_rgbe9995(p_b) + Color::from_rgbe9995(p_c) +
				 Color::from_rgbe9995(p_d)) *
			 0.25f)
				.to_rgbe9995();
}

void Image::average_4_uint16(uint16_t& p_out, const uint16_t& p_a, const uint16_t& p_b,
	const uint16_t& p_c, const uint16_t& p_d)
{
	p_out = static_cast<uint16_t>((p_a + p_b + p_c + p_d + 2) >> 2);
}

void Image::average_4_rgba4444(uint16_t& p_out, const uint16_t& p_a, const uint16_t& p_b,
	const uint16_t& p_c, const uint16_t& p_d)
{
	p_out = color_to_rgba4444((color_from_rgba4444(p_a) + color_from_rgba4444(p_b) +
								  color_from_rgba4444(p_c) + color_from_rgba4444(p_d)) *
							  0.25f);
}

void Image::average_4_rgb565(uint16_t& p_out, const uint16_t& p_a, const uint16_t& p_b,
	const uint16_t& p_c, const uint16_t& p_d)
{
	p_out = color_to_rgb565((color_from_rgb565(p_a) + color_from_rgb565(p_b) +
								color_from_rgb565(p_c) + color_from_rgb565(p_d)) *
							0.25f);
}

void Image::renormalize_uint8(uint8_t* p_rgb)
{
	Vector3 n(p_rgb[0] / 255.0, p_rgb[1] / 255.0, p_rgb[2] / 255.0);
	n *= 2.0;
	n -= Vector3(1, 1, 1);
	n.normalize();
	n += Vector3(1, 1, 1);
	n *= 0.5;
	n *= 255;
	p_rgb[0] = CLAMP(int(Math::round(n.x)), 0, 255);
	p_rgb[1] = CLAMP(int(Math::round(n.y)), 0, 255);
	p_rgb[2] = CLAMP(int(Math::round(n.z)), 0, 255);
}

void Image::renormalize_float(float* p_rgb)
{
	Vector3 n(p_rgb[0], p_rgb[1], p_rgb[2]);
	n *= 2.0;
	n -= Vector3(1, 1, 1);
	n.normalize();
	n += Vector3(1, 1, 1);
	n *= 0.5;
	p_rgb[0] = n.x;
	p_rgb[1] = n.y;
	p_rgb[2] = n.z;
}

void Image::renormalize_half(uint16_t* p_rgb)
{
	Vector3 n(Math::half_to_float(p_rgb[0]), Math::half_to_float(p_rgb[1]),
		Math::half_to_float(p_rgb[2]));
	n *= 2.0;
	n -= Vector3(1, 1, 1);
	n.normalize();
	n += Vector3(1, 1, 1);
	n *= 0.5;
	p_rgb[0] = Math::make_half_float(n.x);
	p_rgb[1] = Math::make_half_float(n.y);
	p_rgb[2] = Math::make_half_float(n.z);
}

void Image::renormalize_uint16(uint16_t* p_rgb)
{
	Vector3 n(p_rgb[0] / 65535.0, p_rgb[1] / 65535.0, p_rgb[2] / 65535.0);
	n *= 2.0;
	n -= Vector3(1, 1, 1);
	n.normalize();
	n += Vector3(1, 1, 1);
	n *= 0.5;
	n *= 65535;
	p_rgb[0] = CLAMP(int(Math::round(n.x)), 0, 65535);
	p_rgb[1] = CLAMP(int(Math::round(n.y)), 0, 65535);
	p_rgb[2] = CLAMP(int(Math::round
(n.z)), 0, 65535);
}

Image::Image(const uint8_t* p_mem_png_jpg, int p_len)
{
	width = 0;
	height = 0;
	mipmaps = false;
	format = FORMAT_L8;

	if (_png_mem_loader_func) {
		copy_internals_from(_png_mem_loader_func(p_mem_png_jpg, p_len));
	}

	if (is_empty() && _jpg_mem_loader_func) {
		copy_internals_from(_jpg_mem_loader_func(p_mem_png_jpg, p_len));
	}

	if (is_empty() && _webp_mem_loader_func) {
		copy_internals_from(_webp_mem_loader_func(p_mem_png_jpg, p_len));
	}
}

void Image::set_as_black() { memset(data.ptrw(), 0, data.size()); }

void Image::copy_internals_from(const Ref<Image>& p_image)
{
	ERR_FAIL_COND_MSG(p_image.is_null(), "Cannot copy image internals: invalid Image object.");
	format = p_image->format;
	width = p_image->width;
	height = p_image->height;
	mipmaps = p_image->mipmaps;
	data = p_image->data;
}

#if defined(MODULE_CVTT_ENABLED)
#include <ConvectionKernels.h>
#include "servers/display/display_server.h"

void image_compress_cvtt(Image *p_image, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format);
void image_decompress_cvtt(Image *p_image);

static void _digest_row_task(const uint8_t* in_bytes, uint8_t* out_bytes, int w, int h,
	int y_start, int bytes_per_pixel, bool is_hdr, bool is_signed,
	const cvtt::Options& p_options, const cvtt::BC7EncodingPlan& p_bc7_plan)
{
	int y_end = y_start + 4;

	cvtt::PixelBlockU8 input_blocks_ldr[cvtt::NumParallelBlocks];
	cvtt::PixelBlockF16 input_blocks_hdr[cvtt::NumParallelBlocks];

	for (int x_start = 0; x_start < w; x_start += 4 * cvtt::NumParallelBlocks) {
		int x_end = x_start + 4 * cvtt::NumParallelBlocks;

		for (int y = y_start; y < y_end; y++) {
			int first_input_element = (y - y_start) * 4;
			const uint8_t* row_start;
			if (y >= h) {
				row_start = in_bytes + (h - 1) * (w * bytes_per_pixel);
			}
			else {
				row_start = in_bytes + y * (w * bytes_per_pixel);
			}

			for (int x = x_start; x < x_end; x++) {
				const uint8_t* pixel_start;
				if (x >= w) {
					pixel_start = row_start + (w - 1) * bytes_per_pixel;
				}
				else {
					pixel_start = row_start + x * bytes_per_pixel;
				}

				int block_index = (x - x_start) / 4;
				int block_element = (x - x_start) % 4 + first_input_element;
				if (is_hdr) {
					memcpy(input_blocks_hdr[block_index].m_pixels[block_element], pixel_start,
						bytes_per_pixel);
					input_blocks_hdr[block_index].m_pixels[block_element][3] =
						0x3c00; // 1.0 (unused)
				}
				else {
					memcpy(input_blocks_ldr[block_index].m_pixels[block_element], pixel_start,
						bytes_per_pixel);
				}
			}
		}

		uint8_t output_blocks[16 * cvtt::NumParallelBlocks];

		if (is_hdr) {
			if (is_signed) {
				cvtt::Kernels::EncodeBC6HS(output_blocks, input_blocks_hdr, p_options);
			}
			else {
				cvtt::Kernels::EncodeBC6HU(output_blocks, input_blocks_hdr, p_options);
			}
		}
		else {
			cvtt::Kernels::EncodeBC7(
				output_blocks, input_blocks_ldr, p_options, p_bc7_plan);
		}

		unsigned int num_real_blocks = ((w - x_start) + 3) / 4;
		if (num_real_blocks > cvtt::NumParallelBlocks) {
			num_real_blocks = cvtt::NumParallelBlocks;
		}

		memcpy(out_bytes, output_blocks, 16 * num_real_blocks);
		out_bytes += 16 * num_real_blocks;
	}
}

void image_compress_cvtt(
	Image* p_image, Image::UsedChannels p_channels, Image::BPTCFormat p_bptc_format)
{
	uint64_t start_time = OS::get_ticks_msec();

	if (p_image->is_compressed()) {
		return; // do not compress, already compressed
	}

	int w = p_image->get_width();
	int h = p_image->get_height();

	if (w % 4 != 0 || h % 4 != 0) {
		w = w <= 2 ? w : (w + 3) & ~3;
		h = h <= 2 ? h : (h + 3) & ~3;
	}

	bool is_ldr = (p_image->get_format() <= Image::FORMAT_RGBA8);
	bool is_hdr = (p_image->get_format() >= Image::FORMAT_RF) &&
				  (p_image->get_format() <= Image::FORMAT_RGBE9995);

	if (!is_ldr && !is_hdr) {
		return; // Not a usable source format
	}

	cvtt::Options options;
	uint32_t flags = cvtt::Flags::Default;
	flags |= cvtt::Flags::BC7_RespectPunchThrough;
	if (p_channels == Image::USED_CHANNELS_RG) { // guessing this is a normal map
		flags |= cvtt::Flags::Uniform;
	}
	options.flags = flags;

	Image::Format target_format = Image::FORMAT_BPTC_RGBA;

	bool is_signed = false;
	if (is_hdr) {
		if (p_image->get_format() != Image::FORMAT_RGBH) {
			p_image->convert(Image::FORMAT_RGBH);
		}

		switch (p_bptc_format) {
		case Image::BPTC_DETECT:
			is_signed = p_image->detect_signed();
			break;
		case Image::BPTC_FORCE_SIGNED:
			is_signed = true;
			break;
		case Image::BPTC_FORCE_UNSIGNED:
			is_signed = false;
			break;
		}
		target_format = is_signed ? Image::FORMAT_BPTC_RGBF : Image::FORMAT_BPTC_RGBFU;
	}
	else {
		p_image->convert(Image::FORMAT_RGBA8); // still uses RGBA to convert
	}

	Vector<uint8_t> data;
	int64_t target_size = Image::get_image_data_size(w, h, target_format, p_image->has_mipmaps());
	int mm_count =
		p_image->has_mipmaps() ? Image::get_image_required_mipmaps(w, h, target_format) : 0;
	data.resize(target_size);

	uint8_t* wb = data.ptrw();

	int64_t dst_ofs = 0;

	int bytes_per_pixel = is_hdr ? 6 : 4;
	cvtt::BC7EncodingPlan bc7_plan;
	cvtt::Kernels::ConfigureBC7EncodingPlanFromQuality(bc7_plan, 5);

	for (int i = 0; i <= mm_count; i++) {
		Vector<uint8_t> in_data;
		int width, height;
		Image::get_image_mipmap_offset_and_dimensions(w, h, target_format, i, width, height);

		int bw = width % 4 != 0 ? width + (4 - width % 4) : width;
		int bh = height % 4 != 0 ? height + (4 - height % 4) : height;

		int64_t src_mip_ofs, src_mip_size;
		int src_mip_w, src_mip_h;
		p_image->get_mipmap_offset_size_and_dimensions(
			i, src_mip_ofs, src_mip_size, src_mip_w, src_mip_h);

		// Pad textures to nearest block by smearing.
		if (width != src_mip_w || height != src_mip_h) {
			const uint8_t* src_mip_read = p_image->ptr() + src_mip_ofs;

			// Reserve the buffer for padded image data.
			int px_size = Image::get_format_pixel_size(p_image->get_format());
			in_data.resize(width * height * px_size);
			uint8_t* ptrw = in_data.ptrw();

			int x = 0, y = 0;
			for (y = 0; y < src_mip_h; y++) {
				for (x = 0; x < src_mip_w; x++) {
					memcpy(ptrw + (width * y + x) * px_size,
						src_mip_read + (src_mip_w * y + x) * px_size, px_size);
				}

				// First, smear in x.
				for (; x < width; x++) {
					memcpy(ptrw + (width * y + x) * px_size, ptrw + (width * y + x - 1) * px_size,
						px_size);
				}
			}

			// Then, smear in y.
			for (; y < height; y++) {
				for (x = 0; x < width; x++) {
					memcpy(ptrw + (width * y + x) * px_size,
						ptrw + (width * y + x - width) * px_size, px_size);
				}
			}
		}
		else {
			// Create a buffer filled with the source mip layer data.
			in_data.resize(src_mip_size);
			memcpy(in_data.ptrw(), p_image->ptr() + src_mip_ofs, src_mip_size);
		}

		// const uint8_t *in_bytes = &rb[src_ofs];
		uint8_t* out_bytes = &wb[dst_ofs];

		for (int y_start = 0; y_start < height; y_start += 4) {
			_digest_row_task(in_data.ptr(), out_bytes, width, height, y_start, bytes_per_pixel,
				is_hdr, is_signed, options, bc7_plan);
			out_bytes += 16 * (bw / 4);
		}

		dst_ofs += Image::get_format_pixels_shifted(target_format, MAX(4, bw) * MAX(4, bh));
	}

	p_image->set_data(w, h, p_image->has_mipmaps(), target_format, data);

	print_verbose(
		vformat("CVTT: Encoding took %d ms.", OS::get_ticks_msec() - start_time));
}

void image_decompress_cvtt(Image* p_image)
{
	Image::Format target_format;
	bool is_signed = false;
	bool is_hdr = false;

	Image::Format input_format = p_image->get_format();

	switch (input_format) {
	case Image::FORMAT_BPTC_RGBA:
		target_format = Image::FORMAT_RGBA8;
		break;
	case Image::FORMAT_BPTC_RGBF:
	case Image::FORMAT_BPTC_RGBFU:
		target_format = Image::FORMAT_RGBH;
		is_signed = (input_format == Image::FORMAT_BPTC_RGBF);
		is_hdr = true;
		break;
	default:
		return; // Invalid input format
	};

	int w = p_image->get_width();
	int h = p_image->get_height();

	const uint8_t* rb = p_image->get_data().ptr();

	Vector<uint8_t> data;
	int64_t target_size = Image::get_image_data_size(w, h, target_format, p_image->has_mipmaps());
	int mm_count = p_image->get_mipmap_count();
	data.resize(target_size);

	uint8_t* wb = data.ptrw();

	int bytes_per_pixel = is_hdr ? 6 : 4;

	int64_t dst_ofs = 0;

	for (int i = 0; i <= mm_count; i++) {
		int64_t src_ofs = p_image->get_mipmap_offset(i);

		const uint8_t* in_bytes = &rb[src_ofs];
		uint8_t* out_bytes = &wb[dst_ofs];

		cvtt::PixelBlockU8 output_blocks_ldr[cvtt::NumParallelBlocks];
		cvtt::PixelBlockF16 output_blocks_hdr[cvtt::NumParallelBlocks];

		for (int y_start = 0; y_start < h; y_start += 4) {
			int y_end = y_start + 4;

			for (int x_start = 0; x_start < w; x_start += 4 * cvtt::NumParallelBlocks) {
				uint8_t input_blocks[16 * cvtt::NumParallelBlocks];
				memset(input_blocks, 0, sizeof(input_blocks));

				unsigned int num_real_blocks = ((w - x_start) + 3) / 4;
				if (num_real_blocks > cvtt::NumParallelBlocks) {
					num_real_blocks = cvtt::NumParallelBlocks;
				}

				memcpy(input_blocks, in_bytes, 16 * num_real_blocks);
				in_bytes += 16 * num_real_blocks;

				int x_end = x_start + 4 * num_real_blocks;

				if (is_hdr) {
					if (is_signed) {
						cvtt::Kernels::DecodeBC6HS(output_blocks_hdr, input_blocks);
					}
					else {
						cvtt::Kernels::DecodeBC6HU(output_blocks_hdr, input_blocks);
					}
				}
				else {
					cvtt::Kernels::DecodeBC7(output_blocks_ldr, input_blocks);
				}

				for (int y = y_start; y < y_end; y++) {
					int first_input_element = (y - y_start) * 4;
					uint8_t* row_start;
					if (y >= h) {
						row_start = out_bytes + (h - 1) * (w * bytes_per_pixel);
					}
					else {
						row_start = out_bytes + y * (w * bytes_per_pixel);
					}

					for (int x = x_start; x < x_end; x++) {
						uint8_t* pixel_start;
						if (x >= w) {
							pixel_start = row_start + (w - 1) * bytes_per_pixel;
						}
						else {
							pixel_start = row_start + x * bytes_per_pixel;
						}

						int block_index = (x - x_start) / 4;
						int block_element = (x - x_start) % 4 + first_input_element;
						if (is_hdr) {
							memcpy(pixel_start,
								output_blocks_hdr[block_index].m_pixels[block_element],
								bytes_per_pixel);
						}
						else {
							memcpy(pixel_start,
								output_blocks_ldr[block_index].m_pixels[block_element],
								bytes_per_pixel);
						}
					}
				}
			}
		}

		dst_ofs += w * h * bytes_per_pixel;
		w >>= 1;
		h >>= 1;
	}
	p_image->set_data(
		p_image->get_width(), p_image->get_height(), p_image->has_mipmaps(), target_format, data);
}

void initialize_cvtt_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}

	Image::_image_compress_bptc_func = image_compress_cvtt;
}

void uninitialize_cvtt_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
#endif // defined(MODULE_CVTT_ENABLED)


PList::PLNodeType PListNode::get_type() const { return data_type; }

Ref<PListNode> PListNode::new_array()
{
	Ref<PListNode> node = memnew(PListNode());
	ERR_FAIL_COND_V(node.is_null(), Ref<PListNode>());
	node->data_type = PList::PLNodeType::PL_NODE_TYPE_ARRAY;
	return node;
}

Ref<PListNode> PListNode::new_dict()
{
	Ref<PListNode> node = memnew(PListNode());
	ERR_FAIL_COND_V(node.is_null(), Ref<PListNode>());
	node->data_type = PList::PLNodeType::PL_NODE_TYPE_DICT;
	return node;
}

Ref<PListNode> PListNode::new_string(const String& p_string)
{
	Ref<PListNode> node = memnew(PListNode());
	ERR_FAIL_COND_V(node.is_null(), Ref<PListNode>());
	node->data_type = PList::PLNodeType::PL_NODE_TYPE_STRING;
	node->data_string = p_string.utf8();
	return node;
}

Ref<PListNode> PListNode::new_data(const String& p_string)
{
	Ref<PListNode> node = memnew(PListNode());
	ERR_FAIL_COND_V(node.is_null(), Ref<PListNode>());
	node->data_type = PList::PLNodeType::PL_NODE_TYPE_DATA;
	node->data_string = p_string.utf8();
	return node;
}

Ref<PListNode> PListNode::new_date(const String& p_string)
{
	Ref<PListNode> node = memnew(PListNode());
	ERR_FAIL_COND_V(node.is_null(), Ref<PListNode>());
	node->data_type = PList::PLNodeType::PL_NODE_TYPE_DATE;
	node->data_string = p_string.utf8();
	node->data_real =
		(double)Time::get_unix_time_from_datetime_string(p_string) - 978307200.0;
	return node;
}

Ref<PListNode> PListNode::new_bool(bool p_bool)
{
	Ref<PListNode> node = memnew(PListNode());
	ERR_FAIL_COND_V(node.is_null(), Ref<PListNode>());
	node->data_type = PList::PLNodeType::PL_NODE_TYPE_BOOLEAN;
	node->data_bool = p_bool;
	return node;
}

Ref<PListNode> PListNode::new_int(int64_t p_int)
{
	Ref<PListNode> node = memnew(PListNode());
	ERR_FAIL_COND_V(node.is_null(), Ref<PListNode>());
	node->data_type = PList::PLNodeType::PL_NODE_TYPE_INTEGER;
	node->data_int = p_int;
	return node;
}

Ref<PListNode> PListNode::new_real(double p_real)
{
	Ref<PListNode> node = memnew(PListNode());
	ERR_FAIL_COND_V(node.is_null(), Ref<PListNode>());
	node->data_type = PList::PLNodeType::PL_NODE_TYPE_REAL;
	node->data_real = p_real;
	return node;
}

bool PListNode::push_subnode(const Ref<PListNode>& p_node, const String& p_key)
{
	ERR_FAIL_COND_V(p_node.is_null(), false);
	if (data_type == PList::PLNodeType::PL_NODE_TYPE_DICT) {
		ERR_FAIL_COND_V(p_key.is_empty(), false);
		ERR_FAIL_COND_V(data_dict.has(p_key), false);
		data_dict[p_key] = p_node;
		return true;
	}
	else if (data_type == PList::PLNodeType::PL_NODE_TYPE_ARRAY) {
		data_array.push_back(p_node);
		return true;
	}
	else {
		ERR_FAIL_V_MSG(false, "PList: Invalid parent node type, should be DICT or ARRAY.");
	}
}

size_t PListNode::get_asn1_size(uint8_t p_len_octets) const
{
	// Get size of all data, excluding type and size information.
	switch (data_type) {
	case PList::PLNodeType::PL_NODE_TYPE_NIL: {
		return 0;
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_DATA:
	case PList::PLNodeType::PL_NODE_TYPE_DATE: {
		ERR_FAIL_V_MSG(0, "PList: DATE and DATA nodes are not supported by ASN.1 serialization.");
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_STRING: {
		return data_string.length();
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_BOOLEAN: {
		return 1;
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_INTEGER:
	case PList::PLNodeType::PL_NODE_TYPE_REAL: {
		return 4;
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_ARRAY: {
		size_t size = 0;
		for (int i = 0; i < data_array.size(); i++) {
			size += 1 + _asn1_size_len(p_len_octets) + data_array[i]->get_asn1_size(p_len_octets);
		}
		return size;
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_DICT: {
		size_t size = 0;

		for (const KeyValue<String, Ref<PListNode>>& E : data_dict) {
			size += 1 + _asn1_size_len(p_len_octets);						  // Sequence.
			size += 1 + _asn1_size_len(p_len_octets) + E.key.utf8().length(); // Key.
			size +=
				1 + _asn1_size_len(p_len_octets) + E.value->get_asn1_size(p_len_octets); // Value.
		}
		return size;
	} break;
	default: {
		return 0;
	} break;
	}
}

int PListNode::_asn1_size_len(uint8_t p_len_octets)
{
	if (p_len_octets > 1) {
		return p_len_octets + 1;
	}
	else {
		return 1;
	}
}

void PListNode::store_asn1_size(Vector<uint8_t>& p_stream, uint8_t p_len_octets) const
{
	uint32_t size = get_asn1_size(p_len_octets);
	if (p_len_octets > 1) {
		p_stream.push_back(0x80 + p_len_octets);
	}
	for (int i = p_len_octets - 1; i >= 0; i--) {
		uint8_t x = (size >> i * 8) & 0xFF;
		p_stream.push_back(x);
	}
}

bool PListNode::store_asn1(Vector<uint8_t>& p_stream, uint8_t p_len_octets) const
{
	// Convert to binary ASN1 stream.
	bool valid = true;
	switch (data_type) {
	case PList::PLNodeType::PL_NODE_TYPE_NIL: {
		// Nothing to store.
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_DATE:
	case PList::PLNodeType::PL_NODE_TYPE_DATA: {
		ERR_FAIL_V_MSG(
			false, "PList: DATE and DATA nodes are not supported by ASN.1 serialization.");
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_STRING: {
		p_stream.push_back(0x0C);
		store_asn1_size(p_stream, p_len_octets);
		for (int i = 0; i < data_string.size(); i++) {
			p_stream.push_back(data_string[i]);
		}
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_BOOLEAN: {
		p_stream.push_back(0x01);
		store_asn1_size(p_stream, p_len_octets);
		if (data_bool) {
			p_stream.push_back(0x01);
		}
		else {
			p_stream.push_back(0x00);
		}
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_INTEGER: {
		p_stream.push_back(0x02);
		store_asn1_size(p_stream, p_len_octets);
		for (int i = 4; i >= 0; i--) {
			uint8_t x = (data_int >> i * 8) & 0xFF;
			p_stream.push_back(x);
		}
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_REAL: {
		p_stream.push_back(0x03);
		store_asn1_size(p_stream, p_len_octets);
		for (int i = 4; i >= 0; i--) {
			uint8_t x = (data_int >> i * 8) & 0xFF;
			p_stream.push_back(x);
		}
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_ARRAY: {
		p_stream.push_back(0x30); // Sequence.
		store_asn1_size(p_stream, p_len_octets);
		for (int i = 0; i < data_array.size(); i++) {
			valid = valid && data_array[i]->store_asn1(p_stream, p_len_octets);
		}
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_DICT: {
		p_stream.push_back(0x31); // Set.
		store_asn1_size(p_stream, p_len_octets);
		for (const KeyValue<String, Ref<PListNode>>& E : data_dict) {
			CharString cs = E.key.utf8();
			uint32_t size = cs.length();

			// Sequence.
			p_stream.push_back(0x30);
			uint32_t seq_size = 2 * (1 + _asn1_size_len(p_len_octets)) + size +
								E.value->get_asn1_size(p_len_octets);
			if (p_len_octets > 1) {
				p_stream.push_back(0x80 + p_len_octets);
			}
			for (int i = p_len_octets - 1; i >= 0; i--) {
				uint8_t x = (seq_size >> i * 8) & 0xFF;
				p_stream.push_back(x);
			}
			// Key.
			p_stream.push_back(0x0C);
			if (p_len_octets > 1) {
				p_stream.push_back(0x80 + p_len_octets);
			}
			for (int i = p_len_octets - 1; i >= 0; i--) {
				uint8_t x = (size >> i * 8) & 0xFF;
				p_stream.push_back(x);
			}
			for (uint32_t i = 0; i < size; i++) {
				p_stream.push_back(cs[i]);
			}
			// Value.
			valid = valid && E.value->store_asn1(p_stream, p_len_octets);
		}
	} break;
	}
	return valid;
}

void PListNode::store_text(String& p_stream, uint8_t p_indent) const
{
	// Convert to text XML stream.
	switch (data_type) {
	case PList::PLNodeType::PL_NODE_TYPE_NIL: {
		// Nothing to store.
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_DATA: {
		p_stream += String("\t").repeat(p_indent);
		p_stream += "<data>\n";
		p_stream += String("\t").repeat(p_indent);
		// Data should be Base64 (i.e. ASCII only).
		p_stream += String::ascii(data_string) + "\n";
		p_stream += String("\t").repeat(p_indent);
		p_stream += "</data>\n";
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_DATE: {
		p_stream += String("\t").repeat(p_indent);
		p_stream += "<date>";
		// Data should be ISO 8601 (i.e. ASCII only).
		p_stream += String::ascii(data_string);
		p_stream += "</date>\n";
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_STRING: {
		p_stream += String("\t").repeat(p_indent);
		p_stream += "<string>";
		p_stream += String::utf8(data_string);
		p_stream += "</string>\n";
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_BOOLEAN: {
		p_stream += String("\t").repeat(p_indent);
		if (data_bool) {
			p_stream += "<true/>\n";
		}
		else {
			p_stream += "<false/>\n";
		}
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_INTEGER: {
		p_stream += String("\t").repeat(p_indent);
		p_stream += "<integer>";
		p_stream += itos(data_int);
		p_stream += "</integer>\n";
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_REAL: {
		p_stream += String("\t").repeat(p_indent);
		p_stream += "<real>";
		p_stream += rtos(data_real);
		p_stream += "</real>\n";
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_ARRAY: {
		p_stream += String("\t").repeat(p_indent);
		p_stream += "<array>\n";
		for (int i = 0; i < data_array.size(); i++) {
			data_array[i]->store_text(p_stream, p_indent + 1);
		}
		p_stream += String("\t").repeat(p_indent);
		p_stream += "</array>\n";
	} break;
	case PList::PLNodeType::PL_NODE_TYPE_DICT: {
		p_stream += String("\t").repeat(p_indent);
		p_stream += "<dict>\n";
		for (const KeyValue<String, Ref<PListNode>>& E : data_dict) {
			p_stream += String("\t").repeat(p_indent + 1);
			p_stream += "<key>";
			p_stream += E.key;
			p_stream += "</key>\n";
			E.value->store_text(p_stream, p_indent + 1);
		}
		p_stream += String("\t").repeat(p_indent);
		p_stream += "</dict>\n";
	} break;
	}
}

/*************************************************************************/

PList::PList() { root = PListNode::new_dict(); }

PList::PList(const String& p_string)
{
	String err_str;
	bool ok = load_string(p_string, err_str);
	ERR_FAIL_COND_MSG(!ok, vformat("PList: %s.", err_str));
}

uint64_t PList::read_bplist_var_size_int(Ref<FileAccess> p_file, uint8_t p_size)
{
	uint64_t pos = p_file->get_position();
	uint64_t ret = 0;
	switch (p_size) {
	case 1: {
		ret = p_file->get_8();
	} break;
	case 2: {
		ret = BSWAP16(p_file->get_16());
	} break;
	case 3: {
		ret = BSWAP32(p_file->get_32() & 0x00FFFFFF);
	} break;
	case 4: {
		ret = BSWAP32(p_file->get_32());
	} break;
	case 5: {
		ret = BSWAP64(p_file->get_64() & 0x000000FFFFFFFFFF);
	} break;
	case 6: {
		ret = BSWAP64(p_file->get_64() & 0x0000FFFFFFFFFFFF);
	} break;
	case 7: {
		ret = BSWAP64(p_file->get_64() & 0x00FFFFFFFFFFFFFF);
	} break;
	case 8: {
		ret = BSWAP64(p_file->get_64());
	} break;
	default: {
		ret = 0;
	}
	}
	p_file->seek(pos + p_size);

	return ret;
}

Ref<PListNode> PList::read_bplist_obj(Ref<FileAccess> p_file, uint64_t p_offset_idx)
{
	Ref<PListNode> node;
	node.instantiate();

	uint64_t ot_off = trailer_offset_table_start + p_offset_idx * trailer_offset_size;
	p_file->seek(ot_off);
	uint64_t marker_off = read_bplist_var_size_int(p_file, trailer_offset_size);
	ERR_FAIL_COND_V_MSG(marker_off == 0, Ref<PListNode>(), "Invalid marker size.");

	p_file->seek(marker_off);
	uint8_t marker = p_file->get_8();
	uint8_t marker_type = marker & 0xF0;
	uint64_t marker_size = marker & 0x0F;

	switch (marker_type) {
	case 0x00: {
		if (marker_size == 0x00) {
			node->data_type = PL_NODE_TYPE_NIL;
		}
		else if (marker_size == 0x08) {
			node->data_type = PL_NODE_TYPE_BOOLEAN;
			node->data_bool = false;
		}
		else if (marker_size == 0x09) {
			node->data_type = PL_NODE_TYPE_BOOLEAN;
			node->data_bool = true;
		}
		else {
			ERR_FAIL_V_MSG(Ref<PListNode>(), "Invalid nil/bool marker value.");
		}
	} break;
	case 0x10: {
		node->data_type = PL_NODE_TYPE_INTEGER;
		node->data_int =
			static_cast<int64_t>(read_bplist_var_size_int(p_file, std::pow(2, marker_size)));
	} break;
	case 0x20: {
		node->data_type = PL_NODE_TYPE_REAL;
		node->data_int =
			static_cast<int64_t>(read_bplist_var_size_int(p_file, std::pow(2, marker_size)));
	} break;
	case 0x30: {
		node->data_type = PL_NODE_TYPE_DATE;
		node->data_int = BSWAP64(p_file->get_64());
		node->data_string =
			Time::get_datetime_string_from_unix_time(node->data_real + 978307200.0).utf8();
	} break;
	case 0x40: {
		if (marker_size == 0x0F) {
			uint8_t ext = p_file->get_8() & 0xF;
			marker_size = read_bplist_var_size_int(p_file, std::pow(2, ext));
		}
		node->data_type = PL_NODE_TYPE_DATA;
		Vector<uint8_t> buf;
		buf.resize(marker_size + 1);
		p_file->get_buffer(reinterpret_cast<uint8_t*>(buf.ptrw()), marker_size);
		node->data_string = CryptoCore::b64_encode_str(buf.ptr(), buf.size()).utf8();
	} break;
	case 0x50: {
		if (marker_size == 0x0F) {
			uint8_t ext = p_file->get_8() & 0xF;
			marker_size = read_bplist_var_size_int(p_file, std::pow(2, ext));
		}
		node->data_type = PL_NODE_TYPE_STRING;
		node->data_string.resize_uninitialized(marker_size + 1);
		p_file->get_buffer(reinterpret_cast<uint8_t*>(node->data_string.ptrw()), marker_size);
	} break;
	case 0x60: {
		if (marker_size == 0x0F) {
			uint8_t ext = p_file->get_8() & 0xF;
			marker_size = read_bplist_var_size_int(p_file, std::pow(2, ext));
		}
		Char16String cs16;
		cs16.resize_uninitialized(marker_size + 1);
		for (uint64_t i = 0; i < marker_size; i++) {
			cs16[i] = BSWAP16(p_file->get_16());
		}
		node->data_type = PL_NODE_TYPE_STRING;
		node->data_string = String::utf16(cs16.ptr(), cs16.length()).utf8();
	} break;
	case 0x80: {
		node->data_type = PL_NODE_TYPE_INTEGER;
		node->data_int = static_cast<int64_t>(read_bplist_var_size_int(p_file, marker_size + 1));
	} break;
	case 0xA0:
	case 0xC0: {
		if (marker_size == 0x0F) {
			uint8_t ext = p_file->get_8() & 0xF;
			marker_size = read_bplist_var_size_int(p_file, std::pow(2, ext));
		}
		uint64_t pos = p_file->get_position();

		node->data_type = PL_NODE_TYPE_ARRAY;
		for (uint64_t i = 0; i < marker_size; i++) {
			p_file->seek(pos + trailer_ref_size * i);
			uint64_t ref = read_bplist_var_size_int(p_file, trailer_ref_size);

			Ref<PListNode> element = read_bplist_obj(p_file, ref);
			ERR_FAIL_COND_V(element.is_null(), Ref<PListNode>());
			node->data_array.push_back(element);
		}
	} break;
	case 0xD0: {
		if (marker_size == 0x0F) {
			uint8_t ext = p_file->get_8() & 0xF;
			marker_size = read_bplist_var_size_int(p_file, std::pow(2, ext));
		}
		uint64_t pos = p_file->get_position();

		node->data_type = PL_NODE_TYPE_DICT;
		for (uint64_t i = 0; i < marker_size; i++) {
			p_file->seek(pos + trailer_ref_size * i);
			uint64_t key_ref = read_bplist_var_size_int(p_file, trailer_ref_size);

			p_file->seek(pos + trailer_ref_size * (i + marker_size));
			uint64_t obj_ref = read_bplist_var_size_int(p_file, trailer_ref_size);

			Ref<PListNode> element_key = read_bplist_obj(p_file, key_ref);
			ERR_FAIL_COND_V(element_key.is_null() || element_key->data_type != PL_NODE_TYPE_STRING,
				Ref<PListNode>());
			Ref<PListNode> element = read_bplist_obj(p_file, obj_ref);
			ERR_FAIL_COND_V(element.is_null(), Ref<PListNode>());
			node->data_dict[String::utf8(
				element_key->data_string.ptr(), element_key->data_string.length())] = element;
		}
	} break;
	default: {
		ERR_FAIL_V_MSG(Ref<PListNode>(), "Invalid marker type.");
	}
	}
	return node;
}

bool PList::load_file(const String& p_filename)
{
	root = Ref<PListNode>();

	Ref<FileAccess> fb = FileAccess::open(p_filename, FileAccess::READ);
	if (fb.is_null()) {
		return false;
	}

	unsigned char magic[8];
	fb->get_buffer(magic, 8);

	if (String::ascii(Span((const char*)magic, 8)) == "bplist00") {
		fb->seek_end(-26);
		trailer_offset_size = fb->get_8();
		trailer_ref_size = fb->get_8();
		trailer_object_num = BSWAP64(fb->get_64());
		trailer_root_offset_idx = BSWAP64(fb->get_64());
		trailer_offset_table_start = BSWAP64(fb->get_64());
		root = read_bplist_obj(fb, trailer_root_offset_idx);

		return root.is_valid();
	}
	else {
		// Load text plist.
		Error err;
		Vector<uint8_t> array = FileAccess::get_file_as_bytes(p_filename, &err);
		ERR_FAIL_COND_V(err != OK, false);

		String err_str;
		bool ok = load_string(String::utf8((const char*)array.ptr(), array.size()), err_str);
		ERR_FAIL_COND_V_MSG(!ok, false, "PList: " + err_str);

		return true;
	}
}

bool PList::load_string(const String& p_string, String& r_err_out)
{
	root = Ref<PListNode>();

	int pos = 0;
	bool in_plist = false;
	bool done_plist = false;
	List<Ref<PListNode>> stack;
	String key;
	while (pos >= 0) {
		int open_token_s = p_string.find_char('<', pos);
		if (open_token_s == -1) {
			r_err_out = "Unexpected end of data. No tags found.";
			return false;
		}
		int open_token_e = p_string.find_char('>', open_token_s);
		pos = open_token_e;

		String token = p_string.substr(open_token_s + 1, open_token_e - open_token_s - 1);
		if (token.is_empty()) {
			r_err_out = "Invalid token name.";
			return false;
		}
		String value;
		if (token[0] == '?' || token[0] == '!') { // Skip <?xml ... ?> and <!DOCTYPE ... >
			int end_token_e = p_string.find_char('>', open_token_s);
			pos = end_token_e;
			continue;
		}

		if (token.find("plist", 0) == 0) {
			in_plist = true;
			continue;
		}

		if (token == "/plist") {
			done_plist = true;
			break;
		}

		if (!in_plist) {
			r_err_out = "Node outside of <plist> tag.";
			return false;
		}

		if (token == "dict") {
			if (!stack.is_empty()) {
				// Add subnode end enter it.
				Ref<PListNode> dict = PListNode::new_dict();
				dict->data_type = PList::PLNodeType::PL_NODE_TYPE_DICT;
				if (!stack.back()->get()->push_subnode(dict, key)) {
					r_err_out = "Can't push subnode, invalid parent type.";
					return false;
				}
				stack.push_back(dict);
			}
			else {
				// Add root node.
				if (root.is_valid()) {
					r_err_out = "Root node already set.";
					return false;
				}
				Ref<PListNode> dict = PListNode::new_dict();
				stack.push_back(dict);
				root = dict;
			}
			continue;
		}

		if (token == "/dict") {
			// Exit current dict.
			if (stack.is_empty() ||
				stack.back()->get()->data_type != PList::PLNodeType::PL_NODE_TYPE_DICT) {
				r_err_out = "Mismatched </dict> tag.";
				return false;
			}
			stack.pop_back();
			continue;
		}

		if (token == "array") {
			if (!stack.is_empty()) {
				// Add subnode end enter it.
				Ref<PListNode> arr = PListNode::new_array();
				if (!stack.back()->get()->push_subnode(arr, key)) {
					r_err_out
= "Can't push subnode, invalid parent type.";
					return false;
				}
				stack.push_back(arr);
			}
			else {
				// Add root node.
				if (root.is_valid()) {
					r_err_out = "Root node already set.";
					return false;
				}
				Ref<PListNode> arr = PListNode::new_array();
				stack.push_back(arr);
				root = arr;
			}
			continue;
		}

		if (token == "/array") {
			// Exit current array.
			if (stack.is_empty() ||
				stack.back()->get()->data_type != PList::PLNodeType::PL_NODE_TYPE_ARRAY) {
				r_err_out = "Mismatched </array> tag.";
				return false;
			}
			stack.pop_back();
			continue;
		}

		if (token[token.length() - 1] == '/') {
			token = token.substr(0, token.length() - 1);
		}
		else {
			int end_token_s = p_string.find("</", pos);
			if (end_token_s == -1) {
				r_err_out = vformat("Mismatched <%s> tag.", token);
				return false;
			}
			int end_token_e = p_string.find_char('>', end_token_s);
			pos = end_token_e;
			String end_token = p_string.substr(end_token_s + 2, end_token_e - end_token_s - 2);
			if (end_token != token) {
				r_err_out = vformat("Mismatched <%s> and <%s> token pair.", token, end_token);
				return false;
			}
			value = p_string.substr(open_token_e + 1, end_token_s - open_token_e - 1);
		}
		if (token == "key") {
			key = value;
		}
		else {
			Ref<PListNode> var = nullptr;
			if (token == "true") {
				var = PListNode::new_bool(true);
			}
			else if (token == "false") {
				var = PListNode::new_bool(false);
			}
			else if (token == "integer") {
				var = PListNode::new_int(value.to_int());
			}
			else if (token == "real") {
				var = PListNode::new_real(value.to_float());
			}
			else if (token == "string") {
				var = PListNode::new_string(value);
			}
			else if (token == "data") {
				var = PListNode::new_data(value);
			}
			else if (token == "date") {
				var = PListNode::new_date(value);
			}
			else {
				r_err_out = vformat("Invalid value type: %s.", token);
				return false;
			}
			if (stack.is_empty() || !stack.back()->get()->push_subnode(var, key)) {
				r_err_out = "Can't push subnode, invalid parent type.";
				return false;
			}
		}
	}
	if (!stack.is_empty() || !done_plist) {
		r_err_out = "Unexpected end of data. Root node is not closed.";
		return false;
	}
	return true;
}

Vector<uint8_t> PList::save_asn1() const
{
	if (root.is_null()) {
		ERR_FAIL_V_MSG(Vector<uint8_t>(), "PList: Invalid PList, no root node.");
	}
	size_t size = root->get_asn1_size(1);
	uint8_t len_octets = 0;
	if (size < 0x80) {
		len_octets = 1;
	}
	else {
		size = root->get_asn1_size(2);
		if (size < 0xFFFF) {
			len_octets = 2;
		}
		else {
			size = root->get_asn1_size(3);
			if (size < 0xFFFFFF) {
				len_octets = 3;
			}
			else {
				size = root->get_asn1_size(4);
				if (size < 0xFFFFFFFF) {
					len_octets = 4;
				}
				else {
					ERR_FAIL_V_MSG(Vector<uint8_t>(),
						"PList: Data is too big for ASN.1 serializer, should be < 4 GiB.");
				}
			}
		}
	}

	Vector<uint8_t> ret;
	if (!root->store_asn1(ret, len_octets)) {
		ERR_FAIL_V_MSG(Vector<uint8_t>(), "PList: ASN.1 serializer error.");
	}
	return ret;
}

String PList::save_text() const
{
	if (root.is_null()) {
		ERR_FAIL_V_MSG(String(), "PList: Invalid PList, no root node.");
	}

	String ret;
	ret += "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
	ret += "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
		   "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n";
	ret += "<plist version=\"1.0\">\n";

	root->store_text(ret, 0);

	ret += "</plist>\n\n";
	return ret;
}

Ref<PListNode> PList::get_root() { return root; }

// xml_parser.cpp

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

static inline bool _is_white_space(char p_char)
{
	return (p_char == ' ' || p_char == '\t' || p_char == '\n' || p_char == '\r');
}

//! sets the state that text was found. Returns true if set should be set
bool XMLParser::_set_text(const char* p_start, const char* p_end)
{
	// check if text is more than 2 characters, and if not, check if there is
	// only white space, so that this text won't be reported
	if (p_end - p_start < 3) {
		const char* p = p_start;
		for (; p != p_end; ++p) {
			if (!_is_white_space(*p)) {
				break;
			}
		}

		if (p == p_end) {
			return false;
		}
	}

	// set current text to the parsed text, and replace xml special characters
	String s = String::utf8(p_start, (int)(p_end - p_start));
	node_name = s.xml_unescape();

	// current XML node type is text
	node_type = NODE_TEXT;

	return true;
}

void XMLParser::_parse_closing_xml_element()
{
	node_type = NODE_ELEMENT_END;
	node_empty = false;
	attributes.clear();

	next_char();
	const char* pBeginClose = P;

	while (*P && *P != '>') {
		next_char();
	}

	node_name = String::utf8(pBeginClose, (int)(P - pBeginClose));
#ifdef DEBUG_XML
	print_line("XML CLOSE: " + node_name);
#endif

	if (*P) {
		next_char();
	}
}

void XMLParser::_ignore_definition()
{
	node_type = NODE_UNKNOWN;

	const char* F = P;
	// move until end marked with '>' reached
	while (*P && *P != '>') {
		next_char();
	}
	node_name.clear();
	node_name.append_utf8(F, P - F);

	if (*P) {
		next_char();
	}
}

bool XMLParser::_parse_cdata()
{
	if (*(P + 1) != '[') {
		return false;
	}

	node_type = NODE_CDATA;

	// skip '<![CDATA['
	int count = 0;
	while (*P && count < 8) {
		next_char();
		++count;
	}

	if (!*P) {
		node_name = "";
		return true;
	}

	const char* cDataBegin = P;
	const char* cDataEnd = nullptr;

	// find end of CDATA
	while (*P && !cDataEnd) {
		if (*P == '>' && (*(P - 1) == ']') && (*(P - 2) == ']')) {
			cDataEnd = P - 2;
		}

		next_char();
	}

	if (!cDataEnd) {
		cDataEnd = P;
	}
	node_name = String::utf8(cDataBegin, (int)(cDataEnd - cDataBegin));
#ifdef DEBUG_XML
	print_line("XML CDATA: " + node_name);
#endif

	return true;
}

void XMLParser::_parse_comment()
{
	node_type = NODE_COMMENT;
	P += 1;

	const char* pEndOfInput = data + length;
	const char* pCommentBegin;
	const char* pCommentEnd;

	if (P + 1 < pEndOfInput && P[0] == '-' && P[1] == '-') {
		// Comment, use '-->' as end.
		pCommentBegin = P + 2;
		for (pCommentEnd = pCommentBegin; pCommentEnd + 2 < pEndOfInput; pCommentEnd++) {
			if (pCommentEnd[0] == '-' && pCommentEnd[1] == '-' && pCommentEnd[2] == '>') {
				break;
			}
		}
		if (pCommentEnd + 2 < pEndOfInput) {
			P = pCommentEnd + 3;
		}
		else {
			P = pCommentEnd = pEndOfInput;
		}
	}
	else {
		// Like document type definition, match angle brackets.
		pCommentBegin = P;

		int count = 1;
		while (*P && count) {
			if (*P == '>') {
				--count;
			}
			else if (*P == '<') {
				++count;
			}
			next_char();
		}

		if (count) {
			pCommentEnd = P;
		}
		else {
			pCommentEnd = P - 1;
		}
	}

	node_name = String::utf8(pCommentBegin, (int)(pCommentEnd - pCommentBegin));
#ifdef DEBUG_XML
	print_line("XML COMMENT: " + node_name);
#endif
}

void XMLParser::_parse_opening_xml_element()
{
	node_type = NODE_ELEMENT;
	node_empty = false;
	attributes.clear();

	// find name
	const char* startName = P;

	// find end of element
	while (*P && *P != '>' && !_is_white_space(*P)) {
		next_char();
	}

	const char* endName = P;

	// find attributes
	while (*P && *P != '>') {
		if (_is_white_space(*P)) {
			next_char();
		}
		else {
			if (*P != '/') {
				// we've got an attribute

				// read the attribute names
				const char* attributeNameBegin = P;

				while (*P && !_is_white_space(*P) && *P != '=') {
					next_char();
				}

				if (!*P) {
					break;
				}

				const char* attributeNameEnd = P;
				next_char();

				// read the attribute value
				// check for quotes and single quotes, thx to murphy
				while ((*P != '\"') && (*P != '\'') && *P) {
					next_char();
				}

				if (!*P) { // malformatted xml file
					break;
				}

				const char attributeQuoteChar = *P;

				next_char();
				const char* attributeValueBegin = P;

				while (*P != attributeQuoteChar && *P) {
					next_char();
				}

				const char* attributeValueEnd = P;
				if (*P) {
					next_char();
				}

				String s = String::utf8(
					attributeValueBegin, (int)(attributeValueEnd - attributeValueBegin));
				attributes.push_back(Attribute(
					String::utf8(attributeNameBegin, (int)(attributeNameEnd - attributeNameBegin)),
					s.xml_unescape()));
			}
			else {
				// tag is closed directly
				next_char();
				node_empty = true;
				break;
			}
		}
	}

	// check if this tag is closing directly
	if (endName > startName && *(endName - 1) == '/') {
		// directly closing tag
		node_empty = true;
		endName--;
	}

	node_name = String::utf8(startName, (int)(endName - startName));
#ifdef DEBUG_XML
	print_line("XML OPEN: " + node_name);
#endif

	if (*P) {
		next_char();
	}
}

void XMLParser::_parse_current_node()
{
	const char* start = P;
	node_offset = P - data;

	// more forward until '<' found
	while (*P != '<' && *P) {
		next_char();
	}

	if (P - start > 0) {
		// we found some text, store it
		if (_set_text(start, P)) {
			return;
		}
	}

	if (!*P) {
		return;
	}

	next_char();

	// based on current token, parse and report next element
	switch (*P) {
	case '/':
		_parse_closing_xml_element();
		break;
	case '?':
		_ignore_definition();
		break;
	case '!':
		if (!_parse_cdata()) {
			_parse_comment();
		}
		break;
	default:
		_parse_opening_xml_element();
		break;
	}
}

uint64_t XMLParser::get_node_offset() const { return node_offset; }

Error XMLParser::seek(uint64_t p_pos)
{
	ERR_FAIL_NULL_V(data, ERR_FILE_EOF);
	ERR_FAIL_COND_V(p_pos >= length, ERR_FILE_EOF);

	P = data + p_pos;

	return read();
}

Error XMLParser::read()
{
	// if end not reached, parse the node
	if (P && (P - data) < (int64_t)length - 1 && *P != 0) {
		_parse_current_node();
		return OK;
	}

	return ERR_FILE_EOF;
}

XMLParser::NodeType XMLParser::get_node_type() { return node_type; }

String XMLParser::get_node_data() const
{
	ERR_FAIL_COND_V(node_type != NODE_TEXT, "");
	return node_name;
}

String XMLParser::get_node_name() const
{
	ERR_FAIL_COND_V(node_type == NODE_TEXT, "");
	return node_name;
}

int XMLParser::get_attribute_count() const { return attributes.size(); }

String XMLParser::get_attribute_name(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, attributes.size(), "");
	return attributes[p_idx].first;
}

String XMLParser::get_attribute_value(int p_idx) const
{
	ERR_FAIL_INDEX_V(p_idx, attributes.size(), "");
	return attributes[p_idx].second;
}

bool XMLParser::has_attribute(const String& p_name) const
{
	for (int i = 0; i < attributes.size(); i++) {
		if (attributes[i].first == p_name) {
			return true;
		}
	}

	return false;
}

String XMLParser::get_named_attribute_value(const String& p_name) const
{
	int idx = -1;
	for (int i = 0; i < attributes.size(); i++) {
		if (attributes[i].first == p_name) {
			idx = i;
			break;
		}
	}

	ERR_FAIL_COND_V_MSG(idx < 0, "", vformat("Attribute not found: '%s'.", p_name));

	return attributes[idx].second;
}

String XMLParser::get_named_attribute_value_safe(const String& p_name) const
{
	int idx = -1;
	for (int i = 0; i < attributes.size(); i++) {
		if (attributes[i].first == p_name) {
			idx = i;
			break;
		}
	}

	if (idx < 0) {
		return "";
	}
	return attributes[idx].second;
}

bool XMLParser::is_empty() const { return node_empty; }

Error XMLParser::open_buffer(const Vector<uint8_t>& p_buffer)
{
	ERR_FAIL_COND_V(p_buffer.is_empty(), ERR_INVALID_DATA);

	if (data_copy) {
		memdelete_arr(data_copy);
		data_copy = nullptr;
	}

	length = p_buffer.size();
	data_copy = memnew_arr(char, length + 1);
	memcpy(data_copy, p_buffer.ptr(), length);
	data_copy[length] = 0;
	data = data_copy;
	P = data;
	current_line = 0;

	return OK;
}

Error XMLParser::_open_buffer(const uint8_t* p_buffer, size_t p_size)
{
	ERR_FAIL_COND_V(p_size == 0, ERR_INVALID_DATA);
	ERR_FAIL_NULL_V(p_buffer, ERR_INVALID_DATA);

	if (data_copy) {
		memdelete_arr(data_copy);
		data_copy = nullptr;
	}

	length = p_size;
	data = (const char*)p_buffer;
	P = data;
	current_line = 0;

	return OK;
}

Error XMLParser::open(const String& p_path)
{
	Error err;
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::READ, &err);

	ERR_FAIL_COND_V_MSG(err != OK, err, vformat("Cannot open file '%s'.", p_path));

	length = file->get_length();
	ERR_FAIL_COND_V(length < 1, ERR_FILE_CORRUPT);

	if (data_copy) {
		memdelete_arr(data_copy);
		data_copy = nullptr;
	}

	data_copy = memnew_arr(char, length + 1);
	file->get_buffer((uint8_t*)data_copy, length);
	data_copy[length] = 0;
	data = data_copy;
	P = data;
	current_line = 0;

	return OK;
}

void XMLParser::skip_section()
{
	// skip if this element is empty anyway.
	if (is_empty()) {
		return;
	}

	// read until we've reached the last element in this section
	int tagcount = 1;

	while (tagcount && read() == OK) {
		if (get_node_type() == XMLParser::NODE_ELEMENT && !is_empty()) {
			++tagcount;
		}
		else if (get_node_type() == XMLParser::NODE_ELEMENT_END) {
			--tagcount;
		}
	}
}

void XMLParser::close()
{
	if (data_copy) {
		memdelete_arr(data);
		data_copy = nullptr;
	}
	data = nullptr;
	length = 0;
	P = nullptr;
	node_empty = false;
	node_type = NODE_NONE;
	node_offset = 0;
}

int XMLParser::get_current_line() const { return current_line; }

XMLParser::~XMLParser()
{
	if (data_copy) {
		memdelete_arr(data_copy);
		data_copy = nullptr;
	}
}

// translation_loader_po.cpp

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

Ref<Resource> ResourceLoader::load_translation(Ref<FileAccess> r_file, Error *r_error) {
	if (r_error) {
		*r_error = ERR_FILE_CORRUPT;
	}

	const String path = r_file->get_path();
	Ref<Translation> translation;
	translation.instantiate();
	String config;

	uint32_t magic = r_file->get_32();
	if (magic == 0x950412de) {
		// Load binary MO file.

		uint16_t version_maj = r_file->get_16();
		uint16_t version_min = r_file->get_16();
		ERR_FAIL_COND_V_MSG(version_maj > 1, Ref<Resource>(), vformat("Unsupported MO file %s, version %d.%d.", path, version_maj, version_min));

		uint32_t num_strings = r_file->get_32();
		uint32_t id_table_offset = r_file->get_32();
		uint32_t trans_table_offset = r_file->get_32();

		// Read string tables.
		for (uint32_t i = 0; i < num_strings; i++) {
			String msg_id;
			String msg_id_plural;
			String msg_context;

			// Read id strings and context.
			{
				Vector<uint8_t> data;
				r_file->seek(id_table_offset + i * 8);
				uint32_t str_start = 0;
				uint32_t str_len = r_file->get_32();
				uint32_t str_offset = r_file->get_32();

				data.resize(str_len + 1);
				r_file->seek(str_offset);
				r_file->get_buffer(data.ptrw(), str_len);
				data.write[str_len] = 0;

				bool is_plural = false;
				for (uint32_t j = 0; j < str_len + 1; j++) {
					if (data[j] == 0x04) {
						msg_context.clear();
						msg_context.append_utf8((const char *)data.ptr(), j);
						str_start = j + 1;
					}
					if (data[j] == 0x00) {
						if (is_plural) {
							msg_id_plural.clear();
							msg_id_plural.append_utf8((const char *)(data.ptr() + str_start), j - str_start);
						} else {
							msg_id.clear();
							msg_id.append_utf8((const char *)(data.ptr() + str_start), j - str_start);
							is_plural = true;
						}
						str_start = j + 1;
					}
				}
			}

			// Read translated strings.
			{
				Vector<uint8_t> data;
				r_file->seek(trans_table_offset + i * 8);
				uint32_t str_len = r_file->get_32();
				uint32_t str_offset = r_file->get_32();

				data.resize(str_len + 1);
				r_file->seek(str_offset);
				r_file->get_buffer(data.ptrw(), str_len);
				data.write[str_len] = 0;

				if (msg_id.is_empty()) {
					config = String::utf8((const char *)data.ptr(), str_len);
					// Record plural rule.
					int p_start = config.find("Plural-Forms");
					if (p_start != -1) {
						int p_end = config.find_char('\n', p_start);
						translation->set_plural_rules_override(config.substr(p_start, p_end - p_start));
					}
				} else {
					uint32_t str_start = 0;
					Vector<String> plural_msg;
					for (uint32_t j = 0; j < str_len + 1; j++) {
						if (data[j] == 0x00) {
							if (msg_id_plural.is_empty()) {
								translation->add_message(msg_id, String::utf8((const char *)(data.ptr() + str_start), j - str_start), msg_context);
							} else {
								plural_msg.push_back(String::utf8((const char *)(data.ptr() + str_start), j - str_start));
							}
							str_start = j + 1;
						}
					}
					if (!plural_msg.is_empty()) {
						translation->add_plural_message(msg_id, plural_msg, msg_context);
					}
				}
			}
		}

	} else {
		// Try to load as text PO file.
		r_file->seek(0);

		enum Status {
			STATUS_NONE,
			STATUS_READING_ID,
			STATUS_READING_STRING,
			STATUS_READING_CONTEXT,
			STATUS_READING_PLURAL,
		};

		Status status = STATUS_NONE;

		String msg_id;
		String msg_str;
		String msg_context;
		Vector<String> msgs_plural;

		if (r_error) {
			*r_error = ERR_FILE_CORRUPT;
		}

		int line = 1;
		int plural_forms = 0;
		int plural_index = -1;
		bool entered_context = false;
		bool skip_this = false;
		bool skip_next = false;
		bool is_eof = false;

		while (!is_eof) {
			String l = r_file->get_line().strip_edges();
			is_eof = r_file->eof_reached();

			// If we reached last line and it's not a content line, break, otherwise let processing that last loop
			if (is_eof && l.is_empty()) {
				if (status == STATUS_READING_ID || status == STATUS_READING_CONTEXT || (status == STATUS_READING_PLURAL && plural_index != plural_forms - 1)) {
					ERR_FAIL_V_MSG(Ref<Resource>(), vformat("Unexpected EOF while reading PO file at: %s:%d.", path, line));
				} else {
					break;
				}
			}

			if (l.begins_with("msgctxt")) {
				ERR_FAIL_COND_V_MSG(status != STATUS_READING_STRING && status != STATUS_READING_PLURAL, Ref<Resource>(), vformat("Unexpected 'msgctxt', was expecting 'msgid_plural' or 'msgstr' before 'msgctxt' while parsing: %s:%d.", path, line));

				// In PO file, "msgctxt" appears before "msgid". If we encounter a "msgctxt", we add what we have read
				// and set "entered_context" to true to prevent adding twice.
				if (!skip_this && !msg_id.is_empty()) {
					if (status == STATUS_READING_STRING) {
						translation->add_message(msg_id, msg_str, msg_context);
					} else if (status == STATUS_READING_PLURAL) {
						ERR_FAIL_COND_V_MSG(plural_index != plural_forms - 1, Ref<Resource>(), vformat("Number of 'msgstr[]' doesn't match with number of plural forms: %s:%d.", path, line));
						translation->add_plural_message(msg_id, msgs_plural, msg_context);
					}
				}
				msg_context = "";
				l = l.substr(7).strip_edges();
				status = STATUS_READING_CONTEXT;
				entered_context = true;
			}

			if (l.begins_with("msgid_plural")) {
				if (plural_forms == 0) {
					ERR_FAIL_V_MSG(Ref<Resource>(), vformat("PO file uses 'msgid_plural' but 'Plural-Forms' is invalid or missing in header: %s:%d.", path, line));
				} else if (status != STATUS_READING_ID) {
					ERR_FAIL_V_MSG(Ref<Resource>(), vformat("Unexpected 'msgid_plural', was expecting 'msgid' before 'msgid_plural' while parsing: %s:%d.", path, line));
				}
				// We don't record the message in "msgid_plural" itself as tr_n(), TTRN(), RTRN() interfaces provide the plural string already.
				// We just have to reset variables related to plurals for "msgstr[]" later on.
				l = l.substr(12).strip_edges();
				plural_index = -1;
				msgs_plural.clear();
				msgs_plural.resize(plural_forms);
				status = STATUS_READING_PLURAL;
			} else if (l.begins_with("msgid")) {
				ERR_FAIL_COND_V_MSG(status == STATUS_READING_ID, Ref<Resource>(), vformat("Unexpected 'msgid', was expecting 'msgstr' while parsing: %s:%d.", path, line));

				if (!msg_id.is_empty()) {
					if (!skip_this && !entered_context) {
						if (status == STATUS_READING_STRING) {
							translation->add_message(msg_id, msg_str, msg_context);
						} else if (status == STATUS_READING_PLURAL) {
							ERR_FAIL_COND_V_MSG(plural_index != plural_forms - 1, Ref<Resource>(), vformat("Number of 'msgstr[]' doesn't match with number of plural forms: %s:%d.", path, line));
							translation->add_plural_message(msg_id, msgs_plural, msg_context);
						}
					}
				} else if (config.is_empty()) {
					config = msg_str;
					// Record plural rule.
					int p_start = config.find("Plural-Forms");
					if (p_start != -1) {
						int p_end = config.find_char('\n', p_start);
						translation->set_plural_rules_override(config.substr(p_start, p_end - p_start));
						plural_forms = translation->get_nplurals();
					}
				}

				l = l.substr(5).strip_edges();
				status = STATUS_READING_ID;
				// If we did not encounter msgctxt, we reset context to empty to reset it.
				if (!entered_context) {
					msg_context = "";
				}
				msg_id = "";
				msg_str = "";
				skip_this = skip_next;
				skip_next = false;
				entered_context = false;
			}

			if (l.begins_with("msgstr[")) {
				ERR_FAIL_COND_V_MSG(status != STATUS_READING_PLURAL, Ref<Resource>(), vformat("Unexpected 'msgstr[]', was expecting 'msgid_plural' before 'msgstr[]' while parsing: %s:%d.", path, line));
				plural_index++; // Increment to add to the next slot in vector msgs_plural.
				l = l.substr(9).strip_edges();
			} else if (l.begins_with("msgstr")) {
				ERR_FAIL_COND_V_MSG(status != STATUS_READING_ID, Ref<Resource>(), vformat("Unexpected 'msgstr', was expecting 'msgid' before 'msgstr' while parsing: %s:%d.", path, line));
				l = l.substr(6).strip_edges();
				status = STATUS_READING_STRING;
			}

			if (l.is_empty() || l.begins_with("#")) {
				if (l.contains("fuzzy")) {
					skip_next = true;
				}
				line++;
				continue; // Nothing to read or comment.
			}

			ERR_FAIL_COND_V_MSG(!l.begins_with("\"") || status == STATUS_NONE, Ref<Resource>(), vformat("Invalid line '%s' while parsing: %s:%d.", l, path, line));

			l = l.substr(1);
			// Find final quote, ignoring escaped ones (\").
			// The escape_next logic is necessary to properly parse things like \\"
			// where the backslash is the one being escaped, not the quote.
			int end_pos = -1;
			bool escape_next = false;
			for (int i = 0; i < l.length(); i++) {
				if (l[i] == '\\' && !escape_next) {
					escape_next = true;
					continue;
				}

				if (l[i] == '"' && !escape_next) {
					end_pos = i;
					break;
				}

				escape_next = false;
			}

			ERR_FAIL_COND_V_MSG(end_pos == -1, Ref<Resource>(), vformat("Expected '\"' at end of message while parsing: %s:%d.", path, line));

			l = l.substr(0, end_pos);
			l = l.c_unescape();

			if (status == STATUS_READING_ID) {
				msg_id += l;
			} else if (status == STATUS_READING_STRING) {
				msg_str += l;
			} else if (status == STATUS_READING_CONTEXT) {
				msg_context += l;
			} else if (status == STATUS_READING_PLURAL && plural_index >= 0) {
				ERR_FAIL_COND_V_MSG(plural_index >= plural_forms, Ref<Resource>(), vformat("Unexpected plural form while parsing: %s:%d.", path, line));
				msgs_plural.write[plural_index] = msgs_plural[plural_index] + l;
			}

			line++;
		}

		// Add the last set of data from last iteration.
		if (status == STATUS_READING_STRING) {
			if (!msg_id.is_empty()) {
				if (!skip_this) {
					translation->add_message(msg_id, msg_str, msg_context);
				}
			} else if (config.is_empty()) {
				config = msg_str;
			}
		} else if (status == STATUS_READING_PLURAL) {
			if (!skip_this && !msg_id.is_empty()) {
				ERR_FAIL_COND_V_MSG(plural_index != plural_forms - 1, Ref<Resource>(), vformat("Number of 'msgstr[]' doesn't match with number of plural forms: %s:%d.", path, line));
				translation->add_plural_message(msg_id, msgs_plural, msg_context);
			}
		}
	}

	ERR_FAIL_COND_V_MSG(config.is_empty(), Ref<Resource>(), vformat("No config found in file: '%s'.", path));

	Vector<String> configs = config.split("\n");
	for (int i = 0; i < configs.size(); i++) {
		String c = configs[i].strip_edges();
		int p = c.find_char(':');
		if (p == -1) {
			continue;
		}
		String prop = c.substr(0, p).strip_edges();
		String value = c.substr(p + 1).strip_edges();

		if (prop == "X-Language" || prop == "Language") {
			translation->set_locale(value);
		}
	}

	if (r_error) {
		*r_error = OK;
	}

	return translation;
}

Ref<Resource> _po_res_load(const String &p_path, const String &p_original_path, Error *r_error, bool p_use_sub_threads, float *r_progress, ResourceFormatLoader::CacheMode p_cache_mode) {
	if (r_error) {
		*r_error = ERR_CANT_OPEN;
	}
	Ref<FileAccess> f = FileAccess::open(p_path, FileAccess::READ);
	ERR_FAIL_COND_V_MSG(f.is_null(), Ref<Resource>(), vformat("Cannot open file '%s'.", p_path));
	return ResourceLoader::load_translation(f, r_error);
}

bool _po_res_handles_type(const String &p_type) {
	return p_type == "Translation";
}

String _po_res_get_type(const String &p_path) {
	if (p_path.has_extension("po") || p_path.has_extension("mo")) {
		return "Translation";
	}
	return "";
}
#ifdef TOOLS_ENABLED
using UITextField = std::tuple<Rect2, String, String, int, int, float, bool>;
bool ui_tf_handle_mouse_button(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_mouse_motion(
	UITextField& r_tf, const InputEvent& p_event, const Ref<Font>& p_font, int p_font_size);
bool ui_tf_handle_key(UITextField& r_tf, const InputEvent& p_key_event, char32_t p_disallow_char = 0);
void ui_tf_draw(const UITextField& p_tf, RID p_ci, const Ref<Font>& p_font, bool p_focused, int p_font_size,
	const Color& p_bg, const Color& p_accent, const Color& p_border, float p_right_reserve = 0.0f);

namespace UIDraw
{
float centered_baseline_y(const Ref<Font>& p_font, const Rect2& p_rect, int p_font_size);
void draw_bordered_rect(RID p_ci, const Rect2& p_rect, const Color& p_fill, const Color& p_border,
	float p_border_w = 1.0f);
void draw_dock_panel(RID p_ci, const Ref<Font>& p_font, const Rect2& p_rect, const String& p_title,
	const Color& p_dock_bg, const Color& p_hdr_bg, const Color& p_title_col, float p_hdr_h = 30.0f,
	float p_right_reserve = 12.0f);
void draw_clipped_line(RID p_ci, const Rect2& p_clip, Point2 p_a, Point2 p_b, const Color& p_col,
	float p_width = 1.0f);
} // namespace UIDraw

namespace EditorUI
{
// Built-in 2D Image & Primitive Shape Composer (zero new class/struct types).
enum ImgToolKind
{
	IMG_TOOL_SELECT = 0,
	IMG_TOOL_RECT = 1,
	IMG_TOOL_ELLIPSE = 2,
	IMG_TOOL_TRIANGLE = 3,
	IMG_TOOL_DIAMOND = 4,
	IMG_TOOL_LINE = 5,
	IMG_TOOL_BRUSH = 6,
	IMG_TOOL_ERASER = 7,
	IMG_TOOL_FILL = 8,
	IMG_TOOL_COUNT = 9,
};

enum ImgShapeKind
{
	IMG_SHAPE_RECT = 1,
	IMG_SHAPE_ELLIPSE = 2,
	IMG_SHAPE_TRIANGLE = 3,
	IMG_SHAPE_DIAMOND = 4,
	IMG_SHAPE_LINE = 5,
};

// ImgShape tuple:
// <0>=kind, <1>=p0, <2>=p1, <3>=color, <4>=filled, <5>=thickness, <6>=mirror_x, <7>=orient (0=Up,1=Right,2=Down,3=Left)
using ImgShape = std::tuple<int, Vector2, Vector2, Color, bool, int, bool, int>;

// ImgUndoSnap tuple:
// <0>=base_rgba_bytes, <1>=width, <2>=height, <3>=shapes, <4>=selected_shape_idx, <5>=smooth_aa
using ImgUndoSnap = std::tuple<Vector<uint8_t>, int, int, LocalVector<ImgShape>, int, bool>;

// ImgHitBtn tuple: <0>=id, <1>=rect, <2>=label, <3>=active, <4>=primary
using ImgHitBtn = std::tuple<int, Rect2, String, bool, bool>;

static Ref<Image> s_img_base;
static Ref<Image> s_img_comp;
static Ref<ImageTexture> s_img_tex;
static RID s_img_nearest_ci;
static RID s_img_overlay_ci;
static RID s_img_parent_ci;

static String s_img_open_path;
static String s_img_open_name;
static UITextField s_img_name_tf =
	UITextField(Rect2(), "sprite_1.png", "filename.png", 12, 12, 0.0f, false);
static bool s_img_name_focused = false;
static Ref<Font> s_img_last_font;
static int s_img_last_bfont = 11;
static bool s_img_dirty = false;
static bool s_img_comp_dirty = true;

static LocalVector<ImgShape> s_img_shapes;
static int s_img_selected_shape = -1;

static LocalVector<ImgUndoSnap> s_img_undo;
static LocalVector<ImgUndoSnap> s_img_redo;

static int s_img_tool = IMG_TOOL_RECT;
static Color s_img_color = Color(0.20f, 0.82f, 0.98f, 1.0f);
static bool s_img_filled = true;
static int s_img_thickness = 2;
static bool s_img_mirror_x = false;
static bool s_img_smooth_aa = false;
static int s_img_tri_orient = 0;

static float s_img_zoom = 10.0f;
static bool s_img_zoom_auto = true;
static Vector2 s_img_pan;
static Point2i s_img_hover_px = Point2i(-1, -1);
static bool s_img_hover_in_canvas = false;

static int s_img_hover_btn = -1;
static int s_img_pressed_btn = -1;
static int s_img_drag_slider = -1; // 0=R, 1=G, 2=B, 3=A
static int s_img_layer_scroll = 0;

// Canvas drag state: 0=none, 1=creating_shape, 2=moving_shape, 3=resizing_handle, 4=brush_stroke, 5=panning
static int s_img_drag_mode = 0;
static int s_img_resize_handle = -1;
static Vector2 s_img_drag_start_px;
static Vector2 s_img_drag_orig_p0;
static Vector2 s_img_drag_orig_p1;
static Point2i s_img_last_brush_px = Point2i(-1, -1);

static LocalVector<ImgHitBtn> s_img_btns;
static Rect2 s_img_swatch_rects[24];
static Rect2 s_img_slider_rects[4];
static LocalVector<Pair<int, Rect2>> s_img_layer_rects;
static Rect2 s_img_canvas_area;

static const Color k_img_palette[24] = {
	Color(0.20f, 0.82f, 0.98f, 1.0f), Color(0.08f, 0.44f, 0.76f, 1.0f),
	Color(0.18f, 0.28f, 0.46f, 1.0f), Color(0.95f, 0.98f, 1.00f, 1.0f),
	Color(0.74f, 0.80f, 0.88f, 1.0f), Color(0.42f, 0.48f, 0.56f, 1.0f),
	Color(0.20f, 0.24f, 0.30f, 1.0f), Color(0.06f, 0.08f, 0.11f, 1.0f),
	Color(1.00f, 0.62f, 0.18f, 1.0f), Color(1.00f, 0.86f, 0.24f, 1.0f),
	Color(0.96f, 0.26f, 0.30f, 1.0f), Color(0.68f, 0.12f, 0.22f, 1.0f),
	Color(0.24f, 0.94f, 0.58f, 1.0f), Color(0.14f, 0.62f, 0.38f, 1.0f),
	Color(0.56f, 0.88f, 0.24f, 1.0f), Color(0.22f, 0.76f, 0.72f, 1.0f),
	Color(0.66f, 0.38f, 0.96f, 1.0f), Color(0.94f, 0.36f, 0.76f, 1.0f),
	Color(0.86f, 0.56f, 0.32f, 1.0f), Color(0.52f, 0.32f, 0.18f, 1.0f),
	Color(0.25f, 0.95f, 1.00f, 0.45f), Color(1.00f, 0.72f, 0.22f, 0.50f),
	Color(0.00f, 0.00f, 0.00f, 0.55f), Color(0.00f, 0.00f, 0.00f, 0.00f),
};

static const char* _img_shape_kind_name(int p_kind)
{
	switch (p_kind) {
	case IMG_SHAPE_RECT:
		return "Rect";
	case IMG_SHAPE_ELLIPSE:
		return "Circle";
	case IMG_SHAPE_TRIANGLE:
		return "Tri";
	case IMG_SHAPE_DIAMOND:
		return "Diamond";
	case IMG_SHAPE_LINE:
		return "Line";
	default:
		return "Shape";
	}
}

static void _img_push_undo()
{
	if (s_img_base.is_null()) {
		return;
	}
	if (s_img_undo.size() >= 48) {
		s_img_undo.remove_at(0);
	}
	s_img_undo.push_back(ImgUndoSnap(s_img_base->get_data(), s_img_base->get_width(),
		s_img_base->get_height(), s_img_shapes, s_img_selected_shape, s_img_smooth_aa));
	s_img_redo.clear();
}

static void _img_apply_snap(const ImgUndoSnap& p_snap)
{
	s_img_base = Image::create_from_data(
		std::get<1>(p_snap), std::get<2>(p_snap), false, Image::FORMAT_RGBA8, std::get<0>(p_snap));
	s_img_shapes = std::get<3>(p_snap);
	s_img_selected_shape = CLAMP(std::get<4>(p_snap), -1, (int)s_img_shapes.size() - 1);
	s_img_smooth_aa = std::get<5>(p_snap);
	s_img_comp_dirty = true;
	s_img_dirty = true;
}

static bool _img_do_undo()
{
	if (s_img_undo.is_empty() || s_img_base.is_null()) {
		return false;
	}
	s_img_redo.push_back(ImgUndoSnap(s_img_base->get_data(), s_img_base->get_width(),
		s_img_base->get_height(), s_img_shapes, s_img_selected_shape, s_img_smooth_aa));
	ImgUndoSnap snap = s_img_undo[s_img_undo.size() - 1];
	s_img_undo.remove_at(s_img_undo.size() - 1);
	_img_apply_snap(snap);
	return true;
}

static bool _img_do_redo()
{
	if (s_img_redo.is_empty() || s_img_base.is_null()) {
		return false;
	}
	s_img_undo.push_back(ImgUndoSnap(s_img_base->get_data(), s_img_base->get_width(),
		s_img_base->get_height(), s_img_shapes, s_img_selected_shape, s_img_smooth_aa));
	ImgUndoSnap snap = s_img_redo[s_img_redo.size() - 1];
	s_img_redo.remove_at(s_img_redo.size() - 1);
	_img_apply_snap(snap);
	return true;
}

static inline Color _img_blend_src_over(const Color& p_dst, const Color& p_src)
{
	const float sa = CLAMP(p_src.a, 0.0f, 1.0f);
	if (sa <= 0.0005f) {
		return p_dst;
	}
	if (sa >= 0.9995f) {
		return Color(p_src.r, p_src.g, p_src.b, 1.0f);
	}
	const float da = CLAMP(p_dst.a, 0.0f, 1.0f);
	const float out_a = sa + da * (1.0f - sa);
	if (out_a <= 0.0005f) {
		return Color(0, 0, 0, 0);
	}
	const float inv_a = 1.0f / out_a;
	return Color((p_src.r * sa + p_dst.r * da * (1.0f - sa)) * inv_a,
		(p_src.g * sa + p_dst.g * da * (1.0f - sa)) * inv_a,
		(p_src.b * sa + p_dst.b * da * (1.0f - sa)) * inv_a, out_a);
}

static inline float _img_tri_edge_dist(Vector2 p_pt, Vector2 p_a, Vector2 p_b, float p_sign)
{
	Vector2 e = p_b - p_a;
	float len = e.length();
	if (len <= 1e-5f) {
		return -1.0f;
	}
	return p_sign * (e.x * (p_pt.y - p_a.y) - e.y * (p_pt.x - p_a.x)) / len;
}

static bool _img_shape_hit_single(const ImgShape& p_sh, float p_cx, float p_cy)
{
	const int kind = std::get<0>(p_sh);
	const Vector2 p0 = std::get<1>(p_sh);
	const Vector2 p1 = std::get<2>(p_sh);
	const bool filled = std::get<4>(p_sh);
	const float thick = (float)MAX(1, std::get<5>(p_sh));

	if (kind == IMG_SHAPE_LINE) {
		Vector2 ab = p1 - p0;
		float len2 = ab.length_squared();
		Vector2 pt(p_cx, p_cy);
		float u = (len2 > 1e-6f) ? CLAMP((pt - p0).dot(ab) / len2, 0.0f, 1.0f) : 0.0f;
		float d = pt.distance_to(p0 + ab * u);
		return d <= MAX(0.55f, thick * 0.5f);
	}

	const float x0 = MIN(p0.x, p1.x);
	const float y0 = MIN(p0.y, p1.y);
	const float x1 = MAX(x0 + 1.0f, MAX(p0.x, p1.x));
	const float y1 = MAX(y0 + 1.0f, MAX(p0.y, p1.y));
	const float mx = 0.5f * (x0 + x1);
	const float my = 0.5f * (y0 + y1);
	const float rx = MAX(0.5f, 0.5f * (x1 - x0));
	const float ry = MAX(0.5f, 0.5f * (y1 - y0));

	if (kind == IMG_SHAPE_RECT) {
		if (p_cx < x0 || p_cx > x1 || p_cy < y0 || p_cy > y1) {
			return false;
		}
		if (filled) {
			return true;
		}
		return (p_cx < x0 + thick || p_cx > x1 - thick || p_cy < y0 + thick || p_cy > y1 - thick);
	}

	if (kind == IMG_SHAPE_ELLIPSE) {
		float nx = (p_cx - mx) / rx;
		float ny = (p_cy - my) / ry;
		if (nx * nx + ny * ny > 1.0f) {
			return false;
		}
		if (filled || rx <= thick || ry <= thick) {
			return true;
		}
		float inx = (p_cx - mx) / (rx - thick);
		float iny = (p_cy - my) / (ry - thick);
		return (inx * inx + iny * iny) > 1.0f;
	}

	if (kind == IMG_SHAPE_DIAMOND) {
		float ax = std::abs(p_cx - mx);
		float ay = std::abs(p_cy - my);
		float hyp = std::hypot(rx, ry);
		if (hyp <= 1e-5f) {
			return false;
		}
		float d = (rx * ry - (ax * ry + ay * rx)) / hyp;
		if (d < -0.02f) {
			return false;
		}
		return filled ? true : (d < thick);
	}

	if (kind == IMG_SHAPE_TRIANGLE) {
		const int orient = std::get<7>(p_sh) & 3;
		Vector2 a, b, c;
		if (orient == 0) {
			a = Vector2(mx, y0);
			b = Vector2(x1, y1);
			c = Vector2(x0, y1);
		} else if (orient == 1) {
			a = Vector2(x1, my);
			b = Vector2(x0, y1);
			c = Vector2(x0, y0);
		} else if (orient == 2) {
			a = Vector2(mx, y1);
			b = Vector2(x0, y0);
			c = Vector2(x1, y0);
		} else {
			a = Vector2(x0, my);
			b = Vector2(x1, y0);
			c = Vector2(x1, y1);
		}
		Vector2 cen = (a + b + c) / 3.0f;
		float sgn = ((b.x - a.x) * (cen.y - a.y) - (b.y - a.y) * (cen.x - a.x)) >= 0.0f ? 1.0f : -1.0f;
		Vector2 pt(p_cx, p_cy);
		float d0 = _img_tri_edge_dist(pt, a, b, sgn);
		float d1 = _img_tri_edge_dist(pt, b, c, sgn);
		float d2 = _img_tri_edge_dist(pt, c, a, sgn);
		float md = MIN(d0, MIN(d1, d2));
		if (md < -0.02f) {
			return false;
		}
		return filled ? true : (md < thick);
	}

	return false;
}

static void _img_rasterize_shape_onto(Ref<Image>& r_dst, const ImgShape& p_sh, bool p_aa)
{
	if (r_dst.is_null()) {
		return;
	}
	const int w = r_dst->get_width();
	const int h = r_dst->get_height();
	const Color col = std::get<3>(p_sh);
	if (col.a <= 0.0005f || w <= 0 || h <= 0) {
		return;
	}
	const bool mir = std::get<6>(p_sh);
	const Vector2 p0 = std::get<1>(p_sh);
	const Vector2 p1 = std::get<2>(p_sh);
	const float pad = (float)MAX(2, std::get<5>(p_sh)) + 2.0f;
	int min_x = mir ? 0 : CLAMP((int)Math::floor(MIN(p0.x, p1.x) - pad), 0, w - 1);
	int max_x = mir ? (w - 1) : CLAMP((int)Math::ceil(MAX(p0.x, p1.x) + pad), 0, w - 1);
	int min_y = CLAMP((int)Math::floor(MIN(p0.y, p1.y) - pad), 0, h - 1);
	int max_y = CLAMP((int)Math::ceil(MAX(p0.y, p1.y) + pad), 0, h - 1);

	for (int py = min_y; py <= max_y; py++) {
		for (int px = min_x; px <= max_x; px++) {
			float cov = 0.0f;
			if (!p_aa) {
				float cx = (float)px + 0.5f;
				float cy = (float)py + 0.5f;
				bool hit = _img_shape_hit_single(p_sh, cx, cy) ||
					(mir && _img_shape_hit_single(p_sh, (float)w - cx, cy));
				cov = hit ? 1.0f : 0.0f;
			} else {
				int hits = 0;
				for (int sy = 0; sy < 4; sy++) {
					float cy = (float)py + ((float)sy + 0.5f) * 0.25f;
					for (int sx = 0; sx < 4; sx++) {
						float cx = (float)px + ((float)sx + 0.5f) * 0.25f;
						if (_img_shape_hit_single(p_sh, cx, cy) ||
							(mir && _img_shape_hit_single(p_sh, (float)w - cx, cy))) {
							hits++;
						}
					}
				}
				cov = (float)hits / 16.0f;
			}
			if (cov > 0.0f) {
				Color dst_c = r_dst->get_pixel(px, py);
				Color src_c(col.r, col.g, col.b, col.a * cov);
				r_dst->set_pixel(px, py, _img_blend_src_over(dst_c, src_c));
			}
		}
	}
}

static void _img_rebuild_composite()
{
	if (s_img_base.is_null()) {
		return;
	}
	s_img_comp = Image::create_from_data(s_img_base->get_width(), s_img_base->get_height(), false,
		Image::FORMAT_RGBA8, s_img_base->get_data());
	for (uint32_t i = 0; i < s_img_shapes.size(); i++) {
		_img_rasterize_shape_onto(s_img_comp, s_img_shapes[i], s_img_smooth_aa);
	}
	if (s_img_tex.is_null() || s_img_tex->get_width() != s_img_comp->get_width() ||
		s_img_tex->get_height() != s_img_comp->get_height()) {
		s_img_tex = ImageTexture::create_from_image(s_img_comp);
	} else {
		s_img_tex->update(s_img_comp);
	}
	s_img_comp_dirty = false;
}

static void _img_paint_dab(int p_px, int p_py, int p_diam, const Color& p_col, bool p_erase, bool p_mir)
{
	if (s_img_base.is_null()) {
		return;
	}
	const int w = s_img_base->get_width();
	const int h = s_img_base->get_height();
	const float rad = MAX(0.5f, (float)p_diam * 0.5f);
	const int ir = (int)Math::ceil(rad);
	auto apply_at = [&](int cx_i, int cy_i) {
		for (int dy = -ir; dy <= ir; dy++) {
			for (int dx = -ir; dx <= ir; dx++) {
				int x = cx_i + dx;
				int y = cy_i + dy;
				if (x < 0 || x >= w || y < 0 || y >= h) {
					continue;
				}
				if (p_diam > 1 && ((float)(dx * dx + dy * dy) > rad * rad)) {
					continue;
				}
				if (p_erase || p_col.a <= 0.001f) {
					s_img_base->set_pixel(x, y, Color(0, 0, 0, 0));
				} else {
					s_img_base->set_pixel(x, y, _img_blend_src_over(s_img_base->get_pixel(x, y), p_col));
				}
			}
		}
	};
	apply_at(p_px, p_py);
	if (p_mir) {
		apply_at(w - 1 - p_px, p_py);
	}
}

static void _img_paint_segment(Point2i p_a, Point2i p_b, int p_diam, const Color& p_col, bool p_erase, bool p_mir)
{
	int x0 = p_a.x;
	int y0 = p_a.y;
	int x1 = p_b.x;
	int y1 = p_b.y;
	int dx = std::abs(x1 - x0);
	int sx = (x0 < x1) ? 1 : -1;
	int dy = -std::abs(y1 - y0);
	int sy = (y0 < y1) ? 1 : -1;
	int err = dx + dy;
	for (int guard = 0; guard < 2048; guard++) {
		_img_paint_dab(x0, y0, p_diam, p_col, p_erase, p_mir);
		if (x0 == x1 && y0 == y1) {
			break;
		}
		int e2 = 2 * err;
		if (e2 >= dy) {
			err += dy;
			x0 += sx;
		}
		if (e2 <= dx) {
			err += dx;
			y0 += sy;
		}
	}
	s_img_comp_dirty = true;
	s_img_dirty = true;
}

static void _img_flood_fill(int p_sx, int p_sy, const Color& p_fill_col)
{
	if (s_img_base.is_null()) {
		return;
	}
	if (!s_img_shapes.is_empty()) {
		_img_rebuild_composite();
		s_img_base = Image::create_from_data(s_img_comp->get_width(), s_img_comp->get_height(),
			false, Image::FORMAT_RGBA8, s_img_comp->get_data());
		s_img_shapes.clear();
		s_img_selected_shape = -1;
	}
	const int w = s_img_base->get_width();
	const int h = s_img_base->get_height();
	if (p_sx < 0 || p_sx >= w || p_sy < 0 || p_sy >= h) {
		return;
	}
	const Color target = s_img_base->get_pixel(p_sx, p_sy);
	auto same_col = [&](const Color& a, const Color& b) -> bool {
		if (a.a < 0.02f && b.a < 0.02f) {
			return true;
		}
		return std::abs(a.r - b.r) < 0.025f && std::abs(a.g - b.g) < 0.025f &&
			std::abs(a.b - b.b) < 0.025f && std::abs(a.a - b.a) < 0.025f;
	};
	if (same_col(target, p_fill_col)) {
		return;
	}
	LocalVector<uint8_t> visited;
	visited.resize(w * h);
	for (uint32_t i = 0; i < visited.size(); i++) {
		visited[i] = 0;
	}
	LocalVector<Point2i> queue;
	queue.push_back(Point2i(p_sx, p_sy));
	visited[p_sy * w + p_sx] = 1;
	uint32_t head = 0;
	while (head < queue.size()) {
		Point2i cur = queue[head++];
		s_img_base->set_pixel(cur.x, cur.y, p_fill_col);
		const int nx[4] = {cur.x - 1, cur.x + 1, cur.x, cur.x};
		const int ny[4] = {cur.y, cur.y, cur.y - 1, cur.y + 1};
		for (int k = 0; k < 4; k++) {
			if (nx[k] >= 0 && nx[k] < w && ny[k] >= 0 && ny[k] < h) {
				int idx = ny[k] * w + nx[k];
				if (!visited[idx] && same_col(s_img_base->get_pixel(nx[k], ny[k]), target)) {
					visited[idx] = 1;
					queue.push_back(Point2i(nx[k], ny[k]));
				}
			}
		}
	}
	s_img_comp_dirty = true;
	s_img_dirty = true;
}

static void _img_resize_canvas(int p_new_w, int p_new_h)
{
	if (s_img_base.is_null() || p_new_w <= 0 || p_new_h <= 0) {
		return;
	}
	const int old_w = s_img_base->get_width();
	const int old_h = s_img_base->get_height();
	if (old_w == p_new_w && old_h == p_new_h) {
		return;
	}
	_img_push_undo();
	Ref<Image> next = Image::create_empty(p_new_w, p_new_h, false, Image::FORMAT_RGBA8);
	next->fill(Color(0, 0, 0, 0));
	const int ox = (p_new_w - old_w) / 2;
	const int oy = (p_new_h - old_h) / 2;
	for (int y = 0; y < old_h; y++) {
		int dy = y + oy;
		if (dy < 0 || dy >= p_new_h) {
			continue;
		}
		for (int x = 0; x < old_w; x++) {
			int dx = x + ox;
			if (dx >= 0 && dx < p_new_w) {
				next->set_pixel(dx, dy, s_img_base->get_pixel(x, y));
			}
		}
	}
	Vector2 shift((float)ox, (float)oy);
	for (uint32_t i = 0; i < s_img_shapes.size(); i++) {
		std::get<1>(s_img_shapes[i]) += shift;
		std::get<2>(s_img_shapes[i]) += shift;
	}
	s_img_base = next;
	s_img_zoom_auto = true;
	s_img_pan = Vector2();
	s_img_comp_dirty = true;
	s_img_dirty = true;
}

static void _img_sync_name_tf(const String& p_rel_name)
{
	String nm = p_rel_name.is_empty() ? String("sprite_1.png") : p_rel_name;
	std::get<1>(s_img_name_tf) = nm;
	std::get<3>(s_img_name_tf) = nm.length();
	std::get<4>(s_img_name_tf) = nm.length();
	std::get<5>(s_img_name_tf) = 0.0f;
	std::get<6>(s_img_name_tf) = false;
}

bool editor_img_is_name_focused()
{
	return s_img_name_focused;
}

void editor_img_unfocus_name()
{
	s_img_name_focused = false;
	std::get<6>(s_img_name_tf) = false;
}

void editor_img_hide_overlays()
{
	if (s_img_nearest_ci.is_valid()) {
		Renderer::canvas_item_clear(s_img_nearest_ci);
	}
	if (s_img_overlay_ci.is_valid()) {
		Renderer::canvas_item_clear(s_img_overlay_ci);
	}
}

void editor_img_reset()
{
	if (s_img_nearest_ci.is_valid()) {
		Renderer::free_rid(s_img_nearest_ci);
		s_img_nearest_ci = RID();
	}
	if (s_img_overlay_ci.is_valid()) {
		Renderer::free_rid(s_img_overlay_ci);
		s_img_overlay_ci = RID();
	}
	s_img_parent_ci = RID();
	s_img_base = Ref<Image>();
	s_img_comp = Ref<Image>();
	s_img_tex = Ref<ImageTexture>();
	s_img_open_path = String();
	s_img_open_name = String();
	_img_sync_name_tf("sprite_1.png");
	s_img_name_focused = false;
	s_img_shapes.clear();
	s_img_selected_shape = -1;
	s_img_undo.clear();
	s_img_redo.clear();
	s_img_dirty = false;
	s_img_comp_dirty = true;
	s_img_drag_mode = 0;
	s_img_drag_slider = -1;
	s_img_hover_btn = -1;
	s_img_pressed_btn = -1;
}

bool editor_img_is_image_file(const String& p_path)
{
	String low = p_path.to_lower();
	return low.ends_with(".png") || low.ends_with(".jpg") || low.ends_with(".jpeg") ||
		low.ends_with(".webp") || low.ends_with(".bmp") || low.ends_with(".tga");
}

bool editor_img_is_dirty()
{
	return s_img_dirty;
}

String editor_img_get_open_path()
{
	return s_img_open_path;
}

String editor_img_get_open_rel_name()
{
	return s_img_open_name;
}

void editor_img_ensure_default_canvas(const String& p_project_path)
{
	(void)p_project_path;
	if (s_img_base.is_valid()) {
		return;
	}
	s_img_base = Image::create_empty(64, 64, false, Image::FORMAT_RGBA8);
	s_img_base->fill(Color(0, 0, 0, 0));
	s_img_shapes.clear();
	s_img_selected_shape = -1;
	s_img_undo.clear();
	s_img_redo.clear();
	s_img_open_path = String();
	s_img_open_name = String();
	_img_sync_name_tf("sprite_1.png");
	s_img_dirty = false;
	s_img_zoom_auto = true;
	s_img_pan = Vector2();
	s_img_comp_dirty = true;
}

bool editor_img_open_file(const String& p_path, const String& p_project_path, String& r_log_msg)
{
	if (p_path.is_empty() || !FileAccess::exists(p_path)) {
		r_log_msg = "Image file not found: " + p_path;
		return false;
	}
	Ref<Image> loaded;
	loaded.instantiate();
	if (ImageLoader::load_image(p_path, loaded) != OK || loaded.is_null() || loaded->is_empty()) {
		r_log_msg = "Failed to decode image: " + p_path.get_file();
		return false;
	}
	if (loaded->get_format() != Image::FORMAT_RGBA8) {
		loaded->convert(Image::FORMAT_RGBA8);
	}
	s_img_base = loaded;
	s_img_shapes.clear();
	s_img_selected_shape = -1;
	s_img_undo.clear();
	s_img_redo.clear();
	s_img_open_path = p_path;
	s_img_open_name = (!p_project_path.is_empty() && p_path.begins_with(p_project_path + "/"))
		? p_path.trim_prefix(p_project_path + "/")
		: p_path.get_file();
	_img_sync_name_tf(s_img_open_name);
	s_img_name_focused = false;
	s_img_dirty = false;
	s_img_smooth_aa = (loaded->get_width() >= 96 || loaded->get_height() >= 96);
	s_img_zoom_auto = true;
	s_img_pan = Vector2();
	s_img_comp_dirty = true;
	_img_rebuild_composite();
	r_log_msg = vformat("Opened image: res://%s (%dx%d RGBA8)",
		s_img_open_name, loaded->get_width(), loaded->get_height());
	return true;
}

static String _img_pick_next_sprite_path(const String& p_project_path, const String& p_subdir)
{
	String dir = p_subdir.is_empty() ? p_project_path : p_project_path.path_join(p_subdir);
	if (!DirAccess::dir_exists_absolute(dir)) {
		DirAccess::make_dir_recursive_absolute(dir);
	}
	for (int idx = 1; idx < 1000; idx++) {
		String candidate = dir.path_join(vformat("sprite_%d.png", idx));
		if (!FileAccess::exists(candidate)) {
			return candidate;
		}
	}
	return dir.path_join("sprite_custom.png");
}

bool editor_img_create_new(const String& p_project_path, const String& p_subdir, int p_w, int p_h,
	String& r_created_path, String& r_log_msg)
{
	if (p_project_path.is_empty()) {
		return false;
	}
	const int w = CLAMP(p_w, 8, 512);
	const int h = CLAMP(p_h, 8, 512);
	String target = _img_pick_next_sprite_path(p_project_path, p_subdir);
	Ref<Image> img = Image::create_empty(w, h, false, Image::FORMAT_RGBA8);
	img->fill(Color(0, 0, 0, 0));
	if (img->save_png(target) != OK) {
		r_log_msg = "ERROR: Failed to write new PNG: " + target;
		return false;
	}
	r_created_path = target;
	editor_img_open_file(target, p_project_path, r_log_msg);
	r_log_msg = vformat("Created new PNG: res://%s (%dx%d)", s_img_open_name, w, h);
	return true;
}

bool editor_img_save(const String& p_project_path, const String& p_subdir, String& r_saved_path,
	bool& r_created_new_file, String& r_log_msg)
{
	r_created_new_file = false;
	if (s_img_base.is_null()) {
		return false;
	}
	_img_rebuild_composite();
	if (s_img_comp.is_null()) {
		return false;
	}
	String target;
	String typed = std::get<1>(s_img_name_tf).strip_edges().replace("\\", "/");
	if (typed.begins_with("res://")) {
		typed = typed.trim_prefix("res://");
	}
	while (typed.begins_with("/")) {
		typed = typed.substr(1);
	}
	if (typed.contains("..")) {
		typed = typed.get_file();
	}
	if (!typed.is_empty() && !p_project_path.is_empty()) {
		if (!typed.to_lower().ends_with(".png")) {
			String ext = typed.get_extension().to_lower();
			typed = (ext == "jpg" || ext == "jpeg" || ext == "webp" || ext == "bmp" || ext == "tga")
				? (typed.get_basename() + ".png")
				: (typed + ".png");
		}
		String base_dir = typed.contains("/")
			? p_project_path
			: (p_subdir.is_empty() ? p_project_path : p_project_path.path_join(p_subdir));
		target = base_dir.path_join(typed);
		DirAccess::make_dir_recursive_absolute(target.get_base_dir());
		r_created_new_file = !FileAccess::exists(target) || (target != s_img_open_path);
	} else {
		target = s_img_open_path;
		if (target.is_empty()) {
			if (p_project_path.is_empty()) {
				return false;
			}
			target = _img_pick_next_sprite_path(p_project_path, p_subdir);
			r_created_new_file = true;
		} else if (!target.to_lower().ends_with(".png")) {
			target = target.get_basename() + ".png";
			r_created_new_file = !FileAccess::exists(target);
		}
	}
	if (s_img_comp->save_png(target) != OK) {
		r_log_msg = "ERROR: Could not save PNG to " + target;
		return false;
	}
	s_img_open_path = target;
	s_img_open_name = (!p_project_path.is_empty() && target.begins_with(p_project_path + "/"))
		? target.trim_prefix(p_project_path + "/")
		: target.get_file();
	_img_sync_name_tf(s_img_open_name);
	s_img_dirty = false;
	r_saved_path = target;
	r_log_msg = vformat("Saved PNG: res://%s (%dx%d, %d shape layers)",
		s_img_open_name, s_img_comp->get_width(), s_img_comp->get_height(), (int)s_img_shapes.size());
	return true;
}

static Rect2 _img_compute_canvas_screen_rect(const Rect2& p_area)
{
	if (s_img_base.is_null()) {
		return Rect2();
	}
	const float iw = (float)s_img_base->get_width();
	const float ih = (float)s_img_base->get_height();
	if (s_img_zoom_auto && p_area.size.x > 32.0f && p_area.size.y > 32.0f) {
		float zx = (p_area.size.x - 36.0f) / MAX(1.0f, iw);
		float zy = (p_area.size.y - 36.0f) / MAX(1.0f, ih);
		s_img_zoom = CLAMP(Math::floor(MIN(zx, zy) * 2.0f) * 0.5f, 1.0f, 24.0f);
		if (s_img_zoom < 1.0f) {
			s_img_zoom = 1.0f;
		}
	}
	const float sw = iw * s_img_zoom;
	const float sh = ih * s_img_zoom;
	const float cx = Math::round(p_area.position.x + (p_area.size.x - sw) * 0.5f + s_img_pan.x);
	const float cy = Math::round(p_area.position.y + (p_area.size.y - sh) * 0.5f + s_img_pan.y);
	return Rect2(cx, cy, sw, sh);
}

static Vector2 _img_screen_to_pixel_f(Point2 p_pt, const Rect2& p_canvas_rect)
{
	if (p_canvas_rect.size.x <= 0.0f || p_canvas_rect.size.y <= 0.0f || s_img_zoom <= 0.01f) {
		return Vector2();
	}
	return (p_pt - p_canvas_rect.position) / s_img_zoom;
}

static void _img_draw_pill_btn(RID p_ci, const Ref<Font>& p_font, int p_id, const Rect2& p_rect,
	const String& p_label, bool p_active, bool p_primary, int p_font_sz)
{
	s_img_btns.push_back(ImgHitBtn(p_id, p_rect, p_label, p_active, p_primary));
	const bool hov = (s_img_hover_btn == p_id);
	const bool prs = (s_img_pressed_btn == p_id && hov);

	Color bg(0.16f, 0.20f, 0.26f, 1.0f);
	Color border(0.24f, 0.30f, 0.38f, 1.0f);
	Color txt(0.90f, 0.93f, 0.97f, 1.0f);

	if (p_primary) {
		bg = prs ? Color(0.0f, 0.48f, 0.66f, 1.0f)
				 : (hov ? Color(0.06f, 0.68f, 0.88f, 1.0f) : Color(0.02f, 0.58f, 0.78f, 1.0f));
		border = Color(0.42f, 0.90f, 1.0f, 1.0f);
	} else if (p_active) {
		bg = hov ? Color(0.22f, 0.36f, 0.48f, 1.0f) : Color(0.18f, 0.31f, 0.43f, 1.0f);
		border = Color(0.0f, 0.82f, 0.98f, 1.0f);
		txt = Color(0.98f, 1.0f, 1.0f, 1.0f);
	} else if (prs) {
		bg = Color(0.12f, 0.16f, 0.22f, 1.0f);
	} else if (hov) {
		bg = Color(0.24f, 0.30f, 0.38f, 1.0f);
		border = Color(0.36f, 0.46f, 0.58f, 1.0f);
	}

	UIDraw::draw_bordered_rect(p_ci, p_rect, bg, border, p_active ? 1.5f : 1.0f);
	if (p_font.is_valid() && p_rect.size.x > 8.0f) {
		p_font->draw_string(p_ci,
			Point2(p_rect.position.x + 2.0f, UIDraw::centered_baseline_y(p_font, p_rect, p_font_sz)),
			p_label, HORIZONTAL_ALIGNMENT_CENTER, p_rect.size.x - 4.0f, p_font_sz, txt);
	}
}

static void _img_draw_checkerboard(RID p_ci, const Rect2& p_rect, const Rect2& p_clip, float p_cell)
{
	Rect2 vis = p_rect.intersection(p_clip);
	if (vis.size.x <= 0.5f || vis.size.y <= 0.5f) {
		return;
	}
	const Color c_dark(0.13f, 0.15f, 0.19f, 1.0f);
	const Color c_light(0.20f, 0.23f, 0.28f, 1.0f);
	Renderer::canvas_item_add_rect(p_ci, vis, c_dark);

	const float cell = MAX(4.0f, p_cell);
	const int c0 = MAX(0, (int)Math::floor((vis.position.x - p_rect.position.x) / cell));
	const int c1 = (int)Math::ceil((vis.position.x + vis.size.x - p_rect.position.x) / cell);
	const int r0 = MAX(0, (int)Math::floor((vis.position.y - p_rect.position.y) / cell));
	const int r1 = (int)Math::ceil((vis.position.y + vis.size.y - p_rect.position.y) / cell);

	for (int r = r0; r < r1; r++) {
		for (int c = c0; c < c1; c++) {
			if (((r + c) & 1) == 0) {
				continue;
			}
			Rect2 cell_r(p_rect.position.x + c * cell, p_rect.position.y + r * cell, cell, cell);
			Rect2 clipped = cell_r.intersection(vis);
			if (clipped.size.x > 0.2f && clipped.size.y > 0.2f) {
				Renderer::canvas_item_add_rect(p_ci, clipped, c_light);
			}
		}
	}
}

// Button IDs:
//   10..18  = Tools (Select, Rect, Circle, Tri, Diamond, Line, Brush, Erase, Fill)
//   30      = + New PNG
//   31..35  = Size presets (16, 32, 40, 48, 64)
//   36      = Fit zoom
//   37      = Undo
//   38      = Redo
//   39      = Flatten shapes
//   40      = Clear canvas
//   41      = Save PNG
//   42..45  = Width / Height steppers (W-, W+, H-, H+)
//   50      = Toggle Filled / Outline
//   51      = Thickness -
//   52      = Thickness +
//   53      = Toggle Mirror X
//   54      = Toggle Crisp / Smooth AA
//   55      = Rotate Tri 90°
//   60      = Shape Layer Up
//   61      = Shape Layer Down
//   62      = Shape Duplicate
//   63      = Shape Delete
//   64      = Apply PNG to selected 2D Scene Node
void editor_img_draw_workspace(RID p_ci, const Ref<Font>& p_font, const Rect2& p_vp,
	const Rect2& p_right_dock, bool p_show_right_dock, float p_ui_sc, float p_dock_sc,
	bool p_can_assign_2d_entity)
{
	editor_img_ensure_default_canvas(String());
	s_img_last_font = p_font;
	if (s_img_comp_dirty || s_img_tex.is_null()) {
		_img_rebuild_composite();
	}

	if (!s_img_nearest_ci.is_valid()) {
		s_img_nearest_ci = Renderer::canvas_item_create();
		Renderer::canvas_item_set_default_texture_filter(
			s_img_nearest_ci, RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST);
		Renderer::canvas_item_set_z_index(s_img_nearest_ci, 1);
	}
	if (!s_img_overlay_ci.is_valid()) {
		s_img_overlay_ci = Renderer::canvas_item_create();
		Renderer::canvas_item_set_z_index(s_img_overlay_ci, 2);
	}
	if (s_img_parent_ci != p_ci) {
		Renderer::canvas_item_set_parent(s_img_nearest_ci, p_ci);
		Renderer::canvas_item_set_parent(s_img_overlay_ci, p_ci);
		s_img_parent_ci = p_ci;
	}
	Renderer::canvas_item_clear(s_img_nearest_ci);
	Renderer::canvas_item_clear(s_img_overlay_ci);

	s_img_btns.clear();
	s_img_layer_rects.clear();
	for (int i = 0; i < 24; i++) {
		s_img_swatch_rects[i] = Rect2();
	}
	for (int i = 0; i < 4; i++) {
		s_img_slider_rects[i] = Rect2();
	}

	const Color col_hdr(0.13f, 0.16f, 0.20f, 1.0f);
	const Color col_subbar(0.10f, 0.12f, 0.16f, 1.0f);
	const Color col_dock(0.11f, 0.13f, 0.16f, 1.0f);
	const Color col_vp_bg(0.06f, 0.07f, 0.09f, 1.0f);
	const Color col_border(0.20f, 0.24f, 0.30f, 1.0f);
	const Color col_accent(0.0f, 0.78f, 0.96f, 1.0f);
	const Color col_text(0.92f, 0.94f, 0.97f, 1.0f);
	const Color col_subtext(0.58f, 0.65f, 0.74f, 1.0f);

	const float bar_h = Math::round(30.0f * p_ui_sc);
	const float btn_h = Math::round(22.0f * p_ui_sc);
	const int bfont = CLAMP((int)Math::round(11.0f * p_ui_sc), 9, 18);
	s_img_last_bfont = bfont;

	// 1. Top Header Bar inside Center Viewport
	Rect2 hdr1(p_vp.position.x + 1.0f, p_vp.position.y + 1.0f, p_vp.size.x - 2.0f, bar_h);
	Renderer::canvas_item_add_rect(p_ci, hdr1, col_hdr);

	float rx = hdr1.position.x + hdr1.size.x - 6.0f;
	const float by1 = hdr1.position.y + (bar_h - btn_h) * 0.5f;
	auto place_right = [&](int id, const String& lbl, float w, bool act, bool prim) {
		float sw = Math::round(w * p_ui_sc);
		if (rx - sw >= hdr1.position.x + 146.0f) {
			rx -= sw;
			_img_draw_pill_btn(p_ci, p_font, id, Rect2(rx, by1, sw, btn_h), lbl, act, prim, bfont);
			rx -= 4.0f;
		}
	};
	place_right(41, "Save PNG", 68.0f, false, true);
	place_right(40, "Clear", 44.0f, false, false);
	place_right(39, "Flatten", 52.0f, !s_img_shapes.is_empty(), false);
	place_right(38, "Redo", 40.0f, false, false);
	place_right(37, "Undo", 42.0f, false, false);
	place_right(36, "Fit", 32.0f, s_img_zoom_auto, false);

	const int presets[5] = {16, 32, 40, 48, 64};
	const int cur_w = s_img_base->get_width();
	const int cur_h = s_img_base->get_height();
	for (int p = 4; p >= 0; p--) {
		bool match_sz = (cur_w == presets[p] && cur_h == presets[p]);
		place_right(31 + p, itos(presets[p]), 28.0f, match_sz, false);
	}
	place_right(30, "+ New", 46.0f, false, false);

	// Editable filename box + live dimensions badge on left of hdr1
	const float avail_left = MAX(0.0f, rx - hdr1.position.x - 10.0f);
	if (avail_left >= 72.0f) {
		const float tf_w = CLAMP(avail_left - (avail_left > 175.0f ? 62.0f : 4.0f), 68.0f, 196.0f);
		std::get<0>(s_img_name_tf) = Rect2(hdr1.position.x + 6.0f, by1, tf_w, btn_h);
		ui_tf_draw(s_img_name_tf, p_ci, p_font, s_img_name_focused, bfont,
			col_vp_bg, col_accent, col_border);
		if (p_font.is_valid() && avail_left > tf_w + 18.0f) {
			String dim_lbl = vformat("%dx%d%s", cur_w, cur_h, s_img_dirty ? "*" : "");
			p_font->draw_string(p_ci,
				Point2(hdr1.position.x + 10.0f + tf_w, UIDraw::centered_baseline_y(p_font, hdr1, bfont)),
				dim_lbl, HORIZONTAL_ALIGNMENT_LEFT, avail_left - tf_w - 6.0f, bfont, col_subtext);
		}
	} else {
		std::get<0>(s_img_name_tf) = Rect2();
	}

	// 2. Second Tool & Primitive Style Bar
	Rect2 hdr2(p_vp.position.x + 1.0f, hdr1.position.y + bar_h, p_vp.size.x - 2.0f, bar_h);
	Renderer::canvas_item_add_rect(p_ci, hdr2, col_subbar);

	const char* tool_labels[IMG_TOOL_COUNT] = {
		"Select", "Rect", "Circle", "Tri", "Diamond", "Line", "Brush", "Erase", "Fill"
	};
	const float tool_widths[IMG_TOOL_COUNT] = {
		46.0f, 38.0f, 44.0f, 32.0f, 56.0f, 36.0f, 44.0f, 42.0f, 32.0f
	};
	float lx = hdr2.position.x + 6.0f;
	const float by2 = hdr2.position.y + (bar_h - btn_h) * 0.5f;
	for (int t = 0; t < IMG_TOOL_COUNT; t++) {
		float tw = Math::round(tool_widths[t] * p_ui_sc);
		if (lx + tw > hdr2.position.x + hdr2.size.x - 6.0f) {
			break;
		}
		_img_draw_pill_btn(
			p_ci, p_font, 10 + t, Rect2(lx, by2, tw, btn_h), tool_labels[t], s_img_tool == t, false, bfont);
		lx += tw + 3.0f;
	}

	// Style controls on right half of bar 2 (sync with selected shape if one is selected)
	bool cur_filled = s_img_filled;
	int cur_thick = s_img_thickness;
	bool cur_mir = s_img_mirror_x;
	if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		const ImgShape& sel_sh = s_img_shapes[s_img_selected_shape];
		cur_filled = std::get<4>(sel_sh);
		cur_thick = std::get<5>(sel_sh);
		cur_mir = std::get<6>(sel_sh);
	}

	lx += 8.0f;
	auto place_opt = [&](int id, const String& lbl, float w, bool act) {
		float ow = Math::round(w * p_ui_sc);
		if (lx + ow <= hdr2.position.x + hdr2.size.x - 6.0f) {
			_img_draw_pill_btn(p_ci, p_font, id, Rect2(lx, by2, ow, btn_h), lbl, act, false, bfont);
			lx += ow + 3.0f;
		}
	};
	place_opt(50, cur_filled ? "Filled" : "Outline", 52.0f, cur_filled);
	place_opt(51, "-", 22.0f, false);
	if (p_font.is_valid() && lx + 34.0f * p_ui_sc <= hdr2.position.x + hdr2.size.x - 6.0f) {
		Rect2 tr(lx, by2, Math::round(32.0f * p_ui_sc), btn_h);
		p_font->draw_string(p_ci, Point2(tr.position.x, UIDraw::centered_baseline_y(p_font, tr, bfont)),
			vformat("%dpx", cur_thick), HORIZONTAL_ALIGNMENT_CENTER, tr.size.x, bfont, col_text);
		lx += tr.size.x + 3.0f;
	}
	place_opt(52, "+", 22.0f, false);
	place_opt(53, "Mirror X", 58.0f, cur_mir);
	place_opt(54, s_img_smooth_aa ? "Smooth AA" : "Crisp Px", 64.0f, s_img_smooth_aa);

	// 3. Zoomable Sprite Canvas Area
	s_img_canvas_area = Rect2(p_vp.position.x + 1.0f, hdr2.position.y + bar_h,
		p_vp.size.x - 2.0f, MAX(10.0f, p_vp.size.y - bar_h * 2.0f - 2.0f));
	Rect2 crect = _img_compute_canvas_screen_rect(s_img_canvas_area);

	_img_draw_checkerboard(p_ci, crect, s_img_canvas_area, CLAMP(s_img_zoom, 6.0f, 16.0f));
	UIDraw::draw_bordered_rect(p_ci, crect.intersection(s_img_canvas_area), Color(0, 0, 0, 0),
		Color(0.32f, 0.40f, 0.52f, 0.9f), 1.0f);

	// Draw razor-sharp nearest-neighbor sprite texture inside s_img_nearest_ci
	if (s_img_tex.is_valid() && s_img_tex->get_rid().is_valid()) {
		Rect2 vis_c = crect.intersection(s_img_canvas_area);
		if (vis_c.size.x > 0.5f && vis_c.size.y > 0.5f) {
			Rect2 src_px((vis_c.position - crect.position) / s_img_zoom, vis_c.size / s_img_zoom);
			Renderer::canvas_item_add_texture_rect_region(
				s_img_nearest_ci, vis_c, s_img_tex->get_rid(), src_px, Color(1, 1, 1, 1));
		}
	}

	// Pixel grid lines (when zoomed >= 7x), Mirror-X centerline, and Selected Shape bounding handles
	if (s_img_zoom >= 7.0f && cur_w <= 128 && cur_h <= 128) {
		const Color gcol(0.45f, 0.52f, 0.64f, 0.16f);
		for (int x = 1; x < cur_w; x++) {
			float sx = crect.position.x + x * s_img_zoom;
			UIDraw::draw_clipped_line(s_img_overlay_ci, s_img_canvas_area,
				Point2(sx, crect.position.y), Point2(sx, crect.position.y + crect.size.y), gcol, 1.0f);
		}
		for (int y = 1; y < cur_h; y++) {
			float sy = crect.position.y + y * s_img_zoom;
			UIDraw::draw_clipped_line(s_img_overlay_ci, s_img_canvas_area,
				Point2(crect.position.x, sy), Point2(crect.position.x + crect.size.x, sy), gcol, 1.0f);
		}
	}
	if (cur_mir) {
		float mx_s = crect.position.x + crect.size.x * 0.5f;
		UIDraw::draw_clipped_line(s_img_overlay_ci, s_img_canvas_area,
			Point2(mx_s, crect.position.y), Point2(mx_s, crect.position.y + crect.size.y),
			Color(0.0f, 0.88f, 1.0f, 0.55f), 1.4f);
	}

	if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		const ImgShape& sh = s_img_shapes[s_img_selected_shape];
		Vector2 p0 = crect.position + std::get<1>(sh) * s_img_zoom;
		Vector2 p1 = crect.position + std::get<2>(sh) * s_img_zoom;
		Rect2 sbox(Point2(MIN(p0.x, p1.x), MIN(p0.y, p1.y)),
			Size2(MAX(2.0f, std::abs(p1.x - p0.x)), MAX(2.0f, std::abs(p1.y - p0.y))));
		Rect2 cbox = sbox.intersection(s_img_canvas_area);
		if (cbox.size.x > 0.5f && cbox.size.y > 0.5f) {
			UIDraw::draw_bordered_rect(s_img_overlay_ci, cbox, Color(0, 0, 0, 0),
				Color(0.15f, 0.94f, 1.0f, 0.92f), 1.5f);
		}
		const Point2 corners[4] = {
			sbox.position,
			Point2(sbox.position.x + sbox.size.x, sbox.position.y),
			Point2(sbox.position.x, sbox.position.y + sbox.size.y),
			sbox.position + sbox.size,
		};
		for (int c = 0; c < 4; c++) {
			if (s_img_canvas_area.has_point(corners[c])) {
				UIDraw::draw_bordered_rect(s_img_overlay_ci,
					Rect2(corners[c] - Vector2(4.0f, 4.0f), Size2(8.0f, 8.0f)),
					Color(0.98f, 1.0f, 1.0f, 1.0f), Color(0.0f, 0.55f, 0.80f, 1.0f), 1.5f);
			}
		}
	}

	// Bottom-left status HUD inside canvas area
	if (p_font.is_valid() && s_img_canvas_area.size.x > 160.0f) {
		String coord_str = s_img_hover_in_canvas
			? vformat("XY: (%d, %d)   |   ", s_img_hover_px.x, s_img_hover_px.y)
			: String();
		String status = vformat("%sZoom: %d%%   |   Shapes: %d   |   Drag to place primitives, Wheel zoom, Middle-drag pan, Alt+Click eyedropper, Ctrl+S Save PNG",
			coord_str, (int)Math::round(s_img_zoom * 100.0f), (int)s_img_shapes.size());
		Rect2 hud_bg(s_img_canvas_area.position.x + 8.0f,
			s_img_canvas_area.position.y + s_img_canvas_area.size.y - 24.0f,
			MIN(s_img_canvas_area.size.x - 16.0f, 760.0f), 20.0f);
		Renderer::canvas_item_add_rect(s_img_overlay_ci, hud_bg, Color(0.04f, 0.06f, 0.09f, 0.82f));
		p_font->draw_string(s_img_overlay_ci, Point2(hud_bg.position.x + 6.0f, hud_bg.position.y + 14.0f),
			status, HORIZONTAL_ALIGNMENT_LEFT, hud_bg.size.x - 12.0f, 11, col_subtext);
	}

	// 4. Right Column: IMAGE COMPOSER Inspector Dock (1:1 Preview, Palette, RGBA Sliders, Shape Layers)
	if (!p_show_right_dock || p_right_dock.size.y <= 40.0f || p_right_dock.size.x <= 80.0f) {
		return;
	}
	const float dhdr_h = Math::round(30.0f * p_dock_sc);
	const int dfont = CLAMP((int)Math::round(12.0f * p_dock_sc), 9, 22);
	UIDraw::draw_dock_panel(p_ci, p_font, p_right_dock, "IMAGE COMPOSER", col_dock, col_hdr,
		col_accent, dhdr_h, 10.0f);

	const float ix = p_right_dock.position.x + 10.0f;
	const float iw = p_right_dock.size.x - 20.0f;
	const float max_y = p_right_dock.position.y + p_right_dock.size.y - 8.0f;
	float iy = p_right_dock.position.y + dhdr_h + 8.0f;

	// A. 1:1 & 2x Live Preview Strip
	const float prev_box_h = Math::round(64.0f * p_dock_sc);
	if (iy + prev_box_h <= max_y) {
		Rect2 pbox(ix, iy, iw, prev_box_h);
		UIDraw::draw_bordered_rect(p_ci, pbox, col_vp_bg, col_border, 1.0f);
		if (s_img_tex.is_valid() && s_img_tex->get_rid().is_valid()) {
			float fit_s = MIN(1.0f, MIN((iw * 0.48f) / MAX(1.0f, (float)cur_w),
										(prev_box_h - 10.0f) / MAX(1.0f, (float)cur_h)));
			Size2 sz1(MAX(1.0f, cur_w * fit_s), MAX(1.0f, cur_h * fit_s));
			Rect2 r1(ix + 10.0f, iy + Math::round((prev_box_h - sz1.y) * 0.5f), sz1.x, sz1.y);
			_img_draw_checkerboard(p_ci, r1, pbox, 4.0f);
			Renderer::canvas_item_add_texture_rect(
				s_img_nearest_ci, r1, s_img_tex->get_rid(), false, Color(1, 1, 1, 1));

			if (cur_w <= 48 && cur_h <= 48 && r1.position.x + r1.size.x + cur_w * 2.0f + 22.0f <= ix + iw) {
				Rect2 r2(r1.position.x + r1.size.x + 14.0f,
					iy + Math::round((prev_box_h - MIN(prev_box_h - 6.0f, cur_h * 2.0f)) * 0.5f),
					MIN(iw * 0.45f, cur_w * 2.0f), MIN(prev_box_h - 6.0f, cur_h * 2.0f));
				_img_draw_checkerboard(p_ci, r2, pbox, 4.0f);
				Renderer::canvas_item_add_texture_rect(
					s_img_nearest_ci, r2, s_img_tex->get_rid(), false, Color(1, 1, 1, 1));
			}
		}
		if (p_font.is_valid()) {
			p_font->draw_string(p_ci, Point2(ix + iw - 74.0f, iy + 15.0f), "1:1 Preview",
				HORIZONTAL_ALIGNMENT_RIGHT, 68.0f, 10, col_subtext);
		}
		iy += prev_box_h + 6.0f;
	}

	// A2. Independent Width & Height Canvas Steppers (W-/W+ and H-/H+, Shift=1px, normal=2px)
	const float sz_bh = Math::round(20.0f * p_dock_sc);
	if (iy + sz_bh <= max_y) {
		const float sbw = Math::round(25.0f * p_dock_sc);
		float bx = ix + iw - (sbw * 4.0f + 3.0f * 3.0f);
		if (p_font.is_valid() && bx > ix + 44.0f) {
			p_font->draw_string(p_ci,
				Point2(ix, UIDraw::centered_baseline_y(p_font, Rect2(ix, iy, bx - ix, sz_bh), 11)),
				vformat("Size %dx%d", cur_w, cur_h), HORIZONTAL_ALIGNMENT_LEFT, bx - ix - 4.0f, 11, col_subtext);
		}
		const char* sz_lbls[4] = {"W-", "W+", "H-", "H+"};
		for (int s = 0; s < 4; s++) {
			_img_draw_pill_btn(p_ci, p_font, 42 + s,
				Rect2(bx + s * (sbw + 3.0f), iy, sbw, sz_bh), sz_lbls[s], false, false, 10);
		}
		iy += sz_bh + 6.0f;
	}

	// B. Active Color & 24-Swatch Palette
	Color active_c = (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size())
		? std::get<3>(s_img_shapes[s_img_selected_shape])
		: s_img_color;

	if (p_font.is_valid() && iy + 18.0f <= max_y) {
		String hex = vformat("Color  #%02X%02X%02X%02X",
			CLAMP((int)Math::round(active_c.r * 255.0f), 0, 255),
			CLAMP((int)Math::round(active_c.g * 255.0f), 0, 255),
			CLAMP((int)Math::round(active_c.b * 255.0f), 0, 255),
			CLAMP((int)Math::round(active_c.a * 255.0f), 0, 255));
		p_font->draw_string(p_ci, Point2(ix, iy + 12.0f), hex, HORIZONTAL_ALIGNMENT_LEFT, iw - 34.0f, 11, col_subtext);
		Rect2 cur_sw(ix + iw - 28.0f, iy, 28.0f, 15.0f);
		_img_draw_checkerboard(p_ci, cur_sw, cur_sw, 4.0f);
		UIDraw::draw_bordered_rect(p_ci, cur_sw, active_c, Color(1, 1, 1, 0.85f), 1.0f);
		iy += 19.0f;
	}

	const int cols = 8;
	const float sw_gap = 3.0f;
	const float sw_w = Math::floor((iw - sw_gap * (cols - 1)) / (float)cols);
	const float sw_h = Math::round(18.0f * p_dock_sc);
	if (iy + sw_h * 3.0f + sw_gap * 2.0f <= max_y) {
		for (int i = 0; i < 24; i++) {
			int r = i / cols;
			int c = i % cols;
			Rect2 sr(ix + c * (sw_w + sw_gap), iy + r * (sw_h + sw_gap), sw_w, sw_h);
			s_img_swatch_rects[i] = sr;
			if (k_img_palette[i].a < 0.99f) {
				_img_draw_checkerboard(p_ci, sr, sr, 4.0f);
			}
			bool match = active_c.is_equal_approx(k_img_palette[i]);
			UIDraw::draw_bordered_rect(p_ci, sr, k_img_palette[i],
				match ? Color(1, 1, 1, 1) : col_border, match ? 2.0f : 1.0f);
		}
		iy += sw_h * 3.0f + sw_gap * 2.0f + 8.0f;
	}

	// C. Interactive R / G / B / A Sliders
	const char* ch_names[4] = {"R", "G", "B", "A"};
	const float ch_vals[4] = {active_c.r, active_c.g, active_c.b, active_c.a};
	const Color ch_cols[4] = {
		Color(0.92f, 0.26f, 0.30f, 1.0f), Color(0.24f, 0.88f, 0.48f, 1.0f),
		Color(0.24f, 0.66f, 0.98f, 1.0f), Color(0.72f, 0.78f, 0.86f, 1.0f)
	};
	const float sl_h = Math::round(14.0f * p_dock_sc);
	if (iy + (sl_h + 4.0f) * 4.0f <= max_y) {
		for (int ch = 0; ch < 4; ch++) {
			if (p_font.is_valid()) {
				p_font->draw_string(p_ci, Point2(ix, iy + sl_h - 2.0f), ch_names[ch],
					HORIZONTAL_ALIGNMENT_LEFT, 14.0f, 11, col_text);
			}
			Rect2 bar_r(ix + 16.0f, iy, iw - 48.0f, sl_h);
			s_img_slider_rects[ch] = bar_r;
			UIDraw::draw_bordered_rect(p_ci, bar_r, col_vp_bg, col_border, 1.0f);
			float fill_w = Math::round((bar_r.size.x - 2.0f) * CLAMP(ch_vals[ch], 0.0f, 1.0f));
			if (fill_w > 0.5f) {
				Renderer::canvas_item_add_rect(p_ci,
					Rect2(bar_r.position.x + 1.0f, bar_r.position.y + 1.0f, fill_w, bar_r.size.y - 2.0f),
					ch_cols[ch]);
			}
			if (p_font.is_valid()) {
				p_font->draw_string(p_ci, Point2(bar_r.position.x + bar_r.size.x + 4.0f, iy + sl_h - 2.0f),
					itos(CLAMP((int)Math::round(ch_vals[ch] * 255.0f), 0, 255)),
					HORIZONTAL_ALIGNMENT_RIGHT, 28.0f, 10, col_subtext);
			}
			iy += sl_h + 4.0f;
		}
		iy += 6.0f;
	}

	// D. Selected Shape Actions ([Rot 90°] [Up] [Dn] [Dup] [Del])
	const float act_bh = Math::round(22.0f * p_dock_sc);
	if (iy + act_bh <= max_y) {
		const int act_ids[5] = {55, 60, 61, 62, 63};
		const char* act_lbls[5] = {"Rot", "Up", "Dn", "Dup", "Del"};
		const float abw = Math::floor((iw - 4.0f * 4.0f) / 5.0f);
		for (int a = 0; a < 5; a++) {
			_img_draw_pill_btn(p_ci, p_font, act_ids[a],
				Rect2(ix + a * (abw + 4.0f), iy, abw, act_bh), act_lbls[a], false, false, 10);
		}
		iy += act_bh + 8.0f;
	}

	// E. Optional [Use on Selected 2D Node] quick-assign button
	if (p_can_assign_2d_entity && !s_img_open_name.is_empty() && iy + act_bh + 28.0f <= max_y) {
		_img_draw_pill_btn(p_ci, p_font, 64, Rect2(ix, iy, iw, act_bh),
			"Assign PNG to Selected 2D Node", false, false, 10);
		iy += act_bh + 8.0f;
	}

	// F. Editable Primitive Shape Layers List
	if (p_font.is_valid() && iy + 18.0f <= max_y) {
		p_font->draw_string(p_ci, Point2(ix, iy + 12.0f),
			vformat("Shape Layers (%d):", (int)s_img_shapes.size()),
			HORIZONTAL_ALIGNMENT_LEFT, iw, dfont - 1, col_subtext);
		iy += 17.0f;
	}

	const float row_h = Math::round(21.0f * p_dock_sc);
	const int max_rows = MAX(1, (int)((max_y - iy) / (row_h + 2.0f)));
	s_img_layer_scroll = CLAMP(s_img_layer_scroll, 0, MAX(0, (int)s_img_shapes.size() - max_rows));

	if (s_img_shapes.is_empty() && p_font.is_valid() && iy + row_h <= max_y) {
		p_font->draw_string(p_ci, Point2(ix + 4.0f, iy + 14.0f),
			"Drag on canvas to add shapes", HORIZONTAL_ALIGNMENT_LEFT, iw - 8.0f, 11, col_subtext);
	} else {
		for (int vis = 0; vis < max_rows; vis++) {
			int idx = (int)s_img_shapes.size() - 1 - (s_img_layer_scroll + vis);
			if (idx < 0) {
				break;
			}
			const ImgShape& sh = s_img_shapes[idx];
			Rect2 rr(ix, iy, iw, row_h);
			s_img_layer_rects.push_back({idx, rr});
			const bool sel = (idx == s_img_selected_shape);
			Renderer::canvas_item_add_rect(p_ci, rr,
				sel ? Color(0.18f, 0.29f, 0.40f, 1.0f) : Color(0.14f, 0.17f, 0.21f, 1.0f));
			Renderer::canvas_item_add_rect(p_ci, Rect2(ix + 5.0f, iy + 4.0f, 10.0f, row_h - 8.0f), std::get<3>(sh));
			if (p_font.is_valid()) {
				String desc = vformat("#%d %s (%s%s)", idx + 1, _img_shape_kind_name(std::get<0>(sh)),
					std::get<4>(sh) ? "Fill" : "Out", std::get<6>(sh) ? ", MirX" : "");
				p_font->draw_string(p_ci,
					Point2(ix + 20.0f, UIDraw::centered_baseline_y(p_font, rr, 11)),
					desc, HORIZONTAL_ALIGNMENT_LEFT, iw - 24.0f, 11, sel ? col_text : col_subtext);
			}
			iy += row_h + 2.0f;
		}
	}
}

static void _img_set_active_color(const Color& p_col, bool p_record_undo)
{
	s_img_color = p_col;
	if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		if (p_record_undo) {
			_img_push_undo();
		}
		std::get<3>(s_img_shapes[s_img_selected_shape]) = p_col;
		s_img_comp_dirty = true;
		s_img_dirty = true;
	}
}

static void _img_update_slider_at(int p_ch, float p_mouse_x, bool p_record_undo)
{
	if (p_ch < 0 || p_ch > 3) {
		return;
	}
	const Rect2& br = s_img_slider_rects[p_ch];
	if (br.size.x <= 2.0f) {
		return;
	}
	float t = CLAMP((p_mouse_x - br.position.x) / br.size.x, 0.0f, 1.0f);
	Color c = (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size())
		? std::get<3>(s_img_shapes[s_img_selected_shape])
		: s_img_color;
	if (p_ch == 0) {
		c.r = t;
	} else if (p_ch == 1) {
		c.g = t;
	} else if (p_ch == 2) {
		c.b = t;
	} else {
		c.a = t;
	}
	_img_set_active_color(c, p_record_undo);
}

static int _img_hit_test_button(Point2 p_pt)
{
	for (uint32_t i = 0; i < s_img_btns.size(); i++) {
		if (std::get<1>(s_img_btns[i]).has_point(p_pt)) {
			return std::get<0>(s_img_btns[i]);
		}
	}
	return -1;
}

static void _img_execute_button(int p_id, bool p_shift, const String& p_project_path,
	const String& p_subdir, int& r_action_out, String& r_log_msg)
{
	if (p_id >= 10 && p_id < 10 + IMG_TOOL_COUNT) {
		s_img_tool = p_id - 10;
		if (s_img_tool != IMG_TOOL_SELECT) {
			s_img_selected_shape = -1;
		}
		return;
	}
	if (p_id == 30) {
		String created;
		if (editor_img_create_new(p_project_path, p_subdir, 48, 48, created, r_log_msg)) {
			r_action_out = 2;
		}
		return;
	}
	if (p_id >= 31 && p_id <= 35) {
		const int presets[5] = {16, 32, 40, 48, 64};
		int sz = presets[p_id - 31];
		_img_resize_canvas(sz, sz);
		r_log_msg = vformat("Resized image canvas to %dx%d.", sz, sz);
		return;
	}
	if (p_id == 36) {
		s_img_zoom_auto = true;
		s_img_pan = Vector2();
		return;
	}
	if (p_id == 37) {
		_img_do_undo();
		return;
	}
	if (p_id == 38) {
		_img_do_redo();
		return;
	}
	if (p_id == 39) {
		if (!s_img_shapes.is_empty() && s_img_base.is_valid()) {
			_img_push_undo();
			_img_rebuild_composite();
			s_img_base = Image::create_from_data(s_img_comp->get_width(), s_img_comp->get_height(),
				false, Image::FORMAT_RGBA8, s_img_comp->get_data());
			int count = (int)s_img_shapes.size();
			s_img_shapes.clear();
			s_img_selected_shape = -1;
			s_img_comp_dirty = true;
			s_img_dirty = true;
			r_log_msg = vformat("Flattened %d primitive shape layers onto pixel canvas.", count);
		}
		return;
	}
	if (p_id == 40) {
		if (s_img_base.is_valid()) {
			_img_push_undo();
			s_img_base->fill(Color(0, 0, 0, 0));
			s_img_shapes.clear();
			s_img_selected_shape = -1;
			s_img_comp_dirty = true;
			s_img_dirty = true;
			r_log_msg = "Cleared image canvas.";
		}
		return;
	}
	if (p_id == 41) {
		String saved;
		bool is_new = false;
		if (editor_img_save(p_project_path, p_subdir, saved, is_new, r_log_msg)) {
			r_action_out = is_new ? 2 : 1;
		}
		return;
	}
	if (p_id >= 42 && p_id <= 45 && s_img_base.is_valid()) {
		int step = p_shift ? 1 : 2;
		int nw = s_img_base->get_width();
		int nh = s_img_base->get_height();
		if (p_id == 42) {
			nw = CLAMP(nw - step, 4, 512);
		} else if (p_id == 43) {
			nw = CLAMP(nw + step, 4, 512);
		} else if (p_id == 44) {
			nh = CLAMP(nh - step, 4, 512);
		} else {
			nh = CLAMP(nh + step, 4, 512);
		}
		_img_resize_canvas(nw, nh);
		r_log_msg = vformat("Resized image canvas to %dx%d.", nw, nh);
		return;
	}
	if (p_id == 50) {
		if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
			_img_push_undo();
			bool next = !std::get<4>(s_img_shapes[s_img_selected_shape]);
			std::get<4>(s_img_shapes[s_img_selected_shape]) = next;
			s_img_filled = next;
			s_img_comp_dirty = true;
			s_img_dirty = true;
		} else {
			s_img_filled = !s_img_filled;
		}
		return;
	}
	if (p_id == 51 || p_id == 52) {
		int step = (p_id == 52) ? 1 : -1;
		if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
			_img_push_undo();
			int next = CLAMP(std::get<5>(s_img_shapes[s_img_selected_shape]) + step, 1, 16);
			std::get<5>(s_img_shapes[s_img_selected_shape]) = next;
			s_img_thickness = next;
			s_img_comp_dirty = true;
			s_img_dirty = true;
		} else {
			s_img_thickness = CLAMP(s_img_thickness + step, 1, 16);
		}
		return;
	}
	if (p_id == 53) {
		if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
			_img_push_undo();
			bool next = !std::get<6>(s_img_shapes[s_img_selected_shape]);
			std::get<6>(s_img_shapes[s_img_selected_shape]) = next;
			s_img_mirror_x = next;
			s_img_comp_dirty = true;
			s_img_dirty = true;
		} else {
			s_img_mirror_x = !s_img_mirror_x;
		}
		return;
	}
	if (p_id == 54) {
		_img_push_undo();
		s_img_smooth_aa = !s_img_smooth_aa;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return;
	}
	if (p_id == 55) {
		int tidx = (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size())
			? s_img_selected_shape
			: ((int)s_img_shapes.size() - 1);
		if (tidx >= 0 && std::get<0>(s_img_shapes[tidx]) == IMG_SHAPE_TRIANGLE) {
			_img_push_undo();
			int next_o = (std::get<7>(s_img_shapes[tidx]) + 1) & 3;
			std::get<7>(s_img_shapes[tidx]) = next_o;
			s_img_tri_orient = next_o;
			s_img_comp_dirty = true;
			s_img_dirty = true;
		} else {
			s_img_tri_orient = (s_img_tri_orient + 1) & 3;
		}
		return;
	}
	if (p_id == 60 && s_img_selected_shape >= 0 && s_img_selected_shape + 1 < (int)s_img_shapes.size()) {
		_img_push_undo();
		SWAP(s_img_shapes[s_img_selected_shape], s_img_shapes[s_img_selected_shape + 1]);
		s_img_selected_shape++;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return;
	}
	if (p_id == 61 && s_img_selected_shape > 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		_img_push_undo();
		SWAP(s_img_shapes[s_img_selected_shape], s_img_shapes[s_img_selected_shape - 1]);
		s_img_selected_shape--;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return;
	}
	if (p_id == 62 && s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		_img_push_undo();
		ImgShape copy = s_img_shapes[s_img_selected_shape];
		std::get<1>(copy) += Vector2(2.0f, 2.0f);
		std::get<2>(copy) += Vector2(2.0f, 2.0f);
		s_img_shapes.push_back(copy);
		s_img_selected_shape = (int)s_img_shapes.size() - 1;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return;
	}
	if (p_id == 63 && s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
		_img_push_undo();
		s_img_shapes.remove_at(s_img_selected_shape);
		s_img_selected_shape = MIN(s_img_selected_shape, (int)s_img_shapes.size() - 1);
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return;
	}
	if (p_id == 64 && !s_img_open_name.is_empty()) {
		r_action_out = 3;
		return;
	}
}

bool editor_img_handle_mouse_button(const InputEvent& p_event, const Rect2& p_vp,
	const Rect2& p_right_dock, bool p_show_right_dock, const String& p_project_path,
	const String& p_subdir, int& r_action_out, String& r_log_msg)
{
	r_action_out = 0;
	r_log_msg = String();
	editor_img_ensure_default_canvas(p_project_path);

	const MouseButton btn = p_event.mouse_button.button_index;
	const bool pressed = p_event.is_pressed();
	const Point2 mpos = p_event.mouse_button.position;
	const bool in_vp = p_vp.has_point(mpos);
	const bool in_dock = p_show_right_dock && p_right_dock.has_point(mpos);

	if (pressed && (btn == MouseButton::WHEEL_UP || btn == MouseButton::WHEEL_DOWN)) {
		if (in_vp && s_img_canvas_area.has_point(mpos)) {
			s_img_zoom_auto = false;
			s_img_zoom = CLAMP(s_img_zoom * (btn == MouseButton::WHEEL_UP ? 1.18f : 0.85f), 1.0f, 36.0f);
			return true;
		}
		if (in_dock) {
			int step = (btn == MouseButton::WHEEL_UP) ? -1 : 1;
			s_img_layer_scroll = CLAMP(s_img_layer_scroll + step, 0, MAX(0, (int)s_img_shapes.size() - 3));
			return true;
		}
	}

	if (btn == MouseButton::MIDDLE || (btn == MouseButton::RIGHT && s_img_tool != IMG_TOOL_BRUSH)) {
		if (pressed && in_vp && s_img_canvas_area.has_point(mpos)) {
			s_img_drag_mode = 5;
			s_img_zoom_auto = false;
			return true;
		}
		if (!pressed && s_img_drag_mode == 5) {
			s_img_drag_mode = 0;
			return true;
		}
	}

	// Right-click in Brush mode acts as quick pixel eraser!
	if (btn == MouseButton::RIGHT && s_img_tool == IMG_TOOL_BRUSH) {
		if (pressed && in_vp && s_img_canvas_area.has_point(mpos)) {
			Rect2 crect = _img_compute_canvas_screen_rect(s_img_canvas_area);
			Vector2 pxf = _img_screen_to_pixel_f(mpos, crect);
			Point2i pxi((int)Math::floor(pxf.x), (int)Math::floor(pxf.y));
			_img_push_undo();
			s_img_drag_mode = 4;
			s_img_pressed_btn = -99; // flag right-erase
			s_img_last_brush_px = pxi;
			_img_paint_segment(pxi, pxi, s_img_thickness, Color(0, 0, 0, 0), true, s_img_mirror_x);
			return true;
		}
		if (!pressed && s_img_drag_mode == 4 && s_img_pressed_btn == -99) {
			s_img_drag_mode = 0;
			s_img_pressed_btn = -1;
			return true;
		}
	}

	if (btn != MouseButton::LEFT) {
		return false;
	}

	if (!pressed) {
		if (std::get<6>(s_img_name_tf)) {
			ui_tf_handle_mouse_button(s_img_name_tf, p_event, s_img_last_font, s_img_last_bfont);
			return true;
		}
		bool handled = (s_img_drag_mode != 0 || s_img_drag_slider >= 0 || s_img_pressed_btn >= 0);
		if (s_img_pressed_btn >= 0) {
			int hit = _img_hit_test_button(mpos);
			if (hit == s_img_pressed_btn) {
				_img_execute_button(
					hit, p_event.is_shift_pressed(), p_project_path, p_subdir, r_action_out, r_log_msg);
			}
		}
		if (s_img_drag_mode == 1 && s_img_tool != IMG_TOOL_SELECT) {
			s_img_selected_shape = -1;
		}
		s_img_pressed_btn = -1;
		s_img_drag_slider = -1;
		s_img_drag_mode = 0;
		s_img_resize_handle = -1;
		return handled;
	}

	if (!in_vp && !in_dock) {
		s_img_name_focused = false;
		return false;
	}

	// 0. Editable Filename Box in Top Bar
	if (std::get<0>(s_img_name_tf).size.x > 4.0f &&
		ui_tf_handle_mouse_button(s_img_name_tf, p_event, s_img_last_font, s_img_last_bfont)) {
		s_img_name_focused = true;
		return true;
	}
	s_img_name_focused = false;

	// 1. Check Composer UI buttons (both center toolbars and right dock buttons)
	int hit_btn = _img_hit_test_button(mpos);
	if (hit_btn >= 0) {
		s_img_pressed_btn = hit_btn;
		s_img_hover_btn = hit_btn;
		return true;
	}

	// 2. Check Right Dock Swatches, RGBA Sliders, and Shape Layer Rows
	if (in_dock) {
		for (int i = 0; i < 24; i++) {
			if (s_img_swatch_rects[i].has_point(mpos)) {
				_img_set_active_color(k_img_palette[i], true);
				return true;
			}
		}
		for (int ch = 0; ch < 4; ch++) {
			if (s_img_slider_rects[ch].grow(3.0f).has_point(mpos)) {
				if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
					_img_push_undo();
				}
				s_img_drag_slider = ch;
				_img_update_slider_at(ch, mpos.x, false);
				return true;
			}
		}
		for (uint32_t i = 0; i < s_img_layer_rects.size(); i++) {
			if (s_img_layer_rects[i].second.has_point(mpos)) {
				s_img_selected_shape = s_img_layer_rects[i].first;
				s_img_tool = IMG_TOOL_SELECT;
				const ImgShape& sh = s_img_shapes[s_img_selected_shape];
				s_img_color = std::get<3>(sh);
				s_img_filled = std::get<4>(sh);
				s_img_thickness = std::get<5>(sh);
				s_img_mirror_x = std::get<6>(sh);
				return true;
			}
		}
		return true;
	}

	// 3. Center Canvas Interactions
	if (!s_img_canvas_area.has_point(mpos) || s_img_base.is_null()) {
		return in_vp;
	}

	Rect2 crect = _img_compute_canvas_screen_rect(s_img_canvas_area);
	Vector2 pxf = _img_screen_to_pixel_f(mpos, crect);
	Point2i pxi((int)Math::floor(pxf.x), (int)Math::floor(pxf.y));

	// Alt + Click = Eyedropper anywhere on composited canvas!
	if (p_event.is_alt_pressed()) {
		if (s_img_comp_dirty || s_img_comp.is_null()) {
			_img_rebuild_composite();
		}
		if (s_img_comp.is_valid() && pxi.x >= 0 && pxi.x < s_img_comp->get_width() &&
			pxi.y >= 0 && pxi.y < s_img_comp->get_height()) {
			s_img_color = s_img_comp->get_pixel(pxi.x, pxi.y);
			r_log_msg = vformat("Sampled pixel (%d, %d) RGBA(%.2f, %.2f, %.2f, %.2f)",
				pxi.x, pxi.y, s_img_color.r, s_img_color.g, s_img_color.b, s_img_color.a);
		}
		return true;
	}

	// Check corner resize handles of currently selected shape when in Select tool
	if (s_img_tool == IMG_TOOL_SELECT && s_img_selected_shape >= 0 &&
		s_img_selected_shape < (int)s_img_shapes.size()) {
		const ImgShape& sh = s_img_shapes[s_img_selected_shape];
		Vector2 sp0 = crect.position + std::get<1>(sh) * s_img_zoom;
		Vector2 sp1 = crect.position + std::get<2>(sh) * s_img_zoom;
		Rect2 sbox(Point2(MIN(sp0.x, sp1.x), MIN(sp0.y, sp1.y)),
			Size2(MAX(2.0f, std::abs(sp1.x - sp0.x)), MAX(2.0f, std::abs(sp1.y - sp0.y))));
		const Point2 corners[4] = {
			sbox.position,
			Point2(sbox.position.x + sbox.size.x, sbox.position.y),
			Point2(sbox.position.x, sbox.position.y + sbox.size.y),
			sbox.position + sbox.size,
		};
		for (int c = 0; c < 4; c++) {
			if (mpos.distance_to(corners[c]) <= 8.0f) {
				_img_push_undo();
				// Normalize p0 <= p1 for box shapes before corner resize
				if (std::get<0>(sh) != IMG_SHAPE_LINE) {
					Vector2 np0(MIN(std::get<1>(sh).x, std::get<2>(sh).x),
						MIN(std::get<1>(sh).y, std::get<2>(sh).y));
					Vector2 np1(MAX(std::get<1>(sh).x, std::get<2>(sh).x),
						MAX(std::get<1>(sh).y, std::get<2>(sh).y));
					std::get<1>(s_img_shapes[s_img_selected_shape]) = np0;
					std::get<2>(s_img_shapes[s_img_selected_shape]) = np1;
				}
				s_img_drag_mode = 3;
				s_img_resize_handle = c;
				s_img_drag_start_px = pxf;
				s_img_drag_orig_p0 = std::get<1>(s_img_shapes[s_img_selected_shape]);
				s_img_drag_orig_p1 = std::get<2>(s_img_shapes[s_img_selected_shape]);
				return true;
			}
		}
	}

	if (s_img_tool == IMG_TOOL_SELECT) {
		// Pick topmost shape hit at pxf
		int picked = -1;
		for (int i = (int)s_img_shapes.size() - 1; i >= 0; i--) {
			const ImgShape& sh = s_img_shapes[i];
			bool hit = _img_shape_hit_single(sh, pxf.x, pxf.y) ||
				(std::get<6>(sh) && _img_shape_hit_single(sh, (float)s_img_base->get_width() - pxf.x, pxf.y));
			if (!hit) {
				Rect2 bb(Point2(MIN(std::get<1>(sh).x, std::get<2>(sh).x),
							 MIN(std::get<1>(sh).y, std::get<2>(sh).y)),
					Size2(std::abs(std::get<2>(sh).x - std::get<1>(sh).x),
						std::abs(std::get<2>(sh).y - std::get<1>(sh).y)));
				hit = bb.grow(0.75f).has_point(pxf);
			}
			if (hit) {
				picked = i;
				break;
			}
		}
		s_img_selected_shape = picked;
		if (picked >= 0) {
			_img_push_undo();
			const ImgShape& sh = s_img_shapes[picked];
			s_img_color = std::get<3>(sh);
			s_img_filled = std::get<4>(sh);
			s_img_thickness = std::get<5>(sh);
			s_img_mirror_x = std::get<6>(sh);
			s_img_drag_mode = 2;
			s_img_drag_start_px = pxf;
			s_img_drag_orig_p0 = std::get<1>(sh);
			s_img_drag_orig_p1 = std::get<2>(sh);
		}
		return true;
	}

	if (s_img_tool >= IMG_TOOL_RECT && s_img_tool <= IMG_TOOL_LINE) {
		_img_push_undo();
		Vector2 snapped(Math::round(pxf.x), Math::round(pxf.y));
		Vector2 init_end = (s_img_tool == IMG_TOOL_LINE)
			? (snapped + Vector2(1.0f, 0.0f))
			: (snapped + Vector2(1.0f, 1.0f));
		ImgShape sh(s_img_tool, snapped, init_end, s_img_color, s_img_filled,
			s_img_thickness, s_img_mirror_x, s_img_tri_orient);
		s_img_shapes.push_back(sh);
		s_img_selected_shape = (int)s_img_shapes.size() - 1;
		s_img_drag_mode = 1;
		s_img_drag_start_px = snapped;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return true;
	}

	if (s_img_tool == IMG_TOOL_BRUSH || s_img_tool == IMG_TOOL_ERASER) {
		_img_push_undo();
		s_img_selected_shape = -1;
		s_img_drag_mode = 4;
		s_img_last_brush_px = pxi;
		_img_paint_segment(
			pxi, pxi, s_img_thickness, s_img_color, s_img_tool == IMG_TOOL_ERASER, s_img_mirror_x);
		return true;
	}

	if (s_img_tool == IMG_TOOL_FILL) {
		if (pxi.x >= 0 && pxi.x < s_img_base->get_width() &&
			pxi.y >= 0 && pxi.y < s_img_base->get_height()) {
			_img_push_undo();
			_img_flood_fill(pxi.x, pxi.y, s_img_color);
		}
		return true;
	}

	return true;
}

bool editor_img_handle_mouse_motion(const InputEvent& p_event, Vector2 p_delta, const Rect2& p_vp,
	const Rect2& p_right_dock, bool p_show_right_dock)
{
	(void)p_vp;
	(void)p_right_dock;
	(void)p_show_right_dock;
	if (s_img_base.is_null()) {
		return false;
	}
	const Point2 mpos = p_event.mouse_motion.position;
	bool changed = ui_tf_handle_mouse_motion(s_img_name_tf, p_event, s_img_last_font, s_img_last_bfont);

	int prev_hov = s_img_hover_btn;
	s_img_hover_btn = _img_hit_test_button(mpos);
	if (s_img_hover_btn != prev_hov) {
		changed = true;
	}

	Rect2 crect = _img_compute_canvas_screen_rect(s_img_canvas_area);
	if (s_img_canvas_area.has_point(mpos)) {
		Vector2 pxf = _img_screen_to_pixel_f(mpos, crect);
		Point2i pxi((int)Math::floor(pxf.x), (int)Math::floor(pxf.y));
		bool inside = (pxi.x >= 0 && pxi.x < s_img_base->get_width() &&
			pxi.y >= 0 && pxi.y < s_img_base->get_height());
		if (inside != s_img_hover_in_canvas || (inside && pxi != s_img_hover_px)) {
			s_img_hover_in_canvas = inside;
			s_img_hover_px = pxi;
			changed = true;
		}
	} else if (s_img_hover_in_canvas) {
		s_img_hover_in_canvas = false;
		changed = true;
	}

	if (s_img_drag_slider >= 0) {
		_img_update_slider_at(s_img_drag_slider, mpos.x, false);
		return true;
	}

	if (s_img_drag_mode == 5) {
		s_img_pan += p_delta;
		return true;
	}

	Vector2 pxf = _img_screen_to_pixel_f(mpos, crect);

	if (s_img_drag_mode == 1 && s_img_selected_shape >= 0 &&
		s_img_selected_shape < (int)s_img_shapes.size()) {
		ImgShape& sh = s_img_shapes[s_img_selected_shape];
		Vector2 end_pt(Math::round(pxf.x), Math::round(pxf.y));
		Vector2 d = end_pt - s_img_drag_start_px;

		if (p_event.is_shift_pressed()) {
			if (std::get<0>(sh) == IMG_SHAPE_LINE) {
				float ang = std::round(std::atan2(d.y, d.x) / (Math::PI * 0.25f)) * (Math::PI * 0.25f);
				float len = d.length();
				end_pt = (s_img_drag_start_px + Vector2(std::cos(ang), std::sin(ang)) * len).round();
			} else {
				float side = MAX(std::abs(d.x), std::abs(d.y));
				end_pt = s_img_drag_start_px +
					Vector2(d.x < 0.0f ? -side : side, d.y < 0.0f ? -side : side);
			}
		}

		if (std::get<0>(sh) == IMG_SHAPE_TRIANGLE) {
			if (std::abs(d.x) > std::abs(d.y) * 2.5f && std::abs(d.x) >= 3.0f) {
				std::get<7>(sh) = (d.x >= 0.0f) ? 1 : 3;
			} else if (std::abs(d.y) >= 2.0f) {
				std::get<7>(sh) = (d.y <= 0.0f) ? 0 : 2;
			}
		}

		if (std::get<0>(sh) != IMG_SHAPE_LINE) {
			if (std::abs(end_pt.x - s_img_drag_start_px.x) < 1.0f) {
				end_pt.x = s_img_drag_start_px.x + 1.0f;
			}
			if (std::abs(end_pt.y - s_img_drag_start_px.y) < 1.0f) {
				end_pt.y = s_img_drag_start_px.y + 1.0f;
			}
		}
		std::get<1>(sh) = s_img_drag_start_px;
		std::get<2>(sh) = end_pt;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return true;
	}

	if (s_img_drag_mode == 2 && s_img_selected_shape >= 0 &&
		s_img_selected_shape < (int)s_img_shapes.size()) {
		Vector2 delta_px = (pxf - s_img_drag_start_px).round();
		std::get<1>(s_img_shapes[s_img_selected_shape]) = s_img_drag_orig_p0 + delta_px;
		std::get<2>(s_img_shapes[s_img_selected_shape]) = s_img_drag_orig_p1 + delta_px;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return true;
	}

	if (s_img_drag_mode == 3 && s_img_selected_shape >= 0 &&
		s_img_selected_shape < (int)s_img_shapes.size()) {
		ImgShape& sh = s_img_shapes[s_img_selected_shape];
		Vector2 cur_px(Math::round(pxf.x), Math::round(pxf.y));
		Vector2 p0 = s_img_drag_orig_p0;
		Vector2 p1 = s_img_drag_orig_p1;
		if (s_img_resize_handle == 0) {
			p0 = cur_px;
		} else if (s_img_resize_handle == 1) {
			p1.x = cur_px.x;
			p0.y = cur_px.y;
		} else if (s_img_resize_handle == 2) {
			p0.x = cur_px.x;
			p1.y = cur_px.y;
		} else if (s_img_resize_handle == 3) {
			p1 = cur_px;
		}
		std::get<1>(sh) = p0;
		std::get<2>(sh) = p1;
		s_img_comp_dirty = true;
		s_img_dirty = true;
		return true;
	}

	if (s_img_drag_mode == 4) {
		Point2i pxi((int)Math::floor(pxf.x), (int)Math::floor(pxf.y));
		bool erase = (s_img_tool == IMG_TOOL_ERASER) || (s_img_pressed_btn == -99);
		_img_paint_segment(s_img_last_brush_px, pxi, s_img_thickness, s_img_color, erase, s_img_mirror_x);
		s_img_last_brush_px = pxi;
		return true;
	}

	return changed;
}

bool editor_img_handle_key(const InputEvent& p_event, const String& p_project_path,
	const String& p_subdir, int& r_action_out, String& r_log_msg)
{
	r_action_out = 0;
	r_log_msg = String();
	if (p_event.type != InputEventType::KEY || !p_event.is_pressed()) {
		return false;
	}
	const Key code = (p_event.key.keycode != Key::NONE) ? p_event.key.keycode : p_event.key.physical_keycode;
	const bool mod = p_event.is_ctrl_pressed() || p_event.is_meta_pressed();
	const bool shift = p_event.is_shift_pressed();

	if (s_img_name_focused) {
		if (code == Key::ESCAPE) {
			s_img_name_focused = false;
			return true;
		}
		if (code == Key::ENTER || code == Key::KP_ENTER) {
			s_img_name_focused = false;
			String saved;
			bool is_new = false;
			if (editor_img_save(p_project_path, p_subdir, saved, is_new, r_log_msg)) {
				r_action_out = is_new ? 2 : 1;
			}
			return true;
		}
		ui_tf_handle_key(s_img_name_tf, p_event, '|');
		return true;
	}

	if (mod && code == Key::Z) {
		return shift ? _img_do_redo() : _img_do_undo();
	}
	if (mod && code == Key::Y) {
		return _img_do_redo();
	}
	if (mod && code == Key::D) {
		_img_execute_button(62, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
		return true;
	}
	if (mod) {
		return false;
	}

	// Single-key tool shortcuts & selected shape manipulation
	switch (code) {
	case Key::V:
		s_img_tool = IMG_TOOL_SELECT;
		return true;
	case Key::R:
		s_img_tool = IMG_TOOL_RECT;
		s_img_selected_shape = -1;
		return true;
	case Key::C:
		s_img_tool = IMG_TOOL_ELLIPSE;
		s_img_selected_shape = -1;
		return true;
	case Key::T:
		s_img_tool = IMG_TOOL_TRIANGLE;
		s_img_selected_shape = -1;
		return true;
	case Key::D:
		s_img_tool = IMG_TOOL_DIAMOND;
		s_img_selected_shape = -1;
		return true;
	case Key::L:
		s_img_tool = IMG_TOOL_LINE;
		s_img_selected_shape = -1;
		return true;
	case Key::B:
		s_img_tool = IMG_TOOL_BRUSH;
		s_img_selected_shape = -1;
		return true;
	case Key::E:
		s_img_tool = IMG_TOOL_ERASER;
		s_img_selected_shape = -1;
		return true;
	case Key::G:
		s_img_tool = IMG_TOOL_FILL;
		s_img_selected_shape = -1;
		return true;
	case Key::M:
		_img_execute_button(53, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
		return true;
	case Key::O:
		_img_execute_button(55, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
		return true;
	case Key::BRACKETLEFT:
		_img_execute_button(61, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
		return true;
	case Key::BRACKETRIGHT:
		_img_execute_button(60, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
		return true;
	case Key::KEY_DELETE:
	case Key::BACKSPACE:
		if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
			_img_execute_button(63, shift, p_project_path, p_subdir, r_action_out, r_log_msg);
			return true;
		}
		break;
	case Key::LEFT:
	case Key::RIGHT:
	case Key::UP:
	case Key::DOWN:
		if (s_img_selected_shape >= 0 && s_img_selected_shape < (int)s_img_shapes.size()) {
			_img_push_undo();
			float step = shift ? 4.0f : 1.0f;
			Vector2 d;
			if (code == Key::LEFT) {
				d.x = -step;
			} else if (code == Key::RIGHT) {
				d.x = step;
			} else if (code == Key::UP) {
				d.y = -step;
			} else {
				d.y = step;
			}
			std::get<1>(s_img_shapes[s_img_selected_shape]) += d;
			std::get<2>(s_img_shapes[s_img_selected_shape]) += d;
			s_img_comp_dirty = true;
			s_img_dirty = true;
			return true;
		}
		break;
	default:
		break;
	}
	return false;
}

} // namespace EditorUI
#endif // TOOLS_ENABLED

